/*  AIPlaysAll AI Plays: the card of a game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A game that has a list of its own but no picture file among the
 *  resources (these come with the packages, one file for each game) gets a
 *  card the program draws: the game's name on a ground of one color, in the
 *  size and shape of the pictures of the other lists. It is not the game's
 *  logo: the program carries none.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_GameCard_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_GameCard_H

#include <string>
#include <QImage>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


//  256 x 128. The name is cut into lines at its spaces, as many as it needs
//  (three at the most); without a GUI application (no fonts) only the ground
//  is drawn.
QImage make_game_card(const std::string& name, QRgb ground);

//  The same for the list "Game Boy": a small handheld console, drawn here (a
//  made-up one, with a made-up game on its screen), and the name next to it.
QImage make_handheld_card(const std::string& name, QRgb ground);
//  "Nintendo DS games": a console that opens, with two screens and a pen, and the
//  name next to it.
QImage make_dual_screen_card(const std::string& name, QRgb ground);
//  "Suika Game": an open box with a few fruits, and one that falls into it.
QImage make_fruit_box_card(const std::string& name, QRgb ground);
//  "Balatro": three playing cards in a fan, one of them a joker's star.
QImage make_playing_cards_card(const std::string& name, QRgb ground);



}
}
}
#endif
