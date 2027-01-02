/*  FRLG Story Generator: the battles of the Emerald story, and of the one of
 *  Ruby and Sapphire (rse-sim)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Plays the battles of the story.json that "generate --game emerald" or
 *  "--game ruby" writes, in order, with the starter alone, and says how often
 *  each one is won, at what level the starter comes to it, and with --levels at
 *  what level it should be. See ../README.md for the options and for what is
 *  assumed.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <thread>
#include "Json.h"
#include "Sim.h"
#include "Sim_RseBattle.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{
namespace Rse{

namespace{

//  Which of the stories is played: "TREECKO" (Emerald), "RUBY_TREECKO" and
//  "SAPPHIRE_TREECKO" (pokeruby has both versions).
struct Variant{
    std::string name;
    std::string starter;
    bool ruby = false;
    bool sapphire = false;
};
Variant variant_of(const std::string& name, bool ruby){
    Variant out;
    out.name = name;
    out.ruby = ruby;
    const size_t bar = name.find('_');
    out.starter = bar == std::string::npos ? name : name.substr(bar + 1);
    out.sapphire = bar != std::string::npos && name.compare(0, bar, "SAPPHIRE") == 0;
    if (ruby != (bar != std::string::npos)){
        throw std::runtime_error("The variants of this game are not called " + name + (ruby ? ", but RUBY_TREECKO, SAPPHIRE_MUDKIP..." : ", but TREECKO..."));
    }
    return out;
}

//  ------------------------------------------------------- the story's events

struct Event{
    enum Kind{ BATTLE, HEAL, SAVE, TRAIN, TEACH, HOLD };
    Kind kind = BATTLE;
    std::string segment;
    std::string label;
    const TrainerData* trainer = nullptr;       //  nullptr: a wild Pokemon of level 2
    std::string name;                           //  BATTLE: the trainer's constant, or what Emerald would call it
    std::string wild;                           //  BATTLE: "SPECIES_ZIGZAGOON"
    int level = 0;                              //  TRAIN
    int every = 5;                              //  TRAIN: battles between two heals
    std::string map;                            //  TRAIN
    std::string move;                           //  TEACH: "ROCK SMASH" or "BULK UP|GROWL"
    int type = -1;                              //  HOLD
    double seconds = 0;                         //  walking there, for what the story does not do itself
    double min_hp = 0;                          //  SAVE: only with this share of the HP or more
    double walk = 0;                            //  the story's walk to it from the event before, in seconds
};

//  The leaders, "_1" in Emerald only.
const std::map<std::string, int> BADGES{
    {"TRAINER_ROXANNE_1", 1}, {"TRAINER_BRAWLY_1", 2}, {"TRAINER_WATTSON_1", 3}, {"TRAINER_FLANNERY_1", 4}, {"TRAINER_NORMAN_1", 5},
    {"TRAINER_ROXANNE", 1}, {"TRAINER_BRAWLY", 2}, {"TRAINER_WATTSON", 3}, {"TRAINER_FLANNERY", 4}, {"TRAINER_NORMAN", 5},
};
//  The battles that decide: rivals, Team Aqua and Magma, the leaders, and
//  the trainers in Norman's rooms.
bool is_big(const Event& e){
    static const char* const PARTS[] = {
        "_MAY_", "_WALLY_", "_GRUNT_", "_MAXIE_", "_TABITHA_", "_ROXANNE_", "_BRAWLY_", "_WATTSON_", "_FLANNERY_", "_NORMAN_",
        "_LEADER_", "_ADMIN_",
    };
    for (const char* p : PARTS) if ((e.name + "_").find(p) != std::string::npos) return true;
    static const std::set<std::string> ROOMS{
        "TRAINER_RANDALL", "TRAINER_PARKER", "TRAINER_GEORGE", "TRAINER_BERKE", "TRAINER_MARY", "TRAINER_ALEXIA", "TRAINER_JODY",
        "TRAINER_LORI",
    };
    return ROOMS.count(e.name) != 0;
}

//  Which trainer a BATTLE step is.
class Trainers{
public:
    Trainers(const World& world, const std::string& root, const Variant& variant)
        : m_world(world), m_root(root), m_variant(variant), m_names(version_names(root, variant.sapphire))
    {}

    //  The trainer of a BATTLE step, and its name in the tables: pokeruby
    //  only numbers the people of the story ("TRAINER_MAY_5"), and the numbers
    //  depend on the starter or the version. So they get Emerald's names, and
    //  TABITHA or MATT and MAXIE or ARCHIE one for both versions.
    void set(Event& e){
        std::string key = of_label(e.label);
        if (m_variant.ruby){
            static const std::map<std::string, std::string> NAMES{
                {"TRAINER_PETALBURG_WOODS_GRUNT", "TRAINER_GRUNT_PETALBURG_WOODS"},
                {"TRAINER_RUSTURF_TUNNEL_GRUNT", "TRAINER_GRUNT_RUSTURF_TUNNEL"},
                {"TRAINER_MUSEUM_2F_GRUNT_1", "TRAINER_GRUNT_MUSEUM_1"},
                {"TRAINER_MUSEUM_2F_GRUNT_2", "TRAINER_GRUNT_MUSEUM_2"},
                {"TRAINER_MT_CHIMNEY_GRUNT_1", "TRAINER_ADMIN_MT_CHIMNEY"},
                {"TRAINER_MT_CHIMNEY_GRUNT_2", "TRAINER_GRUNT_MT_CHIMNEY"},
                {"TRAINER_MT_CHIMNEY_GRUNT_3", "TRAINER_LEADER_MT_CHIMNEY"},
                {"TRAINER_MAY_4", "TRAINER_MAY_ROUTE_103"}, {"TRAINER_MAY_7", "TRAINER_MAY_ROUTE_103"}, {"TRAINER_MAY_1", "TRAINER_MAY_ROUTE_103"},
                {"TRAINER_MAY_5", "TRAINER_MAY_ROUTE_110"}, {"TRAINER_MAY_8", "TRAINER_MAY_ROUTE_110"}, {"TRAINER_MAY_2", "TRAINER_MAY_ROUTE_110"},
                {"TRAINER_WALLY_2", "TRAINER_WALLY_MAUVILLE"},
            };
            auto name = NAMES.find(key);
            if (name != NAMES.end()) e.name = name->second;
            auto real = m_names.find(key);
            if (real != m_names.end()) key = real->second;
        }
        e.trainer = &m_world.trainer(key);
        if (e.name.empty()) e.name = e.trainer->key;
    }

private:
    const World& m_world;
    const std::string m_root;
    const Variant m_variant;
    const std::map<std::string, std::string> m_names;

    //  "Trainer 27 on Route116": object 27 of the map, from 0, or its local_id.
    std::string on_map(const std::string& key, const std::string& map){
        const Json j = Json::parse(read_file(m_root + "/data/maps/" + map + "/map.json"));
        const std::vector<Json>& objects = j.get("object_events")->items();
        for (size_t i = 0; i < objects.size(); i++){
            const Json* id = objects[i].get("local_id");
            const std::string mine = id != nullptr && id->truthy() ? id->as_string() : std::to_string(i);
            if (mine == key) return of_script(objects[i].get("script")->as_string(), map);
        }
        throw std::runtime_error("No object " + key + " on " + map);
    }
    //  The label the story gives a battle: "Wattson", "MAY (Route 110)".
    std::string of_label(const std::string& label){
        if (label.compare(0, 8, "Trainer ") == 0 && label.find(" on ") != std::string::npos){
            const size_t p = label.find(" on ");
            return on_map(label.substr(8, p - 8), label.substr(p + 4));
        }
        //  Ruby and Sapphire: "Team Magma grunt (Petalburg Woods)", "ARCHIE
        //  (Mt. Chimney)"... What the scripts call them; MAY by our starter.
        static const std::vector<std::pair<const char*, std::map<std::string, std::string>>> SCENES_RS{
            {"MAY (Route 103)", {{"TREECKO", "TRAINER_MAY_4"}, {"TORCHIC", "TRAINER_MAY_7"}, {"MUDKIP", "TRAINER_MAY_1"}}},
            {"MAY (Route 110)", {{"TREECKO", "TRAINER_MAY_5"}, {"TORCHIC", "TRAINER_MAY_8"}, {"MUDKIP", "TRAINER_MAY_2"}}},
            {"WALLY (Mauville", {{"", "TRAINER_WALLY_2"}}},
            {"grunt (Petalburg Woods)", {{"", "TRAINER_PETALBURG_WOODS_GRUNT"}}},
            {"grunt (Rusturf Tunnel)", {{"", "TRAINER_RUSTURF_TUNNEL_GRUNT"}}},
            {"grunt 1 (OCEANIC MUSEUM)", {{"", "TRAINER_MUSEUM_2F_GRUNT_1"}}},
            {"grunt 2 (OCEANIC MUSEUM)", {{"", "TRAINER_MUSEUM_2F_GRUNT_2"}}},
            {"TABITHA (Mt. Chimney)", {{"", "TRAINER_MT_CHIMNEY_GRUNT_1"}}},
            {"MATT (Mt. Chimney)", {{"", "TRAINER_MT_CHIMNEY_GRUNT_1"}}},
            {"grunt (Mt. Chimney)", {{"", "TRAINER_MT_CHIMNEY_GRUNT_2"}}},
            {"MAXIE (Mt. Chimney)", {{"", "TRAINER_MT_CHIMNEY_GRUNT_3"}}},
            {"ARCHIE (Mt. Chimney)", {{"", "TRAINER_MT_CHIMNEY_GRUNT_3"}}},
        };
        for (const auto& s : SCENES_RS){
            if (!m_variant.ruby || label.find(s.first) == std::string::npos) continue;
            auto key = s.second.find(m_variant.starter);
            return key == s.second.end() ? s.second.at("") : key->second;
        }
        static const std::vector<std::pair<const char*, const char*>> SCENES{
            {"MAY (Route 103)", "TRAINER_MAY_ROUTE_103_*"},
            {"MAY (Rustboro", "TRAINER_MAY_RUSTBORO_*"},
            {"MAY (Route 110)", "TRAINER_MAY_ROUTE_110_*"},
            {"Team Aqua grunt (Petalburg Woods)", "TRAINER_GRUNT_PETALBURG_WOODS"},
            {"Team Aqua grunt (Rusturf Tunnel)", "TRAINER_GRUNT_RUSTURF_TUNNEL"},
            {"Team Aqua grunt 1 (OCEANIC MUSEUM)", "TRAINER_GRUNT_MUSEUM_1"},
            {"Team Aqua grunt 2 (OCEANIC MUSEUM)", "TRAINER_GRUNT_MUSEUM_2"},
            {"WALLY (Mauville", "TRAINER_WALLY_MAUVILLE"},
            {"MAXIE (Mt. Chimney)", "TRAINER_MAXIE_MT_CHIMNEY"},
            {"TABITHA (Mt. Chimney)", "TRAINER_TABITHA_MT_CHIMNEY"},
        };
        for (const auto& s : SCENES){
            if (m_variant.ruby || label.compare(0, std::string(s.first).size(), s.first) != 0) continue;
            std::string key = s.second;
            if (key.back() == '*') key = key.substr(0, key.size() - 1) + m_variant.starter;
            return key;
        }
        //  A leader or a trainer that was talked to: by the name.
        std::string name;
        for (char c : label){
            if (c == ' ') break;
            name += (char)std::toupper((unsigned char)c);
        }
        for (const char* end : {"_1", ""}){
            const std::string key = "TRAINER_" + name + end;
            if (m_world.has_trainer(key)) return key;
        }
        throw std::runtime_error("Which trainer is the battle \"" + label + "\"? Add it to SCENES in Sim_Rse.cpp.");
    }

    //  The first TRAINER_ constant in a script (it may stand in another file).
    std::string of_script(const std::string& script, const std::string& map){
        std::string text = read_file(m_root + "/data/maps/" + map + "/scripts.inc");
        size_t p = find_label(text, script);
        if (p == std::string::npos) throw std::runtime_error("No script " + script + " in " + map);
        size_t end = text.find("::", text.find("::", p) + 2);
        size_t t = text.find("TRAINER_", p);
        //  "trainerbattle TRAINER_BATTLE_CONTINUE_SCRIPT, TRAINER_COLE, 2, ..."
        while (t != std::string::npos && text.compare(t, 15, "TRAINER_BATTLE_") == 0) t = text.find("TRAINER_", t + 1);
        if (t == std::string::npos || t > end) throw std::runtime_error("No trainer in " + script);
        size_t e = text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_", t);
        return text.substr(t, e - t);
    }
    static size_t find_label(const std::string& text, const std::string& label){
        for (size_t p = text.find(label + "::"); p != std::string::npos; p = text.find(label + "::", p + 1)){
            if (p == 0 || text[p - 1] == '\n') return p;
        }
        return std::string::npos;
    }
};

std::vector<std::string> split(const std::string& s, char by){
    std::vector<std::string> out;
    for (size_t p = 0; p < s.size();){
        size_t e = std::min(s.find(by, p), s.size());
        if (e > p) out.push_back(s.substr(p, e - p));
        p = e + 1;
    }
    return out;
}

//  Estimates, not measured in Emerald: the nurse, a save, a tile of running
//  (8 frames, and the stops at the turns), a leg (a door, a look at the map).
constexpr double SECONDS_NURSE = 25;
constexpr double SECONDS_SAVE = 12;
constexpr double SECONDS_TILE = 0.18;
constexpr double SECONDS_DOOR = 3;

//  A scene whose script heals the party (StepType::CUTSCENE, p4 & 2).
bool heals(const Json& step){
    const Json* flags = step.get("p4");
    return flags != nullptr && !flags->is_null() && (flags->as_int() & 2) != 0;
}

double seconds_of_leg(const Json& leg){
    double tiles = 0;
    for (const Json& run : leg.get("runs")->items()) tiles += (double)run.items()[1].as_int();
    return SECONDS_DOOR + SECONDS_TILE * tiles;
}

//  The events of one or more story.json, one after the other. "Which segments"
//  of each file: from its first new one on (a file made to try one chapter
//  starts with the chapters before it).
std::vector<Event> load_story(const World& world, const std::string& root, const std::vector<std::string>& files, const Variant& which){
    std::vector<Event> out;
    std::set<std::string> seen, beaten;
    Trainers trainers(world, root, which);
    for (const std::string& file : files){
        const Json story = Json::parse(read_file(file));
        const Json* variant = story.get(which.name);
        if (variant == nullptr) throw std::runtime_error(which.name + " is not in " + file);
        std::map<int64_t, const Json*> legs;
        for (const Json& leg : variant->get("legs")->items()) legs[leg.get("id")->as_int()] = &leg;
        double walk = 0;
        for (const Json& segment : variant->get("segments")->items()){
            const std::string id = segment.get("id")->as_string();
            if (!seen.insert(id).second) continue;
            for (const Json& step : segment.get("steps")->items()){
                const std::string type = step.get("type")->as_string();
                Event e;
                e.segment = id;
                e.label = step.get("label")->as_string();
                if (type == "BATTLE"){
                    e.kind = Event::BATTLE;
                    if (e.label.compare(0, 5, "Wild ") == 0) e.wild = "SPECIES_" + e.label.substr(5, e.label.find(' ', 5) - 5);
                    else trainers.set(e);
                    //  A chapter made on its own does not know who was beaten before.
                    if (e.trainer != nullptr && !beaten.insert(e.trainer->key).second) continue;
                }else if (type == "HEAL"){
                    e.kind = Event::HEAL;
                    walk += SECONDS_NURSE;
                }else if (type == "CUTSCENE" && heals(step)){
                    e.kind = Event::HEAL;
                }else if (type == "SAVE"){
                    e.kind = Event::SAVE;
                    walk += SECONDS_SAVE;
                }else if (type == "GRIND"){
                    e.kind = Event::TRAIN;
                    e.level = (int)step.get("p0")->as_int();
                    e.every = (int)step.get("p1")->as_int();
                    //  The way to the nurse and back; the first leg starts in the grass.
                    e.map = legs.at(step.get("legs_to_nurse")->items().at(0).as_int())->get("start")->items()[0].as_string();
                    e.seconds = SECONDS_NURSE + SECONDS_SAVE;
                    for (const char* way : {"legs_to_nurse", "legs_back"}){
                        for (const Json& leg : step.get(way)->items()) e.seconds += seconds_of_leg(*legs.at(leg.as_int()));
                    }
                }else if (type == "TEACH_HM"){
                    e.kind = Event::TEACH;
                    e.move = step.get("text")->as_string();
                }else{
                    if (type == "WALK") walk += seconds_of_leg(*legs.at(step.get("leg")->as_int()));
                    if (type == "WAIT") walk += (double)step.get("p0")->as_int() / 1000;
                    continue;
                }
                e.walk = walk;
                walk = 0;
                out.push_back(e);
            }
        }
    }
    return out;
}


//  ------------------------------------------------------------ wild training

struct WildSlot{ const SpeciesData* species; int low, high, rate; };
using WildTable = std::vector<WildSlot>;

std::map<std::string, WildTable> load_wild(const World& world, const std::string& root, const Variant& which){
    std::map<std::string, WildTable> out;
    //  pokeruby: each map twice, "gRoute101_Ruby" and "gRoute101_Sapphire".
    const std::string other = !which.ruby ? "" : which.sapphire ? "_Ruby" : "_Sapphire";
    const Json j = Json::parse(read_file(root + "/src/data/wild_encounters.json"));
    const Json& group = j.get("wild_encounter_groups")->items()[0];
    std::vector<int> rates;
    for (const Json& f : group.get("fields")->items()){
        if (f.get("type")->as_string() != "land_mons") continue;
        for (const Json& r : f.get("encounter_rates")->items()) rates.push_back((int)r.as_int());
    }
    for (const Json& e : group.get("encounters")->items()){
        const Json* land = e.get("land_mons");
        if (land == nullptr || out.count(e.get("map")->as_string())) continue;
        const std::string label = other.empty() ? "" : e.get("base_label")->as_string();
        if (!other.empty() && label.size() > other.size() && label.compare(label.size() - other.size(), std::string::npos, other) == 0) continue;
        WildTable& table = out[e.get("map")->as_string()];
        const std::vector<Json>& mons = land->get("mons")->items();
        for (size_t i = 0; i < mons.size() && i < rates.size(); i++){
            table.push_back(WildSlot{&world.species(mons[i].get("species")->as_string()),
                (int)mons[i].get("min_level")->as_int(), (int)mons[i].get("max_level")->as_int(), rates[i]});
        }
    }
    return out;
}

//  How long training takes: an estimate, not measured in Emerald. Walking in
//  the grass until one comes, the screens around a battle, and its turns; a
//  way to the nurse and back.
constexpr double SECONDS_BATTLE = 35;
constexpr double SECONDS_TURN = 9;
constexpr double SECONDS_HEAL = 90;             //  "--train" without a time of its own
//  A trainer: the screens around the battle, and each Pokemon that is sent
//  out. A lost battle: its last texts, the reset and the title screen; the walk
//  from the save comes on top (Event::walk).
constexpr double SECONDS_TRAINER = 25;
constexpr double SECONDS_FOE = 5;
constexpr double SECONDS_RESET = 60;
constexpr double SECONDS_WALK = 25;             //  to a trainer who is not on the way, and back
//  In the plan's time: a battle that was never won in all its tries.
constexpr double SECONDS_STUCK = 7200;

struct Training{
    double battles = 0, turns = 0, heals = 0, losses = 0, exp = 0;
    double healing = 0;                         //  seconds, of the ways to the nurse and back
    double seconds() const{ return battles * SECONDS_BATTLE + turns * SECONDS_TURN + healing; }
    void add(const Training& t){
        battles += t.battles;
        turns += t.turns;
        heals += t.heals;
        healing += t.healing;
        losses += t.losses;
        exp += t.exp;
    }
};

//  Battles in the grass until the lead is at the level. After "every"
//  battles, or with less than half of its HP, it goes to the nurse.
Training train(const World& world, const WildTable& table, Mon& lead, const Policy& policy, int level, int every, double heal_seconds, PyRandom& rng){
    Training out;
    int since = 0;
    while (lead.level < level && out.battles < 5000){
        int roll = rng.randrange(100);
        size_t i = 0;
        while (i + 1 < table.size() && roll >= table[i].rate) roll -= table[i++].rate;
        Mon wild;
        wild.species = table[i].species;
        wild.level = rng.randint(table[i].low, table[i].high);
        for (int& iv : wild.ivs) iv = rng.randrange(32);
        wild.nature = rng.randrange(25);
        wild.ability = wild.species->ability[wild.species->ability[1] ? (size_t)rng.randrange(2) : 0];
        wild.gender = 2;
        wild.moves = world.level_moves(*wild.species, wild.level);
        wild.make_stats();
        wild.heal();
        const int before = lead.exp;
        Battle b(world, rng, lead, {wild}, nullptr, policy);
        Result r = b.run();
        out.battles++;
        out.turns += r.turns;
        out.exp += lead.exp - before;
        if (!r.won){
            //  The program heals and goes on (here: with what it had).
            out.losses++;
            lead.heal();
        }
        evolve(world, lead, policy.starter);
        since++;
        if (!r.won || since >= every || lead.hp * 2 < lead.max_hp()){
            lead.heal();
            out.heals++;
            out.healing += heal_seconds;
            since = 0;
        }
    }
    //  The program ends at the nurse (grind() of PokemonRSE_AutoStory.cpp).
    //  The Emerald table (README.md) was made without this heal: with it, its
    //  battles after a training are won a little more often.
    if (world.ruby && out.battles > 0){
        lead.heal();
        out.heals++;
        out.healing += heal_seconds;
    }
    return out;
}


//  ---------------------------------------------------------------- the runs

struct Taught{ int level; std::string move; };
struct State{
    Mon lead;
    int badges = 0;
    int held_type = -1;
    std::vector<Taught> taught;
};

struct Stat{
    double attempts = 0, wins = 0, level = 0, hp = 0, turns = 0, potions = 0;
    double low = 0;                 //  wins with less than a quarter of the HP
    double forced = 0;              //  runs in which it was never won
    double stretch = 0, runs = 0;   //  SAVE: the tries from there to the next save
    double seconds = 0;             //  of battles, resets and walks (not of the training)
    Training training;
    void add(const Stat& s){
        seconds += s.seconds;
        attempts += s.attempts;
        wins += s.wins;
        level += s.level;
        hp += s.hp;
        turns += s.turns;
        potions += s.potions;
        low += s.low;
        forced += s.forced;
        stretch += s.stretch;
        runs += s.runs;
        training.add(s.training);
    }
};

struct Options{
    std::string variant;            //  "TREECKO", "RUBY_TREECKO"
    std::string starter;
    int runs = 200;
    int threads = 2;
    uint64_t seed = 1;
    int max_tries = 20;
    int potions = 0;                //  SUPER POTIONs used in a big battle
    std::map<std::string, std::vector<int>> x_items;    //  "WATTSON": what to use in that battle
    bool any = false;               //  random IVs and nature instead of the average
};

struct Story{
    const World& world;
    const std::map<std::string, WildTable>& wild;
    std::vector<Event> events;
    //  Built once: each trainer's Pokemon.
    std::map<const TrainerData*, std::vector<Mon>> parties;

    Story(const World& w, const std::map<std::string, WildTable>& t, std::vector<Event> e)
        : world(w), wild(t), events(std::move(e))
    {
        for (const Event& x : events){
            if (x.kind == Event::BATTLE && x.trainer != nullptr) party(*x.trainer);
        }
    }
    const std::vector<Mon>& party(const TrainerData& t){
        std::vector<Mon>& out = parties[&t];
        if (out.empty()) for (const FoeSpec& f : t.party) out.push_back(make_foe(f));
        return out;
    }
};

Policy policy_of(const Options& o, const State& s){
    Policy p;
    p.starter = o.starter;
    p.badges = s.badges;
    p.held_type = s.held_type;
    return p;
}

bool do_teach(const World& world, State& s, const std::string& starter, const std::string& what){
    const size_t bar = what.find('|');
    const std::string name = what.substr(0, bar);
    bool learned = false;
    if (bar == std::string::npos){
        const MoveData* m = world.move_named(name);
        if (m == nullptr) throw std::runtime_error("Unknown move " + name);
        //  The program looks up what to forget in the same table.
        learned = s.lead.species->machines.count(sym_name(m->id).substr(5)) != 0 && learn(world, s.lead, starter, *m, false);
    }else{
        learned = teach(world, s.lead, name, what.substr(bar + 1));
    }
    if (learned) s.taught.push_back({s.lead.level, what});
    return learned;
}

//  One battle of the story: the state after it (evolution, badge).
Result fight(const Story& story, const Event& e, State& s, const Options& o, PyRandom& rng, std::string* log = nullptr){
    Policy p = policy_of(o, s);
    if (e.trainer != nullptr && is_big(e)) p.potions = o.potions;
    if (e.trainer != nullptr){
        for (const auto& x : o.x_items) if (e.name.find(x.first) != std::string::npos) p.x_items = x.second;
    }
    std::vector<Mon> foes;
    if (e.trainer != nullptr){
        foes = story.parties.at(e.trainer);
    }else{
        FoeSpec f;
        f.species = &story.world.species(e.wild);
        f.level = 2;
        f.gender = 2;
        f.moves = story.world.level_moves(*f.species, 2);
        foes.push_back(make_foe(f));
    }
    Battle b(story.world, rng, s.lead, std::move(foes), e.trainer, p);
    b.log = log;
    Result r = b.run();
    if (r.won){
        evolve(story.world, s.lead, o.starter);
        if (e.trainer != nullptr){
            auto badge = BADGES.find(e.trainer->key);
            if (badge != BADGES.end()) s.badges = std::max(s.badges, badge->second);
        }
    }
    return r;
}

State new_state(const World& world, const Options& o, PyRandom& rng){
    State s;
    std::array<int, 6> ivs;
    ivs.fill(15);
    int nature = 0;                 //  HARDY: neutral
    if (o.any){
        for (int& iv : ivs) iv = rng.randrange(32);
        nature = rng.randrange(25);
    }
    s.lead = make_starter(world, o.starter, ivs, nature, rng.randrange(8) == 0 ? 1 : 0);
    return s;
}

//  The whole story once. "snapshots": the state at each event.
void play(const Story& story, const Options& o, uint64_t seed, std::vector<Stat>& stats, std::vector<State>* snapshots){
    PyRandom rng(seed);
    State now = new_state(story.world, o, rng);
    State saved = now;
    size_t save_at = 0;
    size_t save_event = (size_t)-1;
    int tries = 1;
    std::set<size_t> forced;
    std::map<size_t, int> lost;
    for (size_t i = 0; i < story.events.size();){
        const Event& e = story.events[i];
        Stat& st = stats[i];
        if (snapshots != nullptr) (*snapshots)[i] = now;
        switch (e.kind){
        case Event::BATTLE:{
            if (forced.count(i)){
                //  Never won: on as if it were, to see the rest of the story.
                if (e.trainer != nullptr){
                    for (const Mon& m : story.parties.at(e.trainer)) reward(story.world, now.lead, o.starter, m, true);
                    evolve(story.world, now.lead, o.starter);
                    auto badge = BADGES.find(e.trainer->key);
                    if (badge != BADGES.end()) now.badges = std::max(now.badges, badge->second);
                }
                now.lead.hp = std::max(1, now.lead.hp);
                break;
            }
            st.attempts++;
            st.level += now.lead.level;
            Result r = fight(story, e, now, o, rng);
            st.seconds += e.seconds + SECONDS_TRAINER + SECONDS_TURN * r.turns + SECONDS_FOE * (e.trainer == nullptr ? 1.0 : (double)e.trainer->party.size());
            if (r.won){
                const double share = (double)now.lead.hp / now.lead.max_hp();
                st.wins++;
                st.hp += share;
                st.low += share < 0.25;
                st.turns += r.turns;
                st.potions += r.potions_used;
                break;
            }
            tries++;
            st.seconds += SECONDS_RESET;
            for (size_t w = save_at; w <= i; w++) st.seconds += story.events[w].walk;
            if (++lost[i] >= o.max_tries){
                forced.insert(i);
                st.forced++;
                st.seconds += SECONDS_STUCK;
            }
            now = saved;
            i = save_at;
            continue;
        }
        case Event::HEAL:
            now.lead.heal();
            st.seconds += e.seconds;
            break;
        case Event::SAVE:
            if (now.lead.hp < e.min_hp * now.lead.max_hp()) break;
            if (save_event != (size_t)-1){
                stats[save_event].stretch += tries;
                stats[save_event].runs++;
            }
            saved = now;
            save_at = i + 1;
            save_event = i;
            tries = 1;
            lost.clear();
            break;
        case Event::TRAIN:{
            auto it = story.wild.find(e.map);
            if (it == story.wild.end()) throw std::runtime_error("No wild Pokemon on " + e.map);
            st.level += now.lead.level;
            st.attempts++;
            st.training.add(train(story.world, it->second, now.lead, policy_of(o, now), e.level, e.every, e.seconds > 0 ? e.seconds : SECONDS_HEAL, rng));
            break;
        }
        case Event::TEACH:
            if (!do_teach(story.world, now, o.starter, e.move)){
                throw std::runtime_error(o.starter + " does not learn " + e.move + ": is it in learns() of PokemonRSE_AutoStoryFight.h?");
            }
            break;
        case Event::HOLD:
            now.held_type = e.type;
            break;
        }
        i++;
    }
}

std::vector<Stat> play_all(const Story& story, const Options& o, std::vector<State>* snapshots = nullptr){
    const int n = std::max(1, o.threads);
    std::vector<std::vector<Stat>> parts((size_t)n, std::vector<Stat>(story.events.size()));
    std::vector<std::exception_ptr> errors((size_t)n);
    std::vector<std::thread> threads;
    for (int t = 0; t < n; t++){
        threads.emplace_back([&, t]{
            try{
                for (int r = t; r < o.runs; r += n){
                    play(story, o, o.seed * 1000003 + (uint64_t)r, parts[(size_t)t], r == 0 ? snapshots : nullptr);
                }
            }catch (...){
                errors[(size_t)t] = std::current_exception();
            }
        });
    }
    for (std::thread& t : threads) t.join();
    for (const std::exception_ptr& e : errors) if (e) std::rethrow_exception(e);
    for (int t = 1; t < n; t++){
        for (size_t i = 0; i < parts[0].size(); i++) parts[0][i].add(parts[(size_t)t][i]);
    }
    return parts[0];
}


//  ------------------------------------------------------------ the printing

std::string foes_text(const Event& e){
    if (e.trainer == nullptr) return e.wild.substr(8) + " 2";
    std::string out;
    for (const FoeSpec& f : e.trainer->party) out += (out.empty() ? "" : ", ") + f.species->name + " " + std::to_string(f.level);
    return out;
}
std::string moves_text(const Mon& m){
    std::string out;
    for (const MoveData* x : m.moves){
        if (x != nullptr) out += (out.empty() ? "" : ", ") + (x->dex >= 0 ? std::string(Dex::moves()[(size_t)x->dex].name) : sym_name(x->id));
    }
    return out;
}

void print_story(const Story& story, const Options& o, const std::vector<Stat>& stats, bool all){
    std::cout << "\n## " << o.variant << " (" << o.runs << " runs)\n\n"
        "| Battle | Foes | Level | Won | HP left | Tries | Minutes |\n|---|---|---|---|---|---|---|\n";
    double tries = 0, hours = 0;
    size_t save = (size_t)-1;
    std::vector<std::pair<size_t, double>> lines;
    for (size_t i = 0; i < story.events.size(); i++){
        const Event& e = story.events[i];
        const Stat& s = stats[i];
        if (e.kind == Event::SAVE) save = i;
        if (e.kind == Event::TRAIN && s.attempts > 0){
            const double each = s.training.seconds() / 60 / o.runs;
            hours += each / 60;
            std::cout << fmt("| *training to %d on %s* | %.0f battles, %.0f min | %.1f | | | | %.1f |\n",
                e.level, e.map.c_str(), s.training.battles / o.runs, each, s.level / s.attempts, each);
        }
        if (e.kind == Event::TEACH) std::cout << "| *" << e.label << "* (" << e.move << ") | | | | | | |\n";
        if (e.kind != Event::BATTLE || s.attempts == 0) continue;
        if (!all && e.trainer != nullptr && !is_big(e) && s.wins / s.attempts > 0.97) continue;
        const double stretch = save == (size_t)-1 || stats[save].runs == 0 ? 1 : stats[save].stretch / stats[save].runs;
        const bool big = e.trainer == nullptr || is_big(e);
        std::string name = e.trainer == nullptr ? e.label : e.name.substr(8);
        std::cout << fmt("| %s%s%s | %s | %.1f | %.0f%% | %.0f%% | %.2f%s | %.1f |\n", big ? "**" : "", name.c_str(), big ? "**" : "",
            foes_text(e).c_str(), s.level / s.attempts, 100 * s.wins / s.attempts, s.wins ? 100 * s.hp / s.wins : 0.0, stretch,
            s.forced > 0 ? fmt(" (%.0f%% never)", 100 * s.forced / o.runs).c_str() : "", s.seconds / 60 / o.runs);
    }
    for (size_t i = 0; i < story.events.size(); i++) if (stats[i].runs > 0) tries += stats[i].stretch / stats[i].runs - 1;
    double seconds = 0, walk = 0;
    for (const Stat& s : stats) seconds += s.seconds;
    for (const Event& e : story.events) walk += e.walk;
    std::cout << fmt("\nReloads of a save in the whole story: %.1f on average. Training: %.1f min, battles and resets: %.1f min, "
        "walking, nurses and saves: %.1f min (estimates; without the scenes).\n", tries, hours * 60, seconds / 60 / o.runs, walk / 60);
}


//  ------------------------------------------------------------- the levels

//  The starter as it would be at a level: the moves of the policy, the TMs
//  taught by then, and the effort values of the story so far (in proportion).
State at_level(const World& world, const Options& o, const State& like, int level, int gender){
    State s = like;
    s.lead = make_starter(world, o.starter, like.lead.ivs, like.lead.nature, gender);
    s.taught.clear();
    const double part = std::min(1.0, (double)exp_at(level) / std::max(1, exp_at(like.lead.level)));
    size_t next = 0;
    auto teach_due = [&](bool all){
        while (next < like.taught.size() && (all || like.taught[next].level <= s.lead.level)) do_teach(world, s, o.starter, like.taught[next++].move);
    };
    while (s.lead.level < level){
        gain_exp(world, s.lead, o.starter, exp_at(s.lead.level + 1) - s.lead.exp);
        evolve(world, s.lead, o.starter);
        teach_due(false);
    }
    teach_due(true);
    for (size_t i = 0; i < 6; i++) s.lead.evs[i] = (int)(like.lead.evs[i] * part);
    s.lead.make_stats();
    s.lead.heal();
    return s;
}

//  How often the events from "from" up to and with "to" are won in one go.
//  "moves": what the starter knows, instead of what the policy gives it.
double stretch_won(const Story& story, const Options& o, const State& like, int level, size_t from, size_t to,
                   const std::vector<const MoveData*>& moves = {}){
    const int n = std::max(1, o.threads);
    std::vector<int> won((size_t)n);
    std::vector<std::thread> threads;
    for (int t = 0; t < n; t++){
        threads.emplace_back([&, t]{
            for (int r = t; r < o.runs; r += n){
                PyRandom rng(o.seed * 1000003 + (uint64_t)(r + 100000 * level));
                State s = at_level(story.world, o, like, level, rng.randrange(8) == 0 ? 1 : 0);
                for (size_t k = 0; k < 4 && !moves.empty(); k++){
                    s.lead.moves[k] = k < moves.size() ? moves[k] : nullptr;
                    s.lead.pp[k] = k < moves.size() ? moves[k]->pp : 0;
                }
                bool ok = true;
                for (size_t i = from; i <= to && ok; i++){
                    const Event& e = story.events[i];
                    if (e.kind == Event::HEAL) s.lead.heal();
                    if (e.kind == Event::TEACH) do_teach(story.world, s, o.starter, e.move);
                    if (e.kind == Event::HOLD) s.held_type = e.type;
                    if (e.kind == Event::BATTLE) ok = fight(story, e, s, o, rng).won;
                }
                won[(size_t)t] += ok;
            }
        });
    }
    for (std::thread& t : threads) t.join();
    int total = 0;
    for (int w : won) total += w;
    return (double)total / o.runs;
}

void print_levels(const Story& story, const Options& o, const std::vector<State>& snapshots, int below, int above){
    std::cout << "\n## " << o.variant << ": the level the stretch from the save before is won at\n\n"
        "| Battle | On arrival | Won then | 90% | 97% | Won per level |\n|---|---|---|---|---|---|\n";
    for (size_t i = 0; i < story.events.size(); i++){
        const Event& e = story.events[i];
        if (e.kind != Event::BATTLE || e.trainer == nullptr || !is_big(e)) continue;
        size_t from = i;
        while (from > 0 && story.events[from - 1].kind != Event::SAVE) from--;
        const State& like = snapshots[from];
        const int natural = like.lead.level;
        int l90 = 0, l97 = 0;
        double here = -1;
        std::string per;
        for (int level = std::max(5, natural - below); level <= natural + above; level++){
            const double p = stretch_won(story, o, like, level, from, i);
            per += fmt("%s%d: %.0f%%", per.empty() ? "" : ", ", level, 100 * p);
            if (level == natural) here = p;
            if (!l90 && p >= 0.90) l90 = level;
            if (!l97 && p >= 0.97) l97 = level;
            if (l97 && level >= natural) break;
        }
        auto text = [](int level){ return level ? std::to_string(level) : std::string("-"); };
        std::cout << "| " << e.name.substr(8) << " | " << natural << " | " << fmt("%.0f%%", 100 * here)
            << " | " << text(l90) << " | " << text(l97) << " | " << per << " |\n" << std::flush;
    }
}

//  Which four moves of a list win a battle the most, with the stretch before.
void print_best_moves(const Story& story, const Options& o, const State& like, size_t from, size_t to,
                      const std::vector<std::string>& pool, int low, int high){
    std::vector<const MoveData*> all;
    for (const std::string& name : pool){
        const MoveData* m = story.world.move_named(name);
        if (m == nullptr) throw std::runtime_error("Unknown move " + name);
        all.push_back(m);
    }
    std::cout << "\n## " << o.variant << ", " << story.events[to].name.substr(8) << ": the best moves\n\n";
    for (int level = low; level <= high; level++){
        std::vector<std::pair<double, std::string>> found;
        for (unsigned bits = 1; bits < (1u << all.size()); bits++){
            std::vector<const MoveData*> moves;
            std::string text;
            for (size_t i = 0; i < all.size(); i++){
                if (!(bits & (1u << i))) continue;
                moves.push_back(all[i]);
                text += (text.empty() ? "" : ", ") + pool[i];
            }
            if (moves.size() > 4 || (moves.size() < 4 && moves.size() < all.size())) continue;
            found.emplace_back(stretch_won(story, o, like, level, from, to, moves), text);
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b){ return a.first > b.first; });
        std::cout << "level " << level << ":";
        for (size_t i = 0; i < found.size() && i < 4; i++) std::cout << fmt("  %.0f%% ", 100 * found[i].first) << found[i].second << ";";
        std::cout << "\n";
    }
}

//  What training gives: per map and level.
void print_training(const Story& story, const Options& o, const std::vector<std::string>& where){
    std::cout << "\n## " << o.variant << ": training\n\n| Map | Level | Battles per level | Lost | Minutes per level | Levels per hour |\n|---|---|---|---|---|---|\n";
    for (const std::string& w : where){
        //  MAP_ROUTE116@15 or MAP_ROUTE116@15-20
        const size_t at = w.find('@');
        const std::string map = w.substr(0, at);
        const int low = std::atoi(w.c_str() + at + 1);
        const size_t dash = w.find('-', at);
        const int high = dash == std::string::npos ? low : std::atoi(w.c_str() + dash + 1);
        for (int level = low; level <= high; level++){
            Training sum;
            const int n = std::max(20, o.runs / 10);
            for (int r = 0; r < n; r++){
                PyRandom rng(o.seed * 7919 + (uint64_t)r);
                State s = at_level(story.world, o, new_state(story.world, o, rng), level, 0);
                sum.add(train(story.world, story.wild.at(map), s.lead, policy_of(o, s), level + 1, 12, SECONDS_HEAL, rng));
            }
            const double minutes = sum.seconds() / 60 / n;
            std::cout << fmt("| %s | %d | %.1f | %.1f%% | %.0f | %.1f |\n", map.c_str(), level, sum.battles / n,
                100 * sum.losses / sum.battles, minutes, 60 / minutes);
        }
    }
}


//  "KEY=LEVEL@MAP": training in front of the save before that battle.
size_t save_before(const std::vector<Event>& events, const std::string& key){
    for (size_t i = 0; i < events.size(); i++){
        if (events[i].kind != Event::BATTLE || events[i].trainer == nullptr) continue;
        const std::string& k = events[i].name;
        if (k != "TRAINER_" + key && k != "TRAINER_" + key + "_1" && k.compare(0, 9 + key.size(), "TRAINER_" + key + "_") != 0) continue;
        while (i > 0 && events[i].kind != Event::SAVE) i--;
        return i;
    }
    throw std::runtime_error("No battle " + key + " in the story");
}

}


static int run(const std::vector<std::string>& argv){
    Args args(argv,
        {"--game", "--decomp", "--story", "--runs", "--variants", "--seed", "--threads", "--train", "--extra", "--teach", "--hold",
         "--potions", "--max-tries", "--below", "--above", "--training", "--log", "--best-moves", "--move", "--x-items", "--save-before", "--set-level", "--extra-levels"},
        {"--levels", "--no-training", "--any-starter", "--all", "--show-moves", "--events"});
    const std::string root = args.get("--decomp"), files = args.get("--story"), game = args.get("--game", "emerald");
    if (!args.ok() || root.empty() || files.empty() || (game != "emerald" && game != "ruby")){
        std::fprintf(stderr,
            "Usage: frlg_storygen rse-sim [--game emerald] --decomp <pokeemerald> --story <story.json>[,<story.json>...]\n"
            "       frlg_storygen rse-sim --game ruby --decomp <pokeruby> --story <story.json>   (Ruby and Sapphire)\n"
            "  [--runs 200] [--variants MUDKIP] [--threads 2] [--seed 1] [--all]   (or RUBY_MUDKIP,SAPPHIRE_MUDKIP)\n"
            "  [--levels [--below 6] [--above 12]]    the level each big battle needs\n"
            "  [--no-training]                        without the story's own training\n"
            "  [--set-level C2_05=21,...]             the story's own training in that segment to another level\n"
            "  [--extra-levels 2]                     every training that much higher, as the program's option does\n"
            "  [--train BRAWLY=20@MAP_GRANITE_CAVE_1F,...]  training (:12:200 = 12 battles\n"
            "                                         a trip, 200 seconds for the way to the nurse) before the save before that battle\n"
            "  [--extra BRENDEN+HEAL+JOCELYN@BRAWLY,...]  more trainers there, with heals (HEAL=240: seconds);\n"
            "                                         @!BRAWLY: directly before the battle, not before its save;\n"
            "                                         @C2_05: at the start of that segment\n"
            "  [--save-before MAXIE:60,...]           a save in front of that battle (at 60 percent of the HP or more)\n"
            "  [--move BRAWLY@MARY]                   that battle later: before the save before the other\n"
            "  [--teach \"BRAWLY:BULK UP|GROWL,...\"]   a TM after that battle\n"
            "  [--hold FLANNERY:FIRE,...]             a type's item held from after that battle\n"
            "  [--potions 3]                          SUPER POTIONs in each big battle\n"
            "  [--x-items WATTSON:ATK+ATK+SPE,...]    X items at the start of a battle\n"
            "  [--any-starter]                        random IVs and nature (else 15 and neutral)\n"
            "  [--training MAP_ROUTE116@14-18,...]    what training there gives\n"
            "  [--best-moves \"BRAWLY@18-22=TACKLE|WATER GUN|...\"]  which four win it most\n"
            "  [--events]                             only what the story does, in order\n"
            "  [--log BRAWLY]                         one battle, move by move\n");
        return 2;
    }
    if (is_pokeruby(root) != (game == "ruby")) throw std::runtime_error(root + " is not the decompilation of --game " + game);
    Data data(root);
    World world(data);
    Options o;
    o.runs = args.get_int("--runs", 200);
    o.threads = args.get_int("--threads", 2);
    o.seed = (uint64_t)args.get_int("--seed", 1);
    o.potions = args.get_int("--potions", 0);
    o.max_tries = args.get_int("--max-tries", 20);
    o.any = args.flag("--any-starter");
    for (const std::string& x : split(args.get("--x-items"), ',')){
        //  "WATTSON:ATK+ATK+SPE"
        static const std::map<std::string, int> NAMES{{"ATK", S_ATK}, {"DEF", S_DF}, {"SPE", S_SPE}, {"SPA", S_SPA}, {"ACC", S_ACC}};
        const size_t colon = x.find(':');
        for (const std::string& n : split(x.substr(colon + 1), '+')) o.x_items[x.substr(0, colon)].push_back(NAMES.at(n));
    }
    const std::string variants = world.ruby
        ? "RUBY_TREECKO,RUBY_TORCHIC,RUBY_MUDKIP,SAPPHIRE_TREECKO,SAPPHIRE_TORCHIC,SAPPHIRE_MUDKIP" : "TREECKO,TORCHIC,MUDKIP";
    for (const std::string& name_of_variant : split(args.get("--variants", variants), ',')){
        const Variant variant = variant_of(name_of_variant, world.ruby);
        o.variant = variant.name;
        o.starter = variant.starter;
        const std::map<std::string, WildTable> wild = load_wild(world, root, variant);
        std::vector<Event> events = load_story(world, root, split(files, ','), variant);
        if (args.flag("--no-training")){
            events.erase(std::remove_if(events.begin(), events.end(), [](const Event& e){ return e.kind == Event::TRAIN; }), events.end());
        }
        for (Event& e : events){
            if (e.kind == Event::TRAIN) e.level += args.get_int("--extra-levels", 0);
        }
        for (const std::string& x : split(args.get("--set-level"), ',')){
            const size_t eq = x.find('=');
            for (Event& e : events){
                if (e.kind == Event::TRAIN && e.segment.compare(0, eq, x, 0, eq) == 0) e.level = std::atoi(x.c_str() + eq + 1);
            }
        }
        auto after = [&](const std::string& key){
            size_t i = save_before(events, key);
            while (events[i].kind != Event::BATTLE || events[i].trainer == nullptr || events[i].name.find(key) == std::string::npos) i++;
            return i + 1;
        };
        //  A battle later in the story: before the save before another one.
        for (const std::string& x : split(args.get("--move"), ',')){
            const size_t at = x.find('@');
            const size_t from = after(x.substr(0, at)) - 1;
            const Event e = events[from];
            events.erase(events.begin() + (std::ptrdiff_t)from);
            Event save;
            save.kind = Event::SAVE;
            Event heal;
            heal.kind = Event::HEAL;
            const size_t to = save_before(events, x.substr(at + 1)) + 1;
            events.insert(events.begin() + (std::ptrdiff_t)to, {e, heal, save});
        }
        for (const std::string& x : split(args.get("--save-before"), ',')){
            const size_t colon = x.find(':');
            Event e;
            e.kind = Event::SAVE;
            e.min_hp = colon == std::string::npos ? 0 : std::atof(x.c_str() + colon + 1) / 100;
            const size_t i = after(x.substr(0, colon)) - 1;
            events.insert(events.begin() + (std::ptrdiff_t)i, e);
        }
        for (const std::string& x : split(args.get("--extra"), ',')){
            const size_t at = x.find('@');
            //  "@!KEY": directly before that battle, not before its save.
            //  "@C3_04": at the start of that segment.
            const std::string key = x.substr(at + 1);
            const bool segment = key.size() > 3 && key[0] == 'C' && key[2] == '_';
            size_t i = segment ? 0 : key[0] == '!' ? after(key.substr(1)) - 1 : save_before(events, key);
            while (segment && i < events.size() && events[i].segment.compare(0, key.size(), key) != 0) i++;
            for (const std::string& name : split(x.substr(0, at), '+')){
                Event e;
                e.seconds = SECONDS_WALK;
                if (name.compare(0, 4, "HEAL") == 0 || name == "SAVE"){
                    //  "HEAL=240": a long way to the nurse and back, in seconds.
                    e.kind = name == "SAVE" ? Event::SAVE : Event::HEAL;
                    e.seconds = name == "SAVE" ? 0 : name.size() > 5 ? std::atof(name.c_str() + 5) : SECONDS_HEAL;
                }else{
                    e.trainer = &world.trainer(world.has_trainer("TRAINER_" + name) ? "TRAINER_" + name : "TRAINER_" + name + "_1");
                    e.name = e.trainer->key;
                }
                events.insert(events.begin() + (std::ptrdiff_t)i++, e);
            }
        }
        for (const std::string& x : split(args.get("--train"), ',')){
            const size_t eq = x.find('='), at = x.find('@');
            Event e;
            e.kind = Event::TRAIN;
            e.level = std::atoi(x.c_str() + eq + 1);
            //  "MAP_JAGGED_PASS:12:200": 12 battles in a row, 200 seconds to the nurse and back.
            const std::vector<std::string> where = split(at == std::string::npos ? "MAP_ROUTE116" : x.substr(at + 1), ':');
            e.map = where[0];
            if (where.size() > 1) e.every = std::atoi(where[1].c_str());
            if (where.size() > 2) e.seconds = std::atof(where[2].c_str());
            Event heal;
            heal.kind = Event::HEAL;
            events.insert(events.begin() + (std::ptrdiff_t)save_before(events, x.substr(0, eq)), {e, heal});
        }
        for (const std::string& x : split(args.get("--teach"), ',')){
            const size_t colon = x.find(':');
            Event e;
            e.kind = Event::TEACH;
            e.label = "TM";
            e.move = x.substr(colon + 1);
            events.insert(events.begin() + (std::ptrdiff_t)after(x.substr(0, colon)), e);
        }
        for (const std::string& x : split(args.get("--hold"), ',')){
            const size_t colon = x.find(':');
            Event e;
            e.kind = Event::HOLD;
            e.type = type_index(x.substr(colon + 1));
            events.insert(events.begin() + (std::ptrdiff_t)after(x.substr(0, colon)), e);
        }
        if (args.flag("--events")){
            for (const Event& e : events){
                std::cout << e.segment << ": ";
                switch (e.kind){
                case Event::BATTLE: std::cout << (e.trainer == nullptr ? e.label : e.name.substr(8)) << " (" << foes_text(e) << ")"; break;
                case Event::HEAL: std::cout << "heal"; break;
                case Event::SAVE: std::cout << "save"; break;
                case Event::TRAIN: std::cout << "training to " << e.level << " on " << e.map; break;
                case Event::TEACH: std::cout << "teach " << e.move; break;
                case Event::HOLD: std::cout << "hold"; break;
                }
                std::cout << "\n";
            }
            continue;
        }
        Story story(world, wild, events);
        if (!args.get("--training").empty()){
            print_training(story, o, split(args.get("--training"), ','));
            continue;
        }
        if (!args.get("--log").empty()){
            //  One battle, move by move, from the state the story brings.
            std::vector<State> states(story.events.size());
            std::vector<Stat> stats(story.events.size());
            play(story, o, o.seed * 1000003, stats, &states);
            const size_t at = after(args.get("--log")) - 1;
            PyRandom rng(o.seed);
            std::string log;
            const Result r = fight(story, story.events[at], states[at], o, rng, &log);
            std::cout << story.events[at].name << (r.won ? ": won\n" : ": lost\n") << log;
            continue;
        }
        std::vector<State> snapshots(story.events.size());
        if (!args.get("--best-moves").empty()){
            //  "BRAWLY@18-22=TACKLE|WATER GUN|..."
            std::vector<Stat> stats(story.events.size());
            play(story, o, o.seed * 1000003, stats, &snapshots);
            for (const std::string& x : split(args.get("--best-moves"), ',')){
                const size_t at = x.find('@'), dash = x.find('-', at), eq = x.find('=');
                const std::string key = x.substr(0, at);
                print_best_moves(story, o, snapshots[save_before(events, key)], save_before(events, key) + 1, after(key) - 1,
                    split(x.substr(eq + 1), '|'), std::atoi(x.c_str() + at + 1),
                    std::atoi(x.c_str() + (dash < eq ? dash : at) + 1));
            }
            continue;
        }
        const std::vector<Stat> stats = play_all(story, o, &snapshots);
        print_story(story, o, stats, args.flag("--all"));
        if (args.flag("--show-moves")){
            std::string last;
            for (size_t i = 0; i < story.events.size(); i++){
                const std::string now = snapshots[i].lead.species->name + ": " + moves_text(snapshots[i].lead);
                if (now != last) std::cout << "- level " << snapshots[i].lead.level << ", " << story.events[i].segment << ": " << now << "\n";
                last = now;
            }
        }
        if (args.flag("--levels")) print_levels(story, o, snapshots, args.get_int("--below", 6), args.get_int("--above", 12));
    }
    return 0;
}


}

int rse_sim_main(const std::vector<std::string>& args){
    return Rse::run(args);
}


}
}
}
