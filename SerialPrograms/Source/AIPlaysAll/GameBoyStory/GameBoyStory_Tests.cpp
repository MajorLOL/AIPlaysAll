/*  AIPlaysAll: the tests of the Game Boy stories
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The engine plays a small made-up story in a small made-up game: four maps,
 *  a mother with a parcel, a clerk, a boss who is too strong at first, and a
 *  king. What the real games are like is not tested here: the stories are played
 *  from the first button to the Hall of Fame on a model of the whole game, by
 *  hand (SerialPrograms/Tools/GBStoryGen/README.md).
 *
 */

#include <algorithm>
#include <chrono>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "GameBoyStory_Engine.h"
#include "GameBoyStory_GoldSilverCrystalData.h"
#include "GameBoyStory_RedBlueYellowData.h"
#include "GameBoyStory_Tests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{

namespace{


//
//  The story
//

enum Map : uint16_t{ HOME = 0, ROUTE = 1, TOWN = 2, CASTLE = 3 };
enum Event : uint16_t{ PARCEL = 1, SCENE = 2, STONE = 3, GIFT = 4, SECRET = 5 };
enum Item : uint16_t{ BALL = 4, POTION = 20, MACHINE = 200 };
enum MoveNumber : int{ TACKLE = 1, GROWL = 2, EMBER = 3, CUT = 4, LEER = 5, SLASH = 6 };
enum Dex : int{ FIRE = 4, FIRE_2 = 5, WATER = 7, RAT = 19, KING = 150 };

const char* const STARTERS[] = {"FIRE", "WATER"};
const char* const EDITIONS[] = {"One", "Two"};
const char* const CHAPTERS[] = {"", "The way to the castle"};
const char* const BADGES[] = {"Boulder"};

const Condition CONDITIONS[] = {
    {What::EVENT,   false, 0, PARCEL, 0},       //  0
    {What::ITEM,    false, 0, BALL, 3},         //  1
    {What::BADGE,   false, 0, 0, 0},            //  2
    {What::HALL,    false, 0, 0, 0},            //  3
    //  Two groups: the scene without the stone, or the gift.
    {What::EVENT,   false, 0, SCENE, 0},        //  4
    {What::EVENT,   true,  0, STONE, 0},        //  5
    {What::EVENT,   false, 1, GIFT, 0},         //  6
    {What::MOVE,    false, 0, CUT, 0},          //  7
    {What::EVENT,   false, 0, SECRET, 0},       //  8
};
const Step STEPS[] = {
    //  0: the parcel
    {StepType::WALK, 0, 0, 0, HOME, 3, 3, 0, 0, 0, 0, nullptr, "", 0, 0},
    {StepType::TALK, 0, 0, 0, HOME, 1, 1, 1, 0, 0, 0, "NO|YES", "The parcel", 0, 1},
    //  2: the shop and somebody for the team
    {StepType::WALK, 0, 0, 0, TOWN, -1, -1, 0, 0, 0, 0, nullptr, "", 0, 0},
    {StepType::BUY, 0, 0, 0, TOWN, -1, -1, 2, BALL, 3, 0, nullptr, "", 0, 0},
    {StepType::CATCH, 0, 0, 0, ROUTE, 5, 5, 0, 1, 0, 0, "RAT", "", 0, 0},
    {StepType::TEACH, 0, 0, 0, NO_MAP, -1, -1, 0, MACHINE, 0, 0, "RAT", "", 0, 0},
    //  6: the boss
    {StepType::HEAL, 0, 0, 0, NO_MAP, -1, -1, 0, 0, 0, 0, nullptr, "", 0, 0},
    {StepType::TALK, 0, 0, 0, TOWN, 8, 8, 3, 0, 0, 0, nullptr, "The boss", 2, 1},
    //  8: the castle
    {StepType::TALK, 1, 0, 0, HOME, 1, 1, 4, 0, 0, 0, nullptr, "For FIRE", 0, 0},
    {StepType::TALK, 2, 0, 0, HOME, 1, 1, 5, 0, 0, 0, nullptr, "For WATER", 0, 0},
    {StepType::TALK, 0, 2, 0, HOME, 1, 1, 6, 0, 0, 0, nullptr, "For the edition Two", 0, 0},
    {StepType::TALK, 0, 0, STEP_OPTIONAL, HOME, 1, 1, 7, 0, 0, 0, nullptr, "Somebody who never gives it", 8, 1},
    {StepType::TALK, 0, 0, 0, CASTLE, 5, 5, 8, 0, 0, 0, nullptr, "The king", 3, 1},
};
const Segment SEGMENTS[] = {
    {"C1_01_PARCEL", "The parcel", 1, 0, 2, 0, 1, NO_MAP, -1, -1},
    {"C1_02_SHOP", "Balls, and somebody for the team", 1, 2, 4, 0, 0, ROUTE, 5, 5},
    {"C1_03_BOSS", "Defeat the boss (Boulder Badge)", 1, 6, 2, 2, 1, ROUTE, 5, 5},
    {"C1_04_CASTLE", "The king of the castle", 1, 8, 5, 3, 1, ROUTE, 5, 5},
};
const StoryScript SCRIPT = {
    "A made-up game", "nowhere",
    STARTERS, 2, EDITIONS, 2, CHAPTERS, 2, BADGES, 1,
    SEGMENTS, 4, STEPS, 13, CONDITIONS, 9,
};


//
//  The game
//

const ClaudePlays::PadLayout& no_layout(){
    static const ClaudePlays::PadLayout layout;
    return layout;
}

class MadeUpGame : public StoryConsole, public GameSide{
public:
    //  What the cartridge keeps, and what a reset takes away.
    struct State{
        Place place{HOME, 5, 5, ""};
        std::set<uint16_t> events;
        std::map<uint16_t, int> items;
        bool badge = false;
        bool hall = false;
        int money = 3000;
        std::vector<Mate> team;
    };
    struct Ask{
        Question question;
        std::function<void(const std::string&)> answered;
    };

