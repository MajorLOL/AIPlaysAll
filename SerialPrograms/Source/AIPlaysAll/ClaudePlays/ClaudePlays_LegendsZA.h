/*  AIPlaysAll AI Plays: what the program does for the AI in Legends: Z-A
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The battles are in real time and the city is large, so an AI that looks,
 *  thinks and then presses is always too late or lost. The tools walk with the
 *  parts of the program "Follow the Story" (MissionWalk, RoomWalk), and fight,
 *  read on and heal with the same readers.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsZA_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_LegendsZA_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_MoveEffectivenessSymbol.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_MissionWalk.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_RoomWalk.h"
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_legends_za_expert();


namespace LegendsZA{

//  A cannot say yes to anything that matters on this screen, for
//  game_asks_nothing(). False: it can, or nobody knows.
bool asks_nothing(const ImageViewRGB32& frame);


//  The moves by the place of their button: 0 top (X), 1 left (Y), 2 right (A),
//  3 bottom (B). -1: no such place.
int move_index(const std::string& name);

using MoveSymbols = std::array<NintendoSwitch::PokemonLZA::MoveEffectivenessSymbol, 4>;
//  The move to use: of "allowed" (empty: all four) the one that works best, and
//  of those that work as well the next one after "last", as each needs time to
//  come back. A move without a symbol only when it is allowed by name and no
//  other has one. -1: none.
int pick_move(const MoveSymbols& symbols, const std::vector<int>& allowed, int last);

//  The balls that catch_pokemon may throw.
const std::vector<std::string>& balls();
//  The ball that "text" names, all that was read off a screen with one ball in
//  the hand. "master-ball" as soon as that may be it; empty: not sure.
std::string ball_in_text(const std::string& text, Language language);

//  The places that fast_travel goes to, as the program calls them.
std::vector<std::string> places();


//  How to attack.
struct FightPlan{
    std::vector<int> moves;     //  Of move_index(). Empty: all four.
    bool plus = false;          //  Plus Moves, for Mega Power.
    bool mega = true;           //  Mega Evolution, when it is ready.
};

enum class BallThrow{
    THROWN,
    NOT_READ,       //  The name of the ball in the hand cannot be read.
    MASTER_BALL,
    NOT_THERE,      //  Not among the balls in the bag.
};

//  The hands and the eyes of the tools: apart from them, so that the tests can
//  play a made-up city.
struct Hands{
    NintendoSwitch::PokemonLZA::PlzaBackend& game;
    NintendoSwitch::PokemonLZA::MinimapLook minimap;
    NintendoSwitch::PokemonLZA::MarkerLook marker;
    //  One attack; false: there was nothing to lock on to.
    std::function<bool(const FightPlan&)> attack;
    //  Empty: any ball but the Master Ball.
    std::function<BallThrow(const std::string& ball)> throw_ball;
    //  The bar of the Pokemon in front, 0 to 1.
    std::function<std::optional<double>(const ScreenObservation&)> lead_hp;
    //  How many Pokemon the team has.
    std::function<std::optional<int>(const ScreenObservation&)> team;
    //  The text in the box, the same with the answers beside it, and the
    //  messages of a battle.
    std::function<std::string()> speech;
    std::function<std::string()> question;
    std::function<std::string()> messages;
    //  Why A may not be pressed at this question. Empty: it may.
    std::function<std::string(const std::string&)> why_not;
};

struct CatchPlan{
    std::string ball;
    int64_t balls = 3;
    bool weaken = true;
    FightPlan fight;
};

PlayResult next_text(Hands& hands, int64_t most);
PlayResult close_menus(Hands& hands);
PlayResult fight(Hands& hands, const FightPlan& plan);
PlayResult catch_pokemon(Hands& hands, const CatchPlan& plan);
PlayResult go_to_mission(Hands& hands, Milliseconds limit);
PlayResult find_battle(Hands& hands, Milliseconds limit);
//  From where a flight to a Pokemon Center ends.
PlayResult heal_at_counter(Hands& hands);
PlayResult rest_on_bench(Hands& hands);

}


void add_tests_LegendsZA(UnitTestDatabase& database);


}
}
}
#endif
