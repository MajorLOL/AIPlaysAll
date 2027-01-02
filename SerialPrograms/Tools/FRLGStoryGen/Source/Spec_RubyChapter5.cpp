/*  FRLG Story Generator: the Ruby and Sapphire story, chapter 5
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From Lavaridge back to Petalburg City: Mauville -> Verdanturf -> Rusturf
 *  Tunnel (ROCK SMASH, HM04) -> Rustboro -> Petalburg Woods -> Norman
 *  (Balance Badge) -> HM03 SURF from WALLY's father.
 *
 *  The other way, over Slateport and MR. BRINEY's boat, takes about as long,
 *  but HM04 STRENGTH lies in the tunnel, and the game needs it later (the
 *  boulders of the Seafloor Cavern and Victory Road).
 *
 */

#include <initializer_list>
#include <string>
#include <utility>
#include "Spec.h"
#include "SpecRubyHelpers.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{


namespace{

const std::string GYM = "MAP_PETALBURG_CITY_GYM";

//  A sliding door of the Petalburg Gym (MB_PETALBURG_GYM_DOOR, not a warp
//  that a walk starts: TryDoorWarp() takes only MB_ANIMATED_DOOR). A on it
//  asks "Would you like to enter the ... ROOM?", YES warps
//  (PetalburgCity_Gym_EventScript_EnterRoom, warpdoor). The other side is a
//  MB_SOUTH_ARROW_WARP: the player stands on it, facing up
//  (src/overworld.c, GetAdjustedInitialDirection()).
//  steps + the door at (x, y), which leads to (to_x, to_y).
void through_door(Json& steps, int x, int y, int to_x, int to_y, const std::string& label){
    steps.push_back(talk(GYM, {.xy = xy(x, y), .mode = "yes", .label = label, .dirs = strings({"up"})}));
    steps.push_back(wait(2000, "Through the door"));
    steps.push_back(pos(GYM, to_x, to_y, "up"));
}

//  A room's trainer: the doors behind open at the end of the script
//  (..._SlideOpen<room>RoomDoors, PetalburgGymSlideOpenDoors()), then the
//  player can walk again.
void room_trainer(Json& steps, int x, int y, const std::string& label){
    steps.push_back(talk(GYM, {.xy = xy(x, y), .mode = "battle", .label = label}));
    steps.push_back(wait(2000, "The doors slide open"));
}

//  An open door on the way back: out of the room the player comes out below
//  it.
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
Json CHAPTER5([[maybe_unused]] Version version){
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
            //  to the rocks is (25,5), RusturfTunnel_EventScript_15C9A5
            //  (VAR_TEMP_1 = 3), in front of the rock (24,5).
            smash("MAP_RUSTURF_TUNNEL", 24, 5, "RusturfRock"),
            //  DoRockSmashMovement (data/field_move_scripts.inc) ->
            //  TryUpdateRusturfTunnelState() sets VAR_RUSTURF_TUNNEL_STATE 4,
            //  and the map's ON_FRAME script starts
            //  RusturfTunnel_EventScript_15C7D1: HM04 STRENGTH, no question.
            cutscene(15000, 120000, "WANDA's boyfriend: HM04 STRENGTH"),
            setst({
                //  RusturfTunnel_EventScript_SetRusturfTunnelOpen (the two
                //  removeobject set their FLAG_HIDE_*, as for the rock).
                {"vars", obj({{"VAR_RUSTURF_TUNNEL_STATE", 6}})},
                {"flags", strings({"FLAG_HIDE_RUSTURF_TUNNEL_ROCK_1", "FLAG_RECEIVED_HM04",
                                   "FLAG_HIDE_BOYFRIEND_RUSTURF_TUNNEL", "FLAG_HIDE_GIRLFRIEND_RUSTURF_TUNNEL",
                                   "FLAG_RUSTURF_TUNNEL_OPENED"})},
                {"clear_flags", strings({"FLAG_HIDE_BOYFRIEND_WANDAS_HOUSE", "FLAG_HIDE_GIRLFRIEND_WANDAS_HOUSE"})},
            }),
            //  RusturfTunnel_Movement_15C96D: one step right, then the player
            //  turns left to the two and stays so.
            pos("MAP_RUSTURF_TUNNEL", 26, 5, "left"),
            //  Out on Route 116 (VAR_ROUTE116_STATE is 2: MR. BRINEY is gone).
            //  Rustboro has no scene for VAR_RUSTBORO_STATE 5.
            heal(PC_OF("RUSTBORO"), "RusturfToRustboroPC"),
            save()
        )},
    }));
    segs.push_back(obj({
        {"id", "C5_03_TO_PETALBURG"}, {"chapter", 5},
        {"title", "Through Petalburg Woods to Petalburg City"},
        {"steps", L(
            //  VAR_PETALBURG_WOODS_STATE 1: no scene on the way.
            heal(PC_OF("PETALBURG"), "RustboroToPetalburgPC"),
            save()
        )},
    }));

    //  Seven rooms, each with a trainer who opens the doors behind them. Three
    //  trainers are the fewest. On every way they are a DELCATTY, a LINOONE and
    //  a ZANGOOSE, all level 27, one each (src/data/trainer_parties.h); only
    //  their items differ. MARY (X ACCURACY) -> GEORGE (SUPER POTION) -> BERKE
    //  (DIRE HIT).
    Json rooms = Json::array();
    rooms.push_back(setst({
        //  Gym state 6 (four badges): PetalburgCity_Gym_OnLoad opens the doors
        //  of the first room, and Norman stands in the last one
        //  (PetalburgCity_Gym_EventScript_154543 is for < 6).
        {"objects", placed(GYM, placed("0", obj({{"x", 4}, {"y", 3}})))},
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
    //  PetalburgCity_Gym_EventScript_NormanBattle, from below. After the badge
    //  and TM42 he turns away and back; nobody comes in and nobody walks.
    norman.push_back(talk(GYM, {.obj = "0", .mode = "battle", .label = "Norman", .dirs = strings({"up"})}));
    norman.push_back(cutscene(10000, 120000, "Balance Badge + TM42"));
    //  Save at once: a failure on the way out must not cost the badge.
    norman.push_back(save());
    norman.push_back(setst({
        {"vars", obj({{"VAR_PETALBURG_GYM_STATE", 7}, {"VAR_BRINEY_LOCATION", 0}})},
        {"flags", strings({"FLAG_DEFEATED_PETALBURG_GYM", "FLAG_BADGE05_GET", "FLAG_RECEIVED_TM42",
                           "FLAG_HIDE_WATTSON_MAUVILLE_GYM",
                           //  EventScript_HideMrBriney.
                           "FLAG_HIDE_MR_BRINEY_DEWFORD_TOWN", "FLAG_HIDE_MR_BRINEY_BOAT_DEWFORD",
                           "FLAG_HIDE_MR_BRINEY_ROUTE109", "FLAG_HIDE_MR_BRINEY_BOAT_ROUTE109",
                           "FLAG_HIDE_MR_BRINEY_ROUTE104", "FLAG_HIDE_MR_BRINEY_BOAT_ROUTE104",
                           "FLAG_HIDE_MR_BRINEY_ROUTE104_HOUSE", "FLAG_HIDE_PEEKO_BRINEY_HOUSE"})},
        {"clear_flags", strings({"FLAG_HIDE_WATTSON_MAUVILLE", "FLAG_HIDE_SLUDGE_BOMB_MAN_DEWFORD_HALL"})},
        //  Common_EventScript_SetGymTrainers.
        {"defeated", defeated(GYM, {"1", "2", "3", "4", "5", "6", "7"})},
    }));
    //  Back through the four doors and over to WALLY's house: his father gives
    //  HM03 to who has beaten Norman
    //  (PetalburgCity_WallysHouse_EventScript_WallysDad, ..._GiveHMSurf).
    norman.push_back(talk("MAP_PETALBURG_CITY_WALLYS_HOUSE", {.obj = "0", .label = "WallysDad"}));
    norman.push_back(setst({{"flags", strings({"FLAG_RECEIVED_HM_SURF"})}}));
    //  HM03 (after HM04 in the story, before it in the bag). TREECKO and
    //  TORCHIC cannot learn it (src/data/pokemon/tmhm_learnsets.h).
    norman.push_back(only(strings({"MUDKIP"}), L(
        teach(3, 1, "SURF"),
        setst({{"abilities", obj({{"surf", true}})}})
    )));
    norman.push_back(heal(PC_OF("PETALBURG"), "WallysHouseToPetalburgPC"));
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
