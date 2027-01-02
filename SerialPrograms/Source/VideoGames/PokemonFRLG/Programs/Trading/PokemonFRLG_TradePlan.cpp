/*  Pokemon FRLG Trade Plan
 *
 *  AIPlaysAll's own.
 *
 */

#include <map>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Pokemon/Pokemon_TradePlanner.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "PokemonFRLG_TradePlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace TradePlan{


TradeEvolution trade_evolution(const std::string& slug){
    static const std::map<std::string, TradeEvolution> EVOLUTIONS{
        {"kadabra",     TradeEvolution::ALWAYS},
        {"machoke",     TradeEvolution::ALWAYS},
        {"graveler",    TradeEvolution::ALWAYS},
        {"haunter",     TradeEvolution::ALWAYS},
        {"poliwhirl",   TradeEvolution::WITH_ITEM},     //  King's Rock
        {"slowpoke",    TradeEvolution::WITH_ITEM},     //  King's Rock
        {"onix",        TradeEvolution::WITH_ITEM},     //  Metal Coat
        {"scyther",     TradeEvolution::WITH_ITEM},     //  Metal Coat
        {"seadra",      TradeEvolution::WITH_ITEM},     //  Dragon Scale
        {"porygon",     TradeEvolution::WITH_ITEM},     //  Up-Grade
        {"clamperl",    TradeEvolution::WITH_ITEM},     //  Deep Sea Tooth, Deep Sea Scale
    };
    auto iter = EVOLUTIONS.find(slug);
    return iter == EVOLUTIONS.end() ? TradeEvolution::NONE : iter->second;
}


namespace{

//  The first 151. (Mew goes only with an event of its own.)
bool is_from_kanto(const std::string& slug){
    const size_t KANTO_WITHOUT_MEW = 150;
    const std::vector<std::string>& slugs = Pokemon::NATIONAL_DEX_SLUGS();
    for (size_t c = 0; c < KANTO_WITHOUT_MEW && c < slugs.size(); c++){
        if (slugs[c] == slug){
            return true;
        }
    }
    return false;
}

//  How well a Pokemon can go along with one that evolves. A game refuses one
//  that is not from Kanto while the other one has no National Dex. A name
//  that is not a species' is a nickname, or an Egg, which is refused too.
int fit_to_go_along(const std::string& slug){
    if (trade_evolution(slug) != TradeEvolution::NONE){
        return 1;
    }
    if (slug.empty()){
        return 3;
    }
    return is_from_kanto(slug) ? 4 : 2;
}

}


int members(const Party& party){
    int count = 0;
    for (const Member& member : party){
        count += member.there ? 1 : 0;
    }
    return count;
}

std::vector<Pair> plan_evolutions(const Party& party0, const Party& party1, bool with_items){
    const Party* parties[2] = {&party0, &party1};
    std::vector<int> evolving[2];
    int companion[2] = {-1, -1};
    for (int side = 0; side < 2; side++){
        int score = 0;
        for (int slot = 0; slot < PARTY_SIZE; slot++){
            const Member& member = (*parties[side])[(size_t)slot];
            if (!member.there){
                continue;
            }
            const TradeEvolution evolution = trade_evolution(member.slug);
            if (evolution == TradeEvolution::ALWAYS || (with_items && evolution == TradeEvolution::WITH_ITEM)){
                evolving[side].push_back(slot);
            }
            //  Who goes along with the other side's: the last one of those
            //  that do it best.
            const int fit = fit_to_go_along(member.slug);
            if (fit >= score){
                score = fit;
                companion[side] = slot;
            }
        }
    }

    std::vector<Pair> plan;
    for (size_t c = 0; c < evolving[0].size() || c < evolving[1].size(); c++){
        Pair pair;
        for (int side = 0; side < 2; side++){
            pair.evolves[side] = c < evolving[side].size();
            pair.slot[side] = pair.evolves[side] ? evolving[side][c] : companion[side];
        }
        if (pair.slot[0] < 0 || pair.slot[1] < 0){
            return {};      //  one of them has no Pokemon
        }
        plan.push_back(pair);
    }
    return plan;
}

