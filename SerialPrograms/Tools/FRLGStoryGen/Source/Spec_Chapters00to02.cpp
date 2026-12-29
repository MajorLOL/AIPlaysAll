/*  FRLG Story Generator: the story, chapters 0 to 2
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  ---------------------------------------------------------------- chapter 0
//  Bedroom -> Pokedex. (Same story as v0.1, now with automatic routing.)
Json CHAPTER0(){
    return {
        obj({
            {"id", "C0_01_BEDROOM_TO_LAB"}, {"chapter", 0}, {"has_dex", false},
            {"title", "Bedroom -> Oak stops you -> lab"},
            {"start", obj({{"map", "MAP_PALLET_TOWN_PLAYERS_HOUSE_2F"}, {"x", 6}, {"y", 6}, {"facing", "up"}})},
            {"state", obj({
                //  PalletTown_EventScript_SetSignLadyPos: before the starter she
                //  stands at (5,15) facing up.
                {"objects", obj({{"MAP_PALLET_TOWN", obj({{"LOCALID_PALLET_SIGN_LADY", obj({{"x", 5}, {"y", 15}, {"movement_type", "MOVEMENT_TYPE_FACE_UP"}})}})}})},
            })},
            {"steps", {
                //  PalletTown coord events (12,1)/(13,1): VAR_MAP_SCENE_PALLET_TOWN_OAK == 0.
                go("MAP_PALLET_TOWN", {{13, 1}, {12, 1}}, "BedroomToOakTrigger", {.trigger = true}),
                cutscene(25000, 180000, "Oak takes you to his lab"),
                //  PalletTown_EventScript_OakTrigger + ChooseStarterScene.
                setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 1}, {"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 2}})},
                       {"clear_flags", {"FLAG_HIDE_OAK_IN_HIS_LAB"}}}),
                pos("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", 6, 4, "up"),
            }},
        }),
        obj({
            {"id", "C0_02_CHOOSE_STARTER"}, {"chapter", 0}, {"has_dex", false},
            {"title", "Choose the starter"},
            {"steps", {
                only({"BULBASAUR"}, L(talk("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", {.obj = "LOCALID_BULBASAUR_BALL", .mode = "yes", .label = "StarterBall"}))),
                only({"SQUIRTLE"}, L(talk("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", {.obj = "LOCALID_SQUIRTLE_BALL", .mode = "yes", .label = "StarterBall"}))),
                only({"CHARMANDER"}, L(talk("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", {.obj = "LOCALID_CHARMANDER_BALL", .mode = "yes", .label = "StarterBall"}))),
                cutscene(10000, 120000, "Starter received, rival picks"),
                //  ChoseStarter: removeobject (sets the ball's flag), RivalTakesStarter.
                setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 3}})},
                       {"flags", {"FLAG_PALLET_LADY_NOT_BLOCKING_SIGN"}}}),
                only({"BULBASAUR"}, L(setst({{"flags", {"FLAG_HIDE_BULBASAUR_BALL", "FLAG_HIDE_CHARMANDER_BALL"}},
                                            {"objects", obj({{"MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", obj({{"LOCALID_OAKS_LAB_RIVAL", obj({{"x", 10}, {"y", 5}})}})}})}}))),
                only({"SQUIRTLE"}, L(setst({{"flags", {"FLAG_HIDE_SQUIRTLE_BALL", "FLAG_HIDE_BULBASAUR_BALL"}},
                                           {"objects", obj({{"MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", obj({{"LOCALID_OAKS_LAB_RIVAL", obj({{"x", 8}, {"y", 5}})}})}})}}))),
                only({"CHARMANDER"}, L(setst({{"flags", {"FLAG_HIDE_CHARMANDER_BALL", "FLAG_HIDE_SQUIRTLE_BALL"}},
                                             {"objects", obj({{"MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", obj({{"LOCALID_OAKS_LAB_RIVAL", obj({{"x", 9}, {"y", 5}})}})}})}}))),
                save(false),
            }},
        }),
        obj({
            {"id", "C0_03_RIVAL_BATTLE"}, {"chapter", 0}, {"has_dex", false},
            {"title", "First rival battle"},
            {"steps", {
                //  RivalBattleTrigger{Left,Mid,Right} at (5..7,8) when the lab var is 3.
                go("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", {{6, 8}, {7, 8}, {5, 8}}, "ToRivalTrigger", {.trigger = true}),
                obj({{"rival1", true}, {"label", "Rival (lab)"}}),
                cutscene(8000, 120000, "Rival leaves the lab"),
                //  EndRivalBattle: removeobject rival, var 4.
                setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 4}})},
                       {"flags", {"FLAG_HIDE_RIVAL_IN_LAB", "FLAG_BEAT_RIVAL_IN_OAKS_LAB", "FLAG_OPENED_START_MENU"}}}),
                save(false),
            }},
        }),
        obj({
            {"id", "C0_04_TO_VIRIDIAN_MART"}, {"chapter", 0}, {"has_dex", false},
            {"title", "Route 1 -> Viridian City -> Poke Mart (Oak's Parcel)"},
            {"state", obj({
                //  The sign lady wanders around her map.json spot once the start
                //  menu has been opened (PalletTown_EventScript_SetSignLadyDone).
                {"objects", obj({
                    {"MAP_PALLET_TOWN", obj({{"LOCALID_PALLET_SIGN_LADY", obj({{"x", 3}, {"y", 10}, {"movement_type", "MOVEMENT_TYPE_WANDER_AROUND"}})}})},
                    //  ViridianCity_EventScript_SetOldManBlockingRoad (old man var 0).
                    {"MAP_VIRIDIAN_CITY", obj({{"LOCALID_TUTORIAL_MAN", obj({{"x", 21}, {"y", 11}, {"movement_type", "MOVEMENT_TYPE_FACE_DOWN"}})}})},
                })},
            })},
            {"steps", {
                //  Walking into the Mart starts ViridianCity_Mart_EventScript_ParcelScene.
                go("MAP_VIRIDIAN_CITY_MART", {{4, 7}}, "LabToViridianMart"),
                cutscene(6000, 90000, "Oak's Parcel"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_VIRIDIAN_CITY_MART", 1}, {"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 5}})}}),
                pos("MAP_VIRIDIAN_CITY_MART", 4, 3, "left"),
                save(false),
            }},
        }),
        obj({
            {"id", "C0_05_PARCEL_TO_OAK"}, {"chapter", 0}, {"has_dex", false},
            {"title", "Parcel to Oak -> Pokedex"},
            {"steps", {
                talk("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", {.obj = "LOCALID_OAKS_LAB_PROF_OAK", .mode = "talk", .label = "ToOak"}),
                cutscene(20000, 180000, "Pokedex scene"),
                //  ReceiveDexScene.
                setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 6}, {"VAR_MAP_SCENE_VIRIDIAN_CITY_MART", 2},
                                     {"VAR_MAP_SCENE_VIRIDIAN_CITY_OLD_MAN", 1}, {"VAR_MAP_SCENE_PALLET_TOWN_RIVALS_HOUSE", 1},
                                     {"VAR_MAP_SCENE_ROUTE22", 1}})},
                       {"flags", {"FLAG_SYS_POKEDEX_GET", "FLAG_HIDE_POKEDEX"}},
                       {"objects", obj({{"MAP_VIRIDIAN_CITY", obj({{"LOCALID_TUTORIAL_MAN", obj({{"x", 21}, {"y", 8}, {"movement_type", "MOVEMENT_TYPE_LOOK_AROUND"}})}})}})}}),
                save(true),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 1
//  Pokedex -> Viridian Forest -> Pewter City -> Boulder Badge.
Json CHAPTER1(){
    return {
        obj({
            {"id", "C1_01_VIRIDIAN_PC"}, {"chapter", 1},
            {"title", "Mom heals the team, then to the Viridian City Pokemon Center"},
            {"steps", {
                //  Route 1 there and back (C0_04, C0_05) wears the lead down, and
                //  nothing heals it on the way: a third walk through the grass at
                //  level 6 or so lost to a Pidgey (5 December 2026, build 163).
                //  Mom heals once the rival is beaten
                //  (PalletTown_PlayersHouse_1F_EventScript_MomHeal).
                talk("MAP_PALLET_TOWN_PLAYERS_HOUSE_1F", {.obj = "LOCALID_MOM", .mode = "talk", .label = "MomHeal"}),
                cutscene(3000, 30000, "Mom heals the team"),
                heal(PC("VIRIDIAN"), "LabToViridianPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C1_02_GRIND_ROUTE2"}, {"chapter", 1},
            {"title", "Old man's catching tutorial, train on Route 2 (south)"},
            {"steps", Json{
                //  With VAR_MAP_SCENE_VIRIDIAN_CITY_OLD_MAN == 1 the old man stands at
                //  (21,8) between two triggers: the only way north.
                //  ViridianCity_EventScript_TutorialTriggerRight -> DoTutorialBattle.
                go("MAP_VIRIDIAN_CITY", {{22, 8}}, "ToOldManTutorial", {.trigger = true}),
                cutscene(20000, 150000, "Old man catching tutorial"),
                //  Var 2: the old man goes back to his map.json spot (21,6) the next
                //  time the map loads; right now he still stands at (21,8).
                setst({{"vars", obj({{"VAR_MAP_SCENE_VIRIDIAN_CITY_OLD_MAN", 2}})},
                       {"objects", obj({{"MAP_VIRIDIAN_CITY", obj({{"LOCALID_TUTORIAL_MAN", obj({{"x", 21}, {"y", 6}, {"movement_type", "MOVEMENT_TYPE_LOOK_AROUND"}})}})}})},
                       {"blocked", obj({{"MAP_VIRIDIAN_CITY", {{21, 8}}}})}}),
                pos("MAP_VIRIDIAN_CITY", 22, 8, "left"),
            } + grind_all("FOREST", "MAP_ROUTE2", rect(6, 56, 12, 60), PC("VIRIDIAN"), "GrindRoute2South") + L(save())},
        }),
        obj({
            {"id", "C1_03_VIRIDIAN_FOREST"}, {"chapter", 1},
            {"title", "Through Viridian Forest to Pewter City"},
            //  SQUIRTLE, trained to level 8 only (it needs more for BROCK, but
            //  not for this): the Bug Catcher at the end has a WEEDLE of level
            //  9 with POISON STING, and the poison goes on over the 60 steps
            //  to the Pokemon Center. In a simulation (20,000 times) it does
            //  not get there in 44 of 100 tries, in 20 with two POTIONs (used
            //  in the battle) and in less than 1 with an ANTIDOTE after it as
            //  well. In the game itself, in the emulator, 6 of 12 tries
            //  failed without them (29 December 2026). BULBASAUR (less than 1)
            //  and CHARMANDER do not need them. 700 of the 2856 it has.
            {"steps", L(only({"SQUIRTLE"},
                    buy("MAP_VIRIDIAN_CITY_MART", {2, 3}, 1, 2, "BuyPotionsForTheForest")
                    + buy("MAP_VIRIDIAN_CITY_MART", {2, 3}, 2, 1, "BuyAntidote")
                    //  Two tiles past the Bug Catcher at (7,22).
                    + L(go("MAP_VIRIDIAN_FOREST", {{5, 20}}, "PastTheLastBugCatcher"),
                        use_item("poison", 1, "ANTIDOTE after the last Bug Catcher", true))
                ),
                heal(PC("PEWTER"), "ViridianToPewterPC"),
                save())},
        }),
        obj({
            {"id", "C1_04_GRIND_BROCK"}, {"chapter", 1},
            {"title", "Train on Route 2 (north) for Brock"},
            {"steps", grind_all("BROCK", "MAP_ROUTE2", rect(2, 2, 8, 8), PC("PEWTER"), "GrindForBrock") + L(save())},
        }),
        obj({
            {"id", "C1_05_BROCK"}, {"chapter", 1},
            {"title", "Defeat Brock (Boulder Badge)"},
            {"steps", {
                //  PewterCity_Gym_EventScript_Brock. The camper (Liam) can be avoided.
                talk("MAP_PEWTER_CITY_GYM", {.xy = {6, 5}, .mode = "battle", .label = "Brock", .dirs = {"up"}}),
                cutscene(3000, 60000, "Boulder Badge + TM39"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                //  PewterCity_Gym_EventScript_DefeatedBrock.
                setst({{"flags", {"FLAG_DEFEATED_BROCK", "FLAG_BADGE01_GET", "FLAG_HIDE_PEWTER_CITY_GYM_GUIDE",
                                  "FLAG_GOT_TM39_FROM_BROCK"}},
                       {"clear_flags", {"FLAG_HIDE_PEWTER_CITY_RUNNING_SHOES_GUY"}},
                       {"vars", obj({{"VAR_MAP_SCENE_PEWTER_CITY", 1}})}}),
                heal(PC("PEWTER"), "BrockToPewterPC"),
                save(),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 2
//  Running Shoes -> Route 3 -> Mt. Moon -> Cerulean -> Nugget Bridge -> Bill
//  -> Cascade Badge.
Json CHAPTER2(){
    return {
        obj({
            {"id", "C2_01_RUNNING_SHOES_ROUTE3"}, {"chapter", 2},
            {"title", "Running Shoes, Route 3 to the Pokemon Center at Mt. Moon"},
            //  Three POTIONs for the trainers in Mt. Moon (900 of the prize money
            //  so far): the program uses them there in battle, below a third of
            //  the lead's HP. WARTORTLE, trained for BROCK to level 12 only, gets
            //  past Super Nerd Miguel in 96 of 100 tries with them, in 68 without.
            {"steps", buy("MAP_PEWTER_CITY_MART", {2, 3}, 1, 3, "BuyPotions") + Json{
                //  PewterCity_EventScript_RunningShoesAideTriggerTop (VAR_MAP_SCENE_PEWTER_CITY == 1).
                go("MAP_PEWTER_CITY", {{46, 21}}, "ToRunningShoesAide", {.trigger = true}),
                cutscene(8000, 90000, "Running Shoes"),
                //  PewterCity_EventScript_AideGiveRunningShoes.
                setst({{"flags", {"FLAG_SYS_B_DASH", "FLAG_HIDE_PEWTER_CITY_RUNNING_SHOES_GUY"}},
                       {"vars", obj({{"VAR_MAP_SCENE_PEWTER_CITY", 2}})}}),
                pos("MAP_PEWTER_CITY", 46, 21, nullptr),
                heal(PC("ROUTE4"), "Route3ToMtMoonPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C2_02_MT_MOON"}, {"chapter", 2},
            {"title", "Mt. Moon: take a fossil, on to Cerulean City"},
            {"steps",
                //  The only way to the fossils passes Miguel's trigger (14,11)
                //  (VAR_MAP_SCENE_MT_MOON_B2F == 0): MtMoon_B2F_EventScript_MiguelTrigger.
                arr() + candy("MAP_MT_MOON_1F", {42, 35}, "FLAG_HIDE_MT_MOON_1F_RARE_CANDY", "RareCandyMtMoon") + Json{
                go("MAP_MT_MOON_B2F", {{14, 11}}, "ToMiguel", {.trigger = true}),
                battle("Super Nerd Miguel", 30000),
                setst({{"vars", obj({{"VAR_MAP_SCENE_MT_MOON_B2F", 1}})}}),
                pos("MAP_MT_MOON_B2F", 14, 11, "left"),
                //  The fossils block the way to the B1F ladder that leads to the
                //  exit. Which one is the option "Fossil at Mt. Moon" (by default
                //  the starter's: FOSSIL_FOR_STARTER); Miguel takes the other and
                //  stays next to the player (copyobjectxytoperm). Both ways walk
                //  on to the Pokemon Center of Cerulean City.
                fossil_choice(
                    {
                        //  MtMoon_B2F_EventScript_DomeFossil: Miguel walks right
                        //  and up to the Helix Fossil (MiguelToHelixFossil).
                        talk("MAP_MT_MOON_B2F", {.obj = "LOCALID_DOME_FOSSIL", .mode = "yes", .label = "DomeFossil", .dirs = {"up"}}),
                        cutscene(4000, 60000, "Miguel takes the Helix Fossil"),
                        setst({{"flags", {"FLAG_HIDE_DOME_FOSSIL", "FLAG_HIDE_HELIX_FOSSIL", "FLAG_GOT_DOME_FOSSIL",
                                          "FLAG_GOT_FOSSIL_FROM_MT_MOON"}},
                               {"objects", obj({{"MAP_MT_MOON_B2F", obj({{"LOCALID_MIGUEL", obj({{"x", 14}, {"y", 8}})}})}})}}),
                        heal(PC("CERULEAN"), "MtMoonToCeruleanPC"),
                    },
                    {
                        //  MtMoon_B2F_EventScript_HelixFossil: Miguel walks up to
                        //  the Dome Fossil (MiguelToDomeFossil).
                        talk("MAP_MT_MOON_B2F", {.obj = "LOCALID_HELIX_FOSSIL", .mode = "yes", .label = "HelixFossil", .dirs = {"up"}}),
                        cutscene(4000, 60000, "Miguel takes the Dome Fossil"),
                        setst({{"flags", {"FLAG_HIDE_DOME_FOSSIL", "FLAG_HIDE_HELIX_FOSSIL", "FLAG_GOT_HELIX_FOSSIL",
                                          "FLAG_GOT_FOSSIL_FROM_MT_MOON"}},
                               {"objects", obj({{"MAP_MT_MOON_B2F", obj({{"LOCALID_MIGUEL", obj({{"x", 13}, {"y", 8}})}})}})}}),
                        heal(PC("CERULEAN"), "MtMoonToCeruleanPC_Helix"),
                    },
                    //  Miguel stays on one of these two tiles for good: later
                    //  walks through Mt. Moon B2F keep off both.
                    obj({{"MAP_MT_MOON_B2F", {{13, 8}, {14, 8}}}})
                ),
                save(),
            }},
        }),
        obj({
            {"id", "C2_03_GRIND_RIVAL"}, {"chapter", 2},
            {"title", "Train on Route 4 for the rival"},
            {"steps", grind_all("RIVAL2", "MAP_ROUTE4", rect(75, 11, 87, 16), PC("CERULEAN"), "GrindRoute4") + L(save())},
        }),
        obj({
            {"id", "C2_04_RIVAL_NUGGET_BRIDGE"}, {"chapter", 2},
            {"title", "Rival in Cerulean, Nugget Bridge and the Rocket"},
            //  Three SUPER POTIONs (2100) for the rival: his PIDGEOTTO (GUST) and
            //  CHARMANDER (EMBER) take IVYSAUR's HP in five hits. At the level the
            //  story trains to, with the moves the program picks and the foe's as
            //  the game's scripts do, it wins 84 of 100 with them, 53 without
            //  (WARTORTLE 70 and 51, CHARMELEON 93 and 58). A tester's IVYSAUR lost
            //  three in a row without (27 December 2026). POTIONs do not help: one
            //  hit takes as much as they give back.
            {"steps", buy("MAP_CERULEAN_CITY_MART", {2, 3}, 1, 3, "BuySuperPotions") + Json{
                //  CeruleanCity_EventScript_RivalTriggerMid (VAR_MAP_SCENE_CERULEAN_CITY_RIVAL == 0).
                go("MAP_CERULEAN_CITY", {{23, 6}}, "ToCeruleanRival", {.trigger = true}),
                battle("Rival (Cerulean)", 40000),
                cutscene(6000, 90000, "Rival leaves, Fame Checker"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_CERULEAN_CITY_RIVAL", 1}, {"VAR_MAP_SCENE_ROUTE22", 2}})},
                       {"flags", {"FLAG_GOT_FAME_CHECKER", "FLAG_HIDE_CERULEAN_RIVAL"}}}),
                pos("MAP_CERULEAN_CITY", 23, 6, "up"),
                //  Route24_EventScript_RocketTriggerRight (VAR_MAP_SCENE_ROUTE24 == 0):
                //  the Rocket only motions, he does not walk.
                go("MAP_ROUTE24", {{11, 15}}, "NuggetBridge", {.trigger = true}),
                cutscene(3000, 30000, "Nugget"),
                battle("Rocket (Nugget Bridge)", 30000),
                cutscene(1000, 20000, "After the Rocket"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_ROUTE24", 1}})}}),
                pos("MAP_ROUTE24", 11, 15, "right"),
                heal(PC("CERULEAN"), "BridgeToCeruleanPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C2_05_BILL"}, {"chapter", 2},
            {"title", "Help Bill (S.S. Ticket)"},
            {"steps", {
                //  Route25_SeaCottage_EventScript_Bill: any answer means yes.
                talk("MAP_ROUTE25_SEA_COTTAGE", {.obj = "LOCALID_BILL_CLEFAIRY", .mode = "yes", .label = "BillClefairy"}),
                cutscene(4000, 60000, "Bill enters the teleporter"),
                setst({{"flags", {"FLAG_HIDE_BILL_CLEFAIRY", "BILL_IN_TELEPORTER"}}}),
                //  Route25_SeaCottage_EventScript_Computer -> RunCellSeparator.
                talk("MAP_ROUTE25_SEA_COTTAGE", {.xy = {4, 5}, .mode = "talk", .label = "BillsPC", .dirs = {"up"}}),
                cutscene(8000, 90000, "Cell separation"),
                setst({{"clear_flags", {"BILL_IN_TELEPORTER", "FLAG_HIDE_BILL_HUMAN_SEA_COTTAGE"}},
                       {"flags", {"FLAG_HELPED_BILL_IN_SEA_COTTAGE"}},
                       {"objects", obj({{"MAP_ROUTE25_SEA_COTTAGE", obj({{"LOCALID_BILL_HUMAN", obj({{"x", 7}, {"y", 6}})}})}})}}),
                talk("MAP_ROUTE25_SEA_COTTAGE", {.obj = "LOCALID_BILL_HUMAN", .mode = "talk", .label = "BillTicket"}),
                cutscene(4000, 60000, "S.S. Ticket"),
                setst({{"flags", {"FLAG_GOT_SS_TICKET", "FLAG_HIDE_NUGGET_BRIDGE_ROCKET", "FLAG_SYS_NOT_SOMEONES_PC"}}}),
                heal(PC("CERULEAN"), "BillToCeruleanPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C2_06_GRIND_MISTY"}, {"chapter", 2},
            {"title", "Train on Route 24 for Misty (Squirtle: also catch a Cut user)"},
            {"steps",
                //  Poke Balls for the team (Voltorb on Route 10).
                arr() + buy("MAP_CERULEAN_CITY_MART", {2, 3}, 0, 15, "BuyPokeBalls") + L(
                //  Squirtle cannot learn Cut: catch Oddish (FireRed) or Bellsprout
                //  (LeafGreen) here, it goes to party slot 2. (L(), not Json{...}:
                //  one Json in braces is a copy for MSVC, a list for GCC.)
                only({"SQUIRTLE"}, L(catch_("MAP_ROUTE24", rect(3, 19, 5, 31), {"oddish", "bellsprout"}, "CatchCutHelper", 5)))
            ) + grind_all("MISTY", "MAP_ROUTE24", rect(3, 19, 5, 31), PC("CERULEAN"), "GrindRoute24") + L(save())},
        }),
        obj({
            {"id", "C2_07_MISTY"}, {"chapter", 2},
            {"title", "Defeat Misty (Cascade Badge)"},
            {"steps", {
                talk("MAP_CERULEAN_CITY_GYM", {.xy = {8, 6}, .mode = "battle", .label = "Misty"}),
                cutscene(3000, 60000, "Cascade Badge + TM03"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                setst({{"flags", {"FLAG_DEFEATED_MISTY", "FLAG_BADGE02_GET", "FLAG_GOT_TM03_FROM_MISTY"}}}),
                heal(PC("CERULEAN"), "MistyToCeruleanPC"),
                save(),
            }},
        }),
    };
}



}
}
}
