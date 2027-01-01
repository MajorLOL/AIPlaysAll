/*  Cram-o-matic RNG Manipulation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Credit goes to Anubis for discovering how the Cram-o-matic works
 *  and for the original code to calculate how many advances are needed
 *  to get the wanted balls.
 *
 */

#include <algorithm>
#include <map>
#include <set>
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Tools/DebugDumper.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Inference/Pokemon_PokeballNameReader.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG.h"
#include "VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_CramomaticRNG.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
using namespace Pokemon;

CramomaticRNG_Descriptor::CramomaticRNG_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:CramomaticRNG",
        STRING_POKEMON + " SwSh", "Cram-o-matic RNG",
        "Programs/PokemonSwSh/CramomaticRNG.html",
        "Perform RNG manipulation to get rare balls from the Cram-o-matic.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_PerformanceClassSensitive,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

class CramomaticRNG_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : iterations(m_stats["Iterations"])
        , reads(m_stats["Seed Reads"])
        , errors(m_stats["Errors"])
        , total_balls(m_stats["Balls"])
        , apri_balls(m_stats["Apriballs"])
        , sport_safari_balls(m_stats["Safari/Sport Balls"])
        , bonus(m_stats["Bonus"])
    {
        m_display_order.emplace_back("Iterations");
        m_display_order.emplace_back("Seed Reads");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Balls");
        m_display_order.emplace_back("Apriballs");
        m_display_order.emplace_back("Safari/Sport Balls");
        m_display_order.emplace_back("Bonus", HIDDEN_IF_ZERO);
    }

public:
    std::atomic<uint64_t>& iterations;
    std::atomic<uint64_t>& reads;
    std::atomic<uint64_t>& errors;
    std::atomic<uint64_t>& total_balls;
    std::atomic<uint64_t>& apri_balls;
    std::atomic<uint64_t>& sport_safari_balls;
    std::atomic<uint64_t>& bonus;
};
std::unique_ptr<StatsTracker> CramomaticRNG_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

//  The balls as BallType_Database() in PokemonSwSh_CramomaticTable.cpp names them.
bool is_ball_of_type(CramomaticBallType type, const std::string& ball){
    static const std::map<CramomaticBallType, std::set<std::string>> BALLS{
        {CramomaticBallType::Poke,      {"poke-ball"}},
        {CramomaticBallType::Great,     {"great-ball"}},
        {CramomaticBallType::Shop1,     {"ultra-ball", "net-ball", "dusk-ball", "premier-ball"}},
        {CramomaticBallType::Shop2,     {"repeat-ball", "dive-ball", "quick-ball", "nest-ball", "heal-ball", "timer-ball", "luxury-ball"}},
        {CramomaticBallType::Apricorn,  {"level-ball", "lure-ball", "moon-ball", "friend-ball", "love-ball", "fast-ball", "heavy-ball"}},
        {CramomaticBallType::Safari,    {"safari-ball"}},
        {CramomaticBallType::Sport,     {"sport-ball"}},
    };
    return BALLS.at(type).contains(ball);
}

