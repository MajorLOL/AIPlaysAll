/*  Mining Solver
 *
 *  From: AIPlaysAll
 *
 *  Which tile of a wall in the Grand Underground to hit next, and with what. Only numbers: no
 *  pictures and no buttons.
 *
 *  Ported from dayfine/GamePilot (MIT): bdsp/underground (Mining_wall, Mining_solver,
 *  Mining_minigame) and Mining_components of bdsp/readers.
 *
 *  A wall has 13 x 10 tiles and takes 49 points. The hammer costs 2 and hits 3 x 3 tiles, the
 *  pickaxe costs 1 and hits a cross of 5. What is not dug out completely when the wall comes down
 *  is lost.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_MiningSolver_H
#define PokemonAutomation_PokemonBDSP_MiningSolver_H

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


const int MINING_COLS = 13;
const int MINING_ROWS = 10;
const int MINING_INTEGRITY = 49;


enum class MiningTool{
    Hammer,
    Pickaxe,
};
int mining_tool_cost(MiningTool tool);


enum class MiningItem{
    ShardSmall,
    ShardLarge,
    Other,
};


struct MiningTile{
    int col = 0;
    int row = 0;

    friend bool operator==(const MiningTile&, const MiningTile&) = default;
};
bool on_mining_wall(int col, int row);


//  How much dirt a hit takes away, around the tile that is hit.
struct MiningDamage{
    int dx;
    int dy;
    int dirt;
};
const std::vector<MiningDamage>& mining_damage(MiningTool tool);


//  What can be seen of one tile.
struct MiningCell{
    enum class Type{
        Covered,
        Empty,
        Iron,
        Item,
    };
    Type type = Type::Empty;
    int dirt = 0;                           //  Covered: the layers that are left.
    int id = 0;                             //  Item: which one it belongs to.
    MiningItem item = MiningItem::Other;    //  Item: what it is.

    static MiningCell covered(int layers);
    static MiningCell empty();
    static MiningCell iron();
    static MiningCell of_item(int id, MiningItem item);

    friend bool operator==(const MiningCell&, const MiningCell&) = default;
};
//  Read as cells[row][col].
using MiningCells = std::array<std::array<MiningCell, MINING_COLS>, MINING_ROWS>;


//  What can be seen of a wall.
struct MiningView{
    int integrity = MINING_INTEGRITY;
    int announced_items = 3;
    MiningCells cells;
    std::vector<int> uncovered_ids;     //  The items that are dug out completely.
};


enum class MiningGoal{
    //  Every item. Mysterious Shards first.
    Everything,
    //  Only Mysterious Shards. A wall without them is brought down quickly.
    ShardsOnly,
};


//  Hit this tile with this tool, or (bail) bring the wall down: there is nothing left to dig for.
struct MiningAction{
    bool bail = false;
    MiningTool tool = MiningTool::Hammer;
    int col = 0;
    int row = 0;
};
MiningAction next_mining_action(MiningGoal goal, const MiningView& view);


//  An item of which the place is known, also while it is covered.
struct KnownItem{
    std::string name;
    MiningItem kind = MiningItem::Other;
    std::vector<MiningTile> tiles;
};
//  For a wall of which every item is known: dig them out, Mysterious Shards first.
MiningAction next_known_mining_action(const MiningView& view, const std::vector<KnownItem>& items);
//  False if what shows by now is something else than those items.
bool is_known_wall(const MiningView& view, const std::vector<KnownItem>& items);


//  Tiles of items that touch belong to one item: give those the same id. Returns the ids of the
//  items that have at least two tiles and no covered tile next to them.
std::vector<int> label_mining_items(MiningCells& cells);


//  What the program remembers of a wall while it digs.
struct MiningMemory{
    MiningMemory(MiningGoal goal, int announced_items);

    //  The wall as it is read from the screen now, with what is remembered.
    MiningView make_view(MiningCells cells, bool gauge_empty);

    MiningAction decide(const MiningView& view) const;

    //  What the hit does, so that the tiles that the cursor hides next are known.
    void remember(const MiningView& view, const MiningAction& action);


    const MiningGoal goal;
    const int announced_items;
    std::vector<KnownItem> known_items;     //  Empty if it is not known what is in the wall.
    MiningTile cursor{6, 4};
    MiningTool tool = MiningTool::Pickaxe;
    int integrity = MINING_INTEGRITY;
    std::optional<MiningCells> previous;
    std::array<std::array<int, MINING_COLS>, MINING_ROWS> hits{};
    bool bailed = false;
};


//  One line per row, for the log: dirt as its number of layers, '.' empty, '#' iron, 'L' and 'S'
//  a large or small shard, 'o' another item.
std::vector<std::string> mining_cells_to_lines(const MiningCells& cells);


}
}
}
#endif
