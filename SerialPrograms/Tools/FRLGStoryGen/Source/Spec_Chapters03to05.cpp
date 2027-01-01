/*  FRLG Story Generator: the story, chapters 3 to 5
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  ---------------------------------------------------------------- chapter 3
//  Underground Path -> Vermilion -> S.S. Anne (HM01 Cut) -> Thunder Badge.
static Json VERMILION_CANS(){
    Json out = arr();
    for (int y : {10, 12, 14}){
        for (int x : {1, 3, 5, 7, 9}){
            out.push_back({x, y});
        }
    }
    return out;
}

Json CHAPTER3(){
    return {
        obj({
            {"id", "C3_01_TO_VERMILION"}, {"chapter", 3},
            {"title", "Rocket behind the house, Route 5, Underground Path, Route 6 to Vermilion City"},
            {"steps",
                //  The only way south leads through the burgled house (back door at
                //  (4,1)) and past the Rocket: CeruleanCity_EventScript_GruntTriggerBottom.
                arr() + candy("MAP_CERULEAN_CITY", {18, 7}, "FLAG_HIDDEN_ITEM_CERULEAN_CITY_RARE_CANDY", "RareCandyCerulean") + Json{
                go("MAP_CERULEAN_CITY", {{33, 7}}, "ToCeruleanRocket", {.trigger = true}),
                cutscene(2000, 30000, "Rocket intro"),
                battle("Rocket (Cerulean)", 30000),
                cutscene(4000, 60000, "TM28, Rocket leaves"),
                //  CeruleanCity_EventScript_GruntDefeated.
                setst({{"vars", obj({{"VAR_MAP_SCENE_CERULEAN_CITY_ROCKET", 1}})},
                       {"flags", {"FLAG_HIDE_CERULEAN_ROCKET", "FLAG_GOT_TM28_FROM_ROCKET"}}}),
                pos("MAP_CERULEAN_CITY", 33, 7, "up"),
            } + candy("MAP_ROUTE6", {19, 5}, "FLAG_HIDDEN_ITEM_ROUTE6_RARE_CANDY", "RareCandyRoute6") + Json{
                heal(PC("VERMILION"), "CeruleanToVermilionPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C3_02_SS_ANNE"}, {"chapter", 3},
            {"title", "S.S. Anne: rival and the captain (HM01 Cut)"},
            //  WARTORTLE first trains here for Lt. Surge, on Route 11 (the
            //  other starters do that after the ship, with CUT). At level 30 it
            //  lost to the rival four times in a row in the game itself, in
            //  the emulator, and the story stopped there (29 December 2026):
            //  his second is IVYSAUR. In a simulation (5000 times) it wins 51
            //  of 100 at level 30 and 69 with three SUPER POTIONs; as a
            //  BLASTOISE (36) 94, and 96 with them.
            //
            //  And three SUPER POTIONs, like in Cerulean City: there is no
            //  nurse on the way back to him, and by now the bag is empty.
            //  VENUSAUR (level 32) wins 97 of 100 with them and 83 without;
            //  CHARMELEON (34) does not lose. They cost 2100 of some 6800.
            {"steps", grind_all("SURGE", "MAP_ROUTE11", rect(18, 2, 29, 7), PC("VERMILION"), "GrindRoute11ForSSAnne", 5, false, {"SQUIRTLE"})
                + L(only({"SQUIRTLE"}, L(heal(PC("VERMILION"), "Route11ToVermilionPC"), save())))
                + L(
                only({"BULBASAUR", "SQUIRTLE"}, buy("MAP_VERMILION_CITY_MART", {2, 3}, 1, 3, "BuySuperPotionsForSSAnne")),
                //  VermilionCity_EventScript_CheckTicket (the (22,32)/(23,32)
                //  ExitedTicketCheck triggers are harmless).
                go("MAP_VERMILION_CITY", {{23, 33}}, "ToTicketCheck", {.trigger = true}),
                cutscene(2000, 30000, "Ticket check"),
                setst({{"vars", obj({{"VAR_VERMILION_CITY_TICKET_CHECK_TRIGGER", 1}})}}),
                pos("MAP_VERMILION_CITY", 23, 33, "right"),
                //  SSAnne_2F_Corridor_EventScript_RivalTriggerMid (var 0).
                go("MAP_SSANNE_2F_CORRIDOR", {{31, 6}}, "ToSSAnneRival", {.trigger = true}),
                battle("Rival (S.S. Anne)", 40000),
                cutscene(3000, 60000, "Rival leaves"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_S_S_ANNE_2F_CORRIDOR", 1}})}, {"flags", {"FLAG_HIDE_SS_ANNE_RIVAL"}}}),
                pos("MAP_SSANNE_2F_CORRIDOR", 31, 6, "up"),
                talk("MAP_SSANNE_CAPTAINS_OFFICE", {.obj = "LOCALID_SS_ANNE_CAPTAIN", .mode = "talk", .label = "Captain"}),
                cutscene(8000, 90000, "HM01 Cut"),
                setst({{"flags", {"FLAG_GOT_HM01"}}, {"vars", obj({{"VAR_MAP_SCENE_VERMILION_CITY", 1}})}}),
                //  SSAnne_Exterior_ExitSSAnne runs as soon as we step outside.
                go("MAP_SSANNE_EXTERIOR", {{32, 14}}, "LeaveSSAnne"),
                cutscene(20000, 120000, "The S.S. Anne leaves"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_VERMILION_CITY", 3}, {"VAR_VERMILION_CITY_TICKET_CHECK_TRIGGER", 0}})},
                       {"flags", {"FLAG_HIDE_SS_ANNE"}}}),
                pos("MAP_VERMILION_CITY", 23, 32, "up"),
                heal(PC("VERMILION"), "DockToVermilionPC"),
                save()
            )},
        }),
        obj({
            {"id", "C3_03_CUT_AND_GRIND"}, {"chapter", 3},
            {"title", "Teach Cut, train on Route 11 for Lt. Surge"},
            {"steps", each(STARTERS, [](const std::string& v){
                    return only({v}, L(teach(1, CUT_SLOT(v), "CUT", "", CUT_SLOT(v) == 1 ? -1 : 0)));
                })
                + L(setst({{"abilities", obj({{"cut", true}})}}))
                + grind_all("SURGE", "MAP_ROUTE11", rect(18, 2, 29, 7), PC("VERMILION"), "GrindRoute11") + L(save())},
        }),
        obj({
            {"id", "C3_04_SURGE"}, {"chapter", 3},
            {"title", "Lt. Surge: trainers, trash can puzzle, Thunder Badge"},
            {"steps", {
                //  Beat the three gym trainers first so they do not interrupt
                //  the trash can search. Dwayne and Baily turn around: each is
                //  beaten before the way crosses its line of sight elsewhere
                //  (it would come up to the player and stand somewhere else).
                talk("MAP_VERMILION_CITY_GYM", {.xy = {8, 13}, .mode = "battle", .label = "Sailor Dwayne"}),
                talk("MAP_VERMILION_CITY_GYM", {.xy = {2, 11}, .mode = "battle", .label = "Super Nerd Baily"}),
                talk("MAP_VERMILION_CITY_GYM", {.xy = {7, 8}, .mode = "battle", .label = "Gentleman Tucker"}),
                setst({{"defeated", defeated("MAP_VERMILION_CITY_GYM", {"4", "1", "2"})}}),
                //  VermilionCity_Gym_EventScript_TrashCan: switch 1 is random, switch 2
                //  is next to it (SetVermilionTrashCans). The program searches by
                //  reading the dialog.
                probe("MAP_VERMILION_CITY_GYM", {5, 15}, VERMILION_CANS(), "VERMILION_TRASH_CANS"),
                //  VermilionCity_Gym_EventScript_SetBeamsOff.
                setst({{"flags", {"FLAG_FOUND_BOTH_VERMILION_GYM_SWITCHES"}},
                       {"script_tiles", {{"MAP_VERMILION_CITY_GYM", "VermilionCity_Gym_EventScript_SetBeamsOff"}}}}),
                talk("MAP_VERMILION_CITY_GYM", {.xy = {5, 2}, .mode = "battle", .label = "Lt. Surge"}),
                cutscene(3000, 60000, "Thunder Badge + TM34"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                //  VermilionCity_Gym_EventScript_DefeatedLtSurge also brings Oak's Aide
                //  to Vermilion City (25,7), right in the way to the Pokemon Center.
                setst({{"flags", {"FLAG_DEFEATED_LT_SURGE", "FLAG_BADGE03_GET", "FLAG_GOT_TM34_FROM_SURGE"}},
                       {"clear_flags", {"FLAG_HIDE_VERMILION_CITY_OAKS_AIDE"}}}),
                //  VermilionCity_PokemonCenter_1F_EventScript_VSSeekerWoman, left of
                //  the tile in front of the nurse: the VS SEEKER, for the prize
                //  money on Route 13 (C6_02B) and the money trips of chapter 20.
                talk(PC("VERMILION"), {.xy = {6, 4}, .mode = "talk", .label = "VsSeekerWoman", .dirs = {"left"}}),
                setst({{"flags", {"FLAG_GOT_VS_SEEKER"}}}),
                heal(PC("VERMILION"), "SurgeToVermilionPC"),
                save(),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 4
//  Route 9 -> Rock Tunnel (dark) -> Lavender -> Celadon -> Rainbow Badge.
Json CHAPTER4(){
    Json eevee_tm = arr();
    //  (EEVEE_TM's order: Charmander, then Bulbasaur.)
    for (const char* v : {"CHARMANDER", "BULBASAUR"}){
        int rank;
        std::string move;
        EEVEE_TM(v, rank, move);
        //  It knows Helping Hand, Sand-Attack, Growl, Quick Attack.
        eevee_tm.push_back(only({v}, L(teach(rank, EEVEE_SLOT(v), move, "", 0))));
    }
    return {
        obj({
            {"id", "C4_01_ROUTE9"}, {"chapter", 4},
            {"title", "Back to Cerulean, Route 9 (Cut) to the Pokemon Center at Rock Tunnel"},
            //  Three SUPER POTIONs for Rock Tunnel: nine trainers in a row and
            //  no nurse before Lavender Town, and until then the story bought
            //  none. A tester's VENUSAUR fell to the last of the nine with an
            //  empty bag (28 December 2026). In a simulation of the nine
            //  battles VENUSAUR (level 34) gets through 99 times in 100 with
            //  them and 94 without, CHARMELEON (35) 95 and 54, BLASTOISE (37)
            //  77 and 73 (what stops it is poison). The trainers there pay
            //  about 6900.
            {"steps", buy("MAP_VERMILION_CITY_MART", {2, 3}, 1, 3, "BuySuperPotionsForRockTunnel")
                    + candy("MAP_ROUTE9", {63, 2}, "FLAG_HIDDEN_ITEM_ROUTE9_RARE_CANDY", "RareCandyRoute9") + Json{
                heal(PC("ROUTE10"), "VermilionToRoute10PC"),
                save(),
            }},
        }),
        obj({
            {"id", "C4_02_ROCK_TUNNEL"}, {"chapter", 4},
            {"title", "Catch Voltorb on Route 10, Rock Tunnel (without Flash) to Lavender Town"},
            {"steps", {
                //  Voltorb -> Electrode: the Electric member of the team.
                //  A Poke Ball catches it 1 time in 4 (catch rate 190, full HP):
                //  15 bought + 5 from Oak miss all with a chance of 1 in 300. A
                //  reset gives the balls back.
                catch_("MAP_ROUTE10", rect(6, 6, 16, 10), {"voltorb"}, "CatchVoltorb", 20),
                heal(PC("ROUTE10"), "VoltorbToRoute10PC"),
                save(),
                //  PokeManiac Cooper (B1F) looks around next to the only way to
                //  the last ladder: whether he sees the player is chance, and in
                //  the dark the steps cannot be checked. Talk to him instead.
                talk("MAP_ROCK_TUNNEL_B1F", {.xy = {2, 6}, .mode = "battle", .label = "PokeManiac Cooper"}),
                heal(PC("LAVENDER"), "RockTunnelToLavenderPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C4_03_TO_CELADON"}, {"chapter", 4},
            {"title", "Route 8, Underground Path, Route 7 to Celadon City"},
            {"steps", {
                heal(PC("CELADON"), "LavenderToCeladonPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C4_04_TEA_AND_GRIND"}, {"chapter", 4},
            {"title", "Get the Tea (for the Saffron gate guards), train on Route 7"},
            {"steps", Json{
                //  CeladonCity_Condominiums_1F_EventScript_TeaWoman.
                talk("MAP_CELADON_CITY_CONDOMINIUMS_1F", {.xy = {2, 9}, .mode = "talk", .label = "TeaWoman"}),
                cutscene(2000, 30000, "Tea"),
                setst({{"flags", {"FLAG_GOT_TEA"}}}),
                //  CeladonCity_Condominiums_RoofRoom_EventScript_EeveeBall: Eevee (25)
                //  for the team; NO to the nickname.
                talk("MAP_CELADON_CITY_CONDOMINIUMS_ROOF_ROOM", {.obj = "LOCALID_EEVEE_POKEBALL", .mode = "no", .label = "Eevee"}),
                cutscene(1000, 20000, "Got Eevee"),
                setst({{"flags", {"FLAG_HIDE_EEVEE_BALL"}}}),
            } + each(STARTERS, [](const std::string& v){
                auto stone = EEVEE_STONE(v);
                return only({v}, buy("MAP_CELADON_CITY_DEPARTMENT_STORE_4F", {3, 13}, stone.first, 1, "Buy" + replace(stone.second, " ", "")));
            }) + each(STARTERS, [](const std::string& v){
                return only({v}, L(use_item("evolve", EEVEE_SLOT(v), "Evolve Eevee (" + EEVEE_STONE(v).second + ")")));
            }) + eevee_tm
            //  The option "X items instead of training": the X items for the
            //  fights from Erika on, one floor up.
            + each(STARTERS, [](const std::string& v){
                return only({v}, L(x_items_buy(v)));
            }) + grind_all("ERIKA", "MAP_ROUTE7", rect(11, 2, 18, 6), PC("CELADON"), "GrindRoute7") + L(save())},
        }),
        obj({
            {"id", "C4_05_ERIKA"}, {"chapter", 4},
            {"title", "Defeat Erika (Rainbow Badge)"},
            {"steps", {
                //  First only the two trainers on the way (Lass Kay, Cooltrainer
                //  Mary: five Pokemon, four with STUN SPORE), then healed, and
                //  only then Erika. Straight on, a VENUSAUR came to her
                //  paralyzed, asleep or poisoned 3 times in 10, and lost nearly
                //  all of those: a tester's (level 42) lost to her 3 times in a
                //  row (build 0.3.24.16, 28 December 2026). Simulated 10,000
                //  times, the whole gym won: VENUSAUR level 42 63% before and
                //  92% now, with two X ATTACKs 78% and 98%; level 40 52% and
                //  86%; BLASTOISE level 44 53% and 69%.
                go("MAP_CELADON_CITY_GYM", {{6, 5}}, "ToErikasTrainers"),
                heal(PC("CELADON"), "HealBeforeErika"),
                save(),
                talk("MAP_CELADON_CITY_GYM", {.xy = {6, 4}, .mode = "battle", .label = "Erika", .dirs = {"up"}}),
                cutscene(3000, 60000, "Rainbow Badge + TM19"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                setst({{"flags", {"FLAG_DEFEATED_ERIKA", "FLAG_BADGE04_GET", "FLAG_GOT_TM19_FROM_ERIKA"}}}),
                heal(PC("CELADON"), "ErikaToCeladonPC"),
                save(),
                //  Charizard (Lv. 36 for Erika) learns Fly.
                only(strings(FLY_VARIANTS), get_fly("Route16House") + L(save())),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 5
//  Rocket Hideout (Silph Scope) -> Pokemon Tower (Poke Flute).
Json CHAPTER5(){
    return {
        obj({
            {"id", "C5_01_HIDEOUT_LIFT_KEY"}, {"chapter", 5},
            {"title", "Game Corner: Rocket at the poster, into the hideout, get the Lift Key"},
            {"steps", Json{
                //  CeladonCity_GameCorner_EventScript_RocketGrunt guards the poster.
                talk("MAP_CELADON_CITY_GAME_CORNER", {.obj = "LOCALID_GAME_CORNER_GRUNT", .mode = "battle", .label = "GameCornerRocket"}),
                cutscene(2000, 30000, "Rocket leaves"),
                setst({{"flags", {"FLAG_HIDE_GAME_CORNER_ROCKET"}}}),
                //  CeladonCity_GameCorner_EventScript_Poster -> OpenRocketHideout.
                talk("MAP_CELADON_CITY_GAME_CORNER", {.xy = {11, 1}, .mode = "talk", .label = "Poster", .dirs = {"up"}}),
                cutscene(2000, 30000, "Switch behind the poster"),
                setst({{"flags", {"FLAG_OPENED_ROCKET_HIDEOUT"}},
                       {"script_tiles", {{"MAP_CELADON_CITY_GAME_CORNER", "CeladonCity_GameCorner_EventScript_OpenRocketHideout"}}}}),
                //  RocketHideout_B4F_EventScript_Grunt1 drops the Lift Key.
            } + candy("MAP_ROCKET_HIDEOUT_B3F", {12, 12}, "FLAG_HIDE_ROCKET_HIDEOUT_B3F_RARE_CANDY", "RareCandyHideout") + Json{
                talk("MAP_ROCKET_HIDEOUT_B4F", {.xy = {4, 2}, .mode = "battle", .label = "LiftKeyRocket"}),
                cutscene(1000, 20000, "Lift Key drops"),
                setst({{"clear_flags", {"FLAG_HIDE_LIFT_KEY"}}}),
                talk("MAP_ROCKET_HIDEOUT_B4F", {.obj = "LOCALID_LIFT_KEY", .mode = "talk", .label = "LiftKey"}),
                cutscene(1000, 20000, "Lift Key"),
                setst({{"flags", {"FLAG_CAN_USE_ROCKET_HIDEOUT_LIFT", "FLAG_HIDE_LIFT_KEY"}}}),
                heal(PC("CELADON"), "LiftKeyToCeladonPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C5_02_HIDEOUT_GIOVANNI"}, {"chapter", 5},
            {"title", "Elevator to B4F, defeat Giovanni (Silph Scope)"},
            {"steps", {
                go("MAP_ROCKET_HIDEOUT_ELEVATOR", {{2, 5}}, "ToHideoutElevator"),
                //  RocketHideout_Elevator_EventScript_FloorSelect: B1F, B2F, B4F, EXIT;
                //  the cursor starts on the current floor (B2F).
                elevator("MAP_ROCKET_HIDEOUT_ELEVATOR", {0, 2}, 1, 2, {2, 5}, "down",
                         {"MAP_ROCKET_HIDEOUT_B4F", 20, 24, "down"}, "HideoutElevatorToB4F"),
                //  The door grunts; when both are beaten the barrier goes
                //  (RocketHideout_B4F_EventScript_RemoveBarrier).
                talk("MAP_ROCKET_HIDEOUT_B4F", {.xy = {19, 14}, .mode = "battle", .label = "DoorRocketRight"}),
                talk("MAP_ROCKET_HIDEOUT_B4F", {.xy = {16, 14}, .mode = "battle", .label = "DoorRocketLeft"}),
                setst({{"script_tiles", {{"MAP_ROCKET_HIDEOUT_B4F", "RocketHideout_B4F_EventScript_RemoveBarrier"}}}}),
                talk("MAP_ROCKET_HIDEOUT_B4F", {.obj = "LOCALID_HIDEOUT_GIOVANNI", .mode = "battle", .label = "Giovanni (Hideout)"}),
                cutscene(3000, 60000, "Giovanni leaves"),
                setst({{"flags", {"FLAG_HIDE_HIDEOUT_GIOVANNI", "FLAG_HIDE_CELADON_ROCKETS"}},
                       {"clear_flags", {"FLAG_HIDE_SILPH_SCOPE"}}}),
                talk("MAP_ROCKET_HIDEOUT_B4F", {.obj = "LOCALID_SILPH_SCOPE", .mode = "talk", .label = "SilphScope"}),
                cutscene(1000, 20000, "Silph Scope"),
                setst({{"flags", {"FLAG_HIDE_SILPH_SCOPE"}}}),
                //  Back up with the lift (B4F is cursor position 2) to B1F, where
                //  the Rocket behind the barrier guards the way out.
                go("MAP_ROCKET_HIDEOUT_ELEVATOR", {{2, 5}}, "BackToHideoutElevator"),
                elevator("MAP_ROCKET_HIDEOUT_ELEVATOR", {0, 2}, 2, 0, {2, 5}, "down",
                         {"MAP_ROCKET_HIDEOUT_B1F", 24, 26, "down"}, "HideoutElevatorToB1F"),
                //  RocketHideout_B1F_EventScript_Grunt5 -> RemoveBarrier.
                talk("MAP_ROCKET_HIDEOUT_B1F", {.xy = {21, 27}, .mode = "battle", .label = "BarrierRocket"}),
                setst({{"script_tiles", {{"MAP_ROCKET_HIDEOUT_B1F", "RocketHideout_B1F_EventScript_RemoveBarrier"}}}}),
                heal(PC("CELADON"), "HideoutToCeladonPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C5_03_TO_LAVENDER"}, {"chapter", 5},
            {"title", "Back to Lavender Town"},
            //  Balls for a shiny (the option "Catch shiny Pokemon"): the best on
            //  sale on the way, as many as the money allows (LavenderTown_Mart_Items).
            //  Three ESCAPE ROPEs first: out of Silph Co. (twice) and the Pokemon
            //  Mansion.
            {"steps", ropes("MAP_LAVENDER_TOWN_MART", 3) + buy("MAP_LAVENDER_TOWN_MART", {2, 3}, 0, 5, "BuyGreatBalls") + Json{
                heal(PC("LAVENDER"), "CeladonToLavenderPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C5_04_POKEMON_TOWER"}, {"chapter", 5},
            {"title", "Pokemon Tower: Marowak ghost, Rockets, Mr. Fuji (Poke Flute)"},
            {"steps", Json{
                //  PokemonTower_2F_EventScript_RivalTriggerDown: both ways west pass
                //  the rival (VAR_MAP_SCENE_POKEMON_TOWER_2F == 0).
                go("MAP_POKEMON_TOWER_2F", {{16, 6}}, "ToTowerRival", {.trigger = true}),
                battle("Rival (Pokemon Tower)", 40000),
                cutscene(3000, 60000, "Rival leaves"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_POKEMON_TOWER_2F", 1}})}, {"flags", {"FLAG_HIDE_TOWER_RIVAL"}}}),
                pos("MAP_POKEMON_TOWER_2F", 16, 6, "up"),
                //  PokemonTower_6F_EventScript_MarowakGhost: the only way to the 7F
                //  stairs; it has to be beaten (running away sends you back).
            } + candy("MAP_POKEMON_TOWER_6F", {5, 15}, "FLAG_HIDE_POKEMON_TOWER_6F_RARE_CANDY", "RareCandyTower") + Json{
                go("MAP_POKEMON_TOWER_6F", {{12, 16}, {11, 15}}, "ToMarowakGhost", {.trigger = true}),
                cutscene(1000, 15000, "Be gone, intruders"),
                battle("Ghost Marowak", 40000),
                cutscene(2000, 30000, "Marowak's spirit is calmed"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_POKEMON_TOWER_6F", 1}})}}),
                //  PokemonTower_7F_EventScript_MrFuji warps us to his house.
                talk("MAP_POKEMON_TOWER_7F", {.xy = {11, 4}, .mode = "talk", .label = "MrFujiTower", .dirs = {"up"}}),
                cutscene(5000, 60000, "Mr. Fuji takes you home"),
                setst({{"flags", {"FLAG_HIDE_TOWER_FUJI", "FLAG_RESCUED_MR_FUJI"}}, {"clear_flags", {"FLAG_HIDE_POKEHOUSE_FUJI"}}}),
                pos("MAP_LAVENDER_TOWN_VOLUNTEER_POKEMON_HOUSE", 4, 7, "up"),
                //  LavenderTown_VolunteerPokemonHouse_EventScript_MrFuji.
                talk("MAP_LAVENDER_TOWN_VOLUNTEER_POKEMON_HOUSE", {.xy = {3, 3}, .mode = "talk", .label = "MrFujiFlute"}),
                cutscene(3000, 60000, "Poke Flute"),
                setst({{"flags", {"FLAG_GOT_POKE_FLUTE"}}}),
                heal(PC("LAVENDER"), "FujiToLavenderPC"),
                save(),
                //  Venusaur's one good move besides RAZOR LEAF until Giovanni's
                //  EARTHQUAKE: RETURN, from the girl upstairs in the gate of Route
                //  12 (Route12_NorthEntrance_2F_EventScript_Lass). She walks around
                //  (7, 5), one tile each way: (7, 6) is one of her tiles, talked to
                //  from (7, 7), outside them, as with the woman with HM02.
                short_story({"BULBASAUR"}, Json{
                    talk("MAP_ROUTE12_NORTH_ENTRANCE_2F", {
                        .xy = {7, 6}, .mode = "talk", .label = "ToTM27Girl", .dirs = {"up"}, .patience = 180
                    }),
                    cutscene(2000, 30000, "TM27 Return"),
                    teach_tm(1, "RETURN"),
                    heal(PC("LAVENDER"), "Route12GateToLavenderPC"),
                }, "TM27 for Venusaur?"),
            }},
        }),
    };
}



}
}
}
