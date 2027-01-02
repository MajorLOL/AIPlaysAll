/*  PokemonLZA - Where the story is
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstdlib>
#include <utility>
#include "PokemonLZA_StoryGuide.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  The marker stands within some 5 metres of the place in the plan. A door may
//  be a bit farther from whoever is behind it.
constexpr double AT_PLACE = 12;
//  A portal of which the plan only knows roughly where it is.
constexpr double AROUND_PORTAL = 200;
//  To a wild Pokemon that may not have been the right one, or not be caught.
constexpr size_t MOST_RETURNS = 2;

} // namespace


StoryGuide::StoryGuide(const StoryPlan& plan, int mission, bool just_begun, bool others_done)
    : m_plan(plan)
    , m_told(mission)
    , m_mission(mission)
    , m_done(plan.parts().size(), false)
    , m_skipped(plan.parts().size(), false)
    , m_passed(plan.parts().size(), false)
    , m_returns(plan.parts().size(), 0)
{
    if (just_begun){
        no_marker();
    }
    if (others_done && this->mission()){
        const std::vector<int> others = plan.others_of(mission);
        m_complete.insert(others.begin(), others.end());
        if (const std::optional<size_t> waits = halfway()){
            m_next[mission] = *waits;
        }
    }
}

void StoryGuide::no_marker(){
    m_marker_gone = true;
    if (m_mission == 0){
        //  One of the parts where the marker may have been has one without after it.
        const std::vector<PlanPart>& parts = m_plan.parts();
        std::vector<size_t> next;
        for (const size_t part : m_maybe){
            if (part + 1 < parts.size() && parts[part + 1].mission == parts[part].mission && !parts[part + 1].marker){
                next.push_back(part + 1);
            }
        }
        if (!next.empty() && std::all_of(next.begin(), next.end(), [&](size_t part){ return parts[part].mission == parts[next[0]].mission; })){
            go_to(next[0]);
            m_mission_guessed = true;
        }
        return;
    }
    if (m_points_passed){
        m_next[m_mission] = *m_points_passed;
        m_points_passed.reset();
        m_happened.reset();
        m_last_done.reset();
        return;
    }
    const PlanMission* const known = mission();
    if (known && known->begin != known->end && !next_part()){
        go_to(known->begin);
    }
    if (m_happened && m_happened == next_part()){
        done(m_plan.parts()[*m_happened]);
    }else if (known && next_part() == known->end){
        to_next_mission();
        m_unsaid = true;
    }
}


std::optional<size_t> StoryGuide::next_part() const{
    const auto next = m_next.find(m_mission);
    return next == m_next.end() ? std::nullopt : std::optional<size_t>(next->second);
}

size_t StoryGuide::turn_now() const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    if (const PlanMission* const known = mission(); known && known->begin != known->end){
        const size_t next = next_part().value_or(known->begin);
        return next < known->end ? m_plan.turn_of(next) : m_plan.turn_of(known->end - 1) + 1;
    }
    for (size_t turn = 0; turn < parts.size(); turn++){
        if (parts[m_plan.order()[turn]].mission > m_mission){
            return turn;
        }
    }
    return parts.size();
}

std::optional<size_t> StoryGuide::part_after(int mission) const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    for (size_t c = 0; c < parts.size(); c++){
        if (std::find(parts[c].after.begin(), parts[c].after.end(), mission) != parts[c].after.end()){
            return c;
        }
    }
    return std::nullopt;
}

bool StoryGuide::together(int mission, int other) const{
    const std::optional<size_t> waits = part_after(mission);
    const std::optional<size_t> other_waits = part_after(other);
    return mission == other || (waits && waits == other_waits) ||
        (waits && m_plan.parts()[*waits].mission == other) ||
        (other_waits && m_plan.parts()[*other_waits].mission == mission);
}


bool StoryGuide::too_soon(size_t part) const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    const size_t begin = m_plan.mission(parts[part].mission)->begin;
    size_t waits = part;
    while (waits > begin && parts[waits].after.empty()){
        waits--;
    }
    const std::vector<int>& after = parts[waits].after;
    return waits > begin && m_done[waits - 1] && same_place(parts[waits], waits - 1) &&
        std::any_of(after.begin(), after.end(), [&](int mission){ return !m_complete.contains(mission); });
}

bool StoryGuide::waits_for_others(size_t part) const{
    const PlanPart& there = m_plan.parts()[part];
    if (part != m_plan.mission(there.mission)->begin || there.mission == m_mission){
        return false;
    }
    return std::any_of(there.after.begin(), there.after.end(), [&](int mission){
        const auto next = m_next.find(mission);
        const bool all_done = next != m_next.end() && next->second == m_plan.mission(mission)->end;
        return mission != m_mission && mission >= m_told && !all_done && !m_complete.contains(mission);
    });
}

std::optional<int> StoryGuide::mission_after_this() const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    for (size_t turn = turn_now(); turn < parts.size(); turn++){
        const int mission = parts[m_plan.order()[turn]].mission;
        if (mission != m_mission && !m_complete.contains(mission)){
            return mission;
        }
    }
    return std::nullopt;
}

bool StoryGuide::may_follow(size_t part, size_t before) const{
    //  A marker that nobody looked at, such as in a talk that goes on elsewhere.
    constexpr size_t NOT_SEEN = 1;
    const std::vector<PlanPart>& parts = m_plan.parts();
    const PlanPart& to = parts[part];
    const PlanPart& from = parts[before];
    size_t between = 0;
    const auto count = [&](size_t other){
        const PlanPart& there = parts[other];
        const auto beside = [&](const PlanPart& one){
            return there.place && one.place && distance(*there.place, *one.place) <= AT_PLACE;
        };
        between += there.marker && !beside(to) && !beside(from);
    };
    if (m_plan.turn_of(before) > m_plan.turn_of(part)){
        //  Two missions of those that come in any order.
        const std::optional<size_t> waits = part_after(from.mission);
        if (to.mission == from.mission || !waits || waits != part_after(to.mission)){
            return false;
        }
        for (size_t other = before + 1; other < m_plan.mission(from.mission)->end; other++){
            count(other);
        }
        for (size_t other = m_plan.mission(to.mission)->begin; other < part; other++){
            count(other);
        }
        return between <= NOT_SEEN;
    }
    for (size_t turn = m_plan.turn_of(before) + 1; turn < m_plan.turn_of(part); turn++){
        const size_t other = m_plan.order()[turn];
        const int mission = parts[other].mission;
        if (mission == to.mission || mission == from.mission || !together(mission, to.mission)){
            count(other);
        }
    }
    return part != before && between <= NOT_SEEN;
}

std::vector<size_t> StoryGuide::that_fit(std::vector<size_t> here, const CityPoint& marker) const{
    if (!m_maybe_at){
        return here;
    }
    const bool still_there = distance(*m_maybe_at, marker) <= AT_PLACE;
    std::vector<size_t> fit;
    for (const size_t part : here){
        const bool follows = m_plan.parts()[part].marker && std::any_of(m_maybe.begin(), m_maybe.end(), [&](size_t before){
            return (still_there && part == before) || may_follow(part, before);
        });
        if (follows){
            fit.push_back(part);
        }
    }
    return fit.empty() ? here : fit;
}

std::optional<size_t> StoryGuide::find(const CityPoint& marker, bool& sure) const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    std::vector<size_t> here;
    double nearest = AT_PLACE;
    for (size_t c = 0; c < parts.size() && !m_over; c++){
        if (parts[c].place && distance(*parts[c].place, marker) <= AT_PLACE){
            here.push_back(c);
            nearest = std::min(nearest, distance(*parts[c].place, marker));
        }
    }
    const bool of_this_mission = std::any_of(here.begin(), here.end(), [&](size_t part){ return parts[part].mission == m_mission; });
    if (const std::optional<size_t> portal = of_this_mission ? std::nullopt : next_portal(marker)){
        here = {*portal};
        nearest = distance(*parts[*portal].place, marker);
    }else if (here.empty()){
        const std::optional<size_t> around = portal_around(marker);
        if (!around){
            return std::nullopt;
        }
        here.push_back(*around);
        nearest = distance(*parts[*around].place, marker);
    }
    if (m_mission == 0){
        here = that_fit(std::move(here), marker);
    }
    constexpr int NOT_LIKELY = 2000;
    //  From here on it is a part that was tried, or none that the marker leads to.
    constexpr int NOT_LIKELY_AT_ALL = 10000;
    const int now = (int)turn_now();
    const std::optional<size_t> next = next_part();
    const std::optional<int> after_this = mission_after_this();
    //  The story comes back to some places again and again, such as Hotel Z.
    const auto rank = [&](size_t part){
        const PlanPart& there = parts[part];
        //  Two parts within 12 metres: the marker tells which.
        const int beside = (int)((distance(*there.place, marker) - nearest) / 2);
        const int turn = (int)m_plan.turn_of(part);
        if (m_mission == 0){
            return (there.marker && !m_done[part] ? 0 : NOT_LIKELY_AT_ALL) + beside * 1000 + turn;
        }
        const int steps = turn - now;
        if (m_complete.contains(there.mission)){
            return NOT_LIKELY + std::abs(steps) + beside;
        }
        if (part == m_last_done && !same_place(there, part + 1) && !(next && same_place(there, *next))){
            return beside;
        }
        if (waits_for_others(part)){
            return NOT_LIKELY + std::abs(steps) + beside;
        }
        if (together(there.mission, m_mission)){
            return (steps >= 0 ? steps : 200 - steps) + (too_soon(part) ? 300 : 0) + beside;
        }
        //  The number of the mission may be one too high, and the next mission
        //  may have begun. Nothing lies far ahead.
        constexpr int JUST_BEFORE = 2;
        constexpr int NOT_RIGHT_THERE = 3;
        const int rough =
            steps < 0 ? (m_mission - there.mission <= JUST_BEFORE ? 550 : NOT_LIKELY) :
            after_this && together(there.mission, *after_this) ? 400 : 600;
        return rough + (m_done[part] ? 500 : 0) + (beside > NOT_RIGHT_THERE ? 250 : 0) + std::abs(steps) + beside;
    };
    const size_t best = *std::min_element(here.begin(), here.end(), [&](size_t a, size_t b){
        return rank(a) < rank(b);
    });
    const int found = parts[best].mission;
    const int limit = m_mission == 0 ? NOT_LIKELY_AT_ALL : NOT_LIKELY;
    const bool likely = rank(best) < limit;
    sure = (likely && m_mission != 0 && (together(found, m_mission) || after_this == found)) ||
        std::all_of(here.begin(), here.end(), [&](size_t part){
            return parts[part].mission == found || (likely && rank(part) >= limit);
        });
    return best;
}

bool StoryGuide::is_portal_around(size_t part, const CityPoint& marker) const{
    const PlanPart& there = m_plan.parts()[part];
    return there.kind == PlanPart::Kind::ARENA && there.place && distance(*there.place, marker) <= AROUND_PORTAL;
}

std::optional<size_t> StoryGuide::next_portal(const CityPoint& marker) const{
    std::optional<size_t> next = next_part();
    if (next && m_happened == next){
        ++*next;    //  Only the marker had to move on.
    }
    if (m_over || !next || !mission() || *next <= mission()->begin || *next >= mission()->end){
        return std::nullopt;
    }
    const bool waits = (m_done[*next - 1] || m_happened == *next - 1) && !m_done[*next];
    return waits && is_portal_around(*next, marker) ? next : std::nullopt;
}

std::optional<size_t> StoryGuide::portal_around(const CityPoint& marker) const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    //  The next one, also when something else is nearer to the marker.
    const std::optional<size_t> next = next_part();
    if (next && !m_over && mission() && *next < mission()->end && is_portal_around(*next, marker)){
        return next;
    }
    const auto nearest = [&](const auto& may_be){
        std::optional<size_t> best;
        for (size_t c = 0; c < parts.size() && !m_over; c++){
            if (!parts[c].marker || !parts[c].place || distance(*parts[c].place, marker) > AROUND_PORTAL || !may_be(c)){
                continue;
            }
            if (!best || distance(*parts[c].place, marker) < distance(*parts[*best].place, marker)){
                best = c;
            }
        }
        return best && is_portal_around(*best, marker) ? best : std::nullopt;
    };
    //  A start half way: the mission that was told comes before all others.
    const std::optional<size_t> of_this_mission = nearest([&](size_t part){
        return parts[part].mission == m_mission && !m_done[part];
    });
    const std::optional<int> after_this = mission_after_this();
    return of_this_mission ? of_this_mission : nearest([&](size_t part){
        const int mission = parts[part].mission;
        return m_mission == 0 || mission == after_this || together(mission, m_mission);
    });
}

const PlanPart* StoryGuide::survey_of(int points){
    const std::vector<PlanPart>& parts = m_plan.parts();
    const auto part = std::find_if(parts.begin(), parts.end(), [&](const PlanPart& there){
        return there.kind == PlanPart::Kind::SURVEY && there.points == points;
    });
    if (part == parts.end()){
        return nullptr;
    }
    go_to(index_of(*part));
    not_past(index_of(*part));
    return &*part;
}

const PlanPart* StoryGuide::part_at(const CityPoint& marker) const{
    bool sure = false;
    const std::optional<size_t> found = find(marker, sure);
    return found ? &m_plan.parts()[*found] : nullptr;
}

const PlanPart* StoryGuide::marker_at(const CityPoint& marker){
    const bool moved = m_marker_gone || !m_marker || distance(*m_marker, marker) > AT_PLACE;
    m_marker = marker;
    m_marker_gone = false;
    bool sure = false;
    std::optional<size_t> found = find(marker, sure);
    if (!found){
        return nullptr;
    }
    if (m_mission_guessed && distance(*m_maybe_at, marker) > AT_PLACE){
        m_mission_guessed = false;
        if (m_plan.parts()[*found].mission != m_mission){
            m_mission = 0;
            m_next.clear();
            m_complete.clear();
            m_last_done.reset();
            found = find(marker, sure);
        }
    }
    const PlanPart& part = m_plan.parts()[*found];
    if (m_mission == 0 && !sure && (!m_maybe_at || distance(*m_maybe_at, marker) > AT_PLACE)){
        std::vector<size_t> here;
        for (const PlanPart& there : m_plan.parts()){
            if (there.marker && there.place && distance(*there.place, marker) <= AT_PLACE){
                here.push_back(index_of(there));
            }
        }
        m_maybe = that_fit(std::move(here), marker);
        m_maybe_at = marker;
    }
    //  Not back to what was done just now, nor to where a mission began to wait
    //  for this one.
    const std::optional<size_t> waits = part_after(m_mission);
    const bool back = m_done[*found] && (
        found == m_last_done || (waits && m_plan.parts()[*waits].mission == part.mission && *found < *waits)
    );
    if (sure && !back){
        //  What a mission of any order begins with may have no marker.
        const size_t begin = m_plan.mission(part.mission)->begin;
        const bool begins = m_guess && together(part.mission, m_mission) &&
            std::none_of(m_plan.parts().begin() + begin, m_plan.parts().begin() + *found, [](const PlanPart& before){
                return before.marker;
            });
        go_to(begins ? begin : *found);
        //  The marker only gets to an arena once Ansha made the donut for it.
        if (*found > begin && part.kind == PlanPart::Kind::ARENA && m_plan.parts()[*found - 1].kind == PlanPart::Kind::DONUTS){
            m_done[*found - 1] = true;
        }
        if (moved){
            m_points_passed.reset();
            not_past(begins ? begin : *found);
        }
    }
    return &part;
}

void StoryGuide::not_past(size_t part){
    const std::vector<PlanPart>& parts = m_plan.parts();
    for (size_t c = 0; c < parts.size(); c++){
        const int mission = parts[c].mission;
        if (mission != m_mission && together(mission, m_mission)){
            continue;   //  Done on its own, before or after this one.
        }
        if (m_plan.turn_of(c) < m_plan.turn_of(part)){
            continue;
        }
        m_done[c] = false;
        m_skipped[c] = false;
        m_passed[c] = false;
        if (mission != m_mission){
            m_complete.erase(mission);
            m_next.erase(mission);
        }
    }
}

void StoryGuide::go_to(size_t part){
    const std::vector<PlanPart>& parts = m_plan.parts();
    //  What happened at the last part of another mission was the end of it.
    if (m_happened && parts[*m_happened].mission != parts[part].mission){
        const int before = parts[*m_happened].mission;
        if (*m_happened + 1 == m_plan.mission(before)->end){
            m_done[*m_happened] = true;
            m_next[before] = *m_happened + 1;
        }
        m_happened.reset();
    }
    m_mission = parts[part].mission;
    m_next[m_mission] = part;
    m_last_done.reset();
    m_guess = false;
    m_unsaid = false;
    m_complete.erase(m_mission);
    //  What the parts up to this one waited for is done.
    if (const PlanMission* const known = mission()){
        for (size_t c = known->begin; c <= part; c++){
            m_complete.insert(parts[c].after.begin(), parts[c].after.end());
        }
    }
    //  And a mission that waits for this one has come that far.
    if (const std::optional<size_t> waits = part_after(m_mission)){
        size_t& next = m_next[parts[*waits].mission];
        next = std::max(next, *waits);
    }
}

void StoryGuide::begin_what_comes_first(){
    const std::vector<PlanPart>& parts = m_plan.parts();
    const std::optional<size_t> next = next_part();
    if (!next || *next >= parts.size() || parts[*next].mission != m_mission){
        return;
    }
    std::optional<int> first;
    for (const int mission : parts[*next].after){
        if (m_plan.mission(mission) && !m_complete.contains(mission)){
            first = std::min(first.value_or(mission), mission);
        }
    }
    if (first){
        m_mission = *first;
        const size_t begin = m_plan.mission(*first)->begin;
        m_guess = m_next.try_emplace(*first, begin).first->second == begin;
    }
}


const PlanPart* StoryGuide::next() const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    const std::optional<size_t> next = next_part();
    if (!next || *next >= parts.size() || parts[*next].mission != m_mission || m_done[*next]){
        return nullptr;
    }
    return &parts[*next];
}

const PlanPart* StoryGuide::next_there(const PlanPart& part) const{
    const PlanPart* const after = m_done[index_of(part)] ? next() : nullptr;
    return after && same_place(part, index_of(*after)) ? after : nullptr;
}

const PlanPart* StoryGuide::part_after_at(const PlanPart& part, const CityPoint& marker) const{
    const size_t turn_of_it = m_plan.turn_of(index_of(part));
    const PlanPart* const there = part_at(marker);
    if (there && m_plan.turn_of(index_of(*there)) > turn_of_it){
        return there;
    }
    //  The story goes back to where it was before `part` now and then.
    for (size_t turn = turn_of_it + 1; turn < m_plan.order().size(); turn++){
        const PlanPart& after = m_plan.parts()[m_plan.order()[turn]];
        if (after.marker && after.place){
            return distance(*after.place, marker) <= AT_PLACE ? &after : nullptr;
        }
    }
    return nullptr;
}

const PlanPart* StoryGuide::marker_before(const PlanPart& part) const{
    for (size_t turn = m_plan.turn_of(index_of(part)); turn > 0; turn--){
        const PlanPart& before = m_plan.parts()[m_plan.order()[turn - 1]];
        if (before.marker && before.place){
            return &before;
        }
    }
    return nullptr;
}

const PlanPart* StoryGuide::arena_behind(const PlanPart& part) const{
    const size_t after = index_of(part) + 1;
    if (part.kind != PlanPart::Kind::TALK || !same_place(part, after)){
        return nullptr;
    }
    const PlanPart& arena = m_plan.parts()[after];
    return arena.kind == PlanPart::Kind::ARENA && arena.donuts->special.empty() ? &arena : nullptr;
}

std::vector<std::string> StoryGuide::donuts_to_come(const PlanPart& part) const{
    std::vector<std::string> ret;
    const size_t now = index_of(part);
    for (const size_t later : m_plan.order()){
        const PlanPart& there = m_plan.parts()[later];
        if (there.kind != PlanPart::Kind::DONUTS || there.donuts->special.empty() || later == now || m_done[later] ||
            m_complete.contains(there.mission)
        ){
            continue;
        }
        const std::optional<size_t> waits = part_after(there.mission);
        const bool any_order = there.mission != part.mission && waits && waits == part_after(part.mission);
        if (any_order || m_plan.turn_of(later) > m_plan.turn_of(now)){
            ret.push_back(there.donuts->special);
        }
    }
    return ret;
}

std::optional<size_t> StoryGuide::halfway() const{
    const PlanMission* const known = mission();
    for (size_t c = known ? known->begin + 1 : 0; known && c < known->end; c++){
        if (!m_plan.parts()[c].after.empty()){
            return c;
        }
    }
    return std::nullopt;
}

bool StoryGuide::others_done() const{
    const std::vector<int> others = mission() ? m_plan.others_of(m_mission) : std::vector<int>();
    const std::optional<size_t> waits = halfway();
    return !others.empty() && (!waits || next_part().value_or(0) >= *waits) &&
        std::all_of(others.begin(), others.end(), [&](int other){ return m_complete.contains(other); });
}

const PlanPart* StoryGuide::on_its_own() const{
    const PlanPart* const part = m_guess ? nullptr : next();
    return part && !part->marker && part->kind != PlanPart::Kind::POINTS ? part : nullptr;
}

std::vector<CityPoint> StoryGuide::likely_places() const{
    std::vector<CityPoint> places;
    if (!next_part()){
        return places;
    }
    //  The missions of three Rogue Mega Pokemon at a time come in any order.
    constexpr int MISSIONS_AHEAD = 4;
    const std::vector<PlanPart>& parts = m_plan.parts();
    for (size_t turn = turn_now(); turn < parts.size(); turn++){
        const PlanPart& part = parts[m_plan.order()[turn]];
        if (part.place && part.marker && part.mission <= m_mission + MISSIONS_AHEAD && !m_complete.contains(part.mission)){
            places.push_back(*part.place);
        }
    }
    return places;
}


void StoryGuide::done(const PlanPart& part){
    const size_t index = index_of(part);
    m_done[index] = true;
    m_passed[index] = false;
    m_last_done = index;
    m_happened.reset();
    //  Otherwise it was a guess that this is the mission.
    if (part.mission != m_mission){
        return;
    }
    m_guess = false;
    if (next_part().value_or(index) <= index){
        size_t next = index + 1;
        while (next < mission()->end && m_done[next]){
            next++;
        }
        m_next[m_mission] = next;
        begin_what_comes_first();
    }
}

void StoryGuide::skip(const PlanPart& part){
    m_skipped[index_of(part)] = true;
    done(part);
}

void StoryGuide::not_done(const PlanPart& part){
    const size_t index = index_of(part);
    m_done[index] = false;
    m_last_done.reset();
    if (m_happened == index){
        m_happened.reset();
    }
    if (part.mission == m_mission && next_part() == index + 1){
        m_next[m_mission] = index;
    }
}

bool StoryGuide::same_place(const PlanPart& part, size_t other) const{
    const std::vector<PlanPart>& parts = m_plan.parts();
    return other < parts.size() && parts[other].mission == part.mission &&
        parts[other].place && part.place && distance(*parts[other].place, *part.place) <= AT_PLACE;
}

void StoryGuide::happened(const PlanPart& part){
    const std::vector<PlanPart>& parts = m_plan.parts();
    const size_t after = index_of(part) + 1;
    if (!part.marker || same_place(part, after) ||
        (after < parts.size() && parts[after].mission == part.mission && !parts[after].marker)
    ){
        done(part);
    }else{
        m_happened = index_of(part);
    }
}

bool StoryGuide::go_on_from(const PlanPart& part){
    const std::vector<PlanPart>& parts = m_plan.parts();
    std::optional<size_t> points;
    for (size_t other = index_of(part) + 1; part.mission == m_mission && other < parts.size(); other++){
        if (parts[other].kind == PlanPart::Kind::POINTS && !m_done[other] && !points){
            points = other;
            if (m_done[index_of(part)]){
                return false;   //  The points come first.
            }
        }
        if (same_place(part, other)){
            m_passed[index_of(part)] = !m_done[index_of(part)];
            m_done[index_of(part)] = true;
            if (part.wild){
                m_returns[index_of(part)]++;
            }
            m_last_done.reset();
            m_points_passed = points;
            m_next[m_mission] = other;
            begin_what_comes_first();
            return true;
        }
    }
    return false;
}

bool StoryGuide::go_back_from(const PlanPart& part){
    const std::vector<PlanPart>& parts = m_plan.parts();
    if (part.mission != m_mission){
        return false;
    }
    //  What a part waits for begins after the parts before it: those are done.
    size_t begin = mission()->begin;
    for (size_t c = begin; c <= index_of(part); c++){
        const std::vector<int>& after = parts[c].after;
        if (!after.empty() && std::all_of(after.begin(), after.end(), [&](int other){ return m_complete.contains(other); })){
            begin = c;
        }
    }
    const auto without_marker = [&](size_t c){
        return !parts[c].marker && parts[c].kind != PlanPart::Kind::POINTS;
    };
    const auto find_one = [&](bool any) -> std::optional<size_t>{
        for (size_t c = begin; c < index_of(part); c++){
            const bool wild = parts[c].kind == PlanPart::Kind::CATCH || parts[c].kind == PlanPart::Kind::BEAT;
            const bool again = (any || wild || m_skipped[c]) && m_returns[c] < (wild ? MOST_RETURNS : 1);
            if (without_marker(c) && (!m_done[c] || again)){
                return c;
            }
        }
        return std::nullopt;
    };
    std::optional<size_t> back = find_one(/*any=*/false);
    if (!back){
        back = find_one(/*any=*/true);
    }
    if (!back){
        return false;
    }
    //  And what comes after it once more.
    for (size_t c = *back; c < index_of(part); c++){
        if (without_marker(c)){
            m_done[c] = false;
            m_skipped[c] = false;
            m_returns[c]++;
        }else if (m_passed[c]){
            m_done[c] = false;
            m_passed[c] = false;
        }
    }
    m_next[m_mission] = *back;
    return true;
}

