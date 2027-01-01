/*  FRLG Story Generator: the story, chapters 16 to 19
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  Celio stood at his machine (15, 6) in the game tested, not by the stools
//  (14, 8) where SetBillCelioReadyToLeavePos puts him: talked to at the
//  machine first, by the stools if no text box comes up.
static Json CELIO_AT_MACHINE(){ return {15, 6}; }
static Json CELIO_BY_STOOLS(){ return {14, 8}; }


//  ---------------------------------------------------------------- chapter 16
//  The Ruby (a gem: Celio's Network Machine for trading with the Hoenn games
//  needs it and the Sapphire). With the National POKeDEX Celio asks for it
//  (OneIsland_PokemonCenter_1F_EventScript_CelioRequestRuby): the cave of
//  the Ruby Path opens on Mt. Ember (MtEmber_Exterior_EventScript_OpenCave),
//  two Rockets in front of it tell the first password of the Rocket
//  Warehouse and fight. The Ruby lies on B5F. Celio gives the Rainbow Pass
//  for it (all seven islands) and asks for the Sapphire.
Json CHAPTER16(){
    return {
        obj({
            {"id", "C16_01_CELIO_RUBY"}, {"chapter", 16},
            {"title", "One Island: Celio asks for the Ruby (a gem of the Sevii Islands)"},
            //  Celio stands where OneIsland_PokemonCenter_1F_EventScript_
            //  SetBillCelioReadyToLeavePos put him (setobjectxyperm: for good).
            {"state", obj({{"objects", obj({{"MAP_ONE_ISLAND_POKEMON_CENTER_1F",
                                             obj({{"LOCALID_CELIO", obj({{"x", 14}, {"y", 8}})}})}})}})},
            {"steps", L(heal(PC("VERMILION"), "LabToVermilionPC"), save())
                + vermilion_ferry(0, "MAP_ONE_ISLAND_HARBOR", "FerryToOneIsland") + L(
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "HarborToOneIslandPC"),
                talk("MAP_ONE_ISLAND_POKEMON_CENTER_1F", {.xy = CELIO_AT_MACHINE(), .mode = "talk", .label = "CelioRuby",
                                                          .alt_xy = CELIO_BY_STOOLS()}),
                cutscene(3000, 60000, "Celio: the Ruby"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_MT_EMBER_EXTERIOR", 1}, {"VAR_MAP_SCENE_ONE_ISLAND_POKEMON_CENTER_1F", 4}})},
                       {"script_tiles", {{"MAP_MT_EMBER_EXTERIOR", "MtEmber_Exterior_EventScript_OpenCave"}}}}),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "CelioToNurse"),
                save()
            )},
        }),
        obj({
            {"id", "C16_02_RUBY_PATH"}, {"chapter", 16},
            {"title", "Mt. Ember: the Rockets' password, the Ruby Path, the Ruby"},
            {"steps", {
                //  MtEmber_Exterior_EventScript_RocketPasswordScene (x 37-39, y 43).
                go("MAP_MT_EMBER_EXTERIOR", {{37, 43}, {38, 43}, {39, 43}}, "RocketPassword", {.trigger = true}),
                cutscene(3000, 60000, "The Rockets' password"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_MT_EMBER_EXTERIOR", 2}})}}),
                talk("MAP_MT_EMBER_EXTERIOR", {.obj = "LOCALID_MT_EMBER_GRUNT1", .mode = "battle", .label = "MtEmberGrunt1"}),
                cutscene(1500, 30000, "Grunt 1"),
                talk("MAP_MT_EMBER_EXTERIOR", {.obj = "LOCALID_MT_EMBER_GRUNT2", .mode = "battle", .label = "MtEmberGrunt2"}),
                //  MtEmber_Exterior_EventScript_DefeatedBothGrunts: they go.
                cutscene(1500, 30000, "Grunt 2, the Rockets leave"),
                setst({{"flags", {"FLAG_HIDE_MT_EMBER_EXTERIOR_ROCKETS"}}}),
                save(),
                //  Boulders (Strength) and rocks (Rock Smash) on B2F and B3F.
                go("MAP_MT_EMBER_RUBY_PATH_B2F", {{2, 7}}, "ToRubyPathB2F"),
                obj({{"boulder", obj({{"open_to", {{13, 8}, {14, 9}}}})}, {"label", "RubyPathB2F"}}),
                go("MAP_MT_EMBER_RUBY_PATH_B3F", {{2, 4}}, "ToRubyPathB3F"),
                obj({{"boulder", obj({{"open_to", {{5, 18}, {4, 19}, {6, 18}}}})}, {"label", "RubyPathB3F"}}),
                talk("MAP_MT_EMBER_RUBY_PATH_B5F", {.obj = "LOCALID_RUBY", .mode = "talk", .label = "Ruby"}),
                cutscene(1500, 30000, "The Ruby"),
                //  B3F and B2F load again on the way up: their boulders are back.
                setst({{"flags", {"FLAG_GOT_RUBY", "FLAG_HIDE_RUBY"}},
                       {"reset_objects", {"MAP_MT_EMBER_RUBY_PATH_B3F", "MAP_MT_EMBER_RUBY_PATH_B2F", "MAP_MT_EMBER_EXTERIOR"}}}),
                //  Up again: B3F from the stairs of B4F, its boulders out of the
                //  way to the stairs up (19, 19).
                go("MAP_MT_EMBER_RUBY_PATH_B3F", {{5, 18}}, "BackToRubyPathB3F"),
                obj({{"boulder", obj({{"open_to", {{19, 18}, {20, 19}}}})}, {"label", "RubyPathB3FBack"}}),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "RubyToOneIslandPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C16_03_RAINBOW_PASS"}, {"chapter", 16},
            {"title", "Celio: the Ruby in the machine, the Rainbow Pass; the Sapphire next"},
            {"steps", {
                //  OneIsland_PokemonCenter_1F_EventScript_GiveCelioRuby: "May I
                //  ask one more favor?" YES.
                talk("MAP_ONE_ISLAND_POKEMON_CENTER_1F", {.xy = CELIO_AT_MACHINE(), .mode = "yes", .label = "CelioGiveRuby",
                                                          .alt_xy = CELIO_BY_STOOLS()}),
                cutscene(3000, 90000, "The Rainbow Pass"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_ONE_ISLAND_POKEMON_CENTER_1F", 5}})}, {"flags", {"FLAG_SYS_SEVII_MAP_4567"}},
                       {"script_tiles", {{"MAP_ONE_ISLAND_POKEMON_CENTER_1F", "OneIsland_PokemonCenter_1F_EventScript_SetRubyMetatile"}}}}),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "CelioToNurse2"),
                save(),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 17
//  The Sapphire (the other gem): Four Island, Icefall Cave (HM07 Waterfall;
//  Lorelei and the poachers), Six Island (Ruin Valley, the Dotted Hole;
//  Gideon takes the Sapphire), Five Island (the Rocket Warehouse), and back
//  to Celio. With both gems in the Network Machine the roaming legendary
//  starts roaming (GiveCelioSapphire, InitRoamer).

//  The Seagallop with the Rainbow Pass (DrawSeagallopDestinationMenu):
//  page 0 lists four destinations, then "Other"; page 1 three of Four...
//  Seven. page0/page1: the row to pick (page1 -1: picked on page 0).
Json rainbow_ferry(const std::string& harbor_map, int page0, int page1, const std::string& dest_harbor, const std::string& label){
    Json steps = L(talk(harbor_map, {.xy = {8, 6}, .mode = "plain", .label = label}),
                   press("A", 1, 2500, label + "_Talk"));
    if (page0){
        steps.push_back(press("DOWN", page0, 500, label + "_Menu"));
    }
    steps.push_back(press("A", 1, 1500, label + "_Pick"));
    if (page1 >= 0){
        if (page1){
            steps.push_back(press("DOWN", page1, 500, label + "_Menu2"));
        }
        steps.push_back(press("A", 1, 1500, label + "_Pick2"));
    }
    return steps + L(cutscene(8000, 90000, "Ferry"), pos(dest_harbor, 8, 5));
}

//  Every starter has HM02 by now (the others since chapter 13:
//  get_fly_zapdos()): HM01, 02, 03, 04, 06, 07.
static int WATERFALL_RANK(const std::string&){
    return 6;
}
//  Who learns Waterfall. Of the Eevee line only VAPOREON (Charmander's
//  team) can: Bulbasaur's JOLTEON and Squirtle's FLAREON cannot ("JOLTEON and
//  WATERFALL are not compatible", testlog of 15 December 2026). Squirtle's
//  BLASTOISE, the lead, learns it in place of WATER PULSE (its weakest move
//  is BITE, its only one that Lorelei's LAPRAS does not absorb). In
//  Bulbasaur's team only LAPRAS can: it knows Surf, Strength and Rock Smash
//  (all still needed: the Sun Stone's boulders, the rocks of chapter 20), so
//  Waterfall takes the place of its one other move (ICE BEAM).
static int WATERFALL_SLOT(const std::string& starter){
    if (starter == "BULBASAUR"){
        return LAPRAS_SLOT(starter);
    }
    if (starter == "SQUIRTLE"){
        return 1;
    }
    return EEVEE_SLOT(starter);
}

Json CHAPTER17(){
    return {
        obj({
            {"id", "C17_01_ICEFALL_CAVE"}, {"chapter", 17},
            {"title", "Four Island, Icefall Cave: thin ice, HM07 Waterfall"},
            {"steps", rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 3, -1, "MAP_FOUR_ISLAND_HARBOR", "FerryToFourIsland") + L(
                //  The first step on Four Island: the rival comes, talks and
                //  leaves (FourIsland_EventScript_RivalScene, VAR 0), the player
                //  steps left to watch him go (PlayerWatchRivalExit): one tile
                //  left of the arrival (10, 28), facing right.
                go("MAP_FOUR_ISLAND", {{10, 28}}, "HarborToFourIsland"),
                cutscene(3000, 60000, "The rival on Four Island"),
                pos("MAP_FOUR_ISLAND", 9, 28, "right"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_FOUR_ISLAND", 1}})}, {"flags", {"FLAG_HIDE_FOUR_ISLAND_RIVAL"}}})
                //  ESCAPE ROPEs: out of Icefall Cave and Cerulean Cave.
            ) + ropes("MAP_FOUR_ISLAND_MART", 2) + L(
                heal("MAP_FOUR_ISLAND_POKEMON_CENTER_1F", "HarborToFourIslandPC"),
                save(),
                //  1F: over the thin ice up to the thin ice (8, 3), a step back,
                //  onto it again: it breaks, the fall to B1F
                //  (FourIsland_IcefallCave_1F_EventScript_FallDownHole).
                go("MAP_FOUR_ISLAND_ICEFALL_CAVE_1F", {{8, 3}}, "ToThinIce"),
                go("MAP_FOUR_ISLAND_ICEFALL_CAVE_1F", {{8, 4}}, "OffTheThinIce"),
                //  B1F: the ladder (12, 3) up to the north-east of 1F, the thin
                //  ice (16, 9) there twice: the fall onto the ice of B1F (16, 9),
                //  from where it slides to the ladder up to the HM07 corner.
                go("MAP_FOUR_ISLAND_ICEFALL_CAVE_1F", {{16, 9}}, "ToThinIce2"),
                go("MAP_FOUR_ISLAND_ICEFALL_CAVE_1F", {{16, 8}}, "OffTheThinIce2"),
                talk("MAP_FOUR_ISLAND_ICEFALL_CAVE_1F", {.xy = {12, 16}, .mode = "talk", .label = "HM07"}),
                cutscene(1000, 20000, "HM07"),
                setst({{"flags", {"FLAG_HIDE_FOUR_ISLAND_ICEFALL_CAVE_1F_HM07"}}})
            ) + each(STARTERS, [](const std::string& v){
                return only(L(v), L(obj({
                    {"teach", obj({{"hm_rank", WATERFALL_RANK(v)}, {"party_slot", WATERFALL_SLOT(v)},
                                   {"move", v == "SQUIRTLE" ? "WATERFALL|WATER PULSE" : "WATERFALL"}, {"forget", -1}})},
                    {"label", "Teach WATERFALL"},
                })));
            }) + L(
                setst({{"abilities", obj({{"waterfall", true}})}}),
                save()
            )},
        }),
        obj({
            {"id", "C17_02_LORELEI"}, {"chapter", 17},
            {"title", "Icefall Cave: up the waterfall, Lorelei and the poachers"},
            {"steps", {
                //  FourIsland_IcefallCave_Back_EventScript_LoreleiRocketsScene
                //  (x 11-13, y 18): from (12, 18) the player walks up 2, right,
                //  up (PlayerToRockets); a Rocket fights.
                go("MAP_FOUR_ISLAND_ICEFALL_CAVE_BACK", {{12, 18}}, "LoreleiScene", {.trigger = true}),
                cutscene(5000, 300000, "Lorelei and the poachers"),
                setst({{"flags", {"FLAG_HIDE_RUIN_VALLEY_SCIENTIST", "FLAG_HIDE_ICEFALL_CAVE_ROCKETS"}},
                       {"clear_flags", {"FLAG_HIDE_LORELEI_IN_HER_HOUSE"}},
                       {"vars", obj({{"VAR_MAP_SCENE_ICEFALL_CAVE_BACK", 1}})}}),
                pos("MAP_FOUR_ISLAND_ICEFALL_CAVE_BACK", 13, 15, "left"),
                heal("MAP_FOUR_ISLAND_POKEMON_CENTER_1F", "IcefallToFourIslandPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C17_03_DOTTED_HOLE"}, {"chapter", 17},
            {"title", "Six Island: Ruin Valley, the Dotted Hole, the Sapphire (Gideon takes it)"},
            {"steps", rainbow_ferry("MAP_FOUR_ISLAND_HARBOR", 4, 1, "MAP_SIX_ISLAND_HARBOR", "FerryToSixIsland") + L(
                //  The first step into Six Island's Pokemon Center: the rival
                //  again (SixIsland_PokemonCenter_1F_EventScript_RivalScene, VAR
                //  0), the player steps left to let him go: (6, 8), facing right.
                go("MAP_SIX_ISLAND_POKEMON_CENTER_1F", {{7, 8}}, "HarborToSixIslandPC"),
                cutscene(3000, 60000, "The rival in Six Island's Pokemon Center"),
                pos("MAP_SIX_ISLAND_POKEMON_CENTER_1F", 6, 8, "right"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_SIX_ISLAND_POKEMON_CENTER_1F", 1}, {"VAR_MAP_SCENE_FOUR_ISLAND", 1}})},
                       {"flags", {"FLAG_HIDE_SIX_ISLAND_POKECENTER_RIVAL"}}}),
                heal("MAP_SIX_ISLAND_POKEMON_CENTER_1F", "ToSixIslandNurse"),
                save(),
                //  CutMoveRuinValleyCheck: CUT from the party menu at (24, 25),
                //  facing north; the door opens (CutMoveOpenDottedHoleDoor).
                //  Squirtle's CUT is with its helper in slot 2.
                go("MAP_SIX_ISLAND_RUIN_VALLEY", {{24, 25}}, "ToDottedHoleDoor")
            ) + each(STARTERS, [](const std::string& v){
                return only({v}, L(obj({{"field_move", "CUT"}, {"slot", CUT_SLOT(v)}, {"face", "up"}, {"label", "Cut the braille"}})));
            }) + L(
                cutscene(2000, 20000, "The door opens"),
                setst({{"flags", {"FLAG_USED_CUT_ON_RUIN_VALLEY_BRAILLE"}},
                       {"script_tiles", {{"MAP_SIX_ISLAND_RUIN_VALLEY", "SixIsland_RuinValley_EventScript_OpenDottedHoleDoor"}}}}),
                //  SixIsland_DottedHole_SapphireRoom_EventScript_Sapphire.
                talk("MAP_SIX_ISLAND_DOTTED_HOLE_SAPPHIRE_ROOM", {.obj = "LOCALID_SAPPHIRE", .mode = "talk", .label = "Sapphire"}),
                cutscene(5000, 120000, "Gideon takes the Sapphire"),
                setst({{"flags", {"FLAG_HIDE_SAPPHIRE", "FLAG_HIDE_DOTTED_HOLE_SCIENTIST", "FLAG_LEARNED_YES_NAH_CHANSEY"}}}),
                heal("MAP_SIX_ISLAND_POKEMON_CENTER_1F", "DottedHoleToSixIslandPC"),
                save()
            )},
        }),
        obj({
            {"id", "C17_04_ROCKET_WAREHOUSE"}, {"chapter", 17},
            {"title", "Five Island: the Rocket Warehouse, Gideon, the Sapphire back"},
            {"steps", rainbow_ferry("MAP_SIX_ISLAND_HARBOR", 4, 1, "MAP_FIVE_ISLAND_HARBOR", "FerryToFiveIsland") + L(
                heal("MAP_FIVE_ISLAND_POKEMON_CENTER_1F", "HarborToFiveIslandPC"),
                save(),
                //  FiveIsland_Meadow_EventScript_WarehouseDoor: both passwords.
                talk("MAP_FIVE_ISLAND_MEADOW", {.xy = {12, 21}, .mode = "talk", .label = "WarehouseDoor"}),
                cutscene(2000, 20000, "The door opens"),
                setst({{"flags", {"FLAG_UNLOCKED_ROCKET_WAREHOUSE"}},
                       {"script_tiles", {{"MAP_FIVE_ISLAND_MEADOW", "FiveIsland_Meadow_EventScript_SetWarehouseDoorUnlocked"}}}}),
                //  Through the spinners to FiveIsland_RocketWarehouse_EventScript_
                //  Admin2Trigger (x 22-24, y 11): the admin turns, sees the
                //  player, fights; then all the Rockets leave.
                go("MAP_FIVE_ISLAND_ROCKET_WAREHOUSE", {{22, 11}, {23, 11}, {24, 11}}, "ToTheAdmins", {.trigger = true}),
                cutscene(3000, 300000, "The admin fights, the Rockets leave"),
                setst({{"flags", {"FLAG_HIDE_FIVE_ISLAND_ROCKETS", "FLAG_DEFEATED_ROCKETS_IN_WAREHOUSE"}},
                       {"vars", obj({{"VAR_MAP_SCENE_ROCKET_WAREHOUSE", 1}})}}),
                //  Gideon (27, 4): FiveIsland_RocketWarehouse_EventScript_DefeatedGideon.
                talk("MAP_FIVE_ISLAND_ROCKET_WAREHOUSE", {.xy = {27, 4}, .mode = "battle", .label = "Gideon"}),
                cutscene(2000, 60000, "The Sapphire"),
                setst({{"flags", {"FLAG_RECOVERED_SAPPHIRE"}}}),
                heal("MAP_FIVE_ISLAND_POKEMON_CENTER_1F", "WarehouseToFiveIslandPC"),
                save()
            )},
        }),
        obj({
            {"id", "C17_05_NETWORK_MACHINE"}, {"chapter", 17},
            {"title", "One Island: the Sapphire for Celio; the roaming legendary is out"},
            {"steps", rainbow_ferry("MAP_FIVE_ISLAND_HARBOR", 1, -1, "MAP_ONE_ISLAND_HARBOR", "FerryToOneIsland") + L(
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "HarborToOneIslandPC"),
                talk("MAP_ONE_ISLAND_POKEMON_CENTER_1F", {.xy = CELIO_AT_MACHINE(), .mode = "talk", .label = "CelioSapphire",
                                                          .alt_xy = CELIO_BY_STOOLS()}),
                cutscene(5000, 120000, "The Network Machine works"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_ONE_ISLAND_POKEMON_CENTER_1F", 6}})},
                       {"flags", {"FLAG_SYS_CAN_LINK_WITH_RS", "FLAG_HIDE_CERULEAN_CAVE_GUARD", "FLAG_HIDE_LORELEI_IN_HER_HOUSE"}}}),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "CelioToNurse3"),
                save()
            )},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 18
//  The roaming legendary (Suicune for the Charmander player; Entei,
//  Raikou with the other starters): on one of the Kanto routes, it moves
//  with every map change (RoamerMove). On its route a wild battle is it one
//  time in four. It flees on its first turn: the MASTER BALL at once.
Json CHAPTER18(){
    Json ferry_steps = rainbow_ferry("MAP_ONE_ISLAND_HARBOR", 0, -1, "MAP_VERMILION_CITY", "FerryToVermilion");
    ferry_steps.items().pop_back();
    return L(
        obj({
            {"id", "C18_01_SUICUNE"}, {"chapter", 18},
            {"title", "The roaming Suicune: Route 10, the MASTER BALL"},
            {"steps", ferry_steps + L(
                pos("MAP_VERMILION_CITY", 23, 32),
                heal(PC("ROUTE10"), "ToRoute10PC"),
                save(),
                //  The grass north of the Pokemon Center; in and out of it every
                //  3 battles.
                obj({{"roam", obj({{"map", "MAP_ROUTE10"}, {"tiles", rect(6, 6, 16, 10)}, {"species", {"suicune", "entei", "raikou"}},
                                   {"building", PC("ROUTE10")}, {"per_cycle", 3}, {"minutes", 360}})},
                     {"label", "RoamingLegendary"}}),
                heal(PC("ROUTE10"), "SuicuneToRoute10PC"),
                save()
            )},
        })
    );
}


//  ---------------------------------------------------------------- chapter 19
//  Mewtwo. Cerulean Cave opens when Celio has the Sapphire (C17_05:
//  FLAG_HIDE_CERULEAN_CAVE_GUARD). Level 70, catch rate 3, the Master Ball
//  went to Suicune: weakened, then Ultra Balls (Fuchsia City, as many as the
//  money allows) (CeruleanCave_B1F_EventScript_Mewtwo).
Json CHAPTER19(){
    return L(
        obj({
            {"id", "C19_01_MEWTWO"}, {"chapter", 19},
            {"title", "Mewtwo in Cerulean Cave (weakened, Ultra Balls)"},
            {"steps", L(
                heal(PC("FUCHSIA"), "ToFuchsiaPC")
                //  MAX REPELs first: the way to Mewtwo, some 290 steps through
                //  the cave (the second one where the first ends).
            ) + max_repels("MAP_FUCHSIA_CITY_MART", 2) + buy("MAP_FUCHSIA_CITY_MART", {2, 3}, 0, 0, "BuyUltraBalls") + L(
                heal(PC("CERULEAN"), "FuchsiaToCeruleanPC"),
                save(),
                go("MAP_CERULEAN_CAVE_B1F", {{7, 13}}, "ToMewtwo"),
                save()
            ) + legendary("MAP_CERULEAN_CAVE_B1F", {7, 12}, {"FLAG_FOUGHT_MEWTWO", "FLAG_HIDE_MEWTWO"}, "Mewtwo",
                          {.weaken = true}) + L(
                heal(PC("CERULEAN"), "CaveToCeruleanPC"),
                save()
            )},
        })
    );
}



}
}
}
