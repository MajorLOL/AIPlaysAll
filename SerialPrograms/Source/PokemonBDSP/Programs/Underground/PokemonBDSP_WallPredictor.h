/*  Wall Predictor
 *
 *  From: AIPlaysAll
 *
 *  At a wall in the Grand Underground, with the question whether to dig on the screen: find the
 *  state of the game's random numbers from the blinks of the player, work out the walls of the next
 *  minutes, and press A at the moment that gives a wall with Mysterious Shards.
 *
 *  Method and timing: xorokuro, https://xorokuro.github.io/BDSP-Mining-RNG/. It was done there on a
 *  Switch with Shining Pearl; this program has not been tried on one.
 *
 *  It only works in front of a wall to the left or right: then one eye shows below the hat. And only
 *  after every Diglett in the area is collected: they take random numbers at moments that can't be
 *  seen.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_WallPredictor_H
#define PokemonAutomation_PokemonBDSP_WallPredictor_H

#include <optional>
#include <string>
#include <vector>
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Pokemon_Xorshift128.h"
#include "PokemonBDSP_WallForecast.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonBDSP{

class BlinkCollectionDisplay;


class WallPredictor{
public:
    //  A state was found before, so a few blinks are enough to find it again.
    bool knows_state() const{ return m_known.has_value(); }
    void forget_state(){ m_known = std::nullopt; }

    //  With the question on the screen. Returns true after it pressed A, and false with a reason if
    //  the blinks did not give the state: then nothing was pressed.
    //  "from_scratch": also take the 5 minutes that it takes without a known state.
    bool press_for_shards(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        BlinkCollectionDisplay& display,
        BdspGameVersion version, WallTurn turn, bool from_scratch,
        std::string& failure_reason
    );

    //  With the wall on the screen after that press, before the first hit. Returns what is in it, or
    //  nothing if it is none of the walls that it can be.
    std::vector<KnownItem> find_items(
        Logger& logger, const MiningCells& cells, const MiningTile& cursor, int announced_items
    );

private:
    //  A state that the game was in, and how many characters take a number each second.
    struct Known{
        Pokemon::Xorshift128State state;
        uint8_t characters;
    };
    std::optional<Known> m_known;

    //  The press that the wall on the screen came from. m_known is the state at that moment.
    struct Press{
        BdspGameVersion version;
        WallTurn turn;
    };
    std::optional<Press> m_press;

    WallChances m_chances;
};


}
}
}
#endif
