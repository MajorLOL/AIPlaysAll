/*  Pokemon FRLG Game Names
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The names the game shows for items, moves, places and natures, in each
 *  of its European languages (English, Spanish, French, German, Italian).
 *
 *  The readers of this fork (the bag, the save card, the options, the move
 *  lists) match what they read against names. They were made with the
 *  English names; with these tables they read the other languages too.
 *
 *  The names are the game's own, from the poke-corpus of abcboy101
 *  (github.com/abcboy101/poke-corpus, text taken from the cartridges, line
 *  by line the same in every language): the blocks of item, move, place and
 *  nature names, in the order of the game. A name is looked up by the
 *  English one.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_GameNames_H
#define PokemonAutomation_PokemonFRLG_GameNames_H

#include <stddef.h>
#include <string>
#include <string_view>
#include <vector>
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class JsonObject;
namespace NintendoSwitch{
namespace PokemonFRLG{


enum class GameNameKind{
    ITEM,
    MOVE,
    PLACE,
    NATURE,
};

//  The languages these tables have: English, Spanish, French, German,
//  Italian.
bool game_names_have(Language language);

//  The name of what the English game calls "english" (any case; "POKe" or
//  "POKE" for "POKeMON") in "language", as the game writes it (upper case,
//  UTF-8). English: "english" itself. Empty: not in the tables.
std::string game_name(Language language, GameNameKind kind, std::string_view english);

//  A move's name by its place in the game's list (0: POUND), as
//  AutoStoryDex::moves() has them. Empty: no such move.
std::string game_move_name(Language language, size_t index);

//  For the readers' OCR dictionaries: to a dictionary of English names
//  {"eng": {slug: [name, ...]}}, the same slugs in the other languages
//  ("spa", "fra", "deu", "ita"), each with the game's name of its first
//  English name. A slug whose name is not in the tables keeps its English
//  name there (the reading then works as before for it).
void game_names_add_languages(JsonObject& dictionary, GameNameKind kind);

//  The checks of this file (the self-test): empty, or what failed, a line
//  each.
std::string game_names_test_failures();



}
}
}
#endif
