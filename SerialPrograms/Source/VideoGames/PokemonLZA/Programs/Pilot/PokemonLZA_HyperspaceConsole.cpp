/*  PokemonLZA - Hyperspace on the console
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_MoveEffectivenessSymbol.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_DistortionReader.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MapDetector.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_TrackedMissionReader.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_ButtonDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogChoiceBox.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_SurveyReader.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenEvents.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_LockOnSweep.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_TrainerBattle.h"
#include "PokemonLZA_HyperspaceConsole.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


//
//  One picture
//

HyperspaceLook read_hyperspace_look(Logger& logger, const ImageViewRGB32& screen){
    PlzaScreenObserver observer;
    const ScreenEvents events = observer.read(screen);
    if (events.has(ScreenEvent::FADE_BLACK) || events.has(ScreenEvent::FADE_WHITE)){
        return {HyperspaceScreen::OTHER};
    }
    const bool dial = is_in_hyperspace(screen);
    const std::optional<int> calories = dial ? read_calories(screen) : std::nullopt;
    const auto with_clock = [&](HyperspaceScreen what, size_t rows = 0){
        return HyperspaceLook{.screen = what, .calories = calories, .rows = rows, .dial = dial};
    };
    if (events.has(ScreenEvent::CHOICE_BOX)){
        //  "Try again" has three rows, the question of a portal two.
        const std::optional<DialogChoiceRows> rows = read_dialog_choice_rows(screen);
        if (!rows){
            return with_clock(HyperspaceScreen::OPENING);
        }
        return with_clock(rows->count >= 3 ? HyperspaceScreen::TRY_AGAIN : HyperspaceScreen::DIALOG, rows->count);
    }
    if (events.has(ScreenEvent::DIALOG_BOX)){
        return with_clock(HyperspaceScreen::DIALOG);
    }
    if (dial || calories){
        return with_clock(HyperspaceScreen::HYPERSPACE);
    }
    if (map_header_shows(screen) || MapDetector().detect(screen)){
        return {HyperspaceScreen::MENU};
    }
    if (read_minimap(screen)){
        return {HyperspaceScreen::CITY};
    }
    if (read_survey(logger, screen)){
        return {HyperspaceScreen::HYPERSPACE};
    }
    const bool can_play = events.has(ScreenEvent::PLAYER_CAN_MOVE) || events.has(ScreenEvent::BATTLE_STARTED);
    return {can_play ? HyperspaceScreen::SOMEWHERE : HyperspaceScreen::OTHER};
}


namespace{

constexpr size_t VIEW_COLUMNS = 48;
constexpr size_t VIEW_ROWS = 27;

//  The dial, the panel, the party, and the player.
constexpr struct{
    double left;
    double top;
    double right;
    double bottom;
} NOT_THE_VIEW[] = {
    {0.00, 0.00, 0.18, 0.32},
    {0.58, 0.06, 1.00, 0.30},
    {0.00, 0.83, 0.34, 1.00},
    {0.41, 0.36, 0.59, 1.00},
};

} // namespace

std::vector<uint8_t> coarse_view(const ImageViewRGB32& screen){
    std::vector<uint8_t> view;
    if (screen.width() < VIEW_COLUMNS * 4 || screen.height() < VIEW_ROWS * 4){
        return view;
    }
    view.reserve(VIEW_COLUMNS * VIEW_ROWS);
    for (size_t row = 0; row < VIEW_ROWS; row++){
        for (size_t column = 0; column < VIEW_COLUMNS; column++){
            const double x = ((double)column + 0.5) / VIEW_COLUMNS;
            const double y = ((double)row + 0.5) / VIEW_ROWS;
            const bool hidden = std::any_of(std::begin(NOT_THE_VIEW), std::end(NOT_THE_VIEW), [&](const auto& box){
                return x >= box.left && x < box.right && y >= box.top && y < box.bottom;
            });
            if (hidden){
                continue;
            }
            size_t sum = 0;
            size_t pixels = 0;
            for (size_t py = row * screen.height() / VIEW_ROWS; py < (row + 1) * screen.height() / VIEW_ROWS; py += 4){
                for (size_t px = column * screen.width() / VIEW_COLUMNS; px < (column + 1) * screen.width() / VIEW_COLUMNS; px += 4){
                    const Color pixel(screen.pixel(px, py));
                    sum += (size_t)pixel.red() + 2 * (size_t)pixel.green() + pixel.blue();
                    pixels += 4;
                }
            }
            view.push_back((uint8_t)(sum / pixels));
        }
    }
    return view;
}

double changed_part(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after){
    constexpr int CHANGED = 6;
    if (before.empty() || before.size() != after.size()){
        return 1;
    }
    size_t changed = 0;
    for (size_t c = 0; c < before.size(); c++){
        changed += std::abs((int)before[c] - (int)after[c]) >= CHANGED;
    }
    return (double)changed / (double)before.size();
}


namespace{

//  Ends a run when the picture stands still.
class StandStillWatcher : public VisualInferenceCallback{
public:
    //  Not in the first moment: the player has to turn and start. And not after
    //  `until`: what comes then is no run.
    StandStillWatcher(WallClock from, WallClock until)
        : VisualInferenceCallback("StandStillWatcher")
        , m_from(from)
        , m_until(until)
    {}

    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        constexpr double STANDS_STILL = 0.12;
        constexpr Milliseconds FOR_SO_LONG = 500ms;
        if (timestamp < m_from || timestamp > m_until){
            return false;
        }
        std::vector<uint8_t> view = coarse_view(frame);
        if (m_view.empty() || changed_part(m_view, view) > STANDS_STILL){
            m_view = std::move(view);
            m_since = timestamp;
            return false;
        }
        return timestamp - m_since >= FOR_SO_LONG;
    }

private:
    const WallClock m_from;
    const WallClock m_until;
    std::vector<uint8_t> m_view;
    WallClock m_since;
};


class HyperspaceConsole{
public:
    HyperspaceConsole(
        ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
        BattleAIOption& battle_ai, const BallThrowOptions& ball
    )
        : m_env(env)
        , m_console(console)
        , m_context(context)
        , m_battle(battle_ai)
        , m_ball(ball)
    {
        m_battle.set_alternate_ties(true);
    }

    HyperspaceLook look(){
        m_context.wait_for_all_requests();
        const VideoSnapshot frame = m_console.video().snapshot();
        return frame ? read_hyperspace_look(m_console.logger(), *frame.frame) : HyperspaceLook();
    }
    void wait(Milliseconds duration){
        m_context.wait_for_all_requests();
        m_context.wait_for(duration);
    }
    void log(const std::string& line){
        m_console.log_info(line);
        m_console.overlay().add_log(line);
    }
    void press(Button button, Milliseconds release){
        pbf_press_button(m_context, button, 160ms, release);
        m_context.wait_for_all_requests();
    }

    std::optional<HyperspacePanel> panel();
    HyperspaceRun run(double degrees, Milliseconds duration, bool stop_at_prompt);
    void look_ahead(){
        press(BUTTON_L, 300ms);
    }
    bool look_around(){
        return lock_on_by_sweep(m_console, m_context, /*camera_x=*/0.5, /*rounds=*/4);
    }

    bool attack(){
        m_context.wait_for_all_requests();
        return m_battle.attempt_one_attack(m_env, m_console, m_context);
    }
    //  Round the opponent: standing still is hit by everything, and the orbs of a
    //  Rogue Mega Pokemon lie around it.
    void circle(size_t turn, Milliseconds duration);
    void throw_a_ball(){
        m_context.wait_for_all_requests();
        throw_ball(m_context, m_ball);
        m_context.wait_for_all_requests();
    }
    void strike(size_t move);
    void pick_up();
    void send_out();

    std::optional<HyperspaceSpot> spot();
    bool to_portal();
    bool leave();

    bool step_closer();
    void press_on();
    void send_next();
    void strike_around(size_t turn);

