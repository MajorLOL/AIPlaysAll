/*  FRLG Story Generator: the story, chapters 9 to 12
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  ---------------------------------------------------------------- chapter 9
//  Viridian Gym (Earth Badge) -> rival on Route 22 -> badge guards on
//  Route 23 -> Victory Road (Strength puzzles) -> Indigo Plateau.
static const int ROUTE23_GUARDS = 7;    //  range(1, 8)

Json CHAPTER9(){
    Json guards = Json::array();
    for (int k = 1; k <= ROUTE23_GUARDS; k++){
        guards.push_back(obj({{"trigger_var", obj({{"map", "MAP_ROUTE23"}, {"var", "VAR_MAP_SCENE_ROUTE23"}, {"value", k}})},
                              {"label", fmt("BadgeGuard%d", k)}}));
        guards.push_back(cutscene(2000, 30000, fmt("Badge %d", k + 1)));
        guards.push_back(setst({{"vars", obj({{"VAR_MAP_SCENE_ROUTE23", k + 1}})}}));
    }
    return {
        obj({
            {"id", "C9_01_TO_VIRIDIAN"}, {"chapter", 9},
            {"title", "Back to Viridian City"},
            {"state", obj({
                //  ViridianCity_EventScript_TryUnlockGym: badges 2-7 unlock the gym door.
                {"vars", obj({{"VAR_MAP_SCENE_VIRIDIAN_CITY_GYM_DOOR", 1}})},
            })},
            {"steps", {
                heal(PC("VIRIDIAN"), "CinnabarToViridianPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C9_02_GIOVANNI"}, {"chapter", 9},
            {"title", "Giovanni in the Viridian Gym (Earth Badge)"},
            {"steps", {
                //  Takashi (10,2) guards the only way to Giovanni. If he spots us
                //  from below he walks into that corridor and stays there, so talk
                //  to him from the right (reached over the spinners) instead.
                talk("MAP_VIRIDIAN_CITY_GYM", {.xy = {10, 2}, .mode = "battle", .label = "Black Belt Takashi", .dirs = {"left"}}),
                talk("MAP_VIRIDIAN_CITY_GYM", {.obj = "LOCALID_VIRIDIAN_GIOVANNI", .mode = "battle", .label = "Giovanni (Gym)"}),
                cutscene(3000, 60000, "Earth Badge + TM26"),
                //  Save at once: a failure on the way out must not cost the badge.
                save(),
                //  ViridianCity_Gym_EventScript_DefeatedGiovanni.
                setst({{"flags", {"FLAG_DEFEATED_LEADER_GIOVANNI", "FLAG_BADGE08_GET", "FLAG_HIDE_MISC_KANTO_ROCKETS",
                                  "FLAG_GOT_TM26_FROM_GIOVANNI"}},
                       {"vars", obj({{"VAR_MAP_SCENE_ROUTE22", 3}})}}),
                heal(PC("VIRIDIAN"), "GiovanniToViridianPC"),
                save(),
                //  Giovanni's TM26: ten more turns of a strong move, for the foes
                //  that GRASS does little to (Agatha's ARBOK, Lance's DRAGONAIRs,
                //  the rival's ALAKAZAM).
                short_story({"BULBASAUR"}, L(teach_tm(1, "EARTHQUAKE|SOLARBEAM|VINE WHIP")), "TM26 for Venusaur?", true),
            }},
        }),
        obj({
            {"id", "C9_03_ROUTE22_ROUTE23"}, {"chapter", 9},
            {"title", "Rival on Route 22, the badge guards on Route 23"},
            {"steps", Json{
                //  Route22_EventScript_LateRivalTriggerMid (VAR_MAP_SCENE_ROUTE22 == 3).
                obj({{"trigger_var", obj({{"map", "MAP_ROUTE22"}, {"var", "VAR_MAP_SCENE_ROUTE22"}, {"value", 3}})}, {"label", "ToRoute22Rival"}}),
                battle("Rival (Route 22)", 40000),
                cutscene(3000, 60000, "Rival leaves"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_ROUTE22", 4}})}}),
                //  Heal after the rival (the save there means a failure later
                //  on does not mean fighting him again), and save on Route 23
                //  below: a failure in Victory Road then starts again at its
                //  door, not at the rival.
                heal(PC("VIRIDIAN"), "Route22RivalToViridianPC"),
                //  Route22_NorthEntrance_EventScript_BoulderBadgeGuardTrigger and the
                //  Route 23 guards: each one bumps VAR_MAP_SCENE_ROUTE23.
                obj({{"trigger_var", obj({{"map", "MAP_ROUTE22_NORTH_ENTRANCE"}, {"var", "VAR_MAP_SCENE_ROUTE23"}, {"value", 0}})}, {"label", "BoulderBadgeGuard"}}),
                cutscene(3000, 30000, "Boulder Badge"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_ROUTE23", 1}})}}),
            } + guards + L(save())},
        }),
        obj({
            {"id", "C9_04_VICTORY_ROAD"}, {"chapter", 9},
            {"title", "Victory Road: boulders onto the switches, to Indigo Plateau"},
            {"state", obj({
                //  Route23_OnTransition resets the Victory Road puzzles.
                {"flags", {"FLAG_HIDE_VICTORY_ROAD_2F_BOULDER"}},
                {"clear_flags", {"FLAG_HIDE_VICTORY_ROAD_3F_BOULDER"}},
                {"vars", obj({{"VAR_MAP_SCENE_VICTORY_ROAD_1F", 0}, {"VAR_MAP_SCENE_VICTORY_ROAD_2F_BOULDER1", 0},
                              {"VAR_MAP_SCENE_VICTORY_ROAD_2F_BOULDER2", 0}, {"VAR_MAP_SCENE_VICTORY_ROAD_3F", 0}})},
            })},
            {"steps", {
                go("MAP_VICTORY_ROAD_1F", {{11, 19}}, "ToVictoryRoad"),
                //  VictoryRoad_1F_EventScript_FloorSwitch opens the rock barrier.
                obj({{"boulder", obj({{"target", {20, 16}}})}, {"label", "VR1F_Boulder"}}),
                setst({{"vars", obj({{"VAR_MAP_SCENE_VICTORY_ROAD_1F", 100}})},
                       {"script_tiles", {{"MAP_VICTORY_ROAD_1F", "VictoryRoad_1F_EventScript_FloorSwitch"}}}}),
                go("MAP_VICTORY_ROAD_2F", {{1, 10}, {2, 9}, {1, 8}}, "VR1FTo2F"),
                obj({{"boulder", obj({{"target", {2, 19}}})}, {"label", "VR2F_Boulder1"}}),
                setst({{"vars", obj({{"VAR_MAP_SCENE_VICTORY_ROAD_2F_BOULDER1", 100}})},
                       {"script_tiles", {{"MAP_VICTORY_ROAD_2F", "VictoryRoad_2F_EventScript_FloorSwitch1"}}}}),
                go("MAP_VICTORY_ROAD_3F", {{5, 3}, {6, 2}, {4, 2}}, "VR2FTo3F"),
                obj({{"boulder", obj({{"target", {7, 7}}})}, {"label", "VR3F_Boulder"}}),
                setst({{"vars", obj({{"VAR_MAP_SCENE_VICTORY_ROAD_3F", 100}})},
                       {"script_tiles", {{"MAP_VICTORY_ROAD_3F", "VictoryRoad_3F_EventScript_FloorSwitch"}}}}),
                //  A boulder dropped through the hole at (34,18) appears on 2F
                //  (GetBoulderRevealFlagByLocalIdAndMap: FLAG_HIDE_VICTORY_ROAD_2F_BOULDER).
                obj({{"boulder", obj({{"target", {34, 18}}, {"hole", true}})}, {"label", "VR3F_Hole"}}),
                setst({{"clear_flags", {"FLAG_HIDE_VICTORY_ROAD_2F_BOULDER"}}, {"flags", {"FLAG_HIDE_VICTORY_ROAD_3F_BOULDER"}}}),
                go("MAP_VICTORY_ROAD_2F", {{32, 19}, {31, 19}, {34, 20}, {35, 19}}, "VR3FTo2FBoulder"),
                obj({{"boulder", obj({{"target", {14, 19}}})}, {"label", "VR2F_Boulder2"}}),
                setst({{"vars", obj({{"VAR_MAP_SCENE_VICTORY_ROAD_2F_BOULDER2", 100}})},
                       {"script_tiles", {{"MAP_VICTORY_ROAD_2F", "VictoryRoad_2F_EventScript_FloorSwitch2"}}}}),
                heal(PC("INDIGO"), "VictoryRoadToIndigoPC"),
                save(),
                //  Hidden on Route 23, for the lead's PP after Bruno. Venusaur
                //  needs it in the whole story too: RAZOR LEAF was used up at
                //  Lance, and CUT does little to his Dragonite.
                short_story(
                    {"SQUIRTLE", "CHARMANDER"},
                    candy("MAP_ROUTE23", {9, 8}, "FLAG_HIDDEN_ITEM_ROUTE23_MAX_ELIXIR", "Pick up item: Max Elixir (Route 23)")
                        + L(heal(PC("INDIGO"), "Route23ToIndigoPC")),
                    "Max Elixir for the Elite Four?"
                ),
                only(
                    {"BULBASAUR"},
                    candy("MAP_ROUTE23", {9, 8}, "FLAG_HIDDEN_ITEM_ROUTE23_MAX_ELIXIR", "Pick up item: Max Elixir (Route 23)")
                        + L(heal(PC("INDIGO"), "Route23ToIndigoPC"), save())
                ),
            }},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 10
//  Training, items, Elite Four, Champion, Hall of Fame.
//  In league_room_steps() the lead gets the MAX ELIXIR after Bruno (short_pp).
struct LeagueRoom{
    const char* room;
    const char* name;
    const char* flag;
    int entry_x;
    int entry_y;
    const char* door_label;
};
static const LeagueRoom LEAGUE_ROOMS[] = {
    {"MAP_POKEMON_LEAGUE_LORELEIS_ROOM", "Lorelei", "FLAG_DEFEATED_LORELEI", 6, 7, "PokemonLeague_EventScript_SetDoorOpen"},
    {"MAP_POKEMON_LEAGUE_BRUNOS_ROOM", "Bruno", "FLAG_DEFEATED_BRUNO", 6, 7, "PokemonLeague_EventScript_SetDoorOpen"},
    {"MAP_POKEMON_LEAGUE_AGATHAS_ROOM", "Agatha", "FLAG_DEFEATED_AGATHA", 6, 7, "PokemonLeague_EventScript_SetDoorOpen"},
    {"MAP_POKEMON_LEAGUE_LANCES_ROOM", "Lance", "FLAG_DEFEATED_LANCE", 6, 10, "PokemonLeague_EventScript_SetDoorOpenLance"},
};

//  again: the League again for prize money. Between its rooms the
//  healing items are used sparingly (a REVIVE for who is down, a potion
//  only for who is low), before the Champion less so.
Json league_room_steps(bool again){
    Json out = Json::array();
    int i = 0;
    for (const LeagueRoom& r : LEAGUE_ROOMS){
        const std::string name = r.name;
        const bool lance = name == "Lance";
        //  Arriving starts PokemonLeague_*Room_EventScript_EnterRoom (walk in,
        //  the entrance closes behind us).
        out.push_back(go(r.room, lance ? L(Json{23, 13}) : L(Json{6, 12}), "To" + name));
        out.push_back(cutscene(2500, 30000, fmt("Enter %s's room", r.name)));
        out.push_back(setst({{"vars", obj({{"VAR_MAP_SCENE_POKEMON_LEAGUE", i + 1}})}}));
        out.push_back(pos(r.room, r.entry_x, r.entry_y, lance ? "left" : "up"));
        //  LEAGUE_LEADER_XY
        out.push_back(talk(r.room, {.xy = lance ? Json{6, 8} : Json{6, 5}, .mode = "battle", .label = name}));
        out.push_back(cutscene(3000, 60000, fmt("%s: the door opens", r.name)));
        out.push_back(setst({{"flags", {r.flag}}, {"script_tiles", {{r.room, "@" + std::string(r.door_label)}}}}));
        Json mode = !again ? Json(true) : lance ? Json("league_again_last") : Json("league_again");
        Json healing = obj({{"heal_items", mode}, {"label", "Heal with items after " + name}});
        if (!again && name == "Bruno"){
            healing["short_pp"] = true;
        }
        out.push_back(healing);
        out.push_back(save());
        i++;
    }
    return out;
}

Json CHAPTER10(){
    return {
        obj({
            {"id", "C10_01_GRIND_LEAGUE"}, {"chapter", 10},
            {"title", "Train in Victory Road for the Elite Four"},
            //  Every walk to the training spot crosses Route 23, whose
            //  Route23_OnTransition resets the Victory Road puzzles: the rock
            //  barriers are back (VictoryRoad_*F_OnLoad), and the boulder that
            //  fell to 2F is gone again. (The barrier at 2F (33, 17) stood in the
            //  route to the grass.)
            {"state", obj({
                {"flags", {"FLAG_HIDE_VICTORY_ROAD_2F_BOULDER"}},
                {"clear_flags", {"FLAG_HIDE_VICTORY_ROAD_3F_BOULDER"}},
                {"vars", obj({{"VAR_MAP_SCENE_VICTORY_ROAD_1F", 0}, {"VAR_MAP_SCENE_VICTORY_ROAD_2F_BOULDER1", 0},
                              {"VAR_MAP_SCENE_VICTORY_ROAD_2F_BOULDER2", 0}, {"VAR_MAP_SCENE_VICTORY_ROAD_3F", 0}})},
                {"script_tiles", {
                    {"MAP_VICTORY_ROAD_1F", "VictoryRoad_1F_EventScript_SetRockBarrier"},
                    {"MAP_VICTORY_ROAD_2F", "VictoryRoad_2F_EventScript_SetRockBarrier1"},
                    {"MAP_VICTORY_ROAD_2F", "VictoryRoad_2F_EventScript_SetRockBarrier2"},
                    {"MAP_VICTORY_ROAD_3F", "VictoryRoad_3F_EventScript_SetRockBarrier"},
                }},
            })},
            //  Near the way out to Route 23: the barriers shut the rest of 2F off.
            {"steps", grind_all("LEAGUE", "MAP_VICTORY_ROAD_2F", rect(39, 10, 46, 11), PC("INDIGO"), "GrindVictoryRoad", 5, true)
                      + L(save())},
        }),
        obj({
            {"id", "C10_02_ITEMS"}, {"chapter", 10},
            {"title", "Buy Full Restores, Revives and Ultra Balls"},
            //  Between the rooms everyone who fought gets a Full Restore (and a
            //  Revive first if they fainted).
            //  (team-sim --gauntlet, the League won at the first try with 15
            //  FULL RESTOREs and 8 REVIVEs, 20 and 4: Squirtle 87 and 97 times
            //  in 100, Bulbasaur 84 and 88, Charmander 100. More than 4
            //  REVIVEs change nothing.) Only what is missing: what is left
            //  after a lost try counts.
            {"steps", buy("MAP_INDIGO_PLATEAU_POKEMON_CENTER_1F", {0, 7}, 2, 20, "BuyFullRestore", {.kind = "restore", .up_to = true})
                      + buy("MAP_INDIGO_PLATEAU_POKEMON_CENTER_1F", {0, 7}, 4, 4, "BuyRevive", {.kind = "revive", .up_to = true})
                      //  Ultra Balls for a shiny, but 45000 stays: 15 FULL
                      //  RESTOREs for a second try. After a lost one the
                      //  training brings no money (12 December 2026: 20422 was
                      //  left, 6 of the 15, then 4 each time; the League was won
                      //  at the 5th try, a day later).
                      + buy("MAP_INDIGO_PLATEAU_POKEMON_CENTER_1F", {0, 7}, 0, 5, "BuyUltraBalls", {.keep = 45000})
                      + Json{heal(PC("INDIGO"), "ShopToIndigoNurse"), save(),
                             //  Giovanni's TM26 for Venusaur, when it does not
                             //  have it yet (the short story teaches it in
                             //  chapter 9). Here and not in chapter 9: SOLARBEAM
                             //  is learned at level 65, in the training before
                             //  this, and would take RAZOR LEAF's place (58 in
                             //  100). In place of SOLARBEAM: the other two are
                             //  RAZOR LEAF and SWEET SCENT, which "Keep Sweet
                             //  Scent" keeps; without that option in place of
                             //  VINE WHIP. After the last save, so no other step
                             //  gets another number.
                             //  (team-sim --gauntlet, level 70, Battle Style
                             //  Shift, the MAX ELIXIR after Bruno: 88 with
                             //  SOLARBEAM and SWEET SCENT, 95 with EARTHQUAKE for
                             //  SOLARBEAM, 96 for SWEET SCENT.)
                             only({"BULBASAUR"}, L(teach_tm(1, "EARTHQUAKE|SWEET SCENT|VINE WHIP|SOLARBEAM"), save()))}},
        }),
        obj({
            {"id", "C10_03_ELITE_FOUR"}, {"chapter", 10},
            {"title", "Elite Four: Lorelei, Bruno, Agatha, Lance"},
            {"steps", L(team()) + league_room_steps(false)},
        }),
        obj({
            {"id", "C10_04_CHAMPION"}, {"chapter", 10},
            {"title", "Champion: the rival, Hall of Fame"},
            {"steps", {
                team(),
                //  PokemonLeague_ChampionsRoom_EventScript_EnterRoom does everything:
                //  walk in, rival battle, Oak, Hall of Fame.
                go("MAP_POKEMON_LEAGUE_CHAMPIONS_ROOM", {{6, 19}}, "ToChampion"),
                cutscene(6000, 60000, "Champion intro"),
                battle("Champion (rival)", 60000),
                //  Oak, the Hall of Fame (the game saves itself there: Continue
                //  starts in Pallet Town, HEAL_LOCATION_PALLET_TOWN), the credits,
                //  then the game resets to the title screen. A through it all,
                //  then load that save.
                obj({{"hall_of_fame", 600000}, {"label", "Oak, Hall of Fame, credits"}}),
            }},
        }),
    };
}


//  A legendary Pokemon after the Hall of Fame: see story_spec.py legendary()
//  for the whole story of each option.
Json legendary(const std::string& map_id, const Json& xy, const Json& flags, const std::string& label, const LegOpt& o){
    Json start;
    if (!o.start.is_null()){
        start = o.start;
    }else if (o.trigger.truthy()){
        start = L(go(map_id, L(o.trigger), label + "_Trigger", {.trigger = true}));
    }else if (o.no_text){
        start = L(talk(map_id, {.xy = xy, .mode = "plain", .label = label}), press("A", 1, 2500, label + "_A"));
    }else{
        start = L(talk(map_id, {.xy = xy, .mode = "talk", .label = label}));
    }
    Json out = start + L(
        obj({{"battle", 60000}, {"label", label}, {"legendary", true}, {"weaken", o.weaken}, {"later", o.later}}),
        setst({{"flags", flags}}),
        save()
    );
    if (o.heal){
        out.push_back(heal_after_legendary(label));
    }
    return out;
}

Json heal_after_legendary(const std::string& label){
    return obj({{"heal_items", "after_legendary"}, {"label", "Heal with items after " + label}});
}


//  Seafoam Islands: the holes. A boulder pushed into one falls to the floor
//  below; the player is kept off them (the floor below has currents: falling
//  on B3F rides the current to B4F, SeafoamIslands_B3F_EventScript_EnterByFalling).
Json SEAFOAM_HOLES_TILES(){
    struct Holes{ const char* map; int x0, y0, x1, y1; };
    static const Holes HOLES[] = {
        {"MAP_SEAFOAM_ISLANDS_1F", 21, 8, 30, 8},
        {"MAP_SEAFOAM_ISLANDS_B1F", 23, 8, 28, 8},
        {"MAP_SEAFOAM_ISLANDS_B2F", 24, 8, 27, 8},
        {"MAP_SEAFOAM_ISLANDS_B3F", 6, 18, 9, 18},
    };
    Json out = Json::object();
    for (const Holes& h : HOLES){
        out[h.map] = obj({
            {fmt("%d,%d", h.x0, h.y0), obj({{"collision", 1}})},
            {fmt("%d,%d", h.x1, h.y1), obj({{"collision", 1}})},
        });
    }
    return out;
}


//  The Seafoam Islands, from outside to Articuno and its catch: two boulders
//  stop the current on B4F.
Json seafoam_articuno(){
    return Json{
        //  B3F: boulders 3 and 5 into the holes. Each comes down on B4F in
        //  front of the current there (the flag in its trainer_type field,
        //  HandleBoulderFallThroughHole). Boulders 4 and 6 only stand in the way.
        go("MAP_SEAFOAM_ISLANDS_B3F", {{8, 17}}, "ToSeafoamB3F"),
        obj({{"boulder", obj({{"target", {6, 18}}, {"hole", true}, {"from", {6, 17}}})}, {"label", "SeafoamB3F_Boulder3"}}),
        setst({{"flags", {"FLAG_HIDE_SEAFOAM_B3F_BOULDER_3"}}, {"clear_flags", {"FLAG_HIDE_SEAFOAM_B4F_BOULDER_1"}}}),
        obj({{"boulder", obj({{"target", {9, 18}}, {"hole", true}, {"from", {12, 16}}})}, {"label", "SeafoamB3F_Boulder5"}}),
        setst({{"flags", {"FLAG_HIDE_SEAFOAM_B3F_BOULDER_5"}}, {"clear_flags", {"FLAG_HIDE_SEAFOAM_B4F_BOULDER_2"}}}),
        //  SeafoamIslands_B4F_OnTransition: two boulders there, the current
        //  stops (setmaplayoutindex LAYOUT_SEAFOAM_ISLANDS_B4F_CURRENT_STOPPED).
        setst({{"flags", {"FLAG_STOPPED_SEAFOAM_B4F_CURRENT"}},
               {"layouts", obj({{"MAP_SEAFOAM_ISLANDS_B4F", "LAYOUT_SEAFOAM_ISLANDS_B4F_CURRENT_STOPPED"}})}}),
        talk("MAP_SEAFOAM_ISLANDS_B4F", {.xy = {22, 19}, .mode = "talk", .label = "SeafoamUltraBall"}),
        setst({{"flags", {"FLAG_HIDE_SEAFOAM_ISLANDS_B4F_ULTRA_BALL"}}}),
        go("MAP_SEAFOAM_ISLANDS_B4F", {{9, 3}}, "ToArticuno"),
        save(),
    } + legendary("MAP_SEAFOAM_ISLANDS_B4F", {9, 2}, {"FLAG_FOUGHT_ARTICUNO", "FLAG_HIDE_ARTICUNO"}, "Articuno", {.weaken = true});
}


//  After the Hall of Fame: the legendary Pokemon. Zapdos and Articuno
//  (Seafoam Islands: boulders stop the current) are weakened, then Ultra
//  Balls; the Master Ball is kept for the roaming legendary (it flees at
//  once; it only starts roaming after the Sapphire is given to Celio, the end
//  of the Sevii Islands story). Moltres (Mt. Ember: the boat to the Sevii
//  Islands) comes in chapter 12; Mewtwo needs the whole Sevii Islands story
//  (chapter 19).
Json CHAPTER11(){
    return {
        obj({
            {"id", "C11_01_MASTER_BALL"}, {"chapter", 11},
            {"title", "After the Hall of Fame: the Master Ball from the Silph Co. president"},
            //  The game was loaded at the Hall of Fame save: Pallet Town, in front
            //  of the house. PalletTown_EventScript_OakRatingScene (ON_FRAME,
            //  VAR_MAP_SCENE_PALLET_TOWN_OAK == 2): Oak comes and talks.
            {"state", obj({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 2}})}})},
            {"steps", Json{
                pos("MAP_PALLET_TOWN", 6, 8, "down"),
                cutscene(3000, 90000, "Oak checks the Pokedex"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 3}})}}),
                //  A save from a build before Fly was in the story: HM02 now (the
                //  program skips this when the starter knows FLY), then back here.
                only(strings(FLY_VARIANTS), L(obj({
                    {"unless_fly", get_fly("PostgameRoute16House") + L(fly("HEAL_LOCATION_PALLET_TOWN", "BackToPallet"))},
                    {"label", "Knows FLY?"},
                }))),
                fly("HEAL_LOCATION_SAFFRON_CITY", "ToSaffron"),
                //  SilphCo_11F_EventScript_President: the Master Ball, any time after Giovanni.
                talk("MAP_SILPH_CO_11F", {.xy = {9, 9}, .mode = "talk", .label = "SilphPresident"}),
                cutscene(1000, 30000, "Master Ball"),
                setst({{"flags", {"FLAG_GOT_MASTER_BALL_FROM_SILPH"}}}),
                //  An ESCAPE ROPE: out of the Seafoam Islands after Articuno.
            } + ropes("MAP_SAFFRON_CITY_MART", 1) + Json{
                heal(PC("SAFFRON"), "SilphToSaffronPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C11_02_ZAPDOS"}, {"chapter", 11},
            {"title", "Zapdos in the Power Plant (Ultra Balls; the Master Ball is kept for the roaming legendary)"},
            {"steps",
                //  Ultra Balls in Fuchsia City, as many as the money allows
                //  (quantity 0): for Zapdos, what is left for Articuno. Without
                //  the money for the healing items of the League in chapter 13:
                //  with 60 balls for all of it, Charmander had two MAX POTIONs
                //  there and Squirtle none, and a try with fewer balls costs
                //  little (the save in front of the bird brings them back).
                L(heal(PC("FUCHSIA"), "SaffronToFuchsiaPC"))
                //  MAX REPELs first: the Power Plant, the Seafoam Islands.
                + max_repels("MAP_FUCHSIA_CITY_MART", 2) + buy("MAP_FUCHSIA_CITY_MART", {2, 3}, 0, 0, "BuyUltraBalls", {.keep = LEAGUE_MONEY})
                + L(heal(PC("ROUTE10"), "FuchsiaToRoute10PC"), save())
                //  Caught before the Elite Four (C7_06): this walk only. One
                //  step more, after a save: a save from before still fits.
                + L(obj({{"unless_owned", obj({{"species", "zapdos"}, {"count", 1}, {"steps",
                    legendary("MAP_POWER_PLANT", {5, 11}, {"FLAG_FOUGHT_ZAPDOS", "FLAG_HIDE_ZAPDOS"}, "Zapdos", {.weaken = true})
                    + L(heal(PC("ROUTE10"), "PowerPlantToRoute10PC"), save())
                }})}, {"label", "Zapdos in the table?"}}))
            },
        }),
        obj({
            {"id", "C11_03_ARTICUNO"}, {"chapter", 11},
            {"title", "Articuno in the Seafoam Islands: two boulders stop the current on B4F (Ultra Balls)"},
            //  Route20_OnTransition puts every boulder back while the currents are
            //  not stopped: as at the start of the game.
            {"state", obj({{"tiles", SEAFOAM_HOLES_TILES()}})},
            {"steps", Json{
                //  Fuchsia City: Route 19 and 20 by Surf to the east entrance. The
                //  Ultra Balls were bought before Zapdos.
                heal(PC("FUCHSIA"), "Route10ToFuchsiaPC"),
                save(),
            } + L(obj({{"unless_owned", obj({{"species", "articuno"}, {"count", 1}, {"steps",
                    seafoam_articuno() + L(heal(PC("FUCHSIA"), "SeafoamToFuchsiaPC"), save())
                }})}, {"label", "Articuno in the table?"}}))},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 12
//  The Sevii Islands with Bill (the first time: Islands 1-3).

//  The Seagallop from a Sevii harbor: the sailor (8,6), the destination
//  menu (option: its row), the ferry, then the harbor it arrives at (8,5).
Json ferry(const std::string& harbor_map, int option, const std::string& dest_harbor, const std::string& label){
    Json steps = L(talk(harbor_map, {.xy = {8, 6}, .mode = "plain", .label = label}),
                   press("A", 1, 2500, label + "_Talk"));
    if (option){
        steps.push_back(press("DOWN", option, 500, label + "_Menu"));
    }
    return steps + L(press("A", 1, 1500, label + "_Pick"),
                     cutscene(8000, 90000, "Ferry"),
                     pos(dest_harbor, 8, 5));
}

//  HM06 Rock Smash: Lapras learns it in place of HYDRO PUMP (Surf hits as
//  Water already); Charizard keeps its moves. HMs in the TM Case: 01, (02),
//  03, 04, 06.
static int ROCK_SMASH_RANK(const std::string& v){
    return 4 + (can_fly(v) ? 1 : 0);
}

Json CHAPTER12(){
    Json not_fly = Json::array();
    for (const std::string& v : STARTERS){
        if (!can_fly(v)){
            not_fly.push_back(v);
        }
    }
    return {
        obj({
            {"id", "C12_01_ONE_ISLAND"}, {"chapter", 12},
            {"title", "With Bill to One Island: Celio, the Tri-Pass"},
            {"steps", {
                fly("HEAL_LOCATION_CINNABAR_ISLAND", "ToCinnabar"),
                //  CinnabarIsland_PokemonCenter_1F_EventScript_Bill: YES. Then one
                //  scene after the other: out to the harbor, the boat, the ferry,
                //  One Island (setworldmapflag FLAG_WORLD_MAP_ONE_ISLAND), Bill
                //  walks to the Pokemon Center, Celio (MeetCelioScene): the
                //  Meteorite, the Tri-Pass. The player stands at (14,7) then.
                talk("MAP_CINNABAR_ISLAND_POKEMON_CENTER_1F", {.xy = {11, 5}, .mode = "yes", .label = "BillSevii"}),
                cutscene(150000, 480000, "With Bill to One Island, Celio"),
                setst({{"flags", {"FLAG_HIDE_CINNABAR_POKECENTER_BILL", "FLAG_HIDE_CINNABAR_BILL", "FLAG_HIDE_CINNABAR_SEAGALLOP",
                                  "FLAG_HIDE_ONE_ISLAND_BILL", "FLAG_SYS_SEVII_MAP_123", "FLAG_SYS_PC_STORAGE_DISABLED",
                                  "FLAG_WORLD_MAP_ONE_ISLAND"}},
                       {"vars", obj({{"VAR_MAP_SCENE_CINNABAR_ISLAND_2", 2}, {"VAR_MAP_SCENE_CINNABAR_ISLAND", 2},
                                     {"VAR_MAP_SCENE_ONE_ISLAND_HARBOR", 3}, {"VAR_MAP_SCENE_ONE_ISLAND_POKEMON_CENTER_1F", 1}})}}),
                pos("MAP_ONE_ISLAND_POKEMON_CENTER_1F", 14, 7, "up"),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "OneIslandNurse"),
                save(),
            }},
        }),
        obj({
            {"id", "C12_02_ROCK_SMASH"}, {"chapter", 12},
            {"title", "Kindle Road to the Ember Spa: HM06 Rock Smash for Lapras"},
            {"steps", Json{
                talk("MAP_ONE_ISLAND_KINDLE_ROAD_EMBER_SPA", {.xy = {10, 5}, .mode = "talk", .label = "RockSmashMan"}),
                cutscene(1500, 30000, "HM06"),
                setst({{"flags", {"FLAG_GOT_HM06"}}}),
            } + each(STARTERS, [](const std::string& v){
                return only(L(v), L(obj({
                    {"teach", obj({{"hm_rank", ROCK_SMASH_RANK(v)}, {"party_slot", LAPRAS_SLOT(v)},
                                   {"move", "ROCK SMASH|HYDRO PUMP"}, {"forget", -1}})},
                    {"label", "Teach ROCK SMASH"},
                })));
            }) + L(
                setst({{"abilities", obj({{"rock_smash", true}})}}),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "SpaToOneIslandPC"),
                save()
            )},
        }),
        obj({
            {"id", "C12_03_TWO_ISLAND"}, {"chapter", 12},
            {"title", "Two Island: Lostelle is missing"},
            {"steps", ferry("MAP_ONE_ISLAND_HARBOR", 0, "MAP_TWO_ISLAND_HARBOR", "FerryToTwoIsland") + Json{
                //  TwoIsland_JoyfulGameCorner_EventScript_HelpFindLostelleScene
                //  (on entering): Lostelle's daddy, a biker. The player ends
                //  next to the door at (4,8), the daddy at (6,8).
                go("MAP_TWO_ISLAND_JOYFUL_GAME_CORNER", {{5, 8}}, "ToJoyfulGameCorner"),
                cutscene(5000, 120000, "Lostelle is missing"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_TWO_ISLAND_JOYFUL_GAME_CORNER", 1}, {"VAR_MAP_SCENE_THREE_ISLAND", 2}})},
                       {"clear_flags", {"FLAG_HIDE_THREE_ISLAND_LONE_BIKER"}},
                       {"objects", obj({{"MAP_TWO_ISLAND_JOYFUL_GAME_CORNER",
                                         obj({{"LOCALID_JOYFUL_GAME_CORNER_DADDY", obj({{"x", 6}, {"y", 8}})}})}})}}),
                pos("MAP_TWO_ISLAND_JOYFUL_GAME_CORNER", 4, 8, "right"),
                heal("MAP_TWO_ISLAND_POKEMON_CENTER_1F", "GameCornerToTwoIslandPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C12_04_THREE_ISLAND"}, {"chapter", 12},
            {"title", "Three Island: the bikers, Ultra Balls"},
            {"steps", ferry("MAP_TWO_ISLAND_HARBOR", 1, "MAP_THREE_ISLAND_HARBOR", "FerryToThreeIsland") + Json{
                //  ThreeIsland_EventScript_BikerBossIntroTrigger (row 27), then
                //  ThreeIsland_EventScript_BattleBikersScene (row 26): YES, three
                //  bikers and Cue Ball Paxton one after the other.
                go("MAP_THREE_ISLAND", {{9, 27}}, "BikerBossIntro", {.trigger = true}),
                cutscene(3000, 120000, "Paxton and the islanders"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_THREE_ISLAND", 3}})}}),
                pos("MAP_THREE_ISLAND", 9, 27, "up"),
                //  Healed and saved before the bikers: a NO to "You wanna make
                //  something of it" (ThreeIsland_EventScript_LeaveBikersAlone)
                //  steps the player back and the bikers stay. The scene then
                //  fails (no battle) and goes again from this save.
                heal("MAP_THREE_ISLAND_POKEMON_CENTER_1F", "ToThreeIslandPC"),
                save(),
                go("MAP_THREE_ISLAND", {{9, 26}}, "BattleBikers", {.trigger = true}),
                cutscene(3000, 600000, "The bikers", {.answer = "yes", .battles = 1}),
                setst({{"vars", obj({{"VAR_MAP_SCENE_THREE_ISLAND", 4}})},
                       {"flags", {"FLAG_HIDE_THREE_ISLAND_BIKERS", "FLAG_HIDE_THREE_ISLAND_LONE_BIKER"}}}),
                pos("MAP_THREE_ISLAND", 9, 26, "up"),
                heal("MAP_THREE_ISLAND_POKEMON_CENTER_1F", "BikersToThreeIslandPC"),
                //  Ultra Balls here only for the starters whose story ends after
                //  this chapter; Moltres with Charmander waits for chapter 13.
            } + max_repels("MAP_THREE_ISLAND_MART", 2) + L(
                only(not_fly, buy("MAP_THREE_ISLAND_MART", {2, 3}, 0, 11, "BuyUltraBalls")),
                heal("MAP_THREE_ISLAND_POKEMON_CENTER_1F", "MartToThreeIslandPC"),
                save()
            )},
        }),
        obj({
            {"id", "C12_05_LOSTELLE"}, {"chapter", 12},
            {"title", "Bond Bridge, Berry Forest: Lostelle; the Meteorite"},
            {"steps", {
                //  ThreeIsland_BerryForest_EventScript_Lostelle: a wild Hypno
                //  (run), then everyone is back in the Joyful Game Corner
                //  (6,6), facing up (OnWarp), Lostelle and her daddy talk.
                talk("MAP_THREE_ISLAND_BERRY_FOREST", {.xy = {4, 8}, .mode = "talk", .label = "Lostelle"}),
                battle("Hypno", 30000, true),
                cutscene(3000, 120000, "Lostelle found"),
                setst({{"flags", {"FLAG_RESCUED_LOSTELLE", "FLAG_HIDE_LOSTELLE_IN_BERRY_FOREST"}},
                       {"clear_flags", {"FLAG_HIDE_TWO_ISLAND_GAME_CORNER_LOSTELLE"}},
                       {"vars", obj({{"VAR_MAP_SCENE_TWO_ISLAND_JOYFUL_GAME_CORNER", 3}})}}),
                pos("MAP_TWO_ISLAND_JOYFUL_GAME_CORNER", 6, 6, "up"),
                //  TwoIsland_JoyfulGameCorner_EventScript_GiveDaddyMeteorite.
                talk("MAP_TWO_ISLAND_JOYFUL_GAME_CORNER", {.xy = {5, 5}, .mode = "talk", .label = "LostellesDaddy"}),
                cutscene(1500, 60000, "The Meteorite, a Moon Stone"),
                setst({{"flags", {"FLAG_GOT_MOON_STONE_FROM_JOYFUL_GAME_CORNER"}},
                       {"vars", obj({{"VAR_MAP_SCENE_ONE_ISLAND_POKEMON_CENTER_1F", 2}})}}),
                heal("MAP_TWO_ISLAND_POKEMON_CENTER_1F", "GameCornerToTwoIslandPC2"),
                save(),
            }},
        }),
        obj({
            {"id", "C12_06_MOLTRES"}, {"chapter", 12},
            {"title", "Mt. Ember: Moltres at the summit (weakened, Ultra Balls)"},
            {"steps", ferry("MAP_TWO_ISLAND_HARBOR", 0, "MAP_ONE_ISLAND_HARBOR", "FerryToOneIsland") + Json{
                //  Mt. Ember: boulders (Strength) and rocks (Rock Smash) on the way
                //  to the Summit Path (14,24); at the summit four boulders before
                //  Moltres (9,6).
                go("MAP_MT_EMBER_EXTERIOR", {{28, 47}}, "ToMtEmber"),
                obj({{"boulder", obj({{"open_to", {{14, 25}}}})}, {"label", "MtEmberBoulders"}}),
                go("MAP_MT_EMBER_SUMMIT", {{9, 14}}, "ToMtEmberSummit"),
                obj({{"boulder", obj({{"open_to", {{9, 7}, {8, 6}, {10, 6}}}})}, {"label", "SummitBoulders"}}),
                go("MAP_MT_EMBER_SUMMIT", {{9, 7}}, "ToMoltres"),
                save(),
                //  With Charmander the story comes back for it (chapter 13)
                //  when the bag has too few balls; with the others it ends
                //  after this chapter.
            } + each(STARTERS, [](const std::string& v){
                return only(L(v), legendary("MAP_MT_EMBER_SUMMIT", {9, 6}, {"FLAG_FOUGHT_MOLTRES", "FLAG_HIDE_MOLTRES"}, "Moltres",
                                            {.weaken = true, .heal = false, .later = can_fly(v)}));
            }) + L(
                //  Caught (and saved): loaded again, so Strength is off whether
                //  it took one try or several. The boulders stay where they were
                //  pushed on the way up (loading a save keeps them there): the
                //  way down is through them again.
                obj({{"reload", true}, {"label", "Reload after Moltres"}}),
                heal_after_legendary("Moltres"),
                obj({{"boulder", obj({{"open_to", {{9, 14}}}})}, {"label", "SummitBouldersBack"}}),
                //  Mt. Ember loads again on the way down: its boulders are back.
                setst({{"reset_objects", {"MAP_MT_EMBER_EXTERIOR"}}}),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "SummitToOneIslandPC"),
                save()
            )},
        }),
        obj({
            {"id", "C12_07_BACK_TO_KANTO"}, {"chapter", 12},
            {"title", "Back to Kanto with Bill"},
            {"steps", {
                //  OneIsland_PokemonCenter_1F_EventScript_LeaveOneIslandScene
                //  (x 12, VAR 2): Bill and Celio, the ferry to Cinnabar, then
                //  CinnabarIsland_EventScript_ReturnFromSeviiIslands. The ferry
                //  lands at (21,7) (sSeag).
                go("MAP_ONE_ISLAND_POKEMON_CENTER_1F", {{12, 8}}, "BillLeaves", {.trigger = true}),
                cutscene(60000, 300000, "Back to Kanto"),
                setst({{"flags", {"FLAG_HIDE_ONE_ISLAND_POKECENTER_BILL", "FLAG_HIDE_TWO_ISLAND_GAME_CORNER_LOSTELLE"}},
                       {"clear_flags", {"FLAG_HIDE_LOSTELLE_IN_HER_HOME", "FLAG_SYS_PC_STORAGE_DISABLED"}},
                       {"vars", obj({{"VAR_MAP_SCENE_ONE_ISLAND_POKEMON_CENTER_1F", 3}, {"VAR_MAP_SCENE_CINNABAR_ISLAND", 4}})}}),
                pos("MAP_CINNABAR_ISLAND", 21, 7),
                heal(PC("CINNABAR"), "HarborToCinnabarPC"),
                save(),
            }},
        }),
    };
}



}
}
}