CramomaticRNG::CramomaticRNG()
    : LANGUAGE(
        "<b>Game Language:</b><br>Required to read the ball received.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , NUM_APRICORN_ONE(
        "<b>Primary Apricorns:</b><br>Number of Apricorns in the selected slot.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , NUM_APRICORN_TWO(
        "<b>Secondary Apricorns:</b><br>Number of Apricorns in the slot below the selected one.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , COUNT_NPCS(
        "<b>Count the NPCs:</b><br>"
        "The program counts them itself at the start, which takes about two minutes. How many there are depends on how "
        "far you are in the story of the Isle of Armor. With a wrong number you get other balls than you want.<br>"
        "If it cannot count them, it uses the number below.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , NUM_NPCS(
        "<b>NPCs:</b><br>Number of NPCs in the dojo, including " + STRING_POKEMON + ".",
        LockMode::LOCK_WHILE_RUNNING,
        21
    )
    , BALL_TABLE(
        "<b>Wanted Balls:</b><br>Exact kind depends on the currently selected apricorn."
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
    )
    , MAX_PRIORITY_ADVANCES(
        "<b>Priority Advances:</b><br>How many advances to check when checking for higher priority selections.",
        LockMode::LOCK_WHILE_RUNNING,
        300
    )
    , MAX_UNKNOWN_ADVANCES(
        "<b>Max Unknown advances:</b><br>How many advances to check when updating the rng state.",
        LockMode::LOCK_WHILE_RUNNING,
        300
    )
    , ADVANCE_PRESS_DURATION(
        "<b>Advance Press Duration:</b><br>"
        "Hold the button down for this long to advance once.<br>"
        "<font color=\"red\">For tick-imprecise controllers, this number will be increased automatically.</font>",
        LockMode::LOCK_WHILE_RUNNING,
        "80 ms"
    )
    , ADVANCE_RELEASE_DURATION(
        "<b>Advance Release Duration:</b><br>"
        "After releasing the button, wait this long before pressing it again.<br>"
        "<font color=\"red\">For tick-imprecise controllers, this number will be increased automatically.</font>",
        LockMode::LOCK_WHILE_RUNNING,
        "80 ms"
    )
    , DIALOG_RELEASE_DURATION(
        "<b>Dialog Release Duration:</b><br>"
        "After releasing the button, wait this long before checking the dialog.<br>"
        "<font color=\"red\">For tick-imprecise controllers, this number will be increased automatically.</font>",
        LockMode::LOCK_WHILE_RUNNING,
        "1840 ms"
    )
    , SAVE_SCREENSHOTS(
        "<b>Save Debug Screenshots:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , LOG_VALUES(
        "<b>Log Animation Values:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
{
    PA_ADD_OPTION(START_LOCATION);

    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(NUM_APRICORN_ONE);
    PA_ADD_OPTION(NUM_APRICORN_TWO);
    PA_ADD_OPTION(COUNT_NPCS);
    PA_ADD_OPTION(NUM_NPCS);
    PA_ADD_OPTION(BALL_TABLE);

    PA_ADD_OPTION(TOUCH_DATE_INTERVAL);

    PA_ADD_OPTION(NOTIFICATIONS);

    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(MAX_PRIORITY_ADVANCES);
    PA_ADD_OPTION(MAX_UNKNOWN_ADVANCES);
    PA_ADD_OPTION(ADVANCE_PRESS_DURATION);
    PA_ADD_OPTION(ADVANCE_RELEASE_DURATION);
    PA_ADD_OPTION(DIALOG_RELEASE_DURATION);
    PA_ADD_OPTION(SAVE_SCREENSHOTS);
    PA_ADD_OPTION(LOG_VALUES);
}

void CramomaticRNG::navigate_to_party(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    pbf_press_button(context, BUTTON_X, 80ms, 1000ms);
    pbf_press_button(context, BUTTON_A, 160ms, 80ms);
    pbf_wait(context, 2000ms);
}

std::optional<uint8_t> CramomaticRNG::count_npcs_from_party(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Xoroshiro128Plus& rng
){
    const uint8_t MAX_NPCS = 40;    //  Players counted 21, 22 and 23.
    const size_t MAX_CHECKS = 5;
    const size_t NEEDED = 2;

    env.log("Counting the NPCs.");
    env.console.overlay().add_log("Counting the NPCs", COLOR_WHITE);
    CramomaticRNG_Descriptor::Stats& stats = env.current_stats<CramomaticRNG_Descriptor::Stats>();

    const NpcCount count = count_npcs(
        env.logger(), rng, MAX_NPCS, MAX_CHECKS, NEEDED,
        [&](Xoroshiro128PlusState state){
            //  Back to the game. The NPCs use the RNG when the menu closes, and must not get the time for more.
            context.wait_for_all_requests();
            YCommIconWatcher y_comm_icon;
            const int ret = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context2){
                    pbf_mash_button(context2, BUTTON_B, 10000ms);
                },
                { {y_comm_icon} }
            );
            if (ret != 0){
                //  The menu may have been closed for seconds: such a check says nothing.
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Cannot detect the Y-Comm icon.",
                    env.console
                );
            }
            context.wait_for(300ms);

            navigate_to_party(env, context);
            context.wait_for_all_requests();
            const std::pair<Xoroshiro128PlusState, uint64_t> found = refind_rng_state_and_animations(
                env.console, context, state, 0, MAX_UNKNOWN_ADVANCES, SAVE_SCREENSHOTS, LOG_VALUES
            );
            stats.reads++;
            env.update_stats();
            return found;
        }
    );
    if (count.npcs){
        const std::string text = "There are " + std::to_string(*count.npcs) + " NPCs.";
        env.log(text, COLOR_BLUE);
        env.console.overlay().add_log(text, COLOR_WHITE);
    }else{
        env.log(
            "Could not count the NPCs: no number up to " + std::to_string(MAX_NPCS) + " fitted " + std::to_string(NEEDED)
            + " times in " + std::to_string(count.checks) + " checks.",
            COLOR_RED
        );
    }
    return count.npcs;
}