private:
    bool map_opens();
    //  Presses B until the party shows.
    void back_to_game();

    ProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    TrainerBattleState m_battle;
    const BallThrowOptions m_ball;
    size_t m_steps = 0;
    size_t m_sent_out = 0;
    bool m_past_prompt = false;
    size_t m_questions = 0;
    size_t m_calls_at_menu = 0;
};


std::optional<HyperspacePanel> HyperspaceConsole::panel(){
    m_context.wait_for_all_requests();
    const VideoSnapshot frame = m_console.video().snapshot();
    const std::optional<SurveyStatus> status = frame ? read_survey(m_console.logger(), *frame.frame) : std::nullopt;
    if (!status){
        return std::nullopt;
    }
    HyperspacePanel panel{
        .have = status->have, .need = status->need,
        .share = status->bar ? std::optional(status->share) : std::nullopt, .full = status->full,
        .tasks = {}, .rows = status->rows
    };
    for (const SurveyTask& task : status->tasks){
        panel.tasks.emplace_back(HyperspaceTask{
            .done = task.done, .need = task.need, .points = task.points, .row = task.row
        });
    }
    return panel;
}

HyperspaceRun HyperspaceConsole::run(double degrees, Milliseconds duration, bool stop_at_prompt){
    //  run_towards_gate_with_A_button()'s, above the hints of a battle.
    const ImageFloatBox PROMPT_BOX{0.3, 0.2, 0.4, 0.65};
    constexpr Milliseconds START = 300ms;
    //  The symbols of the moves take up to a second to show.
    constexpr Milliseconds LOOK_AHEAD = 700ms;
    const double radians = degrees * std::numbers::pi / 180;
    const JoystickPosition position{std::sin(radians), std::cos(radians)};

    m_context.wait_for_all_requests();
    const WallClock now = current_time();
    StandStillWatcher still(now + START, now + duration);
    MoveEffectivenessSymbolWatcher symbols(COLOR_RED, &m_console.overlay(), 100ms);
    ButtonWatcher prompt(COLOR_RED, ButtonType::ButtonA, PROMPT_BOX, &m_console.overlay(), 100ms);
    std::vector<PeriodicInferenceCallback> callbacks{still, symbols};
    if (stop_at_prompt){
        callbacks.emplace_back(prompt);
    }
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [&](ProControllerContext& context){
            //  Not together with ZL: B is a move then.
            ssf_press_button(context, BUTTON_B, 0ms, std::min<Milliseconds>(500ms, duration), 0ms);
            pbf_move_left_joystick(context, position, duration, 0ms);
            pbf_controller_state(context, BUTTON_ZL, DPAD_NONE, position, {0, 0}, LOOK_AHEAD);
        },
        callbacks
    );
    m_context.wait_for_all_requests();
    switch (ret){
    case 0:  return HyperspaceRun::STUCK;
    case 1:  return HyperspaceRun::TARGET;
    case 2:  return HyperspaceRun::PROMPT;
    default: return HyperspaceRun::DONE;
    }
}

