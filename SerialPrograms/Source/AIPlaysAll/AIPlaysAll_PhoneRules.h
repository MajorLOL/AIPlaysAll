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
 *  A game with a program of its own (AIPlaysAll_PhonePlay.h) can add limits of
 *  its own (PhoneLimits): the currencies that are bought with money, by the names
 *  the game gives them. Nobody can turn those off. They ask for more than the
 *  rules above, because the confirm button of such a window can be a picture
 *  without a word: on a window that would spend one, nothing is touched but what
 *  says Cancel, and a swipe that begins there is not made either.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneRules_H
#define PokemonAutomation_AIPlaysAll_PhoneRules_H

#include <string>
#include <vector>
#include <QPoint>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{
    class Screen;
}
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


//  What is never done in one game, whatever the goal and the options say. The
//  words are those on the screen of the game (English, any case).
struct PhoneLimits{
    //  What is never spent, for the AI and for the log: "Originite Prime, Orundum
    //  and money".
    std::string never_spent;
    //  The currencies of it by name. A screen that names one together with a word
    //  of spending ("Spend", "Exchange" ...) is closed; so is a button that agrees
    //  to something (OK, Confirm) on any screen that names one.
    std::vector<const char*> currencies;
    //  Words of the pages where only paying or pulling is done, each in a line of
    //  the screen: such a screen is closed.
    std::vector<const char*> closed_pages;
    //  The buttons that lead there.
    std::vector<const char*> closed_buttons;
    //  Words of the shops in the modes of the game that take what was earned in the
    //  mode itself: there the AI may buy.
    std::vector<const char*> own_shops;
    //  Questions that are never agreed to for another reason, and which.
    std::vector<const char*> closed_questions;
    std::string questions_why;
};

//  What the limits and the rules forbid of a touch on "point" (in pixels of the
//  picture) of this screen, or of a swipe that begins there. Empty: it may be made.
std::string phone_touch_refusal(
    const PhoneGame::Screen& screen, const QPoint& point, const PhoneLimits& limits, const PhoneRules& rules
);
//  The text under a finger there, for the log. Empty: there is none.
std::string phone_text_at(const PhoneGame::Screen& screen, const QPoint& point);
//  The lines of the AI's instructions about the limits.
std::string phone_limits_instructions(const PhoneLimits& limits);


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
