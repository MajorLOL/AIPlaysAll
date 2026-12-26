/*  AIPlaysAll Mega Man Battle Network 5
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <set>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "AIPlaysAll_BattleNetwork5.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


namespace{

//  Walking until a battle starts: how long at once, and how many times
//  without one before the program stops.
constexpr uint32_t WALK_MS = 60000;
constexpr int MAX_WALKS = 4;

//  Shooting: how long before the next Custom Screen (its gauge is full by
//  then), and how many times before the program stops.
constexpr uint32_t SHOOT_MS = 15000;
constexpr int MAX_SHOOTS = 8;

//  From A at the trader to its list of chips, and from there to the reward.
constexpr uint32_t TRADER_OPENS_MS = 15000;
constexpr uint32_t TRADE_MS = 25000;

//  The end of the Number Trader: B reads what it says too, and answers "No" to
//  another number. A would open the digits again, and B does not close those.
PadPlan plan_bn5_last_number(uint32_t talk_ms){
    return plan_mash(BUTTON_B, talk_ms, 80, 420);
}

}



const std::vector<Bn5Number>& bn5_numbers(){
    //  The numbers of the Game Boy Advance version, which the collection has.
    //  (Double Team DS has more, which do not work here.) From the list of
    //  The Rockman EXE Zone and four others, compared on 25 December 2026.
    static const std::vector<Bn5Number> NUMBERS{
        {"35607360", "AntiElec *"},
        {"73877466", "AntiFire *"},
        {"05068930", "AntiNavi V"},
        {"44213168", "AntiRecv P"},
        {"10386794", "AntiSwrd R"},
        {"25465278", "AntiWatr *"},
        {"10133670", "AntiWood *"},
        {"07765623", "CusVolt3 G"},
        {"68799876", "DarkInvs *"},
        {"91098051", "DjangoSP D"},
        {"83143652", "FstGauge *"},
        {"52052687", "Geddon3 V"},
        {"68942679", "GrabRvng P"},
        {"35321321", "GunDelS3 O"},
        {"18746897", "Recov300 Y"},
        {"48958798", "Static S"},
        {"63231870", "AttckMAX (yellow)"},
        {"79877132", "Beat (blue)"},
        {"30112002", "BodyPack (green)"},
        {"50364410", "BugFix"},
        {"80246758", "BustPack (blue)"},
        {"87412146", "ChargMAX (white)"},
        {"15595587", "Custom2 (blue)"},
        {"31084443", "HP+50 (yellow)"},
        {"90630807", "HP+200 (pink)"},
        {"48785625", "HP+300 (pink)"},
        {"13926561", "HP+300 (white)"},
        {"03419893", "HP+400 (pink)"},
        {"45654128", "HP+400 (yellow)"},
        {"50906652", "HP+500 (pink)"},
        {"72846472", "HP+500 (white)"},
        {"97513648", "MegFldr2 (green)"},
        {"09609807", "Rush (yellow)"},
        {"28256341", "SoulT+1 (yellow)"},
        {"36695497", "SpeedMAX (pink)"},
        {"54288793", "Tango (green)"},
        {"12541883", "SpinBlue"},
        {"78987728", "SpinGrn"},
        {"30356451", "SpinRed"},
        {"12118790", "FullEnrg"},
        {"90914896", "FullEnrg"},
        //  Only in the lists that are copies of each other.
        {"12117890", "MiniEnrg"},
        {"29789661", "LocEnemy"},
        {"46551130", "LocEnemy"},
        {"52533649", "LocEnemy"},
        {"57950199", "SneakRun"},
        {"64892292", "SneakRun"},
        {"28706568", "Unlocker"},
        {"64664560", "Unlocker"},
        {"73978713", "Unlocker"},
        {"00798216", "Untrap"},
        {"34513460", "Untrap"},
    };
    return NUMBERS;
}


PadPlan plan_bn5_number(const std::string& number, uint32_t press_ms){
    PadPlan plan;
    for (char c : number){
        const int digit = std::clamp(c - '0', 0, 9);
        const bool up = digit <= 5;
        const int presses = up ? digit : 10 - digit;
        for (int press = 0; press < presses; press++){
            plan.emplace_back(pad_dpad(up ? DPAD_UP : DPAD_DOWN, press_ms, press_ms));
        }
        //  To the next digit, and from the last one to OK.
        plan.emplace_back(pad_dpad(DPAD_RIGHT, press_ms, press_ms));
    }
    plan.emplace_back(pad_button(BUTTON_A, press_ms, press_ms));
    return plan;
}

PadPlan plan_bn5_walk(Bn5Walk way, bool other_way, uint32_t duration_ms){
    DpadPosition first = DPAD_UP_RIGHT;
    DpadPosition second = DPAD_DOWN_LEFT;
    switch (way){
    case Bn5Walk::TO_UPPER_RIGHT:
        break;
    case Bn5Walk::TO_UPPER_LEFT:
        first = DPAD_UP_LEFT;
        second = DPAD_DOWN_RIGHT;
        break;
    case Bn5Walk::LEFT_RIGHT:
        first = DPAD_LEFT;
        second = DPAD_RIGHT;
        break;
    case Bn5Walk::UP_DOWN:
        first = DPAD_UP;
        second = DPAD_DOWN;
        break;
    }
    if (other_way){
        std::swap(first, second);
    }
    //  B held: running.
    PadPress there = pad_dpad(first, 600, 0);
    PadPress back = pad_dpad(second, 600, 0);
    there.buttons = BUTTON_B;
    back.buttons = BUTTON_B;

    //  Half a leg first and last: the start is the middle.
    PadPlan plan;
    plan.emplace_back(there);
    plan.back().hold_ms /= 2;
    for (uint32_t time = 0; time == 0 || time < duration_ms; time += there.hold_ms + back.hold_ms){
        plan.emplace_back(back);
        plan.emplace_back(there);
    }
    plan.emplace_back(back);
    plan.back().hold_ms /= 2;
    return plan;
}

PadPlan plan_bn5_no_chips(){
    //  PLUS puts the cursor on OK.
    return {
        pad_button(BUTTON_PLUS, 80, 220),
        pad_button(BUTTON_A, 80, 220),
    };
}

PadPlan plan_bn5_no_chips_again(){
    //  R opens the Custom Screen when its gauge is full. In the Custom Screen
    //  it shows what a chip does, and B closes that. (Not L: that is for
    //  running away.) PLUS twice: on OK it stays on OK, and a battle that goes
    //  on after all is paused and goes on again.
    return {
        pad_button(BUTTON_R, 80, 1200),
        pad_button(BUTTON_B, 80, 420),
        pad_button(BUTTON_PLUS, 80, 420),
        pad_button(BUTTON_PLUS, 80, 420),
        pad_button(BUTTON_A, 80, 220),
    };
}

PadPlan plan_bn5_shoot(uint32_t duration_ms){
    //  From the middle row: up, back, down, back.
    static const DpadPosition MOVES[] = {DPAD_UP, DPAD_DOWN, DPAD_DOWN, DPAD_UP};
    PadPlan lap;
    for (DpadPosition move : MOVES){
        lap.emplace_back(pad_dpad(move, 64, 120));
        for (int shot = 0; shot < 3; shot++){
            lap.emplace_back(pad_button(BUTTON_B, 64, 120));
        }
        lap.emplace_back(pad_button(BUTTON_A, 64, 120));
    }
    const uint64_t lap_ms = plan_ms(lap);
    PadPlan plan;
    for (uint64_t time = 0; time == 0 || time < duration_ms; time += lap_ms){
        plan.insert(plan.end(), lap.begin(), lap.end());
    }
    return plan;
}



namespace{

//  The digits as the game keeps them: the presses of a plan, played on it.
class MadeUpNumberTrader{
public:
    void press(const PadPress& press){
        //  In the talk A opens the digits, as "Yes" to another number too. B
        //  is "No" there, and does nothing on the digits.
        if (!m_digits_open){
            m_digits_open = press.buttons == BUTTON_A;
            return;
        }
        if (press.dpad == DPAD_RIGHT){
            m_cursor = (m_cursor + 1) % 9;
        }
        if (press.dpad == DPAD_LEFT){
            m_cursor = (m_cursor + 8) % 9;
        }
        if (m_cursor < 8 && press.dpad == DPAD_UP){
            m_digits[m_cursor] = m_digits[m_cursor] == '9' ? '0' : (char)(m_digits[m_cursor] + 1);
        }
        if (m_cursor < 8 && press.dpad == DPAD_DOWN){
            m_digits[m_cursor] = m_digits[m_cursor] == '0' ? '9' : (char)(m_digits[m_cursor] - 1);
        }
        //  Only on OK.
        if (m_cursor == 8 && press.buttons == BUTTON_A){
            m_entered.push_back(m_digits);
            m_digits = "00000000";
            m_cursor = 0;
            m_digits_open = false;
        }
    }
    const std::vector<std::string>& entered() const{ return m_entered; }
    bool digits_open() const{ return m_digits_open; }

private:
    bool m_digits_open = false;
    std::string m_digits = "00000000";
    size_t m_cursor = 0;
    std::vector<std::string> m_entered;
};


class Test_BattleNetwork5 : public UnitTest{
public:
    Test_BattleNetwork5()
        : UnitTest("AIPlaysAll::BattleNetwork5 - the numbers, the walk and the shots")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The numbers: 8 digits, none twice.
        std::set<std::string> seen;
        for (const Bn5Number& number : bn5_numbers()){
            const std::string digits = number.digits;
            check(
                digits.size() == 8 && std::all_of(digits.begin(), digits.end(), [](char c){ return c >= '0' && c <= '9'; }),
                "not 8 digits: " + digits
            );
            check(seen.insert(digits).second, "twice in the list: " + digits);
            check(number.reward[0] != 0, "no reward: " + digits);
        }
        check(seen.size() == 52, "52 numbers: " + std::to_string(seen.size()));

        //  All of them, one after the other, with A's in between: the trader
        //  gets exactly these numbers.
        MadeUpNumberTrader trader;
        for (const Bn5Number& number : bn5_numbers()){
            for (const PadPress& press : plan_mash(BUTTON_A, 2000)){
                trader.press(press);
            }
            for (const PadPress& press : plan_bn5_number(number.digits, 64)){
                trader.press(press);
            }
        }
        check(trader.entered().size() == bn5_numbers().size(), "every number is entered once: " + std::to_string(trader.entered().size()));
        for (size_t c = 0; c < std::min(trader.entered().size(), bn5_numbers().size()); c++){
            check(
                trader.entered()[c] == bn5_numbers()[c].digits,
                std::string("entered ") + trader.entered()[c] + " instead of " + bn5_numbers()[c].digits
            );
        }
        for (const PadPress& press : plan_bn5_last_number(2000)){
            trader.press(press);
        }
        check(!trader.digits_open(), "the digits are closed at the end");
        //  The short way around: 9 is one press down.
        check(plan_bn5_number("90000000", 64).size() == 1 + 8 + 1, "one press for a 9");
        check(plan_bn5_number("50000000", 64).size() == 5 + 8 + 1, "five presses for a 5");

        //  The walk ends where it started, stays near it, and is on the one
        //  side of it as long as on the other.
        for (Bn5Walk way : {Bn5Walk::TO_UPPER_RIGHT, Bn5Walk::TO_UPPER_LEFT, Bn5Walk::LEFT_RIGHT, Bn5Walk::UP_DOWN}){
            const PadPlan walk = plan_bn5_walk(way, false, 5000);
            const PadPlan other = plan_bn5_walk(way, true, 5000);
            check(walk.front().dpad != other.front().dpad && walk.size() == other.size(), "the other side first");
            std::set<DpadPosition> ways;
            int place = 0;
            int64_t sum = 0;
            for (const PadPress& press : walk){
                ways.insert(press.dpad);
                const int step = press.dpad == walk.front().dpad ? 1 : -1;
                for (uint32_t ms = 0; ms < press.hold_ms; ms++){
                    place += step;
                    sum += place;
                    check(place >= -300 && place <= 300, "too far from the start");
                }
                check(press.buttons == BUTTON_B, "running, not walking");
            }
            check(ways.size() == 2, "to and fro");
            check(place == 0, "the walk ends where it started");
            check(std::abs(sum) <= 300 * 300, "as long on both sides, but for one leg: " + std::to_string(sum));
            check(plan_ms(walk) >= 5000 && plan_ms(walk) < 7000, "about five seconds: " + std::to_string(plan_ms(walk)));
        }

        //  The first Custom Screen: PLUS once. Later the battle can be going
        //  on, where PLUS pauses it: an even number of them. Never L.
        size_t pluses = 0;
        for (const PadPress& press : plan_bn5_no_chips_again()){
            pluses += press.buttons == BUTTON_PLUS ? 1 : 0;
            check(press.buttons != BUTTON_L, "L runs away");
        }
        check(pluses == 2, "PLUS twice");
        check(plan_bn5_no_chips_again().back().buttons == BUTTON_A && plan_bn5_no_chips().back().buttons == BUTTON_A, "A on OK");

        //  The shots come from all three rows, and a lap ends in the middle.
        const PadPlan shoot = plan_bn5_shoot(0);
        int row = 0;
        std::set<int> rows;
        for (const PadPress& press : shoot){
            row += press.dpad == DPAD_UP ? 1 : press.dpad == DPAD_DOWN ? -1 : 0;
            if (press.buttons == BUTTON_B){
                rows.insert(row);
            }
        }
        check(rows == std::set<int>({-1, 0, 1}), "shots from all three rows");
        check(row == 0, "a lap ends in the middle row");
        check(plan_ms(plan_bn5_shoot(15000)) >= 15000, "long enough");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_BattleNetwork5(UnitTestDatabase& database){
    database.add<Test_BattleNetwork5>();
}


void add_battle_network_5_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Battle Network 5 ----");
    list.emplace_back(std::make_unique<Bn5BattleFarm_Descriptor>());
    list.emplace_back(std::make_unique<Bn5ChipTrader_Descriptor>());
    list.emplace_back(std::make_unique<Bn5NumberTrader_Descriptor>());
}



Bn5NumberTrader_Descriptor::Bn5NumberTrader_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MegaManBN5:NumberTrader",
        "Mega Man BN5", "Number Trader",
        "",
        "Type all the known numbers into the Number Trader, for the chips and the parts they give.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct Bn5NumberTrader_Descriptor::Stats : public StatsTracker{
    Stats()
        : numbers(m_stats["Numbers"])
    {
        m_display_order.emplace_back("Numbers");
    }

    std::atomic<uint64_t>& numbers;
};
std::unique_ptr<StatsTracker> Bn5NumberTrader_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Bn5NumberTrader_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Bn5NumberTrader>();
}


Bn5NumberTrader::Bn5NumberTrader()
    : HOW_TO(
        "<b>Before you start:</b> stand in front of the Number Trader in Higsby's shop, facing it, and close "
        "what it says. The program types 52 numbers, one after the other, which takes about a quarter of an "
        "hour: 16 chips, 20 parts for the Navi Customizer, the three Spin items and 13 SubChips. A number that "
        "was used before, or that the game does not know, does no harm.<br><br>"
        "Some of these chips and parts are strong: they make the story a lot easier. Save when it is done.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , FIRST(
        "<b>Start with number:</b><br>1 for all of them. The log says which number is typed, so you can go on "
        "from there.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, (uint16_t)bn5_numbers().size()
    )
    , TALK_MS(
        "<b>Time for the talk (ms):</b><br>How long A is pressed after a number, until the digits are back. "
        "Make it longer if the first digits of a number go wrong.",
        LockMode::LOCK_WHILE_RUNNING,
        12000, 3000, 60000
    )
    , PRESS_MS(
        "<b>Length of a press (ms):</b><br>And of the pause after it, on the digits. Make it longer if digits "
        "are missed.",
        LockMode::LOCK_WHILE_RUNNING,
        80, 40, 200
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(FIRST);
    PA_ADD_OPTION(TALK_MS);
    PA_ADD_OPTION(PRESS_MS);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void Bn5NumberTrader::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Bn5NumberTrader_Descriptor::Stats& stats = env.current_stats<Bn5NumberTrader_Descriptor::Stats>();
    const std::vector<Bn5Number>& numbers = bn5_numbers();
    const PadPlan talk = plan_mash(BUTTON_A, (uint16_t)TALK_MS);

    for (size_t c = (size_t)(uint16_t)FIRST - 1; c < numbers.size(); c++){
        //  To the first digit: on a digit, A does nothing.
        press_plan(context, talk);
        context.wait_for_all_requests();
        env.log(
            "Number " + std::to_string(c + 1) + " of " + std::to_string(numbers.size()) + ": "
                + numbers[c].digits + " (" + numbers[c].reward + ")",
            COLOR_BLUE
        );
        press_plan(context, plan_bn5_number(numbers[c].digits, (uint16_t)PRESS_MS));
        context.wait_for_all_requests();
        stats.numbers++;
        env.update_stats();
    }

    press_plan(context, plan_bn5_last_number((uint16_t)TALK_MS));
    context.wait_for_all_requests();
    env.log("All the numbers are typed.", COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



Bn5ChipTrader_Descriptor::Bn5ChipTrader_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MegaManBN5:ChipTrader",
        "Mega Man BN5", "Chip Trader",
        "",
        "Put the chips you have most of into a Chip Trader, again and again.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct Bn5ChipTrader_Descriptor::Stats : public StatsTracker{
    Stats()
        : trades(m_stats["Trades"])
    {
        m_display_order.emplace_back("Trades");
    }

    std::atomic<uint64_t>& trades;
};
std::unique_ptr<StatsTracker> Bn5ChipTrader_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Bn5ChipTrader_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Bn5ChipTrader>();
}


Bn5ChipTrader::Bn5ChipTrader()
    : HOW_TO(
        "<b>Before you start:</b> stand in front of a Chip Trader, facing it, and close what it says. The "
        "trader for 3 chips (Higsby's shop) and the ones for 10 chips both work.<br><br>"
        "<b>The chips are gone after a trade.</b> The program always puts in the chips at the top of the "
        "trader's list. Do one trade by hand first and look at what is at the top. Chips in a folder are not "
        "in that list, so put the ones you want to keep in a folder. Save before you start: some games of the "
        "series save by themselves after a trade.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , TRADES(
        "<b>Trades:</b><br>The program stops sooner when there are not enough chips left.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 1, 9999
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(TRADES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void Bn5ChipTrader::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Bn5ChipTrader_Descriptor::Stats& stats = env.current_stats<Bn5ChipTrader_Descriptor::Stats>();

    uint32_t trades = 0;
    while (trades < (uint16_t)TRADES){
        //  A for all of it: "Yes" is the first answer, and in the list A
        //  takes the chip at the top.
        if (!press_until_plain_screen(env.console, context, plan_mash(BUTTON_A, TRADER_OPENS_MS))){
            if (trades == 0){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The Chip Trader did not open its list of chips. Stand in front of it, facing it, with enough "
                    "chips that are not in a folder.",
                    env.console
                );
            }
            env.log("The Chip Trader no longer opens its list: not enough chips left.", COLOR_ORANGE);
            break;
        }
        if (!press_until_plain_screen(env.console, context, plan_mash(BUTTON_A, TRADE_MS))){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The Chip Trader did not come back from its list of chips.",
                env.console
            );
        }
        trades++;
        stats.trades++;
        env.update_stats();
        env.log("Trades: " + std::to_string(trades), COLOR_BLUE);
    }

    //  B: read what came out, and "No" to another one.
    press_plan(context, plan_mash(BUTTON_B, 6000, 80, 420));
    context.wait_for_all_requests();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



Bn5BattleFarm_Descriptor::Bn5BattleFarm_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MegaManBN5:BattleFarm",
        "Mega Man BN5", "Battle Farm",
        "",
        "Walk to and fro for battles and win them with the MegaBuster, for zenny, chips and BugFrags.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct Bn5BattleFarm_Descriptor::Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , retries(m_stats["Retries"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Retries", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& retries;
};
std::unique_ptr<StatsTracker> Bn5BattleFarm_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Bn5BattleFarm_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<Bn5BattleFarm>();
}


Bn5BattleFarm::Bn5BattleFarm()
    : HOW_TO(
        "<b>Before you start:</b> turn Buster MAX on in the menu of the collection: each shot does 100 times the "
        "damage. Jack in, go to a straight piece of road without people, objects, warps or Mystery Data on it, "
        "and save there. Start the program with nothing open.<br><br>"
        "Mega Man runs to and fro until a battle starts, picks no chips, and shoots from all three rows until "
        "the battle is over. His HP does not come back between battles, so choose a place where the viruses "
        "hardly hurt him. The program does not see a defeat, and everything since the last save is gone then: do "
        "a number of battles, heal, save and start it again.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , BATTLES(
        "<b>Battles:</b><br>0 goes on until you stop the program.",
        LockMode::UNLOCK_WHILE_RUNNING,
        20, 0, 60000
    )
    , WALK(
        "<b>Run to and fro:</b><br>Along the road.",
        {
            {Bn5Walk::TO_UPPER_RIGHT, "upper-right", "Lower left and upper right"},
            {Bn5Walk::TO_UPPER_LEFT, "upper-left", "Lower right and upper left"},
            {Bn5Walk::LEFT_RIGHT, "left-right", "Left and right"},
            {Bn5Walk::UP_DOWN, "up-down", "Up and down"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Bn5Walk::TO_UPPER_RIGHT
    )
    , START_MS(
        "<b>Time until the Custom Screen (ms):</b><br>From the flash at the start of a battle until the chips "
        "can be picked.",
        LockMode::LOCK_WHILE_RUNNING,
        4000, 1000, 15000
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(WALK);
    PA_ADD_OPTION(START_MS);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void Bn5BattleFarm::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Bn5BattleFarm_Descriptor::Stats& stats = env.current_stats<Bn5BattleFarm_Descriptor::Stats>();
    const PadPlan shots = plan_bn5_shoot(SHOOT_MS);
    PadPlan shoot = plan_bn5_no_chips();
    PadPlan shoot_again = plan_bn5_no_chips_again();
    shoot.insert(shoot.end(), shots.begin(), shots.end());
    shoot_again.insert(shoot_again.end(), shots.begin(), shots.end());

    for (uint32_t battles = 0; (uint16_t)BATTLES == 0 || battles < (uint16_t)BATTLES;){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        //  The other side first after each battle.
        const PadPlan walk = plan_bn5_walk(WALK, battles % 2 != 0, WALK_MS);
        int walks = 0;
        while (!press_until_plain_screen(env.console, context, walk)){
            stats.retries++;
            env.update_stats();
            if (++walks >= MAX_WALKS){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "No battle started in " + std::to_string(MAX_WALKS * WALK_MS / 60000) + " minutes of running to "
                    "and fro. Is there a way to run, or was Mega Man deleted?",
                    env.console
                );
            }
            env.log("No battle yet. Closing whatever is open.", COLOR_ORANGE);
            press_plan(context, plan_mash(BUTTON_B, 3000, 80, 420));
        }
        env.log("Battle " + std::to_string(battles + 1), COLOR_PURPLE);
        pbf_wait(context, Milliseconds((uint16_t)START_MS));

        int shoots = 0;
        while (!press_until_plain_screen(env.console, context, shoots == 0 ? shoot : shoot_again)){
            stats.retries++;
            env.update_stats();
            if (++shoots >= MAX_SHOOTS){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The battle does not end. Is Buster MAX on in the menu of the collection?",
                    env.console
                );
            }
            env.log("The battle is not over yet. The next Custom Screen, and shooting on.", COLOR_ORANGE);
        }
        battles++;
        stats.battles++;
        env.update_stats();
        pbf_wait(context, Milliseconds(500));
        context.wait_for_all_requests();
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



}
}
