/*  Pokemon LGPE AutoStory: along a walk
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include "PokemonLGPE_AutoStoryRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

namespace{

constexpr double PI = 3.14159265358979323846;

//  How alike a picture and a place must be. On two recordings of the same way
//  a place scored 0.7 to 0.9 with itself, and up to 0.6 with another place.
constexpr double SURE_NEXT_TO_LAST = 0.50;
constexpr double SURE_NEAR = 0.56;
constexpr double SURE_ANYWHERE = 0.62;
constexpr double CLEARLY_BETTER = 0.08;
//  The sea, without its waves. Near land, 0.7 to 0.85 with itself half a minute
//  later. With only a few rocks in the picture that is 0.45 to 0.6, and the sea a
//  tile further on up to 0.4.
constexpr double SURE_NEXT_TO_LAST_AT_SEA = 0.43;
constexpr double SURE_NEAR_AT_SEA = 0.50;
//  Further away than that, one picture of the sea is not enough: with its waves
//  some place of the walk always looks a bit like it. So the player stands still,
//  and this many pictures together are compared.
constexpr size_t LOOKS_AT_SEA = 16;
constexpr size_t MOST_LOOKS_AT_SEA = 40;
constexpr double SURE_TOGETHER_NEAR = 0.58;
constexpr double SURE_TOGETHER_ANYWHERE = 0.66;

//  The picture shows what the player did about this long ago.
constexpr double DELAY_SECONDS = 0.15;

int cells(double tiles){
    return (int)std::lround(tiles / GroundView::CELL);
}

}


double degrees_apart(double a, double b){
    const double d = std::fmod(std::abs(a - b), 360.);
    return d > 180 ? 360 - d : d;
}
double direction_of(const GroundPoint& way){
    const double degrees = std::atan2(way.x, way.y) * 180 / PI;
    return degrees < 0 ? degrees + 360 : degrees;
}
GroundPoint way_of(double degrees){
    return {std::sin(degrees * PI / 180), std::cos(degrees * PI / 180)};
}


Route::Route(std::vector<RoutePlace> places, bool water)
    : m_places(std::move(places))
    , m_water(water)
{
    if (water){
        for (RoutePlace& place : m_places){
            place.view = place.view.without_waves();
        }
    }
    double along = 0;
    for (size_t i = 0; i < m_places.size(); i++){
        if (i > 0){
            const double start = along;
            along += (m_places[i].at - m_places[i - 1].at).length();
            if (m_places[i - 1].slide && i > 1 && m_places[i - 2].slide){
                m_slides.back().to = along;
            }else if (m_places[i - 1].slide){
                m_slides.push_back({start, along});
            }
        }
        m_along.emplace_back(along);
    }
}
Route Route::reversed() const{
    Route ret(std::vector<RoutePlace>(m_places.rbegin(), m_places.rend()));
    ret.m_water = m_water;
    return ret;
}
GroundPoint Route::at(double along) const{
    if (m_places.empty()){
        return {};
    }
    if (along <= 0 || m_places.size() == 1){
        return m_places.front().at;
    }
    for (size_t i = 1; i < m_places.size(); i++){
        if (along <= m_along[i]){
            const double step = m_along[i] - m_along[i - 1];
            const double part = step > 0 ? (along - m_along[i - 1]) / step : 0;
            return m_places[i - 1].at + (m_places[i].at - m_places[i - 1].at) * part;
        }
    }
    return m_places.back().at;
}
double Route::nearest(const GroundPoint& point, double from, double to) const{
    constexpr double STEP = 0.1;
    from = std::max(from, 0.);
    to = std::min(to, length());
    double best = std::min(from, length());
    double best_distance = (at(best) - point).length();
    for (double along = from; along <= to; along += STEP){
        const double distance = (at(along) - point).length();
        if (distance < best_distance){
            best_distance = distance;
            best = along;
        }
    }
    return best;
}


namespace{
std::optional<RoutePosition> find_on_route(
    const Route& route, const GroundView& view, double sure, double from, double to,
    std::optional<double> about = std::nullopt
);
GroundView view_for(const Route& route, const GroundView& view){
    return route.water() ? view.without_waves() : view;
}
double sure_near(const Route& route){
    return route.water() ? SURE_NEAR_AT_SEA : SURE_NEAR;
}
}
std::optional<RoutePosition> find_on_route(const Route& route, const GroundView& view){
    return find_on_route(route, view_for(route, view), SURE_ANYWHERE, 0, route.length());
}
std::optional<RoutePosition> find_on_route(const Route& route, const GroundView& view, double from, double to){
    return find_on_route(route, view_for(route, view), sure_near(route), from, to);
}
std::optional<RoutePosition> find_nearest_on_route(const Route& route, const GroundView& view, double about){
    return find_on_route(route, view_for(route, view), SURE_ANYWHERE, 0, route.length(), about);
}

namespace{
std::optional<RoutePosition> find_on_route(
    const Route& route, const GroundView& view, double sure, double from, double to,
    std::optional<double> about
){
    if (!view.has_ground()){
        return std::nullopt;
    }
    struct Found{
        GroundPoint at;
        double score;
        double along;
    };
    std::vector<GroundView::Match> rough(route.places().size());
    double best_rough = 0;
    for (size_t i = 0; i < rough.size(); i++){
        if (route.along(i) >= from && route.along(i) <= to){
            rough[i] = route.places()[i].view.rough_match(view, 6);
            best_rough = std::max(best_rough, rough[i].score);
        }
    }
    if (best_rough < sure - 0.25){
        return std::nullopt;
    }
    std::vector<Found> found;
    const Found* best = nullptr;
    for (size_t i = 0; i < rough.size(); i++){
        if (rough[i].score < best_rough - 0.20){
            continue;
        }
        const RoutePlace& place = route.places()[i];
        const GroundView::Match match = place.view.match(
            view, 2, cells(rough[i].offset.x), cells(rough[i].offset.y)
        );
        found.push_back({place.at + match.offset, match.score, route.along(i)});
    }
    for (const Found& item : found){
        if (best == nullptr || item.score > best->score){
            best = &item;
        }
    }
    if (best == nullptr || best->score < sure){
        return std::nullopt;
    }
    //  A walk can look alike in two places, such as rows of the same trees.
    const double least = best->score - CLEARLY_BETTER;
    for (const Found& item : found){
        if (about){
            if (item.score > least && std::abs(item.along - *about) < std::abs(best->along - *about)){
                best = &item;
            }
            continue;
        }
        if ((item.at - best->at).length() > 2.5 && item.score > best->score - CLEARLY_BETTER){
            return std::nullopt;
        }
    }
    RoutePosition ret;
    ret.at = best->at;
    ret.score = best->score;
    ret.along = route.nearest(ret.at, best->along - 2.5, best->along + 2.5);
    return ret;
}
}


RouteTracker::RouteTracker(const Route& route, std::optional<double> about, bool nearest)
    : m_route(route)
    , m_about(about)
    , m_nearest(nearest)
{}
std::optional<RoutePosition> RouteTracker::find(const GroundView& view) const{
    if (m_about){
        //  First where it was: a battle or a text leaves the player there, and a
        //  tunnel or a corridor looks alike every few tiles.
        std::optional<RoutePosition> ret = find_around(view, m_route.at(*m_about), *m_about, 6);
        if (ret && ret->score >= sure_near(m_route)){
            return ret;
        }
    }
    if (m_route.water()){
        return find_at_sea();
    }
    if (m_about){
        std::optional<RoutePosition> ret;
        ret = find_on_route(m_route, view, sure_near(m_route), *m_about - 4, *m_about + 6);
        if (ret){
            return ret;
        }
        if (m_nearest){
            return find_on_route(m_route, view, SURE_ANYWHERE, 0, m_route.length(), m_about);
        }
    }
    return find_on_route(m_route, view, SURE_ANYWHERE, 0, m_route.length());
}
std::optional<RoutePosition> RouteTracker::find_at_sea() const{
    if (m_looks.size() < LOOKS_AT_SEA){
        return std::nullopt;
    }
    const GroundView view = GroundView::mean_of(m_looks);
    if (m_about){
        const std::optional<RoutePosition> ret = find_on_route(
            m_route, view, SURE_TOGETHER_NEAR, *m_about - 4, *m_about + 6, std::nullopt
        );
        if (ret){
            return ret;
        }
    }
    return find_on_route(
        m_route, view, SURE_TOGETHER_ANYWHERE, 0, m_route.length(), m_nearest ? m_about : std::nullopt
    );
}
std::optional<RoutePosition> RouteTracker::find_around(
    const GroundView& view, const GroundPoint& expected, double about, int reach
) const{
    if (!view.has_ground()){
        return std::nullopt;
    }
    GroundPoint sum;
    double weights = 0;
    RoutePosition ret;
    for (size_t i = 0; i < m_route.places().size(); i++){
        const double along = m_route.along(i) - about;
        if (along < -3 || along > 4){
            continue;
        }
        const RoutePlace& place = m_route.places()[i];
        const GroundPoint offset = expected - place.at;
        if (offset.length() > 2.2){
            continue;
        }
        const GroundView::Match match = place.view.match(view, reach, cells(offset.x), cells(offset.y));
        if (match.score < (m_route.water() ? SURE_NEXT_TO_LAST_AT_SEA : SURE_NEXT_TO_LAST)){
            continue;
        }
        const double weight = std::exp(20 * match.score);
        sum = sum + (place.at + match.offset) * weight;
        weights += weight;
        ret.score = std::max(ret.score, match.score);
    }
    if (weights <= 0){
        return std::nullopt;
    }
    ret.at = sum * (1 / weights);
    ret.along = m_route.nearest(ret.at, about - 1.5, about + 3);
    return ret;
}
void RouteTracker::update(const GroundView& seen_now, const GroundPoint& moved){
    const GroundView view = view_for(m_route, seen_now);
    if (m_route.water()){
        if (moved.length() > 0.01 || !view.has_ground()){
            m_looks.clear();
        }else{
            if (m_looks.size() >= MOST_LOOKS_AT_SEA){
                m_looks.erase(m_looks.begin());
            }
            m_looks.push_back(view);
        }
    }
    if (!m_position){
        m_position = find(view);
        m_missed = m_position ? 0 : m_missed + 1;
        return;
    }

    const GroundPoint expected = m_position->at + moved;
    //  The longer the player was not seen, the wider the look.
    const int reach = std::min(3 + (int)m_missed / 2, 6);
    if (std::optional<RoutePosition> seen = find_around(view, expected, m_position->along, reach)){
        m_missed = 0;
        m_about = seen->along;
        m_position = seen;
        return;
    }
    //  Something is in the way (a tree top, a flash). The player goes on for a
    //  moment, and then is looked for on the whole walk.
    m_missed++;
    if (m_missed <= 12){
        m_position->at = expected;
    }
    m_position->score = 0;
    if (m_missed >= 15 && m_missed % 5 == 0){
        if (std::optional<RoutePosition> found = find(view)){
            m_position = found;
            m_missed = 0;
        }
    }
    m_position->along = m_route.nearest(
        m_position->at, m_position->along - 1.5, m_position->along + 3
    );
}


RouteFollower::RouteFollower(
    const Route& route, bool stop_at_end, std::optional<double> about, bool nearest, bool exact
)
    : m_route(route)
    , m_stop_at_end(stop_at_end)
    , m_exact(exact)
    , m_tracker(route, about, nearest)
{}

RouteFollower::Order RouteFollower::update(const GroundView& view, double at_ms){
    if (!m_first_ms){
        m_first_ms = at_ms;
        m_last_ms = at_ms;
        m_forward_ms = at_ms;
    }
    const double seconds = std::clamp((at_ms - m_last_ms) / 1000, 0., 0.5);
    m_last_ms = at_ms;
    m_tracker.update(view, m_speed * seconds);

    Order order = steer(at_ms);
    if (m_slides){
        //  Whatever the stick does.
        const double along = m_tracker.position()->along;
        const GroundPoint way = m_route.at(along + 0.3) - m_route.at(along);
        m_speed = way * (SLIDE_SPEED / std::max(0.1, way.length()));
        return order;
    }
    m_speed = order.tilt > 0
        ? way_of(order.degrees) * (RUN_SPEED * order.tilt)
        : GroundPoint();
    return order;
}

GroundPoint RouteFollower::aim_among_slides(const GroundPoint& now, double along){
    constexpr double AHEAD = 0.7;
    //  Before it stops, the stick already points the way after it. Held the way of
    //  the floor, the player would run on onto the next arrow.
    constexpr double TURNS = 0.7;
    m_slides = false;
    for (const RouteSlide& slide : m_route.slides()){
        if (along > slide.to - 0.15){
            continue;
        }
        if (along < slide.from + 0.15){
            const GroundPoint start = m_route.at(slide.from);
            return along < slide.from - AHEAD ? m_route.at(along + AHEAD)
                : (start - now).length() > 0.3 ? start
                : m_route.at(slide.from + AHEAD);
        }
        m_slides = true;
        return along < slide.to - TURNS
            ? m_route.at(std::min(along + AHEAD, slide.to))
            : now + m_route.at(slide.to + AHEAD) - m_route.at(slide.to);
    }
    return m_route.at(along + AHEAD);
}

RouteFollower::Order RouteFollower::steer(double at_ms){
    Order ret;
    m_slides = false;
    const std::optional<RoutePosition>& position = m_tracker.position();
    if (!position){
        ret.state = at_ms - *m_first_ms > 4000 ? State::LOST : State::LOOKING;
        return ret;
    }
    if (m_tracker.missed() > 0){
        if (!m_lost_since){
            m_lost_since = at_ms;
        }
        const double lost = at_ms - *m_lost_since;
        if (lost > 6000){
            ret.state = State::LOST;
            return ret;
        }
        if (lost > 1200){
            //  Stand still, and look.
            ret.state = State::GOING;
            return ret;
        }
    }else{
        m_lost_since = std::nullopt;
    }

    const double length = m_route.length();
    //  Where the player is by now.
    const GroundPoint now = position->at + m_speed * DELAY_SECONDS;
    const double left = length - position->along;

    if (m_stop_at_end){
        const double off = (m_route.end() - now).length();
        //  Who can't get to the middle of it has to do with less.
        const double beside = m_exact && m_times_stuck < 3 ? 0.25 : 0.7;
        if (left < 1.5 && (off < std::min(0.35, beside) || (left < 0.15 && off < beside))){
            ret.state = State::ARRIVED;
            return ret;
        }
    }

    ret.state = State::GOING;
    ret.tilt = 1;

    if (m_escape_until){
        if (at_ms < *m_escape_until){
            ret.degrees = m_escape_degrees;
            return ret;
        }
        m_escape_until = std::nullopt;
        m_forward_ms = at_ms;
        m_forward_to = position->along;
    }

    //  Toward a point a bit further on: near, and corners stay sharp; far, and
    //  the player does not swing.
    constexpr double AHEAD = 1.1;
    GroundPoint aim = m_route.slides().empty()
        ? m_route.at(position->along + AHEAD)
        : aim_among_slides(now, position->along);
    if (!m_stop_at_end && left < AHEAD){
        //  On through the door.
        const GroundPoint last = m_route.end() - m_route.at(length - 1.0);
        aim = m_route.end() + last * (AHEAD / std::max(0.1, last.length()));
    }
    const GroundPoint way = aim - now;
    ret.degrees = direction_of(way);
    if (m_stop_at_end && left < 1.2){
        //  Slowly to the spot.
        ret.tilt = 0.6;
    }

    //  Does the player come forward?
    if (position->along > m_forward_to + 0.3 || position->along < m_forward_to - 1.5){
        m_forward_to = position->along;
        m_forward_ms = at_ms;
    }
    if (at_ms - m_forward_ms > 1300){
        m_times_stuck++;
        if (m_times_stuck > 12){
            ret.state = State::STUCK;
            ret.tilt = 0;
            return ret;
        }
        //  Against a wall, a person or a sign: aside for a moment, more to the
        //  one side and then to the other, and now and then back.
        static constexpr double TURNS[] = {80, -80, 110, -110, 180, 60, -60, 135, -135, 180, 90, -90};
        const size_t turn = (m_times_stuck - 1) % (sizeof(TURNS) / sizeof(TURNS[0]));
        m_escape_degrees = std::fmod(ret.degrees + TURNS[turn] + 360, 360.);
        m_escape_until = at_ms + 250 + 50. * (double)m_times_stuck;
        ret.degrees = m_escape_degrees;
    }
    return ret;
}

std::string RouteFollower::status() const{
    const std::optional<RoutePosition>& position = m_tracker.position();
    char text[120];
    if (!position){
        return "not found on the walk";
    }
    std::snprintf(text, sizeof(text), "%.1f of %.1f tiles (sure for %.2f, %zu times stuck)",
        position->along, m_route.length(), position->score, m_times_stuck);
    return text;
}



}
}
}
