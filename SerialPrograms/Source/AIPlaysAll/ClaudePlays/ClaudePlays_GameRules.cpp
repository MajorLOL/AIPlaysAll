/*  AIPlaysAll AI Plays: what the AI may not do in a game on a console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <initializer_list>
#include <string>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeRules.h"
#include "ClaudePlays_GameRules.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


GameRules GameRules::all(GameId game){
    GameRules rules;
    if (game_has_rules(game)){
        rules.no_save = true;
        rules.no_release = true;
        rules.no_shop = true;
        rules.no_trade = true;
        rules.no_master_ball = game_has_master_ball(game);
        rules.no_options = true;
        rules.no_nickname = true;
    }
    return rules;
}
bool GameRules::any() const{
    return no_save || no_release || no_shop || no_trade || no_master_ball || no_options || no_nickname;
}

bool game_has_rules(GameId game){
    switch (game){
    case GameId::LETS_GO:
    case GameId::SWORD_SHIELD:
    case GameId::BRILLIANT_DIAMOND_SHINING_PEARL:
    case GameId::LEGENDS_ARCEUS:
    case GameId::SCARLET_VIOLET:
    case GameId::LEGENDS_ZA:
    case GameId::RUBY_SAPPHIRE_EMERALD:
        return true;
    default:
        return false;
    }
}
bool game_has_master_ball(GameId game){
    return game_has_rules(game) && game != GameId::LEGENDS_ARCEUS;
}
bool rules_check_button(GameId game, const std::string& button){
    //  (On its side, the button of a right Joy-Con that confirms is still A.
    //  In Brilliant Diamond and Shining Pearl ZL confirms too.)
    return game_has_rules(game) &&
        (button == "A" || (button == "ZL" && game == GameId::BRILLIANT_DIAMOND_SHINING_PEARL));
}


namespace{

using NintendoSwitch::PokemonFRLG::ClaudeRules;
using NintendoSwitch::PokemonFRLG::RulePress;
using NintendoSwitch::PokemonFRLG::rule_compact;
using NintendoSwitch::PokemonFRLG::rule_refusal;
using NintendoSwitch::PokemonFRLG::rule_words;

//  Whole words, as rule_words() gives them (" link trade ").
bool has_one(const std::string& words, std::initializer_list<const char*> list){
    for (const char* word : list){
        if (words.find(word) != std::string::npos){
            return true;
        }
    }
    return false;
}

const char* const WHY_SAVE = "the screen is about saving, and saving is not allowed in this session";

//  The question to save: the whole of it, or its word next to a "Yes". (The
//  word alone is a line of the main menu.) The words of the other languages are
//  those of rule_refusal(), and these.
bool asks_to_save(const std::string& words){
    if (has_one(words, {" save your progress ", " save your adventure ", " save your game ", " save the game ", " like to save ", " want to save "})){
        return true;
    }
    return
        (has_one(words, {" save ", " saving "}) && has_one(words, {" yes "})) ||
        (words.find(" guardar ") != std::string::npos && words.find(" si ") != std::string::npos) ||
        (words.find(" sauvegarder ") != std::string::npos && words.find(" oui ") != std::string::npos) ||
        (words.find(" speichern ") != std::string::npos && words.find(" ja ") != std::string::npos) ||
        (has_one(words, {" salvare ", " salva "}) && words.find(" si ") != std::string::npos);
}

//  A question about a nickname.
bool asks_nickname(const std::string& words){
    return
        has_one(words, {" nickname ", " mote ", " surnom ", " spitzname ", " spitznamen ", " soprannome "}) &&
        has_one(words, {" yes ", " would you like ", " si ", " oui ", " ja "});
}

//  The ball there is only one of, in the languages of the game.
bool has_master_ball(const std::string& words, const std::string& text){
    return
        has_one(words, {" master ball ", " meisterball "}) ||
        //  Japanese: masutaabooru.
        rule_compact(text).find(
            "\xE3\x83\x9E\xE3\x82\xB9\xE3\x82\xBF\xE3\x83\xBC\xE3\x83\x9C\xE3\x83\xBC\xE3\x83\xAB"
        ) != std::string::npos;
}

}   //  namespace


std::string game_rule_refusal(
    GameId game, const GameRules& rules, const std::string& text,
    Language language, bool main_menu
){
    if (!rules.any() || !game_has_rules(game)){
        return "";
    }
    const std::string words = rule_words(text);
    if (rules.no_save && (
        asks_to_save(words) ||
        //  (The page of Legends: Z-A: "Save Progress", "Last Saved ...".)
        (game == GameId::LEGENDS_ZA && has_one(words, {" last saved "}))
    )){
        return WHY_SAVE;
    }

    //  What these games have in common with FireRed and LeafGreen, in the
    //  languages whose words are there.
    ClaudeRules shared = ClaudeRules::none();
    shared.no_release = rules.no_release;
    //  (Legends: Arceus asks how many to craft, too.)
    shared.no_shop = rules.no_shop && !(game == GameId::LEGENDS_ARCEUS && has_one(words, {" craft "}));
    shared.no_trade = rules.no_trade && !main_menu;
    //  (In the later games "nickname" is a line of a Pokemon's menu too, next
    //  to its moves: see asks_nickname(). Japanese has no words apart.)
    shared.no_nickname = rules.no_nickname && language == Language::Japanese;
    const std::string why = rule_refusal(text, RulePress::CONFIRM, !rules.no_save || main_menu, shared, language);
    if (!why.empty()){
        return why;
    }

    //  What the later games have besides. A word is of one of them, and turns up
    //  in none of the others for something else.
    if (rules.no_release && has_one(words, {" send to professor ", " send it to professor "})){
        return "releasing a Pokemon is not allowed (sending it to the Professor is that)";
    }
    if (rules.no_trade && !main_menu && has_one(words, {
        " surprise trade ", " link code ", " begin searching ", " union circle ", " form a group ", " join a group ",
        " let anyone join ", " battle stadium ", " ranked battle ", " ranked battles ", " casual battle ", " casual battles ",
        " global room ", " local room ", " private battle ", " private battles ", " z a battle club ",
        " play with a friend nearby ", " play with others far away ", " connect to the internet ", " connect online ",
        " go online ",
    })){
        return "trades and playing online are not allowed";
    }
    if (rules.no_shop && has_one(words, {" auction ", " place a bid ", " raise the bid "})){
        return "buying and selling are not allowed";
    }
    if (rules.no_nickname && asks_nickname(words)){
        return "nicknames are not allowed";
    }
    if (rules.no_master_ball && has_master_ball(words, text)){
        return "using the Master Ball is not allowed";
    }
    if (rules.no_options && (
        has_one(words, {
            " text speed ", " skip move learning ", " vertical camera controls ", " horizontal camera controls ",
            " camera support ", " camera sensitivity ", " motion sensitivity ", " hud toggling ", " zr button confirmation ",
            " skip cutscenes ", " skip movies ", " controller rumble ", " helping functions ", " dynamic range ",
            " battle effects ", " battle animations ", " button mode ", " send to boxes ", " give nicknames ",
            " casual controls ", " gyroscope ", " minimap rotation ",
        }) ||
        //  (People in Ruby, Sapphire and Emerald talk about a battle style.)
        (game != GameId::RUBY_SAPPHIRE_EMERALD && has_one(words, {" battle style ", " battle scene "})) ||
        (game == GameId::SWORD_SHIELD && has_one(words, {" autosave "}))
    )){
        return "the game's options stay as they are";
    }
    return "";
}


std::string game_rule_instructions(const GameRules& rules){
    if (!rules.any()){
        return "";
    }
    std::string text =
        "- Some things are not yours to do, even when the goal asks for them. Before each press of A the program reads "
        "the screen, and does not press it on a screen that leads to one of them (every A on that screen: it does not "
        "see where the cursor is). Press B to back out then. Never:\n";
    if (rules.no_save){
        text += "  - save the game.\n";
    }
    if (rules.no_release){
        text += "  - release a Pokemon.\n";
    }
    if (rules.no_shop){
        text += "  - buy or sell anything.\n";
    }
    if (rules.no_trade){
        text += "  - trade a Pokemon, or play online or with others.\n";
    }
    if (rules.no_master_ball){
        text += "  - use the Master Ball.\n";
    }
    if (rules.no_options){
        text += "  - change the game's options.\n";
    }
    if (rules.no_nickname){
        text += "  - give or change a nickname (always decline).\n";
    }
    text += "  If the goal needs one of these, say so and call done instead: the user can allow it.\n";
    return text;
}


GameRulesOption::GameRulesOption(GameId game)
    : GroupOption(
        "What the AI may not do",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED,
        false,
        false
    )
    , NO_RELEASE("<b>No releasing Pok\xC3\xA9mon</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_SHOP("<b>No buying or selling</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TRADE("<b>No trades or link play</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_MASTER_BALL("<b>No Master Ball</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_OPTIONS("<b>No changes to the game's options</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_NICKNAME("<b>No nicknames</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , m_game(game)
{
    PA_ADD_OPTION(NO_RELEASE);
    PA_ADD_OPTION(NO_SHOP);
    PA_ADD_OPTION(NO_TRADE);
    if (game_has_master_ball(m_game)){
        PA_ADD_OPTION(NO_MASTER_BALL);
    }
    PA_ADD_OPTION(NO_OPTIONS);
    PA_ADD_OPTION(NO_NICKNAME);
}
GameRules GameRulesOption::rules(bool allow_save) const{
    GameRules rules;
    rules.no_save = !allow_save;
    rules.no_release = NO_RELEASE;
    rules.no_shop = NO_SHOP;
    rules.no_trade = NO_TRADE;
    rules.no_master_ball = NO_MASTER_BALL && game_has_master_ball(m_game);
    rules.no_options = NO_OPTIONS;
    rules.no_nickname = NO_NICKNAME;
    return rules;
}



//
//  The tests.
//

namespace{

class Test_GameRules : public UnitTest{
public:
    Test_GameRules()
        : UnitTest("AIPlaysAll::ClaudePlays GameRules - the words of the screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const GameId sv = GameId::SCARLET_VIOLET;
        const GameRules all = GameRules::all(sv);
        const GameRules none;
        const auto refused = [&](const std::string& text, Language language = Language::English, bool main_menu = false){
            return !game_rule_refusal(sv, all, text, language, main_menu).empty();
        };
        //  What has to be refused.
        for (const char* text : {
            "Would you like to save your progress?\nYes\nNo",
            "Save\nYes\nNo",
            "Pick it up\nCheck summary\nRelease\nNever mind",
            "Welcome!\nI'd like to buy something\nI'd like to sell something\nSee ya!",
            "Tera Raid Battle\nLink Trade\nSurprise Trade\nLink Battle\nBattle Stadium\nMystery Gift",
            "Set Link Code\nBegin Searching",
            "Form a group\nJoin a group",
            "MASTER BALL\nThe best Pok\xC3\xA9 Ball with the ultimate level of performance.",
            "Would you like to give a nickname to the newly caught Lechonk?\nYes\nNo",
            "Text Speed\nFast\nSkip Move Learning\nOff",
        }){
            if (!refused(text)){
                return std::string("not refused: ") + text;
            }
            if (!game_rule_refusal(sv, none, text).empty()){
                return std::string("refused without a rule: ") + text;
            }
        }
        //  What the player does all the time.
        for (const char* text : {
            "",
            "Bag\nBoxes\nPicnic\nPok\xC3\xA9 Portal\nOptions\nSave",
            "Fly here\nSet as destination\nNever mind",
            "Party and Boxes Held Items Battle Teams\nBox 18\nAll Boxes Search",
            "Please heal my Pok\xC3\xA9mon\nTell me where to go next\nNever mind",
            "Check summary\nRemember moves\nForget moves\nUse TMs to learn moves\nChange nickname",
            "Clavell\nSprigatito, the Grass Cat Pok\xC3\xA9mon.",
            "Battle\nPok\xC3\xA9mon\nBag\nRun",
            "Pok\xC3\xA9 Ball\nA device for catching wild Pok\xC3\xA9mon.",
        }){
            if (refused(text)){
                return std::string("refused: ") + text + " (" + game_rule_refusal(sv, all, text) + ")";
            }
        }
        //  Another language, and its main menu.
        if (!refused("Rel\xC3\xA2" "cher ce Pok\xC3\xA9mon ?", Language::French) || !refused("Voulez-vous sauvegarder ?\nOui\nNon", Language::French)){
            return "French";
        }
        if (refused("Sac\nBo\xC3\xAEtes\nPique-nique\nOptions\nSauvegarder", Language::French, true)){
            return "the French main menu";
        }
        if (!refused("Sac\nSauvegarder\nVoulez-vous sauvegarder ?\nOui\nNon", Language::French, true)){
            return "the French question over the main menu";
        }
        //  The other games.
        struct Case{
            GameId game;
            bool refused;
            const char* text;
        };
        const Case cases[] = {
            {GameId::LETS_GO, true, "Send to Professor Oak"},
            {GameId::LETS_GO, true, "Link Trade\nLink Battle"},
            {GameId::LETS_GO, false, "Party\nCheck summary\nMoves\nNever mind"},
            {GameId::SWORD_SHIELD, true, "Would you like to save your adventure so far?\nYes\nNo"},
            {GameId::SWORD_SHIELD, true, "Move\nCheck summary\nCheck held item\nMarks\nRelease\nCancel"},
            {GameId::SWORD_SHIELD, true, "Text Speed\nBattle Effects\nBattle Style\nSend to Boxes"},
            {GameId::SWORD_SHIELD, true, "Give Nicknames\nGyroscope\nAutosave"},
            {GameId::SWORD_SHIELD, true, "Battle Stadium\nRental Teams"},
            {GameId::SWORD_SHIELD, false, "Fight\nPok\xC3\xA9mon\nBag\nRun"},
            {GameId::SWORD_SHIELD, false, "Do you want to use a Quick Ball?"},
            {GameId::BRILLIANT_DIAMOND_SHINING_PEARL, true, "Would you like to enter the Union Room?"},
            {GameId::BRILLIANT_DIAMOND_SHINING_PEARL, true, "Buy\nSell\nGoodbye"},
            {GameId::BRILLIANT_DIAMOND_SHINING_PEARL, false, "Would you like to use Surf?\nYes\nNo"},
            {GameId::LEGENDS_ARCEUS, true, "Release this Pok\xC3\xA9mon?"},
            {GameId::LEGENDS_ARCEUS, false, "Craft items\nHeal your team\nRest a while"},
            {GameId::LEGENDS_ARCEUS, false, "Craft\nHow many would you like?"},
            {GameId::LEGENDS_ARCEUS, true, "How many would you like?"},
            {GameId::LEGENDS_ARCEUS, true, "Camera Sensitivity\nMotion Sensitivity"},
            {GameId::LEGENDS_ZA, true, "Link Trade\nLink Battle"},
            {GameId::LEGENDS_ZA, true, "MASTER BALL"},
            {GameId::LEGENDS_ZA, true, "Save Progress\nLast Saved 12/28/2026 10:15"},
            {GameId::LEGENDS_ZA, false, "Fast travel here?\nYes\nNo"},
            {GameId::RUBY_SAPPHIRE_EMERALD, true, "Would you like to save the game?\nYES\nNO"},
            {GameId::RUBY_SAPPHIRE_EMERALD, true, "BUY\nSELL\nQUIT"},
            {GameId::RUBY_SAPPHIRE_EMERALD, true, "TEXT SPEED\nBATTLE SCENE\nBATTLE STYLE"},
            {GameId::RUBY_SAPPHIRE_EMERALD, false, "Your battle style is intriguing."},
            {GameId::RUBY_SAPPHIRE_EMERALD, false, "POK\xC3\xA9" "DEX\nPOK\xC3\xA9MON\nBAG\nSAVE\nOPTION\nEXIT"},
        };
        for (const Case& item : cases){
            const std::string why = game_rule_refusal(item.game, GameRules::all(item.game), item.text);
            if (why.empty() == item.refused){
                return std::string(item.refused ? "not refused: " : "refused: ") + item.text + " (" + why + ")";
            }
        }
        //  "Link Play" is a line of a main menu.
        const char* const MAIN_MENU = "Link Play\nMystery Gift\nOptions\nSave";
        const GameRules za = GameRules::all(GameId::LEGENDS_ZA);
        if (!game_rule_refusal(GameId::LEGENDS_ZA, za, MAIN_MENU, Language::English, true).empty() ||
            game_rule_refusal(GameId::LEGENDS_ZA, za, MAIN_MENU).empty()
        ){
            return "the main menu";
        }
        if (GameRules::all(GameId::LEGENDS_ARCEUS).no_master_ball || !GameRules::all(GameId::SWORD_SHIELD).no_master_ball){
            return "the games with a Master Ball";
        }
        if (rules_check_button(GameId::SUIKA_GAME, "A") || rules_check_button(sv, "B") || !rules_check_button(sv, "A") ||
            rules_check_button(sv, "ZL") || !rules_check_button(GameId::BRILLIANT_DIAMOND_SHINING_PEARL, "ZL")
        ){
            return "the buttons";
        }
        if (GameRules::all(GameId::OTHER_GAMES).any() || GameRules::all(GameId::SUIKA_GAME).any()){
            return "rules for a game without";
        }
        if (game_rule_instructions(all).find("Master Ball") == std::string::npos || !game_rule_instructions(none).empty()){
            return "the instructions";
        }
        return true;
    }
};

}   //  namespace

void add_tests_GameRules(UnitTestDatabase& database){
    database.add<Test_GameRules>();
}


}
}
}
