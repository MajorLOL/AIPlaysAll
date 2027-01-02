/*  PokemonSwSh AutoStory: what the walks without a route learned
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <format>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonTools.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "PokemonSwSh_AutoStoryLearnedWays.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//
//  StoryTrail
//

void StoryTrail::add(const StoryPlace& from, const StoryPlace& to, double uncertainty, bool wall){
    constexpr double STEP = 100;
    const double length = distance(from, to);
    const double degrees = direction(from, to);
    const double walked = m_points.empty() ? 0 : m_points.back().walked;
    const StoryPlace path = m_points.empty() ? from : m_points.back().path;
    const int steps = (int)(length / STEP) + 1;
    m_stretches++;
    for (int c = m_points.empty() ? 0 : 1; c <= steps; c++){
        const double part = (double)c / steps;
        m_points.emplace_back(Point{
            .place = moved(from, degrees, length * part),
            .path = moved(path, degrees, length * part),
            .stretch = m_stretches,
            .events = m_events,
            .map = m_maps,
            .walked = walked + length * part,
            .errors = m_errors,
            .uncertainty = uncertainty,
            .degrees = degrees,
        });
    }
    m_points.back().wall = wall;
}
void StoryTrail::add_link(double degrees, bool press, const StoryPlace& to){
    constexpr double TAKES = 2000;
    m_points.emplace_back(Point{
        .place = to,
        .path = m_points.empty() ? to : m_points.back().path,
        .stretch = ++m_stretches,
        .events = m_events,
        .map = m_maps,
        .walked = TAKES + (m_points.empty() ? 0 : m_points.back().walked),
        .errors = m_errors,
        .degrees = degrees,
        .link = true,
        .press = press,
    });
}
void StoryTrail::add_error(double ms){
    m_errors += ms * ms;
}
void StoryTrail::correct(const StoryPlace& place, double uncertainty){
    if (!m_points.empty()){
        m_points.back().place = place;
        m_points.back().uncertainty = uncertainty;
    }
}
void StoryTrail::add_event(){
    m_events++;
}
void StoryTrail::start_new_map(){
    m_maps++;
}

//  Whether the player came back to the same place.
bool StoryTrail::is_detour(const Point& from, const Point& to) const{
    constexpr double WORTH_IT = 600;
    //  More often than not it is the same place, also if that is not sure.
    const double same = m_careful ? 100 : 200;
    const double sure = m_careful ? 200 : 600;
    const double off = std::min(to.errors - from.errors, from.uncertainty * from.uncertainty + to.uncertainty * to.uncertainty);
    return from.events == to.events
        && from.map == to.map
        && from.place.level == to.place.level
        && to.walked - from.walked > WORTH_IT
        && distance(from.place, to.place) <= same
        && off <= sure * sure;
}

std::vector<StoryWayLeg> StoryTrail::way() const{
    std::vector<Point> points;
    //  What the path of the next point is off by: the detours are cut out.
    StoryPlace cut;
    const auto add_point = [&](const Point& point){
        points.push_back(point);
        points.back().path.x -= cut.x;
        points.back().path.y -= cut.y;
    };
    for (size_t index = 0; index < m_points.size(); index++){
        const Point& point = m_points[index];
        add_point(point);
        for (size_t last = m_points.size() - 1; last > index; last--){
            const Point& back = m_points[last];
            if (is_detour(point, back)){
                cut.x += back.path.x - point.path.x - (back.place.x - point.place.x);
                cut.y += back.path.y - point.path.y - (back.place.y - point.place.y);
                index = last;
                break;
            }
        }
    }
    if (points.empty()){
        return {};
    }

    std::vector<StoryWayLeg> ret;
    //  Where the last leg starts and ends.
    StoryPlace from = points.front().path;
    StoryPlace at = from;
    const auto extends_last = [&](double degrees, double most){
        return !ret.empty() && !ret.back().link && !ret.back().wall && angle_between(ret.back().degrees, degrees) <= most;
    };
    for (size_t c = 1; c < points.size(); c++){
        constexpr double SHORT = 150;
        constexpr double STRAIGHT = 12;
        const Point& point = points[c];
        if (point.link){
            StoryWayLeg leg{.degrees = point.degrees, .ms = 0, .to = point.place, .wall = false, .link = true, .press = point.press};
            if (extends_last(point.degrees, 45)){
                //  The walk to it.
                leg.ms = distance(from, point.path);
                leg.degrees = direction(from, point.path);
                ret.pop_back();
            }
            ret.push_back(leg);
            from = point.path;
            at = point.path;
            continue;
        }
        if (c + 1 < points.size() && points[c + 1].stretch == point.stretch){
            continue;
        }
        const double degrees = direction(at, point.path);
        if (distance(at, point.path) < SHORT){
            if (point.wall && extends_last(point.degrees, STRAIGHT)){
                ret.back().wall = true;
            }
            continue;
        }
        if (extends_last(degrees, STRAIGHT)){
            ret.pop_back();
        }else{
            from = at;
        }
        ret.emplace_back(StoryWayLeg{
            .degrees = direction(from, point.path),
            .ms = distance(from, point.path),
            .to = point.place,
            .wall = point.wall && angle_between(degrees, point.degrees) <= STRAIGHT,
        });
        at = point.path;
    }
    return ret;
}


//
//  In a file
//

namespace{

//  A text of another version is not read.
constexpr int64_t VERSION = 1;

//  None: it cannot be read.
std::optional<JsonObject> read_file(const std::string& text){
    if (text.empty()){
        return std::nullopt;
    }
    JsonValue json = parse_json(text);
    JsonObject* object = json.to_object();
    if (object == nullptr || object->get_integer_default("version", 0) != VERSION || object->get_object("ways") == nullptr){
        return std::nullopt;
    }
    return std::move(*object);
}

JsonArray places_to_json(const std::vector<std::optional<StoryPlace>>& places){
    JsonArray ret;
    for (const std::optional<StoryPlace>& place : places){
        ret.push_back(place ? to_json(*place) : JsonValue());
    }
    return ret;
}
std::vector<std::optional<StoryPlace>> places_from_json(const JsonArray& json){
    std::vector<std::optional<StoryPlace>> ret;
    for (const JsonValue& value : json){
        ret.push_back(value.is_null() ? std::nullopt : std::optional<StoryPlace>(story_place_from_json(value)));
    }
    return ret;
}

JsonObject leg_to_json(const StoryWayLeg& leg){
    JsonObject ret;
    ret["toward"] = leg.degrees;
    ret["ms"] = (int64_t)std::llround(leg.ms);
    ret["to"] = to_json(leg.to);
    ret["wall"] = leg.wall;
    ret["link"] = leg.link;
    ret["press"] = leg.press;
    return ret;
}
StoryWayLeg leg_from_json(const JsonObject& json){
    StoryWayLeg ret;
    ret.degrees = json.get_double_throw("toward");
    ret.ms = json.get_double_throw("ms");
    if (!(ret.degrees >= 0 && ret.degrees < 360) || !(ret.ms >= 0 && ret.ms <= 1e6)){
        throw ParseException("a leg is out of range");
    }
    ret.to = story_place_from_json(json.get_value_throw("to"));
    ret.wall = json.get_boolean_throw("wall");
    ret.link = json.get_boolean_throw("link");
    ret.press = json.get_boolean_throw("press");
    return ret;
}

}   //  namespace


std::optional<StoryLearnedWay> read_learned_way(const std::string& text, const std::string& id, const std::string& hints){
    try{
        const std::optional<JsonObject> file = read_file(text);
        const JsonObject* way = file ? file->get_object_throw("ways").get_object(id) : nullptr;
        if (way == nullptr || way->get_string_throw("hints") != hints){
            return std::nullopt;
        }
        StoryLearnedWay ret;
        ret.hints = hints;
        ret.terrain = StoryTerrain::from_json(way->get_object_throw("terrain"));
        ret.reached = places_from_json(way->get_array_throw("reached"));
        ret.landings = places_from_json(way->get_array_throw("landings"));
        for (const JsonValue& value : way->get_array_throw("way")){
            ret.way.push_back(leg_from_json(value.to_object_throw()));
        }
        for (const JsonValue& value : way->get_array_throw("wrong_doors")){
            ret.wrong_doors.push_back(story_place_from_json(value));
        }
        //  Older files have none of them.
        ret.ladder = way->get_integer_default("ladder", 0);
        ret.from = way->get_integer_default("from", 0);
        return ret;
    }catch (Exception&){
        return std::nullopt;
    }catch (std::exception&){
        return std::nullopt;
    }
}

std::string write_learned_way(const std::string& text, const std::string& id, const StoryLearnedWay& way){
    JsonObject file;
    try{
        if (std::optional<JsonObject> old = read_file(text)){
            file = std::move(*old);
        }
    }catch (Exception&){
    }catch (std::exception&){}
    if (file.get_object("ways") == nullptr){
        file = JsonObject();
        file["version"] = VERSION;
        file["ways"] = JsonObject();
    }

    JsonObject json;
    json["hints"] = way.hints;
    json["terrain"] = way.terrain.to_json();
    json["reached"] = places_to_json(way.reached);
    json["landings"] = places_to_json(way.landings);
    JsonArray legs;
    for (const StoryWayLeg& leg : way.way){
        legs.push_back(leg_to_json(leg));
    }
    json["way"] = std::move(legs);
    JsonArray doors;
    for (const StoryPlace& door : way.wrong_doors){
        doors.push_back(to_json(door));
    }
    json["wrong_doors"] = std::move(doors);
    json["ladder"] = way.ladder;
    json["from"] = way.from;
    file.get_object_throw("ways")[id] = std::move(json);
    return file.dump(1);
}

std::string legs_of(const std::vector<StoryWayLeg>& way){
    std::string ret;
    bool open = false;
    for (const StoryWayLeg& leg : way){
        //  A plan has no 360.
        const double degrees = std::fmod(std::round(leg.degrees), 360);
        if (!leg.link || leg.ms >= 1){
            ret += open ? ", " : ret.empty() ? "[" : ", then [";
            ret += std::format("[{:.0f}, {:.0f}]", degrees, leg.ms);
            open = true;
        }
        if (leg.link){
            ret += open ? "]" : "";
            ret += std::format(
                "{}{} at {:.0f} degrees",
                ret.empty() ? "" : ", then ", leg.press ? "A at a ladder or a door" : "a door or a fall", degrees
            );
            open = false;
        }
    }
    return ret + (open ? "]" : "");
}



}
}
}
