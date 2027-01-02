/*  Pokemon Trade Planner
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon_TradePlanner.h"

namespace PokemonAutomation{
namespace Pokemon{
namespace TradePlanner{

using TradeGuide::Evolution;
using TradeGuide::Game;
using TradeGuide::Save;
using TradeGuide::Why;


std::string reason(const Game& game, const std::string& slug, Why why){
    switch (why){
    case Why::EVOLUTION:{
        std::string into;
        std::string item;
        for (const Evolution& evolution : TradeGuide::evolutions_of(game, slug)){
            into += (into.empty() ? "" : " or ") + evolution.to;
            item = evolution.item;
        }
        if (into.empty()){
            return "the other save has none";   //  a Gengar, say
        }
        return "evolves into " + into + (item.empty() ? "" : " if it holds its item");
    }
    case Why::OTHER_VERSION:
        return "only this version has it";
    case Why::CHOICE:
        return "a save gets only one of these";
    case Why::NO_TRADE:
        break;
    }
    return "goes along";
}


Plan plan(
    const Game& game,
    const std::array<Offers, 2>& offers,
    std::array<Save, 2> saves,
    const Rules& rules
){
    Plan ret;

    //  What stands there, its save has.
    for (size_t side = 0; side < 2; side++){
        for (const Offer& offer : offers[side]){
            if (offer.there && !offer.slug.empty()){
                saves[side].have.insert(offer.slug);
            }
        }
        saves[side].have.insert(saves[side].hold.begin(), saves[side].hold.end());
    }
    auto misses = [&](size_t side, const std::string& slug){
        return saves[side].have.find(slug) == saves[side].have.end();
    };

    struct Wanted{
        int slot;
        Why why;
    };
    std::array<std::vector<Wanted>, 2> wanted;
    for (size_t side = 0; side < 2; side++){
        for (size_t slot = 0; slot < offers[side].size(); slot++){
            const Offer& offer = offers[side][slot];
            if (!offer.there || offer.slug.empty()){
                continue;
            }

            bool needs_item = false;
            bool evolves = false;
            std::vector<std::string> into;
            for (const Evolution& evolution : TradeGuide::evolutions_of(game, offer.slug)){
                //  (Those that need a certain partner are in no game with a program.)
                if (!evolution.partner.empty() || (!misses(0, evolution.to) && !misses(1, evolution.to))){
                    continue;
                }
                if (!evolution.item.empty() && !rules.with_items){
                    needs_item = true;
                    continue;
                }
                evolves = true;
                into.emplace_back(evolution.to);
            }

            Why why = Why::NO_TRADE;
            if (evolves){
                why = Why::EVOLUTION;
            }else if (misses(1 - side, offer.slug)){
                //  (EVOLUTION here: an evolved one, such as a Gengar, goes to be seen.)
                why = TradeGuide::why_trade(game, saves[1 - side].version, offer.slug);
            }
            if (why == Why::NO_TRADE){
                if (needs_item){
                    ret.stays.emplace_back(Plan::Stays{(int)side, (int)slot, offer.slug + " evolves only while it holds its item"});
                }
                continue;
            }
            if (rules.allowed && !rules.allowed(offer.slug)){
                ret.stays.emplace_back(Plan::Stays{(int)side, (int)slot, offer.slug + " cannot be traded between these games yet"});
                continue;
            }
            wanted[side].emplace_back(Wanted{(int)slot, why});

            //  One of a kind is enough.
            saves[1 - side].have.insert(offer.slug);
            if (into.size() == 1){
                saves[0].have.insert(into[0]);
                saves[1].have.insert(into[0]);
            }
        }
    }

    //  Who goes along with the other side's: the best one that is not wanted
    //  itself, the last of those. Is everyone wanted, then one of them goes
    //  twice.
    std::array<int, 2> companion{-1, -1};
    for (size_t side = 0; side < 2; side++){
        int best = 0;
        for (size_t slot = 0; slot < offers[side].size(); slot++){
            const Offer& offer = offers[side][slot];
            if (!offer.there || (rules.allowed && !offer.slug.empty() && !rules.allowed(offer.slug))){
                continue;
            }
            int score = rules.goes_along ? rules.goes_along(offer.slug) : 1;
            const bool is_wanted = std::any_of(wanted[side].begin(), wanted[side].end(), [&](const Wanted& item){
                return item.slot == (int)slot;
            });
            if (score <= 0){
                continue;
            }
            score = is_wanted ? 1 : score + 1;
            if (score >= best){
                best = score;
                companion[side] = (int)slot;
            }
        }
    }

    for (size_t c = 0; c < wanted[0].size() || c < wanted[1].size(); c++){
        Exchange exchange;
        for (size_t side = 0; side < 2; side++){
            if (c < wanted[side].size()){
                exchange.slot[side] = wanted[side][c].slot;
                exchange.why[side] = wanted[side][c].why;
            }else{
                exchange.slot[side] = companion[side];
            }
        }
        if (exchange.slot[0] < 0 || exchange.slot[1] < 0){
            //  The other side has nothing that can go along.
            for (size_t side = 0; side < 2; side++){
                for (size_t d = c; d < wanted[side].size(); d++){
                    ret.stays.emplace_back(Plan::Stays{
                        (int)side, wanted[side][d].slot, "the other console has nothing to trade for it"
                    });
                }
            }
            break;
        }
        ret.exchanges.emplace_back(exchange);
    }
    return ret;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

Offers offers(const std::vector<std::string>& slugs){
    Offers ret;
    for (const std::string& slug : slugs){
        ret.emplace_back(Offer{slug != "-", slug == "?" || slug == "-" ? "" : slug});
    }
    return ret;
}

class Test_TradePlanner : public UnitTest{
public:
    Test_TradePlanner()
        : UnitTest("Pokemon::TradePlanner - what two consoles trade")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const Game* game = TradeGuide::find_game("PokemonFRLG");
        if (game == nullptr){
            return "FireRed and LeafGreen are not there.";
        }
        using Exchanges = std::vector<Exchange>;
        const Why NO = Why::NO_TRADE;
        const Why VERSION = Why::OTHER_VERSION;
        const Why EVOLUTION = Why::EVOLUTION;
        const Why CHOICE = Why::CHOICE;
        Rules rules;

        //  Nothing is known of the saves: all that can be useful goes.
        Plan result = plan(*game, {offers({"kadabra", "pidgey", "ekans"}), offers({"vulpix", "?", "rattata"})}, {}, rules);
        if (result.exchanges != Exchanges{{{0, 0}, {EVOLUTION, VERSION}}, {{2, 2}, {VERSION, NO}}}){
            return "Two and one that are wanted were planned wrong.";
        }

        //  The other save has them already, or can catch them itself.
        result = plan(*game, {offers({"kadabra", "pidgey", "ekans"}), offers({"vulpix", "?", "rattata"})}, {
            Save{"firered", {"alakazam", "vulpix"}, {}}, Save{"firered", {"alakazam"}, {}}
        }, rules);
        if (!result.exchanges.empty()){
            return "What the other save has or can catch is no reason to trade.";
        }
        //  Only one of them has the Alakazam: the Kadabra still goes.
        result = plan(*game, {offers({"kadabra", "pidgey"}), offers({"rattata"})}, {
            Save{"firered", {"alakazam"}, {}}, Save{"leafgreen", {}, {}}
        }, rules);
        if (result.exchanges != Exchanges{{{0, 0}, {EVOLUTION, NO}}}){
            return "The other save gets its Alakazam too.";
        }

        //  One of a kind is enough, and a starter is one of three.
        result = plan(*game, {offers({"charmander", "ekans", "ekans"}), offers({"pidgey", "charmander"})}, {
            Save{"firered", {}, {}}, Save{"leafgreen", {}, {}}
        }, rules);
        if (result.exchanges != Exchanges{{{1, 1}, {VERSION, NO}}}){
            return "Two of a kind were planned wrong.";
        }
        result = plan(*game, {offers({"charmander"}), offers({"pidgey", "squirtle"})}, {}, rules);
        if (result.exchanges != Exchanges{{{0, 1}, {CHOICE, CHOICE}}}){
            return "Two starters were planned wrong.";
        }

        //  With an item only when asked. (In the same version, or Onix has
        //  nothing else to go for.)
        const std::array<Offers, 2> onix{offers({"onix", "pidgey"}), offers({"rattata"})};
        result = plan(*game, onix, {}, rules);
        if (!result.exchanges.empty() || result.stays.size() != 1 || result.stays[0].slot != 0){
            return "Onix evolves only with its item.";
        }
        rules.with_items = true;
        if (plan(*game, onix, {}, rules).exchanges != Exchanges{{{0, 0}, {EVOLUTION, NO}}}){
            return "Onix with its item was planned wrong.";
        }
        //  Clamperl can become two.
        result = plan(*game, {offers({"clamperl", "clamperl"}), offers({"rattata"})}, {}, rules);
        if (result.exchanges.size() != 2){
            return "Two Clamperl were planned wrong.";
        }

        //  What the games refuse stays, and does not go along either.
        rules.allowed = [](const std::string& slug){ return slug != "murkrow" && slug != "togepi"; };
        result = plan(*game, {offers({"murkrow", "ekans"}), offers({"pidgey", "togepi"})}, {}, rules);
        if (result.exchanges != Exchanges{{{1, 0}, {VERSION, NO}}} || result.stays.size() != 1){
            return "What the games refuse was planned wrong.";
        }

        //  The best one goes along. With everyone wanted, one goes twice.
        rules = Rules();
        rules.goes_along = [](const std::string& slug){ return slug.empty() ? 1 : slug == "pidgey" ? 3 : 2; };
        result = plan(*game, {offers({"ekans"}), offers({"rattata", "pidgey", "?"})}, {}, rules);
        if (result.exchanges != Exchanges{{{0, 1}, {VERSION, NO}}}){
            return "The wrong one goes along.";
        }
        result = plan(*game, {offers({"ekans", "oddish"}), offers({"vulpix", "-"})}, {}, rules);
        if (result.exchanges != Exchanges{{{0, 0}, {VERSION, VERSION}}, {{1, 0}, {VERSION, NO}}}){
            return "With everyone wanted, one goes twice.";
        }
        result = plan(*game, {offers({"ekans"}), offers({"-", "-"})}, {}, rules);
        if (!result.exchanges.empty() || result.stays.size() != 1){
            return "There is nothing to trade with an empty party.";
        }
        return true;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_TradePlanner>();
}


}
}
}
