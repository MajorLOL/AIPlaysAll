/*  AIPlaysAll: how the presses reach the console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For what is measured (the reaction tests of AI Plays, the Input Timing
 *  Test of FireRed and LeafGreen): a time says little without the kind of
 *  controller it was measured with.
 *
 *  Not Controller::performance_class(): that calls sys-botbase, mGBA and the
 *  virtual controller "wired" too, because their timing is as steady.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ControllerRoute_H
#define PokemonAutomation_AIPlaysAll_ControllerRoute_H

#include <string>

namespace PokemonAutomation{

class AbstractController;

namespace AIPlaysAll{


//  "wired" or "wireless" for a board (Serial: PABotBase2), "sys-botbase",
//  "mGBA", "virtual" or "raspberry-pi" without one. Empty: none, or one not
//  known here. One word: it is part of the name a measurement is kept under.
std::string controller_route(AbstractController& controller);


}
}
#endif
