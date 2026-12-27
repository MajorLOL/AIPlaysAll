/*  Pokemon RSE AutoStory Menus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The menus of the Emerald story: save, teach a TM or HM from the bag, the
 *  options, CONTINUE and NEW GAME of the title screen.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryMenus_H
#define PokemonAutomation_PokemonRSE_AutoStoryMenus_H

#include <functional>
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "PokemonRSE_AutoStoryBattle.h"
#include "PokemonRSE_AutoStoryRuntime.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  The rows of the start menu: by what the player has.
StartMenuState start_menu_state(bool party, bool pokedex, bool pokenav);

//  Save the game from the start menu. "saved" notes the save: at the end, or
//  when Stop comes after the game wrote it ("... saved the game.").
void save_game(Story& story, StartMenuState state, const std::function<void()>& saved);

//  Teach the lead a TM or HM from the bag, found there by the name of its
//  move ("ROCK SMASH"; what comes after a "|" is left out). What it forgets:
//  StoryFight::learns(). Without "needed" the story goes on when it fails.
void teach_move(Story& story, StoryBattleMemory& memory, StartMenuState state, const std::string& text, bool needed);

//  Reset and go on from the save. "options": set the game's options first
//  (Text Speed FAST, Battle Scene OFF, Battle Style SET).
void load_save(Story& story, bool options);

//  Delete the save on the cartridge, set the options, NEW GAME, PROF. BIRCH's
//  speech: BOY, the name the game suggests, YES. Ends in the moving truck.
void new_game(Story& story);


}
}
}
#endif