    State now;
    State saved;
    bool has_saved = false;
    bool on = false;
    int resets = 0;
    int saves = 0;

    int fight = 0;
    int foe_dex = RAT;
    int foe_level = 3;
    std::function<void()> won;
    std::vector<Ask> asks;          //  The first one is on the screen.
    uint64_t clock = 0;
    int steps_on_route = 0;

    //  What a test changes of the game.
    int boss_level = 7;
    int parcel_works_after_resets = 0;
    int edition_number = 0;
    bool castle_is_open = true;

    std::vector<std::string> answers;   //  What was picked on which question
    std::vector<int> talked_to;
    std::vector<std::string> tools;

    static Mate mate(int dex, int level){
        Mate ret;
        ret.dex = dex;
        ret.species = dex == FIRE ? "FIRE" : dex == FIRE_2 ? "FIRE TWO" : dex == WATER ? "WATER" : dex == RAT ? "RAT" : "KING";
        ret.level = level;
        ret.hp = ret.max_hp = 10 + 2 * level;
        ret.moves = {{TACKLE, "TACKLE", 35, 35}, {GROWL, "GROWL", 40, 40}};
        return ret;
    }

    //  --- The console
    virtual const ClaudePlays::PadLayout& layout() const override{ return no_layout(); }
    virtual void hold(const ClaudePlays::PadInput&, std::chrono::milliseconds duration) override{ wait(duration); }
    virtual void mash(const std::string&, std::chrono::milliseconds duration) override{ wait(duration); }
    virtual void wait(std::chrono::milliseconds duration) override{ clock += (uint64_t)(duration.count() / 16); }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>&) override{ return false; }
    virtual std::string read_text(const ImageViewRGB32&) override{ return ""; }
    virtual uint64_t frames() const override{ return clock; }
    virtual void reset() override{
        resets++;
        on = false;
        fight = 0;
        asks.clear();
        now = State();
    }

