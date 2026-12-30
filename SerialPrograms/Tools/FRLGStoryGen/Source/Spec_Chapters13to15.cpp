/*  FRLG Story Generator: the story, chapters 13 to 15
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{


//  ---------------------------------------------------------------- chapter 13
//  The National POKeDEX: Oak gives it in Pallet Town after a Hall of Fame
//  (PalletTown_EventScript_OakRatingScene, VAR_MAP_SCENE_PALLET_TOWN_OAK 2)
//  once 60 Kanto species are caught (GetKantoPokedexCount) and One Island
//  was visited. Celio asks for the Ruby only then; with the Ruby and the
//  Sapphire in his Network Machine, the roaming legendary starts roaming
//  Kanto. The balls for some 50 species cost more than the story leaves:
//  the Elite Four three times more first, for the prize money (league_kit());
//  Oak's rating after each Hall of Fame says it is not 60 yet.

Json LEAGUE_FLAGS(){
    return {"FLAG_DEFEATED_LORELEI", "FLAG_DEFEATED_BRUNO", "FLAG_DEFEATED_AGATHA",
            "FLAG_DEFEATED_LANCE", "FLAG_DEFEATED_CHAMP"};
}

//  The healing items of a League run for prize money, from the Indigo
//  Plateau's Poke Mart: REVIVEs (1500) and MAX POTIONs (2500), four and
//  eight. Between the rooms they are used sparingly
//  (league_room_steps(again)); what is left goes into the battle with the
//  Champion, the last one. (Four and four, and none in that battle: the third
//  League was lost there 9 times in 10, with three or four MAX POTIONs still
//  in the bag. From those saves, simulated: 55 won in 100, 89 with them
//  used, 99 with four more.) Only what is missing is bought, as far as the
//  money goes, the REVIVEs first.
static const int LEAGUE_REVIVES = 4;
static const int LEAGUE_POTIONS = 8;

Json league_kit(){
    const std::string mart = "MAP_INDIGO_PLATEAU_POKEMON_CENTER_1F";
    return buy(mart, {0, 7}, 4, LEAGUE_REVIVES, "BuyRevives", {.kind = "revive", .up_to = true})
         + buy(mart, {0, 7}, 3, LEAGUE_POTIONS, "BuyMaxPotions", {.kind = "restore", .up_to = true});
}

//  The Elite Four and the Champion again (EventScript_ResetEliteFour at
//  each Hall of Fame), from the Indigo Plateau, then Oak's rating in Pallet
//  Town. The nurse first, then the Poke Mart's counter in the same room: a
//  loss the program leaves standing puts the player in front of that nurse,
//  and the run goes on from the step after her.
//  "titles": a title of its own for some starters ("title_for").
Json league_again(
    const std::string& prefix, int chapter, const std::string& why, const Json& first, const Json& titles
){
    Json seg = obj({
        {"id", prefix + "_ELITE_FOUR"}, {"chapter", chapter},
        {"title", "Elite Four again: Lorelei, Bruno, Agatha, Lance (" + why + ")"},
        {"state", obj({{"clear_flags", LEAGUE_FLAGS()}, {"vars", obj({{"VAR_MAP_SCENE_POKEMON_LEAGUE", 0}})}})},
        {"steps", first + L(heal(PC("INDIGO"), "ToIndigoPlateau")) + league_kit() + L(save(), team())
                  + league_room_steps(true)},
    });
    if (titles.truthy()){
        seg["title_for"] = titles;
    }
    return L(
        seg,
        obj({
            {"id", prefix + "_CHAMPION"}, {"chapter", chapter},
            {"title", "Champion again, Hall of Fame"},
            {"steps", {
                team(),
                go("MAP_POKEMON_LEAGUE_CHAMPIONS_ROOM", {{6, 19}}, "ToChampion"),
                cutscene(6000, 60000, "Champion intro"),
                battle("Champion (rival)", 60000),
                obj({{"hall_of_fame", 600000}, {"label", "Oak, Hall of Fame, credits"}}),
            }},
        })
    );
}

//  In front of the house after the Hall of Fame: Oak comes, looks at the
//  POKeDEX (OakRatingScene).
Json oak_rating(const std::string& label){
    return L(pos("MAP_PALLET_TOWN", 6, 8, "down"),
             cutscene(3000, 90000, label),
             setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 3}})}}));
}

//  The Seagallop from Vermilion: the ticket check by the pier (x 22-23,
//  y 33). "Ah, you have a TRI-PASS." first, A to the next page, then the
//  destinations. The cutscene's B on that menu is a cancel: the player
//  walks back up the pier (the first try of C14_10).
Json vermilion_ferry(int option, const std::string& dest_harbor, const std::string& label){
    Json steps = L(go("MAP_VERMILION_CITY", {{23, 33}}, label, {.trigger = true}),
                   wait(2500, label + "_Pass"),
                   press("A", 1, 2000, label + "_Menu"));
    if (option){
        steps.push_back(press("DOWN", option, 500, label + "_Down"));
    }
    return steps + L(press("A", 1, 1500, label + "_Pick"),
                     cutscene(8000, 90000, "Ferry"),
                     pos(dest_harbor, 8, 5));
}

//  Back to Vermilion from a Sevii harbor: Vermilion is the first of the
//  destinations now (EventScript_ChooseDest*VermilionAllowed). The ferry
//  lands by the pier (23, 32).
Json sevii_ferry_home(const std::string& harbor_map, const std::string& label){
    return L(talk(harbor_map, {.xy = {8, 6}, .mode = "plain", .label = label}),
             press("A", 1, 2500, label + "_Talk"),
             press("A", 1, 1500, label + "_Pick"),
             cutscene(8000, 90000, "Ferry"),
             pos("MAP_VERMILION_CITY", 23, 32));
}

//  Moltres, left on Mt. Ember in chapter 12 with too few balls in the bag
//  (legendary(later=True)): back for it with 21 GREAT BALLs from the
//  League's prize money. From Pallet Town (after Oak's rating) and back
//  there by FLY; the program skips all of it unless it left Moltres there.
static Json moltres_again(){
    return L(
        setst({{"clear_flags", {"FLAG_FOUGHT_MOLTRES", "FLAG_HIDE_MOLTRES"}},
               {"reset_objects", {"MAP_MT_EMBER_SUMMIT", "MAP_MT_EMBER_EXTERIOR"}}}),
        heal(PC("FUCHSIA"), "MoltresToFuchsiaPC")
        //  Fuchsia City: MAX REPELs for Mt. Ember, 21 GREAT BALLs (the second
        //  item of its list; one purchase: RIGHT twice).
    ) + max_repels("MAP_FUCHSIA_CITY_MART", 2) + buy("MAP_FUCHSIA_CITY_MART", {2, 3}, 1, 21, "BuyGreatBalls") + L(
        heal(PC("VERMILION"), "FuchsiaToVermilionPC"),
        save()
    ) + vermilion_ferry(0, "MAP_ONE_ISLAND_HARBOR", "FerryToOneIsland") + L(
        heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "HarborToOneIslandPC"),
        save(),
        go("MAP_MT_EMBER_EXTERIOR", {{28, 47}}, "ToMtEmber"),
        obj({{"boulder", obj({{"open_to", {{14, 25}}}})}, {"label", "MtEmberBoulders"}}),
        go("MAP_MT_EMBER_SUMMIT", {{9, 14}}, "ToMtEmberSummit"),
        obj({{"boulder", obj({{"open_to", {{9, 7}, {8, 6}, {10, 6}}}})}, {"label", "SummitBoulders"}}),
        go("MAP_MT_EMBER_SUMMIT", {{9, 7}}, "ToMoltres"),
        save()
    ) + legendary("MAP_MT_EMBER_SUMMIT", {9, 6}, {"FLAG_FOUGHT_MOLTRES", "FLAG_HIDE_MOLTRES"}, "Moltres",
                  {.weaken = true, .heal = false}) + L(
        obj({{"reload", true}, {"label", "Reload after Moltres"}}),
        heal_after_legendary("Moltres"),
        obj({{"boulder", obj({{"open_to", {{9, 14}}}})}, {"label", "SummitBouldersBack"}}),
        setst({{"reset_objects", {"MAP_MT_EMBER_EXTERIOR"}}}),
        heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "SummitToOneIslandPC"),
        save()
    ) + sevii_ferry_home("MAP_ONE_ISLAND_HARBOR", "MoltresFerryHome") + L(
        fly("HEAL_LOCATION_PALLET_TOWN", "MoltresBackToPallet")
    );
}

static Json oak_not_yet(const std::string& id){
    return obj({
        {"id", id}, {"chapter", 13},
        {"title", "Oak's POKeDEX rating (not 60 species yet)"},
        {"state", obj({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 2}})}})},
        {"steps", oak_rating("Oak: not 60 species yet") + L(save())},
    });
}

Json CHAPTER13(){
    //  Bulbasaur and Squirtle: FLY first (ZAPDOS learns it, get_fly_zapdos()),
    //  from the Pokemon Center of Cinnabar Island where chapter 12 ends, and
    //  back there. Skipped when ZAPDOS knows FLY already.
    Json first = arr();
    //  Their segment starts with HM02 in the Route 16 house: its title says
    //  so (a Twitch rescue there is told what the segment does; "Elite Four
    //  again" made Claude give up at once in the HM02 house, 14 December
    //  2026).
    Json titles = obj({});
    for (const std::string& v : STARTERS){
        if (!can_fly(v)){
            titles[v] = "HM02 from the Route 16 house, FLY for ZAPDOS, then the Elite Four again "
                        "(prize money for Poke Balls)";
            first.push_back(only(L(v), L(obj({
                {"unless_fly", get_fly_zapdos(v, "Route16House") + L(heal(PC("CINNABAR"), "FlyBackToCinnabarPC"))},
                {"label", "Knows FLY?"},
            }))));
        }
    }
    return league_again("C13_01", 13, "prize money for Poke Balls", first, titles) + L(
        oak_not_yet("C13_01_OAK"),
        obj({
            {"id", "C13_01_MOLTRES"}, {"chapter", 13},
            {"title", "Moltres, if it was left on Mt. Ember (Great Balls from the prize money)"},
            {"steps", L(obj({{"if_left", obj({{"labels", {"Moltres"}}, {"steps", moltres_again()}})}, {"label", "Moltres left?"}}),
                        save())},
        })
    ) + league_again("C13_02", 13, "more prize money") + L(
        oak_not_yet("C13_02_OAK")
    ) + league_again("C13_03", 13, "prize money once more") + L(
        oak_not_yet("C13_03_OAK")
    );
}


//  ---------------------------------------------------------------- chapter 14
//  Catching for the POKeDEX. Each place: back and forth on its grass (cave
//  floor), every species of its list not caught yet gets POKe BALLs, up to
//  20 a battle; the others are run from. A place is left once all are
//  caught, 25 battles in a row brought none, or its time is up.

//  Species the National POKeDEX needs (OakRatingScene): a DEX step catches
//  nothing once the game counts that many.
const int DEX_NEEDED = 60;

Json dex(const std::string& map_id, const Json& tiles, const Json& species, const std::string& label,
         int idle, int minutes, bool safari){
    return obj({
        {"dex", obj({{"map", map_id}, {"tiles", tiles}, {"species", species}, {"idle", idle},
                     {"minutes", minutes}, {"safari", safari}, {"enough", DEX_NEEDED}})},
        {"label", label},
    });
}

//  One Safari Game (500): SAFARI BALLs at every species of the list until
//  it is caught or flees, until the 30 balls or the 600 steps run out; then
//  the gate (both exits end at (4, 4)). With less than 500 the game itself
//  is a block the program skips ("joined").
//  catching: the step for the game itself (collect_safari).
Json safari_game(const std::string& area_map, const Json& tiles, const Json& species, const std::string& label,
                 const Json& catching){
    Json game = L(
        setst({{"vars", obj({{"VAR_MAP_SCENE_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", 2}})}}),
        pos("MAP_SAFARI_ZONE_CENTER", 26, 30, "up"),
        catching.truthy() ? catching : dex(area_map, tiles, species, label, 25, 30, true),
        cutscene(3000, 40000, "The Safari Game is over"),
        setst({{"vars", obj({{"VAR_MAP_SCENE_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", 0}})}}),
        pos("MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", 4, 4, "down")
    );
    return L(
        go("MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE", {{4, 3}}, label + "_Desk", {.trigger = true}),
        cutscene(4000, 90000, "Join the Safari Game", {.answer = "yes"}),
        obj({{"joined", obj({{"steps", game}})}, {"label", label + "_Joined"}})
    );
}

//  As many POKe BALLs as the money allows (99 at most). "keep": without the
//  money for the League's healing items (LEAGUE_MONEY), for the last purchases
//  before chapter 15. With Charmander, the game itself (30 December 2026), all
//  of it went to balls: 136 of them were left at the 60th species, there was
//  74 of money for the League, and that was lost. The program buys thirty all
//  the same (MART_BALLS_BEFORE_KEPT): without balls the story ends at C15_01.
Json poke_balls(const std::string& mart, const std::string& label, int keep){
    return buy(mart, {2, 3}, 0, 0, label, {.keep = keep});
}

Json WHOLE(){
    return rect(0, 0, 120, 120);
}

//  Route23_OnTransition resets the Victory Road puzzles (see C10_01).
Json VICTORY_ROAD_RESET(){
    return obj({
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
    });
}

//  [only([v], [{"unless_dex": {...}, "label": "Enough species?"}]) for v in STARTERS]
static Json unless_dex(const Json& steps){
    return each(STARTERS, [&](const std::string& v){
        return only(L(v), L(obj({
            {"unless_dex", obj({{"count", 64}, {"game_count", DEX_NEEDED}, {"owned", dex_owned(v)}, {"steps", steps}})},
            {"label", "Enough species?"},
        })));
    });
}

Json CHAPTER14(){
    return {
        obj({
            {"id", "C14_01_VIRIDIAN_FOREST"}, {"chapter", 14},
            {"title", "POKeDEX: Poke Balls in Viridian City, Viridian Forest"},
            //  81 POKe BALLs (one purchase: RIGHT eight times), not as many as
            //  the money allows: the ESCAPE ROPEs in Pewter City come first
            //  there.
            {"steps", L(heal(PC("VIRIDIAN"), "ToViridianPC")) + buy("MAP_VIRIDIAN_CITY_MART", {2, 3}, 0, 81, "BuyPokeBalls") + L(
                dex("MAP_VIRIDIAN_FOREST", rect(3, 55, 42, 61), {"caterpie", "weedle", "kakuna", "metapod", "pikachu"},
                    "DexViridianForest"),
                heal(PC("PEWTER"), "ForestToPewterPC"),
                save()
            )},
        }),
        obj({
            {"id", "C14_02_ROUTE3_MT_MOON"}, {"chapter", 14},
            {"title", "POKeDEX: more Poke Balls in Pewter City, Route 3, a Magikarp, Mt. Moon"},
            //  ESCAPE ROPEs first: out of Mt. Moon, the Pokemon Tower, the
            //  Seafoam Islands, Berry Forest and Ruby Path.
            {"steps", ropes("MAP_PEWTER_CITY_MART", 5) + poke_balls("MAP_PEWTER_CITY_MART", "BuyPokeBalls") + L(
                dex("MAP_ROUTE3", WHOLE(), {"spearow", "pidgey", "nidoran-m", "nidoran-f", "mankey", "jigglypuff"},
                    "DexRoute3"),
                heal(PC("ROUTE4"), "Route3ToMtMoonPC"),
                save(),
                //  Route4_PokemonCenter_1F_EventScript_MagikarpSalesman: YES
                //  (500), NO to the nickname.
                talk(PC("ROUTE4"), {.xy = {1, 3}, .mode = "yes", .label = "MagikarpSalesman"}),
                cutscene(2000, 30000, "Magikarp"),
                setst({{"flags", {"FLAG_BOUGHT_MAGIKARP"}}}),
                //  B2F: CLEFAIRY there 6% of the time (1F: 1%).
                dex("MAP_MT_MOON_B2F", WHOLE(), {"zubat", "geodude", "paras", "clefairy"}, "DexMtMoon"),
                heal(PC("ROUTE4"), "MtMoonToPC"),
                save()
            )},
        }),
        obj({
            {"id", "C14_03_POKEMON_TOWER"}, {"chapter", 14},
            {"title", "POKeDEX: Pokemon Tower"},
            {"steps", {
                heal(PC("LAVENDER"), "ToLavenderPC"),
                dex("MAP_POKEMON_TOWER_7F", WHOLE(), {"gastly", "haunter", "cubone"}, "DexPokemonTower"),
                heal(PC("LAVENDER"), "TowerToLavenderPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C14_04_POWER_PLANT"}, {"chapter", 14},
            {"title", "POKeDEX: Power Plant"},
            {"steps", {
                heal(PC("ROUTE10"), "ToRoute10PC"),
                dex("MAP_POWER_PLANT", WHOLE(), {"magnemite", "pikachu", "magneton"}, "DexPowerPlant"),
                heal(PC("ROUTE10"), "PowerPlantToRoute10PC"),
                save(),
            }},
        }),
        obj({
            {"id", "C14_05_SAFARI_ZONE"}, {"chapter", 14},
            {"title", "POKeDEX: two Safari Games (center, east)"},
            {"steps", L(heal(PC("FUCHSIA"), "ToFuchsiaPC"), save())
                + safari_game("MAP_SAFARI_ZONE_CENTER", WHOLE(),
                              {"rhyhorn", "nidoran-m", "nidoran-f", "exeggcute", "venonat", "nidorino", "nidorina",
                               "parasect", "scyther", "chansey", "pinsir"}, "DexSafariCenter")
                + L(heal(PC("FUCHSIA"), "SafariToFuchsiaPC"), save())
                + safari_game("MAP_SAFARI_ZONE_EAST", WHOLE(),
                              {"doduo", "paras", "nidoran-f", "nidoran-m", "exeggcute", "nidorino", "nidorina",
                               "parasect", "kangaskhan", "scyther", "pinsir"}, "DexSafariEast")
                + L(heal(PC("FUCHSIA"), "SafariToFuchsiaPC2"), save())},
        }),
        obj({
            {"id", "C14_06_SEAFOAM"}, {"chapter", 14},
            {"title", "POKeDEX: Seafoam Islands"},
            {"steps", {
                dex("MAP_SEAFOAM_ISLANDS_B3F", WHOLE(), {"seel", "psyduck", "golbat", "golduck", "dewgong", "zubat",
                                                         "slowpoke", "slowbro"}, "DexSeafoam"),
                heal(PC("FUCHSIA"), "SeafoamToFuchsiaPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C14_07_MANSION"}, {"chapter", 14},
            {"title", "POKeDEX: Pokemon Mansion"},
            {"steps", {
                heal(PC("CINNABAR"), "ToCinnabarPC"),
                //  1F, where the story trained (B1F is behind the switches).
                dex("MAP_POKEMON_MANSION_1F", rect(1, 27, 15, 32), {"koffing", "raticate", "growlithe", "grimer", "rattata",
                                                                    "weezing", "vulpix"}, "DexMansion"),
                heal(PC("CINNABAR"), "MansionToCinnabarPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C14_08_ROUTE11_DIGLETT"}, {"chapter", 14},
            {"title", "POKeDEX: Poke Balls in Vermilion City, Route 11, Diglett's Cave"},
            //  The next purchase (C14_10) takes thirty balls whatever is kept:
            //  their money (200 each) stays here too.
            {"steps", L(heal(PC("VERMILION"), "ToVermilionPC"))
                + poke_balls("MAP_VERMILION_CITY_MART", "BuyPokeBalls", LEAGUE_MONEY + 30 * 200) + L(
                dex("MAP_ROUTE11", WHOLE(), {"ekans", "drowzee", "spearow", "sandshrew"}, "DexRoute11"),
                dex("MAP_DIGLETTS_CAVE_B1F", WHOLE(), {"diglett", "dugtrio"}, "DexDiglettsCave"),
                heal(PC("VERMILION"), "DiglettToVermilionPC"),
                save()
            )},
        }),
        obj({
            {"id", "C14_09_VICTORY_ROAD"}, {"chapter", 14},
            {"title", "POKeDEX: Victory Road"},
            {"state", VICTORY_ROAD_RESET()},
            {"steps", {
                heal(PC("INDIGO"), "ToIndigoPC"),
                dex("MAP_VICTORY_ROAD_2F", rect(39, 10, 46, 11), {"machop", "machoke", "onix", "marowak", "primeape",
                                                                  "arbok", "golbat", "geodude", "zubat", "sandslash"},
                    "DexVictoryRoad"),
                heal(PC("INDIGO"), "VictoryRoadToIndigoPC"),
                save(),
            }},
        }),
        obj({
            {"id", "C14_10_KINDLE_ROAD"}, {"chapter", 14},
            {"title", "POKeDEX: Poke Balls, the ferry to One Island, Kindle Road"},
            {"steps", L(heal(PC("VERMILION"), "ToVermilionPC")) + poke_balls("MAP_VERMILION_CITY_MART", "BuyPokeBalls", LEAGUE_MONEY)
                + vermilion_ferry(0, "MAP_ONE_ISLAND_HARBOR", "FerryToOneIsland") + L(
                dex("MAP_ONE_ISLAND_KINDLE_ROAD", WHOLE(), {"ponyta", "meowth", "fearow", "persian", "rapidash", "psyduck",
                                                            "geodude", "spearow", "slowpoke"}, "DexKindleRoad"),
                heal("MAP_ONE_ISLAND_POKEMON_CENTER_1F", "KindleRoadToOneIslandPC"),
                save()
            )},
        }),
        obj({
            {"id", "C14_11_BOND_BRIDGE"}, {"chapter", 14},
            {"title", "POKeDEX: Three Island, Bond Bridge (Berry Forest if still short)"},
            {"steps", ferry("MAP_ONE_ISLAND_HARBOR", 2, "MAP_THREE_ISLAND_HARBOR", "FerryToThreeIsland") + L(
                heal("MAP_THREE_ISLAND_POKEMON_CENTER_1F", "HarborToThreeIslandPC"),
                save()
            ) + unless_dex(L(
                dex("MAP_THREE_ISLAND_BOND_BRIDGE", WHOLE(), {"pidgeotto", "gloom", "oddish", "meowth", "persian", "venonat",
                                                              "psyduck", "pidgey", "bellsprout", "weepinbell", "slowpoke"},
                    "DexBondBridge"),
                heal("MAP_THREE_ISLAND_POKEMON_CENTER_1F", "BondBridgeToThreeIslandPC"),
                save()
            )) + unless_dex(L(
                dex("MAP_THREE_ISLAND_BERRY_FOREST", WHOLE(), {"hypno", "drowzee", "exeggcute", "venomoth", "gloom",
                                                               "pidgeotto", "oddish", "venonat", "weepinbell"},
                    "DexBerryForest"),
                heal("MAP_THREE_ISLAND_POKEMON_CENTER_1F", "BerryForestToThreeIslandPC"),
                save()
            )) + sevii_ferry_home("MAP_THREE_ISLAND_HARBOR", "FerryToVermilion") + L(
                heal(PC("VERMILION"), "PierToVermilionPC"),
                save()
            )},
        }),
    };
}


//  ---------------------------------------------------------------- chapter 15
//  The League once more: then Oak takes the player to the lab
//  (OakRatingScene with 60 or more: "follow me"), the National POKeDEX.
Json CHAPTER15(){
    return L(
        obj({
            {"id", "C15_01_ENOUGH"}, {"chapter", 15},
            {"title", "60 species? To the Indigo Plateau"},
            //  (The healing items for the Elite Four: league_again().)
            {"steps", each(STARTERS, [](const std::string& v){
                return only(L(v), L(obj({{"require_dex", obj({{"count", 60}, {"owned", dex_owned(v)}})}, {"label", "60 species caught"}})));
            }) + L(heal(PC("INDIGO"), "ToIndigoPC"), save())},
        })
    ) + league_again("C15_02", 15, "for the National POKeDEX") + L(
        obj({
            {"id", "C15_03_NATIONAL_DEX"}, {"chapter", 15},
            {"title", "Oak: 60 species, the National POKeDEX"},
            //  OakRatingScene with 60 or more ("Impressive! Follow me!"): to the
            //  lab, PalletTown_ProfessorOaksLab_EventScript_EnterForNationalDexScene
            //  (8 steps up to (6, 4), Oak at (6, 3)), the rival, the upgrade
            //  (EnableNationalPokedex).
            {"state", obj({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 2}})}})},
            {"steps", {
                pos("MAP_PALLET_TOWN", 6, 8, "down"),
                cutscene(15000, 300000, "Oak: the National POKeDEX"),
                setst({{"vars", obj({{"VAR_MAP_SCENE_PALLET_TOWN_OAK", 3}, {"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 8}})},
                       {"flags", {"FLAG_HIDE_OAK_IN_PALLET_TOWN", "FLAG_SYS_NATIONAL_DEX"}},
                       {"clear_flags", {"FLAG_HIDE_OAK_IN_HIS_LAB"}},
                       {"objects", obj({{"MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB",
                                         obj({{"LOCALID_OAKS_LAB_PROF_OAK", obj({{"x", 6}, {"y", 3}})}})}})}}),
                pos("MAP_PALLET_TOWN_PROFESSOR_OAKS_LAB", 6, 4, "up"),
                save(),
            }},
        }),
        obj({
            {"id", "C15_04_EXP_SHARE"}, {"chapter", 15},
            {"title", "The EXP. SHARE from Oak's aide on Route 15 (50 species caught)"},
            //  Route15_WestEntrance_2F_EventScript_Aide: "...if you've caught at
            //  least 50 kinds of POKeMON" (YES/NO), GetPokedexCount, then the
            //  EXP. SHARE (FLAG_GOT_EXP_SHARE_FROM_OAKS_AIDE). Charizard holds it.
            {"steps", L(
                heal(PC("FUCHSIA"), "LabToFuchsiaPC"),
                save()
                //  MAX REPELs for Ruby Path (Mt. Ember).
            ) + max_repels("MAP_FUCHSIA_CITY_MART", 2) + L(
                talk("MAP_ROUTE15_WEST_ENTRANCE_2F", {.xy = {5, 5}, .mode = "talk", .label = "OaksAideExpShare"}),
                cutscene(3000, 60000, "The EXP. SHARE", {.answer = "yes"}),
                setst({{"flags", {"FLAG_GOT_EXP_SHARE_FROM_OAKS_AIDE"}}}),
                give_item("share of", 1, "ExpShareToCharizard"),
                heal(PC("FUCHSIA"), "Route15ToFuchsiaPC"),
                save()
            )},
        })
    );
}



}
}
}
