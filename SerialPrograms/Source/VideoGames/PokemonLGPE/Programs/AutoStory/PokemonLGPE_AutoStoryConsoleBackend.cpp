/*  Pokemon LGPE AutoStory: the steps on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SystemKeyboardDetector.h"
#include "NintendoSwitch/Programs/FastCodeEntry/NintendoSwitch_KeyboardEntryMappings.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonLGPE/Programs/PokemonLGPE_GameEntry.h"
#include "PokemonLGPE_AutoStoryConsoleBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

using namespace std::chrono_literals;


namespace{

JoystickPosition position_of(double degrees, double tilt = 1){
    const double radians = degrees * std::numbers::pi / 180;
    return JoystickPosition{tilt * std::sin(radians), tilt * std::cos(radians)};
}

StoryResult failed(std::string code, std::string detail){
    return Pokemon::StoryFailure{.code = std::move(code), .detail = std::move(detail)};
}

//  While a stick is held. A new way takes its place at once, so it only ends
//  when no picture came for this long.
constexpr Milliseconds STEER = 1000ms;
constexpr Milliseconds STEER_AGAIN = 400ms;

}   //  namespace


LgpeConsoleBackend::LgpeConsoleBackend(ConsoleHandle& console, JoyconContext& context, Language language)
    : m_console(console)
    , m_context(context)
    , m_language(language)
    , m_home(console, COLOR_RED)
{}


void LgpeConsoleBackend::press(Button button, Milliseconds hold, Milliseconds release){
    let_go();
    pbf_press_button(m_context, button, hold, release);
}
void LgpeConsoleBackend::stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace){
    //  The game has no separate way to run.
    let_go();
    pbf_move_joystick(m_context, position_of(degrees), duration, release);
}
void LgpeConsoleBackend::wait(Milliseconds duration){
    let_go();
    m_context.wait_for_all_requests();
    m_context.wait_for(duration);
}

void LgpeConsoleBackend::steer(double degrees, double tilt){
    const WallClock now = current_time();
    if (m_steering && now - m_steered < STEER_AGAIN
        && std::abs(std::remainder(degrees - m_degrees, 360.)) < 3 && std::abs(tilt - m_tilt) < 0.05
    ){
        return;
    }
    if (m_steering){
        m_context->replace_on_next_command();
    }
    pbf_move_joystick(m_context, position_of(degrees, std::clamp(tilt, 0., 1.)), STEER, 0ms);
    m_steering = true;
    m_degrees = degrees;
    m_tilt = tilt;
    m_steered = now;
}
void LgpeConsoleBackend::let_go(){
    if (m_steering){
        m_context->cancel_all_commands();
        m_steering = false;
    }
}


VideoSnapshot LgpeConsoleBackend::read_frame(WallClock newer_than){
    const WallClock asked = current_time();
    VideoSnapshot frame = m_console.video().snapshot();
    while ((!frame || frame.timestamp < newer_than) && current_time() < asked + 500ms){
        m_context.wait_for(5ms);
        frame = m_console.video().snapshot();
    }
    if (frame){
        m_last_frame = std::max(m_last_frame, frame.timestamp);
    }
    return frame;
}
VideoSnapshot LgpeConsoleBackend::read_frame(){
    let_go();
    m_context.wait_for_all_requests();
    return read_frame(current_time());
}

ScreenObservation LgpeConsoleBackend::observe(){
    ScreenObservation ret;
    ret.frame = read_frame();
    ret.when = current_time();
    return ret;
}

void LgpeConsoleBackend::check_home(VideoSnapshot frame){
    const WallClock now = current_time();
    if (now - m_home_checked < 1000ms){
        return;
    }
    m_home_checked = now;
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
}

StoryLook LgpeConsoleBackend::look(){
    m_context.throw_if_cancelled();
    VideoSnapshot frame;
    if (m_steering){
        //  Not more than the game shows itself: 30 pictures a second.
        frame = read_frame(m_last_frame + 25ms);
    }else{
        m_context.wait_for_all_requests();
        frame = read_frame(current_time());
    }
    check_home(frame);

    StoryLook ret;
    const WallClock when = frame ? frame.timestamp : current_time();
    ret.at_ms = std::chrono::duration<double, std::milli>(when.time_since_epoch()).count();
    if (!frame){
        return ret;
    }
    ret.screen = read_story_screen(frame);
    if (ret.screen.shows == StoryShows::OTHER){
        ret.ground = GroundView(make_ground_picture(frame));
    }else{
        ret.opponent_hp = read_opponent_hp(frame);
    }
    return ret;
}


namespace{

//  What lives in the grass up to the first gym. A short list reads better than
//  all the Pokemon there are.
const Pokemon::PokemonNameReader& wild_name_reader(){
    static const Pokemon::PokemonNameReader reader(std::set<std::string>{
        "bulbasaur", "caterpie", "metapod", "butterfree", "weedle", "kakuna", "beedrill",
        "pidgey", "pidgeotto", "rattata", "raticate", "pikachu", "oddish", "bellsprout",
        "venonat", "chansey", "eevee",
    });
    return reader;
}

//  White on green blue, which has hardly any red.
const std::vector<OCR::TextColorRange> WILD_NAME_COLORS{
    {0xff607878, 0xffffffff},
    {0xff808080, 0xffffffff},
    {0xffa0a0a0, 0xffffffff},
    {0xffc0c0c0, 0xffffffff},
};

}   //  namespace

bool LgpeConsoleBackend::wild_is_one_of(const std::vector<std::string>& slugs){
    for (size_t c = 0; c < 3; c++){
        const VideoSnapshot frame = read_frame();
        if (frame){
            const OCR::StringMatchResult result = wild_name_reader().read_substring(
                m_console, m_language,
                extract_box_reference(frame, STORY_WILD_NAME_BOX), WILD_NAME_COLORS
            );
            if (!result.results.empty()){
                const std::string& name = result.results.begin()->second.token;
                log_detail("Auto Story: a wild " + name);
                return std::find(slugs.begin(), slugs.end(), name) != slugs.end();
            }
        }
        m_context.wait_for(300ms);
    }
    log_detail("Auto Story: the name of the wild Pokemon could not be read");
    return false;
}


namespace{

std::optional<KeyboardEntryPosition> key_of(char ch){
    const std::map<char, KeyboardEntryPosition>& keys = KEYBOARD_POSITIONS(KeyboardLayout::QWERTY);
    //  Letters are listed under their uppercase key.
    auto iter = keys.find((char)std::toupper((unsigned char)ch));
    return iter == keys.end() ? std::nullopt : std::optional<KeyboardEntryPosition>(iter->second);
}

}   //  namespace

std::string why_no_story_name(const std::string& name){
    if (name.empty() || name.size() > 12){
        return std::format("The name \"{}\" must have 1 to 12 letters.", name);
    }
    for (char ch : name){
        if (!std::isalnum((unsigned char)ch) || !key_of(ch)){
            return std::format("The name \"{}\" may only have letters without accents and digits.", name);
        }
    }
    return "";
}

StoryResult LgpeConsoleBackend::type_name(const std::string& name){
    //  FastCodeEntry::type_on_system_keyboard() does this with the D-pad of a
    //  Pro Controller, which a right Joy-Con does not have.
    constexpr size_t MAX_MOVES = 40;
    constexpr size_t MIN_PIXELS = 10;       //  Of a letter, in the text field.
    wait(700ms);                            //  The keyboard slides in.
    for (char ch : name){
        const std::optional<KeyboardEntryPosition> key = key_of(ch);
        if (!key){
            return failed("typing_failed", std::format("\"{}\" has a letter that the keyboard does not have", name));
        }
        bool there = false;
        for (size_t c = 0; c < MAX_MOVES && !there; c++){
            const VideoSnapshot frame = read_frame();
            const std::optional<SystemKeyboardKey> cursor = frame ? read_system_keyboard_cursor(frame) : std::nullopt;
            if (!cursor){
                m_context.wait_for(300ms);
                continue;
            }
            //  Off the rows of the letters first: the bottom row and the keys at the right are wide.
            if (cursor->col == 11){
                flick(270, 250ms);
            }else if (cursor->row > key->row){
                flick(0, 250ms);
            }else if (cursor->row < key->row){
                flick(180, 250ms);
            }else if (cursor->col > key->col){
                flick(270, 250ms);
            }else if (cursor->col < key->col){
                flick(90, 250ms);
            }else{
                there = true;
            }
        }
        if (!there){
            return failed("typing_failed", std::format("the cursor of the keyboard did not get to \"{}\"", ch));
        }
        const VideoSnapshot before = read_frame();
        const size_t pixels = before ? system_keyboard_text_pixels(before) : 0;
        if (std::isupper((unsigned char)ch)){
            press(BUTTON_RCLICK, 100ms, 300ms);
        }
        press(BUTTON_A, 100ms, 300ms);
        bool typed = false;
        for (size_t c = 0; c < 4 && !typed; c++){
            const VideoSnapshot after = read_frame();
            typed = after && system_keyboard_text_pixels(after) >= pixels + MIN_PIXELS;
            if (!typed){
                m_context.wait_for(250ms);
            }
        }
        if (!typed){
            return failed("typing_failed", std::format("\"{}\" was pressed, but the name did not get longer", ch));
        }
    }
    press(BUTTON_PLUS, 100ms, 1500ms);      //  OK.
    return std::nullopt;
}


void LgpeConsoleBackend::swing(size_t way){
    //  Like an arm that throws: back, then fast to the front, and a stop. In the
    //  units of the sensors: 4096 is 1 G, and 28571 is 2000 degrees a second.
    //  Which way the game takes for a throw was never tried on a console, so the
    //  ways have every combination of signs.
    const double turn = way & 1 ? -1 : 1;
    const double push = way & 2 ? -1 : 1;
    const double pull = way & 4 ? -1 : 1;
    constexpr double GRAVITY = 4096;
    let_go();
    m_context.wait_for_all_requests();

    struct Part{
        Milliseconds duration;
        double turn;
        double push;
        double pull;
    };
    const Part PARTS[] = {
        {120ms, -9000 * turn, -9000 * push, 0},
        {120ms, 28000 * turn, 26000 * push, 20000 * pull},
        { 60ms,  6000 * turn, -16000 * push, 6000 * pull},
        { 60ms,     0,            0,             0},
    };
    JoyconController& controller = m_context.controller();
    for (const Part& part : PARTS){
        //  The long side of a Joy-Con that is held upright is its x.
        controller.issue_gyro_accel_x(&m_context, 0ms, part.duration, 0ms, (int16_t)(-GRAVITY + part.pull));
        controller.issue_gyro_accel_z(&m_context, 0ms, part.duration, 0ms, (int16_t)part.push);
        controller.issue_gyro_rotate_y(&m_context, part.duration, part.duration, 0ms, (int16_t)part.turn);
    }
    m_context.wait_for_all_requests();
}


void LgpeConsoleBackend::log(std::string_view line){
    m_console.log(std::string(line), COLOR_BLUE);
    m_console.overlay().add_log(std::string(line));
}
void LgpeConsoleBackend::log_detail(std::string_view line){
    m_console.log(std::string(line), COLOR_BLUE);
}
CancellableScope& LgpeConsoleBackend::scope(){
    return m_context;
}


bool story_on_switch_home(ConsoleHandle& console, JoyconContext& context){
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
    pbf_press_button(context, BUTTON_B, 100ms, 1000ms);
    return shows();
}

StoryResult start_story_game(ConsoleHandle& console, JoyconContext& context){
    try{
        if (!reset_game_to_gamemenu(console, context)){
            return failed("new_game_failed", "the game did not start");
        }
        return std::nullopt;
    }catch (OperationFailedException& e){
        return failed("new_game_failed", e.message());
    }
}

StoryResult load_story_save(ProgramEnvironment& env, ConsoleHandle& console, JoyconContext& context){
    try{
        go_home(console, context);
        if (!reset_game_from_home(env, console, context, 3000ms)){
            return failed("load_failed", "the game did not start, or did not load its save");
        }
        return std::nullopt;
    }catch (OperationFailedException& e){
        return failed("load_failed", e.message());
    }
}



}
}
}
