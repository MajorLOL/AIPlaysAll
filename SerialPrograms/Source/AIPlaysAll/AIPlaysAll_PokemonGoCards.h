/*  AIPlaysAll Pokemon GO Cards (what the game puts over the map on its first start of a day, in the Pokémon GO bot)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The first start of a day brings cards that BACK does not close.  From 16 to 22 December 2026 they stopped 4 of the 12 rounds of battles on a Galaxy
 *  Z Fold3, and of the 14 starts that waited their whole 100 seconds for the map 9 stood in front of the first of them:
 *  - the notice of the start as a picture (a yellow warning sign, only OK under it): it has no words, and the start looked for words;
 *  - an invitation for the Weekly Challenge: a green CHOOSE GROUP and MAYBE LATER in white under it (14 minutes on 22 December);
 *  - 'add these trainers' after a finished Weekly Challenge: CONTINUE at the bottom, no button;
 *  - 'You walked 35,3 km last week!' of Adventure Sync, on Monday;
 *  - 'A new version of Pokémon GO is available': its green OK opens the store of the phone, CONTINUE under it goes on without.
 *
 *  way_out() says where such a card is tapped away.  It never says yes to anything: it looks for the words that say no, for CONTINUE where that is the
 *  only thing to tap, and for the round X that the game puts at the bottom in the middle of its screens (round_x(), seen in the picture).
 *
 *  Nothing of this comes from the Python code.  run_cards_checks() holds it to pictures that are drawn (--mobile-test); on 42 screenshots of the real
 *  game (a Fold3 that is open, 1768 x 2208) the X was found on the 19 that have it and on none of the others.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoCards_H
#define PokemonAutomation_AIPlaysAll_PokemonGoCards_H

#include <functional>
#include <optional>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoFlow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Cards{


//  The round X with which the game closes a screen: at the bottom, exactly in the middle, light on blue-green or blue-green on white.  Its middle, in
//  fractions of the picture.  (Not the round check mark of a result screen, and not the Poké Ball of the map.)
std::optional<Vision::Spot> round_x(const cv::Mat& img);

//  The notice of the start as a picture: a big yellow warning sign (a triangle on its base) with a green button under it.  The middle of that button.
std::optional<Vision::Spot> warning_sign(const cv::Mat& img);

//  Is there something on the screen that a card can be closed with: a green button or the round X?  (The game that is still loading has neither.)
bool something_to_tap(const cv::Mat& img);

//  The question whether the game may be updated ('A new version of Pokémon GO is available.'): its green button is never tapped.
bool update_question(const Nav::Lines& lines);


//  Reads one line of black letters on white (Loop::Host::ocr_line()).
typedef std::function<QString(const cv::Mat&)> ReadLine;

struct WayOut{
    Loop::Point at;                     //  on the canvas
    QString what;                       //  for the log: "MAYBE LATER", "CONTINUE", "the round X"
};
//  The words that say no (MAYBE LATER, NOT NOW, NO THANKS, REMIND ME LATER).  `lines`: the reading of the whole screen; the words under a green button,
//  white letters that this reading leaves out, are read once more by themselves.
std::optional<WayOut> refusal(const cv::Mat& img, const Nav::Lines& lines, const ReadLine& read);
//  Where a card that is in the way is tapped away; nothing when none of its ways out is seen.  `with_x`: the round X counts too (BACK is tried first: it
//  closes most screens that have one).
std::optional<WayOut> way_out(const cv::Mat& img, const Nav::Lines& lines, const ReadLine& read, bool with_x);

//  Taps a card away that is in the way (way_out()); false: there is none, nothing was done.
bool close_card(Flow::Host& host, const cv::Mat& img, const Nav::Lines& lines, bool with_x);


//  Holds the readers above to pictures that are drawn here.  Returns how many went wrong; "FAILED: ..." lines in `report` say which, the last line says
//  how many there were.
int run_cards_checks(QStringList& report);


}
}
}
}
#endif
