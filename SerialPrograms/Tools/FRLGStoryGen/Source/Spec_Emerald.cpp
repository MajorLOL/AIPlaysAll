/*  FRLG Story Generator: the Emerald story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of the former Python Emerald generator's story_spec_emerald.py:
 *  the main story of Pokemon Emerald as a list of segments, in the format of
 *  the FRLG story (Spec.h, its helpers).
 *
 *  Part 1: from the moving truck to Roxanne's Stone Badge (Rustboro City).
 *
 *  Every position, flag, var and trigger here comes from the event scripts of
 *  pret/pokeemerald (data/maps/<Map>/scripts.inc, data/scripts/<file>.inc and
 *  map.json). Comments name the script that does the thing.
 *
 *  The player is a boy (BRENDAN): the program picks BOY in the intro. His home
 *  is the house on the left (LittlerootTown_BrendansHouse_*), the rival MAY
 *  lives on the right (LittlerootTown_MaysHouse_*).
 *
 *  Each segment starts where the previous one saved. Starter-specific steps use
 *  only({"TORCHIC"}, ...).
 *
 */

#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecEmeraldHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


//  ---------------------------------------------------------------- chapter 0
//  Truck -> home -> clock -> TV -> MAY's house -> Route 101 (BIRCH) ->
//  starter -> Route 103 (MAY) -> POKeDEX -> Running Shoes.
Json CHAPTER0(){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C0_01_TRUCK_TO_CLOCK"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Out of the truck, set the clock in your room"},
        //  src/new_game.c, WarpToTruck(): WARP_ID_NONE and -1, -1, so the
        //  player stands in the middle of the 5x5 truck (src/overworld.c).
        {"start", obj({{"map", "MAP_INSIDE_OF_TRUCK"}, {"x", 2}, {"y", 2}, {"facing", "down"}})},
        {"steps", L(
            //  The truck drives (STEP_CB_TRUCK) until the door opens
            //  (Task_HandleTruckSequence, 14.5 s without buttons). Then
            //  (3,2) InsideOfTruck_EventScript_SetIntroFlags and the light
            //  at (4,2), a warp to MAP_DYNAMIC (setdynamicwarp Littleroot
            //  3,10) that takes one more RIGHT (MB_EAST_ARROW_WARP).
            press("TRUCK", 4, 600, "The truck ride, and out of the door"),
            //  LittlerootTown_EventScript_StepOffTruckMale, then in the
            //  house PlayersHouse_1F_EventScript_EnterHouseMovingIn: the
            //  player walks up one tile at the end.
            cutscene(8000, 60000, "Mom: our new home"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 4}, {"VAR_LITTLEROOT_HOUSES_STATE_BRENDAN", 1}})},
                {"flags", strings({"FLAG_HIDE_LITTLEROOT_TOWN_MAYS_HOUSE_MOM", "FLAG_HIDE_LITTLEROOT_TOWN_MAYS_HOUSE_TRUCK",
                                   "FLAG_HIDE_LITTLEROOT_TOWN_BRENDANS_HOUSE_RIVAL_MOM",
                                   "FLAG_HIDE_LITTLEROOT_TOWN_BRENDANS_HOUSE_RIVAL_SIBLING",
                                   "FLAG_HIDE_LITTLEROOT_TOWN_BRENDANS_HOUSE_2F_POKE_BALL",
                                   "FLAG_HIDE_LITTLEROOT_TOWN_BRENDANS_HOUSE_TRUCK", "FLAG_HIDE_LITTLEROOT_TOWN_MOM_OUTSIDE"})},
                {"clear_flags", strings({"FLAG_HIDE_LITTLEROOT_TOWN_FAT_MAN"})},
                //  LittlerootTown_BrendansHouse_1F_EventScript_MoveMomToDoor.
                {"objects", placed("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                    placed("LOCALID_PLAYERS_HOUSE_1F_MOM", obj({{"x", 9}, {"y", 8}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
                //  LittlerootTown_BrendansHouse_1F_EventScript_SetMovingBoxes.
                {"script_tiles", L(strings({"MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                                            "LittlerootTown_BrendansHouse_1F_EventScript_SetMovingBoxes"}))},
            }),
            pos("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F", 8, 7, "up"),
            //  Up the stairs: the 2F's ON_TRANSITION sets the intro state 5
            //  (PlayersHouse_2F_EventScript_BlockStairsUntilClockIsSet).
            setst({{"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 5}})}}),
            //  PlayersHouse_2F_EventScript_WallClock: the clock (bg event
            //  (5,1)) is set (StartWallClock: A, then YES), Mom comes up.
            talk("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_2F", {.xy = xy(5, 1), .mode = "plain", .label = "WallClock"}),
            cutscene(6000, 90000, "Set the clock, Mom comes up", {.answer = "yes"}),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 6}})},
                {"flags", strings({"FLAG_SET_WALL_CLOCK", "FLAG_HIDE_LITTLEROOT_TOWN_PLAYERS_HOUSE_VIGOROTH_1",
                                   "FLAG_HIDE_LITTLEROOT_TOWN_PLAYERS_HOUSE_VIGOROTH_2"})},
                //  ..._EventScript_MoveMomToTV (intro state 6).
                {"objects", placed("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                    placed("LOCALID_PLAYERS_HOUSE_1F_MOM", obj({{"x", 4}, {"y", 5}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
            }),
            //  PlayersHouse_2F_EventScript_MomComesUpstairsMale: turned to her.
            pos("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_2F", 5, 2, "right"),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_02_TV_AND_NEIGHBOR"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Dad on TV, meet MAY next door"},
        {"steps", L(
            //  Down the stairs: LittlerootTown_BrendansHouse_1F_EventScript_
            //  PetalburgGymReport (intro state 6). The player walks down 2,
            //  left 4 (PlayerApproachTVForGymMale, PlayerMoveToTVMale).
            go("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F", tiles({{8, 3}}), "DownTheStairs"),
            cutscene(10000, 90000, "Dad on TV"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_INTRO_STATE", 7}})},
                {"flags", strings({"FLAG_SYS_TV_HOME"})},
                {"objects", placed("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F",
                    placed("LOCALID_PLAYERS_HOUSE_1F_MOM", obj({{"x", 2}, {"y", 6}, {"movement_type", "MOVEMENT_TYPE_FACE_RIGHT"}})))},
            }),
            //  From (8,3) (one step down off the stairs): down 2, left 3, left 1.
            pos("MAP_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F", 4, 5, "left"),
            //  LittlerootTown_MaysHouse_1F_EventScript_YoureNewNeighbor
            //  (VAR_LITTLEROOT_HOUSES_STATE_BRENDAN 1): MAY's mother comes
            //  to the door.
            go("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F", tiles({{2, 8}, {1, 8}}), "ToMaysHouse"),
            cutscene(3000, 40000, "MAY's mother"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_HOUSES_STATE_BRENDAN", 2}})},
                {"flags", strings({"FLAG_MET_RIVAL_MOM"})},
                {"objects", placed("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F",
                    placed("LOCALID_RIVALS_HOUSE_1F_MOM", obj({{"x", 3}, {"y", 8}, {"movement_type", "MOVEMENT_TYPE_FACE_LEFT"}})))},
            }),
            //  Common_Movement_WalkInPlaceFasterRight: turned to her.
            pos("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_1F", 2, 8, "right"),
            //  The 2F's ON_TRANSITION: VAR_LITTLEROOT_RIVAL_STATE 2 for a boy
            //  (LittlerootTown_MaysHouse_2F_EventScript_SetReadyToMeetMay).
            //  Her POKe BALL (5,4) starts ..._EventScript_MeetMay.
            //  (Set on arrival, not before: on 1F the state 2 makes the
            //  MeetRival triggers by the stairs active.)
            go("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_2F", tiles({{1, 2}}), "UpToMaysRoom"),
            setst({{"vars", obj({{"VAR_LITTLEROOT_RIVAL_STATE", 2}})}}),
            talk("MAP_LITTLEROOT_TOWN_MAYS_HOUSE_2F", {.xy = xy(5, 4), .mode = "plain", .label = "MaysPokeBall"}),
            cutscene(6000, 60000, "MAY"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_RIVAL_STATE", 3}, {"VAR_LITTLEROOT_TOWN_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_LITTLEROOT_TOWN_MAYS_HOUSE_2F_POKE_BALL"})},
                {"clear_flags", strings({"FLAG_HIDE_LITTLEROOT_TOWN_MAYS_HOUSE_RIVAL_BEDROOM"})},
                {"objects", obj({
                    {"MAP_LITTLEROOT_TOWN_MAYS_HOUSE_2F",
                        placed("LOCALID_RIVALS_HOUSE_2F_RIVAL", obj({{"x", 8}, {"y", 2}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}}))},
                    //  LittlerootTown_EventScript_SetTwinPos (not rescued,
                    //  town state 1): the twin stands at (10,1), facing up.
                    {"MAP_LITTLEROOT_TOWN",
                        placed("LOCALID_LITTLEROOT_TWIN", obj({{"x", 10}, {"y", 1}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}}))},
                })},
            }),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_03_BIRCH_STARTER"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Save PROF. BIRCH on Route 101, choose the starter"},
        {"state", obj({
            {"objects", placed("MAP_LITTLEROOT_TOWN",
                placed("LOCALID_LITTLEROOT_TWIN", obj({{"x", 10}, {"y", 1}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
        })},
        {"steps", L(
            //  LittlerootTown_EventScript_GoSaveBirchTrigger (11,1), town state 1.
            go("MAP_LITTLEROOT_TOWN", tiles({{11, 1}}), "ToTwinTrigger", {.trigger = true}),
            cutscene(2000, 30000, "The twin: go and see"),
            setst({{"vars", obj({{"VAR_LITTLEROOT_TOWN_STATE", 2}})}}),
            pos("MAP_LITTLEROOT_TOWN", 11, 1, "left"),
            //  Route101_OnFrame sets VAR_ROUTE101_STATE 1 on the way in;
            //  Route101_EventScript_StartBirchRescue at (10,19)/(11,19): the
            //  player runs up 4, BIRCH and the ZIGZAGOON run in circles and end
            //  at (4,13) and (5,13).
            setst({{"vars", obj({{"VAR_ROUTE101_STATE", 1}})}}),
            go("MAP_ROUTE101", tiles({{11, 19}, {10, 19}}), "ToBirchRescue", {.trigger = true}),
            cutscene(6000, 60000, "BIRCH is chased"),
            setst({
                {"vars", obj({{"VAR_ROUTE101_STATE", 2}})},
                {"objects", placed("MAP_ROUTE101", obj({
                    {"LOCALID_ROUTE101_BIRCH", obj({{"x", 4}, {"y", 13}, {"movement_type", "MOVEMENT_TYPE_FACE_RIGHT"}})},
                    {"LOCALID_ROUTE101_ZIGZAGOON", obj({{"x", 5}, {"y", 13}, {"movement_type", "MOVEMENT_TYPE_FACE_LEFT"}})},
                }))},
            }),
            pos("MAP_ROUTE101", 11, 15, "left"),
            //  Route101_EventScript_BirchsBag (7,14): special ChooseStarter,
            //  then the battle with ZIGZAGOON (level 2). The C++ picks the
            //  starter in the bag (STARTER_PICK) before the battle.
            talk("MAP_ROUTE101", {.xy = xy(7, 14), .mode = "plain", .label = "BirchsBag"}),
            obj({{"starter_pick", true}, {"label", "Pick the starter"}}),
            battle("Wild ZIGZAGOON (BIRCH)", 40000),
            //  ..._EventScript_GiveStarterEvent in the lab: nickname NO,
            //  "go and see MAY" YES.
            cutscene(6000, 90000, "BIRCH's lab: the starter is yours", {.answer = "NO,YES", .heals = true}),
            setst({
                {"flags", strings({"FLAG_SYS_POKEMON_GET", "FLAG_RESCUED_BIRCH", "FLAG_HIDE_ROUTE_101_BIRCH_ZIGZAGOON_BATTLE",
                                   "FLAG_HIDE_ROUTE_101_BIRCH_STARTERS_BAG", "FLAG_HIDE_ROUTE_101_ZIGZAGOON",
                                   "FLAG_HIDE_LITTLEROOT_TOWN_MAYS_HOUSE_RIVAL_BEDROOM"})},
                {"clear_flags", strings({"FLAG_HIDE_LITTLEROOT_TOWN_BIRCHS_LAB_BIRCH", "FLAG_HIDE_ROUTE_101_BOY"})},
                {"vars", obj({{"VAR_BIRCH_LAB_STATE", 3}, {"VAR_ROUTE101_STATE", 3}})},
                //  Rescued: the twin stands by the north exit.
                {"objects", placed("MAP_LITTLEROOT_TOWN",
                    placed("LOCALID_LITTLEROOT_TWIN", obj({{"x", 10}, {"y", 1}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})))},
            }),
            pos("MAP_LITTLEROOT_TOWN_PROFESSOR_BIRCHS_LAB", 6, 5, "up"),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_04_TRAIN_FOR_MAY"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Train on Route 101 for MAY"},
        {"steps", plus(grind_all_rse("RIVAL1", "MAP_ROUTE101", rect(12, 9, 16, 12), PC_OF("OLDALE"), "GrindRoute101"), save(false))},
    }));
    segs.push_back(obj({
        {"id", "C0_05_MAY_ROUTE103"}, {"chapter", 0}, {"has_dex", false},
        {"title", "Battle MAY on Route 103"},
        {"steps", L(
            //  Route103_EventScript_Rival -> RivalMay: a battle, she leaves
            //  (Route103_EventScript_RivalEnd).
            talk("MAP_ROUTE103", {.obj = "LOCALID_ROUTE103_RIVAL", .mode = "battle", .label = "MAY (Route 103)", .dirs = strings({"right"})}),
            cutscene(3000, 40000, "MAY goes back"),
            setst({
                {"vars", obj({{"VAR_BIRCH_LAB_STATE", 4}, {"VAR_OLDALE_RIVAL_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_ROUTE_103_RIVAL", "FLAG_DEFEATED_RIVAL_ROUTE103"})},
                {"clear_flags", strings({"FLAG_HIDE_LITTLEROOT_TOWN_BIRCHS_LAB_RIVAL", "FLAG_HIDE_OLDALE_TOWN_RIVAL"})},
            }),
            //  Route103_Movement_WatchRivalExitFacingEastOrWest: she goes down.
            pos("MAP_ROUTE103", 9, 3, "down"),
            heal(PC_OF("OLDALE"), "Route103ToOldalePC"),
            save(false)
        )},
    }));
    segs.push_back(obj({
        {"id", "C0_06_POKEDEX"}, {"chapter", 0}, {"has_dex", false},
        {"title", "MAY in Oldale, the POKeDEX, the Running Shoes"},
        {"steps", L(
            //  OldaleTown_EventScript_RivalTrigger1..3 (8..10,19), Oldale
            //  rival state 1: MAY waits at (11,19) by the way south.
            go("MAP_OLDALE_TOWN", tiles({{8, 19}}), "ToOldaleMay", {.trigger = true}),
            cutscene(2000, 30000, "MAY: let's go back"),
            setst({
                {"vars", obj({{"VAR_OLDALE_RIVAL_STATE", 2}})},
                {"flags", strings({"FLAG_HIDE_OLDALE_TOWN_RIVAL"})},
            }),
            //  OldaleTown_Movement_WatchRivalExit: she goes down.
            pos("MAP_OLDALE_TOWN", 8, 19, "down"),
            //  Into the lab: ..._EventScript_GivePokedexEvent (lab state 4),
            //  the player walks up 7, the POKeDEX, MAY's POKe BALLS.
            go("MAP_LITTLEROOT_TOWN_PROFESSOR_BIRCHS_LAB", tiles({{6, 12}, {7, 12}}), "ToLabForPokedex"),
            cutscene(10000, 120000, "The POKeDEX and five POKe BALLS"),
            setst({
                {"vars", obj({{"VAR_BIRCH_LAB_STATE", 5}, {"VAR_OLDALE_TOWN_STATE", 1}, {"VAR_LITTLEROOT_RIVAL_STATE", 4},
                              {"VAR_LITTLEROOT_TOWN_STATE", 3}})},
                {"flags", strings({"FLAG_SYS_POKEDEX_GET", "FLAG_ADVENTURE_STARTED"})},
            }),
            //  ..._Movement_PlayerEnterLabForPokedex: 7 up from the door
            //  (6,12); then turned to MAY, who steps up on the right.
            pos("MAP_LITTLEROOT_TOWN_PROFESSOR_BIRCHS_LAB", 6, 5, "right"),
            //  The way north crosses (10,2)/(11,2):
            //  LittlerootTown_EventScript_GiveRunningShoesTrigger0/1.
            go("MAP_LITTLEROOT_TOWN", tiles({{10, 2}}), "ToRunningShoes", {.trigger = true}),
            cutscene(6000, 60000, "Mom: the Running Shoes"),
            setst({
                {"vars", obj({{"VAR_LITTLEROOT_TOWN_STATE", 4}})},
                {"flags", strings({"FLAG_SYS_B_DASH", "FLAG_RECEIVED_RUNNING_SHOES", "FLAG_HIDE_LITTLEROOT_TOWN_MOM_OUTSIDE"})},
            }),
            //  LittlerootTown_EventScript_MomApproachPlayer0: turned to her.
            pos("MAP_LITTLEROOT_TOWN", 10, 2, "down"),
            heal(PC_OF("OLDALE"), "LittlerootToOldalePC"),
            save(true)
        )},
    }));
    return segs;
}


//  ---------------------------------------------------------------- chapter 1
//  Route 102 -> Petalburg (Dad, Wally) -> Route 104 -> Petalburg Woods ->
//  Rustboro -> Roxanne.
Json CHAPTER1(){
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
            //  WallyTutorial), back in the gym (..._ReturnFromWallyTutorial).
            talk("MAP_PETALBURG_CITY_GYM", {.obj = "LOCALID_PETALBURG_GYM_NORMAN", .mode = "plain", .label = "Dad"}),
            cutscene(30000, 240000, "WALLY catches a RALTS"),
            setst({
                {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 2}, {"VAR_PETALBURG_CITY_STATE", 3}})},
                {"flags", strings({"FLAG_HIDE_PETALBURG_CITY_WALLYS_MOM", "FLAG_HIDE_PETALBURG_CITY_WALLY",
                                   "FLAG_HIDE_PETALBURG_GYM_WALLY", "FLAG_HIDE_LITTLEROOT_TOWN_BIRCHS_LAB_RIVAL"})},
            }),
            pos("MAP_PETALBURG_CITY_GYM", 4, 108, "up"),
            //  PetalburgCity_EventScript_Scott0..3 (4,10..13): the way west.
            go("MAP_PETALBURG_CITY", tiles({{4, 10}, {4, 11}, {4, 12}, {4, 13}}), "ToScott", {.trigger = true}),
            cutscene(4000, 60000, "SCOTT"),
            setst({
                {"vars", obj({{"VAR_SCOTT_PETALBURG_ENCOUNTER", 1}})},
                {"flags", strings({"FLAG_HIDE_PETALBURG_CITY_SCOTT"})},
            }),
            heal(PC_OF("PETALBURG"), "ScottToPetalburgPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C1_03_TRAIN_WOODS"}, {"chapter", 1},
        {"title", "Train on Route 102 for Petalburg Woods"},
        {"steps", plus(grind_all_rse("WOODS", "MAP_ROUTE102", rect(3, 4, 9, 6), PC_OF("PETALBURG"), "GrindRoute102"), save())},
    }));
    segs.push_back(obj({
        {"id", "C1_04_PETALBURG_WOODS"}, {"chapter", 1},
        {"title", "Petalburg Woods: the Team Aqua grunt"},
        {"steps", L(
            //  PetalburgWoods_EventScript_DevonResearcherLeft/Right (26,23)/(27,23).
            go("MAP_PETALBURG_WOODS", tiles({{26, 23}, {27, 23}}), "ToDevonResearcher", {.trigger = true}),
            cutscene(6000, 60000, "Team Aqua"),
            battle("Team Aqua grunt (Petalburg Woods)", 40000),
            cutscene(4000, 60000, "The grunt runs, a GREAT BALL"),
            setst({
                {"vars", obj({{"VAR_PETALBURG_WOODS_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_PETALBURG_WOODS_AQUA_GRUNT", "FLAG_HIDE_PETALBURG_WOODS_DEVON_EMPLOYEE"})},
            }),
            //  Route104_EventScript_Boy2 (5,26), north of the woods, gives TM09
            //  without a condition. TREECKO is the only starter who learns it.
            only(strings({"TREECKO"}), L(
                talk("MAP_ROUTE104", {.obj = "31", .label = "BulletSeedBoy"}),
                setst({{"flags", strings({"FLAG_RECEIVED_TM_BULLET_SEED"})}}),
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
            //  With BULLET SEED TREECKO beats the GEODUDEs of the gym's three
            //  trainers at once: four levels, some 18 minutes in the grass. The
            //  others train on Route 116.
            only(strings({"TREECKO"}), L(
                talk("MAP_RUSTBORO_CITY_GYM", {.obj = "1", .mode = "battle", .label = "Josh"}),
                talk("MAP_RUSTBORO_CITY_GYM", {.obj = "2", .mode = "battle", .label = "Tommy"}),
                talk("MAP_RUSTBORO_CITY_GYM", {.obj = "4", .mode = "battle", .label = "Marc"}),
                heal(PC_OF("RUSTBORO"), "GymToRustboroPC")
            ))
        ) + plus(grind_all_rse("ROXANNE", "MAP_ROUTE116", rect(10, 7, 16, 9), PC_OF("RUSTBORO"), "GrindRoute116"), save())},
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
            talk("MAP_RUSTBORO_CITY_GYM", {.xy = xy(5, 2), .mode = "battle", .label = "Roxanne", .dirs = strings({"up"})}),
            cutscene(3000, 60000, "Stone Badge + TM39"),
            //  Save at once: a failure on the way out must not cost the badge.
            save(),
            //  RustboroCity_Gym_EventScript_RoxanneDefeated (TM39 ROCK TOMB).
            setst({
                {"flags", strings({"FLAG_DEFEATED_RUSTBORO_GYM", "FLAG_BADGE01_GET", "FLAG_RECEIVED_TM39"})},
                {"vars", obj({{"VAR_RUSTBORO_CITY_STATE", 1}, {"VAR_PETALBURG_GYM_STATE", 3}})},
            }),
            teach_tm(1, "ROCK TOMB"),
            //  The way from the gym to the Pokemon Center crosses (23,20..24):
            //  RustboroCity_EventScript_StolenGoodsTrigger0..4 (city state 1).
            go("MAP_RUSTBORO_CITY", stolen, "ToStolenGoods", {.trigger = true}),
            cutscene(4000, 60000, "Team Aqua steals the DEVON GOODS"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_CITY_STATE", 2}, {"VAR_RUSTURF_TUNNEL_STATE", 2}, {"VAR_ROUTE116_STATE", 1}})},
                {"flags", strings({"FLAG_DEVON_GOODS_STOLEN", "FLAG_HIDE_BRINEYS_HOUSE_MR_BRINEY", "FLAG_HIDE_BRINEYS_HOUSE_PEEKO"})},
                {"clear_flags", strings({"FLAG_HIDE_RUSTBORO_CITY_DEVON_EMPLOYEE_1", "FLAG_HIDE_ROUTE_116_MR_BRINEY",
                                         "FLAG_HIDE_RUSTURF_TUNNEL_PEEKO", "FLAG_HIDE_RUSTURF_TUNNEL_AQUA_GRUNT"})},
            }),
            heal(PC_OF("RUSTBORO"), "RoxanneToRustboroPC"),
            save()
        )},
    }));
    return segs;
}


const Json& story_spec(){
    static const Json spec = []{
        Json segments = Json::array();
        for (Json chapter : {CHAPTER0(), CHAPTER1(), CHAPTER2(), CHAPTER3(), CHAPTER4(), CHAPTER5()}){
            for (const Json& seg : chapter.items()){
                segments.push_back(seg);
            }
        }
        Json flags = Json::array();
        //  The decorations of the two bedrooms are hidden until a secret base
        //  sets them (SecretBase_EventScript_SetDecorationFlags on each visit).
        for (int i = 1; i < 15; i++){
            flags.push_back(Json("FLAG_DECORATION_" + std::to_string(i)));
        }
        Json initial = obj({
            {"flags", flags},
            //  PetalburgCity_Gym_EventScript_MoveNormanToEntrance (gym state < 6).
            {"objects", placed("MAP_PETALBURG_CITY_GYM",
                placed("LOCALID_PETALBURG_GYM_NORMAN", obj({{"x", 4}, {"y", 107}})))},
        });
        return obj({{"segments", segments}, {"initial_state", initial}});
    }();
    return spec;
}



}
}
}
}
