/*  PokemonLZA - Story pilot
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <cmath>
#include <format>
#include <utility>
#include <variant>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryScenes.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryWalks.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStorySceneMachine.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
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
//  In one mission, however many goals it has.
constexpr size_t MOST_RECOVERIES_HERE = 25;
//  A Rogue Mega Pokemon keeps its damage from one try to the next, so some
//  losses are a part of it.
constexpr size_t MOST_LOSSES = 15;
//  Of the Z-A Royale, without a new goal of the mission.
constexpr size_t MOST_NIGHTS = 10;

} // namespace


StoryPilot::StoryPilot(PilotHooks hooks)
    : m_hooks(std::move(hooks))
    , m_walk(m_hooks.minimap)
    , m_room(m_hooks.minimap, m_hooks.marker)
    , m_battle(/*hits=*/2, /*window=*/2s, /*off_after=*/1s)
{}

void StoryPilot::changed(){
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
            return std::move(*failure);
        }
        const size_t missions = m_progress.missions;
        if (std::optional<StoryFailure> failure = step(backend, look, screen)){
            return std::move(*failure);
        }
        if (missions != m_progress.missions){
            m_mission_since = look.when;
            m_goal_since = look.when;
        }
    }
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
    switch (screen){
    case Screen::HOME:
        return Pokemon::game_not_running_failure();
    case Screen::BATTLE:
        return fight(backend);
    case Screen::FADE:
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
    case Screen::FREE:
        if (look.when - m_since < FREE_FOR){
            backend.wait(POLL);
            return std::nullopt;
        }
        return walk_on(backend, look);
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
        m_recoveries = 0;
        m_losses_here = 0;
        m_recoveries_here = 0;
        m_unsure_goals = 0;
        m_guidance_tries = 0;
        m_royale_in_vain = false;
        m_royale_nights = 0;
        m_royale_nights_without_battle = 0;
        m_heals_in_vain = 0;
        m_menus.clear();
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
    //  A yes to the nurse, as often as it takes.
    const int row = m_at_nurse ? 0 : m_menus.choose(menu, look.when, m_after_battle);
    //  Straight after a battle: to try it again. The player fainted then, which
    //  the HP of the Pokemon does not tell.
    const bool lost = m_after_battle && !std::exchange(m_loss_counted, true);
    m_after_battle = false;
    backend.log(std::format(
        "[Pilot] A menu of {}: {}.",
        menu.rows > 0 ? std::to_string(menu.rows) : "? rows",
        row == MenuMemory::LEAVE ? "B" : std::format("row {}", row + 1)
    ));
    if (row == MenuMemory::LEAVE){
        backend.press(BUTTON_B, PRESS_HOLD, PRESS_RELEASE);
    }else if (menu.rows == 0 || choose_row(backend, row)){
        //  The first row is highlighted when a menu opens.
        backend.press(BUTTON_A, PRESS_HOLD, PRESS_RELEASE);
    }
    backend.wait(400ms);
    //  A second menu in the same place is another one.
    m_screen.reset();
    changed();
    return lost ? count_loss() : std::nullopt;
}

std::optional<StoryFailure> StoryPilot::count_loss(){
    if (m_royale || ++m_losses_here < MOST_LOSSES){
        return std::nullopt;
    }
    return StoryFailure{
        .code = "battle_lost",
        .detail = std::format("{} battles lost in this mission", m_losses_here),
        .repeats = true,
    };
}


std::optional<StoryFailure> StoryPilot::fight(PlzaBackend& backend){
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
    if ((hp && *hp < 0.35) || sent_out >= 2){
        m_needs_healing = true;
    }else if (hp && *hp > 0.7){
        m_needs_healing = false;    //  The story healed the team.
        m_heals_in_vain = 0;
    }
    backend.log(std::format("[Pilot] Battle over after {} attacks{}.", attacks, lost ? ": it looks lost" : ""));
    m_battle.reset();
    m_screen.reset();
    changed();
    return lost ? count_loss() : std::nullopt;
}


void StoryPilot::note_goal(PlzaBackend& backend){
    constexpr double SAME_PLACE = 12;
    //  Not while the place is a guess along the marker's direction: it moves.
    if (!m_walk.goal().exact()){
        return;
    }
    const Goal goal{*m_walk.goal().place(), m_walk.map_number()};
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
    m_royale_nights = 0;
    m_royale_nights_without_battle = 0;
    changed();
}

std::optional<StoryFailure> StoryPilot::walk_on(PlzaBackend& backend, const ScreenObservation& look){
    m_after_battle = false;
    m_at_nurse = false;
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
    if (m_royale){
        return royale(backend, look);
    }

    const WalkOutcome outcome = m_walk.walk(backend);
    if (m_walk.saw_map()){
        m_room.start_over();
    }
    note_goal(backend);
    m_screen.reset();

    if (const StoryFailure* failure = std::get_if<StoryFailure>(&outcome)){
        if (failure->code == Pokemon::GAME_NOT_RUNNING){
            return *failure;
        }
        return recover(backend, *failure);
    }
    switch (std::get<WalkEnd>(outcome)){
    case WalkEnd::TALKED:
        m_talked_at_goal = true;
        m_progress.talks++;
        changed();
        return std::nullopt;
    case WalkEnd::BUSY:
    case WalkEnd::BATTLE:
    case WalkEnd::NOWHERE:
    case WalkEnd::TIME_OVER:
        return std::nullopt;
    case WalkEnd::NO_MARKER:
        return look_for_mission(backend, look);
    case WalkEnd::NO_MAP:
        break;
    }

    const WalkOutcome inside = m_room.walk(backend);
    if (const StoryFailure* failure = std::get_if<StoryFailure>(&inside)){
        if (failure->code == Pokemon::GAME_NOT_RUNNING){
            return *failure;
        }
        return recover(backend, *failure);
    }
    if (std::get<WalkEnd>(inside) == WalkEnd::TALKED){
        m_talked_at_goal = true;
        m_progress.talks++;
        changed();
    }
    return std::nullopt;
}

std::optional<StoryFailure> StoryPilot::look_for_mission(PlzaBackend& backend, const ScreenObservation&){
    constexpr size_t TRIES = 3;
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
    if (m_hooks.fly_to_battle_zone && !m_royale_in_vain){
        //  50,000 points for the highest rank, a few thousand a battle. After
        //  the story it is in vain, but the mission list does not tell for sure.
        start_royale(backend, /*until_marker=*/true, /*most_nights=*/guidance == Guidance::NO_MISSION ? 2 : MOST_NIGHTS);
        return std::nullopt;
    }
    if (guidance == Guidance::NO_MISSION){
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
