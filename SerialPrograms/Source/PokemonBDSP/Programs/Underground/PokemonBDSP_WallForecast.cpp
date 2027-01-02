/*  Wall Forecast
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>
#include "PokemonBDSP/Rng/PokemonBDSP_RngDatabases.h"
#include "PokemonBDSP_WallForecast.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


namespace{


const int LARGE_PATCHES = 10;
const int SMALL_PATCHES = 15;

const uint32_t BOX_CHANCE = 50;
//  17 types, each with 95 chances on a pretty box and 5 on a gorgeous one.
const uint32_t BOX_CHOICES = 1700;

//  A state for which no item fits does not exist, but a wrong one must not hang the program.
const int MAX_DRAWS = 10000;


//  Rows from top to bottom, with '/' in between. 'x' is a tile of it. The large patch is meant to
//  be round, but the game leaves out two columns in the middle.
const std::string_view LARGE_PATCH = "..xxxx../.xxxxxx./xxxxxx../xxxxxx../xxxxxx../xxxxxx../.xxxxxx./..xxxx..";
const std::string_view SMALL_PATCH = ".xxx./xxxxx/xxxxx/xxxxx/.xxx.";
const int SMALL_PATCH_SIZE = 5;


struct Shape{
    int width = 0;
    int height = 0;
    std::vector<MiningTile> tiles;

    explicit Shape(std::string_view rows){
        int col = 0;
        for (char ch : rows){
            if (ch == '/'){
                col = 0;
                height++;
                continue;
            }
            if (ch == 'x'){
                tiles.push_back(MiningTile{col, height});
            }
            col++;
            width = std::max(width, col);
        }
        height++;
    }
    //  A quarter turn clockwise.
    void turn(){
        for (MiningTile& tile : tiles){
            tile = MiningTile{height - 1 - tile.row, tile.col};
        }
        std::swap(width, height);
    }
};


struct ItemData{
    const char* name;
    MiningItem kind;
    int turns;              //  In how many directions it can lie.
    uint32_t diamond;       //  The chances in each game.
    uint32_t pearl;
    std::string_view shape;
    bool plate = false;     //  A wall has one at most.
};
const MiningItem OTHER = MiningItem::Other;
//  In the order in which the game goes through them.
const ItemData ITEMS[] = {
    {"Red Sphere S",        OTHER, 1, 122, 150, "xx/xx"},
    {"Blue Sphere S",       OTHER, 1, 150, 122, "xx/xx"},
    {"Green Sphere S",      OTHER, 1, 106, 106, "xx/xx"},
    {"Prism Sphere S",      OTHER, 1,  27,  20, "xx/xx"},
    {"Pale Sphere S",       OTHER, 1,  20,  27, "xx/xx"},
    {"Red Sphere L",        OTHER, 1,  61,  75, "xxx/xxx/xxx"},
    {"Blue Sphere L",       OTHER, 1,  75,  61, "xxx/xxx/xxx"},
    {"Green Sphere L",      OTHER, 1,  53,  53, "xxx/xxx/xxx"},
    {"Prism Sphere L",      OTHER, 1,  13,  10, "xxx/xxx/xxx"},
    {"Pale Sphere L",       OTHER, 1,  10,  13, "xxx/xxx/xxx"},
    {"Revive",              OTHER, 1,  10,  10, ".x./xxx/.x."},
    {"Max Revive",          OTHER, 1,   2,   2, "xxx/xxx/xxx"},
    {"Red Shard",           OTHER, 1,  12,  22, "xxx/xx./xxx"},
    {"Blue Shard",          OTHER, 1,  25,  15, "xxx/xxx/xx."},
    {"Yellow Shard",        OTHER, 1,  22,  12, "x.x./xxx./xxxx"},
    {"Green Shard",         OTHER, 1,  12,  22, "xxxx/xxxx/xx.x"},
    {"Sun Stone",           OTHER, 1,  15,   3, ".x./xxx/xxx"},
    {"Moon Stone",          OTHER, 2,   3,  15, ".xxx/xxx."},
    {"Fire Stone",          OTHER, 1,  30,   5, "xxx/xxx/xxx"},
    {"Thunder Stone",       OTHER, 1,  30,   5, ".xx/xxx/xx."},
    {"Water Stone",         OTHER, 1,   5,  30, "xxx/xxx/xx."},
    {"Leaf Stone",          OTHER, 1,   5,  30, ".x./xxx/xxx/.x."},
    {"Everstone",           OTHER, 1,  20,  20, "xxxx/xxxx"},
    {"Odd Keystone",        OTHER, 1,   4,   4, "xxxx/xxxx/xxxx/xxxx"},
    {"Star Piece",          OTHER, 1,  10,  10, ".x./xxx/.x."},
    {"Heart Scale",         OTHER, 1,  30,  30, "x./xx"},
    {"Root Fossil",         OTHER, 4,   4,  12, "xxxx./xxxxx/xx.xx/...xx/..xx."},
    {"Claw Fossil",         OTHER, 4,  12,   4, "..xx/.xxx/.xxx/xxx./xx.."},
    {"Helix Fossil",        OTHER, 4,  12,   4, ".xxx/xxxx/xxxx/xxx."},
    {"Dome Fossil",         OTHER, 1,   1,  13, "xxxxx/xxxxx/xxxxx/.xxx."},
    {"Old Amber",           OTHER, 1,   4,   4, ".xxx/xxxx/xxxx/xxx."},
    {"Armor Fossil",        OTHER, 1,   0,  12, ".xxx./.xxx./xxxxx/.xxx."},
    {"Skull Fossil",        OTHER, 1,  12,   0, "xxxx/xxxx/xxxx/.xx."},
    {"Rare Bone",           OTHER, 2,  10,  10, "xxx/.x./.x./.x./.x./xxx"},
    {"Light Clay",          OTHER, 1,   5,   2, "x.x./xxx./xxxx/.x.x"},
    {"Iron Ball",           OTHER, 1,   2,   5, "xxx/xxx/xxx"},
    {"Icy Rock",            OTHER, 1,  11,   5, ".xx./xxxx/xxxx/x..x"},
    {"Smooth Rock",         OTHER, 1,   5,  11, "..x./xxx./.xxx/.x.."},
    {"Heat Rock",           OTHER, 1,  11,   5, "x.x./xxxx/xxxx"},
    {"Damp Rock",           OTHER, 1,   5,  11, "xxx/xxx/x.x"},
    {"Mysterious Shard S",  MiningItem::ShardSmall, 1, 30, 30, "xx/xx"},
    {"Mysterious Shard L",  MiningItem::ShardLarge, 1, 10, 10, "xxx/xxx/xxx"},
    {"Hard Stone",          OTHER, 1,  20,  20, "xx/xx"},
    {"Flame Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Splash Plate",        OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Zap Plate",           OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Meadow Plate",        OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Icicle Plate",        OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Fist Plate",          OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Toxic Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Earth Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Sky Plate",           OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Mind Plate",          OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Insect Plate",        OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Stone Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Spooky Plate",        OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Draco Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Dread Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Iron Plate",          OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
    {"Pixie Plate",         OTHER, 1,   1,   1, "xxxx/xxxx/xxxx", true},
};


//  An item in one of its directions.
struct ItemChoice{
    const ItemData* data;
    uint32_t weight;
    Shape shape;
};
struct ItemTable{
    std::vector<ItemChoice> choices;
    uint32_t total = 0;

    explicit ItemTable(BdspGameVersion version){
        for (const ItemData& data : ITEMS){
            const uint32_t chances = version == BdspGameVersion::BrilliantDiamond ? data.diamond : data.pearl;
            const uint32_t weight = chances / (uint32_t)data.turns;
            Shape shape(data.shape);
            for (int c = 0; c < data.turns; c++){
                choices.push_back(ItemChoice{&data, weight, shape});
                total += weight;
                shape.turn();
            }
        }
    }
    const ItemChoice& pick(uint32_t number) const{
        uint32_t left = number % total;
        for (const ItemChoice& choice : choices){
            if (left < choice.weight){
                return choice;
            }
            left -= choice.weight;
        }
        return choices.back();
    }
};
const ItemTable& item_table(BdspGameVersion version){
    static const ItemTable DIAMOND(BdspGameVersion::BrilliantDiamond);
    static const ItemTable PEARL(BdspGameVersion::ShiningPearl);
    return version == BdspGameVersion::BrilliantDiamond ? DIAMOND : PEARL;
}


void make_surface(Xorshift128& rng, WallForecast& wall){
    static const Shape LARGE(LARGE_PATCH);
    static const Shape SMALL(SMALL_PATCH);

    for (auto& row : wall.layers){
        row.fill(2);
    }
    const auto lay = [&](const Shape& shape, int left, int top, int layers){
        for (const MiningTile& tile : shape.tiles){
            if (on_mining_wall(left + tile.col, top + tile.row)){
                wall.layers[top + tile.row][left + tile.col] = layers;
            }
        }
    };
    for (int c = 0; c < LARGE_PATCHES; c++){
        const int left = (int)(rng.next() % 21) - 8;
        const int top = (int)(rng.next() % 18) - 5;
        lay(LARGE, left, top, 4);
    }
    for (int c = 0; c < SMALL_PATCHES; c++){
        const int left = (int)(rng.next() % 18) - 5;
        const int top = (int)(rng.next() % 15) - 5;
        //  Only on top of other stone. The game looks at the corner of the shape of a large patch.
        bool fits = true;
        for (const MiningTile& tile : LARGE.tiles){
            if (tile.col >= SMALL_PATCH_SIZE || tile.row >= SMALL_PATCH_SIZE){
                continue;
            }
            if (on_mining_wall(left + tile.col, top + tile.row)){
                fits &= wall.layers[top + tile.row][left + tile.col] >= 4;
            }
        }
        if (fits){
            lay(SMALL, left, top, 6);
        }
    }
}


//  The tiles of an item at this place, or nothing if it does not fit there.
std::optional<std::vector<MiningTile>> place(
    const Shape& shape, int left, int top,
    const std::array<std::array<bool, MINING_COLS>, MINING_ROWS>& taken
){
    if (left + shape.width > MINING_COLS || top + shape.height > MINING_ROWS){
        return std::nullopt;
    }
    std::vector<MiningTile> ret;
    for (const MiningTile& tile : shape.tiles){
        const MiningTile at{left + tile.col, top + tile.row};
        if (taken[at.row][at.col]){
            return std::nullopt;
        }
        ret.push_back(at);
    }
    return ret;
}

void make_items(Xorshift128& rng, BdspGameVersion version, WallForecast& wall){
    static const Shape BOX("xxx/xxx/xxx");

    std::array<std::array<bool, MINING_COLS>, MINING_ROWS> taken{};
    const auto add = [&](const char* name, MiningItem kind, std::vector<MiningTile> tiles){
        for (const MiningTile& tile : tiles){
            taken[tile.row][tile.col] = true;
        }
        wall.items.push_back(KnownItem{name, kind, std::move(tiles)});
    };

    const size_t count = 2 + rng.next() % 3;
    int draws = 0;
    if (rng.next() % 100 < BOX_CHANCE){
        const bool gorgeous = rng.next() % BOX_CHOICES % 100 >= 95;
        for (; draws < MAX_DRAWS && wall.items.empty(); draws++){
            const int left = (int)(rng.next() % MINING_COLS);
            const int top = (int)(rng.next() % MINING_ROWS);
            if (std::optional<std::vector<MiningTile>> tiles = place(BOX, left, top, taken)){
                add(gorgeous ? "Gorgeous Box" : "Pretty Box", MiningItem::Other, std::move(*tiles));
            }
        }
    }

    const ItemTable& table = item_table(version);
    bool has_plate = false;
    for (; draws < MAX_DRAWS && wall.items.size() < count; draws++){
        const ItemChoice& choice = table.pick(rng.next());
        if (choice.data->plate && has_plate){
            continue;
        }
        const int left = (int)(rng.next() % MINING_COLS);
        const int top = (int)(rng.next() % MINING_ROWS);
        if (std::optional<std::vector<MiningTile>> tiles = place(choice.shape, left, top, taken)){
            add(choice.data->name, choice.data->kind, std::move(*tiles));
            has_plate |= choice.data->plate;
        }
    }
}


//  How often a wall with "past" came, before the first one of this run. In walls.
double first_guess(uint8_t characters, WallTurn turn, uint64_t past){
    //  The player's own number, one more of the player, and of each of the others one or two.
    const uint64_t least = characters + 1;
    const uint64_t most = 2 * (uint64_t)characters;
    //  Just outside: a press that came a second too early or too late.
    const double STRAY = 0.02;
    if (past < least || past > most){
        return STRAY;
    }
    if (characters != 2){
        return 1;
    }
    //  xorokuro's recordings: 20 of 20 first walls of an area, and 22 of 24 after another dig.
    switch (turn){
    case WallTurn::FirstInArea: return past == most ? 5.7 : 0.3;
    case WallTurn::AfterDig:    return past == least ? 5.5 : 0.5;
    case WallTurn::Unknown:     break;
    }
    return 1;
}


}  //  namespace



int WallForecast::count(MiningItem kind) const{
    return (int)std::count_if(
        items.begin(), items.end(), [&](const KnownItem& item){ return item.kind == kind; }
    );
}
std::string WallForecast::to_string() const{
    std::string ret;
    for (const KnownItem& item : items){
        ret += (ret.empty() ? "" : ", ") + item.name;
    }
    return ret;
}

WallForecast forecast_wall(Xorshift128 rng, BdspGameVersion version){
    WallForecast ret;
    make_surface(rng, ret);
    make_items(rng, version, ret);
    return ret;
}

int shard_value(const WallForecast& wall){
    return wall.count(MiningItem::ShardSmall) + SMALL_SHARDS_PER_SLATE * wall.count(MiningItem::ShardLarge);
}



std::vector<WallChance> WallChances::get(uint8_t characters, WallTurn turn) const{
    std::vector<WallChance> ret;
    double total = 0;
    for (uint64_t past = 2; past <= 3 * (uint64_t)characters; past++){
        double weight = first_guess(characters, turn, past);
        for (const Seen& seen : m_seen){
            if (seen.characters == characters && seen.turn == turn && seen.past == past){
                weight += 1;
            }
        }
        ret.push_back(WallChance{past, weight});
        total += weight;
    }
    for (WallChance& chance : ret){
        chance.weight /= total;
    }
    return ret;
}
void WallChances::add(uint8_t characters, WallTurn turn, uint64_t past){
    m_seen.push_back(Seen{characters, turn, past});
}


std::optional<WallChoice> choose_wall(
    const Xorshift128State& state, uint8_t characters,
    uint64_t first_advance, size_t ticks, double tick_seconds, double seconds_besides,
    const std::vector<WallChance>& chances, BdspGameVersion version
){
    if (characters == 0 || chances.empty()){
        return std::nullopt;
    }
    //  The player's own numbers only.
    first_advance = (first_advance + characters - 1) / characters * characters;

    uint64_t most_past = 0;
    for (const WallChance& chance : chances){
        most_past = std::max(most_past, chance.past);
    }

    //  The wall that starts at each number.
    std::vector<WallForecast> walls;
    Xorshift128 rng(state);
    rng.advance(first_advance);
    for (uint64_t c = 0; c <= ticks * characters + most_past; c++){
        walls.emplace_back(forecast_wall(rng, version));
        rng.next();
    }

    std::optional<WallChoice> ret;
    double best = 0;
    for (size_t tick = 0; tick < ticks; tick++){
        const uint64_t at = tick * characters;
        double expected = 0;
        const WallChance* likely = &chances[0];
        for (const WallChance& chance : chances){
            expected += chance.weight * shard_value(walls[(size_t)(at + chance.past)]);
            if (chance.weight > likely->weight){
                likely = &chance;
            }
        }
        const double per_second = expected / (seconds_besides + (double)tick * tick_seconds);
        if (per_second > best){
            best = per_second;
            ret = WallChoice{first_advance + at, expected, walls[(size_t)(at + likely->past)]};
        }
    }
    return ret;
}


std::optional<WallMatch> recognize_wall(
    const Xorshift128State& state, BdspGameVersion version,
    const MiningCells& cells, const MiningTile& cursor, int announced_items,
    const std::vector<WallChance>& chances
){
    const double MIN_AGREEMENT = 0.80;
    const double MIN_CERTAINTY = 0.60;
    //  For a wall that the press should not give.
    const double STRANGE = 0.002;
    //  Much less than it seems for tiles that are read wrong on their own: they often come together.
    const double PER_WRONG_TILE = std::exp(-1.0);
    const double WRONG_COUNT = 0.05;

    //  1, 2 or 4 layers is what the program reads for 2, 4 or 6.
    const auto looks_like = [](const MiningCell& cell, int layers){
        return cell.type == MiningCell::Type::Covered && cell.dirt == (layers == 2 ? 1 : layers == 4 ? 2 : 4);
    };

    //  Also look at later walls, so that the log says so when the press comes too late.
    uint64_t last = 0;
    for (const WallChance& chance : chances){
        last = std::max(last, 4 * chance.past);
    }

    std::optional<WallMatch> ret;
    double best = 0;
    double total = 0;
    Xorshift128 rng(state);
    for (uint64_t past = 0; past <= last; past++){
        WallForecast wall = forecast_wall(rng, version);
        rng.next();
        int wrong = 0;
        int seen = 0;
        for (int row = 0; row < MINING_ROWS; row++){
            for (int col = 0; col < MINING_COLS; col++){
                const bool hidden = col >= cursor.col && col <= cursor.col + 1
                    && row >= cursor.row - 1 && row <= cursor.row;
                if (!hidden){
                    seen++;
                    wrong += looks_like(cells[row][col], wall.layers[row][col]) ? 0 : 1;
                }
            }
        }
        double weight = STRANGE;
        for (const WallChance& chance : chances){
            if (chance.past == past){
                weight = std::max(weight, chance.weight);
            }
        }
        weight *= std::pow(PER_WRONG_TILE, wrong);
        if (announced_items > 0 && announced_items != (int)wall.items.size()){
            weight *= WRONG_COUNT;
        }
        total += weight;
        if (weight > best){
            best = weight;
            ret = WallMatch{past, 1 - (double)wrong / seen, 0, std::move(wall)};
        }
    }
    if (!ret){
        return std::nullopt;
    }
    ret->certainty = best / total;
    if (ret->agreement < MIN_AGREEMENT || ret->certainty < MIN_CERTAINTY){
        return std::nullopt;
    }
    return ret;
}


}
}
}
