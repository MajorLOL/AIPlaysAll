/*  Mining Solver
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include <algorithm>
#include <map>
#include <utility>
#include "PokemonBDSP_MiningSolver.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


//  Below this, don't dig out items that are not asked for any more.
const int MIN_SECONDARY_INTEGRITY = 4;
//  The hammer only digs around an item when it is worth its 2 points.
const int MIN_HAMMER_INTEGRITY = 4;
const int MIN_HAMMER_DIRT = 2;
const int MIN_HAMMER_HITS = 3;
//  From here on, finish the items that show before looking for new ones.
const int LOW_INTEGRITY = 18;

const int SCAN_EXPOSE_WEIGHT = 6;
const int SCAN_CRACK_WEIGHT = 2;
const int SCAN_IRON_PENALTY = 6;

//  The hammer does nothing more on a tile that was hit this often: it was read wrong.
const int MAX_HITS_PER_TILE = 3;


using TileMask = std::array<std::array<bool, MINING_COLS>, MINING_ROWS>;


struct ExposedItem{
    int id;
    MiningItem item;
    std::vector<MiningTile> tiles;
};


int dirt_at(const MiningView& view, int col, int row){
    const MiningCell& cell = view.cells[row][col];
    return cell.type == MiningCell::Type::Covered ? cell.dirt : 0;
}
bool is_iron(const MiningView& view, int col, int row){
    return view.cells[row][col].type == MiningCell::Type::Iron;
}
bool is_uncovered(const MiningView& view, int id){
    return std::find(view.uncovered_ids.begin(), view.uncovered_ids.end(), id) != view.uncovered_ids.end();
}
bool is_wanted(MiningGoal goal, MiningItem item){
    return goal == MiningGoal::Everything || item != MiningItem::Other;
}


std::vector<ExposedItem> exposed_items(const MiningView& view){
    std::map<int, ExposedItem> items;
    for (int row = 0; row < MINING_ROWS; row++){
        for (int col = 0; col < MINING_COLS; col++){
            const MiningCell& cell = view.cells[row][col];
            if (cell.type != MiningCell::Type::Item){
                continue;
            }
            ExposedItem& entry = items[cell.id];
            entry.id = cell.id;
            entry.item = cell.item;
            entry.tiles.push_back(MiningTile{col, row});
        }
    }
    std::vector<ExposedItem> ret;
    for (auto& item : items){
        ret.emplace_back(std::move(item.second));
    }
    return ret;
}


//  Which tiles around an item to dig: its four neighbours, or every tile within this distance.
enum class Around{
    Neighbours,
    Distance1,
    Distance2,
};
bool in_reach(Around around, int dx, int dy){
    if (dx == 0 && dy == 0){
        return false;
    }
    const int x = dx < 0 ? -dx : dx;
    const int y = dy < 0 ? -dy : dy;
    switch (around){
    case Around::Neighbours:    return x + y == 1;
    case Around::Distance1:     return x <= 1 && y <= 1;
    case Around::Distance2:     return x <= 2 && y <= 2;
    }
    return false;
}

std::vector<MiningTile> covered_around(
    const MiningView& view, const std::vector<MiningTile>& tiles, Around around, TileMask& mask
){
    std::vector<MiningTile> ret;
    for (const MiningTile& tile : tiles){
        for (int dy = -2; dy <= 2; dy++){
            for (int dx = -2; dx <= 2; dx++){
                const int col = tile.col + dx;
                const int row = tile.row + dy;
                if (!in_reach(around, dx, dy) || !on_mining_wall(col, row)){
                    continue;
                }
                if (dirt_at(view, col, row) <= 0 || mask[row][col]){
                    continue;
                }
                mask[row][col] = true;
                ret.push_back(MiningTile{col, row});
            }
        }
    }
    return ret;
}


struct TargetScore{
    int dirt = 0;
    int tiles = 0;
};
TargetScore score_target_hit(
    const MiningView& view, const TileMask& targets, MiningTool tool, const MiningTile& at
){
    TargetScore ret;
    if (is_iron(view, at.col, at.row)){
        return ret;
    }
    for (const MiningDamage& damage : mining_damage(tool)){
        const int col = at.col + damage.dx;
        const int row = at.row + damage.dy;
        if (!on_mining_wall(col, row) || !targets[row][col]){
            continue;
        }
        const int dirt = dirt_at(view, col, row);
        if (dirt > 0){
            ret.dirt += std::min(damage.dirt, dirt);
            ret.tiles++;
        }
    }
    return ret;
}

std::optional<MiningAction> best_hit_around(
    const MiningView& view, const std::vector<MiningTile>& item_tiles, Around around
){
    TileMask mask{};
    const std::vector<MiningTile> targets = covered_around(view, item_tiles, around, mask);

    std::optional<MiningAction> best;
    int best_score = 0;
    for (const MiningTile& tile : targets){
        //  Compare per point of the wall: the hammer costs twice as much.
        const TargetScore pickaxe = score_target_hit(view, mask, MiningTool::Pickaxe, tile);
        const TargetScore hammer = score_target_hit(view, mask, MiningTool::Hammer, tile);
        const int pickaxe_score = pickaxe.dirt * mining_tool_cost(MiningTool::Hammer);
        const bool use_hammer =
            view.integrity >= MIN_HAMMER_INTEGRITY &&
            dirt_at(view, tile.col, tile.row) >= MIN_HAMMER_DIRT &&
            hammer.tiles >= MIN_HAMMER_HITS &&
            hammer.dirt >= pickaxe_score;
        const int score = use_hammer ? hammer.dirt : pickaxe_score;
        //  If two are as good, the hammer: it needs fewer moves.
        const bool faster = score == best_score && best && use_hammer && best->tool == MiningTool::Pickaxe;
        if (score > best_score || faster){
            best_score = score;
            best = MiningAction{false, use_hammer ? MiningTool::Hammer : MiningTool::Pickaxe, tile.col, tile.row};
        }
    }
    return best;
}


//  Dig out an item that is asked for and shows already.
std::optional<MiningAction> dig_wanted_item(
    MiningGoal goal, const MiningView& view, const std::vector<ExposedItem>& items
){
    for (MiningItem kind : {MiningItem::ShardLarge, MiningItem::ShardSmall}){
        for (const ExposedItem& item : items){
            if (item.item != kind || is_uncovered(view, item.id)){
                continue;
            }
            if (std::optional<MiningAction> hit = best_hit_around(view, item.tiles, Around::Distance1)){
                return hit;
            }
            if (std::optional<MiningAction> hit = best_hit_around(view, item.tiles, Around::Distance2)){
                return hit;
            }
        }
    }
    if (goal == MiningGoal::Everything){
        for (const ExposedItem& item : items){
            if (item.item != MiningItem::Other || is_uncovered(view, item.id)){
                continue;
            }
            if (std::optional<MiningAction> hit = best_hit_around(view, item.tiles, Around::Neighbours)){
                return hit;
            }
        }
    }
    return std::nullopt;
}


//  Dig out an item that shows but that is not asked for, the easiest one first.
std::optional<MiningAction> dig_other_item(const MiningView& view, const std::vector<ExposedItem>& items){
    if (view.integrity < MIN_SECONDARY_INTEGRITY){
        return std::nullopt;
    }
    std::vector<std::pair<size_t, const ExposedItem*>> pending;
    for (const ExposedItem& item : items){
        if (!is_uncovered(view, item.id)){
            TileMask mask{};
            pending.emplace_back(covered_around(view, item.tiles, Around::Neighbours, mask).size(), &item);
        }
    }
    std::stable_sort(
        pending.begin(), pending.end(),
        [](const auto& x, const auto& y){ return x.first < y.first; }
    );
    for (const auto& item : pending){
        if (std::optional<MiningAction> hit = best_hit_around(view, item.second->tiles, Around::Neighbours)){
            return hit;
        }
    }
    return std::nullopt;
}


//  All the items of the wall show, and none of them is asked for.
bool nothing_wanted_here(MiningGoal goal, const MiningView& view, const std::vector<ExposedItem>& items){
    int others = 0;
    for (const ExposedItem& item : items){
        if (is_wanted(goal, item.item)){
            return false;
        }
        others += item.tiles.size() >= 2 ? 1 : 0;
    }
    return others >= view.announced_items;
}


int score_scan_hit(
    const MiningView& view, const TileMask& avoid, MiningTool tool, int at_col, int at_row
){
    int exposed = 0;
    int cracked = 0;
    int iron = 0;
    for (const MiningDamage& damage : mining_damage(tool)){
        const int col = at_col + damage.dx;
        const int row = at_row + damage.dy;
        if (!on_mining_wall(col, row)){
            continue;
        }
        if (is_iron(view, col, row)){
            iron++;
            continue;
        }
        const int dirt = dirt_at(view, col, row);
        if (avoid[row][col] || dirt <= 0){
            continue;
        }
        exposed += dirt <= damage.dirt ? 1 : 0;
        cracked += std::min(damage.dirt, dirt);
    }
    const int raw = exposed * SCAN_EXPOSE_WEIGHT + cracked * SCAN_CRACK_WEIGHT - iron * SCAN_IRON_PENALTY;
    return raw * mining_tool_cost(MiningTool::Hammer) / mining_tool_cost(tool);
}

std::optional<MiningAction> best_scan_hit(
    const MiningView& view, const TileMask& avoid, const std::vector<MiningTile>& tiles
){
    std::optional<MiningAction> best;
    int best_score = 0;
    for (const MiningTile& tile : tiles){
        if (dirt_at(view, tile.col, tile.row) <= 0){
            continue;
        }
        MiningTool tool = MiningTool::Pickaxe;
        int score = score_scan_hit(view, avoid, MiningTool::Pickaxe, tile.col, tile.row);
        if (view.integrity >= mining_tool_cost(MiningTool::Hammer)){
            const int hammer = score_scan_hit(view, avoid, MiningTool::Hammer, tile.col, tile.row);
            if (hammer > score){
                tool = MiningTool::Hammer;
                score = hammer;
            }
        }
        if (score > best_score){
            best_score = score;
            best = MiningAction{false, tool, tile.col, tile.row};
        }
    }
    return best;
}

//  Look for items that don't show yet: first on 12 spots, 3 tiles apart, then anywhere.
std::optional<MiningAction> scan_wall(
    MiningGoal goal, const MiningView& view, const std::vector<ExposedItem>& items
){
    static const std::vector<MiningTile> ANCHORS = []{
        std::vector<MiningTile> ret;
        for (int row : {2, 5, 8}){
            for (int col : {2, 5, 8, 11}){
                ret.push_back(MiningTile{col, row});
            }
        }
        return ret;
    }();
    static const std::vector<MiningTile> ALL_TILES = []{
        std::vector<MiningTile> ret;
        for (int row = 0; row < MINING_ROWS; row++){
            for (int col = 0; col < MINING_COLS; col++){
                ret.push_back(MiningTile{col, row});
            }
        }
        return ret;
    }();

    //  Next to an item that is not asked for there is probably more of it.
    TileMask avoid{};
    for (const ExposedItem& item : items){
        if (is_wanted(goal, item.item)){
            continue;
        }
        for (const MiningTile& tile : item.tiles){
            for (int dy = -1; dy <= 1; dy++){
                for (int dx = -1; dx <= 1; dx++){
                    if (on_mining_wall(tile.col + dx, tile.row + dy)){
                        avoid[tile.row + dy][tile.col + dx] = true;
                    }
                }
            }
        }
    }

    if (std::optional<MiningAction> hit = best_scan_hit(view, avoid, ANCHORS)){
        return hit;
    }
    return best_scan_hit(view, avoid, ALL_TILES);
}


}  //  namespace



int mining_tool_cost(MiningTool tool){
    return tool == MiningTool::Hammer ? 2 : 1;
}
bool on_mining_wall(int col, int row){
    return col >= 0 && col < MINING_COLS && row >= 0 && row < MINING_ROWS;
}
const std::vector<MiningDamage>& mining_damage(MiningTool tool){
    static const std::vector<MiningDamage> PICKAXE{
        {0, 0, 2}, {-1, 0, 1}, {1, 0, 1}, {0, -1, 1}, {0, 1, 1},
    };
    static const std::vector<MiningDamage> HAMMER{
        {0, 0, 2}, {-1, 0, 2}, {1, 0, 2}, {0, -1, 2}, {0, 1, 2},
        {-1, -1, 1}, {1, -1, 1}, {-1, 1, 1}, {1, 1, 1},
    };
    return tool == MiningTool::Hammer ? HAMMER : PICKAXE;
}


MiningCell MiningCell::covered(int layers){
    MiningCell ret;
    ret.type = Type::Covered;
    ret.dirt = layers;
    return ret;
}
MiningCell MiningCell::empty(){
    return MiningCell();
}
MiningCell MiningCell::iron(){
    MiningCell ret;
    ret.type = Type::Iron;
    return ret;
}
MiningCell MiningCell::of_item(int id, MiningItem item){
    MiningCell ret;
    ret.type = Type::Item;
    ret.id = id;
    ret.item = item;
    return ret;
}


MiningAction next_mining_action(MiningGoal goal, const MiningView& view){
    MiningAction bail;
    bail.bail = true;

    const std::vector<ExposedItem> items = exposed_items(view);

    if (std::optional<MiningAction> hit = dig_wanted_item(goal, view, items)){
        return *hit;
    }
    if (nothing_wanted_here(goal, view, items)){
        return dig_other_item(view, items).value_or(bail);
    }
    if (view.integrity <= LOW_INTEGRITY){
        if (std::optional<MiningAction> hit = dig_other_item(view, items)){
            return *hit;
        }
        return scan_wall(goal, view, items).value_or(bail);
    }
    if (std::optional<MiningAction> hit = scan_wall(goal, view, items)){
        return *hit;
    }
    return dig_other_item(view, items).value_or(bail);
}


MiningAction next_known_mining_action(const MiningView& view, const std::vector<KnownItem>& items){
    const auto rank = [](MiningItem kind){
        return kind == MiningItem::ShardLarge ? 0 : kind == MiningItem::ShardSmall ? 1 : 2;
    };

    //  The most wanted one, and of those the one that takes the least work.
    TileMask targets{};
    int best_rank = 0;
    int best_dirt = 0;
    for (const KnownItem& item : items){
        TileMask mask{};
        int dirt = 0;
        for (const MiningTile& tile : item.tiles){
            mask[tile.row][tile.col] = true;
            dirt += dirt_at(view, tile.col, tile.row);
        }
        if (dirt <= 0){
            continue;
        }
        const bool first = best_dirt == 0 || rank(item.kind) < best_rank;
        if (first || (rank(item.kind) == best_rank && dirt < best_dirt)){
            targets = mask;
            best_rank = rank(item.kind);
            best_dirt = dirt;
        }
    }

    //  The hit that takes the most dirt off it per point of the wall.
    MiningAction ret;
    ret.bail = true;
    int best_score = 0;
    for (MiningTool tool : {MiningTool::Hammer, MiningTool::Pickaxe}){
        if (view.integrity < mining_tool_cost(tool)){
            continue;
        }
        for (int row = 0; row < MINING_ROWS; row++){
            for (int col = 0; col < MINING_COLS; col++){
                const TargetScore hit = score_target_hit(view, targets, tool, MiningTile{col, row});
                const int score = hit.dirt * mining_tool_cost(MiningTool::Hammer) / mining_tool_cost(tool);
                if (score > best_score){
                    best_score = score;
                    ret = MiningAction{false, tool, col, row};
                }
            }
        }
    }
    return ret;
}


bool is_known_wall(const MiningView& view, const std::vector<KnownItem>& items){
    //  A single tile can be read wrong.
    const int MIN_WRONG = 3;

    TileMask known{};
    for (const KnownItem& item : items){
        for (const MiningTile& tile : item.tiles){
            known[tile.row][tile.col] = true;
        }
    }
    int right = 0;
    int wrong = 0;
    for (int row = 0; row < MINING_ROWS; row++){
        for (int col = 0; col < MINING_COLS; col++){
            const bool shows = view.cells[row][col].type == MiningCell::Type::Item;
            const bool open = view.cells[row][col].type != MiningCell::Type::Covered;
            if (shows && known[row][col]){
                right++;
            }else if (shows || (open && known[row][col])){
                wrong++;
            }
        }
    }
    return wrong < MIN_WRONG || wrong <= right;
}


std::vector<int> label_mining_items(MiningCells& cells){
    const std::array<MiningTile, 4> NEIGHBOURS{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};

    std::vector<int> uncovered;
    TileMask visited{};
    int next_id = 1;
    for (int start_row = 0; start_row < MINING_ROWS; start_row++){
        for (int start_col = 0; start_col < MINING_COLS; start_col++){
            if (visited[start_row][start_col] || cells[start_row][start_col].type != MiningCell::Type::Item){
                continue;
            }
            const int id = next_id++;
            const MiningItem kind = cells[start_row][start_col].item;
            size_t tiles = 0;
            bool covered_next_to_it = false;

            visited[start_row][start_col] = true;
            std::vector<MiningTile> todo{MiningTile{start_col, start_row}};
            while (!todo.empty()){
                const MiningTile tile = todo.back();
                todo.pop_back();
                cells[tile.row][tile.col].id = id;
                tiles++;
                for (const MiningTile& offset : NEIGHBOURS){
                    const int col = tile.col + offset.col;
                    const int row = tile.row + offset.row;
                    if (!on_mining_wall(col, row)){
                        continue;
                    }
                    const MiningCell& cell = cells[row][col];
                    if (cell.type == MiningCell::Type::Covered){
                        covered_next_to_it = true;
                    }
                    if (cell.type == MiningCell::Type::Item && cell.item == kind && !visited[row][col]){
                        visited[row][col] = true;
                        todo.push_back(MiningTile{col, row});
                    }
                }
            }
            if (tiles >= 2 && !covered_next_to_it){
                uncovered.push_back(id);
            }
        }
    }
    return uncovered;
}


MiningMemory::MiningMemory(MiningGoal p_goal, int p_announced_items)
    : goal(p_goal)
    , announced_items(p_announced_items)
{}
MiningView MiningMemory::make_view(MiningCells cells, bool gauge_empty){
    if (gauge_empty){
        integrity = 0;
    }
    MiningView view;
    view.integrity = integrity;
    view.announced_items = announced_items;
    view.uncovered_ids = label_mining_items(cells);
    for (int row = 0; row < MINING_ROWS; row++){
        for (int col = 0; col < MINING_COLS; col++){
            if (hits[row][col] >= MAX_HITS_PER_TILE && cells[row][col].type == MiningCell::Type::Covered){
                cells[row][col] = MiningCell::empty();
            }
        }
    }
    view.cells = std::move(cells);
    return view;
}
MiningAction MiningMemory::decide(const MiningView& view) const{
    if (bailed){
        MiningAction bail;
        bail.bail = true;
        return bail;
    }
    const bool known = !known_items.empty() && is_known_wall(view, known_items);
    return known ? next_known_mining_action(view, known_items) : next_mining_action(goal, view);
}
void MiningMemory::remember(const MiningView& view, const MiningAction& action){
    MiningCells cells = view.cells;
    tool = action.bail ? MiningTool::Hammer : action.tool;
    integrity = std::max(0, view.integrity - mining_tool_cost(tool));
    if (action.bail){
        bailed = true;
        previous = std::move(cells);
        return;
    }
    cursor = MiningTile{action.col, action.row};
    hits[action.row][action.col]++;
    for (const MiningDamage& damage : mining_damage(tool)){
        const int col = action.col + damage.dx;
        const int row = action.row + damage.dy;
        if (!on_mining_wall(col, row) || cells[row][col].type != MiningCell::Type::Covered){
            continue;
        }
        const int left = cells[row][col].dirt - damage.dirt;
        cells[row][col] = left <= 0 ? MiningCell::empty() : MiningCell::covered(left);
    }
    previous = std::move(cells);
}


std::vector<std::string> mining_cells_to_lines(const MiningCells& cells){
    std::vector<std::string> ret;
    for (const auto& row : cells){
        std::string line;
        for (const MiningCell& cell : row){
            switch (cell.type){
            case MiningCell::Type::Covered:
                line += (char)('0' + std::min(9, cell.dirt));
                break;
            case MiningCell::Type::Empty:
                line += '.';
                break;
            case MiningCell::Type::Iron:
                line += '#';
                break;
            case MiningCell::Type::Item:
                line += cell.item == MiningItem::ShardLarge ? 'L' : cell.item == MiningItem::ShardSmall ? 'S' : 'o';
                break;
            }
        }
        ret.emplace_back(std::move(line));
    }
    return ret;
}


}
}
}