const PlanPart* StoryGuide::go_back_to_catch(const PlanPart& part){
    const size_t index = index_of(part);
    if (part.mission != m_mission || index == 0 || !same_place(part, index - 1)){
        return nullptr;
    }
    const PlanPart& before = m_plan.parts()[index - 1];
    if (!before.wild || !before.marker || m_returns[index - 1] >= MOST_RETURNS){
        return nullptr;
    }
    m_returns[index - 1]++;
    m_done[index - 1] = false;
    m_last_done.reset();
    m_next[m_mission] = index - 1;
    return &before;
}

bool StoryGuide::try_another(const PlanPart& part){
    if (part.mission == m_mission || !m_marker){
        return false;
    }
    //  All those that are a talk in the street would go the same way.
    const auto same_try = [](const PlanPart& a, const PlanPart& b){
        return a.kind == b.kind && a.ways.empty() && b.ways.empty();
    };
    m_done[index_of(part)] = true;
    while (true){
        const PlanPart* const other = part_at(*m_marker);
        if (!other || !other->marker || m_done[index_of(*other)] || other->mission == m_mission){
            return false;
        }
        if (!same_try(*other, part)){
            return true;
        }
        m_done[index_of(*other)] = true;
    }
}

bool StoryGuide::mission_was_done(const PlanPart& part){
    const std::optional<size_t> waits = part_after(part.mission);
    if (part.mission != m_mission || part.kind != PlanPart::Kind::DONUTS || !waits){
        return false;
    }
    to_next_mission();
    return true;
}

