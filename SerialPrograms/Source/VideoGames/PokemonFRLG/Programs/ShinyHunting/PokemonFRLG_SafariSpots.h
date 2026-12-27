/*  Safari Spots
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Places in FireRed's and LeafGreen's Safari Zone to hunt at, and the order of
 *  things in a hunt there: join the game at the gate (500), walk to the place,
 *  meet one wild Pokemon after another without a step, and join again when the
 *  game is over.
 *
 *  A Safari Game has 600 steps. Turning in place in the grass and fishing take
 *  none (pokefirered, src/field_control_avatar.c and src/safari_zone.c), so one
 *  game usually lasts for the whole hunt.
 *
 *  The way from the gate to each place is the AutoStory's
 *  (PokemonFRLG_AutoStoryData.h): the steps in front of its own visit there.
 *
 *  This is the half without a console. The program
 *  (PokemonFRLG_ShinyHunt-SafariZone) does the moves, and a test plays the hunt
 *  against a pretend game.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SafariSpots_H
#define PokemonAutomation_PokemonFRLG_SafariSpots_H

#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonFRLG_HuntSpecies.h"
#include "PokemonFRLG_HuntWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

struct StoryScript;
struct StoryStep;


struct SafariSpot{
    std::string slug;
    std::string name;
    std::string encounters;     //  Its name in EncounterSlots*.json.
    bool fishing;               //  With the SUPER ROD. Else: in the grass.
    bool surf;                  //  The way there goes over the water.
    std::string visit;          //  The AutoStory's step at this place (its label).
    std::string map;            //  Its name in PokemonFRLG_AutoStoryMapsData.h.
    HuntTile arrive;            //  Where the AutoStory's way ends,
    HuntTile tile;              //  and where the hunt is: straight on from there.
};

const std::vector<SafariSpot>& safari_spots();
const SafariSpot& safari_spot(const std::string& slug);

std::vector<HuntSpecies> safari_species(const SafariSpot& spot, bool leafgreen);

//  Wild Pokemon in an hour of turning in place there (an estimate). 0: a place
//  to fish.
double safari_per_hour(const SafariSpot& spot, bool leafgreen);

//  Where a game starts, and the gate house.
extern const char* const SAFARI_START_MAP;
extern const HuntTile SAFARI_START;
extern const char* const SAFARI_GATE_MAP;
extern const HuntTile SAFARI_GATE_OUT;      //  Where the end of a game leaves the player.

//  The AutoStory's steps from the start of a game to "arrive": walks, YES to
//  Surf, and waits.
std::vector<const StoryStep*> safari_route(const StoryScript& script, const SafariSpot& spot);


//  What came of a move in the game.
enum class SafariEvent{
    DONE,       //  Nothing special (for the hunt: no battle came).
    BATTLE,     //  A battle, which is over again.
    SHINY,      //  The shiny to stop for is on the screen.
    OVER,       //  The Safari Game is over, and the player is in the gate house.
};

class SafariGame{
public:
    virtual ~SafariGame() = default;

    //  Where the player stands. No value: not on this map, as far as the picture
    //  tells. (The gate house is so small that much looks like it: there the
    //  black around the room has to be on the screen too.)
    virtual std::optional<HuntTile> look(const std::string& map, HuntTile expected) = 0;
    //  The picture did not tell: is it a battle, a text?
    virtual SafariEvent unclear() = 0;

    //  In the gate house: up to the counter, and YES. False: the player is
    //  still there (no 500 left, or no room for a Pokemon).
    virtual bool join() = 0;
    //  From the start of a game to where the way of the spot ends.
    virtual SafariEvent walk_in() = 0;
    virtual SafariEvent step(DpadPosition direction) = 0;
    //  Turns (or casts) until a battle comes. "leftright": as in
    //  AIPlaysAll_TurnInPlace.h.
    virtual SafariEvent hunt(bool leftright) = 0;

    virtual void log(const std::string& text) = 0;
    [[noreturn]] virtual void fail(const std::string& text) = 0;
    [[noreturn]] virtual void fail_setup(const std::string& text) = 0;
};

enum class SafariEnd{
    SHINY,          //  It is on the screen.
    ALL_GAMES,      //  As many games as allowed.
    NOT_JOINED,     //  The last one could not be paid (or no room).
};

class SafariHunt{
public:
    //  "max_games": how many times the 500 may be paid.
    SafariHunt(SafariGame& game, const SafariSpot& spot, int max_games);

    SafariEnd run();

    int games() const{ return m_games; }        //  Paid.

private:
    //  In the Safari Zone, until it is over or a shiny is there. "walk": from
    //  the start of the game.
    SafariEvent play(bool walk);
    SafariEvent go_to_tile();

private:
    SafariGame& m_game;
    const SafariSpot& m_spot;
    const int m_max_games;
    int m_games = 0;
    HuntTile m_at;
};


void add_tests_SafariSpots(UnitTestDatabase& database);



}
}
}
#endif
