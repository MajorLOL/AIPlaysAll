/*  AIPlaysAll: shiny hunting in Pokemon Gold, Silver and Crystal (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Three programs in the tile of these games, for the built-in mGBA with the
 *  user's own game:
 *
 *    - starters, gifts and Pokemon that stand still: A until it is there;
 *    - wild Pokemon: turning on the spot, the rod that is registered, or a tree
 *      to headbutt;
 *    - the egg of the Day Care: its DVs are fixed when the second parent is
 *      handed over (or an egg is taken), so nothing has to be hatched.
 *
 *  Whether a Pokemon is shiny is read from the game (AIPlaysAll_Gen2Memory): it
 *  follows from its DVs, which are there before the Pokemon is on the screen.
 *  Nothing is written to the game, and no ball is ever thrown: a shiny ends the
 *  program, and the player goes on from there.
 *
 *  Another try is another moment. The game makes its random numbers from a
 *  counter that runs with the clock of the console, so the same presses from the
 *  same save state give the same Pokemon, on an emulator to the last bit. Every
 *  try therefore begins some frames after the try before it did, and the presses
 *  are not all as long. (A small random wait from one and the same state is not
 *  enough: that is a handful of moments, the same ones again and again. Neither
 *  is one frame more each time: with presses of different lengths two tries then
 *  often end up at the same moment.)
 *
 *  The game runs as fast as the computer can (MgbaBuiltIn::Drive), or slower for
 *  who wants to watch.
 *
 *  Gen2Hunt is the whole hunt without a program around it. It is tested on a
 *  small game that the tests make themselves, in the real emulator
 *  (add_tests_Gen2Shiny()). Experimental: not tried with the real games.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Gen2Shiny_H
#define PokemonAutomation_AIPlaysAll_Gen2Shiny_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_Gen2Memory.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{


//
//  The hunt
//

//  The Game Boy as the hunt needs it.
class Gen2Console{
public:
    virtual ~Gen2Console() = default;

    //  The keys: see MgbaCore::set_keys().
    static constexpr uint16_t KEY_A = 1;
    static constexpr uint16_t KEY_B = 2;
    static constexpr uint16_t KEY_SELECT = 4;
    static constexpr uint16_t KEY_START = 8;
    static constexpr uint16_t KEY_RIGHT = 16;
    static constexpr uint16_t KEY_LEFT = 32;
    static constexpr uint16_t KEY_UP = 64;
    static constexpr uint16_t KEY_DOWN = 128;

    //  Runs so many frames with these keys held. Throws to end the hunt.
    virtual void run(uint16_t keys, uint32_t frames) = 0;
    //  From 0xD000 up: of bank 1.
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) = 0;
    virtual void reset() = 0;
    virtual std::vector<uint8_t> state() = 0;
    virtual bool set_state(const std::vector<uint8_t>& state) = 0;
};

enum class Gen2Method : uint8_t{
    PRESS_A,        //  A until a battle begins or a Pokemon joins the party.
    WALK_UP,        //  The same after some steps up: through a door.
    TURN,           //  Turn on the spot, in grass, in a cave or on the water.
    FISH,           //  SELECT for the rod.
    HEADBUTT,       //  A in front of a tree, until a battle begins.
    DAY_CARE,       //  A until the Day Care has a new egg to come.
};

enum class Gen2Again : uint8_t{
    MOMENT,         //  Back to where the game was at the start.
    SAVE,           //  Reset the game and go on from its own save.
    RUN_AWAY,       //  Never back: run from the battle.
};

struct Gen2HuntOptions{
    Gen2Memory::Version version = Gen2Memory::Version::CRYSTAL;
    Gen2Method method = Gen2Method::PRESS_A;
    Gen2Again again = Gen2Again::MOMENT;
    //  Also stop when all four DVs are 15.
    bool perfect = false;
    //  The waits and the lengths of the presses come from this.
    uint32_t seed = 1;
    //  How long one try may take, and the way into the game from a save; 0: long
    //  enough.
    uint32_t frames = 0;
};

struct Gen2Found{
    enum class Where : uint8_t{
        BATTLE,
        PARTY,
        DAY_CARE,       //  The egg that is to come.
    };
    Where where = Where::BATTLE;
    uint8_t species = 0;
    bool egg = false;
    uint8_t level = 0;
    Gen2Memory::Dvs dvs;

    bool operator==(const Gen2Found& other) const = default;
};

struct Gen2Try{
    enum class Outcome : uint8_t{
        MET,            //  Not the one: on to the next try.
        WANTED,         //  Shiny (or perfect): the game waits there.
        NOTHING,        //  Nothing came of this try.
        STOP,           //  It makes no sense to go on: see "why".
    };
    Outcome outcome = Outcome::NOTHING;
    //  With MET and WANTED.
    std::optional<Gen2Found> found;
    std::string why;
    //  With STOP: something came that could not be read, so it can be a shiny.
    //  The game has to stay where it is.
    bool keep = false;
};

//  Whether an egg of these two, of the species "egg", can have the DVs "wanted".
//
//  The DVs of an egg are random, but its Defense and the lower part (0 to 7) of
//  its Special are those of one parent. With a Ditto that is always the Ditto,
//  whatever its partner has. Otherwise it is the parent of the other gender than
//  the egg: a son has them from his mother, a daughter from her father. And the
//  gender of the egg follows from its own random Attack (gender_of()).
//
//  So a shiny (Defense 10, Special 10) needs a parent with Defense 10 and Special
//  2 or 10, and it has to be the right one. Of a species with 1 female in 8 a
//  female has Attack 0 or 1 and is never shiny: only the mother counts. Of one
//  that is always female only the father does.
//
//  From pret/pokecrystal, the same in pret/pokegold: DayCare_InitBreeding in
//  engine/events/daycare.asm (the mother, the species of the egg, its DVs) and
//  GetGender in engine/pokemon/mon_stats.asm.
bool gen2_egg_can_have(
    uint8_t species_1, const Gen2Memory::Dvs& parent_1,
    uint8_t species_2, const Gen2Memory::Dvs& parent_2,
    uint8_t egg,
    const Gen2Memory::Dvs& wanted
);

class Gen2Hunt{
public:
    Gen2Hunt(Gen2Console& console, const Gen2HuntOptions& options);

    //  Looks whether the hunt can begin like this. Returns an empty string, or
    //  what the user has to change.
    std::string begin();

    Gen2Try next();

    //  The game as it was at begin(). (With RUN_AWAY nothing: the game goes on.)
    bool back_to_start();

    uint64_t tries() const{ return m_tries; }
    uint64_t frames() const{ return m_frames; }

private:
    uint32_t random(uint32_t least, uint32_t most);
    void run(uint16_t keys, uint32_t frames);
    void tap(uint16_t key);
    uint8_t byte(uint32_t address);

    //  Until the play time goes on, frame by frame: then the game is loaded and
    //  the player is in it.
    bool wait_for_clock(uint16_t key, uint32_t frames);

    //  One try, from where the game is. Nothing: m_why.
    std::optional<Gen2Found> press_a(uint32_t frames);
    std::optional<Gen2Found> turn(uint32_t frames);
    std::optional<Gen2Found> fish(uint32_t frames);
    std::optional<Gen2Found> day_care(uint32_t frames);
    //  In a battle: 'true' if this one ends the try. "found": the Pokemon.
    bool in_battle(std::optional<Gen2Found>& found);
    std::optional<Gen2Found> wait_for_gift(uint8_t party_before);
    std::optional<Gen2Found> read_egg();
    //  Something came that could not be read: no more tries.
    void cannot_read(std::string what);
    //  Empty: out of the battle.
    std::string run_away();
    //  Empty: these two are the ones that were meant, and an egg of theirs, of
    //  this species, can become a wanted one.
    std::string look_at_parents(uint8_t egg);
    bool is_wanted(const Gen2Found& found) const;

private:
    Gen2Console& m_console;
    const Gen2HuntOptions m_options;
    const Gen2Memory::Addresses& m_where;
    const Gen2Memory::ReadMemory m_read;
    std::mt19937 m_random;

    //  How the user's game was, and where the next try begins.
    std::vector<uint8_t> m_start;
    std::vector<uint8_t> m_base;
    uint8_t m_party = 0;

    uint64_t m_tries = 0;
    uint64_t m_frames = 0;
    //  Tries in a row of which nothing came, and why.
    uint32_t m_nothing = 0;
    std::string m_why;
    //  Another try makes no sense, and whether the game has to stay where it is.
    bool m_stop = false;
    bool m_keep = false;
    //  The Day Care got another Pokemon than the first of the party: what to tell
    //  the user.
    std::string m_other_parent;
    //  The last one, and how often in a row it was exactly that one.
    std::optional<Gen2Found> m_last;
    uint32_t m_same = 0;
};


void add_tests_Gen2Shiny(UnitTestDatabase& database);

//  Adds the section of these programs to the list of the tile.
void add_gen2_shiny_programs(std::vector<PanelEntry>& list);


//
//  The programs
//

enum class Gen2Speed : uint8_t{
    FASTEST,
    FOUR_TIMES,
    CONSOLE,
};

class Gen2ShinyProgram : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  It is an emulator: the picture has no border.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

protected:
    explicit Gen2ShinyProgram(std::string how_to);
    void add_last_options();
    virtual Gen2Method method() const = 0;
    virtual Gen2Again again() const = 0;

private:
    StaticTextOption HOW_TO;
    StaticTextOption SETUP;
    BooleanCheckBoxOption PERFECT;
    EnumDropdownOption<Gen2Speed> SPEED;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};

class Gen2ShinyDescriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;

protected:
    Gen2ShinyDescriptor(std::string identifier, std::string name, std::string description);
};


class Gen2ShinyReset_Descriptor : public Gen2ShinyDescriptor{
public:
    Gen2ShinyReset_Descriptor();
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};
class Gen2ShinyReset : public Gen2ShinyProgram{
public:
    Gen2ShinyReset();

private:
    virtual Gen2Method method() const override{ return WAY; }
    virtual Gen2Again again() const override{ return BEGIN; }

    EnumDropdownOption<Gen2Method> WAY;
    EnumDropdownOption<Gen2Again> BEGIN;
};


class Gen2ShinyWild_Descriptor : public Gen2ShinyDescriptor{
public:
    Gen2ShinyWild_Descriptor();
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};
class Gen2ShinyWild : public Gen2ShinyProgram{
public:
    Gen2ShinyWild();

private:
    virtual Gen2Method method() const override{ return WAY; }
    virtual Gen2Again again() const override{ return AFTER; }

    EnumDropdownOption<Gen2Method> WAY;
    EnumDropdownOption<Gen2Again> AFTER;
};


class Gen2ShinyEgg_Descriptor : public Gen2ShinyDescriptor{
public:
    Gen2ShinyEgg_Descriptor();
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};
class Gen2ShinyEgg : public Gen2ShinyProgram{
public:
    Gen2ShinyEgg();

private:
    virtual Gen2Method method() const override{ return Gen2Method::DAY_CARE; }
    virtual Gen2Again again() const override{ return BEGIN; }

    EnumDropdownOption<Gen2Again> BEGIN;
};



}
}
#endif