    //  --- The game
    virtual std::string name() const override{ return "A made-up game"; }
    virtual int edition() const override{ return edition_number; }
    virtual int generation() const override{ return 1; }
    virtual void look() override{}
    virtual bool in_game() override{ return on; }
    virtual bool free_to_walk() override{ return on && fight == 0 && asks.empty(); }
    virtual Place place() override{
        Place ret = now.place;
        ret.words = std::format("{} ({}, {})", map_name(ret.map), ret.x, ret.y);
        return ret;
    }
    virtual int battle() override{ return fight; }
    virtual std::pair<int, int> foe() override{ return {foe_dex, foe_level}; }
    virtual int fighter() override{ return 0; }
    virtual Question question() override{ return asks.empty() || fight != 0 ? Question() : asks.front().question; }
    virtual std::vector<Mate> team() override{ return now.team; }
    virtual int money() override{ return now.money; }
    virtual int count_of(uint16_t item) override{ return now.items.count(item) ? now.items[item] : 0; }
    virtual std::vector<std::pair<uint16_t, int>> medicine() override{
        return count_of(POTION) > 0 ? std::vector<std::pair<uint16_t, int>>{{POTION, 20}} : std::vector<std::pair<uint16_t, int>>();
    }
    virtual int balls() override{ return count_of(BALL); }
    virtual bool holds(const Condition& condition) override{
        const auto is = [&]{
            switch (condition.what){
            case What::EVENT:
            case What::GONE:    return now.events.count(condition.a) != 0;
            case What::ITEM:    return count_of(condition.a) >= condition.b;
            case What::BADGE:   return now.badge;
            case What::MAP:     return now.place.map == condition.a;
            case What::HALL:    return now.hall;
            case What::LEVEL:   return !now.team.empty() && now.team[0].level >= condition.a;
            case What::MOVE:
                return std::any_of(now.team.begin(), now.team.end(), [&](const Mate& one){
                    return std::any_of(one.moves.begin(), one.moves.end(), [&](const MateMove& move){ return move.number == condition.a; });
                });
            default:            return false;
            }
        };
        return is() != condition.is_not;
    }
    virtual uint64_t mark() override{
        uint64_t ret = now.events.size() + 10 * now.team.size() + (now.badge ? 100 : 0) + (uint64_t)now.money * 1000;
        for (const Mate& one : now.team){
            ret = ret * 31 + (uint64_t)(one.level * 100 + one.hp);
        }
        return ret;
    }

    virtual std::string item_name(uint16_t item) const override{
        return item == BALL ? "POKe BALL" : item == POTION ? "POTION" : item == MACHINE ? "HM01" : "?";
    }
    virtual std::string map_name(uint16_t map) const override{
        return map == HOME ? "Home" : map == ROUTE ? "Route" : map == TOWN ? "Town" : "Castle";
    }
    virtual int species(const std::string& word) const override{
        return word == "FIRE" ? FIRE : word == "WATER" ? WATER : word == "RAT" ? RAT : 0;
    }
    virtual int family(int dex) const override{ return dex == FIRE_2 ? FIRE : dex; }
    virtual bool is_field_move(int move) const override{ return move == CUT; }
    virtual int move_of_machine(uint16_t item) const override{ return item == MACHINE ? CUT : 0; }
    virtual int move_by_name(const std::string& word) const override{
        return word == "ember" ? EMBER : word == "slash" ? SLASH : word == "leer" ? LEER : 0;
    }
    virtual double worth(int, int move, const std::vector<int>&) const override{
        return move == SLASH ? 70 : move == EMBER ? 40 : move == TACKLE ? 35 : move == CUT ? 50 : 5;
    }

    void ask(
        const std::string& asked, const std::vector<std::string>& entries, const std::function<void(const std::string&)>& answered = nullptr,
        bool party = false
    ){
        Ask one;
        one.question.asked = asked;
        one.question.entries = entries;
        one.question.party = party;
        one.answered = answered;
        asks.push_back(std::move(one));
    }

    Did done(const std::string& text){ return Did{true, text}; }
    Did stopped(const std::string& text){ return Did{false, "Stopped at " + place().words + ": " + text}; }

    bool open(uint16_t map) const{ return map != CASTLE || castle_is_open; }
    Did walk(uint16_t map, int x, int y){
        if (!open(map)){
            return Did{false, "The program finds no way from Home (1, 1)."};
        }
        clock += 120;
        now.place = Place{map, x, y, ""};
        if (map == ROUTE && ++steps_on_route % 3 == 0){
            fight = 1;
            foe_dex = steps_on_route % 6 == 0 ? RAT : FIRE;
            foe_level = 3;
            return stopped("a wild Pokemon has come.");
        }
        return done("Arrived: " + place().words);
    }

