/*  Digging Duo
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: pays one of the Digging Duo (Watts for items) or Digging Pa (Armorite Ore for Watts)
 *  again and again.
 */

#include <algorithm>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogBoxDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogTriangleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_DiggingDuo.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


namespace{

constexpr uint32_t DUO_PRICE = 500;     //  Watts
constexpr uint32_t PA_PRICE = 7;        //  Armorite Ore

//  Nobody digs this long. It only keeps a picture that never changes from holding the program.
constexpr size_t MAX_STEPS_PER_TALK = 600;

constexpr size_t MAX_FAILURES = 5;
constexpr size_t MAX_TALKS_WITHOUT_QUESTION = 15;

uint32_t price_of(DiggingHelper helper){
    return helper == DiggingHelper::DIGGING_DUO ? DUO_PRICE : PA_PRICE;
}
std::string currency_of(DiggingHelper helper){
    return helper == DiggingHelper::DIGGING_DUO ? "Watts" : "Armorite Ore";
}

}


//  "Shall I keep digging?" is only asked after something was dug up. Digging Pa first asks whether he may
//  have the ore.
bool asked_to_go_on(DiggingHelper helper, const DiggingTalk& talk){
    return talk.questions > (helper == DiggingHelper::DIGGING_DUO ? 0u : 1u);
}

DiggingResult judge_digging_talk(DiggingHelper helper, const DiggingTalk& talk){
    if (!talk.menu){
        return DiggingResult::NO_MENU;
    }
    if (asked_to_go_on(helper, talk)){
        return DiggingResult::DUG;
    }
    if (talk.lost){
        return DiggingResult::UNSURE;
    }
    //  Dug once and then tired: thanks, what was found, tired, how much it was altogether.
    if (talk.pages >= 4){
        return DiggingResult::DUG;
    }
    //  Too few Watts or too little ore: one or two pages.
    if (talk.pages <= 2){
        return DiggingResult::REFUSED;
    }
    return DiggingResult::UNSURE;
}

uint64_t digging_times_allowed(uint32_t times, uint32_t limit, uint32_t price){
    uint64_t ret = UINT64_MAX;
    if (times != 0){
        ret = times;
    }
    if (limit != 0){
        ret = std::min<uint64_t>(ret, limit / price);
    }
    return ret;
}



