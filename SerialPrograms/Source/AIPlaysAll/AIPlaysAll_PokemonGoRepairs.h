/*  AIPlaysAll Pokemon GO Repairs (new screens of the game without a new build)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What there is to repair in Pokémon GO (AIPlaysAll_Recognition.h), and where the
 *  repairs of a run come from (AIPlaysAll_RecognitionFetch.h). The bot asks for them
 *  through Phone::AgentHost:
 *
 *  - a card that is in the way: at every step before a screen gets its own treatment
 *    (Step::step()), at the start of the game from the second look on that shows
 *    nothing it knows (Start::restart_game()), and in the menus where the bot closes
 *    a card or does not find what it went back to: Cards::close_card() (the way to
 *    the map and to a battle), Gifts::back_to_list() and Bag::bag_to_map();
 *  - words: in everything that is read for the bot, a page or a single button. Not
 *    while it cleans up the bag: what is thrown away goes by what the game says;
 *  - screens: before the screen classifier, and for the look at the map;
 *  - places: the plain taps, on the picture of that moment. Not the swipes, the
 *    throws and the quick taps of a fight;
 *  - numbers: how sure the looks at the map and the screen classifier have to be.
 *
 *  Not repaired this way: the models themselves (go-models-1) and the fights. Those
 *  still need a new build.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoRepairs_H
#define PokemonAutomation_AIPlaysAll_PokemonGoRepairs_H

#include <functional>
#include <optional>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_Recognition.h"
#include "AIPlaysAll_RecognitionFetch.h"
#include "AIPlaysAll_PokemonGoBrain.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Repair{


//  Where a card is looked for besides the screens of the classifier.
inline constexpr const char* AT_START = "start";        //  the game is starting
inline constexpr const char* IN_MENUS = "menus";        //  a walk through the menus came on a card, or on a screen that it does not know

//  Pokémon GO: its screens, its buttons ("green", "orange", "x"), its numbers, and what is never touched.
const Recognition::Game& game();


//  The repairs of a run: fetched while it goes on.
class Kit{
public:
    //  `folder`: the folder of the bot; the files are in "recognition" in it. `log`: from any thread, until the Kit is gone.
    Kit(const QString& folder, std::function<void(const QString& line, bool warning)> log);
    //  Fetches from now on (when the person wants that: Recognition::fetch_repairs()).
    void start(){ m_keeper.start(); }
    Recognition::Keeper& keeper(){ return m_keeper; }
    Recognition::Repairs& repairs(){ return m_repairs; }

private:
    Recognition::Keeper m_keeper;
    Recognition::Repairs m_repairs;
};


//  The text readers as they are, without the repairs: a page, and one line of a picture that was cut out. A page that could not be read
//  is an error (std::runtime_error) and not one without words: a repair touches nothing then.
struct Reading{
    std::function<Nav::Lines(const cv::Mat& img)> page;
    std::function<QString(const cv::Mat& line)> line;
};
//  What the screen says, with the labels of its wide buttons (the page alone often misses white letters on green).
Recognition::Words read(const cv::Mat& img, const Reading& reading);

//  What was read, in the words that the bot looks for; `width` and `height`: of the picture. False: nothing changes.
bool say(Recognition::Repairs& repairs, Nav::Lines& lines, int width, int height);
QString say(Recognition::Repairs& repairs, const QString& line);

//  The lowest wide button of this colour, or the round X at the bottom ("x").
std::optional<Recognition::Spot> find_button(const cv::Mat& img, const QString& kind);

//  A card of the repairs on this screen (a name of the classifier, AT_START or IN_MENUS) is taken away. False: there is none.
bool card(Recognition::Repairs& repairs, Recognition::Look& look, const QString& screen, Recognition::Hands& hands);
//  The screen (with Catch::believed()), when the classifier said this, with the repairs.
std::pair<QString, double> screen(Recognition::Repairs& repairs, Recognition::Look& look, const std::pair<QString, double>& said);
//  How sure the looks at the map have to be, with the repairs.
Brain::Thresholds thresholds(const Recognition::Repairs& repairs, const Brain::Thresholds& usual);

//  The check of all of it, on drawn screens: the number of failures; a line "FAILED: ..." for each, and the count at the end.
int run_repair_checks(const QString& cases, QStringList& report);


}
}
}
}
#endif
