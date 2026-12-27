/*  AIPlaysAll Arknights: where the tiles of a battle are on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A battle is drawn by one camera of a few, which looks at the middle of the
 *  map. So a map's number of columns and rows and its camera say where each tile
 *  is, on any phone. How the camera looks, and the maps of the stages up to
 *  2022, come from Arknights-Tile-Pos (MIT, see CREDITS.md).
 *
 *  For a map that is not in that list, find_map() works it out from a picture:
 *  while the player holds the card of an operator the game colors the tiles
 *  where it can stand green, and with the right camera each tile is green as a
 *  whole or not at all.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsMap_H
#define PokemonAutomation_AIPlaysAll_ArknightsMap_H

#include <optional>
#include <vector>
#include <QImage>
#include <QPoint>
#include <QPolygonF>
#include <QString>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


//  Counted from 1, from the top left of the map.
struct Tile{
    int column = 0;
    int row = 0;
    bool operator==(const Tile& other) const = default;
};
QString tile_name(const Tile& tile);        //  "4,5"


struct BattleMap{
    int columns = 0;
    int rows = 0;
    int camera = 0;                 //  1 to CAMERAS
    std::vector<bool> high;         //  the tiles for snipers and casters, row after row. Empty: not known.

    bool has(const Tile& tile) const;
    std::optional<bool> is_high(const Tile& tile) const;
    QString text() const;           //  "map 11x8 camera 4"
    bool operator==(const BattleMap& other) const = default;
};
constexpr int CAMERAS = 7;
constexpr int MOST_COLUMNS = 24;
constexpr int MOST_ROWS = 16;

//  The map of a stage by its name ("1-7"). Nothing: not in the list.
std::optional<BattleMap> map_of_stage(const QString& stage);
int stages_with_a_map();


//  How the game shows the field.
enum class Look{
    FIELD,      //  nothing is chosen
    CARD,       //  the card of an operator is held or chosen: seen from the side
    UNIT,       //  a unit on the field is chosen: from the side, with that unit in the middle
};
//  The middle of a tile (for Look::UNIT: of the tile of that unit) in a picture of this size.
QPoint tile_place(const BattleMap& map, const Tile& tile, bool high, Look look, const QSize& screen);
//  The edge of a tile, for a drawing.
QPolygonF tile_edge(const BattleMap& map, const Tile& tile, bool high, Look look, const QSize& screen);
//  The two buttons beside a unit that is chosen.
QPoint skill_button(const BattleMap& map, const Tile& tile, const QSize& screen);
QPoint retreat_button(const BattleMap& map, const Tile& tile, const QSize& screen);

//  How much of a tile is green, 0 to 1, while a card is chosen. Nothing: the tile is behind the operator at the left, the
//  numbers or the cards, or off the screen.
std::optional<double> lit_part(const QImage& picture, const BattleMap& map, const Tile& tile, bool high);

//  The map of pictures on which a card is chosen, each another one. Columns and rows are more than the map has (what counts is
//  where the middle is), always the same ones for the same map. Nothing: too little is green, or two cameras fit as well.
std::optional<BattleMap> find_map(const std::vector<QImage>& pictures);

//  The picture with the edges of the tiles and their numbers drawn on it.
QImage draw_tiles(const QImage& picture, const BattleMap& map, Look look);


}
}
}
#endif
