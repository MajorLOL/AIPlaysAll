/*  Professor Oak Challenge Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Professor Oak Challenge without a console: the species of the part
 *  before Brock and where they come from, what it does next, the table and its
 *  way into the settings and back, and the whole challenge from the first
 *  Poke Ball to the last evolution and Brock, played on a pretend game. That one keeps the
 *  party, the boxes, the balls, the money, the experience and the last save,
 *  and complains about everything that the real game would not do.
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
    return oak_challenge_parts().front();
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
const std::vector<Wild>& wild_of(const char* place){
    const std::string segment = place;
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
    return segment == "ROUTE1" ? ROUTE1 : segment == "FOREST" ? FOREST : ROUTE22;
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
    bool gym_loss = false;          //  the way to Brock ends at a nurse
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
        size_t line = 0;
        size_t form = 0;
        if (!oak_find(brock(), mon.slug, line, form)){
            return 5;
        }
        int level = 1;
        while (level < 100 && oak_exp(brock().lines[line].medium_slow, level + 1) <= mon.exp){
            level++;
        }
        return level;
    }
    static Mon make(const std::string& slug, int level){
        size_t line = 0;
        size_t form = 0;
        const bool slow = oak_find(brock(), slug, line, form) && brock().lines[line].medium_slow;
        return {slug, oak_exp(slow, level)};
    }

    virtual void begin() override{
        must(!m_begun, "began twice");
        m_begun = true;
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
    virtual OakPurchase buy_balls(int count) override{
        at_nurse();
        must(count > 0, "bought nothing");
        int can = std::min(count, world.money / OAK_BALL_PRICE);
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
        const OakPlace& place, const std::vector<std::string>& species, const OakMember& starter
    ) override{
        at_nurse();
        must(!species.empty(), "went to catch nothing");
        must(at(1).slug == starter.slug && is_starter(starter.slug), "the starter does not lead to the catch");
        trips[place.segment]++;
        const bool hit = oak_hit_is_safe(brock(), place, starter.slug, starter.level, 12);
        std::set<std::string> wanted(species.begin(), species.end());
        OakTrip trip;
        for (int battle = 0; battle < 60 && !wanted.empty(); battle++){
            const Wild& wild = meet(place.segment);
            another_battle();
            if (wanted.count(wild.slug) == 0){
                continue;       //  Run from.
            }
            if (world.dex.count(wild.slug) != 0){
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

    virtual OakTrip train(const OakTraining& training) override{
        const int slot = training.slot;
        const int level = training.level;
        const OakLine& line = *training.line;
        at_nurse();
        must(
            at(1).slug == training.starter.slug && is_starter(training.starter.slug),
            "the starter is not in front before a training"
        );
        must(at(slot).slug == training.member.slug && level_of(at(slot)) == training.member.level, "another one trains");
        must(training.heal_every >= 12 && training.heal_every % 4 == 0, "heals too late or never");
        size_t l = 0;
        size_t form = 0;
        must(oak_find(brock(), at(slot).slug, l, form) && &brock().lines[l] == &line, "another Pokemon is to train");
        must(form + 1 < line.forms.size(), at(slot).slug + " trains, and it is done");
        must(level > level_of(at(slot)), "trains to a level that it has");
        trips["TRAIN"]++;
        //  It fights in front.
        std::swap(at(1), at(slot));
        for (int battle = 0; battle < training.most_battles; battle++){
            const Wild& wild = meet("ROUTE22");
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

    virtual std::vector<OakMember> look_in_pc() override{
        at_nurse();
        pc_visits++;
        std::vector<OakMember> ret;
        for (const Mon& mon : world.box){
            ret.push_back(look(mon));
        }
        return ret;
    }
    virtual void take_out(const std::string& slug) override{
        at_nurse();
        pc_visits++;
        must(world.party.size() == 6, "took one out with a place free in the party");
        must(!is_starter(at(6).slug), "the starter goes into a box");
        size_t line = 0;
        size_t form = 0;
        if (oak_find(brock(), at(6).slug, line, form)){
            for (size_t f = form + 1; f < brock().lines[line].forms.size(); f++){
                must(
                    world.dex.count(brock().lines[line].forms[f].slug) != 0,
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

    virtual bool beat_leader(const OakMember& starter, bool save) override{
        at_nurse();
        must(at(1).slug == starter.slug && is_starter(starter.slug), "the starter does not lead to the gym");
        must(level_of(at(1)) >= 32, "to the gym with a weak starter");
        for (const std::string& slug : oak_species(brock(), oak_starter_in(brock(), {look(at(1))}))){
            must(world.dex.count(slug) != 0, "to the gym without " + slug);
        }
        must(save == saves, "the save in the gym");
        must(!save || saved.dex == world.dex, "to the gym, and the last evolution is not saved");
        gym_visits++;
        if (gym_loss){
            throw OakLost{};
        }
        gym_saves += save ? 1 : 0;
        return !brock_beaten;
    }

    virtual void save(const OakState& state) override{
        at_nurse();
        must(saves, "saved, and it should not");
        times_saved++;
        saved = world;
        keep(state);
        for (const std::string& slug : oak_species(brock(), state.starter)){
            must(
                !state.table.had(slug) || state.table.get(slug) == OakStatus::SKIP || saved.dex.count(slug) != 0,
                "the table has " + slug + ", and the save has not"
            );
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
        const std::vector<Wild>& list = wild_of(segment);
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
        size_t line = 0;
        size_t form = 0;
        if (now == before || !oak_find(brock(), mon.slug, line, form)){
            return;
        }
        const std::vector<OakForm>& forms = brock().lines[line].forms;
        if (form + 1 < forms.size() && now >= forms[form + 1].level){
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
    OakGym gym = OakGym::OFF
){
    Run run;
    run.state.gym = gym;
    run.state.table = table;
    run.state.can_buy = can_buy;
    OakSession session(game, brock(), run.state, rules);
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
bool everything(const World& world, int starter){
    for (const std::string& slug : oak_species(brock(), starter)){
        if (world.dex.count(slug) == 0){
            return false;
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
        const OakPart& part = brock();
        const std::vector<std::string> wild{
            "pidgey", "pidgeotto", "pidgeot", "rattata", "raticate", "spearow", "fearow", "mankey", "primeape",
            "caterpie", "metapod", "butterfree", "weedle", "kakuna", "beedrill", "pikachu",
        };
        const std::vector<std::vector<std::string>> starters{
            {"bulbasaur", "ivysaur", "venusaur"}, {"squirtle", "wartortle", "blastoise"},
            {"charmander", "charmeleon", "charizard"},
        };
        for (int starter = 0; starter < OAK_STARTERS; starter++){
            const std::string who = oak_starter_name(starter);
            std::vector<std::string> species = oak_species(part, starter);
            std::vector<std::string> should = wild;
            should.insert(should.end(), starters[(size_t)starter].begin(), starters[(size_t)starter].end());
            std::sort(species.begin(), species.end());
            std::sort(should.begin(), should.end());
            check(species == should, who + ": the species");

            for (const std::string& slug : species){
                //  In both games, as the AutoStory's list of what one save can
                //  register has it.
                bool known = false;
                std::string how;
                size_t entries = 0;
                const AutoStoryDex::CollectionEntry* entry = AutoStoryDex::collection(entries);
                for (size_t i = 0; i < entries; i++){
                    if (slug == entry[i].slug){
                        known = (entry[i].available & (1u << starter)) != 0 &&
                            (entry[i].available & (1u << (3 + starter))) != 0;
                        how = std::string(entry[i].how[0]) + "|" + entry[i].how[1] + "|";
                    }
                }
                check(known, who + ": " + slug + " is in both games");
                bool info = false;
                for (const AutoStoryDex::SpeciesInfo& each : AutoStoryDex::species()){
                    info |= slug == each.slug;
                }
                check(info, slug + ": its types and stats");

                size_t l = 0;
                size_t form = 0;
                check(oak_find(part, slug, l, form), slug + " is in a line");
                const OakLine& line = part.lines[l];
                if (form > 0){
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
                    bool place = false;
                    for (const OakPlace& each : part.places){
                        place |= std::find(each.species.begin(), each.species.end(), slug) != each.species.end();
                    }
                    check(place, slug + " has a place where it is caught");
                }
            }
        }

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
        std::vector<std::string> ids{part.balls_segment, part.training_segment, part.pc_segment, part.gym_segment};
        for (const OakPlace& place : part.places){
            ids.emplace_back(place.segment);
        }
        check.same((int64_t)script.segment_count, (int64_t)ids.size(), "segments");
        for (const std::string& id : ids){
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
                    check.same((int64_t)script.leg_list(step.legs_b).size(), 2, id + ": the way back");
                    check(step.dir == DPAD_LEFT && (step.p4 & 0xff) == 5, id + ": its grass");
                    //  The grass of the training starts at (39, 13). The rival
                    //  waits at x = 33: the line ends before him.
                    const StoryLeg& back = script.leg(script.leg_list(step.legs_b).front());
                    check.same(back.start_x, 39, id + ": x of the grass");
                    check(back.start_x - ((step.p4 & 0xff) - 1) > 33, id + ": not to the rival");
                }
                if (step.type == StepType::DEX){
                    for (const OakPlace& place : part.places){
                        if (id != place.segment){
                            continue;
                        }
                        std::string listed = std::string(",") + step.text;
                        for (const std::string& slug : place.species){
                            check(listed.find("," + slug + ":") != std::string::npos, id + ": " + slug + " lives there");
                        }
                    }
                }
            }
            check(first >= 0, id + " has a walk");
            const StoryLeg& leg = script.leg(first);
            check(
                script.leg_start(leg) == script.leg_start(script.leg(0)) && leg.start_x == 7 && leg.start_y == 4,
                id + " starts at " + script.leg_start(leg)
            );
        }
        check(
            script.leg_start(script.leg(0)).find("Viridian City") != std::string::npos,
            "the nurse is that of " + script.leg_start(script.leg(0))
        );
        return check.result();
    }
};


//  The game's screen with the player on this tile, from the map data. False:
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
        //  The one to the gym ends at the nurse of that town.
        int trips = 0;
        for (size_t s = 0; s < script.segment_count; s++){
            const StorySegment& segment = script.segments[s];
            const std::string id = segment.id;
            const StoryLeg* last = nullptr;
            for (size_t k = 0; k < segment.step_count; k++){
                const StoryStep& step = script.step(segment, k);
                if (step.type == StepType::WALK){
                    last = &script.leg(step.leg);
                }
                if (step.type == StepType::GRIND){
                    last = &script.leg(script.leg_list(step.legs_b).back());
                    const StoryTile there = story_leg_end_tile(script, script.leg(script.leg_list(step.legs_a).back()));
                    const StoryTile again = story_leg_end_tile(script, script.leg(script.leg_list(step.legs_c).back()));
                    check(there.words() == again.words(), id + ": the second way to the grass");
                }
            }
            check(last != nullptr, id + ": a walk");
            if (last != nullptr){
                const StoryTile end = story_leg_end_tile(script, *last);
                check(
                    end.known && end.words() == (id == brock().gym_segment ? "Pewter City Pokemon Center 1F (7, 4)" : nurse),
                    id + " ends at " + end.words()
                );
                trips++;
            }
        }
        check.same(trips, (int64_t)script.segment_count, "trips");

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

        //  In front of another Pokemon Center it does not go on.
        AutoStoryScroll::Screen screen;
        const StoryTile door = story_leg_start_tile(script, script.leg(1));
        check.same(door.map, "Viridian City", "out of the door");
        check(screen_at(screen, door), "Viridian City on the video");
        AutoStoryPlace::Place place = AutoStoryPlace::find_place(screen, door.map, door.x, door.y);
        check(place.clear && place.x == 0 && place.y == 0, "Viridian City: " + place.summary());
        const StoryScript& story = autostory_routes();
        std::set<std::string> others;
        for (size_t s = 0; s + 1 < story.step_count; s++){
            if (story.steps[s].type != StepType::WALK || story.steps[s + 1].type != StepType::WALK){
                continue;
            }
            const StoryTile from = story_leg_start_tile(story, story.leg(story.steps[s].leg));
            const StoryTile to = story_leg_start_tile(story, story.leg(story.steps[s + 1].leg));
            if (from.map.find("Pokemon Center 1F") == std::string::npos || to.map.find("Pokemon Center") != std::string::npos ||
                to.map == door.map || !others.insert(to.words()).second || !screen_at(screen, to)
            ){
                continue;
            }
            place = AutoStoryPlace::find_place(screen, door.map, door.x, door.y);
            check(!(place.clear && place.x == 0 && place.y == 0), to.words() + " is taken for Viridian City: " + place.summary());
        }
        logger.log("Looked at " + std::to_string(others.size()) + " other places outside a Pokemon Center.");
        check(others.size() > 10, "other places");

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
            const std::string way = of(script, {brock().gym_segment});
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

        //  The AutoStory ends its segment C1_02 where this starts, and starts the
        //  next one there. After Brock it goes on from the nurse of Pewter City.
        bool after_brock = false;
        for (size_t s = 0; s < story.segment_count; s++){
            if (std::string(story.segments[s].id) == "C2_01_RUNNING_SHOES_ROUTE3"){
                const StoryStep& step = story.step(story.segments[s], 0);
                after_brock = step.type == StepType::WALK &&
                    story.leg_start(story.leg(step.leg)) == "Pewter City Pokemon Center 1F (7, 4)";
            }
        }
        check(after_brock, "the Auto Story goes on after Brock from the nurse of Pewter City");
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
        check.same(oak_exp(true, 1), 0, "level 1");
        check.same(oak_exp(true, 8), 314, "medium slow, level 8");
        check.same(oak_exp(true, 16), 2535, "medium slow, level 16");
        check.same(oak_exp(true, 32), 27021, "medium slow, level 32");
        check.same(oak_exp(true, 36), 40007, "medium slow, level 36");
        check.same(oak_exp(false, 10), 1000, "medium fast, level 10");
        check.same(oak_exp(false, 28), 21952, "medium fast, level 28");

        //  The experience of a battle at the training place: its wild Pokemon,
        //  each as often as it comes.
        {
            double alone = 0;
            double shared = 0;
            for (const Wild& wild : wild_of("ROUTE22")){
                const int exp = wild.exp * wild.level / 7;
                alone += exp * wild.percent / 100.0;
                shared += (exp / 2) * wild.percent / 100.0;
            }
            check(std::abs(alone - part.exp_alone) < 0.01, "experience alone: " + std::to_string(alone));
            check(std::abs(shared - part.exp_shared) < 0.01, "experience shared: " + std::to_string(shared));
        }

        for (int starter = 0; starter < OAK_STARTERS; starter++){
            const int total = oak_battles_total(part, starter);
            logger.log(std::string(oak_starter_name(starter)) + ": " + std::to_string(total) + " battles, " + oak_duration(total));
            const int page = starter == 0 ? OakChallenge::PAGE_BATTLES_BULBASAUR : OakChallenge::PAGE_BATTLES;
            const int hours = starter == 0 ? OakChallenge::PAGE_HOURS_BULBASAUR : OakChallenge::PAGE_HOURS;
            check(std::abs(total * OAK_SECONDS_PER_BATTLE - hours * 3600) < 3600, "the page says " + std::to_string(hours) + " hours");
            check(std::abs(total - page) <= 50, "the page says " + std::to_string(page) + " battles, it is " + std::to_string(total));
        }
        check.same(oak_duration(3700), "40 h", "a long time");
        check.same(oak_duration(100), "1 h 5 min", "a short time");
        check.same(oak_duration(3), "1 min", "a very short time");

        //  Shared experience takes longer.
        for (const OakLine& line : part.lines){
            if (line.alone_from > 0 && line.forms.size() > 1){
                check(
                    oak_battles(part, line, 3, line.alone_from) > (int)(
                        (double)(oak_exp(line.medium_slow, line.alone_from) - oak_exp(line.medium_slow, 3)) / part.exp_alone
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
        const OakPlace& route22 = part.places[0];
        const OakPlace& forest = part.places[2];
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
            oak_summary(part, state, OakEnd::DONE, "").find("Brock is beaten. The player stands in front of the nurse of Pewter City.")
                != std::string::npos,
            oak_summary(part, state, OakEnd::DONE, "")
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
        OakChallengeTable table(part);
        check.same((int64_t)table.table().size(), 19, "rows");
        check.same((int64_t)table.make_header().size(), (int64_t)table.table().front()->make_cells().size(), "columns");
        for (int starter = 0; starter < OAK_STARTERS; starter++){
            table.show_starter(starter);
            for (const StaticTableRow* each : table.table()){
                const OakChallengeRow& row = static_cast<const OakChallengeRow&>(*each);
                check(!row.species.text().empty() && !row.source.text().empty(), row.slug() + " has its texts");
            }
            const OakChallengeRow& last = static_cast<const OakChallengeRow&>(*table.table()[2]);
            check.same(last.source.text(), starter == 0 ? "Level 32" : "Level 36", "the last form");

            //  Written, into the settings, out of them, read.
            OakTable progress;
            const std::vector<std::string> species = oak_species(part, starter);
            for (size_t i = 0; i < species.size(); i++){
                progress.set(species[i], i % 3 == 0 ? OakStatus::EVOLVED : i % 3 == 1 ? OakStatus::CAUGHT : OakStatus::TODO);
            }
            table.write(progress, starter);
            const std::string text = table.to_json().dump();
            OakChallengeTable other(part);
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
                        OakChallengeTable page(brock());
                        page.write(game.kept, starter);
                        OakChallengeTable again(brock());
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

            //  Brock: a loss on the way ends the program, a start later goes to
            //  him at once, and one who was beaten before does not battle.
            {
                PretendGame game(2, 9);
                game.world.balls = 60;
                game.gym_loss = true;
                Run run = play(game, OakTable(), OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::STUCK, "a loss on the way to Brock");
                check(run.why.find("Viridian City or in Pewter City") != std::string::npos, "it says where: " + run.why);
                check(everything(game.saved, 2), "everything is saved before Brock");
                check.same((int64_t)run.counts.losses, 1, "one loss");
                const uint64_t fought = game.fought;
                game.gym_loss = false;
                game.restart();
                run = play(game, game.kept, OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::DONE, "Brock after a loss");
                check(run.state.gym == OakGym::BEATEN, "Brock is beaten");
                check.same((int64_t)game.fought, (int64_t)fought, "no training for it");
                check.same(game.gym_saves, 1, "the save in the gym");
                game.restart();
                game.brock_beaten = true;
                run = play(game, game.kept, OakRules(), true, OakGym::TO_DO);
                check(run.end == OakEnd::DONE && run.state.gym == OakGym::NO_BATTLE, "Brock was beaten before");
                check(
                    oak_summary(brock(), run.state, run.end, run.why).find("no battle with Brock") != std::string::npos,
                    "it says that there was no battle"
                );
                //  The stop button before the way to him.
                game.restart();
                game.stop_after = 1;
                run = play(game, game.kept, OakRules(), true, OakGym::TO_DO);
                check.same((int64_t)run.end, (int64_t)OakEnd::BUTTON, "the button before Brock");
                check.same(game.gym_visits, 3, "not to Brock after the button");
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
                const std::string text = oak_summary(brock(), run.state, run.end, run.why);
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
                check(oak_summary(brock(), run.state, run.end, "").find("Skipped: Weedle.") != std::string::npos, "WEEDLE is skipped");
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
                check(oak_summary(brock(), run.state, run.end, "").find("Registered (19): ") != std::string::npos, "the list");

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
                for (const char* slug : {"abra", "clefairy", "jigglypuff", "paras", "zubat"}){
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
}


}
}
}
