/*  FRLG Story Generator: chapter 3 of the Ruby and Sapphire story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From the POKeMON CENTER of Slateport City (the DEVON GOODS are with CAPT.
 *  STERN) over Route 110 to Mauville City, the DYNAMO BADGE, and through the
 *  Fiery Path to Fallarbor Town. Made of the scripts of pret/pokeruby, like
 *  Spec_RubyStory.cpp.
 *
 */

#include "Spec.h"
#include "SpecRubyHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


//  Floor without a barrier (collision 0, MB_NORMAL).
static Json open_tiles(std::initializer_list<const char*> list){
    Json out = Json::object();
    for (const char* t : list){
        out[t] = obj({{"collision", 0}, {"behavior", 0}});
    }
    return out;
}


//  ---------------------------------------------------------------- chapter 3
//  MAY on Route 110 -> ROCK SMASH, WALLY and WATTSON in Mauville -> Route 111
//  -> Route 112 -> Fiery Path -> Route 113 -> Fallarbor.
//  PROF. BIRCH does not come to Route 110, nobody registers in the POKeNAV, and
//  the grunts of the evil team are off the bridge
//  (FLAG_HIDE_EVIL_TEAM_ROUTE110, set by CAPT. STERN's script).
Json CHAPTER3(Version version){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C3_01_TRAIN_MAY"}, {"chapter", 3},
        {"title", "Train on Route 110 for MAY"},
        //  The grass at the south end, before the trainers.
        {"steps", plus(grind_all_rs(version, "RIVAL2", "MAP_ROUTE110", rect(9, 93, 14, 97), PC_OF("SLATEPORT"), "GrindRoute110"), save())},
    }));
    segs.push_back(obj({
        {"id", "C3_02_ROUTE_110"}, {"chapter", 3},
        {"title", "Route 110: MAY, to Mauville City"},
        {"steps", L(
            //  Below the CYCLING ROAD. ISABEL looks left over (7..10,73); the
            //  way goes past her on the left. TIMMY looks left and right over
            //  all of (30..36,69): he is talked to from below, where he does
            //  not look.
            talk("MAP_ROUTE110", {.obj = "29", .mode = "battle", .label = "Timmy", .dirs = strings({"up"})}),
            //  Back to the nurse, for MAY with all the HP. Then a save in front
            //  of her, as the way from Slateport takes longer than a save.
            //  (Under the CYCLING ROAD on row 71: on row 70 the planner sees
            //  JASMINE, who rides above, in the way.)
            go("MAP_ROUTE110", tiles({{21, 71}}), "TimmyToSlateportPC_ToRoad"),
            heal(PC_OF("SLATEPORT"), "TimmyToSlateportPC"),
            go("MAP_ROUTE110", tiles({{33, 57}, {34, 57}, {35, 57}}), "InFrontOfMay"),
            save(),
            //  Route110_EventScript_14FD13, 14FD1E, 14FD29 (33..35,56): MAY has
            //  the starter that beats ours (level 20) and two others (level 18).
            go("MAP_ROUTE110", tiles({{33, 56}, {34, 56}, {35, 56}}), "ToMayRoute110", {.trigger = true}),
            cutscene(3000, 60000, "MAY comes"),
            battle("MAY (Route 110)", 40000),
            //  Route110_EventScript_14FEA5: the ITEMFINDER; she leaves on her
            //  bike (Route110_EventScript_14FEB2). The player does not move.
            cutscene(6000, 60000, "MAY gives the ITEMFINDER"),
            setst({
                {"vars", obj({{"VAR_ROUTE110_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_RIVAL_ROUTE110", "FLAG_HIDE_RIVAL_ON_BIKE_ROUTE110"})},
            }),
            //  To the nurse again and a save: two more trainers come, and MAY
            //  need not be beaten twice.
            go("MAP_ROUTE110", tiles({{21, 71}}), "MayToSlateportPC_ToRoad"),
            heal(PC_OF("SLATEPORT"), "MayToSlateportPC"),
            save(),
            //  EDWIN (23,40) turns down, up and right over the three tiles of
            //  the way, EDWARD (5,39) turns around next to the two tiles of the
            //  way north: they are talked to. The other trainers are on the
            //  CYCLING ROAD or off the way.
            talk("MAP_ROUTE110", {.obj = "13", .mode = "battle", .label = "Edwin"}),
            talk("MAP_ROUTE110", {.obj = "11", .mode = "battle", .label = "Edward"}),
            heal(PC_OF("MAUVILLE"), "Route110ToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_03_ROCK_SMASH_WALLY"}, {"chapter", 3},
        {"title", "Mauville City: ROCK SMASH, the battle with WALLY"},
        {"steps", L(
            //  MauvilleCity_House1_EventScript_RockSmashHMMan. He gives HM06
            //  without a condition; the move breaks rocks with the DYNAMO BADGE.
            talk("MAP_MAUVILLE_CITY_HOUSE1", {.xy = xy(4, 4), .label = "RockSmashGuy"}),
            setst({{"flags", strings({"FLAG_RECEIVED_HM06"})}}),
            teach(6, 1, "ROCK SMASH", "Teach ROCK SMASH"),
            //  MauvilleCity_EventScript_Wally: he stands in front of the door
            //  of the gym until he has lost. YES to his question. From below
            //  the player stays on his tile; at the end he looks down, at the
            //  uncle (MauvilleCity_EventScript_WallyAndUncleExitNorth).
            talk("MAP_MAUVILLE_CITY", {.obj = "5", .mode = "yes", .label = "Wally", .dirs = strings({"up"})}),
            battle("WALLY (Mauville City)", 40000),
            cutscene(12000, 90000, "WALLY goes to Verdanturf"),
            //  MauvilleCity_EventScript_DefeatedWally.
            setst({
                {"flags", strings({"FLAG_HIDE_WALLY_MAUVILLE", "FLAG_HIDE_WALLY_FATHER_MAUVILLE",
                                   "FLAG_DEFEATED_WALLY_MAUVILLE"})},
                {"clear_flags", strings({"FLAG_HIDE_WALLY_WANDAS_HOUSE", "FLAG_HIDE_WALLY_FATHER_WANDAS_HOUSE"})},
            }),
            pos("MAP_MAUVILLE_CITY", 8, 7, "down"),
            heal(PC_OF("MAUVILLE"), "WallyToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_04_MAUVILLE_GYM"}, {"chapter", 3},
        {"title", "The trainers of the Mauville Gym"},
        {"steps", L(
            //  Next door to the nurse, and experience for WATTSON. All four can
            //  be reached before a switch is pressed: KIRK and BEN on the left,
            //  then past the red barrier that is off at (4..5,11). VIVIAN stands
            //  next to switch 2 (8,11): she is talked to from above.
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "4", .mode = "battle", .label = "Kirk"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "3", .mode = "battle", .label = "Ben"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "1", .mode = "battle", .label = "Shawn"}),
            talk("MAP_MAUVILLE_CITY_GYM", {.obj = "2", .mode = "battle", .label = "Vivian", .dirs = strings({"down"})}),
            heal(PC_OF("MAUVILLE"), "GymToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_05_WATTSON"}, {"chapter", 3},
        {"title", "Defeat WATTSON (Dynamo Badge)"},
        {"steps", L(
            //  The gym: green barriers are on, red ones off; each floor switch
            //  turns all of them around (MauvilleGymSpecial2 in
            //  src/field_specials.c). The way: up on the left to switch 1 (0,9)
            //  (MauvilleCity_Gym_EventScript_Switch1): the green barrier in
            //  front of WATTSON (4..5,8) goes off. Not over switch 3 (4,15) at
            //  the entrance, nor over switch 2 (8,11).
            go("MAP_MAUVILLE_CITY_GYM", tiles({{0, 9}}), "ToSwitch1", {.trigger = true}),
            cutscene(1000, 15000, "The barriers change"),
            setst({
                {"flags", strings({"FLAG_MAUVILLE_GYM_BARRIERS_STATE"})},
                {"vars", obj({{"VAR_MAUVILLE_GYM_STATE", 1}})},
                {"script_tiles", L(strings({"MAP_MAUVILLE_CITY_GYM", "MauvilleCity_Gym_EventScript_SetAltBarriers"}))},
            }),
            //  Save after the switch: MauvilleCity_Gym_OnLoad sets the barriers
            //  from FLAG_MAUVILLE_GYM_BARRIERS_STATE.
            go("MAP_MAUVILLE_CITY_GYM", tiles({{4, 4}}), "InFrontOfWattson"),
            save(),
            //  MauvilleCity_Gym_EventScript_Wattson.
            talk("MAP_MAUVILLE_CITY_GYM", {.xy = xy(4, 3), .mode = "battle", .label = "Wattson", .dirs = strings({"up"})}),
            cutscene(3000, 60000, "Dynamo Badge + TM34"),
            //  Save at once: a failure on the way out must not cost the badge.
            save(),
            //  MauvilleCity_Gym_EventScript_WattsonDefeated (TM34 SHOCK WAVE);
            //  the other trainers do not fight any more
            //  (Common_EventScript_SetGymTrainers) and all barriers are off
            //  (MauvilleGymSpecial3 in src/field_specials.c).
            setst({
                {"flags", strings({"FLAG_DEFEATED_MAUVILLE_GYM", "FLAG_BADGE03_GET", "FLAG_RECEIVED_TM_SHOCK_WAVE"})},
                {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 5}})},
                {"tiles", placed("MAP_MAUVILLE_CITY_GYM", open_tiles({
                    "1,11", "2,11", "4,11", "5,11", "3,12", "3,13", "4,8", "5,8",
                    "3,9", "3,10", "6,12", "6,13", "4,14", "5,14",
                }))},
                {"defeated", defeated("MAP_MAUVILLE_CITY_GYM", {"1", "2", "3", "4"})},
                {"abilities", obj({{"rock_smash", true}})},
            }),
            heal(PC_OF("MAUVILLE"), "WattsonToMauvillePC"),
            //  MauvilleCity_OnTransition, on the way to the nurse.
            setst({
                {"clear_flags", strings({"FLAG_MAUVILLE_GYM_BARRIERS_STATE"})},
                {"vars", obj({{"VAR_MAUVILLE_GYM_STATE", 0}})},
            }),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_06_FIERY_PATH"}, {"chapter", 3},
        {"title", "Route 111, Route 112 and the Fiery Path"},
        {"steps", L(
            //  One of the two rocks above the house of the WINSTRATE family
            //  (they fight only when the player talks to VICTOR). They are back
            //  on each visit (FLAG_TEMP_11, FLAG_TEMP_12). S_BreakableRock.
            smash("MAP_ROUTE111", 19, 100, "Route111Rock"),
            //  IRENE and TRAVIS look around where the way is narrow: they are
            //  talked to. The desert north of them needs the GO-GOGGLES
            //  (Route111_EventScript_150116); the way west is before it.
            talk("MAP_ROUTE111", {.obj = "27", .mode = "battle", .label = "Irene"}),
            talk("MAP_ROUTE111", {.obj = "28", .mode = "battle", .label = "Travis"}),
            //  Route 112: LARRY sees the player on the way, CAROL turns around
            //  off the way, TRENT is talked to. Two grunts stand in front of the
            //  CABLE CAR, not on the way.
            talk("MAP_ROUTE112", {.obj = "4", .mode = "battle", .label = "Trent"}),
            //  Through the Fiery Path; its STRENGTH boulders are off the way.
            //  FieryPath_MapScript1_15D31E.
            go("MAP_FIERY_PATH", tiles({{25, 4}}), "ThroughFieryPath"),
            setst({{"flags", strings({"FLAG_LANDMARK_FIERY_PATH"})}}),
            //  Nobody waits on the north side of Route 112. WILTON looks down
            //  and left over the tiles below the ledges (7..9,27), the only way
            //  north on Route 111.
            talk("MAP_ROUTE111", {.obj = "31", .mode = "battle", .label = "Wilton"}),
            //  Route111_OldLadysRestStop_EventScript_15BFDB heals the team: YES
            //  to a rest, NO to another one.
            talk("MAP_ROUTE111_OLD_LADYS_REST_STOP", {.xy = xy(6, 3), .mode = "plain", .label = "OldLady"}),
            cutscene(15000, 60000, "A rest at the old lady's", {.answer = "YES,NO", .heals = true}),
            //  (Not TM43 of the man at (13,20): SECRET POWER gains nothing here,
            //  README.md.)
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C3_07_FALLARBOR"}, {"chapter", 3},
        {"title", "Route 113 to Fallarbor Town"},
        {"steps", L(
            //  MADELINE turns around in the middle of the way: all tiles of
            //  x = 51 are in her sight. The twins TORI and TIA do not fight
            //  against one Pokemon. NEAL and DILLON look off the way; the two
            //  who hide in the ash, LAO (66,3) and LUNG (29,6), see one tile
            //  far.
            talk("MAP_ROUTE113", {.obj = "4", .mode = "battle", .label = "Madeline"}),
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
