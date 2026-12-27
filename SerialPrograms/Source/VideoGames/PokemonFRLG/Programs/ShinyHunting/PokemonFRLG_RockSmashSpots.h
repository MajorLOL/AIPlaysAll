/*  Rock Smash Spots
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Rocks with wild Pokemon in them, and the round that smashes them again and
 *  again. The rocks of a map are back when the player comes in again by a
 *  ladder or a door (their flags are the map's temporary ones, cleared by every
 *  warp: pokefirered, src/overworld.c), so a round is: smash them all, leave,
 *  come back.
 *
 *  This is the half without a console: the places, the odds, and what to do
 *  next. The program (PokemonFRLG_ShinyHunt-RockSmash) does the moves, and a
 *  test plays the rounds against a pretend game.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_RockSmashSpots_H
#define PokemonAutomation_PokemonFRLG_RockSmashSpots_H

#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonFRLG_HuntSpecies.h"
#include "PokemonFRLG_HuntWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


struct RockPlace{
    std::string slug;
    std::string name;
    std::string encounters;     //  Its name in EncounterSlots*.json.
    int rate;                   //  Of 100 rocks, how many have a Pokemon.
    HuntMap here;               //  The map with the rocks.
    HuntMap there;              //  The other side of its exit.
};

const std::vector<RockPlace>& rock_places();
const RockPlace& rock_place(const std::string& slug);

//  In the rocks, and on the floor of the cave on the way. (FireRed and LeafGreen
//  have the same at these places.)
std::vector<HuntSpecies> rock_species(const RockPlace& place);
std::vector<HuntSpecies> cave_species(const RockPlace& place);


//  What to do next from a tile, with these rocks left. "skipped": rocks that
//  gave no question. They are left alone, and not walked over.
struct RockMove{
    enum class Kind{
        WALK,       //  A step this way.
        SMASH,      //  The rock on this side.
        LEAVE,      //  The move that takes the exit: a step onto it, or the push.
        NONE,       //  No way.
    };
    Kind kind = Kind::NONE;
    DpadPosition direction = DPAD_NONE;
};
RockMove next_rock_move(
    const HuntMap& map, HuntTile at,
    const std::set<HuntTile>& rocks, const std::set<HuntTile>& skipped
);


//  What came of a move in the game.
enum class RockEvent{
    DONE,       //  It is done, and no battle came of it.
    NOTHING,    //  Nothing there: no rock, no way out.
    BATTLE,     //  A battle came of it, and is over again.
    SHINY,      //  The shiny to stop for is on the screen.
};

//  The game, as the round needs it.
class RockGame{
public:
    virtual ~RockGame() = default;

    //  Where the player stands. No value: the picture does not tell.
    virtual std::optional<HuntTile> look(const HuntMap& map, HuntTile expected, int reach) = 0;
    //  The picture did not tell: is it a battle, a text?
    virtual RockEvent unclear() = 0;

    virtual RockEvent step(DpadPosition direction) = 0;
    virtual RockEvent turn(DpadPosition direction) = 0;
    //  A on the rock that the player faces, and YES.
    virtual RockEvent smash() = 0;
    //  "held": press this way until the screen turns black. Else: one step.
    virtual RockEvent leave(DpadPosition direction, bool held) = 0;

    virtual void log(const std::string& text) = 0;
    //  A round is over.
    virtual void round_over() = 0;
    [[noreturn]] virtual void fail(const std::string& text) = 0;
    [[noreturn]] virtual void fail_setup(const std::string& text) = 0;
};


//  Plays rounds until a shiny is on the screen, or until round_over() throws.
class RockRounds{
public:
    RockRounds(RockGame& game, const RockPlace& place);

    void run();

    uint64_t smashed() const{ return m_smashed; }
    uint64_t missing() const{ return m_missing; }

private:
    void find_start();
    //  The rocks of this side, and out. True: a shiny is on the screen.
    bool play_side(const HuntMap& map, const HuntMap& other);

private:
    RockGame& m_game;
    const RockPlace& m_place;
    bool m_here = true;
    HuntTile m_at;
    uint64_t m_smashed = 0;     //  All rounds.
    uint64_t m_missing = 0;     //  Rocks that were not there.
};


void add_tests_RockSmashSpots(UnitTestDatabase& database);



}
}
}
#endif
