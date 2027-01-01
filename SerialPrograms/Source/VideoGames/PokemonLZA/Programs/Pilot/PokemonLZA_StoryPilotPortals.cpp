/*  PokemonLZA - Story pilot: donuts and portals
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The parts of Mega Dimension that the main story does not have.
 *
 */

#include <cmath>
#include <cstddef>
#include <format>
#include <utility>
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_StoryPilot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using Pokemon::StoryFailure;


namespace{

const StoryFailure NO_DONUT{
    .code = "no_donut", .detail = "there are too few berries for the donut that this needs", .repeats = true
};

} // namespace


PlanDonuts StoryPilot::donuts_of(const PlanPart& part) const{
    PlanDonuts donuts = *part.donuts;
    donuts.keep = m_guide->donuts_to_come(part);
    return donuts;
}

AnshaEnd StoryPilot::make_donuts(PlzaBackend& backend, const PlanPart& part){
    if (!m_hooks.portals.make_donuts){
        return AnshaEnd::FAILED;
    }
    backend.log("[Pilot] To Ansha, for donuts.");
    const AnshaEnd end = m_hooks.portals.make_donuts(donuts_of(part)).end;
    m_ways.flew();
    m_walk.new_goal();
    m_room.start_over();
    m_screen.reset();
    if (end == AnshaEnd::MADE){
        m_goal_since = backend.observe().when;
        //  Further down the list when the portal stayed closed after the last one.
        m_lists_in_vain = m_arena_closed == 0 ? 0 : m_lists_in_vain;
        if (!part.donuts->special.empty()){
            m_special_in_bag = part.donuts->special;
        }
    }
    return end;
}

std::optional<StoryFailure> StoryPilot::bring_donuts(PlzaBackend& backend, const PlanPart& part){
    constexpr size_t MOST_FAILURES = 4;
    const AnshaEnd end = make_donuts(backend, part);
    if (end == AnshaEnd::MADE || end == AnshaEnd::NOT_OFFERED){
        if (end == AnshaEnd::NOT_OFFERED){
            backend.log("[Pilot] Ansha does not offer that donut: it may be made already.");
        }
        m_donut_failures = 0;
        m_talk_at_hotel = part.marker ? &part : nullptr;
        m_guide->happened(part);
        return std::nullopt;
    }
    if (end == AnshaEnd::TOO_FEW_BERRIES){
        return NO_DONUT;
    }
    if (++m_donut_failures < MOST_FAILURES){
        return std::nullopt;
    }
    m_donut_failures = 0;
    return StoryFailure{.code = "no_donut", .detail = std::format("Ansha made no donut in {} tries", MOST_FAILURES)};
}

StoryPilot::ArenaTries& StoryPilot::tries_at(const PlanPart& part){
    if (m_arena.part != &part){
        m_arena = ArenaTries{.part = &part};
    }
    return m_arena;
}

bool StoryPilot::prepare_for_arena(PlzaBackend& backend, const PlanPart& part){
    //  The part before it made a special one. In the bag it can stand behind
    //  many others.
    const bool first = m_donuts_for != &part && tries_at(part).lost == 0 && m_arena_closed == 0;
    const std::string& special = part.donuts->special;
    if (m_on_way || m_donuts_for == &part || (!special.empty() && (first || m_special_in_bag == special))){
        m_donuts_for = &part;
        return false;
    }
    constexpr size_t MOST_FAILURES = 3;
    const AnshaEnd end = make_donuts(backend, part);
    if (end == AnshaEnd::FAILED && ++m_donut_failures < MOST_FAILURES){
        return true;
    }
    //  Without a new one there may be others in the bag.
    m_donut_failures = 0;
    m_donuts_for = &part;
    tries_at(part).donut_missing = end == AnshaEnd::TOO_FEW_BERRIES;
    return true;
}


bool StoryPilot::past_survey(const std::optional<MinimapView>& view, const PlanPart& part){
    constexpr double AT_PLACE = 12;
    constexpr size_t GIVEN_UP = 2;
    if (!m_city || m_survey_goes_on){
        return false;
    }
    //  The walks from one distortion to the next look too.
    if (view){
        if (const std::optional<LumioseMap::Located> here = m_city->locate(*view); here && here->certain()){
            m_walk.see_mission(here->place, view->mission);
        }
    }
    const MissionGoal& seen = m_walk.seen();
    if (!seen.exact() && !seen.known() && !seen.crossed()){
        return false;
    }
    const PlanPart* const there = m_guide->part_after_at(part, *seen.place());
    if (!there){
        return false;
    }
    if (m_visits_here > 0 || m_trip.given_up() >= GIVEN_UP){
        return true;
    }
    //  Where the part before it was, the marker may stand for a moment longer.
    const PlanPart* const before = m_guide->marker_before(part);
    if (m_past_survey_at == there || (before && distance(*before->place, *there->place) <= AT_PLACE)){
        return false;
    }
    m_past_survey_at = there;
    return true;
}

