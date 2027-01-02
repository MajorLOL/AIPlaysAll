/*  Underground Digging
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <algorithm>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP_UndergroundNavigation.h"
#include "PokemonBDSP_UndergroundWallLock.h"
#include "PokemonBDSP_UndergroundDigging.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


const size_t MAX_ERRORS_IN_A_ROW = 3;

//  After this many walls in the tunnel without an answer, don't try it again in this run.
const size_t MAX_UNSOLVED_IN_A_ROW = 3;
//  After this many, the known state is probably of no use any more.
const size_t MAX_LOST_IN_A_ROW = 5;


static const EnumDropdownDatabase<MiningGoal>& MiningGoal_Database(){
    static const EnumDropdownDatabase<MiningGoal> database({
        {MiningGoal::Everything,    "everything",   "Everything"},
        {MiningGoal::ShardsOnly,    "shards",       "Mysterious Shards only"},
    });
    return database;
}


static const EnumDropdownDatabase<UndergroundDigging::WorkOut>& WorkOut_Database(){
    using WorkOut = UndergroundDigging::WorkOut;
    static const EnumDropdownDatabase<WorkOut> database({
        {WorkOut::Nowhere,      "no",           "No"},
        {WorkOut::InTunnel,     "tunnel",       "In the tunnel"},
        {WorkOut::ThisWall,     "this-wall",    "Only the wall in front of you"},
    });
    return database;
}


UndergroundDigging_Descriptor::UndergroundDigging_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:UndergroundDigging",
        STRING_POKEMON + " BDSP", "Underground Digging",
        "",
        "Dig up statues, spheres, fossils and Mysterious Shards in the Grand Underground. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct UndergroundDigging_Descriptor::Stats : public StatsTracker{
    Stats()
        : cycles(m_stats["Cycles"])
        , digs(m_stats["Digs"])
        , bailed(m_stats["Cut Short"])
        , missed(m_stats["Missed Spots"])
        , small_shards(m_stats["Shards S"])
        , large_shards(m_stats["Shards L"])
        , spheres(m_stats["Spheres"])
        , boxes(m_stats["Boxes"])
        , others(m_stats["Stones, Fossils, Other"])
        , worked_out(m_stats["Walls Worked Out"])
        , not_worked_out(m_stats["Blinks Without Answer"])
        , battles(m_stats["Battles"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Cycles");
        m_display_order.emplace_back("Digs");
        m_display_order.emplace_back("Cut Short", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Missed Spots", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shards S");
        m_display_order.emplace_back("Shards L");
        m_display_order.emplace_back("Spheres");
        m_display_order.emplace_back("Boxes");
        m_display_order.emplace_back("Stones, Fossils, Other");
        m_display_order.emplace_back("Walls Worked Out", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Blinks Without Answer", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    uint64_t slates() const{
        return large_shards + small_shards / (uint64_t)SMALL_SHARDS_PER_SLATE;
    }
    std::atomic<uint64_t>& cycles;
    std::atomic<uint64_t>& digs;
    std::atomic<uint64_t>& bailed;
    std::atomic<uint64_t>& missed;
    std::atomic<uint64_t>& small_shards;
    std::atomic<uint64_t>& large_shards;
    std::atomic<uint64_t>& spheres;
    std::atomic<uint64_t>& boxes;
    std::atomic<uint64_t>& others;
    std::atomic<uint64_t>& worked_out;
    std::atomic<uint64_t>& not_worked_out;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> UndergroundDigging_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


UndergroundDigging::UndergroundDigging()
    : HOW_TO(
        "<b>How it works:</b><br>The program walks through the right half of the tunnel around the Grassland Cave, in the "
        "middle of the Grand Underground. It reads the dig spots from the map, digs at each of them, and goes in and out "
        "of the cave to make new ones appear."
        "<br><b>How to start:</b><br>In Oreburgh City, use the Explorer Kit and choose to play alone. Start the program "
        "where you arrive. Or stand anywhere in the right half of that tunnel."
    )
    , CYCLES(
        "<b>Cycles:</b><br>One cycle is one time past all dig spots of the tunnel. There are about two digs in each.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 1
    )
    , DIG_FOR(
        "<b>Dig for:</b><br>With \"Mysterious Shards only\", a wall without them is brought down quickly.",
        MiningGoal_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        MiningGoal::Everything
    )
    , WORK_OUT(
        "<b>Work out the walls:</b><br>The program reads the blinks of the player, works out which walls come in the next "
        "minutes, and starts the dig when there is a Mysterious Shard in one. Without this, 1 wall in 10 has one. You need "
        "the National Pokedex. The first wall takes about 8 minutes, each next one about 4."
        "<br><b>In the tunnel:</b> only at the walls on the right. A Diglett that is still around spoils it. Then the program "
        "digs as usual, and after 3 times it stops trying."
        "<br><b>Only the wall in front of you:</b> the surest way. Go to a quiet tunnel where you have not dug yet and collect all "
        "Diglett. Stand in front of a sparkling wall to your left or right and press Start, again for each wall.",
        WorkOut_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        WorkOut::Nowhere
    )
    , GAME(
        "<b>Game:</b><br>Only to work out the walls: the chances are not the same in both games.",
        BdspGameVersion_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        BdspGameVersion::BrilliantDiamond
    )
    , SLATES(
        "<b>Stop after this many slates:</b><br>One large or three small Mysterious Shards buy one slate in Ramanas Park. "
        "Only shards of this run count. 0 = don't stop for them.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 999
    )
    , SAVE_EVERY(
        "<b>Save every this many cycles:</b><br>The program also saves after each cycle with a Mysterious Shard. 0 = never save.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 999
    )
    , EXPLORER_KIT(
        "<b>Explorer Kit Shortcut:</b><br>Only needed to start above ground: the program then flies to Oreburgh City and "
        "uses the Explorer Kit. Set this to \"None\" to start in the Grand Underground."
    )
    , RUN_TIME(
        "<b>Running Time (%):</b><br>Raise this if the player stops before the dig spots, lower it if the player runs past them.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 50, 200
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CYCLES);
    PA_ADD_OPTION(DIG_FOR);
    PA_ADD_OPTION(WORK_OUT);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(BLINKS);
    PA_ADD_OPTION(SLATES);
    PA_ADD_OPTION(SAVE_EVERY);
    PA_ADD_OPTION(EXPLORER_KIT);
    PA_ADD_OPTION(RUN_TIME);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


RunTiming UndergroundDigging::run_timing() const{
    RunTiming ret;
    ret.percent = (int)(uint32_t)RUN_TIME;
    return ret;
}

void UndergroundDigging::count_dig(SingleSwitchProgramEnvironment& env, const DigResult& result){
    UndergroundDigging_Descriptor::Stats& stats = env.current_stats<UndergroundDigging_Descriptor::Stats>();
    stats.digs++;
    stats.bailed += result.bailed ? 1 : 0;
    for (DugItem item : result.items){
        switch (item){
        case DugItem::ShardSmall:   stats.small_shards++; break;
        case DugItem::ShardLarge:   stats.large_shards++; break;
        case DugItem::Sphere:       stats.spheres++; break;
        case DugItem::Box:          stats.boxes++; break;
        case DugItem::Other:        stats.others++; break;
        }
    }
    env.update_stats();
    env.log(
        "The dig is done: " + std::to_string(result.hits) + " hits, " + std::to_string(result.items.size()) + " items.",
        COLOR_BLUE
    );
}

void UndergroundDigging::press_for_forecast(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, WallTurn turn, bool or_stop
){
    UndergroundDigging_Descriptor::Stats& stats = env.current_stats<UndergroundDigging_Descriptor::Stats>();

    const bool known = m_predictor.knows_state();
    std::string failure;
    if (m_predictor.press_for_shards(env, context, BLINKS, GAME, turn, or_stop || !known, failure)){
        m_unsolved_in_a_row = 0;
        m_lost_in_a_row = 0;
        return;
    }
    stats.not_worked_out++;
    env.update_stats();
    BLINKS.reset();

    const std::string message = "The wall could not be worked out: " + failure + ".";
    if (or_stop){
        clear_dialog(env.console, context, BUTTON_B);
        throw UserSetupError(
            env.console,
            message + "\n\nStand in front of a sparkling wall to your left or right, with the eye of the player in sight. "
            "If you did: there is probably a Diglett left in this area. Collect it, or leave the area and come back."
        );
    }
    env.log(message + " Digging without knowing what is in it.", COLOR_ORANGE);
    if (!known){
        m_unsolved_in_a_row++;
        if (m_unsolved_in_a_row >= MAX_UNSOLVED_IN_A_ROW){
            env.log("No walls will be worked out any more in this run.", COLOR_RED);
        }
    }else if (++m_lost_in_a_row >= MAX_LOST_IN_A_ROW){
        m_lost_in_a_row = 0;
        m_predictor.forget_state();
    }
    pbf_press_button(context, BUTTON_A, 104ms, 256ms);
}
DigForecast UndergroundDigging::forecast_dig(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, WallTurn turn, bool or_stop
){
    DigForecast ret;
    ret.press = [this, &env, &context, turn, or_stop]{
        press_for_forecast(env, context, turn, or_stop);
    };
    ret.find_items = [this, &env](const MiningCells& cells, const MiningTile& cursor, int announced_items){
        std::vector<KnownItem> items = m_predictor.find_items(env.console, cells, cursor, announced_items);
        if (!items.empty()){
            env.current_stats<UndergroundDigging_Descriptor::Stats>().worked_out++;
            env.update_stats();
        }
        return items;
    };
    return ret;
}

void UndergroundDigging::dig_this_wall(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (!ShortDialogDetector().detect(underground_snapshot(env.console, context))){
        pbf_press_button(context, BUTTON_A, 104ms, 1500ms);
    }
    //  For the next walls the user can have gone to another tunnel.
    const WallTurn turn = m_predictor.knows_state() ? WallTurn::Unknown : WallTurn::FirstInArea;
    const std::optional<DigResult> result = dig_from_dialog(
        env.console, context, DIG_FOR, forecast_dig(env, context, turn, true)
    );
    if (!result){
        throw UserSetupError(
            env.console,
            "The game does not ask whether to dig. Stand in front of a sparkling wall to your left or right."
        );
    }
    count_dig(env, *result);
}

void UndergroundDigging::save(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (!save_in_underground(env.console, context)){
        env.current_stats<UndergroundDigging_Descriptor::Stats>().errors++;
        env.update_stats();
    }
}

void UndergroundDigging::start(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    bool in_tunnel = false;
    if (is_at_dig(underground_snapshot(env.console, context))){
        env.log("There is a wall on the screen. Finishing it first.");
        count_dig(env, dig_wall(env.console, context, DIG_FOR, DEFAULT_ANNOUNCED_ITEMS));
        in_tunnel = true;
    }else if (ShortDialogDetector().detect(underground_snapshot(env.console, context))){
        env.log("There is a dialog on the screen. Closing it first.");
        collect_dug_items(env.console, context);
        clear_dialog(env.console, context, BUTTON_B);
    }
    if (in_tunnel){
        home_to_south_door(env.console, context, run_timing());
    }else{
        enter_underground(env.console, context, EXPLORER_KIT, run_timing());
    }
}

RingTile UndergroundDigging::run_cycle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const RingTile& door
){
    UndergroundDigging_Descriptor::Stats& stats = env.current_stats<UndergroundDigging_Descriptor::Stats>();
    VideoStream& stream = env.console;
    const RunTiming timing = run_timing();

    const DoorwayBounce bounce = bounce_doorway(stream, context, door, timing);
    stats.battles += bounce.battles;
    env.update_stats();

    std::vector<RingTarget> targets = open_underground_map(stream, context);
    RingTile start = bounce.door;

    const auto is_side_wall = [](const RingTarget& target){ return target.tunnel == RingTunnel::EastVertical; };
    const bool work_out = WORK_OUT == WorkOut::InTunnel
        && (m_predictor.knows_state() || m_unsolved_in_a_row < MAX_UNSOLVED_IN_A_ROW);
    if (work_out){
        if (m_predictor.knows_state() && DIG_FOR == MiningGoal::ShardsOnly){
            //  The time for the other walls is better spent on new ones.
            std::erase_if(targets, [&](const RingTarget& target){ return !is_side_wall(target); });
        }
        if (std::any_of(targets.begin(), targets.end(), is_side_wall)){
            env.log("Through the whole tunnel first, for the Diglett in it.");
            start = far_end_of_ring(bounce.door);
            underground_run(context, time_ring_legs(plan_ring_legs(bounce.door, start), start, timing));
        }
    }
    if (targets.empty()){
        return bounce.door;
    }
    const RingRoute route = plan_ring_route(start, targets);
    WallTurn turn = WallTurn::FirstInArea;

    for (size_t c = 0; c < route.stops.size(); c++){
        const RingStop& stop = route.stops[c];
        env.log(
            "To dig spot " + std::to_string(c + 1) + " of " + std::to_string(route.stops.size()) +
            ", at " + std::to_string(stop.tile.x) + ", " + std::to_string(stop.tile.y) + "."
        );
        underground_run(context, time_ring_legs(stop.legs, stop.tile, timing));
        const bool dug = dig_at_stop(
            stream, context, stop, timing,
            [&](MapDirection facing){
                const bool side_wall = facing == MapDirection::East || facing == MapDirection::West;
                const std::optional<DigResult> result = dig_from_dialog(
                    stream, context, DIG_FOR,
                    work_out && side_wall ? forecast_dig(env, context, turn, false) : DigForecast()
                );
                if (result){
                    count_dig(env, *result);
                    turn = WallTurn::AfterDig;
                }
                return result.has_value();
            },
            [&]{
                flee_underground_battle(stream, context);
                stats.battles++;
                env.update_stats();
            }
        );
        if (!dug){
            stats.missed++;
            env.update_stats();
        }
    }
    size_t battles = 0;
    underground_run_to_door(stream, context, time_ring_legs(route.return_legs, route.return_door, timing), battles);
    stats.battles += battles;
    env.update_stats();
    return route.return_door;
}

void UndergroundDigging::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    UndergroundDigging_Descriptor::Stats& stats = env.current_stats<UndergroundDigging_Descriptor::Stats>();
    env.update_stats();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    m_unsolved_in_a_row = 0;
    m_lost_in_a_row = 0;
    BLINKS.reset();
    if (WORK_OUT == WorkOut::ThisWall){
        dig_this_wall(env, context);
        GO_HOME_WHEN_DONE.run_end_of_program(context);
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
        return;
    }

    start(env, context);

    RingTile door = RING_SOUTH_DOOR;
    size_t failures = 0;
    uint64_t digs_saved = 0;
    uint64_t shards_saved = 0;
    while (stats.cycles < CYCLES && (SLATES == 0 || stats.slates() < SLATES)){
        try{
            if (failures > 0){
                recover_in_underground(env.console, context, run_timing());
                door = RING_SOUTH_DOOR;
            }
            door = run_cycle(env, context, door);
            failures = 0;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            failures++;
            if (failures >= MAX_ERRORS_IN_A_ROW){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            continue;
        }
        stats.cycles++;
        env.update_stats();

        const uint64_t shards = stats.small_shards + stats.large_shards;
        if (SAVE_EVERY != 0 && stats.digs > digs_saved && (shards > shards_saved || stats.cycles % SAVE_EVERY == 0)){
            save(env, context);
            digs_saved = stats.digs;
            shards_saved = shards;
        }
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }

    if (SAVE_EVERY != 0 && stats.digs > digs_saved){
        save(env, context);
    }
    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}


}
}
}