void HyperspaceConsole::circle(size_t turn, Milliseconds duration){
    constexpr double STEPS_ASIDE[] = {80, 80, 280, 280, 100, 0, 260, 180};
    const double radians = STEPS_ASIDE[turn % std::size(STEPS_ASIDE)] * std::numbers::pi / 180;
    ssf_press_button(m_context, BUTTON_B, 0ms, std::min<Milliseconds>(500ms, duration), 0ms);
    pbf_move_left_joystick(m_context, {std::sin(radians), std::cos(radians)}, duration, 60ms);
    m_context.wait_for_all_requests();
}

void HyperspaceConsole::strike(size_t move){
    //  attack() waits for the symbols of moves, and an object has none.
    constexpr Button MOVES[] = {BUTTON_X, BUTTON_Y, BUTTON_A, BUTTON_B};
    m_context.wait_for_all_requests();
    ssf_press_button(m_context, BUTTON_ZL, 400ms, 860ms, 80ms);
    pbf_press_button(m_context, MOVES[move % std::size(MOVES)], 160ms, 900ms);
    m_context.wait_for_all_requests();
}

void HyperspaceConsole::pick_up(){
    constexpr Milliseconds LIMIT = 15s;
    constexpr size_t LOOKS_AT_THE_GAME = 2;
    press(BUTTON_A, 600ms);
    const WallClock end = current_time() + LIMIT;
    for (size_t free = 0; free < LOOKS_AT_THE_GAME && current_time() < end;){
        const VideoSnapshot frame = m_console.video().snapshot();
        const ScreenEvents events = frame ? PlzaScreenObserver().read(*frame.frame) : ScreenEvents();
        if (events.has(ScreenEvent::CHOICE_BOX)){
            //  Perhaps whether to leave.
            press(BUTTON_B, 400ms);
            free = 0;
        }else if (events.has(ScreenEvent::DIALOG_BOX)){
            press(BUTTON_A, 400ms);
            free = 0;
        }else{
            free += events.has(ScreenEvent::PLAYER_CAN_MOVE) || events.has(ScreenEvent::BATTLE_STARTED);
            wait(200ms);
        }
    }
}

