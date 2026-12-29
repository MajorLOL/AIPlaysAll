/*  AIPlaysAll Pokemon GO Revive (a Revive for the Pokémon that a lost fight left without HP)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After a lost fight with Team GO Rocket the three Pokémon of the party have no HP left, and the game does not heal them: they cannot fight, not against
 *  Team GO Rocket and not in the GO Battle League.  give() goes from the map into the bag, taps Max Revive (or Revive, when there is no Max Revive), taps
 *  those three in the list that opens, and goes back to the map.
 *
 *  What the game does (seen on a real phone on 29 December 2026: an unfolded one of 1768 x 2208, the game in English):
 *  - the list has only the Pokémon without HP when it opens, under the name of the item, how many of it there are ("x30") and a search field;
 *  - a tap on a Pokémon of the list uses one AT ONCE: no mark, no question.  Within a second the number goes down and its HP line fills; then a ring and a
 *    little cloud stand over its CP (3536 is read as 3936), for 3.3 seconds at the most;
 *  - the list stays open, and the healed one stays in it at its place, with a green line.  Whether a tap on that one costs another Revive was not tried;
 *  - REVIVE ALL stands low on the screen while somebody in the list has no HP.  It is never tapped: a Pokémon that the person left without HP is not the
 *    bot's.  No tap goes to the place of that button either, not even when the bot thinks that it looks at the bag (SAFE_X, SAFE_TO);
 *  - without anybody the page has the name of the item, the number and the search field, and nothing else;
 *  - the round X goes from the list to the bag, and from the bag to the map.
 *  Not seen: a list that is longer than the screen, a list whose last Revive was used, a tap on one that has HP, and the list of the ordinary Revive (the
 *  phone had none).
 *
 *  So a Pokémon is tapped when its CP is one of those that fought and its HP line is seen and has nothing in it.  The same one is tapped once more only
 *  when the picture says that nothing was used: the same number as before, and the line still empty.  At the end of the list the HP lines of the last row can
 *  stand behind REVIVE ALL.  There the CP is enough, for one tap: the list opened with Pokémon without HP only, and that one had no Revive yet.
 *  The CP is all that it goes by.  When more Pokémon on the screen have a CP than fought with it, it is not seen which of them did, and none of them is
 *  tapped.  (One on another screen of a long list is not noticed.)
 *
 *  Nothing of this comes from the Python code.  run_revive_checks() plays it on a pretend game (--mobile-test).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoRevive_H
#define PokemonAutomation_AIPlaysAll_PokemonGoRevive_H

#include <array>
#include <map>
#include <optional>
#include <vector>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Revive{


//  ---- the list of the Pokémon without HP

//  Places of that page, in fractions of the screen.
inline constexpr double COLUMNS[3] = {0.184, 0.500, 0.816};     //  the middle of the tiles of a row
inline constexpr double BAR_HALF = 0.069;                       //  half of the HP line, which stands in the middle of its tile
inline constexpr double CP_OVER = 0.2165;                       //  the CP is so far over the HP line ...
inline constexpr double TAP_OVER = 0.1225;                      //  ... and the middle of the Pokémon so far

//  A Pokémon of the list.
struct Tile{
    int cp = 0;                         //  0: not read
    Nav::Spot at;                       //  where to tap it (picture)
    double health = 0;                  //  the part of its HP line that has a colour
};
struct Page{
    std::optional<int> count;           //  how many of the item there are ("x30")
    std::vector<Tile> tiles;            //  the ones that are on the screen from their CP to their HP line, row by row
    std::vector<Tile> no_line;          //  the others with something written where their CP stands: their HP line is lower, or behind a button (health: -1)
};
//  The list, when it is on the screen: MAX REVIVE or REVIVE at the right of the top.  Each CP is cut out and read on its own (Flow::cut_out_cp()); `lines`,
//  the whole screen, miss most of them.
std::optional<Page> read_list(Loop::Host& host, const cv::Mat& shot, const Nav::Lines& lines);

//  Is this the list?  For a screen that the bot comes across: the person stopped it in the middle of the Revives, or the phone was gone for a moment.  What is
//  done with a screen that is not known taps its green button, and here that is REVIVE ALL.  (Nothing is read when the colours say no.)
bool is_list(Loop::Host& host, const cv::Mat& shot);
//  Taps the round X of the list.
void close_list(Flow::Host& host, const cv::Mat& shot);


//  ---- the way

struct Result{
    std::vector<int> given;             //  the CP of the ones that got one ...
    std::vector<int> half;              //  ... of these, the ones that got the ordinary Revive: they have a part of their HP
    std::vector<int> left;              //  ... and of the ones that got none
    bool empty_bag = false;             //  there is no Max Revive and no Revive (any more)
    bool looked = false;                //  the whole list was read: who is left is not in it and needs none, or it is not seen which one of two it is

    //  The ones that have all their HP again.
    std::vector<int> whole() const;
    //  So many should have got one and did not.
    int missed() const{ return looked ? 0 : (int)left.size(); }
};
//  From the map: one Revive for each Pokémon with one of these CP, and back to the map.  (Throws what the host throws.)
Result give(Bag::Host& host, Bag::State& bag, const std::vector<int>& cps);

//  Who waits for a Revive, by game: each app of the phone is an account of its own, with Pokémon and a bag of its own.
class Waiting{
public:
    //  A fight of this game was lost with these (0: a CP that was not read).  False: nobody waits, because none was read.
    bool lost(const QString& game, const std::array<int, 3>& cps);
    //  Those that give() is to go for now: a way through the bag that counts, whatever comes of it.  Empty: nobody waits.
    std::vector<int> next(const QString& game);
    //  What came of it.
    void done(const QString& game, const Result& result);
    void forget(const QString& game){ m_games.erase(game); }

private:
    struct Fainted{
        std::vector<int> cps;           //  who still has none
        int tries = 0;                  //  the ways through the bag for them
    };
    std::map<QString, Fainted> m_games;
};


//  Plays it on a pretend game: "FAILED: ..." lines in `report`.  Returns how many went wrong.
int run_revive_checks(QStringList& report);


}
}
}
}
#endif
