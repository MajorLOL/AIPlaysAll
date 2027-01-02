/*  PokemonLZA - Story pilot
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <string>
#include <utility>
#include <variant>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryScenes.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStorySceneMachine.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_StoryPilot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;
using Pokemon::StoryPace;


namespace{

constexpr Milliseconds POLL = 200ms;
constexpr Milliseconds PRESS_HOLD = 160ms;
constexpr Milliseconds PRESS_RELEASE = 240ms;

//  Free control for this long: the party bar also shows between two lines.
constexpr Milliseconds FREE_FOR = 800ms;
//  A text box without its arrow: still writing, or the arrow did not read.
constexpr Milliseconds TEXT_WITHOUT_ARROW = 2500ms;

//  A night of the Z-A Royale is 8 minutes, a day 16.
constexpr Milliseconds NO_NEW_GOAL_LIMIT = 60min;
//  The points for a high rank take many nights.
constexpr Milliseconds MISSION_LIMIT = 24h;

//  The longest boss battles take some 10 minutes.
constexpr Milliseconds BATTLE_LIMIT = 20min;
//  No battle signs for this long: it is over. The signs go away for a few
//  seconds when the camera swings.
constexpr Milliseconds BATTLE_OVER = 4s;

constexpr size_t MOST_RECOVERIES = 4;
//  Metres from the place of a part, in which a battle belongs to it.
constexpr double IN_SIGHT = 40;
//  With less of the first one's HP the team needs a nurse.
constexpr double HURT = 0.35;
//  In one mission, however many goals it has.
constexpr size_t MOST_RECOVERIES_HERE = 25;
//  A Rogue Mega Pokemon keeps its damage from one try to the next, so some
//  losses are a part of it.
constexpr size_t MOST_LOSSES = 15;
//  Of the Z-A Royale, without a new goal of the mission.
constexpr size_t MOST_NIGHTS = 10;

//  In one mission. After so many losses in a row the team has to grow first.
constexpr size_t MOST_TRAININGS = 3;
constexpr size_t LOSSES_BEFORE_TRAINING = 4;

const StoryFailure DONUT_MISSING{
    .code = "no_donut", .detail = "the portal stays closed, and there are too few berries for its donut", .repeats = true
};

} // namespace


StoryPilot::StoryPilot(PilotHooks hooks, const PilotStory& story)
    : m_hooks(std::move(hooks))
    , m_city(story.city)
    , m_walk(m_hooks.minimap, story.city)
    , m_ways(m_walk, m_hooks.ways, story.city && story.plan ? lanes_of(*story.plan, *story.city) : std::vector<Lane>())
    , m_room(m_hooks.minimap, m_hooks.marker)
    , m_trip(m_hooks.portals, m_walk, m_ways, story.city)
    , m_battle(/*hits=*/2, /*window=*/2s, /*off_after=*/1s)
    , m_loads_save(story.loads_save)
    , m_load_first(story.loads_save && !story.loaded)
{
    //  The places of the plan are places of the city.
    if (story.city && story.plan){
        m_guide.emplace(*story.plan, story.mission, story.just_begun, story.others_done);
        m_walk.stop_for([this](const CityPoint& place, bool sure){
            const PlanPart* const part = sure ? m_guide->part_at(place) : nullptr;
            const bool known = part && (
                !part->ways.empty() || part->kind == PlanPart::Kind::CATCH ||
                part->kind == PlanPart::Kind::DONUTS || part->kind == PlanPart::Kind::ARENA || m_guide->arena_behind(*part)
            );
            return known || m_ways.closed_in(place);
        });
    }
}

void StoryPilot::changed(){
    m_progress.main_mission = main_mission();
    m_progress.others_done = others_done();
    if (m_on_progress){
        m_on_progress(m_progress);
    }
}


StoryPilot::Screen StoryPilot::classify(const ScreenObservation& look){
    if (look.events.has(ScreenEvent::SWITCH_HOME_MENU)){
        return Screen::HOME;
    }
    const bool battle_shows = look.events.has(ScreenEvent::BATTLE_STARTED);
    const bool battle = battle_shows && m_battle.on_with(battle_shows, look.when);
    m_battle.record(battle_shows, look.when);
    if (FADE_SHOWS.matches(look)){
        return Screen::FADE;
    }
    if (look.events.has(ScreenEvent::CHOICE_BOX)){
        return Screen::MENU;
    }
    if (CARD_SHOWS.matches(look)){
        return Screen::CARD;
    }
    if (TEXT_SHOWS.matches(look)){
        return Screen::TEXT;
    }
    if (m_hooks.portals.in_hyperspace && !(m_part && !has_portal(*m_part)) && m_hooks.portals.in_hyperspace(look)){
        return Screen::HYPERSPACE;
    }
    if (battle){
        return Screen::BATTLE;
    }
    if (CONTROL_SHOWS.matches(look) || m_hooks.minimap(look)){
        return Screen::FREE;
    }
    return Screen::OTHER;
}


StoryFailure StoryPilot::play(PlzaBackend& backend){
    m_screen.reset();
    m_battle.reset();
    bool first = true;
    while (true){
        backend.scope().throw_if_cancelled();
        const ScreenObservation look = backend.observe();
        if (first){
            first = false;
            m_mission_since = look.when;
            m_goal_since = look.when;
            m_last_press = look.when - 1min;
        }
        const Screen screen = classify(look);
        if (screen != m_screen){
            m_screen = screen;
            m_since = look.when;
            m_unknown_presses = 0;
        }
        if (std::optional<StoryFailure> failure = check_time(look)){
            return explained(std::move(*failure));
        }
        const size_t missions = m_progress.missions;
        if (std::optional<StoryFailure> failure = step(backend, look, screen)){
            return explained(std::move(*failure));
        }
        if (missions != m_progress.missions){
            m_mission_since = look.when;
            m_goal_since = look.when;
        }
    }
}

StoryFailure StoryPilot::explained(StoryFailure failure) const{
    if (failure.code == Pokemon::GAME_NOT_RUNNING || failure.code == "story_done"){
        return failure;
    }
    if (m_part && failure.code != "no_mission_left"){
        failure.detail += std::format(". This is {}, \"{}\"", m_guide->name_of(m_part->mission), m_part->name);
        if (!m_part->by_hand.empty()){
            failure.detail += ": " + m_part->by_hand;
        }
    }
    if (!m_left_out.empty()){
        failure.detail += ". Still to do in this mission: " + m_left_out;
    }
    return failure;
}

