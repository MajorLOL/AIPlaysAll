/*  Pokemon FRLG Egg Session
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 *  What the Egg Breeder does at the Day Care of Four Island, without the
 *  console: it plays only through EggIO (runs, steps, a talk with the man, a
 *  look at the party, a save, a reset), so that a simulated Four Island can
 *  play it too (PokemonFRLG_EggBreeder_Tests.cpp).
 *
 *  The game (pokefirered, src/daycare.c):
 *
 *  -   Every 256 steps two parents that get along may make an egg: 20%, 50%
 *      or 70% of the time. Only one egg waits at the man; until it is taken
 *      there are no more.
 *  -   Every 256 steps each egg in the party comes one cycle closer. An egg
 *      of 20 cycles hatches after about 5,400 steps, the longest here (40)
 *      after about 10,500. One egg hatches at a time.
 *  -   The gender of an egg is fixed as the parents make it, the rest (nature,
 *      IVs, shiny) as the man gives it.
 *
 *  The place (map FourIsland, tiles from its top left corner): the lawn below
 *  the Day Care. Its rows 14, 15 and 16 are free from x = 9 on: row 14 to
 *  x = 18, rows 15 and 16 to x = 28, and all of them end at walls. The man
 *  stands at (16, 13), one row above the lawn, or at (16, 14), on it, when the
 *  map was loaded with an egg waiting. Every trip starts in the corner
 *  (9, 14), which running LEFT and then UP against the walls finds from
 *  anywhere on the lawn, whatever input was lost before.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_EggSession_H
#define PokemonAutomation_PokemonFRLG_EggSession_H

#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


enum class EggGoal{
    HATCH_PARTY,            //  Hatch the eggs that are in the party.
    BREED_AND_KEEP,         //  Take eggs from the man, hatch them, keep them.
    BREED_UNTIL_WANTED,     //  The same, and reset until a wanted one hatches.
};

enum class EggMove{
    UP,
    DOWN,
    LEFT,
    RIGHT,
};
const char* egg_move_name(EggMove move);

enum class EggGender{
    //  In the filter: any. Of a Pokemon: no symbol was seen. That can be a
    //  Pokemon without a gender, but nobody can tell that from a symbol that
    //  was missed.
    UNKNOWN,
    MALE,
    FEMALE,
};
const char* egg_gender_name(EggGender gender);


//  One row of what is wanted. Everything in the row has to fit.
struct EggWanted{
    EggGender gender = EggGender::UNKNOWN;  //  UNKNOWN: any.
    std::string nature;                     //  "adamant". Empty: any.
};

struct EggConfig{
    EggGoal goal = EggGoal::BREED_AND_KEEP;
    //  How many eggs to take from the man (BREED_UNTIL_WANTED: before each
    //  reset). 0: as many as the party has room for.
    int eggs = 0;
    //  What is wanted, besides a shiny (always wanted).
    std::vector<EggWanted> wanted;
    //  BREED_UNTIL_WANTED: stop after this many resets. 0: no limit.
    uint64_t max_resets = 0;
    //  Save the game at the end (BREED_UNTIL_WANTED: when one was found, not
    //  when one could not be judged).
    bool save_when_done = true;
};

struct EggStats{
    uint64_t eggs = 0;
    uint64_t hatched = 0;
    uint64_t shinies = 0;
    uint64_t resets = 0;
    uint64_t errors = 0;
};

enum class EggLog{
    INFO,
    EVENT,
    GOOD,
    WARNING,
};

//  Where the player stands compared to a tile: "clear" when the picture tells.
struct EggPlace{
    bool clear = false;
    int dx = 0;     //  To the right of it.
    int dy = 0;     //  Below it.
};

enum class EggTalk{
    NOBODY,         //  No text box after A: there is nobody in front of the player.
    NO_EGG,         //  The man talked, and there is no egg.
    EGG,            //  The man had an egg, and it was taken.
    SCENE,          //  It was not the man: an egg hatches.
};

//  What the summary of a place in the party shows.
struct EggLook{
    enum class Kind{
        UNREADABLE,
        EGG,
        POKEMON,
    };
    Kind kind = Kind::UNREADABLE;
    std::string species;                    //  A slug; empty: not read.
    std::string nature;                     //  "adamant"; empty: not read.
    EggGender gender = EggGender::UNKNOWN;
    int level = -1;
    bool shiny = false;
};
std::string egg_look_text(const EggLook& look);


//  Whether one that hatched is wanted.
enum class EggVerdict{
    NOT_WANTED,
    WANTED,
    //  What a row asks for was not read, so nobody knows. Never reset away.
    UNCLEAR,
};
EggVerdict egg_verdict(const EggLook& look, const std::vector<EggWanted>& wanted);


//  What the man says of the parents when no egg waits (English).
enum class DaycareParents{
    UNKNOWN,        //  Not read.
    NONE,           //  "I'm the DAY-CARE MAN. ... have a word with my wife."
    ONE,            //  "Ah, it's you! Good to see you. Your X's doing fine."
    NO_EGGS,        //  "The two prefer to play with other POKeMON than each other."
    FEW,            //  "The two don't seem to like each other much." 20%
    SOME,           //  "The two seem to get along." 50%
    MANY,           //  "The two seem to get along very well." 70%
};
DaycareParents read_daycare_parents(const std::string& text);


//  The console as the session sees it. An error of the game (a menu that does
//  not open) is an OperationFailedException: with resets, the session goes
//  back to the save for it, a few times.
class EggIO{
public:
    virtual ~EggIO() = default;

    virtual void log(const std::string& text, EggLog kind) = 0;
    //  Throw an OperationFailedException, with a picture of the screen.
    [[noreturn]] virtual void fail(const std::string& text) = 0;
    //  Throw a UserSetupError: something the user has to put right.
    [[noreturn]] virtual void fail_setup(const std::string& text) = 0;

    //  Run "tiles" tiles, or up to the wall. True: a text box or a black
    //  screen came up on the way or right after it (an egg is hatching), and
    //  no button was pressed since.
    virtual bool run(EggMove direction, int tiles) = 0;
    //  One step (and a turn to that side first). The same answer.
    virtual bool step(EggMove direction) = 0;
    //  Back and forth, "legs" times "tiles" tiles, "first" being the first
    //  way. Returns how many legs were done; "scene" is the answer of run().
    virtual int laps(EggMove first, int tiles, int legs, bool& scene) = 0;
    //  Where the player is, compared to this tile of Four Island.
    virtual EggPlace place(int x, int y) = 0;

    //  A, and the talk that follows, to its end. An egg is taken (YES).
    //  "text": what he said, as far as it was read.
    virtual EggTalk talk(std::string& text) = 0;
    //  Through the scene of an egg that hatches (no nickname) or whatever
    //  else came up, back to the map.
    virtual void finish_scene() = 0;

    virtual int party_count() = 0;
    //  The summary of this place in the party, and never the one of another
    //  place: UNREADABLE if that is not sure.
    virtual EggLook look(int slot) = 0;

    virtual void save() = 0;
    //  Back to the last save, into the game.
    virtual void reset() = 0;

    virtual void stats_changed(const EggStats& stats) = 0;
    //  One hatched. The screen may be anything by now.
    virtual void hatched(int slot, const EggLook& look, EggVerdict verdict) = 0;
    //  An error that a reset takes care of.
    virtual void recovered(const std::string& error) = 0;
};


struct EggResult{
    enum class End{
        DONE,           //  All eggs asked for were taken and hatched.
        FOUND,          //  BREED_UNTIL_WANTED: a wanted one hatched.
        UNCLEAR,        //  BREED_UNTIL_WANTED: one could not be read enough to tell.
        RESET_LIMIT,    //  BREED_UNTIL_WANTED: the resets asked for are done.
    };
    End end = End::DONE;
    EggStats stats;
    std::string summary;
};

EggResult run_egg_session(EggIO& io, const EggConfig& config);


//  The tiles of Four Island that the session uses (for the test).
namespace EggPlaces{
    constexpr int CORNER_X = 9;
    constexpr int CORNER_Y = 14;
    constexpr int LINE_Y = 15;
    //  The tiles in the line of row 15 (and of row 16): x = 9 to 28.
    constexpr int LINE_TILES = 20;
    //  In front of the man where he always stands.
    constexpr int MAN_X = 16;
}


}
}
}
#endif
