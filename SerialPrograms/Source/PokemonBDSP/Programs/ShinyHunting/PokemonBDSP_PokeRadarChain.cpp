/*  Poke Radar Chain
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <optional>
#include <set>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/DebugDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_EncounterStats.h"
#include "Pokemon/Pokemon_Notification.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_ItemWheelDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_SelectionArrow.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_EndBattleDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_StartBattleDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_WildNameReader.h"
#include "PokemonBDSP/Inference/ShinyDetection/PokemonBDSP_ShinyEncounterDetector.h"
#include "PokemonBDSP/Programs/PokemonBDSP_BasicCatcher.h"
#include "PokemonBDSP/Programs/PokemonBDSP_EncounterHandler.h"
#include "PokemonBDSP/Programs/PokemonBDSP_RunFromBattle.h"
#include "PokemonBDSP/Programs/RngManipulation/PokemonBDSP_FishingNavigation.h"
#include "PokemonBDSP/Resources/PokemonBDSP_NameDatabase.h"
#include "PokemonBDSP_PokeRadarChain.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//  The radar needs 50 steps. A step that turns the player around may not count.
const int CHARGE_STEPS = 56;

//  How long to look for patches, and from when it may stop earlier.
const double FILM_SECONDS = 5;
const double FILM_SECONDS_LEAST = 2;
const Milliseconds TIME_BETWEEN_PICTURES = 60ms;

//  From stepping into a patch until the battle shows its first message.
const Milliseconds WAIT_FOR_BATTLE = 8000ms;

//  "Do you want to use another one?"
const ImageFloatBox YES_NO_BOX(0.50, 0.55, 0.40, 0.25);

//  In a row.
const size_t MAX_UNREAD_NAMES = 5;
const size_t MAX_MISSED_PATCHES = 5;
const size_t MAX_QUIET_USES = 10;
const size_t MAX_UNKNOWN_BATTLES = 3;
const size_t MAX_BATTLE_MENUS = 10;
const uint16_t MAX_BALLS = 100;

//  How far the time per step may move away from the option, as a factor.
const double MAX_STEP_TIME_CHANGE = 1.6;

//  Each has a dozen pictures, which take a lot of space.
const size_t MAX_SAVED_USES = 20;
const size_t PICTURES_PER_USE = 12;


PokeRadarChain_Descriptor::PokeRadarChain_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:PokeRadarChain",
        STRING_POKEMON + " BDSP", "Pok\u00e9 Radar Chain",
        "",
        "Keep a Pok\u00e9 Radar chain going until a shiny patch shows. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokeRadarChain_Descriptor::Stats : public StatsTracker{
    Stats()
        : uses(m_stats["Radar Uses"])
        , patches(m_stats["Patches"])
        , battles(m_stats["Battles"])
        , sparkles(m_stats["Sparkles"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Radar Uses");
        m_display_order.emplace_back("Patches");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Sparkles");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    virtual std::string to_str(PrintMode mode) const override{
        const std::string str = StatsTracker::to_str(mode);
        //  It makes no sense to add these up over several runs, so they are not saved.
        if (mode == SAVE_TO_STATS_FILE || best_chain == 0){
            return str;
        }
        return "Chain: " + std::to_string(chain) + " - Best Chain: " + std::to_string(best_chain) + " - " + str;
    }
    void set_chain(uint64_t length){
        chain = length;
        best_chain = std::max<uint64_t>(best_chain, length);
    }

    std::atomic<uint64_t>& uses;
    std::atomic<uint64_t>& patches;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& sparkles;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;

private:
    std::atomic<uint64_t> chain{0};
    std::atomic<uint64_t> best_chain{0};
};
std::unique_ptr<StatsTracker> PokeRadarChain_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


struct PokeRadarChain::Chain{
    explicit Chain(PokeRadarChain_Descriptor::Stats& p_stats, Logger& logger)
        : stats(p_stats)
        , lead_tracker(logger)
    {}

    PokeRadarChain_Descriptor::Stats& stats;
    LeadingShinyTracker lead_tracker;
    EncounterFrequencies frequencies;

    TileGrid grid;
    GrassArea grass;            //  As seen from the player.
    VideoSnapshot origin;       //  What it looked like at that place.
    TileOffset walked;          //  Where the player must be now, seen from that place.
    WalkRoute route;            //  How it went there, if nothing came in between.
    double factor_across = 1;   //  Of the time per step.
    double factor_up_down = 1;

    RadarReading reading;       //  The last one, also seen from that place.
    PatchChoice choice;
    bool shaking = false;       //  The patches shake by themselves now, without using the radar.
    bool charged = true;        //  Enough steps since the last use of the radar.

    //  The names that the Pokemon of this chain can have. Empty if there is no chain.
    std::set<std::string> species;
    size_t length = 0;
    double strength = 0;        //  How much its patches shake.
    size_t strengths = 0;

    //  In a row.
    size_t unread_names = 0;
    size_t missed_patches = 0;
    size_t quiet_uses = 0;
    size_t unknown_battles = 0;

    std::vector<VideoSnapshot> pictures;
    size_t saved = 0;

    std::string result;         //  Why the program is done.
};


PokeRadarChain::~PokeRadarChain(){
    BATTLE.remove_listener(*this);
    SPECIES.remove_listener(*this);
}
PokeRadarChain::PokeRadarChain()
    : HOW_TO(
        "<b>How it finds the patches:</b>"
        "<br>This was made without a picture of shaking grass in the real game. It looks for grass tiles that "
        "move while everything else stands still, and walks to them. If it isn't sure, it does nothing. "
        "You can help: turn on \"Save Pictures\" below, and send us what it saves."
        "<br><b>Before you start:</b>"
        "<br>1. Register the Pok\u00e9 Radar. Get off the bike, and let no Pok\u00e9mon walk behind you."
        "<br>2. Stand in the middle of a big rectangle of tall grass, without people, flowers or water in it. "
        "Walk the last steps with the D-pad, so that you stand right on a tile."
        "<br>3. The first Pok\u00e9mon of your party must defeat the wild Pok\u00e9mon with its first move, and have "
        "enough PP for the whole chain. If it can evolve, give it an Everstone."
        "<br>4. Any other wild Pok\u00e9mon breaks the chain. A Repel keeps them away, but only those with a lower "
        "level than your first Pok\u00e9mon. Put a lot of one kind of Repel first in its pocket of the bag."
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , SPECIES(
        "<b>Pok\u00e9mon to Chain:</b><br>With a chosen Pok\u00e9mon, it runs away from all others until it meets that one.",
        {
            {Species::FirstMet, "first-met",    "The first one in each new chain."},
            {Species::Chosen,   "chosen",       "The one chosen below."},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Species::FirstMet
    )
    , CHOSEN_SPECIES(
        "<b>Chosen Pok\u00e9mon:</b>",
        ALL_POKEMON_NAMES(), LockMode::LOCK_WHILE_RUNNING, "starly"
    )
    , RADAR_DIRECTION(
        "<b>Pok\u00e9 Radar Shortcut:</b><br>Where the Pok\u00e9 Radar is on the wheel of registered items. "
        "Choose \"None\" if it is your only registered item."
    )
    , GRASS_LEFT(
        "<b>Grass to the Left:</b><br>How many tiles of tall grass there are to the left of you when you start.",
        LockMode::LOCK_WHILE_RUNNING, 4, 0, 40
    )
    , GRASS_RIGHT(
        "<b>Grass to the Right:</b><br>How many tiles of tall grass there are to the right of you.",
        LockMode::LOCK_WHILE_RUNNING, 4, 0, 40
    )
    , GRASS_UP(
        "<b>Grass Above:</b><br>How many tiles of tall grass there are above you on the screen.",
        LockMode::LOCK_WHILE_RUNNING, 4, 0, 40
    )
    , GRASS_DOWN(
        "<b>Grass Below:</b><br>How many tiles of tall grass there are below you on the screen. "
        "From 11 x 11 tiles on, patches at the edge of the grass are left alone.",
        LockMode::LOCK_WHILE_RUNNING, 4, 0, 40
    )
    , SMALLEST_DISTANCE(
        "<b>Smallest Distance:</b><br>Only walk to patches that are at least this many tiles away. "
        "The chain goes on more often with a patch at 4 tiles (83%) than at 3 tiles (73%).",
        LockMode::LOCK_WHILE_RUNNING, 4, 1, 4
    )
    , BATTLE(
        "<b>In Battle:</b><br>Catching gives a 10% better chance that the chain goes on, but it takes balls and longer.",
        {
            {Battle::FirstMove, "first-move",   "Defeat it with the first move."},
            {Battle::Catch,     "catch",        "Catch it."},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Battle::FirstMove
    )
    , BALL_SELECT(
        "<b>Ball Select:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "quick-ball"
    )
    , USE_REPEL(
        "<b>Use Repels:</b><br>Use the first item of the pocket with the Repels at the start, and another one when "
        "it wears off. The program stops when they run out.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , AT_SPARKLE(
        "<b>At a Sparkling Patch:</b><br>The Pok\u00e9mon in it should be shiny.",
        {
            {AtSparkle::StopInBattle,   "stop-battle",  "Walk into it, and stop in that battle."},
            {AtSparkle::CheckBattle,    "check",        "Walk into it, and only stop if that Pok\u00e9mon is shiny."},
            {AtSparkle::StopBefore,     "stop-before",  "Stop in front of it."},
        },
        LockMode::LOCK_WHILE_RUNNING,
        AtSparkle::StopInBattle
    )
    , CHAIN_LENGTH(
        "<b>Chain Length:</b><br>The chance of a shiny patch gets no better after a chain of 40.",
        LockMode::LOCK_WHILE_RUNNING, 40, 1, 9999
    )
    , AT_LENGTH(
        "<b>At That Length:</b><br>Using the radar without battles can't break the chain.",
        {
            {AtLength::KeepLooking,     "keep-looking",     "Only use the radar until a patch sparkles."},
            {AtLength::KeepBattling,    "keep-battling",    "Go on with battles."},
            {AtLength::Stop,            "stop",             "Stop the program."},
        },
        LockMode::LOCK_WHILE_RUNNING,
        AtLength::KeepLooking
    )
    , USE_SOUND_DETECTION(
        "<b>Use Sound Detection:</b><br>Use sound to improve shiny detection.<br>"
        "<b>Make sure you have correct audio input set.</b>",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , VIDEO_ON_SHINY(
        "<b>Video Capture:</b><br>Take a video of the encounter if it is shiny.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SAVE_PICTURES(
        "<b>Save Pictures:</b><br>Save what the program sees after using the radar, and what it makes of it, in the "
        "folder \"DebugDumps/PokemonBDSP/PokeRadar\". This is for the first 20 times, and takes up to 1 GB. "
        "Send it to us, so that we can make the program better.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_NONSHINY(
        "Non-Shiny Encounter",
        true, false,
        {"Notifs"},
        std::chrono::seconds(3600)
    )
    , NOTIFICATION_SHINY(
        "Shiny Encounter",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs", "Showcase"}
    )
    , NOTIFICATION_SPARKLE(
        "Sparkling Patch",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs"}
    )
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_NONSHINY,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_SPARKLE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
    )
    , START_DELAY(
        "<b>Time to Start Running:</b><br>Added to the time of the steps, each time the player starts to run.",
        LockMode::LOCK_WHILE_RUNNING,
        0ms, 1000ms, "110 ms"
    )
    , TIME_ACROSS(
        "<b>Time per Step to the Side:</b><br>The program corrects this by itself if the player stops too early or too late.",
        LockMode::LOCK_WHILE_RUNNING,
        50ms, 1000ms, "130 ms"
    )
    , TIME_UP_DOWN(
        "<b>Time per Step Up or Down:</b><br>The program corrects this by itself if the player stops too early or too late.",
        LockMode::LOCK_WHILE_RUNNING,
        50ms, 1000ms, "135 ms"
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(SPECIES);
    PA_ADD_OPTION(CHOSEN_SPECIES);
    PA_ADD_OPTION(RADAR_DIRECTION);
    PA_ADD_OPTION(GRASS_LEFT);
    PA_ADD_OPTION(GRASS_RIGHT);
    PA_ADD_OPTION(GRASS_UP);
    PA_ADD_OPTION(GRASS_DOWN);
    PA_ADD_OPTION(SMALLEST_DISTANCE);
    PA_ADD_OPTION(BATTLE);
    PA_ADD_OPTION(BALL_SELECT);
    PA_ADD_OPTION(USE_REPEL);
    PA_ADD_OPTION(CHAIN_LENGTH);
    PA_ADD_OPTION(AT_LENGTH);
    PA_ADD_OPTION(AT_SPARKLE);
    PA_ADD_OPTION(USE_SOUND_DETECTION);
    PA_ADD_OPTION(VIDEO_ON_SHINY);
    PA_ADD_OPTION(SAVE_PICTURES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(START_DELAY);
    PA_ADD_OPTION(TIME_ACROSS);
    PA_ADD_OPTION(TIME_UP_DOWN);

    PokeRadarChain::on_config_value_changed(this);
    SPECIES.add_listener(*this);
    BATTLE.add_listener(*this);
}
void PokeRadarChain::on_config_value_changed(void*){
    CHOSEN_SPECIES.set_visibility(
        SPECIES == Species::Chosen ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
    BALL_SELECT.set_visibility(
        BATTLE == Battle::Catch ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
}


void PokeRadarChain::break_chain(SingleSwitchProgramEnvironment& env, Chain& chain, const std::string& reason){
    if (chain.length > 0){
        env.log("The chain broke at " + std::to_string(chain.length) + ": " + reason, COLOR_ORANGE);
        env.console.overlay().add_log("The chain broke at " + std::to_string(chain.length), COLOR_ORANGE);
    }
    chain.length = 0;
    chain.strength = 0;
    chain.strengths = 0;
    chain.shaking = false;
    chain.species.clear();
    if (SPECIES == Species::Chosen){
        chain.species.insert(CHOSEN_SPECIES.slug());
    }
    chain.stats.set_chain(0);
    env.update_stats();
}


PokeRadarChain::Event PokeRadarChain::use_radar(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain
){
    const size_t TRIES = 3;
    for (size_t c = 0; c < TRIES; c++){
        std::string failure;
        if (RADAR_DIRECTION == ShortcutDirection::NONE){
            if (close_overworld_dialog(env.console, context)){
                pbf_press_button(context, BUTTON_PLUS, 160ms, 0ms);
                context.wait_for_all_requests();
            }else{
                failure = "could not close the dialogue box";
            }
        }else if (open_item_wheel(env, context, failure)){
            pbf_move_right_joystick(context, shortcut_joystick(RADAR_DIRECTION), 160ms, 0ms);
            context.wait_for_all_requests();
            ItemWheelWatcher wheel_closed(false);
            if (wait_until(env.console, context, 2000ms, {{wheel_closed}}) < 0){
                failure = "the item wheel stayed open";
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            }
        }
        if (failure.empty()){
            chain.charged = false;
            chain.stats.uses++;
            env.update_stats();
            return Event::Nothing;
        }

        env.log("The radar was not used: " + failure + ".", COLOR_ORANGE);
        chain.stats.errors++;
        env.update_stats();

        //  Maybe a battle started after the last step.
        BattleMenuWatcher battle_menu(BattleType::STANDARD);
        if (wait_until(env.console, context, 5000ms, {{battle_menu}}) == 0){
            return Event::Menu;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Could not use the Pok\u00e9 Radar. Check the option Pok\u00e9 Radar Shortcut.",
        env.console
    );
}


void PokeRadarChain::learn_step_time(SingleSwitchProgramEnvironment& env, Chain& chain, TileOffset walked){
    const WalkedShare share = walked_share(chain.route, walked);
    chain.route.clear();
    auto learn = [&](double& factor, double part, const char* direction){
        if (part <= 0 || part == 1){
            return;
        }
        //  Half of the difference: the last step is only done in part.
        factor = std::clamp(factor * (1 + 1 / part) / 2, 1 / MAX_STEP_TIME_CHANGE, MAX_STEP_TIME_CHANGE);
        env.log(
            std::string("The time per step ") + direction + " is now x" + tostr_fixed(factor, 2) + ".",
            COLOR_ORANGE
        );
    };
    learn(chain.factor_across, share.across, "to the side");
    learn(chain.factor_up_down, share.up_down, "up or down");
}


void PokeRadarChain::find_place(SingleSwitchProgramEnvironment& env, Chain& chain, const VideoSnapshot& screen){
    if (!screen){
        return;
    }
    if (chain.origin){
        TileOffset walked = chain.walked;
        const std::optional<TileOffset> measured = measure_walk(chain.origin, screen, chain.grid);
        if (measured && !(*measured == walked)){
            env.log("The player went " + measured->to_string() + ", and not " + walked.to_string() + ".", COLOR_ORANGE);
            walked = *measured;
            learn_step_time(env, chain, walked);
        }
        chain.grass = chain.grass.moved(walked);
        chain.reading = chain.reading.moved(walked);
    }
    chain.origin = screen;
    chain.walked = TileOffset();
    chain.route.clear();
}


PokeRadarChain::Event PokeRadarChain::film(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain
){
    context.wait_for_all_requests();

    RadarPatchesReader reader(chain.grid);
    StartBattleDetector battle_dialog(env.console.overlay());
    BattleMenuDetector battle_menu(BattleType::STANDARD);
    ShortDialogDetector message;

    VideoSnapshot last;
    WallClock first_time = WallClock::min();
    std::vector<VideoSnapshot> pictures;
    size_t frames = 0;
    size_t messages = 0;
    double next_read = FILM_SECONDS_LEAST;
    bool placed = false;

    const WallClock deadline = current_time() + 15000ms;
    while (current_time() < deadline){
        const VideoSnapshot frame = env.console.video().snapshot();
        if (!frame || frame.timestamp == last.timestamp){
            context.wait_for(10ms);
            continue;
        }
        last = frame;

        if (battle_dialog.detect(frame)){
            return Event::Battle;
        }
        if (battle_menu.detect(frame)){
            return Event::Menu;
        }
        messages = message.detect(frame) ? messages + 1 : 0;
        if (messages >= 5){
            return Event::Message;
        }
        if (messages > 0 || ItemWheelDetector::wheel_shown(frame)){
            context.wait_for(TIME_BETWEEN_PICTURES);
            continue;
        }

        if (first_time == WallClock::min()){
            first_time = frame.timestamp;
        }
        const double seconds = std::chrono::duration<double>(frame.timestamp - first_time).count();
        reader.add_frame(frame, seconds);
        if (SAVE_PICTURES && chain.saved < MAX_SAVED_USES && frames % 6 == 0 && pictures.size() < PICTURES_PER_USE){
            pictures.emplace_back(frame);
        }
        frames++;

        if (seconds >= next_read || seconds >= FILM_SECONDS){
            if (!placed){
                find_place(env, chain, frame);
                placed = true;
            }
            chain.reading = reader.read(chain.grass);
            if (seconds >= FILM_SECONDS || (!chain.reading.patches.empty() && chain.reading.settled)){
                break;
            }
            next_read = seconds + 0.5;
        }
        context.wait_for(TIME_BETWEEN_PICTURES);
    }
    if (!placed){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Could not see the grass after using the Pok\u00e9 Radar.",
            env.console
        );
    }
    chain.origin = last;
    chain.pictures = std::move(pictures);
    env.log(chain.reading.to_string(), chain.reading.patches.empty() ? COLOR_ORANGE : COLOR_BLUE);
    env.log("Grass around the player: " + chain.grass.to_string());
    return Event::Nothing;
}


void PokeRadarChain::save_pictures(SingleSwitchProgramEnvironment& env, Chain& chain){
    if (chain.pictures.empty()){
        return;
    }
    chain.saved++;
    const std::string folder = "PokemonBDSP/PokeRadar";
    const std::string name = "use" + std::to_string(chain.saved);

    for (size_t c = 0; c < chain.pictures.size(); c++){
        dump_debug_image(env.logger(), folder, name + "-picture" + std::to_string(c + 1), chain.pictures[c]);
    }

    //  What it made of it: all tiles that were looked at, and the patches on top.
    ImageRGB32 drawn = chain.pictures.back()->copy();
    std::string motions;
    for (int dy = -RADAR_REACH; dy <= RADAR_REACH; dy++){
        for (int dx = -RADAR_REACH; dx <= RADAR_REACH; dx++){
            const TileOffset tile{dx, dy};
            const double motion = chain.reading.motion_at(tile);
            motions += (dx == -RADAR_REACH ? "" : "\t") + (motion < 0 ? "-" : tostr_fixed(motion, 2));
            if (motion >= 0){
                draw_box(drawn, floatbox_to_pixelbox(drawn.width(), drawn.height(), chain.grid.box(tile)), 0xff404040, 1);
            }
        }
        motions += "\n";
    }
    for (const RadarPatch& patch : chain.reading.patches){
        const bool chosen = chain.choice.found && chain.choice.patch.tile == patch.tile;
        draw_box(
            drawn, floatbox_to_pixelbox(drawn.width(), drawn.height(), chain.grid.box(patch.tile)),
            chosen ? 0xffff0000 : 0xffffff00, 5
        );
    }
    const std::string picture = dump_debug_image(env.logger(), folder, name + "-decision", drawn);

    const std::string text =
        "Read: " + chain.reading.to_string()
        + "\nDecision: " + chain.choice.reason
        + "\nChain: " + std::to_string(chain.length)
        + "\nTiles: " + chain.grid.to_string()
        + "\nGrass: " + chain.grass.to_string()
        + "\nMovement per tile (1 or more is a patch):\n" + motions;
    try{
        string_to_file(picture.substr(0, picture.size() - 4) + ".txt", text);
    }catch (FileException& e){
        env.log("Could not save the decision: " + e.message(), COLOR_ORANGE);
    }
    chain.pictures.clear();
}


PokeRadarChain::Event PokeRadarChain::walk(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain,
    const WalkRoute& route, Milliseconds wait
){
    const double time_across = (double)TIME_ACROSS.get().count() * chain.factor_across;
    const double time_up_down = (double)TIME_UP_DOWN.get().count() * chain.factor_up_down;

    context.wait_for_all_requests();
    StartBattleDetector start_battle(env.console.overlay());
    BattleMenuWatcher battle_menu(BattleType::STANDARD);
    ShortDialogWatcher message;
    const int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            for (const TileOffset& leg : route){
                const bool across = leg.dx != 0;
                const DpadPosition direction = across
                    ? leg.dx > 0 ? DPAD_RIGHT : DPAD_LEFT
                    : leg.dy > 0 ? DPAD_DOWN : DPAD_UP;
                const Milliseconds time = START_DELAY.get() + Milliseconds(
                    (int64_t)(std::abs(leg.dx + leg.dy) * (across ? time_across : time_up_down))
                );
                //  The D-pad keeps the player on the tiles, and B runs.
                ssf_press_button(context, BUTTON_B, 0ms, time, 0ms);
                pbf_press_dpad(context, direction, time, 250ms);
            }
            pbf_wait(context, wait);
        },
        {
            {start_battle},
            {battle_menu},
            {message},
        }
    );
    chain.route.clear();
    switch (ret){
    case 0:     return Event::Battle;
    case 1:     return Event::Menu;
    case 2:     return Event::Message;
    default:
        chain.route = route;
        return Event::Nothing;
    }
}


PokeRadarChain::Event PokeRadarChain::walk_to_patch(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain
){
    const TileOffset target = chain.choice.patch.tile;
    WalkRoute route = chain.choice.route;

    VideoOverlaySet overlays(env.console.overlay());
    for (const RadarPatch& patch : chain.reading.patches){
        overlays.add(patch.tile == target ? COLOR_GREEN : COLOR_YELLOW, chain.grid.box(patch.tile));
    }

    const size_t TRIES = 3;
    for (size_t c = 0; c < TRIES; c++){
        chain.walked = target;
        const Event event = walk(env, context, chain, route, WAIT_FOR_BATTLE);
        overlays.clear();
        if (event == Event::Battle || event == Event::Menu){
            return event;
        }
        if (event == Event::Message){
            handle_message(env, context, chain);
            if (!chain.result.empty()){
                return Event::Nothing;
            }
        }

        //  No battle. See where the player ended up.
        context.wait_for_all_requests();
        const std::optional<TileOffset> place = measure_walk(
            chain.origin, env.console.video().snapshot(), chain.grid
        );
        if (!place){
            env.log("No battle, and it is not clear where the player is.", COLOR_ORANGE);
            break;
        }
        chain.walked = *place;
        if (c == 0){
            learn_step_time(env, chain, *place);
        }
        chain.route.clear();
        if (*place == target){
            env.log("The player stands where the patch was, without a battle.", COLOR_ORANGE);
            break;
        }
        const std::optional<WalkRoute> rest = find_route(chain.reading, chain.grass, *place, target);
        if (!rest){
            env.log("The player ended " + place->to_string() + ", with no way to the patch.", COLOR_ORANGE);
            break;
        }
        route = *rest;
        env.log(
            "The player ended " + place->to_string() + ". Still to go: " + route_to_string(route) + ".",
            COLOR_ORANGE
        );
    }
    return Event::Nothing;
}


void PokeRadarChain::charge(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain){
    context.wait_for_all_requests();
    save_pictures(env, chain);

    //  Start again if a Repel wears off on the way.
    const size_t TRIES = 3;
    for (size_t c = 0; c < TRIES && chain.result.empty(); c++){
        //  The patches are still there, so it has to be clear where the player is.
        context.wait_for_all_requests();
        find_place(env, chain, env.console.video().snapshot());

        const std::optional<Shuffle> shuffle = choose_shuffle(chain.reading, chain.grass, CHARGE_STEPS);
        if (!shuffle){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "There is no room to walk back and forth in the grass. "
                "Check how many tiles of grass there are around you.",
                env.console
            );
        }
        env.log(
            "Charging the radar: " + std::to_string(shuffle->passes) + " times back and forth, "
            + shuffle->side.to_string() + ".", COLOR_BLUE
        );
        const WalkRoute route = shuffle->route();
        chain.walked = route_end(route);
        const Event event = walk(env, context, chain, route, 1000ms);
        switch (event){
        case Event::Nothing:
            chain.charged = true;
            return;
        case Event::Message:
            handle_message(env, context, chain);
            break;
        case Event::Battle:
        case Event::Menu:
            handle_battle(env, context, chain, event, nullptr);
            break;
        }
    }
}


void PokeRadarChain::handle_message(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain){
    //  "The Repel wore off", and then whether to use another one. That question only comes if there
    //  is another one.
    for (size_t c = 0; c < 3; c++){
        context.wait_for_all_requests();
        SelectionArrowFinder question(env.console.overlay(), YES_NO_BOX, COLOR_YELLOW);
        if (wait_until(env.console, context, 1500ms, {{question}}) == 0){
            env.log(USE_REPEL ? "Using another Repel." : "The Repel wore off.", COLOR_BLUE);
            pbf_press_button(context, USE_REPEL ? BUTTON_ZL : BUTTON_B, 160ms, 1500ms);
            close_overworld_dialog(env.console, context);
            return;
        }
        ShortDialogDetector dialog;
        const VideoSnapshot screen = env.console.video().snapshot();
        if (screen && !dialog.detect(screen)){
            break;
        }
        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
    }
    close_overworld_dialog(env.console, context);
    if (USE_REPEL){
        chain.result = "The Repels ran out. The chain was " + std::to_string(chain.length) + " long.";
        env.log(chain.result, COLOR_RED);
    }
}


void PokeRadarChain::finish_battle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool attack
){
    size_t menus = 0;
    size_t learned_moves = 0;
    while (true){
        context.wait_for_all_requests();
        BattleMenuWatcher battle_menu(BattleType::STANDARD);
        EndBattleWatcher end_battle;
        SelectionArrowFinder learn_move(env.console.overlay(), {0.50, 0.62, 0.40, 0.18}, COLOR_YELLOW);
        SelectionArrowFinder own_fainted(env.console.overlay(), {0.18, 0.64, 0.46, 0.3}, COLOR_YELLOW);
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& context){
                //  This also stops an evolution.
                pbf_mash_button(context, BUTTON_B, 120000ms);
            },
            {
                {end_battle},
                {battle_menu},
                {learn_move},
                {own_fainted},
            }
        );
        switch (ret){
        case 0:
            env.log("The battle is over.", COLOR_BLUE);
            return;
        case 1:
            menus++;
            if (!attack || menus > MAX_BATTLE_MENUS){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    attack ? "The battle does not end. Is the first move out of PP?" : "The battle does not end.",
                    env.console
                );
            }
            env.log("Using the first move.", COLOR_BLUE);
            pbf_press_button(context, BUTTON_ZL, 160ms, 1000ms);
            pbf_press_button(context, BUTTON_ZL, 160ms, 1000ms);
            break;
        case 2:
            learned_moves++;
            if (learned_moves > 20){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Could not skip learning a move.",
                    env.console
                );
            }
            env.log("Not learning a new move.", COLOR_BLUE);
            pbf_move_right_joystick(context, {0, -1}, 160ms, 840ms);
            pbf_press_button(context, BUTTON_ZL, 160ms, 840ms);
            break;
        case 3:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Your " + STRING_POKEMON + " fainted.",
                env.console
            );
        default:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The battle did not end within 2 minutes.",
                env.console
            );
        }
    }
}


void PokeRadarChain::catch_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const CatchResults results = throw_balls(env.console, context, LANGUAGE, BALL_SELECT.slug(), MAX_BALLS);
    switch (results.result){
    case CatchResult::POKEMON_CAUGHT:
    case CatchResult::POKEMON_FAINTED:
        //  It returns this for both.
        break;
    case CatchResult::OUT_OF_BALLS:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT, "There are no more of the chosen balls.", env.console
        );
    case CatchResult::OWN_FAINTED:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT, "Your " + STRING_POKEMON + " fainted.", env.console
        );
    default:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, "Could not catch the wild " + STRING_POKEMON + ".", env.console
        );
    }
    finish_battle(env, context, false);
}


void PokeRadarChain::run_away(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain){
    const size_t TRIES = 3;
    for (size_t c = 0; c < TRIES; c++){
        pbf_press_dpad(context, DPAD_UP, 160ms, 0ms);
        context.wait_for_all_requests();
        if (run_from_battle(env.console, context, 10000ms)){
            return;
        }

        //  It did not get away. Wait for the next turn.
        chain.stats.errors++;
        env.update_stats();
        BattleMenuWatcher battle_menu(BattleType::STANDARD);
        if (wait_until(env.console, context, 30s, {{battle_menu}}) < 0){
            env.log("There is no battle menu, so the battle is over.", COLOR_ORANGE);
            return;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Could not run away from the battle.",
        env.console
    );
}


void PokeRadarChain::handle_battle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain,
    Event event, const RadarPatch* patch
){
    PokeRadarChain_Descriptor::Stats& stats = chain.stats;
    chain.shaking = false;

    DoublesShinyDetection wild;
    ShinyDetectionResult own;
    if (event == Event::Battle){
        env.console.overlay().add_log("Battle started", COLOR_GREEN);
        detect_shiny_battle(
            env, env.console, context,
            wild, own,
            NOTIFICATION_ERROR_RECOVERABLE,
            WILD_POKEMON,
            std::chrono::seconds(30),
            USE_SOUND_DETECTION
        );
    }else{
        env.log("This battle began unseen, so there was no look for a shiny.", COLOR_ORANGE);
    }

    context.wait_for_all_requests();
    context.wait_for(100ms);
    const VideoSnapshot screen = env.console.video().snapshot();

    if (wild.shiny_type == ShinyType::UNKNOWN){
        stats.errors++;
        env.update_stats();
        BattleMenuDetector battle_menu(BattleType::STANDARD);
        if (!screen || !battle_menu.detect(screen)){
            chain.unknown_battles++;
            if (chain.unknown_battles >= MAX_UNKNOWN_BATTLES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    std::to_string(MAX_UNKNOWN_BATTLES) + " battles in a row did not get to the battle menu.",
                    env.console
                );
            }
            env.log("There is no battle menu.", COLOR_ORANGE);
            return;
        }
    }
    chain.unknown_battles = 0;
    save_pictures(env, chain);

    const bool shiny = is_likely_shiny(wild.shiny_type);
    const std::set<std::string> names = WildNameReader(env.logger(), LANGUAGE).read(screen);

    stats.battles++;
    if (shiny){
        stats.shinies++;
    }
    if (names.empty()){
        chain.unread_names++;
        env.log("Could not read the name of the wild " + STRING_POKEMON + ".", COLOR_ORANGE);
    }else{
        chain.unread_names = 0;
        chain.frequencies += names;
        env.log(chain.frequencies.dump_sorted_map("Encounter Stats:\n"));
    }
    env.update_stats();

    send_encounter_notification(
        env,
        NOTIFICATION_NONSHINY, NOTIFICATION_SHINY,
        true, shiny,
        {{names, wild.shiny_type}}, wild.alpha,
        wild.get_best_screenshot(),
        &chain.frequencies
    );

    const std::string at_length = " at a chain of " + std::to_string(chain.length) + ".";
    if (shiny){
        chain.result = "Found a shiny" + at_length;
        env.log(chain.result, COLOR_BLUE);
        if (VIDEO_ON_SHINY){
            take_video(context);
            context.wait_for_all_requests();
        }
        return;
    }
    if (patch != nullptr && patch->sparkle){
        if (AT_SPARKLE == AtSparkle::StopInBattle || wild.shiny_type == ShinyType::UNKNOWN){
            chain.result = "This patch sparkled" + at_length + " Look yourself whether the "
                + STRING_POKEMON + " is shiny.";
            env.log(chain.result, COLOR_BLUE);
            return;
        }
        env.log("The patch sparkled, but this " + STRING_POKEMON + " is not shiny.", COLOR_ORANGE);
    }
    if (chain.unread_names >= MAX_UNREAD_NAMES){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The names of " + std::to_string(MAX_UNREAD_NAMES) + " wild " + STRING_POKEMON
            + " in a row could not be read. Check the option Game Language.",
            env.console
        );
    }
    chain.lead_tracker.report_result(own.shiny_type);

    //  An unread name counts as the same Pokemon: the next patches will tell.
    const bool same = names.empty() || chain.species.empty() || std::any_of(
        names.begin(), names.end(),
        [&](const std::string& name){ return chain.species.contains(name); }
    );
    if (patch == nullptr || !same){
        break_chain(
            env, chain,
            patch == nullptr ? "a battle outside of the patches." : "another " + STRING_POKEMON + "."
        );
        env.log("Running away.", COLOR_BLUE);
        run_away(env, context, chain);
        return;
    }

    if (BATTLE == Battle::Catch){
        catch_pokemon(env, context);
    }else{
        finish_battle(env, context, true);
    }

    if (chain.species.empty()){
        chain.species = names;
    }
    if (!patch->sparkle){
        chain.strengths++;
        chain.strength += (patch->strength - chain.strength) / (double)chain.strengths;
    }
    chain.length++;
    chain.shaking = true;
    stats.set_chain(chain.length);
    env.update_stats();
    env.log("The chain is " + std::to_string(chain.length) + " long.", COLOR_GREEN);
    env.console.overlay().add_log("Chain: " + std::to_string(chain.length), COLOR_GREEN);
    if (chain.length >= CHAIN_LENGTH && AT_LENGTH == AtLength::Stop){
        chain.result = "The chain is " + std::to_string(chain.length) + " long.";
    }
}


void PokeRadarChain::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    OverlayLogTextScope overlay_log_text_scope(env.console.overlay());
    PokeRadarChain_Descriptor::Stats& stats = env.current_stats<PokeRadarChain_Descriptor::Stats>();
    env.update_stats();

    require_player(env.console, context, BUTTON_B);
    if (!close_overworld_dialog(env.console, context)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT, "Close the dialogue box first.", env.console
        );
    }

    Chain chain(stats, env.console);
    chain.grass = {GRASS_LEFT, GRASS_RIGHT, GRASS_UP, GRASS_DOWN};
    break_chain(env, chain, "");

    if (USE_REPEL){
        env.log("Using a Repel.", COLOR_BLUE);
        if (!use_first_bag_item(env.console, context, BagPocket::OtherItems)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT, "Could not use a Repel from the bag.", env.console
            );
        }
        pbf_wait(context, 500ms);
    }

    context.wait_for_all_requests();
    const VideoSnapshot start = env.console.video().snapshot();
    if (start){
        chain.grid = measure_tile_grid(start, chain.grass);
        chain.origin = start;
    }
    env.log("Tiles: " + chain.grid.to_string(), COLOR_BLUE);
    if (!chain.grid.measured){
        env.log("Could not measure the grass, so the usual size of the tiles is used.", COLOR_ORANGE);
    }

    while (chain.result.empty()){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        const bool by_itself = chain.shaking;
        chain.shaking = false;
        if (!by_itself && !chain.charged){
            charge(env, context, chain);
            continue;
        }
        Event event = by_itself ? Event::Nothing : use_radar(env, context, chain);
        if (event == Event::Nothing){
            event = film(env, context, chain);
        }
        if (event == Event::Battle || event == Event::Menu){
            handle_battle(env, context, chain, event, nullptr);
            continue;
        }
        if (event == Event::Message){
            //  Most likely, the radar is not charged yet after all.
            env.log("The game shows a message instead of patches.", COLOR_ORANGE);
            close_overworld_dialog(env.console, context);
            chain.quiet_uses++;
            chain.choice = PatchChoice();
        }else{
            chain.choice = choose_patch(chain.reading, chain.grass, SMALLEST_DISTANCE, chain.strength);
            env.log(chain.choice.reason);
            stats.patches += chain.reading.patches.size();
            chain.quiet_uses = chain.reading.patches.empty() && !by_itself ? chain.quiet_uses + 1 : 0;

            //  Only when it is sure that nothing moved.
            const bool nothing = chain.reading.patches.empty() && chain.reading.note.empty() && std::all_of(
                chain.reading.motion.begin(), chain.reading.motion.end(),
                [](double motion){ return motion < 0.5; }
            );
            if (by_itself && nothing){
                break_chain(env, chain, "no patches after the battle.");
            }
            env.update_stats();
        }
        if (chain.quiet_uses >= MAX_QUIET_USES){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "No shaking patches " + std::to_string(MAX_QUIET_USES) + " times in a row. "
                "Check how many tiles of grass there are around you. "
                "If you do see patches, turn on Save Pictures and send us what it saves.",
                env.console
            );
        }

        const bool sparkle = chain.choice.found && chain.choice.patch.sparkle;
        if (sparkle){
            stats.sparkles++;
            env.update_stats();
            env.log("This patch sparkles!", COLOR_GREEN);
            env.console.overlay().add_log("This patch sparkles!", COLOR_GREEN);
            send_program_notification(
                env, NOTIFICATION_SPARKLE,
                COLOR_GREEN,
                "A patch sparkles!",
                {
                    {"Where:", chain.choice.patch.tile.to_string()},
                    {"Chain:", std::to_string(chain.length)},
                },
                "",
                chain.origin
            );
            if (AT_SPARKLE == AtSparkle::StopBefore){
                chain.result = "A patch sparkles: " + chain.choice.patch.tile.to_string() + " of you.";
                continue;
            }
        }

        const bool only_look = chain.length >= CHAIN_LENGTH && AT_LENGTH == AtLength::KeepLooking;
        if (chain.choice.found && (sparkle || !only_look)){
            const RadarPatch patch = chain.choice.patch;
            event = walk_to_patch(env, context, chain);
            if (event == Event::Battle || event == Event::Menu){
                chain.missed_patches = 0;
                handle_battle(env, context, chain, event, &patch);
                continue;
            }
            if (!chain.result.empty()){
                continue;
            }
            chain.missed_patches++;
            stats.errors++;
            env.update_stats();
            if (chain.missed_patches >= MAX_MISSED_PATCHES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Walked to " + std::to_string(MAX_MISSED_PATCHES) + " patches in a row without a battle. "
                    "Check the times per step in the advanced options. "
                    "To help us, turn on Save Pictures and send us what it saves.",
                    env.console
                );
            }
        }
    }

    context.wait_for_all_requests();
    save_pictures(env, chain);
    env.log(chain.result, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, chain.result);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
