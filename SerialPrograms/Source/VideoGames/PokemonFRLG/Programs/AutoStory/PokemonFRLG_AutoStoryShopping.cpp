/*  Pokemon FRLG AutoStory Shopping
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cctype>
#include <deque>
#include <format>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonFRLG_AutoStoryShopping.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  Letters and digits only, in lower case: "BuyMaxPotions" -> "buymaxpotions",
//  "THUNDER STONE" -> "thunderstone".
std::string squeeze(const std::string& text){
    std::string out;
    for (char ch : text){
        if (std::isalnum((unsigned char)ch)){
            out += (char)std::tolower((unsigned char)ch);
        }
    }
    return out;
}

//  pokefirered src/data/items.json. A longer name before a name it holds
//  ("maxpotion" before "potion").
const std::vector<std::pair<std::string_view, int>>& price_list(){
    static const std::vector<std::pair<std::string_view, int>> list{
        {"maxrevive", 0},           //  not sold in a Mart
        {"fullrestore", 3000},
        {"maxpotion", 2500},
        {"hyperpotion", 1200},
        {"superpotion", 700},
        {"potion", 300},
        {"revive", 1500},
        {"fullheal", 600},
        {"antidote", 100},
        {"parlyzheal", 200},
        {"paralyzeheal", 200},
        {"awakening", 250},
        {"burnheal", 250},
        {"iceheal", 250},
        {"ultraball", 1200},
        {"greatball", 600},
        {"pokeball", 200},
        {"escaperope", 550},
        {"maxrepel", 700},
        {"superrepel", 500},
        {"repel", 350},
        {"firestone", 2100},
        {"thunderstone", 2100},
        {"waterstone", 2100},
        {"leafstone", 2100},
        {"hpup", 9800},
        {"protein", 9800},
        {"iron", 9800},
        {"calcium", 9800},
        {"carbos", 9800},
        {"zinc", 9800},
        {"xaccuracy", 950},
        {"xattack", 500},
        {"xdefend", 550},
        {"xspecial", 350},
        {"xspeed", 350},
        {"direhit", 650},
        {"guardspec", 700},
    };
    return list;
}

} // namespace


int mart_price(const std::string& what){
    const std::string name = squeeze(what);
    for (const auto& [key, price] : price_list()){
        if (name.find(key) != std::string::npos){
            return price;
        }
    }
    return 0;
}

int mart_most(size_t money, int price){
    if (price <= 0){
        return 0;
    }
    return (int)std::min<size_t>(money / (size_t)price, MART_MOST_PER_PURCHASE);
}

int mart_count(size_t money, int price, int wanted, int in_bag){
    int count = mart_most(money, price);
    if (wanted > 0){
        count = std::min(count, wanted);
    }
    if (in_bag >= 0){
        count = std::min(count, std::max(0, BAG_MOST_OF_ONE - in_bag));
    }
    return std::max(0, count);
}

size_t mart_money_above(size_t money, int keep, int at_least){
    const size_t above = keep <= 0 ? money : money <= (size_t)keep ? 0 : money - (size_t)keep;
    return at_least <= 0 ? above : std::max(above, std::min(money, (size_t)at_least));
}

std::string mart_quantity_presses(int target, int most, bool all_the_money){
    if (target <= 1 || most <= 1 || target > most){
        return "";
    }
    if (all_the_money && target == most){
        return "D";
    }
    //  The fewest presses from 1 to the target with exact steps only: none
    //  that goes round or stops at an end.
    std::vector<int> from(most + 1, 0);
    std::vector<char> how(most + 1, 0);
    std::deque<int> next{1};
    from[1] = -1;
    while (!next.empty() && from[target] == 0){
        const int at = next.front();
        next.pop_front();
        for (const auto& [key, step] : {
            std::pair<char, int>{'R', 10}, {'L', -10}, {'U', 1}, {'D', -1},
        }){
            const int to = at + step;
            if (to < 1 || to > most || from[to] != 0){
                continue;
            }
            from[to] = at;
            how[to] = key;
            next.push_back(to);
        }
    }
    std::string presses;
    for (int at = target; at != 1; at = from[at]){
        presses += how[at];
    }
    std::reverse(presses.begin(), presses.end());
    return presses;
}

int mart_quantity_after(const std::string& presses, int most){
    int quantity = 1;
    for (char key : presses){
        switch (key){
        case 'U':
            quantity = quantity + 1 > most ? 1 : quantity + 1;
            break;
        case 'D':
            quantity = quantity - 1 <= 0 ? most : quantity - 1;
            break;
        case 'R':
            quantity = std::min(quantity + 10, most);
            break;
        case 'L':
            quantity = std::max(quantity - 10, 1);
            break;
        default:
            break;
        }
    }
    return quantity;
}

int mart_bought(size_t before, size_t after, int price, int asked){
    if (price <= 0 || after > before){
        return -1;
    }
    const size_t spent = before - after;
    if (spent % (size_t)price != 0){
        return -1;
    }
    const size_t bought = spent / (size_t)price;
    if (bought > (size_t)std::max(0, asked)){
        return -1;
    }
    return (int)bought;
}

int mart_missing(size_t money, int price, int asked, int bought){
    //  (mart_count() takes 0 wanted for as many as the money allows.)
    return bought < 0 || bought >= asked ? 0 : mart_count(money, price, asked - bought);
}



namespace{

class Test_ShoppingPrices : public UnitTest{
public:
    Test_ShoppingPrices()
        : UnitTest("PokemonFRLG::AutoStoryShopping - the price of what the story buys")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const auto& [what, price] : {
            std::pair<std::string_view, int>{"BuyMaxPotions", 2500},
            {"BuyMaxPotionsForTheLegend", 2500},
            {"BuyFullRestore", 3000},
            {"BuyRevives", 1500},
            {"BuyPokeBalls", 200},
            {"BuyGreatBalls", 600},
            {"BuyUltraBalls", 1200},
            {"BuyEscapeRopes", 550},
            {"BuyMaxRepels", 700},
            {"BuyXAttack", 500},
            {"BuyXDefend", 550},
            {"BuyXSpecial", 350},
            {"BuyXSpeed", 350},
            {"BuyIron", 9800},
            {"BuyProtein", 9800},
            {"BuyFireStone", 2100},
            {"THUNDER STONE", 2100},
            {"WATER STONE", 2100},
            {"POTION", 300},
            {"SUPER REPEL", 500},
            {"something else", 0},
        }){
            const int got = mart_price(std::string(what));
            if (got != price){
                return std::format("\"{}\": expected {}, got {}.", what, price, got);
            }
        }
        return true;
    }
};

class Test_ShoppingCount : public UnitTest{
public:
    Test_ShoppingCount()
        : UnitTest("PokemonFRLG::AutoStoryShopping - how many the money and the bag allow")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{ size_t money; int price; int wanted; int in_bag; int expected; };
        for (const Case& c : {
            Case{10586, 1500, 7, -1, 7},        //  7 REVIVEs: enough money
            Case{10586, 1500, 8, -1, 7},        //  money for 7 of 8
            Case{1499, 1500, 3, -1, 0},         //  not even one
            Case{1500, 1500, 3, -1, 1},
            Case{3080, 200, 0, -1, 15},         //  as many as the money allows
            Case{999999, 200, 0, -1, 99},       //  99 in one purchase at most
            Case{999999, 200, 150, -1, 99},
            Case{999999, 1500, 10, 995, 4},     //  the bag holds 999
            Case{999999, 1500, 10, 999, 0},
            Case{50000, 2500, 15, 2, 15},
            Case{0, 300, 5, -1, 0},
            Case{5000, 0, 5, -1, 0},            //  price not known
        }){
            const int got = mart_count(c.money, c.price, c.wanted, c.in_bag);
            if (got != c.expected){
                return std::format(
                    "money {}, price {}, wanted {}, in the bag {}: expected {}, got {}.",
                    c.money, c.price, c.wanted, c.in_bag, c.expected, got
                );
            }
        }
        //  Five ULTRA BALLs before the League, with 45000 kept for a second try.
        struct Kept{ size_t money; int keep; int expected; };
        for (const Kept& c : {
            Kept{51000, 45000, 5},
            Kept{49799, 45000, 3},      //  money for 3 above it
            Kept{46199, 45000, 0},
            Kept{45000, 45000, 0},
            Kept{3000, 45000, 0},       //  less than what is kept
            Kept{3000, 0, 2},           //  nothing kept
        }){
            const int got = mart_count(mart_money_above(c.money, c.keep), 1200, 5);
            if (got != c.expected){
                return std::format("money {}, {} kept: expected {}, got {}.", c.money, c.keep, c.expected, got);
            }
        }
        //  POKe BALLs with 16000 kept for the League, but thirty of them first.
        for (const Kept& c : {
            Kept{28074, 16000, 60},
            Kept{22000, 16000, 30},
            Kept{14074, 16000, 30},
            Kept{3000, 16000, 15},
            Kept{150, 16000, 0},
        }){
            const int got = mart_count(mart_money_above(c.money, c.keep, MART_BALLS_BEFORE_KEPT * 200), 200, 0);
            if (got != c.expected){
                return std::format("balls, money {}, {} kept: expected {}, got {}.", c.money, c.keep, c.expected, got);
            }
        }
        return true;
    }
};

class Test_ShoppingPresses : public UnitTest{
public:
    Test_ShoppingPresses()
        : UnitTest("PokemonFRLG::AutoStoryShopping - the quantity in one purchase")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Every target with every most: the presses reach it, and are no
        //  more than the old way (RIGHT for the tens, then UP).
        for (int most = 1; most <= MART_MOST_PER_PURCHASE; most++){
            for (int target = 1; target <= most; target++){
                const std::string presses = mart_quantity_presses(target, most, false);
                const int got = mart_quantity_after(presses, most);
                if (got != target){
                    return std::format("target {}, most {}: \"{}\" gives {}.", target, most, presses, got);
                }
                const size_t old_way = (size_t)((target - 1) / 10 + (target - 1) % 10);
                if (presses.size() > old_way){
                    return std::format("target {}, most {}: \"{}\" is longer than before.", target, most, presses);
                }
                //  Money read too high: the real most is lower. Never more
                //  than the target. Read too low: the target all the same.
                for (int real = 1; real <= MART_MOST_PER_PURCHASE; real++){
                    const int bought = mart_quantity_after(presses, real);
                    if (bought > target || (real > most && bought != target)){
                        return std::format(
                            "target {}, most read {}, real most {}: \"{}\" buys {}.",
                            target, most, real, presses, bought
                        );
                    }
                }
            }
        }
        //  Examples a person can follow.
        for (const auto& [target, most, all_the_money, expected] : {
            std::tuple<int, int, bool, std::string_view>{1, 99, false, ""},
            {7, 99, false, "RDDDD"},
            {9, 99, false, "RDD"},
            {15, 99, false, "RUUUU"},
            {5, 5, false, "UUUU"},
            {7, 7, true, "D"},
            {7, 9, true, "UUUUUU"},     //  no more room in the bag
            {25, 99, false, "RRUUUU"},
        }){
            const std::string presses = mart_quantity_presses(target, most, all_the_money);
            if (presses != expected){
                return std::format("target {}, most {}: expected \"{}\", got \"{}\".", target, most, expected, presses);
            }
        }
        return true;
    }
};

class Test_ShoppingBought : public UnitTest{
public:
    Test_ShoppingBought()
        : UnitTest("PokemonFRLG::AutoStoryShopping - what the money says was bought")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{ size_t before; size_t after; int price; int asked; int expected; };
        for (const Case& c : {
            Case{10586, 86, 1500, 7, 7},
            Case{10586, 10586, 1500, 7, 0},     //  nothing (the bag is full)
            Case{10586, 7586, 1500, 7, 2},
            Case{10586, 100, 1500, 7, -1},      //  not a number of REVIVEs
            Case{10586, 11000, 1500, 7, -1},    //  more money after
            Case{30000, 1500, 1500, 7, -1},     //  more than asked
        }){
            const int got = mart_bought(c.before, c.after, c.price, c.asked);
            if (got != c.expected){
                return std::format(
                    "before {}, after {}, price {}, asked {}: expected {}, got {}.",
                    c.before, c.after, c.price, c.asked, c.expected, got
                );
            }
        }
        return true;
    }
};

class Test_ShoppingMissing : public UnitTest{
public:
    Test_ShoppingMissing()
        : UnitTest("PokemonFRLG::AutoStoryShopping - the rest in a second purchase")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{ size_t money; int price; int asked; int bought; int expected; };
        for (const Case& c : {
            Case{4520, 700, 3, 1, 2},
            Case{5220, 700, 3, 0, 3},
            Case{1300, 700, 3, 1, 1},           //  money for one more
            Case{600, 700, 3, 1, 0},
            Case{3120, 700, 3, 3, 0},           //  all bought: not "as many as the money allows"
            Case{3120, 700, 3, -1, 0},          //  not known how many were
        }){
            const int got = mart_missing(c.money, c.price, c.asked, c.bought);
            if (got != c.expected){
                return std::format(
                    "money {}, price {}, asked {}, bought {}: expected {}, got {}.",
                    c.money, c.price, c.asked, c.bought, c.expected, got
                );
            }
        }
        return true;
    }
};

} // namespace


void add_tests_AutoStoryShopping(UnitTestDatabase& database){
    database.add<Test_ShoppingPrices>();
    database.add<Test_ShoppingCount>();
    database.add<Test_ShoppingPresses>();
    database.add<Test_ShoppingBought>();
    database.add<Test_ShoppingMissing>();
}


} // namespace PokemonFRLG
} // namespace NintendoSwitch
} // namespace PokemonAutomation
