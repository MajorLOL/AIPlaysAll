/*  Roamer Hunt
 *
 *  From: AIPlaysAll
 *
 */

#include <atomic>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_EncounterStats.h"
#include "Pokemon/Pokemon_Notification.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_StartBattleDetector.h"
#include "PokemonBDSP/Inference/ShinyDetection/PokemonBDSP_ShinyEncounterDetector.h"
#include "PokemonBDSP/Programs/PokemonBDSP_EncounterHandler.h"
#include "PokemonBDSP/Programs/PokemonBDSP_RunFromBattle.h"
#include "PokemonBDSP_RoamerHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//  The name of the (right) wild Pokemon, as in StandardEncounterDetection.
const ImageFloatBox WILD_NAME_BOX(0.740, 0.06, 0.16, 0.050);

const size_t MAX_FAILURES = 3;
const size_t MAX_UNREAD_NAMES = 5;
//  This many times in the grass without any battle: the player isn't in the grass.
const size_t MAX_QUIET_ROUNDS = 15;


std::set<std::string> read_wild_name(Logger& logger, Language language, const ImageViewRGB32& screen){
    const OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
        logger, language,
        extract_box_reference(screen, WILD_NAME_BOX),
        OCR::BLACK_TEXT_FILTERS()
    );
    std::set<std::string> ret;
    for (const auto& item : result.results){
        ret.insert(item.second.token);
    }
    return ret;
}

std::string find_roamer(const std::set<std::string>& names, Roamer wanted){
    if (wanted != Roamer::Cresselia && names.contains("mesprit")){
        return "mesprit";
    }
    if (wanted != Roamer::Mesprit && names.contains("cresselia")){
        return "cresselia";
    }
    return "";
}


namespace{

//  Stops a run_until() when the time is up.
class TimeLimit final : public VisualInferenceCallback{
public:
    TimeLimit(Milliseconds limit)
        : VisualInferenceCallback("TimeLimit")
        , m_deadline(current_time() + limit)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32&, WallClock) override{
        return current_time() >= m_deadline;
    }
private:
    const WallClock m_deadline;
};

}


