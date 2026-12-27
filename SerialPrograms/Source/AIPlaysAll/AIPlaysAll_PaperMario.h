/*  AIPlaysAll Paper Mario: The Thousand-Year Door: levels at one place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The game on the Switch has a tile of its own (ClaudePlays::GameOnlyList),
 *  next to AI Plays and Macro, with one program: Level Trainer.
 *
 *  The place is the corridor in the Pirate's Grotto (Chapter 5) with the Bill
 *  Blasters at its end. They shoot Bullet Bills without an end, which come to
 *  Mario by themselves: he can stay where he is, and the enemies never run
 *  out. A player let a controller with a turbo button do it there, with a
 *  step to the side every now and then. In the Palace of Shadow the Bombshell
 *  Bill Blasters do the same.
 *
 *  Two ways to fight:
 *
 *    - A in a rhythm: it picks the attack and the enemy, and goes through all
 *      texts and level-ups. It needs an attack that beats the enemy without
 *      the action command.
 *    - Turns on time: B to be at the first menu, A until the attack starts,
 *      and then the action command after a time that the user sets: A at the
 *      landing of a jump, or the left stick held to the left and let go for
 *      the hammer. The menu waits for a press as long as it takes, so a wait
 *      that is a little too long does no harm; only the time of the action
 *      command itself has to be right. Reading that moment from the picture
 *      was left out: there are no pictures of the game on a Switch to try it
 *      on.
 *
 *  With a picture, the program stops when nothing changes any more, and when no
 *  battle has begun or ended for a while.
 *
 *  Experimental: made from guides, not tried on a Switch. The times of the
 *  action commands are a first guess.
 *
 *  The plans have no controller and no clock, and are tested
 *  (add_tests_PaperMario()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PaperMario_H
#define PokemonAutomation_AIPlaysAll_PaperMario_H

#include <stdint.h>
#include <string>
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


enum class PmButton : uint8_t{
    NONE,           //  Only the wait.
    A,
    B,
    STICK_LEFT,     //  The left stick.
    STICK_RIGHT,
};

//  A button or the stick held for "hold_ms", then a pause of "wait_ms".
struct PmPress{
    PmButton button;
    uint32_t hold_ms;
    uint32_t wait_ms;
};
uint64_t plan_ms(const std::vector<PmPress>& plan);

enum class PmFight : uint8_t{
    RHYTHM,
    JUMP,
    HAMMER,
};

struct PmTurns{
    PmFight fight = PmFight::JUMP;      //  JUMP or HAMMER
    uint32_t menu_presses = 2;          //  A until the attack starts
    uint32_t menu_ms = 900;             //  after each of them
    //  Jump: from the last of them to A at the landing. Hammer: until Mario
    //  stands in front of the enemy.
    uint32_t command_ms = 1100;
    uint32_t hammer_ms = 1300;          //  the stick to the left
    uint32_t partner_ms = 3500;         //  until the partner's menu is there
    //  From the partner's last A to the A of its action command; 0: none.
    uint32_t partner_command_ms = 0;
    uint32_t enemy_ms = 7000;           //  the enemies' turn
};

//  A turn of Mario, one of the partner and one of the enemies.
std::vector<PmPress> plan_turns(const PmTurns& turns);

//  A every "every_ms", for about "part_ms".
std::vector<PmPress> plan_rhythm(uint32_t every_ms, uint32_t part_ms);

//  A step to one side and back: "round" even to the left first, odd to the
//  right, so that Mario stays about where he was.
std::vector<PmPress> plan_step(uint32_t round, uint32_t step_ms);

//  What is wrong with these two options together; empty: nothing.
std::string pm_options_error(PmFight fight, bool try_once);


void add_tests_PaperMario(UnitTestDatabase& database);

//  Adds the section of the game's own programs to its list.
void add_paper_mario_programs(std::vector<PanelEntry>& list);



class PmLevelTrainer_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PmLevelTrainer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PmLevelTrainer : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PmLevelTrainer();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  It also works without a picture.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> MINUTES;
    EnumDropdownOption<PmFight> FIGHT;
    SimpleIntegerOption<uint16_t> EVERY_MS;
    SimpleIntegerOption<uint16_t> STEP_SECONDS;
    SimpleIntegerOption<uint16_t> STEP_MS;
    SimpleIntegerOption<uint16_t> QUIET_MINUTES;
    BooleanCheckBoxOption TRY_ONCE;
    SimpleIntegerOption<uint8_t> MENU_PRESSES;
    SimpleIntegerOption<uint16_t> COMMAND_MS;
    SimpleIntegerOption<uint16_t> HAMMER_MS;
    SimpleIntegerOption<uint16_t> PARTNER_MS;
    SimpleIntegerOption<uint16_t> PARTNER_COMMAND_MS;
    SimpleIntegerOption<uint16_t> ENEMY_MS;
};



}
}
#endif
