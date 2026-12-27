/*  AIPlaysAll Animal Crossing: New Horizons
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_AnimalCrossing.h"
#include "AIPlaysAll_IslandFinder.h"
#include "AIPlaysAll_VillagerHunter.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



std::vector<AcPress> plan_crafts(uint32_t count, uint32_t down, const CraftTiming& timing){
    std::vector<AcPress> plan;
    plan.reserve((size_t)count * (4 + down));
    for (uint32_t craft = 0; craft < count; craft++){
        //  The workbench: its list of recipes opens.
        plan.push_back({AcButton::A, timing.press_ms, timing.open_ms});
        for (uint32_t step = 0; step < down; step++){
            plan.push_back({AcButton::DOWN, timing.press_ms, timing.menu_ms});
        }
        //  The recipe, then "Craft it!".
        plan.push_back({AcButton::A, timing.press_ms, timing.menu_ms});
        plan.push_back({AcButton::A, timing.press_ms, timing.craft_ms});
        //  What the player says about it.
        plan.push_back({AcButton::B, timing.press_ms, timing.close_ms});
    }
    return plan;
}

uint64_t plan_ms(const std::vector<AcPress>& plan){
    uint64_t total = 0;
    for (const AcPress& press : plan){
        total += (uint64_t)press.hold_ms + press.wait_ms;
    }
    return total;
}

uint64_t wish_count(uint32_t minutes, uint32_t every_ms){
    if (every_ms == 0){
        return 0;
    }
    return (uint64_t)minutes * 60000 / every_ms;
}



namespace{

class Test_AnimalCrossing : public UnitTest{
public:
    Test_AnimalCrossing()
        : UnitTest("AIPlaysAll::AnimalCrossing - the presses of crafting in bulk and of wishing on stars")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        const CraftTiming timing;
        check(plan_crafts(0, 3, timing).empty(), "no crafts, no presses");

        //  One craft at the top of the list: A, A, A, B.
        const std::vector<AcPress> one = plan_crafts(1, 0, timing);
        check(one.size() == 4, "one craft: four presses: " + std::to_string(one.size()));
        if (one.size() == 4){
            check(one[0].button == AcButton::A && one[0].wait_ms == timing.open_ms, "first the workbench");
            check(one[1].button == AcButton::A && one[1].wait_ms == timing.menu_ms, "then the recipe");
            check(one[2].button == AcButton::A && one[2].wait_ms == timing.craft_ms, "then Craft it, and its wait");
            check(one[3].button == AcButton::B && one[3].wait_ms == timing.close_ms, "then B closes it");
        }

        //  Three crafts, two below the top: the downs before each pick.
        const std::vector<AcPress> three = plan_crafts(3, 2, timing);
        check(three.size() == 3 * 6, "three crafts with two downs: " + std::to_string(three.size()));
        size_t downs = 0;
        size_t bs = 0;
        for (const AcPress& press : three){
            downs += press.button == AcButton::DOWN ? 1 : 0;
            bs += press.button == AcButton::B ? 1 : 0;
        }
        check(downs == 6 && bs == 3, "two downs and one B a craft");
        check(three.size() > 3 && three[1].button == AcButton::DOWN && three[3].button == AcButton::A,
            "the downs come between the workbench and the recipe");

        //  The time: the holds and the waits.
        //  Six presses a craft: A, two downs, A, A, B.
        const uint64_t per_craft = 6ull * timing.press_ms + timing.open_ms + 3ull * timing.menu_ms + timing.craft_ms + timing.close_ms;
        check(plan_ms(three) == 3 * per_craft, "the time of three crafts: " + std::to_string(plan_ms(three)));

        //  The wishes.
        check(wish_count(60, 500) == 7200, "an hour at one A every half second");
        check(wish_count(1, 0) == 0, "no wait, no wishes");
        check(wish_count(0, 500) == 0, "no minutes, no wishes");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_AnimalCrossing(UnitTestDatabase& database){
    database.add<Test_AnimalCrossing>();
}


void add_animal_crossing_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Animal Crossing ----");
    list.emplace_back(std::make_unique<AcIslandFinder_Descriptor>());
    list.emplace_back(std::make_unique<AcWishOnStars_Descriptor>());
    list.emplace_back(std::make_unique<AcCraftInBulk_Descriptor>());
    add_villager_hunter_programs(list);
}



AcWishOnStars_Descriptor::AcWishOnStars_Descriptor()
    : SingleSwitchProgramDescriptor(
        "AnimalCrossingNH:WishOnStars",
        "Animal Crossing NH", "Wish on stars",
        "",
        "Look at the sky on a night with shooting stars and wish on every star that goes by.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct AcWishOnStars_Descriptor::Stats : public StatsTracker{
    Stats()
        : wishes(m_stats["Wishes"])
    {
        m_display_order.emplace_back("Wishes");
    }

    std::atomic<uint64_t>& wishes;
};
std::unique_ptr<StatsTracker> AcWishOnStars_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> AcWishOnStars_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<AcWishOnStars>();
}


AcWishOnStars::AcWishOnStars()
    : HOW_TO(
        "<b>Before you start:</b> on a night with shooting stars (from 7 PM to 4 AM, when a villager or "
        "Celeste says there will be some), stand on the beach or in an open place with nothing in your hands "
        "and nothing above you. The program holds the right stick up, so you look at the sky, and presses A "
        "now and then: a press while a star goes by is a wish. Every wish leaves a star fragment on the beach "
        "the next day.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , MINUTES(
        "<b>Minutes:</b><br>How long to look at the sky.",
        LockMode::LOCK_WHILE_RUNNING,
        60, 1, 600
    )
    , EVERY_MS(
        "<b>A every (ms):</b><br>The time between two presses of A. A star is in the sky for about a second.",
        LockMode::LOCK_WHILE_RUNNING,
        400, 100, 5000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(EVERY_MS);
}

void AcWishOnStars::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    AcWishOnStars_Descriptor::Stats& stats = env.current_stats<AcWishOnStars_Descriptor::Stats>();

    const uint32_t every = (uint16_t)EVERY_MS;
    const uint64_t presses = wish_count((uint16_t)MINUTES, every);
    const Milliseconds press_ms(every < 200 ? every / 2 : 100);
    const Milliseconds rest_ms(every - press_ms.count());
    env.log("Looking at the sky: " + std::to_string(presses) + " presses of A.", COLOR_BLUE);

    ProControllerContext context(scope, env.console.controller<ProController>());
    //  The right stick stays up the whole time: one state after the other,
    //  with A in some of them.
    const JoystickPosition up{0, +1};
    const JoystickPosition center{0, 0};
    pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, center, up, Milliseconds(1000));
    for (uint64_t press = 0; press < presses; press++){
        pbf_controller_state(context, BUTTON_A, DPAD_NONE, center, up, press_ms);
        pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, center, up, rest_ms);
        stats.wishes++;
        if ((press + 1) % 20 == 0){
            env.update_stats();
        }
    }
    pbf_wait(context, Milliseconds(100));
    context.wait_for_all_requests();
    env.update_stats();
    env.log("Done looking at the sky.", COLOR_BLUE);
}



AcCraftInBulk_Descriptor::AcCraftInBulk_Descriptor()
    : SingleSwitchProgramDescriptor(
        "AnimalCrossingNH:CraftInBulk",
        "Animal Crossing NH", "Craft in bulk",
        "",
        "Craft the same recipe again and again at a workbench, as long as the materials last.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct AcCraftInBulk_Descriptor::Stats : public StatsTracker{
    Stats()
        : crafts(m_stats["Crafts"])
    {
        m_display_order.emplace_back("Crafts");
    }

    std::atomic<uint64_t>& crafts;
};
std::unique_ptr<StatsTracker> AcCraftInBulk_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> AcCraftInBulk_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<AcCraftInBulk>();
}


AcCraftInBulk::AcCraftInBulk()
    : HOW_TO(
        "<b>Before you start:</b> stand in front of a workbench, facing it, with the materials and room in "
        "your pockets. Each craft: A opens the list of recipes, the d-pad goes down to the recipe, A picks it, "
        "A says \"Craft it!\", the crafting is waited out and B closes what is said. Count the presses down "
        "from the top of the list to the recipe once by hand. When the materials or the room run out, the "
        "game only says so and the rest of the presses do nothing.<br><br>"
        "Experimental: not tried on a Switch yet. If a press is missed, make the waits longer."
    )
    , COUNT(
        "<b>Crafts:</b><br>How many times to craft the recipe.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 1, 999
    )
    , DOWN(
        "<b>Down to the recipe:</b><br>How many presses down from the top of the list.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 300
    )
    , OPEN_MS(
        "<b>Wait for the list (ms):</b><br>After A at the workbench.",
        LockMode::LOCK_WHILE_RUNNING,
        1500, 200, 10000
    )
    , MENU_MS(
        "<b>Wait in the list (ms):</b><br>After a move or a pick in the list.",
        LockMode::LOCK_WHILE_RUNNING,
        600, 100, 5000
    )
    , CRAFT_MS(
        "<b>Wait for the crafting (ms):</b><br>After \"Craft it!\".",
        LockMode::LOCK_WHILE_RUNNING,
        6000, 1000, 30000
    )
    , CLOSE_MS(
        "<b>Wait after B (ms):</b><br>Before the next craft.",
        LockMode::LOCK_WHILE_RUNNING,
        1500, 200, 10000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(COUNT);
    PA_ADD_OPTION(DOWN);
    PA_ADD_OPTION(OPEN_MS);
    PA_ADD_OPTION(MENU_MS);
    PA_ADD_OPTION(CRAFT_MS);
    PA_ADD_OPTION(CLOSE_MS);
}

void AcCraftInBulk::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    AcCraftInBulk_Descriptor::Stats& stats = env.current_stats<AcCraftInBulk_Descriptor::Stats>();

    CraftTiming timing;
    timing.open_ms = (uint16_t)OPEN_MS;
    timing.menu_ms = (uint16_t)MENU_MS;
    timing.craft_ms = (uint16_t)CRAFT_MS;
    timing.close_ms = (uint16_t)CLOSE_MS;
    const std::vector<AcPress> plan = plan_crafts((uint16_t)COUNT, (uint16_t)DOWN, timing);
    const uint64_t seconds = plan_ms(plan) / 1000;
    env.log(
        "Crafting " + std::to_string((uint16_t)COUNT) + " times, about " + std::to_string(seconds / 60) +
        " min " + std::to_string(seconds % 60) + " s.",
        COLOR_BLUE
    );

    ProControllerContext context(scope, env.console.controller<ProController>());
    for (const AcPress& press : plan){
        const Milliseconds hold(press.hold_ms);
        const Milliseconds wait(press.wait_ms);
        switch (press.button){
        case AcButton::A:       pbf_press_button(context, BUTTON_A, hold, wait); break;
        case AcButton::B:
            pbf_press_button(context, BUTTON_B, hold, wait);
            //  The B ends a craft: wait for it, so the count is true.
            context.wait_for_all_requests();
            stats.crafts++;
            env.update_stats();
            break;
        case AcButton::DOWN:    pbf_press_dpad(context, DPAD_DOWN, hold, wait); break;
        }
    }
    context.wait_for_all_requests();
    env.update_stats();
    env.log("The crafting is done.", COLOR_BLUE);
}



}
}