RoamerHunt_Descriptor::RoamerHunt_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:RoamerHunt",
        STRING_POKEMON + " BDSP", "Roamer Hunt",
        "",
        "Find Mesprit or Cresselia when it roams Sinnoh, and stop in the battle. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct RoamerHunt_Descriptor::Stats : public StatsTracker{
    Stats()
        : encounters(m_stats["Encounters"])
        , crossings(m_stats["Border Crossings"])
        , roamers(m_stats["Roamers"])
        , shinies(m_stats["Shinies"])
        , unread(m_stats["Unread Names"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Border Crossings");
        m_display_order.emplace_back("Roamers");
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Unread Names", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& crossings;
    std::atomic<uint64_t>& roamers;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& unread;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> RoamerHunt_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


struct RoamerHunt::Hunt{
    Hunt(RoamerHunt_Descriptor::Stats& p_stats, Logger& logger)
        : stats(p_stats)
        , lead_tracker(logger)
    {}

    RoamerHunt_Descriptor::Stats& stats;
    LeadingShinyTracker lead_tracker;
    EncounterFrequencies frequencies;
    size_t failures = 0;        //  In a row.
    size_t unread_names = 0;    //  In a row.
    std::string result;         //  Why the hunt is over.
};


RoamerHunt::RoamerHunt()
    : HOW_TO(
        "<b>Before you start:</b>"
        "<br>1. Mesprit or Cresselia must roam already: you talked to it, and it left."
        "<br>Whether it is shiny was decided at that moment, and never changes. So this program only finds it. "
        "To hunt for a shiny one, save before you talk to it."
        "<br>2. Find grass close to the border of another area, without a building or gate in between, and "
        "without trainers. The roamer goes to another area each time you do."
        "<br>3. Stand in the grass, so that you can walk straight to the border and back. Walking back works "
        "best if something stops you at the end, such as a fence."
        "<br>4. The first Pok\u00e9mon of your party must not be shiny, and should be fast enough to run away."
        "<br>The roamer is level 50 and flees on its first turn, so have a plan to catch it. "
        "The program stops in the battle, before your first turn, and does not throw a ball."
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , ROAMER(
        "<b>Look for:</b>",
        {
            {Roamer::Either,    "either",       "Mesprit or Cresselia"},
            {Roamer::Mesprit,   "mesprit",      "Mesprit"},
            {Roamer::Cresselia, "cresselia",    "Cresselia"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Roamer::Either
    )
    , NOT_SHINY(
        "<b>If It Is Not Shiny:</b><br>A shiny always stops the program, also of another kind.",
        {
            {NotShinyAction::Stop,          "stop",         "Stop in the battle, so that you can catch it."},
            {NotShinyAction::KeepLooking,   "keep-looking", "Run away and keep looking."},
        },
        LockMode::LOCK_WHILE_RUNNING,
        NotShinyAction::Stop
    )
    , BORDER(
        "<b>Direction to the Border:</b><br>From the grass, walk this way to the other area.",
        {
            {Direction::Up,     "up",       "Up"},
            {Direction::Down,   "down",     "Down"},
            {Direction::Left,   "left",     "Left"},
            {Direction::Right,  "right",    "Right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Direction::Up
    )
    , CROSS_TIME(
        "<b>Time to the Border:</b><br>Walk this long to get well into the other area.",
        LockMode::LOCK_WHILE_RUNNING,
        500ms, 60000ms, "3000 ms"
    )
    , RETURN_TIME(
        "<b>Time Back:</b><br>Walk this long to get back into the grass. "
        "Make it a bit longer if something stops you at the end.",
        LockMode::LOCK_WHILE_RUNNING,
        500ms, 60000ms, "3000 ms"
    )
    , BATTLES(
        "<b>Battles per Crossing:</b><br>Go to the border and back after this many battles in the grass.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 100
    )
    , GRASS_TIME(
        "<b>Time in the Grass:</b><br>Without a battle for this long, go to the border and back again.",
        LockMode::LOCK_WHILE_RUNNING,
        10000ms, 600000ms, "60 s"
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
    , GO_HOME_WHEN_DONE(false)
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
    , NOTIFICATION_ROAMER(
        "Roamer Found",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs"}
    )
    , NOTIFICATIONS({
        &NOTIFICATION_NONSHINY,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_ROAMER,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , EXIT_BATTLE_TIMEOUT(
        "<b>Exit Battle Timeout:</b><br>After running, wait this long to return to overworld.",
        LockMode::LOCK_WHILE_RUNNING,
        "10 s"
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(ROAMER);
    PA_ADD_OPTION(NOT_SHINY);
    PA_ADD_OPTION(BORDER);
    PA_ADD_OPTION(CROSS_TIME);
    PA_ADD_OPTION(RETURN_TIME);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(GRASS_TIME);
    PA_ADD_OPTION(TRIGGER_METHOD);
    PA_ADD_OPTION(USE_SOUND_DETECTION);
    PA_ADD_OPTION(VIDEO_ON_SHINY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
    PA_ADD_OPTION(EXIT_BATTLE_TIMEOUT);
}


bool RoamerHunt::walk(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Hunt& hunt,
    bool to_border, Milliseconds time
){
    JoystickPosition direction;
    switch (BORDER){
    case Direction::Up:     direction = {0, +1}; break;
    case Direction::Down:   direction = {0, -1}; break;
    case Direction::Left:   direction = {-1, 0}; break;
    case Direction::Right:  direction = {+1, 0}; break;
    }
    if (!to_border){
        direction = {-direction.x, -direction.y};
    }

    //  The start of a battle is seen this long after the player stops.
    const Milliseconds BATTLE_DELAY = 1000ms;

    Milliseconds left = time;
    while (left > 0ms){
        BattleMenuWatcher battle_menu(BattleType::STANDARD);
        StartBattleDetector start_battle(env.console.overlay());

        const WallClock start = current_time();
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [&](ProControllerContext& context){
                //  The same steps as in the grass: B to run.
                ssf_press_left_joystick(context, direction, 0ms, left);
                ssf_mash1_button(context, BUTTON_B, left - 64ms);
            },
            {
                {battle_menu},
                {start_battle},
            }
        );
        if (ret < 0){
            return false;
        }

        //  Walk the rest after the battle, rather a bit more than less.
        const Milliseconds walked = std::chrono::duration_cast<Milliseconds>(current_time() - start);
        left = walked < left ? left - walked + BATTLE_DELAY : BATTLE_DELAY;

        if (handle_battle(env, context, hunt, ret == 0 ? Met::Menu : Met::Battle)){
            return true;
        }
    }
    return false;
}


RoamerHunt::Met RoamerHunt::run_in_grass(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Met met = Met::Nothing;
    TimeLimit time_limit(GRASS_TIME);
    run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            met = TRIGGER_METHOD.find_encounter(env.console, context) ? Met::Battle : Met::Menu;
        },
        {{time_limit}}
    );
    return met;
}


void RoamerHunt::run_away(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Hunt& hunt){
    for (size_t c = 0; c < MAX_FAILURES; c++){
        pbf_press_dpad(context, DPAD_UP, 160ms, 0ms);
        context.wait_for_all_requests();
        if (run_from_battle(env.console, context, EXIT_BATTLE_TIMEOUT)){
            return;
        }

        //  It did not get away. Wait for the next turn.
        hunt.stats.errors++;
        env.update_stats();
        BattleMenuWatcher battle_menu(BattleType::STANDARD);
        if (wait_until(env.console, context, 30s, {{battle_menu}}) < 0){
            env.log("There is no battle menu. The battle is over, or something else is on screen.", COLOR_ORANGE);
            return;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Could not run away from the battle.",
        env.console
    );
}


bool RoamerHunt::handle_battle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Hunt& hunt, Met met
){
    RoamerHunt_Descriptor::Stats& stats = hunt.stats;

    DoublesShinyDetection wild;
    ShinyDetectionResult own;
    if (met == Met::Battle){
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

    const bool shiny = is_likely_shiny(wild.shiny_type);
    const bool unknown = wild.shiny_type == ShinyType::UNKNOWN;

    if (unknown){
        stats.errors++;
        hunt.failures++;
        env.update_stats();
        BattleMenuDetector battle_menu(BattleType::STANDARD);
        if (!screen || !battle_menu.detect(screen)){
            env.log("There is no battle menu.", COLOR_ORANGE);
            if (hunt.failures >= MAX_FAILURES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    std::to_string(MAX_FAILURES) + " battles in a row did not get to the battle menu.",
                    env.console
                );
            }
            return false;
        }
    }else{
        hunt.failures = 0;
    }

    std::set<std::string> names;
    if (screen){
        names = read_wild_name(env.logger(), LANGUAGE, screen);
    }
    const std::string roamer = find_roamer(names, ROAMER);

    stats.encounters++;
    if (shiny){
        stats.shinies++;
    }
    if (!roamer.empty()){
        stats.roamers++;
    }
    if (names.empty()){
        stats.unread++;
        hunt.unread_names++;
        env.log("Could not read the name of the wild Pokemon.", COLOR_ORANGE);
    }else{
        hunt.unread_names = 0;
        hunt.frequencies += names;
        env.log(hunt.frequencies.dump_sorted_map("Encounter Stats:\n"));
    }
    env.update_stats();

    if (roamer.empty() || shiny){
        send_encounter_notification(
            env,
            NOTIFICATION_NONSHINY, NOTIFICATION_SHINY,
            true, shiny,
            {{names, wild.shiny_type}}, wild.alpha,
            wild.get_best_screenshot(),
            &hunt.frequencies
        );
    }
    if (shiny){
        hunt.result = roamer.empty()
            ? "Found a shiny, but not the roamer."
            : "Found a shiny " + get_pokemon_name(roamer).display_name() + "!";
        env.log(hunt.result, COLOR_BLUE);
        if (VIDEO_ON_SHINY){
            take_video(context);
            context.wait_for_all_requests();
        }
        return true;
    }

    if (!roamer.empty()){
        const std::string name = get_pokemon_name(roamer).display_name();
        env.log("Found " + name + (unknown ? ". Not sure if it is shiny." : ". Not shiny."), COLOR_BLUE);
        send_program_notification(
            env, NOTIFICATION_ROAMER,
            COLOR_GREEN,
            "Found " + name,
            {{"Shiny:", unknown ? "Not sure. Look at it yourself." : "No"}},
            "",
            screen
        );
        //  Never run away from a roamer that can be shiny.
        if (unknown || NOT_SHINY == NotShinyAction::Stop){
            hunt.result = "Found " + name + (unknown ? ". Look yourself whether it is shiny." : ". It is not shiny.");
            return true;
        }
    }

    if (hunt.unread_names >= MAX_UNREAD_NAMES){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The names of " + std::to_string(MAX_UNREAD_NAMES) + " wild Pokemon in a row could not be read. "
            "Check the option Game Language.",
            env.console
        );
    }

    hunt.lead_tracker.report_result(own.shiny_type);
    run_away(env, context, hunt);
    return false;
}


void RoamerHunt::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    RoamerHunt_Descriptor::Stats& stats = env.current_stats<RoamerHunt_Descriptor::Stats>();
    env.update_stats();

    require_player(env.console, context, BUTTON_B);

    Hunt hunt(stats, env.console);
    size_t quiet_rounds = 0;
    bool stop = false;
    while (!stop){
        //  Two area changes, so the roamer moves twice.
        if (walk(env, context, hunt, true, CROSS_TIME) || walk(env, context, hunt, false, RETURN_TIME)){
            break;
        }
        stats.crossings++;
        env.update_stats();

        const uint16_t battles = BATTLES;
        for (uint16_t c = 0; c < battles && !stop; c++){
            const Met met = run_in_grass(env, context);
            if (met == Met::Nothing){
                env.log("No battle in this time. Going to the border again.", COLOR_ORANGE);
                quiet_rounds++;
                break;
            }
            quiet_rounds = 0;
            stop = handle_battle(env, context, hunt, met);
        }

        if (quiet_rounds >= MAX_QUIET_ROUNDS){
            stats.errors++;
            env.update_stats();
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "No battle in the last " + std::to_string(MAX_QUIET_ROUNDS) + " times in the grass. "
                "Is the player still in the grass? Check the direction and the two times.",
                env.console
            );
        }
    }

    env.update_stats();
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        hunt.result, env.console.video().snapshot()
    );
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