PokedexPlan plan_pokedex(
    const Party& party0, const Party& party1,
    const std::array<Pokemon::TradeGuide::Save, 2>& saves,
    bool with_items, bool national_dex
){
    namespace TradePlanner = Pokemon::TradePlanner;
    PokedexPlan ret;
    const Pokemon::TradeGuide::Game* game = Pokemon::TradeGuide::find_game("PokemonFRLG");
    if (game == nullptr){
        return ret;
    }

    std::array<TradePlanner::Offers, 2> offers;
    const Party* parties[2] = {&party0, &party1};
    for (size_t side = 0; side < 2; side++){
        for (const Member& member : *parties[side]){
            offers[side].emplace_back(TradePlanner::Offer{member.there, member.slug});
        }
    }
    TradePlanner::Rules rules;
    rules.with_items = with_items;
    rules.goes_along = fit_to_go_along;
    if (!national_dex){
        rules.allowed = is_from_kanto;
    }

    auto place = [](int side, int slot){
        return "Console " + std::to_string(side) + ", slot " + std::to_string(slot + 1);
    };
    const TradePlanner::Plan plan = TradePlanner::plan(*game, offers, saves, rules);
    for (const TradePlanner::Exchange& exchange : plan.exchanges){
        Pair pair;
        for (size_t side = 0; side < 2; side++){
            const std::string& slug = offers[side][(size_t)exchange.slot[side]].slug;
            pair.slot[side] = exchange.slot[side];
            pair.evolves[side] = exchange.why[side] == Pokemon::TradeGuide::Why::EVOLUTION &&
                trade_evolution(slug) != TradeEvolution::NONE;
            if (exchange.why[side] != Pokemon::TradeGuide::Why::NO_TRADE){
                ret.lines.emplace_back(
                    place((int)side, exchange.slot[side]) + " goes: " + slug + ", " +
                    TradePlanner::reason(*game, slug, exchange.why[side]) + "."
                );
            }
        }
        ret.pairs.emplace_back(pair);
    }
    for (const TradePlanner::Plan::Stays& stays : plan.stays){
        ret.lines.emplace_back(place(stays.side, stays.slot) + " stays: " + stays.why + ".");
    }
    return ret;
}

std::vector<Pair> plan_slots(
    const Party& party0, const Party& party1,
    const std::array<bool, PARTY_SIZE>& ticked,
    std::vector<int>& left_out
){
    std::vector<Pair> plan;
    for (int slot = 0; slot < PARTY_SIZE; slot++){
        if (!ticked[(size_t)slot]){
            continue;
        }
        if (!party0[(size_t)slot].there || !party1[(size_t)slot].there){
            left_out.push_back(slot);
            continue;
        }
        Pair pair;
        pair.slot[0] = pair.slot[1] = slot;
        plan.push_back(pair);
    }
    return plan;
}


Move next_move(int cursor, int target){
    if (cursor == target || cursor < 0){
        return Move::NONE;
    }
    if (target == CANCEL){
        //  Through the first row to the friend's second Pokemon, and up.
        if (cursor < PARTY_SIZE || cursor % 2 == 0){
            return Move::RIGHT;
        }
        return Move::UP;
    }
    if (cursor == CANCEL){
        return Move::UP;
    }
    if (cursor >= PARTY_SIZE){
        return Move::LEFT;
    }
    //  First to the left column, where every row that has a Pokemon has
    //  one, then to the row, then to the right one.
    if (cursor % 2 == 1 && target % 2 == 0){
        return Move::LEFT;
    }
    const int row = cursor / 2;
    const int target_row = target / 2;
    if (row != target_row){
        return row < target_row ? Move::DOWN : Move::UP;
    }
    return Move::RIGHT;
}


CornerAct CornerTalk::next(CornerLook look){
    quiet = look == last ? quiet + 1 : 1;
    last = look;
    switch (look){
    case CornerLook::TRADE_SCREEN:
        return CornerAct::TRADE_SCREEN;
    case CornerLook::ROLE_MENU:
        return quiet >= 2 ? CornerAct::ROLE_MENU : CornerAct::WAIT;
    case CornerLook::NO:
        return quiet >= 2 ? CornerAct::OTHER_SAVE : CornerAct::WAIT;
    case CornerLook::TEXT_ARROW:
        return CornerAct::PRESS_A;
    case CornerLook::ROOM_MENU:
    case CornerLook::YES:
        //  The second look: a menu takes no button in its first moment.
        return quiet % 2 == 0 ? CornerAct::PRESS_A : CornerAct::WAIT;
    case CornerLook::TEXT:
        //  Still printing, saving, or the last page of a talk that waits
        //  for a button without showing it.
        return quiet % 4 == 0 ? CornerAct::PRESS_A : CornerAct::WAIT;
    case CornerLook::NOTHING:
        if (quiet % 6 != 3){
            return CornerAct::WAIT;
        }
        if (talks >= 4){
            return CornerAct::GIVE_UP;
        }
        talks++;
        return CornerAct::PRESS_A;
    }
    return CornerAct::WAIT;
}


