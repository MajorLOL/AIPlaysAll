/*  FRLG Story Generator: chapter 4 of the Emerald story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Fallarbor Town -> Meteor Falls -> the cable car -> Mt. Chimney (MAXIE) ->
 *  Jagged Pass -> Lavaridge Town (Flannery, the GO-GOGGLES). In the style of
 *  Spec_Emerald.cpp.
 *
 */

#include "SpecEmeraldHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


//  ---------------------------------------------------------------- chapter 4
Json CHAPTER4(){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C4_01_METEOR_FALLS"}, {"chapter", 4},
        {"title", "Meteor Falls: Team Magma steals the METEORITE"},
        {"steps", L(
            //  Route114_FossilManiacsHouse_EventScript_FossilManiacsBrother:
            //  TM28 without a condition. His house is on the way.
            only(strings({"MUDKIP"}), L(
                talk("MAP_ROUTE114_FOSSIL_MANIACS_HOUSE", {.obj = "0", .label = "DigGiver"}),
                setst({{"flags", strings({"FLAG_RECEIVED_TM_DIG", "FLAG_LANDMARK_FOSSIL_MANIACS_HOUSE"})}}),
                teach_tm(1, "DIG")
            )),
            //  MeteorFalls_1F_1R_EventScript_MagmaStealsMeteoriteScene (14,18),
            //  VAR_METEOR_FALLS_STATE 0: no battle. COZMO's wife in Fallarbor
            //  only talks about it, nothing asks for her.
            go("MAP_METEOR_FALLS_1F_1R", tiles({{14, 18}}), "ToMeteorFalls", {.trigger = true}),
            //  The last to go walk 10 tiles after the last words.
            cutscene(20000, 120000, "Team Magma, Team Aqua and ARCHIE"),
            wait(2000, "Team Aqua leaves"),
            setst({
                {"vars", obj({{"VAR_METEOR_FALLS_STATE", 1}})},
                //  FLAG_HIDE_ROUTE_112_TEAM_MAGMA: the two grunts in front of
                //  the cable car are gone. The TEAM flags by removeobject.
                {"flags", strings({"FLAG_HIDE_METEOR_FALLS_TEAM_MAGMA", "FLAG_HIDE_METEOR_FALLS_TEAM_AQUA",
                                   "FLAG_HIDE_ROUTE_112_TEAM_MAGMA", "FLAG_MET_ARCHIE_METEOR_FALLS",
                                   "FLAG_HIDE_FALLARBOR_TOWN_BATTLE_TENT_SCOTT"})},
            }),
            //  ..._Movement_PushPlayerOutOfWay: one tile to the left.
            pos("MAP_METEOR_FALLS_1F_1R", 13, 18, "right"),
            heal(PC_OF("FALLARBOR"), "MeteorFallsToFallarborPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_02_TRAIN_MAXIE"}, {"chapter", 4},
        {"title", "Train on Route 114 for Team Magma and Flannery"},
        {"steps", plus(grind_all_rse("MAXIE", "MAP_ROUTE114", rect(18, 42, 22, 45), PC_OF("FALLARBOR"), "GrindRoute114"), save())},
    }));
    segs.push_back(obj({
        {"id", "C4_03_CABLE_CAR"}, {"chapter", 4},
        {"title", "Route 112: the cable car up Mt. Chimney"},
        {"steps", L(
            //  Route111_OldLadysRestStop_EventScript_OldLady: "take a rest?"
            //  YES heals the party (Common_EventScript_OutOfCenterPartyHeal),
            //  "another rest?" NO.
            talk("MAP_ROUTE111_OLD_LADYS_REST_STOP", {.xy = xy(6, 3), .mode = "plain", .label = "OldLady"}),
            cutscene(15000, 60000, "The old lady's rest stop", {.answer = "yes,no", .heals = true}),
            //  Route112_CableCarStation_EventScript_Attendant, YES: the player
            //  walks up 3, rides (src/cable_car.c, 570 frames of a moving
            //  picture between two fades) and walks down 3 out of the car
            //  (MtChimney_CableCarStation_EventScript_ExitCableCar).
            talk("MAP_ROUTE112_CABLE_CAR_STATION", {.xy = xy(6, 6), .mode = "plain", .label = "CableCar", .dirs = strings({"up"})}),
            cutscene(18000, 90000, "The cable car to Mt. Chimney", {.answer = "yes"}),
            pos("MAP_MT_CHIMNEY_CABLE_CAR_STATION", 6, 7, "down"),
            //  Save on the mountain with the party still fresh: four battles
            //  come one after the other, and no Pokemon Center is near.
            go("MAP_MT_CHIMNEY", tiles({{17, 37}, {18, 37}}), "ToMtChimney"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_04_MAXIE"}, {"chapter", 4},
        {"title", "Mt. Chimney: defeat Team Magma and MAXIE"},
        {"steps", L(
            //  The grunts at (13,16) and (9,16) both see the only gap in row
            //  16, TABITHA (12,11) the way past him: three battles on the way.
            //  Save after them, in front of MAXIE.
            go("MAP_MT_CHIMNEY", tiles({{12, 7}}), "InFrontOfMaxie"),
            save(),
            //  MtChimney_EventScript_Maxie, talked to from below.
            talk("MAP_MT_CHIMNEY", {.obj = "LOCALID_MT_CHIMNEY_MAXIE", .mode = "battle", .label = "MAXIE (Mt. Chimney)", .dirs = strings({"up"})}),
            cutscene(12000, 90000, "Team Magma leaves, ARCHIE"),
            wait(2000, "ARCHIE leaves"),
            setst({
                {"flags", strings({"FLAG_HIDE_MT_CHIMNEY_TEAM_MAGMA", "FLAG_HIDE_MT_CHIMNEY_TEAM_AQUA",
                                   "FLAG_DEFEATED_EVIL_TEAM_MT_CHIMNEY", "FLAG_HIDE_METEOR_FALLS_1F_1R_COZMO"})},
                {"clear_flags", strings({"FLAG_HIDE_FALLARBOR_HOUSE_PROF_COZMO", "FLAG_HIDE_MT_CHIMNEY_LAVA_COOKIE_LADY"})},
            }),
            //  MtChimney_EventScript_ArchieApproachPlayerNorth: ARCHIE comes
            //  to the left of the player, who does not move.
            pos("MAP_MT_CHIMNEY", 13, 7, "left"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_05_JAGGED_PASS"}, {"chapter", 4},
        {"title", "Down Jagged Pass to Lavaridge Town"},
        {"steps", L(
            //  JaggedPass_OnLoad hides the entrance of Team Magma's hideout.
            setst({
                {"script_tiles", L(strings({"MAP_JAGGED_PASS", "JaggedPass_EventScript_ConcealHideoutEntrance"}))},
            }),
            heal(PC_OF("LAVARIDGE"), "MtChimneyToLavaridgePC"),
            //  LavaridgeTown_OnTransition.
            setst({
                {"flags", strings({"FLAG_VISITED_LAVARIDGE_TOWN"})},
                {"clear_flags", strings({"FLAG_HIDE_MT_CHIMNEY_TRAINERS"})},
            }),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_06_FLANNERY"}, {"chapter", 4},
        {"title", "Defeat Flannery (Heat Badge), MAY's GO-GOGGLES"},
        {"steps", L(
            //  Save in front of her, after the trainers and the holes.
            go("MAP_LAVARIDGE_TOWN_GYM_1F", tiles({{13, 11}}), "InFrontOfFlannery"),
            save(),
            //  LavaridgeTown_Gym_1F_EventScript_Flannery.
            talk("MAP_LAVARIDGE_TOWN_GYM_1F", {.xy = xy(13, 9), .mode = "battle", .label = "Flannery", .dirs = strings({"up"})}),
            cutscene(3000, 60000, "Heat Badge + TM50"),
            save(),
            //  ..._EventScript_FlanneryDefeated, ..._GiveOverheat; the gym
            //  state 6 opens Dad's gym (Common_EventScript_ReadyPetalburgGymForBattle).
            setst({
                {"flags", strings({"FLAG_DEFEATED_LAVARIDGE_GYM", "FLAG_BADGE04_GET", "FLAG_RECEIVED_TM_OVERHEAT",
                                   "FLAG_HIDE_VERDANTURF_TOWN_WANDAS_HOUSE_WALLY", "FLAG_ENABLE_FLANNERY_MATCH_CALL",
                                   "FLAG_PETALBURG_MART_EXPANDED_ITEMS"})},
                {"clear_flags", strings({"FLAG_HIDE_PETALBURG_GYM_GREETER"})},
                {"vars", obj({{"VAR_LAVARIDGE_TOWN_STATE", 1}, {"VAR_PETALBURG_GYM_STATE", 6}})},
                //  Dad stands at the back of his gym again, (4,2):
                //  PetalburgCity_Gym_OnTransition moves him below state 6 only.
                {"reset_objects", strings({"MAP_PETALBURG_CITY_GYM"})},
            }),
            //  Out of the gym: LavaridgeTown_OnFrame (town state 1),
            //  LavaridgeTown_EventScript_RivalGiveGoGoggles: MAY comes out of
            //  the Herb Shop to the right of the player. No battle.
            go("MAP_LAVARIDGE_TOWN", tiles({{5, 16}}), "OutOfTheGym"),
            cutscene(10000, 90000, "MAY gives the GO-GOGGLES"),
            setst({
                {"vars", obj({{"VAR_LAVARIDGE_TOWN_STATE", 2}})},
                {"flags", strings({"FLAG_RECEIVED_GO_GOGGLES"})},
            }),
            pos("MAP_LAVARIDGE_TOWN", 5, 16, "right"),
            heal(PC_OF("LAVARIDGE"), "GymToLavaridgePC"),
            save()
        )},
    }));
    return segs;
}



}
}
}
}
