/*  AIPlaysAll Pokemon GO Party (the battle parties of the Pokémon GO bot: what the pictures say)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the reading of the text leaves out (the first two: a run on 23 December 2026, build 0.3.19.5):
 *
 *  - The Holiday Cup takes six types.  The game offered the last party all the same, with a Weezing in it that may not take part: that one is faded
 *    and USE THIS PARTY is pale.  The bot tapped it and waited two times 240 seconds.  use_off() sees the pale button, slots_out() says which
 *    Pokémon are faded (or missing), and swap_out() takes another one from the list that the game shows for that slot.
 *
 *  - That list is in the order that the player last chose, not the highest CP first, and an unfolded phone shows three tiles of it.  The first one
 *    was taken: a Snover of CP 507 for a league of 1500, while the last scan had a Doublade of CP 1497, and two battles were fought with it (24
 *    December 2026).  So the list is searched now: first for the best Pokémon of the teams file, then by CP from the limit of the league down.
 *
 *  - The game keeps the party of a cup for the next battle and the next day, so in a cup (is_cup()) a Pokémon that is far under the limit is changed too
 *    when the party may take part (weak_slot()).  When the game does not take the party after that, one other is tried and then the weak one goes back.
 *    The party of an open league is only changed when the game does not take it: what is in it can be the player's own choice.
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
#include <utility>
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

//  Which of the three (0, 1, 2) this CP belongs to, and the middle of their tiles (part of the width).
inline constexpr double TILE_X[3] = {0.312, 0.499, 0.687};
int column_of(const Nav::PartyCp& cp, int w);

//  Is this the party screen of a cup?  Its title (the upper half of the screen) or the league that was chosen on the list of the leagues says CUP.
bool is_cup(const Nav::Lines& screen, int h, const QString& league);
//  The highest CP that the league of this party screen takes ("Max CP per Pokémon: 1.500"): 500, 1500 or 2500; 0: no limit, or not read.
int cap_of(const Nav::Lines& lines);
//  The weakest Pokémon of the party when it is far under the highest CP of the league (WEAK) and its CP is not in `looked` yet: which of the three.
inline constexpr double WEAK = 0.80;
std::optional<int> weak_slot(const std::vector<Nav::PartyCp>& cps, int w, int cap, const std::set<int>& looked);

//  The tiles of the list of the Pokémon, row by row: the CP, the name under it ("" when it is not read) and where to tap.
struct Tile{
    int cp = 0;
    QString name;
    Nav::Spot at;
};
//  `search_y`: the height of the search field, when Search is not read in it (0: where it is on a narrow phone).  Everything under it keeps its
//  distance to it: on an unfolded phone the field is lower and the tiles are higher.
std::vector<Tile> picker_tiles(const Nav::Lines& lines, int w, int h, int search_y = 0);

//  The dark letters of a picture alone, black on white: for a second look at a list with only one tile, whose number the reader can miss.
cv::Mat letters_only(const cv::Mat& shot);

//  Is a search for one Pokémon by its name and its CP that shows none a sure thing (it is not there), or was it not typed, or not read?  "" when it is
//  sure: the search field shows what was typed, no tile is read, and the number of Pokémon under POKÉMON is 0 (or, when that is not read, there is nothing
//  where the first tile stands).  Else why not.  `looks`: what was read of the list, and of its dark letters alone; `search_y`: as for picker_tiles().
QString not_sure(const cv::Mat& list, const std::vector<Nav::Lines>& looks, const QString& name, int cp, int search_y);

//  Is a Pokémon of the list pale?  The game dims its CP and its picture (the name under it stays dark) when it cannot fight now.  (On 28 December 2026
//  Metagross CP 3536 was chosen at 17:33, lost all its HP against a leader of Team GO Rocket at 18:20, and was pale from then on: its CP was not read, and
//  the party of the Master League failed on every run.)
//  is_pale(): the tile at `at` (Tile::at).  pale_alone(): the tile of a search for one Pokémon by its name and its CP, whose number was not read; the search
//  field has to show what was typed and the list has to say that it shows one.  The other parameters are those of not_sure().
bool is_pale(const cv::Mat& list, const Nav::Spot& at);
bool pale_alone(const cv::Mat& list, const std::vector<Nav::Lines>& looks, const QString& name, int cp, int search_y);

//  The word Search in the list of the Pokémon: nothing is typed there yet.
const Nav::Word* search_word(const Nav::Lines& lines);
//  CANCEL at the bottom: the list of the Pokémon is open (also when a search is in its field, Nav::party_screen() asks for the word Search too).
const Nav::Word* cancel_word(const Nav::Lines& lines, int h);

//  The search for the Pokémon of `from` to `to` CP without the ones in `skip` ("cp1395-1496,cp1500"); "" when nothing is left.
QString cp_search(int from, int to, const std::set<int>& skip);

//  Takes another Pokémon for `slot` of the party (none: the first one of slots_out()): its tile, the best Pokémon that the list has (see the top), DONE.
//  Returns "" when the list is closed again, else why it could not be done.  With `slot` only one that is not far under the limit is taken, and the
//  list is left with CANCEL when there is none.  A party that is pale after that is put right first: another one for the same slot, or the weak one
//  back (Swaps::back).  The search stops after about a minute: then the best one that was seen, or CANCEL.
//  `screen`: what was read on the party screen; `seen`: the names of the party that were read, with their CP (the game takes no two of the same kind);
//  `swaps`: what was tried before in this run.
QString swap_out(
    Flow::Host& host, const cv::Mat& shot, const Nav::Lines& screen, const std::vector<Nav::PartyCp>& cps,
    const std::vector<std::pair<QString, int>>& seen, Flow::Swaps& swaps, std::optional<int> slot = std::nullopt
);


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
