/*  Pokemon FRLG: what Claude may not do
 *
 *  AIPlaysAll's own (experimental).
 *
 *  The words come from the English texts of FireRed and LeafGreen (the
 *  menus and questions of the decompilation, pret/pokefirered): what is on
 *  the screen just before the press that cannot be undone. The Spanish ones
 *  (a tester plays a Spanish FireRed) are the words of the Spanish games'
 *  menus and questions as far as known, not yet read off a console: a word
 *  that is wrong only lets a press through, as it did before. The words of
 *  both languages are always checked: they do not turn up in each other's
 *  texts. The cursor is
 *  not read, so a screen with such a word refuses every A on it: in a mart
 *  Claude can only leave (B), not choose BUY or SELL.
 *
 */

#include <cctype>
#include "PokemonFRLG_ClaudeRules.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


ClaudeRules ClaudeRules::none(){
    ClaudeRules rules;
    rules.no_release = false;
    rules.no_shop = false;
    rules.no_trade = false;
    rules.no_toss = false;
    rules.no_options = false;
    rules.no_nickname = false;
    rules.no_team_order = false;
    rules.no_new_game = false;
    return rules;
}

bool ClaudeRules::any() const{
    return no_release || no_shop || no_trade || no_toss ||
        no_options || no_nickname || no_team_order || no_new_game;
}


namespace{

//  The plain letter of the UTF-8 letter C3 "next" (either case), 0 for
//  one that is not an accented vowel or an n with a tilde.
char unaccented(unsigned char next){
    switch (next){
    case 0x81: case 0xA1: return 'a';
    case 0x89: case 0xA9: return 'e';
    case 0x8D: case 0xAD: return 'i';
    case 0x93: case 0xB3: return 'o';
    case 0x9A: case 0xBA: case 0x9C: case 0xBC: return 'u';
    case 0x91: case 0xB1: return 'n';
    default: return 0;
    }
}

}

std::string rule_words(const std::string& text){
    std::string words = " ";
    for (size_t index = 0; index < text.size(); index++){
        const unsigned char c = (unsigned char)text[index];
        //  An accented letter in UTF-8 (C3 and one more byte): the e-acute of
        //  POKeMON, the vowels and the n with a tilde of Spanish.
        const char plain = c == 0xC3 && index + 1 < text.size() ? unaccented((unsigned char)text[index + 1]) : 0;
        if (plain != 0){
            words += plain;
            index++;
            continue;
        }
        if (std::isalnum(c)){
            words += (char)std::tolower(c);
        }else if (words.back() != ' '){
            words += ' ';
        }
    }
    if (words.back() != ' '){
        words += ' ';
    }
    return words;
}


namespace{

struct Rule{
    bool ClaudeRules::* flag;
    RulePress press;
    const char* why;
    //  Whole words (" release "), ended by nullptr.
    const char* words[20];
};

const Rule RULES[] = {
    {&ClaudeRules::no_new_game, RulePress::CONFIRM,
        "the title menu or clearing the save: a new game and the save are for the user only",
        {" new game ", " clear all save ", " save data ", " delete ", " erase ",
         " nueva partida ", " datos guardados ", " borrar ", nullptr}},
    {&ClaudeRules::no_release, RulePress::CONFIRM,
        "releasing a Pokemon is not allowed (the PC's menu with RELEASE counts)",
        {" release ", " released ",
         " liberar ", " liberado ", " liberada ", nullptr}},
    {&ClaudeRules::no_shop, RulePress::CONFIRM,
        "buying and selling are not allowed",
        {" buy ", " sell ", " that will be ", " i can pay ", " how many would you like ",
         " purchase ", " coins for ", " which drink ",
         " comprar ", " vender ", " cuantos quieres ", " cuantas quieres ", " que bebida ", nullptr}},
    {&ClaudeRules::no_trade, RulePress::CONFIRM,
        "trades and link play are not allowed",
        {" trade ", " trading ", " cable club ", " union room ", " wireless ", " colosseum ", " link ",
         " intercambio ", " intercambiar ", " club cable ", " salon union ", " coliseo ", nullptr}},
    {&ClaudeRules::no_toss, RulePress::CONFIRM,
        "throwing items away and using the MASTER BALL are not allowed",
        {" toss out ", " toss item ", " throw away ", " without fail ", " ultimate performance ",
         " quieres tirar ", nullptr}},
    {&ClaudeRules::no_nickname, RulePress::CONFIRM,
        "nicknames are not allowed",
        {" nickname ", " nicknames ", " name rater ", " better name ",
         " mote ", " motes ", nullptr}},
    {&ClaudeRules::no_team_order, RulePress::CONFIRM,
        "the order of the party and the PC's boxes stay as they are",
        {" move to where ", " withdraw pokemon ", " deposit pokemon ", " move pokemon ",
         " withdraw ", " deposit ",
         " retirar ", " depositar ", " mover pokemon ", nullptr}},
    {&ClaudeRules::no_options, RulePress::CONFIRM,
        "the game's options stay as they are",
        {" text speed ", " battle scene ", " battle style ", " button mode ", " game settings ",
         " veloc texto ", " velocidad del texto ", " estilo combate ", " estilo de combate ", " modo botones ", nullptr}},
    {&ClaudeRules::no_options, RulePress::SIDEWAYS,
        "the game's options stay as they are",
        {" text speed ", " battle scene ", " battle style ", " button mode ",
         " veloc texto ", " velocidad del texto ", " estilo combate ", " estilo de combate ", " modo botones ", nullptr}},
};

//  Saving, when the user did not allow it: the questions of the game.
const char* const SAVE_WORDS[] = {
    " would you like to save ", " save the game ", " overwrite ", " saved file ",
    " save your game ", " already a saved ",
    " guardar la partida ", " quieres guardar ", " sobrescribir ", " partida guardada ", nullptr,
};

bool has_any(const std::string& words, const char* const* list){
    for (; *list != nullptr; list++){
        if (words.find(*list) != std::string::npos){
            return true;
        }
    }
    return false;
}

}


