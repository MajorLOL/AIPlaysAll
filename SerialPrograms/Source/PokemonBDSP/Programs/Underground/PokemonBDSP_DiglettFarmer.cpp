/*  Diglett Farmer
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_DiglettMeter.h"
#include "PokemonBDSP_UndergroundNavigation.h"
#include "PokemonBDSP_DiglettFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//  A Dugtrio counts for 3.
const int LARGEST_STEP = 3;
//  More than this between two looks at the counter is probably read wrong.
const int LARGEST_RISE = 2 * LARGEST_STEP;

const size_t MAX_ERRORS_IN_A_ROW = 3;


DiglettCounter::DiglettCounter(int stop_at)
    : m_stop_at(stop_at)
{}
bool DiglettCounter::is_close() const{
    return m_count >= 0 && m_count + LARGEST_STEP >= m_stop_at;
}
DiglettCounter::Change DiglettCounter::update(int count){
    const bool expected = m_count >= 0 && count >= m_count && count <= m_count + LARGEST_RISE;
    if (!expected){
        const bool confirmed = m_doubtful && count >= *m_doubtful && count <= *m_doubtful + LARGEST_RISE;
        if (!confirmed){
            m_doubtful = count;
            return Change::None;
        }
    }
    m_doubtful = std::nullopt;

    const int before = m_count;
    const bool was_close = is_close();
    m_count = count;
    if (count >= DIGLETT_METER_FULL || (count < before && was_close)){
        return Change::Passed;
    }
    if (count >= m_stop_at){
        return Change::Reached;
    }
    if (before < 0 || count == before){
        return Change::None;
    }
    return count > before ? Change::Rose : Change::Dropped;
}



DiglettFarmer_Descriptor::DiglettFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:DiglettFarmer",
        STRING_POKEMON + " BDSP", "Diglett Farmer",
        "",
        "Collect Diglett in the Grand Underground until the counter is nearly full, so that you can start the bonus "
        "yourself. Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct DiglettFarmer_Descriptor::Stats : public StatsTracker{
    Stats()
        : counter(m_stats["Counter"])
        , laps(m_stats["Laps"])
        , doorways(m_stats["Doorways"])
        , unreadable(m_stats["Not Read"])
        , battles(m_stats["Battles"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Counter");
        m_display_order.emplace_back("Laps");
        m_display_order.emplace_back("Doorways");
        m_display_order.emplace_back("Not Read", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& counter;
    std::atomic<uint64_t>& laps;
    std::atomic<uint64_t>& doorways;
    std::atomic<uint64_t>& unreadable;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> DiglettFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


DiglettFarmer::DiglettFarmer()
    : HOW_TO(
        "<b>How it works:</b><br>The program runs up and down the right half of the tunnel around the Grassland Cave, in "
        "the middle of the Grand Underground, and touches the Diglett on the way. At each end it goes in and out of the "
        "cave, which makes new ones appear. It reads the counter below the small map (such as 12/40) and stops when it is "
        "nearly full. Then go where you want to hunt and touch the last Diglett yourself: the bonus lasts about 4 minutes."
        "<br><b>How to start:</b><br>In Oreburgh City, use the Explorer Kit and choose to play alone. Start the program "
        "where you arrive. Or stand anywhere in the right half of that tunnel."
        "<br><b>Good to know:</b><br>That the counter keeps its number when you go in and out of a cave is only what "
        "guides suggest. If it drops there, the program stays in the tunnel from then on. A Dugtrio counts for 3, so the "
        "counter can jump past your number. Leaving the Grand Underground sets it back to 0."
    )
    , STOP_AT(
        "<b>Stop at:</b><br>With a lower number there is less chance that a Dugtrio, which counts for 3, starts the bonus too early.",
        LockMode::LOCK_WHILE_RUNNING,
        39, 1, 39
    )
    , PATIENCE(
        "<b>Stop when the counter does not go up for this many minutes:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        15, 2, 600
    )
    , EXPLORER_KIT(
        "<b>Explorer Kit Shortcut:</b><br>Only needed to start above ground: the program then flies to Oreburgh City and "
        "uses the Explorer Kit. Set this to \"None\" to start in the Grand Underground."
    )
    , RUN_TIME(
        "<b>Running Time (%):</b><br>Raise this if the player turns before the end of a tunnel.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 50, 200
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(STOP_AT);
    PA_ADD_OPTION(PATIENCE);
    PA_ADD_OPTION(EXPLORER_KIT);
    PA_ADD_OPTION(RUN_TIME);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



//  From doorway to doorway, looking at the counter all the time.
class DiglettFarmer::Walk{
public:
    Walk(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const RunTiming& timing, int stop_at, std::chrono::minutes patience
    )
        : m_env(env)
        , m_context(context)
        , m_stats(env.current_stats<DiglettFarmer_Descriptor::Stats>())
        , m_timing(timing)
        , m_patience(patience)
        , m_counter(stop_at)
        , m_last_rise(current_time())
    {}

    //  Empty while it goes on. Then: why it stopped.
    const std::string& result() const{ return m_result; }

    void look(){
        const std::optional<int> count = read_diglett_meter(
            m_env.console, underground_snapshot(m_env.console, m_context)
        );
        if (!count){
            m_stats.unreadable++;
            m_env.update_stats();
            m_unread_in_a_row++;
            if (m_unread_in_a_row < 10){
                return;
            }
            if (m_counter.is_close()){
                m_result = "The counter can't be read any more. It was at " + std::to_string(m_counter.count()) +
                    ": the bonus has probably started.";
                return;
            }
            m_unread_in_a_row = 0;
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The Diglett counter below the small map can't be read.",
                m_env.console
            );
        }
        m_unread_in_a_row = 0;

        const int before = m_counter.count();
        const DiglettCounter::Change change = m_counter.update(*count);
        const int after = m_counter.count();
        if (after > m_best){
            m_best = after;
            m_last_rise = current_time();
        }
        if (after != before){
            m_env.console.log("Diglett counter: " + std::to_string(after) + "/40", COLOR_BLUE);
            m_stats.counter = (uint64_t)std::max(0, after);
            m_env.update_stats();
        }
        switch (change){
        case DiglettCounter::Change::None:
        case DiglettCounter::Change::Rose:
            break;
        case DiglettCounter::Change::Dropped:
            if (m_after_doorway && m_use_doorways){
                m_env.console.log(
                    "The counter dropped after going in and out of the cave. Staying in the tunnel from now on.",
                    COLOR_RED
                );
                m_use_doorways = false;
                m_best = after;
                m_last_rise = current_time();
            }
            break;
        case DiglettCounter::Change::Reached:
            m_result = "The counter is at " + std::to_string(after) + "/40.";
            return;
        case DiglettCounter::Change::Passed:
            m_result = "The counter went past your number or started again: the bonus has probably started.";
            return;
        }
        if (after != before){
            m_after_doorway = false;
        }
        if (current_time() - m_last_rise > m_patience){
            m_result = "The counter did not go up for " + std::to_string(m_patience.count()) +
                " minutes. It is at " + std::to_string(std::max(0, after)) + "/40.";
        }
    }

    //  From the south doorway to the north doorway, or back. "lane" is 0 to 2: how far from the
    //  outer wall.
    void lap(bool to_north, int lane){
        const MapDirection first_wall = to_north ? MapDirection::South : MapDirection::North;
        const MapDirection last_wall = opposite(first_wall);

        keep_off_wall(first_wall, lane);
        run(MapDirection::East, 6000);
        keep_off_wall(MapDirection::East, lane);
        run(last_wall, 11500);
        bool was_inside = false;
        if (m_use_doorways){
            keep_off_wall(last_wall, lane);
            was_inside = run(MapDirection::West, 6500);
        }else{
            //  Along the outer wall, and not all the way: that could lead into the cave.
            keep_off_wall(last_wall, 0);
            run(MapDirection::West, (int)RunTiming().run(MapDirection::West, 11 - lane).count());
        }
        if (!m_result.empty()){
            return;
        }

        const RingTile door = to_north ? RING_NORTH_DOOR : RING_SOUTH_DOOR;
        m_missed_door = false;
        if (m_use_doorways && !was_inside){
            //  Along the outer wall, in case the way was blocked.
            underground_run(m_context, last_wall, 900ms);
            const DoorwayBounce bounce = bounce_doorway(m_env.console, m_context, door, m_timing);
            m_stats.doorways++;
            m_stats.battles += bounce.battles;
            m_missed_door = bounce.door != door;
            m_after_doorway = true;
        }
        m_stats.laps++;
        m_env.update_stats();
        look();
    }

    //  The last lap ended at the south doorway after all.
    bool missed_door() const{ return m_missed_door; }

private:
    void keep_off_wall(MapDirection wall, int tiles){
        if (!m_result.empty()){
            return;
        }
        underground_run(m_context, wall, 900ms);
        if (tiles > 0){
            underground_run(m_context, opposite(wall), m_timing.run(wall, tiles));
        }
    }

    //  In parts, to look at the counter in between. Shorter ones when it is nearly there.
    //  Returns true if the way led into the Hideaway, and back.
    bool run(MapDirection direction, int hold){
        bool was_inside = false;
        int left = hold * m_timing.percent / 100;
        while (left > 0 && m_result.empty()){
            const int part = std::min(left, m_counter.is_close() ? 700 : 2000);
            left -= part;
            if (underground_run_until_faded(m_env.console, m_context, direction, Milliseconds(part))){
                m_env.console.log("Ran through a doorway. Going back.");
                was_inside = true;
                size_t battles = 0;
                const bool back = leave_hideaway(m_env.console, m_context, battles);
                m_stats.doorways++;
                m_stats.battles += battles;
                m_after_doorway = true;
                if (!back){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT,
                        "Could not get back out of the Pokemon Hideaway.",
                        m_env.console
                    );
                }
                left = 0;
            }
            look();
        }
        return was_inside;
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    DiglettFarmer_Descriptor::Stats& m_stats;
    const RunTiming m_timing;
    const std::chrono::minutes m_patience;

    DiglettCounter m_counter;
    int m_best = -1;                //  The highest count, and since when.
    WallClock m_last_rise;
    size_t m_unread_in_a_row = 0;
    bool m_use_doorways = true;
    bool m_after_doorway = false;   //  Since the counter last changed.
    bool m_missed_door = false;
    std::string m_result;
};


void DiglettFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DiglettFarmer_Descriptor::Stats& stats = env.current_stats<DiglettFarmer_Descriptor::Stats>();
    env.update_stats();

    if (!OCR::ocr_language_available(Language::English)){
        throw UserSetupError(
            env.console,
            "This program reads the Diglett counter with text recognition, and that is not available for English."
        );
    }

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    RunTiming timing;
    timing.percent = (int)(uint32_t)RUN_TIME;

    enter_underground(env.console, context, EXPLORER_KIT, timing);

    Walk walk(env, context, timing, (int)(uint32_t)STOP_AT, std::chrono::minutes((uint32_t)PATIENCE));
    walk.look();

    bool to_north = true;
    int lane = 0;
    size_t failures = 0;
    while (walk.result().empty()){
        try{
            if (failures > 0){
                recover_in_underground(env.console, context, timing);
                to_north = true;
            }
            walk.lap(to_north, lane);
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
        to_north = walk.missed_door() || !to_north;
        if (to_north){
            lane = (lane + 1) % 3;
        }
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }

    env.console.log(walk.result(), COLOR_BLUE);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, walk.result());
}


}
}
}