std::optional<StoryFailure> StoryPilot::check_time(const ScreenObservation& look){
    if (look.when - m_goal_since > NO_NEW_GOAL_LIMIT){
        return StoryFailure{.code = "no_progress", .detail = "an hour without a new goal of the mission"};
    }
    if (look.when - m_mission_since > MISSION_LIMIT){
        return StoryFailure{.code = "no_progress", .detail = "24 hours without a mission completed"};
    }
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::step(PlzaBackend& backend, const ScreenObservation& look, Screen screen){
    if (screen != Screen::CARD){
        m_complete_shows = false;
    }
    m_after_talk |= screen == Screen::TEXT || screen == Screen::MENU || screen == Screen::FADE;
    switch (screen){
    case Screen::HOME:
        return Pokemon::game_not_running_failure();
    case Screen::BATTLE:
        return fight(backend);
    case Screen::FADE:
        m_room.another_room();
        backend.wait(POLL);
        return std::nullopt;
    case Screen::MENU:
        return answer(backend, look);
    case Screen::CARD:
        close_card(backend, look);
        return std::nullopt;
    case Screen::TEXT:
        read_on(backend, look);
        return std::nullopt;
    case Screen::HYPERSPACE:
    case Screen::FREE:
        if (look.when - m_since < FREE_FOR){
            backend.wait(POLL);
            return std::nullopt;
        }
        return screen == Screen::FREE ? walk_on(backend, look) : in_hyperspace(backend);
    case Screen::OTHER:
        return unknown_screen(backend, look);
    }
    return std::nullopt;
}


void StoryPilot::read_on(PlzaBackend& backend, const ScreenObservation& look){
    const bool arrow = look.readings.contains(ADVANCE_ARROW_READING);
    const WallClock written_since = std::max(m_since, m_last_press);
    if (arrow || look.when - written_since >= TEXT_WITHOUT_ARROW){
        //  B at the nurse: she would ask again.
        backend.press(m_at_nurse && m_nurse_answers > 0 ? BUTTON_B : BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
        m_last_press = look.when;
        m_menus.went_on();
        return;
    }
    backend.wait(POLL);
}

void StoryPilot::close_card(PlzaBackend& backend, const ScreenObservation& look){
    if (!look.readings.contains(MISSION_COMPLETE_READING)){
        m_complete_shows = false;
    }else if (!m_complete_shows){
        m_complete_shows = true;
        m_progress.missions++;
        m_load_first = m_loads_save;
        m_recoveries = 0;
        m_losses_here = 0;
        m_recoveries_here = 0;
        m_unsure_goals = 0;
        m_guidance_tries = 0;
        m_royale_in_vain = false;
        m_royale_nights = 0;
        m_royale_nights_without_battle = 0;
        m_heals_in_vain = 0;
        m_walks_without_marker = 0;
        m_saw_marker = false;
        m_passed_over = false;
        m_menus.clear();
        if (m_guide){
            if (m_part && m_part->side){
                m_guide->done(*m_part);
            }else{
                m_guide->mission_complete();
                m_all_complete = m_guide->over();
                m_trainings = 0;
                m_training.reset();
                m_left_out.clear();
            }
        }
        m_part = nullptr;
        m_portal_presses = 0;
        m_arena = {};
        m_arena_closed = 0;
        m_talk_at_hotel = nullptr;
        m_on_way = false;
        m_roofs.reset();
        m_walk.new_goal();
        m_room.start_over();
        backend.log(std::format("[Pilot] Mission complete ({} so far).", m_progress.missions));
        changed();
    }
    backend.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
}

std::optional<StoryFailure> StoryPilot::answer(PlzaBackend& backend, const ScreenObservation& look){
    if (m_at_nurse && m_nurse_answers > 0){
        backend.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
        backend.wait(300ms);
        return std::nullopt;
    }
    const auto rows = look.readings.find(CHOICE_ROWS_READING);
    if (rows == look.readings.end() && look.when - m_since < 1500ms){
        backend.wait(POLL);     //  Still opening.
        return std::nullopt;
    }
    m_progress.menus++;
    m_nurse_answers += m_at_nurse;
    PilotMenu menu;
    if (rows != look.readings.end()){
        menu.rows = rows->second;
    }
    if (m_hooks.menu_picture){
        menu.picture = m_hooks.menu_picture(look);
    }
    std::optional<int> known_row;
    constexpr double NEAR_PART = 25;
    if (!m_at_nurse && m_part && m_part_menus < m_part->rows.size() && near_part(NEAR_PART)){
        //  Straight after a battle the menu may be the one to try it again.
        const PlanRow& row_there = m_part->rows[m_part_menus];
        if (row_there.of != 0 ? row_there.of == menu.rows : !m_after_battle){
            known_row = row_there.row;
            m_part_menus++;
        }
    }
    //  A yes to the nurse, as often as it takes.
    const int row = m_at_nurse ? 0 : m_menus.choose(menu, look.when, m_after_battle, known_row);
    //  Straight after a battle: to try it again. The player fainted then, which
    //  the HP of the Pokemon does not tell.
    const bool lost = m_after_battle && !known_row && !std::exchange(m_loss_counted, true);
    m_after_battle = false;
    backend.log(std::format(
        "[Pilot] A menu of {}: {}.",
        menu.rows > 0 ? std::to_string(menu.rows) : "? rows",
        row == MenuMemory::LEAVE ? "B" : std::format("row {}", row + 1)
    ));
    if (row == MenuMemory::LEAVE){
        backend.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
    }else{
        //  The first row is highlighted when a menu opens.
        for (int c = 0; menu.rows == 0 && c < row; c++){
            backend.press(BUTTON_DOWN, PRESS_HOLD, PRESS_RELEASE);
        }
        if (menu.rows == 0 || choose_row(backend, row)){
            backend.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
        }
    }
    backend.wait(400ms);
    //  A second menu in the same place is another one.
    m_screen.reset();
    changed();
    return lost ? count_loss(backend) : std::nullopt;
}

std::optional<StoryFailure> StoryPilot::count_loss(PlzaBackend& backend){
    if (m_guide && !m_royale && !m_training && near_part(IN_SIGHT)){
        m_guide->not_done(*m_part);
        //  Otherwise the marker tells when it is won, or the next attack does.
        m_part_lost = !m_part->marker && m_part->kind != PlanPart::Kind::BEAT;
    }
    if (m_royale || m_training || ++m_losses_here < MOST_LOSSES){
        if (!m_royale && !m_training && m_losses_here % LOSSES_BEFORE_TRAINING == 0){
            start_training(backend);
        }
        return std::nullopt;
    }
    return StoryFailure{
        .code = "battle_lost",
        .detail = std::format("{} battles lost in this mission", m_losses_here),
        .repeats = true,
    };
}


bool StoryPilot::begin_battle(PlzaBackend& backend){
    constexpr size_t TRIES = 6;
    for (size_t c = 0; c < TRIES; c++){
        const ScreenObservation look = backend.observe();
        if (look.events.has(ScreenEvent::BATTLE_STARTED) || SCENE_BUSY.matches(look) || m_hooks.attack()){
            return true;
        }
        if (c % 2 == 0){
            backend.press(BUTTON_UP, PRESS_HOLD, /*release=*/600ms);    //  Nobody may be out.
        }else{
            backend.stick(c % 4 == 1 ? 60 : 300, /*duration=*/900ms, /*release=*/60ms, StoryPace::RUN);
        }
    }
    return false;
}

bool StoryPilot::is_elsewhere(PlzaBackend& backend, const CityPoint& place){
    constexpr size_t LOOKS = 8;
    for (size_t c = 0; m_city && c < LOOKS; c++){
        const ScreenObservation look = backend.observe();
        if (TEXT_SHOWS.matches(look) || CARD_SHOWS.matches(look) || look.events.has(ScreenEvent::BATTLE_STARTED)){
            return false;
        }
        if (const std::optional<MinimapView> view = m_hooks.minimap(look)){
            const std::optional<LumioseMap::Located> located = m_city->locate(*view);
            return located && located->certain() && distance(located->place, place) > IN_SIGHT;
        }
        backend.wait(1s);   //  Still loading.
    }
    return false;
}

std::optional<StoryFailure> StoryPilot::catch_here(PlzaBackend& backend){
    m_progress.battles++;
    m_menus.battle_happened();
    backend.log(std::format("[Pilot] Battle {}: this one has to be caught.", m_progress.battles));
    changed();
    const WallClock start = backend.observe().when;
    const PlanPart& part = *m_part;
    CatchEnd end = m_hooks.catch_pokemon(part.wild);
    if (!part.wild && (end == CatchEnd::CAUGHT || end == CatchEnd::MISSED) && is_elsewhere(backend, *part.place)){
        backend.log("[Pilot] The player is somewhere else now: that battle was lost.");
        end = CatchEnd::LOST;
    }
    m_goal_since += backend.observe().when - start;
    m_battle.reset();
    m_screen.reset();
    m_part_talks = 0;
    if (!part.wild){
        m_walk.new_goal();  //  The same prompt as often as it takes.
    }
    const std::optional<double> hp = m_hooks.lead_hp ? m_hooks.lead_hp(backend.observe()) : std::nullopt;
    m_needs_healing = end == CatchEnd::LOST || (hp ? *hp < HURT : end != CatchEnd::CAUGHT);
    m_after_talk = true;    //  The battle may still be on.
    if (end == CatchEnd::LOST){
        m_progress.losses++;
        m_after_battle = true;
        m_loss_counted = true;
        return count_loss(backend);
    }
    if (end == CatchEnd::CAUGHT){
        constexpr size_t MOST_BALLS = 6;
        m_balls_at_it = std::exchange(m_ball_at, &part) == &part ? m_balls_at_it + 1 : 1;
        if (part.marker && m_balls_at_it > MOST_BALLS){
            return StoryFailure{
                .code = "not_caught",
                .detail = std::format("{} battles ended with a ball, and the game still leads there", MOST_BALLS),
                .repeats = true,
            };
        }
        if (m_guide){
            m_guide->happened(part);
        }
        //  Otherwise the next wild Pokemon there is one to catch, too. One of the
        //  story may get up again.
        const PlanPart* const next = m_guide ? m_guide->next_there(part) : nullptr;
        if (next || part.wild){
            now_at(backend, next);
        }
        return std::nullopt;
    }
    const size_t MOST_TRIES = part.wild ? 4 : 6;
    if (++m_part_tries < MOST_TRIES){
        return std::nullopt;
    }
    if (end == CatchEnd::NEVER_BEGAN){
        return StoryFailure{.code = "battle_not_begun", .detail = "the battle did not begin"};
    }
    if (end == CatchEnd::TOO_LONG){
        return StoryFailure{.code = "battle_too_long", .detail = std::format("{} battles of 20 minutes", MOST_TRIES)};
    }
    StoryFailure failure{.code = "not_caught", .detail = std::format("{} tries and it is not caught", MOST_TRIES), .repeats = true};
    if (!part.marker){
        return part_failed(backend, part, std::move(failure));  //  The story may do without.
    }
    if (part.wild && m_guide && m_guide->go_on_from(part)){
        backend.log(std::format("[Pilot] {}. It may be caught already: on to the next part behind this door.", failure));
        m_left_out = part.by_hand.empty() ? part.name : part.by_hand;
        now_at(backend, m_guide->next());
        m_room.start_over();
        return std::nullopt;
    }
    return failure;
}

std::optional<StoryFailure> StoryPilot::fight(PlzaBackend& backend){
    //  Not with what attacks on the way to one of the story.
    if (to_catch() && !m_royale && !m_training && (m_part->wild || m_after_talk) && near_part(IN_SIGHT)){
        return catch_here(backend);
    }
    m_progress.battles++;
    if (m_royale){
        m_progress.royale_battles++;
        m_royale->flights = 0;
        m_goal_since = backend.observe().when;
    }
    m_menus.battle_happened();
    backend.log(std::format("[Pilot] Battle {}.", m_progress.battles));
    changed();

    //  Round the opponent while the moves cool down: standing still is hit by
    //  everything, and the orbs of a Rogue Mega Pokemon lie around it.
    constexpr double STEPS_ASIDE[] = {80, 80, 280, 280, 100, 0, 260, 180};
    size_t attacks = 0;
    size_t misses = 0;
    size_t sent_out = 0;
    std::optional<WallClock> start;
    std::optional<WallClock> last_sign;
    std::optional<double> hp;
    bool ended_in_fade = false;
    WallClock now;
    while (true){
        backend.scope().throw_if_cancelled();
        const ScreenObservation look = backend.observe();
        now = look.when;
        start = start.value_or(look.when);
        last_sign = last_sign.value_or(look.when);
        if (look.events.has(ScreenEvent::SWITCH_HOME_MENU)){
            return Pokemon::game_not_running_failure();
        }
        if (m_hooks.lead_hp){
            if (const std::optional<double> read = m_hooks.lead_hp(look)){
                hp = read;
            }
        }
        if (look.events.has(ScreenEvent::FADE_BLACK)){
            ended_in_fade = true;
            break;
        }
        if (look.events.has(ScreenEvent::CHOICE_BOX) || TEXT_SHOWS.matches(look) || CARD_SHOWS.matches(look)){
            break;
        }
        if (look.events.has(ScreenEvent::BATTLE_STARTED)){
            last_sign = look.when;
        }else if (look.when - *last_sign >= BATTLE_OVER){
            break;
        }else if (attacks > 0 && !look.events.has(ScreenEvent::PLAYER_CAN_MOVE)){
            backend.wait(POLL);     //  A film of the battle.
            continue;
        }
        if (look.when - *start > BATTLE_LIMIT){
            return StoryFailure{.code = "battle_too_long", .detail = std::format("20 minutes and {} attacks", attacks)};
        }

        if (m_hooks.attack()){
            attacks++;
            misses = 0;
            if (attacks % 3 == 0){
                //  Mega Evolution, when the ring is full; nothing otherwise.
                backend.press(BUTTON_RCLICK, /*hold=*/80ms, /*release=*/200ms);
            }
            backend.stick(STEPS_ASIDE[attacks % std::size(STEPS_ASIDE)], /*duration=*/700ms, /*release=*/60ms, StoryPace::RUN);
            continue;
        }
        misses++;
        if (misses % 3 == 0){
            //  Nobody is out, or they fainted: the next one.
            if (sent_out % 2 == 1){
                backend.press(BUTTON_RIGHT, PRESS_HOLD, PRESS_RELEASE);
            }
            sent_out++;
            backend.press(BUTTON_UP, PRESS_HOLD, /*release=*/600ms);
        }else if (misses % 3 == 2){
            //  Nearer, and another way: the opponent may be behind something.
            backend.stick(misses % 2 == 0 ? 40 : 320, /*duration=*/900ms, /*release=*/60ms, StoryPace::RUN);
        }
    }

    //  About a tenth of the bar.
    constexpr double NEAR_EMPTY = 0.1;
    const bool lost = ended_in_fade && hp && *hp <= NEAR_EMPTY;
    m_progress.losses += lost;
    m_loss_counted = lost;
    m_after_battle = true;
    //  A battle is no time without progress: a boss takes many tries.
    m_goal_since += now - *start;
    if ((hp && *hp < HURT) || sent_out >= 2){
        m_needs_healing = true;
    }else if (hp && *hp > 0.7){
        m_needs_healing = false;    //  The story healed the team.
        m_heals_in_vain = 0;
    }
    backend.log(std::format("[Pilot] Battle over after {} attacks{}.", attacks, lost ? ": it looks lost" : ""));
    const bool beating = std::exchange(m_beating, false);
    if (!lost && (beating || m_part_lost) && near_part(IN_SIGHT)){
        m_part_lost = false;
        part_happened();
    }
    m_battle.reset();
    m_screen.reset();
    changed();
    return lost ? count_loss(backend) : std::nullopt;
}


void StoryPilot::note_goal(PlzaBackend& backend){
    constexpr double SAME_PLACE = 12;
    //  Not while the place is a guess along the marker's direction: it moves.
    if (!m_walk.goal().exact()){
        return;
    }
    m_saw_marker = true;
    m_passed_over = false;
    const Goal goal{*m_walk.goal().place(), m_walk.map_number()};
    if (m_guide && m_walk.map().in_city()){
        now_at(backend, m_guide->marker_at(goal.place));
    }
    constexpr size_t MOST_UNSURE = 5;
    const bool same_map = m_last_goal && m_last_goal->map_number == goal.map_number;
    const bool other = !m_last_goal || (same_map
        ? distance(m_last_goal->place, goal.place) > SAME_PLACE
        : m_talked_at_goal && m_unsure_goals < MOST_UNSURE
    );
    if (other){
        m_unsure_goals = same_map ? 0 : m_unsure_goals + 1;
    }
    m_last_goal = goal;
    m_talked_at_goal = false;
    if (!other){
        return;
    }
    m_progress.goals++;
    m_goal_since = backend.observe().when;
    m_recoveries = 0;
    m_guidance_tries = 0;
    m_walks_without_marker = 0;
    m_royale_nights = 0;
    m_royale_nights_without_battle = 0;
    changed();
}

void StoryPilot::now_at(PlzaBackend& backend, const PlanPart* part){
    if (part == m_part){
        return;
    }
    m_part = part;
    m_on_way = false;
    m_part_tries = 0;
    m_part_falls = 0;
    m_part_talks = 0;
    m_part_menus = 0;
    m_part_lost = false;
    m_beating = false;
    m_portal_presses = 0;
    m_portal_place.reset();
    m_lists_in_vain = 0;
    m_arena_closed = 0;
    m_donut_failures = 0;
    if (part && part != m_talk_at_hotel){
        m_talk_at_hotel = nullptr;
    }
    if (part){
        backend.log(std::format("[Pilot] {}: {}.", m_guide->name_of(part->mission), part->name));
    }
}

bool StoryPilot::near_part(double metres) const{
    return m_part && m_part->place && m_walk.map().in_city() && distance(m_walk.map().player(), place_of(*m_part)) <= metres;
}

CityPoint StoryPilot::place_of(const PlanPart& part) const{
    return &part == m_part && m_portal_place ? *m_portal_place : *part.place;
}

bool StoryPilot::to_catch() const{
    return m_part && m_part->kind == PlanPart::Kind::CATCH && m_hooks.catch_pokemon;
}

void StoryPilot::part_happened(){
    if (m_guide && m_part && !to_catch() && !has_portal(*m_part) && m_part->kind != PlanPart::Kind::DONUTS){
        m_guide->happened(*m_part);
    }
}


std::optional<StoryFailure> StoryPilot::go_to_part(PlzaBackend& backend, const PlanPart& part){
    const PlanPart* const before = m_part;
    const size_t menus_before = m_part_menus;
    now_at(backend, &part);
    if (part.kind == PlanPart::Kind::DONUTS && m_talk_at_hotel != &part){
        return bring_donuts(backend, part);
    }
    //  Nobody can fly to Ansha from behind a door.
    const PlanPart* const arena = part.kind == PlanPart::Kind::ARENA ? &part : m_guide->arena_behind(part);
    if (arena && prepare_for_arena(backend, *arena)){
        return std::nullopt;
    }
    const CityPoint place = place_of(part);
    const bool door = part.wild && part.marker;
    const bool talk = !(part.kind == PlanPart::Kind::BEAT || (to_catch() && part.wild && !door));
    const std::optional<WalkOutcome> between = part.ways.empty() ? m_ways.leave_lane(backend, place) : std::nullopt;
    const WalkOutcome outcome =
        between ? *between :
        part.ways.empty() ? m_walk.walk_to(backend, place, talk, part.kind == PlanPart::Kind::ARENA ? PORTAL_REACH : 0) :
        m_ways.walk(backend, part.ways[m_part_tries % part.ways.size()], place, talk);
    if (m_walk.saw_map()){
        m_room.start_over();
    }
    m_screen.reset();
    m_on_way = false;
    if (const StoryFailure* failure = std::get_if<StoryFailure>(&outcome)){
        if (to_catch() && !part.wild && !m_without_marker && failure->code == "nothing_at_mission"){
            return catch_here(backend);     //  Its prompt may not show.
        }
        //  The place of a portal in the plan may be off, and from afar both can
        //  lie in the same direction. From there the marker shows where it is.
        constexpr double ELSEWHERE = 12;
        const std::optional<CityPoint>& seen = m_walk.seen().place();
        const bool in_vain = failure->code == "nothing_at_mission" || failure->code == "no_way_to_mission";
        if (part.kind == PlanPart::Kind::ARENA && part.ways.empty() && in_vain && seen && distance(*seen, place) > ELSEWHERE){
            backend.log("[Pilot] The marker stands somewhere else: on to it.");
            return std::nullopt;
        }
        return part_failed(backend, part, *failure);
    }

    constexpr size_t MOST_TALKS = 4;
    constexpr double STARTS_THERE = 8;
    const WalkEnd end = std::get<WalkEnd>(outcome);
    m_on_way = !part.ways.empty() && (end == WalkEnd::BATTLE || (end == WalkEnd::BUSY && !near_part(STARTS_THERE)));
    switch (end){
    case WalkEnd::TALKED:
        m_talked_at_goal = true;
        m_part_menus = 0;
        m_progress.talks++;
        m_after_talk = true;
        m_portal_presses = part.kind == PlanPart::Kind::ARENA ? PRESSES_AT_PORTAL : 0;
        changed();
        if (++m_part_talks > MOST_TALKS){
            m_part_talks = 0;
            if (to_catch() && !part.wild && !m_without_marker){
                return StoryFailure{.code = "battle_not_begun", .detail = "the talks do not begin the battle"};
            }
            if (part.kind == PlanPart::Kind::ARENA){
                constexpr size_t MOST_TIMES_CLOSED = 2;
                m_donuts_for = nullptr;
                if (tries_at(part).donut_missing){
                    return DONUT_MISSING;
                }
                if (++m_arena_closed <= MOST_TIMES_CLOSED){
                    backend.log("[Pilot] The portal stays closed: once more.");
                    return std::nullopt;
                }
                m_arena_closed = 0;
                m_special_in_bag.clear();
            }
            return part_failed(backend, part, StoryFailure{
                .code = "nothing_at_mission", .detail = "the talks at the mission do not bring the story on"
            });
        }
        part_happened();
        return std::nullopt;
    case WalkEnd::ARRIVED:
        if (part.kind == PlanPart::Kind::CATCH){
            return catch_here(backend);
        }
        m_beating = begin_battle(backend);
        return m_beating ? std::nullopt : part_failed(backend, part, StoryFailure{
            .code = "nothing_at_mission", .detail = "no wild Pokemon to attack there"
        });
    case WalkEnd::BUSY:
        if (near_part(STARTS_THERE)){
            part_happened();    //  A film begins where the player walks.
        }
        return std::nullopt;
    case WalkEnd::NO_MAP:
        //  A door counts as the talk of the part before: that one goes on inside.
        if (before && before != &part){
            m_part = before;
            m_part_menus = menus_before;
        }
        return walk_inside(backend);
    case WalkEnd::BATTLE:
    case WalkEnd::NO_MARKER:
    case WalkEnd::KNOWN_WAY:
    case WalkEnd::NOWHERE:
    case WalkEnd::TIME_OVER:
        break;
    }
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::part_failed(PlzaBackend& backend, const PlanPart& part, StoryFailure failure){
    if (failure.code == Pokemon::GAME_NOT_RUNNING){
        return failure;
    }
    constexpr size_t MOST_FALLS = 3;
    if (failure.code == "fell_off" && ++m_part_falls <= MOST_FALLS){
        backend.log("[Pilot] Fell off the roof: the way again.");
        return std::nullopt;
    }
    m_part_falls = 0;
    m_part_tries++;
    if (failure.code == "place_unknown"){
        return recover(backend, std::move(failure));
    }
    if (part.marker && m_without_marker){
        if (!m_maybe_past && m_guide->go_back_from(part)){
            backend.log(std::format("[Pilot] {}. Something before it in the plan may be missing.", failure));
            m_left_out.clear();
        }else{
            m_maybe_past = true;
            backend.log(std::format("[Pilot] {}. The story may be past it: on to the next part.", failure));
            m_guide->done(part);
            m_passed_over = true;
        }
        m_part = nullptr;
        m_walk.new_goal();
        return std::nullopt;
    }
    if (part.marker){
        return try_another_part(backend, failure) ? std::nullopt : recover(backend, std::move(failure));
    }
    const size_t most_tries = std::max<size_t>(part.ways.size(), 2);
    if (m_part_tries < most_tries){
        backend.log(std::format("[Pilot] {}. Once more.", failure));
        m_walk.new_goal();
        stroll(backend);
        return std::nullopt;
    }
    backend.log(std::format("[Pilot] {}. On without \"{}\".", failure, part.name));
    m_left_out += (m_left_out.empty() ? "" : "; ") + (part.by_hand.empty() ? part.name : part.by_hand);
    m_guide->skip(part);
    m_part = nullptr;
    m_walk.new_goal();
    return std::nullopt;
}


bool StoryPilot::try_another_part(PlzaBackend& backend, const StoryFailure& failure){
    if (!m_guide || !m_part){
        return false;
    }
    if (m_guide->try_another(*m_part)){
        backend.log(std::format("[Pilot] {}. The story may be at another mission with this place.", failure));
        m_part = nullptr;
        m_walk.new_goal();
        return true;
    }
    const bool nothing = failure.code == "nothing_at_mission";
    if (nothing && m_guide->mission_was_done(*m_part)){
        backend.log(std::format("[Pilot] Nothing happens there: {} may be done already.", m_guide->name_of(m_part->mission)));
        m_part = nullptr;
        m_walk.new_goal();
        changed();  //  The next start begins at the mission after it.
        return true;
    }
    if (nothing && m_guide->go_on_from(*m_part)){
        backend.log("[Pilot] Nothing happens there: the story may be past it, at the next part.");
        m_part = nullptr;
        return true;
    }
    if ((nothing || failure.code == "lift_not_working") && m_guide->go_back_from(*m_part)){
        backend.log("[Pilot] Nothing happens there: something before it in the plan may be missing.");
        m_left_out.clear();
        return true;
    }
    return false;
}


bool StoryPilot::look_for_roofs(PlzaBackend& backend){
    constexpr size_t MOST = 3;
    constexpr double SAME_GOAL = 12;
    if (!m_city || !m_walk.map().in_city() || !m_walk.goal().exact()){
        return false;
    }
    const CityPoint goal = *m_walk.goal().place();
    if (m_roofs && distance(m_roofs->goal, goal) <= SAME_GOAL){
        return false;
    }
    m_roofs = RoofSearch{.goal = goal, .ways = ways_over_roofs(*m_city, goal, MOST)};
    if (m_roofs->ways.empty()){
        return false;
    }
    backend.log("[Pilot] The mission may be up on the roof: up a ladder near it.");
    return true;
}

std::optional<WalkOutcome> StoryPilot::try_roofs(PlzaBackend& backend){
    if (!m_roofs || m_roofs->next >= m_roofs->ways.size()){
        return std::nullopt;
    }
    WalkOutcome outcome = m_ways.walk(backend, m_roofs->ways[m_roofs->next], m_roofs->goal, /*talk=*/true);
    if (std::holds_alternative<StoryFailure>(outcome)){
        backend.log(std::format("[Pilot] {}.", std::get<StoryFailure>(outcome)));
        m_roofs->next++;
        if (std::get<StoryFailure>(outcome).code != Pokemon::GAME_NOT_RUNNING){
            m_walk.new_goal();
            return WalkEnd::BUSY;
        }
    }else if (std::get<WalkEnd>(outcome) == WalkEnd::TALKED){
        m_roofs->next = m_roofs->ways.size();
    }
    return outcome;
}


void StoryPilot::start_training(PlzaBackend& backend){
    const PlanMission* const mission = m_guide ? m_guide->mission() : nullptr;
    if (!mission || mission->level == 0 || m_trainings >= MOST_TRAININGS){
        return;
    }
    const LumioseMap::WildZone* best = nullptr;
    for (const LumioseMap::WildZone& zone : m_city->wild_zones()){
        if (zone.highest_level <= mission->level && (!best || zone.highest_level > best->highest_level)){
            best = &zone;
        }
    }
    if (!best){
        return;
    }
    m_trainings++;
    m_training = Training{.zone = best};
    m_walk.new_goal();
    backend.log(std::format(
        "[Pilot] {} losses: the team trains in Wild Zone {} first (levels {} to {}).",
        m_losses_here, best->number, best->lowest_level, best->highest_level
    ));
}

std::optional<StoryFailure> StoryPilot::train(PlzaBackend& backend, const ScreenObservation& look){
    constexpr Milliseconds TRAIN_FOR = 20min;
    constexpr Milliseconds ROAM_FOR = 8s;
    constexpr size_t MOST_WALKS = 6;
    constexpr size_t ATTACKS = 4;
    m_screen.reset();
    m_goal_since = look.when;
    if (m_training->since && look.when - *m_training->since > TRAIN_FOR){
        backend.log("[Pilot] Trained enough: on with the story.");
        m_training.reset();
        m_needs_healing = true;
        m_walk.new_goal();
        return std::nullopt;
    }
    WalkOutcome outcome = m_walk.roam(backend, MinimapGround::ZONE, ROAM_FOR);
    if (const WalkEnd* const end = std::get_if<WalkEnd>(&outcome)){
        if (*end == WalkEnd::TIME_OVER){
            m_training->since = m_training->since.value_or(look.when);
            for (size_t c = 0; c < ATTACKS && m_hooks.attack(); c++){}
            return std::nullopt;
        }
        if (*end == WalkEnd::NO_MAP){
            return walk_inside(backend);
        }
        if (*end != WalkEnd::NOWHERE){
            return std::nullopt;
        }
        outcome = ++m_training->walks > MOST_WALKS
            ? WalkOutcome(StoryFailure{.code = "no_way_to_mission", .detail = "no way into the wild zone"})
            : m_walk.walk_to(backend, m_training->zone->middle, /*talk=*/false);
    }
    if (const StoryFailure* const failure = std::get_if<StoryFailure>(&outcome)){
        if (failure->code == Pokemon::GAME_NOT_RUNNING){
            return *failure;
        }
        backend.log(std::format("[Pilot] {}. On without training.", *failure));
        m_training.reset();
        m_walk.new_goal();
    }
    return std::nullopt;
}


std::optional<StoryFailure> StoryPilot::walk_inside(PlzaBackend& backend){
    if (const PlanPart* const next = m_guide && m_part ? m_guide->next_there(*m_part) : nullptr){
        now_at(backend, next);  //  It goes on in the same building.
    }
    const WalkOutcome inside = m_room.walk(backend);
    if (const StoryFailure* failure = std::get_if<StoryFailure>(&inside)){
        if (failure->code == Pokemon::GAME_NOT_RUNNING){
            return *failure;
        }
        if (to_catch() && m_part->wild){
            return catch_here(backend);     //  It does not attack by itself.
        }
        if (const PlanPart* const before = m_guide && m_part ? m_guide->go_back_to_catch(*m_part) : nullptr){
            backend.log(std::format("[Pilot] {}. The one to catch there may still be around.", *failure));
            m_left_out.clear();
            now_at(backend, before);
            return std::nullopt;
        }
        //  After a start the story may be past this talk with Ansha.
        constexpr size_t MOST_TRIES = 2;
        const bool at_ansha = m_hooks.portals.make_donuts && m_part &&
            (m_part->kind == PlanPart::Kind::DONUTS || !m_part->after.empty());
        if (at_ansha && ++m_part_tries >= MOST_TRIES &&
            try_another_part(backend, StoryFailure{.code = "nothing_at_mission", .detail = failure->detail})
        ){
            return std::nullopt;
        }
        //  Another donut in the bag may still open the portal in there.
        const bool donut_missing = m_part && m_part->kind == PlanPart::Kind::ARENA && tries_at(*m_part).donut_missing;
        std::optional<StoryFailure> end = recover(backend, *failure);
        return end && donut_missing ? DONUT_MISSING : end;
    }
    if (std::get<WalkEnd>(inside) == WalkEnd::TALKED){
        const bool arena = m_part && m_part->kind == PlanPart::Kind::ARENA;
        //  Without a new donut only those in the bag are left to try.
        constexpr size_t MOST_LISTS = 10;
        constexpr size_t MOST_TALKS = 20;
        if (arena && tries_at(*m_part).donut_missing && (m_lists_in_vain >= MOST_LISTS || ++m_part_talks > MOST_TALKS)){
            return DONUT_MISSING;
        }
        m_portal_presses = arena ? PRESSES_AT_PORTAL : 0;
        m_talked_at_goal = true;
        m_progress.talks++;
        changed();
    }
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::walk_on(PlzaBackend& backend, const ScreenObservation& look){
    m_after_battle = false;
    m_after_talk = false;
    m_at_nurse = false;
    m_portal_presses = 0;
    m_menus.something_happened();
    //  Longer after a flight without a nurse: every flight undoes the walk to
    //  the mission.
    constexpr Milliseconds HEAL_AGAIN[] = {5min, 15min, 45min};
    const Milliseconds heal_again = HEAL_AGAIN[std::min(m_heals_in_vain, std::size(HEAL_AGAIN) - 1)];
    if (m_needs_healing && m_hooks.fly_to_center && (!m_last_heal || look.when - *m_last_heal > heal_again)){
        m_last_heal = look.when;
        heal(backend);
        return std::nullopt;
    }
    if (m_training){
        return train(backend, look);
    }
    if (m_royale){
        return royale(backend, look);
    }
    if (m_guide){
        if (const PlanPart* const part = m_guide->on_its_own()){
            return part->kind == PlanPart::Kind::SURVEY ? survey(backend, look, *part) : go_to_part(backend, *part);
        }
        m_walk.expect_goals(m_guide->likely_places());
        //  On with the way from where the player is, unless the story went on.
        //  Straight to the marker would be off the roof.
        if (m_on_way && m_part && m_walk.mission_is_at(backend, place_of(*m_part))){
            return go_to_part(backend, *m_part);
        }
        m_on_way = false;
    }

    const std::optional<CityPoint> goal = m_walk.goal().place();
    const std::optional<WalkOutcome> between = m_guide && goal ? m_ways.leave_lane(backend, *goal) : std::nullopt;
    const std::optional<WalkOutcome> over_roofs = between ? between : try_roofs(backend);
    const WalkOutcome outcome = over_roofs ? *over_roofs : m_walk.walk(backend);
    if (m_walk.saw_map()){
        m_room.start_over();
    }
    if (!over_roofs){
        note_goal(backend);
    }
    m_screen.reset();

    if (const StoryFailure* failure = std::get_if<StoryFailure>(&outcome)){
        if (failure->code == Pokemon::GAME_NOT_RUNNING){
            return *failure;
        }
        if (failure->code == "nothing_at_mission" && try_another_part(backend, *failure)){
            return std::nullopt;
        }
        if ((failure->code == "nothing_at_mission" || failure->code == "no_way_to_mission") && look_for_roofs(backend)){
            return std::nullopt;
        }
        return recover(backend, *failure);
    }
    switch (std::get<WalkEnd>(outcome)){
    case WalkEnd::TALKED:
        m_talked_at_goal = true;
        m_part_menus = 0;
        m_progress.talks++;
        part_happened();
        changed();
        return std::nullopt;
    case WalkEnd::BUSY:
    case WalkEnd::BATTLE:
    case WalkEnd::NOWHERE:
    case WalkEnd::TIME_OVER:
    case WalkEnd::ARRIVED:
        return std::nullopt;
    case WalkEnd::KNOWN_WAY:
        if (m_ways.closed_in(*m_walk.goal().place())){
            return std::nullopt;
        }
        m_maybe_past = false;
        if (const PlanPart* const part = m_guide->marker_at(*m_walk.goal().place())){
            if (part->kind == PlanPart::Kind::ARENA || m_guide->arena_behind(*part)){
                now_at(backend, part);
                m_portal_place = m_walk.goal().place();
            }
            return go_to_part(backend, *part);
        }
        return std::nullopt;
    case WalkEnd::NO_MARKER:
        return look_for_mission(backend, look);
    case WalkEnd::NO_MAP:
        return walk_inside(backend);
    }
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::look_for_mission(PlzaBackend& backend, const ScreenObservation& look){
    if (m_guide && m_guide->over()){
        return m_all_complete
            ? StoryFailure{.code = "story_done", .detail = "the last mission of the story is done", .repeats = true}
            : StoryFailure{
                .code = "no_mission_left",
                .detail = "no part of the story is left, but the game did not say that its last mission is complete",
                .repeats = true,
            };
    }
    //  Only a guess while the mission is not known: the map may bring the marker.
    if (m_guide && (m_guide->mission_number() != 0 || !m_hooks.turn_on_guidance || m_guidance_tries > 0)){
        m_guide->no_marker();
    }
    const PlanPart* const next = m_guide ? m_guide->next() : nullptr;
    const size_t TRIES = next ? 2 : 3;
    Guidance guidance = Guidance::UNKNOWN;
    if (m_hooks.turn_on_guidance){
        m_guidance_tries++;
        backend.log("[Pilot] No mission on the minimap: looking for it on the map.");
        guidance = m_hooks.turn_on_guidance();
        m_screen.reset();
        if (m_guidance_tries < TRIES){
            return std::nullopt;
        }
    }
    m_guidance_tries = 0;
    constexpr size_t MORE_WALKS = 6;
    const PlanMission* const mission = m_guide ? m_guide->mission() : nullptr;
    const size_t MOST_WALKS = MORE_WALKS + (mission ? mission->end - mission->begin : 0);
    if (next && next->place && m_walk.map().in_city() && m_walks_without_marker < MOST_WALKS){
        m_walks_without_marker++;
        m_goal_since = look.when;   //  Each is a new place, or one that failed once.
        backend.log("[Pilot] Still no mission on the minimap: to the next place of the plan.");
        m_without_marker = true;
        std::optional<StoryFailure> failure = go_to_part(backend, *next);
        m_without_marker = false;
        return failure;
    }
    const bool waits_for_points = next && next->kind == PlanPart::Kind::POINTS;
    //  Without the number of the mission the plan does not tell that, but then
    //  no marker since the last mission does.
    const bool may_wait = next ? waits_for_points && !m_passed_over : !m_saw_marker;
    if (m_load_first && !may_wait && guidance != Guidance::NO_MISSION){
        return StoryFailure{.code = "no_mission_marker", .detail = "the minimap shows no mission to go to"};
    }
    if (m_hooks.fly_to_battle_zone && !m_royale_in_vain){
        //  50,000 points for the highest rank, a few thousand a battle. After
        //  the story it is in vain, but the mission list does not tell for sure.
        start_royale(backend, /*until_marker=*/true, /*most_nights=*/guidance == Guidance::NO_MISSION ? 2 : MOST_NIGHTS);
        return std::nullopt;
    }
    if (waits_for_points){
        if (!m_royale_in_vain){
            return StoryFailure{
                .code = "no_mission_marker",
                .detail = m_guide->name_of(next->mission) + " waits for ticket points of the Z-A Royale, and the option for it is off",
                .repeats = true,
            };
        }
        backend.log("[Pilot] No points to win, or they are enough: on to the next part.");
        m_guide->done(*next);
        return std::nullopt;
    }
    //  The missions of the expansion may be in a part of the list that was not seen.
    if (guidance == Guidance::NO_MISSION && !m_hooks.portals.make_donuts){
        return StoryFailure{
            .code = "no_mission_left",
            .detail = "the mission list has no main mission to go on with",
            .repeats = true,
        };
    }
    return recover(backend, StoryFailure{
        .code = "no_mission_marker",
        .detail = "the minimap shows no mission to go to: the story waits for something else",
        .repeats = true,
    });
}


void StoryPilot::start_royale(PlzaBackend& backend, bool until_marker, size_t most_nights){
    backend.log(until_marker
        ? "[Pilot] Still no mission on the minimap: the story may wait for points of the Z-A Royale."
        : "[Pilot] Nothing works here: the story may wait for points of the Z-A Royale. A night of it."
    );
    m_royale = Royale{.until_marker = until_marker, .most_nights = most_nights};
}

std::optional<StoryFailure> StoryPilot::royale(PlzaBackend& backend, const ScreenObservation& look){
    constexpr size_t MOST_NIGHTS_WITHOUT_BATTLE = 2;
    constexpr size_t MOST_FLIGHTS = 3;
    constexpr size_t LOOKS_WITH_MISSION = 3;
    //  A day is 16 minutes. In some parts of the story it does not end.
    constexpr Milliseconds DAY_LIMIT = 25min;

    m_screen.reset();
    const std::optional<MinimapView> view = m_hooks.minimap(look);
    if (!view){
        backend.wait(POLL);
        const WalkOutcome inside = look.when - m_goal_since > 1min ? m_room.walk(backend) : WalkOutcome(WalkEnd::BUSY);
        if (const StoryFailure* failure = std::get_if<StoryFailure>(&inside)){
            if (failure->code == Pokemon::GAME_NOT_RUNNING){
                return *failure;
            }
            m_royale.reset();
            return recover(backend, *failure);
        }
        return std::nullopt;
    }
    m_room.start_over();
    m_royale->looks_with_mission = view->mission ? m_royale->looks_with_mission + 1 : 0;
    if (m_royale->until_marker && view->mission){
        if (m_royale->looks_with_mission < LOOKS_WITH_MISSION){
            backend.wait(POLL);
            return std::nullopt;
        }
        backend.log("[Pilot] The minimap shows the mission again: on with the story.");
        m_royale.reset();
        m_walk.new_goal();
        return std::nullopt;
    }

    if (!view->night){
        if (m_royale->night){
            m_royale->night = false;
            m_royale->flights = 0;
            m_royale_nights++;
            const size_t battles = m_progress.royale_battles - m_royale->battles_at_dusk;
            m_royale_nights_without_battle = battles > 0 ? 0 : m_royale_nights_without_battle + 1;
            backend.log(std::format("[Pilot] Dawn: {} battles this night.", battles));
            if (!m_royale->until_marker){
                m_royale.reset();
                return std::nullopt;
            }
        }
        if (m_royale_nights_without_battle >= MOST_NIGHTS_WITHOUT_BATTLE || m_royale_nights >= m_royale->most_nights){
            m_royale.reset();
            m_royale_in_vain = true;
            return std::nullopt;
        }
        m_royale->day_since = m_royale->day_since.value_or(look.when);
        if (look.when - *m_royale->day_since > DAY_LIMIT){
            backend.log("[Pilot] The night does not come: the story does not let the time pass here.");
            m_royale.reset();
            m_royale_in_vain = true;
            return std::nullopt;
        }
        if (m_dusk_wait_logged != m_royale_nights){
            m_dusk_wait_logged = m_royale_nights;
            backend.log("[Pilot] It is day: waiting for the night, at most 16 minutes.");
        }
        //  L puts the camera behind the player: a press now and then, or the
        //  Switch dims the picture.
        backend.press(BUTTON_L, PRESS_HOLD, PRESS_RELEASE);
        backend.wait(5s);
        m_goal_since = look.when;
        return std::nullopt;
    }

    if (!m_royale->night){
        m_royale->night = true;
        m_royale->day_since.reset();
        m_royale->battles_at_dusk = m_progress.royale_battles;
        backend.log("[Pilot] It is night: to a Battle Zone.");
    }
    const WalkOutcome outcome = m_walk.roam(backend, MinimapGround::BATTLE, /*limit=*/1min);
    if (const StoryFailure* failure = std::get_if<StoryFailure>(&outcome)){
        return *failure;
    }
    if (std::get<WalkEnd>(outcome) != WalkEnd::NOWHERE){
        return std::nullopt;
    }
    if (m_royale->flights < MOST_FLIGHTS){
        m_royale->flights++;
        if (m_hooks.fly_to_battle_zone()){
            m_ways.flew();
            return std::nullopt;
        }
    }
    backend.press(BUTTON_L, PRESS_HOLD, PRESS_RELEASE);
    backend.wait(5s);
    return std::nullopt;
}


void StoryPilot::stroll(PlzaBackend& backend){
    const double degrees = std::fmod((double)m_strolls++ * 137.5, 360);
    backend.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
    for (size_t c = 0; c < 6; c++){
        backend.stick(c == 0 ? degrees : 0, /*duration=*/800ms, /*release=*/0ms, StoryPace::RUN);
        if (c == 0){
            //  The camera behind the player: straight on is this way from now on.
            backend.press(BUTTON_L, /*hold=*/100ms, /*release=*/300ms);
        }
        const ScreenObservation look = backend.observe();
        if (SCENE_BUSY.matches(look) || look.events.has(ScreenEvent::BATTLE_STARTED) || look.events.has(ScreenEvent::CHOICE_BOX)){
            break;
        }
    }
}

std::optional<StoryFailure> StoryPilot::recover(PlzaBackend& backend, StoryFailure failure){
    m_recoveries++;
    m_recoveries_here++;
    m_talked_at_goal = false;
    m_progress.recoveries++;
    changed();
    if (m_recoveries > MOST_RECOVERIES || m_recoveries_here > MOST_RECOVERIES_HERE){
        return failure;
    }
    //  No flight leaves from inside a building.
    const size_t before_load = failure.code == "lost_inside" ? 1 : 2;
    if (m_load_first && m_recoveries > before_load){
        failure.repeats = false;
        return failure;
    }
    if (m_recoveries == MOST_RECOVERIES && m_hooks.fly_to_battle_zone && !m_royale_in_vain){
        m_walk.new_goal();
        m_room.start_over();
        start_royale(backend, /*until_marker=*/false, MOST_NIGHTS);
        return std::nullopt;
    }
    backend.log(std::format("[Pilot] {}. Try {} of {} from another side.", failure, m_recoveries, MOST_RECOVERIES));
    m_walk.new_goal();
    m_room.start_over();
    if (m_recoveries % 2 == 0 && m_hooks.fly_to_center && m_hooks.fly_to_center(/*another=*/true)){
        m_ways.flew();
        return std::nullopt;
    }
    stroll(backend);
    return std::nullopt;
}

void StoryPilot::heal(PlzaBackend& backend){
    backend.log("[Pilot] The team is hurt: to a Pokemon Center.");
    const bool another = m_heals_in_vain % 2 == 1;
    m_heals_in_vain++;
    if (!m_hooks.fly_to_center(another)){
        backend.log("[Pilot] No flight to a Pokemon Center from here: on without.");
        return;
    }
    m_ways.flew();
    //  The player lands in front of the counter. Around it for its prompt.
    constexpr double AROUND[] = {0, 0, 90, 180, 180, 270, 270, 0, 0, 0, 90, 90, 90, 180, 180, 180, 180};
    m_nurse_answers = 0;
    for (double degrees : AROUND){
        const ScreenObservation look = backend.observe();
        if (look.events.has(ScreenEvent::INTERACT_PROMPT)){
            press_through_prompt(backend);
            m_at_nurse = true;
            m_needs_healing = false;
            m_heals_in_vain = 0;
            m_progress.heals++;
            m_screen.reset();
            changed();
            return;
        }
        if (SCENE_BUSY.matches(look) || look.events.has(ScreenEvent::BATTLE_STARTED)){
            return;
        }
        backend.stick(degrees, /*duration=*/600ms, /*release=*/200ms, StoryPace::WALK);
    }
    backend.log("[Pilot] No nurse found: on without.");
}


std::optional<StoryFailure> StoryPilot::unknown_screen(PlzaBackend& backend, const ScreenObservation& look){
    const auto here = look.when - m_since;
    if (here > 5min){
        return StoryFailure{.code = "unknown_screen", .detail = "5 minutes of a screen that cannot be read"};
    }
    if (here < 4s || look.when - m_last_press < 2s){
        backend.wait(POLL);
        return std::nullopt;
    }
    m_last_press = look.when;
    if (m_portal_presses > 0){
        //  A donut of the list, and yes. It may not be good enough: then the next
        //  ones. When that does nothing either it is another screen.
        size_t downs = m_portal_presses % PRESSES_PER_DONUT == 0;
        if (m_portal_presses == PRESSES_AT_PORTAL){
            downs = m_lists_in_vain++;
        }
        for (size_t c = 0; c < downs; c++){
            backend.press(BUTTON_DOWN, PRESS_HOLD, PRESS_RELEASE);
        }
        backend.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
        m_portal_presses--;
        return std::nullopt;
    }
    //  B first: in a shop A buys. A for "You obtained ...!" and a page that
    //  only A turns, a long + for a film.
    constexpr Button PRESSES[] = {BUTTON_B, BUTTON_B, BUTTON_A, BUTTON_B, BUTTON_A, BUTTON_PLUS};
    const Button press = PRESSES[m_unknown_presses++ % std::size(PRESSES)];
    backend.press(press, press == BUTTON_PLUS ? CUTSCENE_SKIP_HOLD : PRESS_HOLD, PRESS_RELEASE);
    if (press == BUTTON_PLUS){
        m_menus.went_on();
    }
    return std::nullopt;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
