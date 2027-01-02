/*  FRLG Story Generator: chapter 4 of the Ruby and Sapphire story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Fallarbor Town -> Meteor Falls -> the cable car -> Mt. Chimney (MAXIE in
 *  Ruby, ARCHIE in Sapphire) -> Jagged Pass -> Lavaridge Town (Flannery, the
 *  GO-GOGGLES). In the style of Spec_RubyStory.cpp.
 *
 *  The maps, objects, flags and vars are the same in both versions: the evil
 *  team's people are VAR_OBJ_GFX_ID_* sprites
 *  (Common_EventScript_SetupEvilTeamGfxIds), and .ifdef SAPPHIRE changes only
 *  their words and their trainers (constants/version.inc).
 *
 */

#include <string>
#include "SpecRubyHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


//  ---------------------------------------------------------------- chapter 4
Json CHAPTER4(Version version){
    //  The team that is against the evil one, and its leader.
    const Version other = version == Version::RUBY ? Version::SAPPHIRE : Version::RUBY;

    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C4_01_METEOR_FALLS"}, {"chapter", 4},
        {"title", "Meteor Falls: " + TEAM(version) + " steals the METEORITE"},
        {"steps", L(
            //  (Not TM28 in the FOSSIL MANIAC's house on the way: DIG gains
            //  nothing here, README.md.)
            //  MeteorFalls_1F_1R_EventScript_15C49C (14,18),
            //  VAR_METEOR_FALLS_STATE 0: no battle, no question. COZMO's wife
            //  in Fallarbor only talks about it, nothing asks for her.
            go("MAP_METEOR_FALLS_1F_1R", tiles({{14, 18}}), "ToMeteorFalls", {.trigger = true}),
            //  The last to go walk 11 tiles after the last words
            //  (MeteorFalls_1F_1R_Movement_15C63E).
            cutscene(20000, 120000, TEAM(version) + ", " + TEAM(other) + " and " + LEADER(other)),
            wait(2000, TEAM(other) + " leaves"),
            setst({
                {"vars", obj({{"VAR_METEOR_FALLS_STATE", 1}})},
                //  The TEAM flags by removeobject;
                //  FLAG_HIDE_GRUNTS_BLOCKING_CABLE_CAR: the two in front of the
                //  cable car on Route 112 are gone.
                {"flags", strings({"FLAG_HIDE_GRUNTS_METEOR_FALLS_1F", "FLAG_HIDE_OTHER_TEAM_METEOR_FALLS_1F",
                                   "FLAG_HIDE_GRUNTS_BLOCKING_CABLE_CAR"})},
            }),
            //  MeteorFalls_1F_1R_Movement_15C64F: pushed one tile to the left.
            pos("MAP_METEOR_FALLS_1F_1R", 13, 18, "right"),
            heal(PC_OF("FALLARBOR"), "MeteorFallsToFallarborPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_02_TRAIN_MAXIE"}, {"chapter", 4},
        {"title", "Train on Route 114 for " + TEAM(version) + " and Flannery"},
        {"steps", plus(grind_all_rs(version, "MAXIE", "MAP_ROUTE114", rect(18, 42, 22, 45), PC_OF("FALLARBOR"), "GrindRoute114"), save())},
    }));
    segs.push_back(obj({
        {"id", "C4_03_CABLE_CAR"}, {"chapter", 4},
        {"title", "Route 112: the cable car up Mt. Chimney"},
        {"steps", L(
            //  Route111_OldLadysRestStop_EventScript_15BFDB: "take a rest?"
            //  YES heals the party (Common_EventScript_OutOfCenterPartyHeal),
            //  "another rest?" NO.
            talk("MAP_ROUTE111_OLD_LADYS_REST_STOP", {.xy = xy(6, 3), .mode = "plain", .label = "OldLady"}),
            cutscene(15000, 60000, "The old lady's rest stop", {.answer = "yes,no", .heals = true}),
            //  Route112_CableCarStation_EventScript_15C08C, YES: the player
            //  walks up 3, rides (src/cable_car.c, 570 frames of a moving
            //  picture between two fades) and walks down 3 out of the car
            //  (MtChimney_CableCarStation_EventScript_15C127).
            talk("MAP_ROUTE112_CABLE_CAR_STATION", {.xy = xy(6, 6), .mode = "plain", .label = "CableCar", .dirs = strings({"up"})}),
            cutscene(18000, 90000, "The cable car to Mt. Chimney", {.answer = "yes"}),
            pos("MAP_MT_CHIMNEY_CABLE_CAR_STATION", 6, 7, "down"),
            //  Save on the mountain with the party still fresh: three battles
            //  come one after the other, and no Pokemon Center is near.
            go("MAP_MT_CHIMNEY", tiles({{17, 37}, {18, 37}}), "ToMtChimney"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_04_MAXIE"}, {"chapter", 4},
        {"title", "Mt. Chimney: defeat " + TEAM(version) + " and " + LEADER(version)},
        {"steps", L(
            //  The grunt at (9,15) looks over the only gap in row 15 (10 and
            //  11), the admin at (12,11) over the only way past him: two
            //  battles on the way (MtChimney_EventScript_15D127 and _15D110;
            //  constants/version.inc: the admin is TABITHA in Ruby, MATT in
            //  Sapphire). Save after them, in front of the leader.
            go("MAP_MT_CHIMNEY", tiles({{12, 7}}), "InFrontOf" + LEADER(version)),
            save(),
            //  MtChimney_EventScript_1B2CCB (data/scripts/magma_chimney.inc),
            //  talked to from below: VAR_FACING DIR_NORTH.
            talk("MAP_MT_CHIMNEY", {.obj = "1", .mode = "battle", .label = LEADER(version) + " (Mt. Chimney)", .dirs = strings({"up"})}),
            cutscene(12000, 90000, TEAM(version) + " leaves, " + LEADER(other)),
            wait(2000, LEADER(other) + " leaves"),
            setst({
                {"flags", strings({"FLAG_HIDE_EVIL_TEAM_MT_CHIMNEY", "FLAG_HIDE_OTHER_TEAM_MT_CHIMNEY",
                                   "FLAG_DEFEATED_EVIL_TEAM_MT_CHIMNEY", "FLAG_HIDE_PROF_COSMO_METEOR_FALLS"})},
                {"clear_flags", strings({"FLAG_HIDE_PROF_COSMO_FALLARBOR"})},
            }),
            //  MtChimney_Movement_15D036: the other leader comes to the left of
            //  the player, who only turns to him.
            pos("MAP_MT_CHIMNEY", 13, 7, "left"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_05_JAGGED_PASS"}, {"chapter", 4},
        {"title", "Down Jagged Pass to Lavaridge Town"},
        {"steps", L(
            heal(PC_OF("LAVARIDGE"), "MtChimneyToLavaridgePC"),
            //  LavaridgeTown_OnTransition: the trainers and the LAVA COOKIE
            //  lady are on Mt. Chimney again.
            setst({
                {"flags", strings({"FLAG_VISITED_LAVARIDGE_TOWN"})},
                {"clear_flags", strings({"FLAG_HIDE_MT_CHIMNEY_PEOPLE"})},
            }),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C4_06_FLANNERY"}, {"chapter", 4},
        {"title", "Defeat Flannery (Heat Badge), MAY's GO-GOGGLES"},
        {"steps", L(
            //  Save in front of her, after the trainers and the holes.
            go("MAP_LAVARIDGE_TOWN_GYM_1F", tiles({{8, 12}}), "InFrontOfFlannery"),
            save(),
            //  LavaridgeTown_Gym_1F_EventScript_Flannery.
            talk("MAP_LAVARIDGE_TOWN_GYM_1F", {.obj = "0", .mode = "battle", .label = "Flannery", .dirs = strings({"up"})}),
            cutscene(3000, 60000, "Heat Badge + TM50"),
            save(),
            //  ..._EventScript_FlanneryDefeated, ..._GiveOverheat; the gym
            //  state 6 opens Dad's gym (Common_EventScript_ReadyPetalburgGymForBattle).
            setst({
                {"flags", strings({"FLAG_DEFEATED_LAVARIDGE_GYM", "FLAG_BADGE04_GET", "FLAG_RECEIVED_TM_OVERHEAT",
                                   "FLAG_HIDE_WALLY_WANDAS_HOUSE", "FLAG_PETALBURG_MART_EXPANDED_ITEMS"})},
                {"clear_flags", strings({"FLAG_HIDE_PETALBURG_GYM_GUIDE"})},
                {"vars", obj({{"VAR_LAVARIDGE_RIVAL_STATE", 1}, {"VAR_PETALBURG_GYM_STATE", 6}})},
                //  Common_EventScript_SetGymTrainers: nobody hides in the sand
                //  any more.
                {"defeated", defeated("MAP_LAVARIDGE_TOWN_GYM_1F", {"1", "2", "3", "4", "6"})},
                //  Dad stands at the back of his gym again, (4,3):
                //  PetalburgCity_Gym_EventScript_154543 moves him below state 6
                //  only.
                {"reset_objects", strings({"MAP_PETALBURG_CITY_GYM"})},
            }),
            //  Out of the gym: LavaridgeTown_OnFrame (rival state 1),
            //  LavaridgeTown_EventScript_RivalGiveGoGoggles: MAY comes out of
            //  the Herb Shop to the right of the player. No battle.
            go("MAP_LAVARIDGE_TOWN", tiles({{5, 16}}), "OutOfTheGym"),
            cutscene(10000, 90000, "MAY gives the GO-GOGGLES"),
            setst({
                {"vars", obj({{"VAR_LAVARIDGE_RIVAL_STATE", 2}})},
                //  FLAG_HIDE_RIVAL_* by removeobject.
                {"flags", strings({"FLAG_RECEIVED_GO_GOGGLES", "FLAG_HIDE_RIVAL_LAVARIDGE_1", "FLAG_HIDE_RIVAL_LAVARIDGE_2"})},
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
