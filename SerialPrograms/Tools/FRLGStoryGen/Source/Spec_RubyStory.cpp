/*  FRLG Story Generator: the Ruby and Sapphire story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The main story of Pokemon Ruby and Pokemon Sapphire as a list of segments,
 *  in the format of the FRLG story (Spec.h, its helpers). The segments have the
 *  ids of the Emerald story (Spec_Emerald.cpp) wherever the games go the same
 *  way; what happens in them is what these two games do.
 *
 *  Part 1: from the moving truck to Roxanne's Stone Badge (Rustboro City).
 *
 *  Every position, flag, var and trigger here comes from the event scripts of
 *  pret/pokeruby (data/maps/<Map>/scripts.inc, data/scripts/<file>.inc and
 *  map.json). Comments name the script that does the thing. Many scripts there
 *  have only their address as a name (Route101_EventScript_14E948).
 *
 *  An object without a LOCALID_ has its place in the object_events of map.json
 *  as its key, counted from 0: "applymovement 4" in a script is the key "3".
 *
 *  Both games have the same maps and the same scripts in these chapters. What
 *  differs is the evil team (Common_EventScript_SetupEvilTeamGfxIds and
 *  constants/version.inc: Team Magma in Ruby, Team Aqua in Sapphire).
 *
 *  The player is a boy (BRENDAN): the program picks BOY in the intro. His home
 *  is the house on the left (LittlerootTown_BrendansHouse_*), the rival MAY
 *  lives on the right (LittlerootTown_MaysHouse_*).
 *
 *  Each segment starts where the previous one saved. Starter-specific steps use
 *  only({"TORCHIC"}, ...).
 *
 */

#include <string>
#include "Spec.h"
#include "SpecRubyHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


