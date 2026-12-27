/*  FRLG Story Generator: the Emerald story, chapter 5
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  From Lavaridge back to Petalburg City: Mauville -> Verdanturf -> Rusturf
 *  Tunnel (ROCK SMASH, HM04) -> Rustboro -> Petalburg Woods -> Norman
 *  (Balance Badge) -> HM03 SURF.
 *
 *  From Mauville's Pokemon Center to Petalburg's it is 484 tiles over the
 *  tunnel, with one trainer (Mike) and HM04 on the way, and 371 tiles plus 31
 *  seconds of sailing over Slateport, Mr. Briney's boat and Dewford, with two
 *  trainers on Route 110. That is about the same time (some 3 minutes), but
 *  STRENGTH is needed later (the Magma Hideout), so the tunnel saves the way
 *  there and back.
 *
 */

#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecEmeraldHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Emerald{


namespace{

const std::string GYM = "MAP_PETALBURG_CITY_GYM";

//  A sliding door of the Petalburg Gym (MB_PETALBURG_GYM_DOOR, not a warp
//  that a walk starts: TryDoorWarp() takes only MB_ANIMATED_DOOR). A on it
//  asks "Would you like to enter the ... ROOM?", YES warps
//  (PetalburgCity_Gym_EventScript_EnterRoom, warpdoor). The other side is a
//  MB_SOUTH_ARROW_WARP: the player stands on it, facing up
//  (src/overworld.c, GetAdjustedInitialDirection(); Task_ExitNonDoor()).
//  steps + the door at (x, y), which leads to (to_x, to_y).
void through_door(Json& steps, int x, int y, int to_x, int to_y, const std::string& label){
    steps.push_back(talk(GYM, {.xy = xy(x, y), .mode = "yes", .label = label, .dirs = strings({"up"})}));
    steps.push_back(wait(2000, "Through the door"));
    steps.push_back(pos(GYM, to_x, to_y, "up"));
}

//  A room's trainer: the doors behind open at the end of the script
//  (..._SlideOpen<room>RoomDoors, PetalburgGymSlideOpenRoomDoors()), then
//  the player can walk again.
void room_trainer(Json& steps, int x, int y, const std::string& label){
    steps.push_back(talk(GYM, {.xy = xy(x, y), .mode = "battle", .label = label}));
    steps.push_back(wait(2000, "The doors slide open"));
}

//  An open door on the way back: out of the room the player comes out below
//  it (Task_ExitDoor()).
Json gym_doors(std::initializer_list<std::pair<int, int>> doors){
    Json out = Json::object();
    for (const auto& d : doors){
        out[std::to_string(d.first) + "," + std::to_string(d.second)] = obj({
            {"collision", 1}, {"behavior", "MB_PETALBURG_GYM_DOOR"},
        });
    }
    return placed(GYM, out);
}

//  The room entrances a script opens (setmetatile, MB_SOUTH_ARROW_WARP).
Json gym_entrances(const std::string& script){
    return L(strings({GYM, "PetalburgCity_Gym_EventScript_" + script}));
}

}


