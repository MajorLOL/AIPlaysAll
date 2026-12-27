/*  Pokemon RSE Egg Hunt Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the shiny hunt with eggs in Emerald does, without the console: it plays
 *  only through EggHuntIO (a walk, a talk, a look at the party, a reset), so
 *  that a made-up Hoenn can play it too (PokemonRSE_EggHunt_Tests.cpp). The
 *  Egg Breeder of FireRed and LeafGreen is built the same way.
 *
 *  The game (pokeemerald, src/daycare.c, src/egg_hatch.c, src/pokemon.c, the
 *  scripts of Route 117 and Lavaridge Town):
 *
 *  -   Every 256 steps two parents that get along may make an egg: 20%, 50% or
 *      70% of the time. Only one egg waits at the Day-Care Man.
 *  -   Whether that egg is shiny is fixed in the moment the parents make it. So
 *      an egg that waits already when the game is saved is the same one after
 *      every reset, and does not count.
 *  -   The WYNAUT egg of the old woman in Lavaridge Town is made as she hands it
 *      over: a reset to before it gives another one. She has one for each save.
 *  -   Every 256 steps each egg in the party comes one cycle closer; with a
 *      Pokemon with Flame Body or Magma Armor in the party two cycles. The
 *      eggs of one pair hatch in the order in which they were taken.
 *  -   The summary of an egg does not show that it is shiny. On mGBA the memory
 *      does, so there no egg has to hatch.
 *
 *  Nothing is ever released or put away. The rule that all of it keeps to: no
 *  reset while there is a Pokemon that hatched and was not looked at.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggHuntSession_H
#define PokemonAutomation_PokemonRSE_EggHuntSession_H

#include <stdint.h>
#include <string>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


enum class EggHuntPlace{
    DAY_CARE,       //  Route 117: eggs of the two parents there.
    LAVARIDGE,      //  The WYNAUT egg of the old woman.
};

struct EggHuntConfig{
    EggHuntPlace place = EggHuntPlace::DAY_CARE;
    //  DAY_CARE: how many eggs to take before each reset. 0: as many as the
    //  party has room for.
    int eggs = 0;
    //  Stop after this many resets. 0: no limit.
    uint64_t max_resets = 0;
};

struct EggHuntStats{
    uint64_t eggs = 0;
    uint64_t hatched = 0;
    uint64_t shinies = 0;
    uint64_t resets = 0;
    uint64_t errors = 0;
};

enum class EggHuntLog{
    INFO,
    EVENT,
    GOOD,
    WARNING,
};

enum class EggHuntTalk{
    NOBODY,         //  No text box after A.
    NO_EGG,         //  They talked, and there is no egg.
    EGG,            //  They had an egg, and the answer was YES.
};

//  What is in a place of the party.
struct EggHuntLook{
    enum class Kind{
        UNCLEAR,
        EGG,
        POKEMON,
    };
    enum class Shiny{
        UNKNOWN,    //  Also of an egg, on a console.
        NO,
        YES,
    };
    Kind kind = Kind::UNCLEAR;
    Shiny shiny = Shiny::UNKNOWN;
};


//  The console as the session sees it. An error of the game (a menu that does
//  not open, a walk that is stuck) is an OperationFailedException: the session
//  goes back to the save for it, a few times.
class EggHuntIO{
public:
    virtual ~EggHuntIO() = default;

    virtual void log(const std::string& text, EggHuntLog kind) = 0;
    //  Throw an OperationFailedException, with a picture of the screen.
    [[noreturn]] virtual void fail(const std::string& text) = 0;
    //  Throw a UserSetupError: something the user has to put right.
    [[noreturn]] virtual void fail_setup(const std::string& text) = 0;

    //  Back to the save, into the game: next to the one who gives the egg.
    virtual void reset() = 0;

    //  In front of the one who gives the egg / to the line to walk on. True:
    //  an egg hatched on the way, or may have.
    virtual bool go_to_giver() = 0;
    virtual bool go_to_line() = 0;
    //  Back and forth on the line, about this many steps. The same answer; the
    //  scene is over then. "made": the steps so far.
    virtual bool walk(int steps, int& made) = 0;

    //  A, and the talk that follows, to its end. An egg is taken (YES).
    //  "text": what they said, as far as it was read.
    virtual EggHuntTalk talk(std::string& text) = 0;

    virtual int party_count() = 0;
    //  This place of the party (1 to 6), and never another one: UNCLEAR if
    //  that is not sure.
    virtual EggHuntLook look(int slot) = 0;
    //  Out of all menus and texts, with B only.
    virtual void back_to_field() = 0;

    virtual void stats_changed(const EggHuntStats& stats) = 0;
    //  A new egg or Pokemon was looked at, and it is shiny or not.
    virtual void looked(int slot, const EggHuntLook& look) = 0;
    //  An error that a reset takes care of.
    virtual void recovered(const std::string& error) = 0;
};


struct EggHuntResult{
    enum class End{
        SHINY,          //  In the party, in "slot".
        UNCLEAR,        //  One hatched, and nobody knows whether it is shiny.
        RESET_LIMIT,
    };
    End end = End::RESET_LIMIT;
    int slot = 0;
    bool egg = false;   //  SHINY: it is still an egg.
    EggHuntStats stats;
};

EggHuntResult run_egg_hunt(EggHuntIO& io, const EggHuntConfig& config);


//  The numbers of the session (for the test).
namespace EggHuntNumbers{
    //  Between two visits to the Day-Care Man: two tries of the parents.
    constexpr int STEPS_PER_VISIT = 512;
    //  The longest egg (40 cycles) needs 10,500 steps.
    constexpr int MOST_STEPS = 12000;
    //  The shortest (5 cycles) with Flame Body: none hatches before.
    constexpr int FEWEST_STEPS = 700;
    //  Visits without an egg in a row: at 20% a try one time in 70,000.
    constexpr int MOST_VISITS = 25;
}


}
}
}
#endif
