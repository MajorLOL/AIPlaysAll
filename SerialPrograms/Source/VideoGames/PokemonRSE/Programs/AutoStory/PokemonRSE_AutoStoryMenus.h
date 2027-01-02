/*  Pokemon RSE AutoStory Menus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The menus of the story, in every game: save, teach a TM or HM from the bag, the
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


//  The OPTION menu (option_menu.c, the same places and colors in every game):
//  the choice of TEXT SPEED (row 0: SLOW, MID, FAST), BATTLE SCENE (1: ON, OFF)
//  or BATTLE STYLE (2: SHIFT, SET), while the cursor is on that row. 0 the left
//  one, 1 the one in the middle, 2 the right one, -1 not read. For the tests.
int read_option_choice(const ImageViewRGB32& frame, int row);


//  The menus of Ruby and Sapphire that are not Emerald's: places from
//  pret/pokeruby. Open for the tests.
namespace RubyMenus{

//  The pocket of the bag that is open, by the dots under the bag
//  (src/item_menu.c): 0 ITEMS, 1 POKe BALLS, 2 TMs & HMs, 3 BERRIES, 4 KEY
//  ITEMS. -1: no bag, or not clear. (The girl's bag has other colors: it is read
//  too, though a new game of the program is the boy's.)
constexpr int MACHINES_POCKET = 2;
int read_bag_pocket(const ImageViewRGB32& frame);
//  The line of the bag's list that the cursor is on, 0 to 7, by its red outline.
//  -1: no bag, or not seen. (Not bag_list_cursor(): that also looks for the
//  black arrow of Emerald, and the lines of TMs have a dark "No" there.)
int read_bag_line(const ImageViewRGB32& frame);
//  Where the name of the move is in a line of the pocket with the TMs and HMs.
ImageFloatBox bag_machine_name(int row);

//  "Teach ROCK SMASH to a POKeMON?" on the bag (DisplayYesNoMenu(7, 7, 1) in
//  src/item_use.c): 0 the cursor is on YES, 1 on NO, -1: it is not asked.
int read_teach_question(const ImageViewRGB32& frame);
//  "Teach which POKeMON?" in the party menu (src/party_menu.c,
//  PrintPartyMenuPromptText()).
bool teach_whom_shown(const ImageViewRGB32& frame);

//  PROF. BIRCH's speech (src/main_menu.c): his words are in a window in the
//  player's frame, not in the text box of the field. "line": of the cursor.
enum class BirchScreen{
    NONE,
    WORDS,
    WORDS_WAIT,     //  for a button
    BOY_GIRL,       //  CreateGenderMenu(2, 4)
    NAMES,          //  CreateNameMenu(2, 1): NEW NAME, then four names
    YES_NO,         //  "So it's ...?"
};
BirchScreen read_birch(const ImageViewRGB32& frame, int& line);

}


}
}
}
#endif
