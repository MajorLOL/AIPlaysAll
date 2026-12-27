/*  AIPlaysAll Animal Crossing: New Horizons
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of Animal Crossing: New Horizons, in its own tile
 *  (ClaudePlays::GameOnlyList), next to AI Plays and Macro:
 *
 *    - Island Finder: in files of its own (AIPlaysAll_IslandFinder).
 *    - Villager Hunter: in files of its own (AIPlaysAll_VillagerHunter).
 *    - Wish on stars: on a night with shooting stars, the right stick is held
 *      up (the player looks at the sky) and A is pressed now and then; a
 *      press while a star goes by is a wish, and every wish leaves a star
 *      fragment on the beach the next day. A press without a star does
 *      nothing.
 *    - Craft in bulk: at a workbench, the same recipe again and again:
 *      A opens the list of recipes, the d-pad goes to the recipe, A picks it,
 *      A says "Craft it!", the crafting is waited out and B closes what is
 *      said. Only one at a time: the waits are options.
 *
 *  The last two do not look at the screen: they press, as a macro would,
 *  with the times as options. The catalogue (wchill's ACNHAutoCataloger reads
 *  Nook Shopping with OCR) is not here yet: see docs/roadmap.
 *
 *  For the reaction time: every press goes to the board ahead of time and
 *  the board holds it for its time itself; nothing here needs a quick
 *  answer.
 *
 *  Experimental: not tried on a Switch yet.
 *
 *  The plans have no Qt and no controller, and are tested
 *  (add_tests_AnimalCrossing()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_AnimalCrossing_H
#define PokemonAutomation_AIPlaysAll_AnimalCrossing_H

#include <cstdint>
#include <vector>
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  One press of a plan: a button (or the d-pad down), held for "hold_ms",
//  then a pause of "wait_ms".
enum class AcButton : uint8_t{
    A,
    B,
    DOWN,
};
struct AcPress{
    AcButton button;
    uint32_t hold_ms;
    uint32_t wait_ms;
};

//  The waits of a craft, in milliseconds.
struct CraftTiming{
    uint32_t press_ms = 80;     //  how long a press is held
    uint32_t open_ms = 1500;    //  after A at the workbench: the list opens
    uint32_t menu_ms = 600;     //  after a move or a pick in the list
    uint32_t craft_ms = 6000;   //  after "Craft it!": the crafting
    uint32_t close_ms = 1500;   //  after B: what is said is closed
};

//  The presses of "count" crafts of one recipe, "down" presses below the
//  top of the list.
std::vector<AcPress> plan_crafts(uint32_t count, uint32_t down, const CraftTiming& timing);

//  How long a plan takes, in milliseconds.
uint64_t plan_ms(const std::vector<AcPress>& plan);

//  How many presses of A fit in "minutes" with one every "every_ms".
uint64_t wish_count(uint32_t minutes, uint32_t every_ms);

void add_tests_AnimalCrossing(UnitTestDatabase& database);

//  Adds the section of Animal Crossing's own programs to its list.
void add_animal_crossing_programs(std::vector<PanelEntry>& list);



class AcWishOnStars_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    AcWishOnStars_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class AcWishOnStars : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    AcWishOnStars();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> MINUTES;
    SimpleIntegerOption<uint16_t> EVERY_MS;
};



class AcCraftInBulk_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    AcCraftInBulk_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class AcCraftInBulk : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    AcCraftInBulk();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> COUNT;
    SimpleIntegerOption<uint16_t> DOWN;
    SimpleIntegerOption<uint16_t> OPEN_MS;
    SimpleIntegerOption<uint16_t> MENU_MS;
    SimpleIntegerOption<uint16_t> CRAFT_MS;
    SimpleIntegerOption<uint16_t> CLOSE_MS;
};



}
}
#endif
