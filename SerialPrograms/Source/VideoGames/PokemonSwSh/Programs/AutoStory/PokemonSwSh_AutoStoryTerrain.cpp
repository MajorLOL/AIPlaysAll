/*  PokemonSwSh AutoStory: a map that is learned while walking
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <queue>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "PokemonSwSh_AutoStoryTerrain.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//
//  Places
//

StoryPlace moved(const StoryPlace& place, double degrees, double ms){
    const double radians = degrees * std::numbers::pi / 180;
    return StoryPlace{
        .level = place.level,
        .x = place.x + std::sin(radians) * ms,
        .y = place.y + std::cos(radians) * ms,
    };
}
double distance(const StoryPlace& a, const StoryPlace& b){
    return std::hypot(a.x - b.x, a.y - b.y);
}
double direction(const StoryPlace& from, const StoryPlace& to){
    const double degrees = std::atan2(to.x - from.x, to.y - from.y) * 180 / std::numbers::pi;
    return std::fmod(degrees + 360, 360);
}
StoryOffset offset(const StoryPlace& from, double degrees, const StoryPlace& to){
    const double radians = degrees * std::numbers::pi / 180;
    const double dx = to.x - from.x;
    const double dy = to.y - from.y;
    return StoryOffset{
        .along = dx * std::sin(radians) + dy * std::cos(radians),
        .aside = dx * std::cos(radians) - dy * std::sin(radians),
    };
}


//
//  StoryOdometer
//

namespace{

//  As in WalkMonitor.
constexpr double MIN_RESPONSE = 0.25;
constexpr double MIN_SPEED = 0.02;
constexpr double START_MS = 150;
//  The way of the ground jitters: up to here the player goes the way of the
//  stick.
constexpr double STRAIGHT_ANGLE = 12;
constexpr double MAX_SLIDE_ANGLE = 100;

}   //  namespace

StoryOdometer::StoryOdometer(double degrees, bool free_camera, std::optional<double> delay)
    : m_degrees(degrees)
    , m_free_camera(free_camera)
    , m_usual_delay(delay)
    , m_monitor(degrees, true, free_camera)
{}

void StoryOdometer::advance(double ms, double degrees){
    m_walked = moved(m_walked, degrees, ms);
    m_distance += ms;
}

bool StoryOdometer::add(double at_ms, const std::optional<GroundMotion>& motion){
    if (!m_first){
        m_first = at_ms;
        m_last = at_ms;
    }
    const double gap = std::max(0., at_ms - m_last);
    m_last = std::max(m_last, at_ms);
    m_elapsed = std::max(0., at_ms - *m_first);
    m_stalled = m_monitor.add(at_ms, motion);

    const bool clear = motion && motion->response >= MIN_RESPONSE;
    const bool moves = clear && motion->speed >= MIN_SPEED;
    if (moves && !m_delay){
        m_delay = m_elapsed;
        m_first_step = gap;
        m_first_speed = motion->speed;
    }
    if (m_elapsed < START_MS){
        m_start += gap;
        m_start_moving += moves ? gap : 0;
        return m_stalled;
    }
    if (!clear){
        //  Not to be read (a flash, a cut): the player goes on as before.
        m_unclear += gap;
        if (m_starting){
            m_start += gap;
        }else if (m_heading){
            advance(gap * m_pace, *m_heading);
        }
        return m_stalled;
    }
    m_stands = !moves;
    if (m_stands){
        if (m_heading){
            //  They stopped somewhere within the last frame that moved. And the
            //  stop comes as late as the start did.
            const double part = m_steps == 0 ? 0.5 : std::min(1., m_last_speed * (double)m_steps / m_speeds);
            advance(-m_last_step * (1 - part), *m_heading);
            m_too_late = m_start - m_start_moving;
            advance(-m_too_late, m_degrees);
        }
        m_heading.reset();
        m_last_step = 0;
        m_stood += m_starting ? gap : 0;
        return m_stalled;
    }
    if (m_last_step > 0){
        m_speeds += m_last_speed;
        m_steps++;
    }

    //  The first frames come late, so the time before them counts.
    if (m_starting){
        advance(m_start, m_degrees);
        m_starting = false;
    }
    advance(m_too_late, m_degrees);
    m_too_late = 0;
    m_heading = m_degrees;
    m_pace = 1;
    if (!m_free_camera && motion->heading){
        const double apart = angle_between(*motion->heading, m_degrees);
        if (apart > STRAIGHT_ANGLE){
            m_heading = motion->heading;
            m_pace = std::max(0.2, std::cos(apart * std::numbers::pi / 180));
        }
        if (apart > MAX_SLIDE_ANGLE){
            m_unclear += gap;
        }
    }
    m_last_step = gap * m_pace;
    m_last_speed = motion->speed;
    advance(m_last_step, *m_heading);
    return m_stalled;
}

void StoryOdometer::finish(double duration_ms){
    const double rest = std::max(0., duration_ms - m_elapsed);
    m_elapsed += rest;
    if (m_starting){
        //  It never went, or it was too short to see it go.
        advance(m_stands ? m_start_moving : m_start + rest, m_degrees);
        m_starting = false;
    }else if (m_heading){
        advance(rest * m_pace, *m_heading);
        if (m_steps >= 2 && m_too_late == 0){
            //  They started late, and somewhere within the first frame that
            //  moved.
            constexpr double MAX_LATE = 300;
            const double usual = m_speeds / (double)m_steps;
            const double late = m_usual_delay ? std::clamp(m_delay.value_or(0) - *m_usual_delay - m_stood, 0., MAX_LATE) : 0;
            advance(-late - m_first_step * (1 - std::min(1.5, m_first_speed / usual)), m_degrees);
        }
    }
    if (m_monitor.finish(duration_ms)){
        m_stalled = true;
    }
}

StoryPlace StoryOdometer::uncertainty() const{
    //  A walk starts a moment late, and along its line more is off than to the
    //  sides.
    const double radians = m_degrees * std::numbers::pi / 180;
    const double along = 50 + 0.05 * m_distance;
    const double aside = 10 + 0.02 * m_distance + 0.3 * m_unclear;
    return StoryPlace{
        .x = std::hypot(along * std::sin(radians), aside),
        .y = std::hypot(along * std::cos(radians), aside),
    };
}


//
//  StoryTerrain
//

namespace{

constexpr int MAX_CELL = 1 << 19;
//  Only against a broken file. No search gets there.
constexpr int MAX_LEVEL = 100000;

uint64_t key_of(const StoryCell& cell){
    return
        ((uint64_t)(uint32_t)cell.level << 40) |
        ((uint64_t)(uint32_t)(cell.x + MAX_CELL) << 20) |
        (uint64_t)(uint32_t)(cell.y + MAX_CELL);
}
StoryCell cell_of(uint64_t key){
    constexpr uint64_t MASK = (1 << 20) - 1;
    return StoryCell{
        .level = (int)(key >> 40),
        .x = (int)((key >> 20) & MASK) - MAX_CELL,
        .y = (int)(key & MASK) - MAX_CELL,
    };
}
bool in_range(const StoryCell& cell){
    return std::abs(cell.x) < MAX_CELL && std::abs(cell.y) < MAX_CELL;
}

bool is_closed(StoryGround ground){
    return ground == StoryGround::GUESSED || ground == StoryGround::BLOCKED || ground == StoryGround::HOLE;
}

//  Clockwise from up.
constexpr std::array<std::array<int, 2>, 8> STEPS{{
    {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1},
}};

//  In cells of walking.
constexpr double UNKNOWN_COST = 1.5;
constexpr double NEAR_WALL_COST = 0.25;
constexpr double NEAR_HOLE_COST = 2.5;
constexpr double TURN_COST = 0.8;
constexpr double LINK_COST = 12;

}   //  namespace


StoryCell StoryTerrain::cell_at(const StoryPlace& place){
    constexpr double LIMIT = CELL * (MAX_CELL - 100);
    return StoryCell{
        .level = place.level,
        .x = (int)std::floor(std::clamp(place.x, -LIMIT, LIMIT) / CELL + 0.5),
        .y = (int)std::floor(std::clamp(place.y, -LIMIT, LIMIT) / CELL + 0.5),
    };
}
StoryPlace StoryTerrain::center_of(const StoryCell& cell){
    return StoryPlace{.level = cell.level, .x = cell.x * CELL, .y = cell.y * CELL};
}

StoryGround StoryTerrain::ground(const StoryCell& cell) const{
    const auto found = m_ground.find(key_of(cell));
    return found == m_ground.end() ? StoryGround::UNKNOWN : found->second;
}
void StoryTerrain::set(const StoryCell& cell, StoryGround ground){
    m_ground[key_of(cell)] = ground;
}
size_t StoryTerrain::learned() const{
    return (size_t)std::count_if(m_ground.begin(), m_ground.end(), [&](const auto& item){
        return item.second != StoryGround::GUESSED && !m_known.contains(item.first);
    });
}
size_t StoryTerrain::walked_cells() const{
    return (size_t)std::count_if(m_ground.begin(), m_ground.end(), [](const auto& item){
        return item.second == StoryGround::WALKED;
    });
}
int StoryTerrain::new_level() const{
    int ret = 1;
    for (const StoryLink& link : m_links){
        ret = std::max({ret, link.from.level + 1, link.to.level + 1});
    }
    return std::min(ret, MAX_LEVEL);
}
bool StoryTerrain::has_level(int level) const{
    return level == 0 || std::any_of(m_links.begin(), m_links.end(), [=](const StoryLink& link){
        return link.to.level == level;
    });
}

void StoryTerrain::walk(const StoryPlace& from, const StoryPlace& to){
    const double length = distance(from, to);
    const double degrees = direction(from, to);
    const int steps = (int)(length / (CELL / 4)) + 1;
    for (int c = 0; c <= steps; c++){
        const StoryCell cell = cell_at(moved(from, degrees, length * c / steps));
        if (ground(cell) != StoryGround::HOLE){
            set(cell, StoryGround::WALKED);
        }
    }
}

void StoryTerrain::block(const StoryPlace& place, double degrees, int to_sides){
    const StoryCell here = cell_at(place);
    StoryPlace ahead = moved(place, degrees, CELL);
    if (cell_at(ahead) == here){
        ahead = moved(place, degrees, 1.5 * CELL);
    }
    set(cell_at(ahead), StoryGround::BLOCKED);
    for (int c = -to_sides; c <= to_sides; c++){
        const StoryCell cell = cell_at(moved(ahead, degrees + 90, c * CELL));
        if (!(cell == here) && ground(cell) == StoryGround::UNKNOWN){
            set(cell, StoryGround::GUESSED);
        }
    }
}

void StoryTerrain::fall(const StoryPlace& from, double degrees, double ms){
    //  The fall is seen a moment after the step that led to it.
    constexpr double BEHIND = 1.2 * CELL;
    constexpr double AHEAD = 0.5 * CELL;
    std::vector<StoryCell> holes;
    for (double at = std::max(0., ms - BEHIND); at <= ms + AHEAD; at += CELL / 4){
        const StoryCell cell = cell_at(moved(from, degrees, at));
        if (ground(cell) != StoryGround::WALKED){
            holes.push_back(cell);
        }
    }
    if (ms > BEHIND){
        walk(from, moved(from, degrees, ms - BEHIND));
    }
    if (holes.empty()){
        //  The next one, or a part of this one.
        const StoryCell next = cell_at(moved(from, degrees, ms + CELL));
        holes.push_back(ground(next) != StoryGround::HOLE ? next : cell_at(moved(from, degrees, ms)));
    }
    for (const StoryCell& hole : holes){
        set(hole, StoryGround::HOLE);
    }
    //  A hole is most likely wider than that.
    for (const StoryCell& hole : holes){
        for (const std::array<int, 2>& step : STEPS){
            const StoryCell next{hole.level, hole.x + step[0], hole.y + step[1]};
            if (ground(next) == StoryGround::UNKNOWN){
                set(next, StoryGround::GUESSED);
            }
        }
    }
}

size_t StoryTerrain::release(bool all){
    return std::erase_if(m_ground, [=](const auto& item){
        return item.second == StoryGround::GUESSED || (all && item.second == StoryGround::BLOCKED);
    });
}


namespace{

constexpr double SAME_DIRECTION = 25;

}   //  namespace

void StoryTerrain::add_contact(const StoryPlace& place, double degrees){
    if (!contact_near(place, degrees, CELL / 2)){
        m_contacts.emplace_back(StoryContact{.place = place, .degrees = degrees});
    }
}
std::optional<StoryContact> StoryTerrain::contact_near(const StoryPlace& place, double degrees, double reach, double aside) const{
    std::optional<StoryContact> ret;
    double nearest = reach + aside;
    for (const StoryContact& contact : m_contacts){
        if (contact.place.level != place.level || angle_between(contact.degrees, degrees) > SAME_DIRECTION){
            continue;
        }
        const StoryOffset away = offset(place, contact.degrees, contact.place);
        const double sum = std::abs(away.along) + std::abs(away.aside);
        if (std::abs(away.aside) <= aside && std::abs(away.along) <= reach && sum <= nearest){
            nearest = sum;
            ret = contact;
        }
    }
    return ret;
}
size_t StoryTerrain::contacts_around(const StoryPlace& place, double degrees, double radius) const{
    return (size_t)std::count_if(m_contacts.begin(), m_contacts.end(), [&](const StoryContact& contact){
        return contact.place.level == place.level
            && angle_between(contact.degrees, degrees) <= SAME_DIRECTION
            && distance(contact.place, place) <= radius;
    });
}
void StoryTerrain::forget_contacts(){
    m_contacts.clear();
}


void StoryTerrain::add_link(const StoryLink& link, bool back){
    m_links.push_back(link);
    if (!back){
        return;
    }
    m_links.push_back(StoryLink{
        .from = link.to,
        .degrees = std::fmod(link.degrees + 180, 360),
        .press = link.press,
        .to = link.from,
    });
}
std::optional<StoryLink> StoryTerrain::link_near(const StoryPlace& place, double degrees) const{
    std::optional<StoryLink> ret;
    double nearest = 3 * CELL;
    for (const StoryLink& link : m_links){
        if (link.from.level != place.level || angle_between(link.degrees, degrees) > 50){
            continue;
        }
        const double away = distance(link.from, place);
        if (away <= nearest){
            nearest = away;
            ret = link;
        }
    }
    return ret;
}
void StoryTerrain::remove_link(const StoryLink& link){
    std::erase(m_links, link);
}


std::optional<std::vector<StoryPiece>> StoryTerrain::find_way(const StoryPlace& from, const StoryWayGoal& goal) const{
    constexpr size_t MAX_STATES = 400000;
    constexpr int NO_STEP = 8;
    constexpr int THROUGH_LINK = 9;
    constexpr int AT_GOAL = 10;

    //  A cell, and the way it was entered.
    const auto state_of = [](const StoryCell& cell, int step){
        return key_of(cell) << 4 | (uint64_t)step;
    };
    struct Visit{
        double cost;
        uint64_t before;
        const StoryLink* link;
    };
    std::unordered_map<uint64_t, Visit> visits;
    struct Open{
        double total;
        double cost;
        uint64_t state;
        bool operator<(const Open& open) const{
            return total > open.total;
        }
    };
    std::priority_queue<Open> open;

    const StoryCell start = cell_at(from);
    const uint64_t first = state_of(start, NO_STEP);
    const auto visit = [&](const StoryCell& cell, int step, double cost, uint64_t before, const StoryLink* link){
        const uint64_t state = state_of(cell, step);
        const auto [found, added] = visits.try_emplace(state, Visit{cost, before, link});
        if (!added){
            if (found->second.cost <= cost){
                return;
            }
            found->second = Visit{cost, before, link};
        }
        const double rest = goal.rest && step != AT_GOAL ? goal.rest(cell) : 0;
        open.push(Open{.total = cost + rest, .cost = cost, .state = state});
    };
    const auto closed = [&](const StoryCell& cell){
        return !in_range(cell)
            || is_closed(ground(cell))
            || (goal.closed && goal.closed(cell));
    };
    const auto cost_of = [&](const StoryCell& cell){
        double ret = ground(cell) == StoryGround::WALKED ? 1 : UNKNOWN_COST;
        bool wall = false;
        bool hole = false;
        for (const std::array<int, 2>& step : STEPS){
            const StoryGround next = ground({cell.level, cell.x + step[0], cell.y + step[1]});
            wall |= next == StoryGround::BLOCKED || next == StoryGround::GUESSED;
            hole |= next == StoryGround::HOLE;
        }
        return ret + (wall ? NEAR_WALL_COST : 0) + (hole ? NEAR_HOLE_COST : 0);
    };

    visits.emplace(first, Visit{0, first, nullptr});
    open.push(Open{.total = 0, .cost = 0, .state = first});
    std::optional<uint64_t> end;
    while (!open.empty() && visits.size() < MAX_STATES){
        const Open here = open.top();
        open.pop();
        if (visits.find(here.state)->second.cost < here.cost){
            continue;
        }
        const int came = (int)(here.state & 15);
        if (came == AT_GOAL){
            end = visits.find(here.state)->second.before;
            break;
        }
        const StoryCell cell = cell_of(here.state >> 4);
        if (const std::optional<double> cost = goal.cost(cell)){
            visit(cell, AT_GOAL, here.cost + *cost, here.state, nullptr);
        }
        for (int c = 0; c < (int)STEPS.size(); c++){
            const std::array<int, 2>& step = STEPS[(size_t)c];
            const StoryCell next{cell.level, cell.x + step[0], cell.y + step[1]};
            if (closed(next)){
                continue;
            }
            //  Not around a corner.
            const bool diagonal = step[0] != 0 && step[1] != 0;
            if (diagonal && (closed({cell.level, next.x, cell.y}) || closed({cell.level, cell.x, next.y}))){
                continue;
            }
            const double cost = cost_of(next) * (diagonal ? std::numbers::sqrt2 : 1) + (came < NO_STEP && came != c ? TURN_COST : 0);
            visit(next, c, here.cost + cost, here.state, nullptr);
        }
        for (const StoryLink& link : m_links){
            const StoryCell foot = cell_at(link.from);
            if (foot.level != cell.level || std::abs(foot.x - cell.x) > 1 || std::abs(foot.y - cell.y) > 1){
                continue;
            }
            const double extra = foot == cell ? 0 : 1.5;
            visit(cell_at(link.to), THROUGH_LINK, here.cost + LINK_COST + extra, here.state, &link);
        }
    }
    if (!end){
        return std::nullopt;
    }

    //  The cells, from the start on.
    std::vector<uint64_t> states;
    for (uint64_t state = *end; state != first; state = visits.find(state)->second.before){
        states.push_back(state);
    }
    std::reverse(states.begin(), states.end());

    std::vector<StoryPiece> ret;
    int last = NO_STEP;
    StoryPlace at = center_of(start);
    for (const uint64_t state : states){
        const int step = (int)(state & 15);
        const StoryPlace next = center_of(cell_of(state >> 4));
        if (step == THROUGH_LINK){
            const StoryLink& link = *visits.find(state)->second.link;
            ret.emplace_back(StoryPiece{.degrees = link.degrees, .ms = 0, .to = link.to, .link = link});
        }else{
            if (step != last){
                ret.emplace_back(StoryPiece{.degrees = step * 45., .ms = 0, .to = at, .link = std::nullopt});
            }
            ret.back().ms += distance(at, next);
            ret.back().to = next;
        }
        last = step;
        at = next;
    }
    return ret;
}


//
//  In files
//

namespace{

constexpr const char* GROUNDS = " .+#o";
constexpr size_t MAX_ROWS = 4000;

double number(const JsonArray& array, size_t index){
    const double ret = array[index].to_double_throw();
    if (!std::isfinite(ret) || std::abs(ret) > 1e8){
        throw ParseException("a number of a map is too large");
    }
    return ret;
}
StoryPlace place_at(const JsonArray& array, size_t index){
    const double level = number(array, index);
    if (level < 0 || level > MAX_LEVEL){
        throw ParseException("a map has no such level");
    }
    return StoryPlace{.level = (int)level, .x = number(array, index + 1), .y = number(array, index + 2)};
}
void push(JsonArray& array, const StoryPlace& place){
    array.push_back((int64_t)place.level);
    array.push_back((int64_t)std::llround(place.x));
    array.push_back((int64_t)std::llround(place.y));
}
const JsonArray& list_of(const JsonValue& json, size_t size){
    const JsonArray& ret = json.to_array_throw();
    if (ret.size() != size){
        throw ParseException("a list of a map has the wrong length");
    }
    return ret;
}

struct Extent{
    int left = std::numeric_limits<int>::max();
    int right = std::numeric_limits<int>::min();
    int bottom = std::numeric_limits<int>::max();
    int top = std::numeric_limits<int>::min();
};

}   //  namespace

JsonValue to_json(const StoryPlace& place){
    JsonArray ret;
    push(ret, place);
    return ret;
}
StoryPlace story_place_from_json(const JsonValue& json){
    return place_at(list_of(json, 3), 0);
}

JsonObject StoryTerrain::to_json() const{
    std::map<int, Extent> levels;
    for (const auto& [key, ground] : m_ground){
        const StoryCell cell = cell_of(key);
        Extent& extent = levels[cell.level];
        extent.left = std::min(extent.left, cell.x);
        extent.right = std::max(extent.right, cell.x);
        extent.bottom = std::min(extent.bottom, cell.y);
        extent.top = std::max(extent.top, cell.y);
    }

    JsonObject ret;
    JsonArray maps;
    for (const auto& [level, extent] : levels){
        JsonObject map;
        map["level"] = (int64_t)level;
        map["left"] = (int64_t)extent.left;
        map["top"] = (int64_t)extent.top;
        JsonArray rows;
        for (int y = extent.top; y >= extent.bottom; y--){
            std::string row;
            for (int x = extent.left; x <= extent.right; x++){
                row += GROUNDS[(size_t)ground({level, x, y})];
            }
            row.erase(row.find_last_not_of(' ') + 1);
            rows.push_back(std::move(row));
        }
        map["rows"] = std::move(rows);
        maps.push_back(std::move(map));
    }
    ret["maps"] = std::move(maps);

    JsonArray contacts;
    for (const StoryContact& contact : m_contacts){
        JsonArray item;
        push(item, contact.place);
        item.push_back(contact.degrees);
        contacts.push_back(std::move(item));
    }
    ret["contacts"] = std::move(contacts);

    JsonArray links;
    for (const StoryLink& link : m_links){
        JsonArray item;
        push(item, link.from);
        item.push_back(link.degrees);
        item.push_back(link.press);
        push(item, link.to);
        links.push_back(std::move(item));
    }
    ret["links"] = std::move(links);
    return ret;
}

StoryTerrain StoryTerrain::from_json(const JsonObject& json){
    StoryTerrain ret;
    const std::string grounds = GROUNDS;
    for (const JsonValue& value : json.get_array_throw("maps")){
        const JsonObject& map = value.to_object_throw();
        const int64_t level = map.get_integer_throw("level");
        const int64_t left = map.get_integer_throw("left");
        const int64_t top = map.get_integer_throw("top");
        const JsonArray& rows = map.get_array_throw("rows");
        if (level < 0 || level > MAX_LEVEL || std::abs(left) > MAX_CELL / 2 || std::abs(top) > MAX_CELL / 2 || rows.size() > MAX_ROWS){
            throw ParseException("a map is too large");
        }
        for (size_t y = 0; y < rows.size(); y++){
            const std::string& row = rows[y].to_string_throw();
            if (row.size() > MAX_ROWS){
                throw ParseException("a map is too wide");
            }
            for (size_t x = 0; x < row.size(); x++){
                const size_t ground = grounds.find(row[x]);
                if (ground == std::string::npos){
                    throw ParseException("a map has an unknown letter");
                }
                if (ground != (size_t)StoryGround::UNKNOWN){
                    ret.set({(int)level, (int)left + (int)x, (int)top - (int)y}, (StoryGround)ground);
                }
            }
        }
    }
    for (const JsonValue& value : json.get_array_throw("contacts")){
        const JsonArray& item = list_of(value, 4);
        ret.m_contacts.emplace_back(StoryContact{.place = place_at(item, 0), .degrees = number(item, 3)});
    }
    for (const JsonValue& value : json.get_array_throw("links")){
        const JsonArray& item = list_of(value, 8);
        ret.m_links.emplace_back(StoryLink{
            .from = place_at(item, 0),
            .degrees = number(item, 3),
            .press = item[4].to_boolean_throw(),
            .to = place_at(item, 5),
        });
    }
    for (const auto& [key, ground] : ret.m_ground){
        ret.m_known.insert(key);
    }
    return ret;
}



}
}
}
