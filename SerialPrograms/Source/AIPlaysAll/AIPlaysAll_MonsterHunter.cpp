/*  AIPlaysAll Monster Hunter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_MonsterHunter.h"
#include "AIPlaysAll_QuriousCrafting.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



void add_monster_hunter_rise_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Monster Hunter Rise ----");
    list.emplace_back(std::make_unique<QuriousCrafting_Descriptor>());
    list.emplace_back(std::make_unique<MhMeldTalismans_Descriptor>());
}
void add_monster_hunter_xx_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Monster Hunter XX / GU ----");
    list.emplace_back(std::make_unique<MhKelbiHorns_Descriptor>());
}



uint64_t plan_ms(const HunterPlan& plan){
    uint64_t total = 0;
    for (const HunterPress& press : plan){
        total += (uint64_t)press.hold_ms + press.wait_ms;
    }
    return total;
}

HunterPlan plan_meld(const MeldTiming& timing){
    const uint32_t press = timing.press_ms;
    return {
        {HunterKey::A,      press, timing.page_ms},     //  this method
        {HunterKey::A,      press, timing.cursor_ms},   //  the material
        {HunterKey::DOWN,   press, timing.cursor_ms},   //  from 0 to as many as can be used
        {HunterKey::A,      press, timing.cursor_ms},
        {HunterKey::UP,     press, timing.cursor_ms},   //  to the button that melds
        {HunterKey::A,      press, timing.page_ms},
        {HunterKey::LEFT,   press, timing.cursor_ms},   //  "Yes"
        {HunterKey::A,      press, timing.page_ms},
        {HunterKey::A,      press, timing.page_ms},     //  the MP Accelerant
    };
}


namespace{

//  A press of the menus, with the 100 ms between two presses and what the game
//  needs on top of that.
HunterPress tap(const KelbiTiming& timing, HunterKey key, uint32_t extra_ms = 0){
    return {key, timing.press_ms, (100 + extra_ms) * timing.menu_percent / 100};
}

}

HunterPlan plan_kelbi_start(const KelbiTiming& timing){
    HunterPlan plan;
    for (HunterKey way : {HunterKey::UP, HunterKey::DOWN}){
        plan.push_back(tap(timing, HunterKey::X));
        plan.push_back(tap(timing, way));
        plan.push_back(tap(timing, HunterKey::A));
        plan.push_back(tap(timing, HunterKey::A));
        plan.push_back({HunterKey::NONE, 0, timing.travel_ms});
    }
    return plan;
}

HunterPlan plan_kelbi_quest(const KelbiTiming& timing){
    HunterPlan plan;
    auto add = [&](HunterKey key, uint32_t extra_ms = 0){
        plan.push_back(tap(timing, key, extra_ms));
    };
    auto wait = [&](uint32_t ms){
        plan.push_back({HunterKey::NONE, 0, ms});
    };

    //  To the counter.
    plan.push_back({HunterKey::RUN, 3000, 0, 0, 1});

    //  The quest: low rank, one star.
    add(HunterKey::A, 900);
    add(HunterKey::B, 700);
    add(HunterKey::A, 400);
    add(HunterKey::UP);
    add(HunterKey::A);
    add(HunterKey::DOWN);
    add(HunterKey::A);
    for (uint32_t c = 0; c < timing.down_to_quest; c++){
        add(HunterKey::DOWN);
    }
    add(HunterKey::A, 200);
    add(HunterKey::A, 1400);
    add(HunterKey::A);

    //  To the gate, and out.
    plan.push_back({HunterKey::RUN, 1000, 0, 0.33, 1});
    plan.push_back({HunterKey::RUN, 3000, 0, -0.5, 1});
    plan.push_back({HunterKey::RUN_A, timing.press_ms, 100, -0.5, 1});
    wait(timing.quest_ms);

    //  Hand in the horns.
    for (HunterKey key : {
        HunterKey::MENU, HunterKey::A, HunterKey::A, HunterKey::UP, HunterKey::UP, HunterKey::A, HunterKey::RIGHT,
        HunterKey::A, HunterKey::A
    }){
        add(key);
    }
    wait(timing.clear_ms);
    wait(timing.rewards_ms);

    //  The rewards, what the quest paid, and no save.
    add(HunterKey::UP);
    add(HunterKey::A);
    add(HunterKey::LEFT);
    for (int c = 0; c < 5; c++){
        add(HunterKey::A, 400);
    }
    add(HunterKey::B, 400);
    add(HunterKey::B);
    wait(timing.village_ms);
    return plan;
}

HunterPlan plan_kelbi_home(const KelbiTiming& timing){
    return {tap(timing, HunterKey::X), tap(timing, HunterKey::A), tap(timing, HunterKey::A)};
}


namespace{

void play_plan(ProControllerContext& context, const HunterPlan& plan, Button menu){
    for (const HunterPress& press : plan){
        const Milliseconds hold(press.hold_ms);
        const Milliseconds wait(press.wait_ms);
        const JoystickPosition stick{press.x, press.y};
        const JoystickPosition center{0, 0};
        switch (press.key){
        case HunterKey::NONE:   pbf_wait(context, wait); break;
        case HunterKey::A:      pbf_press_button(context, BUTTON_A, hold, wait); break;
        case HunterKey::B:      pbf_press_button(context, BUTTON_B, hold, wait); break;
        case HunterKey::X:      pbf_press_button(context, BUTTON_X, hold, wait); break;
        case HunterKey::MENU:   pbf_press_button(context, menu, hold, wait); break;
        case HunterKey::UP:     pbf_press_dpad(context, DPAD_UP, hold, wait); break;
        case HunterKey::DOWN:   pbf_press_dpad(context, DPAD_DOWN, hold, wait); break;
        case HunterKey::LEFT:   pbf_press_dpad(context, DPAD_LEFT, hold, wait); break;
        case HunterKey::RIGHT:  pbf_press_dpad(context, DPAD_RIGHT, hold, wait); break;
        case HunterKey::RUN:
            //  Nothing in between: the next one goes on with R down.
            pbf_controller_state(context, BUTTON_R, DPAD_NONE, stick, center, hold);
            break;
        case HunterKey::RUN_A:
            pbf_controller_state(context, BUTTON_R | BUTTON_A, DPAD_NONE, stick, center, hold);
            pbf_controller_state(context, BUTTON_R, DPAD_NONE, stick, center, wait);
            break;
        }
    }
    //  Let go of everything.
    pbf_wait(context, Milliseconds(50));
}

std::string minutes_and_seconds(uint64_t ms){
    const uint64_t seconds = ms / 1000;
    return std::to_string(seconds / 60) + " min " + std::to_string(seconds % 60) + " s";
}


class Test_MonsterHunter : public UnitTest{
public:
    Test_MonsterHunter()
        : UnitTest("AIPlaysAll::MonsterHunter - the presses of melding and of the Kelbi Horns")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto keys = [](const HunterPlan& plan){
            std::string text;
            for (const HunterPress& press : plan){
                text += "_ABXMudlrRG"[(size_t)press.key];
            }
            return text;
        };

        const MeldTiming meld;
        check(keys(plan_meld(meld)) == "AAdAuAlAA", "one meld: " + keys(plan_meld(meld)));
        check(plan_ms(plan_meld(meld)) == 9 * 100 + 5 * 250 + 4 * 1000, "its time: " + std::to_string(plan_ms(plan_meld(meld))));

        const KelbiTiming kelbi;
        check(keys(plan_kelbi_start(kelbi)) == "XuAA_XdAA_", "to another village and back: " + keys(plan_kelbi_start(kelbi)));
        const HunterPlan quest = plan_kelbi_quest(kelbi);
        check(keys(quest) == "R" "ABAuAdAdddAAA" "RRG_" "MAAuuArAA" "__" "uAlAAAAABB" "_", "one quest: " + keys(quest));
        check(keys(plan_kelbi_home(kelbi)) == "XAA", "to the house");
        //  By the page that it comes from: 3 s to the counter, 13 presses and
        //  3.6 s, 4.2 s to the gate, 12 s, 9 presses, 38 s, 10 presses and
        //  2.4 s, 10 s.
        const uint64_t expected = 3000 + 13 * 200 + 3600 + 4200 + 12000 + 9 * 200 + 38000 + 10 * 200 + 2400 + 10000;
        check(plan_ms(quest) == expected, "its time: " + std::to_string(plan_ms(quest)));
        for (const HunterPress& press : quest){
            check(std::abs(press.x) <= 1 && std::abs(press.y) <= 1, "the stick goes no further than its edge");
        }

        KelbiTiming slow = kelbi;
        slow.menu_percent = 200;
        slow.down_to_quest = 5;
        const HunterPlan slower = plan_kelbi_quest(slow);
        check(slower.size() == quest.size() + 2, "two more presses down");
        //  32 presses with 100 ms after them and 6 s on top, twice as long, and
        //  the two that are new.
        check(plan_ms(slower) == expected + 32 * 100 + 6000 + 2 * 300, "slower menus: " + std::to_string(plan_ms(slower)));

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_MonsterHunter(UnitTestDatabase& database){
    database.add<Test_MonsterHunter>();
}



MhMeldTalismans_Descriptor::MhMeldTalismans_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MonsterHunterRise:MeldTalismans",
        "Monster Hunter Rise", "Meld talismans",
        "",
        "Meld talismans again and again with the same method, each at once with an MP Accelerant.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct MhMeldTalismans_Descriptor::Stats : public StatsTracker{
    Stats()
        : melds(m_stats["Melds"])
    {
        m_display_order.emplace_back("Melds");
    }

    std::atomic<uint64_t>& melds;
};
std::unique_ptr<StatsTracker> MhMeldTalismans_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> MhMeldTalismans_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<MhMeldTalismans>();
}


MhMeldTalismans::MhMeldTalismans()
    : HOW_TO(
        "<b>Before you start:</b> take all your talismans first, so that there is room. Open the list of melding "
        "methods, with the cursor on the method you want (made for Anima and Reincarnation), and have materials "
        "and an MP Accelerant for every meld. Then start this program. It uses as much of the first material as "
        "the game allows. When it is done, take the talismans yourself.<br><br>"
        "Do one meld by hand first: the presses are A (the method), A (the material), down (the most), A, up "
        "(to the button), A, left (Yes), A, A (the MP Accelerant).<br><br>"
        "Experimental: not tried on a Switch yet. The program does not look at the screen: if a press is missed, "
        "make the waits longer."
    )
    , MELDS(
        "<b>Melds:</b><br>How many melds in a row. The game holds ten at a time.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 1, 10
    )
    , PAGE_MS(
        "<b>Wait for a page (ms):</b><br>After a press that opens another page or a question.",
        LockMode::LOCK_WHILE_RUNNING,
        1000, 200, 10000
    )
    , CURSOR_MS(
        "<b>Wait for the cursor (ms):</b><br>After every other press.",
        LockMode::LOCK_WHILE_RUNNING,
        250, 50, 5000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MELDS);
    PA_ADD_OPTION(PAGE_MS);
    PA_ADD_OPTION(CURSOR_MS);
}

void MhMeldTalismans::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    MhMeldTalismans_Descriptor::Stats& stats = env.current_stats<MhMeldTalismans_Descriptor::Stats>();

    MeldTiming timing;
    timing.page_ms = (uint16_t)PAGE_MS;
    timing.cursor_ms = (uint16_t)CURSOR_MS;
    const HunterPlan plan = plan_meld(timing);
    const uint16_t melds = MELDS;
    env.log(std::to_string(melds) + " melds, about " + minutes_and_seconds(plan_ms(plan) * melds) + ".", COLOR_BLUE);

    ProControllerContext context(scope, env.console.controller<ProController>());
    for (uint16_t meld = 0; meld < melds; meld++){
        play_plan(context, plan, BUTTON_PLUS);
        context.wait_for_all_requests();
        stats.melds++;
        env.update_stats();
    }
    env.log("The melding is done. Take the talismans and look at them.", COLOR_BLUE);
}



MhKelbiHorns_Descriptor::MhKelbiHorns_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MonsterHunterXX:KelbiHorns",
        "Monster Hunter XX / GU", "Kelbi Horns for talismans",
        "",
        "Hand in Kelbi Horns ten times in a row, so that ten melds of talismans are ready.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct MhKelbiHorns_Descriptor::Stats : public StatsTracker{
    Stats()
        : quests(m_stats["Quests"])
    {
        m_display_order.emplace_back("Quests");
    }

    std::atomic<uint64_t>& quests;
};
std::unique_ptr<StatsTracker> MhKelbiHorns_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> MhKelbiHorns_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<MhKelbiHorns>();
}


MhKelbiHorns::MhKelbiHorns()
    : HOW_TO(
        "<b>Before you start:</b> this works on the quest of one star, low rank, that asks for 3 Kelbi Horns. Put "
        "30 or more Kelbi Horns in the first place of your item pouch, and save on the bed of your house in "
        "Bherna. Then order ten melds of talismans, go back to your house and start this program there. Each quest "
        "that is done makes one meld ready, and takes about 80 seconds. Your Hunter Rank must not go up on the "
        "way: its message takes extra presses.<br><br>"
        "The program does not save. When it is done, look at the talismans at the Housekeeper. Is there a good one, "
        "then save. If not, close the game without saving: you have your horns and points back and can start "
        "again.<br><br>"
        "Experimental: not tried by us on a Switch. The steps and their times come from a player with the Japanese "
        "game (XX), downloaded to the console. Whether the list of quests of Generations Ultimate is the same is not "
        "known. The program does not look at the screen, so stay with it for the first quest. If a load takes "
        "longer on your console, for example from a cartridge or an SD card, make its wait longer."
    )
    , QUESTS(
        "<b>Quests:</b><br>One for every meld that you ordered. Each takes 3 Kelbi Horns.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 1, 99
    )
    , FIX_PLACE(
        "<b>Go to another village and back first:</b><br>So that your hunter stands at the same place every time. "
        "The way to the counter is counted from there.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , MENU_BUTTON(
        "<b>Button of the menu during a quest:</b><br>+ as the game comes. The player that the steps come from had "
        "+ and - the other way round in the options of the game.",
        {
            {MenuButton::PLUS,  "plus",     "+"},
            {MenuButton::MINUS, "minus",    "-"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        MenuButton::PLUS
    )
    , DOWN(
        "<b>Down to the quest:</b><br>How many presses down from the top of the list of quests with one star.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 40
    )
    , MENU_PERCENT(
        "<b>Waits in the menus (%):</b><br>200 waits twice as long after every press. Try this if a press is missed.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 50, 500
    )
    , TRAVEL_MS(
        "<b>Wait for another village (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        7000, 1000, 60000
    )
    , QUEST_MS(
        "<b>Wait for the quest to load (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        12000, 1000, 60000
    )
    , CLEAR_MS(
        "<b>Wait after the horns (ms):</b><br>Until the quest ends by itself.",
        LockMode::LOCK_WHILE_RUNNING,
        20000, 1000, 60000
    )
    , REWARDS_MS(
        "<b>Wait for the rewards (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        18000, 1000, 60000
    )
    , VILLAGE_MS(
        "<b>Wait for your village to load (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        10000, 1000, 60000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(QUESTS);
    PA_ADD_OPTION(FIX_PLACE);
    PA_ADD_OPTION(MENU_BUTTON);
    PA_ADD_OPTION(DOWN);
    PA_ADD_OPTION(MENU_PERCENT);
    PA_ADD_OPTION(TRAVEL_MS);
    PA_ADD_OPTION(QUEST_MS);
    PA_ADD_OPTION(CLEAR_MS);
    PA_ADD_OPTION(REWARDS_MS);
    PA_ADD_OPTION(VILLAGE_MS);
}

void MhKelbiHorns::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    MhKelbiHorns_Descriptor::Stats& stats = env.current_stats<MhKelbiHorns_Descriptor::Stats>();

    KelbiTiming timing;
    timing.menu_percent = (uint16_t)MENU_PERCENT;
    timing.travel_ms = (uint16_t)TRAVEL_MS;
    timing.quest_ms = (uint16_t)QUEST_MS;
    timing.clear_ms = (uint16_t)CLEAR_MS;
    timing.rewards_ms = (uint16_t)REWARDS_MS;
    timing.village_ms = (uint16_t)VILLAGE_MS;
    timing.down_to_quest = (uint8_t)DOWN;
    const Button menu = MENU_BUTTON == MenuButton::MINUS ? BUTTON_MINUS : BUTTON_PLUS;
    const HunterPlan plan = plan_kelbi_quest(timing);
    const uint8_t quests = QUESTS;
    env.log(std::to_string(quests) + " quests, about " + minutes_and_seconds(plan_ms(plan) * quests) + ".", COLOR_BLUE);

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (FIX_PLACE){
        play_plan(context, plan_kelbi_start(timing), menu);
    }
    for (uint8_t quest = 0; quest < quests; quest++){
        env.log("Quest " + std::to_string(quest + 1) + " of " + std::to_string(quests) + ".");
        play_plan(context, plan, menu);
        context.wait_for_all_requests();
        stats.quests++;
        env.update_stats();
    }
    play_plan(context, plan_kelbi_home(timing), menu);
    context.wait_for_all_requests();
    env.log("The quests are done. Look at the talismans at the Housekeeper, and save if there is a good one.", COLOR_BLUE);
}



}
}