CramomaticTarget CramomaticRNG::calculate_target(SingleSwitchProgramEnvironment& env, Xoroshiro128PlusState state, uint8_t num_npcs, std::vector<CramomaticSelection> selected_balls){
    Xoroshiro128Plus rng(state);
    size_t advances = 0;
    uint16_t priority_advances = 0;
    std::vector<CramomaticTarget> possible_targets;

    std::sort(
        selected_balls.begin(),
        selected_balls.end(),
        [](CramomaticSelection sel1, CramomaticSelection sel2){
            return sel1.priority > sel2.priority;
        }
    );
    // priority_advances only starts counting up after the first good result is found
    while (priority_advances <= MAX_PRIORITY_ADVANCES){
        // calculate the result for the current temp_rng state
        Xoroshiro128PlusState temp_state = predict_state_after_menu_close(rng.get_state(), num_npcs);
        Xoroshiro128Plus temp_rng(temp_state);


        /*uint64_t item_roll =*/ temp_rng.nextInt(4);
        uint64_t ball_roll = temp_rng.nextInt(100);
        bool is_safari_sport = temp_rng.nextInt(1000) == 0;
        bool is_bonus = false;

        if (is_safari_sport || ball_roll == 99){
            is_bonus = temp_rng.nextInt(1000) == 0;
        }else{
            is_bonus = temp_rng.nextInt(100) == 0;
        }

        CramomaticBallType type;
        if (is_safari_sport){
            type = CramomaticBallType::Safari;
        }else if (ball_roll < 25){
            type = CramomaticBallType::Poke;
        }else if (ball_roll < 50){
            type = CramomaticBallType::Great;
        }else if (ball_roll < 75){
            type = CramomaticBallType::Shop1;
        }else if (ball_roll < 99){
            type = CramomaticBallType::Shop2;
        }else{
            type = CramomaticBallType::Apricorn;
        }
        

        // check whether the result is a good result
        for (size_t i = 0; i < selected_balls.size(); i++){
            CramomaticSelection selection = selected_balls[i];
            if (!selection.is_bonus || is_bonus){
                if (is_safari_sport){
                    if (selection.ball_type == CramomaticBallType::Safari || selection.ball_type == CramomaticBallType::Sport){
                        type = selection.ball_type;
                    }
                }
                
                if (selection.ball_type == type){
                    CramomaticTarget target;
                    target.ball_type = type;
                    target.is_bonus = is_bonus;
                    target.needed_advances = advances;
                    possible_targets.emplace_back(target);

                    priority_advances = 0;

                    uint16_t priority = selection.priority;
                    selected_balls.erase(
                        std::remove_if(
                            selected_balls.begin(),
                            selected_balls.end(),
                            [priority](CramomaticSelection sel){ return sel.priority <= priority; }
                        )
                        , selected_balls.end());
                    break;
                }

            }
        }
        if (possible_targets.size() > 0){
            if (selected_balls.empty()){
                //priority_advances = MAX_PRIORITY_ADVANCES + 1;
                break;
            }
            priority_advances++;
        }

        rng.next();
        advances++;
    }

    // Choose the first result which doesn't overshadow a higher priority choice.
    // Ignores rng advances done by NPCs when the menu closes
    while (possible_targets.size() > 1){
        auto last_target = possible_targets.end() - 1;
        auto second_to_last_target = possible_targets.end() - 2;

        if ((*last_target).needed_advances - (*second_to_last_target).needed_advances > MAX_PRIORITY_ADVANCES){
            possible_targets.erase(last_target);
        }else{
            possible_targets.erase(second_to_last_target);
        }
    }

    return possible_targets[0];
}

void CramomaticRNG::leave_to_overworld_and_interact(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    pbf_press_button(context, BUTTON_B, 2000ms, 40ms);
    pbf_press_button(context, BUTTON_B, 80ms, 560ms);

    pbf_mash_button(context, BUTTON_A, 2560ms);
    pbf_wait(context, 1000ms);
}

