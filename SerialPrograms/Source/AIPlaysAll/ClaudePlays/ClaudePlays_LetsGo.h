/*  AIPlaysAll AI Plays: what the program tells the AI of Let's Go, Pikachu! and Let's Go, Eevee!
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Without tools: the programs of these games are resets and farming, with no
 *  routine that an AI could use on its way through the story.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_LetsGo_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_LetsGo_H

#include <memory>
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


std::unique_ptr<GameExpert> make_lets_go_expert();


}
}
}
#endif
