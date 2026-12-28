/*  AIPlaysAll AI Plays: the experts for games that are only seen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A game on a console gives no memory: the program has its picture and its
 *  controller. For two of them it still can do in one call what costs an AI
 *  many, and does badly (the Pokemon games have routines of Pokemon
 *  Automation's programs for that: ClaudePlays_ScarletViolet.h and others):
 *
 *  -   Suika Game: the tool "drop_at" brings the cloud to a place over the box
 *      and lets the fruit go. (Pressing LEFT and RIGHT by guess from pictures
 *      is what an AI is worst at.)
 *
 *  -   Balatro: the tool "score_hand" works out what each hand of the cards
 *      scores with these jokers, which is the best, and what to throw away.
 *      (An AI cannot do that sum by heart.)
 *
 *  Both are experimental: written from what is publicly known of the games and
 *  tested with drawn pictures and made-up cards, not with the games.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_ScreenExperts_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_ScreenExperts_H

#include <memory>
#include <string>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


//  Suika Game on the Switch.
std::unique_ptr<GameExpert> make_suika_expert();

//  Balatro, on whatever console: it presses nothing.
std::unique_ptr<GameExpert> make_balatro_expert();
//  Its tool, for the tests: "input" is the JSON of the AI's.
PlayResult balatro_score_hand(const std::string& input);


void add_tests_ScreenExperts(UnitTestDatabase& database);



}
}
}
#endif
