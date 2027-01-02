/*  FRLG Story Generator: the story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of the former Python generator's story_spec.py:
 *  the main story as a list of segments, each a list of steps. The steps are
 *  JSON values built in the same shape (and the same key order) as the
 *  Python dicts, so check-spec can hold the two side by side, and the story
 *  builder reads them as story.py does.
 *
 *  Every position, flag, var and trigger comes from the event scripts in
 *  pret/pokefirered (data/maps/<Map>/scripts.inc and map.json). Comments
 *  name the script that does the thing.
 *
 *  The helpers below take the Python helpers' keyword arguments as a struct:
 *  talk("MAP_X", {.obj = "LOCALID_MOM", .mode = "talk", .label = "MomHeal"}).
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Spec_H
#define PokemonAutomation_FRLGStoryGen_Spec_H

#include <cstdarg>
#include <string>
#include <utility>
#include <vector>
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  {"segments": [...], "initial_state": {...}}
const Json& story_spec();


//  ----------------------------------------------------------------- Python helpers
//  "..." % (...) of Python.
std::string fmt(const char* format, ...);
std::string upper(const std::string& s);
std::string title(const std::string& s);        //  str.title()
//  A list: L(a, b). Use it for a list of ONE value that is already a Json
//  (a step): {save()} and Json{save()} are a copy for one compiler and a
//  list for another (MSVC / GCC), never use them.
template <typename... T>
Json L(T&&... xs){
    Json out = Json::array();
    (out.push_back(Json(std::forward<T>(xs))), ...);
    return out;
}
//  [f(v) for v in items]
template <typename F>
Json each(const std::vector<std::string>& items, F f){
    Json out = Json::array();
    for (const std::string& v : items){
        out.push_back(f(v));
    }
    return out;
}
//  str.replace(a, b)
std::string replace(std::string s, const std::string& a, const std::string& b);
//  A list of strings.
Json strings(const std::vector<std::string>& items);


//  ----------------------------------------------------------------- step helpers
extern const std::vector<std::string> STARTERS;

struct GoFlags{
    bool trigger = false;
    bool bump = false;
};
Json go(const std::string& map_id, const Json& tiles, const std::string& label = "", GoFlags f = {});

struct TalkOpt{
    std::string obj = "";            //  "" = None
    Json xy = nullptr;                    //  null = None
    std::string mode = "talk";
    std::string label = "";
    Json dirs = nullptr;
    bool counter = false;
    Json alt_xy = nullptr;
    bool given = false;
    int patience = 0;
};
Json talk(const std::string& map_id, const TalkOpt& o);

struct CutOpt{
    Json answer = nullptr;
    int battles = 0;
    bool gift = false;
    //  Hoenn: a script of the scene heals the party.
    bool heals = false;
};
Json cutscene(int min_ms, int max_ms, const std::string& label = "", const CutOpt& o = {});
Json battle(const std::string& label, int timeout = 30000, bool flee = false);
//  setst(vars=..., flags=...): the keywords in their order.
Json setst(std::initializer_list<std::pair<std::string, Json>> kw);
Json pos(const std::string& map_id, int x, int y, const Json& facing = nullptr, bool surfing = false);
Json heal(const std::string& pc_map, const std::string& label = "");
Json save(bool dex = true);
Json only(const Json& variants, const Json& steps);

extern const std::vector<std::string> FOSSILS;
const std::string& FOSSIL_FOR_STARTER(const std::string& starter);
Json fossil_choice(const Json& dome, const Json& helix, const Json& blocked = nullptr, const std::string& label = "Which fossil?");

struct GrindOpt{
    int every = 6;
    Json slot = nullptr;                  //  null = None
    Json line = nullptr;
    bool candies = false;
    bool raise = false;
    int x_level = 0;
    //  With the option "Short story": not at all, or to this level (0: the
    //  same), or without the Rare Candies.
    bool short_skip = false;
    int short_level = 0;
    bool short_no_candies = false;
    //  With ZAPDOS and ARTICUNO in the team (the option that catches them before
    //  the Elite Four): not at all in the whole story, or in the short story, or
    //  to this level (the lead, in both; 0: the same).
    bool birds_skip = false;
    bool birds_skip_short = false;
    int birds_level = 0;
};
Json grind(const std::string& map_id, const Json& tiles, const std::string& pc, int level, const std::string& label, const GrindOpt& o = {});
Json teach(int hm_rank, int party_slot, const std::string& move, const std::string& label = "", int forget = -1);
Json teach_tm(int party_slot, const std::string& move);
Json short_story(const std::vector<std::string>& starters, const Json& steps, const std::string& label, bool birds = false);
Json earn_money(const std::vector<Json>& sets, const std::string& label);
struct BirdOpt{
    Json shop;          //  the balls, from the start's tile and back to it
    int balls = 0;      //  the trip only when so many were bought
    Json trip;          //  to the bird, its catch, and back to the start's tile
    int slot = 0;       //  "after" only when the bird is in this party slot
    Json after;         //  menus only
};
Json early_bird(const std::string& species, const std::string& label, const BirdOpt& o);
Json catch_(const std::string& map_id, const Json& tiles, const Json& species, const std::string& label, int balls = 5);
Json probe(const std::string& map_id, const Json& hub, const Json& targets, const std::string& name, const std::string& label = "");
Json elevator(
    const std::string& map_id, const Json& panel, int from_idx, int to_idx,
    const Json& exit_xy, const std::string& push, const Json& dest, const std::string& label = "Elevator"
);
Json candy(const std::string& map_id, const Json& xy, const std::string& flag, const std::string& label);
Json talk_no(const std::string& map_id, const Json& xy, const std::string& label);

struct BuyOpt{
    std::string item = "";
    std::string kind = "";
    bool up_to = false;
    int wins = 0;
    int keep = 0;
};
Json buy(const std::string& map_id, const Json& clerk_xy, int item_index, int quantity, const std::string& label, const BuyOpt& o = {});
int ROPE_INDEX(const std::string& mart);
int MAX_REPEL_INDEX(const std::string& mart);
Json ropes(const std::string& mart, int count, const std::string& label = "BuyEscapeRopes");
Json max_repels(const std::string& mart, int count, const std::string& label = "BuyMaxRepels");
Json use_item(const std::string& words, int party_slot, const std::string& label, bool if_there = false);
Json give_item(const std::string& words, int party_slot, const std::string& label);
Json team(bool on = true);
Json wait(int ms, const std::string& label = "Wait");
Json puzzle(const std::string& name);
Json coins(const std::string& mode, const std::string& label, int p1 = 0, int p2 = 0, const std::string& species = "");
Json press(const std::string& button, int times = 1, int wait_ms = 800, const std::string& label = "");
Json defeated(const std::string& map_id, std::initializer_list<const char*> keys);


//  ----------------------------------------------------------------- levels and team
//  LEVELS[key][starter], LEVELS_X[key].get(starter, 0)
int LEVELS(const std::string& key, const std::string& starter);
int LEVELS_X(const std::string& key, const std::string& starter);
Json x_items_buy(const std::string& starter);
Json grind_all(const std::string& key, const std::string& map_id, const Json& tiles, const std::string& pc,
               const std::string& label, int every = 5, bool candies = false,
               const std::vector<std::string>& starters = STARTERS);
Json rect(int x0, int y0, int x1, int y1);
const std::string& PC(const std::string& key);
int VOLTORB_SLOT(const std::string& starter);
int EEVEE_SLOT(const std::string& starter);
int LAPRAS_SLOT(const std::string& starter);
//  EEVEE_TM[starter], EEVEE_STONE[starter]: (rank or index, name)
bool EEVEE_TM(const std::string& starter, int& rank, std::string& move);
std::pair<int, std::string> EEVEE_STONE(const std::string& starter);
int CUT_SLOT(const std::string& starter);
extern const std::vector<std::string> FLY_VARIANTS;
Json get_fly(const std::string& label = "Fly");
int FLY_SLOT(const std::string& starter);
Json get_fly_zapdos(const std::string& starter, const std::string& label);
Json fly(const std::string& heal_location, const std::string& label = "", bool force = false);


//  ----------------------------------------------------------------- chapters
Json CHAPTER0();
Json CHAPTER1();
Json CHAPTER2();
Json CHAPTER3();
Json CHAPTER4();
Json CHAPTER5();
Json CHAPTER6();
Json CHAPTER7();
Json CHAPTER8();
bool can_fly(const std::string& starter);
Json CHAPTER9();
Json CHAPTER10();
Json CHAPTER11();
Json CHAPTER12();

//  Shared by the chapters after the Hall of Fame.
Json league_room_steps(bool again = false);
struct LegOpt{
    bool weaken = false;
    bool heal = true;
    bool later = false;
    Json trigger = nullptr;
    Json start = nullptr;
    bool no_text = false;
};
Json legendary(const std::string& map_id, const Json& xy, const Json& flags, const std::string& label, const LegOpt& o = {});
Json heal_after_legendary(const std::string& label);
Json SEAFOAM_HOLES_TILES();
Json seafoam_articuno();
Json ferry(const std::string& harbor_map, int option, const std::string& dest_harbor, const std::string& label);
Json CHAPTER13();
Json CHAPTER14();
Json CHAPTER15();
Json LEAGUE_FLAGS();
Json league_again(
    const std::string& prefix, int chapter, const std::string& why, const Json& first = Json::array(),
    const Json& titles = nullptr
);
Json vermilion_ferry(int option, const std::string& dest_harbor, const std::string& label);
Json sevii_ferry_home(const std::string& harbor_map, const std::string& label);
Json dex_owned(const std::string& starter);
extern const int DEX_NEEDED;
Json dex(const std::string& map_id, const Json& tiles, const Json& species, const std::string& label,
         int idle = 25, int minutes = 30, bool safari = false);
Json safari_game(const std::string& area_map, const Json& tiles, const Json& species, const std::string& label,
                 const Json& catching = nullptr);
Json poke_balls(const std::string& mart, const std::string& label, int keep = 0);
Json WHOLE();
Json CHAPTER16();
Json CHAPTER17();
Json CHAPTER18();
Json CHAPTER19();
Json rainbow_ferry(const std::string& harbor_map, int page0, int page1, const std::string& dest_harbor, const std::string& label);
Json league_kit();
//  The money for it that the Poke Balls leave (before chapters 13 and 15),
//  when there is enough for some of them too (MART_BALLS_BEFORE_KEPT): four
//  REVIVEs (1500) and four MAX POTIONs (2500).
inline constexpr int LEAGUE_MONEY = 4 * (1500 + 2500);
Json oak_rating(const std::string& label);
Json VICTORY_ROAD_RESET();

//  Chapter 20, the POKeDEX collection.
Json CHAPTER20();
Json CHAPTER20_TOWNS();
Json CHAPTER20_LATER();
extern const int COLLECT_IDLE;
extern const int COLLECT_MINUTES;
extern const int COLLECT_VISITS;
extern const std::string ONE_PC;
extern const std::string TWO_PC;
extern const std::string THREE_PC;
extern const std::string FOUR_PC;
extern const std::string FIVE_PC;
extern const std::string SIX_PC;
extern const std::string SEVEN_PC;
Json collect(const std::string& map_id, const Json& tiles, const std::string& label, const Json& species = nullptr, bool safari = false);
Json collect_trip(const std::string& pc_map, const Json& steps, const std::string& label);
Json collect_place(const std::string& pc_map, const std::string& map_id, const Json& tiles, const std::string& label,
                   const Json& species = nullptr, int visits = COLLECT_VISITS);
Json collect_town(const std::string& seg_id, const std::string& title, const std::string& pc_map, const Json& places,
                  const std::string& fly_to, const Json& state = nullptr);
Json seagallop_to_one_island(const std::string& label_prefix);
Json ferry_to_vermilion(const std::string& harbor, const std::string& label);
Json to_resort(const std::string& label);
Json from_resort(const std::string& label);
Json collect_lost_cave();
Json gillian(int wins, const std::string& label);
Json gillian_trip(const std::string& fly_label, int repeats = 1, std::vector<int> rounds = {4, 5});
Json gift_segment(const std::string& seg_id, const std::string& title_text, const std::string& species,
                  const std::string& fly_to, const Json& steps, const std::string& fossil = "");
Json PC_TILE();
Json to_the_pc(const std::string& pc_map, const std::string& label);
Json stones_segment(const std::string& seg_id);



}
}
}
#endif