void CramomaticRNG::choose_apricorn(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool sport){
    // check whether the bag is open
    context.wait_for_all_requests();
    VideoOverlaySet boxes(env.console);
    SelectionArrowFinder bag_arrow_detector(env.console, ImageFloatBox(0.465, 0.195, 0.054, 0.57));
    bag_arrow_detector.make_overlays(boxes);

    int ret = wait_until(env.console, context, Milliseconds(5000), { bag_arrow_detector });
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Could not detect bag.",
            env.console
        );
    }

    // select the apricorn(s)
    pbf_wait(context, 1000ms);
    pbf_press_button(context, BUTTON_A, 80ms, 240ms);
    if (sport){
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 80ms);
    }
    pbf_press_button(context, BUTTON_A, 80ms, 240ms);
    pbf_press_button(context, BUTTON_A, 80ms, 240ms);
    if (sport){
        pbf_press_dpad(context, DPAD_UP, 160ms, 80ms);
    }
    pbf_press_button(context, BUTTON_A, 80ms, 240ms);

    pbf_mash_button(context, BUTTON_A, 5000ms);
}

std::pair<bool, std::string> CramomaticRNG::receive_ball(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    // receive ball and refuse to use the cram-o-matic again
    VideoOverlaySet boxes(env.console);

    SelectionArrowFinder arrow_detector(env.console, ImageFloatBox(0.350, 0.450, 0.500, 0.400));
    arrow_detector.make_overlays(boxes);

    OverlayBoxScope dialog_text(env.console, {0.21, 0.80, 0.53, 0.17});
    OverlayBoxScope dialog_box(env.console, {0.70, 0.90, 0.03, 0.05});
    const double LOG10P_THRESHOLD = -1.5;
    std::string best_ball;

    size_t presses = 0;
    bool arrow_detected = false;

    while (presses < 30 && !arrow_detected){
        presses++;
        pbf_press_button(context, BUTTON_B, 80ms, DIALOG_RELEASE_DURATION);
        context.wait_for_all_requests();

        VideoSnapshot screen = env.console.video().snapshot();
        if (SAVE_SCREENSHOTS){
            dump_debug_image(env.logger(), "cramomatic-rng", "receive", screen);
        }

        //  If we detect a dialog box, attempt to read the ball that was received.
        ImageStats stats = image_stats(extract_box_reference(screen, dialog_box));
//        cout << stats.average << stats.stddev << endl;
        if (is_grey(stats, 0, 200, 5)){
            OCR::StringMatchResult result = PokeballNameReader::instance().read_substring(
                env.console, LANGUAGE,
                extract_box_reference(screen, dialog_text),
                {{0xff007f7f, 0xffc0ffff}}
            );
            result.clear_beyond_log10p(LOG10P_THRESHOLD);
            if (best_ball.empty() && !result.results.empty()){
                auto iter = result.results.begin();
                if (iter->first < LOG10P_THRESHOLD){
                    best_ball = iter->second.token;
                }
            }
        }

        if (arrow_detector.detect(screen)){
            arrow_detected = true;
        }
    }
    pbf_press_button(context, BUTTON_B, 80ms, 1000ms);
    return {arrow_detected, best_ball};
}

void CramomaticRNG::recover_from_wrong_state(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    // Mash the B button to exit potential menus or dialog boxes
    pbf_mash_button(context, BUTTON_B, 30s);

    // take a step in case Hyde repositioned the player
    pbf_move_left_joystick(context, {0, +1}, 1000ms, 80ms);

    context.wait_for_all_requests();
}