    void talk_to(int person){
        talked_to.push_back(person);
        switch (person){
        case 1:
            if (resets < parcel_works_after_resets || now.events.count(PARCEL) != 0){
                break;
            }
            //  She asks twice, and gives a Pokemon. A name for it, and a move.
            ask("isitcold", {"YES", "NO"}, [this](const std::string& first){
                if (first != "NO"){
                    return;
                }
                ask("areyoumychild", {"YES", "NO"}, [this](const std::string& second){
                    if (second != "YES"){
                        return;
                    }
                    now.events.insert(PARCEL);
                    now.team.push_back(mate(FIRE, 5));
                    now.items[MACHINE] = 1;
                    ask("doyouwanttogiveanicknametofire", {"YES", "NO"});
                    ask("whoisit", {"FIRE", "CANCEL"}, nullptr, true);
                });
            });
            break;
        case 3:
            if (!now.badge){
                fight = 2;
                foe_dex = KING;
                foe_level = boss_level;
                won = [this]{ now.badge = true; };
            }
            break;
        case 8:
            now.hall = true;
            break;
        default:
            break;
        }
    }

    Did win_or_lose(){
        Mate& first = now.team.front();
        clock += 600;
        if (first.level < foe_level){
            //  Back at home, and healed; what was learned stays.
            fight = 0;
            won = nullptr;
            now.place = Place{HOME, 5, 5, ""};
            now.money /= 2;
            for (Mate& one : now.team){
                one.hp = one.max_hp;
            }
            return Did{false, "BLUE is out of useable POKeMON! BLUE blacked out! The battle is over: it was lost."};
        }
        const bool trainer = fight == 2;
        fight = 0;
        first.level++;
        first.max_hp += 2;
        first.hp = std::max(1, first.hp - (trainer ? 5 : 9));
        if (first.level == 7 && first.moves.size() == 2){
            first.moves.push_back({EMBER, "EMBER", 25, 25});
            first.moves.push_back({LEER, "LEER", 30, 30});
            //  And a fifth one.
            ask(
                "fireistryingtolearnslashbutfirecantlearnmorethan4movesdeleteanoldermovetomakeroomforslash", {"YES", "NO"},
                [this](const std::string& word){
                    if (word != "YES"){
                        return;
                    }
                    ask("whichmoveshouldbeforgotten", {"TACKLE", "GROWL", "EMBER", "LEER"}, [this](const std::string& move){
                        for (MateMove& one : now.team.front().moves){
                            if (one.name == move){
                                one = MateMove{SLASH, "SLASH", 20, 20};
                            }
                        }
                    });
                }
            );
        }
        if (won){
            won();
            won = nullptr;
        }
        return done("The battle is over: it was won.");
    }