MoveQuestion::Answer MoveQuestion::next(bool asked){
    if (!asked){
        looks = 0;
        if (pressed){
            pressed = false;
            answered++;
        }
        return Answer::NONE;
    }
    looks++;
    if (looks % 6 != 2){
        return Answer::NONE;
    }
    pressed = true;
    return answered % 2 == 0 ? Answer::PRESS_B : Answer::PRESS_A;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

Party party(const std::vector<std::string>& slugs){
    Party ret;
    for (size_t c = 0; c < slugs.size(); c++){
        ret[c].there = true;
        ret[c].slug = slugs[c] == "?" ? "" : slugs[c];
    }
    return ret;
}
Pair pair(int slot1, int slot2, bool evolves1, bool evolves2){
    Pair ret;
    ret.slot[0] = slot1;
    ret.slot[1] = slot2;
    ret.evolves[0] = evolves1;
    ret.evolves[1] = evolves2;
    return ret;
}

class Test_TradePlan : public UnitTest{
public:
    Test_TradePlan()
        : UnitTest("PokemonFRLG::TradePlan - what to trade")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Two on one side, one on the other: the last one of the second
        //  side that does not evolve goes along.
        std::vector<Pair> plan = plan_evolutions(
            party({"kadabra", "pikachu", "haunter"}),
            party({"?", "vulpix", "machoke", "sandshrew", "?"}), false
        );
        if (plan != std::vector<Pair>{pair(0, 2, true, true), pair(2, 3, true, false)}){
            return "Two and one that evolve were planned wrong.";
        }
        //  Everybody evolves: one that was traded (and came back) goes along.
        plan = plan_evolutions(party({"kadabra", "graveler"}), party({"machoke", "haunter"}), false);
        if (plan != std::vector<Pair>{pair(0, 0, true, true), pair(1, 1, true, true)}){
            return "Four that evolve were planned wrong.";
        }
        plan = plan_evolutions(party({"kadabra", "graveler", "haunter"}), party({"machoke", "haunter"}), false);
        if (plan.size() != 3 || plan[2] != pair(2, 1, true, false)){
            return "The fifth that evolves was planned wrong.";
        }
        //  One from Kanto goes along before one from elsewhere, or a nickname.
        plan = plan_evolutions(party({"pikachu", "?", "togepi", "mew"}), party({"kadabra", "pidgey"}), false);
        if (plan != std::vector<Pair>{pair(0, 0, false, true)}){
            return "The one that goes along can be refused by the game.";
        }
        //  Those with an item only when asked.
        plan = plan_evolutions(party({"onix", "pidgey"}), party({"rattata", "?"}), false);
        if (!plan.empty()){
            return "Onix evolves only with its item.";
        }
        plan = plan_evolutions(party({"onix", "pidgey"}), party({"rattata", "?"}), true);
        if (plan != std::vector<Pair>{pair(0, 0, true, false)}){
            return "Onix with its item was planned wrong.";
        }
        if (!plan_evolutions(party({"kadabra"}), party({}), true).empty()){
            return "There is nothing to trade with an empty party.";
        }

        std::vector<int> left_out;
        plan = plan_slots(
            party({"abra", "?", "ekans"}), party({"abra", "vulpix"}),
            {true, false, true, false, false, true}, left_out
        );
        if (plan != std::vector<Pair>{pair(0, 0, false, false)} || left_out != std::vector<int>{2, 5}){
            return "The ticked slots were planned wrong.";
        }

        //  For the Pokedex: the other version's, and what evolves. Murkrow
        //  waits for the National Dex, and so does the one that goes along.
        const Party fire = party({"ekans", "haunter", "murkrow", "pidgey"});
        const Party leaf = party({"togepi", "vulpix", "rattata", "?"});
        PokedexPlan pokedex = plan_pokedex(fire, leaf, {}, false, false);
        if (pokedex.pairs != std::vector<Pair>{pair(0, 1, false, false), pair(1, 2, true, false)} || pokedex.lines.size() != 4){
            return "Without the National Dex the Pokedex was planned wrong.";
        }
        pokedex = plan_pokedex(fire, leaf, {}, false, true);
        if (pokedex.pairs.size() != 3 || pokedex.pairs[2] != pair(2, 2, false, false)){
            return "With the National Dex the Pokedex was planned wrong.";
        }
        pokedex = plan_pokedex(fire, leaf, {
            Pokemon::TradeGuide::Save{"firered", {"vulpix", "gengar"}, {}},
            Pokemon::TradeGuide::Save{"leafgreen", {"ekans", "gengar"}, {}}
        }, false, false);
        if (!pokedex.pairs.empty()){
            return "What both have already was planned.";
        }
        return true;
    }
};


