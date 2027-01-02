/*  FRLG Story Generator: chapter 3 of the Pokemon Emerald story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  From the POKeMON CENTER of Slateport City (the DEVON GOODS are with CAPT.
 *  STERN) over Route 110 to Mauville City, the DYNAMO BADGE, and through the
 *  Fiery Path to Fallarbor Town. Made of the scripts of pret/pokeemerald, like
 *  Spec_Emerald.cpp.
 *
 */

#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecEmeraldHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


//  Floor without a barrier (collision 0, MB_NORMAL).
static Json open_tiles(std::initializer_list<const char*> list){
    Json out = Json::object();
    for (const char* t : list){
        out[t] = obj({{"collision", 0}, {"behavior", 0}});
    }
    return out;
}


//  ---------------------------------------------------------------- chapter 3
//  PROF. BIRCH and MAY on Route 110 -> ROCK SMASH, WALLY and WATTSON in
//  Mauville -> Route 111 -> Route 112 -> Fiery Path -> Route 113 -> Fallarbor.
Json CHAPTER3(){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C3_01_TRAIN_MAY"}, {"chapter", 3},
        {"title", "Train on Route 110 for MAY"},
        //  The grass at the south end, before PROF. BIRCH and the trainers.
        {"steps", plus(grind_all_rse("RIVAL2", "MAP_ROUTE110", rect(9, 93, 14, 97), PC_OF("SLATEPORT"), "GrindRoute110"), save())},
    }));
    segs.push_back(obj({
        {"id", "C3_02_ROUTE_110"}, {"chapter", 3},
        {"title", "Route 110: PROF. BIRCH and MAY, to Mauville City"},
        {"steps", L(
            //  Route110_EventScript_BirchScene1..4 (7..10,85): the only way
            //  north. He registers in the POKeNAV and leaves; the player
            //  stays on his tile.
            go("MAP_ROUTE110", tiles({{7, 85}, {8, 85}, {9, 85}, {10, 85}}), "ToProfBirch", {.trigger = true}),
            cutscene(6000, 60000, "PROF. BIRCH registers in the POKeNAV"),
            setst({
                {"vars", obj({{"VAR_REGISTER_BIRCH_STATE", 2}})},
                {"flags", strings({"FLAG_ENABLE_PROF_BIRCH_MATCH_CALL", "FLAG_HIDE_ROUTE_110_BIRCH"})},
            }),
            //  Below the CYCLING ROAD. ISABEL and KALEB look at each other
            //  over the two tiles of the way (8..9,76): one fights right after
            //  the other. TIMMY looks left and right over all of (30..36,69):
            //  he is talked to from below, where he does not look.
            talk("MAP_ROUTE110", {.obj = "29", .mode = "battle", .label = "Timmy", .dirs = strings({"up"})}),
            //  Back to the nurse: with what the three trainers leave of the HP
            //  most battles with MAY are lost (rse-sim). Then a save in front of
            //  her, as the way from Slateport takes longer than a save.
            //  (Under the CYCLING ROAD on row 71: on row 70 the planner sees
            //  JASMINE, who rides above, in the way.)
            go("MAP_ROUTE110", tiles({{21, 71}}), "TimmyToSlateportPC_ToRoad"),
            heal(PC_OF("SLATEPORT"), "TimmyToSlateportPC"),
            go("MAP_ROUTE110", tiles({{33, 57}, {34, 57}, {35, 57}}), "InFrontOfMay"),
            save(),
            //  Route110_EventScript_RivalTrigger1..3 (33..35,56): MAY has the
            //  starter that beats ours (level 20).
            go("MAP_ROUTE110", tiles({{33, 56}, {34, 56}, {35, 56}}), "ToMayRoute110", {.trigger = true}),
            cutscene(3000, 60000, "MAY comes"),
            battle("MAY (Route 110)", 40000),
            //  The ITEMFINDER; she leaves on her bike.
            cutscene(6000, 60000, "MAY gives the ITEMFINDER"),
            setst({
                {"vars", obj({{"VAR_ROUTE110_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_ROUTE_110_RIVAL", "FLAG_HIDE_ROUTE_110_RIVAL_ON_BIKE"})},
            }),
            //  To the nurse again and a save: two more trainers come, and MAY
            //  need not be beaten twice.
            go("MAP_ROUTE110", tiles({{21, 71}}), "MayToSlateportPC_ToRoad"),
            heal(PC_OF("SLATEPORT"), "MayToSlateportPC"),
            save(),
            //  EDWARD and ALYSSA close the way north (4..5,39) like ISABEL
            //  and KALEB; the other trainers are on the CYCLING ROAD or off
            //  the way.
            heal(PC_OF("MAUVILLE"), "Route110ToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_03_ROCK_SMASH_WALLY"}, {"chapter", 3},
        {"title", "Mauville City: ROCK SMASH, the battle with WALLY"},
        {"steps", L(
            //  MauvilleCity_House1_EventScript_RockSmashDude. He gives HM06
            //  without a condition; the move breaks rocks with the DYNAMO BADGE.
            talk("MAP_MAUVILLE_CITY_HOUSE1", {.xy = xy(4, 4), .label = "RockSmashGuy"}),
            setst({{"flags", strings({"FLAG_RECEIVED_HM_ROCK_SMASH", "FLAG_HIDE_ROUTE_111_ROCK_SMASH_TIP_GUY"})}}),
            teach(6, 1, "ROCK SMASH", "Teach ROCK SMASH"),
            //  MauvilleCity_EventScript_Wally: he stands in front of the door
            //  of the gym until he has lost. YES to his question. From below
            //  the player stays on his tile and SCOTT comes after him
            //  (MauvilleCity_EventScript_DefeatedWally); at the end the player
            //  looks at him leaving (MauvilleCity_Movement_PlayerWatchScottExitNorth).
            talk("MAP_MAUVILLE_CITY", {.obj = "LOCALID_MAUVILLE_WALLY", .mode = "yes", .label = "Wally", .dirs = strings({"up"})}),
            battle("WALLY (Mauville City)", 40000),
            cutscene(12000, 90000, "WALLY goes to Verdanturf, SCOTT"),
            setst({
                {"flags", strings({"FLAG_HIDE_MAUVILLE_CITY_WALLY", "FLAG_HIDE_MAUVILLE_CITY_WALLYS_UNCLE",
                                   "FLAG_HIDE_MAUVILLE_CITY_SCOTT", "FLAG_DEFEATED_WALLY_MAUVILLE",
                                   "FLAG_ENABLE_FIRST_WALLY_POKENAV_CALL"})},
                {"clear_flags", strings({"FLAG_HIDE_VERDANTURF_TOWN_WANDAS_HOUSE_WALLY",
                                         "FLAG_HIDE_VERDANTURF_TOWN_WANDAS_HOUSE_WALLYS_UNCLE"})},
                {"vars", obj({{"VAR_WALLY_CALL_STEP_COUNTER", 0}})},
            }),
            pos("MAP_MAUVILLE_CITY", 8, 7, "left"),
            heal(PC_OF("MAUVILLE"), "WallyToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_04_MAUVILLE_GYM"}, {"chapter", 3},
        {"title", "The trainers of the Mauville Gym"},
        {"steps", L(
            //  Next door to the nurse, and with them no starter needs to train
            //  for WATTSON on Route 117: 6 to 14 minutes less (rse-sim).
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "2", .mode = "battle", .label = "Vivian"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "4", .mode = "battle", .label = "Kirk"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "3", .mode = "battle", .label = "Ben"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "1", .mode = "battle", .label = "Shawn"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "6", .mode = "battle", .label = "Angelo"}),
            heal(PC_OF("MAUVILLE"), "GymToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_05_WATTSON"}, {"chapter", 3},
        {"title", "Defeat WATTSON (Dynamo Badge)"},
        {"steps", L(
            //  The gym: green barriers are on, red ones off; each floor switch
            //  turns all of them around. The way: past the green barrier of
            //  the entrance on the left, BEN (beaten before), then switch 3
            //  (3,9) (MauvilleCity_Gym_EventScript_Switch3): the green barrier
            //  in front of WATTSON goes off. Not over switch 2 (4,12).
            go("MAP_MAUVILLE_CITY_GYM", tiles({{3, 9}}), "ToSwitch3", {.trigger = true}),
            cutscene(1000, 15000, "The barriers change"),
            setst({
                {"flags", strings({"FLAG_MAUVILLE_GYM_BARRIERS_STATE"})},
                {"vars", obj({{"VAR_MAUVILLE_GYM_STATE", 3}})},
                {"script_tiles", L(strings({"MAP_MAUVILLE_CITY_GYM", "MauvilleCity_Gym_EventScript_SetAltBarriers"}))},
            }),
            //  Save after the switch: MauvilleCity_Gym_OnLoad sets the barriers
            //  from FLAG_MAUVILLE_GYM_BARRIERS_STATE.
            go("MAP_MAUVILLE_CITY_GYM", tiles({{5, 4}}), "InFrontOfWattson"),
            save(),
            //  MauvilleCity_Gym_EventScript_Wattson.
            talk("MAP_MAUVILLE_CITY_GYM", {.xy = xy(5, 2), .mode = "battle", .label = "Wattson", .dirs = strings({"up"})}),
            cutscene(3000, 60000, "Dynamo Badge + TM34, WATTSON registers in the POKeNAV"),
            //  Save at once: a failure on the way out must not cost the badge.
            save(),
            //  MauvilleCity_Gym_EventScript_WattsonDefeated (TM34 SHOCK WAVE);
            //  the other trainers do not fight any more
            //  (Common_EventScript_SetGymTrainers) and all barriers are off
            //  (src/field_specials.c, MauvilleGymDeactivatePuzzle).
            setst({
                {"flags", strings({"FLAG_DEFEATED_MAUVILLE_GYM", "FLAG_BADGE03_GET", "FLAG_RECEIVED_TM_SHOCK_WAVE",
                                   "FLAG_ENABLE_WATTSON_MATCH_CALL"})},
                {"clear_flags", strings({"FLAG_HIDE_VERDANTURF_TOWN_SCOTT"})},
                {"vars", obj({{"VAR_SLATEPORT_OUTSIDE_MUSEUM_STATE", 3}, {"VAR_PETALBURG_GYM_STATE", 5}})},
                {"tiles", placed("MAP_MAUVILLE_CITY_GYM", open_tiles({
                    "3,12", "3,13", "4,11", "5,11", "7,11", "8,11", "4,7", "5,7",
                    "4,14", "5,14", "1,11", "2,11", "6,9", "6,10",
                }))},
                {"defeated", defeated("MAP_MAUVILLE_CITY_GYM", {"1", "2", "3", "4", "6"})},
                {"abilities", obj({{"rock_smash", true}})},
            }),
            heal(PC_OF("MAUVILLE"), "WattsonToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_06_FIERY_PATH"}, {"chapter", 3},
        {"title", "Route 111, Route 112 and the Fiery Path"},
        {"steps", L(
            //  One of the two rocks above the house of the WINSTRATE family
            //  (they fight only when the player goes in). They are back on
            //  each visit (FLAG_TEMP_11, FLAG_TEMP_12).
            smash("MAP_ROUTE111", 19, 100, "Route111Rock"),
            //  IRENE and TRAVIS look around where the way is narrow: they are
            //  talked to. The desert north of them needs the GO-GOGGLES
            //  (Route111_EventScript_ViciousSandstormTriggerUp); the way west is before it.
            talk("MAP_ROUTE111", {.obj = "27", .mode = "battle", .label = "Irene"}),
            talk("MAP_ROUTE111", {.obj = "28", .mode = "battle", .label = "Travis"}),
            //  Route 112: LARRY sees the player on the way, TRENT is talked to
            //  and registers in the POKeNAV (Route112_EventScript_RegisterTrent).
            //  Team Magma stands in front of the CABLE CAR, not on the way.
            talk("MAP_ROUTE112", {.obj = "4", .mode = "battle", .label = "Trent"}),
            cutscene(2000, 30000, "TRENT registers in the POKeNAV"),
            //  Through the Fiery Path; its STRENGTH boulders are off the way.
            //  FieryPath_OnTransition.
            go("MAP_FIERY_PATH", tiles({{25, 4}}), "ThroughFieryPath"),
            setst({
                {"flags", strings({"FLAG_LANDMARK_FIERY_PATH", "FLAG_HIDE_VERDANTURF_TOWN_SCOTT"})},
                {"clear_flags", strings({"FLAG_HIDE_FALLARBOR_TOWN_BATTLE_TENT_SCOTT"})},
            }),
            //  The north side of Route 112: BRYANT and SHAYLA watch the three
            //  tiles of the way (31,8..10) from both ends.
            talk("MAP_ROUTE112", {.obj = "12", .mode = "battle", .label = "Bryant"}),
            talk("MAP_ROUTE112", {.obj = "13", .mode = "battle", .label = "Shayla"}),
            //  WILTON looks down and left over the tiles below the ledges
            //  (7..9,27), the only way north.
            talk("MAP_ROUTE111", {.obj = "31", .mode = "battle", .label = "Wilton"}),
            cutscene(2000, 30000, "WILTON registers in the POKeNAV"),
            //  Route111_OldLadysRestStop_EventScript_OldLady heals the team:
            //  YES to a rest, NO to another one.
            talk("MAP_ROUTE111_OLD_LADYS_REST_STOP", {.xy = xy(6, 3), .mode = "plain", .label = "OldLady"}),
            cutscene(15000, 60000, "A rest at the old lady's", {.answer = "YES,NO", .heals = true}),
            //  Route111_EventScript_SecretPowerMan (13,20), "Do you want it?"
            //  YES: TM43, then he walks away.
            only(strings({"TREECKO", "TORCHIC"}), L(
                talk("MAP_ROUTE111", {.obj = "32", .mode = "yes", .label = "SecretPowerMan"}),
                cutscene(4000, 60000, "The man with SECRET POWER leaves"),
                setst({
                    {"flags", strings({"FLAG_RECEIVED_SECRET_POWER", "FLAG_HIDE_ROUTE_111_SECRET_POWER_MAN"})},
                    {"clear_flags", strings({"FLAG_HIDE_SLATEPORT_CITY_TM_SALESMAN"})},
                }),
                teach_tm(1, "SECRET POWER")
            )),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_07_FALLARBOR"}, {"chapter", 3},
        {"title", "Route 113 to Fallarbor Town"},
        {"steps", L(
            //  MADELINE turns around in the middle of the way: all tiles of
            //  x = 51 are in her sight. The twins TORI and TIA do not fight
            //  against one Pokemon. SOPHIE and COBY walk up and down on x = 7
            //  and may see the player when he crosses their line.
            talk("MAP_ROUTE113", {.obj = "4", .mode = "battle", .label = "Madeline"}),
            cutscene(2000, 30000, "MADELINE registers in the POKeNAV"),
            heal(PC_OF("FALLARBOR"), "Route113ToFallarborPC"),
            save()
        )},
    }));
    return segs;
}



}
}
}
}