void HyperspaceConsole::send_out(){
    constexpr size_t TRIES = 3;
    for (size_t c = 0; c < TRIES; c++){
        m_context.wait_for_all_requests();
        const VideoSnapshot frame = m_console.video().snapshot();
        OverworldPartySelectionDetector party;
        if (!frame || !party.detect(*frame.frame) || party.dpad_down_idx() != party.INVALID_PARTY_IDX){
            return;     //  In a battle, or somebody is out.
        }
        if (c > 0){
            pbf_press_dpad(m_context, DPAD_RIGHT, 160ms, 240ms);
        }
        pbf_press_dpad(m_context, DPAD_UP, 160ms, 1000ms);
    }
    m_context.wait_for_all_requests();
}

void HyperspaceConsole::back_to_game(){
    OverworldPartySelectionWatcher party(COLOR_WHITE, &m_console.overlay());
    m_context.wait_for_all_requests();
    (void)run_until<ProControllerContext>(
        m_console, m_context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_B, 6s);
        },
        {party}
    );
    m_context.wait_for_all_requests();
}

bool HyperspaceConsole::map_opens(){
    //  open_map() tries for half a minute, and with five stars that is half a
    //  donut.
    constexpr size_t TRIES = 2;
    constexpr Milliseconds OPENS_IN = 3s;
    for (size_t c = 0; c < TRIES; c++){
        press(BUTTON_PLUS, 80ms);
        MapWatcher map(COLOR_RED, &m_console.overlay());
        if (wait_until(m_console, m_context, OPENS_IN, {map}) == 0){
            return true;
        }
    }
    log("The map did not open.");
    back_to_game();
    return false;
}

std::optional<HyperspaceSpot> HyperspaceConsole::spot(){
    if (!map_opens()){
        return std::nullopt;
    }
    wait(300ms);
    const VideoSnapshot frame = m_console.video().snapshot();
    const std::optional<HyperspacePlace> place = frame ? read_hyperspace_place(*frame.frame) : std::nullopt;
    back_to_game();
    if (!place){
        return std::nullopt;
    }
    return HyperspaceSpot{.right = place->from_portal.right, .down = place->from_portal.down};
}

bool HyperspaceConsole::to_portal(){
    if (!map_opens()){
        return false;
    }
    try{
        //  The cursor starts on the portal.
        if (fly_from_map(m_console, m_context) == FastTravelState::SUCCESS){
            m_context.wait_for(200ms);
            return true;
        }
    }catch (OperationFailedException& e){
        log("No flight: " + e.message());
    }
    back_to_game();
    return false;
}