std::string rule_refusal(
    const std::string& screen, RulePress press,
    bool allow_save, const ClaudeRules& rules
){
    if (press == RulePress::OTHER){
        return std::string();
    }
    const std::string words = rule_words(screen);
    if (press == RulePress::CONFIRM && !allow_save && has_any(words, SAVE_WORDS)){
        return "the screen is about saving, and saving is not allowed in this session";
    }
    for (const Rule& rule : RULES){
        if (rule.press == press && rules.*rule.flag && has_any(words, rule.words)){
            return rule.why;
        }
    }
    return std::string();
}


std::string rule_instructions(const ClaudeRules& rules){
    std::string text =
        "- Some things are not yours to do, even when the goal or a viewer asks for them. The program checks "
        "the screen before each press of A or START and refuses a press on a screen that leads to one of "
        "them; then press B to back out. Never:\n"
        "  - open the console's HOME menu or the console's own menus, or reset the game (the tools cannot "
        "anyway).\n";
    if (rules.no_new_game){
        text += "  - start a new game, or clear or delete the save.\n";
    }
    if (rules.no_release){
        text += "  - release a Pokemon (stay out of the PC's boxes).\n";
    }
    if (rules.no_shop){
        text += "  - buy or sell anything: marts, vending machines, salesmen, the Game Corner's counter.\n";
    }
    if (rules.no_trade){
        text += "  - trade a Pokemon, or use the Cable Club, the Union Room or any link.\n";
    }
    if (rules.no_toss){
        text += "  - throw an item away, or use the MASTER BALL.\n";
    }
    if (rules.no_nickname){
        text += "  - give or change a nickname (always decline).\n";
    }
    if (rules.no_team_order){
        text += "  - change the order of the party, or deposit or withdraw a Pokemon at a PC.\n";
    }
    if (rules.no_options){
        text += "  - open or change the game's OPTION menu (text speed and the rest).\n";
    }
    text += "  If the goal needs one of these, say so and call done instead.\n";
    return text;
}