DiggingDuo_Descriptor::DiggingDuo_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:DiggingDuo",
        STRING_POKEMON + " SwSh", "Digging Duo",
        "",
        "Let one of the Digging Duo dig for items again and again, or let Digging Pa dig for Watts.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct DiggingDuo_Descriptor::Stats : public StatsTracker{
    Stats()
        : times(m_stats["Times Paid"])
        , digs(m_stats["Digs"])
        , refused(m_stats["Refused"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Times Paid");
        m_display_order.emplace_back("Digs");
        m_display_order.emplace_back("Refused", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& times;
    std::atomic<uint64_t>& digs;
    std::atomic<uint64_t>& refused;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> DiggingDuo_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



DiggingDuo::DiggingDuo()
    : m_about(
        "<b>What you need:</b><br>"
        "Stand right in front of the person who digs, so that A talks to him. Set Text Speed to Fast.<br>"
        "<b>The Digging Duo</b> stand next to the Nursery at Bridge Field in the Wild Area. A dig costs 500 Watts. "
        "The brother closest to the Nursery is skilled: he finds rare things more often. The other one has stamina: he digs longer and finds more. "
        "They dig up Evolution Stones, fossils, Bottle Caps, Wishing Pieces and more.<br>"
        "<b>Digging Pa</b> stands in the Training Lowlands on the Isle of Armor, by the Warm-Up Tunnel. "
        "He takes 7 Armorite Ore and digs up Watts, at least 800 each time that he digs.<br>"
        "The game saves by itself each time that the Digging Duo dig: the Watts are really spent, and so is the ore.<br>"
        "Dynite Ore can't be dug up. For Watts you get it from the trader at Snowslide Slope: use <i>Daily Highlight RNG</i>.<br>"
        "Not tested on a console yet."
    )
    , GO_HOME_WHEN_DONE(false)
    , HELPER(
        "<b>Who Digs:</b>",
        {
            {DiggingHelper::DIGGING_DUO,    "digging-duo",  "One of the Digging Duo (500 Watts)"},
            {DiggingHelper::DIGGING_PA,     "digging-pa",   "Digging Pa (7 Armorite Ore)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DiggingHelper::DIGGING_DUO
    )
    , TIMES(
        "<b>Number of Times:</b><br>Pay this many times. 0 goes on until you can't pay any more.",
        LockMode::LOCK_WHILE_RUNNING,
        10
    )
    , LIMIT(
        "<b>Spend at Most:</b><br>Watts for the Digging Duo, Armorite Ore for Digging Pa. 0 is no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(m_about);
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(HELPER);
    PA_ADD_OPTION(TIMES);
    PA_ADD_OPTION(LIMIT);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



//  Talk once, from the overworld until the overworld is back. The first choice is always the right
//  one: "Dig for me!", "Yes, you may have the ore" and "Yes, keep digging".
DiggingTalk DiggingDuo::talk(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DiggingDuo_Descriptor::Stats& stats = env.current_stats<DiggingDuo_Descriptor::Stats>();

    DiggingTalk talk;
    pbf_press_button(context, BUTTON_A, 120ms, 380ms);
    for (size_t step = 0; step < MAX_STEPS_PER_TALK; step++){
        DialogMenuWatcher menu(env.console);
        WhiteDialogBoxWatcher page;
        //  He digs out of sight, so only believe that the talk is over if the overworld stays.
        DetectorToFinder<YCommIconDetector> overworld("YCommIconDetector", 2000ms, COLOR_CYAN, true);
        context.wait_for_all_requests();
        int ret = step == 0
            //  The overworld is still there right after A.
            ? wait_until(env.console, context, 4000ms, {menu, page})
            : wait_until(env.console, context, 40s, {menu, page, overworld});
        switch (ret){
        case 0:
            if (!talk.menu){
                env.log("The choices: \"Dig\". (" + std::to_string(menu.row_from_bottom()) + " of them)", COLOR_BLUE);
                talk.menu = true;
            }else{
                talk.questions++;
                env.log("Question " + std::to_string(talk.questions) + ": \"Yes\".", COLOR_BLUE);
                if (asked_to_go_on(HELPER, talk)){
                    stats.digs++;
                    env.update_stats();
                }
            }
            pbf_press_button(context, BUTTON_A, 120ms, 480ms);
            break;
        case 1:{
            //  The triangle comes when all of the text is there. Before that A does not go on, and then
            //  one page would be counted twice.
            DialogTriangleWatcher triangle;
            DialogMenuWatcher choices(env.console);
            if (wait_until(env.console, context, 4000ms, {triangle, choices}) == 1){
                break;      //  This was the text above the choices.
            }
            if (talk.menu){
                talk.pages++;
            }
            pbf_press_button(context, BUTTON_A, 120ms, 380ms);
            break;
        }
        case 2:
            env.log("The talk is over.", COLOR_BLUE);
            return talk;
        default:
            if (step == 0){
                env.log("Nobody answers.", COLOR_RED);
            }else{
                env.log("Nothing that I know for 40 seconds.", COLOR_RED);
            }
            stats.errors++;
            env.update_stats();
            talk.lost = true;
            //  Whatever is open: B is never "yes".
            pbf_mash_button(context, BUTTON_B, 3000ms);
            return talk;
        }
    }
    stats.errors++;
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The talk does not end. Is the game at the person who digs?",
        env.console
    );
}


void DiggingDuo::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DiggingDuo_Descriptor::Stats& stats = env.current_stats<DiggingDuo_Descriptor::Stats>();

    const DiggingHelper helper = HELPER;
    const uint32_t price = price_of(helper);
    const std::string currency = currency_of(helper);
    const uint64_t allowed = digging_times_allowed(TIMES, LIMIT, price);
    if (allowed == 0){
        throw UserSetupError(env.console, "\"Spend at Most\" is less than what one dig costs.");
    }

    assert_16_9_1080p_min(env.console, env.console);

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_back_out(env.console, context, true, 2000ms);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
    }

    std::string reason = allowed == TIMES
        ? "This is how many times you wanted."
        : "One more time costs more than you want to spend.";
    uint64_t paid = 0;
    size_t refused = 0;
    size_t unsure = 0;
    size_t only_pages = 0;
    size_t failures = 0;
    while (paid < allowed){
        env.log("Paid " + tostr_u_commas(paid) + " times. Talking...", COLOR_PURPLE);

        DiggingTalk talk = this->talk(env, context);
        DiggingResult result = judge_digging_talk(helper, talk);
        env.log(
            "In this talk: " + std::to_string(talk.questions) + " questions and "
            + std::to_string(talk.pages) + " pages after the first choices.", COLOR_BLUE
        );

        switch (result){
        case DiggingResult::NO_MENU:
            failures++;
            if (failures >= MAX_FAILURES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The question whether he should dig does not come. Stand right in front of him, so that A talks to him.",
                    env.console
                );
            }
            continue;
        case DiggingResult::REFUSED:
            failures = 0;
            refused++;
            stats.refused++;
            env.update_stats();
            env.log("He did not dig. Not enough " + currency + "?", COLOR_ORANGE);
            break;
        case DiggingResult::UNSURE:
            //  Count it as paid, so that it never spends more than you want.
            failures = 0;
            refused = 0;
            unsure++;
            paid++;
            stats.times++;
            env.update_stats();
            env.log("Can't tell whether he dug.", COLOR_ORANGE);
            break;
        case DiggingResult::DUG:
            failures = 0;
            refused = 0;
            unsure = 0;
            only_pages = asked_to_go_on(helper, talk) ? 0 : only_pages + 1;
            paid++;
            stats.times++;
            stats.digs++;   //  The first one. The others are counted at "Shall I keep digging?".
            env.update_stats();
            break;
        }

        if (refused >= 2){
            reason = "You do not have enough " + currency + " any more.";
            break;
        }
        //  If he never asks to go on, a talk without digging may have more pages than I think. Then this
        //  would go on for ever.
        if (unsure >= 5 || only_pages >= MAX_TALKS_WITHOUT_QUESTION){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Can't tell whether he really digs, so I stop. Please look how many " + currency + " you have left.",
                env.console
            );
        }
    }

    reason += " Paid " + tostr_u_commas(paid) + " times: " + tostr_u_commas(paid * price) + " " + currency + ".";
    env.log(reason, COLOR_PURPLE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, reason, env.console.video().snapshot());
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}




class Test_DiggingDuo_Judge : public UnitTest{
public:
    Test_DiggingDuo_Judge()
        : UnitTest("PokemonSwSh::DiggingDuo - judge a talk")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using Helper = DiggingHelper;
        using Result = DiggingResult;
        struct Case{
            Helper helper;
            DiggingTalk talk;
            Result result;
        };
        const Case CASES[] = {
            {Helper::DIGGING_DUO,   {false, 0, 0},  Result::NO_MENU},
            {Helper::DIGGING_DUO,   {false, 0, 9},  Result::NO_MENU},
            {Helper::DIGGING_DUO,   {true, 0, 2},   Result::REFUSED},
            {Helper::DIGGING_DUO,   {true, 0, 1},   Result::REFUSED},
            {Helper::DIGGING_DUO,   {true, 0, 3},   Result::UNSURE},
            {Helper::DIGGING_DUO,   {true, 0, 4},   Result::DUG},
            {Helper::DIGGING_DUO,   {true, 1, 0},   Result::DUG},
            {Helper::DIGGING_DUO,   {true, 9, 14},  Result::DUG},
            {Helper::DIGGING_DUO,   {true, 0, 1, true},     Result::UNSURE},
            {Helper::DIGGING_DUO,   {true, 1, 1, true},     Result::DUG},
            {Helper::DIGGING_DUO,   {false, 0, 0, true},    Result::NO_MENU},
            {Helper::DIGGING_PA,    {true, 0, 1},   Result::REFUSED},
            {Helper::DIGGING_PA,    {true, 1, 1},   Result::REFUSED},
            {Helper::DIGGING_PA,    {true, 1, 3},   Result::UNSURE},
            {Helper::DIGGING_PA,    {true, 1, 4},   Result::DUG},
            {Helper::DIGGING_PA,    {true, 2, 1},   Result::DUG},
        };
        for (const Case& item : CASES){
            TEST_RESULT_COMPONENT_EQUAL_STR(
                (int)judge_digging_talk(item.helper, item.talk), (int)item.result,
                std::to_string(item.talk.questions) + " questions, " + std::to_string(item.talk.pages) + " pages"
            );
        }

        TEST_RESULT_EQUAL_STR(digging_times_allowed(0, 0, 500), UINT64_MAX);
        TEST_RESULT_EQUAL_STR(digging_times_allowed(10, 0, 500), 10);
        TEST_RESULT_EQUAL_STR(digging_times_allowed(10, 2000, 500), 4);
        TEST_RESULT_EQUAL_STR(digging_times_allowed(0, 1999, 500), 3);
        TEST_RESULT_EQUAL_STR(digging_times_allowed(2, 100, 7), 2);
        TEST_RESULT_EQUAL_STR(digging_times_allowed(2, 6, 7), 0);
        return true;
    }
};

void add_tests_DiggingDuo(UnitTestDatabase& database){
    database.add<Test_DiggingDuo_Judge>();
}


}
}
}
