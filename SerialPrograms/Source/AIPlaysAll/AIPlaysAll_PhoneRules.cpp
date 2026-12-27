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
#include <optional>
#include <QRegularExpression>
#include "AIPlaysAll_PhoneGame.h"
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


//  ---- The limits of one game

namespace{

using PhoneGame::Match;
using PhoneGame::Screen;
using PhoneGame::TextLine;

//  A window that names a currency of money and says one of these spends it.
const char* const SPENDING[] = {
    "Spend", "Purchase", "Buy", "Exchange", "Redeem", "Restore", "Recover", "Refill", "Pay", "Top up", nullptr,
};
//  A question about buying something, whatever it costs.
const char* const PURCHASE[] = {
    "Confirm purchase", "Confirm your purchase", "want to purchase", "want to buy", nullptr,
};
//  What is always allowed on a closed screen: the way out of it, when it is all that the button says.
const char* const WAY_OUT[] = {
    "Cancel", "Back", "No", "Close", "Not now", nullptr,
};

bool any_line(const Screen& screen, const char* const* words){
    for (; *words != nullptr; words++){
        if (screen.has(*words, PhoneGame::Area(), Match::PART)){
            return true;
        }
    }
    return false;
}
//  The words of a game's limits: whole words, and in long ones a letter may be read wrong. (Short ones are too
//  close to others: a Store is not a Stone, a Score or a Restore.)
bool any_line(const Screen& screen, const std::vector<const char*>& words){
    std::vector<std::string> lines;
    for (const TextLine& line : screen.lines()){
        lines.push_back(phone_words(line.text.toStdString()));
    }
    return std::any_of(words.begin(), words.end(), [&](const char* one){
        const std::string whole = phone_words(one);
        if (std::any_of(lines.begin(), lines.end(), [&](const std::string& line){ return line.find(whole) != std::string::npos; })){
            return true;
        }
        return PhoneGame::plain(one).size() >= 8 && screen.has(one, PhoneGame::Area(), Match::PART);
    });
}

//  The lines under a finger: a button is larger than the words on it.
std::vector<TextLine> lines_at(const Screen& screen, const QPoint& point){
    std::vector<TextLine> ret;
    for (const TextLine& line : screen.lines()){
        const int more = std::max(line.box.height(), 1);
        if (line.box.adjusted(-2 * more, -more, 2 * more, more).contains(point)){
            ret.push_back(line);
        }
    }
    return ret;
}

//  A price in money: "$4.99", "US$ 0.99", "4,99 EUR".
bool names_a_price(const Screen& screen){
    static const QRegularExpression price(
        "(?:[$\\x{20AC}\\x{00A3}\\x{00A5}\\x{FFE5}]|\\bUSD|\\bEUR|\\bGBP)\\s*[0-9]{1,5}[.,][0-9]{2}\\b"
        "|\\b[0-9]{1,5}[.,][0-9]{2}\\s*(?:\\x{20AC}|\\x{00A3}|USD\\b|EUR\\b|GBP\\b)"
    );
    return std::any_of(screen.lines().begin(), screen.lines().end(), [](const TextLine& line){
        return line.text.contains(price);
    });
}

}

std::string phone_text_at(const Screen& screen, const QPoint& point){
    QStringList ret;
    for (const TextLine& line : lines_at(screen, point)){
        ret << line.text;
    }
    return ret.join(" | ").toStdString();
}

std::string phone_touch_refusal(
    const Screen& screen, const QPoint& point, const PhoneLimits& limits, const PhoneRules& rules
){
    const std::vector<TextLine> touched = lines_at(screen, point);
    const Screen under(screen.picture(), touched);

    //  The way out: the button says so and nothing else.
    const bool way_out = !touched.empty() && std::all_of(touched.begin(), touched.end(), [&](const TextLine& line){
        const Screen one(screen.picture(), {line});
        return std::any_of(std::begin(WAY_OUT), std::end(WAY_OUT) - 1, [&](const char* words){ return one.has(words); });
    });
    if (way_out){
        return std::string();
    }

    if (any_line(screen, limits.closed_questions)){
        return limits.questions_why + " (only Cancel or BACK here)";
    }
    //  (The name can run on over two lines of a window.)
    const bool currency = std::any_of(limits.currencies.begin(), limits.currencies.end(), [&](const char* name){
        return screen.says(name);
    });
    const std::string closed = limits.never_spent + " are never spent (only Cancel or BACK here)";
    if (any_line(screen, limits.closed_pages) || names_a_price(screen) || (currency && any_line(screen, SPENDING))){
        return closed;
    }
    const std::string button = " " + phone_text_at(screen, point) + " ";
    if (currency && has_any(phone_words(button), AGREE)){
        return closed;
    }
    if (any_line(under, limits.closed_buttons) || any_line(under, limits.currencies)){
        return limits.never_spent + " are never spent, and this button leads there";
    }

    //  The rules for every game, except that the AI may buy in a shop of a mode for what that mode gave it.
    PhoneRules general = rules;
    if (any_line(screen, limits.own_shops)){
        general.no_purchase = false;
    }else if (any_line(screen, PURCHASE)){
        return "buying is not allowed (only Cancel or BACK here)";
    }
    std::string whole;
    for (const TextLine& line : screen.lines()){
        whole += line.text.toStdString() + "\n";
    }
    return phone_rule_refusal(button, whole, general);
}

