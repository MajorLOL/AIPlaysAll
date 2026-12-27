/*  RSE RNG Statics
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/Exceptions.h"
#include "PokemonRSE_RngStatics.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  A text of two lines with the text speed on Fast is there in less than a second.
static constexpr double TEXT_MS = 2500;
//  From closing the START menu to the press that counts.
static constexpr double CLOSE_MENU_MS = 800;


const std::vector<StaticPokemon>& static_pokemon(){
    //  The delays: what the script does between the press and the Pokemon. A cry takes about a second and a half, a scene
    //  with the camera several seconds. The first catch tells the exact number.
    static const std::vector<StaticPokemon> LIST{
        //                                                              Lv  RSE  gift   step  texts delay unsure
        {"regirock",        "Regirock",                 "regirock",     40, 7, false, false, 0,   90,  40},
        {"regice",          "Regice",                   "regice",       40, 7, false, false, 0,   90,  40},
        {"registeel",       "Registeel",                "registeel",    40, 7, false, false, 0,   90,  40},
        {"rayquaza-rs",     "Rayquaza (Ruby/Sapphire)", "rayquaza",     70, 3, false, false, 0,    3,  20},
        {"rayquaza-e",      "Rayquaza (Emerald)",       "rayquaza",     70, 4, false, false, 0,   90,  40},
        {"groudon-r",       "Groudon (Ruby)",           "groudon",      45, 1, false, true,  1,  700, 150},
        {"kyogre-s",        "Kyogre (Sapphire)",        "kyogre",       45, 2, false, true,  1,  700, 150},
        {"groudon-e",       "Groudon (Emerald)",        "groudon",      70, 4, false, true,  0,  240,  50},
        {"kyogre-e",        "Kyogre (Emerald)",         "kyogre",       70, 4, false, true,  0,  240,  50},
        //  In front of the stone, looking up at it: A, not a step.
        {"latias-island",   "Latias (Southern Island)", "latias",       50, 5, false, false, 0,  450, 100},
        {"latios-island",   "Latios (Southern Island)", "latios",       50, 6, false, false, 0,  450, 100},
        {"lugia",           "Lugia",                    "lugia",        70, 4, false, false, 0,  300,  60},
        {"ho-oh",           "Ho-Oh",                    "ho-oh",        70, 4, false, true,  0,  800, 200},
        {"deoxys",          "Deoxys",                   "deoxys",       30, 4, false, false, 0, 500, 100},
        {"kecleon",         "Kecleon",                  "kecleon",      30, 7, false, false, 5,  150,  60},
        {"voltorb",         "Voltorb",                  "voltorb",      25, 7, false, false, 0,    3,  20, true},
        {"electrode",       "Electrode",                "electrode",    30, 7, false, false, 0,    3,  20, true},
        {"beldum-rs",       "Beldum (Ruby/Sapphire)",   "beldum",        5, 3, true,  false, 3,  200,  80},
        {"beldum-e",        "Beldum (Emerald)",         "beldum",        5, 4, true,  false, 3,    3,  20},
        {"lileep-rs",       "Lileep (Ruby/Sapphire)",   "lileep",       20, 3, true,  false, 3,  200,  80},
        {"lileep-e",        "Lileep (Emerald)",         "lileep",       20, 4, true,  false, 3,    3,  20},
        {"anorith-rs",      "Anorith (Ruby/Sapphire)",  "anorith",      20, 3, true,  false, 3,  200,  80},
        {"anorith-e",       "Anorith (Emerald)",        "anorith",      20, 4, true,  false, 3,    3,  20},
        {"chikorita",       "Chikorita",                "chikorita",     5, 4, true,  false, 3,    3,  20},
        {"cyndaquil",       "Cyndaquil",                "cyndaquil",     5, 4, true,  false, 3,    3,  20},
        {"totodile",        "Totodile",                 "totodile",      5, 4, true,  false, 3,    3,  20},
    };
    return LIST;
}

std::shared_ptr<const StringSelectDatabase> static_pokemon_database(bool gifts){
    auto ret = std::make_shared<StringSelectDatabase>();
    for (const StaticPokemon& pokemon : static_pokemon()){
        if (gifts || !pokemon.gift){
            ret->add_entry(StringSelectEntry(pokemon.slug, pokemon.display));
        }
    }
    return ret;
}
size_t static_pokemon_index(const std::string& slug){
    const std::vector<StaticPokemon>& list = static_pokemon();
    for (size_t c = 0; c < list.size(); c++){
        if (slug == list[c].slug){
            return c;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Not in the list: " + slug);
}

bool is_in_game(const StaticPokemon& pokemon, RseGame game){
    const uint8_t bit = game == RseGame::RUBY ? 1 : game == RseGame::SAPPHIRE ? 2 : 4;
    return (pokemon.games & bit) != 0;
}

double add_static_presses(TimedPresses& row, const StaticPokemon& pokemon, double field_ms){
    double at = field_ms;
    if (pokemon.step && pokemon.texts > 0){
        row.press(at, DPAD_UP, 300);
        at += TEXT_MS + 1500;
    }
    for (int c = pokemon.step ? 1 : 0; c < pokemon.texts; c++){
        row.press(at, BUTTON_A);
        at += TEXT_MS;
    }
    if (pokemon.restless){
        row.press(at, BUTTON_PLUS);
        at += 1000 + CLOSE_MENU_MS;
    }
    return at;
}
void add_static_final_press(TimedPresses& row, const StaticPokemon& pokemon, double press_ms){
    if (pokemon.restless){
        row.press(press_ms - CLOSE_MENU_MS, BUTTON_B);
    }
    if (pokemon.step && pokemon.texts == 0){
        row.press(press_ms, DPAD_UP, 300);
    }else{
        row.press(press_ms, BUTTON_A);
    }
}

OffsetEstimator::Settings static_offset_settings(const StaticPokemon& pokemon, double first_offset){
    return {
        .guess = first_offset + pokemon.delay,
        .uncertainty = static_cast<double>(pokemon.uncertainty),
        .range = std::max(300, 4 * static_cast<int>(pokemon.uncertainty)),
    };
}



}
}
}
