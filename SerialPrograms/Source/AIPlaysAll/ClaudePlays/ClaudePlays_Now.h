/*  AIPlaysAll AI Plays: what the AI that plays does now, for the program's own screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The page of a program that an AI plays shows what the AI says, what it
 *  presses and what it costs, and has a field to tell it something. This is
 *  what that page asks. PlayerSide (ClaudePlays_Orders.h) keeps it, for every
 *  program with AI Plays: one AI plays at a time. Any thread.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Now_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Now_H

#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


struct AiNow{
    bool playing = false;
    //  Another AI program plays (Claude Code, say): what it costs is not known here.
    bool external = false;
    //  It has the result of its last action, and has not answered yet.
    bool thinking = false;
    //  What it said last. Empty: nothing yet.
    std::string said;
    //  Its last action: the name of the tool ("press", "look"), and the buttons
    //  in it, if there are.
    std::string tool;
    std::vector<std::string> buttons;
    //  It waits for the player's answer to this. Empty: it does not.
    std::string question;
    uint64_t actions = 0;
    double cost_usd = 0;
    bool cost_known = true;
};
AiNow ai_now();
//  For the pictures of the self-check.
void set_ai_now(const AiNow& now);

//  What the field "Tell the AI something" does, and the line under it, in the
//  language of the program (OrdersOption, ClaudePlays_Orders.h). False: it was
//  empty, or too many wait.
bool tell_ai(const std::string& text);
std::string tell_ai_status();



}
}
}
#endif
