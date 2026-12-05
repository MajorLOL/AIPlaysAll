/*  Pokemon FRLG: what Claude may not do
 *
 *  AIPlaysAll's own (experimental: the words below are FireRed's and
 *  LeafGreen's texts in English, Spanish, French, German, Italian and
 *  Japanese, not yet read off a console).
 *
 *  The AutoStory may sell, buy, save and reset: it knows what it does.
 *  Claude (AI Plays, and a detour of the Twitch chat) may not do what cannot
 *  be undone or what costs the run, even when a goal or a viewer asks for it.
 *  Each rule is said to Claude in its instructions, and the program checks
 *  it as well: before Claude's press of A or START (and of LEFT or RIGHT in
 *  the options) the program reads the game screen, and a press that would
 *  confirm a forbidden screen is not made.
 *
 *  What is ruled out by the tools themselves, for every session: HOME and
 *  the console's menus (the tool has no HOME, ZL or ZR), a soft reset and
 *  deleting the save (both need buttons held together; the tool presses one
 *  at a time).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudeRules_H
#define PokemonAutomation_PokemonFRLG_ClaudeRules_H

#include <string>
#include "CommonFramework/Language.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


struct ClaudeRules{
    bool no_release = true;         //  release a Pokemon
    bool no_shop = true;            //  buy or sell (a mart, a vending machine, a salesman)
    bool no_trade = true;           //  trade, the Cable Club, the Union Room
    bool no_toss = true;            //  throw an item away, use the Master Ball
    bool no_options = true;         //  the game's options (text speed and the rest)
    bool no_nickname = true;        //  give or change a nickname
    bool no_team_order = true;      //  the order of the party, the PC's boxes
    bool no_new_game = true;        //  start a new game, clear the save

    //  Every rule on: a detour of the chat always has these.
    static ClaudeRules all(){ return ClaudeRules(); }
    static ClaudeRules none();
    bool any() const;
};


//  A press Claude asked for, as the rules see it.
enum class RulePress{
    CONFIRM,    //  A or START: chooses what the cursor is on, says YES
    SIDEWAYS,   //  LEFT or RIGHT: changes a value in the options
    OTHER,      //  B, SELECT, L, R, UP, DOWN
};

//  The words of "text" for the rules: lower case, an accented letter
//  without its accent (the e of POKeMON, the Spanish vowels and n), each
//  sign that is not a letter or a digit a space, and a space at both ends
//  (" release this pokemon ").
std::string rule_words(const std::string& text);

//  "text" without its spaces (the narrow ones and Japanese's wide one):
//  for the Japanese words, which have no spaces between them.
std::string rule_compact(const std::string& text);

//  The rules have the words of the game in "language".
bool rule_language_known(Language language);

//  The game's language from the text of its start menu: "latin" read as
//  English, "japanese" read as Japanese (either may be empty). "needed":
//  how many of the menu's words of one language must be there (more on a
//  screen that may not be the menu). None: not known.
Language language_from_start_menu(const std::string& latin, const std::string& japanese, int needed);

//  What the rules forbid of a press of "press" while the game screen shows
//  "screen" (what the OCR read, any case). Empty: the press may be made.
//  "allow_save": the user lets Claude save. "language": the game's; its
//  words are checked on top of the English ones.
std::string rule_refusal(
    const std::string& screen, RulePress press,
    bool allow_save, const ClaudeRules& rules,
    Language language = Language::English
);

//  The lines of Claude's instructions about them ("- ... Never:"). Saving
//  is said apart, as the user allows it or not.
std::string rule_instructions(const ClaudeRules& rules);

//  The test of the words (the program's self-test): empty if all is well,
//  otherwise one line for each failure.
std::string claude_rules_test_failures();


//  The rules as options of AI Plays: each one can be turned off there.
class ClaudeRulesOption : public GroupOption{
public:
    ClaudeRulesOption();
    ClaudeRules rules() const;

    BooleanCheckBoxOption NO_RELEASE;
    BooleanCheckBoxOption NO_SHOP;
    BooleanCheckBoxOption NO_TRADE;
    BooleanCheckBoxOption NO_TOSS;
    BooleanCheckBoxOption NO_OPTIONS;
    BooleanCheckBoxOption NO_NICKNAME;
    BooleanCheckBoxOption NO_TEAM_ORDER;
    BooleanCheckBoxOption NO_NEW_GAME;
};


}
}
}
#endif