bool HyperspaceConsole::leave(){
    constexpr Milliseconds LIMIT = 30s;
    constexpr size_t LOOKS_AT_THE_CITY = 3;
    constexpr size_t LOOKS_AT_OPENING = 4;
    if (!to_portal()){
        return false;
    }
    ButtonWatcher prompt(COLOR_RED, ButtonType::ButtonA, {0.4, 0.1, 0.2, 0.8}, &m_console.overlay(), 100ms);
    if (wait_until(m_console, m_context, 5s, {prompt}) != 0){
        log("No button at the portal.");
        return false;
    }
    press(BUTTON_A, 800ms);
    const WallClock end = current_time() + LIMIT;
    size_t in_city = 0;
    size_t in_hyperspace = 0;
    size_t opening = 0;
    while (current_time() < end){
        const HyperspaceLook now = look();
        in_city = now.screen == HyperspaceScreen::CITY ? in_city + 1 : 0;
        if (in_city >= LOOKS_AT_THE_CITY){
            return true;
        }
        opening = now.screen == HyperspaceScreen::OPENING ? opening + 1 : 0;
        if (now.screen == HyperspaceScreen::DIALOG || opening > LOOKS_AT_OPENING){
            press(BUTTON_A, 400ms);
        }else if (now.screen == HyperspaceScreen::HYPERSPACE && ++in_hyperspace % 8 == 0){
            press(BUTTON_A, 400ms);     //  The first press did nothing.
        }
        wait(300ms);
    }
    back_to_game();
    return false;
}


bool HyperspaceConsole::step_closer(){
    constexpr size_t LOOK_AROUND_EVERY = 5;
    //  The button beside the portal leads out of the arena.
    constexpr size_t STEPS_NEAR_PORTAL = 2;
    if (++m_steps == 1){
        send_out();     //  With nobody out nothing can be locked on to.
    }
    if (m_steps % LOOK_AROUND_EVERY == 0 && look_around()){
        return true;
    }
    const bool past_prompt = std::exchange(m_past_prompt, false);
    switch (run(0, 1200ms, /*stop_at_prompt=*/m_steps > STEPS_NEAR_PORTAL && !past_prompt)){
    case HyperspaceRun::TARGET:
        return true;
    case HyperspaceRun::PROMPT:
        pick_up();
        m_past_prompt = true;
        return false;
    case HyperspaceRun::STUCK:
        return run(m_steps % 2 == 0 ? 70 : -70, 900ms, /*stop_at_prompt=*/false) == HyperspaceRun::TARGET;
    case HyperspaceRun::DONE:
        break;
    }
    return false;
}

void HyperspaceConsole::press_on(){
    //  The question whether to leave comes while the dial shows. A menu that B
    //  does not close gets its first row, and so does one without the dial: that
    //  can be "Retry", where B may give up.
    constexpr size_t YES_EVERY = 3;
    m_context.wait_for_all_requests();
    const VideoSnapshot frame = m_console.video().snapshot();
    if (frame && map_header_shows(*frame.frame)){
        press(BUTTON_B, 400ms);     //  A there is a flight to the portal.
        return;
    }
    const bool menu = frame && PlzaScreenObserver().read(*frame.frame).has(ScreenEvent::CHOICE_BOX);
    const bool question = menu && is_in_hyperspace(*frame.frame);
    //  It may have come up since the last look, which has to read it first.
    constexpr size_t CALLS_AT_MENU = 4;
    m_calls_at_menu = menu && !question ? m_calls_at_menu + 1 : 0;
    if (menu && !question && m_calls_at_menu <= CALLS_AT_MENU){
        return;
    }
    m_questions = question ? m_questions + 1 : 0;
    press(question && m_questions % YES_EVERY != 0 ? BUTTON_B : BUTTON_A, 400ms);
}

