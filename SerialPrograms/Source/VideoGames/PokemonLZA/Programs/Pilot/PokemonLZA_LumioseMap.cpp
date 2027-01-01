/*  PokemonLZA - Lumiose City
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <set>
#include <string_view>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "PokemonLZA_LumioseMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  Of the letters of the map.
constexpr char PASSAGE = 'p';
constexpr char WALL = 'x';
constexpr char OUTSIDE_LETTER = 'o';

MinimapGround ground_of(char letter){
    switch (letter){
    case 's': return MinimapGround::STREET;
    case 'g': return MinimapGround::GRASS;
    case 'z': return MinimapGround::ZONE;
    case 'b':
    case PASSAGE: return MinimapGround::BUILDING;
    case 'w': return MinimapGround::WATER;
    case 'l':
    case WALL: return MinimapGround::LINE;
    case OUTSIDE_LETTER: return MinimapGround::OUTSIDE;
    default:
        throw ParseException(std::format("The map of Lumiose City has a \"{}\" in it.", letter));
    }
}

bool is_open(char letter){
    return letter == 's' || letter == 'g' || letter == 'z' || letter == 'l' || letter == PASSAGE;
}

//  "s12b=40": 12 of street, 1 of building, 40 as in the row above.
void unpack_row(std::string_view packed, size_t width, std::string& letters){
    const size_t begin = letters.size();
    for (size_t c = 0; c < packed.size();){
        const char letter = packed[c++];
        size_t length = 0;
        while (c < packed.size() && packed[c] >= '0' && packed[c] <= '9'){
            length = length * 10 + (size_t)(packed[c++] - '0');
        }
        length = std::max<size_t>(length, 1);
        if (letters.size() - begin + length > width || (letter == '=' && begin < width)){
            throw ParseException("A row of the map of Lumiose City does not fit.");
        }
        for (; length > 0; length--){
            letters.push_back(letter == '=' ? letters[letters.size() - width] : letter);
        }
    }
    if (letters.size() - begin != width){
        throw ParseException("A row of the map of Lumiose City is too short.");
    }
}

CityPoint read_place(const JsonValue& value){
    const JsonArray& place = value.to_array_throw();
    if (place.size() < 2){
        throw ParseException("A place on the map of Lumiose City is two numbers.");
    }
    return {place[0].to_double_throw(), place[1].to_double_throw()};
}


using Kind = LumioseMap::Kind;

Kind kind_of(MinimapGround ground){
    switch (ground){
    case MinimapGround::STREET:
    case MinimapGround::GRASS:
    case MinimapGround::BATTLE:
        return Kind::OPEN;
    case MinimapGround::ZONE:
        return Kind::ZONE;
    case MinimapGround::BUILDING:
        return Kind::BUILDING;
    case MinimapGround::WATER:
        return Kind::WATER;
    case MinimapGround::OUTSIDE:
        return Kind::OUTSIDE;
    case MinimapGround::UNKNOWN:
    case MinimapGround::LINE:
    case MinimapGround::FENCE:
        return Kind::UNKNOWN;
    }
    return Kind::UNKNOWN;
}

struct Sample{
    int east;
    int south;
    Kind kind;
};

std::vector<Sample> samples_of(const MinimapView& view, int apart){
    std::vector<Sample> samples;
    for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down += apart){
        for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right += apart){
            if (const Kind kind = kind_of(view.at(right, down)); kind != Kind::UNKNOWN){
                samples.emplace_back(Sample{right, down, kind});
            }
        }
    }
    return samples;
}

} // namespace


bool LumioseMap::Located::certain() const{
    constexpr double GOOD = 0.86;
    constexpr double BETTER = 0.06;
    return fit >= GOOD && fit - next_fit >= BETTER;
}


LumioseMap::LumioseMap(const std::string& json){
    const JsonValue parsed = parse_json(json);
    const JsonObject& map = parsed.to_object_throw();
    m_left = (int)map.get_integer_throw("left");
    m_top = (int)map.get_integer_throw("top");
    m_width = (int)map.get_integer_throw("width");
    const JsonArray& rows = map.get_array_throw("rows");
    m_height = (int)rows.size();
    m_letters.reserve((size_t)m_width * rows.size());
    for (const JsonValue& row : rows){
        unpack_row(row.to_string_throw(), (size_t)m_width, m_letters);
    }
    m_kinds.assign((size_t)(m_width + 2 * MARGIN) * (size_t)(m_height + 2 * MARGIN), Kind::OUTSIDE);
    for (int row = 0; row < m_height; row++){
        for (int column = 0; column < m_width; column++){
            m_kinds[(size_t)(row + MARGIN) * (size_t)(m_width + 2 * MARGIN) + (size_t)(column + MARGIN)] =
                kind_of(ground_of(m_letters[(size_t)row * (size_t)m_width + (size_t)column]));
        }
    }
    for (const JsonValue& ladder : map.get_array_throw("ladders")){
        const JsonArray& numbers = ladder.to_array_throw();
        m_ladders.push_back(Ladder{
            .place = read_place(ladder),
            .degrees = numbers.size() > 2 ? std::optional<double>(numbers[2].to_double_throw()) : std::nullopt,
        });
    }
    for (const JsonValue& holovator : map.get_array_throw("holovators")){
        m_holovators.push_back(read_place(holovator));
    }
    for (const JsonValue& value : map.get_array_throw("fly_points")){
        const JsonObject& point = value.to_object_throw();
        m_fly_points.push_back(FlyPoint{
            .name = point.get_string_throw("name"),
            .place = read_place(point.get_value_throw("at")),
            .pokemon_center = point.get_string_throw("kind") == "Pokémon Center",
        });
    }
    for (const JsonValue& value : map.get_array_throw("zones")){
        const JsonObject& zone = value.to_object_throw();
        const CityPoint levels = read_place(zone.get_value_throw("levels"));
        m_wild_zones.push_back(WildZone{
            .number = (int)zone.get_integer_throw("number"),
            .middle = read_place(zone.get_value_throw("at")),
            .lowest_level = (int)levels.east,
            .highest_level = (int)levels.south,
        });
    }
}

const LumioseMap& LumioseMap::instance(){
    static const LumioseMap map(lumiose_city_json().at(0).second);
    return map;
}


char LumioseMap::letter(int east, int south) const{
    const int column = east - m_left;
    const int row = south - m_top;
    if (column < 0 || column >= m_width || row < 0 || row >= m_height){
        return OUTSIDE_LETTER;
    }
    return m_letters[(size_t)row * (size_t)m_width + (size_t)column];
}

MinimapGround LumioseMap::ground(int east, int south) const{
    return ground_of(letter(east, south));
}

bool LumioseMap::passage(int east, int south) const{
    return letter(east, south) == PASSAGE;
}

bool LumioseMap::wall(int east, int south) const{
    return letter(east, south) == WALL;
}


std::optional<size_t> LumioseMap::open_square(const CityPoint& place) const{
    constexpr int REACH = 3;
    std::optional<size_t> nearest;
    double nearest_metres = REACH;
    const int east = (int)std::lround(place.east);
    const int south = (int)std::lround(place.south);
    for (int down = -REACH; down <= REACH; down++){
        for (int right = -REACH; right <= REACH; right++){
            const double metres = distance(place, {(double)(east + right), (double)(south + down)});
            if (metres <= nearest_metres && is_open(letter(east + right, south + down))){
                nearest = (size_t)(south + down - m_top) * (size_t)m_width + (size_t)(east + right - m_left);
                nearest_metres = metres;
            }
        }
    }
    return nearest;
}

std::optional<LumioseMap::Yard> LumioseMap::yard(const CityPoint& place) const{
    //  The largest one has 3,125 square metres, the streets have 441,409.
    constexpr size_t LARGEST = 5000;
    const std::optional<size_t> begin = open_square(place);
    if (!begin){
        return std::nullopt;
    }
    std::vector<size_t> squares{*begin};
    std::set<size_t> seen{*begin};
    const size_t width = (size_t)m_width;
    for (size_t c = 0; c < squares.size(); c++){
        if (squares.size() > LARGEST){
            return std::nullopt;
        }
        const size_t square = squares[c];
        const auto add = [&](size_t next){
            if (is_open(m_letters[next]) && seen.insert(next).second){
                squares.push_back(next);
            }
        };
        if (square % width > 0){
            add(square - 1);
        }
        if (square % width + 1 < width){
            add(square + 1);
        }
        if (square >= width){
            add(square - width);
        }
        if (square + width < m_letters.size()){
            add(square + width);
        }
    }
    Yard yard;
    yard.m_city = this;
    yard.m_squares.assign(seen.begin(), seen.end());
    return yard;
}

bool LumioseMap::Yard::has(const CityPoint& place) const{
    const std::optional<size_t> square = m_city->open_square(place);
    return square && std::binary_search(m_squares.begin(), m_squares.end(), *square);
}


std::optional<LumioseMap::Located> LumioseMap::locate(const MinimapView& view) const{
    const int width = m_width + 2 * MARGIN;
    struct Place{
        int column;
        int row;
        double fit;
    };
    //  A line on the map says nothing: it is a metre wide, the samples are not.
    const auto fit_at = [&](const std::vector<Sample>& samples, int column, int row){
        const Kind* const middle = &m_kinds[(size_t)(row + MARGIN) * (size_t)width + (size_t)(column + MARGIN)];
        int same = 0;
        int lines = 0;
        for (const Sample& sample : samples){
            const Kind kind = middle[(ptrdiff_t)sample.south * width + sample.east];
            //  A wild zone may not be there yet.
            same += kind == sample.kind || (kind == Kind::ZONE && sample.kind == Kind::OPEN);
            lines += kind == Kind::UNKNOWN;
        }
        const int compared = (int)samples.size() - lines;
        return compared * 2 < (int)samples.size() ? 0.0 : (double)same / compared;
    };

    //  Every third metre first, with every seventh of the look: the streets are
    //  wider than that.
    constexpr int COARSE = 3;
    const std::vector<Sample> few = samples_of(view, /*apart=*/7);
    const std::vector<Sample> many = samples_of(view, /*apart=*/2);
    //  A third of the minimap.
    if (many.size() < 900){
        return std::nullopt;
    }
    std::vector<Place> places;
    for (int row = 0; row < m_height; row += COARSE){
        for (int column = 0; column < m_width; column += COARSE){
            places.emplace_back(Place{column, row, fit_at(few, column, row)});
        }
    }
    const auto better = [](const Place& a, const Place& b){
        return a.fit > b.fit;
    };
    const size_t kept = std::min<size_t>(places.size(), 400);
    std::partial_sort(places.begin(), places.begin() + (ptrdiff_t)kept, places.end(), better);
    places.resize(kept);

    //  The best of those, metre by metre.
    for (Place& place : places){
        place.fit = fit_at(many, place.column, place.row);
        for (int step = COARSE - 1; step > 0; step--){
            const Place around = place;
            for (int down = -step; down <= step; down += step){
                for (int right = -step; right <= step; right += step){
                    const int column = std::clamp(around.column + right, 0, m_width - 1);
                    const int row = std::clamp(around.row + down, 0, m_height - 1);
                    const double fit = fit_at(many, column, row);
                    if (fit > place.fit){
                        place = {column, row, fit};
                    }
                }
            }
        }
    }
    std::sort(places.begin(), places.end(), better);

    Located located{
        .place = {(double)(m_left + places[0].column), (double)(m_top + places[0].row)},
        .fit = places[0].fit,
    };
    constexpr int NEXT_TO_IT = 10;
    for (const Place& place : places){
        if (std::max(std::abs(place.column - places[0].column), std::abs(place.row - places[0].row)) > NEXT_TO_IT){
            located.next_fit = place.fit;
            break;
        }
    }
    return located;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
