/*  Professor Oak Challenge Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Professor Oak Challenge without a console: the species of each part and
 *  where they come from, what it does next, the table and its way into the
 *  settings and back, and the whole challenge from the first Poke Ball to
 *  Misty, played on a pretend game. That one keeps the place, the party, the
 *  boxes, the bag, the money, the experience and the last save, and complains
 *  about everything that the real game would not do.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDexCollection.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRescue.h"
#include "PokemonFRLG_OakChallenge.h"
#include "PokemonFRLG_OakChallengeSession.h"
#include "PokemonFRLG_OakChallenge_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  The first thing that is wrong. Empty: nothing.
class Checks{
public:
    void operator()(bool good, const std::string& what){
        if (!good && m_failed.empty()){
            m_failed = what;
        }
    }
    void same(int64_t is, int64_t should, const std::string& what){
        (*this)(is == should, what + ": " + std::to_string(is) + ", not " + std::to_string(should));
    }
    void same(const std::string& is, const std::string& should, const std::string& what){
        (*this)(is == should, what + ": \"" + is + "\", not \"" + should + "\"");
    }
    UnitTestResult result() const{
        return m_failed.empty() ? UnitTestResult(true) : UnitTestResult(m_failed);
    }
private:
    std::string m_failed;
};

const OakPart& brock(){
    return oak_challenge_parts()[0];
}
const OakPart& misty(){
    return oak_challenge_parts()[1];
}
//  Of any part. (The starters are the same in all of them.)
const OakLine* line_of(const std::string& slug, size_t& form){
    for (const OakPart& part : oak_challenge_parts()){
        size_t line = 0;
        if (oak_find(part, slug, line, form)){
            return &part.lines[line];
        }
    }
    return nullptr;
}


//  ---- The pretend game

//  The wild Pokemon (wild_encounters.json, species_info.h): how often in 100,
//  the level, the base experience, the catch rate.
struct Wild{
    const char* slug;
    int percent;
    int level;
    int exp;
    int catch_rate;
};
const std::vector<Wild>& wild_in_firered(const char* segment){
    static const std::vector<Wild> ROUTE1{
        {"pidgey", 10, 2, 55, 255}, {"pidgey", 35, 3, 55, 255}, {"pidgey", 4, 4, 55, 255}, {"pidgey", 1, 5, 55, 255},
        {"rattata", 10, 2, 57, 255}, {"rattata", 35, 3, 57, 255}, {"rattata", 5, 4, 57, 255},
    };
    static const std::vector<Wild> ROUTE22{
        {"rattata", 10, 2, 57, 255}, {"rattata", 20, 3, 57, 255}, {"rattata", 10, 4, 57, 255}, {"rattata", 5, 5, 57, 255},
        {"mankey", 10, 2, 74, 190}, {"mankey", 20, 3, 74, 190}, {"mankey", 10, 4, 74, 190}, {"mankey", 5, 5, 74, 190},
        {"spearow", 5, 3, 58, 255}, {"spearow", 5, 5, 58, 255},
    };
    static const std::vector<Wild> FOREST{
        {"caterpie", 10, 3, 53, 255}, {"caterpie", 20, 4, 53, 255}, {"caterpie", 10, 5, 53, 255},
        {"weedle", 10, 3, 52, 255}, {"weedle", 20, 4, 52, 255}, {"weedle", 10, 5, 52, 255},
        {"metapod", 5, 5, 72, 120}, {"kakuna", 4, 4, 71, 120}, {"kakuna", 5, 5, 71, 120}, {"kakuna", 1, 6, 71, 120},
        {"pikachu", 4, 3, 82, 190}, {"pikachu", 1, 5, 82, 190},
    };
    static const std::vector<Wild> ROUTE3{
        {"spearow", 20, 6, 58, 255}, {"spearow", 10, 7, 58, 255}, {"spearow", 5, 8, 58, 255},
        {"pidgey", 20, 6, 55, 255}, {"pidgey", 10, 7, 55, 255}, {"mankey", 10, 7, 74, 190},
        {"nidoran-m", 10, 6, 60, 235}, {"nidoran-m", 4, 7, 60, 235}, {"nidoran-f", 1, 6, 59, 235},
        {"jigglypuff", 5, 3, 76, 170}, {"jigglypuff", 4, 5, 76, 170}, {"jigglypuff", 1, 7, 76, 170},
    };
    static const std::vector<Wild> MT_MOON{
        {"zubat", 20, 8, 54, 255}, {"zubat", 10, 9, 54, 255}, {"zubat", 10, 10, 54, 255}, {"zubat", 9, 11, 54, 255},
        {"geodude", 20, 9, 86, 255}, {"geodude", 10, 10, 86, 255}, {"paras", 10, 10, 70, 190}, {"paras", 5, 12, 70, 190},
        {"clefairy", 5, 10, 68, 150}, {"clefairy", 1, 12, 68, 150},
    };
    static const std::vector<Wild> ROUTE4{
        {"spearow", 10, 8, 58, 255}, {"spearow", 20, 10, 58, 255}, {"spearow", 5, 12, 58, 255},
        {"rattata", 10, 8, 57, 255}, {"rattata", 20, 10, 57, 255}, {"rattata", 5, 12, 57, 255},
        {"ekans", 10, 6, 62, 255}, {"ekans", 4, 8, 62, 255}, {"ekans", 10, 10, 62, 255}, {"ekans", 1, 12, 62, 255},
        {"mankey", 4, 10, 74, 190}, {"mankey", 1, 12, 74, 190},
    };
    static const std::vector<Wild> ROUTE24{
        {"weedle", 20, 7, 52, 255}, {"caterpie", 20, 7, 53, 255}, {"pidgey", 10, 11, 55, 255}, {"pidgey", 5, 13, 55, 255},
        {"oddish", 10, 12, 78, 255}, {"oddish", 10, 13, 78, 255}, {"oddish", 5, 14, 78, 255},
        {"abra", 4, 8, 73, 200}, {"abra", 10, 10, 73, 200}, {"abra", 1, 12, 73, 200},
        {"kakuna", 4, 8, 71, 120}, {"metapod", 1, 8, 72, 120},
    };
    static const std::vector<Wild> ROUTE6{
        {"meowth", 20, 10, 69, 255}, {"meowth", 10, 12, 69, 255}, {"meowth", 4, 14, 69, 255}, {"meowth", 1, 16, 69, 255},
        {"pidgey", 20, 13, 55, 255}, {"pidgey", 15, 15, 55, 255}, {"pidgey", 5, 16, 55, 255},
        {"oddish", 10, 13, 78, 255}, {"oddish", 10, 15, 78, 255}, {"oddish", 5, 16, 78, 255},
    };
    static const std::vector<Wild> ROUTE11{
        {"ekans", 15, 12, 62, 255}, {"ekans", 20, 14, 62, 255}, {"ekans", 5, 15, 62, 255},
        {"spearow", 10, 13, 58, 255}, {"spearow", 20, 15, 58, 255}, {"spearow", 5, 17, 58, 255},
        {"drowzee", 10, 11, 102, 190}, {"drowzee", 10, 13, 102, 190}, {"drowzee", 5, 15, 102, 190},
    };
    static const std::vector<Wild> DIGLETTS_CAVE{
        {"diglett", 10, 15, 81, 255}, {"diglett", 10, 16, 81, 255}, {"diglett", 15, 17, 81, 255}, {"diglett", 20, 18, 81, 255},
        {"diglett", 20, 19, 81, 255}, {"diglett", 10, 20, 81, 255}, {"diglett", 5, 21, 81, 255}, {"diglett", 5, 22, 81, 255},
        {"dugtrio", 4, 29, 153, 50}, {"dugtrio", 1, 31, 153, 50},
    };
    static const std::map<std::string, const std::vector<Wild>*> PLACES{
        {"ROUTE1", &ROUTE1}, {"ROUTE22", &ROUTE22}, {"TRAIN", &ROUTE22}, {"FOREST", &FOREST}, {"ROUTE3", &ROUTE3},
        {"MT_MOON", &MT_MOON}, {"ROUTE4", &ROUTE4}, {"ROUTE24", &ROUTE24}, {"ROUTE6", &ROUTE6}, {"ROUTE11", &ROUTE11},
        {"TRAIN_ROUTE11", &ROUTE11}, {"DIGLETTS_CAVE", &DIGLETTS_CAVE},
    };
    return *PLACES.at(segment);
}
const std::vector<Wild>& wild_of(const char* segment, OakVersion version = OakVersion::FIRERED){
    if (version != OakVersion::LEAFGREEN){
        return wild_in_firered(segment);
    }
    //  The other one of each pair, as often and at the same level.
    static std::map<std::string, std::vector<Wild>> in_leafgreen;
    auto iter = in_leafgreen.find(segment);
    if (iter == in_leafgreen.end()){
        static const std::map<std::string, Wild> TWINS{
            {"nidoran-m", {"nidoran-f", 0, 0, 59, 235}}, {"nidoran-f", {"nidoran-m", 0, 0, 60, 235}},
            {"ekans", {"sandshrew", 0, 0, 93, 255}}, {"oddish", {"bellsprout", 0, 0, 84, 255}},
        };
        std::vector<Wild> list = wild_in_firered(segment);
        for (Wild& wild : list){
            auto twin = TWINS.find(wild.slug);
            if (twin != TWINS.end()){
                wild = {twin->second.slug, wild.percent, wild.level, twin->second.exp, twin->second.catch_rate};
            }
        }
        iter = in_leafgreen.emplace(segment, std::move(list)).first;
    }
    return iter->second;
}

//  The console is turned off in the middle of it.
struct PowerCut{};

struct Mon{
    std::string slug;
    int64_t exp = 0;
};

struct World{
    std::vector<Mon> party;
    std::vector<Mon> box;
    std::set<std::string> dex;
    int balls = 5;
    int money = 3000;
    //  The nurse: of oak_challenge_parts(), and of its stages.
    size_t part = 0;
    size_t stage = 0;
    int stones = 0;
    int star_pieces = 0;
    int nuggets = 0;
    std::set<std::string> done;     //  Ways, trainers and trades that come once.
};

class PretendGame : public OakChallengeIO{
public:
    PretendGame(int starter, uint64_t seed)
        : m_random(seed)
    {
        static const char* const SLUGS[] = {"bulbasaur", "squirtle", "charmander"};
        world.party.push_back(make(SLUGS[starter], starter == 2 ? 9 : 8));
        world.dex.insert(SLUGS[starter]);
        saved = world;
    }

    //  How it plays.
    World world;
    World saved;
    double loss = 0;                //  chance in each training battle
    int gym_losses = 0;             //  ways to a gym leader that end at the last nurse
    bool gym_loss_there = false;    //  and at the one of his town
    int way_losses = 0;             //  ways to the next town that end at the last nurse
    OakVersion version = OakVersion::FIRERED;
    bool no_stones = false;         //  they were used before
    int missed_stones = 0;          //  stones that change nothing
    bool no_gift = false;
    bool no_town = false;           //  outside nothing is recognized
    std::set<std::string> skipped{"wigglytuff", "clefable"};
    bool brock_beaten = false;      //  before: he only talks
    int cut_after = 0;              //  battles until the console is turned off
    int stop_after = 0;             //  battles until the stop button is pressed
    int shiny_after = 0;            //  the catch that is a shiny one
    int misses = 0;                 //  evolutions that do not happen at first
    int missed_swaps = 0;           //  changes in the party that do not happen
    int short_purchases = 0;        //  so many purchases bring one ball only
    int empty_purchases = 0;        //  and so many none
    bool stuck_level = false;       //  nobody gains anything
    bool unread_money = false;
    std::map<std::string, int> unread;  //  slugs that are not read, how often
    bool saves = true;

    //  What it saw.
    OakTable kept;
    int kept_starter = -1;
    size_t kept_part = 0;
    size_t kept_stage = 0;
    OakVersion kept_version = OakVersion::FIRERED;
    int money_trips = 0;
    int sold = 0;
    int times_saved = 0;
    int times_kept = 0;
    int pc_visits = 0;
    int bought = 0;
    int purchases = 0;
    int balls_used = 0;
    int catches = 0;
    int gym_visits = 0;
    int gym_saves = 0;
    std::map<std::string, int> trips;
    std::vector<std::string> said;
    uint64_t fought = 0;

    static int level_of(const Mon& mon){
        size_t form = 0;
        const OakLine* line = line_of(mon.slug, form);
        if (line == nullptr){
            return 5;
        }
        int level = 1;
        while (level < 100 && oak_exp(line->growth, level + 1) <= mon.exp){
            level++;
        }
        return level;
    }
    static Mon make(const std::string& slug, int level){
        size_t form = 0;
        const OakLine* line = line_of(slug, form);
        return {slug, oak_exp(line == nullptr ? OakGrowth::MEDIUM_FAST : line->growth, level)};
    }
    const OakStage& here() const{
        return oak_challenge_parts()[world.part].stages[world.stage];
    }
    //  Right after Brock, with what the real game had there.
    void after_brock(int starter){
        world = World();
        static const std::vector<Mon> LEADS{make("venusaur", 33), make("blastoise", 36), make("charizard", 36)};
        world.party = {
            LEADS[(size_t)starter], make("raticate", 20), make("primeape", 28), make("fearow", 20), make("pidgeot", 36),
            make("pikachu", 4),
        };
        world.box = {make("butterfree", 10), make("beedrill", 10)};
        for (const std::string& slug : oak_species(brock(), starter)){
            world.dex.insert(slug);
            kept.set(slug, OakStatus::CAUGHT);
        }
        for (const char* slug : {"wigglytuff", "clefable"}){
            kept.set(slug, oak_first_status(slug));
        }
        world.balls = 4;
        world.money = 1588;
        world.part = kept_part = 1;
        world.stage = kept_stage = 0;
        saved = world;
    }

    virtual void begin() override{
        must(!m_begun, "began twice");
        m_begun = true;
    }
    virtual std::string town() override{
        at_nurse();
        return no_town ? "" : here().town;
    }
    virtual std::vector<OakMember> read_party() override{
        at_nurse();
        std::vector<OakMember> ret;
        for (const Mon& mon : world.party){
            ret.push_back(look(mon));
        }
        return ret;
    }
    virtual OakMember read_slot(int slot) override{
        at_nurse();
        return look(at(slot));
    }
    virtual void swap(int a, int b) override{
        at_nurse();
        must(a < b, "swapped backwards");
        at(b);
        if (missed_swaps > 0){
            missed_swaps--;
            return;
        }
        std::swap(at(a), at(b));
    }
    virtual OakPurchase buy_balls(const OakStage& stage, int count, int keep) override{
        at_nurse(stage);
        must(stage.balls_segment[0] != '\0', "there is no Mart");
        must(count > 0, "bought nothing");
        for (const std::string& item : stage.sells){
            int& items = item == "STAR PIECE" ? world.star_pieces : world.nuggets;
            sold += items;
            world.money += items * (item == "STAR PIECE" ? 4900 : 5000);
            items = 0;
        }
        int can = std::min(count, std::max(0, world.money - keep) / OAK_BALL_PRICE);
        purchases++;
        if (empty_purchases > 0){
            empty_purchases--;
            can = 0;
        }else if (short_purchases > 0){
            short_purchases--;
            can = std::min(can, 1);
        }
        world.balls += can;
        world.money -= can * OAK_BALL_PRICE;
        bought += can;
        if (unread_money){
            return {-1, -1};
        }
        return {can, world.money};
    }

    virtual OakTrip catch_at(
        const OakPlace& place, const std::vector<std::string>& species, const std::vector<std::string>& more,
        const OakMember& starter
    ) override{
        at_nurse();
        must(!species.empty(), "went to catch nothing");
        must(
            std::count_if(here().places.begin(), here().places.end(), [&](const OakPlace& each){ return &each == &place; }) == 1 &&
                place.source == OakSource::GRASS,
            std::string(place.name) + " is not around " + here().town
        );
        for (const std::string& slug : species){
            must(
                std::find(place.species.begin(), place.species.end(), slug) != place.species.end(),
                slug + " is not on the list of " + place.name
            );
        }
        for (const std::string& slug : more){
            must(std::find(species.begin(), species.end(), slug) != species.end(), slug + " is not to be caught at all");
        }
        leads(starter, "the catch");
        trips[place.segment]++;
        const bool hit = oak_hit_is_safe(brock(), place, starter.slug, starter.level, 12);
        std::set<std::string> wanted(species.begin(), species.end());
        OakTrip trip;
        for (int battle = 0; battle < 60 && !wanted.empty(); battle++){
            const Wild& wild = meet(place.segment);
            another_battle();
            const bool mark = world.dex.count(wild.slug) != 0;
            if (wanted.count(wild.slug) == 0){
                //  Run from: but not from one of the place's list that is new.
                if (mark || std::find(place.species.begin(), place.species.end(), wild.slug) == place.species.end()){
                    continue;
                }
            }else if (mark && std::find(more.begin(), more.end(), wild.slug) == more.end()){
                trip.owned.emplace_back(wild.slug);     //  The ball mark.
                wanted.erase(wild.slug);
                continue;
            }
            //  Half of its HP with a hit. (A critical one: it is gone.)
            if (hit && pick(1, 100) <= 3){
                continue;
            }
            const double rate = std::min(1.0, wild.catch_rate * (hit ? 0.62 : 1.0 / 3) / 255.0);
            bool caught = false;
            while (world.balls > 0 && !caught){
                world.balls--;
                balls_used++;
                caught = chance(rate);
            }
            if (!caught){
                trip.no_balls = true;
                break;
            }
            catches++;
            world.dex.insert(wild.slug);
            (world.party.size() < 6 ? world.party : world.box).push_back(make(wild.slug, wild.level));
            trip.caught.emplace_back(wild.slug);
            wanted.erase(wild.slug);
            if (shiny_after > 0 && catches == shiny_after){
                trip.shiny = true;
                break;
            }
            if (loss > 0 && chance(loss)){
                throw OakLost{trip};
            }
        }
        return trip;
    }

    virtual OakTrip train(const OakStage& stage, const OakTraining& training) override{
        const int slot = training.slot;
        const int level = training.level;
        const OakLine& line = *training.line;
        at_nurse(stage);
        must(stage.training_segment[0] != '\0', std::string("no training around ") + stage.town);
        leads(training.starter, "a training");
        must(at(slot).slug == training.member.slug && level_of(at(slot)) == training.member.level, "another one trains");
        must(training.heal_every >= 12 && training.heal_every % 4 == 0, "heals too late or never");
        size_t l = 0;
        size_t form = 0;
        const OakPart& part = oak_challenge_parts()[world.part];
        must(oak_find(part, at(slot).slug, l, form) && &part.lines[l] == &line, "another Pokemon is to train");
        must(form + 1 < line.forms.size() && !line.forms[form + 1].stone, at(slot).slug + " trains, and it is done");
        must(level > level_of(at(slot)), "trains to a level that it has");
        trips["TRAIN"]++;
        //  It fights in front.
        std::swap(at(1), at(slot));
        for (int battle = 0; battle < training.most_battles; battle++){
            const Wild& wild = meet(stage.training_segment);
            another_battle();
            if (loss > 0 && chance(loss)){
                //  (The game's halving of the money.)
                world.money -= world.money / 2;
                throw OakLost{};
            }
            const int exp = wild.exp * wild.level / 7;
            const bool shares = slot > 1 && level_of(at(1)) < line.alone_from;
            if (stuck_level){
                continue;
            }
            gain(at(1), shares ? std::max(1, exp / 2) : exp);
            if (shares){
                gain(at(slot), std::max(1, exp / 2));
            }
            if (level_of(at(1)) >= level){
                break;
            }
        }
        std::swap(at(1), at(slot));
        return OakTrip();
    }

    virtual std::vector<OakMember> look_in_pc(const OakStage& stage) override{
        at_nurse(stage);
        must(stage.pc_segment[0] != '\0', "no walks to the PC");
        pc_visits++;
        std::vector<OakMember> ret;
        for (const Mon& mon : world.box){
            ret.push_back(look(mon));
        }
        return ret;
    }
    virtual void take_out(const OakStage& stage, const std::string& slug) override{
        at_nurse(stage);
        must(stage.pc_segment[0] != '\0', "no walks to the PC");
        pc_visits++;
        must(world.party.size() == 6, "took one out with a place free in the party");
        must(!is_starter(at(6).slug), "the starter goes into a box");
        size_t line = 0;
        size_t form = 0;
        const OakPart& part = oak_challenge_parts()[world.part];
        if (oak_find(part, at(6).slug, line, form)){
            for (size_t f = form + 1; f < part.lines[line].forms.size(); f++){
                const OakForm& each = part.lines[line].forms[f];
                must(
                    world.dex.count(each.slug) != 0 || skipped.count(each.slug) != 0 || (each.stone && world.stones == 0),
                    at(6).slug + " goes into a box, and is not done"
                );
            }
        }
        for (Mon& mon : world.box){
            if (mon.slug == slug){
                std::swap(mon, at(6));
                return;
            }
        }
        must(false, slug + " is in no box");
    }

    virtual void trip(const std::string& segment, const OakMember& starter) override{
        at_nurse();
        leads(starter, segment);
        trips[segment]++;
        if (segment == here().money_segment){
            money_trips++;
            if (world.done.insert(segment).second){
                world.money += 950;
                world.star_pieces++;
            }
            return;
        }
        const OakPlace& place = place_here(segment, OakSource::GIFT);
        if (no_gift || world.money < OAK_GIFT_PRICE || !world.done.insert(segment).second){
            return;
        }
        world.money -= OAK_GIFT_PRICE;
        world.dex.insert(place.species[0]);
        (world.party.size() < 6 ? world.party : world.box).push_back(make(place.species[0], 5));
    }
    virtual void trade(
        const OakPlace& place, const std::string& give, const std::string& get, const OakMember& starter
    ) override{
        at_nurse();
        leads(starter, "a trade");
        must(&place_here(place.segment, OakSource::TRADE) == &place, "a trade of another place");
        must(give == place.give && get == place.species[0], "a trade of " + give + " for " + get);
        must(world.party.size() == 6 && at(6).slug == give, "the last one of the party is no " + give);
        must(world.done.insert(get).second, "the trade for " + get + " was made before");
        trips[place.segment]++;
        at(6) = make(get, level_of(at(6)));
        world.dex.insert(get);
    }
    virtual bool use_stone(int slot) override{
        at_nurse();
        Mon& mon = at(slot);
        size_t form = 0;
        const OakLine* line = line_of(mon.slug, form);
        must(
            line != nullptr && form + 1 < line->forms.size() && line->forms[form + 1].stone,
            "a stone for " + mon.slug
        );
        if (world.stones == 0){
            return false;
        }
        if (missed_stones > 0){
            missed_stones--;
            return true;
        }
        world.stones--;
        mon.slug = line->forms[form + 1].slug;
        world.dex.insert(mon.slug);
        return true;
    }
    virtual void way(const OakStage& stage, const OakMember& starter) override{
        at_nurse(stage);
        leads(starter, "the next town");
        const OakPart& part = oak_challenge_parts()[world.part];
        must(world.stage + 1 < part.stages.size(), "no way on from the last town");
        for (const OakPlace& place : stage.places){
            for (const std::string& slug : place.species){
                size_t line = 0;
                size_t form = 0;
                if (oak_find(part, slug, line, form) && lives(part.lines[line])){
                    must(world.dex.count(slug) != 0 || skipped.count(slug) != 0, "left " + std::string(stage.town) + " without " + slug);
                }
            }
        }
        trips[stage.way_segment]++;
        if (way_losses > 0){
            way_losses--;
            world.money -= world.money / 2;
            throw OakLost{};
        }
        if (world.done.insert(stage.way_segment).second){
            const std::string from = stage.slug;
            world.money += from == "pewter-city" ? 750 : from == "cerulean-rival" ? 1400 : 300;
            world.nuggets += from == "cerulean-rival" ? 1 : 0;
            world.stones += from == "route-4" && !no_stones ? 2 : 0;
        }
        world.stage++;
    }

    virtual bool beat_leader(const OakPart& part, const OakMember& starter, bool save) override{
        at_nurse();
        must(&part == &oak_challenge_parts()[world.part] && world.stage + 1 == part.stages.size(), "another gym");
        leads(starter, "the gym");
        must(level_of(at(1)) >= 32, "to the gym with a weak starter");
        for (size_t p = 0; p <= world.part; p++){
            for (const std::string& slug : oak_species(oak_challenge_parts()[p], oak_starter_in(brock(), {look(at(1))}), version)){
                must(world.dex.count(slug) != 0 || skipped.count(slug) != 0, "to the gym without " + slug);
            }
        }
        must(save == saves, "the save in the gym");
        must(!save || saved.dex == world.dex, "to the gym, and the last evolution is not saved");
        gym_visits++;
        if (gym_loss_there || gym_losses > 0){
            if (gym_loss_there && world.part + 1 < oak_challenge_parts().size()){
                world.part++;
                world.stage = 0;
            }
            gym_losses -= gym_loss_there ? 0 : 1;
            throw OakLost{};
        }
        gym_saves += save ? 1 : 0;
        const bool battle = !brock_beaten && world.done.insert(part.gym_leader).second;
        if (world.part + 1 < oak_challenge_parts().size()){
            world.part++;
            world.stage = 0;
        }
        return battle;
    }

    virtual void save(const OakState& state) override{
        at_nurse();
        must(saves, "saved, and it should not");
        times_saved++;
        saved = world;
        keep(state);
        for (const OakPart& part : oak_challenge_parts()){
            for (const std::string& slug : oak_species(part, state.starter, state.version)){
                must(
                    !state.table.had(slug) || state.table.get(slug) == OakStatus::SKIP || saved.dex.count(slug) != 0,
                    "the table has " + slug + ", and the save has not"
                );
            }
        }
    }
    virtual void store(const OakState& state) override{
        keep(state);
    }
    virtual uint64_t battles() override{
        return fought;
    }
    virtual void say(const std::string& text) override{
        must(!text.empty(), "said nothing");
        said.push_back(text);
    }
    virtual void progress() override{}
    virtual bool stop_wanted() override{
        return stop_after > 0 && fought >= (uint64_t)stop_after;
    }

    //  Turned on again: the last save.
    void restart(){
        world = saved;
        m_begun = false;
    }

private:
    static void must(bool good, const std::string& what){
        if (!good){
            throw std::runtime_error(what);
        }
    }
    void at_nurse() const{
        must(m_begun, "did something before it began");
    }
    void at_nurse(const OakStage& stage) const{
        at_nurse();
        must(&stage == &here(), std::string("thinks that it is here: ") + stage.where + ". It is here: " + here().where);
    }
    void leads(const OakMember& starter, const std::string& to){
        must(at(1).slug == starter.slug && is_starter(starter.slug), "the starter does not lead to " + to);
    }
    const OakPlace& place_here(const std::string& segment, OakSource source) const{
        for (const OakPlace& place : here().places){
            if (segment == place.segment && place.source == source){
                return place;
            }
        }
        throw std::runtime_error(segment + " is not around " + here().town);
    }
    bool lives(const OakLine& line) const{
        return line.version == OakVersion::BOTH || line.version == version;
    }
    static bool is_starter(const std::string& slug){
        size_t line = 0;
        size_t form = 0;
        return oak_find(brock(), slug, line, form) && brock().lines[line].starter >= 0;
    }
    Mon& at(int slot){
        must(slot >= 1 && slot <= (int)world.party.size(), "party slot " + std::to_string(slot) + " is empty");
        return world.party[(size_t)slot - 1];
    }
    OakMember look(const Mon& mon){
        auto iter = unread.find(mon.slug);
        if (iter != unread.end() && iter->second > 0){
            iter->second--;
            return {};
        }
        return {mon.slug, level_of(mon)};
    }
    int pick(int low, int high){
        return low + (int)(m_random() % (uint64_t)(high - low + 1));
    }
    bool chance(double part){
        return (double)(m_random() % 1000000) < part * 1000000;
    }
    const Wild& meet(const char* segment){
        const std::vector<Wild>& list = wild_of(segment, version);
        int roll = pick(0, 99);
        for (const Wild& wild : list){
            roll -= wild.percent;
            if (roll < 0){
                return wild;
            }
        }
        return list.front();
    }
    void another_battle(){
        fought++;
        must(fought < 40000, "it does not come to an end");
        if (cut_after > 0 && --cut_after == 0){
            throw PowerCut();
        }
    }
    void gain(Mon& mon, int exp){
        const int before = level_of(mon);
        mon.exp += exp;
        const int now = level_of(mon);
        size_t form = 0;
        const OakLine* line = line_of(mon.slug, form);
        if (now == before || line == nullptr){
            return;
        }
        const std::vector<OakForm>& forms = line->forms;
        if (form + 1 < forms.size() && !forms[form + 1].stone && now >= forms[form + 1].level){
            if (misses > 0){
                misses--;
                return;
            }
            mon.slug = forms[form + 1].slug;
            world.dex.insert(mon.slug);
        }
    }
    void keep(const OakState& state){
        times_kept++;
        kept = state.table;
        kept_starter = state.starter;
        kept_part = state.part;
        kept_stage = state.stage;
        kept_version = state.version;
    }

    std::mt19937_64 m_random;
    bool m_begun = false;
};

//  A run of the program: the table comes from the settings.
struct Run{
    OakEnd end = OakEnd::STUCK;
    OakState state;
    OakCounts counts;
    std::string why;
};
Run play(
    PretendGame& game, const OakTable& table, const OakRules& rules = OakRules(), bool can_buy = true,
    OakGym gym = OakGym::OFF, size_t until = 0
){
    Run run;
    run.state.part = game.kept_part;
    run.state.stage = game.kept_stage;
    run.state.version = game.kept_version;
    run.state.until = until;
    run.state.gym = gym;
    run.state.table = table;
    run.state.can_buy = can_buy;
    OakSession session(game, run.state, rules);
    run.end = session.run();
    run.counts = session.counts();
    run.why = session.why();
    return run;
}

int count_of(const World& world, const std::string& slug){
    int ret = 0;
    for (const std::vector<Mon>* mons : {&world.party, &world.box}){
        for (const Mon& mon : *mons){
            ret += mon.slug == slug ? 1 : 0;
        }
    }
    return ret;
}
bool everything(const World& world, int starter, size_t until = 0, OakVersion version = OakVersion::FIRERED){
    for (size_t p = 0; p <= until; p++){
        for (const std::string& slug : oak_species(oak_challenge_parts()[p], starter, version)){
            if (world.dex.count(slug) == 0 && oak_first_status(slug) != OakStatus::SKIP){
                return false;
            }
        }
    }
    return true;
}



//  ---- The tests

class Test_OakData : public UnitTest{
public:
    Test_OakData()
        : UnitTest("PokemonFRLG::OakChallenge - species, sources and walks")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const std::vector<std::vector<std::string>> starters{
            {"bulbasaur", "ivysaur", "venusaur"}, {"squirtle", "wartortle", "blastoise"},
            {"charmander", "charmeleon", "charizard"},
        };
        //  Of both games, and of one of them.
        const std::vector<std::vector<std::string>> wild{
            {
                "pidgey", "pidgeotto", "pidgeot", "rattata", "raticate", "spearow", "fearow", "mankey", "primeape",
                "caterpie", "metapod", "butterfree", "weedle", "kakuna", "beedrill", "pikachu",
            },
            {
                "magikarp", "gyarados", "nidoran-m", "nidorino", "nidoking", "nidoran-f", "nidorina", "nidoqueen",
                "jigglypuff", "wigglytuff", "zubat", "golbat", "geodude", "graveler", "paras", "parasect", "clefairy",
                "clefable", "abra", "kadabra", "meowth", "persian", "drowzee", "hypno", "diglett", "dugtrio",
                "farfetch-d", "mr-mime",
            },
        };
        const std::vector<std::vector<std::vector<std::string>>> only{
            {{}, {}},
            {{"ekans", "arbok", "oddish", "gloom"}, {"sandshrew", "sandslash", "bellsprout", "weepinbell"}},
        };
        check.same((int64_t)oak_challenge_parts().size(), (int64_t)wild.size(), "parts");
        for (size_t p = 0; p < wild.size(); p++){
            const OakPart& part = oak_challenge_parts()[p];
            for (int starter = 0; starter < OAK_STARTERS; starter++){
                for (const OakVersion version : {OakVersion::FIRERED, OakVersion::LEAFGREEN}){
                    const int game = version == OakVersion::FIRERED ? 0 : 1;
                    species_of(check, part, starter, version, wild[p], only[p][(size_t)game], starters[(size_t)starter]);
                }
            }
            walks_of(check, p);
        }
        return check.result();
    }

private:
    static void species_of(
        Checks& check, const OakPart& part, int starter, OakVersion version,
        std::vector<std::string> should, const std::vector<std::string>& only, const std::vector<std::string>& lead
    ){
        const int game = version == OakVersion::FIRERED ? 0 : 1;
        const std::string who = std::string(oak_starter_name(starter)) + ", " + oak_version_name(version);
        std::vector<std::string> species = oak_species(part, starter, version);
        should.insert(should.end(), only.begin(), only.end());
        should.insert(should.end(), lead.begin(), lead.end());
        std::sort(species.begin(), species.end());
        std::sort(should.begin(), should.end());
        check(species == should, who + ": the species");

        for (const std::string& slug : species){
            //  In this game, as the AutoStory's list of what one save can
            //  register has it.
            bool known = false;
            std::string how;
            size_t entries = 0;
            const AutoStoryDex::CollectionEntry* entry = AutoStoryDex::collection(entries);
            for (size_t i = 0; i < entries; i++){
                if (slug == entry[i].slug){
                    known = (entry[i].available & (1u << (3 * game + starter))) != 0;
                    how = std::string(entry[i].how[game]) + "|";
                }
            }
            check(known, who + ": " + slug + " is in this game");
            bool info = false;
            for (const AutoStoryDex::SpeciesInfo& each : AutoStoryDex::species()){
                info |= slug == each.slug;
            }
            check(info, slug + ": its types and stats");

            size_t l = 0;
            size_t form = 0;
            check(oak_find(part, slug, l, form), slug + " is in a line");
            const OakLine& line = part.lines[l];
            if (form > 0 && line.forms[form].stone){
                check(how.find("Moon Stone") != std::string::npos, slug + ": its stone, the list says " + how);
                check.same(oak_battles_for(part, line, form), 0, slug + ": no battles");
            }else if (form > 0){
                //  A way there that ends: a level that is higher than the
                //  one before, and a number of battles.
                check(line.forms[form].level > line.forms[form - 1].level, slug + ": its level");
                if (how.find("evolve from") != std::string::npos){
                    check(
                        how.find("level " + std::to_string(line.forms[form].level) + "|") != std::string::npos,
                        slug + ": its level, the list says " + how
                    );
                }
                check(oak_battles_for(part, line, form) > 0, slug + ": its battles");
            }else if (line.starter < 0){
                int places = 0;
                for (const OakStage& stage : part.stages){
                    for (const OakPlace& place : stage.places){
                        if (std::find(place.species.begin(), place.species.end(), slug) == place.species.end()){
                            continue;
                        }
                        places++;
                        if (place.source != OakSource::GRASS){
                            continue;
                        }
                        bool there = false;
                        for (const Wild& each : wild_of(place.segment, version)){
                            there |= slug == each.slug;
                            check(
                                each.level >= place.lowest_level || std::find(place.species.begin(), place.species.end(), each.slug) ==
                                    place.species.end(),
                                std::string(place.name) + ": the lowest level"
                            );
                        }
                        check(there, who + ": " + slug + " lives on " + place.name);
                    }
                }
                check(places > 0, slug + " has a place where it is caught");
            }
        }
    }

    static void walks_of(Checks& check, size_t number){
        const OakPart& part = oak_challenge_parts()[number];
        //  The walks: from the nurse, and back to her.
        const StoryScript& script = part.script();
        auto segment_of = [&](const std::string& id) -> const StorySegment*{
            for (size_t s = 0; s < script.segment_count; s++){
                if (id == script.segments[s].id){
                    return &script.segments[s];
                }
            }
            return nullptr;
        };
        //  The nurse of each segment.
        std::map<std::string, std::string> ids;
        for (const OakStage& stage : part.stages){
            std::vector<std::string> of_stage{
                stage.door_segment, stage.balls_segment, stage.training_segment, stage.pc_segment, stage.money_segment,
                stage.way_segment,
            };
            for (const OakPlace& place : stage.places){
                of_stage.emplace_back(place.segment);
            }
            for (const std::string& id : of_stage){
                if (!id.empty()){
                    auto iter = ids.emplace(id, stage.town).first;
                    check.same(iter->second, stage.town, id + ": its town");
                }
            }
            check(stage.door_segment[0] != '\0' && stage.way_segment[0] != '\0', std::string(stage.where) + ": a door and a way");
            check(stage.money_segment[0] == '\0' || stage.balls_segment[0] != '\0', std::string(stage.where) + ": money for a Mart");
            bool grass = false;
            for (const OakPlace& place : stage.places){
                grass |= place.source == OakSource::GRASS;
            }
            check(grass == (stage.balls_segment[0] != '\0'), std::string(stage.where) + ": a Mart where there is something to catch");
        }
        check.same((int64_t)script.segment_count, (int64_t)ids.size(), "segments");
        for (const auto& [id, town] : ids){
            const StorySegment* segment = segment_of(id);
            check(segment != nullptr, id + " is in the walks");
            if (segment == nullptr){
                continue;
            }
            check(script.step(*segment, segment->step_count - 1).type == StepType::HEAL, id + " ends with a heal");
            int first = -1;
            for (size_t s = 0; s < segment->step_count; s++){
                const StoryStep& step = script.step(*segment, s);
                if (step.type == StepType::WALK && first < 0){
                    first = step.leg;
                }
                if (step.type == StepType::GRIND){
                    first = script.leg_list(step.legs_a).front();
                    check((int64_t)script.leg_list(step.legs_b).size() >= 2, id + ": the way back");
                    if (number == 0){
                        check(step.dir == DPAD_LEFT && (step.p4 & 0xff) == 5, id + ": its grass");
                        //  The grass of the training starts at (39, 13). The rival
                        //  waits at x = 33: the line ends before him.
                        const StoryLeg& back = script.leg(script.leg_list(step.legs_b).front());
                        check.same(back.start_x, 39, id + ": x of the grass");
                        check(back.start_x - ((step.p4 & 0xff) - 1) > 33, id + ": not to the rival");
                    }
                }
                if (step.type == StepType::TRADE){
                    check.same(step.text, trade_of(part, id), id + ": what comes out of the trade");
                }
                if (step.type == StepType::DEX){
                    for (const OakStage& stage : part.stages){
                        for (const OakPlace& place : stage.places){
                            if (id != place.segment){
                                continue;
                            }
                            std::string listed = std::string(",") + step.text;
                            for (const std::string& slug : place.species){
                                check(listed.find("," + slug + ":") != std::string::npos, id + ": " + slug + " lives there");
                            }
                            check.same(
                                std::count(listed.begin(), listed.end(), ','), (int64_t)place.species.size(), id + ": nothing else"
                            );
                        }
                    }
                }
            }
            check(first >= 0, id + " has a walk");
            if (first >= 0){
                check.same(script.leg_start(script.leg(first)), town + " Pokemon Center 1F (7, 4)", id + " starts at");
            }
        }
    }
    static std::string trade_of(const OakPart& part, const std::string& segment){
        for (const OakStage& stage : part.stages){
            for (const OakPlace& place : stage.places){
                if (segment == place.segment && place.source == OakSource::TRADE){
                    return place.species[0];
                }
            }
        }
        return "";
    }
};


//  The game's screen with//  The game's screen with the player on this tile, from the map data. False:
//  not known.
bool screen_at(AutoStoryScroll::Screen& screen, const StoryTile& tile){
    int16_t cells[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
    if (!AutoStoryPlace::view_from(cells, tile.map, tile.x, tile.y)){
        return false;
    }
    for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
        for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
            const int16_t cell = cells[
                y / AutoStoryPlace::CELL_PIXELS * AutoStoryPlace::CELLS_X + x / AutoStoryPlace::CELL_PIXELS
            ];
            screen.pixels[y * AutoStoryScroll::SCREEN_WIDTH + x] = cell < 0 ? 0 : (uint8_t)cell;
        }
    }
    return true;
}

class Test_OakWalks : public UnitTest{
public:
    Test_OakWalks()
        : UnitTest("PokemonFRLG::OakChallenge - the walks")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        const StoryScript& script = brock().script();
        const std::string nurse = "Viridian City Pokemon Center 1F (7, 4)";

        //  Every trip ends where it starts, and so does each way of the training.
        //  The one to the next town ends at the nurse there.
        for (const OakPart& part : oak_challenge_parts()){
            std::map<std::string, std::string> ends;
            for (size_t s = 0; s < part.stages.size(); s++){
                ends[part.stages[s].way_segment] = s + 1 < part.stages.size() ? part.stages[s + 1].town : part.gym_town;
            }
            trips_of(check, part.script(), ends);
        }

        //  On Route 22 the rival waits at x = 33. The walk to its grass comes
        //  from the right, and never goes further left than where it ends: at
        //  (39, 13).
        int to_route22 = 0;
        for (size_t l = 0; l < script.leg_count; l++){
            const std::string name = script.legs[l].name;
            if (name.find("Route22") == std::string::npos || name.find("Grass_1") == std::string::npos){
                continue;
            }
            to_route22++;
            const StoryTile end = story_leg_end_tile(script, script.legs[l]);
            StoryTile at = story_leg_start_tile(script, script.legs[l]);
            int leftmost = at.x;
            for (uint16_t r = 0; r < script.legs[l].run_count; r++){
                const StoryRun& run = script.leg_runs(script.legs[l])[r];
                at.x += run.direction == DPAD_LEFT ? -(int)run.count : run.direction == DPAD_RIGHT ? (int)run.count : 0;
                leftmost = std::min(leftmost, at.x);
            }
            check.same(at.x, end.x, name + ": where it ends");
            check.same(leftmost, end.x, name + ": its leftmost tile");
        }
        check.same(to_route22, 3, "walks to Route 22");

        //  Outside it knows which Pokemon Center it is.
        std::vector<StoryTile> doors;
        std::set<std::string> towns;
        for (const OakPart& part : oak_challenge_parts()){
            for (const OakStage& stage : part.stages){
                if (towns.insert(stage.town).second){
                    doors.push_back(door_of(part, stage));
                    check.same(doors.back().map, stage.town, "out of the door");
                }
            }
        }
        check.same((int64_t)doors.size(), 5, "towns");
        const StoryScript& story = autostory_routes();
        std::vector<StoryTile> outside = doors;
        std::set<std::string> seen;
        for (const StoryTile& door : doors){
            seen.insert(door.words());
        }
        for (size_t s = 0; s + 1 < story.step_count; s++){
            if (story.steps[s].type != StepType::WALK || story.steps[s + 1].type != StepType::WALK){
                continue;
            }
            const StoryTile from = story_leg_start_tile(story, story.leg(story.steps[s].leg));
            const StoryTile to = story_leg_start_tile(story, story.leg(story.steps[s + 1].leg));
            if (from.map.find("Pokemon Center 1F") != std::string::npos && to.map.find("Pokemon Center") == std::string::npos &&
                towns.count(to.map) == 0 && seen.insert(to.words()).second
            ){
                outside.push_back(to);
            }
        }
        AutoStoryScroll::Screen screen;
        int looked = 0;
        for (const StoryTile& there : outside){
            if (!screen_at(screen, there)){
                check(towns.count(there.map) == 0, there.words() + " on the video");
                continue;
            }
            looked++;
            for (const StoryTile& door : doors){
                const AutoStoryPlace::Place place = AutoStoryPlace::find_place(screen, door.map, door.x, door.y);
                check(
                    (place.clear && place.x == 0 && place.y == 0) == (there.words() == door.words()),
                    "At " + there.words() + ", is it " + door.words() + "? " + place.summary()
                );
            }
        }
        logger.log("Looked at " + std::to_string(looked) + " places outside a Pokemon Center.");
        check(looked > 12, "other places");

        //  The way to Brock, and to the nurse after him, is the AutoStory's: the
        //  same tiles, the same battles.
        {
            auto of = [](const StoryScript& from, const std::vector<std::string>& ids){
                std::string ret;
                for (const std::string& id : ids){
                    for (size_t s = 0; s < from.segment_count; s++){
                        if (id != from.segments[s].id){
                            continue;
                        }
                        for (size_t k = 0; k < from.segments[s].step_count; k++){
                            const StoryStep& step = from.step(from.segments[s], k);
                            if (step.type == StepType::SAVE){
                                continue;       //  (One less here.)
                            }
                            ret += std::to_string((int)step.type);
                            if (step.type != StepType::WALK){
                                ret += std::string(" ") + step.label + "\n";
                                continue;
                            }
                            const StoryLeg& leg = from.leg(step.leg);
                            ret += " " + from.leg_start(leg);
                            for (uint16_t r = 0; r < leg.run_count; r++){
                                ret += " " + std::to_string((int)from.leg_runs(leg)[r].direction) + "x" +
                                    std::to_string((int)from.leg_runs(leg)[r].count);
                            }
                            ret += "\n";
                        }
                    }
                }
                return ret;
            };
            const std::string way = of(script, {brock().stages.back().way_segment});
            check(std::count(way.begin(), way.end(), '\n') > 15, "the way to Brock has its steps");
            check(way == of(autostory_routes(), {"C1_03_VIRIDIAN_FOREST", "C1_05_BROCK"}), "the way to Brock is the Auto Story's");
            int brocks = 0;
            int saves_after = 0;
            for (size_t s = 0; s < script.segment_count; s++){
                for (size_t k = 0; k < script.segments[s].step_count; k++){
                    const StoryStep& step = script.step(script.segments[s], k);
                    brocks += step.type == StepType::BATTLE && std::string(step.label) == brock().gym_leader ? 1 : 0;
                    saves_after += step.type == StepType::SAVE && brocks == 1 ? 1 : 0;
                    check(step.type != StepType::SAVE || brocks == 1, "a save before the badge");
                }
            }
            check.same(brocks, 1, "battles with Brock");
            check.same(saves_after, 1, "saves after the badge");
        }
        //  Misty: the same. And no other save, and the two stones on the way.
        {
            const StoryScript& second = misty().script();
            int mistys = 0;
            int saves = 0;
            int stones = 0;
            for (size_t s = 0; s < second.segment_count; s++){
                for (size_t k = 0; k < second.segments[s].step_count; k++){
                    const StoryStep& step = second.step(second.segments[s], k);
                    mistys += step.type == StepType::BATTLE && std::string(step.label) == misty().gym_leader ? 1 : 0;
                    if (step.type == StepType::SAVE){
                        saves++;
                        check(mistys == 1, "a save before the badge of Misty");
                    }
                    if (step.type == StepType::TALK && std::string(step.label).find("Moon Stone") != std::string::npos){
                        stones++;
                        check.same(second.segments[s].id, "TO_CERULEAN", "the way with the stones");
                    }
                }
            }
            check.same(mistys, 1, "battles with Misty");
            check.same(saves, 1, "saves after her badge");
            check.same(stones, 2, "Moon Stones");
        }

        //  The AutoStory ends its segment C1_02 where this starts, and starts the
        //  next one there. After Brock it goes on from the nurse of Pewter City.
        //  After Misty from the one of Cerulean City.
        bool after_brock = false;
        bool after_misty = false;
        for (size_t s = 0; s < story.segment_count; s++){
            if (std::string(story.segments[s].id) == "C3_01_TO_VERMILION"){
                const StoryStep& step = story.step(story.segments[s], 0);
                after_misty = step.type == StepType::WALK &&
                    story.leg_start(story.leg(step.leg)) == "Cerulean City Pokemon Center 1F (7, 4)";
            }
            if (std::string(story.segments[s].id) == "C2_01_RUNNING_SHOES_ROUTE3"){
                const StoryStep& step = story.step(story.segments[s], 0);
                after_brock = step.type == StepType::WALK &&
                    story.leg_start(story.leg(step.leg)) == "Pewter City Pokemon Center 1F (7, 4)";
            }
        }
        check(after_brock, "the Auto Story goes on after Brock from the nurse of Pewter City");
        check(after_misty, "the Auto Story goes on after Misty from the nurse of Cerulean City");
        for (size_t s = 0; s < story.segment_count; s++){
            if (std::string(story.segments[s].id) != "C1_03_VIRIDIAN_FOREST"){
                continue;
            }
            check(s > 0 && std::string(story.segments[s - 1].id) == "C1_02_GRIND_ROUTE2", "the segment before it");
            for (size_t k = 0; k < story.segments[s].step_count; k++){
                const StoryStep& step = story.step(story.segments[s], k);
                if (step.type == StepType::WALK){
                    check.same(story.leg_start(story.leg(step.leg)), nurse, "the Auto Story goes on from");
                    return check.result();
                }
            }
        }
        check(false, "the Auto Story has no segment C1_03_VIRIDIAN_FOREST");
        return check.result();
    }

private:
    //  Where the player stands outside.
    static StoryTile door_of(const OakPart& part, const OakStage& stage){
        const StoryScript& script = part.script();
        for (size_t s = 0; s < script.segment_count; s++){
            if (std::string(script.segments[s].id) == stage.door_segment){
                return story_leg_start_tile(script, script.leg(script.step(script.segments[s], 1).leg));
            }
        }
        return StoryTile();
    }
    static void trips_of(Checks& check, const StoryScript& script, const std::map<std::string, std::string>& ends){
        const std::string nurse = " Pokemon Center 1F (7, 4)";
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            const std::string id = segment.id;
            const StoryLeg* first = nullptr;
            const StoryLeg* last = nullptr;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::WALK){
                    last = &script.leg(step.leg);
                    first = first == nullptr ? last : first;
                }
                if (step.type == StepType::GRIND){
                    first = &script.leg(script.leg_list(step.legs_a).front());
                    last = &script.leg(script.leg_list(step.legs_b).back());
                    const StoryTile there = story_leg_end_tile(script, script.leg(script.leg_list(step.legs_a).back()));
                    const StoryTile again = story_leg_end_tile(script, script.leg(script.leg_list(step.legs_c).back()));
                    check(there.words() == again.words(), id + ": the second way to the grass");
                }
            }
            check(last != nullptr, id + ": a walk");
            if (last != nullptr){
                const auto way = ends.find(id);
                const StoryTile end = story_leg_end_tile(script, *last);
                check(
                    end.known && end.words() == (way == ends.end() ? script.leg_start(*first) : way->second + nurse),
                    id + " ends at " + end.words()
                );
            }
        }
    }
};


class Test_OakNumbers : public UnitTest{
public:
    Test_OakNumbers()
        : UnitTest("PokemonFRLG::OakChallenge - experience and battles")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        const OakPart& part = brock();
        //  experience_tables.h
        check.same(oak_exp(OakGrowth::MEDIUM_SLOW, 1), 0, "level 1");
        check.same(oak_exp(OakGrowth::MEDIUM_SLOW, 8), 314, "medium slow, level 8");
        check.same(oak_exp(OakGrowth::MEDIUM_SLOW, 16), 2535, "medium slow, level 16");
        check.same(oak_exp(OakGrowth::MEDIUM_SLOW, 32), 27021, "medium slow, level 32");
        check.same(oak_exp(OakGrowth::MEDIUM_SLOW, 36), 40007, "medium slow, level 36");
        check.same(oak_exp(OakGrowth::MEDIUM_FAST, 10), 1000, "medium fast, level 10");
        check.same(oak_exp(OakGrowth::MEDIUM_FAST, 28), 21952, "medium fast, level 28");
        check.same(oak_exp(OakGrowth::FAST, 20), 6400, "fast, level 20");
        check.same(oak_exp(OakGrowth::SLOW, 20), 10000, "slow, level 20");

        //  The experience of a battle at the training place: its wild Pokemon,
        //  each as often as it comes.
        for (const OakPart& each : oak_challenge_parts()){
            const auto stage = std::find_if(each.stages.begin(), each.stages.end(), [](const OakStage& one){
                return one.training_segment[0] != '\0';
            });
            double alone = 0;
            double shared = 0;
            for (const Wild& wild : wild_of(stage->training_segment)){
                const int exp = wild.exp * wild.level / 7;
                alone += exp * wild.percent / 100.0;
                shared += (exp / 2) * wild.percent / 100.0;
            }
            check(std::abs(alone - each.exp_alone) < 0.01, "experience alone: " + std::to_string(alone));
            check(std::abs(shared - each.exp_shared) < 0.01, "experience shared: " + std::to_string(shared));
        }

        for (int starter = 0; starter < OAK_STARTERS; starter++){
            const int total = oak_battles_total(part, starter);
            logger.log(std::string(oak_starter_name(starter)) + ": " + std::to_string(total) + " battles, " + oak_duration(total));
            const int page = starter == 0 ? OakChallenge::PAGE_BATTLES_BULBASAUR : OakChallenge::PAGE_BATTLES;
            const int hours = starter == 0 ? OakChallenge::PAGE_HOURS_BULBASAUR : OakChallenge::PAGE_HOURS;
            check(std::abs(total * OAK_SECONDS_PER_BATTLE - hours * 3600) < 3600, "the page says " + std::to_string(hours) + " hours");
            check(std::abs(total - page) <= 50, "the page says " + std::to_string(page) + " battles, it is " + std::to_string(total));
            const int more = oak_battles_total(misty(), starter);
            logger.log("To Misty: " + std::to_string(more) + " battles, " + oak_duration(more));
        }
        check.same(oak_duration(3700), "40 h", "a long time");
        check.same(oak_duration(100), "1 h 5 min", "a short time");
        check.same(oak_duration(3), "1 min", "a very short time");

        //  Shared experience takes longer.
        for (const OakLine& line : part.lines){
            if (line.alone_from > 0 && line.forms.size() > 1){
                check(
                    oak_battles(part, line, 3, line.alone_from) > (int)(
                        (double)(oak_exp(line.growth, line.alone_from) - oak_exp(line.growth, 3)) / part.exp_alone
                    ) * 3 / 2,
                    std::string(line.forms[0].slug) + ": learning along"
                );
            }
        }
        check.same(oak_battles(part, part.lines[0], 20, 20), 0, "no level");
        check.same(oak_heal_every(part.lines[3], 4), 28, "heal: the starter fights for PIDGEY");
        check.same(oak_heal_every(part.lines[3], 8), 12, "heal: PIDGEY alone");
        check.same(oak_heal_every(part.lines[3], 12), 16, "heal: PIDGEY at level 12");
        check.same(oak_heal_every(part.lines[3], 20), 28, "heal: PIDGEOTTO");
        check.same(oak_heal_every(part.lines[0], 8), 12, "heal: the starter");

        //  One hit before the first ball.
        const OakPlace& route22 = part.stages[0].places[0];
        const OakPlace& forest = part.stages[0].places[2];
        check(oak_hit_is_safe(part, route22, "squirtle", 8, 12), "Squirtle at level 8 may hit");
        check(oak_hit_is_safe(part, route22, "bulbasaur", 8, 13), "Bulbasaur at level 8 may hit");
        check(oak_hit_is_safe(part, forest, "charmander", 9, 14), "Charmander at level 9 may hit");
        check(!oak_hit_is_safe(part, route22, "charmander", 16, 25), "Charmander at level 16 may not");
        check(!oak_hit_is_safe(part, forest, "blastoise", 36, 80), "Blastoise may not");
        check(!oak_hit_is_safe(part, route22, "squirtle", 8, -1), "not without its Attack");
        check(!oak_hit_is_safe(part, route22, "mew", 8, 12), "not with another lead");
        return check.result();
    }
};


class Test_OakDecisions : public UnitTest{
public:
    Test_OakDecisions()
        : UnitTest("PokemonFRLG::OakChallenge - what to do next")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const OakPart& part = brock();
        const std::vector<std::string> firsts{"pidgey", "rattata", "spearow", "mankey", "caterpie", "weedle", "pikachu"};

        auto start = [&](std::vector<OakMember> party){
            OakState state;
            state.starter = oak_starter_in(part, party);
            state.party = std::move(party);
            for (const OakMember& member : state.party){
                oak_seen(part, state.table, member.slug);
            }
            return state;
        };
        auto had = [&](OakState& state, const std::vector<std::string>& species){
            for (const std::string& slug : species){
                state.table.set(slug, OakStatus::CAUGHT);
            }
        };
        auto is = [&](const OakState& state, OakDo what, const std::string& name){
            const OakNext next = oak_next(part, state);
            check.same((int64_t)next.what, (int64_t)what, name);
            return next;
        };

        //  A new challenge: balls first.
        OakState state = start({{"squirtle", 8}});
        check.same(state.starter, 1, "the starter");
        check.same(is(state, OakDo::BUY, "balls first").count, 15, "balls for seven");
        state.bought = true;
        check.same((int64_t)is(state, OakDo::CATCH, "then Route 22").place, 0, "the first place");
        state.can_buy = false;
        state.bought = false;
        is(state, OakDo::CATCH, "without the Mart: with the balls in the bag");
        state.no_balls = true;
        check(!is(state, OakDo::STUCK, "no ball, no Mart").why.empty(), "it says why");
        state.can_buy = true;
        is(state, OakDo::BUY, "no ball: to the Mart");
        state.no_balls = false;
        state.bought = true;

        //  The places one by one. RATTATA is caught where it comes first.
        had(state, {"mankey", "spearow"});
        check.same((int64_t)is(state, OakDo::CATCH, "RATTATA").place, 0, "still Route 22");
        had(state, {"rattata"});
        check.same((int64_t)is(state, OakDo::CATCH, "PIDGEY").place, 1, "Route 1");
        had(state, {"pidgey"});
        check.same((int64_t)is(state, OakDo::CATCH, "the forest").place, 2, "Viridian Forest");
        state.bought = false;
        is(state, OakDo::CATCH, "after a restart: no new balls while the bag has some");
        state.no_balls = true;
        check.same(is(state, OakDo::BUY, "out of balls").count, 7, "balls for three");
        state.no_balls = false;

        //  A METAPOD of the forest is no CATERPIE.
        {
            OakState other = start({{"squirtle", 8}, {"metapod", 5}, {"pidgeotto", 18}});
            check(other.table.had("metapod") && !other.table.had("caterpie"), "METAPOD does not prove CATERPIE");
            check(other.table.had("pidgeotto") && other.table.had("pidgey"), "PIDGEOTTO proves PIDGEY");
            check(!other.table.had("pidgeot"), "PIDGEOTTO is no PIDGEOT");
            OakState third = start({{"squirtle", 8}, {"butterfree", 10}});
            check(third.table.had("metapod") && !third.table.had("caterpie"), "BUTTERFREE was a METAPOD");
        }

        //  Everything caught: the starter first, up to its second form.
        state = start({{"squirtle", 9}, {"mankey", 4}, {"rattata", 3}, {"pidgey", 3}, {"spearow", 5}, {"caterpie", 4}});
        had(state, firsts);
        OakNext next = is(state, OakDo::TRAIN, "the starter trains");
        check.same(next.slot, 1, "the starter's place");
        check.same(next.level, 16, "to its second form");
        //  Then the one that is closest to its next form.
        state.party[0] = {"wartortle", 16};
        state.table.set("wartortle", OakStatus::EVOLVED);
        next = is(state, OakDo::TRAIN, "the shortest way");
        check.same(next.slot, 6, "CATERPIE");
        check.same(next.level, 7, "to METAPOD");
        state.party[5] = {"metapod", 7};
        state.table.set("metapod", OakStatus::EVOLVED);
        check.same(is(state, OakDo::TRAIN, "METAPOD goes on").level, 10, "to BUTTERFREE");
        //  It did not evolve when it got there: the next level.
        state.party[5] = {"metapod", 10};
        check.same(is(state, OakDo::TRAIN, "no evolution at level 10").level, 11, "one more level");

        //  CATERPIE's line is done: its place is free for the one in the box.
        state.party[5] = {"butterfree", 10};
        state.table.set("butterfree", OakStatus::EVOLVED);
        is(state, OakDo::LOOK_IN_PC, "where is WEEDLE?");
        state.boxes_known = true;
        state.boxes = {{"pikachu", 3}, {"weedle", 4}, {"", -1}};
        next = is(state, OakDo::TAKE_OUT, "WEEDLE comes out");
        check.same(next.slug, "weedle", "out of the box");
        check.same(next.slot, 6, "BUTTERFREE goes in");
        //  Not there: the others go on, and the end says so.
        state.boxes = {{"pikachu", 3}};
        is(state, OakDo::TRAIN, "no WEEDLE in the boxes");
        for (const std::string& slug : oak_species(part, 1)){
            if (slug != "kakuna" && slug != "beedrill" && !state.table.had(slug)){
                state.table.set(slug, OakStatus::EVOLVED);
            }
        }
        next = is(state, OakDo::STUCK, "only WEEDLE's line is left");
        check(next.why.find("Kakuna") != std::string::npos, "it names it: " + next.why);
        state.table.set("kakuna", OakStatus::EVOLVED);
        state.table.set("beedrill", OakStatus::EVOLVED);
        is(state, OakDo::DONE, "everything");
        check(oak_missing(part, state).empty(), "nothing is missing");
        check.same(oak_battles_left(part, state), 0, "no battles left");
        //  Then Brock, with the starter in front.
        state.gym = OakGym::TO_DO;
        is(state, OakDo::GYM, "then Brock");
        check(oak_left_text(part, state).find("Brock") != std::string::npos, oak_left_text(part, state));
        std::swap(state.party[0], state.party[2]);
        check.same(is(state, OakDo::SWAP, "the starter leads to Brock").slot, 3, "from its place");
        std::swap(state.party[0], state.party[2]);
        state.gym = OakGym::BEATEN;
        is(state, OakDo::DONE, "Brock too");
        check(
            oak_summary(state, OakEnd::DONE, "").find("Brock is beaten. The player stands in front of the nurse of Pewter City.")
                != std::string::npos,
            oak_summary(state, OakEnd::DONE, "")
        );

        //  The one that trained is still in front (a restart): the starter back.
        state = start({{"pidgey", 9}, {"mankey", 4}, {"ivysaur", 17}});
        next = is(state, OakDo::SWAP, "the starter to the front");
        check.same(next.slot, 3, "from where it is");
        //  Not at all there.
        state = start({{"pidgey", 9}});
        check.same(state.starter, -1, "no starter");

        //  A free place in the party, and one of a line is nowhere: not to the PC.
        state = start({{"wartortle", 16}, {"mankey", 4}});
        had(state, firsts);
        is(state, OakDo::TRAIN, "what is there trains");
        state.party.pop_back();
        for (const char* slug : {"blastoise"}){
            state.table.set(slug, OakStatus::EVOLVED);
        }
        is(state, OakDo::STUCK, "a party with places free");

        //  What the table has and the game does not.
        state = start({{"wartortle", 16}, {"metapod", 7}, {"raticate", 20}, {"abra", 7}});
        check(oak_unproven(part, state).empty(), "what is there is borne out");
        had(state, {"caterpie"});
        check(oak_unproven(part, state).empty(), "METAPOD bears out CATERPIE");
        state.table.set("butterfree", OakStatus::EVOLVED);
        state.table.set("blastoise", OakStatus::EVOLVED);
        state.table.set("venusaur", OakStatus::EVOLVED);
        had(state, {"pikachu", "mankey"});
        state.table.set("pidgey", OakStatus::SKIP);
        check(
            oak_unproven(part, state) == std::vector<std::string>{"blastoise", "mankey", "butterfree", "pikachu"},
            "four are not there: " + std::to_string(oak_unproven(part, state).size())
        );
        state.boxes = {{"primeape", 28}, {"pikachu", 3}, {"butterfree", 10}};
        check.same((int64_t)oak_unproven(part, state).size(), 4, "the boxes are not known");
        state.boxes_known = true;
        check(oak_unproven(part, state) == std::vector<std::string>{"blastoise"}, "the boxes bear out the others");

        //  A Pokemon of the player's own makes room last.
        state = start({{"wartortle", 16}, {"abra", 7}, {"pikachu", 4}, {"mankey", 4}, {"rattata", 3}, {"pidgey", 3}});
        had(state, firsts);
        state.boxes_known = true;
        state.boxes = {{"weedle", 4}, {"spearow", 5}, {"caterpie", 4}};
        next = is(state, OakDo::TAKE_OUT, "PIKACHU makes room");
        check.same(next.slot, 3, "PIKACHU");
        check(next.slug == "weedle" || next.slug == "caterpie", "for one that is done soon");
        state.party[2] = {"weedle", 4};
        next = is(state, OakDo::TAKE_OUT, "ABRA makes room");
        check.same(next.slot, 2, "ABRA");

        //  What is left.
        state = start({{"bulbasaur", 8}});
        check(std::abs(oak_battles_left(part, state) - oak_battles_total(part, 0)) <= 3, "all of it is left");
        check(oak_left_text(part, state).rfind("18 species left, about ", 0) == 0, oak_left_text(part, state));
        return check.result();
    }
};


class Test_OakTable : public UnitTest{
public:
    Test_OakTable()
        : UnitTest("PokemonFRLG::OakChallenge - the table in the settings")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const OakPart& part = brock();
        const std::vector<OakPart>& parts = oak_challenge_parts();
        OakChallengeTable table(parts);
        check.same((int64_t)table.table().size(), 19 + 36, "rows");
        check.same((int64_t)table.make_header().size(), (int64_t)table.table().front()->make_cells().size(), "columns");
        for (int starter = 0; starter < OAK_STARTERS; starter++){
            table.show_starter(starter);
            for (const StaticTableRow* each : table.table()){
                const OakChallengeRow& row = static_cast<const OakChallengeRow&>(*each);
                check(!row.species.text().empty() && !row.source.text().empty(), row.slug() + " has its texts");
                check(starter > 0 ||
                    (OakStatus)row.status == (row.slug() == "wigglytuff" || row.slug() == "clefable"
                        ? OakStatus::SKIP : OakStatus::TODO),
                    row.slug() + ": at first"
                );
                const std::string source = row.source.text();
                if (row.slug() == "nidoking"){
                    check(source == "Moon Stone" && row.battles.text().empty() && row.time.text().empty(), "a stone: " + source);
                }else if (row.slug() == "sandshrew"){
                    check.same(source, "Route 4 (LeafGreen)", "one of LeafGreen");
                }else if (row.slug() == "mr-mime"){
                    check.same(source, "Route 2, for an Abra", "a trade");
                }else if (row.slug() == "spearow"){
                    check.same(source, "Route 22", "the first place");
                }
            }
            const OakChallengeRow& last = static_cast<const OakChallengeRow&>(*table.table()[2]);
            check.same(last.source.text(), starter == 0 ? "Level 32" : "Level 36", "the last form");

            //  Written, into the settings, out of them, read.
            OakChallengeTable fresh(parts);
            check(fresh.read(starter).get("clefable") == OakStatus::SKIP, "no stone for it");
            OakTable progress;
            std::vector<std::string> species = oak_species(part, starter);
            for (const std::string& slug : oak_species(misty(), starter, OakVersion::LEAFGREEN)){
                if (std::find(species.begin(), species.end(), slug) == species.end()){
                    species.push_back(slug);
                }
            }
            for (size_t i = 0; i < species.size(); i++){
                progress.set(species[i], i % 3 == 0 ? OakStatus::EVOLVED : i % 3 == 1 ? OakStatus::CAUGHT : OakStatus::TODO);
            }
            table.write(progress, starter);
            const std::string text = table.to_json().dump();
            OakChallengeTable other(parts);
            other.load_json(parse_json(text));
            const OakTable back = other.read(starter);
            for (const std::string& slug : species){
                check(back.get(slug) == progress.get(slug), slug + " comes back from the settings");
            }
            //  A later version with other rows, or a damaged file.
            other.load_json(parse_json("[{\"slug\": \"missingno\", \"Status\": \"caught\"}, 5, {\"slug\": \"pidgey\"}]"));
            other.load_json(parse_json("{}"));
            check(other.read(starter).get("pidgey") == progress.get("pidgey"), "other rows change nothing");
        }

        //  The page: its options with their settings, there and back.
        OakChallenge page;
        const std::string settings = page.to_json().dump();
        check(settings.find("\"starter-3\"") != std::string::npos && settings.find("\"weedle\"") != std::string::npos, "the page has the table");
        page.load_json(parse_json(settings));
        check.same(page.to_json().dump(), settings, "the page's settings");
        check(page.check_validity().empty(), "the page's settings are valid");
        //  The option for where it is: each stage of each part has its name there.
        std::set<std::string> slugs;
        for (const OakPart& each : parts){
            for (const OakStage& stage : each.stages){
                check(slugs.insert(stage.slug).second, std::string(stage.slug) + ": a name of its own");
                std::string there = settings;
                const std::string first = "\"viridian-city\"";
                check(there.find(first) != std::string::npos, "it starts in Viridian City");
                there.replace(there.find(first), first.size(), "\"" + std::string(stage.slug) + "\"");
                page.load_json(parse_json(there));
                check.same(page.to_json().dump(), there, std::string("the page's settings in ") + stage.where);
            }
        }
        return check.result();
    }
};


class Test_OakPlay : public UnitTest{
public:
    Test_OakPlay()
        : UnitTest("PokemonFRLG::OakChallenge - the whole challenge")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        try{
            for (int starter = 0; starter < OAK_STARTERS; starter++){
                uint64_t battles = 0;
                int done = 0;
                constexpr int GAMES = 10;
                for (int seed = 0; seed < GAMES; seed++){
                    const std::string name = std::string(oak_starter_name(starter)) + ", game " + std::to_string(seed);
                    PretendGame game(starter, (uint64_t)(100 * starter + seed));
                    const Run run = play(game, OakTable(), OakRules(), true, seed % 2 == 0 ? OakGym::TO_DO : OakGym::OFF);
                    if (run.end == OakEnd::STUCK && game.world.balls == 0 && game.world.money < OAK_BALL_PRICE){
                        //  Bad luck with the balls: it said so, and all was saved.
                        check(run.why.find("no Poke Ball left") != std::string::npos, name + ": " + run.why);
                        check(game.saved.dex == game.world.dex, name + ": saved before it stopped");
                        continue;
                    }
                    done++;
                    check.same((int64_t)run.end, (int64_t)OakEnd::DONE, name + ": the end (" + run.why + ")");
                    check(everything(game.saved, starter), name + ": everything is in the save");
                    check(oak_missing(brock(), run.state).empty(), name + ": the table is full");
                    for (const std::string& slug : oak_species(brock(), starter)){
                        check(game.kept.had(slug), name + ": " + slug + " is kept in the table");
                    }
                    check.same((int64_t)game.world.party.size(), 6, name + ": the party");
                    check.same((int64_t)game.world.box.size(), 2, name + ": the boxes");
                    check.same((int64_t)game.catches, 7, name + ": catches");
                    check.same((int64_t)run.counts.caught, 7, name + ": catches counted");
                    check.same((int64_t)run.counts.evolved, 11, name + ": evolutions counted");
                    check(game.world.party.front().slug == oak_species(brock(), starter)[2], name + ": the starter leads");
                    check.same(game.gym_visits, seed % 2 == 0 ? 1 : 0, name + ": to Brock");
                    check(run.state.gym == (seed % 2 == 0 ? OakGym::BEATEN : OakGym::OFF), name + ": Brock");
                    battles += game.fought;
                }
                check(done >= GAMES / 2, std::string(oak_starter_name(starter)) + ": most games come to the end");
                //  The numbers of the page.
                const double average = (double)battles / std::max(1, done);
                const double page = oak_battles_total(brock(), starter);
                logger.log(
                    std::string(oak_starter_name(starter)) + ": " + std::to_string((int)average) + " battles in the game, " +
                    std::to_string((int)page) + " worked out, " + std::to_string(done) + " of " + std::to_string(GAMES) + " games done."
                );
                check(average > page * 0.95 && average < page * 1.1, "battles: " + std::to_string(average));
            }
        }catch (std::runtime_error& e){
            return UnitTestResult(std::string("The pretend game: ") + e.what());
        }
        return check.result();
    }
};


class Test_OakStops : public UnitTest{
public:
    Test_OakStops()
        : UnitTest("PokemonFRLG::OakChallenge - losses, restarts and stops")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        try{
            //  The party faints now and then: on from the nurse. (The money goes
            //  too: enough of it here.)
            for (int seed = 0; seed < 5; seed++){
                PretendGame game(seed % 3, (uint64_t)(1000 + seed));
                game.world.balls = 60;
                game.loss = 0.01;
                const Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "with losses");
                check(run.counts.losses > 5, "there were losses");
                check(everything(game.saved, seed % 3), "everything in spite of them");
            }
            //  Always: it gives up.
            {
                PretendGame game(1, 1);
                game.world.balls = 60;
                game.loss = 0.9;
                check.same((int64_t)play(game, OakTable()).end, (int64_t)OakEnd::LOSSES, "loses all the time");
                check(game.fought < 200, "it gives up soon");
            }

            //  The console is turned off again and again. Each time the game
            //  goes on from its save, and the program from its settings.
            for (int seed = 0; seed < 6; seed++){
                const int starter = seed % 3;
                PretendGame game(starter, (uint64_t)(2000 + seed));
                game.world.balls = game.saved.balls = 60;
                if (seed >= 3){
                    //  Also after a stop by the player, who did not save.
                    game.loss = 0.002;
                }
                std::mt19937 random((uint32_t)seed);
                OakTable table;
                int restarts = 0;
                OakEnd end = OakEnd::STUCK;
                while (restarts < 60){
                    //  (At least so many battles as one save takes.)
                    game.cut_after = 150 + (int)(random() % 400);
                    try{
                        end = play(game, table).end;
                        break;
                    }catch (const PowerCut&){
                        restarts++;
                        game.restart();
                        //  Through the settings file.
                        OakChallengeTable page(oak_challenge_parts());
                        page.write(game.kept, starter);
                        OakChallengeTable again(oak_challenge_parts());
                        again.load_json(parse_json(page.to_json().dump()));
                        table = again.read(starter);
                    }
                }
                logger.log("Turned off " + std::to_string(restarts) + " times, " + std::to_string(game.fought) + " battles.");
                check.same((int64_t)end, (int64_t)OakEnd::DONE, "turned off " + std::to_string(restarts) + " times");
                check(restarts > 5, "it was turned off");
                check(everything(game.saved, starter), "everything in spite of it");
                check.same(game.catches, 7, "nothing is caught twice");
            }

            //  A program that was stopped in the middle of a training: the one
            //  that trains is in front, the starter in its place.
            {
                PretendGame game(0, 5);
                game.world.balls = 60;
                game.cut_after = 700;
                try{
                    play(game, OakTable());
                }catch (const PowerCut&){}
                check(game.world.party.front().slug != "ivysaur" && game.world.party.size() == 6, "stopped with another one in front");
                World as_is = game.world;
                const OakTable table = game.kept;
                game.restart();
                game.world = as_is;
                check.same((int64_t)play(game, table).end, (int64_t)OakEnd::DONE, "on from there");
                check(game.world.party.front().slug == "venusaur", "the starter leads again");
            }

            //  The stop button: at the nurse, saved.
            {
                PretendGame game(2, 6);
                game.world.balls = 60;
                game.stop_after = 500;
                const Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::BUTTON, "the button");
                check(game.fought < 500 + (uint64_t)OakSession::BATTLES_PER_TRIP, "soon after the button");
                check(game.saved.party.size() == game.world.party.size() && game.saved.dex == game.world.dex, "saved");
                game.stop_after = 0;
                game.restart();
                check.same((int64_t)play(game, game.kept).end, (int64_t)OakEnd::DONE, "and on");
            }

            //  Brock: a loss on the way is tried again. One in Pewter City ends the
            //  program there. And one who was beaten before does not battle.
            {
                PretendGame game(2, 9);
                game.world.balls = 60;
                game.gym_losses = 2;
                Run run = play(game, OakTable(), OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "losses on the way to Brock: " + run.why);
                check.same((int64_t)run.counts.losses, 2, "two losses");
                check.same(game.gym_visits, 3, "three ways to Brock");
                check.same(game.gym_saves, 1, "the save in the gym");
                check(run.state.gym == OakGym::BEATEN, "Brock is beaten");
            }
            {
                PretendGame game(2, 9);
                game.world.balls = 60;
                game.gym_loss_there = true;
                Run run = play(game, OakTable(), OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "a loss against Brock");
                check(run.why.find("The party fainted in Pewter City") != std::string::npos, "it says where: " + run.why);
                check(everything(game.saved, 2), "everything is saved before Brock");
                check.same((int64_t)run.counts.losses, 1, "one loss");
                check(game.saved.stage == 0 && game.saved.part == 0, "saved in front of the nurse before that");
                //  In front of the nurse of Pewter City, with the same end.
                game.gym_loss_there = false;
                game.saved = game.world;
                game.restart();
                run = play(game, game.kept, OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "past the end");
                check(run.why.find("How far") != std::string::npos, "it names the option: " + run.why);
            }
            {
                PretendGame game(2, 9);
                game.world.balls = 60;
                game.brock_beaten = true;
                Run run = play(game, OakTable(), OakRules(), true, OakGym::TO_DO);
                check(run.end == OakEnd::DONE && run.state.gym == OakGym::NO_BATTLE, "Brock was beaten before");
                check(
                    oak_summary(run.state, run.end, run.why).find("no battle with Brock") != std::string::npos,
                    "it says that there was no battle"
                );
            }
            {
                //  The stop button before the way to him.
                PretendGame game(2, 9);
                game.world.balls = 60;
                Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "everything before Brock");
                check.same(game.gym_visits, 0, "Brock is left to the player");
                game.restart();
                game.stop_after = 1;
                run = play(game, game.kept, OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::BUTTON, "the button before Brock");
                check.same(game.gym_visits, 0, "not to Brock after the button");
                //  And on: to him at once.
                const uint64_t fought = game.fought;
                game.stop_after = 0;
                game.restart();
                run = play(game, game.kept, OakRules(), true, OakGym::TO_DO);
                check(run.end == OakEnd::DONE && run.state.gym == OakGym::BEATEN, "then Brock");
                check.same((int64_t)game.fought, (int64_t)fought, "no training for it");
            }

            //  Without saving: the table is kept all the same, the game not.
            {
                PretendGame game(1, 7);
                game.world.balls = 60;
                game.saves = false;
                OakRules rules;
                rules.save = false;
                check.same(
                    (int64_t)play(game, OakTable(), rules, true, OakGym::TO_DO).end, (int64_t)OakEnd::DONE, "without saving"
                );
                check.same(game.times_saved, 0, "saves");
                check(game.kept.had("blastoise"), "the table is kept");
            }
            //  Saves: not after every trip.
            {
                PretendGame often(1, 8);
                often.world.balls = 60;
                PretendGame rarely(1, 8);
                rarely.world.balls = 60;
                OakRules rules;
                rules.save_every = 1000;
                play(often, OakTable());
                play(rarely, OakTable(), rules);
                logger.log("Saves: " + std::to_string(often.times_saved) + ", every 1000 battles: " + std::to_string(rarely.times_saved));
                check(rarely.times_saved < often.times_saved / 2, "\"every so many battles\" counts");
                check(rarely.times_saved >= 12, "each evolution is saved");
            }
        }catch (std::runtime_error& e){
            return UnitTestResult(std::string("The pretend game: ") + e.what());
        }
        return check.result();
    }
};


class Test_OakOdd : public UnitTest{
public:
    Test_OakOdd()
        : UnitTest("PokemonFRLG::OakChallenge - balls, shinies and odd parties")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        try{
            //  No money and few balls: it says what is missing.
            {
                PretendGame game(1, 20);
                game.world.balls = 2;
                game.world.money = 100;
                const Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no money");
                check(run.why.find("no Poke Ball left") != std::string::npos, "it says so: " + run.why);
                const std::string text = oak_summary(run.state, run.end, run.why);
                check(text.find("Still to do: ") != std::string::npos && text.find("Pikachu") != std::string::npos, text);
                check(game.world.dex == game.saved.dex, "what was caught is saved");
                //  The player brings balls: it goes on.
                game.restart();
                game.world.balls = 60;
                check.same((int64_t)play(game, game.kept).end, (int64_t)OakEnd::DONE, "with new balls");
            }
            //  The Mart is not allowed.
            {
                PretendGame game(1, 21);
                game.world.balls = 0;
                const Run run = play(game, OakTable(), OakRules(), false);
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no Mart");
                check.same(game.bought, 0, "balls bought");
                check.same(game.world.money, 3000, "money");
            }
            //  The money is not read: it buys all the same, and does not buy
            //  for ever.
            {
                PretendGame game(1, 22);
                game.world.balls = 0;
                game.world.money = 400;
                game.unread_money = true;
                const Run run = play(game, OakTable());
                check(run.end == OakEnd::STUCK && game.world.balls == 0, "no money that was read");
            }

            //  A shiny is caught: saved, and the end. With the option off: on.
            {
                PretendGame game(0, 23);
                game.world.balls = 60;
                game.shiny_after = 3;
                const Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::SHINY, "a shiny");
                check(game.saved.dex.size() == 4 && game.saved.dex == game.world.dex, "the shiny is saved");
                PretendGame other(0, 23);
                other.world.balls = 60;
                other.shiny_after = 3;
                OakRules rules;
                rules.stop_at_shiny = false;
                check.same((int64_t)play(other, OakTable(), rules).end, (int64_t)OakEnd::DONE, "on after a shiny");
            }

            //  An evolution that did not happen comes a level later. Never: it
            //  stops instead of training for ever.
            {
                PretendGame game(2, 24);
                game.world.balls = 60;
                game.misses = 2;
                check.same((int64_t)play(game, OakTable()).end, (int64_t)OakEnd::DONE, "evolutions that come late");
                PretendGame never(2, 24);
                never.world.balls = 60;
                never.misses = 1000;
                const Run run = play(never, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no evolution at all");
                check(run.why.find("does not evolve") != std::string::npos, run.why);
                PretendGame stuck(2, 24);
                stuck.world.balls = 60;
                stuck.stuck_level = true;
                check(play(stuck, OakTable()).why.find("stays at level 9") != std::string::npos, "no experience at all");
            }

            //  Begun by hand: some are there already, in the party, in the box
            //  (the table does not know), and only in the player's word.
            {
                PretendGame game(1, 25);
                game.world.balls = 60;
                game.world.party = {
                    PretendGame::make("pidgeotto", 20), PretendGame::make("wartortle", 18), PretendGame::make("kakuna", 5),
                };
                game.world.box = {PretendGame::make("rattata", 12)};
                game.world.dex = {"squirtle", "wartortle", "pidgey", "pidgeotto", "kakuna", "rattata", "weedle", "beedrill"};
                game.saved = game.world;
                OakTable table;
                table.set("weedle", OakStatus::CAUGHT);
                table.set("beedrill", OakStatus::EVOLVED);
                const Run run = play(game, table);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "begun by hand: " + run.why);
                check(everything(game.saved, 1), "everything");
                check(game.catches == 4, "only what is missing is caught");
                bool said = false;
                for (const std::string& text : game.said){
                    said |= text == "Rattata: the player has it already.";
                }
                check(said, "the ball mark tells of RATTATA");
            }
            //  The player's word counts with "Skip" only.
            {
                PretendGame game(1, 25);
                game.world.balls = 60;
                game.world.party.push_back(PretendGame::make("kakuna", 5));
                game.world.dex = {"squirtle", "kakuna", "weedle", "beedrill"};
                PretendGame skips = game;
                OakTable table;
                table.set("weedle", OakStatus::SKIP);
                table.set("beedrill", OakStatus::EVOLVED);
                Run run = play(game, table);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a BEEDRILL that is not there: " + run.why);
                check(count_of(game.world, "beedrill") == 1, "KAKUNA trains for it");
                check(oak_summary(run.state, run.end, "").find("Skipped: Weedle.") != std::string::npos, "WEEDLE is skipped");
                table.set("beedrill", OakStatus::SKIP);
                run = play(skips, table);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a BEEDRILL to skip: " + run.why);
                check(count_of(skips.world, "beedrill") == 0 && count_of(skips.world, "kakuna") == 1, "KAKUNA is left alone");
            }
            //  Everything is done: nothing at all to do. With a new game, the
            //  table of the last one counts for nothing.
            for (int starter = 0; starter < OAK_STARTERS; starter++){
                PretendGame game(starter, 26);
                game.world.balls = 60;
                Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "the first game");
                const OakTable table = game.kept;
                const int saved = game.times_saved;
                game.restart();
                run = play(game, table);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a full table");
                check.same(game.times_saved, saved, "nothing to save");
                check(oak_summary(run.state, run.end, "").find("Registered (19): ") != std::string::npos, "the list");

                for (int next = 0; next < OAK_STARTERS; next++){
                    PretendGame other(next, 260);
                    other.world.balls = 60;
                    run = play(other, table, OakRules(), true, OakGym::TO_DO);
                    check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a new game with the old table: " + run.why);
                    check(everything(other.saved, next), "everything in the new game, too");
                    check.same(other.catches, 7, "catches in the new game");
                    check.same(other.gym_visits, 1, "to Brock in the new game");
                }
            }
            //  A table that is ahead of the game (it was not saved): PIKACHU was
            //  caught and RATTATA had evolved.
            {
                PretendGame game(1, 30);
                game.world.balls = 60;
                game.world.party.push_back(PretendGame::make("rattata", 15));
                game.world.dex.insert("rattata");
                OakTable table;
                table.set("squirtle", OakStatus::CAUGHT);
                table.set("rattata", OakStatus::CAUGHT);
                table.set("raticate", OakStatus::EVOLVED);
                table.set("pikachu", OakStatus::CAUGHT);
                const Run run = play(game, table);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a table ahead of the game: " + run.why);
                check(everything(game.saved, 1), "everything in spite of the table");
            }
            //  Every row on "Skip": to Brock at once.
            {
                PretendGame game(0, 31);
                game.world.party = {PretendGame::make("venusaur", 32)};
                OakTable table;
                for (const std::string& slug : oak_species(brock(), 0)){
                    table.set(slug, OakStatus::SKIP);
                    game.world.dex.insert(slug);
                }
                game.saved = game.world;
                const Run run = play(game, table, OakRules(), true, OakGym::TO_DO);
                check(run.end == OakEnd::DONE && run.state.gym == OakGym::BEATEN, "only Brock: " + run.why);
                check(game.fought == 0 && game.pc_visits == 0, "nothing else before him");
            }
            //  A name in the boxes that cannot be read: the table stays.
            {
                PretendGame game(1, 32);
                game.world.party = {PretendGame::make("blastoise", 36)};
                game.world.dex.insert("wartortle");
                game.world.dex.insert("blastoise");
                game.world.box = {PretendGame::make("pikachu", 5)};
                game.unread["pikachu"] = 1000;
                OakTable table;
                for (const std::string& slug : oak_species(brock(), 1)){
                    table.set(slug, slug == "pikachu" ? OakStatus::CAUGHT : OakStatus::SKIP);
                }
                const Run run = play(game, table);
                check(run.end == OakEnd::DONE && run.state.table.had("pikachu"), "a name that is not read");
                check.same(game.fought, (uint64_t)0, "nothing is caught again");
            }
            //  It came on a trip that ended with an error, and was not saved: the
            //  table is not kept without the game.
            {
                PretendGame game(1, 33);
                game.world.party.push_back(PretendGame::make("pikachu", 4));
                game.world.dex.insert("pikachu");
                game.brock_beaten = true;
                OakTable table;
                for (const std::string& slug : oak_species(brock(), 1)){
                    if (slug != "pikachu"){
                        table.set(slug, OakStatus::SKIP);
                    }
                }
                check.same((int64_t)play(game, table).end, (int64_t)OakEnd::DONE, "PIKACHU was not in the table");
                check(game.kept.had("pikachu") && game.saved.dex.count("pikachu") == 1, "the game is saved with the table");
            }
            //  A purchase that brings one ball, or none: the money is still there
            //  for another one. Always none: no end to it, so it stops.
            {
                PretendGame game(1, 34);
                game.world.balls = 0;
                game.world.money = 9000;
                game.short_purchases = 2;
                game.empty_purchases = 1;
                Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "short purchases: " + run.why);
                check(game.purchases >= 4, "it bought again");
                PretendGame never(1, 34);
                never.world.balls = 0;
                never.empty_purchases = 1000;
                run = play(never, OakTable());
                check(run.end == OakEnd::STUCK && never.purchases == OakSession::MOST_EMPTY_PURCHASES, "nothing is ever bought");
            }

            //  A party without a starter, and one that cannot be read.
            {
                PretendGame game(0, 27);
                game.world.party = {PretendGame::make("pidgey", 5)};
                check.same((int64_t)play(game, OakTable()).end, (int64_t)OakEnd::NO_STARTER, "no starter");
                PretendGame blind(0, 27);
                blind.unread["bulbasaur"] = 1000;
                check.same((int64_t)play(blind, OakTable()).end, (int64_t)OakEnd::NO_STARTER, "nothing is read");
                PretendGame once(0, 27);
                once.world.balls = 60;
                once.unread["bulbasaur"] = 2;
                check.same((int64_t)play(once, OakTable()).end, (int64_t)OakEnd::DONE, "read at the third look");
                PretendGame later(0, 27);
                later.world.balls = 60;
                later.unread["raticate"] = 1000;
                const Run run = play(later, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "one that cannot be read after its training");
                check(run.why.find("could not be read") != std::string::npos, run.why);
            }

            //  The change of places in the party is missed: once, and always.
            {
                PretendGame game(0, 29);
                game.world.balls = 60;
                game.world.party.insert(game.world.party.begin(), PretendGame::make("pidgey", 5));
                game.world.dex.insert("pidgey");
                PretendGame never = game;
                game.missed_swaps = 1;
                check.same((int64_t)play(game, OakTable()).end, (int64_t)OakEnd::DONE, "a missed change of places");
                never.missed_swaps = 1000;
                const Run run = play(never, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no change of places at all");
                check(run.why.find("did not come to the front") != std::string::npos, run.why);
            }
            //  Also before the PC: the wrong one would go into the box. (A
            //  CATERPIE that the player caught first is done first, in slot 2.)
            for (int starter = 0; starter < OAK_STARTERS; starter++){
                PretendGame game(starter, 35);
                game.world.balls = 60;
                game.world.party.push_back(PretendGame::make("caterpie", 4));
                game.world.dex.insert("caterpie");
                PretendGame never = game;
                game.missed_swaps = 1;
                Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "one missed on the way to the PC: " + run.why);
                check.same(game.missed_swaps, 0, "it was missed");
                never.missed_swaps = 1000;
                run = play(never, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "always missed on the way to the PC");
                check(run.why.find("the last place of the party") != std::string::npos, run.why);
            }

            //  A full party of the player's own: they make room.
            {
                PretendGame game(0, 28);
                game.world.balls = 60;
                for (const char* slug : {"mew", "clefairy", "jigglypuff", "paras", "zubat"}){
                    game.world.party.push_back({slug, 0});
                }
                const Run run = play(game, OakTable());
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a full party: " + run.why);
                check(everything(game.saved, 0), "everything, one after the other");
            }
        }catch (std::runtime_error& e){
            return UnitTestResult(std::string("The pretend game: ") + e.what());
        }
        return check.result();
    }
};



//  ---- From Brock to Misty

class Test_OakMistyDecisions : public UnitTest{
public:
    Test_OakMistyDecisions()
        : UnitTest("PokemonFRLG::OakChallenge - what to do next, to Misty")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const OakPart& part = misty();
        auto stage_of = [&](const std::string& slug){
            for (size_t s = 0; s < part.stages.size(); s++){
                if (slug == part.stages[s].slug){
                    return s;
                }
            }
            check(false, "no stage " + slug);
            return (size_t)0;
        };
        auto had = [&](OakState& state, const std::vector<std::string>& species){
            for (const std::string& slug : species){
                state.table.set(slug, OakStatus::CAUGHT);
            }
        };
        auto is = [&](const OakState& state, OakDo what, const std::string& name){
            const OakNext next = oak_next(part, state);
            check.same((int64_t)next.what, (int64_t)what, name);
            return next;
        };
        auto place = [&](const OakState& state, const OakNext& next){
            return std::string(part.stages[state.stage].places.at(next.place).segment);
        };

        OakState state;
        state.starter = 1;
        state.part = 1;
        state.until = 1;
        state.gym = OakGym::TO_DO;
        for (const char* slug : {"wigglytuff", "clefable"}){
            state.table.set(slug, oak_first_status(slug));
        }
        had(state, oak_species(brock(), 1));
        state.party = {{"blastoise", 36}, {"raticate", 20}, {"primeape", 28}, {"fearow", 20}, {"pidgeot", 36}, {"pikachu", 4}};

        //  Nothing to do in Pewter City. In front of Mt. Moon: money, balls and
        //  the MAGIKARP (that money stays), then the grass.
        state.stage = stage_of("pewter-city");
        is(state, OakDo::WAY, "on from Pewter City");
        state.stage = stage_of("route-4");
        is(state, OakDo::EARN, "money first");
        state.earned = true;
        OakNext next = is(state, OakDo::BUY, "balls");
        check.same(next.count, 36, "balls for seven");
        check.same(next.keep, 500, "the money for MAGIKARP");
        state.bought = true;
        check.same(is(state, OakDo::GIFT, "MAGIKARP").slug, "magikarp", "the gift");
        state.can_buy = false;
        state.bought = false;
        is(state, OakDo::GIFT, "without the Mart: no trip for money either");
        had(state, {"magikarp"});
        next = is(state, OakDo::CATCH, "then the grass");
        check.same(place(state, next), "ROUTE3", "Route 3 first");
        check(next.species == std::vector<std::string>{"nidoran-m", "nidoran-f", "jigglypuff"} && next.more.empty(), "three there");
        state.no_balls = true;
        is(state, OakDo::STUCK, "no ball and no money");
        state.no_balls = false;
        had(state, {"nidoran-m", "nidoran-f", "jigglypuff", "zubat", "geodude", "paras"});
        check.same(place(state, is(state, OakDo::CATCH, "CLEFAIRY")), "MT_MOON", "in Mt. Moon");
        had(state, {"clefairy"});
        is(state, OakDo::WAY, "through Mt. Moon");

        //  Cerulean City: the other game's twin is not looked for.
        state.stage = stage_of("cerulean-rival");
        is(state, OakDo::WAY, "to the rival");
        state.stage = stage_of("cerulean-bridge");
        state.can_buy = true;
        next = is(state, OakDo::BUY, "balls again");
        //  EKANS, ODDISH, and ABRA twice: one goes for MR. MIME.
        check.same(next.count, 21, "balls for four");
        check.same(next.keep, 0, "nothing to keep");
        state.bought = true;
        next = is(state, OakDo::CATCH, "EKANS");
        check(next.species == std::vector<std::string>{"ekans"}, "no SANDSHREW in FireRed");
        {
            OakState other = state;
            other.version = OakVersion::LEAFGREEN;
            check(is(other, OakDo::CATCH, "SANDSHREW").species == std::vector<std::string>{"sandshrew"}, "no EKANS in LeafGreen");
        }
        had(state, {"ekans", "oddish"});
        next = is(state, OakDo::CATCH, "ABRA");
        check(next.species == std::vector<std::string>{"abra"} && next.more.empty(), "the first ABRA");
        had(state, {"abra"});
        is(state, OakDo::LOOK_IN_PC, "how many ABRA are there?");
        state.boxes_known = true;
        state.boxes = {{"ekans", 8}, {"abra", 9}};
        next = is(state, OakDo::CATCH, "another ABRA");
        check(next.species == std::vector<std::string>{"abra"} && next.more == next.species, "one more than the Pokedex asks for");
        state.boxes.push_back({"abra", 10});
        is(state, OakDo::WAY, "two ABRA: to Bill");
        {
            //  A KADABRA is there: one ABRA is enough.
            OakState other = state;
            other.boxes.pop_back();
            other.table.set("kadabra", OakStatus::EVOLVED);
            is(other, OakDo::WAY, "one ABRA for the trade");
            other.boxes.pop_back();
            is(other, OakDo::CATCH, "none for the trade");
            other.table.set("mr-mime", OakStatus::SKIP);
            is(other, OakDo::WAY, "no trade, no ABRA");
        }

        //  Vermilion City: SPEAROW is there for FARFETCH'D only.
        state.stage = stage_of("vermilion-city");
        state.bought = true;
        next = is(state, OakDo::CATCH, "MEOWTH");
        check.same(place(state, next), "ROUTE6", "Route 6");
        had(state, {"meowth"});
        next = is(state, OakDo::CATCH, "DROWZEE and SPEAROW");
        check.same(place(state, next), "ROUTE11", "Route 11");
        check(
            next.species == std::vector<std::string>{"drowzee", "spearow"} && next.more == std::vector<std::string>{"spearow"},
            "a SPEAROW although the Pokedex has one"
        );
        had(state, {"drowzee", "diglett"});
        state.boxes.push_back({"spearow", 15});
        //  The trades before the training: the last one of six goes.
        next = is(state, OakDo::TAKE_OUT, "SPEAROW out of the box");
        check.same(next.slug, "spearow", "for the trade");
        check(next.slot >= 2, "the starter stays");
        state.party[5] = {"spearow", 15};
        next = is(state, OakDo::TRADE, "FARFETCH'D");
        check.same(next.slot, 6, "the SPEAROW");
        check.same(place(state, next), "FARFETCHD", "his house");
        state.party[5] = {"farfetch-d", 15};
        had(state, {"farfetch-d"});
        check.same(is(state, OakDo::TAKE_OUT, "ABRA out of the box").slug, "abra", "for MR. MIME");
        state.party[5] = {"abra", 10};
        state.boxes.erase(state.boxes.begin() + 2);
        check.same(place(state, is(state, OakDo::TRADE, "MR. MIME")), "MR_MIME", "on Route 2");
        {
            //  Only one ABRA, and no KADABRA yet: it is not given away.
            OakState other = state;
            other.boxes = {{"ekans", 8}};
            check(oak_next(part, other).what != OakDo::TRADE, "the last ABRA is for KADABRA");
        }
        state.party[5] = {"mr-mime", 10};
        had(state, {"mr-mime"});
        state.boxes = {{"ekans", 8}, {"abra", 9}};

        //  What went in a trade is nowhere any more, and that is no other game.
        {
            OakState other = state;
            other.party = {{"blastoise", 36}, {"mr-mime", 10}, {"farfetch-d", 15}};
            other.boxes = {{"kadabra", 16}};
            const std::vector<std::string> unproven = oak_unproven(brock(), other);
            check(std::find(unproven.begin(), unproven.end(), "spearow") == unproven.end(), "SPEAROW went for FARFETCH'D");
            check(std::find(unproven.begin(), unproven.end(), "fearow") != unproven.end(), "FEAROW did not");
            other.party.pop_back();
            const std::vector<std::string> more = oak_unproven(brock(), other);
            check(std::find(more.begin(), more.end(), "spearow") != more.end(), "no trade, no excuse");
        }

        //  The stones: at once when the form before is there, and only for what
        //  is wanted.
        state.party[1] = {"nidorino", 16};
        had(state, {"nidorino"});
        next = is(state, OakDo::STONE, "NIDOKING");
        check.same(next.slot, 2, "NIDORINO");
        state.party[1] = {"jigglypuff", 5};
        check(oak_next(part, state).what != OakDo::STONE, "no stone for JIGGLYPUFF");
        state.table.set("wigglytuff", OakStatus::TODO);
        is(state, OakDo::STONE, "a stone for JIGGLYPUFF");
        state.no_stone = true;
        check(oak_next(part, state).what != OakDo::STONE, "no stone in the bag");
        state.table.set("wigglytuff", OakStatus::SKIP);
        state.no_stone = false;
        //  NIDORAN trains to NIDORINO, not further.
        state.party[1] = {"nidoran-f", 6};
        next = is(state, OakDo::TAKE_OUT, "someone is done sooner");
        state.party[2] = {"abra", 9};
        state.party[3] = {"ekans", 8};
        state.party[4] = {"meowth", 10};
        state.party[5] = {"drowzee", 11};
        state.boxes.clear();
        next = is(state, OakDo::TRAIN, "the shortest way");
        check(next.level == 16 || next.level == 22, "to its next form: " + std::to_string(next.level));

        //  Everything but the stones, and they were used.
        for (const std::string& slug : oak_species(part, 1)){
            if (slug != "nidoqueen" && !state.table.had(slug)){
                state.table.set(slug, OakStatus::EVOLVED);
            }
        }
        state.party[1] = {"nidorina", 16};
        is(state, OakDo::STONE, "NIDOQUEEN");
        state.no_stone = true;
        check(is(state, OakDo::STUCK, "no stone").why.find("no Moon Stone in the bag for: Nidoqueen") != std::string::npos, "it says so");
        state.table.set("nidoqueen", OakStatus::EVOLVED);
        is(state, OakDo::WAY, "back to Cerulean City");
        state.stage = stage_of("cerulean-misty");
        is(state, OakDo::GYM, "to Misty");
        state.gym = OakGym::OFF;
        is(state, OakDo::DONE, "without Misty");
        return check.result();
    }
};


class Test_OakMisty : public UnitTest{
public:
    Test_OakMisty()
        : UnitTest("PokemonFRLG::OakChallenge - from Brock to Misty")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        try{
            plays(check, logger);
            stops(check, logger);
            odd(check);
        }catch (std::runtime_error& e){
            return UnitTestResult(std::string("The pretend game: ") + e.what());
        }
        return check.result();
    }

private:
    static Run on(PretendGame& game, const OakTable& table, OakGym gym = OakGym::TO_DO, bool can_buy = true){
        return play(game, table, OakRules(), can_buy, gym, 1);
    }

    static void plays(Checks& check, Logger& logger){
        for (int starter = 0; starter < OAK_STARTERS; starter++){
            for (const OakVersion version : {OakVersion::FIRERED, OakVersion::LEAFGREEN}){
                const std::string who = std::string(oak_starter_name(starter)) + ", " + oak_version_name(version);
                uint64_t battles = 0;
                int done = 0;
                int balls_left = 1000;
                constexpr int GAMES = 10;
                for (int seed = 0; seed < GAMES; seed++){
                    const std::string name = who + ", game " + std::to_string(seed);
                    PretendGame game(starter, (uint64_t)(7000 + 100 * starter + seed));
                    game.version = version;
                    game.after_brock(starter);
                    const Run run = on(game, game.kept, seed % 2 == 0 ? OakGym::TO_DO : OakGym::OFF);
                    if (run.end == OakEnd::STUCK && game.world.balls == 0 && game.world.money < OAK_BALL_PRICE + OAK_GIFT_PRICE){
                        check(run.why.find("no Poke Ball left") != std::string::npos, name + ": " + run.why);
                        check(game.saved.dex == game.world.dex, name + ": saved before it stopped");
                        continue;
                    }
                    done++;
                    check.same((int64_t)run.end, (int64_t)OakEnd::DONE, name + ": the end (" + run.why + ")");
                    check(everything(game.saved, starter, 1, version), name + ": everything is in the save");
                    check(run.state.version == version && game.kept_version == version, name + ": it found out which game this is");
                    check(oak_missing(misty(), run.state).empty(), name + ": the table is full");
                    for (const std::string& slug : oak_species(misty(), starter, version)){
                        check(game.kept.had(slug), name + ": " + slug + " is kept in the table");
                    }
                    check.same((int64_t)game.world.party.size(), 6, name + ": the party");
                    //  Nothing is caught that is not needed: 13 new ones, a
                    //  SPEAROW and a second ABRA.
                    check.same((int64_t)game.catches, 15, name + ": catches");
                    check.same((int64_t)(game.world.party.size() + game.world.box.size()), 8 + 15 + 1, name + ": all of them");
                    check.same(game.world.stones, 0, name + ": the stones");
                    check.same(count_of(game.world, "nidoking") + count_of(game.world, "nidoqueen"), 2, name + ": for whom");
                    check(game.world.party.front().slug == oak_species(brock(), starter)[2], name + ": the starter leads");
                    check.same(game.gym_visits, seed % 2 == 0 ? 1 : 0, name + ": to Misty");
                    check(run.state.gym == (seed % 2 == 0 ? OakGym::BEATEN : OakGym::OFF), name + ": Misty");
                    //  Without her: where the last species was had.
                    check.same(
                        game.kept_stage, misty().stages.size() - (seed % 2 == 0 ? 1 : 2), name + ": where it is"
                    );
                    check.same(game.money_trips, 1, name + ": trips for money");
                    check.same(game.sold, 2, name + ": sold");
                    battles += game.fought;
                    balls_left = std::min(balls_left, game.world.balls);
                }
                check(done >= GAMES - 1, who + ": nearly all games come to the end, not only " + std::to_string(done));
                const double average = (double)battles / std::max(1, done);
                const double page = oak_battles_total(misty(), starter, version);
                logger.log(
                    who + ": " + std::to_string((int)average) + " battles in the game, " + std::to_string((int)page) +
                    " worked out, " + std::to_string(done) + " of " + std::to_string(GAMES) + " games done, at least " +
                    std::to_string(balls_left) + " balls left."
                );
                //  (With those of the catching. In LeafGreen the training gives
                //  more: there it takes less.)
                check(average > page * 0.9 && average < page * 1.25, who + ": battles: " + std::to_string(average));
                if (version == OakVersion::FIRERED){
                    check(
                        std::abs(average - OakChallenge::PAGE_BATTLES_MISTY) <= 100,
                        "the page says " + std::to_string(OakChallenge::PAGE_BATTLES_MISTY) + " battles, it is " + std::to_string(average)
                    );
                    check(
                        std::abs(average * OAK_SECONDS_PER_BATTLE - OakChallenge::PAGE_HOURS_MISTY * 3600) < 3600,
                        "the page says " + std::to_string(OakChallenge::PAGE_HOURS_MISTY) + " hours"
                    );
                }
            }
        }

        //  All of it: from Viridian City to Misty.
        for (int starter = 0; starter < OAK_STARTERS; starter++){
            PretendGame game(starter, (uint64_t)(7700 + starter));
            game.world.balls = 30;
            OakTable table;
            for (const char* slug : {"wigglytuff", "clefable"}){
                table.set(slug, oak_first_status(slug));
            }
            const Run run = on(game, table);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "from the start: " + run.why);
            check(everything(game.saved, starter, 1), "from the start: everything");
            check.same(game.gym_visits, 2, "two gyms");
            check.same(game.gym_saves, 2, "a save in each");
            check.same((int64_t)game.catches, 22, "from the start: catches");
            const std::string text = oak_summary(run.state, run.end, run.why);
            check(text.find("Registered (49): ") != std::string::npos, text);
            check(text.find("Skipped: Wigglytuff, Clefable.") != std::string::npos, text);
            check(text.find("Misty is beaten. The player stands in front of the nurse of Cerulean City.") != std::string::npos, text);
        }
    }

    static void stops(Checks& check, Logger& logger){
        //  The console is turned off again and again.
        for (int seed = 0; seed < 6; seed++){
            const int starter = seed % 3;
            const OakVersion version = seed < 3 ? OakVersion::FIRERED : OakVersion::LEAFGREEN;
            PretendGame game(starter, (uint64_t)(8000 + seed));
            game.version = version;
            game.after_brock(starter);
            game.world.balls = game.saved.balls = 60;
            game.loss = seed % 2 == 0 ? 0.002 : 0;
            std::mt19937 random((uint32_t)seed);
            OakTable table = game.kept;
            int restarts = 0;
            OakEnd end = OakEnd::STUCK;
            while (restarts < 60){
                game.cut_after = 70 + (int)(random() % 200);
                try{
                    end = on(game, table).end;
                    break;
                }catch (const PowerCut&){
                    restarts++;
                    game.restart();
                    table = game.kept;
                }
            }
            logger.log("To Misty: turned off " + std::to_string(restarts) + " times, " + std::to_string(game.fought) + " battles.");
            check.same((int64_t)end, (int64_t)OakEnd::DONE, "turned off " + std::to_string(restarts) + " times");
            check(restarts > 4, "it was turned off");
            check(everything(game.saved, starter, 1, version), "everything in spite of it");
            //  (What was caught on a trip that the power cut ended is gone.)
            check.same((int64_t)(game.saved.party.size() + game.saved.box.size()), 8 + 15 + 1, "nothing is caught twice");
        }
        //  A loss on a way: the same way again. And again and again: the end.
        {
            PretendGame game(2, 8100);
            game.after_brock(2);
            game.world.balls = 60;
            game.way_losses = 3;
            const Run run = on(game, game.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "losses on the ways: " + run.why);
            check.same((int64_t)run.counts.losses, 3, "three losses");
            PretendGame never(2, 8100);
            never.after_brock(2);
            never.way_losses = 1000;
            check.same((int64_t)on(never, never.kept).end, (int64_t)OakEnd::LOSSES, "it does not come through");
        }
        //  Misty wins: her town has the nurse, so it tries again.
        {
            PretendGame game(2, 8200);
            game.after_brock(2);
            game.world.balls = 60;
            game.gym_losses = 2;
            const Run run = on(game, game.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "two losses against Misty: " + run.why);
            check.same(game.gym_visits, 3, "three battles with her");
        }
        //  The player took the next way: the town tells where it goes on. In
        //  Cerulean City the next stage that it has there.
        {
            PretendGame game(0, 8300);
            game.after_brock(0);
            game.world.balls = 60;
            Run run = on(game, game.kept, OakGym::OFF);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "everything: " + run.why);
            check.same(std::string(game.here().slug), "vermilion-city", "the last one was had here");
            game.world.stage++;
            game.saved = game.world;
            game.restart();
            run = on(game, game.kept);
            check(run.end == OakEnd::DONE && run.state.gym == OakGym::BEATEN, "on from Cerulean City: " + run.why);
            //  Her again: there is no battle.
            game.restart();
            run = on(game, game.kept);
            check(run.end == OakEnd::DONE && run.state.gym == OakGym::NO_BATTLE, "Misty was beaten before");
        }
        {
            PretendGame game(0, 8301);
            game.after_brock(0);
            game.world.balls = 60;
            game.kept_part = game.kept_stage = 0;
            check.same((int64_t)on(game, game.kept).end, (int64_t)OakEnd::DONE, "a new settings file: it is in Pewter City");
            //  A new game with the old settings.
            PretendGame other(1, 8302);
            other.world.balls = 60;
            other.kept_part = 1;
            other.kept_stage = 6;
            check.same((int64_t)on(other, game.kept).end, (int64_t)OakEnd::DONE, "a new game with the old table");
            check(everything(other.saved, 1, 1), "everything in the new game");
        }
    }

    static void odd(Checks& check){
        //  Nowhere.
        {
            PretendGame game(0, 9000);
            game.after_brock(0);
            game.no_town = true;
            const Run run = on(game, game.kept);
            check(run.end == OakEnd::STUCK && run.why.find("one of the towns") != std::string::npos, "nowhere: " + run.why);
        }
        //  The other game than the page says.
        for (const OakVersion version : {OakVersion::FIRERED, OakVersion::LEAFGREEN}){
            PretendGame game(1, 9100);
            game.after_brock(1);
            game.world.balls = 60;
            game.version = version;
            game.kept_version = version == OakVersion::FIRERED ? OakVersion::LEAFGREEN : OakVersion::FIRERED;
            const Run run = on(game, game.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "the other game: " + run.why);
            check(game.kept_version == version, "the page is corrected");
            check.same(game.catches, 15, "the other game: catches");
        }
        //  No money and no Mart.
        {
            PretendGame game(1, 9200);
            game.after_brock(1);
            game.world.balls = 3;
            const Run run = on(game, game.kept, OakGym::TO_DO, false);
            check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no Mart");
            check(run.why.find("no Poke Ball left") != std::string::npos, run.why);
            check(game.money_trips == 0 && game.bought == 0 && game.sold == 0, "nothing for the Mart");
            check(game.world.dex.count("magikarp") == 1, "MAGIKARP all the same");
        }
        //  The MAGIKARP does not come.
        {
            PretendGame game(1, 9300);
            game.after_brock(1);
            game.no_gift = true;
            const Run run = on(game, game.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no MAGIKARP");
            check(run.why.find("Magikarp") != std::string::npos, run.why);
            check.same(game.trips["MAGIKARP"], OakSession::MOST_EMPTY_GIFTS, "asked for it");
        }
        //  The stones were used, or one does nothing at first.
        {
            PretendGame game(1, 9400);
            game.after_brock(1);
            game.world.balls = 60;
            game.no_stones = true;
            Run run = on(game, game.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no stones");
            check(run.why.find("no Moon Stone in the bag for: Nidoking, Nidoqueen") != std::string::npos, run.why);
            OakTable table = game.kept;
            for (const char* slug : {"nidoking", "nidoqueen"}){
                table.set(slug, OakStatus::SKIP);
                game.skipped.insert(slug);
            }
            game.restart();
            check.same((int64_t)on(game, table).end, (int64_t)OakEnd::DONE, "without them");
            PretendGame late(1, 9401);
            late.after_brock(1);
            late.world.balls = 60;
            late.missed_stones = 2;
            run = on(late, late.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "a stone that did nothing at first: " + run.why);
        }
        //  The stones for the other two.
        {
            PretendGame game(1, 9500);
            game.after_brock(1);
            game.world.balls = 60;
            game.skipped = {"nidoking", "nidoqueen"};
            OakTable table = game.kept;
            for (const char* slug : {"nidoking", "nidoqueen", "wigglytuff", "clefable"}){
                table.set(slug, game.skipped.count(slug) != 0 ? OakStatus::SKIP : OakStatus::TODO);
            }
            const Run run = on(game, table);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "the other two: " + run.why);
            check.same(count_of(game.world, "wigglytuff") + count_of(game.world, "clefable"), 2, "they have the stones");
        }
        //  One from before Brock is missing: everything else, and then it says so.
        {
            PretendGame game(1, 9600);
            game.after_brock(1);
            game.world.balls = 60;
            game.world.dex.erase("pikachu");
            game.world.party.pop_back();
            game.saved = game.world;
            OakTable table = game.kept;
            table.set("pikachu", OakStatus::TODO);
            game.skipped.insert("pikachu");
            Run run = on(game, table);
            check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "no PIKACHU");
            check(run.why.find("before the last gym: Pikachu") != std::string::npos, run.why);
            check.same(game.gym_visits, 0, "not to Misty");
            table = game.kept;
            table.set("pikachu", OakStatus::SKIP);
            game.restart();
            check.same((int64_t)on(game, table).end, (int64_t)OakEnd::DONE, "without PIKACHU");
        }
        //  No trades: the ABRA is for KADABRA, and no SPEAROW is caught.
        {
            PretendGame game(1, 9700);
            game.after_brock(1);
            game.world.balls = 60;
            OakTable table = game.kept;
            for (const char* slug : {"farfetch-d", "mr-mime"}){
                table.set(slug, OakStatus::SKIP);
                game.skipped.insert(slug);
            }
            const Run run = on(game, table);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "no trades: " + run.why);
            check.same(game.catches, 13, "no trades: catches");
        }
        //  Each species is to do, and the party has a place free: the trade
        //  waits until it is full.
        {
            PretendGame game(2, 9800);
            game.after_brock(2);
            game.world.balls = 60;
            game.world.party.resize(1);
            game.world.box.clear();
            for (const std::string& slug : oak_species(brock(), 2)){
                if (slug != "charmander" && slug != "charmeleon" && slug != "charizard"){
                    game.kept.set(slug, OakStatus::SKIP);
                }
            }
            game.saved = game.world;
            const Run run = on(game, game.kept);
            check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "the starter alone: " + run.why);
        }
    }
};

}   //  namespace


void add_tests_OakChallenge(UnitTestDatabase& database){
    database.add<Test_OakData>();
    database.add<Test_OakWalks>();
    database.add<Test_OakNumbers>();
    database.add<Test_OakDecisions>();
    database.add<Test_OakTable>();
    database.add<Test_OakPlay>();
    database.add<Test_OakStops>();
    database.add<Test_OakOdd>();
    database.add<Test_OakMistyDecisions>();
    database.add<Test_OakMisty>();
}


}
}
}