void HyperspaceConsole::send_next(){
    //  As fight_and_catch() does for a whole team.
    if (m_sent_out++ % 2 == 1){
        pbf_press_dpad(m_context, DPAD_RIGHT, 160ms, 200ms);
    }
    pbf_press_dpad(m_context, DPAD_UP, 160ms, 600ms);
    m_context.wait_for_all_requests();
}

void HyperspaceConsole::strike_around(size_t turn){
    //  As the Mega Shard Farmer breaks crystals: ZL takes what comes into view.
    constexpr size_t STRIKES = 8;
    //  Back at the first place after five turns or so.
    constexpr double TO_THE_NEXT_PLACE = 75;
    send_out();
    if (turn > 0){
        (void)run(TO_THE_NEXT_PLACE, 1500ms, /*stop_at_prompt=*/false);
        look_ahead();
    }
    for (size_t c = 0; c < STRIKES; c++){
        strike(c);
        pbf_move_right_joystick(m_context, {0.5, 0}, 500ms, 0ms);
    }
    m_context.wait_for_all_requests();
}

} // namespace


HyperspaceHooks make_hyperspace_hooks(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const BallThrowOptions& ball
){
    const auto game = std::make_shared<HyperspaceConsole>(env, console, context, battle_ai, ball);
    const auto attacks = std::make_shared<size_t>(0);
    return HyperspaceHooks{
        .now = []{ return current_time(); },
        .wait = [game](Milliseconds duration){ game->wait(duration); },
        .look = [game]{ return game->look(); },
        .panel = [game]{ return game->panel(); },
        .run = [game](double degrees, Milliseconds duration, bool stop_at_prompt){
            return game->run(degrees, duration, stop_at_prompt);
        },
        .look_ahead = [game]{ game->look_ahead(); },
        .look_around = [game]{ return game->look_around(); },
        .attack = [game, attacks]{
            const bool landed = game->attack();
            if (landed){
                game->circle((*attacks)++, 400ms);
            }
            return landed;
        },
        .throw_ball = [game]{ game->throw_a_ball(); },
        .strike = [game](size_t move){ game->strike(move); },
        .pick_up = [game]{ game->pick_up(); },
        .to_portal = [game]{ return game->to_portal(); },
        .dismiss = [game]{ game->press(BUTTON_B, 300ms); },
        .send_out = [game]{ game->send_out(); },
        .place = [game]{ return game->spot(); },
        .leave = [game]{ return game->leave(); },
        .log = [game](const std::string& line){ game->log(line); },
    };
}

ArenaHooks make_arena_hooks(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const BallThrowOptions& ball
){
    const auto game = std::make_shared<HyperspaceConsole>(env, console, context, battle_ai, ball);
    return ArenaHooks{
        .now = []{ return current_time(); },
        .wait = [game](Milliseconds duration){ game->wait(duration); },
        .look = [game]{ return game->look(); },
        .step_closer = [game]{ return game->step_closer(); },
        .attack = [game]{ return game->attack(); },
        .circle = [game](size_t turn){
            if (turn % 3 == 2){
                //  Mega Evolution, when the ring is full; nothing otherwise.
                game->press(BUTTON_RCLICK, 200ms);
            }
            game->circle(turn, 700ms);
        },
        .throw_ball = [game]{ game->throw_a_ball(); },
        .press_on = [game]{ game->press_on(); },
        .say_no = [game]{ game->press(BUTTON_B, 400ms); },
        .send_next = [game]{ game->send_next(); },
        .strike_around = [game](size_t turn){ game->strike_around(turn); },
        .log = [game](const std::string& line){ game->log(line); },
    };
}

HyperspaceVisit survey_hyperspace(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const HyperspaceOptions& options, const BallThrowOptions& ball
){
    return survey_hyperspace(make_hyperspace_hooks(env, console, context, battle_ai, ball), options);
}

ArenaVisit fight_in_arena(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const ArenaOptions& options, const BallThrowOptions& ball
){
    return fight_in_arena(make_arena_hooks(env, console, context, battle_ai, ball), options);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
