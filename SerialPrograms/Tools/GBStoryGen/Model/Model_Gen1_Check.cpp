/*  Game Boy Story Generator: tries the model of Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *      gen1_check PRET [Red|Blue|Yellow] [--only WORD] [--seed N] [--trace]
 *
 *  PRET holds pokered and pokeyellow. Every part of the model is played by the
 *  program's own routines and read by its own memory readers. A line for each
 *  check; exit code 1 when one failed.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "../../../Source/AIPlaysAll/GameBoyStory/GameBoyStory_Side.h"
#include "Model.h"
#include "Model_Gen1_Source.h"

using namespace PokemonAutomation::AIPlaysAll::GameBoyStory;

namespace ClaudePlays = PokemonAutomation::AIPlaysAll::ClaudePlays;
using GBStoryGen::Model;
using GBStoryGen::Gen1::Source;

namespace{


//  What a check says when something is not as it should be.
struct Failed{
    explicit Failed(std::string text) : what(std::move(text)){}
    std::string what;
};

//  A game and the program's side of it.
class Session{
public:
    Session(const std::string& checkout, const std::string& edition, uint32_t seed);

    //  The program begins anew with whatever the game is at.
    void sit();
    void need(bool is, const std::string& what);

    //  Of the memory, by the names of the disassembly.
    int ram(const std::string& name, int offset = 0);
    bool event(const std::string& name);
    int count(const std::string& item);
    std::string species(size_t member);
    bool badge(int number);
    bool on_map(const std::string& map);

    //  To get somewhere quickly.
    void put(const std::string& map, int x, int y);
    void with(std::initializer_list<const char*> events);
    void item(const std::string& name, int number = 1);
    void mon(const std::string& species, int level);

    //  The program's routines; "map" and "person" may be names of the disassembly.
    Did run(const std::string& tool, Input input);
    Did choose(const std::vector<std::string>& words);
    //  Until the player can walk: battles are won, questions get these answers.
    void calm(std::vector<std::string> answers = {});
    bool reach(const std::string& map, int x = -1, int y = -1, std::vector<std::string> answers = {});
    void go(const std::string& map, int x = -1, int y = -1, const std::vector<std::string>& answers = {});
    void talk(const std::string& map, const std::string& person, const std::vector<std::string>& answers = {});
    //  What stands at a place of this map: a sign, a machine, a switch.
    void touch(int x, int y, const std::vector<std::string>& answers = {});
    void press(const std::string& button, int milliseconds);

    Source m_source;
    std::unique_ptr<Model> m_model;
    std::unique_ptr<GameSide> m_side;
    bool m_yellow;
    std::string m_said;                     //  By the last routine
    std::string m_all;                      //  By all of them since the check began
    uint64_t m_from = 0;
    bool m_tireless = false;                //  The team is healed after every battle
    uint64_t frames() const{ return m_model->frames() - m_from; }
};



Session::Session(const std::string& checkout, const std::string& edition, uint32_t seed)
    : m_source(checkout, edition)
    , m_model(GBStoryGen::make_gen1_model(checkout, edition, seed))
    , m_yellow(edition == "Yellow")
{
    sit();
}
void Session::sit(){
    std::string problem;
    m_side = make_red_blue_yellow_side(*m_model, *m_model, problem);
    if (!m_side){
        throw Failed("the program does not know this game: " + problem);
    }
    m_side->look();
}

void Session::need(bool is, const std::string& what){
    if (!is){
        throw Failed(what);
    }
}
int Session::ram(const std::string& name, int offset){
    const std::vector<uint8_t> bytes = m_model->read((uint32_t)(m_source.at(name) + offset), 1);
    return bytes.empty() ? -1 : bytes[0];
}
bool Session::event(const std::string& name){
    const int number = m_source.constant(name);
    return ((ram("wEventFlags", number / 8) >> (number % 8)) & 1) != 0;
}
int Session::count(const std::string& item){
    m_side->look();
    return m_side->count_of((uint16_t)m_source.constant(item));
}
std::string Session::species(size_t member){
    std::string name = m_side->team().at(member).species;
    std::transform(name.begin(), name.end(), name.begin(), [](char letter){ return letter >= 'a' && letter <= 'z' ? (char)(letter - 32) : letter; });
    return name;
}
bool Session::badge(int number){ return ((ram("wObtainedBadges") >> number) & 1) != 0; }
bool Session::on_map(const std::string& map){ return ram("wCurMap") == m_source.constant(map); }

void Session::put(const std::string& map, int x, int y){
    need(m_model->put_player(map, x, y), "could not put the player on " + map);
    m_side->look();
}
void Session::with(std::initializer_list<const char*> events){
    for (const char* const one : events){
        need(m_model->set_event(one, true), std::string("no event ") + one);
    }
}
void Session::item(const std::string& name, int number){
    need(m_model->give_item(name, number), "no item " + name);
    m_side->look();
}
void Session::mon(const std::string& species, int level){
    need(m_model->give_pokemon(species, level), "no Pokemon " + species);
    m_side->look();
}

Did Session::run(const std::string& tool, Input input){
    for (auto& [key, value] : input){
        if (key == "map"){
            key = "map_number";
            value = std::to_string(m_source.constant(value));
        }else if (key == "person"){
            key = "person_number";
            if (value.find_first_not_of("0123456789") != std::string::npos){
                value = std::to_string(m_source.constant(value));
            }
        }
    }
    m_side->look();
    const Did did = m_side->run(tool, input);
    m_side->look();
    m_said = tool + ": " + did.text;
    m_all += did.text + "\n";
    return did;
}
Did Session::choose(const std::vector<std::string>& words){
    const Did did = m_side->choose(words);
    m_side->look();
    m_said = "choose: " + did.text;
    m_all += did.text + "\n";
    return did;
}

//  Until the player can walk: battles are won, questions answered.
void Session::calm(std::vector<std::string> answers){
    int still = 0;
    int stuck = 0;
    for (int round = 0; round < 90; round++){
        m_side->look();
        const auto waits = [&]{
            const Question question = m_side->question();
            bool is = question.find("YES") >= 0;
            for (const std::string& one : answers){
                is |= question.find(one) >= 0;
            }
            return is;
        };
        if (m_side->battle() && !waits()){
            still = 0;
            const uint64_t mark = m_side->mark();
            const Did did = run("battle", {{"what", "win"}, {"stop_below", "0"}});
            if (m_side->battle() && m_side->mark() == mark && !m_side->question()){
                //  A ghost, or a wild Pokemon that is not worth it.
                if (m_side->battle() == 1){
                    (void)run("battle", {{"what", "run"}});
                }
                need(++stuck < 12, "the battle does not go on");
            }else{
                stuck = 0;
            }
            continue;
        }
        if (const Question question = m_side->question()){
            still = 0;
            std::string answer = question.find("NO") >= 0 ? "NO" : question.find("CANCEL") >= 0 ? "CANCEL" : question.find("EXIT") >= 0 ? "EXIT" : "";
            for (size_t one = 0; one < answers.size(); one++){
                if (question.find(answers[one]) >= 0){
                    answer = answers[one];
                    answers.erase(answers.begin() + (ptrdiff_t)one);
                    break;
                }
            }
            if (answer.empty()){
                throw Failed("a question without an answer: " + question.asked);
            }
            const Did did = choose({answer});
            need(did.ok, "could not choose " + answer);
            continue;
        }
        //  Between a battle and what is said after it is a moment of rest too.
        if (m_side->free_to_walk()){
            if (++still > 2){
                if (m_tireless){
                    m_model->heal_team();
                    m_side->look();
                }
                return;
            }
            press("", 150);
            continue;
        }
        still = 0;
        //  A text that waits, or somebody who walks.
        press("", 400);
        m_side->look();
        if (!m_side->free_to_walk() && !m_side->battle() && !m_side->question()){
            press("A", 100);
        }
    }
    throw Failed("the game does not come to rest");
}

bool Session::reach(const std::string& map, int x, int y, std::vector<std::string> answers){
    const int number = m_source.constant(map);
    Input input = {{"map", map}, {"wild", "run"}};
    if (x >= 0){
        input.push_back({"x", std::to_string(x)});
        input.push_back({"y", std::to_string(y)});
    }
    int still = 0;
    for (int round = 0; round < 60 && still < 3; round++){
        m_side->look();
        const Place before = m_side->place();
        const uint64_t mark = m_side->mark();
        if (before.map == number && x < 0 && m_side->free_to_walk()){
            return true;
        }
        (void)run("walk_to", input);
        const std::string said = m_said;
        calm(answers);
        m_said = said;
        const Place now = m_side->place();
        if (now.map == number && (x < 0 || (now.x == x && now.y == y))){
            return true;
        }
        still = now == before && m_side->mark() == mark ? still + 1 : 0;
    }
    return false;
}
void Session::go(const std::string& map, int x, int y, const std::vector<std::string>& answers){
    need(reach(map, x, y, answers), "did not get to " + map + (x < 0 ? "" : " (" + std::to_string(x) + ", " + std::to_string(y) + ")"));
}
void Session::talk(const std::string& map, const std::string& person, const std::vector<std::string>& answers){
    for (int round = 0; round < 12; round++){
        const Did did = run("talk", {{"map", map}, {"person", person}, {"wild", "run"}});
        const std::string said = m_said;
        //  Somebody on the way may have wanted to fight first.
        const bool stopped = did.text.find("Stopped at") != std::string::npos || did.text.find("On the way") != std::string::npos;
        calm(answers);
        m_said = said;
        if (did.ok && !stopped){
            return;
        }
    }
    throw Failed("could not talk to " + person);
}
void Session::touch(int x, int y, const std::vector<std::string>& answers){
    const std::string map = std::to_string(m_side->place().map);
    for (int round = 0; round < 6; round++){
        const Did did = run("talk", {{"map_number", map}, {"x", std::to_string(x)}, {"y", std::to_string(y)}, {"wild", "run"}});
        const std::string said = m_said;
        const bool stopped = did.text.find("Stopped at") != std::string::npos || did.text.find("On the way") != std::string::npos;
        calm(answers);
        m_said = said;
        if (did.ok && !stopped){
            return;
        }
    }
    throw Failed("nothing answers at (" + std::to_string(x) + ", " + std::to_string(y) + ")");
}
void Session::press(const std::string& button, int milliseconds){
    ClaudePlays::PadInput input;
    if (!button.empty()){
        input.buttons.push_back(button);
    }
    m_model->hold(input, std::chrono::milliseconds(milliseconds));
    ClaudePlays::PadInput none;
    m_model->hold(none, std::chrono::milliseconds(200));
    m_side->look();
}



// ---------------------------------------------------------------------------
//  The checks, in the order of the story
// ---------------------------------------------------------------------------

struct Check{
    const char* name;
    std::function<void(Session&)> what;
    bool only_yellow = false;
};

//  Somebody who learns every machine and wins.
void strong_one(Session& s){
    s.mon("MEW", 80);
    s.m_tireless = true;
}
void teach(Session& s, const std::string& machine, const std::string& forget){
    s.item(machine);
    const std::string name = s.m_side->item_name((uint16_t)s.m_source.constant(machine));
    const Did did = s.run("item", {{"what", "teach"}, {"item", name}, {"on", "MEW"}, {"forget", forget}});
    s.need(did.ok, "could not teach " + machine);
    bool knows = false;
    const Mate mate = s.m_side->team().at(0);
    for (const MateMove& move : mate.moves){
        knows |= move.number == s.m_side->move_of_machine((uint16_t)s.m_source.constant(machine));
    }
    s.need(knows, "it does not know " + machine);
}
//  Onto a hole of this map.
void fall(Session& s, int x, int y, const std::string& to){
    const uint16_t map = s.m_side->place().map;
    for (int round = 0; round < 12 && s.m_side->place().map == map; round++){
        (void)s.run("walk_to", {{"map_number", std::to_string(map)}, {"x", std::to_string(x)}, {"y", std::to_string(y)}, {"wild", "run"}});
        const std::string said = s.m_said;
        s.calm();
        s.m_said = said;
    }
    s.need(s.on_map(to), "no fall to " + to);
}
//  A boulder of this map to a place; it may be gone then.
void push(Session& s, const std::string& boulder, int x, int y){
    const uint16_t map = s.m_side->place().map;
    const int person = s.m_source.constant(boulder);
    int is_x = 0;
    int is_y = 0;
    for (int round = 0; round < 12; round++){
        s.m_side->look();
        if (!s.m_side->where_is(map, person, is_x, is_y) || (is_x == x && is_y == y)){
            return;
        }
        (void)s.run("field_move", {
            {"move", "strength"}, {"x", std::to_string(is_x)}, {"y", std::to_string(is_y)}, {"to_x", std::to_string(x)}, {"to_y", std::to_string(y)}
        });
        const std::string said = s.m_said;
        s.calm();
        s.m_said = said;
    }
    throw Failed(boulder + " does not come to (" + std::to_string(x) + ", " + std::to_string(y) + ")");
}
//  Walks to and fro in the grass until something comes.
void find_wild(Session& s){
    const Place start = s.m_side->place();
    int x = 0;
    int y = 0;
    s.need(s.m_side->beside(start.map, start.x, start.y, x, y), "no place beside this one");
    for (int round = 0; round < 200 && !s.m_side->battle(); round++){
        const bool back = round % 2 != 0;
        (void)s.run("walk_to", {
            {"map_number", std::to_string(start.map)}, {"x", std::to_string(back ? start.x : x)}, {"y", std::to_string(back ? start.y : y)}, {"wild", "stop"}
        });
    }
    s.need(s.m_side->battle() == 1, "no wild Pokemon came");
}

void begin(Session& s){
    const Did did = s.m_side->new_game();
    s.need(did.ok, "new_game: " + did.text);
    s.need(s.on_map("REDS_HOUSE_2F"), "not in the player's room");
    const Did set = s.m_side->set_options();
    s.need(set.ok, "set_options: " + set.text);
    s.need((s.ram("wOptions") & 15) == s.m_source.constant("TEXT_DELAY_FAST"), "the text is not fast");
}

const std::vector<Check>& checks(){
    static const std::vector<Check> ALL = {
        {"Oak, the starter, the rival, the parcel, the Pokedex", [](Session& s){
            s.go("REDS_HOUSE_1F");
            s.go("PALLET_TOWN");
            (void)s.reach("ROUTE_1");
            s.need(s.on_map("OAKS_LAB"), "Oak did not take the player to his laboratory");
            s.talk("OAKS_LAB", s.m_yellow ? "OAKSLAB_EEVEE_POKE_BALL" : "OAKSLAB_CHARMANDER_POKE_BALL", s.m_yellow ? std::vector<std::string>{"NO"} : std::vector<std::string>{"YES", "NO"});
            s.need(s.event("EVENT_GOT_STARTER") && s.m_side->team().size() == 1, "no starter");
            s.need(s.species(0) == (s.m_yellow ? "PIKACHU" : "CHARMANDER"), "the wrong starter: " + s.species(0));
            s.go("PALLET_TOWN");
            s.need(s.event("EVENT_BATTLED_RIVAL_IN_OAKS_LAB"), "the rival did not fight");
            s.go("VIRIDIAN_CITY");
            s.go("VIRIDIAN_MART");
            s.need(s.count("OAKS_PARCEL") == 1, "no parcel");
            s.need(!s.reach("ROUTE_2"), "the old man let the player pass");
            s.go("OAKS_LAB");
            s.talk("OAKS_LAB", "OAKSLAB_OAK1");
            s.need(s.event("EVENT_GOT_POKEDEX") && s.count("OAKS_PARCEL") == 0, "no Pokedex");
        }},
        {"heal, buy, sell, a hidden item", [](Session& s){
            s.with({"EVENT_GOT_POKEDEX", "EVENT_OAK_GOT_PARCEL", "EVENT_GOT_OAKS_PARCEL"});
            s.mon("CHARMANDER", 9);
            s.m_model->give_money(3000);
            s.put("VIRIDIAN_CITY", 19, 30);
            s.need(s.run("heal", {}).ok, "not healed");
            s.go("VIRIDIAN_MART");
            const int before = s.m_side->money();
            s.need(s.run("shop", {{"what", "buy"}, {"item", "POKE BALL"}, {"count", "7"}}).ok, "nothing bought");
            s.need(s.count("POKE_BALL") == 7 && s.m_side->money() == before - 1400, "the wrong number or price");
            s.need(s.run("shop", {{"what", "sell"}, {"item", "POKE BALL"}, {"count", "2"}}).ok, "nothing sold");
            s.need(s.count("POKE_BALL") == 5 && s.m_side->money() == before - 1200, "the wrong number or price of the sale");
        }},
        {"a wild battle, a catch, running away", [](Session& s){
            s.mon("CHARMANDER", 9);
            s.item("POKE_BALL", 30);
            s.put("ROUTE_1", 14, 13);
            find_wild(s);
            const int at = s.m_side->foe().first;
            for (int round = 0; round < 12 && s.m_side->team().size() < 2; round++){
                if (!s.m_side->battle()){
                    find_wild(s);
                }
                (void)s.run("battle", {{"what", "catch"}});
                s.calm({"NO"});
            }
            s.need(s.m_side->team().size() == 2, "nothing was caught");
            (void)at;
            find_wild(s);
            for (int round = 0; round < 5 && s.m_side->battle(); round++){
                (void)s.run("battle", {{"what", "run"}});
            }
            s.need(!s.m_side->battle(), "could not run away");
            find_wild(s);
            (void)s.run("battle", {{"what", "win"}, {"stop_below", "0"}});
            s.need(!s.m_side->battle(), "the battle was not won");
        }},
        {"levels, a new move for an old one, an evolution", [](Session& s){
            s.mon("BULBASAUR", 19);
            for (int round = 0; round < 30 && s.m_side->team()[0].level < 20; round++){
                s.m_model->heal_team();
                s.put("DIGLETTS_CAVE", 20, 20);
                find_wild(s);
                (void)s.run("battle", {{"what", "win"}, {"stop_below", "0"}});
                s.calm({"YES", "GROWL"});
            }
            const Mate mate = s.m_side->team().at(0);
            s.need(mate.level >= 20 && s.species(0) == "IVYSAUR", "no IVYSAUR but " + mate.species + " " + std::to_string(mate.level));
            bool learned = false;
            for (const MateMove& move : mate.moves){
                learned |= move.number == s.m_source.constant("POISONPOWDER");
                s.need(move.number != s.m_source.constant("GROWL"), "GROWL is still known");
            }
            s.need(learned, "POISONPOWDER is not known");
        }},
        {"the guide of Pewter, Brock", [](Session& s){
            s.with({"EVENT_GOT_POKEDEX"});
            strong_one(s);
            s.put("PEWTER_CITY", 19, 20);
            s.need(!s.reach("ROUTE_3"), "past the guide without a badge");
            s.go("PEWTER_GYM");
            s.talk("PEWTER_GYM", "PEWTERGYM_BROCK");
            s.need(s.badge(0) && s.count("TM_BIDE") == 1 && s.event("EVENT_BEAT_BROCK"), "no BOULDERBADGE");
            s.go("PEWTER_CITY");
            s.go("ROUTE_3");
        }},
        {"Mt. Moon and its fossils", [](Session& s){
            strong_one(s);
            s.put("ROUTE_4", 18, 6);
            s.go("MT_MOON_1F");
            s.put("MT_MOON_B2F", 25, 10);
            s.go("MT_MOON_B2F", 13, 8);
            s.talk("MT_MOON_B2F", "MTMOONB2F_HELIX_FOSSIL", {"YES"});
            s.need(s.count("HELIX_FOSSIL") == 1, "no fossil");
            s.need(s.event("EVENT_BEAT_MT_MOON_EXIT_SUPER_NERD"), "the man did not fight");
            s.go("MT_MOON_B1F");
            s.go("ROUTE_4");
        }},
        {"Cerulean: the rival, the bridge, Bill, Misty, the thief", [](Session& s){
            strong_one(s);
            s.put("CERULEAN_CITY", 20, 18);
            s.go("ROUTE_24");
            s.need(s.event("EVENT_BEAT_CERULEAN_RIVAL"), "the rival did not come");
            s.go("ROUTE_25");
            s.need(s.count("NUGGET") == 1 || s.event("EVENT_GOT_NUGGET"), "no NUGGET");
            s.go("BILLS_HOUSE");
            s.talk("BILLS_HOUSE", "BILLSHOUSE_BILL_POKEMON", {"YES"});
            s.touch(1, 4);
            s.talk("BILLS_HOUSE", "BILLSHOUSE_BILL1");
            s.need(s.count("S_S_TICKET") == 1, "no S.S. TICKET");
            (void)s.run("heal", {});
            s.go("CERULEAN_GYM");
            s.talk("CERULEAN_GYM", "CERULEANGYM_MISTY");
            s.need(s.badge(1), "no CASCADEBADGE");
            s.go("CERULEAN_CITY");
            s.go("CERULEAN_TRASHED_HOUSE");
            s.go("CERULEAN_CITY", 30, 9);
            if (!s.event("EVENT_BEAT_CERULEAN_ROCKET_THIEF")){
                s.talk("CERULEAN_CITY", "CERULEANCITY_ROCKET");
            }
            s.need(s.count("TM_DIG") == 1, "no TM28");
        }},
        {"the bicycle", [](Session& s){
            strong_one(s);
            s.put("VERMILION_CITY", 10, 15);
            s.go("POKEMON_FAN_CLUB");
            s.talk("POKEMON_FAN_CLUB", "POKEMONFANCLUB_CHAIRMAN", {"YES"});
            s.need(s.count("BIKE_VOUCHER") == 1, "no voucher");
            s.put("CERULEAN_CITY", 14, 27);
            s.go("BIKE_SHOP");
            s.talk("BIKE_SHOP", "BIKESHOP_CLERK");
            s.need(s.count("BICYCLE") == 1 && s.count("BIKE_VOUCHER") == 0, "no BICYCLE");
            s.go("CERULEAN_CITY");
            s.need(s.run("item", {{"what", "use"}, {"item", "BICYCLE"}}).ok, "could not use it");
            s.need(s.ram("wWalkBikeSurfState") == 1, "not on the bicycle");
            s.go("CERULEAN_CITY", 20, 20);
        }},
        {"the S.S. Anne, CUT, Lt. Surge", [](Session& s){
            strong_one(s);
            s.item("S_S_TICKET");
            s.put("VERMILION_CITY", 11, 5);
            s.go("VERMILION_DOCK");
            s.go("SS_ANNE_1F");
            s.go("SS_ANNE_CAPTAINS_ROOM");
            s.need(s.ram("wSSAnne2FCurScript") > 0, "the rival did not come");
            s.talk("SS_ANNE_CAPTAINS_ROOM", "SSANNECAPTAINSROOM_CAPTAIN");
            s.need(s.count("HM_CUT") == 1, "no HM01");
            s.go("VERMILION_CITY");
            s.calm();
            s.need(s.event("EVENT_SS_ANNE_LEFT"), "the ship did not leave");
            s.need(!s.reach("VERMILION_DOCK"), "the dock is still open");
            teach(s, "HM_CUT", "TRANSFORM");
            s.m_model->set_badge(1, true);
            s.put("VERMILION_CITY", 15, 17);
            const Did cut = s.run("field_move", {{"move", "cut"}});
            s.need(cut.ok, "no tree was cut");
            s.go("VERMILION_GYM");
            for (int round = 0; round < 40 && !s.event("EVENT_2ND_LOCK_OPENED"); round++){
                int x = 0;
                int y = 0;
                s.need(s.m_side->switch_can(x, y), "no can to look into");
                s.touch(x, y);
            }
            s.need(s.event("EVENT_2ND_LOCK_OPENED"), "the door did not open");
            s.talk("VERMILION_GYM", "VERMILIONGYM_LT_SURGE");
            s.need(s.badge(2), "no THUNDERBADGE");
        }},
        {"FLASH in Rock Tunnel", [](Session& s){
            strong_one(s);
            teach(s, "HM_FLASH", "TRANSFORM");
            s.m_model->set_badge(0, true);
            s.put("ROUTE_10", 11, 20);
            s.go("ROCK_TUNNEL_1F");
            s.need(s.ram("wMapPalOffset") == 6, "it is not dark");
            s.need(s.run("field_move", {{"move", "flash"}}).ok, "no light");
            s.need(s.ram("wMapPalOffset") == 0, "it is still dark");
            s.go("ROCK_TUNNEL_B1F");
        }},
        {"Celadon: Erika, EEVEE, drinks for the guards", [](Session& s){
            strong_one(s);
            s.m_model->give_money(9000);
            teach(s, "HM_CUT", "TRANSFORM");
            s.m_model->set_badge(1, true);
            s.put("CELADON_CITY", 24, 12);
            s.go("CELADON_MART_1F");
            s.go("CELADON_MART_ROOF");
            s.touch(10, 1, {"FRESH WATER"});
            s.touch(11, 1, {"FRESH WATER"});
            s.need(s.count("FRESH_WATER") == 2, "no FRESH WATER");
            s.talk("CELADON_MART_ROOF", "CELADONMARTROOF_LITTLE_GIRL", {"YES", "FRESH WATER"});
            s.need(s.count("TM_ICE_BEAM") == 1, "no TM13");
            s.go("CELADON_MART_1F");
            s.go("CELADON_CITY");
            s.go("CELADON_MANSION_ROOF_HOUSE");
            s.talk("CELADON_MANSION_ROOF_HOUSE", "CELADONMANSION_ROOF_HOUSE_EEVEE_POKEBALL", {"NO"});
            s.need(s.m_side->team().size() == 2, "no EEVEE");
            s.go("CELADON_CITY");
            s.go("ROUTE_7");
            s.go("SAFFRON_CITY");
            s.need(s.count("FRESH_WATER") == 0, "the guard did not drink");
            s.go("CELADON_CITY", 40, 12);
            (void)s.reach("CELADON_GYM");
            if (!s.on_map("CELADON_GYM")){
                s.go("CELADON_CITY", 35, 31);
                s.need(s.run("field_move", {{"move", "cut"}}).ok, "no tree was cut");
                s.go("CELADON_GYM");
            }
            if (!s.reach("CELADON_GYM", 4, 4)){
                (void)s.run("field_move", {{"move", "cut"}});
                s.go("CELADON_GYM", 4, 4);
            }
            s.talk("CELADON_GYM", "CELADONGYM_ERIKA");
            s.need(s.badge(3), "no RAINBOWBADGE");
        }},
        {"the Rocket Hideout: the poster, the LIFT KEY, the elevator, Giovanni", [](Session& s){
            strong_one(s);
            s.put("CELADON_CITY", 28, 20);
            s.go("GAME_CORNER");
            s.need(!s.reach("ROCKET_HIDEOUT_B1F"), "the stairs are open from the beginning");
            s.talk("GAME_CORNER", "GAMECORNER_ROCKET");
            s.touch(9, 4);
            s.need(s.event("EVENT_FOUND_ROCKET_HIDEOUT"), "no switch behind the poster");
            s.go("ROCKET_HIDEOUT_B1F");
            s.go("ROCKET_HIDEOUT_B4F", 19, 11);
            const std::string rocket = s.m_yellow ? "ROCKETHIDEOUTB4F_ROCKET" : "ROCKETHIDEOUTB4F_ROCKET3";
            s.talk("ROCKET_HIDEOUT_B4F", rocket);
            if (!s.m_side->is_there((uint16_t)s.m_source.constant("ROCKET_HIDEOUT_B4F"), s.m_source.constant("ROCKETHIDEOUTB4F_LIFT_KEY"))){
                s.talk("ROCKET_HIDEOUT_B4F", rocket);
            }
            s.talk("ROCKET_HIDEOUT_B4F", "ROCKETHIDEOUTB4F_LIFT_KEY");
            s.need(s.count("LIFT_KEY") == 1, "no LIFT KEY");
            s.go("ROCKET_HIDEOUT_ELEVATOR");
            s.need(s.run("elevator", {{"floor", "B4F"}}).ok, "the elevator does not go");
            s.go("ROCKET_HIDEOUT_B4F");
            s.need(s.m_side->place().y == 15, "not in front of the elevator of B4F");
            if (s.m_yellow){
                (void)s.reach("ROCKET_HIDEOUT_B4F", 24, 13);
                s.need(s.event("EVENT_BEAT_ROCKET_HIDEOUT_4_JESSIE_JAMES"), "Jessie and James did not come");
            }else{
                s.need(!s.reach("ROCKET_HIDEOUT_B4F", 25, 5), "the door is open without a battle");
                s.talk("ROCKET_HIDEOUT_B4F", "ROCKETHIDEOUTB4F_ROCKET1");
                s.talk("ROCKET_HIDEOUT_B4F", "ROCKETHIDEOUTB4F_ROCKET2");
            }
            s.talk("ROCKET_HIDEOUT_B4F", "ROCKETHIDEOUTB4F_GIOVANNI");
            s.talk("ROCKET_HIDEOUT_B4F", "ROCKETHIDEOUTB4F_SILPH_SCOPE");
            s.need(s.count("SILPH_SCOPE") == 1, "no SILPH SCOPE");
            s.go("ROCKET_HIDEOUT_ELEVATOR");
            s.need(s.run("elevator", {{"floor", "B2F"}}).ok, "the elevator does not go back");
            s.go("ROCKET_HIDEOUT_B2F");
            s.go("CELADON_CITY");
        }},
        {"Pokemon Tower: the rival, a ghost, Mr. Fuji, the POKE FLUTE", [](Session& s){
            strong_one(s);
            s.put("LAVENDER_TOWN", 14, 7);
            s.go("POKEMON_TOWER_3F");
            s.need(s.event("EVENT_BEAT_POKEMON_TOWER_RIVAL"), "the rival did not come");
            s.put("POKEMON_TOWER_3F", 13, 14);
            find_wild(s);
            (void)s.run("battle", {{"what", "win"}});
            s.need(s.m_side->battle() == 1, "a ghost was beaten without the SILPH SCOPE");
            for (int round = 0; round < 5 && s.m_side->battle(); round++){
                (void)s.run("battle", {{"what", "run"}});
            }
            s.need(!s.m_side->battle(), "could not run from the ghost");
            //  A ball lies in the only way.
            s.talk("POKEMON_TOWER_6F", "POKEMONTOWER6F_RARE_CANDY");
            s.need(!s.reach("POKEMON_TOWER_7F"), "past the ghost without the SILPH SCOPE");
            s.need(!s.event("EVENT_BEAT_GHOST_MAROWAK"), "the ghost is gone");
            s.item("SILPH_SCOPE");
            s.go("POKEMON_TOWER_7F");
            s.need(s.event("EVENT_BEAT_GHOST_MAROWAK"), "MAROWAK did not come");
            if (!s.reach("POKEMON_TOWER_7F", 10, 5)){
                s.go("POKEMON_TOWER_7F", 10, 5);
            }
            if (s.m_yellow){
                s.need(s.event("EVENT_BEAT_POKEMONTOWER_7_JESSIE_JAMES"), "Jessie and James did not come");
            }
            s.talk("POKEMON_TOWER_7F", "POKEMONTOWER7F_MR_FUJI");
            s.need(s.on_map("MR_FUJIS_HOUSE"), "Mr. Fuji did not take the player along");
            s.talk("MR_FUJIS_HOUSE", "MRFUJISHOUSE_MR_FUJI");
            s.need(s.count("POKE_FLUTE") == 1, "no POKE FLUTE");
            s.go("LAVENDER_TOWN");
        }},
        {"both SNORLAX", [](Session& s){
            strong_one(s);
            s.item("POKE_FLUTE");
            s.put("ROUTE_12", 10, 60);
            s.need(!s.reach("ROUTE_12", 10, 66), "past a sleeping SNORLAX");
            s.go("ROUTE_12", 10, 61);
            s.need(s.run("item", {{"what", "use"}, {"item", "POKE FLUTE"}}).ok, "the flute does not play");
            s.calm();
            s.need(s.event("EVENT_BEAT_ROUTE12_SNORLAX"), "SNORLAX of Route 12 still sleeps");
            s.go("ROUTE_12", 10, 66);
            s.put("ROUTE_16", 28, 10);
            s.go("ROUTE_16", 27, 10);
            s.need(s.run("item", {{"what", "use"}, {"item", "POKE FLUTE"}}).ok, "the flute does not play");
            s.calm();
            s.need(s.event("EVENT_BEAT_ROUTE16_SNORLAX"), "SNORLAX of Route 16 still sleeps");
            s.need(!s.reach("ROUTE_16", 14, 11), "past the gate without a bicycle");
        }},
        {"HM02, FLY, the bicycle on the Cycling Road", [](Session& s){
            strong_one(s);
            teach(s, "HM_CUT", "TRANSFORM");
            s.m_model->set_badge(1, true);
            s.m_model->set_badge(2, true);
            //  Only a town that was visited is on the map.
            s.put("PALLET_TOWN", 5, 7);
            s.put("ROUTE_16", 38, 10);
            if (!s.reach("ROUTE_16_FLY_HOUSE")){
                s.need(s.run("field_move", {{"move", "cut"}, {"to", "Route 16 Fly House"}}).ok || s.run("field_move", {{"move", "cut"}}).ok, "no tree was cut");
                s.go("ROUTE_16_FLY_HOUSE");
            }
            s.talk("ROUTE_16_FLY_HOUSE", "ROUTE16FLYHOUSE_BRUNETTE_GIRL");
            s.need(s.count("HM_FLY") == 1, "no HM02");
            s.go("ROUTE_16");
            teach(s, "HM_FLY", "MEGA PUNCH");
            s.need(s.run("field_move", {{"move", "fly"}, {"to", "Pallet Town"}}).ok, "it does not fly");
            s.calm();
            s.need(s.on_map("PALLET_TOWN"), "not in Pallet Town");
            s.item("BICYCLE");
            s.item("POKE_FLUTE");
            s.put("ROUTE_16", 27, 10);
            s.need(s.run("item", {{"what", "use"}, {"item", "POKE FLUTE"}}).ok, "the flute does not play");
            s.calm();
            s.go("ROUTE_16", 14, 11);
            s.go("ROUTE_17");
            s.need(s.ram("wWalkBikeSurfState") == 1, "not on the bicycle");
            s.go("ROUTE_18");
            s.go("FUCHSIA_CITY");
            s.need(s.ram("wWalkBikeSurfState") <= 1, "neither walking nor cycling");
        }},
        {"Silph Co.: the CARD KEY, its doors, the rival, LAPRAS, Giovanni", [](Session& s){
            strong_one(s);
            s.put("SAFFRON_CITY", 18, 24);
            s.need(!s.reach("SILPH_CO_1F"), "the door of Silph Co. is not guarded");
            s.item("SILPH_SCOPE");
            s.put("POKEMON_TOWER_7F", 10, 5);
            s.talk("POKEMON_TOWER_7F", "POKEMONTOWER7F_MR_FUJI");
            s.put("SAFFRON_CITY", 18, 24);
            s.go("SILPH_CO_1F");
            //  (From a teleporter of 9F: on the ways past them stand two ROCKETs.)
            s.talk("SILPH_CO_5F", "SILPHCO5F_CARD_KEY");
            s.need(s.count("CARD_KEY") == 1, "no CARD KEY");
            s.go("SILPH_CO_7F", 5, 6);
            s.need(s.event("EVENT_BEAT_SILPH_CO_RIVAL"), "the rival did not come");
            s.talk("SILPH_CO_7F", "SILPHCO7F_SILPH_WORKER_M1", {"NO"});
            s.need(s.m_side->team().size() == 2 && s.species(1) == "LAPRAS", "no LAPRAS");
            s.go("SILPH_CO_11F");
            s.go("SILPH_CO_11F", 6, 13);
            s.need(s.event("EVENT_BEAT_SILPH_CO_GIOVANNI"), "Giovanni is not beaten");
            if (s.m_yellow){
                s.need(s.event("EVENT_BEAT_SILPH_CO_11F_JESSIE_JAMES"), "Jessie and James did not come");
            }
            s.talk("SILPH_CO_11F", "SILPHCO11F_SILPH_PRESIDENT");
            s.need(s.count("MASTER_BALL") == 1, "no MASTER BALL");
            s.go("SILPH_CO_7F");
            s.go("SAFFRON_CITY");
            s.go("SAFFRON_GYM");
            s.talk("SAFFRON_GYM", "SAFFRONGYM_SABRINA");
            s.need(s.badge(5), "no MARSHBADGE");
            s.go("SAFFRON_CITY");
        }},
        {"the Fighting Dojo", [](Session& s){
            strong_one(s);
            s.put("SAFFRON_CITY", 26, 5);
            s.go("FIGHTING_DOJO");
            s.talk("FIGHTING_DOJO", "FIGHTINGDOJO_KARATE_MASTER");
            s.talk("FIGHTING_DOJO", "FIGHTINGDOJO_HITMONLEE_POKE_BALL", {"YES", "NO"});
            s.need(s.m_side->team().size() == 2, "no HITMONLEE");
        }},
        {"the Safari Zone, its teeth, HM03, HM04", [](Session& s){
            strong_one(s);
            s.m_model->give_money(5000);
            s.put("FUCHSIA_CITY", 18, 6);
            s.go("SAFARI_ZONE_GATE");
            (void)s.reach("SAFARI_ZONE_CENTER", -1, -1, {"YES"});
            s.need(s.on_map("SAFARI_ZONE_CENTER"), "not in the Safari Zone");
            s.need(s.ram("wNumSafariBalls") == 30, "not 30 balls");
            s.go("SAFARI_ZONE_CENTER", 18, 6);
            find_wild(s);
            for (int round = 0; round < 10 && s.m_side->battle(); round++){
                (void)s.run("battle", {{"what", round < 2 ? "catch" : "run"}});
                s.calm({"NO"});
            }
            s.need(s.ram("wNumSafariBalls") < 30, "no ball was thrown");
            s.talk("SAFARI_ZONE_WEST", "SAFARIZONEWEST_GOLD_TEETH");
            s.need(s.count("GOLD_TEETH") == 1, "no GOLD TEETH");
            s.go("SAFARI_ZONE_SECRET_HOUSE");
            s.talk("SAFARI_ZONE_SECRET_HOUSE", "SAFARIZONESECRETHOUSE_FISHING_GURU");
            s.need(s.count("HM_SURF") == 1, "no HM03");
            s.go("SAFARI_ZONE_WEST");
            for (int round = 0; round < 120 && !s.on_map("SAFARI_ZONE_GATE"); round++){
                (void)s.reach("SAFARI_ZONE_WEST", 21, round % 2 ? 2 : 5);
                (void)s.reach("SAFARI_ZONE_WEST", 21, round % 2 ? 5 : 2);
            }
            s.need(s.on_map("SAFARI_ZONE_GATE"), "the steps do not end");
            s.calm();
            s.go("FUCHSIA_CITY");
            s.need(!s.event("EVENT_IN_SAFARI_ZONE"), "still in the Safari Zone");
            s.go("WARDENS_HOUSE");
            s.talk("WARDENS_HOUSE", "WARDENSHOUSE_WARDEN");
            s.need(s.count("HM_STRENGTH") == 1 && s.count("GOLD_TEETH") == 0, "no HM04");
            s.go("FUCHSIA_GYM");
            s.talk("FUCHSIA_GYM", "FUCHSIAGYM_KOGA");
            s.need(s.badge(4), "no SOULBADGE");
        }},
        {"SURF, STRENGTH, the boulders of the Seafoam Islands, ARTICUNO", [](Session& s){
            strong_one(s);
            s.mon("CHARIZARD", 80);         //  (Who is frozen stays frozen.)
            for (int number = 0; number < 6; number++){
                s.m_model->set_badge(number, true);
            }
            teach(s, "HM_SURF", "TRANSFORM");
            teach(s, "HM_STRENGTH", "MEGA PUNCH");
            s.put("ROUTE_19", 9, 8);
            s.go("ROUTE_20");
            s.need(s.ram("wWalkBikeSurfState") == 2, "not on the water");
            s.go("SEAFOAM_ISLANDS_1F");
            push(s, "SEAFOAMISLANDS1F_BOULDER1", 17, 6);
            push(s, "SEAFOAMISLANDS1F_BOULDER2", 24, 6);
            s.go("SEAFOAM_ISLANDS_B1F");
            //  (Behind each of them; the parts of this floor hang together by others.)
            s.go("SEAFOAM_ISLANDS_B1F", 16, 6);
            push(s, "SEAFOAMISLANDSB1F_BOULDER1", 18, 6);
            s.go("SEAFOAM_ISLANDS_B1F", 21, 6);
            push(s, "SEAFOAMISLANDSB1F_BOULDER2", 23, 6);
            s.go("SEAFOAM_ISLANDS_B2F");
            s.go("SEAFOAM_ISLANDS_B2F", 17, 6);
            push(s, "SEAFOAMISLANDSB2F_BOULDER1", 19, 6);
            s.go("SEAFOAM_ISLANDS_B2F", 24, 6);
            push(s, "SEAFOAMISLANDSB2F_BOULDER2", 22, 6);
            s.need(s.event("EVENT_SEAFOAM3_BOULDER1_DOWN_HOLE") && s.event("EVENT_SEAFOAM3_BOULDER2_DOWN_HOLE"), "the boulders did not fall down to B3F");
            //  Two of them stand in the way of the others.
            s.go("SEAFOAM_ISLANDS_B3F", 10, 16);
            push(s, "SEAFOAMISLANDSB3F_BOULDER4", 9, 12);
            push(s, "SEAFOAMISLANDSB3F_BOULDER1", 2, 14);
            push(s, "SEAFOAMISLANDSB3F_BOULDER2", 3, 16);
            push(s, "SEAFOAMISLANDSB3F_BOULDER3", 8, 15);
            push(s, "SEAFOAMISLANDSB3F_BOULDER3", 6, 16);
            s.need(s.event("EVENT_SEAFOAM4_BOULDER1_DOWN_HOLE") && s.event("EVENT_SEAFOAM4_BOULDER2_DOWN_HOLE"), "the boulders did not fall down to B4F");
            s.go("SEAFOAM_ISLANDS_B4F", 6, 2);
            s.talk("SEAFOAM_ISLANDS_B4F", "SEAFOAMISLANDSB4F_ARTICUNO");
            s.need(s.event("EVENT_BEAT_ARTICUNO"), "ARTICUNO is still there");
            s.go("SEAFOAM_ISLANDS_1F");
            s.go("CINNABAR_ISLAND");
        }},
        {"the mansion of Cinnabar: switches, holes, the SECRET KEY; the gym", [](Session& s){
            strong_one(s);
            s.put("CINNABAR_ISLAND", 18, 5);
            s.need(!s.reach("CINNABAR_GYM"), "the gym is open without the SECRET KEY");
            s.go("POKEMON_MANSION_3F");
            s.touch(10, 5, {"YES"});
            s.need(s.event("EVENT_MANSION_SWITCH_ON"), "the switch does nothing");
            fall(s, 16, 14, "POKEMON_MANSION_1F");
            s.go("POKEMON_MANSION_B1F");
            s.touch(18, 25, {"YES"});
            s.touch(20, 3, {"YES"});
            s.talk("POKEMON_MANSION_B1F", "POKEMONMANSIONB1F_SECRET_KEY");
            s.need(s.count("SECRET_KEY") == 1, "no SECRET KEY");
            s.touch(20, 3, {"YES"});
            s.touch(18, 25, {"YES"});
            s.go("CINNABAR_ISLAND");
            s.go("CINNABAR_GYM");
            s.need(!s.reach("CINNABAR_GYM", 3, 5), "the doors of the gym are open");
            //  The machines: where they are, and the right answer.
            const std::pair<Place, const char*> machines[6] = {
                {Place{0, 15, 7, ""}, "YES"}, {Place{0, 10, 1, ""}, "NO"}, {Place{0, 9, 7, ""}, "NO"},
                {Place{0, 9, 13, ""}, "NO"}, {Place{0, 1, 13, ""}, "YES"}, {Place{0, 1, 7, ""}, "NO"}
            };
            for (const std::pair<Place, const char*>& machine : machines){
                s.touch(machine.first.x, machine.first.y, {machine.second});
            }
            s.talk("CINNABAR_GYM", "CINNABARGYM_BLAINE");
            s.need(s.badge(6), "no VOLCANOBADGE");
        }},
        {"a fossil comes to life", [](Session& s){
            strong_one(s);
            s.item("DOME_FOSSIL");
            s.put("CINNABAR_ISLAND", 6, 10);
            s.go("CINNABAR_LAB");
            s.talk("CINNABAR_LAB_FOSSIL_ROOM", "CINNABARLABFOSSILROOM_SCIENTIST1", {"DOME FOSSIL", "YES"});
            s.need(s.count("DOME_FOSSIL") == 0, "the scientist did not take the fossil");
            s.go("CINNABAR_ISLAND");
            s.go("CINNABAR_LAB");
            s.talk("CINNABAR_LAB_FOSSIL_ROOM", "CINNABARLABFOSSILROOM_SCIENTIST1", {"NO"});
            s.need(s.m_side->team().size() == 2 && s.species(1) == "KABUTO", "no KABUTO");
        }},
        {"Viridian's gym, the rival of Route 22, the guards of Route 23", [](Session& s){
            strong_one(s);
            s.with({"EVENT_GOT_POKEDEX", "EVENT_OAK_GOT_PARCEL"});
            s.put("VIRIDIAN_CITY", 32, 9);
            s.need(!s.reach("VIRIDIAN_GYM"), "the gym is open without the other badges");
            for (int number = 0; number < 7; number++){
                s.m_model->set_badge(number, true);
            }
            s.go("VIRIDIAN_GYM");
            s.talk("VIRIDIAN_GYM", "VIRIDIANGYM_GIOVANNI");
            s.need(s.badge(7), "no EARTHBADGE");
            s.go("VIRIDIAN_CITY");
            s.need(s.event("EVENT_2ND_ROUTE22_RIVAL_BATTLE"), "the rival does not wait");
            teach(s, "HM_SURF", "TRANSFORM");
            s.go("ROUTE_22");
            s.go("ROUTE_22", 9, 6);
            s.need(s.event("EVENT_BEAT_ROUTE22_RIVAL_2ND_BATTLE"), "the rival did not come");
            s.go("ROUTE_23");
            s.go("VICTORY_ROAD_1F");
        }},
        {"a guard of Route 23 without the badge", [](Session& s){
            strong_one(s);
            for (int number = 0; number < 8; number++){
                s.m_model->set_badge(number, number != 3);
            }
            teach(s, "HM_SURF", "TRANSFORM");
            s.put("ROUTE_23", 8, 138);
            s.go("ROUTE_23", 12, 107);
            s.need(!s.reach("ROUTE_23", 12, 103), "past the guard of the RAINBOWBADGE without it");
        }},
        {"the boulders of Victory Road", [](Session& s){
            strong_one(s);
            for (int number = 0; number < 8; number++){
                s.m_model->set_badge(number, true);
            }
            teach(s, "HM_STRENGTH", "TRANSFORM");
            s.put("ROUTE_23", 4, 33);
            s.go("VICTORY_ROAD_1F");
            s.need(!s.reach("VICTORY_ROAD_2F"), "the door of 1F is open from the beginning");
            s.put("ROUTE_23", 4, 33);
            s.go("VICTORY_ROAD_1F");
            push(s, "VICTORYROAD1F_BOULDER1", 17, 13);
            s.go("VICTORY_ROAD_2F");
            push(s, "VICTORYROAD2F_BOULDER1", 1, 16);
            s.go("VICTORY_ROAD_3F");
            push(s, "VICTORYROAD3F_BOULDER1", 3, 5);
            push(s, "VICTORYROAD3F_BOULDER4", 23, 15);
            s.go("VICTORY_ROAD_2F");
            push(s, "VICTORYROAD2F_BOULDER3", 9, 16);
            s.go("ROUTE_23");
            s.go("INDIGO_PLATEAU");
            s.go("INDIGO_PLATEAU_LOBBY");
        }},
        {"the Elite Four, the Champion, the Hall of Fame, the saved game after it", [](Session& s){
            //  (Three: who is frozen stays frozen.)
            for (const char* const species : {"MEW", "ALAKAZAM", "SNORLAX"}){
                s.mon(species, 100);
            }
            for (int number = 0; number < 8; number++){
                s.m_model->set_badge(number, true);
            }
            s.put("INDIGO_PLATEAU_LOBBY", 8, 3);
            const char* const rooms[][3] = {
                {"LORELEIS_ROOM", "LORELEISROOM_LORELEI", "EVENT_BEAT_LORELEIS_ROOM_TRAINER_0"},
                {"BRUNOS_ROOM", "BRUNOSROOM_BRUNO", "EVENT_BEAT_BRUNOS_ROOM_TRAINER_0"},
                {"AGATHAS_ROOM", "AGATHASROOM_AGATHA", "EVENT_BEAT_AGATHAS_ROOM_TRAINER_0"},
            };
            for (const auto& room : rooms){
                s.go(room[0]);
                s.talk(room[0], room[1]);
                s.need(s.event(room[2]), std::string(room[1]) + " is not beaten");
                s.m_model->heal_team();
            }
            s.go("LANCES_ROOM");
            (void)s.reach("LANCES_ROOM", 5, 2);
            s.need(s.event("EVENT_BEAT_LANCE"), "Lance is not beaten");
            s.m_model->heal_team();
            (void)s.run("walk_to", {{"map", "CHAMPIONS_ROOM"}, {"wild", "run"}});
            for (int round = 0; round < 2000 && s.m_side->in_game(); round++){
                if (s.m_side->battle()){
                    (void)s.run("battle", {{"what", "win"}, {"stop_below", "0"}});
                }else{
                    s.press("A", 100);
                }
            }
            s.need(!s.m_side->in_game(), "the title screen does not come back");
            const Did did = s.m_side->load_save();
            s.need(did.ok, "load_save: " + did.text);
            s.need(s.on_map("PALLET_TOWN") || s.on_map("INDIGO_PLATEAU_LOBBY"), "the game goes on somewhere else");
            s.need(s.ram("wNumHoFTeams") == 1, "no team in the Hall of Fame");
        }},
        {"the elevators of Celadon's shop and of Silph Co.", [](Session& s){
            strong_one(s);
            s.put("CELADON_MART_1F", 10, 5);
            s.go("CELADON_MART_ELEVATOR");
            s.need(s.run("elevator", {{"floor", "4F"}}).ok, "the elevator of the shop does not go");
            s.go("CELADON_MART_4F");
            s.put("SILPH_CO_1F", 18, 3);
            s.go("SILPH_CO_ELEVATOR");
            s.need(s.run("elevator", {{"floor", "10F"}}).ok, "the elevator of Silph Co. does not go");
            s.go("SILPH_CO_10F");
        }},
        {"the three that are given, in Yellow", [](Session& s){
            strong_one(s);
            s.put("CERULEAN_CITY", 20, 25);
            const std::string bulbasaur = "CERULEANMELANIESHOUSE_MELANIE";
            s.talk("CERULEAN_MELANIES_HOUSE", bulbasaur, {"YES", "NO"});
            s.need(s.m_side->team().size() == 1, "BULBASAUR for somebody without a happy PIKACHU");
            s.mon("PIKACHU", 20);
            //  A level more makes it happy.
            for (int c = 0; c < 20 && s.ram("wPikachuHappiness") < 147; c++){
                s.item("RARE_CANDY");
                s.need(s.run("item", {{"what", "use"}, {"item", "RARE CANDY"}, {"on", "PIKACHU"}}).ok, "no RARE CANDY for PIKACHU");
                s.calm({"NO", "YES"});
            }
            s.need(s.ram("wPikachuHappiness") >= 147, "PIKACHU does not get happy");
            s.talk("CERULEAN_MELANIES_HOUSE", bulbasaur, {"YES", "NO"});
            s.need(s.m_side->team().size() == 3 && s.species(2) == "BULBASAUR", "no BULBASAUR");
            s.need(!s.m_side->is_there((uint16_t)s.m_source.constant("CERULEAN_MELANIES_HOUSE"),
                s.m_source.constant("CERULEANMELANIESHOUSE_BULBASAUR")), "BULBASAUR is still in the house");
            s.go("ROUTE_24");
            s.talk("ROUTE_24", "ROUTE24_COOLTRAINER_M4", {"YES", "NO"});
            s.need(s.m_side->team().size() == 4 && s.species(3) == "CHARMANDER", "no CHARMANDER");
            s.put("VERMILION_CITY", 18, 15);
            s.talk("VERMILION_CITY", "VERMILIONCITY_OFFICER_JENNY", {"YES", "NO"});
            s.need(s.m_side->team().size() == 4, "SQUIRTLE without the badge of Vermilion");
            s.need(s.m_model->set_badge(2, true), "no badge");
            s.talk("VERMILION_CITY", "VERMILIONCITY_OFFICER_JENNY", {"YES", "NO"});
            s.need(s.m_side->team().size() == 5 && s.species(4) == "SQUIRTLE", "no SQUIRTLE");
        }, true},
        {"SAVE, a reset, CONTINUE", [](Session& s){
            strong_one(s);
            s.item("POTION", 3);
            s.put("VIRIDIAN_CITY", 20, 20);
            const Did saved = s.m_side->save();
            s.need(saved.ok, "save: " + saved.text);
            s.item("POTION", 1);
            s.go("ROUTE_1");
            s.m_model->reset();
            s.need(s.m_side->load_save().ok, "the saved game does not go on");
            s.need(s.on_map("VIRIDIAN_CITY") && s.count("POTION") == 3, "it is not the saved game");
            s.need(s.m_side->place().x == 20 && s.m_side->place().y == 20, "at another place");
        }},
        {"the whole state kept and brought back, the same presses give the same game", [](Session& s){
            s.mon("CHARMANDER", 12);
            s.put("ROUTE_1", 14, 13);
            find_wild(s);
            const std::string kept = s.m_model->keep();
            const auto play = [&]{
                s.sit();
                (void)s.run("battle", {{"what", "win"}, {"stop_below", "0"}});
                s.go("VIRIDIAN_CITY");
                return s.m_model->read(0xc000, 0x2000);
            };
            const std::vector<uint8_t> first = play();
            const uint64_t frames = s.m_model->frames();
            s.need(s.m_model->go_on_from(kept), "could not go back");
            const std::vector<uint8_t> second = play();
            s.need(first == second && frames == s.m_model->frames(), "the second time it went otherwise");
        }},
        {"a whiteout with half of the money, poison, a repel", [](Session& s){
            s.mon("CATERPIE", 2);
            s.m_model->give_money(3000 - s.m_side->money());
            s.put("VIRIDIAN_CITY", 23, 26);
            s.need(s.run("heal", {}).ok, "not healed");
            s.put("VIRIDIAN_FOREST", 5, 30);
            for (int round = 0; round < 30 && !s.on_map("VIRIDIAN_CITY"); round++){
                if (!s.m_side->battle()){
                    if (!s.m_side->free_to_walk()){
                        s.press("A", 100);
                        continue;
                    }
                    if (s.m_side->team().size() < 4){
                        s.mon("CATERPIE", 2);
                    }
                    find_wild(s);
                }
                (void)s.run("battle", {{"what", "win"}, {"stop_below", "0"}});
                for (int wait = 0; wait < 20 && !s.m_side->free_to_walk() && !s.m_side->battle(); wait++){
                    s.press("A", 100);
                }
            }
            s.need(s.on_map("VIRIDIAN_CITY"), "no whiteout");
            s.need(s.m_side->money() == 1500, "not half of the money but " + std::to_string(s.m_side->money()));
            s.item("REPEL", 1);
            s.need(s.run("item", {{"what", "use"}, {"item", "REPEL"}}).ok, "no REPEL");
            s.need(s.ram("wRepelRemainingSteps") == 100, "not 100 steps");
        }},
    };
    return ALL;
}


struct Arguments{
    std::string root;
    std::vector<std::string> editions;
    std::string only;
    uint32_t seed = 1;
    bool trace = false;
};

//  The number of checks that failed.
int check_edition(const Arguments& arguments, const std::string& edition){
    const std::string checkout = arguments.root + (edition == "Yellow" ? "/pokeyellow" : "/pokered");
    int failed = 0;
    const auto line = [&](const std::string& name, const std::string& fault, uint64_t frames, double seconds){
        failed += !fault.empty();
        std::cout << (fault.empty() ? "ok      " : "FAILED  ") << edition << ": " << name;
        if (!fault.empty()){
            std::cout << "\n        " << fault;
        }
        std::cout << "  [" << frames << " frames, " << (int)(seconds * 1000) << " ms]" << std::endl;
    };
    std::unique_ptr<Session> session;
    std::string start;
    const auto one = [&](const std::string& name, const std::function<void()>& what){
        const auto from = std::chrono::steady_clock::now();
        std::string fault;
        try{
            what();
        }catch (const Failed& reason){
            fault = reason.what;
        }catch (const std::exception& reason){
            fault = reason.what();
        }
        if (!fault.empty() && session){
            fault += "\n        " + session->m_said.substr(0, 700) + "\n        " + session->m_model->describe();
        }
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
        line(name, fault, session ? session->frames() : 0, seconds);
        return fault.empty();
    };
    if (!one("the checkout, a new game, the options", [&]{
        session = std::make_unique<Session>(checkout, edition, arguments.seed);
        session->m_model->trace(arguments.trace ? &std::cout : nullptr);
        begin(*session);
        start = session->m_model->keep();
    })){
        return 1;
    }
    for (const Check& check : checks()){
        if (!arguments.only.empty() && std::string(check.name).find(arguments.only) == std::string::npos){
            continue;
        }
        if (check.only_yellow && edition != "Yellow"){
            continue;
        }
        one(check.name, [&]{
            session->m_said.clear();
            session->m_all.clear();
            session->need(session->m_model->go_on_from(start), "could not go back to the beginning");
            session->m_from = session->m_model->frames();
            session->m_tireless = false;
            session->sit();
            check.what(*session);
        });
    }
    return failed;
}


}


int main(int argc, char** argv){
    Arguments arguments;
    for (int c = 1; c < argc; c++){
        const std::string word = argv[c];
        if (word == "--trace"){
            arguments.trace = true;
        }else if (word == "--only" && c + 1 < argc){
            arguments.only = argv[++c];
        }else if (word == "--seed" && c + 1 < argc){
            arguments.seed = (uint32_t)std::strtoul(argv[++c], nullptr, 10);
        }else if (arguments.root.empty()){
            arguments.root = word;
        }else{
            arguments.editions.push_back(word);
        }
    }
    if (arguments.root.empty()){
        std::cout << "gen1_check PRET [Red|Blue|Yellow] [--only WORD] [--seed N] [--trace]" << std::endl;
        return 2;
    }
    if (arguments.editions.empty()){
        arguments.editions = {"Red", "Blue", "Yellow"};
    }
    int failed = 0;
    for (const std::string& edition : arguments.editions){
        failed += check_edition(arguments, edition);
    }
    std::cout << (failed ? std::to_string(failed) + " checks failed" : std::string("everything is as it should be")) << std::endl;
    return failed ? 1 : 0;
}
