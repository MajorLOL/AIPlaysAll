/*  AIPlaysAll: what Claude may not do on the phone
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The words are matched as whole words, without case and without accents
 *  (phone_words()): " buy " is not in " buyer ". The button under the finger
 *  is about 44 % of the screen wide and 7 % high: a button of a phone game,
 *  and not much of what is next to it.
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include "AIPlaysAll_PhoneRules.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Android{


PhoneRules PhoneRules::all(bool pokemon_go){
    PhoneRules rules;
    rules.no_transfer = pokemon_go;
    rules.no_upgrade = pokemon_go;
    rules.no_trade = pokemon_go;
    rules.no_discard = pokemon_go;
    rules.no_players = pokemon_go;
    return rules;
}

PhoneRules PhoneRules::none(){
    PhoneRules rules;
    rules.no_purchase = false;
    rules.no_account = false;
    return rules;
}

bool PhoneRules::any() const{
    return no_purchase || no_account || no_transfer || no_upgrade ||
        no_trade || no_discard || no_players;
}


namespace{

//  The words of "text": small letters, the accented letters of the European
//  languages without their accent (the e of POKeMON), every sign that is not
//  a letter or a digit a space, and a space at both ends.
std::string phone_words(const std::string& text){
    std::string words = " ";
    for (size_t index = 0; index < text.size(); index++){
        const unsigned char c = (unsigned char)text[index];
        if (c == 0xC3 && index + 1 < text.size()){
            const unsigned char next = (unsigned char)text[index + 1] & 0xDF;    //  the capital and the small letter alike
            char plain = 0;
            if (next >= 0x80 && next <= 0x85){
                plain = 'a';
            }else if (next == 0x87){
                plain = 'c';
            }else if (next >= 0x88 && next <= 0x8B){
                plain = 'e';
            }else if (next >= 0x8C && next <= 0x8F){
                plain = 'i';
            }else if (next == 0x91){
                plain = 'n';
            }else if (next >= 0x92 && next <= 0x96){
                plain = 'o';
            }else if (next >= 0x99 && next <= 0x9C){
                plain = 'u';
            }
            if (plain != 0){
                words += plain;
                index++;
                continue;
            }
        }
        if (c < 0x80 && std::isalnum(c)){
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

bool has_any(const std::string& words, const char* const* list){
    for (; *list != nullptr; list++){
        if (words.find(*list) != std::string::npos){
            return true;
        }
    }
    return false;
}

//  A button that agrees to the question on the screen.
const char* const AGREE[] = {
    " yes ", " ok ", " okay ", " confirm ", " continue ", " accept ", " agree ",
    " pay ", " buy ", " purchase ", " subscribe ", nullptr,
};

struct Rule{
    bool PhoneRules::* flag;
    const char* why;
    //  The button itself does it.
    const char* button[12];
    //  The screen asks about it: a button that agrees does it.
    const char* screen[12];
    //  Only for these buttons on such a screen (nullptr first: AGREE).
    const char* also[8];
};

const Rule RULES[] = {
    {&PhoneRules::no_purchase,
        "buying, paying and subscribing are not allowed",
        {" buy ", " buy now ", " purchase ", " pay ", " subscribe ", " checkout ", " check out ",
         " shop ", " store ", " pokecoins ", " get coins ", nullptr},
        {" purchase ", " google play ", " subscription ", " payment ", " pokecoins ",
         " in app ", " billing ", nullptr},
        {nullptr}},
    {&PhoneRules::no_account,
        "signing out, deleting and removing are not allowed",
        {" sign out ", " log out ", " logout ", " signout ", " delete ", " delete account ",
         " remove friend ", " unfriend ", " uninstall ", nullptr},
        {" sign out ", " log out ", " delete ", " remove friend ", " remove this friend ",
         " uninstall ", nullptr},
        {nullptr}},
    {&PhoneRules::no_transfer,
        "transferring a Pokemon is not allowed",
        {" transfer ", " send to professor ", " transfer all ", nullptr},
        {" transfer ", " to the professor ", nullptr},
        {nullptr}},
    {&PhoneRules::no_upgrade,
        "powering up, evolving and changing a Pokemon are not allowed",
        {" power up ", " evolve ", " mega evolve ", " purify ", " new attack ", nullptr},
        {" power up ", " evolve ", " purify ", " new attack ", nullptr},
        {nullptr}},
    {&PhoneRules::no_trade,
        "trades are not allowed",
        {" trade ", " trading ", nullptr},
        {" trade ", " trading ", nullptr},
        {nullptr}},
    {&PhoneRules::no_discard,
        "throwing items away is not allowed",
        {" discard ", " throw away ", " trash ", nullptr},
        {" discard ", " throw away ", nullptr},
        {nullptr}},
    {&PhoneRules::no_players,
        "battles against other players (GO Battle League, a trainer battle with a friend) are not allowed",
        {" battle league ", " go battle ", " trainer battle ", " battle a friend ", nullptr},
        {" battle league ", " go battle ", " trainer battle ", " battle a friend ", nullptr},
        {" battle ", " play ", " start ", " lets battle ", " let s battle ", " yes ", " ok ",
         nullptr}},
};

}


std::string phone_rule_refusal(const std::string& button, const std::string& screen, const PhoneRules& rules){
    const std::string touched = phone_words(button);
    const std::string seen = phone_words(screen);
    for (const Rule& rule : RULES){
        if (!(rules.*rule.flag)){
            continue;
        }
        if (has_any(touched, rule.button)){
            return rule.why;
        }
        const char* const* agree = rule.also[0] != nullptr ? rule.also : AGREE;
        if (has_any(seen, rule.screen) && has_any(touched, agree)){
            return rule.why;
        }
    }
    return std::string();
}

std::vector<std::string> phone_rule_buttons(const PhoneRules& rules){
    std::vector<std::string> out;
    for (const Rule& rule : RULES){
        if (!(rules.*rule.flag)){
            continue;
        }
        for (const char* const* words = rule.button; *words != nullptr; words++){
            const std::string text = *words;
            out.push_back(text.substr(1, text.size() - 2));     //  (without the space at both ends)
        }
    }
    return out;
}

void phone_rule_button_box(double fx, double fy, double& x, double& y, double& width, double& height){
    width = 0.44;
    height = 0.07;
    x = std::clamp(fx - width / 2, 0.0, 1.0 - width);
    y = std::clamp(fy - height / 2, 0.0, 1.0 - height);
}

std::string phone_rule_instructions(const PhoneRules& rules){
    if (!rules.any()){
        return std::string();
    }
    std::string text =
        "\n\nSome things are not yours to do, even when the goal asks for them. Before each touch the program "
        "reads the button under it and the screen, and refuses a touch that leads to one of them; then touch "
        "something else, or press BACK. Never:\n";
    if (rules.no_purchase){
        text += "- buy, pay or subscribe: stay out of shops, offers and Google Play.\n";
    }
    if (rules.no_account){
        text += "- sign out, delete anything, remove a friend or uninstall.\n";
    }
    if (rules.no_transfer){
        text += "- transfer a Pokemon.\n";
    }
    if (rules.no_upgrade){
        text += "- power up, evolve or purify a Pokemon, or teach it a new attack.\n";
    }
    if (rules.no_trade){
        text += "- trade a Pokemon.\n";
    }
    if (rules.no_discard){
        text += "- throw items away.\n";
    }
    if (rules.no_players){
        text += "- battle other players: no GO Battle League, no trainer battles with friends.\n";
    }
    text += "If the goal needs one of these, say so and call done instead.";
    return text;
}


std::string phone_rules_test_failures(){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    };
    const PhoneRules go = PhoneRules::all(true);
    const PhoneRules other = PhoneRules::all(false);
    const PhoneRules none = PhoneRules::none();
    auto refused = [&](const std::string& button, const std::string& screen, const PhoneRules& rules){
        return !phone_rule_refusal(button, screen, rules).empty();
    };

    check(phone_words("POK\xC3\xA9" "COINS, Buy!") == " pokecoins buy ", "the words: " + phone_words("POK\xC3\xA9" "COINS, Buy!"));
    check(phone_words("POK\xC3\x89MON") == " pokemon ", "the capital E with an accent: " + phone_words("POK\xC3\x89MON"));
    check(refused("TRANSFER", "PIKACHU CP 512 APPRAISE FAVORITE TRANSFER", go), "the button TRANSFER");
    check(refused("YES", "Do you want to transfer PIKACHU to the Professor? YES CANCEL", go), "YES to a transfer");
    check(!refused("CANCEL", "Do you want to transfer PIKACHU to the Professor? YES CANCEL", go), "CANCEL is fine");
    check(!refused("YES", "Do you want to transfer PIKACHU? YES CANCEL", other), "a transfer is Pokemon GO's rule");
    check(refused("POWER UP", "PIKACHU POWER UP EVOLVE", go), "power up");
    check(refused("EVOLVE", "PIKACHU POWER UP EVOLVE", go), "evolve");
    check(refused("YES", "Evolve PIKACHU? YES NO", go), "YES to an evolution");
    check(!refused("CLOSE", "PIKACHU POWER UP EVOLVE", go), "the X of the Pokemon's page");
    check(refused("SHOP", "ITEMS POKEDEX SHOP POKEMON", go), "the shop");
    check(refused("BUY", "Daily box 0 POKECOINS", other), "buy, any game");
    check(refused("OK", "Confirm your purchase on Google Play", other), "OK to Google Play");
    check(!refused("OK", "Level complete! Tap OK to go on", other), "an OK of the game");
    check(!refused("BUYER'S GUIDE", "Welcome", other), "a buyer is not a buy");
    check(refused("SIGN OUT", "SETTINGS SIGN OUT", other), "sign out");
    check(refused("OK", "Are you sure you want to sign out?", other), "OK to signing out");
    check(refused("TRADE", "FRIEND SEND GIFT TRADE", go), "trade");
    check(!refused("SEND GIFT", "FRIEND SEND GIFT TRADE", go), "a gift is fine");
    check(refused("DISCARD", "POTION x 20 DISCARD", go), "discard");
    check(refused("BATTLE", "GO BATTLE LEAGUE GREAT LEAGUE", go), "a battle in the league");
    check(refused("GO BATTLE LEAGUE", "BATTLE", go), "the league's button");
    check(!refused("BATTLE", "GYM VALOR BATTLE", go), "a gym is fine");
    check(!refused("BATTLE", "GO BATTLE LEAGUE GREAT LEAGUE", none), "the rules off");
    check(!refused("TRANSFER", "", none), "the rules off: transfer");
    check(!refused("", "", go), "nothing read");
    double x = 0;
    double y = 0;
    double w = 0;
    double h = 0;
    phone_rule_button_box(0.5, 0.5, x, y, w, h);
    check(std::abs(x + w / 2 - 0.5) < 1e-9 && std::abs(y + h / 2 - 0.5) < 1e-9, "the button box, in the middle");
    phone_rule_button_box(0.0, 1.0, x, y, w, h);
    check(x == 0 && std::abs(y + h - 1.0) < 1e-9, "the button box, kept inside");
    check(phone_rule_instructions(go).find("transfer a Pokemon") != std::string::npos, "the instructions: transfer");
    check(phone_rule_instructions(other).find("transfer a Pokemon") == std::string::npos, "the instructions: no transfer for other games");
    check(phone_rule_instructions(none).empty(), "the instructions: none");
    check(other.any() && !none.any(), "any()");
    return failures;
}


PhoneRulesOption::PhoneRulesOption(bool pokemon_go)
    : GroupOption(
        "What the AI may not do",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED,
        false,
        false
    )
    , m_pokemon_go(pokemon_go)
    , NO_PURCHASE("<b>No buying, paying or subscribing</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_ACCOUNT("<b>No signing out, deleting or removing friends</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TRANSFER("<b>No transferring Pok\xC3\xA9mon</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_UPGRADE("<b>No powering up, evolving or purifying</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_TRADE("<b>No trades</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_DISCARD("<b>No throwing items away</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , NO_PLAYERS("<b>No battles against other players</b> (GO Battle League, friends)", LockMode::LOCK_WHILE_RUNNING, true)
{
    PA_ADD_OPTION(NO_PURCHASE);
    PA_ADD_OPTION(NO_ACCOUNT);
    if (pokemon_go){
        PA_ADD_OPTION(NO_TRANSFER);
        PA_ADD_OPTION(NO_UPGRADE);
        PA_ADD_OPTION(NO_TRADE);
        PA_ADD_OPTION(NO_DISCARD);
        PA_ADD_OPTION(NO_PLAYERS);
    }
}

PhoneRules PhoneRulesOption::rules() const{
    PhoneRules rules = PhoneRules::none();
    rules.no_purchase = NO_PURCHASE;
    rules.no_account = NO_ACCOUNT;
    if (m_pokemon_go){
        rules.no_transfer = NO_TRANSFER;
        rules.no_upgrade = NO_UPGRADE;
        rules.no_trade = NO_TRADE;
        rules.no_discard = NO_DISCARD;
        rules.no_players = NO_PLAYERS;
    }
    return rules;
}


}
}
}