void StoryGuide::mission_complete(){
    if (std::exchange(m_unsaid, false) || m_mission == 0){
        return;
    }
    //  Of the mission that something happened at last, when that was the end of it.
    if (m_happened){
        const int mission = m_plan.parts()[*m_happened].mission;
        if (*m_happened + 1 == m_plan.mission(mission)->end){
            m_mission = mission;
            for (const PlanMission& before : m_plan.missions()){
                if (before.number < mission && !together(before.number, mission)){
                    m_complete.insert(before.number);
                }
            }
        }
    }
    to_next_mission();
}

void StoryGuide::to_next_mission(){
    m_mission_guessed = false;
    m_happened.reset();
    m_guess = false;
    const std::vector<PlanPart>& parts = m_plan.parts();
    m_complete.insert(m_mission);
    for (const PlanPart& part : parts){
        if (part.mission == m_mission){
            m_complete.insert(part.after.begin(), part.after.end());
        }
    }
    if (const std::optional<size_t> waits = part_after(m_mission); waits && !m_complete.contains(parts[*waits].mission)){
        m_mission = parts[*waits].mission;
        m_next[m_mission] = *waits;
        begin_what_comes_first();
        return;
    }
    for (const PlanMission& mission : m_plan.missions()){
        if (mission.number > m_mission && !m_complete.contains(mission.number)){
            m_mission = mission.number;
            m_next.try_emplace(m_mission, mission.begin);
            begin_what_comes_first();
            return;
        }
    }
    m_mission = 0;
    m_over = true;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
