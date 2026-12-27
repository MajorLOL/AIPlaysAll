/*  AIPlaysAll Keys After Run
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A program that hands the game over to the player.
 *
 *  Fast Code Entry is done in a second, and then the player goes on: in the
 *  raid that was just joined every second counts, and "Play with the keyboard"
 *  had to be clicked first. A program that ends by itself can ask for it: the
 *  page with the programs then leaves it open, connected to the console, and the
 *  keyboard plays, as after that click. Escape gives the keyboard back.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_KeysAfterRun_H
#define PokemonAutomation_AIPlaysAll_KeysAfterRun_H

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Called by a program just before it ends. Nothing happens after an error or
//  Stop, or outside of the page with the programs.
void ask_keys_after_run();

//  For the page: was it asked since the last call?
bool take_keys_after_run();


}
}
#endif
