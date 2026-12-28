/*  AIPlaysAll AI Plays: what the AI may not do in a game on a console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  In FireRed and LeafGreen the program does not only tell the AI what it may
 *  not do: before a press of A it reads the screen, and a press that would
 *  say yes to a forbidden screen is not made (PokemonFRLG_ClaudeRules.h).
 *  This is the same for the other Pokemon games of the Switch, and for Ruby,
 *  Sapphire and Emerald: saving (when the user did not allow it), releasing,
 *  buying and selling, trades and playing online, the Master Ball, the game's
 *  options and nicknames. Each one can be turned off on the page of the program.
 *
 *  The cursor is not read, so a screen with such a word refuses every A on it:
 *  B is what leaves it.
 *
 *  Experimental: the words are those of the games' menus as they are publicly
 *  known, not read off a console. A word that is wrong only lets a press
 *  through, as before.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_GameRules_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_GameRules_H

#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "CommonFramework/Language.h"
#include "ClaudePlays_Games.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


struct GameRules{
    bool no_save = false;           //  save the game
    bool no_release = false;        //  release a Pokemon
    bool no_shop = false;           //  buy or sell, bid at an auction
    bool no_trade = false;          //  trade, play online
    bool no_master_ball = false;    //  use the Master Ball
    bool no_options = false;        //  the game's options
    bool no_nickname = false;       //  give or change a nickname

    //  Every rule this game has. (For an AI that nobody watches: a rescue in
    //  another program.)
    static GameRules all(GameId game);
    bool any() const;
};

//  The program knows the words of this game's menus.
bool game_has_rules(GameId game);
//  There is a Master Ball in it. (Not in Legends: Arceus.)
bool game_has_master_ball(GameId game);

//  This button says yes in this game.
bool rules_check_button(GameId game, const std::string& button);

//  Why A may not be pressed while the screen shows "text" (what the program
//  read, any case), as the end of "because ...". Empty: it may.
//  "language": the game's: its words are checked on top of the English ones.
//  "main_menu": the game's main menu is open, on which "Save" and "Link Play"
//  are just the names of lines.
std::string game_rule_refusal(
    GameId game, const GameRules& rules, const std::string& text,
    Language language = Language::English, bool main_menu = false
);

//  The lines of the AI's instructions about them. Empty: no rule.
std::string game_rule_instructions(const GameRules& rules);


//  The rules as options of the page of a game.
class GameRulesOption : public GroupOption{
public:
    explicit GameRulesOption(GameId game);
    //  "allow_save": the user lets the AI save.
    GameRules rules(bool allow_save) const;

    BooleanCheckBoxOption NO_RELEASE;
    BooleanCheckBoxOption NO_SHOP;
    BooleanCheckBoxOption NO_TRADE;
    BooleanCheckBoxOption NO_MASTER_BALL;
    BooleanCheckBoxOption NO_OPTIONS;
    BooleanCheckBoxOption NO_NICKNAME;

private:
    const GameId m_game;
};


void add_tests_GameRules(UnitTestDatabase& database);


}
}
}
#endif
