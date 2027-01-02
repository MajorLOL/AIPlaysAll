/*  PokemonSwSh AutoStory: the steps on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <numbers>
#include <QByteArray>
#include <QFile>
#include <QSaveFile>
#include <QString>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "AIPlaysAll/AIPlaysAll_WaitTimes.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.h"
#include "NintendoSwitch/Programs/FastCodeEntry/NintendoSwitch_SystemKeyboardTyping.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_AutoStoryConsoleBackend.h"
#include "PokemonSwSh_AutoStoryMenus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{

JoystickPosition position_of(double degrees){
    const double radians = degrees * std::numbers::pi / 180;
    return JoystickPosition{std::sin(radians), std::cos(radians)};
}

//  Gives the frames of a walk to the walk.
class WalkFrames : public VisualInferenceCallback{
public:
    WalkFrames(const std::function<bool(const StoryWalkFrame& frame)>& stop)
        : VisualInferenceCallback("SwShStoryWalk")
        , m_stop(stop)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        const double at_ms = std::chrono::duration<double, std::milli>(timestamp.time_since_epoch()).count();
        if (!frame || m_motion.too_soon(at_ms)){
            return false;
        }
        return m_stop(StoryWalkFrame{
            .at_ms = at_ms,
            .motion = m_motion.read(frame, at_ms),
            .left_overworld = story_left_overworld(frame),
            .area = read_story_area_banner(frame),
        });
    }

private:
    const std::function<bool(const StoryWalkFrame& frame)>& m_stop;
    GroundMotionReader m_motion;
};

std::string learned_path(){
    return SETTINGS_PATH() + "PokemonSwSh-AutoStory-Learned.json";
}
JsonObject read_learned(){
    try{
        if (Filesystem::exists(learned_path())){
            JsonValue json = load_json_file(learned_path());
            if (JsonObject* const object = json.to_object()){
                return std::move(*object);
            }
        }
    }catch (...){}
    return JsonObject();
}

}   //  namespace


SwShConsoleBackend::SwShConsoleBackend(ConsoleHandle& console, ProControllerContext& context, Language language)
    : m_console(console)
    , m_context(context)
    , m_language(language)
    , m_home(console, COLOR_RED)
{}

void SwShConsoleBackend::press(Button button, Milliseconds hold, Milliseconds release){
    pbf_press_button(m_context, button, hold, release);
}
void SwShConsoleBackend::dpad(DpadPosition direction, Milliseconds hold, Milliseconds release){
    pbf_press_dpad(m_context, direction, hold, release);
}
void SwShConsoleBackend::stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace){
    //  The game has no separate way to run.
    pbf_move_left_joystick(m_context, position_of(degrees), duration, release);
}
void SwShConsoleBackend::wait(Milliseconds duration){
    m_context.wait_for_all_requests();
    m_context.wait_for(duration);
}

VideoSnapshot SwShConsoleBackend::read_frame(){
    m_context.wait_for_all_requests();
    const WallClock asked = current_time();
    VideoSnapshot frame = m_console.video().snapshot();
    while ((!frame || frame.timestamp < asked) && current_time() < asked + 500ms){
        m_context.wait_for(10ms);
        frame = m_console.video().snapshot();
    }
    return frame;
}

ScreenObservation SwShConsoleBackend::observe(){
    ScreenObservation ret;
    ret.frame = read_frame();
    ret.when = current_time();
    return ret;
}

StoryScreen SwShConsoleBackend::read_screen(){
    VideoSnapshot frame = read_frame();
    //  One frame of the game can look like it.
    for (size_t c = 0; frame && m_home.detect(frame); c++){
        if (c >= 3){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "Auto Story: HOME of the console shows instead of the game."
            );
        }
        m_context.wait_for(250ms);
        frame = read_frame();
    }
    return frame ? read_story_screen(frame) : StoryScreen{};
}

StoryNewGameScreen SwShConsoleBackend::read_new_game_screen(){
    const VideoSnapshot frame = read_frame();
    if (!frame){
        return StoryNewGameScreen{};
    }
    StoryNewGameScreen ret = PokemonSwSh::read_new_game_screen(frame);
    ret.keyboard = read_system_keyboard_cursor(frame).has_value();
    return ret;
}

bool SwShConsoleBackend::hold_stick(
    double degrees, Milliseconds duration,
    const std::function<bool(const StoryWalkFrame& frame)>& stop
){
    m_context.wait_for_all_requests();
    WalkFrames frames(stop);
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [&](ProControllerContext& context){
            pbf_move_left_joystick(context, position_of(degrees), duration, 0ms);
        },
        {{frames, 30ms}}
    );
    m_context.wait_for_all_requests();
    return ret == 0;
}

bool SwShConsoleBackend::watch(Milliseconds duration, const std::function<bool(const StoryWalkFrame& frame)>& stop){
    m_context.wait_for_all_requests();
    WalkFrames frames(stop);
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [&](ProControllerContext& context){
            pbf_wait(context, duration);
        },
        {{frames, 30ms}}
    );
    m_context.wait_for_all_requests();
    return ret == 0;
}

void SwShConsoleBackend::turn_camera(double x, Milliseconds hold, Milliseconds release){
    pbf_move_right_joystick(m_context, JoystickPosition{x, 0}, hold, release);
}

std::optional<size_t> SwShConsoleBackend::read_move_slot(){
    const VideoSnapshot frame = read_frame();
    if (!frame){
        return std::nullopt;
    }
    const int8_t slot = BattleMoveArrowFinder(m_console.overlay()).detect(frame);
    return slot >= 0 && slot < 4 ? std::optional<size_t>(slot) : std::nullopt;
}

BattleView SwShConsoleBackend::read_battle(){
    const VideoSnapshot frame = read_frame();
    return frame ? read_battle_view(m_console.overlay(), frame) : BattleView{};
}
BattleMoves SwShConsoleBackend::read_moves(){
    //  The list slides in.
    wait(200ms);
    const VideoSnapshot frame = read_frame();
    return frame ? read_battle_moves(m_console.logger(), frame, is_english()) : BattleMoves{};
}
StoryFighters SwShConsoleBackend::read_fighters(){
    const VideoSnapshot frame = read_frame();
    return frame ? read_story_fighters(m_console.logger(), m_language, frame) : StoryFighters{};
}
std::array<std::string, BATTLE_PARTY> SwShConsoleBackend::read_party_names(const std::vector<size_t>& rows){
    std::array<std::string, BATTLE_PARTY> ret;
    const VideoSnapshot frame = read_frame();
    for (size_t row : rows){
        if (frame && row < BATTLE_PARTY){
            ret[row] = read_story_party_name(m_console.logger(), m_language, frame, row);
        }
    }
    return ret;
}
std::string SwShConsoleBackend::read_text_box(){
    const VideoSnapshot frame = read_frame();
    return frame ? read_battle_text(frame) : std::string();
}
StoryGoal SwShConsoleBackend::read_goal(){
    const VideoSnapshot frame = read_frame();
    if (!frame){
        return StoryGoal{};
    }
    StoryGoal ret = read_story_goal(frame);
    if (ret.shows() && is_english()){
        ret.text = read_story_goal_text(frame);
    }
    return ret;
}
StoryParty SwShConsoleBackend::read_party(bool with_text){
    const VideoSnapshot frame = read_frame();
    return frame
        ? read_story_party(m_console.logger(), frame, with_text ? std::optional<Language>(m_language) : std::nullopt)
        : StoryParty{};
}

std::string SwShConsoleBackend::read_area_name(){
    const VideoSnapshot frame = read_frame();
    return frame && is_english() ? read_story_area_name(frame) : std::string();
}

namespace{

QString learned_ways_path(){
    return QString::fromStdString(SETTINGS_PATH() + "PokemonSwSh-AutoStory-Ways.json");
}

}   //  namespace

std::string SwShConsoleBackend::load_learned_ways(){
    QFile file(learned_ways_path());
    return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
}
void SwShConsoleBackend::save_learned_ways(const std::string& text){
    //  The old file stays until the new one is complete.
    QSaveFile file(learned_ways_path());
    const QByteArray data = QByteArray::fromStdString(text);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()){
        m_console.log(
            "What was learned about the ways could not be written: " + file.errorString().toStdString(),
            COLOR_RED
        );
    }
}
std::optional<int64_t> SwShConsoleBackend::learned(const std::string& what){
    int64_t value = 0;
    return read_learned().read_integer(value, what) ? std::optional<int64_t>(value) : std::nullopt;
}
void SwShConsoleBackend::learn(const std::string& what, int64_t value){
    JsonObject all = read_learned();
    if (const JsonValue* before = all.get_value(what); before != nullptr && *before == JsonValue(value)){
        return;
    }
    all[what] = value;
    try{
        all.dump(learned_path());
    }catch (...){
        log_detail("The number was not kept for the next time: " + what);
    }
}

WallClock SwShConsoleBackend::now(){
    //  The presses before it are done.
    m_context.wait_for_all_requests();
    return current_time();
}
Milliseconds SwShConsoleBackend::fitted_timeout(Milliseconds timeout){
    return AIPlaysAll::wait_timeout(timeout);
}

void SwShConsoleBackend::log(std::string_view line){
    m_console.log(std::string(line), COLOR_BLUE);
    m_console.overlay().add_log(std::string(line));
}
void SwShConsoleBackend::log_detail(std::string_view line){
    m_console.log(std::string(line), COLOR_BLUE);
}
CancellableScope& SwShConsoleBackend::scope(){
    return m_context;
}


bool story_on_switch_home(ConsoleHandle& console, ProControllerContext& context){
    HomeMenuDetector home(console, COLOR_RED);
    auto shows = [&]{
        for (size_t c = 0; c < 8; c++){
            context.wait_for_all_requests();
            const VideoSnapshot frame = console.video().snapshot();
            if (frame && home.detect_only(frame)){
                return true;
            }
            context.wait_for(250ms);
        }
        return false;
    };
    if (shows()){
        return true;
    }
    pbf_press_button(context, BUTTON_B, 80ms, 1000ms);
    return shows();
}

namespace{

//  The keyboard of a game in Simplified Chinese opens in Pinyin, which turns
//  letters into Chinese. Its key for plain letters is in the bottom row, right
//  under "v". The cursor does not read well on that row, so "v" is the check
//  after it. The way is GamePilot's (letters_mode.ml).
bool keyboard_to_letters(SwShStoryBackend& backend, ConsoleHandle& console, ProControllerContext& context){
    constexpr SystemKeyboardKey V_KEY{.row = 3, .col = 3};
    auto read_cursor = [&]() -> std::optional<SystemKeyboardKey>{
        context.wait_for_all_requests();
        const VideoSnapshot frame = console.video().snapshot();
        return frame ? read_system_keyboard_cursor(frame) : std::nullopt;
    };
    for (size_t c = 0; c < 20; c++){
        const std::optional<SystemKeyboardKey> cursor = read_cursor();
        if (!cursor){
            backend.wait(300ms);
        }else if (cursor->row > V_KEY.row){
            backend.tap(DPAD_UP, 300ms);
        }else if (cursor->col > V_KEY.col){
            backend.tap(DPAD_LEFT, 300ms);
        }else if (cursor->col < V_KEY.col){
            backend.tap(DPAD_RIGHT, 300ms);
        }else if (cursor->row < V_KEY.row){
            backend.tap(DPAD_DOWN, 300ms);
        }else{
            backend.tap(DPAD_DOWN, 300ms);
            backend.tap(BUTTON_A, 400ms);
            backend.tap(DPAD_UP, 300ms);
            return read_cursor() == V_KEY;
        }
    }
    return false;
}

}   //  namespace


StoryResult make_story_new_game_on_console(
    ConsoleHandle& console, ProControllerContext& context,
    SwShStoryBackend& backend, const StoryNewGameChoices& choices
){
    try{
        return make_story_new_game(
            backend, choices,
            [&]() -> StoryResult{
                close_game_from_home(console, context);
                NintendoSwitch::start_game_from_home(
                    console, context,
                    /*tolerate_update_menu=*/true, /*game_slot=*/1, /*user_slot=*/0
                );
                return std::nullopt;
            },
            [&](const std::string& name) -> StoryResult{
                if (choices.language == StoryLanguage::CHINESE_SIMPLIFIED && !keyboard_to_letters(backend, console, context)){
                    return Pokemon::StoryFailure{
                        .code = "new_game_failed",
                        .detail = "the keyboard for the name did not go from Pinyin to letters",
                    };
                }
                FastCodeEntry::type_on_system_keyboard(console, context, name);
                return std::nullopt;
            }
        );
    }catch (OperationFailedException& e){
        return Pokemon::StoryFailure{.code = "new_game_failed", .detail = e.message()};
    }
}

StoryResult load_story_save(ConsoleHandle& console, ProControllerContext& context, SwShStoryBackend& backend){
    try{
        go_home(console, context);
        from_home_close_and_reopen_game(console, context, /*tolerate_update_menu=*/true);
        context.wait_for_all_requests();
        return enter_story_save(backend);
    }catch (OperationFailedException& e){
        return Pokemon::StoryFailure{.code = "load_failed", .detail = e.message()};
    }
}



}
}
}