    virtual Did run(const std::string& tool, const Input& input) override{
        const auto number = [&](const std::string& name, int without = -1){
            for (const std::pair<std::string, std::string>& one : input){
                if (one.first == name){
                    return std::stoi(one.second);
                }
            }
            return without;
        };
        const auto word = [&](const std::string& name){
            for (const std::pair<std::string, std::string>& one : input){
                if (one.first == name){
                    return one.second;
                }
            }
            return std::string();
        };
        tools.push_back(tool);
        clock += 30;
        if (tool == "battle"){
            if (fight == 0){
                return Did{false, "There is no battle."};
            }
            const std::string what = word("what");
            if (what == "win"){
                return win_or_lose();
            }
            if (what == "run"){
                fight = 0;
                return done("The battle is over.");
            }
            if (what == "catch"){
                now.items[BALL]--;
                fight = 0;
                now.team.push_back(mate(foe_dex, foe_level));
                return done("RAT was caught.");
            }
            return Did{false, "?"};
        }
        if (!free_to_walk()){
            return Did{false, "The player cannot walk now."};
        }
        if (tool == "walk_to"){
            return walk((uint16_t)number("map_number"), number("x", 5), number("y", 5));
        }
        if (tool == "talk"){
            const int person = number("person_number", 0);
            const uint16_t map = (uint16_t)number("map_number", now.place.map);
            if (!open(map)){
                return Did{false, "The program finds no way from Home (1, 1)."};
            }
            now.place = Place{map, 2, 2, ""};
            if (person > 0){
                talk_to(person);
            }
            return done("Hello.");
        }
        if (tool == "heal"){
            now.place = Place{TOWN, 3, 3, ""};
            for (Mate& one : now.team){
                one.hp = one.max_hp;
            }
            return done("The team is healed.");
        }
        if (tool == "shop"){
            const int count = number("count");
            if (count * 200 > now.money){
                return Did{false, "You don't have enough money."};
            }
            now.money -= count * 200;
            now.items[BALL] += count;
            return done("Here you are!");
        }
        if (tool == "item"){
            const size_t on_whom = (size_t)number("on") - 1;
            if (word("what") == "teach" && on_whom < now.team.size()){
                now.team[on_whom].moves.push_back({CUT, "CUT", 30, 30});
                return done("It learned CUT.");
            }
            return Did{false, "It has no effect."};
        }
        return Did{false, "There is no " + tool + "."};
    }
    virtual Did choose(const std::vector<std::string>& words) override{
        bool ok = true;
        for (const std::string& one : words){
            clock += 20;
            if (asks.empty()){
                return Did{false, "No menu waits."};
            }
            const Ask asked = asks.front();
            answers.push_back(asked.question.asked.substr(0, 14) + ":" + one);
            const std::vector<std::string>& entries = asked.question.entries;
            if (one != "BACK" && std::find(entries.begin(), entries.end(), one) == entries.end()){
                ok = false;
                break;
            }
            asks.erase(asks.begin());
            if (asked.answered){
                asked.answered(one);
            }
        }
        return Did{ok, ok ? "Done." : "That is not in the menu."};
    }

    virtual bool is_there(uint16_t, int) override{ return true; }
    virtual bool where_is(uint16_t, int, int&, int&) override{ return false; }
    virtual void free_ground(uint16_t, int&, int&) override{}
    virtual bool beside(uint16_t, int x, int y, int& other_x, int& other_y) override{
        other_x = x + 1;
        other_y = y;
        return true;
    }
    virtual bool switch_can(int&, int&) override{ return false; }

    virtual Did new_game() override{
        on = true;
        now = State();
        return done("It began.");
    }
    virtual Did load_save() override{
        if (!has_saved){
            return Did{false, "There is no saved game on the cartridge."};
        }
        on = true;
        now = saved;
        return done("It goes on.");
    }
    virtual Did save() override{
        saves++;
        has_saved = true;
        saved = now;
        return done("The game was saved.");
    }
    virtual Did set_options() override{ return done("The options are set."); }
};


class Listener : public EngineListener{
public:
    std::vector<std::string> all;

    virtual void segment(size_t index, size_t badges) override{ all.push_back(std::format("segment {} with {}", index, badges)); }
    virtual void step(size_t number, size_t, const std::string& doing) override{ all.push_back(std::format("step {} {}", number, doing)); }
    virtual void saved(size_t next) override{ all.push_back(std::format("saved {}", next)); }
    virtual void badge(size_t badges) override{ all.push_back(std::format("badge {}", badges)); }
    virtual void lost(const std::string&, int times) override{ all.push_back(std::format("lost {}", times)); }
    virtual void caught(const std::string& species) override{ all.push_back("caught " + species); }
    virtual void failed(size_t index, size_t number, const std::string&) override{ all.push_back(std::format("failed {} {}", index, number)); }
    virtual void reset(int tries, bool to_save) override{ all.push_back(std::format("reset {} {}", tries, to_save ? "save" : "new")); }

    size_t count(const std::string& what) const{
        return (size_t)std::count(all.begin(), all.end(), what);
    }
    std::string words() const{
        std::string ret;
        for (const std::string& one : all){
            ret += (ret.empty() ? "" : ", ") + one;
        }
        return ret;
    }
};


#define CHECK_THAT(condition, words) \
    if (!(condition)){ \
        failures += std::string(words) + "\n"; \
    }

UnitTestResult result_of(const std::string& failures){
    return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
}


