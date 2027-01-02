/*  FRLG Story Generator: chapter 2 of the Emerald story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  From the stolen DEVON GOODS (Rustboro City, one badge) to CAPT. STERN in the
 *  OCEANIC MUSEUM (Slateport City, two badges). The style and the rules of
 *  Spec_Emerald.cpp: every position, flag and var comes from the event scripts
 *  of pret/pokeemerald, comments name the script that does the thing.
 *
 */

#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecEmeraldHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


//  ---------------------------------------------------------------- chapter 2
//  Route 116 -> Rusturf Tunnel -> DEVON CORP -> MAY -> MR. BRINEY -> Dewford
//  Town (Granite Cave, Brawly) -> Slateport City (Shipyard, OCEANIC MUSEUM).
Json CHAPTER2(){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C2_01_RUSTURF_TUNNEL"}, {"chapter", 2},
        {"title", "Rusturf Tunnel: the DEVON GOODS and PEEKO"},
        {"steps", L(
            //  RustboroCity_EventScript_HelpGetGoodsTrigger0..3 (city state 2)
            //  close the way to Route 116: (30,9), (29,10), (30,11), (30,12).
            //  Not (30,12): there the employee walks down to (30,11).
            go("MAP_RUSTBORO_CITY", tiles({{30, 11}}), "ToDevonEmployee", {.trigger = true}),
            cutscene(3000, 60000, "The man from DEVON was robbed"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_CITY_STATE", 3}})},
                {"flags", strings({"FLAG_INTERACTED_WITH_DEVON_EMPLOYEE_GOODS_STOLEN"})},
            }),
            //  ..._EventScript_EmployeeFacePlayerDown1: he is above the player.
            pos("MAP_RUSTBORO_CITY", 30, 11, "up"),
            //  Route116_EventScript_BrineyTrigger (47,9), in front of the
            //  tunnel: MR. BRINEY at (46,9), the player ends facing him.
            go("MAP_ROUTE116", tiles({{47, 9}}), "ToMrBriney", {.trigger = true}),
            cutscene(4000, 60000, "MR. BRINEY: PEEKO was taken"),
            setst({{"vars", obj({{"VAR_ROUTE116_STATE", 2}})}}),
            pos("MAP_ROUTE116", 47, 9, "left"),
            //  RusturfTunnel_EventScript_AquaGruntBackUp (9,4), (9,5): the
            //  grunt goes to (14,5) and PEEKO to (14,4), as in map.json.
            go("MAP_RUSTURF_TUNNEL", tiles({{9, 4}, {9, 5}}), "ToAquaGruntBacksUp", {.trigger = true}),
            cutscene(3000, 60000, "Team Aqua in the tunnel"),
            setst({{"vars", obj({{"VAR_RUSTURF_TUNNEL_STATE", 3}})}}),
            //  RusturfTunnel_EventScript_Grunt: the battle, the DEVON GOODS,
            //  MR. BRINEY thanks the player. The player makes room for the
            //  grunt (to (13,4)) and for BRINEY (back to (13,5)).
            talk("MAP_RUSTURF_TUNNEL", {.obj = "LOCALID_RUSTURF_TUNNEL_GRUNT", .mode = "battle",
                                        .label = "Team Aqua grunt (Rusturf Tunnel)", .dirs = strings({"right"})}),
            cutscene(10000, 120000, "The DEVON GOODS and PEEKO"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_CITY_STATE", 4}, {"VAR_BRINEY_HOUSE_STATE", 1}})},
                {"flags", strings({"FLAG_RECOVERED_DEVON_GOODS", "FLAG_HIDE_ROUTE_116_MR_BRINEY",
                                   "FLAG_HIDE_RUSTURF_TUNNEL_AQUA_GRUNT", "FLAG_HIDE_RUSTURF_TUNNEL_PEEKO",
                                   "FLAG_HIDE_RUSTURF_TUNNEL_BRINEY"})},
                {"clear_flags", strings({"FLAG_DEVON_GOODS_STOLEN"})},
            }),
            pos("MAP_RUSTURF_TUNNEL", 13, 5, "left"),
            //  Route116_OnTransition with FLAG_RECOVERED_DEVON_GOODS:
            //  Route116_EventScript_SetWandasBoyfriendPos.
            setst({{"objects", placed("MAP_ROUTE116",
                placed("LOCALID_ROUTE116_WANDAS_BF", obj({{"x", 38}, {"y", 10}})))}}),
            //  RustboroCity_EventScript_ReturnGoodsTrigger0..3 (city state 4):
            //  a GREAT BALL, then a warp to DEVON CORP 3F.
            go("MAP_RUSTBORO_CITY", tiles({{30, 9}, {31, 10}, {30, 11}, {30, 12}}), "BackToDevonEmployee", {.trigger = true}),
            //  RustboroCity_DevonCorp_3F_EventScript_MeetPresident: the player
            //  follows to MR. STONE, the LETTER, the POKeNAV, the party is
            //  healed. No questions.
            cutscene(30000, 240000, "DEVON CORP: the LETTER and the POKeNAV", {.heals = true}),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_CITY_STATE", 6}, {"VAR_DEVON_CORP_3F_STATE", 1}, {"VAR_BRINEY_LOCATION", 1}})},
                {"flags", strings({"FLAG_RETURNED_DEVON_GOODS", "FLAG_HIDE_RUSTBORO_CITY_DEVON_EMPLOYEE_1",
                                   "FLAG_SYS_POKENAV_GET", "FLAG_RECEIVED_POKENAV",
                                   "FLAG_HIDE_RUSTBORO_CITY_POKEMON_SCHOOL_SCOTT", "FLAG_HIDE_ROUTE_116_WANDAS_BOYFRIEND"})},
                {"clear_flags", strings({"FLAG_HIDE_RUSTURF_TUNNEL_WANDAS_BOYFRIEND", "FLAG_HIDE_RUSTURF_TUNNEL_WANDA",
                                         "FLAG_HIDE_BRINEYS_HOUSE_MR_BRINEY", "FLAG_HIDE_BRINEYS_HOUSE_PEEKO",
                                         "FLAG_HIDE_RUSTBORO_CITY_RIVAL"})},
                {"objects", placed("MAP_RUSTBORO_CITY_DEVON_CORP_3F",
                    placed("LOCALID_DEVON_CORP_3F_EMPLOYEE", obj({{"x", 15}, {"y", 3}})))},
            }),
            pos("MAP_RUSTBORO_CITY_DEVON_CORP_3F", 14, 5, "right"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_02_MATCH_CALL"}, {"chapter", 2},
        {"title", "Out of DEVON CORP: MATCH CALL on the POKeNAV"},
        {"steps", L(
            //  RustboroCity_OnFrame (city state 6), when the player is out of
            //  the door: RustboroCity_EventScript_ScientistAddMatchCall. The
            //  player walks down one tile, the scientist comes out.
            go("MAP_RUSTBORO_CITY", tiles({{11, 16}}), "OutOfDevonCorp"),
            cutscene(8000, 60000, "A scientist adds MATCH CALL to the POKeNAV"),
            //  RustboroCity_EventScript_MatchCallTutorial: a start menu
            //  (ScriptMenu_CreateStartMenuForPokenavTutorial) that only goes
            //  on with its fourth row, POKeNAV. B or another row: "Please
            //  select the POKeNAV", and the menu again.
            press("DOWN", 3, 400, "Start menu: POKeNAV"),
            press("A", 1, 6000, "Open the POKeNAV"),
            //  OpenPokenavForTutorial: HOENN MAP, CONDITION, MATCH CALL,
            //  SWITCH OFF; only MATCH CALL does something
            //  (HandleMainMenuInputTutorial). B does nothing until a call.
            press("DOWN", 2, 600, "POKeNAV: MATCH CALL"),
            press("A", 1, 5000, "Open MATCH CALL"),
            //  The list has MR. STONE only; CALL is the first row of his menu
            //  (sMatchCallOptionsHasCheckPage and ...NoCheckPage).
            press("A", 1, 1500, "MATCH CALL: MR. STONE"),
            press("A", 1, 3000, "MATCH CALL: CALL"),
            //  B reads the call, ends it (CB2_HandleCallExitInput), leaves the
            //  list and the POKeNAV (HandleMainMenuInputEndTutorial).
            press("B", 24, 600, "MR. STONE's call, close the POKeNAV"),
            cutscene(5000, 60000, "The scientist goes back to work"),
            setst({
                {"vars", obj({{"VAR_ROUTE104_STATE", 1}, {"VAR_RUSTBORO_CITY_STATE", 7}})},
                {"flags", strings({"FLAG_HAS_MATCH_CALL", "FLAG_ADDED_MATCH_CALL_TO_POKENAV", "FLAG_HIDE_RUSTBORO_CITY_SCIENTIST"})},
            }),
            pos("MAP_RUSTBORO_CITY", 11, 17, "up"),
            heal(PC_OF("RUSTBORO"), "DevonToRustboroPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_03_TO_DEWFORD"}, {"chapter", 2},
        {"title", "MAY in Rustboro City, MR. BRINEY's boat to Dewford Town"},
        {"steps", L(
            //  RustboroCity_EventScript_RivalTrigger0..7 (12..19,53), city
            //  state 7: the whole way south. (14,53) is on the way.
            go("MAP_RUSTBORO_CITY", tiles({{14, 53}}), "ToMay", {.trigger = true}),
            //  RustboroCity_EventScript_MayEncounter: MAY comes to the tile
            //  above, registers in the POKeNAV, "want to battle?": NO. (YES
            //  is a battle for experience only: TRAINER_MAY_RUSTBORO_*.)
            cutscene(6000, 90000, "MAY: a battle? No", {.answer = "NO"}),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_CITY_STATE", 8}, {"VAR_ROUTE104_STATE", 2}})},
                {"flags", strings({"FLAG_MET_RIVAL_RUSTBORO", "FLAG_ENABLE_RIVAL_MATCH_CALL"})},
            }),
            pos("MAP_RUSTBORO_CITY", 14, 53, "up"),
            //  Route104_MrBrineysHouse_EventScript_SetBrineyPeekoPos (house
            //  state 1): BRINEY and PEEKO walk around the table, (6..9,3..6),
            //  without a stop. The player waits below the table, facing up,
            //  and presses A until BRINEY comes past.
            setst({{"objects", placed("MAP_ROUTE104_MR_BRINEYS_HOUSE", obj({
                {"LOCALID_BRINEYS_HOUSE_BRINEY", obj({{"x", 7}, {"y", 6}})},
                {"LOCALID_BRINEYS_HOUSE_PEEKO", obj({{"x", 9}, {"y", 6}})},
            }))}}),
            //  Route104_MrBrineysHouse_EventScript_SailingIntro: "You want to
            //  sail with me?" YES.
            talk("MAP_ROUTE104_MR_BRINEYS_HOUSE", {.obj = "LOCALID_BRINEYS_HOUSE_BRINEY", .mode = "yes", .label = "MrBriney",
                                                   .dirs = strings({"up"}), .patience = 180}),
            //  Route104_EventScript_SailToDewford (frame script of Route 104,
            //  VAR_BOARD_BRINEY_BOAT_STATE 1). Dad calls on the POKeNAV on the
            //  way (Route104_EventScript_SailToDewfordDadCalls).
            cutscene(5000, 240000, "The boat to Dewford Town, Dad calls"),
            setst({
                {"vars", obj({{"VAR_BRINEY_LOCATION", 1}, {"VAR_BOARD_BRINEY_BOAT_STATE", 0}})},
                {"flags", strings({"FLAG_LANDMARK_MR_BRINEY_HOUSE", "FLAG_MR_BRINEY_SAILING_INTRO",
                                   "FLAG_HIDE_BRINEYS_HOUSE_MR_BRINEY", "FLAG_HIDE_BRINEYS_HOUSE_PEEKO",
                                   "FLAG_HIDE_RUSTBORO_CITY_RIVAL", "FLAG_HIDE_ROUTE_104_RIVAL",
                                   "FLAG_HIDE_ROUTE_104_MR_BRINEY", "FLAG_HIDE_ROUTE_104_MR_BRINEY_BOAT",
                                   "FLAG_ENABLE_NORMAN_MATCH_CALL"})},
                {"clear_flags", strings({"FLAG_HIDE_MR_BRINEY_DEWFORD_TOWN", "FLAG_HIDE_MR_BRINEY_BOAT_DEWFORD_TOWN"})},
            }),
            //  Route104_Movement_PlayerMoveForBriney.
            pos("MAP_DEWFORD_TOWN", 11, 9, "right"),
            heal(PC_OF("DEWFORD"), "BoatToDewfordPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_04_GRANITE_CAVE"}, {"chapter", 2},
        {"title", "Granite Cave: the LETTER for STEVEN"},
        {"steps", L(
            //  GraniteCave_StevensRoom_EventScript_Steven: the LETTER, TM47
            //  STEEL WING. He walks around the player to the exit; the player
            //  turns after him (GraniteCave_StevensRoom_Movement_PlayerTurnTowardExit).
            talk("MAP_GRANITE_CAVE_STEVENS_ROOM", {.obj = "LOCALID_GRANITE_CAVE_STEVEN", .label = "Steven", .dirs = strings({"down"})}),
            cutscene(4000, 60000, "STEVEN goes on"),
            setst({{"flags", strings({"FLAG_DELIVERED_STEVEN_LETTER", "FLAG_REGISTERED_STEVEN_POKENAV",
                                      "FLAG_HIDE_GRANITE_CAVE_STEVEN"})}}),
            pos("MAP_GRANITE_CAVE_STEVENS_ROOM", 7, 7, "up"),
            heal(PC_OF("DEWFORD"), "GraniteCaveToDewfordPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_05_TRAIN_BRAWLY"}, {"chapter", 2},
        {"title", "Train in Granite Cave for Brawly"},
        {"steps", plus(grind_all_rse("BRAWLY", "MAP_GRANITE_CAVE_1F", rect(28, 3, 40, 12), PC_OF("DEWFORD"), "GrindGraniteCave"), save())},
    }));
    segs.push_back(obj({
        {"id", "C2_06_BRAWLY"}, {"chapter", 2},
        {"title", "Defeat Brawly (Knuckle Badge)"},
        {"steps", L(
            //  The gym is dark; each trainer beaten makes the circle of light
            //  larger (DewfordTown_Gym_EventScript_SetFlashLevel).
            //  DewfordTown_Gym_EventScript_Brawly.
            talk("MAP_DEWFORD_TOWN_GYM", {.xy = xy(4, 3), .mode = "battle", .label = "Brawly", .dirs = strings({"up"})}),
            cutscene(5000, 60000, "Knuckle Badge + TM08"),
            //  Save at once: a failure on the way out must not cost the badge.
            save(),
            //  DewfordTown_Gym_EventScript_BrawlyDefeated (TM08 BULK UP).
            //  Common_EventScript_SetGymTrainers: nobody battles any more.
            setst({
                {"flags", strings({"FLAG_DEFEATED_DEWFORD_GYM", "FLAG_BADGE02_GET", "FLAG_RECEIVED_TM_BULK_UP",
                                   "FLAG_ENABLE_BRAWLY_MATCH_CALL", "FLAG_ENABLE_ROXANNE_FIRST_CALL"})},
                {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 4}, {"VAR_ROXANNE_CALL_STEP_COUNTER", 0}})},
                {"defeated", defeated("MAP_DEWFORD_TOWN_GYM", {"1", "2", "3", "5", "6", "7"})},
            }),
            heal(PC_OF("DEWFORD"), "BrawlyToDewfordPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_07_TO_SLATEPORT"}, {"chapter", 2},
        {"title", "MR. BRINEY's boat to Slateport City"},
        {"steps", L(
            //  DewfordTown_EventScript_Briney, from (11,9) only: the way onto
            //  the boat (DewfordTown_Movement_PlayerBoardBoat) is right, up.
            talk("MAP_DEWFORD_TOWN", {.obj = "LOCALID_DEWFORD_BRINEY", .mode = "plain", .label = "MrBriney", .dirs = strings({"right"})}),
            wait(4000, "MR. BRINEY: where are we bound?"),
            press("A", 1, 4000, "MR. BRINEY: where are we bound?"),
            //  MULTI_BRINEY_ON_DEWFORD: PETALBURG, SLATEPORT, EXIT; the cursor
            //  starts on EXIT, and B is EXIT.
            press("UP", 1, 600, "The list: SLATEPORT"),
            press("A", 1, 1000, "The list: SLATEPORT"),
            //  DewfordTown_EventScript_SailToSlateport.
            cutscene(15000, 240000, "The boat to Slateport City"),
            setst({
                {"vars", obj({{"VAR_BRINEY_LOCATION", 2}})},
                {"flags", strings({"FLAG_HIDE_MR_BRINEY_DEWFORD_TOWN", "FLAG_HIDE_MR_BRINEY_BOAT_DEWFORD_TOWN"})},
                {"clear_flags", strings({"FLAG_HIDE_ROUTE_109_MR_BRINEY", "FLAG_HIDE_ROUTE_109_MR_BRINEY_BOAT"})},
            }),
            //  DewfordTown_Movement_ExitBoatSlateport.
            pos("MAP_ROUTE109", 21, 23, "down"),
            heal(PC_OF("SLATEPORT"), "BeachToSlateportPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_08_OCEANIC_MUSEUM"}, {"chapter", 2},
        {"title", "The OCEANIC MUSEUM: the DEVON GOODS for CAPT. STERN"},
        {"steps", L(
            //  SlateportCity_SternsShipyard_1F_EventScript_Dock sends the
            //  player to the museum; the Team Aqua grunts who stand in line in
            //  front of it are gone after that.
            talk("MAP_SLATEPORT_CITY_STERNS_SHIPYARD_1F", {.obj = "LOCALID_DOCK", .label = "Dock"}),
            setst({{"flags", strings({"FLAG_DOCK_REJECTED_DEVON_GOODS", "FLAG_HIDE_SLATEPORT_CITY_TEAM_AQUA"})}}),
            //  SlateportCity_OceanicMuseum_1F_EventScript_PayEntranceFeeLeft/
            //  Right (9,7), (10,7): 50 for the ticket, YES. Without the money
            //  the player may go in as well (..._AllowEntranceAnyway).
            go("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_1F", tiles({{9, 7}}), "ToMuseumTicket", {.trigger = true}),
            cutscene(3000, 60000, "The ticket of the museum", {.answer = "yes"}),
            setst({{"vars", obj({{"VAR_SLATEPORT_MUSEUM_1F_STATE", 1}})}}),
            //  ..._EventScript_PayEntranceFeeLeft: turned to the counter.
            pos("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_1F", 9, 7, "left"),
            //  SlateportCity_OceanicMuseum_2F_EventScript_CaptStern: from the
            //  left (facing right) the player stays on his tile. Two grunts,
            //  one after the other without a heal, then ARCHIE.
            talk("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_2F", {.obj = "LOCALID_OCEANIC_MUSEUM_2F_CAPT_STERN", .mode = "plain",
                                                          .label = "CaptStern", .dirs = strings({"right"})}),
            cutscene(10000, 90000, "Team Aqua wants the DEVON GOODS"),
            battle("Team Aqua grunt 1 (OCEANIC MUSEUM)", 40000),
            cutscene(3000, 60000, "The other grunt"),
            battle("Team Aqua grunt 2 (OCEANIC MUSEUM)", 40000),
            cutscene(12000, 120000, "ARCHIE, the DEVON GOODS for CAPT. STERN", {.heals = true}),
            setst({
                {"vars", obj({{"VAR_REGISTER_BIRCH_STATE", 1}, {"VAR_SLATEPORT_OUTSIDE_MUSEUM_STATE", 1}})},
                {"flags", strings({"FLAG_HIDE_SLATEPORT_CITY_OCEANIC_MUSEUM_2F_ARCHIE",
                                   "FLAG_HIDE_SLATEPORT_CITY_OCEANIC_MUSEUM_2F_AQUA_GRUNT_1",
                                   "FLAG_HIDE_SLATEPORT_CITY_OCEANIC_MUSEUM_2F_AQUA_GRUNT_2",
                                   "FLAG_HIDE_SLATEPORT_CITY_OCEANIC_MUSEUM_2F_CAPTAIN_STERN",
                                   "FLAG_HIDE_SLATEPORT_CITY_OCEANIC_MUSEUM_AQUA_GRUNTS",
                                   "FLAG_DELIVERED_DEVON_GOODS", "FLAG_HIDE_ROUTE_110_TEAM_AQUA",
                                   "FLAG_HIDE_RUSTBORO_CITY_DEVON_CORP_3F_EMPLOYEE"})},
                {"clear_flags", strings({"FLAG_HIDE_ROUTE_116_DEVON_EMPLOYEE"})},
            }),
            pos("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_2F", 12, 6, "right"),
            //  SlateportCity_OnFrame (outside state 1), when the player is out
            //  of the door: SlateportCity_EventScript_ScottScene. The player
            //  only turns to the left.
            go("MAP_SLATEPORT_CITY", tiles({{30, 27}}), "OutOfTheMuseum"),
            cutscene(8000, 90000, "SCOTT registers in the POKeNAV"),
            //  SlateportCity_OnTransition puts the state of the ticket back.
            setst({
                {"vars", obj({{"VAR_SLATEPORT_OUTSIDE_MUSEUM_STATE", 2}, {"VAR_SLATEPORT_MUSEUM_1F_STATE", 0},
                              {"VAR_SCOTT_STATE", 2}})},
                {"flags", strings({"FLAG_ENABLE_SCOTT_MATCH_CALL", "FLAG_HIDE_SLATEPORT_CITY_SCOTT"})},
            }),
            pos("MAP_SLATEPORT_CITY", 30, 27, "left"),
            heal(PC_OF("SLATEPORT"), "MuseumToSlateportPC"),
            save()
        )},
    }));
    return segs;
}



}
}
}
}