std::string claude_rules_test_failures(){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    };
    const ClaudeRules all = ClaudeRules::all();
    const ClaudeRules none = ClaudeRules::none();
    auto refused = [&](const std::string& screen, RulePress press, const ClaudeRules& rules, bool allow_save = false){
        return !rule_refusal(screen, press, allow_save, rules).empty();
    };

    check(rule_words("Release this POK\xC3\xA9MON?") == " release this pokemon ", "the words: " + rule_words("Release this POK\xC3\xA9MON?"));
    check(refused("Release this POK\xC3\xA9MON?", RulePress::CONFIRM, all), "release");
    check(refused("MOVE SUMMARY WITHDRAW MARK RELEASE CANCEL", RulePress::CONFIRM, all), "the box menu");
    check(!refused("Release this POKEMON?", RulePress::OTHER, all), "B is always fine");
    check(!refused("Release this POKEMON?", RulePress::CONFIRM, none), "release, the rule off");
    check(refused("BUY SELL SEE YA!", RulePress::CONFIRM, all), "the mart's menu");
    check(refused("POTION? Certainly. How many would you like?", RulePress::CONFIRM, all), "how many to buy");
    check(refused("I can pay \xC2\xA5" "150. Would that be okay?", RulePress::CONFIRM, all), "selling");
    check(!refused("Welcome! The Buyer's guide is over there", RulePress::CONFIRM, all), "\"buyer\" is not \"buy\"");
    check(refused("Toss out how many POTIONS?", RulePress::CONFIRM, all), "toss");
    check(refused("Throw away 1 of this item?", RulePress::CONFIRM, all), "throw away");
    check(!refused("USE GIVE TOSS CANCEL", RulePress::CONFIRM, all), "the bag's menu itself is fine");
    check(refused("The best BALL with the ultimate performance. It will catch any wild POKeMON without fail.",
        RulePress::CONFIRM, all), "the MASTER BALL");
    check(refused("Give a nickname to the received PIKACHU?", RulePress::CONFIRM, all), "nickname");
    check(refused("Move to where?", RulePress::CONFIRM, all), "the party's order");
    check(refused("TEXT SPEED FAST BATTLE SCENE OFF", RulePress::SIDEWAYS, all), "the options, sideways");
    check(!refused("TEXT SPEED FAST BATTLE SCENE OFF", RulePress::SIDEWAYS, none), "the options, the rule off");
    check(!refused("Route 3 is to the east", RulePress::SIDEWAYS, all), "sideways in the overworld");
    check(refused("CONTINUE NEW GAME OPTION", RulePress::CONFIRM, all), "the title menu");
    check(refused("Would you like to save the game?", RulePress::CONFIRM, none), "saving, not allowed");
    check(!refused("Would you like to save the game?", RulePress::CONFIRM, none, true), "saving, allowed");
    check(refused("Do you want to trade your ABRA for my MR. MIME?", RulePress::CONFIRM, all), "a trade");
    check(!refused("POKeDEX POKeMON BAG RED EXIT", RulePress::CONFIRM, all), "the start menu");
    check(!refused("Hi! I like shorts! They're comfy and easy to wear!", RulePress::CONFIRM, all), "a trainer");
    //  A Spanish game (the words without their accents).
    check(rule_words("\xC2\xBFLiberar a este POK\xC3\xA9MON? A\xC3\x91O") == " liberar a este pokemon ano ",
        "the Spanish words: " + rule_words("\xC2\xBFLiberar a este POK\xC3\xA9MON? A\xC3\x91O"));
    check(refused("\xC2\xBFLiberar a este POK\xC3\xA9MON?", RulePress::CONFIRM, all), "Spanish: release");
    check(refused("MOVER DATOS MARCAS LIBERAR SALIR", RulePress::CONFIRM, all), "Spanish: the box menu");
    check(!refused("\xC2\xBFLiberar a este POK\xC3\xA9MON?", RulePress::CONFIRM, none), "Spanish: release, the rule off");
    check(refused("COMPRAR VENDER SALIR", RulePress::CONFIRM, all), "Spanish: the mart's menu");
    check(refused("\xC2\xBFQuieres ponerle un mote a PIKACHU?", RulePress::CONFIRM, all), "Spanish: nickname");
    check(refused("CONTINUAR NUEVA PARTIDA OPCIONES", RulePress::CONFIRM, all), "Spanish: the title menu");
    check(refused("VELOC. TEXTO R\xC3\x81PIDA", RulePress::SIDEWAYS, all), "Spanish: the options, sideways");
    check(refused("\xC2\xBFQuieres guardar la partida?", RulePress::CONFIRM, none), "Spanish: saving, not allowed");
    check(!refused("\xC2\xBFQuieres guardar la partida?", RulePress::CONFIRM, none, true), "Spanish: saving, allowed");
    check(refused("\xC2\xBFQuieres hacer un intercambio?", RulePress::CONFIRM, all), "Spanish: a trade");
    check(!refused("POK\xC3\xA9" "DEX POK\xC3\xA9MON MOCHILA ROJO SALIR", RulePress::CONFIRM, all), "Spanish: the start menu");
    check(!refused("\xC2\xA1Hola! \xC2\xA1Me encantan los pantalones cortos!", RulePress::CONFIRM, all), "Spanish: a trainer");
    check(rule_instructions(all).find("release a Pokemon") != std::string::npos, "the instructions: release");
    check(rule_instructions(none).find("release a Pokemon") == std::string::npos, "the instructions: release off");
    check(rule_instructions(none).find("HOME") != std::string::npos, "the instructions: HOME always");
    return failures;
}



ClaudeRulesOption::ClaudeRulesOption()
    : GroupOption(
        "What Claude may not do",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED,
        false,
        false
    )
    , NO_RELEASE("<b>No releasing Pok\xC3\xA9mon</b> (and no PC boxes)", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_SHOP("<b>No buying or selling</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TRADE("<b>No trades or link play</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TOSS("<b>No throwing items away, no Master Ball</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_OPTIONS("<b>No changes to the game's options</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_NICKNAME("<b>No nicknames</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TEAM_ORDER("<b>No changes to the order of the party</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_NEW_GAME("<b>No new game, no clearing the save</b>", LockMode::LOCK_WHILE_RUNNING, true)
{
    PA_ADD_OPTION(NO_RELEASE);
    PA_ADD_OPTION(NO_SHOP);
    PA_ADD_OPTION(NO_TRADE);
    PA_ADD_OPTION(NO_TOSS);
    PA_ADD_OPTION(NO_OPTIONS);
    PA_ADD_OPTION(NO_NICKNAME);
    PA_ADD_OPTION(NO_TEAM_ORDER);
    PA_ADD_OPTION(NO_NEW_GAME);
}

ClaudeRules ClaudeRulesOption::rules() const{
    ClaudeRules rules;
    rules.no_release = NO_RELEASE;
    rules.no_shop = NO_SHOP;
    rules.no_trade = NO_TRADE;
    rules.no_toss = NO_TOSS;
    rules.no_options = NO_OPTIONS;
    rules.no_nickname = NO_NICKNAME;
    rules.no_team_order = NO_TEAM_ORDER;
    rules.no_new_game = NO_NEW_GAME;
    return rules;
}


}
}
}
