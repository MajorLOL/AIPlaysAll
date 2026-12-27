/*  AIPlaysAll Pokemon XD: the generator, by counting
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Three programs for the tile of Pokemon XD. They all begin on the screen of
 *  VS Mode > Quick Battle that shows the two teams, on Ultimate:
 *
 *    - Seed Finder: goes back and opens the teams again until it is known where
 *      the generator is.
 *    - Trainer ID (EU), for the European version: counts to a new game with a
 *      wanted Trainer ID, with a shiny Eevee, or with an Eevee of a wanted
 *      nature and IVs.
 *    - Shadow RNG: counts to a Shadow Pokemon, a trade or the prize of Mt.
 *      Battle with a wanted nature and IVs.
 *
 *  Nothing in there depends on timing (AIPlaysAll_PokemonXdRng.h). The programs
 *  only press B and A between the teams and the list of difficulties, and look
 *  at every pair of teams. The menus around it are not known from pictures, so
 *  the last part is for the player: the program says exactly what to do.
 *
 *  Experimental: written after the calculations of others and descriptions of
 *  the menus, not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonXdSeed_H
#define PokemonAutomation_AIPlaysAll_PokemonXdSeed_H

#include <memory>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


class PokemonXdSeedFinder_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonXdSeedFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonXdSeedFinder : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonXdSeedFinder();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  The picture of a GameCube has borders, and that of its app on the
    //  Switch 2 too.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<OrreConsole> CONSOLE;
    TextEditOption FOUND;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};



class PokemonXdTrainerId_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonXdTrainerId_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonXdTrainerId : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonXdTrainerId();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    //  With the Trainer ID (and the nature of the Eevee, -1: not known) of the
    //  last attempt: how far off it was. Corrects STEPS.
    void learn(NintendoSwitch::SingleSwitchProgramEnvironment& env, uint16_t trainer_id, int nature);

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<OrreConsole> CONSOLE;
    StringOption TRAINER_IDS;
    BooleanCheckBoxOption SHINY;
    IntegerEnumDropdownOption NATURE;
    StringOption LEAST_IVS;
    StringOption CAME;
    SimpleIntegerOption<uint16_t> STEPS;
    //  Not shown: the state in the main menu of the last attempt, in hex.
    StringOption LAST_ATTEMPT;
    TextEditOption TO_DO;
    EventNotificationOption NOTIFICATION_YOUR_TURN;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



class PokemonXdShadowRng_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonXdShadowRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonXdShadowRng : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonXdShadowRng();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<OrreConsole> CONSOLE;
    BooleanCheckBoxOption EUROPEAN;
    IntegerEnumDropdownOption TARGET;
    IntegerEnumDropdownOption NATURE;
    StringOption LEAST_IVS;
    BooleanCheckBoxOption SHINY;
    StringOption PLAYER_IDS;
    SimpleIntegerOption<uint16_t> STEPS;
    TextEditOption TO_DO;
    EventNotificationOption NOTIFICATION_YOUR_TURN;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