void CramomaticRNG::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    CramomaticRNG_Descriptor::Stats& stats = env.current_stats<CramomaticRNG_Descriptor::Stats>();
    env.update_stats();

    std::vector<CramomaticSelection> selections = BALL_TABLE.selected_balls();
    if (selections.empty()){
        throw UserSetupError(env.console, "At least one type of ball needs to be selected!");
    }


    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_back_out(
            env.console,
            context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST,
            1600ms
        );
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
    }

    static const std::set<std::string> APRIBALLS{
        "fast-ball",
        "friend-ball",
        "lure-ball",
        "level-ball",
        "heavy-ball",
        "love-ball",
        "moon-ball",
    };
    static const std::set<std::string> RARE_BALLS{
        "sport-ball",
        "safari-ball",
    };

    Xoroshiro128Plus rng(0, 0);
    bool is_state_valid = false;
    uint32_t num_apricorn_one = NUM_APRICORN_ONE;
    uint32_t num_apricorn_two = NUM_APRICORN_TWO;

    // if there is no Sport Ball in the selected balls we ignore num_apricorn_two
    bool sport_wanted = false;
    for (CramomaticSelection selection : selections){
        if (selection.ball_type == CramomaticBallType::Sport){
            sport_wanted = true;
            break;
        }
    }

    uint8_t num_npcs = NUM_NPCS;
    bool npcs_counted = !COUNT_NPCS;
    bool npcs_doubted = false;  //  Counted again because the balls are wrong.
    uint8_t count_errors = 0;   //  In a row.
    const uint8_t MAX_COUNT_ERRORS = 2;
    uint8_t wrong_balls = 0;    //  In a row.

    size_t iteration = 0;
    uint16_t state_errors = 0;
    uint16_t apricorn_selection_errors = 0;

    //  Called while the exception is handled: the third time in a row it goes on.
    const auto on_state_lost = [&](OperationFailedExceptionWithScreenshot& e){
        stats.errors++;
        env.update_stats();

        state_errors++;
        if (state_errors >= 3){
            throw;
        }
        env.log("The RNG state was not found again. It will be read from scratch.", COLOR_RED);
        e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
        recover_from_wrong_state(env, context);
        is_state_valid = false;
    };

    while (num_apricorn_one > 4 && (!sport_wanted || num_apricorn_two > 2)){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        //  Touch the date.
        if (TOUCH_DATE_INTERVAL.ok_to_touch_now()){
            env.log("Touching date to prevent rollover.");
            ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0, 160ms);
            touch_date_from_home(env.console, context, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
            resume_game_no_interact(env.console, context, ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST);
        }

        env.console.log("Cram-o-matic RNG iteration: " + std::to_string(iteration));
        navigate_to_party(env, context);
        context.wait_for_all_requests();

        if (!is_state_valid){
            rng = Xoroshiro128Plus(find_rng_state(env.console, context, SAVE_SCREENSHOTS, LOG_VALUES));
//            rng = Xoroshiro128Plus(100, 10000);
            is_state_valid = true;
            stats.reads++;
        }else{
            try{
                rng = Xoroshiro128Plus(refind_rng_state(env.console, context, rng.get_state(), 0, MAX_UNKNOWN_ADVANCES, SAVE_SCREENSHOTS, LOG_VALUES));
            }catch (OperationFailedExceptionWithScreenshot& e){
                on_state_lost(e);
                continue;
            }
            // Only now it is certain that the state read before was right.
            state_errors = 0;
            stats.reads++;
        }
        env.update_stats();

        Xoroshiro128PlusState rng_state = rng.get_state();
        if (rng_state.s0 == 0 && rng_state.s1 == 0){
            stats.errors++;
            env.update_stats();

            state_errors++;
            if (state_errors >= 3){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Detected invalid RNG state three times in a row.",
                    env.console
                );
            }
            VideoSnapshot screen = env.console.video().snapshot();
            send_program_recoverable_error_notification(env, NOTIFICATION_ERROR_RECOVERABLE, "Detected invalid RNG state.", screen);
            recover_from_wrong_state(env, context);
            is_state_valid = false;
            continue;
        }

        if (!npcs_counted){
            try{
                const std::optional<uint8_t> count = count_npcs_from_party(env, context, rng);
                if (npcs_doubted && (!count || *count == num_npcs)){
                    const std::string message =
                        "The balls are not the ones that were predicted, and counting the NPCs again did not help: "
                        + (count ? "there are " + std::to_string(*count) + " again" : std::string("no number fits"))
                        + ". The game may miss clicks: make \"Advance Release Duration\" longer, at the bottom of the options. "
                        "Stop the program if the balls stay wrong. Each try costs apricorns.";
                    env.log(message, COLOR_RED);
                    send_program_recoverable_error_notification(env, NOTIFICATION_ERROR_RECOVERABLE, message);
                }
                num_npcs = count.value_or(NUM_NPCS);
                npcs_counted = true;
                npcs_doubted = false;
                count_errors = 0;
            }catch (OperationFailedExceptionWithScreenshot& e){
                stats.errors++;
                env.update_stats();
                //  Most likely the state was read wrong, so the count starts again with a new one.
                count_errors++;
                npcs_counted = count_errors >= MAX_COUNT_ERRORS;
                env.log(
                    "The RNG state was lost while the NPCs were counted. It will be read again. "
                    + (npcs_counted
                        ? "The number of NPCs stays " + std::to_string(num_npcs) + "."
                        : std::string("Then the NPCs are counted again.")),
                    COLOR_RED
                );
                e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
                recover_from_wrong_state(env, context);
                is_state_valid = false;
                continue;
            }
        }

        env.log("Number of NPCs: " + std::to_string(num_npcs));
        CramomaticTarget target{CramomaticBallType::Poke, false, 0};
        try{
            do_rng_advances_to_target(
                env.console, context,
                rng,
                [&](Xoroshiro128PlusState state){
                    target = calculate_target(env, state, num_npcs, BALL_TABLE.selected_balls());
                    env.console.log("Needed advances: " + std::to_string(target.needed_advances));
                    return target.needed_advances;
                },
                ADVANCE_PRESS_DURATION,
                ADVANCE_RELEASE_DURATION,
                SAVE_SCREENSHOTS, LOG_VALUES
            );
        }catch (OperationFailedExceptionWithScreenshot& e){
            on_state_lost(e);
            continue;
        }
        bool sport = target.ball_type == CramomaticBallType::Sport;
        num_apricorn_one -= sport ? 2 : 4;
        num_apricorn_two -= sport ? 2 : 0;

        leave_to_overworld_and_interact(env, context);

        try{
            choose_apricorn(env, context, sport);
        }catch (OperationFailedExceptionWithScreenshot& e){
            stats.errors++;
            env.update_stats();

            apricorn_selection_errors++;
            if (apricorn_selection_errors >= 3){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Could not detect the bag three times on a row.",
                env.console
                );
            }
            send_program_recoverable_error_notification(
                env,
                NOTIFICATION_ERROR_RECOVERABLE,
                e.message(),
                e.screenshot_view()
            );
            is_state_valid = false;
            recover_from_wrong_state(env, context);
            continue;
        }

        std::pair<bool, std::string> result = receive_ball(env, context);

        //  Update ball stats.
        if (!result.second.empty()){
            stats.total_balls++;
        }
        auto iter = APRIBALLS.find(result.second);
        if (iter != APRIBALLS.end()){
            stats.apri_balls++;
        }
        iter = RARE_BALLS.find(result.second);
        if (iter != RARE_BALLS.end()){
            stats.sport_safari_balls++;
        }

        //  The wrong ball now and then can be a press that was lost. Twice in a row is not.
        if (!result.second.empty()){
            if (is_ball_of_type(target.ball_type, result.second)){
                wrong_balls = 0;
            }else{
                wrong_balls++;
                env.log("This is not the ball that was predicted: " + result.second + ".", COLOR_ORANGE);
            }
            if (wrong_balls >= 2){
                wrong_balls = 0;
                const std::string message =
                    "Twice in a row the ball was not the one that was predicted. The number of NPCs, "
                    + std::to_string(num_npcs) + ", is probably not right. ";
                if (COUNT_NPCS && count_errors < MAX_COUNT_ERRORS){
                    npcs_counted = false;
                    npcs_doubted = true;
                    env.log(message + "They will be counted again.", COLOR_RED);
                }else{
                    const std::string advice = COUNT_NPCS
                        ? "The program could not count them. Count them yourself and set the option NPCs."
                        : "Turn on the option Count the NPCs.";
                    env.log(message + advice, COLOR_RED);
                    send_program_recoverable_error_notification(
                        env, NOTIFICATION_ERROR_RECOVERABLE, message + advice
                    );
                }
            }
        }

        //  Out of apricorns.
        if (!result.first || num_apricorn_one <= 4 || (sport_wanted && num_apricorn_two <= 2)){
            throw_and_log<ProgramFinishedException>(env.console, "Out of apricorns.", env.console);
        }


#if 0
//        cout << "Ball Slug = " << ball << endl;
        if (result.first || num_apricorn_one <= 4 || (sport_wanted && num_apricorn_two <= 2)){
        }else{
            is_state_valid = false;
            stats.errors++;
        }
#endif

#if 0
        if (!ball.empty() || num_apricorn_one <= 4 || (sport_wanted && num_apricorn_two <= 2)){
            int amount = target.is_bonus ? 5 : 1;
            if (target.is_bonus){
                stats.bonus++;
            }
            if (target.ball_type == CramomaticBallType::Apricorn){
                stats.apri_balls += amount;
            }else if (target.ball_type == CramomaticBallType::Sport || target.ball_type == CramomaticBallType::Safari){
                stats.sport_safari_balls += amount;
            }
            stats.total_balls += amount;
        }else{
            is_state_valid = false;
            stats.errors++;
        }
#endif
        env.update_stats();

        apricorn_selection_errors = 0;

        iteration++;
        stats.iterations++;
        env.update_stats();
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}


}
}
}