//  ---------------------------------------------------------------- chapter 0
//  Truck -> home -> clock -> TV -> MAY's house -> Route 101 (BIRCH) ->
//  starter -> Route 103 (MAY) -> POKeDEX -> Running Shoes.
Json CHAPTER0(Version version){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C0_01_TRUCK_TO_CLOCK"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Out of the truck, set the clock in your room"},
        //  src/new_game.c, WarpToTruck(): -1, -1, -1, so the player stands in
        //  the middle of the 5x5 truck (src/overworld.c, SetPlayerCoordsFromWarp).
        {"start", obj({{"map", "MAP_INSIDE_OF_TRUCK"}, {"x", 2}, {"y", 2}, {"facing", "down"}})},
        {"steps", L(
            //  The truck drives (setstepcallback 5) until the door opens
            //  (src/field_special_scene.c, Task_HandleTruckSequence, 14.5 s
            //  without buttons). Then (3,2) InsideOfTruck_EventScript_15FC29,
            //  for a boy ..._15FC45, and the light at (4,2), a warp to
            //  MAP_DYNAMIC (setdynamicwarp Littleroot 3,10) that takes one
            //  more RIGHT (MB_UNUSED_EAST_ARROW_WARP).
            press("TRUCK", 4, 600, "The truck ride, and out of the door"),
            //  LittlerootTown_EventScript_StepOffTruckMale, then in the
            //  house PlayersHouse_1F_EventScript_EnterHouseMovingIn: the
            //  player walks up one tile at the end.
            cutscene(8000, 60000, "Mom: our new home"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 4}, {"VAR_LITTLEROOT_HOUSES_STATE_2", 1}})},
                {"flags", strings({"FLAG_HIDE_MAY_MOM_DOWNSTAIRS", "FLAG_HIDE_MOVING_TRUCK_MAY", "FLAG_HIDE_BRENDAN_MOM",
                                   "FLAG_HIDE_BRENDAN_UPSTAIRS", "FLAG_HIDE_MOVING_TRUCK_BRENDAN", "FLAG_HIDE_MOM_LITTLEROOT"})},
                {"clear_flags", strings({"FLAG_HIDE_FAT_MAN_LITTLEROOT"})},
                //  LittlerootTown_BrendansHouse_1F_EventScript_MoveMomToDoor.
                {"objects", placed("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                    placed("0", obj({{"x", 9}, {"y", 8}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
                //  LittlerootTown_BrendansHouse_1F_EventScript_SetMovingBoxes.
                {"script_tiles", L(strings({"MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                                            "LittlerootTown_BrendansHouse_1F_EventScript_SetMovingBoxes"}))},
            }),
            pos("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F", 8, 7, "up"),
            //  Up the stairs: the 2F's ON_TRANSITION sets the intro state 5
            //  (LittlerootTown_BrendansHouse_2F_EventScript_1B6950). Until the
            //  clock is set, the stairs down lead back up.
            setst({{"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 5}})}}),
            //  LittlerootTown_BrendansHouse_2F_EventScript_1B69D3 -> 1B69EB:
            //  the clock (bg event (5,1)) is set (StartWallClock: A, then YES;
            //  the cursor starts on NO, src/wallclock.c, Task_SetClock3), Mom
            //  comes up and leaves again. The player stays where he is.
            talk("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_2F", {.xy = xy(5, 1), .mode = "plain", .label = "WallClock"}),
            cutscene(6000, 90000, "Set the clock, Mom comes up", {.answer = "yes"}),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 6}})},
                {"flags", strings({"FLAG_SET_WALL_CLOCK", "FLAG_HIDE_MACHOKE_MOVER_1", "FLAG_HIDE_MACHOKE_MOVER_2"})},
                //  ..._EventScript_MoveMomToTV (intro state 6).
                {"objects", placed("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                    placed("0", obj({{"x", 4}, {"y", 5}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
            }),
            pos("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_2F", 5, 2, "right"),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_02_TV_AND_NEIGHBOR"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Dad on TV, meet MAY next door"},
        {"steps", L(
            //  Down the stairs: PlayersHouse_1F_EventScript_
            //  PetalburgGymReportMale (intro state 6). The player walks down
            //  2, left 4 (from (8,3), one step down off the stairs).
            go("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F", tiles({{8, 3}}), "DownTheStairs"),
            cutscene(10000, 90000, "Dad on TV"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 7}})},
                {"flags", strings({"FLAG_SYS_TV_HOME"})},
                {"objects", placed("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                    placed("0", obj({{"x", 2}, {"y", 6}, {"movement_type", "MOVEMENT_TYPE_FACE_RIGHT"}})))},
            }),
            pos("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F", 4, 5, "left"),
            //  Out of the door: LittlerootTown_EventScript_
            //  BeginDexUpgradeScene (intro state 7) only sets the state 8.
            setst({{"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 8}})}}),
            //  LittlerootTown_MaysHouse_1F_EventScript_YoureNewNeighbor
            //  (VAR_LITTLEROOT_HOUSES_STATE_2 1): MAY's mother comes to the
            //  door.
            go("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F", tiles({{2, 8}}), "ToMaysHouse"),
            cutscene(3000, 40000, "MAY's mother"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_HOUSES_STATE_2", 2}})},
                {"flags", strings({"FLAG_MET_RIVAL_MOM"})},
                {"objects", placed("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F",
                    placed("3", obj({{"x", 3}, {"y", 8}, {"movement_type", "MOVEMENT_TYPE_FACE_LEFT"}})))},
            }),
            //  Common_Movement_WalkInPlaceFastestRight: turned to her.
            pos("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F", 2, 8, "right"),
            //  MAY stands at her notebook (7,2) (LittlerootTown_MaysHouse_2F_
            //  EventScript_RivalCheckingNotebook, until she lost on Route 103).
            //  She is talked to: LittlerootTown_MaysHouse_2F_EventScript_152A9D
            //  -> RivalsHouse_2F_EventScript_May. She walks around the player
            //  and leaves.
            talk("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_2F", {.obj = "0", .mode = "plain", .label = "May"}),
            cutscene(6000, 60000, "MAY"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_RIVAL_STATE", 3}, {"VAR_LITTLEROOT_STATE", 1}})},
                //  The last one: LittlerootTown_EventScript_
                //  SetRivalLeftForRoute103, on the way into the town.
                {"flags", strings({"FLAG_HIDE_MAY_UPSTAIRS", "FLAG_RIVAL_LEFT_FOR_ROUTE103"})},
                //  Her mother is back at the table when the map loads again.
                {"reset_objects", strings({"MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F"})},
                //  LittlerootTown_EventScript_SetTwinPos (BIRCH not rescued,
                //  town state 1): the twin stands at (10,1), facing up.
                {"objects", placed("MAP_LITTLEROOT_TOWN",
                    placed("0", obj({{"x", 10}, {"y", 1}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
            }),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_03_BIRCH_STARTER"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Save PROF. BIRCH on Route 101, choose the starter"},
        {"steps", L(
            //  LittlerootTown_EventScript_GoSaveBirchTrigger (11,1), town state 1.
            go("MAP_LITTLEROOT_TOWN", tiles({{11, 1}}), "ToTwinTrigger", {.trigger = true}),
            cutscene(2000, 30000, "The twin: go and see"),
            setst({{"vars", obj({{"VAR_LITTLEROOT_STATE", 2}})}}),
            pos("MAP_LITTLEROOT_TOWN", 11, 1, "left"),
            //  Route101_EventScript_14E93F (ON_FRAME) sets VAR_ROUTE101_STATE 1
            //  on the way in; Route101_EventScript_14E948 at (10,19)/(11,19):
            //  the player runs up 4, BIRCH and a POOCHYENA run in circles and
            //  end at (4,13) and (5,13).
            setst({{"vars", obj({{"VAR_ROUTE101_STATE", 1}})}}),
            go("MAP_ROUTE101", tiles({{11, 19}}), "ToBirchRescue", {.trigger = true}),
            cutscene(6000, 60000, "BIRCH is chased"),
            setst({
                {"vars", obj({{"VAR_ROUTE101_STATE", 2}})},
                {"objects", placed("MAP_ROUTE101", obj({
                    {"1", obj({{"x", 4}, {"y", 13}, {"movement_type", "MOVEMENT_TYPE_FACE_RIGHT"}})},
                    {"3", obj({{"x", 5}, {"y", 13}, {"movement_type", "MOVEMENT_TYPE_FACE_LEFT"}})},
                }))},
            }),
            pos("MAP_ROUTE101", 11, 15, "up"),
            //  Route101_EventScript_14EA7F, BIRCH's bag (7,14): special
            //  ScrSpecial_ChooseStarter, then the battle with a POOCHYENA
            //  (level 2, no running: src/battle_controllers.c,
            //  SetUpBattleVarsAndBirchPoochyena; BATTLE_TYPE_FIRST_BATTLE). The
            //  C++ picks the starter in the bag (STARTER_PICK) before the battle.
            talk("MAP_ROUTE101", {.obj = "2", .mode = "plain", .label = "BirchsBag"}),
            obj({{"starter_pick", true}, {"label", "Pick the starter"}}),
            battle("Wild POOCHYENA (BIRCH)", 40000),
            //  The lab, warp (6,5): LittlerootTown_ProfessorBirchsLab_
            //  EventScript_GiveStarterEvent: nickname NO, "go and see MAY" YES.
            cutscene(6000, 90000, "BIRCH's lab: the starter is yours", {.answer = "NO,YES", .heals = true}),
            setst({
                {"flags", strings({"FLAG_SYS_POKEMON_GET", "FLAG_RESCUED_BIRCH", "FLAG_HIDE_BIRCH_BATTLE_POOCHYENA",
                                   "FLAG_HIDE_BIRCH_STARTERS_BAG", "FLAG_HIDE_POOCHYENA_ROUTE101"})},
                {"clear_flags", strings({"FLAG_HIDE_BIRCH_IN_LAB", "FLAG_HIDE_BOY_ROUTE101"})},
                {"vars", obj({{"VAR_BIRCH_LAB_STATE", 3}, {"VAR_ROUTE101_STATE", 3}})},
                //  Rescued: LittlerootTown_OnTransition leaves the twin at her
                //  own place, off the way.
                {"reset_objects", strings({"MAP_LITTLEROOT_TOWN", "MAP_ROUTE101"})},
            }),
            pos("MAP_LITTLEROOT_TOWN_PROFESSOR_BIRCHS_LAB", 6, 5, "up"),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_04_TRAIN_FOR_MAY"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Train on Route 101 for MAY"},
        {"steps", plus(grind_all_rs(version, "RIVAL1", "MAP_ROUTE101", rect(12, 9, 16, 12), PC_OF("OLDALE"), "GrindRoute101"), save(false))},
    }));
    segs.push_back(obj({
        {"id", "C0_05_MAY_ROUTE103"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Battle MAY on Route 103"},
        {"steps", L(
            //  Route103_EventScript_14EB92 -> 14EBAB (MAY, (10,2)): a battle,
            //  she leaves (Route103_EventScript_14ED46).
            talk("MAP_ROUTE103", {.obj = "1", .mode = "battle", .label = "MAY (Route 103)"}),
            cutscene(3000, 40000, "MAY goes back"),
            setst({
                {"vars", obj({{"VAR_ROUTE103_STATE", 1}, {"VAR_BIRCH_LAB_STATE", 4}, {"VAR_OLDALE_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_RIVAL_ROUTE103", "FLAG_DEFEATED_RIVAL_ROUTE103"})},
                {"clear_flags", strings({"FLAG_HIDE_RIVAL_BIRCH_LAB", "FLAG_HIDE_RIVAL_OLDALE_TOWN"})},
            }),
            heal(PC_OF("OLDALE"), "Route103ToOldalePC"),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_06_POKEDEX"}, {"chapter", 0}, {"has_dex", false},
        {"title", "MAY in Oldale, the POKeDEX, the Running Shoes"},
        {"steps", L(
            //  OldaleTown_EventScript_RivalTrigger1..3 (8..10,19),
            //  VAR_OLDALE_STATE 1: MAY waits at (11,19) by the way south.
            go("MAP_OLDALE_TOWN", tiles({{8, 19}, {9, 19}, {10, 19}}), "ToOldaleMay", {.trigger = true}),
            cutscene(2000, 30000, "MAY: let's go back"),
            setst({
                {"vars", obj({{"VAR_OLDALE_STATE", 2}})},
                {"flags", strings({"FLAG_HIDE_RIVAL_OLDALE_TOWN"})},
            }),
            //  Into the lab (lab state 4): the player walks up 7, the POKeDEX,
            //  MAY steps up on the right with five POKe BALLS.
            go("MAP_LITTLEROOT_TOWN_PROFESSOR_BIRCHS_LAB", tiles({{6, 12}, {7, 12}}), "ToLabForPokedex"),
            cutscene(10000, 120000, "The POKeDEX and five POKe BALLS"),
            setst({
                {"vars", obj({{"VAR_BIRCH_LAB_STATE", 5}, {"VAR_ROUTE102_ACCESSIBLE", 1}, {"VAR_LITTLEROOT_RIVAL_STATE", 4},
                              {"VAR_LITTLEROOT_STATE", 3}})},
                {"flags", strings({"FLAG_SYS_POKEDEX_GET", "FLAG_ADVENTURE_STARTED"})},
                {"clear_flags", strings({"FLAG_HIDE_MOM_LITTLEROOT"})},
                {"objects", obj({
                    //  LittlerootTown_EventScript_SetMomInFrontOfDoorMale.
                    {"MAP_LITTLEROOT_TOWN",
                        placed("3", obj({{"x", 5}, {"y", 9}, {"movement_type", "MOVEMENT_TYPE_FACE_DOWN"}}))},
                    //  The MANIAC of the footprints no longer stands in the
                    //  way west (OldaleTown_OnTransition).
                    {"MAP_OLDALE_TOWN",
                        placed("2", obj({{"x", 8}, {"y", 9}, {"movement_type", "MOVEMENT_TYPE_FACE_RIGHT"}}))},
                })},
            }),
            pos("MAP_LITTLEROOT_TOWN_PROFESSOR_BIRCHS_LAB", 6, 5, "right"),
            //  Mom waits in front of the house. The way north goes between the
            //  houses over (8..11,9): LittlerootTown_EventScript_
            //  GiveRunningShoesTrigger2..5. She walks up to the player, who
            //  only turns to her (at (10,2)/(11,2) stand two more for who came
            //  the other way). (8,9) is Trigger4.
            go("MAP_LITTLEROOT_TOWN", tiles({{8, 9}}), "ToRunningShoes", {.trigger = true}),
            cutscene(6000, 60000, "Mom: the Running Shoes"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_STATE", 4}})},
                {"flags", strings({"FLAG_SYS_B_DASH", "FLAG_RECEIVED_RUNNING_SHOES", "FLAG_HIDE_MOM_LITTLEROOT"})},
                {"reset_objects", strings({"MAP_LITTLEROOT_TOWN"})},
            }),
            pos("MAP_LITTLEROOT_TOWN", 8, 9, "left"),
            heal(PC_OF("OLDALE"), "LittlerootToOldalePC"),
            save(true)
        )},
    }));
    return segs;
}


//  ---------------------------------------------------------------- chapter 1
//  Route 102 -> Petalburg (Dad, WALLY) -> Route 104 -> Petalburg Woods ->
//  Rustboro -> Roxanne.
Json CHAPTER1(Version version){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C1_01_TO_PETALBURG"}, {"chapter", 1},
        {"title", "Route 102 to Petalburg City"},
        {"steps", L(
            heal(PC_OF("PETALBURG"), "OldaleToPetalburgPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C1_02_DAD_AND_WALLY"}, {"chapter", 1},
        {"title", "Dad in the Petalburg Gym, WALLY catches RALTS"},
        {"steps", L(
            //  PetalburgCity_Gym_EventScript_Norman (gym state 0): WALLY
            //  comes, the player goes with him (PetalburgCity_EventScript_
            //  WallyTutorial), back in the gym (PetalburgCity_Gym_EventScript_
            //  ReturnFromWallyTutorial). He has his own party back as it was.
            talk("MAP_PETALBURG_CITY_GYM", {.obj = "0", .mode = "plain", .label = "Dad"}),
            cutscene(30000, 240000, "WALLY catches a RALTS"),
            setst({
                {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 2}, {"VAR_PETALBURG_STATE", 3}})},
                {"flags", strings({"FLAG_HIDE_WALLY_MOM_PETALBURG_1", "FLAG_HIDE_WALLY_PETALBURG",
                                   "FLAG_HIDE_WALLY_PETALBURG_GYM", "FLAG_HIDE_RIVAL_BIRCH_LAB"})},
                //  The boy who shows the way to the gym (Petalburg state 0) is
                //  back at his own place.
                {"reset_objects", strings({"MAP_PETALBURG_CITY"})},
            }),
            pos("MAP_PETALBURG_CITY_GYM", 4, 108, "up"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C1_03_TRAIN_WOODS"}, {"chapter", 1},
        {"title", "Train on Route 102 for Petalburg Woods"},
        {"steps", plus(grind_all_rs(version, "WOODS", "MAP_ROUTE102", rect(3, 4, 9, 6), PC_OF("PETALBURG"), "GrindRoute102"), save())},
    }));
    segs.push_back(obj({
        {"id", "C1_04_PETALBURG_WOODS"}, {"chapter", 1},
        {"title", "Petalburg Woods: the " + TEAM(version) + " grunt"},
        {"steps", L(
            //  PetalburgWoods_EventScript_15CCA8. (On (27,23) ..._15CD42 does
            //  the same.)
            go("MAP_PETALBURG_WOODS", tiles({{26, 23}}), "ToDevonResearcher", {.trigger = true}),
            cutscene(6000, 60000, TEAM(version)),
            battle(TEAM(version) + " grunt (Petalburg Woods)", 40000),
            cutscene(4000, 60000, "The grunt runs, a GREAT BALL"),
            setst({
                {"vars", obj({{"VAR_PETALBURG_WOODS_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_EVIL_TEAM_PETALBURG_WOODS", "FLAG_HIDE_DEVON_PETALBURG_WOODS"})},
            }),
            //  PetalburgWoods_EventScript_15CDFA turns the player down, to the
            //  man from DEVON.
            pos("MAP_PETALBURG_WOODS", 26, 23, "down"),
            //  Route104_EventScript_14EF93, the boy at (5,26) north of the
            //  woods, gives TM09 without a condition. TREECKO is the only
            //  starter who learns it (src/data/pokemon/tmhm_learnsets.h).
            only(strings({"TREECKO"}), L(
                talk("MAP_ROUTE104", {.obj = "31", .label = "BulletSeedBoy"}),
                setst({{"flags", strings({"FLAG_RECEIVED_TM09"})}}),
                teach_tm(1, "BULLET SEED")
            )),
            heal(PC_OF("RUSTBORO"), "WoodsToRustboroPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C1_05_TRAIN_ROXANNE"}, {"chapter", 1},
        {"title", "Train for Roxanne"},
        {"steps", L(
            //  With BULLET SEED TREECKO beats the GEODUDEs of the gym's two
            //  trainers at once: experience without a walk in the grass. The
            //  others train on Route 116.
            only(strings({"TREECKO"}), L(
                talk("MAP_RUSTBORO_CITY_GYM", {.obj = "1", .mode = "battle", .label = "Josh"}),
                talk("MAP_RUSTBORO_CITY_GYM", {.obj = "2", .mode = "battle", .label = "Tommy"}),
                heal(PC_OF("RUSTBORO"), "GymToRustboroPC")
            ))
        ) + plus(grind_all_rs(version, "ROXANNE", "MAP_ROUTE116", rect(10, 7, 16, 9), PC_OF("RUSTBORO"), "GrindRoute116"), save())},
    }));
    Json stolen = Json::array();
    for (int y = 20; y < 25; y++){
        stolen.push_back(xy(23, y));
    }
    segs.push_back(obj({
        {"id", "C1_06_ROXANNE"}, {"chapter", 1},
        {"title", "Defeat Roxanne (Stone Badge)"},
        {"steps", L(
            //  RustboroCity_Gym_EventScript_Roxanne.
            talk("MAP_RUSTBORO_CITY_GYM", {.obj = "0", .mode = "battle", .label = "Roxanne", .dirs = strings({"up"})}),
            cutscene(3000, 60000, "Stone Badge + TM39"),
            //  Save at once: a failure on the way out must not cost the badge.
            save(),
            //  RustboroCity_Gym_EventScript_RoxanneDefeated (TM39 ROCK TOMB);
            //  Common_EventScript_SetGymTrainers: the two trainers are done.
            setst({
                {"flags", strings({"FLAG_DEFEATED_RUSTBORO_GYM", "FLAG_BADGE01_GET", "FLAG_RECEIVED_TM_ROCK_TOMB"})},
                {"vars", obj({{"VAR_RUSTBORO_STATE", 1}, {"VAR_PETALBURG_GYM_STATE", 3}})},
                {"defeated", defeated("MAP_RUSTBORO_CITY_GYM", {"1", "2"})},
            }),
            teach_tm(1, "ROCK TOMB"),
            //  The way from the gym to the Pokemon Center crosses (23,20..24):
            //  RustboroCity_EventScript_StolenGoodsTrigger0..4 (city state 1),
            //  ..._StolenGoodsScene.
            go("MAP_RUSTBORO_CITY", stolen, "ToStolenGoods", {.trigger = true}),
            cutscene(4000, 60000, TEAM(version) + " steals the DEVON GOODS"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_STATE", 2}, {"VAR_RUSTURF_TUNNEL_STATE", 2}, {"VAR_ROUTE116_STATE", 1}})},
                {"flags", strings({"FLAG_DEVON_GOODS_STOLEN", "FLAG_HIDE_MR_BRINEY_ROUTE104_HOUSE", "FLAG_HIDE_PEEKO_BRINEY_HOUSE"})},
                {"clear_flags", strings({"FLAG_HIDE_DEVON_RUSTBORO", "FLAG_HIDE_BRINEY_ROUTE116",
                                         "FLAG_HIDE_PEEKO_RUSTURF_TUNNEL", "FLAG_HIDE_GRUNT_RUSTURF_TUNNEL"})},
            }),
            heal(PC_OF("RUSTBORO"), "RoxanneToRustboroPC"),
            save()
        )},
    }));
    return segs;
}


const Json& story_spec(Version version){
    static const auto make = [](Version game){
        Json segments = Json::array();
        for (Json chapter : {CHAPTER0(game), CHAPTER1(game), CHAPTER2(game), CHAPTER3(game), CHAPTER4(game), CHAPTER5(game)}){
            for (const Json& seg : chapter.items()){
                segments.push_back(seg);
            }
        }
        //  On top of EventScript_ResetAllMapFlags (data/scripts/new_game.inc),
        //  which the engine reads itself.
        Json flags = Json::array();
        //  The decorations of the two bedrooms are hidden until a secret base
        //  sets them (SecretBase_EventScript_SetDecorationFlags on each visit).
        for (int i = 2; i < 16; i++){
            flags.push_back(Json("FLAG_DECORATION_" + std::to_string(i)));
        }
        Json initial = obj({
            {"flags", flags},
            //  Where the maps' ON_TRANSITION scripts put people in a new game.
            {"objects", obj({
                //  LittlerootTown_EventScript_SetTwinGuardingRoutePos.
                {"MAP_LITTLEROOT_TOWN",
                    placed("0", obj({{"x", 7}, {"y", 2}, {"movement_type", "MOVEMENT_TYPE_FACE_DOWN"}}))},
                //  LittlerootTown_MaysHouse_2F_EventScript_RivalCheckingNotebook:
                //  MAY.
                {"MAP_LITTLEROOT_TOWN_MAYS_HOUSE_2F",
                    placed("0", obj({{"x", 7}, {"y", 2}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}}))},
                //  OldaleTown_OnTransition: the Mart's employee (until his
                //  POTION is taken, which the story does not do) and the MANIAC
                //  in the way west (until the POKeDEX).
                {"MAP_OLDALE_TOWN", obj({
                    {"1", obj({{"x", 13}, {"y", 14}, {"movement_type", "MOVEMENT_TYPE_FACE_DOWN"}})},
                    {"2", obj({{"x", 1}, {"y", 11}, {"movement_type", "MOVEMENT_TYPE_FACE_LEFT"}})},
                })},
                //  PetalburgCity_OnTransition (Petalburg state 0): the boy
                //  who shows the way to the gym.
                {"MAP_PETALBURG_CITY", placed("8", obj({{"x", 5}, {"y", 11}}))},
                //  PetalburgCity_Gym_EventScript_154543 (gym state < 6): NORMAN
                //  at the entrance.
                {"MAP_PETALBURG_CITY_GYM", placed("0", obj({{"x", 4}, {"y", 107}}))},
            })},
        });
        return obj({{"segments", segments}, {"initial_state", initial}});
    };
    static const Json RUBY = make(Version::RUBY);
    static const Json SAPPHIRE = make(Version::SAPPHIRE);
    return version == Version::RUBY ? RUBY : SAPPHIRE;
}



}
}
}
}
