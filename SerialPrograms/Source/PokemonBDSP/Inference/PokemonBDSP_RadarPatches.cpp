/*  Radar Patches
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include "Common/Cpp/PrettyPrint.h"
#include "PokemonBDSP_RadarPatches.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  Points per tile in each direction.
constexpr int SAMPLES = 20;
constexpr int COLUMNS = RADAR_SIDE * SAMPLES;
constexpr int TILES = RADAR_SIDE * RADAR_SIDE;

//  Every point is compared with the average of what is up to this many points around it, so that
//  the shadow of a cloud and a change of the whole picture don't count as movement.
constexpr int AROUND = 3;

//  The blades stand up from the ground, so they show a bit higher than the tile itself.
constexpr double LIFT = 0.15;

const size_t MIN_FRAMES = 12;

//  A tile that moves counts as a patch from this part of the contrast of the grass.
const double MIN_MOTION = 0.20;
//  And at least this much in brightness, from 0 to 255.
const double MIN_MOTION_LEVELS = 1.2;
//  And this many times more than how much the other tiles differ among each other.
const double MIN_MOTION_SPREADS = 8;

//  It is still when it moves less than this part of its strongest movement...
const double QUIET = 0.35;
//  ...and it must be still for this long in one go.
const double MIN_QUIET_SECONDS = 0.5;
//  It must move for at least this long in total.
const double MIN_MOVING_SECONDS = 0.15;

//  Parts of the movement of a patch.
const double SPILL_OVER = 0.6;      //  Less than this next to a patch is the patch's own blades,
const double SPILL_UP = 0.8;        //  which stand up in front of the tiles above it.
const double PASSING_BY = 0.4;      //  More than this at another moment is something that walks.
const double PASSING_SECONDS = 0.15;

//  How far the middle of the movement may be from the middle of the tile, in tiles.
const double MAX_OFF_CENTER = 0.27;

//  In one ring, the strongest must be this many times stronger than the next one.
const double RING_LEAD = 1.6;

//  With more moving tiles than this, it is something else, such as rain or a moving camera.
const size_t MAX_MOVING_TILES = 14;

//  A shiny patch gets this much lighter on average, and this part of it turns nearly white.
const double MIN_GLOW = 12;
const double MIN_WHITE_PART = 0.04;
const int WHITE_RISE = 60;


int tile_index(int dx, int dy){
    return (dy + RADAR_REACH) * RADAR_SIDE + dx + RADAR_REACH;
}
TileOffset tile_at(int index){
    return {index % RADAR_SIDE - RADAR_REACH, index / RADAR_SIDE - RADAR_REACH};
}

double median(std::vector<double> values){
    if (values.empty()){
        return 0;
    }
    auto middle = values.begin() + (ptrdiff_t)(values.size() / 2);
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}
//  The average of the highest "part" of the values, and of at least "at_least" of them.
double top_average(std::vector<double> values, double part, size_t at_least){
    if (values.empty()){
        return 0;
    }
    size_t count = std::max((size_t)std::ceil((double)values.size() * part), at_least);
    count = std::min(count, values.size());
    std::partial_sort(values.begin(), values.begin() + (ptrdiff_t)count, values.end(), std::greater<double>());
    double sum = 0;
    for (size_t c = 0; c < count; c++){
        sum += values[c];
    }
    return sum / (double)count;
}

struct Tile{
    bool watched = false;
    //  The points of this tile in the sampled picture. None behind the player.
    std::vector<uint32_t> points;

    //  Per frame.
    std::vector<double> motion;
    std::vector<double> glow;
    std::vector<double> white_part;

    double contrast = 0;
    double strongest = 0;
    double when = 0;        //  The middle of its movement, in seconds.
};


//  The average brightness around every point.
class Surroundings{
public:
    //  Points that are not "usable" are left out.
    explicit Surroundings(std::vector<uint8_t> usable)
        : m_usable(std::move(usable))
        , m_counts(sum_up(nullptr))
    {}

    std::vector<float> averages(const std::vector<uint8_t>& luma) const{
        const std::vector<uint32_t> sums = sum_up(&luma);
        std::vector<float> ret(luma.size());
        for (int row = 0; row < COLUMNS; row++){
            for (int column = 0; column < COLUMNS; column++){
                //  As far to one side as to the other, so that a slope averages out.
                const int side = std::min({AROUND, column, COLUMNS - 1 - column});
                const int up = std::min({AROUND, row, COLUMNS - 1 - row});
                const uint32_t sum = box(sums, column - side, row - up, column + side, row + up);
                const uint32_t points = box(m_counts, column - side, row - up, column + side, row + up);
                ret[(size_t)(row * COLUMNS + column)] = points == 0 ? 1.0f : std::max((float)sum / (float)points, 1.0f);
            }
        }
        return ret;
    }

private:
    static constexpr int STRIDE = COLUMNS + 1;

    //  The sum of everything above and to the left of each point.
    std::vector<uint32_t> sum_up(const std::vector<uint8_t>* luma) const{
        std::vector<uint32_t> sums((size_t)(STRIDE * STRIDE));
        for (int row = 0; row < COLUMNS; row++){
            uint32_t line = 0;
            for (int column = 0; column < COLUMNS; column++){
                const size_t index = (size_t)(row * COLUMNS + column);
                if (m_usable[index]){
                    line += luma == nullptr ? 1 : (*luma)[index];
                }
                sums[(size_t)((row + 1) * STRIDE + column + 1)] = sums[(size_t)(row * STRIDE + column + 1)] + line;
            }
        }
        return sums;
    }
    static uint32_t box(const std::vector<uint32_t>& sums, int left, int top, int right, int bottom){
        return sums[(size_t)((bottom + 1) * STRIDE + right + 1)] + sums[(size_t)(top * STRIDE + left)]
            - sums[(size_t)((bottom + 1) * STRIDE + left)] - sums[(size_t)(top * STRIDE + right + 1)];
    }

private:
    const std::vector<uint8_t> m_usable;
    const std::vector<uint32_t> m_counts;
};

}


std::string RadarPatch::to_string() const{
    return tile.to_string() + " (ring " + std::to_string(tile.ring())
        + ", strength " + tostr_fixed(strength, 2)
        + ", glow " + tostr_fixed(glow, 0) + (sparkle ? ", SPARKLES" : "") + ")";
}

double RadarReading::motion_at(TileOffset tile) const{
    return tile.ring() > RADAR_REACH ? -1 : motion[(size_t)tile_index(tile.dx, tile.dy)];
}
bool RadarReading::has_sparkle() const{
    for (const RadarPatch& patch : patches){
        if (patch.sparkle){
            return true;
        }
    }
    return false;
}
RadarReading RadarReading::moved(TileOffset step) const{
    RadarReading ret = *this;
    ret.patches.clear();
    for (RadarPatch patch : patches){
        patch.tile = {patch.tile.dx - step.dx, patch.tile.dy - step.dy};
        if (0 < patch.tile.ring() && patch.tile.ring() <= RADAR_REACH){
            ret.patches.emplace_back(patch);
        }
    }
    for (int t = 0; t < TILES; t++){
        const TileOffset place = tile_at(t);
        ret.motion[(size_t)t] = motion_at({place.dx + step.dx, place.dy + step.dy});
    }
    return ret;
}
std::string RadarReading::to_string() const{
    std::string str;
    for (const RadarPatch& patch : patches){
        str += str.empty() ? "" : "; ";
        str += patch.to_string();
    }
    if (str.empty()){
        str = "No shaking patches";
    }
    if (!note.empty()){
        str += " [" + note + "]";
    }
    return str + " in " + std::to_string(frames) + " pictures.";
}


RadarPatchesReader::RadarPatchesReader(const TileGrid& grid)
    : m_grid(grid)
{}
void RadarPatchesReader::clear(){
    m_frames.clear();
}
void RadarPatchesReader::add_frame(const ImageViewRGB32& frame, double seconds){
    if (!frame){
        return;
    }
    if (!m_sampler || !m_sampler->fits(frame)){
        m_frames.clear();
        m_sampler = std::make_unique<TileSampler>(
            m_grid, -RADAR_REACH, RADAR_REACH, -RADAR_REACH, RADAR_REACH, SAMPLES, LIFT,
            frame.width(), frame.height()
        );
    }
    Frame& added = m_frames.emplace_back();
    added.seconds = seconds;
    m_sampler->read(frame, added.luma, &added.white);
}


RadarReading RadarPatchesReader::read(const GrassArea& grass) const{
    RadarReading ret;
    ret.frames = m_frames.size();
    if (m_frames.size() < MIN_FRAMES){
        ret.note = "too few pictures";
        return ret;
    }
    const size_t size = m_frames[0].luma.size();

    //  Leave out pictures that are much darker or lighter than the rest, such as while the game
    //  fades in.
    std::vector<const Frame*> frames;
    {
        std::vector<double> averages;
        for (const Frame& frame : m_frames){
            uint64_t sum = 0;
            for (uint8_t value : frame.luma){
                sum += value;
            }
            averages.emplace_back((double)sum / (double)size);
        }
        const double usual = median(averages);
        for (size_t c = 0; c < m_frames.size(); c++){
            if (0.7 * usual < averages[c] && averages[c] < 1.4 * usual){
                frames.emplace_back(&m_frames[c]);
            }
        }
    }
    if (frames.size() < MIN_FRAMES){
        ret.note = "the brightness changes too much";
        return ret;
    }
    const size_t count = frames.size();
    const double length = frames.back()->seconds - frames.front()->seconds;
    if (length <= 0){
        ret.note = "too few pictures";
        return ret;
    }
    const double seconds_per_frame = length / (double)(count - 1);

    //  How everything looks at rest: the middle value over time of every point.
    std::vector<uint8_t> rest_luma(size);
    std::vector<uint8_t> rest_white(size);
    {
        std::vector<uint8_t> values(count);
        auto middle = values.begin() + (ptrdiff_t)(count / 2);
        for (size_t c = 0; c < size; c++){
            for (size_t f = 0; f < count; f++){
                values[f] = frames[f]->luma[c];
            }
            std::nth_element(values.begin(), middle, values.end());
            rest_luma[c] = *middle;
            for (size_t f = 0; f < count; f++){
                values[f] = frames[f]->white[c];
            }
            std::nth_element(values.begin(), middle, values.end());
            rest_white[c] = *middle;
        }
    }

    //  The tiles to look at: grass, and not behind the player.
    std::vector<Tile> tiles((size_t)TILES);
    std::vector<int> watched;
    std::vector<uint8_t> usable(size, 1);
    for (int index = 0; index < (int)size; index++){
        const double ground_x = (index % COLUMNS + 0.5) / SAMPLES - RADAR_REACH - 0.5;
        const double ground_y = (index / COLUMNS + 0.5) / SAMPLES - RADAR_REACH - 0.5 - LIFT;
        usable[(size_t)index] = !m_sampler->outside()[(size_t)index] && !covered_by_player(ground_x, ground_y);
    }
    for (int t = 0; t < TILES; t++){
        const TileOffset place = tile_at(t);
        if (place.ring() == 0 || !grass.contains(place.dx, place.dy)){
            continue;
        }
        Tile& tile = tiles[(size_t)t];
        for (int y = 0; y < SAMPLES; y++){
            for (int x = 0; x < SAMPLES; x++){
                const int column = (place.dx + RADAR_REACH) * SAMPLES + x;
                const int row = (place.dy + RADAR_REACH) * SAMPLES + y;
                const uint32_t index = (uint32_t)(row * COLUMNS + column);
                if (usable[index]){
                    tile.points.emplace_back(index);
                }
            }
        }
        tile.watched = tile.points.size() >= (size_t)(SAMPLES * SAMPLES) * 6 / 10;
        if (tile.watched){
            watched.emplace_back(t);
        }
    }
    if (watched.size() < 8){
        ret.note = "too little grass in view";
        return ret;
    }

    //  How much each tile differs from how it looks at rest, in every picture.
    const Surroundings surroundings(std::move(usable));
    const std::vector<float> rest_around = surroundings.averages(rest_luma);
    for (int t : watched){
        Tile& tile = tiles[(size_t)t];
        for (uint32_t p : tile.points){
            tile.contrast += std::abs(rest_luma[p] - rest_around[p]);
        }
        tile.contrast /= (double)tile.points.size();
    }
    for (const Frame* frame : frames){
        const std::vector<float> around = surroundings.averages(frame->luma);
        for (int t : watched){
            Tile& tile = tiles[(size_t)t];
            double moved = 0;
            int64_t white = 0;
            size_t whites = 0;
            for (uint32_t p : tile.points){
                moved += std::abs(frame->luma[p] - rest_luma[p] * around[p] / rest_around[p]);
                white += frame->white[p] - rest_white[p];
                whites += frame->white[p] >= rest_white[p] + WHITE_RISE;
            }
            const double points = (double)tile.points.size();
            tile.motion.emplace_back(moved / points);
            tile.glow.emplace_back((double)white / points);
            tile.white_part.emplace_back((double)whites / points);
        }
    }

    //  Take off what all tiles have in common: noise, and light that changes everywhere.
    for (size_t f = 0; f < count; f++){
        std::vector<double> motions, glows;
        for (int t : watched){
            motions.emplace_back(tiles[(size_t)t].motion[f]);
            glows.emplace_back(tiles[(size_t)t].glow[f]);
        }
        const double motion = median(motions);
        const double glow = median(glows);
        for (int t : watched){
            Tile& tile = tiles[(size_t)t];
            tile.motion[f] = std::max(tile.motion[f] - motion, 0.);
            tile.glow[f] = std::max(tile.glow[f] - glow, 0.);
        }
    }

    std::vector<double> strongests, contrasts;
    for (int t : watched){
        Tile& tile = tiles[(size_t)t];
        tile.strongest = top_average(tile.motion, 0.15, 3);
        double weight = 0;
        for (size_t f = 0; f < count; f++){
            const double motion = tile.motion[f] >= QUIET * tile.strongest ? tile.motion[f] : 0;
            weight += motion;
            tile.when += motion * frames[f]->seconds;
        }
        tile.when = weight > 0 ? tile.when / weight : 0;
        strongests.emplace_back(tile.strongest);
        contrasts.emplace_back(tile.contrast);
    }
    const double usual_motion = median(strongests);
    const double contrast = std::max(median(contrasts), 1.);
    std::vector<double> spreads;
    for (double value : strongests){
        spreads.emplace_back(std::abs(value - usual_motion));
    }
    const double threshold = std::max({
        MIN_MOTION * contrast,
        MIN_MOTION_LEVELS,
        usual_motion + MIN_MOTION_SPREADS * median(spreads),
        3 * usual_motion,
    });

    size_t moving = 0;
    for (int t : watched){
        ret.motion[(size_t)t] = tiles[(size_t)t].strongest / threshold;
        moving += tiles[(size_t)t].strongest >= threshold;
    }
    if (moving > MAX_MOVING_TILES){
        ret.note = "too much moves";
        return ret;
    }

    auto for_neighbors = [&](int t, auto&& action){
        const TileOffset place = tile_at(t);
        for (int dy = -1; dy <= 1; dy++){
            for (int dx = -1; dx <= 1; dx++){
                const TileOffset next{place.dx + dx, place.dy + dy};
                if ((dx != 0 || dy != 0) && next.ring() <= RADAR_REACH){
                    const int i = tile_index(next.dx, next.dy);
                    if (tiles[(size_t)i].watched){
                        action(tiles[(size_t)i], dy);
                    }
                }
            }
        }
    };

    auto add_note = [&](const TileOffset& place, const char* reason){
        ret.note += ret.note.empty() ? "" : "; ";
        ret.note += place.to_string() + ": " + reason;
    };

    for (int t : watched){
        const Tile& tile = tiles[(size_t)t];
        const TileOffset place = tile_at(t);
        if (tile.strongest < threshold){
            continue;
        }

        //  The blades of a stronger patch next to it, or something that walks past.
        bool spill_over = false;
        bool passing_by = false;
        for_neighbors(t, [&](const Tile& next, int down){
            spill_over |= tile.strongest < (down > 0 ? SPILL_UP : SPILL_OVER) * next.strongest;
            passing_by |= next.strongest > PASSING_BY * tile.strongest
                && next.strongest >= threshold
                && std::abs(next.when - tile.when) > PASSING_SECONDS;
        });
        if (spill_over){
            continue;
        }
        if (passing_by){
            add_note(place, "something passes by");
            continue;
        }

        //  It must move and then stand still again.
        size_t moving_frames = 0;
        size_t quiet_frames = 0;
        size_t longest_quiet = 0;
        for (double motion : tile.motion){
            if (motion < QUIET * tile.strongest){
                quiet_frames++;
                longest_quiet = std::max(longest_quiet, quiet_frames);
            }else{
                quiet_frames = 0;
                moving_frames++;
            }
        }
        if ((double)moving_frames * seconds_per_frame < MIN_MOVING_SECONDS || moving_frames < 3){
            add_note(place, "too short");
            continue;
        }
        if ((double)longest_quiet * seconds_per_frame < MIN_QUIET_SECONDS){
            add_note(place, "it keeps moving");
            continue;
        }

        //  It must move in the middle of the tile.
        double weight = 0;
        double center_x = 0;
        double center_y = 0;
        {
            std::vector<std::pair<uint32_t, double>> points;
            std::vector<double> amounts;
            for (uint32_t p : tile.points){
                double sum = 0;
                for (size_t f = 0; f < count; f++){
                    if (tile.motion[f] >= QUIET * tile.strongest){
                        sum += std::abs((double)frames[f]->luma[p] - rest_luma[p]);
                    }
                }
                points.emplace_back(p, sum);
                amounts.emplace_back(sum);
            }
            //  Part of it is noise, which is everywhere and would hide that it is off center.
            auto low = amounts.begin() + (ptrdiff_t)(amounts.size() / 4);
            std::nth_element(amounts.begin(), low, amounts.end());
            for (const auto& point : points){
                const double amount = std::max(point.second - *low, 0.);
                weight += amount;
                center_x += amount * ((int)point.first % COLUMNS % SAMPLES + 0.5);
                center_y += amount * ((int)point.first / COLUMNS % SAMPLES + 0.5);
            }
        }
        if (weight <= 0){
            continue;
        }
        center_x = center_x / weight / SAMPLES - 0.5;
        center_y = center_y / weight / SAMPLES - 0.5;
        if (std::max(std::abs(center_x), std::abs(center_y)) > MAX_OFF_CENTER){
            add_note(place, "not in the middle of a tile");
            continue;
        }

        RadarPatch patch;
        patch.tile = place;
        patch.strength = tile.strongest / contrast;
        patch.glow = top_average(tile.glow, 0, 2);
        patch.sparkle = patch.glow >= MIN_GLOW && top_average(tile.white_part, 0, 2) >= MIN_WHITE_PART;
        ret.patches.emplace_back(patch);
    }

    //  At most one per ring.
    std::vector<RadarPatch> kept;
    for (int ring = 1; ring <= RADAR_REACH; ring++){
        const RadarPatch* best = nullptr;
        const RadarPatch* second = nullptr;
        for (const RadarPatch& patch : ret.patches){
            if (patch.tile.ring() != ring){
                continue;
            }
            if (best == nullptr || patch.strength > best->strength){
                second = best;
                best = &patch;
            }else if (second == nullptr || patch.strength > second->strength){
                second = &patch;
            }
        }
        if (best == nullptr){
            continue;
        }
        if (second != nullptr && best->strength < RING_LEAD * second->strength){
            ret.note += ret.note.empty() ? "" : "; ";
            ret.note += "ring " + std::to_string(ring) + ": two patches, "
                + best->tile.to_string() + " and " + second->tile.to_string();
            continue;
        }
        kept.emplace_back(*best);
    }
    ret.patches = std::move(kept);

    ret.settled = true;
    const size_t last = std::max((size_t)std::ceil(0.4 / seconds_per_frame), (size_t)3);
    for (const RadarPatch& patch : ret.patches){
        const Tile& tile = tiles[(size_t)tile_index(patch.tile.dx, patch.tile.dy)];
        for (size_t f = count - std::min(last, count); f < count; f++){
            ret.settled &= tile.motion[f] < QUIET * tile.strongest;
        }
    }
    return ret;
}


}
}
}
