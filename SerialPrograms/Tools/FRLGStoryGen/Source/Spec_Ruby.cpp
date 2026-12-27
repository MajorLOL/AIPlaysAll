/*  FRLG Story Generator: the training places of Ruby and Sapphire
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Every flag and variable here comes from the event scripts of pret/pokeruby
 *  (data/maps/<Map>/scripts.inc and map.json). The two games have the same
 *  maps: what differs are the wild Pokemon and the evil team.
 *
 */

#include "Spec.h"
#include "SpecEmeraldHelpers.h"
#include "SpecRuby.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Spec{
namespace Ruby{

namespace{

using Emerald::PC_OF;

//  The player stands in front of the nurse of "town". "level" and "every" are
//  the Emerald story's kind of numbers: the Level Trainer has its own.
Json place(const std::string& id, const std::string& title, const std::string& town,
           const std::string& map_id, const Json& tiles, const std::string& label, const Json& state = Json::object()){
    return obj({
        {"id", id}, {"chapter", 0}, {"title", title},
        {"start", obj({{"map", PC_OF(town)}, {"x", 7}, {"y", 4}, {"facing", "up"}})},
        {"state", state},
        {"steps", L(grind(map_id, tiles, PC_OF(town), 100, label, {.every = 12}))},
    });
}

}

const Json& training_spec(){
    static const Json spec = []{
        Json segments = L(
            place("ROUTE_101", "Train on Route 101", "OLDALE", "MAP_ROUTE101", rect(12, 9, 16, 12), "GrindRoute101"),
            //  From here on with the Running Shoes: MOM gives them before the
            //  way to Route 102 is open (OldaleTown_EventScript_BlockedPath).
            place("ROUTE_102", "Train on Route 102", "PETALBURG", "MAP_ROUTE102", rect(3, 4, 9, 6), "GrindRoute102",
                  obj({{"flags", strings({"FLAG_SYS_B_DASH"})}})),
            place("ROUTE_116", "Train on Route 116", "RUSTBORO", "MAP_ROUTE116", rect(10, 7, 16, 9), "GrindRoute116"),
            place("GRANITE_CAVE", "Train in Granite Cave", "DEWFORD", "MAP_GRANITE_CAVE_1F", rect(28, 3, 40, 12), "GrindGraniteCave"),
            place("ROUTE_110", "Train on Route 110", "SLATEPORT", "MAP_ROUTE110", rect(9, 93, 14, 97), "GrindRoute110"),
            place("ROUTE_114", "Train on Route 114", "FALLARBOR", "MAP_ROUTE114", rect(18, 42, 22, 45), "GrindRoute114")
        );
        //  Whoever may stand on the way at some time of the game does so here
        //  (they are hidden by a flag the game sets later), but for those who
        //  are gone as soon as the player has a Pokemon: PROF. BIRCH, his bag
        //  and the POOCHYENA (Route101_EventScript_14EA7F).
        Json initial = obj({
            {"flags", strings({"FLAG_SYS_POKEMON_GET", "FLAG_HIDE_BIRCH_BATTLE_POOCHYENA",
                               "FLAG_HIDE_BIRCH_STARTERS_BAG", "FLAG_HIDE_POOCHYENA_ROUTE101"})},
            {"vars", obj({{"VAR_ROUTE101_STATE", 3}})},
        });
        return obj({{"segments", segments}, {"initial_state", initial}});
    }();
    return spec;
}



}
}
}
}
