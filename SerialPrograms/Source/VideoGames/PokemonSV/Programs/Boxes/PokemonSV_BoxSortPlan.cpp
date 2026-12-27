/*  Box Sort Plan
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <map>
#include <optional>
#include <sstream>
#include "PokemonSV_BoxSortPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{
    const size_t PLAN_ROWS = 5;
    const size_t PLAN_COLS = 6;
    const size_t PLAN_SLOTS = PLAN_ROWS * PLAN_COLS;
}


std::string BoxSlot::to_str() const{
    switch (kind){
    case BoxSlotKind::EMPTY:
        return "an empty slot";
    case BoxSlotKind::EGG:
        return "an egg";
    case BoxSlotKind::POKEMON:
        break;
    default:
        return "something that could not be read";
    }
    std::string ret = pokemon.name_slug.empty() ? "unknown species" : pokemon.name_slug;
    ret += pokemon.level == 0 ? ", unknown level" : ", level " + std::to_string(pokemon.level);
    if (pokemon.shiny){
        ret += ", shiny";
    }
    if (pokemon.gender != StatsHuntGenderFilter::Genderless){
        ret += pokemon.gender == StatsHuntGenderFilter::Male ? ", male" : ", female";
    }
    if (pokemon.tera_type != PokemonTeraType::NONE){
        ret += ", Tera " + POKEMON_TERA_TYPE_SLUGS().get_string(pokemon.tera_type);
    }
    if (!pokemon.nature.empty()){
        ret += ", " + pokemon.nature;
    }
    if (pokemon.best_ivs.has_value()){
        ret += ", " + std::to_string(*pokemon.best_ivs) + " Best IVs";
    }
    return ret;
}

bool can_be_same_slot(const BoxSlot& expected, const BoxSlot& seen){
    if (expected.kind == BoxSlotKind::UNKNOWN || seen.kind == BoxSlotKind::UNKNOWN){
        return false;
    }
    if (expected.kind != seen.kind){
        return false;
    }
    if (expected.kind != BoxSlotKind::POKEMON){
        return true;
    }
    const CollectedPokemonInfo& a = expected.pokemon;
    const CollectedPokemonInfo& b = seen.pokemon;
    if (a.shiny != b.shiny){
        return false;
    }
    //  "Genderless" is also what comes out when the symbol was not seen.
    const StatsHuntGenderFilter GENDERLESS = StatsHuntGenderFilter::Genderless;
    if (a.gender != b.gender && a.gender != GENDERLESS && b.gender != GENDERLESS){
        return false;
    }
    if (a.level != b.level && a.level != 0 && b.level != 0){
        return false;
    }
    if (a.tera_type != b.tera_type && a.tera_type != PokemonTeraType::NONE && b.tera_type != PokemonTeraType::NONE){
        return false;
    }
    if (a.nature != b.nature && !a.nature.empty() && !b.nature.empty()){
        return false;
    }
    if (a.best_ivs != b.best_ivs && a.best_ivs.has_value() && b.best_ivs.has_value()){
        return false;
    }
    return a.national_dex_number == b.national_dex_number || a.national_dex_number == 0 || b.national_dex_number == 0;
}


std::vector<int32_t> rank_box_slots(
    const std::vector<BoxSlot>& slots,
    const std::vector<SortingRule>& rules
){
    struct Entry{
        size_t slot;
        std::optional<CollectedPokemonInfo> pokemon;
    };
    std::vector<Entry> entries;
    for (size_t c = 0; c < slots.size(); c++){
        if (slots[c].kind != BoxSlotKind::POKEMON || slots[c].stays()){
            continue;
        }
        entries.emplace_back(Entry{c, slots[c].pokemon});
        CollectedPokemonInfo& pokemon = *entries.back().pokemon;
        pokemon.preferences = &rules;
        //  The species is what decides when the rules do not. One that we could
        //  not read goes behind the others.
        if (pokemon.national_dex_number == 0){
            pokemon.national_dex_number = UINT16_MAX;
        }
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b){
        return a.pokemon < b.pokemon;
    });

    std::vector<int32_t> ret(slots.size(), BOX_RANK_STAYS);
    int32_t rank = 0;
    for (size_t c = 0; c < entries.size(); c++){
        if (c > 0 && entries[c - 1].pokemon < entries[c].pokemon){
            rank++;
        }
        ret[entries[c].slot] = rank;
    }
    for (size_t c = 0; c < slots.size(); c++){
        if (slots[c].stays()){
            continue;
        }
        if (slots[c].kind == BoxSlotKind::EGG){
            ret[c] = rank + 1;
        }else if (slots[c].kind == BoxSlotKind::EMPTY){
            ret[c] = BOX_RANK_EMPTY;
        }
    }
    return ret;
}

std::vector<int32_t> sorted_box_ranks(const std::vector<int32_t>& ranks){
    std::vector<int32_t> sorted;
    for (int32_t rank : ranks){
        if (rank != BOX_RANK_STAYS){
            sorted.emplace_back(rank);
        }
    }
    std::sort(sorted.begin(), sorted.end());

    std::vector<int32_t> ret(ranks.size(), BOX_RANK_STAYS);
    size_t next = 0;
    for (size_t c = 0; c < ranks.size(); c++){
        if (ranks[c] != BOX_RANK_STAYS){
            ret[c] = sorted[next++];
        }
    }
    return ret;
}

uint32_t box_travel_time(size_t slot0, size_t slot1){
    //  The cursor goes around: from the first row up to the box name, the buttons
    //  below the box and the last row. The same from left to right.
    auto steps = [](size_t a, size_t b){
        const size_t distance = a > b ? a - b : b - a;
        return (uint32_t)std::min(distance, 7 - distance);
    };
    const size_t box0 = slot0 / PLAN_SLOTS;
    const size_t box1 = slot1 / PLAN_SLOTS;
    slot0 %= PLAN_SLOTS;
    slot1 %= PLAN_SLOTS;
    return (uint32_t)(box0 > box1 ? box0 - box1 : box1 - box0) * 1300
        + steps(slot0 / PLAN_COLS, slot1 / PLAN_COLS) * 400
        + steps(slot0 % PLAN_COLS, slot1 % PLAN_COLS) * 400;
}


std::vector<BoxSwap> plan_box_swaps(std::vector<int32_t> ranks, size_t cursor){
    const std::vector<int32_t> wanted = sorted_box_ranks(ranks);
    std::vector<int32_t> current = ranks;

    //  A swap of two slots, of which "target" is right for good after it.
    struct Step{
        size_t target;
        size_t source;
    };
    std::vector<Step> steps;

    //  All that are in the wrong place, by what they have and what they have to get.
    std::map<std::pair<int32_t, int32_t>, std::vector<size_t>> misplaced;
    for (size_t c = 0; c < ranks.size(); c++){
        if (ranks[c] != wanted[c]){
            misplaced[{ranks[c], wanted[c]}].emplace_back(c);
        }
    }

    //  First those that can trade places: one swap puts two slots right. These
    //  are done before anything else can take one of the two away.
    for (auto& item : misplaced){
        const int32_t has = item.first.first;
        const int32_t gets = item.first.second;
        if (has > gets){
            continue;
        }
        auto iter = misplaced.find({gets, has});
        if (iter == misplaced.end()){
            continue;
        }
        std::vector<size_t>& sources = iter->second;
        std::vector<size_t> rest;
        for (size_t slot : item.second){
            if (sources.empty()){
                rest.emplace_back(slot);
                continue;
            }
            auto source = std::min_element(sources.begin(), sources.end(), [&](size_t a, size_t b){
                return box_travel_time(slot, a) < box_travel_time(slot, b);
            });
            steps.emplace_back(Step{std::min(slot, *source), std::max(slot, *source)});
            std::swap(ranks[slot], ranks[*source]);
            sources.erase(source);
        }
        item.second = std::move(rest);
    }

    //  Then the others from front to back. Each swap puts one slot right. If it
    //  can be chosen what goes to the other one, take what puts that right too, or
    //  what makes the next swap put two right.
    std::map<std::pair<int32_t, int32_t>, size_t> counts;
    for (const auto& item : misplaced){
        if (!item.second.empty()){
            counts[item.first] = item.second.size();
        }
    }
    auto change_count = [&](int32_t has, int32_t gets, bool add){
        if (has == gets){
            return;
        }
        size_t& count = counts[{has, gets}];
        count = add ? count + 1 : count - 1;
    };
    auto exists = [&](int32_t has, int32_t gets){
        auto iter = counts.find({has, gets});
        return iter != counts.end() && iter->second > 0;
    };
    for (size_t target = 0; target < ranks.size(); target++){
        if (ranks[target] == wanted[target]){
            continue;
        }
        size_t best = ranks.size();
        std::pair<int, uint32_t> best_cost;
        for (size_t source = target + 1; source < ranks.size(); source++){
            if (ranks[source] != wanted[target] || wanted[source] == ranks[source]){
                continue;
            }
            const int next = wanted[source] == ranks[target] ? 0
                : exists(wanted[source], ranks[target]) ? 1
                : 2;
            const std::pair<int, uint32_t> cost{next, box_travel_time(target, source)};
            if (best == ranks.size() || cost < best_cost){
                best = source;
                best_cost = cost;
            }
        }
        if (best == ranks.size()){
            //  Not possible: "wanted" has the same ranks as "ranks", and all before
            //  the target are right.
            break;
        }
        change_count(ranks[target], wanted[target], false);
        change_count(ranks[best], wanted[best], false);
        std::swap(ranks[target], ranks[best]);
        change_count(ranks[best], wanted[best], true);
        steps.emplace_back(Step{target, best});
    }

    //  The first ones share no slot with any other swap, so they can be done at
    //  any moment. The others stay in their own order, which is by target.
    std::stable_sort(steps.begin(), steps.end(), [](const Step& a, const Step& b){
        return a.target < b.target;
    });

    //  Which of the two is picked up: never an empty slot, and otherwise the one
    //  that is closest to the cursor.
    std::vector<BoxSwap> ret;
    for (const Step& step : steps){
        BoxSwap swap{step.source, step.target};
        if (current[swap.from] == BOX_RANK_EMPTY || (
            current[swap.to] != BOX_RANK_EMPTY &&
            box_travel_time(cursor, swap.to) < box_travel_time(cursor, swap.from)
        )){
            std::swap(swap.from, swap.to);
        }
        std::swap(current[swap.from], current[swap.to]);
        cursor = swap.to;
        ret.emplace_back(swap);
    }
    return ret;
}



namespace{

BoxSlot test_pokemon(
    uint16_t dex, PokemonTeraType tera_type = PokemonTeraType::NORMAL,
    std::string nature = "", uint8_t level = 1, bool shiny = false
){
    BoxSlot ret;
    ret.kind = BoxSlotKind::POKEMON;
    ret.pokemon.national_dex_number = dex;
    ret.pokemon.tera_type = tera_type;
    ret.pokemon.nature = std::move(nature);
    ret.pokemon.level = level;
    ret.pokemon.shiny = shiny;
    return ret;
}
BoxSlot test_slot(BoxSlotKind kind){
    BoxSlot ret;
    ret.kind = kind;
    return ret;
}
BoxSlot test_unread(uint16_t dex){
    BoxSlot ret = test_pokemon(dex);
    ret.unread.emplace_back("Nature");
    return ret;
}

std::string to_text(const std::vector<int32_t>& ranks){
    std::string ret;
    for (int32_t rank : ranks){
        ret += rank == BOX_RANK_STAYS ? "stays " : rank == BOX_RANK_EMPTY ? "- " : std::to_string(rank) + " ";
    }
    return ret;
}

class Test_BoxSortRanks : public UnitTest{
public:
    Test_BoxSortRanks(
        const std::string& name,
        std::vector<SortingRule> rules, std::vector<BoxSlot> slots,
        std::vector<int32_t> expected
    )
        : UnitTest("PokemonSV::BoxSortPlan - ranks: " + name)
        , m_rules(std::move(rules))
        , m_slots(std::move(slots))
        , m_expected(std::move(expected))
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<int32_t> ranks = rank_box_slots(m_slots, m_rules);
        if (ranks != m_expected){
            return "The ranks are " + to_text(ranks) + "but should be " + to_text(m_expected);
        }
        return true;
    }

private:
    const std::vector<SortingRule> m_rules;
    const std::vector<BoxSlot> m_slots;
    const std::vector<int32_t> m_expected;
};


class Test_BoxSameSlot : public UnitTest{
public:
    Test_BoxSameSlot(const std::string& name, BoxSlot expected, BoxSlot seen, bool same)
        : UnitTest("PokemonSV::BoxSortPlan - same slot: " + name)
        , m_expected(std::move(expected))
        , m_seen(std::move(seen))
        , m_same(same)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return can_be_same_slot(m_expected, m_seen) == m_same;
    }

private:
    const BoxSlot m_expected;
    const BoxSlot m_seen;
    const bool m_same;
};


//  Do the swaps and look at what comes out of it. Empty if all is well.
std::string check_box_swaps(const std::vector<int32_t>& ranks, size_t cursor, size_t* swaps){
    const std::vector<int32_t> wanted = sorted_box_ranks(ranks);
    size_t misplaced = 0;
    for (size_t c = 0; c < ranks.size(); c++){
        misplaced += ranks[c] != wanted[c] && wanted[c] != BOX_RANK_EMPTY ? 1 : 0;
    }

    std::vector<int32_t> current = ranks;
    const std::vector<BoxSwap> plan = plan_box_swaps(ranks, cursor);
    for (const BoxSwap& swap : plan){
        if (swap.from >= current.size() || swap.to >= current.size()){
            return "A swap is outside of the boxes.";
        }
        if (current[swap.from] == BOX_RANK_STAYS || current[swap.to] == BOX_RANK_STAYS){
            return "A swap moves something that has to stay.";
        }
        if (current[swap.from] == BOX_RANK_EMPTY){
            return "A swap picks up an empty slot.";
        }
        if (current[swap.from] == current[swap.to]){
            return "A swap of two that are equal.";
        }
        std::swap(current[swap.from], current[swap.to]);
        if (current[swap.from] != wanted[swap.from] && current[swap.to] != wanted[swap.to]){
            return "A swap that puts nothing right.";
        }
    }
    if (current != wanted){
        return "The result is " + to_text(current) + "but should be " + to_text(wanted);
    }
    if (plan.size() > misplaced){
        return "There are " + std::to_string(plan.size()) + " swaps for " + std::to_string(misplaced) + " slots.";
    }
    if (swaps != nullptr){
        *swaps = plan.size();
    }
    return "";
}

class Test_BoxSortSwaps : public UnitTest{
public:
    Test_BoxSortSwaps(const std::string& name, std::vector<int32_t> ranks, size_t expected_swaps)
        : UnitTest("PokemonSV::BoxSortPlan - swaps: " + name)
        , m_ranks(std::move(ranks))
        , m_expected_swaps(expected_swaps)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t swaps = 0;
        const std::string error = check_box_swaps(m_ranks, 0, &swaps);
        if (!error.empty()){
            return error;
        }
        if (swaps != m_expected_swaps){
            return "There are " + std::to_string(swaps) + " swaps but should be " + std::to_string(m_expected_swaps);
        }
        return true;
    }

private:
    const std::vector<int32_t> m_ranks;
    const size_t m_expected_swaps;
};

class Test_BoxSortPickUp : public UnitTest{
public:
    Test_BoxSortPickUp(const std::string& name, std::vector<int32_t> ranks, size_t cursor, BoxSwap expected)
        : UnitTest("PokemonSV::BoxSortPlan - pick up: " + name)
        , m_ranks(std::move(ranks))
        , m_cursor(cursor)
        , m_expected(expected)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<BoxSwap> plan = plan_box_swaps(m_ranks, m_cursor);
        return plan.size() == 1 && plan[0] == m_expected;
    }

private:
    const std::vector<int32_t> m_ranks;
    const size_t m_cursor;
    const BoxSwap m_expected;
};

//  Many made-up boxes, the same ones every time.
class Test_BoxSortManyBoxes : public UnitTest{
public:
    Test_BoxSortManyBoxes(size_t boxes, uint32_t kinds, size_t rounds)
        : UnitTest(
            "PokemonSV::BoxSortPlan - " + std::to_string(rounds) + " times " + std::to_string(boxes)
            + " boxes of " + std::to_string(kinds) + " kinds"
        )
        , m_boxes(boxes)
        , m_kinds(kinds)
        , m_rounds(rounds)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        uint32_t state = 12345;
        auto random = [&](uint32_t count){
            state = state * 1103515245 + 12345;
            return (state >> 16) % count;
        };
        for (size_t round = 0; round < m_rounds; round++){
            std::vector<int32_t> ranks;
            for (size_t c = 0; c < m_boxes * PLAN_SLOTS; c++){
                const uint32_t what = random(20);
                ranks.emplace_back(
                    what == 0 ? BOX_RANK_STAYS :
                    what < 6 ? BOX_RANK_EMPTY :
                    (int32_t)random(m_kinds)
                );
            }
            const std::string error = check_box_swaps(ranks, random((uint32_t)ranks.size()), nullptr);
            if (!error.empty()){
                return "Round " + std::to_string(round) + ": " + error;
            }
        }
        return true;
    }

private:
    const size_t m_boxes;
    const uint32_t m_kinds;
    const size_t m_rounds;
};

}


void add_tests_BoxSortPlan(UnitTestDatabase& database){
    using Rules = std::vector<SortingRule>;
    using Slots = std::vector<BoxSlot>;
    using Ranks = std::vector<int32_t>;
    const int32_t STAYS = BOX_RANK_STAYS;
    const int32_t EMPTY = BOX_RANK_EMPTY;

    const BoxSlot egg = test_slot(BoxSlotKind::EGG);
    const BoxSlot empty = test_slot(BoxSlotKind::EMPTY);
    const BoxSlot unknown = test_slot(BoxSlotKind::UNKNOWN);
    const SortingRule dex{SortingRuleType::NationalDexNo, false};

    database.add<Test_BoxSortRanks>(
        "dex number with duplicates", Rules{dex},
        Slots{test_pokemon(25), test_pokemon(1), test_pokemon(25), test_pokemon(906)}, Ranks{1, 0, 1, 2}
    );
    database.add<Test_BoxSortRanks>(
        "Tera type, then dex number", Rules{{SortingRuleType::Tera_Type, false}, dex},
        Slots{
            test_pokemon(1, PokemonTeraType::WATER), test_pokemon(2, PokemonTeraType::BUG),
            test_pokemon(1, PokemonTeraType::BUG), test_pokemon(1, PokemonTeraType::STELLAR),
        }, Ranks{3, 1, 0, 2}
    );
    database.add<Test_BoxSortRanks>(
        "Tera type from back to front, then nature", Rules{{SortingRuleType::Tera_Type, true}, {SortingRuleType::Nature, false}},
        Slots{
            test_pokemon(1, PokemonTeraType::BUG, "Timid"), test_pokemon(1, PokemonTeraType::WATER, "Timid"),
            test_pokemon(1, PokemonTeraType::WATER, "Bold"), test_pokemon(1, PokemonTeraType::BUG, "Timid"),
        }, Ranks{2, 1, 0, 2}
    );
    database.add<Test_BoxSortRanks>(
        "shiny first, then level", Rules{{SortingRuleType::Shiny, false}, {SortingRuleType::Level, true}},
        Slots{
            test_pokemon(1, PokemonTeraType::BUG, "", 100), test_pokemon(1, PokemonTeraType::BUG, "", 5, true),
            test_pokemon(1, PokemonTeraType::BUG, "", 50, true),
        }, Ranks{2, 1, 0}
    );
    {
        Slots slots{test_pokemon(1), test_pokemon(1), test_pokemon(1)};
        slots[0].pokemon.best_ivs = (uint8_t)3;
        slots[1].pokemon.best_ivs = (uint8_t)6;
        slots[2].pokemon.best_ivs = (uint8_t)0;
        database.add<Test_BoxSortRanks>("most Best IVs first", Rules{{SortingRuleType::Best_IVs, false}}, slots, Ranks{1, 0, 2});
    }
    database.add<Test_BoxSortRanks>(
        "eggs and empty slots at the end", Rules{dex},
        Slots{empty, egg, test_pokemon(4), empty, egg, test_pokemon(1)}, Ranks{EMPTY, 2, 1, EMPTY, 2, 0}
    );
    database.add<Test_BoxSortRanks>(
        "what was not read stays", Rules{dex},
        Slots{unknown, test_pokemon(4), test_unread(2), test_pokemon(1)}, Ranks{STAYS, 1, STAYS, 0}
    );
    database.add<Test_BoxSortRanks>(
        "a species that was not read goes last in its group", Rules{{SortingRuleType::Shiny, false}, dex},
        Slots{test_pokemon(0), test_pokemon(1000), test_pokemon(0, PokemonTeraType::BUG, "", 1, true)}, Ranks{2, 1, 0}
    );
    database.add<Test_BoxSortRanks>("nothing but eggs", Rules{dex}, Slots{egg, empty, egg}, Ranks{1, EMPTY, 1});

    const BoxSlot pikachu = test_pokemon(25, PokemonTeraType::ELECTRIC, "Timid", 12);
    database.add<Test_BoxSameSlot>("the same", pikachu, pikachu, true);
    database.add<Test_BoxSameSlot>("another level", pikachu, test_pokemon(25, PokemonTeraType::ELECTRIC, "Timid", 13), false);
    database.add<Test_BoxSameSlot>("a level that was not read", pikachu, test_pokemon(25, PokemonTeraType::ELECTRIC, "Timid", 0), true);
    database.add<Test_BoxSameSlot>("another Tera type", pikachu, test_pokemon(25, PokemonTeraType::WATER, "Timid", 12), false);
    database.add<Test_BoxSameSlot>("another nature", pikachu, test_pokemon(25, PokemonTeraType::ELECTRIC, "Bold", 12), false);
    database.add<Test_BoxSameSlot>("a nature that was not read", pikachu, test_pokemon(25, PokemonTeraType::ELECTRIC, "", 12), true);
    database.add<Test_BoxSameSlot>("another species", pikachu, test_pokemon(26, PokemonTeraType::ELECTRIC, "Timid", 12), false);
    database.add<Test_BoxSameSlot>("a shiny one", pikachu, test_pokemon(25, PokemonTeraType::ELECTRIC, "Timid", 12, true), false);
    {
        BoxSlot male = pikachu;
        male.pokemon.gender = StatsHuntGenderFilter::Male;
        BoxSlot female = pikachu;
        female.pokemon.gender = StatsHuntGenderFilter::Female;
        database.add<Test_BoxSameSlot>("another gender", male, female, false);
        database.add<Test_BoxSameSlot>("a gender that was not seen", male, pikachu, true);
    }
    database.add<Test_BoxSameSlot>("an empty slot", pikachu, empty, false);
    database.add<Test_BoxSameSlot>("two eggs", egg, egg, true);
    database.add<Test_BoxSameSlot>("not clear what it is", unknown, unknown, false);

    database.add<Test_BoxSortSwaps>("nothing", Ranks{}, 0);
    database.add<Test_BoxSortSwaps>("only empty slots", Ranks{EMPTY, EMPTY, EMPTY}, 0);
    database.add<Test_BoxSortSwaps>("already sorted", Ranks{0, 0, 1, 2, 2, EMPTY}, 0);
    database.add<Test_BoxSortSwaps>("two that trade places", Ranks{1, 0}, 1);
    database.add<Test_BoxSortSwaps>("a circle of three", Ranks{1, 2, 0}, 2);
    database.add<Test_BoxSortSwaps>("four in reverse", Ranks{3, 2, 1, 0}, 2);
    database.add<Test_BoxSortSwaps>("duplicates that can trade places", Ranks{1, 2, 0, 0, 1}, 3);
    //  Taking the first one that fits, from front to back, would need 3.
    database.add<Test_BoxSortSwaps>("two pairs among duplicates", Ranks{2, 1, 0, 0}, 2);
    database.add<Test_BoxSortSwaps>("a gap", Ranks{0, EMPTY, 1, EMPTY}, 1);
    database.add<Test_BoxSortSwaps>("the last one fills the first gap", Ranks{EMPTY, 0, 0, 0}, 1);
    database.add<Test_BoxSortSwaps>("around one that stays", Ranks{1, STAYS, 0, EMPTY}, 1);
    database.add<Test_BoxSortSwaps>("nothing to do around one that stays", Ranks{0, STAYS, 1, STAYS, EMPTY}, 0);

    database.add<Test_BoxSortPickUp>("the closest one", Ranks{1, 0}, (size_t)0, BoxSwap{0, 1});
    database.add<Test_BoxSortPickUp>("the closest one, from the other side", Ranks{1, 0}, (size_t)1, BoxSwap{1, 0});
    database.add<Test_BoxSortPickUp>("never an empty slot", Ranks{EMPTY, 0}, (size_t)0, BoxSwap{1, 0});

    database.add<Test_BoxSortManyBoxes>((size_t)1, (uint32_t)4, (size_t)300);
    database.add<Test_BoxSortManyBoxes>((size_t)3, (uint32_t)40, (size_t)100);
    database.add<Test_BoxSortManyBoxes>((size_t)32, (uint32_t)19, (size_t)2);
    database.add<Test_BoxSortManyBoxes>((size_t)32, (uint32_t)900, (size_t)2);
}


}
}
}
