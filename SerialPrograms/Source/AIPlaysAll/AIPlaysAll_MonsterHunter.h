/*  AIPlaysAll Monster Hunter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of two games of Monster Hunter on the Switch, each in a tile
 *  of its own (ClaudePlays::GameOnlyList), next to AI Plays and Macro.
 *
 *  Monster Hunter Rise and Sunbreak:
 *    - Qurious Crafting: AIPlaysAll_QuriousCrafting.h.
 *    - Melding talismans: the same meld again and again, at once with an MP
 *      Accelerant each. The presses are the ones that players describe
 *      (https://fate.5ch.io/test/read.cgi/hunter/1658801244/, 667).
 *
 *  Monster Hunter XX, outside Japan Monster Hunter Generations Ultimate:
 *    - Kelbi Horns: hands in 3 Kelbi Horns for a quest of a few seconds, ten
 *      times. Every quest that is done makes one meld of talismans ready. The
 *      steps and their times are those of
 *      https://azukiss.hatenablog.com/entry/2024/05/15/205210, measured on a
 *      Switch with the Japanese game, downloaded to the console.
 *
 *  Both look at nothing: they play a fixed row of presses. Experimental: not
 *  tried on a Switch yet.
 *
 *  The rows of presses have no controller, and are tested
 *  (add_tests_MonsterHunter()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MonsterHunter_H
#define PokemonAutomation_AIPlaysAll_MonsterHunter_H

#include <cstdint>
#include <memory>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Adds the section of the game's own programs to its list.
void add_monster_hunter_rise_programs(std::vector<PanelEntry>& list);
void add_monster_hunter_xx_programs(std::vector<PanelEntry>& list);


enum class HunterKey : uint8_t{
    NONE,       //  only a wait
    A,
    B,
    X,
    MENU,       //  the button that opens the menu during a quest
    UP,
    DOWN,
    LEFT,
    RIGHT,
    RUN,        //  R with the left stick at x, y
    RUN_A,      //  the same, and A
};
//  One press: held so long, then so long nothing. x to the right and y up,
//  from -1 to 1.
struct HunterPress{
    HunterKey key = HunterKey::NONE;
    uint32_t hold_ms = 0;
    uint32_t wait_ms = 0;
    double x = 0;
    double y = 0;
};
using HunterPlan = std::vector<HunterPress>;

uint64_t plan_ms(const HunterPlan& plan);


struct MeldTiming{
    uint32_t press_ms = 100;
    uint32_t cursor_ms = 250;       //  after a press that moves the cursor
    uint32_t page_ms = 1000;        //  after a press that opens another page
};
//  One meld, from the list of melding methods and back to it.
HunterPlan plan_meld(const MeldTiming& timing);


struct KelbiTiming{
    uint32_t press_ms = 100;
    uint32_t menu_percent = 100;            //  all the short waits
    uint32_t travel_ms = 7000;              //  to another village
    uint32_t quest_ms = 12000;              //  loading the quest
    uint32_t clear_ms = 20000;              //  the minute after "Quest Clear"
    uint32_t rewards_ms = 18000;            //  loading the rewards
    uint32_t village_ms = 10000;            //  loading the village
    uint32_t down_to_quest = 3;             //  in the list of quests
};
//  To another village and back: the hunter stands at the same place then.
HunterPlan plan_kelbi_start(const KelbiTiming& timing);
//  One quest: to the counter, take it, hand in the horns, and back.
HunterPlan plan_kelbi_quest(const KelbiTiming& timing);
//  To the house.
HunterPlan plan_kelbi_home(const KelbiTiming& timing);


void add_tests_MonsterHunter(UnitTestDatabase& database);



class MhMeldTalismans_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    MhMeldTalismans_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};
class MhMeldTalismans : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    MhMeldTalismans();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> MELDS;
    SimpleIntegerOption<uint16_t> PAGE_MS;
    SimpleIntegerOption<uint16_t> CURSOR_MS;
};


class MhKelbiHorns_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    MhKelbiHorns_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};
class MhKelbiHorns : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    MhKelbiHorns();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    enum class MenuButton{ MINUS, PLUS };

    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint8_t> QUESTS;
    BooleanCheckBoxOption FIX_PLACE;
    EnumDropdownOption<MenuButton> MENU_BUTTON;
    SimpleIntegerOption<uint8_t> DOWN;
    SimpleIntegerOption<uint16_t> MENU_PERCENT;
    SimpleIntegerOption<uint16_t> TRAVEL_MS;
    SimpleIntegerOption<uint16_t> QUEST_MS;
    SimpleIntegerOption<uint16_t> CLEAR_MS;
    SimpleIntegerOption<uint16_t> REWARDS_MS;
    SimpleIntegerOption<uint16_t> VILLAGE_MS;
};



}
}
#endif
