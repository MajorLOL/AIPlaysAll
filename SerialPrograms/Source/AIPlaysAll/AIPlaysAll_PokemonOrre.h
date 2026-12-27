/*  AIPlaysAll Pokemon Colosseum and Pokemon XD
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of the two GameCube games in Orre, each game in its own tile
 *  (ClaudePlays::GameOnlyList), next to AI Plays and Macro:
 *
 *    - Colosseum Rounds (both games): rounds of a colosseum one after the
 *      other, for money and levels: Phenac, Pyrite, Under and Deep in Pokemon
 *      Colosseum, Pyrite and Realgam in Pokemon XD. A round is four double
 *      battles without walking. OrreRound (AIPlaysAll_PokemonOrreScreen.h)
 *      decides what to press.
 *    - Shiny Eevee (Pokemon XD): starts the new game again and again from a
 *      suspend point on the question "Is ... OK?", and confirms the name at the
 *      moment on which the Eevee is shiny. XdEeveeHunt
 *      (AIPlaysAll_PokemonXdEevee.h) calculates that moment from the Eevees
 *      that came before.
 *    - Trainer ID (Pokemon XD): the same, for a new game with a Trainer ID that
 *      the player chooses, or with one of several. For the American version. The
 *      one for the European version, Trainer ID (EU), counts instead and is in
 *      AIPlaysAll_PokemonXdSeed.h, with Seed Finder and Shadow RNG.
 *
 *  The other programs of the two tiles have files of their own:
 *  AIPlaysAll_PokemonOrreMtBattle.h (Mt. Battle), and for Pokemon Colosseum
 *  AIPlaysAll_PokemonColosseumHunt.h, AIPlaysAll_PokemonColosseumSeed.h and
 *  AIPlaysAll_PokemonAgetoCelebi.h.
 *
 *  Pokemon XD is on the Switch 2 since March 2026 ("Nintendo GameCube -
 *  Nintendo Classics"); there the picture is 4:3 in the middle and the Pro
 *  Controller has the GameCube's buttons under their own names. Pokemon
 *  Colosseum was only announced for it (December 2026): it runs on a GameCube,
 *  with a BlueRetro adapter, which passes the buttons on by their places.
 *
 *  Experimental: written after videos of both games, not tried on a console
 *  yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrre_H
#define PokemonAutomation_AIPlaysAll_PokemonOrre_H

#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_PokemonOrreScreen.h"
#include "AIPlaysAll_ResetPictures.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  For the tiles of the two games.
void add_pokemon_xd_programs(std::vector<PanelEntry>& list);
void add_pokemon_colosseum_programs(std::vector<PanelEntry>& list);



class OrreColosseumRounds_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    explicit OrreColosseumRounds_Descriptor(OrreGame game);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;

private:
    OrreGame m_game;
};

class OrreColosseumRounds : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    explicit OrreColosseumRounds(OrreGame game);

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
    OrreGame m_game;
    StaticTextOption HOW_TO;
    EnumDropdownOption<OrreConsole> CONSOLE;
    SimpleIntegerOption<uint16_t> ROUNDS;
    StringOption MOVES;
    BooleanCheckBoxOption LEARN;
    StringOption KEEP;
    SimpleIntegerOption<uint16_t> MAX_LOSSES;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



class PokemonXdShinyEevee_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonXdShinyEevee_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonXdShinyEevee : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonXdShinyEevee();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    IntegerEnumDropdownOption NATURE;
    SimpleIntegerOption<uint16_t> MAX_TRIES;
    ResetPicturesOption KEEP_PICTURES;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



//  "Timed": Trainer ID (EU) is PokemonXdTrainerId.
class PokemonXdTimedTrainerId_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonXdTimedTrainerId_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonXdTimedTrainerId : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonXdTimedTrainerId();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    StringOption TRAINER_IDS;
    BooleanCheckBoxOption SHINY;
    IntegerEnumDropdownOption NATURE;
    SimpleIntegerOption<uint16_t> MAX_TRIES;
    ResetPicturesOption KEEP_PICTURES;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
