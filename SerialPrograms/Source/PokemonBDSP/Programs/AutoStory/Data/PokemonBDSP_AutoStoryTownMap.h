/*  BDSP AutoStory - Town map
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Town Map's grid, for Fly. BDSP keeps Diamond's world tile for tile,
 *  and Diamond's town map has a cell for each 32 x 32 tiles of it, so the
 *  cell of a town follows from where its map is in the world. The map has
 *  not been seen on a console with this grid yet: the cursor's way is
 *  counted in cells, and corrected by the name of the place that the map
 *  shows under the cursor (TownMapSearch).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryTownMap_H
#define PokemonAutomation_PokemonBDSP_AutoStoryTownMap_H

#include <stddef.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Pokemon/AutoStory/Types/Pokemon_GridPose.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_Grid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  A cell of the Town Map: x to the east, y to the south.
struct TownMapCell{
    int x = 0;
    int y = 0;

    bool operator==(const TownMapCell& other) const = default;
};


//  An outdoor map of the story and its place on the Town Map.
struct TownMapPlace{
    std::string_view map;       //  The JSON map: "Route204South".
    std::string_view name;      //  What the Town Map calls it: "Route 204".
    Pokemon::TilePos corner;    //  Its first tile in the world.
    int width = 0;              //  In tiles.
    int height = 0;

    TownMapCell first() const;
    TownMapCell last() const;
    //  The place's cell that is the closest to "cell".
    TownMapCell closest(const TownMapCell& cell) const;
};

//  All of them.
const std::vector<TownMapPlace>& town_map_places();
//  The place of a JSON map, or nullptr when it is not outdoors.
const TownMapPlace* town_map_place(std::string_view map);
//  Whether the name that was read is this place's.
bool town_map_name_matches(const std::string& read, std::string_view name);

//  The cell that the cursor starts on when the player opens the map: the
//  player's own. Nothing for a pose without a tile, or indoors. (Mt.
//  Coronet's slopes are maps of their own, not a part of the world's grid:
//  a cell in the middle of the mountain's.)
std::optional<TownMapCell> town_map_cell(const Pokemon::GridPose& pose);


//  The way of the cursor to a place. It is told the name under the cursor
//  before each move, and says how far to go next. It keeps for each cell how
//  likely it is that the cursor is there: a press can be lost, and our cells
//  can be one off from the game's. Each name makes that sharper, also no name.
class TownMapSearch{
public:
    struct Move{
        enum class Kind{
            ARRIVED,    //  The cursor is on the place.
            GO,         //  "right" and "down" presses; negative: left and up.
            GIVE_UP,    //  The place was not found.
        };
        Kind kind = Kind::GIVE_UP;
        int right = 0;
        int down = 0;
    };

    //  "start": the cursor's cell, when it is known.
    TownMapSearch(std::optional<TownMapCell> start, const TownMapPlace& target);

    //  "read": the name under the cursor; empty when there is none, and
    //  UNREAD_LOCATION when the game's language has no text reader. Without
    //  one the way is only counted.
    Move next(const std::string& read);

    //  Where the cursor should be now.
    const std::optional<TownMapCell>& cell() const{
        return m_cell;
    }

private:
    //  The likeliest cell. Without the target's: there the name would have
    //  been the target's.
    TownMapCell likeliest() const;
    void moved(const TownMapCell& step);
    void take_name(const std::string& read);

    const TownMapPlace& m_target;
    std::optional<TownMapCell> m_cell;
    std::vector<double> m_chance;       //  Row by row.
    size_t m_looks = 0;
};



}
}
}
#endif
