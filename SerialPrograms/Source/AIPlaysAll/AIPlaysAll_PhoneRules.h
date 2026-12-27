/*  AIPlaysAll: what Claude may not do on the phone (AI Plays, Android games
 *  and Pokemon GO)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The same idea as FireRed and LeafGreen's rules (PokemonFRLG_ClaudeRules.h):
 *  each rule is said to Claude in its instructions, and the program checks it
 *  as well. Before each touch of Claude the program reads the screen twice: the
 *  part under the finger (about a button's size), and the whole screen. A touch
 *  is not made when the button under it says what a rule forbids (TRANSFER,
 *  BUY, SIGN OUT ...), or when the screen is a question about it and the button
 *  agrees to it (YES, OK, CONFIRM ...). Swipes and BACK are not checked: they
 *  do not agree to anything.
 *
 *  Experimental: the words are those of the English texts of the games (Pokemon
 *  GO, Google Play), not yet read off a phone. A word that is read wrong only
 *  lets a touch through, as before; a word read where it does not belong only
 *  refuses a touch, and Claude touches elsewhere or presses BACK.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneRules_H
#define PokemonAutomation_AIPlaysAll_PhoneRules_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Android{


struct PhoneRules{
    //  Every game on the phone.
    bool no_purchase = true;        //  buy, pay, subscribe (the shop, Google Play)
    bool no_account = true;         //  sign out, delete, uninstall, remove a friend
    //  Pokemon GO only (false for other games).
    bool no_transfer = false;       //  transfer a Pokemon to the professor
    bool no_upgrade = false;        //  power up, evolve, purify, a new attack
    bool no_trade = false;          //  trade a Pokemon
    bool no_discard = false;        //  throw items away
    bool no_players = false;        //  GO Battle League and battles against people

    //  All the rules of the game: Pokemon GO's too, when "pokemon_go".
    static PhoneRules all(bool pokemon_go);
    static PhoneRules none();
    bool any() const;
};


//  What the rules forbid of a touch on a button that reads "button", on a
//  screen that reads "screen" (what the OCR read, any case). Empty: the touch
//  may be made.
std::string phone_rule_refusal(const std::string& button, const std::string& screen, const PhoneRules& rules);

//  What a button may not say with these rules ("buy", "power up"): the words
//  that phone_rule_refusal() looks for on it.
std::vector<std::string> phone_rule_buttons(const PhoneRules& rules);

//  The part of the screen read as "the button under the finger", as parts of
//  the screen (0 to 1), for a touch at (fx, fy) (parts of the screen too).
void phone_rule_button_box(double fx, double fy, double& x, double& y, double& width, double& height);

//  The lines of Claude's instructions about the rules.
std::string phone_rule_instructions(const PhoneRules& rules);

//  The test of the words: empty if all is well, otherwise one line for each
//  failure.
std::string phone_rules_test_failures();


//  The rules as options of AI Plays: each one can be turned off there.
//  Pokemon GO's rules are only in the program of Pokemon GO.
class PhoneRulesOption : public GroupOption{
public:
    explicit PhoneRulesOption(bool pokemon_go);
    PhoneRules rules() const;

private:
    const bool m_pokemon_go;
    BooleanCheckBoxOption NO_PURCHASE;
    BooleanCheckBoxOption NO_ACCOUNT;
    BooleanCheckBoxOption NO_TRANSFER;
    BooleanCheckBoxOption NO_UPGRADE;
    BooleanCheckBoxOption NO_TRADE;
    BooleanCheckBoxOption NO_DISCARD;
    BooleanCheckBoxOption NO_PLAYERS;
};


}
}
}
#endif
