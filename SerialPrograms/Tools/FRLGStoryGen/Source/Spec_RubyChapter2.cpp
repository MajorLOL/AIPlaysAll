/*  FRLG Story Generator: chapter 2 of the Ruby and Sapphire story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From the stolen DEVON GOODS (Rustboro City, one badge) to CAPT. STERN in the
 *  OCEANIC MUSEUM (Slateport City, two badges). The style and the rules of
 *  Spec_RubyStory.cpp: every position, flag and var comes from the event scripts
 *  of pret/pokeruby, comments name the script that does the thing.
 *
 */

#include "Spec.h"
#include "SpecRubyHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


//  ---------------------------------------------------------------- chapter 2
//  Route 116 -> Rusturf Tunnel -> DEVON CORP -> MR. BRINEY -> Dewford Town
//  (Granite Cave, Brawly) -> Slateport City (Shipyard, OCEANIC MUSEUM).
//
//  Nothing of the POKeNAV has to be done by hand here: these games have no
//  MATCH CALL (data/maps/RustboroCity/scripts.inc has no frame script and no
//  scientist), so there is no segment C2_02. MAY, who comes to Rustboro City
//  now (RustboroCity_EventScript_RivalEncounter), has no trigger and no battle.
Json CHAPTER2(Version version){
    const std::string team = TEAM(version);
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C2_01_RUSTURF_TUNNEL"}, {"chapter", 2},
        {"title", "Rusturf Tunnel: the DEVON GOODS and PEEKO, the POKeNAV"},
        {"steps", L(
            //  RustboroCity_EventScript_HelpGetGoodsTrigger0..3 (city state 2)
            //  close the way to Route 116: (30,9), (29,10), (30,11), (30,12).
            //  (30,11): the player looks up at the employee, who stays at
            //  (30,10). (At (30,12) he would walk down to (30,11).)
            go("MAP_RUSTBORO_CITY", tiles({{30, 11}}), "ToDevonEmployee", {.trigger = true}),
            cutscene(3000, 60000, "The man from DEVON was robbed"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_STATE", 3}})},
                {"flags", strings({"FLAG_UNKNOWN_9F"})},
            }),
            pos("MAP_RUSTBORO_CITY", 30, 11, "up"),
            //  Route116_EventScript_150B6E (47,9), in front of the tunnel:
            //  MR. BRINEY at (46,9), the player ends facing him.
            go("MAP_ROUTE116", tiles({{47, 9}}), "ToMrBriney", {.trigger = true}),
            cutscene(4000, 60000, "MR. BRINEY: PEEKO was taken"),
            setst({{"vars", obj({{"VAR_ROUTE116_STATE", 2}})}}),
            pos("MAP_ROUTE116", 47, 9, "left"),
            //  RusturfTunnel_EventScript_15C9AB (9,4), (9,5): the grunt goes to
            //  (14,5) and PEEKO to (14,4), as in map.json.
            go("MAP_RUSTURF_TUNNEL", tiles({{9, 4}, {9, 5}}), "ToGruntBacksUp", {.trigger = true}),
            cutscene(3000, 60000, team + " in the tunnel"),
            setst({{"vars", obj({{"VAR_RUSTURF_TUNNEL_STATE", 3}})}}),
            //  RusturfTunnel_EventScript_15C9EA: the battle, the DEVON GOODS,
            //  MR. BRINEY thanks the player. The player makes room for the
            //  grunt (to (13,4)) and for BRINEY (back to (13,5), then
            //  RusturfTunnel_Movement_15CA9F turns him up).
            talk("MAP_RUSTURF_TUNNEL", {.obj = "5", .mode = "battle",
                                        .label = team + " grunt (Rusturf Tunnel)", .dirs = strings({"right"})}),
            cutscene(10000, 120000, "The DEVON GOODS and PEEKO"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_STATE", 4}, {"VAR_BRINEY_HOUSE_STATE", 1}})},
                {"flags", strings({"FLAG_RECOVERED_DEVON_GOODS", "FLAG_HIDE_BRINEY_ROUTE116",
                                   "FLAG_HIDE_GRUNT_RUSTURF_TUNNEL", "FLAG_HIDE_PEEKO_RUSTURF_TUNNEL",
                                   "FLAG_HIDE_BRINEY_RUSTURF_TUNNEL"})},
                {"clear_flags", strings({"FLAG_DEVON_GOODS_STOLEN"})},
            }),
            pos("MAP_RUSTURF_TUNNEL", 13, 5, "up"),
            //  Route116_MapScript1_150A37 with FLAG_RECOVERED_DEVON_GOODS:
            //  Route116_EventScript_150A41 (the man who digs in the tunnel).
            setst({{"objects", placed("MAP_ROUTE116", placed("20", obj({{"x", 41}, {"y", 10}})))}}),
            //  RustboroCity_EventScript_ReturnGoodsTrigger0..3 (city state 4):
            //  a GREAT BALL, then a warp to DEVON CORP 3F.
            go("MAP_RUSTBORO_CITY", tiles({{30, 9}, {31, 10}, {30, 11}, {30, 12}}), "BackToDevonEmployee", {.trigger = true}),
            //  RustboroCity_DevonCorp_3F_EventScript_MeetPresident: the player
            //  follows to MR. STONE, the LETTER, the POKeNAV. No questions, and
            //  the party is not healed. The start menu has a POKeNAV now
            //  (FLAG_SYS_POKENAV_GET).
            cutscene(30000, 240000, "DEVON CORP: the LETTER and the POKeNAV"),
            setst({
                {"vars", obj({{"VAR_RUSTBORO_STATE", 5}, {"VAR_DEVON_CORP_3F_STATE", 1}, {"VAR_BRINEY_LOCATION", 1}})},
                {"flags", strings({"FLAG_RETURNED_DEVON_GOODS", "FLAG_HIDE_DEVON_RUSTBORO",
                                   "FLAG_SYS_POKENAV_GET", "FLAG_RECEIVED_POKENAV",
                                   "FLAG_HIDE_TUNNER_DIGGER_ROUTE116"})},
                {"clear_flags", strings({"FLAG_HIDE_BOYFRIEND_RUSTURF_TUNNEL", "FLAG_HIDE_GIRLFRIEND_RUSTURF_TUNNEL",
                                         "FLAG_HIDE_MR_BRINEY_ROUTE104_HOUSE", "FLAG_HIDE_PEEKO_BRINEY_HOUSE",
                                         "FLAG_HIDE_RIVAL_RUSTBORO"})},
                //  The employee goes to (15,3) and stays there
                //  (RustboroCity_DevonCorp_3F_Movement_LeadPlayerToPresident).
                {"objects", placed("MAP_RUSTBORO_CITY_DEVON_CORP_3F", placed("1", obj({{"x", 15}, {"y", 3}})))},
            }),
            pos("MAP_RUSTBORO_CITY_DEVON_CORP_3F", 14, 5, "right"),
            save(),
            heal(PC_OF("RUSTBORO"), "DevonToRustboroPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_03_TO_DEWFORD"}, {"chapter", 2},
        {"title", "MR. BRINEY's boat to Dewford Town"},
        {"steps", L(
            //  Route104_MrBrineysHouse_EventScript_15BCD4 (house state 1):
            //  BRINEY and PEEKO walk around the table, (6..9,3..6), without a
            //  stop. The player waits below the table, facing up, and presses A
            //  until BRINEY comes past. MAY leaves Rustboro City when the
            //  player comes in here (Route104_MrBrineysHouse_EventScript_15BCD0).
            setst({
                {"flags", strings({"FLAG_HIDE_RIVAL_RUSTBORO"})},
                {"objects", placed("MAP_ROUTE104_MR_BRINEYS_HOUSE", obj({
                    {"0", obj({{"x", 7}, {"y", 6}})},
                    {"1", obj({{"x", 9}, {"y", 6}})},
                }))},
            }),
            //  Route104_MrBrineysHouse_EventScript_15BD0E: "You want to sail
            //  with me?" YES.
            talk("MAP_ROUTE104_MR_BRINEYS_HOUSE", {.obj = "0", .mode = "yes", .label = "MrBriney",
                                                   .dirs = strings({"up"}), .patience = 180}),
            //  Route104_EventScript_14EFD5 (frame script of Route 104,
            //  VAR_BOARD_BRINEY_BOAT_ROUTE104_STATE 1).
            cutscene(5000, 240000, "The boat to Dewford Town"),
            setst({
                {"vars", obj({{"VAR_BRINEY_LOCATION", 1}, {"VAR_BOARD_BRINEY_BOAT_ROUTE104_STATE", 0}})},
                {"flags", strings({"FLAG_LANDMARK_MR_BRINEY_HOUSE", "FLAG_MR_BRINEY_SAILING_INTRO",
                                   "FLAG_HIDE_MR_BRINEY_ROUTE104_HOUSE", "FLAG_HIDE_PEEKO_BRINEY_HOUSE",
                                   "FLAG_HIDE_MR_BRINEY_ROUTE104", "FLAG_HIDE_MR_BRINEY_BOAT_ROUTE104"})},
                {"clear_flags", strings({"FLAG_HIDE_MR_BRINEY_DEWFORD_TOWN", "FLAG_HIDE_MR_BRINEY_BOAT_DEWFORD"})},
            }),
            //  Route104_Movement_14F168: down, left, facing right.
            pos("MAP_DEWFORD_TOWN", 11, 9, "right"),
            heal(PC_OF("DEWFORD"), "BoatToDewfordPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_04_GRANITE_CAVE"}, {"chapter", 2},
        {"title", "Granite Cave: the LETTER for STEVEN"},
        {"steps", L(
            //  GraniteCave_StevensRoom_EventScript_15CBFA: the LETTER, TM47
            //  STEEL WING. He walks around the player to the exit
            //  (GraniteCave_StevensRoom_EventScript_15CC78); the player stays
            //  as he is.
            talk("MAP_GRANITE_CAVE_STEVENS_ROOM", {.obj = "0", .label = "Steven", .dirs = strings({"down"})}),
            cutscene(4000, 60000, "STEVEN goes on"),
            setst({{"flags", strings({"FLAG_DELIVERED_STEVEN_LETTER", "FLAG_HIDE_STEVEN_GRANITE_CAVE"})}}),
            pos("MAP_GRANITE_CAVE_STEVENS_ROOM", 7, 7, "down"),
            heal(PC_OF("DEWFORD"), "GraniteCaveToDewfordPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C2_05_TRAIN_BRAWLY"}, {"chapter", 2},
        {"title", "Train in Granite Cave for Brawly"},
        {"steps", plus(grind_all_rs(version, "BRAWLY", "MAP_GRANITE_CAVE_1F", rect(28, 3, 40, 12), PC_OF("DEWFORD"), "GrindGraniteCave"), save())},
    }));
    segs.push_back(obj({
        {"id", "C2_06_BRAWLY"}, {"chapter", 2},
        {"title", "Defeat Brawly (Knuckle Badge)"},
        {"steps", L(
            //  The gym is dark; each trainer beaten makes the circle of light
            //  larger (DewfordTown_Gym_EventScript_SetFlashLevel).
            //  DewfordTown_Gym_EventScript_Brawly.
            talk("MAP_DEWFORD_TOWN_GYM", {.xy = xy(14, 4), .mode = "battle", .label = "Brawly", .dirs = strings({"up"})}),
            cutscene(5000, 60000, "Knuckle Badge + TM08"),
            //  Save at once: a failure on the way out must not cost the badge.
            save(),
            //  DewfordTown_Gym_EventScript_BrawlyDefeated (TM08 BULK UP).
            //  Common_EventScript_SetGymTrainers: nobody battles any more.
            setst({
                {"flags", strings({"FLAG_DEFEATED_DEWFORD_GYM", "FLAG_BADGE02_GET", "FLAG_RECEIVED_TM_BULK_UP"})},
                {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 4}})},
                {"defeated", defeated("MAP_DEWFORD_TOWN_GYM", {"1", "2", "3"})},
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
            talk("MAP_DEWFORD_TOWN", {.obj = "1", .mode = "plain", .label = "MrBriney", .dirs = strings({"right"})}),
            wait(4000, "MR. BRINEY: where are we bound?"),
            press("A", 1, 4000, "MR. BRINEY: where are we bound?"),
            //  multichoicedefault 21, 6, 0, 2 (MultichoiceList_00 in
            //  src/script_menu.c): PETALBURG, SLATEPORT, CANCEL; the
            //  cursor starts on CANCEL, and B is CANCEL.
            press("UP", 1, 600, "The list: SLATEPORT"),
            press("A", 1, 1000, "The list: SLATEPORT"),
            //  DewfordTown_EventScript_SailToSlateport.
            cutscene(15000, 240000, "The boat to Slateport City"),
            setst({
                {"vars", obj({{"VAR_BRINEY_LOCATION", 2}})},
                {"flags", strings({"FLAG_HIDE_MR_BRINEY_DEWFORD_TOWN", "FLAG_HIDE_MR_BRINEY_BOAT_DEWFORD"})},
                {"clear_flags", strings({"FLAG_HIDE_MR_BRINEY_ROUTE109", "FLAG_HIDE_MR_BRINEY_BOAT_ROUTE109"})},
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
            //  player to the museum; the grunts who stand in line in front of
            //  it are gone after that.
            talk("MAP_SLATEPORT_CITY_STERNS_SHIPYARD_1F", {.obj = "0", .label = "Dock"}),
            setst({{"flags", strings({"FLAG_DOCK_REJECTED_DEVON_GOODS", "FLAG_HIDE_EVIL_TEAM_SLATEPORT"})}}),
            //  SlateportCity_OceanicMuseum_1F_EventScript_PayEntranceFeeLeft/
            //  Right (9,7), (10,7): 50 for the ticket, YES. Without the money
            //  the player may go in as well (..._AllowEntranceAnyway). At (9,7)
            //  he turns left, to the counter.
            go("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_1F", tiles({{9, 7}}), "ToMuseumTicket", {.trigger = true}),
            cutscene(3000, 60000, "The ticket of the museum", {.answer = "yes"}),
            setst({{"vars", obj({{"VAR_SLATEPORT_MUSEUM_1F_STATE", 1}})}}),
            pos("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_1F", 9, 7, "left"),
            //  SlateportCity_OceanicMuseum_2F_EventScript_CaptStern: from the
            //  left (facing right) the player stays on his tile. Two grunts,
            //  one after the other without a heal, then MAXIE or ARCHIE.
            talk("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_2F", {.obj = "0", .mode = "plain",
                                                          .label = "CaptStern", .dirs = strings({"right"})}),
            cutscene(10000, 90000, team + " wants the DEVON GOODS"),
            battle(team + " grunt 1 (OCEANIC MUSEUM)", 40000),
            cutscene(3000, 60000, "The other grunt"),
            battle(team + " grunt 2 (OCEANIC MUSEUM)", 40000),
            cutscene(12000, 120000, LEADER(version) + ", the DEVON GOODS for CAPT. STERN"),
            setst({
                {"flags", strings({"FLAG_HIDE_EVIL_TEAM_LEADER_OCEANIC_MUSEUM_2F",
                                   "FLAG_HIDE_GRUNT_1_OCEANIC_MUSEUM_2F", "FLAG_HIDE_GRUNT_2_OCEANIC_MUSEUM_2F",
                                   "FLAG_HIDE_STERN_OCEANIC_MUSEUM_2F", "FLAG_HIDE_EVIL_TEAM_OCEANIC_MUSEUM",
                                   "FLAG_DELIVERED_DEVON_GOODS", "FLAG_HIDE_EVIL_TEAM_ROUTE110",
                                   "FLAG_HIDE_EMPLOYEE_DEVON_CORP_3F"})},
                {"clear_flags", strings({"FLAG_HIDE_DEVON_EMPLOYEE_ROUTE116"})},
            }),
            //  Common_Movement_WalkInPlaceFastestRight, after the grunts.
            pos("MAP_SLATEPORT_CITY_OCEANIC_MUSEUM_2F", 12, 6, "right"),
            heal(PC_OF("SLATEPORT"), "MuseumToSlateportPC"),
            //  SlateportCity_OnTransition puts the state of the ticket back.
            setst({{"vars", obj({{"VAR_SLATEPORT_MUSEUM_1F_STATE", 0}})}}),
            save()
        )},
    }));
    return segs;
}



}
}
}
}