class Test_Story_Conditions : public UnitTest{
public:
    Test_Story_Conditions()
        : UnitTest("AIPlaysAll::GameBoyStory - conditions, starters, editions, the first open part, and which move goes")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        MadeUpGame game;
        const auto two_groups = [&]{ return conditions_hold(game, SCRIPT, 4, 3, false); };
        CHECK_THAT(!two_groups(), "nothing holds, but the conditions do");
        game.now.events = {SCENE};
        CHECK_THAT(two_groups(), "the scene without the stone is enough");
        game.now.events = {SCENE, STONE};
        CHECK_THAT(!two_groups(), "the scene with the stone is not enough");
        game.now.events = {STONE, GIFT};
        CHECK_THAT(two_groups(), "the gift is enough");
        CHECK_THAT(conditions_hold(game, SCRIPT, 0, 0, true) && !conditions_hold(game, SCRIPT, 0, 0, false), "without conditions");

        CHECK_THAT(is_for(STEPS[0], 0, 0) && is_for(STEPS[0], 1, 1), "a step for everybody");
        CHECK_THAT(is_for(STEPS[8], 0, 1) && !is_for(STEPS[8], 1, 1), "a step for the first starter");
        CHECK_THAT(!is_for(STEPS[10], 0, 0) && is_for(STEPS[10], 0, 1), "a step for the second edition");

        game.now.events.clear();
        CHECK_THAT(first_open_segment(game, SCRIPT) == 0, "nothing done: from the first part");
        game.now.events = {PARCEL};
        CHECK_THAT(first_open_segment(game, SCRIPT) == 1, "the parcel: from the part after it, which does not say when it is done");
        game.now.badge = true;
        CHECK_THAT(first_open_segment(game, SCRIPT) == 3, "the badge: from the part after it");
        game.now.hall = true;
        CHECK_THAT(first_open_segment(game, SCRIPT) == 4, "the end: nothing is open");

        Mate mate = MadeUpGame::mate(FIRE, 9);
        mate.moves = {{TACKLE, "TACKLE", 35, 35}, {CUT, "CUT", 30, 30}, {EMBER, "EMBER", 25, 25}, {LEER, "LEER", 30, 30}};
        MoveChoice choice = choose_move(game, mate, SLASH, false);
        CHECK_THAT(choice.learn && choice.forget == "LEER", "the weakest move goes, got " + choice.forget);
        choice = choose_move(game, mate, GROWL, false);
        CHECK_THAT(!choice.learn, "a move that is not worth more is not learned");
        choice = choose_move(game, mate, GROWL, true);
        CHECK_THAT(choice.learn && choice.forget == "LEER", "a move that the story needs is learned anyway");
        mate.moves = {{CUT, "CUT", 30, 30}, {CUT, "CUT", 30, 30}, {CUT, "CUT", 30, 30}, {CUT, "CUT", 30, 30}};
        choice = choose_move(game, mate, SLASH, true);
        CHECK_THAT(!choice.learn, "a field move is never forgotten");
        return result_of(failures);
    }
};


class Test_Story_Tables : public UnitTest{
public:
    Test_Story_Tables()
        : UnitTest("AIPlaysAll::GameBoyStory - the tables of the stories, and the list of their segments")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        for (const StoryScript* const story : {&RED_BLUE_STORY, &YELLOW_STORY, &GOLD_SILVER_STORY, &CRYSTAL_STORY}){
            const std::string name = std::string(story->game) + ": ";
            CHECK_THAT(story->segment_count > 0 && story->starter_count > 0 && story->edition_count > 0, name + "it is empty");
            size_t steps = 0;
            std::set<std::string> ids;
            for (size_t c = 0; c < story->segment_count; c++){
                const Segment& segment = story->segments[c];
                CHECK_THAT(ids.insert(segment.id).second, name + segment.id + " is there twice");
                CHECK_THAT(segment_with_id(*story, segment.id) == (int)c, name + segment.id + " is not found");
                CHECK_THAT(segment.first_step == steps && segment.step_count > 0, name + segment.id + " has not the steps after the segment before it");
                CHECK_THAT(segment.chapter < story->chapter_count, name + segment.id + " has no chapter");
                CHECK_THAT((size_t)segment.first_condition + segment.condition_count <= story->condition_count, name + segment.id + " has conditions that are not there");
                steps += segment.step_count;
            }
            CHECK_THAT(steps == story->step_count, name + "there are steps of no segment");
            for (size_t c = 0; c < story->step_count; c++){
                const Step& step = story->steps[c];
                CHECK_THAT((size_t)step.first_condition + step.condition_count <= story->condition_count, name + step.label + " has conditions that are not there");
                CHECK_THAT(step.starters != 0 && step.editions != 0, name + step.label + " is for nobody");
            }
        }

