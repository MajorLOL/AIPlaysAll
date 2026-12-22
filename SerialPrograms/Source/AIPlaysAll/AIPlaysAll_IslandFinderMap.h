/*  AIPlaysAll Island Finder: how good an island is, from its map
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Animal Crossing: New Horizons offers four islands at the start of a new
 *  game, each as a small map. This reads one of those maps and says six
 *  things about it, each with a score of 0 to 1 and a yes or no:
 *
 *    - Rocks by the coast: one complete large rock at the side of the
 *      island, or one at each side, and no loose small ones.
 *    - Airport and plaza: both near the middle, the exit of the airport in
 *      line with the plaza, and not too close together.
 *    - Peninsula: a compact block of land that sticks out at the west or the
 *      east side.
 *    - Secret beach: the small beach in the north is near a side.
 *    - Beach: the south coast is an even line.
 *    - River mouths: two, and not both in the south.
 *
 *  This is a C++ version of vision_service/analyzer.py (r28) of
 *  island-finder (https://github.com/loopwic/island-finder), MIT License,
 *  Copyright (c) 2026 Island Finder contributors: see
 *  Licenses/island-finder-MIT.txt. The numbers in it are that project's,
 *  measured on a Switch 2 at 1080p.
 *
 *  It has no Qt and no controller.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_IslandFinderMap_H
#define PokemonAutomation_AIPlaysAll_IslandFinderMap_H

#include <array>
#include <cstddef>
#include <string>
#include <opencv2/core/mat.hpp>

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class IslandFactor : size_t{
    ROCKS,
    AIRPORT_PLAZA,
    PENINSULA,
    SECRET_BEACH,
    BEACH_SHAPE,
    RIVER_MOUTHS,
};
constexpr size_t ISLAND_FACTORS = 6;

//  "airport and plaza"
const char* island_factor_name(IslandFactor factor);

struct IslandFactorResult{
    double score = 0;
    bool passed = false;
    std::string summary;
};

struct IslandMapResult{
    //  How sure it is that this is a map at all, from the colours.
    double confidence = 0;
    std::array<IslandFactorResult, ISLAND_FACTORS> factors;

    const IslandFactorResult& operator[](IslandFactor factor) const{
        return factors[(size_t)factor];
    }
};

//  Which of the six the island must have.
using IslandWishes = std::array<bool, ISLAND_FACTORS>;

struct IslandVerdict{
    //  Every wish is met, and the picture is clear enough to say so.
    bool passed = false;
    //  0 to 1, from the wishes alone.
    double score = 0;
};


//  Reads one map: the picture of one of the four, in BGR.
IslandMapResult read_island_map(const cv::Mat& bgr);

IslandVerdict judge_island(const IslandMapResult& map, const IslandWishes& wishes);

//  One line for the log: "rocks 100, airport and plaza 34 (no), ...".
std::string describe_island(const IslandMapResult& map, const IslandWishes& wishes);


}
}
#endif
