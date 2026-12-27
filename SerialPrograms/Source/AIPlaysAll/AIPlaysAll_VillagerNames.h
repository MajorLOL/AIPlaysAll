/*  AIPlaysAll Villager Names
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The names of the villagers of Animal Crossing: New Horizons in seven
 *  languages, to know who stands in a name plate, and whether that is somebody
 *  the user wants.
 *
 *  From the project animal-crossing (Norviah, MIT; CREDITS.md): the 413
 *  villagers up to version 2.0. Those of version 3.0 (2026) come with amiibo
 *  only and are never on a mystery island, like the six of version 1.9. A game
 *  in Dutch has the English names, but for a few that are here too.
 *
 *  No controller and no picture; tested (add_tests_VillagerNames()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_VillagerNames_H
#define PokemonAutomation_AIPlaysAll_VillagerNames_H

#include <cstddef>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


size_t villager_count();

//  The name in the game in that language. Two names (America and Europe): the
//  first one.
std::string villager_name(size_t villager, Language language);

//  Whether this villager can be on a mystery island at all: not those who come
//  with amiibo only.
bool villager_on_islands(size_t villager);


//  The list the user writes: one name on a line (or with commas), in the
//  language of the game or in English.
struct WantedVillagers{
    std::vector<size_t> villagers;
    //  What is wrong with the list; empty: nothing.
    std::string error;
};
WantedVillagers read_wanted_villagers(const std::string& list, Language game);


//  Who stands in a name plate.
enum class PlateName{
    UNREAD,         //  Nobody that is known.
    WANTED,
    //  Close to a name that is wanted, also when it is somebody else's (Bea
    //  and Beau): to look at, not to fly away from.
    PERHAPS_WANTED,
    OTHER,
    ORVILLE,        //  At the counter of the airport.
    WILBUR,         //  The pilot.
};
struct PlateVerdict{
    PlateName who = PlateName::UNREAD;
    //  The name as the game writes it; what was read, if nobody is known.
    std::string name;

    bool operator==(const PlateVerdict&) const = default;
};
PlateVerdict judge_plate(const std::string& text, Language game, const std::vector<size_t>& wanted);


void add_tests_VillagerNames(UnitTestDatabase& database);


}
}
#endif