        //  One that only the second story has comes where it is there.
        static const Segment OTHERS[] = {SEGMENTS[0], {"C1_01B_MORE", "More", 1, 2, 1, 0, 0, ROUTE, 5, 5}, SEGMENTS[2]};
        StoryScript other = SCRIPT;
        static const char* const YELLOW[] = {"Three"};
        other.segments = OTHERS;
        other.segment_count = 3;
        other.editions = YELLOW;
        other.edition_count = 1;
        std::string list;
        for (const ListedSegment& one : listed_segments({&SCRIPT, &other})){
            list += one.id + "(" + one.only_in + ") ";
        }
        CHECK_THAT(
            list == "C1_01_PARCEL() C1_01B_MORE(Three) C1_02_SHOP(One, Two) C1_03_BOSS() C1_04_CASTLE(One, Two) ", "the list is " + list
        );
        return result_of(failures);
    }
};


struct Played{
    StoryEnd end;
    Listener listener;
};
Played play(MadeUpGame& game, const EngineOptions& options){
    Played ret;
    Engine engine(SCRIPT, game, game, options, ret.listener);
    ret.end = engine.run();
    return ret;
}
bool has_talked(const MadeUpGame& game, int person){
    return std::find(game.talked_to.begin(), game.talked_to.end(), person) != game.talked_to.end();
}
bool has_answered(const MadeUpGame& game, const std::string& answer){
    return std::find(game.answers.begin(), game.answers.end(), answer) != game.answers.end();
}

class Test_Story_Whole : public UnitTest{
public:
    Test_Story_Whole()
        : UnitTest("AIPlaysAll::GameBoyStory - a made-up story from a new game to its end, with a lost battle and training")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        MadeUpGame game;
        EngineOptions options;
        options.new_game = true;
        const Played played = play(game, options);
        const Listener& listener = played.listener;
        logger.log("It went: " + listener.words());
        CHECK_THAT(played.end.done, "it did not reach the end: " + played.end.why);
        CHECK_THAT(game.now.hall, "the king was not reached");
        CHECK_THAT(listener.count("lost 1") == 1 && listener.count("badge 1") == 1, "the boss is lost to once, then beaten");
        CHECK_THAT(listener.count("caught RAT") == 1, "the RAT is caught, once");
        CHECK_THAT(
            listener.count("saved 1") == 1 && listener.count("saved 2") == 2 && listener.count("saved 3") == 1 && listener.count("saved 4") == 1,
            "a save after every part, and one after the training"
        );
        CHECK_THAT(listener.count("reset 1 save") == 0, "there was no need for a reset");
        CHECK_THAT(game.count_of(BALL) == 2, "three balls, and one was used");
        CHECK_THAT(
            game.now.team.size() == 2 && game.now.team[1].moves.size() == 3 && game.now.team[1].moves[2].number == CUT,
            "the RAT learned CUT"
        );
        CHECK_THAT(has_talked(game, 4) && !has_talked(game, 5) && !has_talked(game, 6), "only the steps for this starter and this edition");
        CHECK_THAT(has_talked(game, 7) && !game.now.events.count(SECRET), "the optional step is tried and left out");
        CHECK_THAT(has_answered(game, "isitcold:NO") && has_answered(game, "areyoumychild:YES"), "the answers of the step, in order");
        CHECK_THAT(has_answered(game, "doyouwanttogiv:NO"), "no nickname");
        CHECK_THAT(has_answered(game, "whoisit:BACK"), "nobody is picked from a list that nobody asked for");
        CHECK_THAT(has_answered(game, "whichmoveshoul:GROWL"), "GROWL goes for SLASH");

