/*  FRLG Story Generator: the Professor Oak Challenge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/). Experimental.
 *
 *  A part is what comes before a gym. It goes from nurse to nurse: the trips
 *  of one start and end in front of her, so the program can do them in any
 *  order, as often as it needs to, and the way on ends at the nurse of the next
 *  town. The last way is the one to the gym itself. (Before Brock there is one
 *  nurse only.) A new part is one more function here, with the state of the
 *  game where the AutoStory stands at that moment.
 *
 */

#include <stdexcept>
#include <vector>
#include "Spec.h"
#include "SpecOakChallenge.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace OakChallenge{

namespace{

//  A segment that starts in front of the nurse of "pc".
Json way(const std::string& id, const std::string& title, const std::string& pc, const Json& steps, int chapter = 2){
    return obj({
        {"id", id}, {"chapter", chapter}, {"title", title},
        {"start", obj({{"map", pc}, {"x", 7}, {"y", 4}, {"facing", "up"}})},
        {"steps", steps},
    });
}
//  And back to her.
Json trip(const std::string& id, const std::string& title, const std::string& pc, const Json& steps, int chapter = 1){
    return way(id, title, pc, steps + L(heal(pc, id + "_ToNurse")), chapter);
}
//  Out of the door and in again: inside, every Pokemon Center looks the same.
//  Outside, the program sees which one it is.
Json door(const std::string& id, const std::string& town, const std::string& pc, int chapter){
    return trip(id, "Out of the door, to see where this is", pc, L(go(town, WHOLE(), "OutOfTheDoor")), chapter);
}

//  ---------------------------------------------------------------- before Brock, and Brock
//  The game as C1_02_GRIND_ROUTE2 of the AutoStory leaves it: the POKeDEX and
//  five POKe BALLs from Oak, the way north open. Route 3 is closed until Brock
//  is beaten (PewterCity_EventScript_*, VAR_MAP_SCENE_PEWTER_CITY 0), so the
//  wild Pokemon are those of Routes 1, 2 and 22 and Viridian Forest: all of
//  them can be reached from Viridian City.
//
//  The early rival of Route 22 waits at (33, 4..6)
//  (Route22_EventScript_EarlyRivalTrigger*, VAR_MAP_SCENE_ROUTE22 1). The grass
//  used here lies east of that: he is not met, and the var stays as it is for
//  the AutoStory.
Json before_brock(){
    const std::string pc = PC("VIRIDIAN");
    Json buying = trip(
        "BALLS", "POKe BALLS from the Mart", pc,
        buy("MAP_VIRIDIAN_CITY_MART", {2, 3}, 0, 15, "BuyPokeBalls")
    );
    buying["state"] = obj({
        {"vars", obj({
            {"VAR_MAP_SCENE_PALLET_TOWN_OAK", 1}, {"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 6},
            {"VAR_MAP_SCENE_PALLET_TOWN_RIVALS_HOUSE", 1}, {"VAR_MAP_SCENE_VIRIDIAN_CITY_MART", 2},
            {"VAR_MAP_SCENE_VIRIDIAN_CITY_OLD_MAN", 2}, {"VAR_MAP_SCENE_ROUTE22", 1},
        })},
        {"flags", {"FLAG_SYS_POKEDEX_GET", "FLAG_HIDE_POKEDEX", "FLAG_HIDE_RIVAL_IN_LAB",
                   "FLAG_BEAT_RIVAL_IN_OAKS_LAB", "FLAG_OPENED_START_MENU", "FLAG_PALLET_LADY_NOT_BLOCKING_SIGN"}},
        {"clear_flags", {"FLAG_HIDE_OAK_IN_HIS_LAB"}},
        //  The old man after his tutorial, back at his place.
        {"objects", obj({
            {"MAP_VIRIDIAN_CITY", obj({
                {"LOCALID_TUTORIAL_MAN", obj({{"x", 21}, {"y", 6}, {"movement_type", "MOVEMENT_TYPE_LOOK_AROUND"}})},
            })},
        })},
    });

    //  The nearest grass with each of them. (Route 2 has the four of Route 1
    //  and the forest, but a CATERPIE or a WEEDLE there is one in twenty.)
    //  One of each line: CATERPIE and WEEDLE, not their cocoons.
    const Json route22 = rect(34, 9, 39, 13);
    return L(
        buying,
        door("DOOR", "MAP_VIRIDIAN_CITY", pc, 1),
        trip("ROUTE1", "Catch on Route 1", pc, L(
            dex("MAP_ROUTE1", rect(10, 6, 21, 10), {"pidgey", "rattata"}, "CatchRoute1", 25, 10)
        )),
        trip("ROUTE22", "Catch on Route 22", pc, L(
            dex("MAP_ROUTE22", route22, {"mankey", "spearow", "rattata"}, "CatchRoute22", 25, 10)
        )),
        trip("FOREST", "Catch in Viridian Forest", pc, L(
            dex("MAP_VIRIDIAN_FOREST", rect(31, 55, 40, 58), {"caterpie", "weedle", "pikachu"}, "CatchForest", 40, 15)
        )),
        //  The most experience a battle of the grass near this nurse: 29 on
        //  Route 22, 26 on Route 2, 23 on Route 1.
        trip("TRAIN", "Train on Route 22", pc, L(
            grind("MAP_ROUTE22", route22, pc, 100, "TrainRoute22", {.every = 7})
        )),
        trip("PC", "To the PC", pc, L(
            to_the_pc(pc, "ToThePC")
        )),
        //  C1_03_VIRIDIAN_FOREST and C1_05_BROCK of the AutoStory in one. (No
        //  save at the nurse of Pewter City on the way there: the program
        //  starts in Viridian City.)
        way("GYM", "Through Viridian Forest to Brock", pc, L(
            heal(PC("PEWTER"), "ToPewterNurse"),
            talk("MAP_PEWTER_CITY_GYM", {.xy = {6, 5}, .mode = "battle", .label = "Brock", .dirs = {"up"}}),
            cutscene(3000, 60000, "Boulder Badge + TM39"),
            //  At once: a failure on the way out must not cost the badge.
            save(),
            setst({{"flags", {"FLAG_DEFEATED_BROCK", "FLAG_BADGE01_GET", "FLAG_HIDE_PEWTER_CITY_GYM_GUIDE",
                              "FLAG_GOT_TM39_FROM_BROCK"}},
                   {"clear_flags", {"FLAG_HIDE_PEWTER_CITY_RUNNING_SHOES_GUY"}},
                   {"vars", obj({{"VAR_MAP_SCENE_PEWTER_CITY", 1}})}}),
            heal(PC("PEWTER"), "BrockToPewterNurse")
        ), 1)
    );
}


//  ---------------------------------------------------------------- before Misty, and Misty
//  The game as part 1 leaves it, at the nurse of Pewter City. The scenes are
//  those of the AutoStory (chapters 2 and 3), which says which script does what.
//
//  What the order has to keep to:
//  - Mt. Moon is a way with no way back: the ledges of Route 4. So everything of
//    Route 3 and Mt. Moon first, from the nurse of Route 4, with the Poke Marts
//    of Pewter City two minutes behind her.
//  - The south (Routes 5, 6 and 11, Diglett's Cave) opens with Bill's ticket, and
//    asks for no badge. Cut does (the CASCADE BADGE): what lies behind a small tree
//    comes after Misty. Not the house of Route 2: the way to it is Diglett's Cave.
//
//  A way that ended halfway (a loss, back at the nurse) is walked again: the
//  battles and scenes that are over do not come a second time, and the program
//  takes that as it is.
Json item(const std::string& map_id, const Json& xy, const std::string& flag, const std::string& label){
    return L(talk(map_id, {.xy = xy, .mode = "talk", .label = label}), setst({{"flags", {flag}}}));
}

//  A trainer that stands still: talked to, and beaten.
Json beat(const std::string& map_id, const Json& xy, const char* trainer, const std::string& label){
    return L(
        talk(map_id, {.xy = xy, .mode = "battle", .label = label}),
        setst({{"defeated", defeated(map_id, {trainer})}})
    );
}

Json before_misty(){
    const std::string pewter = PC("PEWTER");
    const std::string route4 = PC("ROUTE4");
    const std::string cerulean = PC("CERULEAN");
    const std::string vermilion = PC("VERMILION");
    auto nurse_trip = [](const std::string& id, const std::string& title, const std::string& pc, const Json& steps){
        return trip(id, title, pc, steps, 2);
    };
    auto balls = [&](const std::string& id, const std::string& pc, const std::string& mart){
        return nurse_trip(id, "POKe BALLS from the Mart", pc, buy(mart, {2, 3}, 0, 15, "BuyPokeBalls"));
    };
    auto boxes = [&](const std::string& id, const std::string& pc){
        return nurse_trip(id, "To the PC", pc, L(to_the_pc(pc, "ToThePC")));
    };

    //  ---- Pewter City
    Json first = door("PEWTER_DOOR", "MAP_PEWTER_CITY", pewter, 2);
    first["state"] = obj({
        {"vars", obj({
            {"VAR_MAP_SCENE_PALLET_TOWN_OAK", 1}, {"VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB", 6},
            {"VAR_MAP_SCENE_PALLET_TOWN_RIVALS_HOUSE", 1}, {"VAR_MAP_SCENE_VIRIDIAN_CITY_MART", 2},
            {"VAR_MAP_SCENE_VIRIDIAN_CITY_OLD_MAN", 2}, {"VAR_MAP_SCENE_ROUTE22", 1}, {"VAR_MAP_SCENE_PEWTER_CITY", 1},
        })},
        {"flags", {"FLAG_SYS_POKEDEX_GET", "FLAG_HIDE_POKEDEX", "FLAG_HIDE_RIVAL_IN_LAB",
                   "FLAG_BEAT_RIVAL_IN_OAKS_LAB", "FLAG_OPENED_START_MENU", "FLAG_PALLET_LADY_NOT_BLOCKING_SIGN",
                   "FLAG_DEFEATED_BROCK", "FLAG_BADGE01_GET", "FLAG_HIDE_PEWTER_CITY_GYM_GUIDE",
                   "FLAG_GOT_TM39_FROM_BROCK"}},
        {"clear_flags", {"FLAG_HIDE_OAK_IN_HIS_LAB", "FLAG_HIDE_PEWTER_CITY_RUNNING_SHOES_GUY"}},
    });
    Json out = L(
        first,
        //  C2_01_RUNNING_SHOES_ROUTE3.
        way("TO_ROUTE4", "Running Shoes, Route 3 to the Pokemon Center in front of Mt. Moon", pewter, L(
            go("MAP_PEWTER_CITY", {{46, 21}}, "ToRunningShoesAide", {.trigger = true}),
            cutscene(8000, 90000, "Running Shoes"),
            setst({{"flags", {"FLAG_SYS_B_DASH", "FLAG_HIDE_PEWTER_CITY_RUNNING_SHOES_GUY"}},
                   {"vars", obj({{"VAR_MAP_SCENE_PEWTER_CITY", 2}})}}),
            pos("MAP_PEWTER_CITY", 46, 21, nullptr),
            heal(route4, "ToRoute4Nurse")
        )),

        //  ---- Route 4, in front of Mt. Moon
        balls("ROUTE4_BALLS", route4, "MAP_PEWTER_CITY_MART"),
        door("ROUTE4_DOOR", "MAP_ROUTE4", route4, 2),
        boxes("ROUTE4_PC", route4),
        //  Route4_PokemonCenter_1F_EventScript_MagikarpSalesman: YES (500), NO
        //  to the nickname.
        nurse_trip("MAGIKARP", "The man who sells a MAGIKARP", route4, L(
            talk(route4, {.xy = {1, 3}, .mode = "yes", .label = "MagikarpSalesman"}),
            cutscene(2000, 30000, "Magikarp"),
            setst({{"flags", {"FLAG_BOUGHT_MAGIKARP"}}})
        )),
        //  Money for the balls: after Brock there are some 1600 and 10 balls,
        //  and the seven catches of Route 3 and Mt. Moon take 26 on average (a
        //  starter that is this strong can take no HP without making them
        //  faint), sometimes 45. The STAR PIECE sells for 4900, the trainers
        //  near the way pay another 950.
        nurse_trip("MONEY", "A STAR PIECE and prize money in Mt. Moon", route4, arr()
            + beat("MAP_MT_MOON_1F", {20, 26}, "1", "Lass (Mt. Moon)")
            + beat("MAP_MT_MOON_1F", {30, 35}, "3", "Super Nerd (Mt. Moon)")
            + beat("MAP_MT_MOON_1F", {36, 30}, "2", "Bug Catcher (Mt. Moon)")
            + beat("MAP_MT_MOON_B2F", {18, 27}, "7", "Rocket (Mt. Moon 2)")
            + item("MAP_MT_MOON_B2F", {30, 26}, "FLAG_HIDE_MT_MOON_B2F_STAR_PIECE", "Pick up item: STAR PIECE")
        ),
        //  (One of the two NIDORAN is 14 in 100 there, the other one 1.)
        nurse_trip("ROUTE3", "Catch on Route 3", route4, L(
            dex("MAP_ROUTE3", WHOLE(), {"nidoran-m", "nidoran-f", "jigglypuff"}, "CatchRoute3", 90, 30)
        )),
        //  B2F: CLEFAIRY there 6% of the time (1F: 1%).
        nurse_trip("MT_MOON", "Catch in Mt. Moon", route4, L(
            dex("MAP_MT_MOON_B2F", WHOLE(), {"zubat", "geodude", "paras", "clefairy"}, "CatchMtMoon", 60, 30)
        )),
        //  C2_02_MT_MOON, with both of its MOON STONEs on the way.
        way("TO_CERULEAN", "Through Mt. Moon, with its MOON STONEs, to Cerulean City", route4,
            item("MAP_MT_MOON_1F", {3, 2}, "FLAG_HIDE_MT_MOON_1F_MOON_STONE", "Pick up stone: Moon Stone (Mt. Moon 1F)")
            + item("MAP_MT_MOON_B2F", {20, 16}, "FLAG_HIDDEN_ITEM_MT_MOON_B2F_MOON_STONE",
                   "Pick up stone: Moon Stone (Mt. Moon B2F)")
            + L(
            go("MAP_MT_MOON_B2F", {{14, 11}}, "ToMiguel", {.trigger = true}),
            battle("Super Nerd Miguel", 30000),
            setst({{"vars", obj({{"VAR_MAP_SCENE_MT_MOON_B2F", 1}})}}),
            pos("MAP_MT_MOON_B2F", 14, 11, "left"),
            fossil_choice(
                {
                    talk("MAP_MT_MOON_B2F", {.obj = "LOCALID_DOME_FOSSIL", .mode = "yes", .label = "DomeFossil", .dirs = {"up"}}),
                    cutscene(4000, 60000, "Miguel takes the Helix Fossil"),
                    setst({{"flags", {"FLAG_HIDE_DOME_FOSSIL", "FLAG_HIDE_HELIX_FOSSIL", "FLAG_GOT_DOME_FOSSIL",
                                      "FLAG_GOT_FOSSIL_FROM_MT_MOON"}},
                           {"objects", obj({{"MAP_MT_MOON_B2F", obj({{"LOCALID_MIGUEL", obj({{"x", 14}, {"y", 8}})}})}})}}),
                    heal(cerulean, "ToCeruleanNurse"),
                },
                {
                    talk("MAP_MT_MOON_B2F", {.obj = "LOCALID_HELIX_FOSSIL", .mode = "yes", .label = "HelixFossil", .dirs = {"up"}}),
                    cutscene(4000, 60000, "Miguel takes the Dome Fossil"),
                    setst({{"flags", {"FLAG_HIDE_DOME_FOSSIL", "FLAG_HIDE_HELIX_FOSSIL", "FLAG_GOT_HELIX_FOSSIL",
                                      "FLAG_GOT_FOSSIL_FROM_MT_MOON"}},
                           {"objects", obj({{"MAP_MT_MOON_B2F", obj({{"LOCALID_MIGUEL", obj({{"x", 13}, {"y", 8}})}})}})}}),
                    heal(cerulean, "ToCeruleanNurse_Helix"),
                },
                obj({{"MAP_MT_MOON_B2F", {{13, 8}, {14, 8}}}})
            )
        )),

        //  ---- Cerulean City: the rival first, he stands in the way north.
        door("CERULEAN_DOOR", "MAP_CERULEAN_CITY", cerulean, 2),
        //  C2_04_RIVAL_NUGGET_BRIDGE. (The NUGGET is worth 5000 at a Mart.)
        nurse_trip("NUGGET_BRIDGE", "The rival and the Nugget Bridge", cerulean, L(
            go("MAP_CERULEAN_CITY", {{23, 6}}, "ToCeruleanRival", {.trigger = true}),
            battle("Rival (Cerulean)", 40000),
            cutscene(6000, 90000, "Rival leaves, Fame Checker"),
            setst({{"vars", obj({{"VAR_MAP_SCENE_CERULEAN_CITY_RIVAL", 1}, {"VAR_MAP_SCENE_ROUTE22", 2}})},
                   {"flags", {"FLAG_GOT_FAME_CHECKER", "FLAG_HIDE_CERULEAN_RIVAL"}}}),
            pos("MAP_CERULEAN_CITY", 23, 6, "up"),
            go("MAP_ROUTE24", {{11, 15}}, "NuggetBridge", {.trigger = true}),
            cutscene(3000, 30000, "Nugget"),
            battle("Rocket (Nugget Bridge)", 30000),
            cutscene(1000, 20000, "After the Rocket"),
            setst({{"vars", obj({{"VAR_MAP_SCENE_ROUTE24", 1}})}}),
            pos("MAP_ROUTE24", 11, 15, "right")
        )),
        balls("CERULEAN_BALLS", cerulean, "MAP_CERULEAN_CITY_MART"),
        boxes("CERULEAN_PC", cerulean),
        nurse_trip("ROUTE4", "Catch on Route 4", cerulean, L(
            dex("MAP_ROUTE4", rect(75, 11, 87, 16), {"ekans", "sandshrew"}, "CatchRoute4", 30, 15)
        )),
        //  (ABRA leaves on its first turn: one ball each time it comes.)
        nurse_trip("ROUTE24", "Catch on Route 24", cerulean, L(
            dex("MAP_ROUTE24", rect(3, 19, 5, 31), {"abra", "oddish", "bellsprout"}, "CatchRoute24", 60, 25)
        )),
        //  C2_05_BILL.
        nurse_trip("BILL", "Help Bill (S.S. Ticket)", cerulean, L(
            talk("MAP_ROUTE25_SEA_COTTAGE", {.obj = "LOCALID_BILL_CLEFAIRY", .mode = "yes", .label = "BillClefairy"}),
            cutscene(4000, 60000, "Bill enters the teleporter"),
            setst({{"flags", {"FLAG_HIDE_BILL_CLEFAIRY", "BILL_IN_TELEPORTER"}}}),
            talk("MAP_ROUTE25_SEA_COTTAGE", {.xy = {4, 5}, .mode = "talk", .label = "BillsPC", .dirs = {"up"}}),
            cutscene(8000, 90000, "Cell separation"),
            setst({{"clear_flags", {"BILL_IN_TELEPORTER", "FLAG_HIDE_BILL_HUMAN_SEA_COTTAGE"}},
                   {"flags", {"FLAG_HELPED_BILL_IN_SEA_COTTAGE"}},
                   {"objects", obj({{"MAP_ROUTE25_SEA_COTTAGE", obj({{"LOCALID_BILL_HUMAN", obj({{"x", 7}, {"y", 6}})}})}})}}),
            talk("MAP_ROUTE25_SEA_COTTAGE", {.obj = "LOCALID_BILL_HUMAN", .mode = "talk", .label = "BillTicket"}),
            cutscene(4000, 60000, "S.S. Ticket"),
            setst({{"flags", {"FLAG_GOT_SS_TICKET", "FLAG_HIDE_NUGGET_BRIDGE_ROCKET", "FLAG_SYS_NOT_SOMEONES_PC"}}})
        )),
        //  C3_01_TO_VERMILION.
        way("TO_VERMILION", "Past the Rocket behind the house, Route 5, Underground Path, Route 6 to Vermilion City",
            cerulean, L(
            go("MAP_CERULEAN_CITY", {{33, 7}}, "ToCeruleanRocket", {.trigger = true}),
            cutscene(2000, 30000, "Rocket intro"),
            battle("Rocket (Cerulean)", 30000),
            cutscene(4000, 60000, "TM28, Rocket leaves"),
            setst({{"vars", obj({{"VAR_MAP_SCENE_CERULEAN_CITY_ROCKET", 1}})},
                   {"flags", {"FLAG_HIDE_CERULEAN_ROCKET", "FLAG_GOT_TM28_FROM_ROCKET"}}}),
            pos("MAP_CERULEAN_CITY", 33, 7, "up"),
            heal(vermilion, "ToVermilionNurse")
        )),

        //  ---- Vermilion City: the last ones, and all the training.
        balls("VERMILION_BALLS", vermilion, "MAP_VERMILION_CITY_MART"),
        door("VERMILION_DOOR", "MAP_VERMILION_CITY", vermilion, 2),
        boxes("VERMILION_PC", vermilion),
        nurse_trip("ROUTE6", "Catch on Route 6", vermilion, L(
            dex("MAP_ROUTE6", WHOLE(), {"meowth"}, "CatchRoute6", 30, 15)
        )),
        //  (The SPEAROW is for the trade.)
        nurse_trip("ROUTE11", "Catch on Route 11", vermilion, L(
            dex("MAP_ROUTE11", rect(18, 2, 29, 7), {"drowzee", "spearow"}, "CatchRoute11", 30, 15)
        )),
        nurse_trip("DIGLETTS_CAVE", "Catch in Diglett's Cave", vermilion, L(
            dex("MAP_DIGLETTS_CAVE_B1F", WHOLE(), {"diglett"}, "CatchDiglettsCave", 30, 15)
        )),
        //  The game's trades, as in chapter 20 (C20_26, C20_28).
        nurse_trip("FARFETCHD", "FARFETCH'D for a SPEAROW", vermilion, L(
            talk("MAP_VERMILION_CITY_HOUSE2", {.xy = {4, 4}, .mode = "plain", .label = "ToTheFarfetchdTrader"}),
            obj({{"trade", "farfetch-d"}, {"label", "Trade for Farfetch'd"}})
        )),
        nurse_trip("MR_MIME", "MR. MIME for an ABRA", vermilion, L(
            talk("MAP_ROUTE2_HOUSE", {.xy = {7, 2}, .mode = "plain", .label = "ToTheMrMimeTrader"}),
            obj({{"trade", "mr-mime"}, {"label", "Trade for Mr. Mime"}})
        )),
        //  As C3_03 of the AutoStory. 138 experience a battle there, 130 on
        //  Route 6. (Diglett's Cave: a wild one there keeps a weak one from
        //  being called back.)
        nurse_trip("TRAIN_ROUTE11", "Train on Route 11", vermilion, L(
            grind("MAP_ROUTE11", rect(18, 2, 29, 7), vermilion, 100, "TrainRoute11", {.every = 7})
        )),
        way("BACK_TO_CERULEAN", "Route 6, Underground Path, Route 5 back to Cerulean City", vermilion, L(
            heal(cerulean, "BackToCeruleanNurse")
        )),

        //  ---- C2_07_MISTY.
        nurse_trip("MISTY", "To Misty", cerulean, L(
            talk("MAP_CERULEAN_CITY_GYM", {.xy = {8, 6}, .mode = "battle", .label = "Misty"}),
            cutscene(3000, 60000, "Cascade Badge + TM03"),
            //  At once: a failure on the way out must not cost the badge.
            save(),
            setst({{"flags", {"FLAG_DEFEATED_MISTY", "FLAG_BADGE02_GET", "FLAG_GOT_TM03_FROM_MISTY"}}})
        ))
    );
    return out;
}

}

const int PARTS = 2;

const Json& part_spec(int part){
    static const std::vector<Json> specs{
        obj({{"segments", before_brock()}}),
        obj({{"segments", before_misty()}}),
    };
    if (part < 1 || part > PARTS){
        throw std::runtime_error("The Professor Oak Challenge has no part " + std::to_string(part));
    }
    return specs[(size_t)part - 1];
}



}
}
}
}
