/*  FRLG Story Generator: the story, chapters 6 to 8
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


bool can_fly(const std::string& starter){
    return std::find(FLY_VARIANTS.begin(), FLY_VARIANTS.end(), starter) != FLY_VARIANTS.end();
}


//  ---------------------------------------------------------------- chapter 6
//  Snorlax -> Routes 12-15 -> Fuchsia: Safari Zone (Surf, Gold Teeth),
//  Warden (Strength), Soul Badge.

//  Prize money for the Elite Four: the Beauties Sheila (42,7) and Lola (43,7)
//  of Route 13, side by side in a blind alley that no walk of the story goes
//  through. They pay 2088 and 1944 a battle, and with the VS SEEKER they battle
//  again and again. Before the training for Koga, since the battles are that
//  training too: 848 and 1130 experience points for the lead, more an hour than
//  the grass of Route 15 gives. Their Pokemon (level 27 to 29) are no danger to
//  any of the three starters by then (simulated from level 36 on: twelve battles
//  in a row without a nurse nine times in ten; the Beauties of Route 15 have an
//  IVYSAUR, which Blastoise does not like).
//  The first set starts with the two battles they want anyway: each walks up
//  to the player at the mouth of the alley (y = 10) and stays there, on y = 9,
//  until the player has left the route. In the second set they are back on y = 7.
static Json route13_rematches(int player_y, int wins, const std::string& label){
    return L(
        talk("MAP_ROUTE13", {.xy = {42, player_y - 1}, .mode = "plain", .label = "To" + label, .dirs = {"up"}}),
        obj({{"rematch", obj({
                {"wins", wins}, {"minutes", 60}, {"prize", 2088}, {"far", {"MAP_ROUTE13", 30, 13}}, {"loops", 3},
                {"next", {"MAP_ROUTE13", 43, player_y}}, {"next_prize", 1944}, {"earn", true},
             })},
             {"label", "Beauties on Route 13"}}),
        heal(PC("FUCHSIA"), label + "ToFuchsiaPC")
    );
}
static Json route13_money(){
    return earn_money({
        L(
            go("MAP_ROUTE13", {{43, 10}}, "ToLola"),
            go("MAP_ROUTE13", {{42, 10}}, "ToSheila")
        ) + route13_rematches(10, 10, "Route13Beauties"),
        route13_rematches(8, 12, "Route13Beauties2"),
    }, "Earn money for the Elite Four?");
}

//  ZAPDOS and ARTICUNO before the Elite Four instead of after it (chapter 11),
//  with the option of that name. Here, since Surf and Strength are known by now
//  and Saffron City lies between the two. The way to them is chapter 11's, whose
//  steps are then left out ("unless_owned").
//  - GREAT BALLs: the Saffron Mart has no ULTRA BALLs, and for what they cost
//    (half) they catch it about as often (1.2 against 1.6 to 2.1 in 100 a throw).
//    Some 20 are thrown before the team is down; then the save in front of the
//    bird, and the balls are back. 30 for Zapdos, 20 more for Articuno.
//  - keep: what the money has to be at the Elite Four for its 20 FULL RESTOREs
//    and 4 REVIVEs (66000), less what Blaine, Giovanni, the rival and the
//    trainers of Victory Road still pay. Without the money for half of the
//    balls the bird waits for chapter 11.
//  - Charmander and Bulbasaur have two places in the party for them, Squirtle
//    one: ARTICUNO would go to the PC.
//  - Zapdos has no ELECTRIC attack at level 50. SHOCK WAVE (TM34, Lt. Surge) in
//    place of AGILITY; Bulbasaur's went to JOLTEON: THUNDER (TM25), which lies in
//    the Power Plant. (DETECT makes place for FLY later. THUNDER WAVE stays: the
//    program starts the battles with Articuno, Moltres and Mewtwo with it.)
//  - Blastoise learns SURF and WATER PULSE, when it does not know them yet (a
//    save from before the whole story taught them too, chapter 6): the team
//    stays at the level it has.
static constexpr int EARLY_BIRDS_KEEP = 40000;
static Json early_birds(){
    const std::string mart = "MAP_SAFFRON_CITY_MART";
    Json out = arr();
    for (const std::string& v : STARTERS){
        const bool bulbasaur = v == "BULBASAUR";
        const bool squirtle = v == "SQUIRTLE";
        const int slot = squirtle ? 6 : 5;
        Json plant = arr();
        if (bulbasaur){
            plant += Json{
                talk("MAP_POWER_PLANT", {.xy = {46, 37}, .mode = "talk", .label = "TM25Thunder"}),
                setst({{"flags", {"FLAG_HIDE_POWER_PLANT_TM25"}}}),
            };
        }
        Json learn = L(teach_tm(slot, bulbasaur ? "THUNDER|AGILITY|THUNDER WAVE" : "SHOCK WAVE|AGILITY|THUNDER WAVE"));
        if (squirtle){
            learn += L(teach(2, 1, "SURF"), teach_tm(1, "WATER PULSE|WATER GUN"));
        }
        out.push_back(only({v}, L(early_bird("zapdos", "Zapdos now?", {
            .shop = buy(mart, {2, 3}, 0, 30, "BuyGreatBalls", {.keep = EARLY_BIRDS_KEEP})
                + L(heal(PC("SAFFRON"), "BallsToSaffronPC")),
            .balls = 15,
            //  Saved right in front of it: a try costs the battle, not the walk.
            .trip = L(heal(PC("ROUTE10"), "SaffronToRoute10PC")) + plant
                + L(go("MAP_POWER_PLANT", {{5, 12}}, "ToZapdos"), save())
                + legendary("MAP_POWER_PLANT", {5, 11}, {"FLAG_FOUGHT_ZAPDOS", "FLAG_HIDE_ZAPDOS"}, "Zapdos",
                            {.weaken = true, .later = true})
                //  (Left after many tries it still stands on the shortest way out.)
                + L(go("MAP_POWER_PLANT", {{4, 12}}, "PastZapdos"),
                    heal(PC("ROUTE10"), "PowerPlantToRoute10PC"), heal(PC("SAFFRON"), "Route10ToSaffronPC")),
            .slot = slot,
            .after = learn,
        }))));
        if (squirtle){
            continue;
        }
        out.push_back(only({v}, L(early_bird("articuno", "Articuno now?", {
            .shop = buy(mart, {2, 3}, 0, 20, "BuyMoreGreatBalls", {.keep = EARLY_BIRDS_KEEP})
                + ropes(mart, 1)
                + L(heal(PC("SAFFRON"), "MoreBallsToSaffronPC")),
            .balls = 10,
            .trip = L(heal(PC("FUCHSIA"), "SaffronToFuchsiaPC")) + seafoam_articuno()
                + L(heal(PC("FUCHSIA"), "SeafoamToFuchsiaPC"), heal(PC("SAFFRON"), "FuchsiaToSaffronPC")),
            .slot = 0,
            .after = arr(),
        }))));
    }
    return out;
}

Json CHAPTER6(){
    return {
        obj({
            {"id", "C6_01_SNORLAX_TO_FUCHSIA"}, {"chapter", 6},
            {"title", "Wake Snorlax (Poke Flute), Routes 12-15 to Fuchsia City"},
            {"steps", Json{
                //  Route12_EventScript_Snorlax: "use the Poke Flute?" YES -> wild battle.
                //  Running away also removes it (B_OUTCOME_RAN).
                talk("MAP_ROUTE12", {.xy = {14, 70}, .mode = "yes", .label = "Snorlax", .dirs = {"down"}}),
                cutscene(3000, 30000, "Poke Flute"),
                battle("Snorlax", 40000, true),
                cutscene(1000, 15000, "Snorlax gone"),
                //  Save at once: a failure on the long way to Fuchsia must not wake
                //  Snorlax again (this save was the only one of the segment).
                save(),
                setst({{"flags", {"FLAG_HIDE_ROUTE_12_SNORLAX", "FLAG_WOKE_UP_ROUTE_12_SNORLAX"}}}),
            } + candy("MAP_ROUTE12", {9, 116}, "FLAG_HIDDEN_ITEM_ROUTE12_RARE_CANDY", "RareCandyRoute12")
              + buy("MAP_FUCHSIA_CITY_MART", {2, 3}, 0, 5, "BuyUltraBalls") + Json{
                heal(PC("FUCHSIA"), "Route12ToFuchsiaPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C6_02_SAFARI_ZONE"}, {"chapter", 6},
            {"title", "Safari Zone: HM03 Surf and the Gold Teeth, the Warden gives HM04 Strength"},
            {"steps", {
                //  FuchsiaCity_SafariZone_Entrance_EventScript_EntryTriggerMid: YES, 500.
                //  Three of its pages end a message (no advance arrow): 90 s.
                go("MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", {{4, 3}}, "ToSafariDesk", {.trigger = true}),
                cutscene(4000, 90000, "Join the Safari Game", {.answer = "yes"}),
                setst({{"vars", obj({{"VAR_MAP_SCENE_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", 2}})}}),
                pos("MAP_SAFARI_ZONE_CENTER", 26, 30, "up"),
                talk("MAP_SAFARI_ZONE_WEST", {.xy = {28, 14}, .mode = "talk", .label = "GoldTeeth"}),
                cutscene(1000, 15000, "Gold Teeth"),
                setst({{"flags", {"FLAG_HIDE_SAFARI_ZONE_WEST_GOLD_TEETH"}}}),
                talk("MAP_SAFARI_ZONE_SECRET_HOUSE", {.xy = {6, 5}, .mode = "talk", .label = "SecretHouse"}),
                cutscene(3000, 30000, "HM03 Surf"),
                setst({{"flags", {"FLAG_GOT_HM03"}}}),
                //  Walking back would take more than the 600 steps, so use them up
                //  outside the grass: SafariZone_EventScript_TimesUp warps us to the
                //  entrance (4,1), we step out to (4,2) and ExitWarpIn walks 2 down.
                //  (The program tries RETIRE in the start menu first: the same warp
                //  and the same scene, without the steps.)
                obj({{"oscillate", obj({{"map", "MAP_SAFARI_ZONE_WEST"}, {"tiles", rect(10, 6, 16, 12)}})}, {"label", "SafariUseUpSteps"}}),
                cutscene(4000, 40000, "Time's up"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", 0}})}}),
                pos("MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", 4, 4, "down"),
                //  FuchsiaCity_WardensHouse_EventScript_Warden -> GiveGoldTeeth.
                talk("MAP_FUCHSIA_CITY_WARDENS_HOUSE", {.xy = {3, 5}, .mode = "talk", .label = "Warden"}),
                cutscene(3000, 40000, "HM04 Strength"),
                setst({{"flags", {"FLAG_GOT_HM04"}}}),
                //  (The Rare Candy here is behind boulders: Strength comes later.)
                heal(PC("FUCHSIA"), "WardenToFuchsiaPC"),
                save(),
                //  Blastoise learns no good WATER move by itself before HYDRO PUMP
                //  at 68: HM03, and TM03 from Misty. (Until 30 December 2026 only
                //  with the short story. With WATER GUN alone it lost more often to
                //  Koga than it won, in the real game: MUK's MINIMIZE, ACID ARMOR
                //  and TOXIC last longer.)
                only({"SQUIRTLE"}, {
                    teach(2, 1, "SURF"),
                    teach_tm(1, "WATER PULSE|WATER GUN"),
                    save(),
                }),
            }},
        }),
        obj({
            {"id", "C6_02B_ROUTE13_TRAINERS"}, {"chapter", 6},
            {"title", "Prize money for the Elite Four: two trainers on Route 13, again and again (the VS SEEKER)"},
            {"steps", L(route13_money())},
        }),
        obj({
            {"id", "C6_03_GRIND_KOGA"}, {"chapter", 6},
            {"title", "Train on Route 15 for Koga"},
            //  And eight SUPER POTIONs for the ones that need them (after the
            //  last save, as in short_story()): his MUK and WEEZING last long
            //  with MINIMIZE, SMOKESCREEN and TOXIC. In the real game (29
            //  December 2026) VENUSAUR lost to him 6 times in 11, mostly after
            //  the six it had left, and BLASTOISE came with none at all;
            //  CHARIZARD needs none. They cost 5600 of some 70000.
            //  (SURF once more, for a save that was past the Safari Zone before
            //  the whole story taught it there. A BLASTOISE that knows it says
            //  so, and that is all.)
            {"steps", grind_all("KOGA", "MAP_ROUTE15", rect(0, 0, 70, 20), PC("FUCHSIA"), "GrindRoute15") + L(
                save(),
                only({"SQUIRTLE"}, L(teach(2, 1, "SURF"))),
                only({"BULBASAUR", "SQUIRTLE"},
                    buy("MAP_FUCHSIA_CITY_MART", {2, 3}, 2, 8, "BuySuperPotionsForKoga")
                    + L(heal(PC("FUCHSIA"), "MartToFuchsiaPC"), save()))
            )},
        }),
        obj({
            {"id", "C6_04_KOGA"}, {"chapter", 6},
            {"title", "Defeat Koga (Soul Badge)"},
            {"steps", {
                talk("MAP_FUCHSIA_CITY_GYM", {.xy = {7, 13}, .mode = "battle", .label = "Koga"}),
                cutscene(3000, 60000, "Soul Badge + TM06"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                setst({{"flags", {"FLAG_DEFEATED_KOGA", "FLAG_BADGE05_GET", "FLAG_GOT_TM06_FROM_KOGA"}}}),
                heal(PC("FUCHSIA"), "KogaToFuchsiaPC"),
                save(),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 7
//  Tea for the gate guard -> Saffron: Silph Co. (Card Key, rival, Lapras,
//  Giovanni) -> Surf and Strength on Lapras -> Marsh Badge.
Json CHAPTER7(){
    return {
        obj({
            {"id", "C7_01_TO_SAFFRON"}, {"chapter", 7},
            {"title", "To Saffron City (the gate guard gets the Tea)"},
            {"steps", {
                //  Route8_WestEntrance_EventScript_GuardTriggerMid with FLAG_GOT_TEA:
                //  one var opens all four gates. The player turns up to the guard
                //  and walks up one tile to him (Route8_WestEntrance_Movement_
                //  WalkToGuardMid): the scene ends at (6, 4) facing up. Only
                //  (1, 5) of the west doorway is the exit (an arrow warp).
                only(strings(FLY_VARIANTS), L(fly("HEAL_LOCATION_LAVENDER_TOWN", "ToLavender"))),
                go("MAP_ROUTE8_WEST_ENTRANCE", {{6, 5}}, "ToSaffronGate", {.trigger = true}),
                cutscene(4000, 40000, "The guard drinks the tea"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_ROUTE5_ROUTE6_ROUTE7_ROUTE8_GATES", 1}})}}),
                pos("MAP_ROUTE8_WEST_ENTRANCE", 6, 4, "up"),
                heal(PC("SAFFRON"), "GateToSaffronPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C7_02_SILPH_CARD_KEY"}, {"chapter", 7},
            {"title", "Silph Co.: get the Card Key on 5F"},
            {"steps", {
                talk("MAP_SILPH_CO_5F", {.xy = {22, 21}, .mode = "talk", .label = "CardKey"}),
                cutscene(1000, 20000, "Card Key"),
                setst({{"flags", {"FLAG_HIDE_SILPH_CO_5F_CARD_KEY"}}}),
                heal(PC("SAFFRON"), "CardKeyToSaffronPC"),
                save(),
                //  Five HYPER POTIONs against the rival's VENUSAUR: BLASTOISE
                //  loses some 50 HP a turn to it, which is all that a SUPER
                //  POTION gives back (30 December 2026, the real game). After
                //  the last save, as before Koga.
                only({"SQUIRTLE"}, buy("MAP_SAFFRON_CITY_MART", {2, 3}, 1, 5, "BuyHyperPotionsForSilph")
                    + L(heal(PC("SAFFRON"), "HyperPotionsToSaffronPC"), save())),
            }},
        }),
        obj({
            {"id", "C7_03_SILPH_GIOVANNI"}, {"chapter", 7},
            {"title", "Silph Co.: rival on 7F, Lapras, Giovanni on 11F"},
            {"steps", {
                //  SilphCo_7F_EventScript_RivalTriggerBottom (VAR_MAP_SCENE_SILPH_CO_7F == 0).
                go("MAP_SILPH_CO_7F", {{2, 5}, {2, 4}}, "ToSilphRival", {.trigger = true}),
                battle("Rival (Silph Co.)", 40000),
                cutscene(3000, 60000, "Rival leaves"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_SILPH_CO_7F", 1}})}, {"flags", {"FLAG_HIDE_SILPH_RIVAL"}}}),
                //  SilphCo_7F_EventScript_LaprasGuy: "nickname?" -> NO (B).
                talk("MAP_SILPH_CO_7F", {.xy = {0, 7}, .mode = "talk", .label = "LaprasGuy"}),
                cutscene(4000, 40000, "Lapras"),
                setst({{"flags", {"FLAG_GOT_LAPRAS_FROM_SILPH"}}}),
                //  Heal and save before Giovanni: the rival's team (CHARIZARD,
                //  PIDGEOT, EXEGGCUTE) resists grass and wears the team out, and
                //  the grunts on the way do the rest (10 December 2026: nine
                //  losses to Giovanni in a row, LAPRAS alone at level 25). A loss
                //  to Giovanni then starts over here, not at the rival.
                heal(PC("SAFFRON"), "SilphRivalToSaffronPC"),
                save(),
                //  SilphCo_11F_EventScript_GiovanniTriggerRight.
                go("MAP_SILPH_CO_11F", {{6, 15}, {5, 15}}, "ToSilphGiovanni", {.trigger = true}),
                cutscene(2000, 30000, "Giovanni"),
                battle("Giovanni (Silph Co.)", 40000),
                cutscene(3000, 60000, "Giovanni leaves"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_SILPH_CO_11F", 1}})},
                       {"flags", {"FLAG_HIDE_SAFFRON_ROCKETS", "FLAG_HIDE_SILPH_ROCKETS"}},
                       {"clear_flags", {"FLAG_HIDE_SAFFRON_CIVILIANS"}}}),
                heal(PC("SAFFRON"), "SilphToSaffronPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C7_04_HMS_AND_GRIND"}, {"chapter", 7},
            {"title", "Teach Surf and Strength to Lapras, train for Sabrina"},
            {"steps", each(STARTERS, [](const std::string& v){
                    //  Lapras (Lv. 25) knows Mist, Body Slam, Confuse Ray, Perish Song.
                    //  (With HM02 Fly in the TM Case the HMs after it move down one.)
                    return only({v}, {
                        teach(2 + can_fly(v), LAPRAS_SLOT(v), "SURF", "", 0),
                        teach(3 + can_fly(v), LAPRAS_SLOT(v), "STRENGTH", "", 3),
                    });
                })
                + L(setst({{"abilities", obj({{"surf", true}, {"strength", true}})}}))
                + grind_all("SABRINA", "MAP_ROUTE7", rect(11, 2, 18, 6), PC("CELADON"), "GrindRoute7Sabrina") + L(save())},
        }),
        obj({
            {"id", "C7_05_SABRINA"}, {"chapter", 7},
            {"title", "Defeat Sabrina (Marsh Badge)"},
            {"steps", {
                talk("MAP_SAFFRON_CITY_GYM", {.xy = {14, 11}, .mode = "battle", .label = "Sabrina"}),
                cutscene(3000, 60000, "Marsh Badge + TM04"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                setst({{"flags", {"FLAG_DEFEATED_SABRINA", "FLAG_BADGE06_GET", "FLAG_GOT_TM04_FROM_SABRINA"}}}),
                heal(PC("SAFFRON"), "SabrinaToSaffronPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C7_06_EARLY_BIRDS"}, {"chapter", 7},
            {"title", "Zapdos and Articuno before the Elite Four (with that option)"},
            //  The holes of the Seafoam Islands, as in chapter 11.
            {"state", obj({{"tiles", SEAFOAM_HOLES_TILES()}})},
            {"steps", early_birds()},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 8
//  Surf to Cinnabar -> Pokemon Mansion (Secret Key) -> Volcano Badge.
//  CinnabarIsland_Gym_EventScript_Quiz1..6: the YES/NO answer that opens
//  each door (a wrong answer starts a trainer battle instead).
static Json cinnabar_quiz_steps(){
    static const std::vector<std::pair<std::pair<int, int>, const char*>> CINNABAR_QUIZ{
        {{22, 10}, "yes"}, {{15, 2}, "no"}, {{13, 10}, "no"},
        {{13, 17}, "no"}, {{1, 18}, "yes"}, {{1, 10}, "no"},
    };
    Json out = arr();
    int n = 0;
    for (const auto& q : CINNABAR_QUIZ){
        n++;
        out.push_back(talk("MAP_CINNABAR_ISLAND_GYM", {.xy = {q.first.first, q.first.second}, .mode = q.second, .label = fmt("Quiz%d", n)}));
        out.push_back(cutscene(2000, 30000, fmt("Quiz %d answer", n)));
        out.push_back(setst({{"flags", {fmt("FLAG_CINNABAR_GYM_QUIZ_%d", n)}},
                             {"script_tiles", {{"MAP_CINNABAR_ISLAND_GYM", fmt("CinnabarIsland_Gym_EventScript_OpenDoor%d", n)}}}}));
    }
    return out;
}

//  The training before Blaine and before Giovanni. Bulbasaur and Squirtle:
//  the Pokemon Mansion 1F, next to the Cinnabar Pokemon Center. Charmander
//  (Charizard, FIRE): Route 21 North, the grass south of Pallet Town, with
//  only TANGELA (GRASS) in it, level 17 to 28 (wild_encounters.json,
//  sRoute21North_FireRed/LeafGreen). Per battle: about 534 experience
//  (base 166) against about 457 in the Mansion, twice the encounter rate
//  outdoors (14 against 7), and FLAMETHROWER always wins in one turn (the
//  Mansion's GROWLITHE resists it). The members too (move-audit): Vaporeon
//  and Lapras win in one turn with AURORA BEAM and ICE BEAM. The routes
//  between the nurse and the grass must be plain walking: the Viridian City
//  Pokemon Center (Route 1, Pallet Town), with Fly there and back.
static const std::vector<std::string> MANSION_STARTERS{"BULBASAUR", "SQUIRTLE"};
static const std::vector<std::string> ROUTE21_STARTERS{"CHARMANDER"};
static Json cinnabar_training(const std::string& key, const std::string& mansion_label, const std::string& route21_label,
                              const Json& after_route21){
    Json mansion = grind_all(key, "MAP_POKEMON_MANSION_1F", rect(1, 27, 15, 32), PC("CINNABAR"), mansion_label, 5, false,
                             MANSION_STARTERS);
    Json route21 = L(heal(PC("VIRIDIAN"), route21_label + "ToViridianPC"))
                 + grind_all(key, "MAP_ROUTE21_NORTH", rect(11, 5, 16, 10), PC("VIRIDIAN"), route21_label, 5, false,
                             ROUTE21_STARTERS)
                 + after_route21;
    return mansion + L(only(strings(ROUTE21_STARTERS), route21)) + L(save());
}

Json CHAPTER8(){
    return {
        obj({
            {"id", "C8_01_TO_CINNABAR"}, {"chapter", 8},
            {"title", "Via Pallet Town, surf Route 21 to Cinnabar Island"},
            {"steps", {
                only(strings(FLY_VARIANTS), L(fly("HEAL_LOCATION_PALLET_TOWN", "ToPallet"))),
                heal(PC("CINNABAR"), "SaffronToCinnabarPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C8_02_MANSION"}, {"chapter", 8},
            {"title", "Pokemon Mansion: switches, the Secret Key"},
            {"steps", {
                go("MAP_POKEMON_MANSION_1F", {{8, 33}}, "ToMansion"),
                obj({{"switch_puzzle", obj({{"goal", talk("MAP_POKEMON_MANSION_B1F", {.xy = {5, 7}})}})}, {"label", "MansionSwitches"}}),
                talk("MAP_POKEMON_MANSION_B1F", {.xy = {5, 7}, .mode = "talk", .label = "SecretKey"}),
                cutscene(1000, 20000, "Secret Key"),
                //  CinnabarIsland_EventScript_CheckUnlockGym: VAR_TEMP_1 = 1 from now on.
                setst({{"flags", {"FLAG_HIDE_POKEMON_MANSION_B1F_SECRET_KEY"}},
                       {"map_vars", obj({{"MAP_CINNABAR_ISLAND", obj({{"VAR_TEMP_1", 1}})}})}}),
                //  The way back to the front door may need other switch states.
                obj({{"switch_puzzle", obj({{"goal_tiles", {{"MAP_POKEMON_MANSION_1F", 8, 32}, {"MAP_POKEMON_MANSION_1F", 8, 33},
                                                             {"MAP_POKEMON_MANSION_1F", 34, 33}, {"MAP_POKEMON_MANSION_1F", 34, 32}}}})},
                     {"label", "MansionSwitchesBack"}}),
                heal(PC("CINNABAR"), "MansionToCinnabarPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C8_03_GRIND_BLAINE"}, {"chapter", 8},
            {"title", "Train in the Pokemon Mansion for Blaine (Charmander: Route 21)"},
            //  Charmander: back to Cinnabar after the training, where the
            //  next segment starts.
            {"steps", cinnabar_training("BLAINE", "GrindMansion", "GrindRoute21",
                                        L(heal(PC("CINNABAR"), "Route21ToCinnabarPC")))},
        }),
        obj({
            {"id", "C8_04_BLAINE"}, {"chapter", 8},
            {"title", "Quiz and Blaine (Volcano Badge); decline Bill's invitation"},
            {"steps", cinnabar_quiz_steps() + Json{
                talk("MAP_CINNABAR_ISLAND_GYM", {.xy = {5, 4}, .mode = "battle", .label = "Blaine"}),
                cutscene(3000, 60000, "Volcano Badge + TM38"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                setst({{"flags", {"FLAG_DEFEATED_BLAINE", "FLAG_BADGE07_GET", "FLAG_GOT_TM38_FROM_BLAINE"}},
                       {"clear_flags", {"FLAG_HIDE_CINNABAR_BILL"}},
                       {"vars", obj({{"VAR_MAP_SCENE_CINNABAR_ISLAND", 1}})}}),
                //  Stepping outside starts CinnabarIsland_EventScript_BillScene: say NO
                //  (B), Bill waits in the Pokemon Center; the Sevii Islands are
                //  not needed for the League.
                go("MAP_CINNABAR_ISLAND", {{20, 5}}, "LeaveCinnabarGym"),
                cutscene(4000, 60000, "Bill asks to go to One Island (no)"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_CINNABAR_ISLAND", 2}})}, {"flags", {"FLAG_HIDE_CINNABAR_BILL"}},
                       {"clear_flags", {"FLAG_HIDE_CINNABAR_POKECENTER_BILL"}}}),
                heal(PC("CINNABAR"), "BlaineToCinnabarPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C8_05_GRIND_GIOVANNI"}, {"chapter", 8},
            {"title", "Train in the Pokemon Mansion for Giovanni (Charmander: Route 21)"},
            //  Charmander: the training ends at the Viridian City nurse,
            //  where chapter 9 goes next.
            {"steps", cinnabar_training("GIOVANNI", "GrindMansion2", "GrindRoute21b", arr())},
        }),
    };
}



}
}
}