//  The game's own table: where the cursor goes, the first one that is there.
const int DESTINATIONS[13][4][6] = {
    //  UP                      DOWN                    LEFT                    RIGHT
    {{ 4, 2, 12, 12, 0, 0}, { 2, 4, 12, 12, 0, 0}, { 7, 6, 1, 0, 0, 0}, { 1, 6, 7, 0, 0, 0}},
    {{ 5, 3, 12, 12, 0, 0}, { 3, 5, 12, 12, 0, 0}, { 0, 7, 6, 1, 0, 0}, { 6, 7, 0, 1, 0, 0}},
    {{ 0, 0, 0, 0, 0, 0}, { 4, 0, 0, 0, 0, 0}, { 9, 8, 7, 6, 0, 0}, { 3, 1, 0, 0, 0, 0}},
    {{ 1, 1, 1, 1, 0, 0}, { 5, 1, 1, 1, 0, 0}, { 2, 9, 8, 7, 0, 0}, { 8, 9, 6, 6, 0, 0}},
    {{ 2, 2, 2, 2, 0, 0}, { 0, 0, 0, 0, 0, 0}, {11, 10, 9, 8, 7, 6}, { 5, 3, 1, 0, 0, 0}},
    {{ 3, 3, 3, 3, 0, 0}, { 1, 1, 1, 1, 0, 0}, { 4, 4, 4, 4, 0, 0}, {10, 8, 6, 0, 0, 0}},
    {{10, 8, 12, 0, 0, 0}, { 8, 10, 12, 0, 0, 0}, { 1, 0, 0, 0, 0, 0}, { 7, 0, 1, 0, 0, 0}},
    {{12, 0, 0, 0, 0, 0}, { 9, 12, 0, 0, 0, 0}, { 6, 0, 0, 0, 0, 0}, { 0, 0, 0, 0, 0, 0}},
    {{ 6, 0, 0, 0, 0, 0}, {10, 6, 0, 0, 0, 0}, { 3, 2, 1, 0, 0, 0}, { 9, 7, 0, 0, 0, 0}},
    {{ 7, 0, 0, 0, 0, 0}, {11, 12, 0, 0, 0, 0}, { 8, 0, 0, 0, 0, 0}, { 2, 1, 0, 0, 0, 0}},
    {{ 8, 0, 0, 0, 0, 0}, { 6, 0, 0, 0, 0, 0}, { 5, 4, 3, 2, 1, 0}, {11, 9, 7, 0, 0, 0}},
    {{ 9, 0, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0}, {10, 0, 0, 0, 0, 0}, { 4, 2, 0, 0, 0, 0}},
    {{11, 9, 7, 6, 0, 0}, { 7, 6, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0}},
};

class Test_TradeCursor : public UnitTest{
public:
    Test_TradeCursor()
        : UnitTest("PokemonFRLG::TradePlan - the cursor")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (int own = 2; own <= PARTY_SIZE; own++){
            for (int other = 2; other <= PARTY_SIZE; other++){
                auto there = [&](int slot){
                    return slot == CANCEL || (slot < PARTY_SIZE ? slot < own : slot - PARTY_SIZE < other);
                };
                for (int start = 0; start <= CANCEL; start++){
                    for (int target = 0; target <= CANCEL; target++){
                        if (!there(start) || !there(target) || (target >= PARTY_SIZE && target != CANCEL)){
                            continue;
                        }
                        int cursor = start;
                        int moves = 0;
                        while (cursor != target && moves < 12){
                            const Move move = next_move(cursor, target);
                            if (move == Move::NONE){
                                break;
                            }
                            for (int next : DESTINATIONS[cursor][(int)move - (int)Move::UP]){
                                if (there(next)){
                                    cursor = next;
                                    break;
                                }
                            }
                            moves++;
                        }
                        if (cursor != target){
                            return "From " + std::to_string(start) + " to " + std::to_string(target) +
                                " with " + std::to_string(own) + " and " + std::to_string(other) +
                                " Pokemon, the cursor ends at " + std::to_string(cursor);
                        }
                    }
                }
            }
        }
        return true;
    }
};