std::optional<StoryFailure> StoryPilot::story_is_past(PlzaBackend& backend, const PlanPart& part){
    backend.log(std::format("[Pilot] Nothing of \"{}\" either: the story may be past it, on to the next part.", part.name));
    m_guide->done(part);
    m_part = nullptr;
    m_walk.new_goal();
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::survey(PlzaBackend& backend, const ScreenObservation& look, const PlanPart& part){
    if (!m_hooks.portals.survey){
        return StoryFailure{.code = "no_progress", .detail = "a survey of Hyperspace is next", .repeats = true};
    }
    if (m_part != &part){
        now_at(backend, &part);
        m_trip.start_over();
        m_survey_points.reset();
        m_visits_here = 0;
        m_visits_in_vain = 0;
        m_survey_goes_on = false;
        m_walk.forget_seen();
    }
    const std::optional<MinimapView> view = m_hooks.minimap(look);
    m_walk.expect_goals(m_guide->likely_places());
    if (past_survey(view, part)){
        backend.log("[Pilot] The game points at what comes after this survey.");
        m_guide->done(part);
        m_maybe_past = false;
        return std::nullopt;
    }
    //  After the story the map shows distortions too.
    constexpr size_t MOST_GIVEN_UP = 3;
    if (m_maybe_past && m_visits_here == 0 && m_trip.given_up() >= MOST_GIVEN_UP){
        return story_is_past(backend, part);
    }
    const WalkOutcome outcome = m_trip.go(backend, look, view, donuts_of(part));
    if (m_walk.saw_map()){
        m_room.start_over();
    }
    m_screen.reset();
    if (const StoryFailure* const failure = std::get_if<StoryFailure>(&outcome)){
        if (failure->code == "place_unknown"){
            return recover(backend, *failure);
        }
        //  An empty bag says nothing about where the story is, and every survey
        //  after this one needs berries too.
        const bool no_berries = failure->code == "no_donut" && failure->repeats;
        if (m_maybe_past && !no_berries && failure->code != Pokemon::GAME_NOT_RUNNING){
            return story_is_past(backend, part);
        }
        return *failure;
    }
    switch (std::get<WalkEnd>(outcome)){
    case WalkEnd::TALKED:
        if (m_trip.talks_here() <= 1){
            m_lists_in_vain = 0;    //  Another portal takes other donuts.
        }
        m_portal_presses = PRESSES_AT_PORTAL;
        m_progress.talks++;
        changed();
        break;
    case WalkEnd::TIME_OVER:
        m_goal_since = look.when;
        break;
    case WalkEnd::NO_MAP:
        return walk_inside(backend);
    default:
        break;
    }
    return std::nullopt;
}


std::optional<StoryFailure> StoryPilot::in_hyperspace(PlzaBackend& backend){
    const PlanPart* part = m_part ? m_part : m_guide ? m_guide->next() : nullptr;
    m_portal_presses = 0;
    m_lists_in_vain = 0;
    m_special_in_bag.clear();
    if (part && part->kind == PlanPart::Kind::ARENA && m_hooks.portals.arena){
        now_at(backend, part);
        return in_arena(backend, *part);
    }
    if (!m_hooks.portals.survey){
        return StoryFailure{.code = "no_progress", .detail = "the player is in Hyperspace", .repeats = true};
    }
    m_progress.visits++;
    m_visits_here++;
    const bool battles = m_trip.got_in();
    changed();
    const SurveyVisit visit = m_hooks.portals.survey(battles);
    const WallClock now = backend.observe().when;
    m_goal_since = now;
    m_battle.reset();
    m_screen.reset();
    m_ways.flew();
    m_walk.new_goal();
    m_walk.forget_seen();
    m_room.start_over();
    m_needs_healing |= visit.knocked_out;
    m_survey_goes_on = !visit.full && visit.have && visit.need && *visit.have < *visit.need;
    if (!m_guide){
        return std::nullopt;
    }
    //  A visit may not read the numbers, and the bar has none once it is full.
    const std::optional<int> wanted = visit.need || !visit.full ? visit.need : m_other_survey;
    if (wanted && (!part || part->points != *wanted)){
        //  Twice: a number may be misread. A full survey does not come again, but
        //  a digit that is missing makes it one of long ago.
        const bool again = std::exchange(m_other_survey, wanted) == wanted && visit.need;
        const bool back = part && part->kind == PlanPart::Kind::SURVEY && *wanted < part->points;
        if (again || (visit.full && !back)){
            m_other_survey.reset();
            if (const PlanPart* const other = m_guide->survey_of(*wanted)){
                backend.log(std::format("[Pilot] The survey wants {} points: the story is there.", *wanted));
                now_at(backend, other);
                part = other;
            }
        }else if (visit.full && visit.need){
            backend.log(std::format("[Pilot] The survey wants {} points, or that is misread: once more.", *wanted));
            return std::nullopt;
        }
    }else if (wanted){
        m_other_survey.reset();
    }
    if (!part || part->kind != PlanPart::Kind::SURVEY){
        return std::nullopt;
    }
    const bool has_bar = visit.have || visit.need || visit.full;
    constexpr size_t VISITS_WITHOUT_BAR = 2;
    m_maybe_past &= !has_bar;
    if (m_maybe_past && m_visits_here >= VISITS_WITHOUT_BAR){
        return story_is_past(backend, *part);
    }
    if (visit.have || visit.full){
        const int before = m_survey_points.value_or(0);
        const int need = visit.need.value_or(part->points);
        const int have = visit.full ? need : *visit.have;
        backend.log(std::format("[Pilot] The survey has {} points of {}.", have, need));
        m_visits_in_vain = have > before ? 0 : m_visits_in_vain + 1;
        if (have > before){
            m_mission_since = now;
            m_recoveries = 0;
            m_recoveries_here = 0;
        }
        m_survey_points = have;
        if (have >= need){
            backend.log("[Pilot] The survey is full.");
            m_guide->done(*part);
            return std::nullopt;
        }
    }else{
        m_visits_in_vain++;
    }
    constexpr size_t MOST_IN_VAIN = 8;
    if (m_visits_in_vain >= MOST_IN_VAIN){
        m_visits_in_vain = 0;
        return StoryFailure{
            .code = "survey_in_vain", .detail = std::format("{} visits to Hyperspace brought no points", MOST_IN_VAIN), .repeats = true
        };
    }
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::in_arena(PlzaBackend& backend, const PlanPart& part){
    //  The game itself gives many tries with one donut.
    constexpr size_t MOST_LOSSES = 3;
    //  The berries of a special donut are hard to get.
    const size_t MOST_CATCHES = part.donuts->special.empty() ? 3 : 2;
    m_progress.visits++;
    m_progress.battles++;
    m_menus.battle_happened();
    backend.log("[Pilot] Into the arena.");
    changed();
    const ArenaEnd end = m_hooks.portals.arena(*part.donuts);
    m_goal_since = backend.observe().when;
    m_battle.reset();
    m_screen.reset();
    m_ways.flew();
    m_walk.new_goal();
    m_room.start_over();
    m_part_talks = 0;
    m_arena_closed = 0;
    //  The way there was right. How often it may be lost is counted below.
    m_recoveries = 0;
    m_recoveries_here = 0;
    ArenaTries& tries = tries_at(part);
    if (end == ArenaEnd::CAUGHT){
        //  No other donut yet: the marker may stand there for a moment longer.
        tries.lost = 0;
        tries.nobody = 0;
        m_guide->happened(part);
        if (++tries.caught < MOST_CATCHES){
            return std::nullopt;
        }
        tries.caught = 0;
        return StoryFailure{
            .code = "not_caught",
            .detail = std::format("{} battles in the arena ended with a ball, and the game still led there", MOST_CATCHES),
            .repeats = true,
        };
    }
    //  Another donut for another try.
    m_donuts_for = nullptr;
    tries.lost++;
    tries.nobody += end == ArenaEnd::NOBODY;
    if (end == ArenaEnd::LOST || end == ArenaEnd::STILL_ASKS){
        m_progress.losses++;
        m_needs_healing = true;
    }
    changed();
    if (end == ArenaEnd::STILL_ASKS){
        return StoryFailure{
            .code = "battle_lost",
            .detail = "the battle in the arena is lost again and again, and the game still asks whether to try again with this donut",
            .repeats = true,
        };
    }
    if (tries.lost < MOST_LOSSES){
        return std::nullopt;
    }
    const bool nobody = tries.nobody == tries.lost;
    tries.lost = 0;
    tries.nobody = 0;
    if (nobody){
        return StoryFailure{.code = "nothing_at_mission", .detail = std::format("{} times nobody was in the arena", MOST_LOSSES)};
    }
    return StoryFailure{
        .code = end == ArenaEnd::NOT_CAUGHT ? "not_caught" : "battle_lost",
        .detail = std::format("{} donuts for the arena, and it is not won", MOST_LOSSES), .repeats = true,
    };
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
