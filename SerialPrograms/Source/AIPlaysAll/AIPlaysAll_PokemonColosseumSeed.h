/*  AIPlaysAll Pokemon Colosseum: the programs around the seed
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  In the tile of Pokemon Colosseum:
 *
 *    - Seed Finder: looks at random teams of Battle Now and calculates from
 *      them where the random number generator is.
 *    - RNG Target: does the same, then looks at just the right teams until the
 *      generator is in front of a wanted new game (a Trainer ID, the nature and
 *      IVs of Umbreon and Espeon) or a wanted Shadow Pokemon (shiny, nature,
 *      IVs). For a new game it presses YES at the right moment itself. For a
 *      Shadow Pokemon it stops in the main menu and says what to press: the
 *      walk to the trainer differs too much. What came instead tells it how
 *      many steps it was off.
 *    - Secret ID Finder: the Secret ID of a save, from its Trainer ID, Umbreon
 *      and Espeon. A calculation only.
 *
 *  All calculations are in AIPlaysAll_PokemonColosseumRng.h. A team is read
 *  from the whole picture, because the names say by themselves which text is
 *  meant: they have to belong to one of the 32 teams.
 *
 *  Experimental: written after the manual of the game, the notes of players and
 *  PokemonCoRNGLibrary, not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonColosseumSeed_H
#define PokemonAutomation_AIPlaysAll_PokemonColosseumSeed_H

#include <optional>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_PokemonColosseumRng.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Which screen of the menus is it, from the text on it?
enum class ColosseumMenu{
    OTHER,
    TEAM,           //  A trainer with six Pokemon, and the question if that is OK.
    RANKS,          //  Ultimate, Hard, Normal, Easy.
    RULES,          //  Single Battle, Double Battle.
    BATTLE_MODE,    //  Colosseum Battle, ..., Battle Now.
    MAIN,           //  Story Mode, Battle Mode, ...
    QUESTION,       //  Yes and No.
    NEW_GAME,       //  Continue, New Game.
};
ColosseumMenu colosseum_menu(const std::string& text);

//  The team that is on the screen and the list it is from. Nothing: not certain.
struct ColosseumLook{
    ColosseumRank rank = ColosseumRank::ULTIMATE;
    ColosseumTeam team;

    bool operator==(const ColosseumLook&) const = default;
};
std::optional<ColosseumLook> colosseum_look(const std::string& text);


//  What RNG Target keeps of its last try, until the player says what came.
struct ColosseumLastTry{
    //  "new-game" or the slug of the Pokemon.
    std::string target;
    //  A new game: the state in the menu. A Pokemon: the state that gives it.
    uint32_t state = 0;
    //  A new game: the planned steps of the name screen.
    uint32_t steps = 0;
    //  How often an even and an odd number of steps came out.
    uint32_t even = 0;
    uint32_t odd = 0;

    std::string to_str() const;
    static ColosseumLastTry from_str(const std::string& text);
    //  0 or 1 when only one of them ever comes, otherwise -1.
    int parity() const;
};


void add_tests_PokemonColosseumSeed(UnitTestDatabase& database);



class PokemonColosseumSeedFinder_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonColosseumSeedFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonColosseumSeedFinder : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonColosseumSeedFinder();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  The picture of a GameCube has borders.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    TextEditOption RESULT;
    EnumDropdownOption<OrreConsole> CONSOLE;
    StringOption TEAMS;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};



class PokemonColosseumRngTarget_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonColosseumRngTarget_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonColosseumRngTarget : public NintendoSwitch::SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    ~PokemonColosseumRngTarget();
    PokemonColosseumRngTarget();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    enum class Wanted{
        NEW_GAME,
        POKEMON,
    };

    virtual void on_config_value_changed(void* object) override;

    //  From the options. They throw UserSetupError when something is wrong with
    //  what was typed.
    ColosseumNewGameWish new_game_wish(Logger& logger) const;
    ColosseumTargetWish pokemon_wish(Logger& logger) const;
    //  What came in the last try: sets the correction.
    void learn_from_last_try(Logger& logger, const std::string& target);
    //  Shows it on the page and in the log.
    void tell(Logger& logger, const std::string& text);

private:
    StaticTextOption HOW_TO;
    TextEditOption NOW;
    EnumDropdownOption<OrreConsole> CONSOLE;
    EnumDropdownOption<Wanted> WANTED;

    StringOption TRAINER_IDS;
    IntegerEnumDropdownOption UMBREON_NATURE;
    StringOption UMBREON_IVS;
    IntegerEnumDropdownOption ESPEON_NATURE;
    StringOption ESPEON_IVS;
    BooleanCheckBoxOption OWN_NAME;
    StringOption CAME_ID;

    IntegerEnumDropdownOption POKEMON;
    BooleanCheckBoxOption SHINY;
    StringOption MY_IDS;
    IntegerEnumDropdownOption NATURE;
    StringOption MIN_IVS;
    StringOption CAME_STATS;

    SimpleIntegerOption<uint16_t> LONGEST;
    SimpleIntegerOption<int32_t> CORRECTION;
    StringOption LAST_TRY;

    EventNotificationOption NOTIFICATION_YOUR_TURN;
    EventNotificationsOption NOTIFICATIONS;
};



class PokemonColosseumSecretId_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonColosseumSecretId_Descriptor();

    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonColosseumSecretId : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonColosseumSecretId();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    enum class Numbers{
        STATS,
        IVS,
    };

    StaticTextOption HOW_TO;
    TextEditOption RESULT;
    StringOption TRAINER_ID;
    EnumDropdownOption<Numbers> NUMBERS;
    IntegerEnumDropdownOption UMBREON_NATURE;
    StringOption UMBREON_NUMBERS;
    IntegerEnumDropdownOption ESPEON_NATURE;
    StringOption ESPEON_NUMBERS;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
