/*  BDSP AutoStory - Town map
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP_AutoStoryTownMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

constexpr int TILES_PER_CELL = 32;

//  Most flights take 1 to 10.
constexpr size_t MAX_LOOKS = 90;
//  After this many the place may not be where our list has it: every other move
//  goes a cell aside, in no order, so that the search does not go in circles.
constexpr size_t LOOKS_STRAIGHT = 10;

TownMapCell cell_aside(size_t looks){
    if (looks <= LOOKS_STRAIGHT || looks % 2 == 0){
        return {0, 0};
    }
    const uint32_t mixed = ((uint32_t)looks * 2654435761u) >> 16;
    return {(int)(mixed % 3) - 1, (int)(mixed / 3 % 3) - 1};
}

//  The cells that the search looks at: more than the map has.
constexpr int COLUMNS = 32;
constexpr int ROWS = 32;

//  A press that does nothing, and one that goes two cells.
constexpr double LOST_PRESS = 0.08;
constexpr double LONG_PRESS = 0.02;
//  No name was read where there is one, and another name than there is.
constexpr double NAME_MISSED = 0.10;
constexpr double WRONG_NAME = 0.02;

}


TownMapCell TownMapPlace::first() const{
    return {corner.x / TILES_PER_CELL, corner.y / TILES_PER_CELL};
}
TownMapCell TownMapPlace::last() const{
    return {(corner.x + width - 1) / TILES_PER_CELL, (corner.y + height - 1) / TILES_PER_CELL};
}
TownMapCell TownMapPlace::closest(const TownMapCell& cell) const{
    const TownMapCell low = first();
    const TownMapCell high = last();
    return {std::clamp(cell.x, low.x, high.x), std::clamp(cell.y, low.y, high.y)};
}


//  From the maps' places in Diamond's world matrix
//  (Tools/SinnohStoryGen, story.json: "origin" and "size"); Mt. Coronet's
//  two slopes from the mountain's cells on the town map.
const std::vector<TownMapPlace>& town_map_places(){
    static const std::vector<TownMapPlace> places{
        {"AcuityLakefront", "Acuity Lakefront", {288, 192}, 64, 64},
        {"CanalaveCity", "Canalave City", {32, 704}, 32, 64},
        {"CelesticTown", "Celestic Town", {448, 512}, 32, 32},
        {"EternaCity", "Eterna City", {288, 512}, 64, 64},
        {"FloaromaTown", "Floaroma Town", {160, 640}, 32, 32},
        {"HearthomeCity", "Hearthome City", {448, 672}, 64, 64},
        {"JubilifeCity", "Jubilife City", {128, 736}, 64, 64},
        {"MtCoronetOutsideNorth", "Mt. Coronet", {384, 384}, 32, 224},
        {"MtCoronetOutsideSouth", "Mt. Coronet", {352, 608}, 32, 128},
        {"OreburghCity", "Oreburgh City", {256, 736}, 64, 64},
        {"PastoriaCity", "Pastoria City", {576, 800}, 64, 64},
        {"PokemonLeague", "Pokemon League", {832, 544}, 32, 64},
        {"Route201", "Route 201", {96, 839}, 64, 25},
        {"Route202", "Route 202", {159, 800}, 36, 32},
        {"Route203", "Route 203", {191, 740}, 61, 24},
        {"Route204North", "Route 204", {160, 672}, 32, 32},
        {"Route204South", "Route 204", {160, 704}, 32, 32},
        {"Route205North", "Route 205", {256, 512}, 32, 32},
        {"Route205South", "Route 205", {192, 576}, 32, 96},
        {"Route206", "Route 206", {288, 576}, 32, 128},
        {"Route207", "Route 207", {288, 704}, 64, 32},
        {"Route208", "Route 208", {384, 704}, 64, 32},
        {"Route209", "Route 209", {512, 672}, 64, 64},
        {"Route210North", "Route 210", {480, 512}, 96, 32},
        {"Route210South", "Route 210", {544, 544}, 32, 96},
        {"Route211East", "Route 211", {416, 512}, 32, 32},
        {"Route213", "Route 213", {640, 800}, 96, 64},
        {"Route214", "Route 214", {704, 640}, 32, 96},
        {"Route215", "Route 215", {576, 576}, 96, 32},
        {"Route216", "Route 216", {288, 384}, 96, 32},
        {"Route217", "Route 217", {288, 256}, 32, 128},
        {"Route218", "Route 218", {64, 736}, 64, 32},
        {"Route222", "Route 222", {736, 768}, 96, 32},
        {"Route223", "Route 223", {832, 608}, 32, 128},
        {"SandgemTown", "Sandgem Town", {160, 832}, 34, 32},
        {"SnowpointCity", "Snowpoint City", {352, 192}, 32, 64},
        {"SolaceonTown", "Solaceon Town", {544, 640}, 64, 32},
        {"SunyshoreCity", "Sunyshore City", {832, 736}, 64, 64},
        {"TwinleafTown", "Twinleaf Town", {96, 864}, 32, 32},
        {"ValleyWindworksOutside", "Valley Windworks", {224, 640}, 32, 32},
        {"ValorLakefront", "Valor Lakefront", {672, 736}, 64, 64},
        {"VeilstoneCity", "Veilstone City", {672, 576}, 64, 64},
        {"VerityLakefront", "Verity Lakefront", {64, 832}, 32, 32},
    };
    return places;
}
const TownMapPlace* town_map_place(std::string_view map){
    for (const TownMapPlace& place : town_map_places()){
        if (place.map == map){
            return &place;
        }
    }
    return nullptr;
}
bool town_map_name_matches(const std::string& read, std::string_view name){
    if (read.empty() || read == UNREAD_LOCATION || !location_banner_matches(read, std::string(name))){
        return false;
    }
    //  A few wrong letters are allowed, and that is all there is between
    //  "Acuity Lakefront" and "Verity Lakefront": no other name may be closer.
    auto letters_off = [&](std::string_view other){
        return OCR::levenshtein_distance(
            OCR::normalize_utf32(normalize_location_name(read)),
            OCR::normalize_utf32(normalize_location_name(std::string(other)))
        );
    };
    const size_t off = letters_off(name);
    const std::vector<TownMapPlace>& places = town_map_places();
    return std::none_of(places.begin(), places.end(), [&](const TownMapPlace& place){
        return place.name != name && location_banner_matches(read, std::string(place.name)) && letters_off(place.name) < off;
    });
}

std::optional<TownMapCell> town_map_cell(const Pokemon::GridPose& pose){
    const TownMapPlace* place = town_map_place(pose.map);
    if (place == nullptr || pose.tiles.empty()){
        return std::nullopt;
    }
    if (pose.map.starts_with("MtCoronet")){
        const TownMapCell low = place->first();
        const TownMapCell high = place->last();
        return TownMapCell{(low.x + high.x) / 2, (low.y + high.y) / 2};
    }
    const Pokemon::TilePos& tile = pose.tiles.front();
    return TownMapCell{(place->corner.x + tile.x) / TILES_PER_CELL, (place->corner.y + tile.y) / TILES_PER_CELL};
}


TownMapSearch::TownMapSearch(std::optional<TownMapCell> start, const TownMapPlace& target)
    : m_target(target)
    , m_cell(start)
    , m_chance((size_t)(COLUMNS * ROWS), 1.0)
{
    if (!start){
        return;
    }
    //  Around the player: the cursor can start a cell or two away.
    for (int y = 0; y < ROWS; y++){
        for (int x = 0; x < COLUMNS; x++){
            const int distance = std::abs(x - start->x) + std::abs(y - start->y);
            m_chance[(size_t)(y * COLUMNS + x)] = std::max(1e-6, std::pow(0.3, distance));
        }
    }
}

TownMapCell TownMapSearch::likeliest() const{
    TownMapCell best;
    double best_chance = -1;
    for (int y = 0; y < ROWS; y++){
        for (int x = 0; x < COLUMNS; x++){
            const TownMapCell cell{x, y};
            const double chance = m_chance[(size_t)(y * COLUMNS + x)];
            if (chance > best_chance && !(m_target.closest(cell) == cell)){
                best = cell;
                best_chance = chance;
            }
        }
    }
    return best;
}

//  One press: "step" is a cell to one side.
void TownMapSearch::moved(const TownMapCell& step){
    std::vector<double> after(m_chance.size(), 0.0);
    auto add = [&](int x, int y, double chance){
        const int to_x = std::clamp(x, 0, COLUMNS - 1);
        const int to_y = std::clamp(y, 0, ROWS - 1);
        after[(size_t)(to_y * COLUMNS + to_x)] += chance;
    };
    for (int y = 0; y < ROWS; y++){
        for (int x = 0; x < COLUMNS; x++){
            const double chance = m_chance[(size_t)(y * COLUMNS + x)];
            add(x, y, chance * LOST_PRESS);
            add(x + step.x, y + step.y, chance * (1 - LOST_PRESS - LONG_PRESS));
            add(x + 2 * step.x, y + 2 * step.y, chance * LONG_PRESS);
        }
    }
    m_chance = std::move(after);
}

void TownMapSearch::take_name(const std::string& read){
    //  The cells with a name of ours, and those whose name was read.
    std::vector<bool> named(m_chance.size(), false);
    std::vector<bool> right(m_chance.size(), false);
    bool known = false;
    for (const TownMapPlace& place : town_map_places()){
        const bool match = town_map_name_matches(read, place.name);
        known |= match;
        for (int y = place.first().y; y <= place.last().y; y++){
            for (int x = place.first().x; x <= place.last().x; x++){
                named[(size_t)(y * COLUMNS + x)] = true;
                right[(size_t)(y * COLUMNS + x)] = match;
            }
        }
    }
    double sum = 0;
    for (size_t c = 0; c < m_chance.size(); c++){
        if (known){
            m_chance[c] *= right[c] ? 1.0 : WRONG_NAME;
        }else if (named[c]){
            //  Nothing, or a place that is not in our list.
            m_chance[c] *= read.empty() ? NAME_MISSED : WRONG_NAME;
        }
        sum += m_chance[c];
    }
    for (double& chance : m_chance){
        chance = std::max(1e-9, chance / sum);
    }
}

TownMapSearch::Move TownMapSearch::next(const std::string& read){
    if (read == UNREAD_LOCATION){
        //  One move, counted from the player's cell.
        if (m_looks++ > 0){
            return {.kind = Move::Kind::ARRIVED};
        }
        if (!m_cell){
            return {.kind = Move::Kind::GIVE_UP};
        }
        const TownMapCell from = *m_cell;
        m_cell = m_target.closest(from);
        return {.kind = Move::Kind::GO, .right = m_cell->x - from.x, .down = m_cell->y - from.y};
    }
    if (town_map_name_matches(read, m_target.name)){
        return {.kind = Move::Kind::ARRIVED};
    }
    if (m_looks++ >= MAX_LOOKS){
        return {.kind = Move::Kind::GIVE_UP};
    }
    take_name(read);
    const TownMapCell from = likeliest();
    const TownMapCell straight = m_target.closest(from);
    const TownMapCell aside = cell_aside(m_looks);
    m_cell = TownMapCell{straight.x + aside.x, straight.y + aside.y};
    if (*m_cell == from){
        m_cell = straight;
    }
    const Move move{.kind = Move::Kind::GO, .right = m_cell->x - from.x, .down = m_cell->y - from.y};
    for (int c = 0; c < std::abs(move.right); c++){
        moved({move.right < 0 ? -1 : 1, 0});
    }
    for (int c = 0; c < std::abs(move.down); c++){
        moved({0, move.down < 0 ? -1 : 1});
    }
    return move;
}


}
}
}
