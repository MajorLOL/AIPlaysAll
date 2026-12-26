/*  AIPlaysAll Mega Man Battle Network 5
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of Mega Man Battle Network 5 (Team ProtoMan and Team
 *  Colonel, in the Legacy Collection Vol. 2 on the Switch), in the game's own
 *  tile (ClaudePlays::GameOnlyList), next to AI Plays and Macro:
 *
 *    - Number Trader: types all the known numbers of 8 digits into the
 *      Number Trader in Higsby's shop, one after the other, for the chips and
 *      the parts they give. It does not look at the screen, and does not have
 *      to: A does nothing on a digit, so pressing A long enough always ends
 *      at the first digit, whatever was said about the last number.
 *    - Chip Trader: trades chips again and again. The trader fades to its
 *      list of chips and back, which is how the trades are counted.
 *    - Battle farm: walks to and fro until a battle starts, closes the
 *      Custom Screen without chips and shoots, with the Buster MAX of the
 *      collection. A battle starts and ends with a fade.
 *
 *  How the game answers (A only does something on OK, the digits start at 0
 *  each time, 9 comes before 0, RIGHT goes from the last digit to OK, "Yes"
 *  is the first answer everywhere, the trader takes the chips from the top of
 *  a list that closes up) was read in the disassembly of Battle Network 6
 *  (dism-exe/bn6f), which has the same engine, and the buttons in guides of
 *  Battle Network 5. Nothing of either is in here.
 *
 *  Experimental: not tried on a Switch yet, and made without pictures of the
 *  game: that is why the programs only wait for a fade.
 *
 *  The plans have no controller in them and are tested
 *  (add_tests_BattleNetwork5()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_BattleNetwork5_H
#define PokemonAutomation_AIPlaysAll_BattleNetwork5_H

#include <cstdint>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_MegaMan.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A number of the Number Trader and what it gives.
struct Bn5Number{
    const char* digits;
    const char* reward;
};
const std::vector<Bn5Number>& bn5_numbers();

//  From the first digit, all at 0: the digits of "number", then OK. The
//  d-pad goes the short way around: 9 is one press down from 0.
PadPlan plan_bn5_number(const std::string& number, uint32_t press_ms);

//  The roads of the net run diagonally over the screen.
enum class Bn5Walk{
    TO_UPPER_RIGHT,
    TO_UPPER_LEFT,
    LEFT_RIGHT,
    UP_DOWN,
};
//  Running to and fro, for about "duration_ms", around the place where it
//  starts: it ends there, and a battle that comes in between leaves the player
//  as often on the one side of it as on the other. "other_way": the other side
//  first.
PadPlan plan_bn5_walk(Bn5Walk way, bool other_way, uint32_t duration_ms);

//  Out of the Custom Screen without chips.
PadPlan plan_bn5_no_chips();

//  The same for when it is not known whether the Custom Screen is still open
//  or the battle goes on: then it opens it first. The battle is never left
//  paused.
PadPlan plan_bn5_no_chips_again();

//  Shooting from each of the three rows, for about "duration_ms". The A in
//  between closes the result: without chips it does nothing in the battle.
PadPlan plan_bn5_shoot(uint32_t duration_ms);

void add_tests_BattleNetwork5(UnitTestDatabase& database);

//  Adds the section of the game's own programs to its list.
void add_battle_network_5_programs(std::vector<PanelEntry>& list);



class Bn5NumberTrader_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    Bn5NumberTrader_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class Bn5NumberTrader : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    Bn5NumberTrader();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> FIRST;
    SimpleIntegerOption<uint16_t> TALK_MS;
    SimpleIntegerOption<uint16_t> PRESS_MS;
    EventNotificationsOption NOTIFICATIONS;
};



class Bn5ChipTrader_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    Bn5ChipTrader_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class Bn5ChipTrader : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    Bn5ChipTrader();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    ) override;
    //  The collection has a border or a wallpaper of its own around the game.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> TRADES;
    EventNotificationsOption NOTIFICATIONS;
};



class Bn5BattleFarm_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    Bn5BattleFarm_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class Bn5BattleFarm : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    Bn5BattleFarm();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, NintendoSwitch::ProControllerContext& context
    ) override;
    //  The collection has a border or a wallpaper of its own around the game.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> BATTLES;
    EnumDropdownOption<Bn5Walk> WALK;
    SimpleIntegerOption<uint16_t> START_MS;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