class Test_CornerTalk : public UnitTest{
public:
    Test_CornerTalk()
        : UnitTest("PokemonFRLG::TradePlan - the DIRECT CORNER")
    {}

    //  Her talk, a page each: what is on the screen until A is pressed (a
    //  page of text without the arrow goes on by itself after "looks").
    struct Page{
        CornerLook look;
        int looks;
    };
    static CornerAct run_talk(const std::vector<Page>& pages, int& presses, int max_looks){
        CornerTalk talk;
        size_t page = 0;
        int seen = 0;
        presses = 0;
        for (int c = 0; c < max_looks; c++){
            const CornerAct act = talk.next(pages[page].look);
            seen++;
            if (act == CornerAct::PRESS_A){
                presses++;
            }else if (act != CornerAct::WAIT){
                return act;
            }
            const bool timed = pages[page].looks > 0;
            if ((timed ? seen >= pages[page].looks : act == CornerAct::PRESS_A) && page + 1 < pages.size()){
                page++;
                seen = 0;
            }
        }
        return CornerAct::WAIT;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<Page> start{
            {CornerLook::NOTHING, 0}, {CornerLook::TEXT, 2}, {CornerLook::TEXT_ARROW, 0}, {CornerLook::TEXT, 3},
            {CornerLook::ROOM_MENU, 0}, {CornerLook::TEXT, 2}, {CornerLook::YES, 0},
            {CornerLook::TEXT, 1}, {CornerLook::YES, 0},
        };
        int presses = 0;

        std::vector<Page> pages = start;
        pages.insert(pages.end(), {
            {CornerLook::TEXT, 1}, {CornerLook::YES, 0}, {CornerLook::TEXT, 12},
            {CornerLook::TEXT_ARROW, 0}, {CornerLook::TEXT, 2}, {CornerLook::ROLE_MENU, 0},
        });
        if (run_talk(pages, presses, 200) != CornerAct::ROLE_MENU){
            return "The talk did not reach JOIN GROUP / BECOME LEADER.";
        }

        pages = start;
        pages.insert(pages.end(), {{CornerLook::TEXT, 1}, {CornerLook::NO, 0}});
        if (run_talk(pages, presses, 200) != CornerAct::OTHER_SAVE){
            return "The save of another game was not left alone.";
        }

        //  Nobody there, or she turns the player away every time.
        pages = {{CornerLook::NOTHING, 0}};
        if (run_talk(pages, presses, 200) != CornerAct::GIVE_UP || presses != 4){
            return "The talk with nobody did not end.";
        }
        pages = {{CornerLook::TRADE_SCREEN, 0}};
        if (run_talk(pages, presses, 5) != CornerAct::TRADE_SCREEN || presses != 0){
            return "The trade screen was not seen at once.";
        }
        return true;
    }
};

class Test_MoveQuestion : public UnitTest{
public:
    Test_MoveQuestion()
        : UnitTest("PokemonFRLG::TradePlan - a move to learn")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Answer = MoveQuestion::Answer;
        MoveQuestion question;
        std::vector<Answer> answers;
        auto look = [&](bool asked, int times){
            for (int c = 0; c < times; c++){
                const Answer answer = question.next(asked);
                if (answer != Answer::NONE){
                    answers.push_back(answer);
                }
            }
        };
        //  A look that missed the box before anything was pressed is not a
        //  new question; a lost B is pressed again.
        look(false, 10);
        look(true, 1);
        look(false, 1);
        look(true, 9);
        look(false, 2);
        look(true, 3);
        look(false, 20);
        if (answers != std::vector<Answer>{Answer::PRESS_B, Answer::PRESS_B, Answer::PRESS_A}){
            return "The questions about a move were answered wrong.";
        }
        return true;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_MoveQuestion>();
    database.add<Test_TradePlan>();
    database.add<Test_TradeCursor>();
    database.add<Test_CornerTalk>();
}


}
}
}
}
