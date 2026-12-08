/*  FRLG Story Generator: the story, chapter 20 (the POKeDEX collection):
 *  the towns, fishing, the gifts, the boxes, the stones and the trades
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The POKeDEX collection, after Mewtwo: every place with grass, a cave floor
 *  or the Safari Zone where a species lives that the program's POKeDEX table
 *  still wants. Each place is a round trip from the town's Pokemon Center;
 *  each town a segment of its own that starts with FLY and ends outdoors in
 *  front of the Pokemon Center. The long comments of story_spec.py tell
 *  the why of each number.
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  Three Isle Port: the Dunsparce Tunnel is dug through once the National
//  POKeDEX is on (ThreeIsland_DunsparceTunnel_OnTransition).
static Json DUNSPARCE_TUNNEL_DUG(){
    return obj({{"MAP_THREE_ISLAND_DUNSPARCE_TUNNEL", "LAYOUT_THREE_ISLAND_DUNSPARCE_TUNNEL_DUG_OUT"}});
}

const int COLLECT_IDLE = 30;        //  Battles in a row without a catch: the visit ends.
const int COLLECT_MINUTES = 30;     //  The longest visit.
//  Visits of each place (the later ones skipped when nothing is wanted
//  there any more).
const int COLLECT_VISITS = 2;

static std::string visit_name(const std::string& label, int v){
    return label + (v == 0 ? std::string() : fmt("_Visit%d", v + 1));
}

//  For the POKeDEX table: back and forth there catching what the table
//  still wants (species null: every species of the place, both games).
Json collect(const std::string& map_id, const Json& tiles, const std::string& label, const Json& species, bool safari){
    return obj({
        {"dex", obj({{"map", map_id}, {"tiles", tiles}, {"species", species}, {"idle", COLLECT_IDLE},
                     {"minutes", COLLECT_MINUTES}, {"safari", safari}, {"enough", 0}, {"collect", true}})},
        {"label", label},
    });
}

//  A round trip from the nurse of pc_map, skipped when the table wants
//  none of the species of its places.
Json collect_trip(const std::string& pc_map, const Json& steps, const std::string& label){
    return obj({
        {"unless_collected", obj({{"steps", steps + L(heal(pc_map, label + "_BackToNurse"), save())}})},
        {"label", label + "?"},
    });
}

//  The place's visits: each a round trip from the nurse.
Json collect_place(const std::string& pc_map, const std::string& map_id, const Json& tiles, const std::string& label,
                   const Json& species, int visits){
    Json out = Json::array();
    for (int v = 0; v < visits; v++){
        const std::string name = visit_name(label, v);
        out.push_back(collect_trip(pc_map, L(collect(map_id, tiles, name, species)), name));
    }
    return out;
}

//  A Safari Game in one area.
static Json collect_safari(const std::string& area_map, const std::string& label){
    Json steps = safari_game(area_map, WHOLE(), nullptr, label, collect(area_map, WHOLE(), label, nullptr, true));
    return collect_trip(PC("FUCHSIA"), steps, label);
}

//  steps += place if isinstance(place, list) else [place]
static void add_places(Json& steps, const Json& places){
    for (const Json& place : places.items()){
        if (place.is_array()){
            steps += place;
        }else{
            steps.push_back(place);
        }
    }
}

//  One town: FLY there, the nurse, the places, out of the Pokemon Center.
//  Skipped as a whole when the table wants none of the species of its places.
Json collect_town(const std::string& seg_id, const std::string& title, const std::string& pc_map, const Json& places,
                  const std::string& fly_to, const Json& state){
    Json steps = L(fly(fly_to, seg_id + "_Fly", true));
    steps.push_back(heal(pc_map, seg_id + "_ToNurse"));
    add_places(steps, places);
    Json out = obj({{"outside", true}, {"label", seg_id + "_Out"}});
    Json body = L(obj({{"collect_segment", obj({{"steps", steps + L(out)}})}, {"label", "Anything to catch here?"}}));
    Json seg = obj({{"id", seg_id}, {"chapter", 20}, {"title", "POKeDEX collection: " + title}, {"no_repel", true},
                    {"steps", body}});
    if (state.truthy()){
        seg["state"] = state;
    }
    return seg;
}

//  One island: from the harbor to the nurse, the places, back to the
//  harbor (where the ferry leaves). Skipped when nothing of it is wanted.
static Json sevii_island(const std::string& harbor, const std::string& pc_map, const Json& places, const std::string& label){
    Json steps = L(heal(pc_map, label + "_ToNurse"));
    add_places(steps, places);
    return obj({
        {"unless_collected", obj({{"steps", steps + L(go(harbor, {{8, 5}}, label + "_ToHarbor"))}})},
        {"label", label + "?"},
    });
}

const std::string ONE_PC = "MAP_ONE_ISLAND_POKEMON_CENTER_1F";
const std::string TWO_PC = "MAP_TWO_ISLAND_POKEMON_CENTER_1F";
const std::string THREE_PC = "MAP_THREE_ISLAND_POKEMON_CENTER_1F";
const std::string FOUR_PC = "MAP_FOUR_ISLAND_POKEMON_CENTER_1F";
const std::string FIVE_PC = "MAP_FIVE_ISLAND_POKEMON_CENTER_1F";
const std::string SIX_PC = "MAP_SIX_ISLAND_POKEMON_CENTER_1F";
const std::string SEVEN_PC = "MAP_SEVEN_ISLAND_POKEMON_CENTER_1F";

//  The Seagallop from Vermilion City to One Island (the Switch version's
//  tickets menu first).
Json seagallop_to_one_island(const std::string& label_prefix){
    return L(
        go("MAP_VERMILION_CITY", {{23, 33}}, label_prefix + "ToTheSeagallop", {.trigger = true}),
        obj({{"seagallop", 0}, {"label", label_prefix + "SeagallopToOneIsland"}}),
        cutscene(8000, 90000, "Ferry"),
        pos("MAP_ONE_ISLAND_HARBOR", 8, 5)
    );
}

//  rainbow_ferry(harbor, 0, None, "MAP_VERMILION_CITY", label)[:-1] and the
//  pier of Vermilion City.
Json ferry_to_vermilion(const std::string& harbor, const std::string& label){
    Json steps = rainbow_ferry(harbor, 0, -1, "MAP_VERMILION_CITY", label);
    steps.items().pop_back();
    return steps + L(pos("MAP_VERMILION_CITY", 23, 32));
}

//  Vermilion -> One ... Seven Island -> Vermilion (the Seagallop with the
//  Rainbow Pass), the places of each island. Starts and ends at the nurse
//  of the Vermilion Pokemon Center.
static Json sevii_tour(){
    const Json W = WHOLE();
    return seagallop_to_one_island("") + L(
        sevii_island("MAP_ONE_ISLAND_HARBOR", ONE_PC, L(
            collect_place(ONE_PC, "MAP_ONE_ISLAND_KINDLE_ROAD", W, "CollectKindleRoad"),
            collect_place(ONE_PC, "MAP_ONE_ISLAND_TREASURE_BEACH", W, "CollectTreasureBeach"),
            collect_place(ONE_PC, "MAP_MT_EMBER_RUBY_PATH_B1F", W, "CollectRubyPath")
        ), "OneIsland")
    ) + rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 1, -1, "MAP_TWO_ISLAND_HARBOR", "FerryToTwoIsland") + L(
        sevii_island("MAP_TWO_ISLAND_HARBOR", TWO_PC, L(
            collect_place(TWO_PC, "MAP_TWO_ISLAND_CAPE_BRINK", W, "CollectCapeBrink")
        ), "TwoIsland")
    ) + rainbow_ferry("MAP_TWO_ISLAND_HARBOR", 2, -1, "MAP_THREE_ISLAND_HARBOR", "FerryToThreeIsland") + L(
        sevii_island("MAP_THREE_ISLAND_HARBOR", THREE_PC, L(
            collect_place(THREE_PC, "MAP_THREE_ISLAND_BOND_BRIDGE", W, "CollectBondBridge"),
            collect_place(THREE_PC, "MAP_THREE_ISLAND_BERRY_FOREST", W, "CollectBerryForest")
        ), "ThreeIsland")
    ) + rainbow_ferry("MAP_THREE_ISLAND_HARBOR", 3, -1, "MAP_FOUR_ISLAND_HARBOR", "FerryToFourIsland") + L(
        sevii_island("MAP_FOUR_ISLAND_HARBOR", FOUR_PC, L(
            collect_place(FOUR_PC, "MAP_FOUR_ISLAND_ICEFALL_CAVE_1F", W, "CollectIcefallCave")
        ), "FourIsland")
    ) + rainbow_ferry("MAP_FOUR_ISLAND_HARBOR", 4, 0, "MAP_FIVE_ISLAND_HARBOR", "FerryToFiveIsland") + L(
        sevii_island("MAP_FIVE_ISLAND_HARBOR", FIVE_PC, L(
            collect_place(FIVE_PC, "MAP_FIVE_ISLAND_MEADOW", W, "CollectFiveIsleMeadow"),
            collect_lost_cave()
        ), "FiveIsland")
    ) + rainbow_ferry("MAP_FIVE_ISLAND_HARBOR", 4, 1, "MAP_SIX_ISLAND_HARBOR", "FerryToSixIsland") + L(
        sevii_island("MAP_SIX_ISLAND_HARBOR", SIX_PC, L(
            collect_place(SIX_PC, "MAP_SIX_ISLAND_RUIN_VALLEY", W, "CollectRuinValley"),
            collect_place(SIX_PC, "MAP_SIX_ISLAND_PATTERN_BUSH", W, "CollectPatternBush"),
            collect_place(SIX_PC, "MAP_SIX_ISLAND_WATER_PATH", W, "CollectWaterPath")
        ), "SixIsland")
    ) + rainbow_ferry("MAP_SIX_ISLAND_HARBOR", 4, 2, "MAP_SEVEN_ISLAND_HARBOR", "FerryToSevenIsland") + L(
        sevii_island("MAP_SEVEN_ISLAND_HARBOR", SEVEN_PC, L(
            collect_place(SEVEN_PC, "MAP_SEVEN_ISLAND_SEVAULT_CANYON_ENTRANCE", W, "CollectCanyonEntrance"),
            collect_place(SEVEN_PC, "MAP_SEVEN_ISLAND_SEVAULT_CANYON", W, "CollectSevaultCanyon")
        ), "SevenIsland")
    ) + ferry_to_vermilion("MAP_SEVEN_ISLAND_HARBOR", "FerryToVermilion") + L(
        heal(PC("VERMILION"), "PierToVermilionNurse"),
        save()
    );
}


//  Money for the collection: Lady Gillian on Five Island's Resort Gorgeous
//  pays 9800 a battle (the VS SEEKER makes her battle again), the nurse
//  after every five.
const std::string GILLIAN_MAP = "MAP_FIVE_ISLAND_RESORT_GORGEOUS";
static const int GILLIAN_PRIZE = 9800;
static Json GILLIAN_XY(){ return {33, 8}; }
//  The walk for the VS SEEKER's 100 steps.
static Json GILLIAN_WALK(){ return {GILLIAN_MAP, 41, 11}; }

//  From Five Island's Pokemon Center to the beach of Resort Gorgeous, left
//  of the Painter (runs over open water end against something: bump).
Json to_resort(const std::string& label){
    return L(
        go("MAP_FIVE_ISLAND", {{8, 3}}, label + "_ToShore"),
        go(GILLIAN_MAP, {{8, 13}}, label + "_Channel", {.bump = true}),
        go(GILLIAN_MAP, {{9, 12}}, label + "_Row"),
        go(GILLIAN_MAP, {{32, 12}}, label + "_Beach", {.bump = true})
    );
}

//  From Resort Gorgeous back onto Five Island.
Json from_resort(const std::string& label){
    return L(
        go(GILLIAN_MAP, {{26, 12}}, label + "_ToShore"),
        go(GILLIAN_MAP, {{9, 12}}, label + "_Row", {.bump = true}),
        go("MAP_FIVE_ISLAND", {{9, 12}}, label + "_Channel", {.bump = true})
    );
}

//  The Lost Cave (behind Resort Gorgeous), over the same water.
Json collect_lost_cave(){
    Json trips = Json::array();
    for (int v = 0; v < COLLECT_VISITS; v++){
        const std::string label = visit_name("CollectLostCave", v);
        Json steps = to_resort(label) + L(collect("MAP_FIVE_ISLAND_LOST_CAVE_ROOM1", WHOLE(), label));
        trips.push_back(collect_trip(FIVE_PC, steps + from_resort(label + "_Back"), label));
    }
    return trips;
}

//  Next to Lady Gillian, then battles with her until `wins` are won, and
//  back onto Five Island.
Json gillian(int wins, const std::string& label){
    return to_resort(label) + L(
        talk(GILLIAN_MAP, {.xy = GILLIAN_XY(), .mode = "plain", .label = label + "_ToGillian", .dirs = {"left"}}),
        obj({{"rematch", obj({{"wins", wins}, {"minutes", 45}, {"prize", GILLIAN_PRIZE}, {"far", GILLIAN_WALK()}, {"loops", 6}})},
             {"label", label}})
    ) + from_resort(label + "_Back");
}

//  From the FLY to Vermilion City: the VS SEEKER, Five Island, battles with
//  Lady Gillian, back to Vermilion City (outdoors, at the pier). repeats:
//  sets of battles on the one visit; rounds: the battles of each round of
//  a set (one number: a trip of one round only).
Json gillian_trip(const std::string& fly_label, int repeats, std::vector<int> rounds){
    const std::string vermilion = PC("VERMILION");
    Json steps = L(
        fly("HEAL_LOCATION_VERMILION_CITY", fly_label, true),
        heal(vermilion, "C20_01B_MONEY_ToNurse"),
        //  VermilionCity_PokemonCenter_1F_EventScript_VSSeekerWoman.
        talk(vermilion, {.xy = {6, 4}, .mode = "talk", .label = "VsSeekerWoman"}),
        setst({{"flags", {"FLAG_GOT_VS_SEEKER"}}})
    ) + seagallop_to_one_island("");
    //  From One Island: Vermilion, Two, Three, Four, Other; then Five, Six,
    //  Seven (DrawSeagallopDestinationMenu).
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 0, "MAP_FIVE_ISLAND_HARBOR", "FerryToFiveIsland");
    steps += L(heal(FIVE_PC, "HarborToFiveIslandNurse"), save());
    for (int k = 0; k < repeats; k++){
        const std::string more = k == 0 ? std::string() : std::to_string(k + 1);
        steps += gillian(rounds[0], "Gillian" + more);
        steps += L(heal(FIVE_PC, "GillianToNurse" + more), save());
        if (rounds.size() > 1){
            steps += gillian(rounds[1], "GillianAgain" + more);
            steps += L(heal(FIVE_PC, "GillianAgainToNurse" + more), save());
        }
    }
    steps += ferry_to_vermilion("MAP_FIVE_ISLAND_HARBOR", "FerryToVermilion");
    return steps;
}

//  The money trip, then POKe BALLs: each purchase (99 for 19800) only when
//  the battles won leave 9000 or more after it.
static Json money_trip(){
    const std::string vermilion = PC("VERMILION");
    const std::string mart = "MAP_VERMILION_CITY_MART";
    Json steps = gillian_trip("C20_01B_MONEY_Fly");
    for (int wins : {3, 5, 7, 9}){
        steps += buy(mart, {2, 3}, 0, 0, fmt("BuyPokeBalls%d", wins), {.wins = wins});
    }
    steps += L(heal(vermilion, "MartToVermilionNurse"), save(), obj({{"outside", true}, {"label", "C20_01B_MONEY_Out"}}));
    return steps;
}


//  ---------------------------------------------------------------- the next steps
//  Fishing, the water, Rock Smash, and Pokemon that are given or stand on
//  the map once: segments of their own after the towns.
const int ROD_GOOD = 1;
const int ROD_SUPER = 2;

//  FLY, into the house, the one who gives the rod, out. Skipped when
//  nothing is fished for with that rod, or the bag has it.
static Json rod_segment(const std::string& seg_id, int rod, const std::string& where, const std::string& fly_to,
                        const std::string& house, const Json& guru_xy, const std::string& flag){
    static const char* NAMES[] = {"OLD ROD", "GOOD ROD", "SUPER ROD"};
    const std::string name = NAMES[rod];
    const std::string short_name = replace(title(name), " ", "");
    Json steps = L(
        fly(fly_to, seg_id + "_Fly", true),
        talk(house, {.xy = guru_xy, .mode = "yes", .label = short_name + "Guru", .given = true}),
        cutscene(1000, 60000, "The " + name),
        setst({{"flags", {flag}}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: the " + name + " (" + where + ")"},
        {"steps", L(obj({{"rod_wanted", obj({{"rod", rod}, {"steps", steps}})},
                         {"label", "Anything to fish for with the " + name + "?"}}))},
    });
}

//  Fishing for the POKeDEX table: a round trip from the nurse to the water
//  of map_id, where the rod is cast.
static Json collect_fish(const std::string& pc_map, const std::string& map_id, const Json& tiles, int rod,
                         const std::string& label, int visits = COLLECT_VISITS){
    Json trips = Json::array();
    for (int v = 0; v < visits; v++){
        const std::string name = visit_name(label, v);
        Json place = obj({
            {"dex", obj({{"map", map_id}, {"tiles", tiles}, {"species", nullptr}, {"idle", COLLECT_IDLE},
                         {"minutes", COLLECT_MINUTES}, {"enough", 0}, {"collect", true}, {"fish", rod}})},
            {"label", name},
        });
        trips.push_back(collect_trip(pc_map, L(place), name));
    }
    return trips;
}

//  Laps for the POKeDEX table: to where the lap starts (to_start(name)),
//  then the lap (lap(name)) again and again.
template <typename ToStart, typename Lap>
static Json collect_laps(const std::string& pc_map, const std::string& map_id, const std::string& ground,
                         ToStart to_start, Lap lap, const std::string& label, int visits = COLLECT_VISITS){
    Json trips = Json::array();
    for (int v = 0; v < visits; v++){
        const std::string name = visit_name(label, v);
        Json place = obj({
            {"dex", obj({{"map", map_id}, {"species", nullptr}, {"idle", COLLECT_IDLE}, {"minutes", COLLECT_MINUTES},
                         {"enough", 0}, {"collect", true}, {"laps", lap(name)}, {"ground", ground}})},
            {"label", name},
        });
        trips.push_back(collect_trip(pc_map, to_start(name) + L(place), name));
    }
    return trips;
}

//  Five Island's shore: ["MAP_FIVE_ISLAND", 8, 3]
static Json five_shore_tiles(){ return {{8, 3}}; }

//  From Five Island's shore up the channel to the rock at the top, one tile
//  over, down the next column onto the island, back to the shore.
static Json five_island_lap(const std::string& name){
    return L(
        go(GILLIAN_MAP, {{8, 13}}, name + "_Up", {.bump = true}),
        go(GILLIAN_MAP, {{9, 13}}, name + "_Over"),
        go("MAP_FIVE_ISLAND", {{9, 12}}, name + "_Down", {.bump = true}),
        go("MAP_FIVE_ISLAND", five_shore_tiles(), name + "_ToShore")
    );
}

//  Vermilion -> One Island -> Five Island, fishing in the Meadow and off the
//  town, laps over the water, back to Vermilion City.
static Json five_island_water(){
    Json steps = seagallop_to_one_island("");
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 0, "MAP_FIVE_ISLAND_HARBOR", "FerryToFiveIsland");
    steps += L(heal(FIVE_PC, "HarborToFiveIslandNurse"), save());
    steps += collect_fish(FIVE_PC, "MAP_FIVE_ISLAND_MEADOW", WHOLE(), ROD_SUPER, "FishFiveIsleMeadow");
    steps += collect_fish(FIVE_PC, "MAP_FIVE_ISLAND", WHOLE(), ROD_SUPER, "FishFiveIsland");
    steps += collect_laps(
        FIVE_PC, "MAP_FIVE_ISLAND", "water",
        [](const std::string& name){ return L(go("MAP_FIVE_ISLAND", five_shore_tiles(), name + "_FromNurse")); },
        five_island_lap, "SurfFiveIsland");
    steps += ferry_to_vermilion("MAP_FIVE_ISLAND_HARBOR", "FerryToVermilion");
    steps += L(heal(PC("VERMILION"), "PierToVermilionNurse"), save());
    return steps;
}

//  Cerulean Cave 1F, the room at the bottom left: its six rocks, and the
//  ladder above it, (5, 15), which goes to (7, 14) on 2F.
static const std::string CAVE_1F = "MAP_CERULEAN_CAVE_1F";
static const std::string CAVE_2F = "MAP_CERULEAN_CAVE_2F";

//  Up the ladder and down again: onto its tile on 1F.
static Json cave_ladder(const std::string& name){
    return L(
        go(CAVE_2F, {{7, 14}}, name + "_Up"),
        go(CAVE_1F, {{5, 15}}, name + "_Down")
    );
}

static Json cave_rocks_lap(const std::string& name){
    static const int ROCKS[][2] = {{5, 20}, {7, 21}, {9, 18}, {11, 21}, {13, 21}, {14, 20}};
    Json steps = Json::array();
    int k = 0;
    for (const auto& xy : ROCKS){
        steps.push_back(obj({{"smash", obj({{"map", CAVE_1F}, {"xy", {xy[0], xy[1]}}})}, {"label", fmt("%s_Rock%d", name.c_str(), k + 1)}}));
        k++;
    }
    return steps + cave_ladder(name);
}

//  A Pokemon that is there once (a gift, one that stands on the map): FLY,
//  the steps, out, a save. Skipped when the table has the species.
//  fossil ("DOME", "HELIX"): skipped as well when the fossil taken at Mt.
//  Moon is the other one.
Json gift_segment(const std::string& seg_id, const std::string& title_text, const std::string& species,
                  const std::string& fly_to, const Json& steps, const std::string& fossil){
    Json body = L(fly(fly_to, seg_id + "_Fly", true)) + steps
              + L(obj({{"outside", true}, {"label", seg_id + "_Out"}}), save());
    Json u = obj({{"species", species}, {"count", 1}, {"steps", body}, {"segment", true}});
    if (!fossil.empty()){
        u["fossil"] = fossil;
    }
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true}, {"title", "POKeDEX collection: " + title_text},
        {"steps", L(obj({{"unless_owned", u}, {"label", upper(species) + " in the table?"}}))},
    });
}

static const std::string DOJO = "MAP_SAFFRON_CITY_DOJO";
static const std::string LAB_ROOM = "MAP_CINNABAR_ISLAND_POKEMON_LAB_EXPERIMENT_ROOM";
static const std::string LAB_HALL = "MAP_CINNABAR_ISLAND_POKEMON_LAB_ENTRANCE";
//  The doctor of the Experiment Room walks around (12, 3): (11, 3) is one
//  of his tiles, talked to from (10, 3), outside them.
static Json LAB_DOCTOR(){ return {11, 3}; }

//  CinnabarIsland_PokemonLab_ExperimentRoom_EventScript_FossilScientist,
//  then out of the room and in again (ReadyFossil), he hands it over.
static Json revive(const std::string& fossil, const std::string& species, const std::string& label){
    return L(
        talk(LAB_ROOM, {.xy = LAB_DOCTOR(), .mode = "talk", .label = label + "_Doctor", .dirs = {"right"}, .patience = 180}),
        cutscene(1000, 90000, "The " + fossil + " handed over", {.answer = "yes"}),
        go(LAB_HALL, WHOLE(), label + "_OutOfTheRoom"),
        talk(LAB_ROOM, {.xy = LAB_DOCTOR(), .mode = "talk", .label = label + "_DoctorAgain", .dirs = {"right"}, .patience = 180}),
        cutscene(1000, 60000, upper(species) + " from the doctor", {.gift = true}),
        obj({{"got", species}, {"label", label}})
    );
}

//  DRATINI by fishing in the Safari Zone: a game in which the player stands
//  at the water of the center area and casts the SUPER ROD.
static const int SAFARI_FISH_GAMES = 3;
static const int SAFARI_FISH_MINUTES = 60;
static const std::string SAFARI_GATE = "MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE";

static Json safari_fish(const std::string& area_map, const std::string& label){
    return obj({
        {"dex", obj({{"map", area_map}, {"tiles", WHOLE()}, {"species", nullptr}, {"idle", 1000000},
                     {"minutes", SAFARI_FISH_MINUTES}, {"safari", true}, {"enough", 0}, {"collect", true},
                     {"fish", ROD_SUPER}, {"exit", SAFARI_GATE}})},
        {"label", label},
    });
}

static Json safari_fish_game(int game){
    const std::string name = visit_name("FishSafariCenter", game);
    Json steps = safari_game("MAP_SAFARI_ZONE_CENTER", WHOLE(), nullptr, name, safari_fish("MAP_SAFARI_ZONE_CENTER", name));
    return collect_trip(PC("FUCHSIA"), steps, name);
}

//  Three Isle Port: Vermilion -> One Island -> Three Island, the grass
//  behind the Dunsparce Tunnel, back to Vermilion City.
static Json three_isle_port(){
    Json steps = L(setst({{"layouts", DUNSPARCE_TUNNEL_DUG()}})) + seagallop_to_one_island("");
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 2, -1, "MAP_THREE_ISLAND_HARBOR", "FerryToThreeIsland");
    steps += L(heal(THREE_PC, "HarborToThreeIslandNurse"), save());
    steps += collect_place(THREE_PC, "MAP_THREE_ISLAND_PORT", WHOLE(), "CollectThreeIslePort");
    steps += ferry_to_vermilion("MAP_THREE_ISLAND_HARBOR", "FerryToVermilion");
    steps += L(heal(PC("VERMILION"), "PierToVermilionNurse"), save());
    return steps;
}

//  Every Pokemon Center has the PC at (11, 1) of its 1F (MB_PC), used from
//  the tile below it.
Json PC_TILE(){ return {11, 1}; }

Json to_the_pc(const std::string& pc_map, const std::string& label){
    return talk(pc_map, {.xy = PC_TILE(), .mode = "plain", .label = label, .dirs = {"up"}});
}

//  FLY, into the Pokemon Center and to its PC, the boxes read, out, a save.
static Json boxes_segment(const std::string& seg_id, const std::string& town, const std::string& pc_map, const std::string& fly_to){
    Json steps = L(
        fly(fly_to, seg_id + "_Fly", true),
        to_the_pc(pc_map, "ToThePC"),
        obj({{"boxes", true}, {"label", "The PC's boxes"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: the PC's boxes are read (" + town + ")"},
        {"steps", L(obj({{"unless_boxes", obj({{"steps", steps}})}, {"label", "The PC's boxes read?"}}))},
    });
}

//  The evolution stones: the prize money (two battles with Lady Gillian),
//  the Celadon Department Store, then the PC of Viridian City.
Json stones_segment(const std::string& seg_id){
    const std::string vermilion = PC("VERMILION");
    Json to_buy = L(heal(vermilion, seg_id + "_ToNurse")) + seagallop_to_one_island("");
    to_buy += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 0, "MAP_FIVE_ISLAND_HARBOR", "FerryToFiveIsland");
    to_buy += L(heal(FIVE_PC, "HarborToFiveIslandNurse"));
    to_buy += gillian(2, "GillianStones");
    to_buy += L(heal(FIVE_PC, "GillianStonesToNurse"));
    to_buy += ferry_to_vermilion("MAP_FIVE_ISLAND_HARBOR", "FerryToVermilion");
    to_buy += L(
        heal(vermilion, "PierToVermilionNurse"),
        save(),
        obj({{"outside", true}, {"label", seg_id + "_OutVermilion"}}),
        fly("HEAL_LOCATION_CELADON_CITY", seg_id + "_FlyCeladon", true),
        //  STONE_CLERK
        talk("MAP_CELADON_CITY_DEPARTMENT_STORE_4F", {.xy = {3, 13}, .mode = "plain", .label = "ToTheStoneClerk", .counter = true}),
        obj({{"buy_stones", true}, {"label", "BuyStones"}}),
        obj({{"outside", true}, {"label", seg_id + "_OutStore"}})
    );
    Json steps = L(
        fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_Fly", true),
        obj({{"unless_stones_in_bag", obj({{"steps", to_buy}})}, {"label", "Stones to buy?"}}),
        fly("HEAL_LOCATION_VIRIDIAN_CITY", seg_id + "_FlyViridian", true),
        to_the_pc(PC("VIRIDIAN"), "ToThePC"),
        obj({{"stones", true}, {"label", "Stones"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: evolution stones (the Celadon Department Store, the PC in Viridian City)"},
        {"steps", L(obj({{"unless_no_stones", obj({{"steps", steps}})}, {"label", "Anything to evolve with a stone?"}}))},
    });
}

//  The game's trades: the one to give comes into the party's sixth place at
//  the PC of the nearest Pokemon Center, the trader is asked, back at the
//  PC the new one goes into the cell.
static Json trade_segment(const std::string& seg_id, const std::string& get, const std::string& give,
                          const std::string& fly_to, const std::string& pc_map, const std::string& trader_map,
                          const Json& trader_xy, const std::string& title_text){
    Json trip = L(
        talk(trader_map, {.xy = trader_xy, .mode = "plain", .label = seg_id + "_ToTheTrader"}),
        obj({{"trade", get}, {"label", "Trade for " + get}}),
        to_the_pc(pc_map, seg_id + "_BackToThePC")
    );
    return gift_segment(seg_id, "the game's trades: " + title_text, get, fly_to, L(
        to_the_pc(pc_map, "ToThePC"),
        obj({{"box_trip", obj({{"give", give}, {"steps", trip}, {"in_label", "Into the box: " + get}})},
             {"label", "Out of the box: " + give}})
    ));
}

//  The stone is an item ball or a hidden item: A facing its tile. The
//  label's start makes the program take "nothing there" as "taken before".
static Json stone_pick(const std::string& map_id, const Json& xy, const std::string& flag, const std::string& place){
    return L(talk(map_id, {.xy = xy, .mode = "talk", .label = "Pick up stone: " + place}), setst({{"flags", {flag}}}));
}

static Json stones_at_viridian(const std::string& seg_id){
    return L(
        fly("HEAL_LOCATION_VIRIDIAN_CITY", seg_id + "_FlyViridian", true),
        to_the_pc(PC("VIRIDIAN"), "ToThePC"),
        obj({{"stones", true}, {"label", "Stones"}}),
        obj({{"outside", true}, {"label", seg_id + "_Out"}}),
        save()
    );
}

//  FLY to a town near the stone, the way and the pick-up (way), out, FLY to
//  Viridian City, the PC, the stone is used, out, save.
static Json stone_fetch_segment(const std::string& seg_id, const std::string& fetch, const std::string& fly_to,
                                const Json& way, const std::string& title_text){
    Json steps = L(fly(fly_to, seg_id + "_Fly", true)) + way
               + L(obj({{"outside", true}, {"label", seg_id + "_OutCave"}})) + stones_at_viridian(seg_id);
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true}, {"title", title_text},
        {"steps", L(obj({{"unless_no_stones", obj({{"steps", steps}, {"fetch", fetch}})}, {"label", "A stone to fetch?"}}))},
    });
}

//  The Sun Stone lies on Six Island (Ruin Valley), behind three boulders.
//  No save on the islands.
static Json sun_stone_segment(const std::string& seg_id){
    Json steps = L(
        fly("HEAL_LOCATION_VERMILION_CITY", seg_id + "_Fly", true),
        heal(PC("VERMILION"), seg_id + "_ToNurse")
    ) + seagallop_to_one_island("");
    steps += rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 4, 1, "MAP_SIX_ISLAND_HARBOR", "FerryToSixIsland");
    steps += L(heal(SIX_PC, "HarborToSixIslandNurse"));
    steps += L(go("MAP_SIX_ISLAND_RUIN_VALLEY", {{40, 32}}, "ToSunStoneBoulders"),
               obj({{"boulder", obj({{"open_to", {{42, 32}, {43, 33}}}})}, {"label", "SunStoneBoulders"}}));
    steps += stone_pick("MAP_SIX_ISLAND_RUIN_VALLEY", {43, 32}, "FLAG_HIDE_SIX_ISLAND_RUIN_VALLEY_SUN_STONE",
                        "Sun Stone (Ruin Valley)");
    steps += L(heal(SIX_PC, "RuinValleyToNurse"));
    steps += ferry_to_vermilion("MAP_SIX_ISLAND_HARBOR", "FerryToVermilion");
    steps += stones_at_viridian(seg_id);
    return obj({
        {"id", seg_id}, {"chapter", 20}, {"no_repel", true},
        {"title", "POKeDEX collection: the Sun Stone of Ruin Valley (Six Island), then evolving with it"},
        {"steps", L(obj({{"unless_no_stones", obj({{"steps", steps}, {"fetch", "Sun Stone in Ruin Valley"}})},
                         {"label", "A stone to fetch?"}}))},
    });
}


Json CHAPTER20_TOWNS(){
    const Json W = WHOLE();
    const std::string cerulean = PC("CERULEAN");
    const std::string route4 = PC("ROUTE4");
    const std::string viridian = PC("VIRIDIAN");
    const std::string indigo = PC("INDIGO");
    const std::string route10 = PC("ROUTE10");
    const std::string lavender = PC("LAVENDER");
    const std::string celadon = PC("CELADON");
    const std::string fuchsia = PC("FUCHSIA");
    const std::string cinnabar = PC("CINNABAR");
    const std::string vermilion = PC("VERMILION");

    Json out = L(
        //  Mewtwo's segment ends at the nurse in Cerulean City: out first, so
        //  that every town segment starts outdoors.
        obj({
            {"id", "C20_01_START"}, {"chapter", 20}, {"no_repel", true},
            {"title", "POKeDEX collection: out of the Cerulean City Pokemon Center"},
            {"steps", L(obj({{"outside", true}, {"label", "C20_01_Out"}}))},
        }),
        //  Like the towns: starts with FLY, ends outdoors.
        obj({
            {"id", "C20_01B_MONEY"}, {"chapter", 20}, {"no_repel", true},
            {"title", "POKeDEX collection: prize money (the VS SEEKER, Lady Gillian on Five Island), POKe BALLs"},
            {"steps", money_trip()},
        }),
        collect_town("C20_02_CERULEAN", "Route 24, Route 4, Cerulean Cave", cerulean, L(
            collect_place(cerulean, "MAP_ROUTE24", W, "CollectRoute24"),
            collect_place(cerulean, "MAP_ROUTE4", W, "CollectRoute4"),
            collect_place(cerulean, "MAP_CERULEAN_CAVE_B1F", W, "CollectCeruleanCaveB1F", nullptr, 3),
            collect_place(cerulean, "MAP_CERULEAN_CAVE_1F", W, "CollectCeruleanCave1F")
        ), "HEAL_LOCATION_CERULEAN_CITY"),
        collect_town("C20_03_MT_MOON", "Mt. Moon, Route 3", route4, L(
            collect_place(route4, "MAP_MT_MOON_B2F", W, "CollectMtMoon"),
            collect_place(route4, "MAP_ROUTE3", W, "CollectRoute3")
        ), "HEAL_LOCATION_ROUTE4"),
        collect_town("C20_04_VIRIDIAN", "Viridian Forest, Route 22, Route 23", viridian, L(
            collect_place(viridian, "MAP_VIRIDIAN_FOREST", rect(3, 55, 42, 61), "CollectViridianForest"),
            collect_place(viridian, "MAP_ROUTE22", W, "CollectRoute22"),
            collect_place(viridian, "MAP_ROUTE23", W, "CollectRoute23")
        ), "HEAL_LOCATION_VIRIDIAN_CITY"),
        collect_town("C20_05_VICTORY_ROAD", "Victory Road", indigo, L(
            collect_place(indigo, "MAP_VICTORY_ROAD_2F", rect(39, 10, 46, 11), "CollectVictoryRoad")
        ), "HEAL_LOCATION_INDIGO_PLATEAU", VICTORY_ROAD_RESET()),
        collect_town("C20_06_ROUTE10", "Power Plant, Rock Tunnel", route10, L(
            collect_place(route10, "MAP_POWER_PLANT", W, "CollectPowerPlant"),
            collect_place(route10, "MAP_ROCK_TUNNEL_1F", W, "CollectRockTunnel")
        ), "HEAL_LOCATION_ROUTE10"),
        collect_town("C20_07_LAVENDER", "Pokemon Tower, Route 8, Route 12", lavender, L(
            collect_place(lavender, "MAP_POKEMON_TOWER_7F", W, "CollectPokemonTower"),
            collect_place(lavender, "MAP_ROUTE8", W, "CollectRoute8"),
            collect_place(lavender, "MAP_ROUTE12", W, "CollectRoute12")
        ), "HEAL_LOCATION_LAVENDER_TOWN"),
        collect_town("C20_08_CELADON", "Route 16", celadon, L(
            collect_place(celadon, "MAP_ROUTE16", W, "CollectRoute16")
        ), "HEAL_LOCATION_CELADON_CITY"),
        //  The Safari Zone: each area twice; the second game only when the
        //  first left some.
        collect_town("C20_09_FUCHSIA", "Safari Zone, Routes 14, 15, 18, Seafoam Islands", fuchsia, L(
            collect_safari("MAP_SAFARI_ZONE_CENTER", "CollectSafariCenter"),
            collect_safari("MAP_SAFARI_ZONE_EAST", "CollectSafariEast"),
            collect_safari("MAP_SAFARI_ZONE_NORTH", "CollectSafariNorth"),
            collect_safari("MAP_SAFARI_ZONE_WEST", "CollectSafariWest"),
            collect_safari("MAP_SAFARI_ZONE_CENTER", "CollectSafariCenter2"),
            collect_safari("MAP_SAFARI_ZONE_EAST", "CollectSafariEast2"),
            collect_safari("MAP_SAFARI_ZONE_NORTH", "CollectSafariNorth2"),
            collect_safari("MAP_SAFARI_ZONE_WEST", "CollectSafariWest2"),
            collect_place(fuchsia, "MAP_ROUTE14", W, "CollectRoute14"),
            collect_place(fuchsia, "MAP_ROUTE15", W, "CollectRoute15"),
            collect_place(fuchsia, "MAP_ROUTE18", W, "CollectRoute18"),
            collect_place(fuchsia, "MAP_SEAFOAM_ISLANDS_B3F", W, "CollectSeafoam")
        ), "HEAL_LOCATION_FUCHSIA_CITY"),
        collect_town("C20_10_CINNABAR", "Pokemon Mansion, Route 21", cinnabar, L(
            collect_place(cinnabar, "MAP_POKEMON_MANSION_1F", rect(1, 27, 15, 32), "CollectMansion"),
            collect_place(cinnabar, "MAP_ROUTE21_NORTH", W, "CollectRoute21")
        ), "HEAL_LOCATION_CINNABAR_ISLAND"),
        collect_town("C20_11_VERMILION_SEVII", "Route 11, Diglett's Cave, Route 6, the Sevii Islands", vermilion, L(
            collect_place(vermilion, "MAP_ROUTE11", W, "CollectRoute11"),
            collect_place(vermilion, "MAP_DIGLETTS_CAVE_B1F", W, "CollectDiglettsCave"),
            collect_place(vermilion, "MAP_ROUTE6", W, "CollectRoute6"),
            obj({{"unless_collected", obj({{"steps", sevii_tour()}})}, {"label", "The Sevii Islands?"}})
        ), "HEAL_LOCATION_VERMILION_CITY")
    );

    Json safari_games = Json::array();
    for (int game = 0; game < SAFARI_FISH_GAMES; game++){
        safari_games.push_back(safari_fish_game(game));
    }
    out += L(
        rod_segment("C20_12_GOOD_ROD", ROD_GOOD, "Fuchsia City", "HEAL_LOCATION_FUCHSIA_CITY",
                    "MAP_FUCHSIA_CITY_HOUSE2", {6, 5}, "FLAG_GOT_GOOD_ROD"),
        rod_segment("C20_13_SUPER_ROD", ROD_SUPER, "Route 12", "HEAL_LOCATION_LAVENDER_TOWN",
                    "MAP_ROUTE12_FISHING_HOUSE", {4, 4}, "FLAG_GOT_SUPER_ROD"),
        collect_town("C20_14_FISH_VIRIDIAN", "fishing in Viridian City", viridian, L(
            collect_fish(viridian, "MAP_VIRIDIAN_CITY", W, ROD_SUPER, "FishViridian")
        ), "HEAL_LOCATION_VIRIDIAN_CITY"),
        collect_town("C20_15_FISH_VERMILION", "fishing in Vermilion City", vermilion, L(
            collect_fish(vermilion, "MAP_VERMILION_CITY", W, ROD_GOOD, "FishVermilionGoodRod"),
            collect_fish(vermilion, "MAP_VERMILION_CITY", W, ROD_SUPER, "FishVermilion")
        ), "HEAL_LOCATION_VERMILION_CITY"),
        collect_town("C20_16_FISH_FUCHSIA", "fishing in Fuchsia City", fuchsia, L(
            collect_fish(fuchsia, "MAP_FUCHSIA_CITY", W, ROD_SUPER, "FishFuchsia")
        ), "HEAL_LOCATION_FUCHSIA_CITY"),
        collect_town("C20_16B_SAFARI_FISH", "Super Rod fishing in the Safari Zone (DRATINI)", fuchsia,
                     safari_games, "HEAL_LOCATION_FUCHSIA_CITY"),
        collect_town("C20_17_FIVE_ISLAND_WATER", "fishing and surfing on Five Island", vermilion, L(
            obj({{"unless_collected", obj({{"steps", five_island_water()}})}, {"label", "Five Island's water?"}})
        ), "HEAL_LOCATION_VERMILION_CITY"),
        collect_town("C20_18_CAVE_ROCKS", "Rock Smash in Cerulean Cave", cerulean, L(
            collect_laps(
                cerulean, CAVE_1F, "rocks",
                [](const std::string& name){ return cave_ladder(name + "_ToRocks"); },
                cave_rocks_lap, "SmashCeruleanCave")
        ), "HEAL_LOCATION_CERULEAN_CITY"),
        //  The Fighting Dojo: two BLACK BELTs and the Karate Master, then the
        //  ball at (5, 3) (SaffronCity_Dojo_EventScript_HitmonleeBall).
        gift_segment("C20_19_DOJO", "HITMONLEE from the Fighting Dojo in Saffron City", "hitmonlee",
                     "HEAL_LOCATION_SAFFRON_CITY", L(
            heal(PC("SAFFRON"), "C20_19_DOJO_ToNurse"),
            save(),
            talk(DOJO, {.xy = {1, 10}, .mode = "battle", .label = "BlackBeltHideki", .dirs = {"up", "down"}}),
            talk(DOJO, {.xy = {1, 8}, .mode = "battle", .label = "BlackBeltMike", .dirs = {"up", "down"}}),
            talk(DOJO, {.obj = "LOCALID_KARATE_MASTER", .mode = "battle", .label = "MasterKoichi", .dirs = {"up"}}),
            setst({{"vars", obj({{"VAR_MAP_SCENE_SAFFRON_CITY_DOJO", 1}})}}),
            talk(DOJO, {.xy = {5, 3}, .mode = "yes", .label = "HitmonleeBall", .dirs = {"up"}}),
            cutscene(2000, 60000, "HITMONLEE from the Karate Master", {.gift = true}),
            obj({{"got", "hitmonlee"}, {"label", "Hitmonlee"}}),
            setst({{"flags", {"FLAG_HIDE_DOJO_HITMONLEE_BALL", "FLAG_GOT_HITMON_FROM_DOJO"}}})
        )),
        //  The SNORLAX of Route 16: the POKe FLUTE, a wild battle, level 30.
        //  "later": with too few balls it is left asleep for the next round.
        gift_segment("C20_20_SNORLAX", "SNORLAX on Route 16", "snorlax", "HEAL_LOCATION_CELADON_CITY", L(
            heal(celadon, "C20_20_SNORLAX_ToNurse"),
            save(),
            go("MAP_ROUTE16", {{32, 13}}, "ToSnorlax"),
            save(),
            talk("MAP_ROUTE16", {.xy = {31, 13}, .mode = "yes", .label = "Snorlax", .dirs = {"left"}}),
            cutscene(3000, 30000, "Poke Flute"),
            obj({{"battle", 60000}, {"label", "Snorlax"}, {"legendary", true}, {"weaken", false}, {"later", true}}),
            setst({{"flags", {"FLAG_HIDE_ROUTE_16_SNORLAX"}}})
        )),
        //  The fossil of Mt. Moon (C2), brought to life in the Cinnabar Lab.
        gift_segment("C20_21_KABUTO", "KABUTO from the DOME FOSSIL (Cinnabar Lab)", "kabuto",
                     "HEAL_LOCATION_CINNABAR_ISLAND",
                     revive("DOME FOSSIL", "kabuto", "Kabuto") + L(setst({{"flags", {"FLAG_REVIVED_DOME"}}})), "DOME"),
        gift_segment("C20_21_OMANYTE", "OMANYTE from the HELIX FOSSIL (Cinnabar Lab)", "omanyte",
                     "HEAL_LOCATION_CINNABAR_ISLAND",
                     revive("HELIX FOSSIL", "omanyte", "Omanyte") + L(setst({{"flags", {"FLAG_REVIVED_HELIX"}}})), "HELIX"),
        //  The OLD AMBER: from the man in the back room of the Pewter Museum,
        //  then the same doctor.
        gift_segment("C20_22_AERODACTYL", "AERODACTYL from the OLD AMBER (Pewter Museum, Cinnabar Lab)", "aerodactyl",
                     "HEAL_LOCATION_PEWTER_CITY", L(
            talk("MAP_PEWTER_CITY_MUSEUM_1F", {.xy = {21, 3}, .mode = "talk", .label = "OldAmberMan", .dirs = {"up"}}),
            setst({{"flags", {"FLAG_GOT_OLD_AMBER", "FLAG_HIDE_OLD_AMBER"}}}),
            obj({{"outside", true}, {"label", "C20_22_AERODACTYL_OutOfTheMuseum"}}),
            save(),
            fly("HEAL_LOCATION_CINNABAR_ISLAND", "C20_22_AERODACTYL_FlyToCinnabar", true)
        ) + revive("OLD AMBER", "aerodactyl", "Aerodactyl") + L(setst({{"flags", {"FLAG_REVIVED_AMBER"}}}))),
        collect_town("C20_23_THREE_ISLE_PORT", "Three Isle Port (behind the Dunsparce Tunnel)", vermilion, L(
            obj({{"unless_collected", obj({{"steps", three_isle_port()}})}, {"label", "Three Isle Port?"}})
        ), "HEAL_LOCATION_VERMILION_CITY"),
        boxes_segment("C20_24_PC_BOXES", "Viridian City", viridian, "HEAL_LOCATION_VIRIDIAN_CITY"),
        stones_segment("C20_25_STONES"),
        //  The game's trades (EventScript_GetInGameTradeSpeciesInfo).
        trade_segment("C20_26_TRADE_FARFETCHD", "farfetch-d", "spearow", "HEAL_LOCATION_VERMILION_CITY", vermilion,
                      "MAP_VERMILION_CITY_HOUSE2", {4, 4}, "Farfetch'd for a Spearow (Vermilion City)"),
        trade_segment("C20_27_TRADE_JYNX", "jynx", "poliwhirl", "HEAL_LOCATION_CERULEAN_CITY", cerulean,
                      "MAP_CERULEAN_CITY_HOUSE3", {2, 2}, "Jynx for a Poliwhirl (Cerulean City)"),
        trade_segment("C20_28_TRADE_MR_MIME", "mr-mime", "abra", "HEAL_LOCATION_PEWTER_CITY", PC("PEWTER"),
                      "MAP_ROUTE2_HOUSE", {7, 2}, "Mr. Mime for an Abra (the house on Route 2)"),
        trade_segment("C20_29_TRADE_LICKITUNG", "lickitung", "golduck", "HEAL_LOCATION_FUCHSIA_CITY", fuchsia,
                      "MAP_ROUTE18_EAST_ENTRANCE_2F", {5, 3}, "Lickitung for a Golduck (the gate of Route 18)"),
        //  The stones that are not sold: MOON STONEs and the SUN STONE.
        stone_fetch_segment(
            "C20_30_MOON_STONE_MANSION", "Moon Stone in the Pokemon Mansion", "HEAL_LOCATION_CINNABAR_ISLAND",
            stone_pick("MAP_POKEMON_MANSION_1F", {2, 21}, "FLAG_HIDDEN_ITEM_POKEMON_MANSION_1F_MOON_STONE",
                       "Moon Stone (Pokemon Mansion 1F)"),
            "POKeDEX collection: a Moon Stone of the Pokemon Mansion, then evolving with it"),
        stone_fetch_segment(
            "C20_32_MOON_STONE_MT_MOON_1F", "Moon Stone in Mt. Moon 1F", "HEAL_LOCATION_ROUTE4",
            stone_pick("MAP_MT_MOON_1F", {3, 2}, "FLAG_HIDE_MT_MOON_1F_MOON_STONE", "Moon Stone (Mt. Moon 1F)"),
            "POKeDEX collection: a Moon Stone of Mt. Moon 1F, then evolving with it"),
        stone_fetch_segment(
            "C20_33_MOON_STONE_MT_MOON_B2F", "Moon Stone in Mt. Moon B2F", "HEAL_LOCATION_CERULEAN_CITY",
            stone_pick("MAP_MT_MOON_B2F", {20, 16}, "FLAG_HIDDEN_ITEM_MT_MOON_B2F_MOON_STONE",
                       "Moon Stone (Mt. Moon B2F)"),
            "POKeDEX collection: a Moon Stone of Mt. Moon B2F (by Surf), then evolving with it"),
        sun_stone_segment("C20_34_SUN_STONE_RUIN_VALLEY")
    );
    return out;
}



}
}
}
