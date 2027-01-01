/*  AIPlaysAll Pokemon GO Rocket Party (the best three of your own Pokémon on the team page of Team GO Rocket)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The walk to a battle with Team GO Rocket (AIPlaysAll_PokemonGoRocket.h) knows who is in front of it when the page with the party comes.  choose_party()
 *  asks the host for the best three against that one (Lineups::choose()) and puts them in the party of the page: a slot is tapped, its list is searched for
 *  "Machamp&cp3088", the tile with that CP is tapped, and DONE.  Then the page is looked at again: is it there, and how much of its HP is left?  The game
 *  does not heal after such a battle, so a Pokémon that has lost half of its HP or more is left out for the rest of the run (or until the bot gives it a
 *  Max Revive: AIPlaysAll_PokemonGoRevive.h), and so is one that the list does not have any more.  What is best is worked out again after every change.
 *
 *  It never makes the walk fail: with anything that is not as expected it stops, and the battle is fought with the party that is on the page then.  At most
 *  LISTS lists are opened and no new one after SECONDS.
 *
 *  Nothing of this comes from the Python code.  run_rocket_party_checks() plays it on a pretend game (--mobile-test).  Experimental: not tried on a real
 *  phone yet; the places on the page and the list were measured on pictures of an unfolded one.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoRocketParty_H
#define PokemonAutomation_AIPlaysAll_PokemonGoRocketParty_H

#include <array>
#include <optional>
#include <vector>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoNav.h"
#include "AIPlaysAll_PokemonGoRocket.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Rocket{


inline constexpr int LISTS = 7;                         //  so many lists of Pokémon are opened for one battle at the most ...
inline constexpr double SECONDS = 100;                  //  ... and no new one after this long
inline constexpr double HURT = 0.5;                     //  a Pokémon with less HP than this is not put in the party

//  The part of its HP that each of the three on the team page has left, from the green bar on its tile; nothing where no bar is seen.
std::array<std::optional<double>, 3> party_health(const cv::Mat& shot, const std::array<Nav::PartyCp, 3>& cps);

//  The three CP numbers on the team page, one for each slot (cp 0: it is not read).  Each is cut out and read on its own (Flow::cut_out_cp()); `lines` are
//  the whole page.
std::array<Nav::PartyCp, 3> party_read(Host& host, const Nav::Lines& lines, const cv::Mat& shot);
//  The same.  Nothing: one of them is not read.
std::optional<std::array<Nav::PartyCp, 3>> party_numbers(Host& host, const Nav::Lines& lines, const cv::Mat& shot);

//  The team page is on the screen: puts the best three against `who` (Lineups::who()) in the party.
void choose_party(Host& host, const QString& who);

//  Plays it on a pretend game (AIPlaysAll_PokemonGoRocketCheck.cpp): "FAILED: ..." lines in `report`.  Returns how many went wrong.
int run_rocket_party_checks(QStringList& report);


}
}
}
}
#endif
