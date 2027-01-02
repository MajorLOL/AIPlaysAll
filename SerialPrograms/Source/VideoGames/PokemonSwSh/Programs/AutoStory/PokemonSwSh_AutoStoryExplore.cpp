/*  PokemonSwSh AutoStory: walks without a route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h"
#include "PokemonSwSh_AutoStoryExplore.h"
#include "PokemonSwSh_AutoStoryLearnedWays.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryTerrain.h"
#include "PokemonSwSh_AutoStoryWatch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//
//  Args
//

namespace{

constexpr int64_t MAX_HINT_MS = 5 * 60 * 1000;
constexpr int64_t MAX_LIMIT_S = 60 * 60;

int64_t integer_in(const JsonValue& value, const std::string& what, int64_t min, int64_t max){
    const int64_t ret = value.to_integer_throw();
    if (ret < min || ret > max){
        throw ParseException(std::format("{} goes from {} to {}, not {}", what, min, max, ret));
    }
    return ret;
}
bool flag(const JsonObject& args, const char* key, bool missing){
    return args.get_value(key) != nullptr ? args.get_boolean_throw(key) : missing;
}

StoryHint read_hint(const JsonValue& value){
    const JsonObject& hint = value.to_object_throw();
    Pokemon::reject_unknown_keys(hint, {"toward", "until", "ms", "platform"});
    StoryHint ret;
    ret.degrees = hint.get_double_throw("toward");
    if (!(ret.degrees >= 0 && ret.degrees < 360)){
        throw ParseException("a direction goes from 0 to 359 degrees");
    }
    if (hint.get_value("until") != nullptr){
        const std::string& until = hint.get_string_throw("until");
        if (until == "wall"){
            ret.until = StoryHint::Until::WALL;
        }else if (until == "ladder"){
            ret.until = StoryHint::Until::LADDER;
        }else{
            throw ParseException(std::format("a hint goes until a \"wall\" or a \"ladder\", not \"{}\"", until));
        }
    }
    if (const JsonValue* ms = hint.get_value("ms")){
        ret.time = Milliseconds(integer_in(*ms, "the time of a hint", 1, MAX_HINT_MS));
    }else if (ret.until == StoryHint::Until::TIME){
        throw ParseException("a hint needs \"ms\" or \"until\"");
    }
    ret.platform = flag(hint, "platform", false);
    return ret;
}

StoryExplore::End read_end(const std::string& name){
    static const std::map<std::string, StoryExplore::End> ENDS{
        {"scene",       StoryExplore::End::SCENE},
        {"battle",      StoryExplore::End::BATTLE},
        {"fade_black",  StoryExplore::End::FADE_BLACK},
        {"fade_white",  StoryExplore::End::FADE_WHITE},
        {"area",        StoryExplore::End::AREA},
        {"hints",       StoryExplore::End::HINTS},
    };
    const auto found = ENDS.find(name);
    if (found == ENDS.end()){
        throw ParseException(std::format("unknown end of a search: \"{}\"", name));
    }
    return found->second;
}

}   //  namespace

std::vector<StoryHint> read_story_hints(const JsonArray& hints){
    std::vector<StoryHint> ret;
    for (const JsonValue& value : hints){
        ret.push_back(read_hint(value));
    }
    if (ret.empty()){
        throw ParseException("a search needs a hint");
    }
    return ret;
}

StoryExplore read_story_explore(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {
        "id", "hints", "end", "count", "area", "free_camera", "flee", "holes", "talk", "no_going_back", "limit_s"
    });
    StoryExplore ret;
    ret.id = args.get_string_throw("id");
    if (ret.id.empty()){
        throw ParseException("a search needs an id");
    }
    ret.hints = read_story_hints(args.get_array_throw("hints"));
    ret.end = read_end(args.get_string_throw("end"));
    if (const JsonValue* count = args.get_value("count")){
        if (ret.end != StoryExplore::End::SCENE && ret.end != StoryExplore::End::BATTLE){
            throw ParseException("only scenes and battles are counted");
        }
        ret.count = (size_t)integer_in(*count, "count", 1, 20);
    }
    if (args.get_value("area") != nullptr){
        ret.area = args.get_string_throw("area");
    }
    if (ret.area.empty() == (ret.end == StoryExplore::End::AREA)){
        throw ParseException("a search for an area needs its name, and no other one does");
    }
    ret.free_camera = flag(args, "free_camera", ret.free_camera);
    ret.flee = flag(args, "flee", ret.flee);
    ret.holes = flag(args, "holes", ret.holes);
    ret.talk = flag(args, "talk", ret.talk);
    ret.no_going_back = flag(args, "no_going_back", ret.no_going_back);
    if (ret.holes && (ret.end == StoryExplore::End::FADE_BLACK || ret.end == StoryExplore::End::FADE_WHITE)){
        throw ParseException("with holes in the floor a fade is no end");
    }
    if (const JsonValue* limit = args.get_value("limit_s")){
        ret.limit = std::chrono::seconds(integer_in(*limit, "limit_s", 10, MAX_LIMIT_S));
    }
    return ret;
}


//
//  The search
//

namespace{

constexpr double CELL = StoryTerrain::CELL;

//  A shorter push of the stick only turns the player.
constexpr double MIN_HOLD = 250;
//  A shorter one than this has no frame that shows whether the player went: the
//  frames come late, and the last moment has none.
constexpr double MIN_HOLD_TO_SEE = 450;
constexpr double MAX_HOLD = 8000;
//  Less of a hold than this was walked: the player stands against something, also
//  when the hold was too short for the check of a long one.
constexpr double STANDS = 0.4;
//  So far next to the line of a hold, the player slid along something.
constexpr double MAX_ASIDE = 450;
//  At the end of a way, for the step that starts what it leads to.
constexpr double LAST_PUSH = 1500;
//  The X menu that the last check closed fades out, and reads as a white fade.
constexpr Milliseconds MENU_FADE_OUT = 600ms;
//  A scene or a trainer first makes the player stand still.
constexpr Milliseconds SCENE_STARTS = 1000ms;
//  So wide is a ladder or a door, to both sides of its middle.
constexpr double NARROW = 200;
//  How far the player can be off next to something that is on the map.
constexpr double AT_A_KNOWN_PLACE = 60;
//  Of all that is closed, the map is wrong somewhere. So often it is drawn again.
constexpr size_t MAX_NEW_MAPS = 3;
//  No place has as many doors and ladders. The map that has them is wrong.
constexpr int MOST_LEVELS = 200;
//  As many new cells make an attempt worth another one.
constexpr size_t ENOUGH_LEARNED = 5;

double seconds(Milliseconds duration){
    return (double)duration.count() / 1000;
}
Milliseconds milliseconds(double ms){
    return Milliseconds((int64_t)std::llround(ms));
}
//  -180 to 180.
double turn_from_to(double from, double to){
    return std::fmod(to - from + 540, 360) - 180;
}
//  The nearest of the eight directions that a map has.
double map_direction(double degrees){
    return std::fmod(std::round(degrees / 45) * 45, 360);
}
bool is_moving(const std::optional<GroundMotion>& motion){
    return motion && motion->response >= 0.25 && motion->speed >= 0.03;
}

//  What was learned holds only for these.
std::string text_of_hints(const StoryExplore& explore){
    std::string ret;
    for (const StoryHint& hint : explore.hints){
        const char* until = "";
        switch (hint.until){
        case StoryHint::Until::TIME:                        break;
        case StoryHint::Until::WALL:    until = " wall";    break;
        case StoryHint::Until::LADDER:  until = " ladder";  break;
        }
        ret += std::format("{:.0f} {}{}{}; ", hint.degrees, hint.time.count(), until, hint.platform ? " platform" : "");
    }
    return ret;
}
std::string name_of(const StoryHint& hint){
    std::string ret = std::format("to {:.0f} degrees", hint.degrees);
    if (hint.time > 0ms){
        ret += std::format(" for about {:.1f} s", seconds(hint.time));
    }
    switch (hint.until){
    case StoryHint::Until::TIME:                                break;
    case StoryHint::Until::WALL:    ret += " until a wall";     break;
    case StoryHint::Until::LADDER:  ret += " up to a ladder";   break;
    }
    return ret;
}


//  Where the player went into the door, or up the ladder, that a way ends at.
StoryPlace door_of(const std::vector<StoryWayLeg>& way){
    const StoryWayLeg& into = way.back();
    if (into.link){
        //  It ends behind it, on another level.
        return moved(way.size() > 1 ? way[way.size() - 2].to : StoryPlace(), into.degrees, into.ms);
    }
    return moved(into.to, into.degrees, -into.ms);
}
bool same_door(const StoryPlace& a, const StoryPlace& b){
    return a.level == b.level && distance(a, b) <= 2.5 * CELL;
}
double length_of(const std::vector<StoryWayLeg>& way){
    double ret = 0;
    for (const StoryWayLeg& leg : way){
        ret += leg.ms;
    }
    return ret;
}


//  The stick, held one way.
struct Hold{
    StoryPlace from;
    double degrees = 0;
    //  The player stands against something.
    bool stalled = false;
    //  Something took over from them.
    bool left = false;
    //  They slid away from the line.
    bool aside = false;
};

//  Along a line from a place: the piece of the way that a hint tells.
struct Line{
    StoryPlace from;
    double degrees = 0;
    double length = 0;

    double along(const StoryPlace& place) const{
        return offset(from, degrees, place).along;
    }
};

//  A strip of ground along a line, and its far end as the goal.
StoryWayGoal strip_goal(const Line& line, const StoryPlace& player, double behind, double to_sides){
    //  The player is in it, wherever they are.
    const StoryOffset here = offset(line.from, line.degrees, player);
    const double sides = std::max(to_sides, std::abs(here.aside));
    const double first = std::min(behind, here.along - 2 * CELL);
    const double last = line.length - CELL / 2;
    const auto away = [=](const StoryCell& cell){
        return offset(line.from, line.degrees, StoryTerrain::center_of(cell));
    };
    return StoryWayGoal{
        .cost = [=](const StoryCell& cell) -> std::optional<double>{
            const StoryOffset at = away(cell);
            return at.along >= last ? std::optional<double>(0.5 * std::abs(at.aside) / CELL) : std::nullopt;
        },
        .rest = [=](const StoryCell& cell){
            return std::max(0., last - away(cell).along) / CELL;
        },
        .closed = [=](const StoryCell& cell){
            const StoryOffset at = away(cell);
            return cell.level != player.level || std::abs(at.aside) > sides || at.along < first || at.along > last + 3 * CELL;
        },
    };
}
//  "reach": so many cells next to it will do as well.
StoryWayGoal place_goal(const StoryPlace& place, double reach){
    const StoryCell target = StoryTerrain::cell_at(place);
    const auto away = [=](const StoryCell& cell){
        return std::hypot(cell.x - target.x, cell.y - target.y);
    };
    return StoryWayGoal{
        .cost = [=](const StoryCell& cell){
            const double left = away(cell);
            return cell.level == target.level && left <= reach ? std::optional<double>(2 * left) : std::nullopt;
        },
        .rest = [=](const StoryCell& cell){
            return cell.level == target.level ? std::max(0., away(cell) - reach) : 0;
        },
    };
}


class Explorer{
public:
    Explorer(SwShStoryBackend& backend, const StoryExplore& explore)
        : m_backend(backend)
        , m_explore(explore)
        , m_came_by(backend.last_door)
        , m_area(backend, explore.area)
        , m_deadline(backend.now() + explore.limit)
        , m_last_deadline(m_deadline + 3 * explore.limit)
        , m_trail(explore.holes)
    {}

    StoryResult run(){
        load();
        try{
            search();
        }catch (...){
            //  The Stop button. What it learned so far is still true.
            keep();
            throw;
        }
        if (m_done){
            //  With another end, the door of the search before this one was right.
            //  Nothing shows yet whether it was the right ladder, or the end of a field
            //  with holes.
            const bool unsure = m_at_door || is_to_ladder() || (m_explore.holes && m_explore.end == StoryExplore::End::SCENE);
            m_backend.last_door = unsure
                ? SwShStoryBackend::Door{.id = m_explore.id, .hints = m_learned.hints}
                : SwShStoryBackend::Door{};
            if (is_to_ladder()){
                m_backend.last_door.climbed = m_climbed;
                if (m_came_by.climbed){
                    m_backend.last_door.before = std::make_shared<SwShStoryBackend::Door>(m_came_by);
                }
            }
        }
        if (m_done && m_was_there){
            m_backend.log(std::format("Search: the player is in {} already.", m_explore.area));
        }else if (m_done){
            std::vector<StoryWayLeg> way = way_that_worked();
            const bool same_end = m_way_worked && (!m_at_door || near(door_of(m_learned.way)));
            if (is_to_ladder() && !way.empty() && !m_learned.way.empty() && !same_door(door_of(way), door_of(m_learned.way))){
                m_learned.ladder++;
            }
            if (!same_end || length_of(way) < length_of(m_learned.way)){
                m_learned.way = std::move(way);
            }
            m_backend.log("Search: the end is reached.");
            m_backend.log_detail(std::format(
                "Search {}: the way that worked, as the legs of a plan: {}", m_explore.id, legs_of(m_learned.way)
            ));
        }else if (!m_failure){
            //  Without a place to look around, all that the hints lead to was tried.
            if (m_nothing_left || (m_explore.end == StoryExplore::End::HINTS && m_learned.terrain.learned() < ENOUGH_LEARNED)){
                forget_map();
            }
            forget_wrong_doors();
        }
        keep();
        if (m_done || m_failure){
            return m_failure;
        }
        return not_found();
    }
    //  A way that led to the end before, from the same start.
    bool knew_the_way() const{
        return m_knew_the_way;
    }

private:
    //
    //  What was learned
    //

    void load(){
        const std::string file = m_backend.load_learned_ways();
        const std::string hints = text_of_hints(m_explore);
        std::optional<int64_t> from;
        if (m_came_by.climbed){
            const std::optional<StoryLearnedWay> ladder = read_learned_way(file, m_came_by.id, m_came_by.hints);
            from = ladder ? ladder->ladder : 0;
        }
        std::optional<StoryLearnedWay> learned = read_learned_way(file, m_explore.id, hints);
        if (learned && from && learned->from != *from){
            m_backend.log_detail(std::format("Search {}: the map from before starts at another ladder. Drawing a new one.", m_explore.id));
            m_learned.ladder = learned->ladder + 1;
        }else if (learned){
            m_learned = std::move(*learned);
            m_backend.log_detail(std::format(
                "Search {}: there is a map from before, with {} places.", m_explore.id, m_learned.terrain.walked_cells()
            ));
            if (m_learned.terrain.new_level() > MOST_LEVELS){
                m_backend.log_detail("Search: it has too many doors to be right. Drawing a new one.");
                forget_map();
            }
        }
        m_learned.hints = hints;
        m_learned.from = from.value_or(m_learned.from);
        m_learned.reached.resize(m_explore.hints.size());
        m_learned.landings.resize(m_explore.hints.size() + 1);
        m_learned.terrain.walk(m_place, m_place);
        m_map = m_learned.terrain;
        m_reached = m_learned.reached;
        m_knew_the_way = !m_learned.way.empty() && !is_wrong_door(door_of(m_learned.way));
        if (m_explore.end == StoryExplore::End::HINTS && !m_explore.holes){
            //  Nothing tries a closed way again later in such a search, and it can have
            //  been a person who stood there.
            m_map.release(true);
            std::fill(m_reached.begin(), m_reached.end(), std::nullopt);
        }
        if (is_to_ladder() && !m_learned.way.empty()){
            const StoryWayLeg& into = m_learned.way.back();
            const StoryLink link{
                .from = door_of(m_learned.way), .degrees = map_direction(into.degrees), .press = into.press, .to = into.to
            };
            if (into.link && !m_map.link_near(link.from, link.degrees)){
                m_map.add_link(link);
            }
        }

        m_new_level = m_map.new_level();
        for (const std::optional<StoryPlace>& landing : m_learned.landings){
            m_new_level = std::max(m_new_level, landing ? landing->level + 1 : 0);
        }
        for (const StoryWayLeg& leg : m_learned.way){
            m_new_level = std::max(m_new_level, leg.to.level + 1);
        }
    }
    void keep(){
        m_backend.save_learned_ways(write_learned_way(m_backend.load_learned_ways(), m_explore.id, m_learned));
    }

    void forget_map(){
        m_learned.terrain = StoryTerrain();
        std::fill(m_learned.reached.begin(), m_learned.reached.end(), std::nullopt);
    }
    //  The search found no other one. So the step that failed behind the door can have
    //  failed for another reason.
    void forget_wrong_doors(){
        m_any_door = true;
        if (!m_learned.wrong_doors.empty()){
            m_backend.log("Search: no other door was found, so one that was wrong before can be the right one.");
            m_learned.wrong_doors.clear();
        }
    }

    //  With a last step into what it leads to.
    std::vector<StoryWayLeg> way_that_worked() const{
        constexpr double INTO_IT = 600;
        std::vector<StoryWayLeg> ret = m_trail.way();
        if (m_explore.end != StoryExplore::End::HINTS){
            const double degrees = map_direction(m_facing);
            ret.emplace_back(StoryWayLeg{
                .degrees = degrees, .ms = INTO_IT, .to = moved(m_place, degrees, INTO_IT), .press = m_done_by_a,
            });
        }
        return ret;
    }

    //  On the map of this search. The one that is kept only gets what is about
    //  certain: a wrong map is worse than none.
    template <typename Draw>
    void draw(const Draw& what, bool for_good = true){
        what(m_map);
        if (for_good && is_sure()){
            what(m_learned.terrain);
        }
    }
    bool is_sure() const{
        constexpr double SURE = 500;
        if (m_in_wrong_house || m_new_maps > 0 || std::max(m_uncertainty.x, m_uncertainty.y) > SURE){
            return false;
        }
        return m_learned.terrain.has_level(m_place.level) || landing_of(m_place.level);
    }
    //  Which of the falls ends on this level. None: another way leads there.
    std::optional<size_t> landing_of(int level) const{
        for (size_t c = 0; c < m_learned.landings.size(); c++){
            if (m_learned.landings[c] && m_learned.landings[c]->level == level){
                return c;
            }
        }
        return std::nullopt;
    }
    void draw_walk(const StoryPlace& from){
        draw([&](StoryTerrain& map){ map.walk(from, m_place); });
    }
    void draw_block(double degrees, int to_sides){
        draw([&](StoryTerrain& map){ map.block(m_place, degrees, to_sides); });
    }

    StoryFailure not_found() const{
        std::string hints = std::format("{} of {} hints were followed", m_followed.size(), m_explore.hints.size());
        if (!m_skipped.empty()){
            hints += ", not";
            for (const size_t index : m_skipped){
                hints += std::format(" {}", index + 1);
            }
        }
        return StoryFailure{
            .code = "way_not_found",
            .detail = std::format(
                "no way to the end of \"{}\" in {:.0f} s{}: {}, up to {:.1f} s of walking from the start",
                m_explore.id, seconds(std::chrono::duration_cast<Milliseconds>(m_backend.now() - m_started) - m_cleared),
                m_nothing_left ? ", and nothing is left to try" : "", hints, m_farthest / 1000
            ),
            .learned = !m_nothing_left && m_learned.terrain.learned() >= ENOUGH_LEARNED,
        };
    }


    //
    //  The order of the search
    //

    bool over() const{
        return m_done || m_failure || m_backend.now() >= m_deadline;
    }

    void search(){
        //  The step before it can have closed the menu.
        let_menu_fade_out();
        if (!in_control()){
            take_over(Hold{.from = m_place}, false);
        }
        m_area.look_at_start();
        if (over()){
            return;
        }
        if (is_in_area()){
            //  A scene before it can have led there.
            m_done = true;
            m_was_there = true;
            return;
        }

        if (m_knew_the_way && try_way_that_worked()){
            return;
        }

        bool followed = false;
        m_in_hints = true;
        m_from = m_place.level == 0 ? StoryPlace() : m_place;
        for (size_t c = m_platform; c < m_explore.hints.size() && !over(); c++){
            followed = follow_hint(c);
            if (m_fell){
                //  On from the hint after the one that led to the platform.
                m_fell = false;
                c = m_platform - 1;
                m_from = m_place;
            }
        }
        m_in_hints = false;
        m_parts_done = 1;
        if (over()){
            return;
        }
        if (m_explore.end == StoryExplore::End::HINTS){
            //  A wall was also tried next to that place. Nothing goes on without a
            //  ladder.
            m_done = followed && !skipped_ladder() && go_to(m_from);
            return;
        }
        if (is_in_area()){
            m_done = true;
            return;
        }
        m_area.left_start();
        m_line.reset();
        m_backend.log("Search: no hints are left. Looking around.");
        const double degrees = m_explore.hints.back().degrees;
        m_looks_around = true;
        push(degrees);
        m_nothing_left = search_around(m_place, degrees, m_deadline);
    }

    bool skipped_ladder() const{
        return std::any_of(m_skipped.begin(), m_skipped.end(), [&](size_t index){
            return m_explore.hints[index].until == StoryHint::Until::LADDER;
        });
    }

    //  Returns whether the search is over with it.
    bool try_way_that_worked(){
        m_backend.log("Search: a way that worked is known. Trying it first.");
        const StoryWayLeg last = m_learned.way.back();
        const bool followed = follow_way();
        bool there = followed;
        m_way_worked = m_done;
        if (!there && !over()){
            m_backend.log("Search: that way did not work this time. On with the map.");
            there = go_to(last.to);
            if (!there && !over() && !m_explore.holes){
                start_new_map();
            }
        }
        if (over()){
            return true;
        }
        if (there && m_explore.end == StoryExplore::End::HINTS){
            m_done = true;
            m_way_worked = followed;
            return true;
        }
        if (there){
            //  It has to be around here.
            m_looks_around = true;
            push(last.degrees);
            search_around(last.to, last.degrees, m_backend.now() + (m_deadline - m_backend.now()) / 4);
            m_looks_around = false;
        }
        m_parts_done = 0;
        return over();
    }

    //  The way that worked the last time.
    bool follow_way(){
        constexpr size_t MAX_DETOURS = 3;
        const std::vector<StoryWayLeg> way = m_learned.way;
        m_goal = m_path;
        size_t detours = 0;
        for (size_t c = 0; c < way.size() && !over(); c++){
            m_parts_done = c + 1 == way.size() ? 1 : (double)c / (double)way.size();
            const size_t links = m_links_used;
            if (way[c].link ? follow_link(way[c]) : follow_leg(way[c])){
                continue;
            }
            if (over()){
                return false;
            }
            if (m_links_used == links && !way[c].link && go_on_from_goal()){
                continue;
            }
            if (m_links_used == links || detours++ >= MAX_DETOURS){
                return false;
            }
            //  Somewhere else than planned: through a door, or down a hole.
            const auto found = std::find_if(way.begin(), way.end(), [&](const StoryWayLeg& leg){
                return leg.link && leg.to.level == m_place.level;
            });
            if (found == way.end()){
                return false;
            }
            c = (size_t)(found - way.begin());
            m_goal = m_path;
        }
        return !over();
    }
    //  Something is in the way. Around it to where the leg should have ended.
    bool go_on_from_goal(){
        constexpr size_t MAX_PIECES = 20;
        m_backend.log_detail("Search: the way that worked is closed here. Around it.");
        const size_t links = m_links_used;
        const StoryPlace there{
            .level = m_place.level, .x = m_place.x + m_goal.x - m_path.x, .y = m_place.y + m_goal.y - m_path.y
        };
        return go_to(there, 1.5, MAX_PIECES) && m_links_used == links;
    }
    //  Returns whether the player is where it leads to.
    bool follow_leg(const StoryWayLeg& leg){
        constexpr size_t MAX_TRIES = 12;
        //  From where the last one should have ended, so that being next to it
        //  does not add up.
        m_goal = moved(m_goal, leg.degrees, leg.ms);
        const double side = offset(m_path, leg.degrees, m_goal).aside < 0 ? -90 : 90;
        size_t sidesteps = 0;
        std::optional<StoryPlace> aside_from;
        const size_t links_before = m_links_used;
        for (size_t tries = 0; tries < MAX_TRIES && !over(); tries++){
            const double left = offset(m_path, leg.degrees, m_goal).along;
            if (left < CELL / 2 && !leg.wall){
                return true;
            }
            if (left < -CELL){
                //  Past the wall: they are next to it. Back to where it was.
                after(hold(leg.degrees + 180, -left));
                return !over() && m_links_used == links_before;
            }
            const double away = distance(m_path, m_goal);
            const bool straight = away < 3 * CELL || left < away / 2;
            const Hold held = hold(
                straight ? leg.degrees : direction(m_path, m_goal),
                (straight ? left : away) + (leg.wall ? 3 * CELL : 0)
            );
            if (aside_from && offset(held.from, leg.degrees, m_place).along >= CELL){
                //  The way is here, and not where it was thought to be.
                m_goal = moved(m_goal, leg.degrees + 90, offset(*aside_from, leg.degrees, m_path).aside);
                aside_from.reset();
                sidesteps = 0;
            }
            const double rest = offset(m_path, leg.degrees, m_goal).along;
            //  Two runs are not equally fast.
            if (held.stalled && !leg.press && rest <= CELL + 0.1 * leg.ms){
                draw_walk(held.from);
                m_goal = moved(m_goal, leg.degrees, -rest);
                return true;
            }
            const size_t links = m_links_used;
            const bool free = after(held, leg.press);
            if (over() || m_links_used != links){
                return false;
            }
            if (free){
                continue;
            }
            if (leg.press || sidesteps == 2){
                return false;
            }
            //  Past a corner, most likely.
            if (!aside_from){
                aside_from = m_path;
            }
            after(hold(leg.degrees + (sidesteps == 0 ? side : -side), sidesteps == 0 ? CELL : 2 * CELL));
            sidesteps++;
            if (m_links_used != links){
                return false;
            }
        }
        return false;
    }
    bool follow_link(const StoryWayLeg& leg){
        const bool falls = m_explore.holes && !leg.press;
        if (falls){
            //  The one that the game takes now.
            if (const std::optional<size_t> index = landing_of(leg.to.level)){
                m_platform = *index;
            }else{
                m_learned.landings[m_platform] = leg.to;
            }
        }
        const StoryPlace foot = moved(m_place, leg.degrees, leg.ms);
        if (!falls && !m_map.link_near(foot, map_direction(leg.degrees))){
            m_map.add_link(StoryLink{.from = foot, .degrees = map_direction(leg.degrees), .press = leg.press, .to = leg.to});
        }
        const bool ret = go_through(foot, leg.degrees, leg.press) && m_place.level == leg.to.level;
        m_goal = m_path;
        return ret;
    }
    //  Through a ladder, a door or a hole. Returns whether it was one, to
    //  anywhere.
    bool go_through(const StoryPlace& foot, double degrees, bool press){
        constexpr size_t MAX_TRIES = 8;
        const size_t links = m_links_used;
        size_t sidesteps = 0;
        for (size_t tries = 0; tries < MAX_TRIES && !over() && m_links_used == links; tries++){
            const Hold held = hold(degrees, std::max(0., offset(m_place, degrees, foot).along) + LAST_PUSH);
            after(held, press);
            if (held.left || over() || m_links_used != links){
                //  A battle can come before it.
                continue;
            }
            if (sidesteps == 2){
                break;
            }
            //  They are narrow.
            after(hold(degrees + (sidesteps == 0 ? 90 : -90), sidesteps == 0 ? CELL : 2 * CELL));
            sidesteps++;
        }
        return m_links_used != links;
    }

    //  Returns whether it was, more or less. The next hint starts there.
    bool follow_hint(size_t index){
        const StoryHint& hint = m_explore.hints[index];
        m_backend.log(std::format("Search: hint {} of {}, {}.", index + 1, m_explore.hints.size(), name_of(hint)));
        m_parts_done = (double)index / (double)m_explore.hints.size();

        std::optional<StoryPlace>& known = m_reached[index];
        std::optional<StoryPlace> reached;
        if (known && go_to(*known)){
            reached = known;
        }else if (!over() && !m_fell){
            reached = follow(hint);
        }
        m_line.reset();
        if (!reached){
            if (!over() && !m_fell){
                m_backend.log(std::format("Search: hint {} could not be followed. Skipping it.", index + 1));
                m_skipped.insert(index);
            }
            return false;
        }
        m_skipped.erase(index);
        known = reached;
        if (is_sure()){
            m_learned.reached[index] = reached;
        }
        m_from = *reached;
        m_followed.insert(index);
        if (hint.platform){
            m_platform = index + 1;
        }
        return true;
    }

    std::optional<StoryPlace> follow(const StoryHint& hint){
        using Until = StoryHint::Until;
        const double time = (double)hint.time.count();
        Line line{.from = m_from, .degrees = hint.degrees, .length = time};
        double to_sides = 0;
        Milliseconds patience = 0ms;
        switch (hint.until){
        case Until::TIME:
            to_sides = std::max(4000., 1.5 * time);
            patience = 60s + 10 * hint.time;
            break;
        case Until::WALL:
            line.length = time > 0 ? 1.6 * time + 1500 : 20000;
            to_sides = 3 * CELL;
            patience = 60s + 5 * hint.time;
            break;
        case Until::LADDER:
            line.length = time > 0 ? 2 * time + 3000 : 20000;
            to_sides = 3000;
            patience = 120s + 5 * hint.time;
            break;
        }
        //  A ladder is narrow, so nothing next to a wall is left out.
        m_guesses = hint.until == Until::LADDER ? 0 : 4;
        m_line = line;
        m_line_ends = false;
        if (hint.until == Until::TIME){
            m_line_length = time;
        }else{
            m_line_length = std::max(time, 6000.);
        }

        const auto last_moment = [&]{
            //  Some of the time is for the other hints.
            const WallClock now = m_backend.now();
            return std::min(now + patience, now + (m_deadline - now) * 7 / 10);
        };
        WallClock give_up = last_moment();
        const size_t climbs = m_climbs;
        StoryPlace far = m_place;
        bool released = false;
        if (hint.until == Until::LADDER){
            //  A was not pressed at all that counts as a wall.
            m_map.release(true);
        }
        while (!over() && !m_fell){
            if (hint.until == Until::LADDER && m_climbs != climbs){
                return m_place;
            }
            if (is_to_ladder() && m_place.level != far.level){
                //  By accident. If that ladder is the one of the next hint, it is on the
                //  map now.
                if (go_to(far)){
                    continue;
                }
                far = m_place;
            }
            if (line.along(m_place) > line.along(far) + 100){
                far = m_place;
            }
            if (hint.until == Until::TIME && line.along(m_place) >= time - CELL / 2){
                return m_place;
            }

            std::optional<std::vector<StoryPiece>> way;
            const bool in_time = m_backend.now() < give_up;
            if (in_time){
                const double behind = hint.until == Until::WALL ? line.along(far) - 3 * CELL : -10 * CELL;
                if (hint.until == Until::LADDER){
                    way = way_to_known_ladder(line, behind, to_sides);
                }
                if (!way){
                    way = m_map.find_way(m_place, strip_goal(line, m_place, behind, to_sides));
                }
            }
            if (way && !way->empty()){
                go(way->front());
                continue;
            }
            if (hint.until == Until::LADDER){
                if (way){
                    m_backend.log_detail("Search: no ladder there.");
                }
                if (in_time && !released){
                    //  The player was not always where the map had them.
                    released = true;
                    m_map.forget_contacts();
                }else if (is_to_ladder() && !m_learned.wrong_doors.empty() && !m_any_door){
                    m_backend.log("Search: no other ladder was found, so one that was wrong before can be the right one.");
                    m_any_door = true;
                    m_map.forget_contacts();
                }else{
                    return std::nullopt;
                }
                m_map.release(true);
                give_up = last_moment();
                continue;
            }
            if (way){
                if (hint.until == Until::TIME){
                    return m_place;
                }
                m_backend.log_detail("Search: no wall there.");
                return m_place;
            }

            //  Nothing goes on that way.
            const bool early = line.along(far) < time / 2;
            if (hint.until != Until::WALL || early){
                if (in_time && !released){
                    released = true;
                    to_sides = std::max(to_sides, 9 * CELL);
                    if (m_map.release(false) > 0 || hint.until == Until::WALL){
                        continue;
                    }
                }
            }
            if (hint.until == Until::TIME && early){
                return std::nullopt;
            }
            if (hint.until == Until::TIME || early){
                m_backend.log_detail(std::format("Search: that is as far as it goes, {:.1f} s.", line.along(far) / 1000));
            }
            if (hint.until == Until::TIME && distance(m_place, far) > 2 * CELL){
                go_to(far);
            }
            return far;
        }
        return std::nullopt;
    }

    //  None: no ladder in that strip is on the map, or none that the search may take.
    std::optional<std::vector<StoryPiece>> way_to_known_ladder(const Line& line, double behind, double to_sides) const{
        std::optional<StoryLink> nearest;
        for (const StoryLink& link : m_map.links()){
            const StoryOffset at = offset(line.from, line.degrees, link.from);
            if (link.press && link.from.level == m_place.level && angle_between(link.degrees, line.degrees) <= 50 &&
                at.along >= behind && at.along <= line.length && std::abs(at.aside) <= to_sides &&
                !is_refused(link.from, link.degrees) &&
                (!nearest || distance(m_place, link.from) < distance(m_place, nearest->from))
            ){
                nearest = link;
            }
        }
        return nearest ? m_map.find_way(m_place, place_goal(nearest->to, 0)) : std::nullopt;
    }

    bool near(const StoryPlace& place) const{
        return m_place.level == place.level && distance(m_place, place) <= 2 * CELL;
    }
    //  Over the map. Returns whether the player got there.
    bool go_to(const StoryPlace& place, double reach = 0, size_t max_pieces = 80){
        bool released = false;
        for (size_t c = 0; c < max_pieces && !over(); c++){
            const std::optional<std::vector<StoryPiece>> way = m_map.find_way(m_place, place_goal(place, reach));
            if (way && way->empty()){
                return true;
            }
            if (m_fell && m_in_hints){
                //  To another place first: the hints say which one.
                return false;
            }
            if (way){
                go(way->front());
                continue;
            }
            if (released || m_map.release(false) == 0){
                return near(place);
            }
            released = true;
        }
        return false;
    }

    //  There has to be a way, so the map is wrong somewhere, and so is the one
    //  that is kept. The new one starts where the player is now, which is not
    //  known well enough to keep it.
    void start_new_map(){
        m_backend.log("Search: the map must be wrong somewhere. Drawing a new one.");
        m_new_maps++;
        forget_map();
        std::fill(m_reached.begin(), m_reached.end(), std::nullopt);
        m_map = StoryTerrain();
        m_map.walk(m_place, m_place);
        m_trail.start_new_map();
        m_uncertainty = {};
    }

    //  Outward from a place, to where nobody has been yet. First that way.
    //  Returns whether nothing is left to try.
    bool search_around(StoryPlace center, double degrees, WallClock until){
        enum class Stage{
            //  Quickly, past what is next to a known wall.
            ROUGH,
            //  Every place.
            FINE,
            //  Also through what was in the way once: it could have been a
            //  person, or the map is wrong.
            AGAIN,
        };
        Stage stage = Stage::ROUGH;
        m_guesses = 4;
        while (!over() && m_backend.now() < until){
            const auto is_new = [&](const StoryCell& cell){
                if (m_map.ground(cell) != StoryGround::UNKNOWN){
                    return false;
                }
                for (int x = -1; x <= 1 && stage == Stage::ROUGH; x++){
                    for (int y = -1; y <= 1; y++){
                        if (m_map.ground({cell.level, cell.x + x, cell.y + y}) == StoryGround::WALKED){
                            return false;
                        }
                    }
                }
                return true;
            };
            const std::optional<std::vector<StoryPiece>> way = m_map.find_way(m_place, StoryWayGoal{
                .cost = [&](const StoryCell& cell) -> std::optional<double>{
                    if (!is_new(cell)){
                        return std::nullopt;
                    }
                    const StoryPlace place = StoryTerrain::center_of(cell);
                    const double away = distance(center, place) / CELL;
                    const double along = offset(center, degrees, place).along / CELL;
                    return 0.3 * away + (away > 1 ? 4 * (1 - along / away) : 0);
                },
            });
            if (way && !way->empty()){
                //  Into the new ground for a while.
                go(way->front(), way->size() == 1 ? 2 * CELL : 0);
                continue;
            }
            switch (stage){
            case Stage::ROUGH:
                stage = Stage::FINE;
                m_guesses = 0;
                m_map.release(false);
                break;
            case Stage::FINE:
                stage = Stage::AGAIN;
                m_backend.log("Search: all of it is closed. Trying what was in the way once more.");
                m_map.release(true);
                m_map.forget_contacts();
                break;
            case Stage::AGAIN:
                if (m_new_maps >= MAX_NEW_MAPS){
                    return true;
                }
                forget_wrong_doors();
                start_new_map();
                center = m_place;
                stage = Stage::ROUGH;
                m_guesses = 4;
                break;
            }
        }
        return false;
    }


    //
    //  On the way
    //

    void go(const StoryPiece& piece, double further = 0){
        if (piece.link){
            if (!go_through(piece.link->from, piece.degrees, piece.link->press) && !over()){
                m_backend.log_detail("Search: that ladder or door is not where the map has it.");
                draw([&](StoryTerrain& map){ map.remove_link(*piece.link); });
            }
            return;
        }
        const double along = offset(m_place, piece.degrees, piece.to).along;
        const double away = distance(m_place, piece.to);
        //  Straight to the end of a long piece, so that being next to the middle
        //  of a cell does not add up.
        const bool straight = away >= 3 * CELL && along > away / 2;
        const double degrees = straight ? direction(m_place, piece.to) : piece.degrees;
        double ms = (straight ? away : along) + further;
        const bool seen = m_seen;
        m_seen = ms >= MIN_HOLD_TO_SEE;
        if (!m_seen && (!seen || m_map.ground(StoryTerrain::cell_at(piece.to)) != StoryGround::WALKED)){
            //  Not always the same, or the player could go to and fro past a
            //  place for ever.
            m_holds++;
            ms = MIN_HOLD_TO_SEE + (double)(m_holds * 7 % 5) * 25;
        }
        const Hold held = hold(degrees, ms);
        after(held);
        if (held.stalled || held.left || held.aside || over()){
            return;
        }
        if (ms >= MIN_HOLD_TO_SEE && distance(m_place, piece.to) > CELL + further){
            //  Along something instead of there. What is it?
            after(hold(map_direction(direction(m_place, piece.to)), distance(m_place, piece.to)));
        }
    }
    void push(double degrees){
        if (!over()){
            after(hold(degrees, LAST_PUSH));
        }
    }

    Hold hold(double degrees, double ms){
        ms = std::clamp(ms, MIN_HOLD, MAX_HOLD);
        degrees = std::fmod(degrees + 360, 360);
        double stick = degrees;
        const double facing = m_facing;
        if (m_explore.free_camera){
            //  A free camera turns along with a player who goes to the side, so
            //  they only ever go straight on.
            const double turn = turn_from_to(m_camera, degrees);
            if (std::abs(turn) >= 2){
                turn_free_camera(m_backend, turn);
                m_camera = degrees;
            }
            degrees = m_camera;
            stick = 0;
        }
        Hold ret{.from = m_place, .degrees = degrees};
        m_facing = degrees;

        StoryOdometer odometer(degrees, m_explore.free_camera, m_delay);
        const auto place = [&]{
            const StoryPlace walked = odometer.walked();
            return StoryPlace{.level = m_place.level, .x = ret.from.x + walked.x, .y = ret.from.y + walked.y};
        };
        const Milliseconds time = milliseconds(ms);
        const bool stopped = m_backend.hold_stick(stick, time, [&](const StoryWalkFrame& frame){
            if (parts_done(place()) >= 0.5){
                m_area.left_start();
            }
            m_area.add(frame.area);
            if (m_area.reached() || m_area.unread()){
                return true;
            }
            if (frame.left_overworld){
                ret.left = true;
                return true;
            }
            if (odometer.add(frame.at_ms, frame.motion)){
                return true;
            }
            ret.aside = std::abs(offset(ret.from, degrees, place()).aside) > MAX_ASIDE;
            return ret.aside;
        });
        odometer.finish(stopped ? odometer.elapsed_ms() : ms);
        if (const std::optional<double> delay = odometer.delay_ms()){
            m_delay = std::min(*delay, m_delay.value_or(*delay));
        }
        m_place = place();
        m_path = StoryPlace{.x = m_path.x + m_place.x - ret.from.x, .y = m_path.y + m_place.y - ret.from.y};
        ret.stalled = !ret.left && !ret.aside && (odometer.stalled() || (!stopped && distance(ret.from, m_place) < STANDS * ms));
        const double walked = distance(ret.from, m_place);
        if (ret.stalled && walked < 50 && m_last_walked > 0 && angle_between(degrees, m_last_degrees) <= 25){
            //  They already came to it at the end of the last hold, which no
            //  frame shows.
            constexpr double NOT_SEEN = 250;
            const double back = std::min(m_last_walked, NOT_SEEN) / 2;
            m_place = moved(m_place, m_last_degrees, -back);
            m_path = moved(m_path, m_last_degrees, -back);
            ret.from = m_place;
        }
        m_last_walked = ret.stalled || ret.left ? 0 : walked;
        m_last_degrees = degrees;
        m_line_ends |= ret.stalled && m_line && angle_between(degrees, m_line->degrees) <= 25;
        const StoryPlace uncertainty = odometer.uncertainty();
        add_uncertainty(uncertainty.x, uncertainty.y);
        m_trail.add(ret.from, m_place, uncertainty_here(), ret.stalled);
        m_farthest = std::max(m_farthest, distance(StoryPlace(), m_place));
        if (ret.left && odometer.elapsed_ms() == 0){
            //  A battle that started before they turned that way.
            m_facing = facing;
        }
        m_backend.log_detail(std::format(
            "Search: {:.0f} degrees for {} ms: {}. At {:.0f} (+-{:.0f}), {:.0f} (+-{:.0f}) of level {}.",
            std::fmod(std::round(degrees), 360), time.count(),
            ret.stalled ? "something is in the way" : ret.left ? "something took over" : ret.aside ? "slid along something" : "went on",
            m_place.x, m_uncertainty.x, m_place.y, m_uncertainty.y, m_place.level
        ));
        return ret;
    }
    //  How much of the hints was followed, 0 to 1.
    double parts_done(const StoryPlace& place) const{
        if (!m_line){
            return m_parts_done;
        }
        const double part = m_line_ends ? 1 : std::clamp(m_line->along(place) / m_line_length, 0., 1.);
        return m_parts_done + part / (double)m_explore.hints.size();
    }

    //  "press": A is needed there. Returns whether nothing is in the way.
    bool after(const Hold& held, bool press = false){
        if (m_area.unread()){
            m_area.read();
        }
        if (m_area.reached()){
            draw_walk(held.from);
            m_done = true;
            return true;
        }
        if (held.left){
            take_over(held, false);
            return true;
        }
        draw_walk(held.from);
        if (held.stalled){
            return obstacle(held, press);
        }
        if (held.aside){
            draw_block(map_direction(held.degrees), 0);
            return false;
        }
        return true;
    }

    bool in_control(){
        const StoryScreen screen = m_backend.read_screen();
        if (screen.y_comm){
            return true;
        }
        if (seen_on(screen) != StorySeen::OVERWORLD || confirm_story_control(m_backend)){
            return false;
        }
        let_menu_fade_out();
        return true;
    }
    //  Else it is taken for a door or a fall.
    void let_menu_fade_out(){
        m_backend.wait(MENU_FADE_OUT);
        //  How long it takes was never measured.
        m_backend.wait_for_screen(MENU_FADE_OUT, [](const StoryScreen& screen){ return screen.fade != StoryFade::WHITE; });
    }


    //
    //  Something in the way
    //

    //  True: it is not in the way any more.
    bool obstacle(const Hold& held, bool press){
        const double degrees = map_direction(held.degrees);
        //  A ladder or a door is only a part of a wall.
        const std::optional<StoryContact> wall = known_wall(degrees);
        const bool climbed = !press && m_map.link_near(m_place, degrees);
        const bool known = climbed || (wall && (m_guesses > 0 || std::abs(offset(m_place, degrees, wall->place).aside) <= NARROW));
        if (!known || distance(held.from, m_place) < 100){
            if (!in_control()){
                take_over(held, false);
                return true;
            }
        }
        if (!known && (m_explore.end == StoryExplore::End::SCENE || m_explore.end == StoryExplore::End::BATTLE)){
            m_backend.wait(SCENE_STARTS);
            if (!in_control()){
                take_over(held, false);
                return true;
            }
        }
        if (!known && is_to_ladder() && is_refused(m_place, degrees)){
            //  Nobody knows what A does there.
            m_not_for_good.emplace_back(m_place);
        }else if ((!known || press) && try_a(held)){
            return true;
        }

        if (wall){
            stand_at(*wall);
        }
        const bool for_good = std::none_of(m_not_for_good.begin(), m_not_for_good.end(), [&](const StoryPlace& place){
            return near(place);
        });
        if (!known){
            draw([&](StoryTerrain& map){ map.add_contact(m_place, degrees); }, for_good);
        }
        //  The more often it was in the way around here, the wider it is.
        const bool diagonal = std::fmod(degrees, 90) != 0;
        const int before = (int)m_map.contacts_around(m_place, degrees, 5 * CELL);
        draw([&](StoryTerrain& map){ map.block(m_place, degrees, diagonal ? 0 : std::min(before, m_guesses)); }, for_good);
        return false;
    }

    //  The wall that the player stands against now, if they did before.
    std::optional<StoryContact> known_wall(double degrees, double reach = 0) const{
        const bool upright = std::fmod(degrees, 180) == 0;
        reach = std::max(reach, std::min(100 + (upright ? m_uncertainty.y : m_uncertainty.x), 600.));
        //  Walls are long. But as soon as the place is not known well, one further
        //  along can be another one.
        return m_map.contact_near(m_place, degrees, reach, reach <= CELL ? 5 * CELL : 2 * CELL);
    }
    //  It is the same one as then, so the place is known better now.
    void stand_at(const StoryContact& contact){
        m_place = moved(m_place, contact.degrees, offset(m_place, contact.degrees, contact.place).along);
        double& known = std::fmod(contact.degrees, 180) == 0 ? m_uncertainty.y : m_uncertainty.x;
        known = std::min(known, AT_A_KNOWN_PLACE);
        draw_walk(m_place);
        m_trail.correct(m_place, uncertainty_here());
    }
    void add_uncertainty(double x, double y){
        m_uncertainty.x = std::hypot(m_uncertainty.x, x);
        m_uncertainty.y = std::hypot(m_uncertainty.y, y);
        m_trail.add_error(std::hypot(x, y));
    }
    double uncertainty_here() const{
        return std::hypot(m_uncertainty.x, m_uncertainty.y);
    }

    //  It can be a ladder, a door or someone. True: the way goes on somewhere
    //  else now, or nothing is in the way any more.
    bool try_a(const Hold& held){
        m_backend.press(BUTTON_A, 80ms, 0ms);
        const bool moves = picture_moves();
        const Hold here{.from = m_place, .degrees = held.degrees};
        if (seen_on(m_backend.read_screen()) == StorySeen::OVERWORLD){
            if (!moves){
                return false;
            }
            wait_until_still();
            if (in_control()){
                use_link(held.degrees, true);
                return true;
            }
        }
        const size_t links = m_links_used;
        take_over(here, true);
        if (over() || m_links_used != links){
            return true;
        }
        //  Someone who stays there, or a thing that is gone now?
        const Hold again = hold(held.degrees, 2 * CELL);
        if (again.left){
            take_over(again, false);
            return true;
        }
        draw_walk(again.from);
        if (again.stalled){
            //  Most people walk on, or are not there at all the next time.
            m_not_for_good.emplace_back(m_place);
        }
        return !again.stalled;
    }
    //  Without the stick: the player climbs.
    bool picture_moves(){
        constexpr double CLIMBS = 350;
        double moving = 0;
        std::optional<double> last;
        bool ret = false;
        m_backend.watch(1000ms, [&](const StoryWalkFrame& frame){
            moving += last && is_moving(frame.motion) ? frame.at_ms - *last : 0;
            last = frame.at_ms;
            ret = moving >= CLIMBS;
            return ret || frame.left_overworld;
        });
        return ret;
    }
    void wait_until_still(){
        constexpr double STILL = 700;
        double still = 0;
        std::optional<double> last;
        m_backend.watch(12s, [&](const StoryWalkFrame& frame){
            const double gap = last ? frame.at_ms - *last : 0;
            still = is_moving(frame.motion) ? 0 : still + gap;
            last = frame.at_ms;
            return still >= STILL || frame.left_overworld;
        });
    }

    //  To another level.
    void use_link(double degrees, bool press){
        degrees = map_direction(degrees);
        std::optional<StoryLink> link = m_map.link_near(m_place, degrees);
        if (!link){
            StoryPlace to = m_place;
            to.level = m_new_level++;
            link = StoryLink{.from = m_place, .degrees = degrees, .press = press, .to = to};
            m_map.add_link(*link);
        }
        if (is_sure() && !m_learned.terrain.link_near(m_place, degrees)){
            m_learned.terrain.add_link(*link);
        }
        m_backend.log_detail(std::format("Search: {}, to level {} of the map.", press ? "climbed" : "through a door", link->to.level));
        //  Behind it is no ground, on both sides of it.
        draw_block(degrees, 0);
        m_place = link->to;
        m_uncertainty = {.x = AT_A_KNOWN_PLACE, .y = AT_A_KNOWN_PLACE};
        draw_block(std::fmod(degrees + 180, 360), 0);
        m_trail.add_link(degrees, press, m_place);
        m_links_used++;
        if (press){
            m_climbs++;
            m_climbed = degrees;
        }
        draw_walk(m_place);
        look_whether_arrived();
    }

    //  After what can bring the player somewhere else: a door, a scene, a trainer.
    void look_whether_arrived(){
        if (over()){
            return;
        }
        if (m_explore.arrived){
            m_done = m_explore.arrived();
            let_menu_fade_out();
        }else{
            m_done = is_in_area();
        }
    }
    //  By its name on the save screen. The banner may have shown in a scene, where
    //  nobody looked at it.
    bool is_in_area(){
        if (m_explore.end != StoryExplore::End::AREA || !m_backend.is_english()){
            return false;
        }
        const bool ret = look_at_story_place(m_backend) == m_explore.area;
        let_menu_fade_out();
        return ret;
    }


    //
    //  Something took over from the player
    //

    bool is_wrong_door(const StoryPlace& place) const{
        return std::any_of(m_learned.wrong_doors.begin(), m_learned.wrong_doors.end(), [&](const StoryPlace& door){
            return same_door(door, place);
        });
    }
    bool is_to_ladder() const{
        return m_explore.end == StoryExplore::End::HINTS && m_explore.hints.back().until == StoryHint::Until::LADDER;
    }
    //  The door that the player came by is right at the start, and the hints lead away
    //  from it. It only counts when no other one is found.
    bool came_by(double degrees) const{
        return !m_any_door && same_door(StoryPlace(), m_place) && angle_between(degrees, m_explore.hints.front().degrees) > 45;
    }
    //  Of a search for a ladder: not back by the one that led to the start, nor a wrong
    //  one. When no other one is found, only the last wrong one of several is left out.
    //  After a long search the player can be far from where the map says. Then only the
    //  way it goes tells that it is the one back.
    bool is_refused(const StoryPlace& foot, double degrees) const{
        if (m_came_by.climbed && angle_between(degrees, *m_came_by.climbed + 180) <= 50 && (
            same_door(StoryPlace(), foot) ||
            (is_to_ladder() && angle_between(degrees, m_explore.hints.back().degrees) > 90)
        )){
            return true;
        }
        const std::vector<StoryPlace>& wrong = m_learned.wrong_doors;
        return m_any_door
            ? wrong.size() > 1 && same_door(wrong.back(), foot)
            : is_wrong_door(foot);
    }
    bool is_wanted(StorySeen fade) const{
        return
            !m_wrong_levels.contains(m_place.level) && (
                (fade == StorySeen::FADE_BLACK && m_explore.end == StoryExplore::End::FADE_BLACK) ||
                (fade == StorySeen::FADE_WHITE && m_explore.end == StoryExplore::End::FADE_WHITE)
            );
    }

    //  "by_a": after A at something in the way, so it did not start by itself.
    void take_over(const Hold& held, bool by_a){
        //  Nothing is pressed until it shows what it is.
        size_t black = 0;
        size_t white = 0;
        bool battle = false;
        bool text = false;
        size_t battle_texts = 0;
        const WallClock start = m_backend.now();
        WallClock last_seen = start;
        while (!battle && !text){
            const StoryScreen screen = m_backend.read_screen();
            const StorySeen seen = seen_on(screen);
            battle = seen == StorySeen::BATTLE;
            //  A battle has its texts in a black box.
            text = seen == StorySeen::DIALOG && screen.dialog == StoryDialog::WHITE;
            battle_texts += seen == StorySeen::DIALOG && screen.dialog == StoryDialog::BLACK;
            black += seen == StorySeen::FADE_BLACK;
            white += seen == StorySeen::FADE_WHITE;
            const WallClock now = m_backend.now();
            if (seen != StorySeen::OVERWORLD){
                last_seen = now;
            }else if (screen.y_comm){
                break;
            }else if (now - last_seen >= 2500ms){
                if (in_control()){
                    break;
                }
                last_seen = m_backend.now();
            }
            if (now - start >= 20s){
                //  Whatever it is, it needs a button. Weather and abilities can
                //  make the start of a battle as long as this.
                battle |= !text && battle_texts >= 10;
                text |= !battle;
            }
            m_backend.wait(200ms);
        }

        const std::optional<StorySeen> fade = black + white == 0
            ? std::nullopt
            : std::optional<StorySeen>(white > black ? StorySeen::FADE_WHITE : StorySeen::FADE_BLACK);
        if (!battle && fade && is_wanted(*fade)){
            if (!is_wrong_door(m_place) && came_by(held.degrees)){
                m_backend.log("Search: that is the door that the player came by.");
                m_learned.wrong_doors.emplace_back(m_place);
            }
            if (is_wrong_door(m_place)){
                leave_wrong_house(held, by_a);
                return;
            }
            draw_walk(held.from);
            m_done = true;
            m_done_by_a = by_a;
            m_at_door = true;
            return;
        }
        if (!battle && !text){
            if (fade){
                after_fade(held, by_a);
            }else{
                draw_walk(held.from);
            }
            return;
        }
        //  With a text about the fall.
        const bool fell = !battle && fade && m_explore.holes && !by_a && !at_the_end();
        if (!fell){
            draw_walk(held.from);
        }
        clear(held, by_a, battle, fell);
    }
    void leave_wrong_house(const Hold& held, bool by_a){
        //  As often as this, and there is no way past it.
        constexpr size_t MOST_TIMES = 8;
        m_backend.log("Search: this door was a wrong one before. Out again.");
        const StoryPlace door = m_place;
        const double degrees = map_direction(held.degrees);
        //  Nothing of it is kept: it can still be the right one.
        m_in_wrong_house = true;
        use_link(degrees, by_a);
        if (m_done){
            //  And it is.
            std::erase_if(m_learned.wrong_doors, [&](const StoryPlace& wrong){ return same_door(wrong, door); });
            m_in_wrong_house = false;
            return;
        }
        m_wrong_levels.insert(m_place.level);
        const StoryPlace inside = m_place;
        //  Who went in along a wall goes straight out. Stairs can turn on the way: the
        //  last ones are for them.
        for (const double turn : {180., 135., 225., 90., 270.}){
            if (m_place.level == inside.level && go_to(inside)){
                go_through(inside, degrees + turn, by_a);
            }
        }
        for (const StoryLink& link : m_map.links()){
            if (link.from.level == inside.level && link.to.level == m_place.level && distance(link.from, inside) <= 1.5 * CELL){
                //  Out where it came in: it is the same door, whichever way it went.
                m_place.level = door.level;
                break;
            }
        }

        //  That way is closed from now on.
        if (const std::optional<StoryLink> link = m_map.link_near(door, degrees)){
            m_map.remove_link(*link);
        }
        m_in_wrong_house = false;
        const StoryPlace outside = moved(door, degrees, by_a ? 0 : -CELL);
        if (m_place.level == door.level){
            m_place = outside;
            m_trail.correct(m_place, uncertainty_here());
            draw_walk(held.from);
        }
        m_map.block(outside, degrees, 1);
        if (++m_times_in_wrong_house >= MOST_TIMES){
            forget_wrong_doors();
        }
    }

    //  Of a search for a scene, which can start with a fade: that is no fall.
    bool at_the_end() const{
        return m_explore.end == StoryExplore::End::SCENE && !m_looks_around && !is_wrong_door(m_place) &&
            parts_done(m_place) >= 1 - 0.5 / (double)m_explore.hints.size();
    }

    void after_fade(const Hold& held, bool by_a){
        if (!m_explore.holes || by_a){
            draw_walk(held.from);
            use_link(held.degrees, by_a);
            return;
        }
        const double way = distance(held.from, m_place);
        const double toward = way < 100 ? held.degrees : direction(held.from, m_place);
        draw([&](StoryTerrain& map){ map.fall(held.from, toward, way); });
        m_falls++;
        m_backend.log(std::format("Search: fell through the floor ({}). Around that place from now on.", m_falls));

        std::optional<StoryPlace>& landing = m_learned.landings[m_platform];
        if (!landing){
            const StoryPlace platform = m_platform == 0 ? StoryPlace() : m_reached[m_platform - 1].value_or(StoryPlace());
            landing = StoryPlace{.level = m_new_level++, .x = platform.x, .y = platform.y};
        }
        const double degrees = map_direction(held.degrees);
        const StoryLink link{.from = moved(m_place, degrees, -1.5 * CELL), .degrees = degrees, .press = false, .to = *landing};
        draw([&](StoryTerrain& map){
            if (!map.link_near(link.from, degrees)){
                map.add_link(link, false);
            }
        });
        m_place = *landing;
        m_uncertainty = {.x = AT_A_KNOWN_PLACE, .y = AT_A_KNOWN_PLACE};
        m_trail.add_link(degrees, false, m_place);
        m_links_used++;
        m_fell = true;
        draw_walk(m_place);
    }

    //  Back where the way starts, someone asks whether the player wants to leave.
    bool at_the_way_in() const{
        constexpr double WAY_IN = 1200;
        return m_place.level == 0 && m_farthest >= 2 * WAY_IN && distance(StoryPlace(), m_place) <= WAY_IN;
    }

    bool goes_back(const Hold& held) const{
        return m_explore.no_going_back && angle_between(held.degrees, m_explore.hints.front().degrees) > 90;
    }

    //  Texts and battles. "battle": without a text before it. "fell": it comes
    //  after a fall through the floor.
    void clear(const Hold& held, bool by_a, bool battle, bool fell){
        const bool leave = !battle && (goes_back(held) || (!by_a && at_the_way_in()));
        const WallClock start = m_backend.now();
        StoryResult failure = mash_story(m_backend, StoryMash{
            .with_b = (by_a && !m_explore.talk) || leave,
            .flee = m_explore.flee && battle,
            //  The search can lead to whole scenes with battles in them.
            .timeout = 30min,
        });
        const Milliseconds took = std::chrono::duration_cast<Milliseconds>(m_backend.now() - start);
        m_cleared += took;
        m_deadline = std::min(m_deadline + took, m_last_deadline);
        if (failure){
            m_failure = std::move(failure);
            return;
        }
        let_menu_fade_out();

        const double degrees = map_direction(held.degrees);
        if (m_backend.battle_end != StoryBattleEnd::NO_BATTLE){
            //  The battle put it behind the player.
            m_camera = m_facing;
            //  A trainer talks first, and that text stays until a button. A wild
            //  Pokemon can also have to be fought, when the player cannot run.
            const bool trainer = !battle;
            const double shift = trainer ? 200 : 50;
            add_uncertainty(shift, shift);
            if (!trainer){
                m_backend.log_detail("Search: a wild battle is over.");
                return;
            }
            m_battles++;
            m_backend.log(std::format("Search: battle {} with a trainer is over.", m_battles));
            count(StoryExplore::End::BATTLE, m_battles, by_a);
            look_whether_arrived();
            return;
        }
        if (fell){
            after_fade(held, by_a);
            return;
        }
        if (by_a && !m_explore.talk){
            m_backend.log_detail("Search: someone or something with a text is in the way.");
            look_whether_arrived();
            return;
        }
        add_uncertainty(250, 250);
        if (leave){
            m_backend.log_detail("Search: a text at the way in. Not back there.");
            draw_block(degrees, 1);
            look_whether_arrived();
            return;
        }
        const bool again = std::any_of(m_texts.begin(), m_texts.end(), [&](const StoryPlace& place){
            return near(place);
        });
        m_texts.push_back(m_place);
        if (again){
            //  They do not let the player through.
            m_backend.log_detail("Search: the same text again. Not that way.");
            draw_block(degrees, 1);
            return;
        }
        m_scenes++;
        m_backend.log(std::format("Search: scene {} is over.", m_scenes));
        count(StoryExplore::End::SCENE, m_scenes, by_a);
        look_whether_arrived();
    }

    void count(StoryExplore::End what, size_t times, bool by_a = false){
        if (m_explore.end != what){
            return;
        }
        if (times >= m_explore.count){
            m_done = true;
            m_done_by_a = by_a;
        }else{
            m_trail.add_event();
        }
    }


    SwShStoryBackend& m_backend;
    const StoryExplore& m_explore;
    //  The door or ladder that the last search ended at.
    const SwShStoryBackend::Door m_came_by;
    StoryAreaWatch m_area;
    const WallClock m_started = m_backend.now();
    //  Texts and battles do not count, up to a limit.
    WallClock m_deadline;
    const WallClock m_last_deadline;
    Milliseconds m_cleared = 0ms;

    //  What is kept.
    StoryLearnedWay m_learned;
    //  The map of this search, and where the hints led to in it.
    StoryTerrain m_map;
    std::vector<std::optional<StoryPlace>> m_reached;
    StoryTrail m_trail;
    int m_new_level = 1;
    //  The map did not come out, so it was started over from where the player was.
    size_t m_new_maps = 0;

    //  Where the player is, about, and how far that can be off.
    StoryPlace m_place;
    StoryPlace m_uncertainty;
    //  The same without what was corrected on the way, and where the way that
    //  worked should have led to.
    StoryPlace m_path;
    StoryPlace m_goal;
    //  The last hold, if it ended while the player went.
    double m_last_walked = 0;
    double m_last_degrees = 0;
    //  The shortest one of all holds.
    std::optional<double> m_delay;
    double m_farthest = 0;
    //  The way they went last, and the way a free camera looks.
    double m_facing = 0;
    double m_camera = 0;

    //  Where the next hint starts.
    StoryPlace m_from;
    //  Falls end where this many hints led to. 0: at the start.
    size_t m_platform = 0;
    //  The hints start over from there.
    bool m_fell = false;
    bool m_in_hints = false;
    //  No hint and no known way says where the end is.
    bool m_looks_around = false;
    //  The hint that is followed.
    std::optional<Line> m_line;
    double m_line_length = 1;
    //  Something is in the way there, so it can be all of that hint.
    bool m_line_ends = false;
    //  What is behind the player of all hints, 0 to 1.
    double m_parts_done = 0;
    std::set<size_t> m_followed;
    std::set<size_t> m_skipped;

    //  As many cells to both sides of something in the way are most likely
    //  blocked too.
    int m_guesses = 4;
    size_t m_holds = 0;
    //  The last one was long enough to see whether the player went.
    bool m_seen = true;
    //  Ladders, doors and falls. Climbs: with A.
    size_t m_links_used = 0;
    size_t m_climbs = 0;
    //  The way the player climbed last.
    std::optional<double> m_climbed;
    size_t m_falls = 0;
    size_t m_scenes = 0;
    size_t m_battles = 0;
    std::vector<StoryPlace> m_texts;
    //  Behind doors that lead somewhere else.
    std::set<int> m_wrong_levels;
    bool m_in_wrong_house = false;
    size_t m_times_in_wrong_house = 0;
    //  No other door was found than the wrong ones.
    bool m_any_door = false;

    //  In the way, but the next try has to look there again.
    std::vector<StoryPlace> m_not_for_good;

    bool m_knew_the_way = false;
    //  The one of the last time did again.
    bool m_way_worked = false;
    //  It ended before the first step.
    bool m_was_there = false;
    bool m_done = false;
    bool m_done_by_a = false;
    //  The door that it ended at is not known to be the right one.
    bool m_at_door = false;
    bool m_nothing_left = false;
    StoryResult m_failure;
};


}   //  namespace


StoryResult explore_story(SwShStoryBackend& backend, const StoryExplore& explore){
    Explorer explorer(backend, explore);
    StoryResult result = explorer.run();
    //  Nothing is where it should be behind that ladder. A search that ends with its hints
    //  followed all of them, so another try would find no more, also where the map grew.
    const bool looked = result && (!result->learned || explore.end == StoryExplore::End::HINTS);
    if (looked && result->code == "way_not_found" && backend.last_door.climbed && !explorer.knew_the_way()){
        result->learned = remember_wrong_story_door(backend) || result->learned;
    }
    return result;
}

bool remember_wrong_story_door(SwShStoryBackend& backend){
    //  More of them than this, and the fault is most likely somewhere else.
    constexpr size_t MAX_WRONG_DOORS = 4;
    const SwShStoryBackend::Door door = std::exchange(backend.last_door, {});
    std::optional<StoryLearnedWay> learned = read_learned_way(backend.load_learned_ways(), door.id, door.hints);
    if (!learned || learned->way.empty()){
        return false;
    }
    const StoryPlace place = door_of(learned->way);
    std::vector<StoryPlace>& wrong = learned->wrong_doors;
    //  A ladder can be taken again while it counts as a wrong one.
    const auto again = door.climbed
        ? std::find_if(wrong.begin(), wrong.end(), [&](const StoryPlace& other){ return same_door(other, place); })
        : wrong.end();
    const bool more = again == wrong.end() && wrong.size() < MAX_WRONG_DOORS;
    if (more){
        //  The way to it stays: it is used again when the search finds no other door.
        wrong.emplace_back(place);
        backend.log(std::format("Search {}: that door led somewhere else. The next search goes on past it.", door.id));
    }else if (door.before){
        //  None of the ladders there was the right one. So they are in the wrong place.
        wrong.clear();
    }else if (again != wrong.end()){
        //  The others come first the next time.
        std::rotate(again, again + 1, wrong.end());
    }else{
        //  The next one it finds can be another one, and that changes what is behind it.
        learned->way.clear();
        learned->ladder++;
        wrong.clear();
    }
    backend.save_learned_ways(write_learned_way(backend.load_learned_ways(), door.id, *learned));
    if (!more && door.before){
        backend.last_door = *door.before;
        return remember_wrong_story_door(backend);
    }
    return more;
}



}
}
}
