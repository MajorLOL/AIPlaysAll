/*  PokemonLZA - On the way to the distortions
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <utility>
#include "PokemonLZA_SurveyTrip.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;


namespace{

//  A place read from the map is some metres off, each time a bit other.
constexpr double SAME_PLACE = 15;

} // namespace


SurveyTrip::SurveyTrip(const PortalHooks& hooks, MissionWalk& walk, WayWalk& ways, const LumioseMap* city)
    : m_hooks(hooks)
    , m_walk(walk)
    , m_ways(ways)
    , m_city(city)
{}

void SurveyTrip::start_over(){
    m_donuts_left = 0;
    m_no_more_donuts = false;
    m_donut_failures = 0;
    m_times_without = 0;
    m_closed = 0;
    m_given_up = 0;
    m_found.clear();
    m_looked = false;
    m_looks_in_vain = 0;
    m_tried.clear();
    m_target.reset();
    m_waiting.reset();
    m_waits = 0;
}

bool SurveyTrip::got_in(){
    const bool battles = m_target && m_target->battles;
    m_donuts_left = std::max(m_donuts_left - 1, 0);
    //  The visit may have brought berries.
    m_no_more_donuts = false;
    m_donut_failures = 0;
    m_times_without = 0;
    m_closed = 0;
    m_given_up = 0;
    m_target.reset();
    //  That one is gone.
    m_found.clear();
    m_looked = false;
    m_looks_in_vain = 0;
    m_waiting.reset();
    m_waits = 0;
    return battles;
}


bool SurveyTrip::was_tried(const CityPoint& place) const{
    return std::any_of(m_tried.begin(), m_tried.end(), [&](const CityPoint& tried){
        return distance(tried, place) < SAME_PLACE;
    });
}

void SurveyTrip::give_up_target(){
    m_tried.push_back(m_target->place);
    m_given_up += !m_no_more_donuts;
    m_target.reset();
    m_looked = false;   //  Perhaps all of them are others by now.
    m_walk.new_goal();
}

bool SurveyTrip::choose(const CityPoint& player){
    //  Many stand on roofs and in yards. Those are harder to get to than one in
    //  the street that is this much farther away.
    constexpr double ON_BUILDING = 400;
    const auto effort = [&](const CityPoint& place){
        const MinimapGround ground = m_city->ground((int)std::lround(place.east), (int)std::lround(place.south));
        const bool street = ground != MinimapGround::BUILDING && ground != MinimapGround::WATER && ground != MinimapGround::OUTSIDE;
        return distance(player, place) + (street && !m_city->yard(place) ? 0 : ON_BUILDING);
    };
    const PortalPlace* best = nullptr;
    for (const PortalPlace& portal : m_found){
        if (!was_tried(portal.place) && (!best || effort(portal.place) < effort(best->place))){
            best = &portal;
        }
    }
    if (!best){
        return false;
    }
    m_target = Target{.place = best->place, .battles = best->battles};
    return true;
}


WalkOutcome SurveyTrip::go(
    PlzaBackend& backend, const ScreenObservation& look, const std::optional<MinimapView>& view, const PlanDonuts& donuts
){
    if (m_donuts_left == 0 && !m_no_more_donuts){
        backend.log("[Pilot] To Ansha, for donuts.");
        const auto [end, made] = m_hooks.make_donuts(donuts);
        m_ways.flew();
        m_target.reset();
        m_looked = false;
        constexpr size_t MOST_FAILURES = 3;
        if (end == AnshaEnd::MADE){
            m_donuts_left = std::max(made, 1);
            m_donut_failures = 0;
            m_times_without = 0;
            m_tried.clear();    //  One that stayed closed may open now.
        }else if (end == AnshaEnd::TOO_FEW_BERRIES || ++m_donut_failures >= MOST_FAILURES){
            backend.log("[Pilot] No new donuts: on with those in the bag, if there are any.");
            m_no_more_donuts = true;
            m_too_few_berries = end == AnshaEnd::TOO_FEW_BERRIES;
        }
        return WalkEnd::BUSY;
    }

    constexpr size_t MOST_CLOSED = 3;
    if (m_closed >= MOST_CLOSED){
        constexpr size_t MOST_TIMES_WITHOUT = 2;
        m_closed = 0;
        m_donuts_left = 0;
        if (m_no_more_donuts && m_too_few_berries){
            return StoryFailure{
                .code = "no_donut", .detail = "no portal opens, and there are too few berries for a donut", .repeats = true
            };
        }
        if (m_no_more_donuts && ++m_times_without >= MOST_TIMES_WITHOUT){
            return StoryFailure{.code = "no_donut", .detail = "no portal opens, and Ansha made no donut either"};
        }
        m_no_more_donuts = false;
        m_donut_failures = 0;
        return WalkEnd::BUSY;
    }

    if (!m_target){
        if (!view){
            return WalkEnd::NO_MAP;
        }
        const std::optional<LumioseMap::Located> here = m_city ? m_city->locate(*view) : std::nullopt;
        if (!here || !here->certain()){
            constexpr size_t MOST_STROLLS = 12;
            if (++m_strolls > MOST_STROLLS){
                m_strolls = 0;
                return StoryFailure{.code = "place_unknown", .detail = "the map of the city does not tell where the player is"};
            }
            backend.stick((double)(m_strolls * 70 % 360), /*duration=*/900ms, /*release=*/200ms, StoryPace::RUN);
            return WalkEnd::BUSY;
        }
        m_strolls = 0;
        if (m_waiting){
            return wait_for_others(backend, look, view->night);
        }
        if (m_looked && view->night != m_night_of_look){
            m_looked = false;
        }
        if (!m_looked){
            if (view->night != m_night_of_look){
                m_tried.clear();    //  The day and the night have their own.
                m_night_of_look = view->night;
            }
            const std::optional<std::vector<PortalPlace>> found = m_hooks.find_distortions(here->place, donuts);
            constexpr size_t MOST_LOOKS = 5;
            if (!found && ++m_looks_in_vain < MOST_LOOKS){
                return WalkEnd::BUSY;
            }
            m_looks_in_vain = 0;
            m_looked = true;
            m_found = found.value_or(std::vector<PortalPlace>());
            backend.log(std::format("[Pilot] The map shows {} distortions.", m_found.size()));
        }
        if (!choose(here->place)){
            m_waiting = Waiting{.night = view->night, .since = look.when};
            backend.log("[Pilot] No distortion left to try: waiting for the day or the night, which brings others.");
            return WalkEnd::TIME_OVER;
        }
        m_walk.new_goal();
        backend.log(std::format("[Pilot] To the distortion at {:.0f}, {:.0f}.", m_target->place.east, m_target->place.south));
    }

    const bool roofs = !m_target->ways.empty();
    const WalkOutcome outcome = roofs
        ? m_ways.walk(backend, m_target->ways[0], m_target->place, /*talk=*/true)
        : m_walk.walk_to(backend, m_target->place, /*talk=*/true, PORTAL_REACH);
    if (const StoryFailure* const failure = std::get_if<StoryFailure>(&outcome)){
        if (failure->code == Pokemon::GAME_NOT_RUNNING || failure->code == "place_unknown"){
            m_target.reset();
            return outcome;
        }
        backend.log(std::format("[Pilot] {}.", *failure));
        if (!roofs){
            m_target->ways = ways_over_roofs(*m_city, m_target->place, /*most=*/1);
        }
        if (roofs || m_target->ways.empty()){
            give_up_target();
        }
        m_walk.new_goal();
        return WalkEnd::BUSY;
    }
    if (std::get<WalkEnd>(outcome) == WalkEnd::TALKED){
        //  Somebody else may stand there, and the next A is the portal's. And
        //  each talk begins with another donut.
        constexpr size_t MOST_TALKS = 4;
        m_talks_here = ++m_target->talks;
        if (m_talks_here > MOST_TALKS){
            m_closed++;
            give_up_target();
        }
    }
    return outcome;
}

WalkOutcome SurveyTrip::wait_for_others(PlzaBackend& backend, const ScreenObservation& look, bool night){
    //  A day is 16 minutes. In some parts of the story it does not end.
    constexpr Milliseconds LIMIT = 25min;
    constexpr size_t MOST_WAITS = 4;
    if (night == m_waiting->night && look.when - m_waiting->since < LIMIT){
        //  L puts the camera behind the player: a press now and then, or the
        //  Switch dims the picture.
        backend.press(BUTTON_L, /*hold=*/160ms, /*release=*/240ms);
        backend.wait(5s);
        return WalkEnd::TIME_OVER;
    }
    m_waiting.reset();
    m_looked = false;
    m_tried.clear();
    if (++m_waits >= MOST_WAITS){
        m_waits = 0;
        return StoryFailure{.code = "no_distortion", .detail = "the map shows no distortion that the player can get into"};
    }
    return WalkEnd::BUSY;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
