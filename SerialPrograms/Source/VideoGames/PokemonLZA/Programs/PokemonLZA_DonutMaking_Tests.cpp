/*  Donut Making Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The choice of the berries, the readers on real pictures, and whole visits to a
 *  made-up Ansha.
 *
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Resources/PokemonLZA_DonutBerries.h"
#include "PokemonLZA_DonutMaking.h"
#include "PokemonLZA_DonutMaking_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

class DonutTest : public UnitTest{
public:
    using Check = UnitTestResult (*)();
    DonutTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::DonutMaking - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return m_check();
    }
private:
    Check m_check;
};


//
//  The berries and what a donut gets from them
//

UnitTestResult berry_table(){
    const std::vector<std::string>& slugs = DONUT_BERRIES_SLUGS();
    const std::vector<DonutBerry>& table = DONUT_BERRY_TABLE();
    if (table.size() != slugs.size()){
        return std::format("{} berries in the table, {} in the game.", table.size(), slugs.size());
    }
    //  The berries come in groups with the same sum of their flavors. A typing error
    //  in a flavor breaks that.
    const std::map<std::string, int> HYPER_SUMS{
        {"hyper-cheri-berry", 40}, {"hyper-oran-berry", 60}, {"hyper-pomeg-berry", 70}, {"hyper-grepa-berry", 90},
        {"hyper-rindo-berry", 100}, {"hyper-coba-berry", 120}, {"hyper-haban-berry", 150},
    };
    const std::map<std::string, int> REGULAR_SUMS{
        {"cheri-berry", 10}, {"oran-berry", 20}, {"pomeg-berry", 30}, {"tamato-berry", 25}, {"tanga-berry", 30},
        {"babiri-berry", 35},
    };
    int sum = 0;
    for (size_t c = 0; c < table.size(); c++){
        if (table[c].slug != slugs[c]){
            return std::format("Berry {} is {}, not {}.", c, slugs[c], table[c].slug);
        }
        for (const auto* sums : {&REGULAR_SUMS, &HYPER_SUMS}){
            if (const auto iter = sums->find(slugs[c]); iter != sums->end()){
                sum = iter->second;
            }
        }
        const DonutValues one = donut_values({{slugs[c], 1}});
        if (one.flavor_score != sum){
            return std::format("{} has {} points of flavor, not {}.", slugs[c], one.flavor_score, sum);
        }
        if (table[c].cost == 0 || table[c].level_boost == 0 || table[c].calories < 60){
            return std::format("{} misses a number.", slugs[c]);
        }
    }
    return find_donut_berry("hyper-berry") == nullptr;
}

//  What the cards of real donuts say, and the order in the pictures of the list.
struct KnownDonut{
    DonutBerryList berries;
    uint8_t stars;
    uint16_t level_boost;
    uint16_t calories;
};
const std::map<std::string, KnownDonut>& KNOWN_DONUTS(){
    const DonutBerryList KASIB{{"hyper-kasib-berry", 8}};
    const DonutBerryList TANGA{{"hyper-tanga-berry", 8}};
    const DonutBerryList HABAN_TANGA{{"hyper-haban-berry", 4}, {"hyper-tanga-berry", 4}};
    const DonutBerryList SPARKLING{
        {"hyper-chilan-berry", 1}, {"hyper-babiri-berry", 1}, {"hyper-colbur-berry", 1},
        {"hyper-haban-berry", 3}, {"hyper-tanga-berry", 2},
    };
    static const std::map<std::string, KnownDonut> DONUTS{
        {"gin_01_eng",          {{{"cheri-berry", 3}}, 0, 3, 180}},
        {"gin_02_eng",          {KASIB, 5, 108, 3240}},
        {"jimin_01_kor",        {KASIB, 5, 108, 3240}},
        {"jimin_02_kor",        {KASIB, 5, 108, 3240}},
        {"jojoaman_01_chiTra",  {{
            {"hyper-roseli-berry", 1}, {"hyper-babiri-berry", 1}, {"hyper-colbur-berry", 1}, {"hyper-haban-berry", 5},
        }, 5, 102, 4440}},
        {"jojoaman_02_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_03_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_04_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_05_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_06_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_07_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_08_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"jojoaman_09_chiTra",  {SPARKLING, 5, 97, 4275}},
        {"kichi_01_eng",        {{{"hyper-aspear-berry", 3}}, 1, 13, 297}},
        {"kuro_01_normal_eng",  {{{"kasib-berry", 7}}, 1, 23, 539}},
        {"kuro_02_dark_eng",    {{{"kasib-berry", 7}}, 1, 23, 539}},
        {"ougi_01_chiSim",      {HABAN_TANGA, 5, 90, 4020}},
        {"ougi_02_chiSim",      {HABAN_TANGA, 5, 90, 4020}},
        {"pif_01_fra",          {{{"cheri-berry", 8}}, 0, 8, 480}},
        {"pif_02_fra",          {KASIB, 5, 108, 3240}},
        {"pif_03_fra",          {KASIB, 5, 108, 3240}},
        {"turboV_01_eng",       {TANGA, 5, 84, 3600}},
        {"turboV_02_eng",       {TANGA, 5, 84, 3600}},
    };
    return DONUTS;
}

UnitTestResult known_donuts(){
    std::map<std::string, KnownDonut> donuts = KNOWN_DONUTS();
    donuts["4 in the order"] = {{{"hyper-shuca-berry", 4}}, 3, 41, 1196};
    donuts["2 in the order"] = {{{"hyper-shuca-berry", 2}}, 1, 17, 506};
    for (const auto& [name, donut] : donuts){
        const DonutValues values = donut_values(donut.berries);
        if (values.stars != donut.stars || values.level_boost != donut.level_boost || values.calories != donut.calories){
            return std::format("{}: {} stars, +{}, {} calories.", name, values.stars, values.level_boost, values.calories);
        }
    }
    const DonutValues four = donut_values({{"hyper-shuca-berry", 4}});
    return four.flavor_score == 400 && four.flavors == DonutFlavors{20, 100, 220, 0, 60};
}

UnitTestResult star_limits(){
    //  One berry less, one star less.
    struct Limit{
        DonutBerryList enough;
        DonutBerryList short_of_it;
        uint8_t stars;
    };
    const Limit LIMITS[]{
        {{{"hyper-cheri-berry", 3}}, {{"hyper-cheri-berry", 2}, {"babiri-berry", 1}}, 1},                           //  120, 115
        {{{"hyper-coba-berry", 2}}, {{"hyper-coba-berry", 1}, {"hyper-rindo-berry", 1}}, 2},                        //  240, 220
        {{{"hyper-haban-berry", 2}, {"cheri-berry", 2}, {"tanga-berry", 1}}, {{"hyper-haban-berry", 2}, {"oran-berry", 2}}, 3}, //  350, 340
        {{{"hyper-haban-berry", 4}, {"hyper-rindo-berry", 1}}, {{"hyper-haban-berry", 4}, {"hyper-grepa-berry", 1}}, 4},       //  700, 690
        {{{"hyper-kasib-berry", 8}}, {{"hyper-kasib-berry", 7}, {"hyper-rindo-berry", 1}}, 5},                      //  960, 940
    };
    for (const Limit& limit : LIMITS){
        const DonutValues enough = donut_values(limit.enough);
        const DonutValues less = donut_values(limit.short_of_it);
        if (enough.stars != limit.stars || enough.flavor_score != flavor_score_for_stars(limit.stars)){
            return std::format("{} points: {} stars.", enough.flavor_score, enough.stars);
        }
        if (less.stars + 1 != limit.stars){
            return std::format("{} points: {} stars.", less.flavor_score, less.stars);
        }
    }
    return true;
}


//
//  Which berries to use
//

size_t berries_in(const DonutBerryList& berries){
    size_t ret = 0;
    for (const auto& [slug, count] : berries){
        ret += count;
    }
    return ret;
}

//  Cost, and then the calories that it should have as many as possible of.
std::pair<int, int> cost_of(const DonutBerryList& berries){
    std::pair<int, int> ret;
    for (const auto& [slug, count] : berries){
        ret.first += count * find_donut_berry(slug)->cost;
        ret.second -= count * find_donut_berry(slug)->calories;
    }
    return ret;
}

bool has_flavors(const DonutBerryList& berries, SpecialDonut donut){
    const DonutFlavors flavors = donut_values(berries).flavors;
    const DonutFlavors& least = special_donut_info(donut).least;
    for (size_t c = 0; c < least.size(); c++){
        if (flavors[c] < least[c]){
            return false;
        }
    }
    return true;
}

bool is_in_bag(const DonutBerryList& berries, const DonutBerryBag& bag){
    return std::all_of(berries.begin(), berries.end(), [&](const auto& item){
        const auto iter = bag.find(item.first);
        return item.second > 0 && iter != bag.end() && iter->second >= item.second;
    });
}

bool grants(const DonutBerryList& berries, const DonutWish& wish){
    const DonutValues values = donut_values(berries);
    const size_t count = berries_in(berries);
    return count >= MIN_DONUT_BERRIES && count <= wish.max_berries
        && values.stars >= wish.stars && values.level_boost >= wish.level_boost && values.calories >= wish.calories
        && (!wish.special || has_flavors(berries, *wish.special));
}

std::string to_string(const std::optional<DonutBerryList>& berries){
    if (!berries){
        return "nothing";
    }
    std::string ret;
    for (const auto& [slug, count] : *berries){
        ret += std::format("{} {} ", count, slug);
    }
    return ret;
}

DonutBerryBag full_bag(uint16_t count){
    DonutBerryBag ret;
    for (const DonutBerry& berry : DONUT_BERRY_TABLE()){
        ret[berry.slug] = count;
    }
    return ret;
}

DonutBerryBag bag_of(const DonutBerryList& berries){
    return DonutBerryBag(berries.begin(), berries.end());
}
void add_to_bag(DonutBerryBag& bag, const DonutBerryList& berries){
    for (const auto& [slug, count] : berries){
        bag[slug] = static_cast<uint16_t>(bag[slug] + count);
    }
}
void take_from_bag(DonutBerryBag& bag, const DonutBerryList& berries){
    for (const auto& [slug, count] : berries){
        bag[slug] = static_cast<uint16_t>(bag[slug] - count);
    }
}

//  The cheapest of all choices there are, one by one.
std::optional<std::pair<int, int>> cheapest_of_all(const DonutBerryBag& bag, const DonutWish& wish){
    const std::vector<std::pair<std::string, uint16_t>> kinds(bag.begin(), bag.end());
    std::optional<std::pair<int, int>> best;
    DonutBerryList berries;
    const std::function<void(size_t, size_t)> choose = [&](size_t kind, size_t left){
        if (kind == kinds.size()){
            if (grants(berries, wish)){
                const std::pair<int, int> cost = cost_of(berries);
                best = best ? std::min(*best, cost) : cost;
            }
            return;
        }
        for (size_t c = 0; c <= std::min<size_t>(left, kinds[kind].second); c++){
            if (c > 0){
                berries[kinds[kind].first] = static_cast<uint8_t>(c);
            }
            choose(kind + 1, left - c);
        }
        berries.erase(kinds[kind].first);
    };
    choose(0, wish.max_berries);
    return best;
}

UnitTestResult cheapest_choice(){
    std::mt19937 random(20270101);
    const auto up_to = [&](size_t max){
        return static_cast<size_t>(random() % (max + 1));
    };
    const std::vector<DonutBerry>& table = DONUT_BERRY_TABLE();
    size_t possible = 0;
    for (size_t c = 0; c < 400; c++){
        //  A special donut only works with strong berries: the last 20.
        const bool strong = up_to(1) == 1;
        DonutBerryBag bag;
        for (size_t kinds = 2 + up_to(5); kinds > 0; kinds--){
            bag[table[strong ? table.size() - 1 - up_to(19) : up_to(table.size() - 1)].slug] = static_cast<uint16_t>(1 + up_to(3));
        }
        DonutWish wish{.max_berries = static_cast<uint8_t>(3 + up_to(5))};
        if (strong && up_to(1) == 1){
            wish.max_berries = MAX_DONUT_BERRIES;
            wish.special = SPECIAL_DONUTS[up_to(3)];
        }else{
            wish.stars = static_cast<uint8_t>(up_to(5));
            wish.level_boost = static_cast<uint16_t>(up_to(2) == 0 ? up_to(100) : 0);
            wish.calories = static_cast<uint16_t>(up_to(2) == 0 ? up_to(3500) : 0);
        }
        const std::optional<std::pair<int, int>> best = cheapest_of_all(bag, wish);
        const std::optional<DonutBerryList> choice = choose_donut_berries(bag, wish);
        possible += best ? 1 : 0;
        if (best.has_value() != choice.has_value()){
            return std::format("Bag {}: {}, and it is {}possible.", c, to_string(choice), best ? "" : "not ");
        }
        if (choice && (!grants(*choice, wish) || !is_in_bag(*choice, bag) || cost_of(*choice) != *best)){
            return std::format("Bag {}: {} at {} instead of {}.", c, to_string(choice), cost_of(*choice).first, best->first);
        }
    }
    return possible > 80 && possible < 320;
}

UnitTestResult weak_bags(){
    const DonutWish any;
    if (choose_donut_berries({}, any) || choose_donut_berries({{"hyper-kasib-berry", 2}}, any)){
        return "A donut of less than 3 berries.";
    }
    if (to_string(choose_donut_berries({{"oran-berry", 2}, {"cheri-berry", 1}}, any)) != "1 cheri-berry 2 oran-berry "){
        return "Did not use the last 3 berries.";
    }
    if (choose_donut_berries({{"not-a-berry", 9}}, any)){
        return "Used something that is not a berry.";
    }
    if (to_string(choose_donut_berries({{"cheri-berry", 5}, {"lum-berry", 9}, {"hyper-kasib-berry", 9}}, any)) != "3 cheri-berry "){
        return "Did not take the cheapest.";
    }

    //  Regular berries: no star with 3, 1 with 4, 2 with 7 of the best, never 3.
    DonutBerryBag regular;
    for (const DonutBerry& berry : DONUT_BERRY_TABLE()){
        if (!std::string(berry.slug).starts_with("hyper-")){
            regular[berry.slug] = 99;
        }
    }
    const uint8_t STARS[]{0, 1, 1, 1, 2, 2};
    for (uint8_t berries = 3; berries <= MAX_DONUT_BERRIES; berries++){
        const uint8_t most = STARS[berries - 3];
        const std::optional<DonutBerryList> best = choose_donut_berries(regular, {.max_berries = berries, .stars = most});
        if (!best || donut_values(*best).stars != most){
            return std::format("{} regular berries: {}, not {} stars.", berries, to_string(best), most);
        }
        DonutWish more{.max_berries = berries, .stars = static_cast<uint8_t>(most + 1)};
        if (const std::optional<DonutBerryList> wrong = choose_donut_berries(regular, more)){
            return std::format("{} regular berries: {} for {} stars.", berries, to_string(wrong), more.stars);
        }
        more.weaker_is_fine = true;
        more.level_boost = 100;
        const std::optional<DonutBerryList> weaker = choose_donut_berries(regular, more);
        if (!weaker || donut_values(*weaker).stars != most){
            return std::format("{} regular berries, weaker is fine: {}", berries, to_string(weaker));
        }
    }
    const DonutWish only_level{.max_berries = 3, .level_boost = 100, .weaker_is_fine = true};
    const std::optional<DonutBerryList> strongest = choose_donut_berries(full_bag(9), only_level);
    if (!strongest || donut_values(*strongest).stars != 3){
        return "Not the most stars when the level can't be had: " + to_string(strongest);
    }
    for (SpecialDonut donut : SPECIAL_DONUTS){
        if (choose_donut_berries(regular, {.max_berries = MAX_DONUT_BERRIES, .weaker_is_fine = true, .special = donut})){
            return "A special donut of regular berries.";
        }
    }

    //  A strong berry does what the weak ones can't, and no more of them than that.
    regular["hyper-babiri-berry"] = 9;
    const std::optional<DonutBerryList> mixed = choose_donut_berries(regular, {.max_berries = 3, .stars = 1});
    if (!mixed || mixed->at("hyper-babiri-berry") != 1 || cost_of(*mixed).first != 72){
        return "A strong and two weak ones: " + to_string(mixed);
    }
    return true;
}

UnitTestResult special_recipes(){
    struct Given{
        SpecialDonut donut;
        size_t recipe;
        uint8_t stars;
        uint16_t level_boost;
        uint16_t calories;
    };
    //  The guides give these values. 0: not given.
    const Given GIVEN[]{
        {SpecialDonut::BAD_DREAMS, 0, 4, 84, 2744},
        {SpecialDonut::BAD_DREAMS, 1, 4, 0, 0},
        {SpecialDonut::OMEGA, 0, 5, 99, 0},
        {SpecialDonut::OMEGA, 1, 4, 0, 0},
        {SpecialDonut::ALPHA, 0, 5, 99, 0},
        {SpecialDonut::ALPHA, 1, 4, 0, 0},
        {SpecialDonut::DELTA, 0, 5, 100, 0},
        {SpecialDonut::DELTA, 1, 5, 0, 0},
    };
    for (const Given& given : GIVEN){
        const SpecialDonutInfo& info = special_donut_info(given.donut);
        const DonutBerryList& recipe = info.recipes.at(given.recipe);
        const DonutValues values = donut_values(recipe);
        const std::string name = std::format("{}, recipe {}", info.name, given.recipe);
        if (berries_in(recipe) != MAX_DONUT_BERRIES){
            return std::format("{}: {} berries.", name, berries_in(recipe));
        }
        for (size_t c = 0; c < values.flavors.size(); c++){
            if (values.flavors[c] < info.least[c]){
                return std::format("{}: {} of flavor {}, not {}.", name, values.flavors[c], c, info.least[c]);
            }
        }
        if (values.stars != given.stars || (given.level_boost != 0 && values.level_boost != given.level_boost)
            || (given.calories != 0 && values.calories != given.calories)
        ){
            return std::format("{}: {} stars, +{}, {} calories.", name, values.stars, values.level_boost, values.calories);
        }
    }
    return true;
}

//  Bags with exactly what a special donut takes, and with one berry less.
UnitTestResult just_possible(){
    for (SpecialDonut donut : SPECIAL_DONUTS){
        const SpecialDonutInfo& info = special_donut_info(donut);
        const DonutWish wish{.max_berries = MAX_DONUT_BERRIES, .special = donut};
        for (const DonutBerryList& recipe : info.recipes){
            DonutBerryBag bag = bag_of(recipe);
            if (!choose_donut_berries(bag, wish)){
                return std::format("No {} of {}.", info.name, to_string(recipe));
            }
            //  Regular berries don't help with one that is missing.
            for (const auto& [slug, count] : full_bag(99)){
                if (!slug.starts_with("hyper-")){
                    bag[slug] = count;
                }
            }
            for (const auto& [slug, count] : recipe){
                DonutBerryBag less = bag;
                less[slug]--;
                const std::optional<std::pair<int, int>> best = cheapest_of_all(bag_of([&]{
                    DonutBerryList strong = recipe;
                    strong[slug]--;
                    return strong;
                }()), wish);
                const std::optional<DonutBerryList> choice = choose_donut_berries(less, wish);
                if (choice ? !grants(*choice, wish) || !is_in_bag(*choice, less) : best.has_value()){
                    return std::format("{} without one {}: {}.", info.name, slug, to_string(choice));
                }
            }
        }
    }

    //  Only the third flavor is short, by 15 of 310, and then just there.
    DonutBerryBag bag{
        {"hyper-tanga-berry", 2}, {"hyper-kasib-berry", 1}, {"hyper-chople-berry", 1}, {"hyper-occa-berry", 1},
        {"hyper-shuca-berry", 3},
    };
    const DonutWish dreams{.max_berries = MAX_DONUT_BERRIES, .special = SpecialDonut::BAD_DREAMS};
    if (const std::optional<DonutBerryList> wrong = choose_donut_berries(bag, dreams)){
        return "Not sour enough: " + to_string(wrong);
    }
    bag["hyper-chople-berry"]++;
    const std::optional<DonutBerryList> right = choose_donut_berries(bag, dreams);
    if (!right || !grants(*right, dreams) || donut_values(*right).flavors[2] != 310){
        return "Just sour enough: " + to_string(right);
    }
    return true;
}

UnitTestResult keeps_berries(){
    const std::vector<SpecialDonut> ALL(SPECIAL_DONUTS.begin(), SPECIAL_DONUTS.end());

    //  The berries of all four, and some for an ordinary donut.
    DonutBerryBag bag;
    for (SpecialDonut donut : ALL){
        add_to_bag(bag, special_donut_info(donut).recipes[0]);
    }
    const DonutBerryBag strong = bag;
    add_to_bag(bag, {{"hyper-cheri-berry", 4}, {"hyper-grepa-berry", 4}, {"hyper-haban-berry", 2}});

    //  As the story goes: ordinary donuts in between, and the four one after the other.
    std::vector<SpecialDonut> later = ALL;
    const auto make = [&](const DonutWish& wish) -> std::string{
        const std::optional<DonutBerryList> choice = choose_donut_berries(bag, wish);
        if (!choice || !grants(*choice, wish) || !is_in_bag(*choice, bag)){
            return wish.special ? special_donut_info(*wish.special).name : "ordinary";
        }
        take_from_bag(bag, *choice);
        return "";
    };
    for (const DonutWish& wish : {
        DonutWish{.max_berries = 8, .stars = 3, .keep_for = later},
        DonutWish{.max_berries = 8, .stars = 1, .keep_for = later},
    }){
        if (!make(wish).empty()){
            return "No ordinary donut.";
        }
    }
    while (!later.empty()){
        const SpecialDonut donut = later.front();
        later.erase(later.begin());
        if (const std::string missing = make({.max_berries = 8, .special = donut, .keep_for = later}); !missing.empty()){
            return std::format("No berries left for the {}.", missing);
        }
    }

    //  No other way than with a kept berry: only one of them.
    bag = strong;
    bag["babiri-berry"] = 20;
    const std::optional<DonutBerryList> choice = choose_donut_berries(bag, {.max_berries = 3, .stars = 1, .keep_for = ALL});
    if (!choice || berries_in(*choice) != 3 || !choice->contains("babiri-berry") || choice->at("babiri-berry") != 2){
        return "Used more kept berries than needed: " + to_string(choice);
    }

    //  Rather a weaker one.
    const std::optional<DonutBerryList> weaker = choose_donut_berries(
        bag, {.max_berries = 8, .stars = 4, .weaker_is_fine = true, .keep_for = ALL}
    );
    if (to_string(weaker).find("hyper-") != std::string::npos || !weaker || !weaker->contains("babiri-berry")){
        return "Used berries of the special donuts for a stronger one: " + to_string(weaker);
    }

    //  Not enough for the later donut yet: what there is of it stays.
    bag = {{"hyper-colbur-berry", 3}, {"hyper-haban-berry", 3}, {"cheri-berry", 9}};
    const DonutWish strong_one{.max_berries = 3, .stars = 3, .keep_for = {SpecialDonut::DELTA}};
    return to_string(choose_donut_berries(bag, strong_one)) == "3 hyper-haban-berry ";
}

UnitTestResult whole_bag(){
    const DonutBerryBag bag = full_bag(99);
    //  The most stars that 3 to 8 berries can have.
    const uint8_t MOST[]{3, 3, 4, 4, 5, 5};
    for (uint8_t berries = 3; berries <= MAX_DONUT_BERRIES; berries++){
        for (uint8_t stars = 0; stars <= 5; stars++){
            const DonutWish wish{.max_berries = berries, .stars = stars};
            const std::optional<DonutBerryList> choice = choose_donut_berries(bag, wish);
            if (choice.has_value() != (stars <= MOST[berries - 3]) || (choice && !grants(*choice, wish))){
                return std::format("{} berries, {} stars: {}", berries, stars, to_string(choice));
            }
        }
    }
    for (SpecialDonut donut : SPECIAL_DONUTS){
        const SpecialDonutInfo& info = special_donut_info(donut);
        const DonutWish wish{.max_berries = MAX_DONUT_BERRIES, .special = donut};
        const std::optional<DonutBerryList> choice = choose_donut_berries(bag, wish);
        if (!choice || !grants(*choice, wish)){
            return std::format("{}: {}", info.name, to_string(choice));
        }
        for (const DonutBerryList& recipe : info.recipes){
            if (cost_of(*choice) > cost_of(recipe)){
                return std::format("{}: {} costs more than a recipe.", info.name, to_string(choice));
            }
        }
    }
    const DonutWish boss{.max_berries = 8, .stars = 4, .level_boost = 100, .calories = 2000};
    const std::optional<DonutBerryList> choice = choose_donut_berries(bag, boss);
    return choice && grants(*choice, boss);
}


//
//  What the screen tells
//

UnitTestResult settled_rows(){
    using Rows = std::vector<std::set<std::string>>;
    const auto text = [](const Rows& rows){
        std::string ret;
        for (const std::string& slug : settle_berry_rows(rows)){
            ret += slug.empty() ? "- " : slug + " ";
        }
        return ret;
    };
    if (text({{"cheri-berry"}, {"chesto-berry"}, {"hyper-rindo-berry"}}) != "cheri-berry chesto-berry hyper-rindo-berry "){
        return "Changed rows that were right.";
    }
    //  Two names for one row: the one that fits between its neighbors.
    if (text({{"lum-berry"}, {"cheri-berry", "hyper-cheri-berry"}, {"hyper-chesto-berry"}}) != "lum-berry hyper-cheri-berry hyper-chesto-berry "){
        return "Took the wrong name of two.";
    }
    //  One that breaks the order, and the empty rows of a short list.
    if (text({{"pecha-berry"}, {"hyper-roseli-berry"}, {"aspear-berry"}, {"oran-berry"}, {}, {"something"}}) != "pecha-berry - aspear-berry oran-berry - - "){
        return "Kept a misread row.";
    }
    //  The same berry can't be there twice.
    if (text({{"pecha-berry"}, {"pecha-berry"}}) != "pecha-berry - " && text({{"pecha-berry"}, {"pecha-berry"}}) != "- pecha-berry "){
        return "The same berry twice.";
    }
    return settle_berry_rows({}).empty();
}

//  A berry list of `kinds` berries, with the cursor moved a page at a time.
struct BerryPages{
    size_t kinds;
    //  How many times each happens.
    size_t late = 0;
    size_t lost_press = 0;
    //  A row of the list that is not readable.
    size_t unread = SIZE_MAX;

    size_t cursor = 0;
    size_t shown = 0;
    bool is_late = false;
    size_t looks = 0;

    size_t top() const{
        return std::min(cursor, kinds > 8 ? kinds - 8 : 0);
    }
    DonutBerryBag read(){
        looks++;
        if (!is_late){
            shown = top();
        }
        DonutBerryBag ret;
        for (size_t c = shown; c < std::min(shown + 8, kinds); c++){
            if (c != unread){
                ret[DONUT_BERRY_TABLE()[c].slug] = static_cast<uint16_t>(c + 1);
            }
        }
        return ret;
    }
    void next(){
        if (lost_press > 0){
            lost_press--;
            return;
        }
        cursor = cursor + 1 == kinds ? 0 : std::min(cursor + 8, kinds - 1);
        is_late = late > 0;
        late -= is_late ? 1 : 0;
    }
};

UnitTestResult berry_pages(){
    const size_t KINDS[]{1, 7, 8, 9, 16, 17, 24, 65, 66};
    for (size_t kinds : KINDS){
        for (size_t fault = 0; fault < 5; fault++){
            BerryPages list{
                .kinds = kinds, .late = fault == 1 ? 99u : 0u, .lost_press = fault == 2 ? 1u : 0u,
                .unread = fault == 3 ? 0 : fault == 4 ? kinds - 1 : SIZE_MAX,
            };
            const DonutBerryBag bag = read_berry_pages(
                [&](const DonutBerryBag&){ return list.read(); },
                [&]{ list.next(); },
                [&]{ list.is_late = false; }
            );
            const size_t readable = kinds - (list.unread == SIZE_MAX ? 0 : 1);
            if (bag.size() != readable){
                return std::format("{} kinds, fault {}: read {}.", kinds, fault, bag.size());
            }
            if (fault < 2 && list.cursor != 0){
                return std::format("{} kinds, fault {}: ends at {}.", kinds, fault, list.cursor);
            }
            if (list.looks > 2 * (kinds / 8) + 6){
                return std::format("{} kinds, fault {}: looked {} times.", kinds, fault, list.looks);
            }
        }
    }
    return true;
}

UnitTestResult menu_rows(){
    using Special = std::optional<SpecialDonut>;
    //  Presses from the row where the cursor starts until A, in a menu with `specials`
    //  rows above the ordinary donut and one (-1) below it.
    const auto play = [](Special special, int specials, int start) -> std::string{
        int row = start;
        size_t top = 0;
        bool tried_up = false;
        std::string presses;
        while (presses.size() < 10){
            if (row < 0){
                //  Nothing that is watched: open_berry_menu() gives up.
                return presses + "none";
            }
            top = std::max(top, static_cast<size_t>(row));
            switch (ansha_menu_move(special, static_cast<size_t>(row), top, tried_up)){
            case AnshaMenuMove::PRESS_A:
                return presses + std::to_string(row);
            case AnshaMenuMove::NOT_OFFERED:
                return presses + "none";
            case AnshaMenuMove::GO_UP:
                presses += "u";
                tried_up = true;
                row = row == specials ? -1 : row + 1;
                break;
            case AnshaMenuMove::GO_DOWN:
                presses += "d";
                row = row == -1 ? specials : row - 1;
                break;
            }
        }
        return presses;
    };
    struct Case{
        Special special;
        int specials;
        int start;
        std::string expected;
    };
    const Case CASES[]{
        {{}, 0, 0, "0"},
        {{}, 1, 1, "d0"},
        {{}, 2, 2, "dd0"},
        {SpecialDonut::BAD_DREAMS, 1, 1, "1"},
        {SpecialDonut::BAD_DREAMS, 0, 0, "unone"},
        {SpecialDonut::BAD_DREAMS, 1, 0, "u1"},
        {SpecialDonut::OMEGA, 2, 2, "2"},
        {SpecialDonut::ALPHA, 2, 2, "d1"},
        {SpecialDonut::OMEGA, 1, 1, "1"},
        {SpecialDonut::ALPHA, 1, 1, "1"},
        {SpecialDonut::DELTA, 1, 1, "1"},
    };
    for (const Case& x : CASES){
        const std::string got = play(x.special, x.specials, x.start);
        if (got != x.expected){
            return std::format("{} special rows: {} instead of {}.", x.specials, got, x.expected);
        }
    }
    return true;
}


//
//  A made-up Ansha
//

struct AnshaGame{
    DonutBerryBag bag;
    //  What the butter allows.
    uint8_t max_berries = MAX_DONUT_BERRIES;

    //  How many times each goes wrong before it works.
    size_t no_flight = 0;
    size_t no_ansha = 0;
    size_t no_menu = 0;
    size_t dropped_press = 0;
    size_t no_donut = 0;
    size_t throws = 0;
    size_t unread_order = 0;
    bool recipe = true;
    bool stuck_after = false;

    size_t walks = 0;
    size_t talks = 0;
    size_t bag_reads = 0;
    size_t donuts = 0;
    bool in_front = false;
    bool in_menu = false;
    bool cleared_filters = false;
    DonutBerryList order;
    std::string wrong;

    static bool happens(size_t& times){
        if (times == 0){
            return false;
        }
        times--;
        return true;
    }

    DonutHooks hooks(){
        return DonutHooks{
            .walk_to_ansha = [this](bool clear_filters) -> std::optional<DonutProblem>{
                walks++;
                if (in_menu){
                    wrong = "Walked with a menu open.";
                }
                cleared_filters |= clear_filters;
                in_front = false;
                if (happens(throws)){
                    throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "no map");
                }
                if (happens(no_flight)){
                    return DonutProblem{DonutEnd::HOTEL_NOT_REACHED, "no flight"};
                }
                in_front = true;
                return std::nullopt;
            },
            .sees_button_A = [this]{
                return in_front && no_ansha == 0;
            },
            .open_berry_menu = [this](std::optional<SpecialDonut> special) -> std::optional<DonutProblem>{
                talks++;
                if (!in_front || happens(no_ansha)){
                    return DonutProblem{DonutEnd::ANSHA_NOT_FOUND, "nobody"};
                }
                in_menu = true;
                if (happens(no_menu)){
                    return DonutProblem{DonutEnd::MENU_NOT_UNDERSTOOD, "another menu"};
                }
                if (special && !recipe){
                    return DonutProblem{DonutEnd::RECIPE_NOT_OFFERED, "no recipe"};
                }
                order.clear();
                return std::nullopt;
            },
            .read_bag = [this]{
                bag_reads++;
                return bag;
            },
            .add_berries = [this](const DonutBerryList& berries) -> std::optional<std::string>{
                size_t left = max_berries;
                for (const auto& [slug, count] : berries){
                    const auto iter = bag.find(slug);
                    if (iter == bag.end()){
                        return "no " + slug;
                    }
                    const size_t taken = std::min({left, static_cast<size_t>(count), static_cast<size_t>(iter->second)});
                    left -= taken;
                    if (taken > 0){
                        order[slug] = static_cast<uint8_t>(taken);
                    }
                }
                if (happens(dropped_press) && --order.begin()->second == 0){
                    order.erase(order.begin());
                }
                return std::nullopt;
            },
            .order_size = [this]{
                return static_cast<uint8_t>(happens(unread_order) ? 0 : berries_in(order));
            },
            .send_order = [this]() -> std::optional<DonutProblem>{
                if (happens(no_donut)){
                    return DonutProblem{DonutEnd::MENU_NOT_UNDERSTOOD, "no donut"};
                }
                for (const auto& [slug, count] : order){
                    bag[slug] = static_cast<uint16_t>(bag[slug] - count);
                    if (bag[slug] == 0){
                        bag.erase(slug);
                    }
                }
                donuts++;
                return std::nullopt;
            },
            .read_donut = [this](MadeDonut& donut){
                const DonutValues values = donut_values(order);
                donut.stars = values.stars;
                donut.calories = values.calories;
            },
            .leave = [this]() -> std::optional<DonutProblem>{
                if (stuck_after && donuts > 0){
                    return DonutProblem{DonutEnd::MENU_NOT_UNDERSTOOD, "a scene"};
                }
                in_menu = false;
                return std::nullopt;
            },
            .log = [](const std::string&){},
        };
    }

    //  "MADE, 1 donuts, 1 walks, 1 talks"
    std::string play(const DonutOrder& wanted){
        const DonutRun run = make_donuts(hooks(), wanted);
        if (run.donuts.size() != donuts){
            return "Lost count of the donuts.";
        }
        if (run.bag && *run.bag != bag && dropped_press == 0){
            return "Lost count of the bag.";
        }
        if ((run.end == DonutEnd::MADE) != run.message.empty()){
            return "A message does not fit: " + run.message;
        }
        if (!wrong.empty()){
            return wrong;
        }
        static const std::map<DonutEnd, std::string> ENDS{
            {DonutEnd::MADE, "made"}, {DonutEnd::NOT_ENOUGH_BERRIES, "no berries"}, {DonutEnd::HOTEL_NOT_REACHED, "no hotel"},
            {DonutEnd::ANSHA_NOT_FOUND, "no Ansha"}, {DonutEnd::RECIPE_NOT_OFFERED, "no recipe"},
            {DonutEnd::MENU_NOT_UNDERSTOOD, "no menu"},
        };
        return std::format(
            "{}: {} donuts, {} walks, {} talks, {} bags{}",
            ENDS.at(run.end), donuts, walks, talks, bag_reads, run.in_overworld ? "" : ", not out"
        );
    }
};

UnitTestResult whole_visits(){
    const DonutWish plain{.max_berries = 3};
    const DonutBerryBag some{{"cheri-berry", 7}, {"hyper-coba-berry", 8}};
    const DonutBerryList cheri{{"cheri-berry", 3}};
    struct Case{
        std::string name;
        AnshaGame game;
        DonutOrder order;
        std::string expected;
    };
    const Case CASES[]{
        {"one", {.bag = some}, {.wish = plain}, "made: 1 donuts, 1 walks, 1 talks, 1 bags"},
        {"two, without a second walk", {.bag = some}, {.wish = plain, .amount = 2}, "made: 2 donuts, 1 walks, 2 talks, 1 bags"},
        {"these berries", {.bag = some}, {.berries = cheri, .amount = 2}, "made: 2 donuts, 1 walks, 2 talks, 0 bags"},
        {"these berries, until they are gone", {.bag = {{"cheri-berry", 3}}}, {.berries = cheri, .amount = 2}, "no berries: 1 donuts, 1 walks, 3 talks, 0 bags"},
        {"until the bag is empty", {.bag = {{"cheri-berry", 7}}}, {.wish = plain, .amount = 9}, "no berries: 2 donuts, 1 walks, 3 talks, 2 bags"},
        {"nothing in the bag", {}, {.wish = plain}, "no berries: 0 donuts, 2 walks, 3 talks, 3 bags"},
        {"too weak a bag", {.bag = some}, {.wish = {.max_berries = 8, .stars = 5, .level_boost = 200}}, "no berries: 0 donuts, 1 walks, 1 talks, 1 bags"},
        {"too weak a bag, which is fine", {.bag = {{"cheri-berry", 7}}}, {.wish = {.max_berries = 8, .stars = 5, .weaker_is_fine = true}}, "made: 1 donuts, 1 walks, 1 talks, 1 bags"},
        {"no flight at first", {.bag = some, .no_flight = 2}, {.wish = plain}, "made: 1 donuts, 3 walks, 1 talks, 1 bags"},
        {"no flight", {.bag = some, .no_flight = 9}, {.wish = plain}, "no hotel: 0 donuts, 3 walks, 0 talks, 0 bags"},
        {"an exception on the way", {.bag = some, .throws = 1}, {.wish = plain}, "made: 1 donuts, 2 walks, 1 talks, 1 bags"},
        {"exceptions on the way", {.bag = some, .throws = 9}, {.wish = plain}, "no hotel: 0 donuts, 3 walks, 0 talks, 0 bags"},
        {"walked past her", {.bag = some, .no_ansha = 1}, {.wish = plain}, "made: 1 donuts, 2 walks, 2 talks, 1 bags"},
        {"not there", {.bag = some, .no_ansha = 9}, {.wish = plain}, "no Ansha: 0 donuts, 3 walks, 3 talks, 0 bags"},
        {"another menu", {.bag = some, .no_menu = 9}, {.wish = plain}, "no menu: 0 donuts, 3 walks, 3 talks, 0 bags"},
        {"a press that did nothing", {.bag = some, .dropped_press = 1}, {.wish = plain}, "made: 1 donuts, 1 walks, 2 talks, 1 bags"},
        {"an order that does not read", {.bag = some, .unread_order = 9}, {.wish = plain}, "made: 1 donuts, 2 walks, 3 talks, 1 bags"},
        {"no donut at first", {.bag = some, .no_donut = 1}, {.wish = plain}, "made: 1 donuts, 1 walks, 2 talks, 1 bags"},
        {"less butter than thought", {.bag = {{"cheri-berry", 99}}, .max_berries = 4}, {.wish = {.max_berries = 8, .calories = 300, .weaker_is_fine = true}, .amount = 2}, "made: 2 donuts, 2 walks, 4 talks, 1 bags"},
        {"a special one", {.bag = bag_of(special_donut_info(SpecialDonut::DELTA).recipes[0])}, {.wish = {.max_berries = 8, .special = SpecialDonut::DELTA}}, "made: 1 donuts, 1 walks, 1 talks, 1 bags"},
        {"a special one without berries", {.bag = some}, {.wish = {.max_berries = 8, .special = SpecialDonut::DELTA}}, "no berries: 0 donuts, 1 walks, 1 talks, 1 bags"},
        {"a special one that is not offered", {.bag = some, .recipe = false}, {.wish = {.max_berries = 8, .special = SpecialDonut::DELTA}}, "no recipe: 0 donuts, 1 walks, 1 talks, 0 bags"},
        {"a scene after the donut", {.bag = some, .stuck_after = true}, {.wish = plain}, "made: 1 donuts, 1 walks, 1 talks, 1 bags, not out"},
    };
    for (const Case& x : CASES){
        AnshaGame game = x.game;
        const std::string got = game.play(x.order);
        if (got != x.expected){
            return std::format("{}: \"{}\" instead of \"{}\".", x.name, got, x.expected);
        }
        if (x.game.no_flight > 0 && !game.cleared_filters){
            return "Did not look at all travel spots after a flight that failed.";
        }
    }
    for (const DonutBerryList& berries : {DonutBerryList{{"cheri-berry", 2}}, DonutBerryList{{"cheri-berry", 9}}, DonutBerryList{{"cherry", 3}}}){
        try{
            AnshaGame().play({.berries = berries});
            return "Made a donut that can't be made.";
        }catch (InternalProgramError&){}
    }
    return true;
}


//
//  Real pictures
//

class Test_NewDonutCard : public ImageUnitTest{
public:
    Test_NewDonutCard(const std::string& name, KnownDonut donut)
        : ImageUnitTest("PokemonLZA::NewDonutCard - " + name, {"PokemonLZA/FlavorPowerScreenDetector/" + name + ".jpg"})
        , m_donut(std::move(donut))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const int stars = read_new_donut_stars(images[0]);
        const int level_boost = read_new_donut_level_boost(logger, images[0]).value_or(0);
        const int calories = read_new_donut_calories(logger, images[0]).value_or(0);
        if (stars != m_donut.stars || level_boost != m_donut.level_boost || calories != m_donut.calories){
            return std::format("Read {} stars, +{}, {} calories.", stars, level_boost, calories);
        }
        return true;
    }
private:
    const KnownDonut m_donut;
};

class Test_BerryCounts : public ImageUnitTest{
public:
    //  `counts`: of the 8 rows.
    Test_BerryCounts(const std::string& name, std::vector<int> counts, int order_size)
        : ImageUnitTest("PokemonLZA::DonutBerryCounts - " + name, {"PokemonLZA/DonutBerriesReader/" + name + ".jpg"})
        , m_counts(std::move(counts))
        , m_order_size(order_size)
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        std::string wrong;
        for (size_t row = 0; row < m_counts.size(); row++){
            const int count = read_berry_count(logger, images[0], row).value_or(0);
            if (count != m_counts[row]){
                wrong += std::format("Row {}: read {} instead of {}. ", row, count, m_counts[row]);
            }
        }
        if (const int size = read_order_size(images[0]); size != m_order_size){
            wrong += std::format("{} berries in the order instead of {}.", size, m_order_size);
        }
        return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
    }
private:
    const std::vector<int> m_counts;
    const int m_order_size;
};

//  Each berry at each place of an empty order.
class Test_OrderSize : public ImageUnitTest{
public:
    Test_OrderSize(const std::string& name)
        : ImageUnitTest("PokemonLZA::DonutOrderSize - " + name, {"PokemonLZA/DonutBerriesReader/" + name + ".jpg"})
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        constexpr size_t SIZE = 60;
        for (const std::string& slug : DONUT_BERRIES_SLUGS()){
            const ImageViewRGB32 sprite = DONUT_BERRIES_DATABASE().get_throw(slug).sprite;
            ImageRGB32 screen = images[0].copy();
            for (size_t place = 0; place < MAX_DONUT_BERRIES; place++){
                for (size_t y = 0; y < SIZE; y++){
                    for (size_t x = 0; x < SIZE; x++){
                        const uint32_t pixel = sprite.pixel(x * sprite.width() / SIZE, y * sprite.height() / SIZE);
                        if (pixel >> 24 >= 128){
                            screen.pixel(735 + 72 * place + x, 700 + y) = pixel | 0xff000000;
                        }
                    }
                }
                if (const size_t size = read_order_size(screen); size != place + 1){
                    return std::format("{} x {} read as {}.", place + 1, slug, size);
                }
            }
        }
        return read_order_size(images[0]) == 0;
    }
};

}  // namespace


void add_tests_DonutMaking(UnitTestDatabase& database){
    database.add<DonutTest>("the berries", berry_table);
    database.add<DonutTest>("donuts of the pictures", known_donuts);
    database.add<DonutTest>("the limits of the stars", star_limits);
    database.add<DonutTest>("the cheapest of all choices", cheapest_choice);
    database.add<DonutTest>("few and weak berries", weak_bags);
    database.add<DonutTest>("recipes of the special donuts", special_recipes);
    database.add<DonutTest>("special donuts that are just possible", just_possible);
    database.add<DonutTest>("berries for later donuts", keeps_berries);
    database.add<DonutTest>("a bag with everything", whole_bag);
    database.add<DonutTest>("the rows of the berry list", settled_rows);
    database.add<DonutTest>("the pages of the berry list", berry_pages);
    database.add<DonutTest>("the rows of Ansha's menu", menu_rows);
    database.add<DonutTest>("whole visits", whole_visits);

    for (const auto& [name, donut] : KNOWN_DONUTS()){
        database.add<Test_NewDonutCard>(name, donut);
    }
    database.add<Test_BerryCounts>("20260102_01_eng_6", std::vector<int>{9, 8, 20, 21, 16, 18, 8, 16}, 4);
    database.add<Test_BerryCounts>("20260102_02_eng_6", std::vector<int>{8, 20, 21, 16, 18, 8, 16, 14}, 4);
    database.add<Test_BerryCounts>("20260102_03_eng_0", std::vector<int>{52, 53, 51, 51, 52, 50, 51, 51}, 0);
    database.add<Test_BerryCounts>("20260102_04_eng_7", std::vector<int>{36, 60, 62, 31, 69, 63, 54, 54}, 0);
    database.add<Test_BerryCounts>("20260102_05_eng_3", std::vector<int>{14, 12, 11, 2, 3, 4, 5, 11}, 2);
    database.add<Test_BerryCounts>("20260102_01_chiSim_7", std::vector<int>{39, 120, 44, 45, 121, 117, 120, 93}, 0);
    database.add<Test_BerryCounts>("20260102_02_chiSim_5", std::vector<int>{39, 120, 44, 45, 121, 117, 120, 93}, 0);
    database.add<Test_BerryCounts>("20260120_01_kor_0", std::vector<int>{91, 117, 118, 87, 108, 130, 92, 68}, 0);
    database.add<Test_BerryCounts>("20260122_01_eng_0", std::vector<int>{33, 53, 57, 64, 44, 62, 34, 37}, 6);
    database.add<Test_OrderSize>("20260102_03_eng_0");
    database.add<Test_OrderSize>("20260120_01_kor_0");
}



}
}
}