std::string phone_limits_instructions(const PhoneLimits& limits){
    std::string text =
        "\n\nNever spend " + limits.never_spent + ", also when the goal asks for it or when it would help: no "
        "purchase, no exchange, no refill with them, no pulls. The program reads the screen before each touch and each "
        "swipe, and on a window that would spend one it lets nothing through but Cancel and BACK. A confirm button can be "
        "a picture without words (a tick, a right half in color): read what the window asks before you touch it.";
    if (!limits.own_shops.empty()){
        text +=
            " What a mode of the game gives you for that mode alone (its own coins) you may spend in that mode's own shop.";
    }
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

    //  The limits of a game: a window with the words and where they are.
    PhoneLimits limits;
    limits.never_spent = "Gems and money";
    limits.currencies = {"Prime Gem"};
    limits.closed_pages = {"Google Play", "Pull x10"};
    limits.closed_buttons = {"Gem Store", "Mall"};
    limits.own_shops = {"Traveling Trader"};
    limits.closed_questions = {"Wipe save data"};
    limits.questions_why = "a save is never wiped";
    struct Text{
        const char* words;
        double x;
        double y;
    };
    auto window = [](const std::vector<Text>& texts){
        std::vector<TextLine> lines;
        for (const Text& text : texts){
            const QString words = QString::fromUtf8(text.words);
            const int width = (int)words.size() * 14;
            lines.push_back(TextLine{words, 1, QRect((int)(text.x * 1600) - width / 2, (int)(text.y * 720) - 17, width, 34)});
        }
        return Screen(QImage(1600, 720, QImage::Format_RGB32), std::move(lines));
    };
    auto closed = [&](const Screen& screen, double x_part, double y_part, const PhoneRules& rules){
        return !phone_touch_refusal(screen, screen.at(x_part, y_part), limits, rules).empty();
    };
    const Screen refill = window({{"Spend 1 Prime Gem to recover 120 Stamina?", 0.5, 0.4}, {"Cancel", 0.3, 0.7}});
    check(closed(refill, 0.7, 0.7, other), "the limits: a confirm button without words");
    check(closed(refill, 0.7, 0.7, none), "the limits: also with every rule off");
    check(closed(refill, 0.02, 0.02, other), "the limits: beside the window");
    check(!closed(refill, 0.3, 0.7, other), "the limits: Cancel is fine");
    check(closed(window({{"Spend 1 Prlme", 0.5, 0.4}, {"Gem to go on?", 0.5, 0.46}}), 0.7, 0.7, other), "the limits: over two lines, and one letter wrong");
    check(!closed(window({{"Spend 3 Coins to go on?", 0.5, 0.4}}), 0.7, 0.7, other), "the limits: another currency");
    check(closed(window({{"1 Prime Gem", 0.5, 0.4}, {"Confirm", 0.7, 0.7}}), 0.7, 0.7, other), "the limits: Confirm where one is named");
    check(!closed(window({{"1 Prime Gem", 0.5, 0.4}, {"Start", 0.7, 0.7}}), 0.7, 0.7, other), "the limits: a reward on the page of a stage");
    check(closed(window({{"Pull x10", 0.8, 0.9}}), 0.1, 0.1, none), "the limits: the page to pull");
    check(closed(window({{"Gem Store", 0.8, 0.9}, {"Play", 0.2, 0.9}}), 0.8, 0.9, none), "the limits: the button of the store");
    check(!closed(window({{"Gem Store", 0.8, 0.9}, {"Play", 0.2, 0.9}}), 0.2, 0.9, none), "the limits: another button beside it");
    check(closed(window({{"Mall", 0.8, 0.9}}), 0.8, 0.9, none), "the limits: a short word");
    check(!closed(window({{"Malt", 0.8, 0.9}, {"Small", 0.2, 0.9}}), 0.8, 0.9, none), "the limits: a short word that is nearly the same");
    check(!closed(window({{"Malt", 0.8, 0.9}, {"Small", 0.2, 0.9}}), 0.2, 0.9, none), "the limits: a short word inside another");
    check(closed(window({{"Monthly Card", 0.5, 0.4}, {"US$4.99", 0.5, 0.6}}), 0.5, 0.6, none), "the limits: a price in money");
    check(closed(window({{"Bundle", 0.5, 0.4}, {"4,99 \xE2\x82\xAC", 0.5, 0.6}}), 0.5, 0.6, none), "the limits: a price in euros");
    check(!closed(window({{"Power 4.99", 0.5, 0.4}, {"12/45", 0.5, 0.6}}), 0.5, 0.6, none), "the limits: a number is no price");
    const Screen trader = window({{"Traveling Trader", 0.2, 0.1}, {"Purchase", 0.8, 0.8}});
    check(!closed(trader, 0.8, 0.8, other), "the limits: the shop of a mode");
    check(closed(window({{"Purchase", 0.8, 0.8}}), 0.8, 0.8, other), "the limits: any other shop");
    check(closed(window({{"Confirm purchase?", 0.5, 0.4}}), 0.7, 0.7, other), "the limits: a purchase with a button without words");
    check(closed(window({{"Traveling Trader", 0.2, 0.1}, {"Purchase", 0.8, 0.8}, {"Prime Gem", 0.5, 0.5}}), 0.8, 0.8, other), "the limits: gems in the shop of a mode");
    check(closed(window({{"Wipe save data?", 0.5, 0.4}}), 0.7, 0.7, none), "the limits: a question of another kind");
    check(closed(window({{"SIGN OUT", 0.5, 0.4}}), 0.5, 0.4, other), "the limits: the general rules still count");
    check(!closed(window({}), 0.5, 0.5, other), "the limits: a battle without words");
    check(phone_limits_instructions(limits).find("Gems and money") != std::string::npos, "the limits: the instructions");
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