//  ---------------------------------------------------------------- chapter 5
//  Lavaridge -> Mauville -> Verdanturf -> Rusturf Tunnel (HM04) -> Rustboro ->
//  Petalburg Woods -> Petalburg -> Norman -> HM03.
Json CHAPTER5(){
    Json segs = Json::array();
    segs.push_back(obj({
        {"id", "C5_01_TO_MAUVILLE"}, {"chapter", 5},
        {"title", "Back down from Lavaridge to Mauville City"},
        {"steps", L(
            //  The ledges of Route 112, then the south of Route 111, west of
            //  the desert (its SunTrigger / SandstormTrigger tiles lie east of
            //  this way). The rocks (18,101) and (19,100) are there again
            //  (FLAG_TEMP_11, FLAG_TEMP_12): the walk breaks the one in the way.
            heal(PC_OF("MAUVILLE"), "LavaridgeToMauvillePC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C5_02_RUSTURF_TUNNEL"}, {"chapter", 5},
        {"title", "Open the Rusturf Tunnel with ROCK SMASH (HM04)"},
        {"steps", L(
            //  In from Verdanturf Town. WANDA stands on (25,4), so the only way
            //  to the rocks is (25,5), RusturfTunnel_EventScript_TunnelBlockagePos3
            //  (VAR_TEMP_1 = 3), in front of the rock (24,5).
            smash("MAP_RUSTURF_TUNNEL", 24, 5, "RusturfRock"),
            //  EventScript_SmashRock -> TryUpdateRusturfTunnelState() sets
            //  VAR_RUSTURF_TUNNEL_STATE 4, and RusturfTunnel_OnFrame starts
            //  RusturfTunnel_EventScript_ClearTunnelScene: HM04 STRENGTH.
            cutscene(15000, 120000, "WANDA's boyfriend: HM04 STRENGTH"),
            setst({
                //  RusturfTunnel_EventScript_SetRusturfTunnelOpen (the two
                //  removeobject set their FLAG_HIDE_*, as for the rock).
                {"vars", obj({{"VAR_RUSTURF_TUNNEL_STATE", 6}})},
                {"flags", strings({"FLAG_HIDE_RUSTURF_TUNNEL_ROCK_1", "FLAG_RECEIVED_HM_STRENGTH",
                                   "FLAG_HIDE_RUSTURF_TUNNEL_WANDAS_BOYFRIEND", "FLAG_HIDE_RUSTURF_TUNNEL_WANDA",
                                   "FLAG_RUSTURF_TUNNEL_OPENED"})},
                {"clear_flags", strings({"FLAG_HIDE_VERDANTURF_TOWN_WANDAS_HOUSE_WANDAS_BOYFRIEND",
                                         "FLAG_HIDE_VERDANTURF_TOWN_WANDAS_HOUSE_WANDA"})},
            }),
            //  RusturfTunnel_Movement_PlayerWatchBoyfriend: one step right,
            //  then ..._PlayerWatchWandaExit turns the player right.
            pos("MAP_RUSTURF_TUNNEL", 26, 5, "right"),
            //  Out on Route 116 (VAR_ROUTE116_STATE is 2: MR. BRINEY is gone).
            //  Rustboro has no scene for state 8.
            heal(PC_OF("RUSTBORO"), "RusturfToRustboroPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C5_03_TO_PETALBURG"}, {"chapter", 5},
        {"title", "Through Petalburg Woods to Petalburg City"},
        {"steps", L(
            //  Woods state 1 and SCOTT's encounter 1: no scene on the way.
            heal(PC_OF("PETALBURG"), "RustboroToPetalburgPC"),
            save()
        )},
    }));

    //  Seven rooms, each with a trainer who opens the doors behind them. Three
    //  trainers are the fewest. MARY (DELCATTY) -> GEORGE (SLAKOTH) -> BERKE
    //  (VIGOROTH), all level 26, are the easiest three for one Pokemon: the
    //  others are SWELLOW, SPINDA (TEETER DANCE), WIGGLYTUFF and ZANGOOSE
    //  (SWORDS DANCE).
    Json rooms = Json::array();
    rooms.push_back(setst({
        //  Gym state 6 (four badges): PetalburgCity_Gym_OnLoad opens the doors
        //  of the first room, and Norman stands in the last one
        //  (PetalburgCity_Gym_EventScript_MoveNormanToEntrance is for < 6).
        {"objects", placed(GYM, placed("LOCALID_PETALBURG_GYM_NORMAN", obj({{"x", 4}, {"y", 2}})))},
        {"script_tiles", gym_entrances("SetEntranceRoomDoorMetatiles")},
        {"tiles", gym_doors({{1, 105}, {7, 105}})},
    }));
    through_door(rooms, 7, 105, 1, 98, "AccuracyRoomDoor");
    room_trainer(rooms, 4, 94, "Mary (Accuracy Room)");
    rooms.push_back(setst({
        //  PetalburgCity_Gym_EventScript_SlideOpenAccuracyRoomDoors.
        {"script_tiles", gym_entrances("SetAccuracyRoomDoorMetatiles")},
        {"tiles", gym_doors({{1, 92}, {7, 92}})},
    }));
    through_door(rooms, 7, 92, 1, 72, "RecoveryRoomDoor");
    room_trainer(rooms, 4, 68, "George (Recovery Room)");
    rooms.push_back(setst({
        //  PetalburgCity_Gym_EventScript_SlideOpenRecoveryRoomDoors.
        {"script_tiles", gym_entrances("SetRecoveryRoomDoorMetatiles")},
        {"tiles", gym_doors({{1, 66}})},
    }));
    through_door(rooms, 1, 66, 7, 33, "OneHitKORoomDoor");
    room_trainer(rooms, 4, 29, "Berke (One-Hit KO Room)");
    rooms.push_back(setst({
        //  PetalburgCity_Gym_EventScript_SlideOpenOHKORoomDoors.
        {"script_tiles", gym_entrances("SetOHKORoomDoorMetatiles")},
        {"tiles", gym_doors({{1, 27}})},
    }));
    //  Back through the rooms (the doors stay open: OpenUnlockedDoors looks at
    //  the trainers) to have full HP and PP for Norman.
    rooms.push_back(heal(PC_OF("PETALBURG"), "GymToPetalburgPC"));
    rooms.push_back(save());
    segs.push_back(obj({
        {"id", "C5_04_PETALBURG_GYM"}, {"chapter", 5},
        {"title", "Petalburg Gym: open the way to Norman"},
        {"steps", rooms},
    }));

    Json norman = Json::array();
    through_door(norman, 7, 105, 1, 98, "AccuracyRoomDoor");
    through_door(norman, 7, 92, 1, 72, "RecoveryRoomDoor");
    through_door(norman, 1, 66, 7, 33, "OneHitKORoomDoor");
    through_door(norman, 1, 27, 7, 7, "GymLeadersRoomDoor");
    //  Save in his room: four doors lie behind.
    norman.push_back(go(GYM, tiles({{4, 5}}), "InFrontOfNorman"));
    norman.push_back(save());
    //  PetalburgCity_Gym_EventScript_NormanBattle, from below (VAR_FACING
    //  DIR_NORTH decides how the scene after it walks).
    norman.push_back(talk(GYM, {.obj = "LOCALID_PETALBURG_GYM_NORMAN", .mode = "battle", .label = "Norman", .dirs = strings({"up"})}));
    //  The badge, TM42, WALLY's father comes in (..._WallysDadArrives) and
    //  takes the player along: PetalburgCity_EventScript_WalkToWallyHouse
    //  (city state 4), then in his house
    //  PetalburgCity_WallysHouse_EventScript_GiveHMSurf.
    norman.push_back(cutscene(45000, 300000, "Balance Badge, TM42, HM03 SURF"));
    norman.push_back(setst({
        {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 7}, {"VAR_PETALBURG_CITY_STATE", 5}, {"VAR_BRINEY_LOCATION", 0}})},
        {"flags", strings({"FLAG_DEFEATED_PETALBURG_GYM", "FLAG_BADGE05_GET", "FLAG_RECEIVED_TM_FACADE", "FLAG_RECEIVED_HM_SURF",
                           "FLAG_HIDE_MAUVILLE_GYM_WATTSON", "FLAG_HIDE_PETALBURG_GYM_WALLYS_DAD",
                           "FLAG_HIDE_PETALBURG_CITY_WALLYS_DAD",
                           //  EventScript_HideMrBriney.
                           "FLAG_HIDE_MR_BRINEY_DEWFORD_TOWN", "FLAG_HIDE_MR_BRINEY_BOAT_DEWFORD_TOWN",
                           "FLAG_HIDE_ROUTE_109_MR_BRINEY", "FLAG_HIDE_ROUTE_109_MR_BRINEY_BOAT",
                           "FLAG_HIDE_ROUTE_104_MR_BRINEY", "FLAG_HIDE_ROUTE_104_MR_BRINEY_BOAT",
                           "FLAG_HIDE_BRINEYS_HOUSE_MR_BRINEY", "FLAG_HIDE_BRINEYS_HOUSE_PEEKO"})},
        {"clear_flags", strings({"FLAG_HIDE_MAUVILLE_CITY_WATTSON", "FLAG_HIDE_DEWFORD_HALL_SLUDGE_BOMB_MAN"})},
        //  Common_EventScript_SetGymTrainers (PetalburgCity_Gym_SetGymTrainers).
        {"defeated", L(strings({GYM, "1"}), strings({GYM, "2"}), strings({GYM, "3"}), strings({GYM, "4"}),
                       strings({GYM, "5"}), strings({GYM, "6"}), strings({GYM, "7"}))},
    }));
    //  warp MAP_PETALBURG_CITY_WALLYS_HOUSE, 2, 4; OnWarp turns the player to
    //  WALLY's father on (3,4).
    norman.push_back(pos("MAP_PETALBURG_CITY_WALLYS_HOUSE", 2, 4, "right"));
    //  Save at once: a failure on the way out must not cost the badge.
    norman.push_back(save());
    norman.push_back(heal(PC_OF("PETALBURG"), "WallysHouseToPetalburgPC"));
    //  HM03 (after HM04 in the story, before it in the bag). TREECKO and
    //  TORCHIC cannot learn it (src/data/pokemon/tmhm_learnsets.h).
    norman.push_back(only(strings({"MUDKIP"}), L(
        teach(3, 1, "SURF"),
        setst({{"abilities", obj({{"surf", true}})}})
    )));
    norman.push_back(save());
    segs.push_back(obj({
        {"id", "C5_05_NORMAN"}, {"chapter", 5},
        {"title", "Defeat Norman (Balance Badge), HM03 SURF"},
        {"steps", norman},
    }));
    return segs;
}



}
}
}
}
