/*  AIPlaysAll Pokemon GO Party (the battle parties of the Pokémon GO bot: what the pictures say)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the reading of the text leaves out (the first two: a run on 23 December 2026, build 0.3.19.5):
 *
 *  - The Holiday Cup takes six types.  The game offered the last party all the same, with a Weezing in it that may not take part: that one is faded
 *    and USE THIS PARTY is pale.  The bot tapped it and waited two times 240 seconds.  use_off() sees the pale button, slots_out() says which
 *    Pokémon are faded (or missing), and swap_out() takes another one from the list that the game shows for that slot (highest CP first).
 *
 *  - The PARTY tab of a wide screen (an unfolded phone): the round + of a section and the pencil of a card keep their distance to the right edge, so
 *    they are not where they are on a narrow one.  plus_spot() and pencil_spot() look for them on the picture.
 *
 *  - 'Set battle party name' (24 December 2026): on an unfolded phone the dimmed page left of and under the dialog is just green and bright enough to
 *    be a green button.  It was the lowest one, so the bot tapped it three times and OK never.  name_dialog() knows where OK belongs.
 *
 *  Nothing of this comes from the Python code.  run_party_checks() holds it to pictures that are drawn and plays both on a pretend game
 *  (--mobile-test).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoParty_H
#define PokemonAutomation_AIPlaysAll_PokemonGoParty_H

#include <optional>
#include <set>
#include <vector>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoFlow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Party{


//  ---- the party screen of a league (USE THIS PARTY)

//  USE THIS PARTY is there and pale: the game does not take this party in this league.
bool use_off(const cv::Mat& shot);

//  The Pokémon that the game does not take: which of the three (0, 1, 2) are faded or missing.  `cps`: the CP numbers that were read (Nav::party_cps()).
std::vector<int> slots_out(const cv::Mat& shot, const std::vector<Nav::PartyCp>& cps);

//  The tiles of the list of the Pokémon, row by row: the CP, the name under it ("" when it is not read) and where to tap.
struct Tile{
    int cp = 0;
    QString name;
    Nav::Spot at;
};
std::vector<Tile> picker_tiles(const Nav::Lines& lines, int w, int h);

//  Takes another Pokémon for the first slot of slots_out(): its tile, the first Pokémon of the list that is not in the party and not in `tried`
//  (CP numbers; the one that is taken is added), DONE.  Returns "" when DONE was tapped, else why it could not be done.
//  `names`: the names of the party that were read (the game takes no two of the same kind).
QString swap_out(Flow::Host& host, const cv::Mat& shot, const std::vector<Nav::PartyCp>& cps, const QStringList& names, std::set<int>& tried);


//  ---- the PARTY tab of the Battle screen

//  The round green + of the section whose name is read at `section_y`; nothing when it is not seen.
std::optional<Nav::Spot> plus_spot(const cv::Mat& shot, int section_y);
//  The pencil of the card whose name is read at `card_y`: the one before the last sign on that line (the last one is the trash can, which must never
//  be tapped); nothing when the two are not seen.
std::optional<Nav::Spot> pencil_spot(const cv::Mat& shot, int card_y);

//  Where to tap the green button that belongs at `place`: of those that Vision::wide_buttons() sees from `top` on the nearest one, not much higher or
//  lower than that; `place` itself when there is none.
Nav::Spot green_at(const cv::Mat& shot, double top, const Nav::Spot& place);

//  'Set battle party name': where to tap its field, its OK and its CANCEL (nothing when that word is not read: the keyboard is over it).
struct NameDialog{
    Nav::Spot field;
    Nav::Spot ok;
    std::optional<Nav::Spot> cancel;
};
NameDialog name_dialog(const cv::Mat& shot, const Nav::Lines& lines);


//  ---- the check
int run_party_checks(QStringList& report);


}
}
}
}
#endif
