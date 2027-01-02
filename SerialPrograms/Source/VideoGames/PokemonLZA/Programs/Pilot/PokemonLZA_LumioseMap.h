/*  PokemonLZA - Lumiose City
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The whole city as the program knows it beforehand: what every square metre
 *  is, and where the ladders, the lifts, the places to fly to and the wild
 *  zones are. Written by SerialPrograms/Tools/LZAStoryGen.
 *
 *  Places are in the metres that the game itself counts in, with the corner of
 *  the city at the north west: the game's x and z grow to the west and to the
 *  north and are below 0 in the city, so east = -x and south = -z.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_LumioseMap_H
#define PokemonAutomation_PokemonLZA_LumioseMap_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "PokemonLZA_CityMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  The files of CityData/, name and text (cmake/EmbedTextFiles.cmake).
const std::vector<std::pair<std::string, std::string>>& lumiose_city_json();


class LumioseMap{
public:
    //  What a look at the minimap can tell apart on the known map.
    enum class Kind : uint8_t{
        UNKNOWN,
        OPEN,
        ZONE,
        BUILDING,
        WATER,
        OUTSIDE,
    };
    struct FlyPoint{
        std::string name;
        CityPoint place;
        bool pokemon_center = false;
    };
    struct Ladder{
        CityPoint place;
        //  Which way the player looks while climbing it, 0 = north. None when
        //  the map does not tell which side its foot is on.
        std::optional<double> degrees;
    };
    struct WildZone{
        int number = 0;
        CityPoint middle;
        int lowest_level = 0;
        int highest_level = 0;
    };
    struct Located{
        CityPoint place;
        //  The share of the minimap that fits there, and at the best place that
        //  is not next to it.
        double fit = 0;
        double next_fit = 0;

        //  Nowhere else fits nearly as well.
        bool certain() const;
    };

    //  Throws ParseException for a file that is not whole.
    explicit LumioseMap(const std::string& json);

    //  The one that is built into the program.
    static const LumioseMap& instance();

    //  OUTSIDE for a place that is not on the map.
    MinimapGround ground(int east, int south) const;

    //  Drawn as a building, and the player walks through it all the same: an arch.
    bool passage(int east, int south) const;

    //  The outline of a building, or a railing: a LINE that nobody walks through.
    //  The minimap does not tell it from a curb.
    bool wall(int east, int south) const;

    //  Ground with buildings and walls all around it, that nobody walks out of
    //  except through a gate or a tunnel that the map draws as a building.
    class Yard{
    public:
        bool has(const CityPoint& place) const;

    private:
        friend class LumioseMap;
        const LumioseMap* m_city = nullptr;
        //  Sorted.
        std::vector<size_t> m_squares;
    };
    //  The one that `place` is in. None in the streets and on a building.
    std::optional<Yard> yard(const CityPoint& place) const;

    //  Where in the city `view` is. None when too little of it reads.
    std::optional<Located> locate(const MinimapView& view) const;

    const std::vector<Ladder>& ladders() const{ return m_ladders; }
    const std::vector<CityPoint>& holovators() const{ return m_holovators; }
    const std::vector<FlyPoint>& fly_points() const{ return m_fly_points; }
    const std::vector<WildZone>& wild_zones() const{ return m_wild_zones; }

    int left() const{ return m_left; }
    int top() const{ return m_top; }
    int width() const{ return m_width; }
    int height() const{ return m_height; }

private:
    char letter(int east, int south) const;
    //  In m_letters: the nearest one to `place` that a player can stand on.
    std::optional<size_t> open_square(const CityPoint& place) const;

    //  Around the map in `m_fitting`, so that nothing of a look falls beside it.
    static constexpr int MARGIN = MinimapView::RADIUS + 1;

    int m_left = 0;
    int m_top = 0;
    int m_width = 0;
    int m_height = 0;
    //  The letters of the file, row after row.
    std::string m_letters;
    //  For each Kind, of every metre of the map and of MARGIN around it: 1 where
    //  that kind on the minimap fits. For UNKNOWN: 1 where the map does not tell.
    std::array<std::vector<uint8_t>, (size_t)Kind::OUTSIDE + 1> m_fitting;
    std::vector<Ladder> m_ladders;
    std::vector<CityPoint> m_holovators;
    std::vector<FlyPoint> m_fly_points;
    std::vector<WildZone> m_wild_zones;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
