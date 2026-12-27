/*  AIPlaysAll AI Plays: Pokemon Trading Card Game in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the game's memory while the AI plays: in a duel the cards in the
 *  hand and on the field with what they do, the energy on them and what each
 *  attack would do now; between duels where the player is, who stands there
 *  and which club master comes next. Tools play a card, attack, retreat, end
 *  the turn and walk, by the menus and with a look at the memory after each
 *  press.
 *
 *  The addresses and formats are facts from the community's disassembly of
 *  the game (CREDITS.md); the code and the texts are this program's own. The
 *  names and texts of the cards are not in this program: they are read from
 *  the user's cartridge while it plays.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_TradingCardGame_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_TradingCardGame_H

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include "../ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


//  Null: another game, or an edition the program does not know.
std::unique_ptr<GameExpert> make_trading_card_game_expert(GameBus& bus, const CartridgeHeader& header);


namespace TradingCardGame{

//  Energy by its color: Fire, Grass, Lightning, Water, Fighting, Psychic,
//  Colorless.
using Energy = std::array<int, 7>;
//  What is missing to pay a cost: "" if nothing.
std::string missing_energy(const Energy& cost, const Energy& has);

//  What an attack does to the Pokemon it hits, by the rules of this game.
struct Hit{
    int damage = 0;
    int color = 6;
    //  Bits as on the cards: Fire 0x80 to Psychic 0x04.
    int weakness = 0;
    int resistance = 0;
    int plus_powers = 0;
    int defenders = 0;
    bool doubled = false;
};
int hit_damage(const Hit& hit);

}


void add_tests_TradingCardGame(UnitTestDatabase& database);


}
}
}
#endif
