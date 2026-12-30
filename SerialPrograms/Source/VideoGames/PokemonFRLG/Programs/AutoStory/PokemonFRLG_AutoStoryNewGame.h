/*  Pokemon FRLG Autostory New Game
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A new game from the title screen: NEW GAME, Professor Oak's intro, the
 *  player's and the rival's names typed on the naming screen, and the
 *  first save in the bedroom, where segment C0_01 starts.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryNewGame_H
#define PokemonAutomation_PokemonFRLG_AutoStoryNewGame_H

#include <string>
#include "PokemonFRLG_AutoStoryTools.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  Empty if the naming screen can type the name (1 to 7 of A-Z, a-z, 0-9,
//  space . , ! ? / - '), else what is wrong with it.
std::string story_name_problem(const std::string& name);

//  Soft reset, NEW GAME, the intro with the two names, the game options the
//  story needs, and a save in the bedroom. With `delete_save` the save on
//  the cartridge is deleted first (title screen: UP + B + SELECT, YES);
//  without it, or when that did not work, the first save goes over it.
//  Returns whether the game options are as the story wants them: set by the
//  program, or kept from the save there was (false: neither, the user sets
//  them by hand).
bool story_new_game(StoryRuntime& rt, const std::string& player, const std::string& rival, bool delete_save);

//  The game options the story needs (Text Speed Fast, Battle Scene Off,
//  Battle Style Set, or Shift with rt.want_battle_shift), checked and set from
//  the overworld with START, OPTION,
//  for a run that goes on from a save. A slow text held up saving: the
//  program waits for the YES/NO of "Would you like to save the game?".
//  has_pokemon: false before the first Pokemon (a shorter start menu).
//  Returns whether all three were read as wanted.
bool story_check_options(StoryRuntime& rt, bool has_pokemon = true);

//  Battle Style: Shift from now on (the player is free in the overworld), if
//  it is not already: for the battles of the whole team.
void story_battle_style_shift(StoryRuntime& rt);

//  "Game language": Automatic. The language of the game by the words of the
//  menu on the screen now (the load menu, the start menu; read with the
//  Latin letters of the English OCR). Found: story_set_language(), and
//  rt.find_language is off. A language the AutoStory has no words for
//  (French, German, Italian): UserSetupError. Nothing to do without
//  rt.find_language. Returns whether it was found.
bool story_find_language(StoryRuntime& rt, const char* where);

//  The same from the overworld: START, the start menu read, B. For a run
//  that found the language at no load menu.
bool story_find_language_in_start_menu(StoryRuntime& rt);

//  A picture of the load menu: whether it has the CONTINUE of a save.
bool load_menu_has_save(const ImageViewRGB32& screen);


}
}
}
#endif
