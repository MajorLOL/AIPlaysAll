/*  Legends: Z-A Story Generator: Lumiose City
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>
#include "../../FRLGStoryGen/Source/Image.h"
#include "City.h"

namespace PokemonAutomation{
namespace LZAStoryGen{

using FRLGStoryGen::Json;


double metres_between(const Place& a, const Place& b){
    const double east = a.east - b.east;
    const double south = a.south - b.south;
    return std::sqrt(east * east + south * south);
}

Place moved(const Place& place, double degrees, double metres){
    const double angle = degrees * std::numbers::pi / 180;
    return {place.east + std::sin(angle) * metres, place.south - std::cos(angle) * metres};
}

double rounded(double value){
    return std::floor(value * 10 + 0.5 + 1e-6) / 10;
}


char City::ground(const Place& place) const{
    const double column = std::floor(place.east) - LEFT;
    const double row = std::floor(place.south) - TOP;
    if (column < 0 || column >= SIDE || row < 0 || row >= SIDE){
        return 'o';
    }
    return rows[(size_t)row][(size_t)column];
}


namespace{


//  ---- the picture ----

struct Picture{
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgb;

    const uint8_t* at(int x, int y) const{
        return &rgb[((size_t)y * width + x) * 3];
    }
};

uint32_t read_be32(const std::string& data, size_t p){
    return ((uint32_t)(uint8_t)data[p] << 24) | ((uint32_t)(uint8_t)data[p + 1] << 16)
         | ((uint32_t)(uint8_t)data[p + 2] << 8) | (uint32_t)(uint8_t)data[p + 3];
}

int paeth(int a, int b, int c){
    const int p = a + b - c;
    const int pa = std::abs(p - a);
    const int pb = std::abs(p - b);
    const int pc = std::abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

//  A PNG of 8 bits a channel, RGB or RGBA, not interlaced.
Picture read_png(const std::string& path){
    const std::string file = FRLGStoryGen::read_file(path);
    if (file.size() < 8 || file.compare(0, 8, "\x89PNG\r\n\x1a\n") != 0){
        throw std::runtime_error("Not a PNG: " + path);
    }
    Picture picture;
    size_t channels = 0;
    std::string packed;
    for (size_t p = 8; p + 8 <= file.size();){
        const uint32_t length = read_be32(file, p);
        const std::string kind = file.substr(p + 4, 4);
        const std::string data = file.substr(p + 8, length);
        p += 12 + (size_t)length;
        if (kind == "IHDR"){
            picture.width = (int)read_be32(data, 0);
            picture.height = (int)read_be32(data, 4);
            const int type = (uint8_t)data[9];
            if ((uint8_t)data[8] != 8 || (type != 2 && type != 6) || (uint8_t)data[12] != 0){
                throw std::runtime_error("Only RGB and RGBA of 8 bits, not interlaced: " + path);
            }
            channels = type == 6 ? 4 : 3;
        }else if (kind == "IDAT"){
            packed += data;
        }else if (kind == "IEND"){
            break;
        }
    }
    const std::string raw = FRLGStoryGen::zlib_inflate(packed);
    const size_t stride = (size_t)picture.width * channels;
    std::vector<uint8_t> above(stride, 0);
    std::vector<uint8_t> row(stride);
    picture.rgb.resize((size_t)picture.width * picture.height * 3);
    for (int y = 0; y < picture.height; y++){
        const size_t base = (size_t)y * (stride + 1);
        if (base + stride + 1 > raw.size()){
            throw std::runtime_error("PNG data too short: " + path);
        }
        const int filter = (uint8_t)raw[base];
        for (size_t x = 0; x < stride; x++){
            const int a = x >= channels ? row[x - channels] : 0;
            const int b = above[x];
            const int c = x >= channels ? above[x - channels] : 0;
            int value = (uint8_t)raw[base + 1 + x];
            switch (filter){
            case 1: value += a; break;
            case 2: value += b; break;
            case 3: value += (a + b) / 2; break;
            case 4: value += paeth(a, b, c); break;
            default: break;
            }
            row[x] = (uint8_t)value;
        }
        for (int x = 0; x < picture.width; x++){
            for (size_t c = 0; c < 3; c++){
                picture.rgb[((size_t)y * picture.width + x) * 3 + c] = row[(size_t)x * channels + c];
            }
        }
        above = row;
    }
    return picture;
}


//  ---- from the map to the metres of the game ----

//  The map counts 512 units across the picture. Fitted to the wild zones and
//  the fly points whose places in the metres of the game are known.
constexpr double UNITS = 512;
constexpr double EAST_PER_UNIT = 2.0341;
constexpr double EAST_OFFSET = -21.56;
constexpr double SOUTH_PER_UNIT = 2.0275;
constexpr double SOUTH_OFFSET = -18.14;

Place from_units(double lat, double lng){
    return {EAST_PER_UNIT * lng + EAST_OFFSET, -SOUTH_PER_UNIT * lat + SOUTH_OFFSET};
}

Place from_units(const Json& entry){
    return from_units(entry.get("lat")->as_double(), entry.get("lng")->as_double());
}


struct Paint{
    std::array<int, 3> color;
    char ground;
};
const std::vector<Paint> PAINTS{
    {{255, 246, 230}, 's'},
    {{114, 143, 150}, 'o'},
    {{229, 206, 184}, 'b'},
    {{221, 227, 193}, 'g'},
    {{229, 188, 166}, 'b'},     //  A building with a name.
    {{189, 214, 218}, 'w'},
    {{157, 146, 142}, 'x'},     //  An outline.
    {{222, 212, 197}, 'l'},     //  A curb.
};

size_t paint_at(const Picture& picture, int x, int y){
    const uint8_t* pixel = picture.at(std::clamp(x, 0, picture.width - 1), std::clamp(y, 0, picture.height - 1));
    size_t best = 0;
    int best_difference = std::numeric_limits<int>::max();
    for (size_t c = 0; c < PAINTS.size(); c++){
        int difference = 0;
        for (size_t d = 0; d < 3; d++){
            difference += std::abs((int)pixel[d] - PAINTS[c].color[d]);
        }
        if (difference < best_difference){
            best_difference = difference;
            best = c;
        }
    }
    return best;
}

//  A metre is 3.9 pixels wide: what most of the 9 in its middle are.
char ground_at(const Picture& picture, int east, int south){
    const int x = (int)((east + 0.5 - EAST_OFFSET) / EAST_PER_UNIT / UNITS * picture.width);
    const int y = (int)((south + 0.5 - SOUTH_OFFSET) / SOUTH_PER_UNIT / UNITS * picture.height);
    std::vector<int> votes(PAINTS.size(), 0);
    for (int down = -1; down <= 1; down++){
        for (int right = -1; right <= 1; right++){
            votes[paint_at(picture, x + right, y + down)]++;
        }
    }
    return PAINTS[(size_t)(std::max_element(votes.begin(), votes.end()) - votes.begin())].ground;
}


Json read_json(const std::string& path){
    return Json::parse(FRLGStoryGen::read_file(path));
}


//  ---- the wild zones ----

//  Their outlines count 8 to a unit.
constexpr double OUTLINE_PER_UNIT = 8;

struct Outline{
    int number = 0;
    std::vector<Place> corners;     //  A polygon, or
    Place middle;                   //  a circle.
    double radius = 0;

    bool contains(const Place& place) const{
        if (corners.empty()){
            return metres_between(place, middle) <= radius;
        }
        bool inside = false;
        for (size_t c = 0, last = corners.size() - 1; c < corners.size(); last = c++){
            const Place& a = corners[c];
            const Place& b = corners[last];
            if ((a.south > place.south) != (b.south > place.south) &&
                place.east < (b.east - a.east) * (place.south - a.south) / (b.south - a.south) + a.east
            ){
                inside = !inside;
            }
        }
        return inside;
    }
};

std::vector<Outline> read_outlines(const std::string& path){
    std::vector<Outline> outlines;
    const Json zones = read_json(path);
    for (const Json& zone : zones.items()){
        Outline outline;
        outline.number = (int)zone.get("id")->as_int();
        if (const Json* corners = zone.get("coordinates")){
            for (const Json& corner : corners->items()){
                const Place place = from_units(
                    corner.items()[0].as_double() / OUTLINE_PER_UNIT, corner.items()[1].as_double() / OUTLINE_PER_UNIT
                );
                outline.corners.push_back(place);
                outline.middle.east += place.east / (double)corners->size();
                outline.middle.south += place.south / (double)corners->size();
            }
        }else{
            const Json& middle = *zone.get("center");
            outline.middle = from_units(
                middle.get("lat")->as_double() / OUTLINE_PER_UNIT, middle.get("lng")->as_double() / OUTLINE_PER_UNIT
            );
            outline.radius = zone.get("radius")->as_double() / OUTLINE_PER_UNIT * EAST_PER_UNIT;
        }
        outlines.push_back(std::move(outline));
    }
    return outlines;
}


//  ---- the passages ----

//  Between a place and the nearest point of the line from `a` to `b`.
double metres_to_line(const Place& place, const Place& a, const Place& b){
    const double east = b.east - a.east;
    const double south = b.south - a.south;
    const double length = east * east + south * south;
    const double along = length > 0 ? ((place.east - a.east) * east + (place.south - a.south) * south) / length : 0;
    const double part = std::clamp(along, 0.0, 1.0);
    return metres_between(place, {a.east + east * part, a.south + south * part});
}

bool is_street(const City& city, const Place& place){
    const char ground = city.ground(place);
    return ground == 's' || ground == 'g' || ground == 'z' || ground == 'l';
}
//  One of the four squares around `square` was open already.
bool touches_street(const City& city, const Place& square){
    return is_street(city, {square.east, square.south - 1}) || is_street(city, {square.east, square.south + 1})
        || is_street(city, {square.east - 1, square.south}) || is_street(city, {square.east + 1, square.south});
}

//  Makes a passage of the squares of building and wall that have their middle under it.
void paint_passages(City& city, const std::string& path){
    const Json file = read_json(path);
    for (const auto& member : file.members()){
        if (member.first != "passages"){
            throw std::runtime_error(path + ": unknown key \"" + member.first + "\"");
        }
    }
    const Json* const passages = file.get("passages");
    if (passages == nullptr){
        throw std::runtime_error(path + ": no \"passages\"");
    }
    for (const Json& passage : passages->items()){
        const Json* const name = passage.get("name");
        const std::string who = path + ": " + (name != nullptr && name->is_string() ? name->as_string() : "a passage without a name");
        for (const auto& member : passage.members()){
            if (member.first != "name" && member.first != "wide" && member.first != "line"){
                throw std::runtime_error(who + ": unknown key \"" + member.first + "\"");
            }
        }
        const Json* const wide = passage.get("wide");
        const Json* const line = passage.get("line");
        if (name == nullptr || wide == nullptr || wide->as_double() <= 0 || line == nullptr || line->size() < 2){
            throw std::runtime_error(who + ": needs a name, how many metres it is wide, and a line of two points or more");
        }
        std::vector<Place> points;
        for (const Json& point : line->items()){
            if (point.size() != 2){
                throw std::runtime_error(who + ": a point is [east, south]");
            }
            points.push_back({point.items()[0].as_double(), point.items()[1].as_double()});
        }
        //  A square that lies just on the side counts on every computer.
        const double reach = wide->as_double() / 2 + 1e-6;
        std::vector<Place> opened;
        for (int row = 0; row < City::SIDE; row++){
            for (int column = 0; column < City::SIDE; column++){
                char& ground = city.rows[(size_t)row][(size_t)column];
                const Place middle{City::LEFT + column + 0.5, City::TOP + row + 0.5};
                for (size_t c = 1; (ground == 'b' || ground == 'x') && c < points.size(); c++){
                    if (metres_to_line(middle, points[c - 1], points[c]) <= reach){
                        ground = 'p';
                        opened.push_back(middle);
                    }
                }
            }
        }
        if (opened.empty()){
            throw std::runtime_error(who + ": the map draws no building there");
        }
        for (const Place& end : {points.front(), points.back()}){
            const bool goes_on = is_street(city, end) || std::any_of(opened.begin(), opened.end(), [&](const Place& square){
                return metres_between(square, end) <= reach + 1 && touches_street(city, square);
            });
            if (!goes_on){
                std::printf("%s: opens no way, its end at [%.1f, %.1f] does not touch open ground.\n", who.c_str(), end.east, end.south);
            }
        }
    }
}


//  ---- the ladders ----

//  Which way the player looks on the ladder: from the side that is open to the
//  side that is a wall. None when it is not one side each, as for the ladders
//  between two roofs, or for one that the map shows on a square.
std::optional<double> looks_on_ladder(const City& city, const Place& ladder){
    constexpr int SIDES = 8;
    constexpr int REACH = 3;
    std::string sides;
    for (int side = 0; side < SIDES; side++){
        int open = 0;
        int building = 0;
        int lines = 0;
        for (int metres = 1; metres <= REACH; metres++){
            const char ground = city.ground(moved(ladder, side * 360.0 / SIDES, metres));
            building += ground == 'b';
            //  The outline of the wall is on neither side.
            lines += ground == 'l' || ground == 'x';
            open += ground == 's' || ground == 'g' || ground == 'z' || ground == 'p';
        }
        sides += open > building || lines == REACH ? 'o' : building > open ? 'b' : '?';
    }
    //  A corner of a building or a niche between two is not a side.
    const auto one_side = [&](char what){
        int begins = 0;
        for (int side = 0; side < SIDES; side++){
            begins += sides[(size_t)side] == what && sides[(size_t)((side + SIDES - 1) % SIDES)] != what;
        }
        return begins == 1 && std::count(sides.begin(), sides.end(), what) >= 2;
    };
    if (!one_side('o') || !one_side('b')){
        return std::nullopt;
    }
    Place to_wall;
    for (int side = 0; side < SIDES; side++){
        const char what = sides[(size_t)side];
        if (what != '?'){
            to_wall = moved(to_wall, side * 360.0 / SIDES, what == 'b' ? 1 : -1);
        }
    }
    const double degrees = std::atan2(to_wall.east, -to_wall.south) * 180 / std::numbers::pi;
    const double turned = rounded(degrees < 0 ? degrees + 360 : degrees);
    return turned < 360 ? turned : 0;
}


//  ---- the file ----

Json place_json(const Place& place){
    return Json{rounded(place.east), rounded(place.south)};
}
Place place_of(const Json& json){
    return {json.items().at(0).as_double(), json.items().at(1).as_double()};
}

//  "s12b=40": 12 of street, 1 of building, 40 as in the row above.
std::string packed_row(const std::string& row, const std::string* above){
    std::string out;
    for (size_t c = 0; c < row.size();){
        size_t run = c;
        while (run < row.size() && row[run] == row[c]){
            run++;
        }
        size_t same = c;
        while (above && same < row.size() && row[same] == (*above)[same]){
            same++;
        }
        const bool as_above = same >= run && same > c + 1;
        const size_t length = (as_above ? same : run) - c;
        out += as_above ? '=' : row[c];
        if (length > 1){
            out += std::to_string(length);
        }
        c += length;
    }
    return out;
}

std::string unpacked_row(const std::string& packed, const std::string* above){
    std::string row;
    for (size_t c = 0; c < packed.size();){
        const char letter = packed[c++];
        size_t length = 0;
        while (c < packed.size() && packed[c] >= '0' && packed[c] <= '9'){
            length = length * 10 + (size_t)(packed[c++] - '0');
        }
        length = std::max<size_t>(length, 1);
        if (row.size() + length > (size_t)City::SIDE || (letter == '=' && above == nullptr)){
            throw std::runtime_error("A row of the map of the city does not fit.");
        }
        if (letter == '='){
            row += above->substr(row.size(), length);
        }else{
            row.append(length, letter);
        }
    }
    if (row.size() != (size_t)City::SIDE){
        throw std::runtime_error("A row of the map of the city is too short.");
    }
    return row;
}


} // namespace


City read_city(const std::string& folder, const std::string& passages){
    const std::string data = folder + "/public/data/";
    City city;

    const Picture picture = read_png(folder + "/public/images/lumiose_map_4k.png");
    for (int row = 0; row < City::SIDE; row++){
        std::string line;
        for (int column = 0; column < City::SIDE; column++){
            line += ground_at(picture, City::LEFT + column, City::TOP + row);
        }
        city.rows.push_back(std::move(line));
    }

    const Json ladders = read_json(data + "ladders.json");
    for (const Json& ladder : ladders.items()){
        city.ladders.push_back({from_units(ladder), std::nullopt});
    }
    const Json holovators = read_json(data + "holovators.json");
    for (const Json& holovator : holovators.items()){
        city.holovators.push_back(from_units(holovator));
    }
    const Json fly_points = read_json(data + "fly_points.json");
    for (const Json& point : fly_points.items()){
        city.fly_points.push_back({point.get("name")->as_string(), point.get("category")->as_string(), from_units(point)});
    }

    const Json spawners = read_json(data + "spawners.json");
    for (const Outline& outline : read_outlines(data + "wild_zone_boundaries.json")){
        for (int row = 0; row < City::SIDE; row++){
            for (int column = 0; column < City::SIDE; column++){
                char& ground = city.rows[(size_t)row][(size_t)column];
                if ((ground == 's' || ground == 'g') && outline.contains({City::LEFT + column + 0.5, City::TOP + row + 0.5})){
                    ground = 'z';
                }
            }
        }
        City::Zone zone{outline.number, outline.middle};
        for (const Json& spawner : spawners.items()){
            if (!outline.contains(from_units(spawner))){
                continue;
            }
            for (const Json& pokemon : spawner.get("pokemon")->items()){
                const int lowest = (int)pokemon.get("levelMin")->as_int();
                const int highest = (int)pokemon.get("levelMax")->as_int();
                zone.lowest_level = zone.lowest_level == 0 ? lowest : std::min(zone.lowest_level, lowest);
                zone.highest_level = std::max(zone.highest_level, highest);
            }
        }
        city.zones.push_back(zone);
    }

    paint_passages(city, passages);
    for (City::Ladder& ladder : city.ladders){
        ladder.degrees = looks_on_ladder(city, ladder.place);
    }
    return city;
}


Json city_json(const City& city){
    Json rows = Json::array();
    for (size_t c = 0; c < city.rows.size(); c++){
        rows.push_back(packed_row(city.rows[c], c == 0 ? nullptr : &city.rows[c - 1]));
    }
    Json ladders = Json::array();
    for (const City::Ladder& ladder : city.ladders){
        Json entry = place_json(ladder.place);
        if (ladder.degrees){
            entry.push_back(*ladder.degrees);
        }
        ladders.push_back(entry);
    }
    Json holovators = Json::array();
    for (const Place& place : city.holovators){
        holovators.push_back(place_json(place));
    }
    Json fly_points = Json::array();
    for (const City::FlyPoint& point : city.fly_points){
        fly_points.push_back(FRLGStoryGen::obj({{"name", point.name}, {"kind", point.kind}, {"at", place_json(point.place)}}));
    }
    Json zones = Json::array();
    for (const City::Zone& zone : city.zones){
        zones.push_back(FRLGStoryGen::obj({
            {"number", zone.number}, {"at", place_json(zone.middle)}, {"levels", Json{zone.lowest_level, zone.highest_level}}
        }));
    }
    return FRLGStoryGen::obj({
        {"about", "Lumiose City, one letter per square metre. Written by SerialPrograms/Tools/LZAStoryGen; do not edit."},
        {"left", City::LEFT}, {"top", City::TOP}, {"width", City::SIDE},
        {"rows", rows}, {"ladders", ladders}, {"holovators", holovators}, {"fly_points", fly_points}, {"zones", zones},
    });
}

City city_from_json(const Json& json){
    const auto member = [&](const char* key) -> const Json&{
        const Json* const found = json.get(key);
        if (found == nullptr){
            throw std::runtime_error(std::string("The map of the city has no \"") + key + "\".");
        }
        return *found;
    };
    if (member("left").as_int() != City::LEFT || member("top").as_int() != City::TOP ||
        member("width").as_int() != City::SIDE || member("rows").size() != (size_t)City::SIDE
    ){
        throw std::runtime_error("The map of the city has another size: write it again with \"lza_storygen city\".");
    }
    City city;
    for (const Json& row : member("rows").items()){
        city.rows.push_back(unpacked_row(row.as_string(), city.rows.empty() ? nullptr : &city.rows.back()));
    }
    for (const Json& entry : member("ladders").items()){
        City::Ladder ladder{place_of(entry), std::nullopt};
        if (entry.size() > 2){
            ladder.degrees = entry.items()[2].as_double();
        }
        city.ladders.push_back(ladder);
    }
    for (const Json& holovator : member("holovators").items()){
        city.holovators.push_back(place_of(holovator));
    }
    for (const Json& point : member("fly_points").items()){
        city.fly_points.push_back({point.get("name")->as_string(), point.get("kind")->as_string(), place_of(*point.get("at"))});
    }
    for (const Json& zone : member("zones").items()){
        const std::vector<Json>& levels = zone.get("levels")->items();
        city.zones.push_back({
            (int)zone.get("number")->as_int(), place_of(*zone.get("at")), (int)levels.at(0).as_int(), (int)levels.at(1).as_int()
        });
    }
    return city;
}



}
}