        MadeUpGame other;
        other.edition_number = 1;
        options.starter = 1;
        const Played again = play(other, options);
        CHECK_THAT(again.end.done, "the other starter did not reach the end: " + again.end.why);
        CHECK_THAT(!has_talked(other, 4) && has_talked(other, 5) && has_talked(other, 6), "the steps for the other starter and edition");
        return result_of(failures);
    }
};

class Test_Story_Trouble : public UnitTest{
public:
    Test_Story_Trouble()
        : UnitTest("AIPlaysAll::GameBoyStory - resets, giving up, and going on from a saved game")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        EngineOptions options;
        options.new_game = true;
        {
            //  Nothing comes of it until the game has been reset twice.
            MadeUpGame game;
            game.parcel_works_after_resets = 3;
            const Played played = play(game, options);
            logger.log("With two resets: " + played.listener.words());
            CHECK_THAT(played.end.done, "two resets were not enough: " + played.end.why);
            CHECK_THAT(played.listener.count("reset 2 new") == 1 && played.listener.count("reset 3 new") == 0, "it is reset twice, to a new game");
            CHECK_THAT(played.listener.count("failed 0 2") == 2, "the step that failed is said");
        }
        {
            //  Never.
            MadeUpGame game;
            game.parcel_works_after_resets = 1000;
            const Played played = play(game, options);
            CHECK_THAT(!played.end.done && !played.end.lost, "it cannot reach the end");
            CHECK_THAT(played.end.segment == 0 && played.end.step == 2 && !played.end.why.empty(), "it says where it ended");
            CHECK_THAT(played.listener.count("reset 3 new") == 1 && played.listener.count("reset 4 new") == 0, "three more tries");
        }
        {
            //  No way to the king: from the save before that part, and only that.
            MadeUpGame game;
            game.castle_is_open = false;
            const Played played = play(game, options);
            CHECK_THAT(!played.end.done && played.end.segment == 3 && played.end.step == 5, "the way to the king is closed");
            CHECK_THAT(played.listener.count("reset 3 save") == 1 && played.listener.count("segment 2 with 0") == 1, "back to the last save");
            CHECK_THAT(played.end.why.find("no way") != std::string::npos, "it says that there is no way, not " + played.end.why);

            //  Later it is open: on from there.
            game.castle_is_open = true;
            game.reset();
            options.new_game = false;
            const Played later = play(game, options);
            CHECK_THAT(later.end.done && later.listener.count("segment 3 with 1") == 1, "on from the save: " + later.end.why);
            CHECK_THAT(later.listener.count("segment 2 with 1") == 0, "what is done is not played again");
        }
        {
            //  A boss whom nobody can beat.
            MadeUpGame game;
            game.boss_level = 101;
            options.new_game = true;
            options.battle_tries = 3;
            const Played played = play(game, options);
            CHECK_THAT(!played.end.done && played.end.lost && played.listener.count("lost 4") == 1, "it gives up after three more tries");
        }
        {
            //  There is no saved game, and none was asked for.
            MadeUpGame game;
            options.new_game = false;
            const Played played = play(game, options);
            CHECK_THAT(!played.end.done && played.end.why.find("no saved game") != std::string::npos, "nothing to go on from: " + played.end.why);

            options.new_game_if_none = true;
            CHECK_THAT(play(game, options).end.done, "a new game begins when there is no saved one");
        }
        {
            //  The starter of the save counts, not the one of the option.
            MadeUpGame game;
            options.end = 2;
            CHECK_THAT(play(game, options).end.done, "the first three parts");
            options.end = -1;
            options.starter = 1;
            const Played later = play(game, options);
            CHECK_THAT(later.end.done && has_talked(game, 4) && !has_talked(game, 5), "on with the starter of the team");
            CHECK_THAT(later.listener.count("badge 1") == 0, "a badge that was there is not won");
        }
        return result_of(failures);
    }
};


}


void add_tests_GameBoyStory(UnitTestDatabase& database){
    database.add<Test_Story_Conditions>();
    database.add<Test_Story_Tables>();
    database.add<Test_Story_Whole>();
    database.add<Test_Story_Trouble>();
}


}
}
}
