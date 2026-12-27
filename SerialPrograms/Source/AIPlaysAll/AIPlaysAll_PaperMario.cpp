/*  AIPlaysAll Paper Mario: The Thousand-Year Door: levels at one place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_StillPicture.h"
#include "AIPlaysAll_PaperMario.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


uint64_t plan_ms(const std::vector<PmPress>& plan){
    uint64_t total = 0;
    for (const PmPress& press : plan){
        total += (uint64_t)press.hold_ms + press.wait_ms;
    }
    return total;
}

std::vector<PmPress> plan_turns(const PmTurns& turns){
    const uint32_t PRESS = 100;
    std::vector<PmPress> plan;
    //  Back to the first menu, wherever the last round ended. (B does nothing
    //  there.)
    plan.push_back({PmButton::B, PRESS, 400});
    plan.push_back({PmButton::B, PRESS, 400});
    const uint32_t presses = std::max<uint32_t>(turns.menu_presses, 1);

    //  Mario.
    for (uint32_t c = 0; c < presses; c++){
        plan.push_back({PmButton::A, PRESS, turns.menu_ms});
    }
    plan.back().wait_ms = turns.command_ms;
    if (turns.fight == PmFight::HAMMER){
        plan.push_back({PmButton::STICK_LEFT, turns.hammer_ms, turns.partner_ms});
    }else{
        plan.push_back({PmButton::A, PRESS, turns.partner_ms});
    }

    //  The partner, with the first attack of its list.
    for (uint32_t c = 0; c < presses; c++){
        plan.push_back({PmButton::A, PRESS, turns.menu_ms});
    }
    if (turns.partner_command_ms != 0){
        plan.back().wait_ms = turns.partner_command_ms;
        plan.push_back({PmButton::A, PRESS, 0});
    }
    plan.push_back({PmButton::NONE, 0, turns.enemy_ms});
    return plan;
}

std::vector<PmPress> plan_rhythm(uint32_t every_ms, uint32_t part_ms){
    const uint32_t PRESS = 80;
    const uint32_t every = std::max<uint32_t>(every_ms, 2 * PRESS);
    const uint32_t presses = std::max<uint32_t>(part_ms / every, 1);
    return std::vector<PmPress>(presses, PmPress{PmButton::A, PRESS, every - PRESS});
}

std::vector<PmPress> plan_step(uint32_t round, uint32_t step_ms){
    const PmButton first = round % 2 == 0 ? PmButton::STICK_LEFT : PmButton::STICK_RIGHT;
    const PmButton second = round % 2 == 0 ? PmButton::STICK_RIGHT : PmButton::STICK_LEFT;
    return {{first, step_ms, 200}, {second, step_ms, 200}};
}

std::string pm_options_error(PmFight fight, bool try_once){
    if (try_once && fight == PmFight::RHYTHM){
        return "\"Try one round of the turns on time\" is on, but A in a rhythm has no turns on time. Choose a jump or the "
            "hammer under \"How to fight\", or turn the one round off.";
    }
    return "";
}



namespace{

class Test_PaperMario : public UnitTest{
public:
    Test_PaperMario()
        : UnitTest("AIPlaysAll::PaperMario - the turns on time, the rhythm and the steps")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto buttons = [](const std::vector<PmPress>& plan){
            std::string text;
            for (const PmPress& press : plan){
                switch (press.button){
                case PmButton::NONE:        text += '.'; break;
                case PmButton::A:           text += 'A'; break;
                case PmButton::B:           text += 'B'; break;
                case PmButton::STICK_LEFT:  text += '<'; break;
                case PmButton::STICK_RIGHT: text += '>'; break;
                }
            }
            return text;
        };

        {
            const std::vector<PmPress> plan = plan_turns(PmTurns{});
            check(buttons(plan) == "BBAAAAA.", "a jump: " + buttons(plan));
            if (plan.size() == 8){
                check(plan[2].wait_ms == 900 && plan[3].wait_ms == 1100 && plan[4].wait_ms == 3500 && plan[7].wait_ms == 7000,
                    "the menu, the landing, the partner's menu and the enemies' turn");
            }
            check(plan_ms(plan) == 1000 + 1000 + 1200 + 3600 + 2 * 1000 + 7000, "the time of a round: " + std::to_string(plan_ms(plan)));
        }
        {
            PmTurns turns;
            turns.fight = PmFight::HAMMER;
            turns.menu_presses = 3;
            turns.partner_command_ms = 1200;
            const std::vector<PmPress> plan = plan_turns(turns);
            check(buttons(plan) == "BBAAA<AAAA.", "the hammer, and a partner with a command: " + buttons(plan));
            if (plan.size() == 11){
                check(plan[4].wait_ms == 1100 && plan[5].hold_ms == 1300 && plan[5].wait_ms == 3500, "the stick is held and let go");
                check(plan[8].wait_ms == 1200 && plan[9].wait_ms == 0, "the command of the partner");
            }
        }
        {
            PmTurns turns;
            turns.menu_presses = 0;
            check(buttons(plan_turns(turns)) == "BBAAA.", "at least one press to start an attack");
        }

        const std::vector<PmPress> rhythm = plan_rhythm(400, 10000);
        check(rhythm.size() == 25 && plan_ms(rhythm) == 10000 && rhythm[0].hold_ms == 80, "ten seconds of A");
        check(plan_rhythm(0, 0).size() == 1 && plan_ms(plan_rhythm(0, 0)) == 160, "never without a pause");

        check(buttons(plan_step(0, 200)) == "<>" && buttons(plan_step(1, 200)) == "><", "a step and back, in turn");
        check(plan_step(0, 200)[0].hold_ms == plan_step(0, 200)[1].hold_ms, "as far back as it went");

        check(!pm_options_error(PmFight::RHYTHM, true).empty(), "there is no round of A in a rhythm to try");
        check(pm_options_error(PmFight::RHYTHM, false).empty() && pm_options_error(PmFight::JUMP, true).empty()
            && pm_options_error(PmFight::HAMMER, true).empty(), "the other ways to start it");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PaperMario(UnitTestDatabase& database){
    database.add<Test_PaperMario>();
}


void add_paper_mario_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Levels ----");
    list.emplace_back(std::make_unique<PmLevelTrainer_Descriptor>());
}



namespace{

void play(ProControllerContext& context, const std::vector<PmPress>& plan){
    for (const PmPress& press : plan){
        const Milliseconds hold(press.hold_ms);
        const Milliseconds wait(press.wait_ms);
        switch (press.button){
        case PmButton::NONE:        pbf_wait(context, wait); break;
        case PmButton::A:           pbf_press_button(context, BUTTON_A, hold, wait); break;
        case PmButton::B:           pbf_press_button(context, BUTTON_B, hold, wait); break;
        case PmButton::STICK_LEFT:  pbf_move_left_joystick(context, {-1, 0}, hold, wait); break;
        case PmButton::STICK_RIGHT: pbf_move_left_joystick(context, {+1, 0}, hold, wait); break;
        }
    }
    context.wait_for_all_requests();
}

}


PmLevelTrainer_Descriptor::PmLevelTrainer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PaperMarioTTYD:LevelTrainer",
        "Paper Mario: TTYD", "Level Trainer",
        "",
        "Stand where enemies keep coming and win one battle after the other, for Star Points.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::OPTIONAL_,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PmLevelTrainer_Descriptor::Stats : public StatsTracker{
    Stats()
        : minutes(m_stats["Minutes"])
    {
        m_display_order.emplace_back("Minutes");
    }

    std::atomic<uint64_t>& minutes;
};
std::unique_ptr<StatsTracker> PmLevelTrainer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PmLevelTrainer_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PmLevelTrainer>();
}


PmLevelTrainer::PmLevelTrainer()
    : HOW_TO(
        "<b>Before you start:</b> go to the long corridor in the Pirate's Grotto (Chapter 5) with the Bill Blasters at "
        "its end. They keep shooting Bullet Bills, and each one that reaches Mario is a battle: he does not have to go "
        "anywhere. Leave the Bill Blasters alone. The Bombshell Bills in the Palace of Shadow should work the same way, but "
        "they are stronger (3 HP and a defense of 2).<br>"
        "- Wear the badge Chill Out (Dazzle sells it in Rogueport), so that the enemy never strikes first.<br>"
        "- Be strong enough: a Bullet Bill has 2 HP and a defense of 1, so a jump with Ultra Boots beats it even without the "
        "action command.<br>"
        "- Save the game, stand in the corridor, and start this program.<br><br>"
        "A battle gives few Star Points, less for each level of Mario, so this takes hours. At a new level A picks what "
        "the cursor is on (HP, FP or BP). The program does not save the game: do that yourself at a save block when it is "
        "done.<br><br>"
        "Experimental: made from guides, not tried on a Switch yet. Watch the first battles. For enemies that need the "
        "action command, choose a jump or the hammer below and set the times."
    )
    , MINUTES(
        "<b>Minutes:</b><br>How long to go on. 0: until you stop it.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 6000
    )
    , FIGHT(
        "<b>How to fight:</b>",
        {
            {PmFight::RHYTHM,   "rhythm",   "A in a rhythm"},
            {PmFight::JUMP,     "jump",     "Turns on time: jump"},
            {PmFight::HAMMER,   "hammer",   "Turns on time: hammer"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        PmFight::RHYTHM
    )
    , EVERY_MS(
        "<b>A in a rhythm: from one A to the next (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        400, 160, 10000
    )
    , STEP_SECONDS(
        "<b>A step to the side every (seconds):</b><br>And back again. With a turbo button alone, a player saw the "
        "battles stop after a while; a step now and then helped. 0: never. In a battle a step can move the cursor to "
        "another command.",
        LockMode::LOCK_WHILE_RUNNING,
        20, 0, 3600
    )
    , STEP_MS(
        "<b>How long that step is (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        250, 50, 3000
    )
    , QUIET_MINUTES(
        "<b>Stop without a battle for (minutes):</b><br>With a picture of the console: when the scene has not changed for "
        "so long, no battle begins any more. 0: do not look.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 600
    )
    , TRY_ONCE(
        "<b>Try one round of the turns on time:</b><br>To find the times: start it when Mario's menu is open in a battle. "
        "The program plays his turn and the partner's once, and stops.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , MENU_PRESSES(
        "<b>Turns on time: A until the attack starts:</b><br>2: the command and the enemy. 3 when a badge gives Mario more "
        "than one kind of jump or hammer.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 5
    )
    , COMMAND_MS(
        "<b>Turns on time: until the action command (ms):</b><br>From the last A that starts the attack. Jump: until just "
        "before Mario lands on the enemy. Hammer: until he stands in front of it. The number here is a first guess.",
        LockMode::LOCK_WHILE_RUNNING,
        1100, 0, 10000
    )
    , HAMMER_MS(
        "<b>Turns on time: hold the stick for the hammer (ms):</b><br>To the left, until the star lights up. The number here "
        "is a first guess.",
        LockMode::LOCK_WHILE_RUNNING,
        1300, 100, 10000
    )
    , PARTNER_MS(
        "<b>Turns on time: until the partner's menu (ms):</b><br>Rather too long than too short: the menu waits.",
        LockMode::LOCK_WHILE_RUNNING,
        3500, 0, 60000
    )
    , PARTNER_COMMAND_MS(
        "<b>Turns on time: until the partner's action command (ms):</b><br>For a partner whose command is one press of A, "
        "like a headbonk. 0: no command.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 10000
    )
    , ENEMY_MS(
        "<b>Turns on time: the enemies' turn (ms):</b><br>Until Mario's menu is there again. Rather too long than too short.",
        LockMode::LOCK_WHILE_RUNNING,
        7000, 0, 60000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(FIGHT);
    PA_ADD_OPTION(EVERY_MS);
    PA_ADD_OPTION(STEP_SECONDS);
    PA_ADD_OPTION(STEP_MS);
    PA_ADD_OPTION(QUIET_MINUTES);
    PA_ADD_OPTION(TRY_ONCE);
    PA_ADD_OPTION(MENU_PRESSES);
    PA_ADD_OPTION(COMMAND_MS);
    PA_ADD_OPTION(HAMMER_MS);
    PA_ADD_OPTION(PARTNER_MS);
    PA_ADD_OPTION(PARTNER_COMMAND_MS);
    PA_ADD_OPTION(ENEMY_MS);
}

void PmLevelTrainer::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PmLevelTrainer_Descriptor::Stats& stats = env.current_stats<PmLevelTrainer_Descriptor::Stats>();

    PmTurns turns;
    turns.fight = FIGHT;
    turns.menu_presses = (uint8_t)MENU_PRESSES;
    turns.command_ms = (uint16_t)COMMAND_MS;
    turns.hammer_ms = (uint16_t)HAMMER_MS;
    turns.partner_ms = (uint16_t)PARTNER_MS;
    turns.partner_command_ms = (uint16_t)PARTNER_COMMAND_MS;
    turns.enemy_ms = (uint16_t)ENEMY_MS;
    const std::vector<PmPress> plan = turns.fight == PmFight::RHYTHM
        ? plan_rhythm((uint16_t)EVERY_MS, 5000)
        : plan_turns(turns);

    const std::string error = pm_options_error(turns.fight, TRY_ONCE);
    if (!error.empty()){
        throw UserSetupError(env.logger(), error);
    }

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (TRY_ONCE){
        play(context, plan);
        env.log("One round is played. If the action command came too early or too late, change its time.", COLOR_BLUE);
        return;
    }

    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    auto now_ms = [&]{
        return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start
        ).count();
    };
    const uint64_t end_ms = (uint64_t)(uint16_t)MINUTES * 60000;
    const uint64_t step_every_ms = (uint64_t)(uint16_t)STEP_SECONDS * 1000;
    const uint32_t quiet_minutes = (uint16_t)QUIET_MINUTES;
    StillPicture still(180000);
    StillPicture scene((uint64_t)quiet_minutes * 60000, OTHER_PICTURE);
    uint64_t next_step_ms = step_every_ms;
    uint32_t steps = 0;
    uint64_t minutes = 0;

    while (end_ms == 0 || now_ms() < end_ms){
        play(context, plan);

        const uint64_t now = now_ms();
        if (now / 60000 > minutes){
            stats.minutes += now / 60000 - minutes;
            minutes = now / 60000;
            env.update_stats();
        }
        const VideoSnapshot snapshot = env.console.video().snapshot();
        if (snapshot && still.look(now, *snapshot.frame)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The picture has not changed for three minutes: the presses do nothing. Does the console still play "
                "the game?",
                env.console
            );
        }
        if (snapshot && quiet_minutes != 0 && scene.look(now, *snapshot.frame)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "No battle began or ended for " + std::to_string(quiet_minutes) + " minutes. Does Mario still stand where "
                "the enemies come?",
                env.console
            );
        }
        if (step_every_ms != 0 && now >= next_step_ms){
            play(context, plan_step(steps++, (uint16_t)STEP_MS));
            next_step_ms = now + step_every_ms;
        }
    }
    env.log("The time is over. The game is not saved: do that yourself at a save block.", COLOR_BLUE);
}



}
}
