/*  RSE RNG Statics
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the Pokemon that stand somewhere or are given, how to get from the saved game to the press that makes
 *  them, and how long the game then still needs. From the scripts of the games.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RngStatics_H
#define PokemonAutomation_PokemonRSE_RngStatics_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include "CommonTools/Options/StringSelectOption.h"
#include "PokemonRSE_RngCore.h"
#include "PokemonRSE_RngTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


struct StaticPokemon{
    const char* slug;
    //  As the list shows it.
    const char* display;
    const char* species;
    uint8_t level;
    //  1 = Ruby, 2 = Sapphire, 4 = Emerald.
    uint8_t games;
    //  It comes into the party without a battle.
    bool gift;
    //  The first press is a step up onto the place where the scene starts, not A.
    bool step;
    //  Presses of A for texts, before the one that counts. That one is the last.
    uint8_t texts;
    //  From that press until the Pokemon is made, in pictures, and how sure that is.
    uint16_t delay;
    uint16_t uncertainty;
    //  Things near it that use random numbers of their own while the player stands there, as every ball on the ground
    //  does. The program then waits in the START menu, where they stand still.
    bool restless = false;
};
const std::vector<StaticPokemon>& static_pokemon();

//  For the list of a program. "gifts": false = only the ones that come in a battle.
std::shared_ptr<const StringSelectDatabase> static_pokemon_database(bool gifts);
size_t static_pokemon_index(const std::string& slug);

bool is_in_game(const StaticPokemon& pokemon, RseGame game);

//  Adds the presses before the one that counts, from "field_ms" on. Returns the first moment for that one.
double add_static_presses(TimedPresses& row, const StaticPokemon& pokemon, double field_ms);
//  The press that counts.
void add_static_final_press(TimedPresses& row, const StaticPokemon& pokemon, double press_ms);

OffsetEstimator::Settings static_offset_settings(const StaticPokemon& pokemon, double first_offset);



}
}
}
#endif
