/*  FRLG Story Generator: the Professor Oak Challenge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/). Experimental.
 *
 *  A part is what comes before a gym. Every segment of it starts and ends in
 *  front of the same nurse, so the program can do them in any order, as often
 *  as it needs to. Only its last one, the way to the gym itself, ends at the
 *  nurse of that town. A new part is one more function here, with the state of the
 *  game where the AutoStory stands at that moment.
 *
 */

#include <stdexcept>
#include "Spec.h"
#include "SpecOakChallenge.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace OakChallenge{

namespace{

//  A segment from the nurse of "pc" and back to her.
Json trip(const std::string& id, const std::string& title, const std::string& pc, const Json& steps){
    return obj({
        {"id", id}, {"chapter", 1}, {"title", title},
        {"start", obj({{"map", pc}, {"x", 7}, {"y", 4}, {"facing", "up"}})},
        {"steps", steps + L(heal(pc, id + "_ToNurse"))},
    });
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
        obj({
            {"id", "GYM"}, {"chapter", 1}, {"title", "Through Viridian Forest to Brock"},
            {"start", obj({{"map", pc}, {"x", 7}, {"y", 4}, {"facing", "up"}})},
            {"steps", L(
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
            )},
        })
    );
}

}

const int PARTS = 1;

const Json& part_spec(int part){
    if (part != 1){
        throw std::runtime_error("The Professor Oak Challenge has no part " + std::to_string(part));
    }
    static const Json spec = obj({{"segments", before_brock()}});
    return spec;
}



}
}
}
}
