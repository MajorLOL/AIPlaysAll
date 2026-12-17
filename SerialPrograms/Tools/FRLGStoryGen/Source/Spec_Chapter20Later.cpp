/*  FRLG Story Generator: the story, chapter 20 (the POKeDEX collection):
 *  evolving (levels, the Elite Four for experience, friendship), eggs, the
 *  Day Care, vitamins, the legendary Pokemon of the tickets, UNOWN, PORYGON
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  All EXPERIMENTAL in story_spec.py; its long comments tell the why of
 *  each number.
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  ---------------------------------------------------------------- evolving by level
//  One Pokemon of the PC each segment, trained at Victory Road (RAISE).
static const int LEVEL_SEGMENTS = 19;
//  The Indigo Plateau's PC is at (17, 9), used from the tile below it.
static Json INDIGO_PC_TILE(){ return {17, 9}; }

static Json to_the_indigo_pc(const std::string& label){
    return talk(PC("INDIGO"), {.xy = INDIGO_PC_TILE(), .mode = "plain", .label = label, .dirs = {"up"}});
}

//  Victory Road as it is reset for the League training, and the
//  COOLTRAINER M of the Indigo Plateau's Pokemon Center, who is there after
//  the Hall of Fame (FLAG_HIDE_POSTGAME_GOSSIPERS cleared).
static Json LEVEL_STATE(){
    Json state = VICTORY_ROAD_RESET();
    state["clear_flags"] = state["clear_flags"] + L("FLAG_HIDE_POSTGAME_GOSSIPERS");
    return state;
}

static Json raise_at_victory_road(const std::string& seg_id){
    return grind("MAP_VICTORY_ROAD_2F", rect(39, 10, 46, 11), PC("INDIGO"), 0, seg_id + "_Raise", {.raise = true});
}

static Json level_segment(const std::string& seg_id){
    Json steps = L(
        fly("HEAL_LOCATION_INDIGO_PLATEAU", seg_id + "_Fly", true),
        to_the_indigo_pc("ToThePC"),
        obj({{"level_trip", obj({{"steps", L(
            raise_at_victory_road(seg_id),
            to_the_indigo_pc(seg_id + "_BackToThePC")
        )}, {"in_label", "Into the box"}})}, {"label", "Out of the box"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true}, {"state", LEVEL_STATE()},
        {"title", "POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)"},
        {"steps", L(obj({{"unless_no_levels", obj({{"steps", steps}})}, {"label", "Anything to evolve by a level?"}}))},
    });
}


//  ---------------------------------------------------------------- the Elite Four for experience
//  A Pokemon of the PC with a lot of experience to go rides through the
//  League in the party's sixth place with the EXP. SHARE on it.
static const int EXP_ROUNDS = 10;
static const int EXP_ROUNDS_LATE = 12;
static const int EXP_ROUNDS_DAYCARE = 6;

static Json exp_segment(const std::string& seg_id){
    Json trip = L(
        //  The nurse first: a loss of a room starts over after her.
        heal(PC("INDIGO"), seg_id + "_ToNurse")
    ) + league_kit() + L(save(), team()) + league_room_steps(true) + L(
        go("MAP_POKEMON_LEAGUE_CHAMPIONS_ROOM", {{6, 19}}, "ToChampion"),
        cutscene(6000, 60000, "Champion intro"),
        battle("Champion (rival)", 60000),
        obj({{"hall_of_fame", 600000}, {"label", "Oak, Hall of Fame, credits"}}),
        setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 2}})}})
    ) + oak_rating("Oak: the Elite Four for experience") + L(
        save(),
        fly("HEAL_LOCATION_INDIGO_PLATEAU", seg_id + "_FlyBack", true),
        //  To the nurse first, then the PC: a round the team cannot win is
        //  given up from where a loss puts the player (in front of the
        //  nurse): the program goes on with the walk to the PC, the one
        //  that rode along goes back into its box. After the Sevii Islands
        //  (FLAG_SYS_CAN_LINK_WITH_RS) the Elite Four fight with their
        //  rematch teams, some 12 levels higher (TRAINER_ELITE_FOUR_BRUNO_2:
        //  two STEELIX at 65 and 66, MACHAMP at 68): 17 rounds lost in a
        //  row on 17 December 2026, the run stopped.
        heal(PC("INDIGO"), seg_id + "_BackToNurse"),
        to_the_indigo_pc(seg_id + "_BackToThePC")
    );
    Json steps = L(
        fly("HEAL_LOCATION_INDIGO_PLATEAU", seg_id + "_Fly", true),
        to_the_indigo_pc("ToThePC"),
        obj({{"level_trip", obj({{"exp", true}, {"steps", trip}, {"in_label", "Into the box"}})}, {"label", "Out of the box"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    Json state = obj({
        {"clear_flags", L("FLAG_HIDE_POSTGAME_GOSSIPERS") + LEAGUE_FLAGS()},
        {"vars", obj({{"VAR_MAP_SCENE_POKEMON_LEAGUE", 0}})},
    });
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true}, {"state", state},
        {"title", "POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along "
                  "with the EXP. SHARE)"},
        {"steps", L(obj({{"unless_no_levels", obj({{"steps", steps}, {"exp", true}})},
                         {"label", "Anything to evolve by a level with a lot of experience to go?"}}))},
    });
}


//  ---------------------------------------------------------------- evolving by friendship
//  Walk (PACE along the plaza's row 9), then train one level.
static const int FRIEND_SEGMENTS = 8;

static Json PACE_TILES(){
    Json out = Json::array();
    for (int x = 7; x < 16; x++){
        out.push_back({x, 9});
    }
    return out;
}

static Json friend_segment(const std::string& seg_id){
    Json steps = L(
        fly("HEAL_LOCATION_INDIGO_PLATEAU", seg_id + "_Fly", true),
        to_the_indigo_pc("ToThePC"),
        obj({{"level_trip", obj({{"friendship", true}, {"steps", L(
            obj({{"oscillate", obj({{"map", "MAP_INDIGO_PLATEAU_EXTERIOR"}, {"tiles", PACE_TILES()}, {"pace", true}})},
                 {"label", seg_id + "_Pace"}}),
            raise_at_victory_road(seg_id),
            to_the_indigo_pc(seg_id + "_BackToThePC")
        )}, {"in_label", "Into the box"}})}, {"label", "Out of the box"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true}, {"state", LEVEL_STATE()},
        {"title", "POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)"},
        {"steps", L(obj({{"unless_no_levels", obj({{"steps", steps}, {"friendship", true}})},
                         {"label", "Anything to evolve by friendship?"}}))},
    });
}


//  ---------------------------------------------------------------- eggs
//  The TOGEPI egg of the Gentleman in the Water Labyrinth, hatched on the
//  Indigo Plateau's plaza.
static const int TOGEPI_CYCLES = 10;
static const int FRIEND_AFTER_EGGS = 3;

static Json togepi_egg_segment(const std::string& seg_id){
    Json steps = L(
        fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_Fly", true),
        to_the_pc(PC("VERMILION"), "ToThePC"),
        obj({{"egg_room", true}, {"label", "Room for the egg"}})
    ) + seagallop_to_one_island("");
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 0, "MAP_FIVE_ISLAND_HARBOR", "FerryToFiveIsland");
    //  EGG_GENTLEMAN
    steps += L(talk("MAP_FIVE_ISLAND_WATER_LABYRINTH", {.xy = {14, 11}, .mode = "talk", .label = "EggGentleman"}));
    steps += ferry_to_vermilion("MAP_FIVE_ISLAND_HARBOR", "FerryToVermilion");
    steps += L(
        fly("HEAL_LOCATION_INDIGO_PLATEAU", seg_id + "_FlyToTheHatch", true),
        obj({{"oscillate", obj({{"map", "MAP_INDIGO_PLATEAU_EXTERIOR"}, {"tiles", PACE_TILES()},
                                {"hatch", obj({{"species", "togepi"}, {"cycles", TOGEPI_CYCLES}})}})},
             {"label", seg_id + "_Hatch"}}),
        to_the_indigo_pc("BackToThePC"),
        obj({{"egg_back", true}, {"label", "The hatched TOGEPI into the box"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", false}, {"state", LEVEL_STATE()},
        {"title", "POKeDEX collection: the TOGEPI egg of Five Island (hatched on the Indigo Plateau's plaza)"},
        {"steps", L(obj({{"unless_owned", obj({{"species", "togepi"}, {"count", 1}, {"steps", steps}, {"segment", true}})},
                         {"label", "TOGEPI in the table?"}}))},
    });
}


//  ---------------------------------------------------------------- the Day Care
//  Bred at the Day Care of Four Island with a DITTO of the boxes and one
//  Pokemon of the baby's family; one segment, one egg.
static const int DAYCARE_ROUNDS = 24;
static const int DAYCARE_ROUND_STEPS = 270;
static const std::string DAYCARE_WOMAN = "MAP_FOUR_ISLAND_POKEMON_DAY_CARE";

static Json DAYCARE_LINE(){
    Json out = Json::array();
    for (int x = 9; x < 29; x++){
        out.push_back({x, 15});
    }
    return out;
}

//  The tile the man stands on when an egg is waiting
//  (FourIsland_EventScript_TrySetDayCareManPos).
static Json daycare_man(const std::string& mode, const std::string& label){
    return obj({{"daycare_man", obj({{"map", "MAP_FOUR_ISLAND"}, {"xy", {16, 14}}, {"mode", mode}})}, {"label", label}});
}

struct Baby{
    const char* name;
    const char* baby;
    int cycles;
    int count;
};
//  eggCycles of the babies (species_info.h): the egg hatches after
//  (cycles + 1) * 255 steps.
static const Baby DAYCARE_BABIES[] = {
    {"PICHU", "pichu", 10, 1},
    {"CLEFFA", "cleffa", 10, 1},
    {"IGGLYBUFF", "igglybuff", 10, 1},
    {"TOGEPI", "togepi", 10, 2},
    {"SMOOCHUM", "smoochum", 25, 1},
    {"ELEKID", "elekid", 25, 1},
    {"TYROGUE", "tyrogue", 25, 1},
    {"TYROGUE", "tyrogue", 25, 2},
    {"TYROGUE", "tyrogue", 25, 3},
    //  The second KABUTO (the DOME FOSSIL's line).
    {"KABUTO", "kabuto", 30, 2},
    //  Three EEVEE for the table's four.
    {"EEVEE", "eevee", 35, 2},
    {"EEVEE", "eevee", 35, 3},
    {"EEVEE", "eevee", 35, 4},
};
static const int DAYCARE_BABY_COUNT = sizeof(DAYCARE_BABIES) / sizeof(DAYCARE_BABIES[0]);

static Json daycare_round(const std::string& seg_id, int k){
    return L(
        obj({{"oscillate", obj({{"map", "MAP_FOUR_ISLAND"}, {"tiles", DAYCARE_LINE()}, {"max_len", 24},
                                {"daycare", obj({{"steps", DAYCARE_ROUND_STEPS}})}})},
             {"label", fmt("%s_Round%d", seg_id.c_str(), k + 1)}}),
        daycare_man("take", fmt("%s_Man%d", seg_id.c_str(), k + 1))
    );
}

//  WYNAUT: the LAX INCENSE of the Lost Cave (Room 11, an item ball at (5, 5)).
static const std::string LAX_INCENSE_WORDS = "aroma|reduces";
static const std::string LAX_INCENSE_FLAG = "FLAG_HIDE_FIVE_ISLAND_LOST_CAVE_ROOM11_LAX_INCENSE";
static const std::string LOST_CAVE_ROOM11 = "MAP_FIVE_ISLAND_LOST_CAVE_ROOM11";

static Json lax_incense_way(const std::string& label){
    Json steps = L(heal(PC("VERMILION"), label + "_ToNurse")) + seagallop_to_one_island(label + "_");
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 0, "MAP_FIVE_ISLAND_HARBOR", label + "_FerryToFiveIsland");
    steps += L(heal(FIVE_PC, label + "_HarborToNurse"));
    steps += to_resort(label);
    steps += L(go(LOST_CAVE_ROOM11, {{5, 4}}, label + "_ToRoom11"));
    steps += candy(LOST_CAVE_ROOM11, {5, 5}, LAX_INCENSE_FLAG, label + "_PickUp");
    steps += from_resort(label + "_Back");
    steps += L(heal(FIVE_PC, label + "_BackToNurse"));
    steps += ferry_to_vermilion("MAP_FIVE_ISLAND_HARBOR", label + "_FerryToVermilion");
    steps += L(fly("HEAL_LOCATION_VERMILION_CITY", label + "_Fly", true));
    return steps;
}

struct DaycareOpt{
    std::string held = "";
    std::string owned_species = "";     //  "" = the baby, count
    int owned_count = 0;
    int boxes_have = 0;
    std::string fossil = "";
};

static Json daycare_segment(const std::string& seg_id, const std::string& name, const std::string& baby,
                            int cycles, int count, const DaycareOpt& o = {}){
    const std::string owned_species = o.owned_species.empty() ? baby : o.owned_species;
    const int owned_count = o.owned_species.empty() ? count : o.owned_count;
    Json rounds = Json::array();
    for (int k = 0; k < DAYCARE_ROUNDS; k++){
        rounds += daycare_round(seg_id, k);
    }
    Json trip = Json::array();
    if (!o.held.empty()){
        trip += L(give_item(o.held, 0, "GiveTheIncense"));
    }
    trip += seagallop_to_one_island("");
    trip += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 3, -1, "MAP_FOUR_ISLAND_HARBOR", "FerryToFourIsland");
    trip += L(
        talk(DAYCARE_WOMAN, {.xy = {2, 2}, .mode = "plain", .label = "ToTheWoman", .dirs = {"up"}, .counter = true}),
        obj({{"daycare_give", true}, {"label", "The parents to the Day Care"}}),
        obj({{"daycare_wait", obj({{"steps", rounds}})}, {"label", "Waiting for the egg"}}),
        obj({{"oscillate", obj({{"map", "MAP_FOUR_ISLAND"}, {"tiles", DAYCARE_LINE()}, {"max_len", 24},
                                {"hatch", obj({{"species", baby}, {"cycles", cycles}})}})},
             {"label", seg_id + "_Hatch"}}),
        to_the_pc(FOUR_PC, "ToThePCOfFourIsland"),
        obj({{"daycare_store", true}, {"label", "The baby into a box"}}),
        daycare_man("reject", seg_id + "_NoSecondEgg"),
        talk(DAYCARE_WOMAN, {.xy = {2, 2}, .mode = "plain", .label = "BackToTheWoman", .dirs = {"up"}, .counter = true}),
        obj({{"daycare_take", true}, {"label", "The parents back from the Day Care"}}),
        go("MAP_FOUR_ISLAND_HARBOR", {{8, 5}}, "ToTheHarbor")
    );
    trip += ferry_to_vermilion("MAP_FOUR_ISLAND_HARBOR", "FerryToVermilion");
    trip += L(to_the_pc(PC("VERMILION"), "BackToThePC"));
    Json steps = L(fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_Fly", true));
    if (!o.held.empty()){
        steps += L(obj({{"unless_item", obj({{"words", o.held}, {"pocket", 0}, {"steps", lax_incense_way(seg_id + "_LaxIncense")}})},
                        {"label", "LAX INCENSE in the bag?"}}));
    }
    steps += L(
        to_the_pc(PC("VERMILION"), "ToThePC"),
        obj({{"daycare_trip", obj({{"baby", baby}, {"steps", trip}, {"skip_if_boxes_have", o.boxes_have}})},
             {"label", "Parents out of the boxes"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    Json u = obj({{"species", owned_species}, {"count", owned_count}, {"steps", steps}, {"segment", true}});
    if (!o.fossil.empty()){
        u["fossil"] = o.fossil;
    }
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: " + name + " bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)"},
        {"steps", L(obj({{"unless_owned", u}, {"label", upper(owned_species) + " in the table?"}}))},
    });
}


//  ---------------------------------------------------------------- vitamins for HITMONTOP
//  PROTEINs and IRONs from the Celadon Department Store's fifth floor, with
//  Lady Gillian's prize money.
static const int PROTEIN_INDEX = 1;
static const int IRON_INDEX = 2;
static const int VITAMIN_QUANTITY = 9;
static const int VITAMIN_VISITS = 2;
static const std::string PROTEIN_WORDS = "base attack|base atta";

static Json vitamins_segment(const std::string& seg_id){
    const std::string clerk_map = "MAP_CELADON_CITY_DEPARTMENT_STORE_5F";
    const Json clerk_xy = {1, 6};
    Json to_buy = gillian_trip(seg_id + "_FlyMoney", VITAMIN_VISITS);
    to_buy += L(fly("HEAL_LOCATION_CELADON_CITY", seg_id + "_FlyToCeladon", true));
    to_buy += buy(clerk_map, clerk_xy, PROTEIN_INDEX, VITAMIN_QUANTITY, "BuyProtein");
    to_buy += buy(clerk_map, clerk_xy, IRON_INDEX, VITAMIN_QUANTITY, "BuyIron");
    to_buy += L(obj({{"outside", true}, {"label", seg_id + "_OutStore"}}),
                fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_FlyBack", true));
    Json steps = L(
        fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_Fly", true),
        obj({{"unless_item", obj({{"words", PROTEIN_WORDS}, {"pocket", 0}, {"steps", to_buy}})}, {"label", "PROTEIN in the bag?"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: vitamins for a HITMONTOP (Lady Gillian's prize money, the Celadon Department Store)"},
        {"steps", L(obj({{"unless_owned", obj({{"species", "hitmontop"}, {"count", 1}, {"steps", steps}, {"segment", true}})},
                         {"label", "Hitmontop in the table?"}}))},
    });
}


//  ---------------------------------------------------------------- the legendary Pokemon of the tickets
//  The money (gillian_trip), MAX POTIONs at the Indigo Plateau, ULTRA BALLs
//  in Fuchsia City, then the Seagallop's tickets menu.
static const int LEGEND_MAX_POTIONS = 3;

static Json ultra_balls_trip(const std::string& seg_id, int max_potions = LEGEND_MAX_POTIONS){
    Json steps = gillian_trip(seg_id + "_Fly");
    if (max_potions > 0){
        steps += L(fly("HEAL_LOCATION_INDIGO_PLATEAU", seg_id + "_FlyToIndigo", true),
                   heal(PC("INDIGO"), seg_id + "_ToIndigoPC"));
        steps += buy(PC("INDIGO"), {0, 7}, 3, max_potions, "BuyMaxPotionsForTheLegend", {.kind = "restore", .up_to = true});
    }
    steps += L(fly("HEAL_LOCATION_FUCHSIA_CITY", seg_id + "_FlyToFuchsia", true),
               heal(PC("FUCHSIA"), seg_id + "_ToFuchsiaPC"));
    steps += buy("MAP_FUCHSIA_CITY_MART", {2, 3}, 0, 0, "BuyUltraBalls");
    steps += L(fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_FlyBack", true),
               heal(PC("VERMILION"), seg_id + "_ToVermilionPC"),
               save());
    return steps;
}

//  there: the steps from the island's harbor to the legendary Pokemon and
//  its catch (legendary()).
static Json legend_segment(const std::string& seg_id, const std::string& name, const std::string& slug, int ticket_row,
                           const std::string& harbor, const Json& there, const std::string& title_text){
    Json steps = ultra_balls_trip(seg_id) + L(
        go("MAP_VERMILION_CITY", {{23, 33}}, "ToTheSeagallop", {.trigger = true}),
        obj({{"seagallop", 100 + ticket_row}, {"label", "SeagallopTo" + name}}),
        cutscene(8000, 90000, "Ferry"),
        pos(harbor, 8, 5)
    ) + there + sevii_ferry_home(harbor, seg_id + "_FerryHome") + L(
        heal(PC("VERMILION"), seg_id + "_BackToVermilionPC"),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", false},
        {"title", "POKeDEX collection: " + title_text},
        {"steps", L(obj({{"unless_owned", obj({{"species", slug}, {"count", 1}, {"steps", steps}, {"segment", true}})},
                         {"label", name + " in the table?"}}))},
    });
}

//  DEOXYS (Birth Island): the triangle moves every time A is pressed in
//  front of it (DoDeoxysTriangleInteraction); the next press must come
//  within a number of steps. The tiles: a search over the island's floor.
static const std::string DEOXYS_STONE = "MAP_BIRTH_ISLAND_EXTERIOR";

static Json deoxys_puzzle(){
    struct Walk{
        std::vector<std::pair<int, int>> tiles;
        const char* face;
    };
    static const Walk WALKS[] = {
        {{{14, 13}, {13, 13}, {12, 13}, {11, 13}}, "down"},
        {{{12, 13}, {13, 13}, {14, 13}, {15, 13}, {15, 12}, {15, 11}, {15, 10}, {15, 9}}, "up"},
        {{{16, 9}, {17, 9}, {18, 9}, {19, 9}, {19, 10}, {19, 11}, {19, 12}, {19, 13}}, "down"},
        {{{18, 13}, {17, 13}, {16, 13}, {15, 13}, {14, 13}, {13, 13}, {13, 12}, {13, 11}}, "left"},
        {{{14, 11}, {15, 11}, {16, 11}, {17, 11}}, "right"},
        {{{16, 11}, {15, 11}, {15, 12}, {15, 13}}, "down"},
        {{{14, 13}, {13, 13}, {12, 13}, {12, 14}}, "left"},
        {{{13, 14}, {14, 14}, {15, 14}, {16, 14}, {17, 14}, {18, 14}}, "right"},
        {{{17, 14}, {16, 14}, {15, 14}}, "down"},
        {{{15, 13}, {15, 12}, {15, 11}}, "up"},
    };
    const int count = sizeof(WALKS) / sizeof(WALKS[0]);
    Json steps = L(talk(DEOXYS_STONE, {.xy = {15, 12}, .mode = "plain", .label = "ToTheStone", .dirs = {"up"}}),
                   save(),
                   press("A", 1, 2500, "StonePress1"));
    for (int k = 0; k < count; k++){
        Json tiles = Json::array();
        for (const auto& t : WALKS[k].tiles){
            tiles.push_back({t.first, t.second});
        }
        steps += L(obj({{"walk_exact", obj({{"map", DEOXYS_STONE}, {"tiles", tiles}, {"face", WALKS[k].face}})},
                        {"label", fmt("StoneWalk%d", k + 2)}}),
                   press("A", 1, k < count - 1 ? 2500 : 1500, fmt("StonePress%d", k + 2)));
    }
    return steps;
}


//  ---------------------------------------------------------------- UNOWN (Tanoby Ruins)
//  The Tanoby Key's seven boulders onto its seven switches, then the
//  Monean Chamber.
static const std::string TANOBY_KEY = "MAP_SEVEN_ISLAND_SEVAULT_CANYON_TANOBY_KEY";
static const std::string MONEAN_CHAMBER = "MAP_SEVEN_ISLAND_TANOBY_RUINS_MONEAN_CHAMBER";
static const int SWITCH_WAIT_MS = 3500;

static Json tanoby_key_puzzle(){
    static const int SWITCHES[][2] = {{7, 2}, {10, 4}, {4, 4}, {5, 6}, {9, 6}, {5, 8}, {9, 8}};
    Json steps = Json::array();
    int k = 0;
    for (const auto& xy : SWITCHES){
        steps.push_back(obj({{"boulder", obj({{"target", {xy[0], xy[1]}}, {"wait_on_button", SWITCH_WAIT_MS}})},
                             {"label", fmt("TanobyKey%d", k + 1)}}));
        k++;
    }
    //  The seventh switch: two more shakes, the sound, the message. B closes it.
    steps += L(press("B", 1, 6000, "TanobyKeyRumble"),
               press("B", 1, 1500, "TanobyKeyRumbleClose"),
               press("B", 1, 1500, "TanobyKeyRumbleClose2"),
               setst({{"flags", {"FLAG_SYS_UNLOCKED_TANOBY_RUINS"}}}));
    return steps;
}

static Json unown_segment(const std::string& seg_id){
    Json steps = L(fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_Fly", true),
                   heal(PC("VERMILION"), seg_id + "_ToVermilionPC")) + seagallop_to_one_island("");
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 2, "MAP_SEVEN_ISLAND_HARBOR", "FerryToSevenIsland");
    steps += L(heal(SEVEN_PC, "HarborToSevenIslandNurse"), save(),
               go(TANOBY_KEY, {{7, 12}}, "ToTanobyKey"));
    steps += tanoby_key_puzzle();
    steps += L(collect(MONEAN_CHAMBER, WHOLE(), "CollectMoneanChamber"),
               heal(SEVEN_PC, "MoneanChamberToNurse"), save(),
               go("MAP_SEVEN_ISLAND_HARBOR", {{8, 5}}, "ToHarbor"));
    steps += sevii_ferry_home("MAP_SEVEN_ISLAND_HARBOR", seg_id + "_FerryHome");
    steps += L(heal(PC("VERMILION"), seg_id + "_BackToVermilionPC"),
               obj({{"outside", true}, {"label", seg_id + "_Out"}}),
               save());
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: Unown in the Monean Chamber (the Tanoby Key's seven boulders)"},
        {"steps", L(obj({{"unless_owned", obj({{"species", "unown"}, {"count", 1}, {"steps", steps}, {"segment", true}})},
                         {"label", "Unown in the table?"}}))},
    });
}


//  ---------------------------------------------------------------- PORYGON (the Celadon Game Corner)
//  9999 COINS: the packs of the coins' clerk (read from her window) and the
//  slot machine for what the packs cannot make.
static const int PORYGON_TRIPS = 3;
static const int PORYGON_LAST_ROUND = 4;
static const int COINS_500 = 19;
static const int COINS_50 = 9;
static const int COINS_SETTLE_ROUNDS = 6;
static const int PORYGON_ROUNDS = 14;
static const int PORYGON_GAMES = 30;
static const std::string CELADON_RESTAURANT = "MAP_CELADON_CITY_RESTAURANT";
static const std::string CELADON_GAME_CORNER = "MAP_CELADON_CITY_GAME_CORNER";
static const std::string CELADON_PRIZE_ROOM = "MAP_CELADON_CITY_GAME_CORNER_PRIZE_ROOM";

static Json porygon_segment(const std::string& seg_id){
    const Json COIN_CASE_MAN = {1, 2};
    const Json COINS_CLERK = {6, 2};
    const Json SLOT_MACHINE = {6, 6};
    const Json PRIZE_CLERK = {4, 2};
    Json steps = Json::array();
    for (int k = 0; k < PORYGON_TRIPS; k++){
        const bool last = k == PORYGON_TRIPS - 1;
        steps += gillian_trip(seg_id + "_Fly" + (k == 0 ? std::string() : std::to_string(k + 1)), 1,
                              last ? std::vector<int>{PORYGON_LAST_ROUND} : std::vector<int>{4, 5});
    }
    steps += L(fly("HEAL_LOCATION_CELADON_CITY", seg_id + "_FlyToCeladon", true),
               talk(CELADON_RESTAURANT, {.xy = COIN_CASE_MAN, .mode = "talk", .label = "CoinCaseMan"}),
               setst({{"flags", {"FLAG_GOT_COIN_CASE"}}}),
               talk(CELADON_GAME_CORNER, {.xy = COINS_CLERK, .mode = "plain", .label = "ToTheCoinsClerk", .counter = true}),
               coins("buy", "BuyFirstPack", 0, 1),
               //  A save with the first pack bought (50 COINS in the case).
               save());
    for (int k = 0; k < COINS_SETTLE_ROUNDS; k++){
        steps += L(talk(CELADON_GAME_CORNER, {.xy = COINS_CLERK, .mode = "plain", .label = fmt("ToTheCoinsClerkLook%d", k + 1), .counter = true}),
                   coins("look", fmt("LookAtTheCoins%d", k + 1)),
                   talk(CELADON_GAME_CORNER, {.xy = SLOT_MACHINE, .mode = "plain", .label = fmt("ToTheSlotMachineSettle%d", k + 1)}),
                   coins("settle", fmt("SlotMachineOneCoin%d", k + 1)));
    }
    //  And one with the COINS at 49 modulo 50: the 28 packs are bought from here.
    steps += L(save(),
               talk(CELADON_GAME_CORNER, {.xy = COINS_CLERK, .mode = "plain", .label = "BackToTheCoinsClerk", .counter = true}),
               coins("buy", "BuyCoins", COINS_500, COINS_50),
               heal(PC("CELADON"), "CoinsToCeladonNurse"), save(),
               talk(CELADON_PRIZE_ROOM, {.xy = PRIZE_CLERK, .mode = "plain", .label = "ToThePrizeClerk", .counter = true}),
               coins("prize", "PorygonPrizeFirst", 0, 0, "porygon"));
    Json games = L(talk(CELADON_GAME_CORNER, {.xy = SLOT_MACHINE, .mode = "plain", .label = "ToTheSlotMachine"}),
                   coins("play", "SlotMachine", PORYGON_GAMES),
                   save(),
                   talk(CELADON_PRIZE_ROOM, {.xy = PRIZE_CLERK, .mode = "plain", .label = "BackToThePrizeClerk", .counter = true}),
                   coins("prize", "PorygonPrize", 0, 0, "porygon"));
    for (int k = 0; k < PORYGON_ROUNDS; k++){
        steps.push_back(obj({{"unless_owned", obj({{"species", "porygon"}, {"count", 1}, {"steps", games}})},
                             {"label", fmt("Porygon in the table (round %d)?", k + 1)}}));
    }
    steps += L(heal(PC("CELADON"), seg_id + "_ToCeladonNurse"),
               obj({{"outside", true}, {"label", seg_id + "_Out"}}),
               save());
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: PORYGON for 9999 COINS (the Game Corner's slot machines)"},
        {"steps", L(obj({{"unless_owned", obj({{"species", "porygon"}, {"count", 1}, {"steps", steps}, {"segment", true}})},
                         {"label", "Porygon in the table?"}}))},
    });
}


Json CHAPTER20_LATER(){
    Json out = Json::array();
    for (int k = 0; k < EXP_ROUNDS; k++){
        out.push_back(exp_segment(fmt("C20_EXP_%02d_ELITE_FOUR", k + 1)));
    }
    for (int k = 0; k < LEVEL_SEGMENTS; k++){
        out.push_back(level_segment(fmt("C20_%d_LEVEL_%02d", 35 + k, k + 1)));
    }
    for (int k = 0; k < EXP_ROUNDS_LATE; k++){
        out.push_back(exp_segment(fmt("C20_EXP_%02d_ELITE_FOUR", EXP_ROUNDS + k + 1)));
    }
    for (int k = 0; k < FRIEND_SEGMENTS; k++){
        out.push_back(friend_segment(fmt("C20_%d_FRIEND_%02d", 35 + LEVEL_SEGMENTS + k, k + 1)));
    }
    out.push_back(togepi_egg_segment("C20_62_TOGEPI_EGG"));
    for (int k = 0; k < FRIEND_AFTER_EGGS; k++){
        out.push_back(friend_segment(fmt("C20_%d_FRIEND_%02d", 63 + k, FRIEND_SEGMENTS + k + 1)));
    }
    //  The Day Care. The second KABUTO is bred only after the DOME FOSSIL;
    //  after the HELIX FOSSIL the second OMANYTE instead (its own segment,
    //  right after KABUTO's).
    for (int k = 0; k < DAYCARE_BABY_COUNT; k++){
        const Baby& b = DAYCARE_BABIES[k];
        const std::string name = b.name;
        const bool kabuto = name == "KABUTO";
        out.push_back(daycare_segment(fmt("C20_%d_DAYCARE_%02d_%s", 66 + k, k + 1, b.name), name, b.baby, b.cycles, b.count,
                                      {.fossil = kabuto ? "DOME" : ""}));
        if (kabuto){
            out.push_back(daycare_segment(fmt("C20_%d_DAYCARE_%02d_OMANYTE", 66 + k, k + 1), "OMANYTE", "omanyte", 30, 2,
                                          {.fossil = "HELIX"}));
        }
    }
    //  WYNAUT (20 cycles), the egg of a WOBBUFFET and a DITTO with the LAX INCENSE.
    out.push_back(daycare_segment(fmt("C20_%d_DAYCARE_%02d_WYNAUT", 66 + DAYCARE_BABY_COUNT, DAYCARE_BABY_COUNT + 1),
                                  "WYNAUT", "wynaut", 20, 1, {.held = LAX_INCENSE_WORDS}));
    out.push_back(vitamins_segment("C20_79B_VITAMINS"));
    //  A fourth TYROGUE, for the HITMONTOP that is still missing.
    out.push_back(daycare_segment("C20_79C_DAYCARE_15_TYROGUE", "TYROGUE (for the HITMONTOP)", "tyrogue", 25, 1,
                                  {.owned_species = "hitmontop", .owned_count = 1, .boxes_have = 1}));
    //  What the Day Care hatched, by level; the Elite Four for experience;
    //  the stones again.
    static const int AFTER_DAYCARE_LEVELS = 10;
    for (int k = 0; k < AFTER_DAYCARE_LEVELS; k++){
        out.push_back(level_segment(fmt("C20_%d_LEVEL_%02d", 75 + k, LEVEL_SEGMENTS + k + 1)));
    }
    for (int k = 0; k < EXP_ROUNDS_DAYCARE; k++){
        out.push_back(exp_segment(fmt("C20_EXP_%02d_ELITE_FOUR", EXP_ROUNDS + EXP_ROUNDS_LATE + k + 1)));
    }
    out.push_back(stones_segment("C20_85_STONES_2"));
    //  The legendary Pokemon of the tickets.
    out += L(
        legend_segment(
            "C20_86_HO_OH", "Ho-Oh", "ho-oh", 1, "MAP_NAVEL_ROCK_HARBOR",
            L(go("MAP_NAVEL_ROCK_SUMMIT", {{9, 13}}, "ToHoOh"), save()) +
            legendary("MAP_NAVEL_ROCK_SUMMIT", nullptr, {"FLAG_FOUGHT_HO_OH", "FLAG_HIDE_HO_OH"}, "Ho-Oh",
                      {.weaken = true, .trigger = {9, 12}}),
            "Ho-Oh on the summit of Navel Rock (the Mystic Ticket; Gillian's prize money, Ultra Balls)"),
        legend_segment(
            "C20_87_LUGIA", "Lugia", "lugia", 1, "MAP_NAVEL_ROCK_HARBOR",
            L(go("MAP_NAVEL_ROCK_BASE", {{10, 16}}, "ToLugia"), save()) +
            legendary("MAP_NAVEL_ROCK_BASE", {10, 15}, {"FLAG_FOUGHT_LUGIA", "FLAG_HIDE_LUGIA"}, "Lugia",
                      {.weaken = true, .no_text = true}),
            "Lugia at the base of Navel Rock (the Mystic Ticket; Gillian's prize money, Ultra Balls)"),
        legend_segment(
            "C20_88_DEOXYS", "Deoxys", "deoxys", 2, "MAP_BIRTH_ISLAND_HARBOR",
            legendary(DEOXYS_STONE, nullptr, {"FLAG_FOUGHT_DEOXYS", "FLAG_HIDE_DEOXYS", "FLAG_HIDE_BIRTH_ISLAND_METEORITE"},
                      "Deoxys", {.weaken = false, .start = deoxys_puzzle()}),
            "Deoxys on Birth Island (the Aurora Ticket; the triangle; Gillian's prize money, Ultra Balls)"),
        unown_segment("C20_89_UNOWN"),
        porygon_segment("C20_90_PORYGON")
    );
    return out;
}

Json CHAPTER20(){
    return CHAPTER20_TOWNS() + CHAPTER20_LATER();
}



}
}
}
