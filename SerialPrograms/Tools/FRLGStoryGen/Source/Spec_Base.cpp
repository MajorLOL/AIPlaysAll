/*  FRLG Story Generator: the story's helpers, levels and team
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  story_spec.py up to chapter 0: the helpers that build the steps, the
 *  level targets and the team.
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <stdexcept>
#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  ----------------------------------------------------------------- Python helpers
std::string fmt(const char* format, ...){
    char buf[1024];
    va_list args;
    va_start(args, format);
    int n = std::vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    if (n < 0 || n >= (int)sizeof(buf)){
        throw std::runtime_error(std::string("fmt: too long: ") + format);
    }
    return buf;
}
std::string upper(const std::string& s){
    std::string out = s;
    for (char& c : out){
        c = (char)std::toupper((unsigned char)c);
    }
    return out;
}
std::string title(const std::string& s){
    std::string out = s;
    bool start = true;
    for (char& c : out){
        if (std::isalpha((unsigned char)c)){
            c = start ? (char)std::toupper((unsigned char)c) : (char)std::tolower((unsigned char)c);
            start = false;
        }else{
            start = true;
        }
    }
    return out;
}
std::string replace(std::string s, const std::string& a, const std::string& b){
    size_t p = 0;
    while ((p = s.find(a, p)) != std::string::npos){
        s.replace(p, a.size(), b);
        p += b.size();
    }
    return s;
}
Json strings(const std::vector<std::string>& items){
    Json out = arr();
    for (const std::string& s : items){
        out.push_back(s);
    }
    return out;
}


//  ----------------------------------------------------------------- step helpers
const std::vector<std::string> STARTERS{"BULBASAUR", "SQUIRTLE", "CHARMANDER"};

Json go(const std::string& map_id, const Json& tiles, const std::string& label, GoFlags f){
    Json s = obj({{"goto", obj({{"map", map_id}, {"tiles", tiles}, {"trigger", f.trigger}, {"bump", f.bump}})}});
    if (!label.empty()){
        s["label"] = label;
    }
    return s;
}

Json talk(const std::string& map_id, const TalkOpt& o){
    Json t = obj({{"map", map_id}, {"mode", o.mode}, {"counter", o.counter}});
    if (!o.obj.empty()){
        t["object"] = o.obj;
    }
    if (!o.xy.is_null()){
        t["xy"] = o.xy;
    }
    if (o.dirs.truthy()){
        t["dirs"] = o.dirs;
    }
    if (!o.alt_xy.is_null()){
        //  Where it may stand instead: tried when no text box comes up.
        t["alt_xy"] = o.alt_xy;
    }
    if (o.given){
        //  mode "yes": the question may not come (what it gives was given
        //  before: a line of text in its place, which is closed).
        t["given"] = true;
    }
    if (o.patience){
        //  The one talked to walks around: xy is a tile it comes by, and A
        //  is pressed there again and again, for that many seconds at most.
        t["patience"] = o.patience;
    }
    Json s = obj({{"talk", t}});
    if (!o.label.empty()){
        s["label"] = o.label;
    }
    return s;
}

Json cutscene(int min_ms, int max_ms, const std::string& label, const CutOpt& o){
    Json s = obj({{"cutscene", {min_ms, max_ms}}});
    if (o.answer.truthy()){
        s["answer"] = o.answer;
    }
    if (o.gift){
        //  A Pokemon is handed over in it ({"got": species} comes next).
        s["gift"] = true;
    }
    if (o.heals){
        s["heals"] = true;
    }
    if (o.battles){
        //  The scene is a failure with fewer battles (a NO to its question).
        s["battles"] = o.battles;
    }
    if (!label.empty()){
        s["label"] = label;
    }
    return s;
}

Json battle(const std::string& label, int timeout, bool flee){
    Json s = obj({{"battle", timeout}, {"label", label}});
    if (flee){
        s["flee"] = true;
    }
    return s;
}

Json setst(std::initializer_list<std::pair<std::string, Json>> kw){
    return obj({{"set", obj(kw)}});
}

Json pos(const std::string& map_id, int x, int y, const Json& facing, bool surfing){
    return obj({{"pos", obj({{"map", map_id}, {"x", x}, {"y", y}, {"facing", facing}, {"surfing", surfing}})}});
}

Json heal(const std::string& pc_map, const std::string& label){
    Json s = obj({{"heal", pc_map}});
    if (!label.empty()){
        s["label"] = label;
    }
    return s;
}

Json save(bool dex){
    return obj({{"save", obj({{"dex", dex}})}});
}

Json only(const Json& variants, const Json& steps){
    return obj({{"only", obj({{"variants", variants}, {"steps", steps}})}});
}


//  The fossil of Mt. Moon (the option "Fossil at Mt. Moon", "Automatic"):
//  Bulbasaur takes the HELIX FOSSIL (OMANYTE), Squirtle and Charmander the
//  DOME FOSSIL (KABUTO), so that runs with different starters fill the
//  POKeDEX with both. The two fossils are the same types (ROCK/WATER) and
//  neither joins the team, so the starter does not need one or the other.
const std::vector<std::string> FOSSILS{"DOME", "HELIX"};
const std::string& FOSSIL_FOR_STARTER(const std::string& starter){
    static const std::map<std::string, std::string> table{
        {"BULBASAUR", "HELIX"}, {"SQUIRTLE", "DOME"}, {"CHARMANDER", "DOME"},
    };
    return table.at(starter);
}

//  The steps of each fossil (story.py: both are planned from the same spot
//  and must end on the same tile, facing the same way; the program runs the
//  ones of the fossil the option chooses: SKIP_UNLESS_FOSSIL).
//  blocked: tiles that stay blocked after either way (map -> [[x, y]]).
Json fossil_choice(const Json& dome, const Json& helix, const Json& blocked, const std::string& label){
    return obj({
        {"fossil", obj({{"DOME", dome}, {"HELIX", helix}, {"blocked", blocked.truthy() ? blocked : obj({})}})},
        {"label", label},
    });
}

//  Train until a level. slot/line: a team member (party slot, its evolution
//  line as slugs) trains in front instead of the lead. candies: first the
//  Rare Candies in the bag, as many as the level needs. raise: the Pokemon
//  the program took out of a box (RAISE: it chooses the level). x_level: the
//  level with the option "X items instead of training" (0: the same).
//  short_*: what the option "Short story" changes (SHORT_TRAINING). birds_*:
//  what ZAPDOS and ARTICUNO in the team change (BIRDS_TRAINING).
Json grind(const std::string& map_id, const Json& tiles, const std::string& pc, int level, const std::string& label, const GrindOpt& o){
    Json g = obj({{"map", map_id}, {"tiles", tiles}, {"pc", pc}, {"level", level}, {"every", o.every}});
    if (o.x_level && o.x_level < level){
        g["x_level"] = o.x_level;
    }
    if (o.raise){
        g["raise"] = true;
    }
    if (!o.slot.is_null()){
        g["slot"] = o.slot;
        g["line"] = o.line;
    }
    if (o.candies){
        g["candies"] = true;
    }
    if (o.short_skip){
        g["short_skip"] = true;
    }
    if (o.short_level && o.short_level != level){
        g["short_level"] = o.short_level;
    }
    if (o.short_no_candies){
        g["short_no_candies"] = true;
    }
    if (o.birds_skip){
        g["birds_skip"] = true;
    }
    if (o.birds_skip_short){
        g["birds_skip_short"] = true;
    }
    if (o.birds_level){
        g["birds_level"] = o.birds_level;
    }
    return obj({{"grind", g}, {"label", label}});
}

//  Teach an HM from the TM Case. forget = move slot (0-3) to replace if the
//  Pokemon already knows 4 moves; -1 = let the program decide (the lead).
Json teach(int hm_rank, int party_slot, const std::string& move, const std::string& label, int forget){
    return obj({
        {"teach", obj({{"hm_rank", hm_rank}, {"party_slot", party_slot}, {"move", move}, {"forget", forget}})},
        {"label", label.empty() ? "Teach " + move : label},
    });
}

//  Teach a TM, which the program finds in the TM Case by the name of its move
//  (its place depends on what was picked up and used). "MOVE|A|B": in place of A,
//  or of B when it does not know A; else of the weakest one. When the TM is
//  not there, the story goes on without it.
Json teach_tm(int party_slot, const std::string& move){
    return obj({
        {"teach", obj({{"hm_rank", 0}, {"party_slot", party_slot}, {"move", move}, {"forget", -1}, {"tm", true}})},
        {"label", "Teach " + move.substr(0, move.find('|'))},
    });
}

//  Steps for some starters that are only done with the option "Short story"
//  (SKIP_UNLESS_SHORT). After the last save of a segment, ending with a save
//  on the tile where they start: no other step gets another number, and a save
//  from before goes on after them.
//  birds: also with the option "Zapdos and Articuno before the Elite Four" (the
//  moves of the lead: the team that is not trained for the League needs them).
Json short_story(const std::vector<std::string>& starters, const Json& steps, const std::string& label, bool birds){
    Json variants = arr();
    for (const std::string& v : starters){
        variants.push_back(v);
    }
    Json u = obj({{"steps", steps + L(save())}});
    if (birds){
        u["birds"] = true;
    }
    return only(variants, L(obj({{"short_story", u}, {"label", label}})));
}

//  Steps that earn prize money ahead of time, only done with the option "Earn
//  money for the Elite Four" (SKIP_UNLESS_EARN, one for each set). A set starts
//  and ends on the same tile, after a save, and ends with a save: one that fails
//  twice is left out, and the story goes on after it.
Json earn_money(const std::vector<Json>& sets, const std::string& label){
    Json list = arr();
    for (const Json& steps : sets){
        list.push_back(steps + L(save()));
    }
    return obj({{"earn_money", obj({{"sets", list}})}, {"label", label}});
}

//  Steps that catch one of the birds of chapter 11 before the Elite Four, only
//  done with the option "Zapdos and Articuno before the Elite Four"
//  (SKIP_UNLESS_BIRD), and not when it is caught already. They start and end
//  on the same tile, after a save, and end with a save. Three parts: the balls
//  (without the money for them the trip is left out), the trip, and what the
//  bird learns after it (only when it is in the party slot it should be in).
Json early_bird(const std::string& species, const std::string& label, const BirdOpt& o){
    return obj({
        {"early_bird", obj({
            {"species", species}, {"shop", o.shop}, {"balls", o.balls}, {"trip", o.trip},
            {"slot", o.slot}, {"after", o.after},
        })},
        {"label", label},
    });
}

Json catch_(const std::string& map_id, const Json& tiles, const Json& species, const std::string& label, int balls){
    return obj({
        {"catch", obj({{"map", map_id}, {"tiles", tiles}, {"species", species}, {"balls", balls}})},
        {"label", label},
    });
}

//  Legs from a hub tile to interact with each target and back (puzzles).
Json probe(const std::string& map_id, const Json& hub, const Json& targets, const std::string& name, const std::string& label){
    return obj({
        {"probe", obj({{"map", map_id}, {"hub", hub}, {"targets", targets}, {"name", name}})},
        {"label", label.empty() ? name : label},
    });
}

//  Ride an elevator: talk to the panel, pick a floor, walk out.
Json elevator(
    const std::string& map_id, const Json& panel, int from_idx, int to_idx,
    const Json& exit_xy, const std::string& push, const Json& dest, const std::string& label
){
    return obj({
        {"elevator", obj({
            {"map", map_id}, {"panel", panel}, {"from", from_idx}, {"to", to_idx},
            {"exit", exit_xy}, {"push", push}, {"dest", dest},
        })},
        {"label", label},
    });
}

//  Pick up a Rare Candy near the way: an item ball, or a hidden item (A
//  facing its tile). They are used at the League training (grind with
//  candies), where a level costs the most battles.
Json candy(const std::string& map_id, const Json& xy, const std::string& flag, const std::string& label){
    return {talk(map_id, {.xy = xy, .mode = "talk", .label = label}), setst({{"flags", {flag}}})};
}

Json talk_no(const std::string& map_id, const Json& xy, const std::string& label){
    return talk(map_id, {.xy = xy, .mode = "no", .label = label});
}

//  Buy from a Poke Mart clerk: item_index in the mart's list (decomp).
//  item: ESCAPE_ROPE or MAX_REPEL, counted for the router (story.py,
//  Builder.shortcuts). Bought before the balls "as many as the money
//  allows" of the same visit.
//  kind: "revive" or "restore" (FULL RESTORE, MAX POTION), the healing items
//  of the League: the program keeps count of them. up_to: only what is
//  missing up to the quantity.
//  wins: only when the money trip won this many battles (money_trip()).
//  keep: only with the money above this amount (not for the healing items).
Json buy(const std::string& map_id, const Json& clerk_xy, int item_index, int quantity, const std::string& label, const BuyOpt& o){
    Json b = obj({{"index", item_index}, {"quantity", quantity}});
    if (!o.item.empty()){
        b["item"] = o.item;
    }
    if (!o.kind.empty()){
        b["kind"] = o.kind;
        if (o.up_to){
            b["up_to"] = true;
        }
    }
    if (o.wins){
        b["wins"] = o.wins;
    }
    if (o.keep){
        b["keep"] = o.keep;
    }
    return {
        talk(map_id, {.xy = clerk_xy, .mode = "plain", .label = label, .counter = true}),
        obj({{"buy", b}, {"label", label}}),
    };
}

//  ESCAPE ROPEs and MAX REPELs (story.py, Builder.shortcuts: the router uses
//  them where they pay). Their place in each Poke Mart's list.
int ROPE_INDEX(const std::string& mart){
    static const std::map<std::string, int> table{
        {"MAP_LAVENDER_TOWN_MART", 7}, {"MAP_SAFFRON_CITY_MART", 4}, {"MAP_PEWTER_CITY_MART", 6},
        {"MAP_FOUR_ISLAND_MART", 6},
    };
    return table.at(mart);
}
int MAX_REPEL_INDEX(const std::string& mart){
    static const std::map<std::string, int> table{
        {"MAP_FUCHSIA_CITY_MART", 5}, {"MAP_THREE_ISLAND_MART", 5}, {"MAP_FOUR_ISLAND_MART", 7},
    };
    return table.at(mart);
}

Json ropes(const std::string& mart, int count, const std::string& label){
    return buy(mart, {2, 3}, ROPE_INDEX(mart), count, label, {.item = "ESCAPE_ROPE"});
}
Json max_repels(const std::string& mart, int count, const std::string& label){
    return buy(mart, {2, 3}, MAX_REPEL_INDEX(mart), count, label, {.item = "MAX_REPEL"});
}

//  Use an item from the bag's ITEMS pocket (found by words of its
//  description) on a party slot: an evolution stone. if_there: the story goes
//  on without it when the bag does not have it.
Json use_item(const std::string& words, int party_slot, const std::string& label, bool if_there){
    Json u = obj({{"words", words}, {"slot", party_slot}});
    if (if_there){
        u["if_there"] = true;
    }
    return obj({{"use_item", u}, {"label", label}});
}
//  Give an item from the bag's ITEMS pocket (found by words of its
//  description) to a party slot to hold. If it holds one already, YES: the
//  two are switched (the old one goes to the bag).
Json give_item(const std::string& words, int party_slot, const std::string& label){
    return obj({{"use_item", obj({{"words", words}, {"slot", party_slot}, {"give", true}})}, {"label", label}});
}

//  From now on trainer battles are fought by the whole team (the best answer
//  to each opponent comes in).
Json team(bool on){
    return obj({{"team", on ? 1 : 0}, {"label", on ? "Team play" : "Lead alone"}});
}
Json wait(int ms, const std::string& label){
    return obj({{"wait", ms}, {"label", label}});
}
Json puzzle(const std::string& name){
    return obj({{"puzzle", name}});
}

//  The Celadon Game Corner (build 56): StepType::COINS, after the walk that
//  ends in front of the coins' clerk (mode "buy": p1 packs of 500, p2 of 50),
//  a slot machine ("play": p1 games) or the prizes' clerk ("prize": species).
//  Build 57: "look" in front of the coins' clerk (reads the number in its
//  window), "settle" in front of a slot machine (the games of one COIN that
//  the look asked for).
Json coins(const std::string& mode, const std::string& label, int p1, int p2, const std::string& species){
    Json c = obj({{"mode", mode}, {"p1", p1}, {"p2", p2}});
    if (!species.empty()){
        c["species"] = species;
    }
    return obj({{"coins", c}, {"label", label}});
}

Json press(const std::string& button, int times, int wait_ms, const std::string& label){
    return obj({
        {"press", obj({{"button", button}, {"times", times}, {"wait", wait_ms}})},
        {"label", label.empty() ? "Press " + button : label},
    });
}

Json defeated(const std::string& map_id, std::initializer_list<const char*> keys){
    Json out = arr();
    for (const char* k : keys){
        out.push_back({map_id, k});
    }
    return out;
}


//  ----------------------------------------------------------------- levels
//  Level targets for the lead before each big fight (grinding). The C++
//  adds the user's "extra levels" option on top.
//
//  From battle_sim.py: the lowest level at which the lead alone wins about
//  70% of the simulated battles of every big fight up to the next training
//  (the simulation is on the safe side: no EVs, no AI switching; a lost
//  fight is retried from the save before it). Never below the first plan.
//  Bulbasaur and Squirtle from Koga on, and every starter in the Elite Four,
//  cannot win alone at any sensible level (poison, rock moves, a weak
//  moveset): those values are stopgaps until the lead gets help (Lapras,
//  items in battle).
namespace{
struct Three{
    int bulbasaur;
    int squirtle;
    int charmander;
    int of(const std::string& starter) const{
        if (starter == "BULBASAUR")  return bulbasaur;
        if (starter == "SQUIRTLE")   return squirtle;
        if (starter == "CHARMANDER") return charmander;
        throw std::runtime_error("No starter " + starter);
    }
};
}
int LEVELS(const std::string& key, const std::string& starter){
    static const std::map<std::string, Three> table{
        {"BROCK",    {12, 12, 18}},
        {"FOREST",   {8,  8,  9}},
        {"RIVAL2",   {27, 23, 25}},
        {"MISTY",    {32, 29, 34}},
        {"SURGE",    {28, 36, 30}},
        {"ERIKA",    {40, 44, 36}},
        {"KOGA",     {55, 55, 50}},
        {"SABRINA",  {58, 55, 47}},
        {"BLAINE",   {60, 55, 52}},
        {"GIOVANNI", {62, 58, 66}},
        {"LEAGUE",   {70, 70, 74}},
    };
    return table.at(key).of(starter);
}

//  The option "X items instead of training" (experimental): from
//  x_items_sim.py (battle_sim.py's battles with the lead's X items, --runs
//  200 --want 0.7). LEVELS_X: the lower level targets, where the items make
//  up for the levels (the others stay: 0). X_ITEM_PLANS: for each starter
//  the big fights with X items: (the BATTLE step's label, the trainer's
//  Pokemon they are used against, the items: S X SPECIAL, A X ATTACK, P X
//  SPEED, D X DEFEND). The C++ program has the same list
//  (PokemonFRLG_AutoStoryXItems.h); the story buys these items before the
//  training for Erika (x_items_buy()).
int LEVELS_X(const std::string& key, const std::string& starter){
    static const std::map<std::string, Three> table{
        {"ERIKA",    {39, 42, 0}},
        {"KOGA",     {0,  0,  47}},
        {"SABRINA",  {0,  49, 45}},
        {"BLAINE",   {0,  43, 46}},
        {"GIOVANNI", {0,  0,  65}},
    };
    auto it = table.find(key);
    return it == table.end() ? 0 : it->second.of(starter);
}

namespace{
struct XItemFight{
    const char* battle;
    const char* against;
    const char* items;
};
const std::vector<XItemFight>& X_ITEM_PLANS(const std::string& starter){
    static const std::map<std::string, std::vector<XItemFight>> table{
        {"BULBASAUR", {
            {"Erika", "victreebel", "AA"},
            {"Rival (Pokemon Tower)", "pidgeotto", "AA"},
            {"Koga", "koffing", "AA"},
            {"Giovanni (Silph Co.)", "nidorino", "SSP"},
            {"Sabrina", "mr-mime", "SSP"},
            {"Blaine", "ponyta", "AA"},
            {"Giovanni (Gym)", "dugtrio", "SS"},
        }},
        {"SQUIRTLE", {
            {"Erika", "victreebel", "SSSS"},
            {"Koga", "koffing", "SS"},
            {"Rival (Silph Co.)", "pidgeot", "SS"},
            {"Giovanni (Silph Co.)", "kangaskhan", "SS"},
            {"Sabrina", "kadabra", "SSP"},
            {"Blaine", "growlithe", "SSP"},
            {"Giovanni (Gym)", "rhyhorn", "SS"},
            {"Rival (Route 22)", "pidgeot", "SSP"},
        }},
        {"CHARMANDER", {
            {"Rival (Silph Co.)", "growlithe", "AA"},
            {"Giovanni (Silph Co.)", "kangaskhan", "SSD"},
            {"Sabrina", "mr-mime", "SSP"},
            {"Blaine", "growlithe", "AA"},
            {"Rival (Route 22)", "growlithe", "AA"},
        }},
    };
    return table.at(starter);
}
}

//  The clerk of the X items on the 5th floor of the Celadon Department Store
//  (CeladonCity_DepartmentStore_5F_EventScript_ClerkXItems, across the
//  counter) and the place of each item in its list
//  (CeladonCity_DepartmentStore_5F_XItems: X ATTACK, X DEFEND, X SPEED,
//  X SPECIAL, X ACCURACY, GUARD SPEC., DIRE HIT).
//
//  The X items of X_ITEM_PLANS[starter], bought in one visit, behind the
//  option (SKIP_UNLESS_X_ITEMS). The X SPECIALs and X ATTACKs first: with
//  too little money the last ones are left out, and their fights go on
//  without them. Ends where it starts (story.py walks back).
Json x_items_buy(const std::string& starter){
    static const std::map<char, int> X_ITEM_INDEX{{'A', 0}, {'D', 1}, {'P', 2}, {'S', 3}, {'Y', 4}};
    static const std::map<char, std::string> X_ITEM_NAME{
        {'A', "XAttack"}, {'D', "XDefend"}, {'P', "XSpeed"}, {'S', "XSpecial"}, {'Y', "XAccuracy"},
    };
    std::map<char, int> count;
    for (const XItemFight& f : X_ITEM_PLANS(starter)){
        for (const char* c = f.items; *c; c++){
            count[*c]++;
        }
    }
    std::vector<char> order;
    for (const auto& kv : count){
        order.push_back(kv.first);
    }
    std::stable_sort(order.begin(), order.end(), [&](char a, char b){
        if (count[a] != count[b]){
            return count[a] > count[b];
        }
        return a < b;
    });
    Json steps = arr();
    for (char c : order){
        steps += buy("MAP_CELADON_CITY_DEPARTMENT_STORE_5F", {1, 7}, X_ITEM_INDEX.at(c), count[c], "Buy" + X_ITEM_NAME.at(c));
    }
    return obj({{"x_items", obj({{"steps", steps}})}, {"label", "X items instead of training?"}});
}


//  ----------------------------------------------------------------- team
//  The team for the Elite Four (team_sim.py: the starter alone cannot win
//  against Lorelei, Lance and the Champion), in the order the Pokemon join:
//    Charmander: Voltorb (Route 10), Eevee -> Vaporeon (Celadon), Lapras (Silph Co.)
//    Bulbasaur:  Voltorb, Eevee -> Jolteon, Lapras
//    Squirtle:   Cut helper (Route 24), Voltorb, Eevee -> Flareon, Lapras
//  The party slots below follow from that order (the program has the same
//  team in team_for()).
int VOLTORB_SLOT(const std::string& starter){ return Three{2, 3, 2}.of(starter); }
int EEVEE_SLOT(const std::string& starter){ return Three{3, 4, 3}.of(starter); }
int LAPRAS_SLOT(const std::string& starter){ return Three{4, 5, 4}.of(starter); }

namespace{
//  TEAM_MEMBERS: member -> (party slot, evolution line as slugs).
void team_member(const std::string& member, const std::string& starter, int& slot, std::string& line){
    if (member == "VOLTORB"){
        slot = VOLTORB_SLOT(starter);
        line = "voltorb,electrode";
    }else if (member == "EEVEE"){
        slot = EEVEE_SLOT(starter);
        line = starter == "BULBASAUR" ? "eevee,jolteon" : starter == "SQUIRTLE" ? "eevee,flareon" : "eevee,vaporeon";
    }else if (member == "LAPRAS"){
        slot = LAPRAS_SLOT(starter);
        line = "lapras";
    }else{
        throw std::runtime_error("No team member " + member);
    }
}
//  Levels the members train to, after the lead, at the lead's training
//  spots. The League: the rooms come one after the other, and between them
//  only HP comes back (Full Restore, Revive), not PP. Played that way (a
//  gauntlet in team_sim's battles), Charizard 74 with the members at 53
//  beats the Champion one time in three; with the members at 58 three times
//  in four. A loss in the League starts it over with more training.
const std::vector<std::pair<std::string, int>>& TEAM_TRAINING(const std::string& key){
    static const std::map<std::string, std::vector<std::pair<std::string, int>>> table{
        {"ERIKA",    {{"VOLTORB", 25}, {"EEVEE", 30}}},
        {"KOGA",     {{"VOLTORB", 33}, {"EEVEE", 35}}},
        {"SABRINA",  {{"LAPRAS", 32}}},
        {"BLAINE",   {{"VOLTORB", 42}, {"EEVEE", 42}, {"LAPRAS", 42}}},
        {"GIOVANNI", {{"VOLTORB", 47}, {"EEVEE", 47}, {"LAPRAS", 47}}},
        {"LEAGUE",   {{"VOLTORB", 58}, {"EEVEE", 58}, {"LAPRAS", 58}}},
    };
    static const std::vector<std::pair<std::string, int>> NONE;
    auto it = table.find(key);
    return it == table.end() ? NONE : it->second;
}
//  The option "Short story": what it changes of a training. "member" is ""
//  for the lead. Most of the story's hours are training, and some two thirds
//  of those are the team's. The lead and LAPRAS alone win the League too when
//  the lead has good moves or is a little higher. So the members are left out,
//  but for where the lead cannot do it alone:
//  - Before the League the lead fights alone, and who else is in the party
//    comes in when it is down. Not trained, they are no help any more: Charizard
//    52 beats Blaine 51 times in 100 (100 times with all of them at 42), at 59
//    99 times. Its next training is on the same grass, so that costs no time.
//    Squirtle's and Bulbasaur's EEVEE is trained for Koga and the Silph Co.,
//    Bulbasaur's LAPRAS for Blaine, Squirtle's for Giovanni and the rival after
//    him.
//  - The League: LAPRAS, without the Rare Candies, which are kept for the lead
//    (its levels cost the most).
//  Won, of 100 fights, with these levels: Squirtle 90 or more everywhere;
//  Charmander 90 or more; Bulbasaur 92 or more, the rival of Route 22 80. The
//  League without a loss (its rooms in a row, 15 FULL RESTOREs, the MAX ELIXIR
//  after Bruno): Charmander 81, Squirtle 76, Bulbasaur 77; with up to three
//  tries at a room, each from the save in front of it: 90, 97, 96. Squirtle
//  with the moves of chapter 6, Bulbasaur with those of short_story() in the
//  chapters 5 and 9; without them far less often. (battle-sim and team-sim
//  --gauntlet, the reserves and the rooms' saves added; not on a console.)
struct ShortLevel{
    const char* key;
    const char* starter;
    const char* member;
    int level;
};
const ShortLevel SHORT_LEVELS[] = {
    {"BLAINE",      "CHARMANDER",   "",         59},
    {"LEAGUE",      "CHARMANDER",   "",         78},
    {"LEAGUE",      "CHARMANDER",   "LAPRAS",   54},

    {"ERIKA",       "SQUIRTLE",     "",         45},
    {"KOGA",        "SQUIRTLE",     "EEVEE",    35},
    {"GIOVANNI",    "SQUIRTLE",     "LAPRAS",   50},
    {"LEAGUE",      "SQUIRTLE",     "LAPRAS",   50},

    {"ERIKA",       "BULBASAUR",    "",         42},
    {"KOGA",        "BULBASAUR",    "EEVEE",    42},
    {"BLAINE",      "BULBASAUR",    "LAPRAS",   45},
    {"GIOVANNI",    "BULBASAUR",    "",         66},
    {"LEAGUE",      "BULBASAUR",    "",         78},
    {"LEAGUE",      "BULBASAUR",    "LAPRAS",   50},
};
void SHORT_TRAINING(const std::string& key, const std::string& starter, const std::string& member, GrindOpt& o){
    for (const ShortLevel& x : SHORT_LEVELS){
        if (key == x.key && starter == x.starter && member == x.member){
            o.short_level = x.level;
            o.short_no_candies = !member.empty();
            return;
        }
    }
    //  The lead: as always. The team: not at all.
    o.short_skip = !member.empty();
}
//  The option "Zapdos and Articuno before the Elite Four": what the birds
//  change of the training for the League, once they are in the party. They come
//  at level 50, for nothing but their catch (which chapter 11 makes anyway), and
//  take the place of the team's 11 levels: some seven hours in Victory Road.
//  The lead's level is the one of both stories. The League without a loss, of
//  100 (team-sim --gauntlet --policy story, 20 FULL RESTOREs and 4 REVIVEs):
//  - The whole story, the members left at 47: Charmander 74 96 (as it is now,
//    with them at 58: 100), Squirtle 70 91 (89), with ZAPDOS alone, since its
//    party has one place, and with SURF and WATER PULSE (story moves: 59);
//    Bulbasaur 78 81 (at 70 with the members at 58: 83; at 74: 51), with
//    EARTHQUAKE and SOLARBEAM besides RAZOR LEAF. Not with RETURN: SOLARBEAM, at
//    level 65, would take RAZOR LEAF's place (17), and without it it is 77.
//  - The short story: Charmander 74 100 (at 78 without birds: 86), Squirtle 70
//    95 (67), Bulbasaur 78 93 with LAPRAS at 45, as Blaine left it (47).
//  With 10 FULL RESTOREs it is 34, 74 and 50: the balls may not cost those.
//  Not on a console.
void BIRDS_TRAINING(const std::string& key, const std::string& starter, const std::string& member, GrindOpt& o){
    if (key != "LEAGUE"){
        return;
    }
    if (member.empty()){
        o.birds_level = Three{78, 0, 74}.of(starter);       //  (0: as without them, 70)
    }else{
        o.birds_skip = true;
        o.birds_skip_short = starter == "BULBASAUR";
    }
}
}

//  Species caught for sure by the program in the story: the starter's line,
//  the team (Voltorb -> Electrode, Eevee and its evolution, Lapras) and the
//  three legendary birds.
Json dex_owned(const std::string& starter){
    Json owned = Json::array();
    for (const char* s : starter == "BULBASAUR" ? std::vector<const char*>{"bulbasaur", "ivysaur", "venusaur"}
                       : starter == "SQUIRTLE" ? std::vector<const char*>{"squirtle", "wartortle", "blastoise"}
                       : std::vector<const char*>{"charmander", "charmeleon", "charizard"}){
        owned.push_back(s);
    }
    for (const char* member : {"VOLTORB", "EEVEE", "LAPRAS"}){
        int slot;
        std::string line;
        team_member(member, starter, slot, line);
        size_t start = 0;
        while (true){
            size_t comma = line.find(',', start);
            owned.push_back(line.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            if (comma == std::string::npos){
                break;
            }
            start = comma + 1;
        }
    }
    owned.push_back("zapdos");
    owned.push_back("articuno");
    owned.push_back("moltres");
    return owned;
}

//  The team members' training (TEAM_TRAINING), then a grind step per
//  starter with its own level target, at the same spot. The members first:
//  while one is too weak for the wild Pokemon there, the lead fights for it
//  and gets half the experience, which counts towards its own target.
Json grind_all(const std::string& key, const std::string& map_id, const Json& tiles, const std::string& pc,
               const std::string& label, int every, bool candies, const std::vector<std::string>& starters){
    Json steps = arr();
    for (const auto& ml : TEAM_TRAINING(key)){
        for (const std::string& v : starters){
            int slot;
            std::string line;
            team_member(ml.first, v, slot, line);
            GrindOpt o{.every = every, .slot = slot, .line = line, .candies = candies};
            SHORT_TRAINING(key, v, ml.first, o);
            BIRDS_TRAINING(key, v, ml.first, o);
            steps.push_back(only({v}, L(grind(map_id, tiles, pc, ml.second, label + "_" + title(ml.first), o))));
        }
    }
    for (const std::string& v : starters){
        GrindOpt o{.every = every, .candies = candies, .x_level = LEVELS_X(key, v)};
        SHORT_TRAINING(key, v, "", o);
        BIRDS_TRAINING(key, v, "", o);
        steps.push_back(only({v}, L(grind(map_id, tiles, pc, LEVELS(key, v), label, o))));
    }
    return steps;
}

Json rect(int x0, int y0, int x1, int y1){
    Json out = arr();
    for (int x = x0; x <= x1; x++){
        for (int y = y0; y <= y1; y++){
            out.push_back({x, y});
        }
    }
    return out;
}

const std::string& PC(const std::string& key){
    static const std::map<std::string, std::string> table{
        {"VIRIDIAN", "MAP_VIRIDIAN_CITY_POKEMON_CENTER_1F"},
        {"PEWTER", "MAP_PEWTER_CITY_POKEMON_CENTER_1F"},
        {"ROUTE4", "MAP_ROUTE4_POKEMON_CENTER_1F"},
        {"CERULEAN", "MAP_CERULEAN_CITY_POKEMON_CENTER_1F"},
        {"VERMILION", "MAP_VERMILION_CITY_POKEMON_CENTER_1F"},
        {"ROUTE10", "MAP_ROUTE10_POKEMON_CENTER_1F"},
        {"LAVENDER", "MAP_LAVENDER_TOWN_POKEMON_CENTER_1F"},
        {"CELADON", "MAP_CELADON_CITY_POKEMON_CENTER_1F"},
        {"FUCHSIA", "MAP_FUCHSIA_CITY_POKEMON_CENTER_1F"},
        {"SAFFRON", "MAP_SAFFRON_CITY_POKEMON_CENTER_1F"},
        {"CINNABAR", "MAP_CINNABAR_ISLAND_POKEMON_CENTER_1F"},
        {"INDIGO", "MAP_INDIGO_PLATEAU_POKEMON_CENTER_1F"},
    };
    return table.at(key);
}

//  Eevee's evolution has no attack of its type until late (Water Gun and
//  Thunder Shock come at 16, before it joins at 25): a TM right away.
//  (hm_rank: HMs come first in the TM Case, then the TMs by number. In
//  Celadon: HM01, TM03, TM28, TM34, TM39.)
bool EEVEE_TM(const std::string& starter, int& rank, std::string& move){
    if (starter == "CHARMANDER"){
        rank = 2;
        move = "WATER PULSE";
        return true;
    }
    if (starter == "BULBASAUR"){
        rank = 4;
        move = "SHOCK WAVE";
        return true;
    }
    return false;
}
//  Evolution stone for Eevee: index in the Celadon Dept. Store 4F list
//  (Poke Doll, Retro Mail, Fire, Thunder, Water, Leaf Stone).
std::pair<int, std::string> EEVEE_STONE(const std::string& starter){
    if (starter == "BULBASAUR")  return {3, "Thunder Stone"};
    if (starter == "SQUIRTLE")   return {2, "Fire Stone"};
    return {4, "Water Stone"};
}

//  Party slot that learns Cut (Squirtle cannot: its helper in slot 2 does).
int CUT_SLOT(const std::string& starter){ return Three{1, 2, 1}.of(starter); }

//  Fly (HM02, the house on Route 16): only Charizard in these teams can
//  learn it, the starter in party slot 1. From then on a trip to a Pokemon
//  Center flies when that is clearly faster (story.py, Builder.fly), and the
//  HMs after it in the TM Case move down one.
const std::vector<std::string> FLY_VARIANTS{"CHARMANDER"};

//  The woman with HM02 walks around (4, 2), one tile each way
//  (MOVEMENT_TYPE_WANDER_AROUND in Route16_House/map.json): talked to at
//  her map.json tile, she was often a tile away, and the turn toward her
//  again stepped onto her tile (14 December 2026, Bulbasaur: "No text box
//  after pressing A"). (3, 2) is one of her tiles, talked to from (2, 2),
//  outside them: A there until she comes by.
static TalkOpt HM02_WOMAN(const std::string& label){
    return {.xy = {3, 2}, .mode = "talk", .label = label + "HM02", .dirs = {"right"}, .patience = 180};
}

//  HM02 from the woman in the Route 16 house (Route16_House_EventScript_Woman),
//  taught to the starter (party slot 1) in place of its weakest move.
Json get_fly(const std::string& label){
    return {
        talk("MAP_ROUTE16_HOUSE", HM02_WOMAN(label)),
        cutscene(1500, 30000, "HM02"),
        setst({{"flags", {"FLAG_GOT_HM02"}}}),
        teach(2, 1, "FLY", "Teach FLY"),
        setst({{"abilities", obj({{"fly", true}})}}),
    };
}

//  The party slot that uses FLY: Charizard (the starter), or ZAPDOS with the
//  other starters (the fifth of Bulbasaur's party, the sixth of
//  Squirtle's: it joins after the team, team_for() in the program).
int FLY_SLOT(const std::string& starter){ return Three{5, 6, 1}.of(starter); }

//  Bulbasaur and Squirtle (no Pokemon of their team learns FLY): after the
//  Sevii Islands the story flies (the Indigo Plateau is out of reach on
//  foot once Victory Road is reset). ZAPDOS, caught in the Power Plant in
//  chapter 11 (level 50), learns it: HM02 from the woman in the Route 16
//  house, FLY in place of DETECT (its moves: THUNDER WAVE, AGILITY, DETECT,
//  DRILL PECK). No catch and no training. HMs in the TM Case: 01, 02, 03,
//  04, 06.
Json get_fly_zapdos(const std::string& starter, const std::string& label){
    return {
        talk("MAP_ROUTE16_HOUSE", HM02_WOMAN(label)),
        cutscene(1500, 30000, "HM02"),
        setst({{"flags", {"FLAG_GOT_HM02"}}}),
        teach(2, FLY_SLOT(starter), "FLY|DETECT", "Teach FLY to ZAPDOS"),
        setst({{"abilities", obj({{"fly", true}})}, {"fly_slot", FLY_SLOT(starter)}}),
    };
}

//  Fly to a town (HEAL_LOCATION_*): where the Fly map has it now; else walk
//  there. force: also from that town itself.
Json fly(const std::string& heal_location, const std::string& label, bool force){
    Json s = obj({{"fly", heal_location}, {"label", label.empty() ? "Fly" : label}});
    if (force){
        s["force"] = true;
    }
    return s;
}



}
}
}
