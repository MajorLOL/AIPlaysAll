/*  AIPlaysAll Macro
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <system_error>
#include <thread>
#include <QByteArray>
#include <QFile>
#include <QString>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "ControllerInput/Keyboard/KeyboardInput_KeyMappings.h"
#include "Controllers/ControllerTypeStrings.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_JoyconState.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Program.h"
#include "Tests/TestUtils.h"
#include "AIPlaysAll_KeyboardState.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Macro.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using ClaudePlays::GameId;
using ClaudePlays::PadKind;
using ClaudePlays::game_profile;



void add_macro(std::vector<PanelEntry>& list, GameId game){
    list.emplace_back("---- Macro ----");
    list.emplace_back(std::make_unique<Macro_Descriptor>(game));
}


std::string macro_file_name(const std::string& name){
    std::string out;
    for (char c : name){
        const bool kept =
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == ' ' || c == '-' || c == '_';
        out += kept ? c : '_';
    }
    //  No spaces at the ends (Windows drops them), and not only "_".
    size_t first = out.find_first_not_of(' ');
    size_t last = out.find_last_not_of(' ');
    if (first == std::string::npos){
        return "";
    }
    out = out.substr(first, last - first + 1);
    if (out.find_first_not_of('_') == std::string::npos){
        return "";
    }
    return out;
}
std::string macro_path(const std::string& name){
    return SETTINGS_PATH() + "Macros/" + macro_file_name(name) + ".json";
}


std::string keyboard_key_name(KeyboardKey key){
    const std::map<KeyboardKey, std::string>& names = KEYBOARDKEY_TO_STRING();
    const auto iter = names.find(key);
    if (iter == names.end()){
        char text[8];
        std::snprintf(text, sizeof(text), "0x%02x", (unsigned)key);
        return text;
    }
    std::string name = iter->second;
    if (name.rfind("KEY_", 0) == 0){
        name = name.substr(4);
    }
    return name;
}


std::chrono::milliseconds scaled_ms(uint64_t ms, uint32_t speed_percent){
    if (ms == 0){
        return std::chrono::milliseconds(0);
    }
    if (speed_percent == 0){
        speed_percent = 100;
    }
    const double scaled = std::round((double)ms * 100.0 / speed_percent);
    return std::chrono::milliseconds(scaled < 1 ? 1 : (int64_t)scaled);
}



namespace{


//  The name of a Switch button on the pad, by the tables of AI Plays.
std::string button_name(PadKind pad, Button button){
    if (pad == PadKind::PRO_CONTROLLER || pad == PadKind::RIGHT_JOYCON){
        return button_to_string(button);
    }
    if (button == BUTTON_HOME){
        return "HOME";
    }
    for (const std::string& name : ClaudePlays::pad_layout(pad).buttons){
        Button found = BUTTON_NONE;
        if (ClaudePlays::button_of_pad(pad, name, found) && found == button){
            return name;
        }
    }
    //  A button the console has no name for: by the Switch's name.
    return "(" + button_to_string(button) + ")";
}

//  "up", "down-left", ...: where a stick or the d-pad points. Empty: in the
//  middle.
std::string direction_of(double x, double y){
    const double threshold = 0.3;
    std::string out;
    if (y > threshold){
        out = "up";
    }else if (y < -threshold){
        out = "down";
    }
    if (x > threshold){
        out += out.empty() ? "right" : "-right";
    }else if (x < -threshold){
        out += out.empty() ? "left" : "-left";
    }
    return out;
}

std::string dpad_words(const std::string& dpad){
    std::string out;
    for (char c : dpad){
        out += c == ' ' ? '-' : (char)std::toupper((unsigned char)c);
    }
    return out;
}

bool read_stick(const JsonObject& step, const char* x_key, const char* y_key, double& x, double& y){
    x = 0;
    y = 0;
    const bool found_x = step.read_float(x, x_key);
    const bool found_y = step.read_float(y, y_key);
    return found_x || found_y;
}

}   //  namespace



std::string describe_step(PadKind pad, const JsonObject& step){
    std::vector<std::string> parts;

    //  A keyboard (the iPhone): the keys by their names.
    KeyboardMacroState keyboard;
    keyboard.load_json(step);
    for (KeyboardKey key : keyboard.keys){
        parts.emplace_back(keyboard_key_name(key));
    }

    std::string buttons;
    if (step.read_string(buttons, "buttons") && !buttons.empty()){
        const Button held = string_to_button(buttons, " ");
        for (uint32_t bit = 0; bit < 32; bit++){
            const Button one = (Button)((uint32_t)1 << bit);
            if ((held & one) != 0){
                parts.emplace_back(button_name(pad, one));
            }
        }
    }
    std::string dpad;
    if (step.read_string(dpad, "dpad") && !dpad.empty() && dpad != "none"){
        parts.emplace_back(dpad_words(dpad));
    }

    double x, y;
    if (read_stick(step, "lxf", "lyf", x, y)){
        const std::string where = direction_of(x, y);
        if (!where.empty()){
            parts.emplace_back(
                (ClaudePlays::pad_layout(pad).sticks.size() > 1 ? "left stick " : "stick ") + where
            );
        }
    }
    if (read_stick(step, "rxf", "ryf", x, y)){
        const std::string where = direction_of(x, y);
        if (!where.empty()){
            //  BlueRetro makes the right stick the C buttons of a Nintendo 64.
            parts.emplace_back((pad == PadKind::N64_CONTROLLER ? "C buttons " : "right stick ") + where);
        }
    }
    if (read_stick(step, "jxf", "jyf", x, y)){
        const std::string where = direction_of(x, y);
        if (!where.empty()){
            parts.emplace_back("stick " + where);
        }
    }

    std::string out;
    for (const std::string& part : parts){
        out += out.empty() ? part : " + " + part;
    }
    if (out.empty()){
        out = "nothing";
    }

    uint64_t ms = 0;
    if (!step.read_integer(ms, "ms")){
        step.read_integer(ms, "duration_in_ms");
    }
    return out + ", " + std::to_string(ms) + " ms";
}



namespace{

std::string description_of(GameId game){
    const ClaudePlays::GameProfile& profile = game_profile(game);
    return
        "Record what you press on the keyboard or on a controller of the computer, save it under a name and "
        "play it back on " + (profile.title.empty() ? std::string("the console") : profile.title) +
        " as often as you like.";
}

std::string identifier_of(GameId game){
    std::string id = game_profile(game).identifier;
    const std::string suffix = ":ClaudePlays";
    if (id.size() > suffix.size() && id.compare(id.size() - suffix.size(), suffix.size(), suffix) == 0){
        id.resize(id.size() - suffix.size());
    }
    return id + ":Macro";
}

}


Macro_Descriptor::Macro_Descriptor(GameId game)
    : SingleSwitchProgramDescriptor(
        identifier_of(game),
        game_profile(game).category, "Macro",
        "",
        description_of(game),
        PanelQualityStanding::EXPERIMENTAL,
        //  The iPhone's board is a keyboard.
        game_profile(game).pad == PadKind::IPHONE_KEYBOARD
            ? ProgramControllerClass::SpecializedController
            : ProgramControllerClass::StandardController_NoRestrictions,
        //  The video only for the goal picture.
        FeedbackType::OPTIONAL_,
        //  You play while it records.
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
    , m_game(game)
{}

struct Macro_Descriptor::Stats : public StatsTracker{
    Stats()
        : loops(m_stats["Rounds"])
        , steps(m_stats["Steps"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Steps");
    }

    std::atomic<uint64_t>& loops;
    std::atomic<uint64_t>& steps;
};
std::unique_ptr<StatsTracker> Macro_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> Macro_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession& system
) const{
    return std::make_unique<Macro>(m_game, system.overlay());
}



GoalPartOption::~GoalPartOption(){
    m_overlay.remove_hid_listener(*this);
}
GoalPartOption::GoalPartOption(std::string label, VideoOverlay& overlay)
    : BoxOption(
        std::move(label),
        LockMode::LOCK_WHILE_RUNNING,
        EnableMode::DEFAULT_DISABLED
    )
    , HINT(
        "For a small thing that changes, such as an icon, while the rest of the screen moves: draw the box close "
        "around it. The box is red on the video. The numbers are parts of the screen: 0.5 is half of it. "
        "The box is saved together with the goal picture, and playing uses the saved one: draw it before you "
        "save the goal, and save the goal again when you want another box."
    )
    , m_overlay(overlay)
    , m_running(false)
    , m_shown(overlay)
{
    //  The same four numbers once more, for the developers.
    BOX_COORDINATES.set_visibility(ConfigOptionState::HIDDEN);
    PA_ADD_OPTION(HINT);
    overlay.add_hid_listener(*this);
}
ImageFloatBox GoalPartOption::part() const{
    if (!enabled()){
        return ImageFloatBox(0, 0, 1, 1);
    }
    ImageFloatBox box = *this;
    box.width = std::min(box.width, 1 - box.x);
    box.height = std::min(box.height, 1 - box.y);
    return box;
}
void GoalPartOption::show_box(){
    std::lock_guard<std::mutex> lg(m_shown_lock);
    m_shown.clear();
    //  (While it plays, GoalWatcher shows the box that was saved.)
    if (enabled() && !m_running){
        //  Without a text: at the top of the screen it would cover a small icon.
        m_shown.add(COLOR_RED, part());
    }
}
void GoalPartOption::on_config_value_changed(void* object){
    if (object == &BOX_COORDINATES){
        //  BoxOption reads this text back with strtod(): on a Linux that
        //  writes 0,5 every 0.5 in it would become 0. The four numbers are
        //  saved and loaded by themselves.
        return;
    }
    BoxOption::on_config_value_changed(object);
    show_box();
}
void GoalPartOption::on_set_enabled(bool){
    show_box();
}
void GoalPartOption::report_program_state(bool program_is_running){
    BoxOption::report_program_state(program_is_running);
    m_running = program_is_running;
    show_box();
}
void GoalPartOption::on_mouse_press(double x, double y){
    if (enabled() && !m_running){
        m_drag_start.emplace(std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0));
    }
}
void GoalPartOption::on_mouse_release(double, double){
    m_drag_start.reset();
}
void GoalPartOption::on_mouse_move(double x, double y){
    if (!m_drag_start || !enabled() || m_running){
        return;
    }
    x = std::clamp(x, 0.0, 1.0);
    y = std::clamp(y, 0.0, 1.0);
    const double width = std::abs(x - m_drag_start->first);
    const double height = std::abs(y - m_drag_start->second);
    if (width < 0.01 && height < 0.01){
        //  A click on the video, not a box. (At 1080p a box this small is
        //  under PART_LEAST; one that is only flat is shown, and refused with
        //  a message when the goal is saved.)
        return;
    }
    X.set(std::min(m_drag_start->first, x));
    Y.set(std::min(m_drag_start->second, y));
    WIDTH.set(width);
    HEIGHT.set(height);
}



namespace{

//  Which button of the Switch each button of the pad is: for the list, which
//  has the names of the Switch.
std::string button_names_text(GameId game){
    const ClaudePlays::GameProfile& profile = game_profile(game);
    if (profile.pad == PadKind::IPHONE_KEYBOARD){
        return tr_ui(
            "<b>Keys:</b> the board plays a keyboard, and the log shows the keys by their names (TAB, ENTER, "
            "UP ...). Everything you type while it records is kept in the file: do not type a password then. "
            "The list below is for a Switch pad only."
        ).toStdString();
    }
    if (profile.pad == PadKind::PRO_CONTROLLER || profile.pad == PadKind::RIGHT_JOYCON){
        return tr_ui(
            "<b>Buttons:</b> the list below and the log use the names of the Switch."
        ).toStdString();
    }
    std::string pairs;
    for (const std::string& name : ClaudePlays::pad_layout(profile.pad).buttons){
        if (name == "UP" || name == "DOWN" || name == "LEFT" || name == "RIGHT"){
            continue;
        }
        Button button = BUTTON_NONE;
        if (!ClaudePlays::button_of_pad(profile.pad, name, button)){
            continue;
        }
        pairs += (pairs.empty() ? "" : ", ") + name + " = " + button_to_string(button);
    }
    std::string text = tr_ui(
        "<b>Buttons of %1:</b> the log shows its own names. In the list below, and on your keyboard or "
        "controller, they have the names of the Switch: %2."
    ).arg(QString::fromStdString(profile.title), QString::fromStdString(pairs)).toStdString();
    if (profile.pad == PadKind::N64_CONTROLLER){
        text += " " + tr_ui("C_UP and C_RIGHT are the right stick.").toStdString();
    }
    return text;
}

}


Macro::Macro(GameId game, VideoOverlay& overlay)
    : m_game(game)
    , HOW_TO(
        "<b>Record</b> what you press on the keyboard, or on a controller plugged into the computer, while "
        "the program runs: it goes to the console as always. Stop ends the recording. "
        "<b>Play</b> sends it to the console again, as often as you like. "
        "<b>Play the list</b> plays steps you type in below. "
        "<b>Play the steps with pictures</b> plays several macros and looks at the screen between them: its table "
        "appears below when you pick it. "
        "<b>Show</b> writes the steps of a macro to the log. "
        "<b>Save the screen as the goal</b> keeps the picture of the console as it is now: playing can then "
        "stop as soon as the screen looks like it, in the middle of a round too. "
        "<b>Write a script for a Titan Two</b> turns a macro of a Pro Controller into a GPC script for Gtuner IV: "
        "the Titan Two then plays it by itself on a PS4, Xbox One, Series or Switch, without the computer (hold "
        "ZL and press MINUS to start and stop it; not tested yet). PS5 games need a P5General adapter as well.<br><br>"
        "The steps go to the board ahead of time and the board holds each one for its time itself, so there "
        "is no wait for the computer between two steps. What the keyboard or controller recorded is a few "
        "milliseconds off (about 8 to 15 ms per press): a few long presses repeat better than many short ones."
    )
    , BUTTON_NAMES(button_names_text(game))
    , SHARE(
        game,
        [this]{ return shared_page(); },
        [this](const MacroPage& page){ fill_in(page); }
    )
    , MODE(
        "<b>What to do:</b>",
        {
            {Mode::RECORD,      "record",       "Record"},
            {Mode::PLAY,        "play",         "Play"},
            {Mode::PLAY_LIST,   "play-list",    "Play the list"},
            {Mode::PLAY_STEPS,  "play-steps",   "Play the steps with pictures"},
            {Mode::SHOW,        "show",         "Show the steps in the log"},
            {Mode::SAVE_GOAL,   "save-goal",    "Save the screen as the goal"},
            {Mode::TITAN_TWO,   "titan-two",    "Write a script for a Titan Two"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Mode::RECORD
    )
    , NAME(
        false,
        "<b>Name of the macro:</b><br>It is kept in the folder UserSettings/Macros.",
        LockMode::LOCK_WHILE_RUNNING,
        "My macro",
        "My macro"
    )
    , OVERWRITE(
        "<b>Record over a macro with this name:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RECORD_SECONDS(
        "<b>Stop recording after (seconds):</b><br>0: when you press Stop.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 3600
    )
    , LOOPS(
        "<b>Rounds to play:</b><br>0: until you press Stop.",
        LockMode::UNLOCK_WHILE_RUNNING,
        1, 0
    )
    , PAUSE_MS(
        "<b>Pause between two rounds (ms):</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 600000
    )
    , SPEED(
        "<b>Speed (%):</b><br>100: as recorded. 200: twice as fast.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 10, 1000
    )
    , UNTIL(
        "<b>Stop playing:</b>",
        {
            {Until::ROUNDS, "rounds",   "After the rounds"},
            {Until::GOAL,   "goal",     "As soon as the screen looks like the goal picture"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Until::ROUNDS
    )
    , GOAL_DIFFERENCE(
        "<b>The screen looks like the goal when at most this part of it differs (%):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 100
    )
    , GOAL_PART(
        "Save the goal with a box: only that part of the screen is compared (drag it on the video)",
        overlay
    )
    , LIST(
        "List of steps:",
        {
            ControllerClass::NintendoSwitch_ProController,
            ControllerClass::NintendoSwitch_LeftJoycon,
            ControllerClass::NintendoSwitch_RightJoycon,
        }
    )
{
    PA_ADD_OPTION(HOW_TO);
    PA_ADD_OPTION(BUTTON_NAMES);
    PA_ADD_OPTION(SHARE);
    PA_ADD_OPTION(MODE);
    PA_ADD_OPTION(NAME);
    PA_ADD_OPTION(OVERWRITE);
    PA_ADD_OPTION(RECORD_SECONDS);
    PA_ADD_OPTION(LOOPS);
    PA_ADD_OPTION(PAUSE_MS);
    PA_ADD_OPTION(SPEED);
    PA_ADD_OPTION(UNTIL);
    PA_ADD_OPTION(GOAL_DIFFERENCE);
    PA_ADD_OPTION(GOAL_PART);
    PA_ADD_OPTION(STEPS);
    PA_ADD_OPTION(LIST);

    Macro::on_config_value_changed(this);
    MODE.add_listener(*this);
}
Macro::~Macro(){
    MODE.remove_listener(*this);
}

void Macro::on_config_value_changed(void*){
    STEPS.set_visibility(
        MODE == Mode::PLAY_STEPS ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
}


MacroPage Macro::shared_page() const{
    MacroPage page;
    page.what = MODE == Mode::PLAY_STEPS ? MacroPage::What::STEPS : MacroPage::What::MACRO;
    page.name = NAME;
    page.rounds = LOOPS;
    page.pause_ms = PAUSE_MS;
    page.speed = SPEED;
    page.until_goal = UNTIL == Until::GOAL;
    page.difference = GOAL_DIFFERENCE;
    page.steps = STEPS.steps();
    return page;
}
void Macro::fill_in(const MacroPage& page){
    //  A table that does not use the name of the page comes without one.
    if (!page.name.empty()){
        NAME.set(page.name);
    }
    if (page.has_settings){
        LOOPS.set(page.rounds);
        PAUSE_MS.set(page.pause_ms);
        SPEED.set(page.speed);
    }
    //  Without a goal picture in the file there is nothing to stop at.
    UNTIL.set(page.until_goal ? Until::GOAL : Until::ROUNDS);
    //  The user's own table compares its pictures with it too: a macro without a
    //  picture leaves it alone.
    if (page.until_goal || page.what == MacroPage::What::STEPS){
        GOAL_DIFFERENCE.set(page.difference);
    }
    if (page.what == MacroPage::What::STEPS){
        STEPS.set_steps(page.steps);
        MODE.set(Mode::PLAY_STEPS);
    }else{
        MODE.set(Mode::PLAY);
    }
}


void Macro::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    switch ((Mode)MODE){
    case Mode::RECORD:
        record(env, scope);
        return;
    case Mode::PLAY:
        play(env, scope);
        return;
    case Mode::PLAY_LIST:
        play_list(env, scope);
        return;
    case Mode::PLAY_STEPS:
        play_with_pictures(env, scope);
        return;
    case Mode::SHOW:
        show(env);
        return;
    case Mode::SAVE_GOAL:
        save_goal(env);
        return;
    case Mode::TITAN_TWO:
        export_titan_two(env);
        return;
    }
}


void Macro::on_command_input(WallClock timestamp, const ControllerState& state){
    JsonValue json = state.to_json();
    std::lock_guard<std::mutex> lg(m_lock);
    m_history.push_back(Snapshot{timestamp, std::move(json)});
}


JsonValue Macro::recording_to_json(ControllerClass controller_class){
    std::vector<Snapshot> history;
    {
        std::lock_guard<std::mutex> lg(m_lock);
        history = std::move(m_history);
        m_history.clear();
    }

    //  Each change of what is held is a step that lasts until the next change.
    //  The times are counted from the start and rounded then, so that the
    //  rounding does not add up (as Record Keyboard Controller does).
    JsonArray steps;
    if (history.size() >= 2){
        const WallClock start = history[0].time;
        auto since_start = [&](WallClock time){
            return std::chrono::round<std::chrono::milliseconds>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(time - start)
            );
        };
        size_t previous = 0;
        for (size_t i = 1; i < history.size(); i++){
            const JsonObject& now = history[i].state.to_object_throw();
            const JsonObject& before = history[previous].state.to_object_throw();
            if (now == before){
                continue;
            }
            JsonObject step = before.clone();
            step["ms"] = (int64_t)(since_start(history[i].time) - since_start(history[previous].time)).count();
            steps.push_back(std::move(step));
            previous = i;
        }
    }

    JsonObject out;
    out["controller_class"] = CONTROLLER_CLASS_STRINGS().get_string(controller_class);
    out["console"] = game_profile(m_game).console;
    out["game"] = game_profile(m_game).title;
    out["history"] = JsonValue(std::move(steps));
    return out;
}


void Macro::record(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    const std::string name = NAME;
    if (macro_file_name(name).empty()){
        throw UserSetupError(env.logger(), "Give the macro a name first.");
    }
    const std::string path = macro_path(name);
    if (Filesystem::exists(Filesystem::Path(path)) && !OVERWRITE){
        throw UserSetupError(
            env.logger(),
            "There is a macro with this name already (" + path + "). Choose another name, or tick "
            "\"Record over a macro with this name\"."
        );
    }
    Filesystem::create_directories(Filesystem::Path(SETTINGS_PATH() + "Macros/"));

    AbstractController& controller = env.console.controller();
    const ControllerClass controller_class = controller.controller_class();
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_history.clear();
    }

    Macro_Descriptor::Stats& stats = env.current_stats<Macro_Descriptor::Stats>();
    auto save = [&]{
        controller.remove_input_sniffer(*this);
        JsonValue json = recording_to_json(controller_class);
        const size_t count = json.to_object_throw().get_array_throw("history").size();
        stats.steps = count;
        env.update_stats();
        if (count == 0){
            env.log("Nothing was pressed: no macro saved.", COLOR_ORANGE);
            return;
        }
        json.dump(path);
        env.log("Macro saved: " + path + " (" + std::to_string(count) + " steps).", COLOR_BLUE);
    };

    env.log(
        "Recording \"" + name + "\". Play with the keyboard or a controller of the computer; Stop ends it.",
        COLOR_BLUE
    );
    controller.add_input_sniffer(*this);
    try{
        if (RECORD_SECONDS > 0){
            scope.wait_for(std::chrono::seconds(RECORD_SECONDS));
        }else{
            scope.wait_until_cancel();
        }
    }catch (...){
        save();
        throw;
    }
    save();
}


namespace{

template <typename State>
uint64_t play_steps(
    AbstractControllerContext& context, const JsonArray& steps, uint32_t speed
){
    State state;
    uint64_t played = 0;
    for (const JsonValue& item : steps){
        const JsonObject& step = item.to_object_throw();
        uint64_t ms = 0;
        if (!step.read_integer(ms, "ms") && !step.read_integer(ms, "duration_in_ms")){
            throw JsonParseException("", "ms");
        }
        const std::chrono::milliseconds duration = scaled_ms(ms, speed);
        if (duration.count() == 0){
            continue;
        }
        state.load_json(step);
        //  Not logged: a line per step slows a fast macro down.
        state.execute(&context, false, context.controller(), duration);
        played++;
    }
    return played;
}

//  The steps of a macro with the controller in use.
uint64_t play_steps(AbstractControllerContext& context, const JsonArray& steps, uint32_t speed){
    switch (context.controller().controller_class()){
    case ControllerClass::HID_Keyboard:
        return play_steps<KeyboardMacroState>(context, steps, speed);
    case ControllerClass::NintendoSwitch_ProController:
        return play_steps<ProControllerState>(context, steps, speed);
    default:
        return play_steps<JoyconState>(context, steps, speed);
    }
}

//  Lets go of everything: what is held when a round ends or is cut short.
void release_all(AbstractControllerContext& context, std::chrono::milliseconds duration){
    const ControllerClass type = context.controller().controller_class();
    if (type == ControllerClass::HID_Keyboard){
        KeyboardMacroState().execute(&context, false, context.controller(), duration);
    }else if (type == ControllerClass::NintendoSwitch_ProController){
        ProControllerState().execute(&context, false, context.controller(), duration);
    }else{
        JoyconState().execute(&context, false, context.controller(), duration);
    }
}

//  A part of the screen has fewer cells than the whole screen when it is
//  small: a cell is at least this many pixels each way, so that the noise of
//  the video does not make it differ.
const double PART_CELL = 6;
//  The smallest part, in pixels each way: 2 x 2 cells.
const double PART_LEAST = 2 * PART_CELL;
//  A width of 12 pixels that comes from two corners can be 11.9999999.
const double PIXEL_SLACK = 0.001;

//  How many cells fit in so many pixels.
size_t part_cells(double pixels, int most){
    return (size_t)std::clamp((pixels + PIXEL_SLACK) / PART_CELL, 1.0, (double)most);
}

//  A part of a picture in small, as screen_thumb() makes it of the whole one.
//  A pixel on the edge of two cells counts in both for its share, so that the
//  same part has the same cells in a picture of another resolution.
ClaudePlays::ScreenThumb part_thumb(
    const ImageViewRGB32& picture, const ImageFloatBox& part, size_t columns, size_t rows
){
    ClaudePlays::ScreenThumb thumb;
    const double width = (double)picture.width();
    const double height = (double)picture.height();
    const double cell_width = width * part.width / (double)columns;
    const double cell_height = height * part.height / (double)rows;
    //  At least ten pixels each way of a large cell: plenty for an average.
    const size_t step = (size_t)std::max(std::min(cell_width, cell_height) / 10, 1.0);
    for (size_t row = 0; row < rows; row++){
        const double y0 = height * part.y + cell_height * (double)row;
        const double y1 = std::min(y0 + cell_height, height);
        for (size_t column = 0; column < columns; column++){
            const double x0 = width * part.x + cell_width * (double)column;
            const double x1 = std::min(x0 + cell_width, width);
            double red = 0;
            double green = 0;
            double blue = 0;
            double total = 0;
            for (size_t y = (size_t)y0; (double)y < y1; y += step){
                const double high = std::min((double)y + 1, y1) - std::max((double)y, y0);
                for (size_t x = (size_t)x0; (double)x < x1; x += step){
                    const double share = high * (std::min((double)x + 1, x1) - std::max((double)x, x0));
                    const uint32_t pixel = picture.pixel(x, y);
                    red += share * (double)((pixel >> 16) & 0xff);
                    green += share * (double)((pixel >> 8) & 0xff);
                    blue += share * (double)(pixel & 0xff);
                    total += share;
                }
            }
            if (total <= 0){
                total = 1;
            }
            thumb.cells.push_back((uint8_t)(red / total + 0.5));
            thumb.cells.push_back((uint8_t)(green / total + 0.5));
            thumb.cells.push_back((uint8_t)(blue / total + 0.5));
        }
    }
    return thumb;
}

//  Why this part of a picture of this size is no good to compare, or empty.
std::string part_problem(const ImageFloatBox& part, const std::string& picture, size_t width, size_t height){
    const double part_width = part.width * (double)width + PIXEL_SLACK;
    const double part_height = part.height * (double)height + PIXEL_SLACK;
    if (part_width >= PART_LEAST && part_height >= PART_LEAST){
        return "";
    }
    return
        "The box to compare with the goal is too small: " +
        tostr_fixed(std::floor(part_width), 0) + " x " + tostr_fixed(std::floor(part_height), 0) + " pixels of " + picture + " (" +
        std::to_string(width) + " x " + std::to_string(height) + "), and it takes at least " +
        tostr_fixed(PART_LEAST, 0) + " x " + tostr_fixed(PART_LEAST, 0) +
        ". Drag a larger box on the video, and save the goal again.";
}

bool is_whole_screen(const ImageFloatBox& part){
    return part.x <= 0 && part.y <= 0 && part.width >= 1 && part.height >= 1;
}

//  Within the screen, but for the last digits of numbers typed by hand. (One
//  without a size too: that is for part_problem().)
bool is_on_screen(const ImageFloatBox& part){
    const double most = 1.000001;
    return
        part.x >= 0 && part.y >= 0 && part.width >= 0 && part.height >= 0 &&
        part.x + part.width <= most && part.y + part.height <= most;
}

//  A part in words, for the log.
std::string part_text(const ImageFloatBox& part){
    if (is_whole_screen(part)){
        return "the whole screen";
    }
    return
        "the box x " + tostr_fixed_no_trailing_zero(part.x, 3) + ", y " + tostr_fixed_no_trailing_zero(part.y, 3) +
        ", width " + tostr_fixed_no_trailing_zero(part.width, 3) + ", height " + tostr_fixed_no_trailing_zero(part.height, 3);
}

//  Reads a goal picture. A file that is no good: no picture.
ImageRGB32 read_goal_picture(const std::string& path){
    try{
        return ImageRGB32(path);
    }catch (const FileException&){
    }catch (const std::exception&){
        //  OpenCV, of an empty file.
    }
    return ImageRGB32();
}

//  Reads the box of a goal picture. Why it is no good, or empty. (The numbers
//  of a JSON file have a "." on every system.)
std::string read_goal_box(const std::string& path, ImageFloatBox& part){
    std::string text;
    if (!file_to_string(path, text)){
        return "it cannot be opened";
    }
    const JsonValue json = parse_json(text);
    const JsonObject* file = json.to_object();
    if (file == nullptr ||
        !file->read_float(part.x, "x") || !file->read_float(part.y, "y") ||
        !file->read_float(part.width, "width") || !file->read_float(part.height, "height")
    ){
        return "it does not have the four numbers x, y, width and height";
    }
    if (!is_on_screen(part)){
        return "its box is not within the screen (x, y, width and height are parts of it, from 0 to 1)";
    }
    part.width = std::min(part.width, 1 - part.x);
    part.height = std::min(part.height, 1 - part.y);
    return "";
}

//  What to say when the box of the option is not the one that was saved with
//  the goal, or empty.
std::string unused_box_text(const ImageFloatBox& drawn, const ImageFloatBox& saved){
    //  Half a pixel of a screen of 1080p, and no difference in part_text().
    const double same = 0.0005;
    if (std::abs(drawn.x - saved.x) < same && std::abs(drawn.y - saved.y) < same &&
        std::abs(drawn.width - saved.width) < same && std::abs(drawn.height - saved.height) < same
    ){
        return "";
    }
    return
        "The box you drew is not used: this goal was saved with " + part_text(saved) + ". To use your box, pick "
        "\"Save the screen as the goal\" again while the screen shows the goal.";
}

}


std::string macro_goal_path(const std::string& name){
    return SETTINGS_PATH() + "Macros/" + macro_file_name(name) + ".png";
}
std::string macro_goal_box_path(const std::string& name){
    return SETTINGS_PATH() + "Macros/" + macro_file_name(name) + ".goal.json";
}


MacroGoal load_macro_goal(Logger& logger, const std::string& name, const ImageViewRGB32& screen){
    if (macro_file_name(name).empty()){
        throw UserSetupError(logger, "The goal picture has no name. Give the macro a name first.");
    }
    const std::string path = macro_goal_path(name);
    if (!Filesystem::exists(Filesystem::Path(path))){
        throw UserSetupError(
            logger,
            "There is no goal picture for \"" + name + "\" yet (" + path + "). Pick \"Save the screen as the goal\" "
            "while the screen shows it."
        );
    }
    MacroGoal goal;
    goal.picture = read_goal_picture(path);
    if (!ClaudePlays::screen_thumb(goal.picture).valid()){
        throw UserSetupError(logger, "The goal picture could not be read: " + path);
    }
    const std::string box_path = macro_goal_box_path(name);
    if (Filesystem::exists(Filesystem::Path(box_path))){
        const std::string problem = read_goal_box(box_path, goal.part);
        if (!problem.empty()){
            throw UserSetupError(
                logger,
                "The box file of the goal picture cannot be used (" + box_path + "): " + problem + ". Save the "
                "goal again, or delete this file to compare the whole screen."
            );
        }
    }
    std::string problem = part_problem(goal.part, "the goal picture", goal.picture.width(), goal.picture.height());
    if (problem.empty() && screen){
        problem = part_problem(goal.part, "the video", screen.width(), screen.height());
    }
    if (!problem.empty()){
        throw UserSetupError(logger, "The goal picture of \"" + name + "\": " + problem);
    }
    if (!is_whole_screen(goal.part)){
        logger.log(
            "Only a part of the screen is compared with the goal of \"" + name + "\": " + part_text(goal.part) + ".",
            COLOR_BLUE
        );
    }
    return goal;
}


namespace{

//  Tries a step with a file for half a second: on Windows the virus scanner or
//  the search can hold a file for a moment, and it cannot be renamed or
//  removed then. False: it stays that way.
bool file_step(const std::function<void(std::error_code&)>& step){
    for (int attempt = 0; attempt < 10; attempt++){
        if (attempt > 0){
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        std::error_code error;
        step(error);
        if (!error){
            return true;
        }
    }
    return false;
}
bool rename_file(const Filesystem::Path& from, const Filesystem::Path& to){
    return file_step([&](std::error_code& error){ Filesystem::rename(from, to, error); });
}
bool remove_file(const Filesystem::Path& path){
    return file_step([&](std::error_code& error){ Filesystem::remove(path, error); });
}

}


void save_macro_goal(
    Logger& logger, const std::string& name, const ImageViewRGB32& screen, const ImageFloatBox& part
){
    if (macro_file_name(name).empty()){
        throw UserSetupError(logger, "Give the macro a name first.");
    }
    const std::string problem = is_on_screen(part)
        ? part_problem(part, "the video", screen.width(), screen.height())
        : "The box to compare with the goal is not within the screen.";
    if (!problem.empty()){
        throw UserSetupError(logger, problem);
    }

    const Filesystem::Path picture(macro_goal_path(name));
    const Filesystem::Path box(macro_goal_box_path(name));
    const Filesystem::Path new_picture(Filesystem::unique_temp_path(picture).string() + ".png");
    const Filesystem::Path new_box = Filesystem::unique_temp_path(box);
    auto fail = [&](const Filesystem::Path& path, const std::string& more = ""){
        remove_file(new_picture);
        remove_file(new_box);
        throw UserSetupError(
            logger, "The goal could not be saved, as this file cannot be written: " + path.string() + more
        );
    };

    //  Both are written under another name first, and read back: when that
    //  fails (a full disk, which is not always noticed while writing), the old
    //  goal is still there, whole.
    const bool whole = is_whole_screen(part);
    const bool had_picture = Filesystem::exists(picture);
    if (had_picture && !Filesystem::is_regular_file(picture)){
        fail(picture);
    }
    if (!screen.save(new_picture.string()) || !read_goal_picture(new_picture.string())){
        fail(picture);
    }
    if (!whole){
        JsonObject file;
        file["x"] = part.x;
        file["y"] = part.y;
        file["width"] = part.width;
        file["height"] = part.height;
        try{
            file.dump(new_box.string());
        }catch (const FileException&){
            fail(box);
        }
        ImageFloatBox written;
        if (!read_goal_box(new_box.string(), written).empty()){
            fail(box);
        }
    }

    //  When the box changes, the old picture gets another name first, and the
    //  new one gets its name last. So whatever fails, or ends the program in
    //  between, there is never a picture with the box of another.
    if (!whole || Filesystem::exists(box)){
        const Filesystem::Path old_picture = Filesystem::unique_temp_path(picture);
        if (had_picture && !rename_file(picture, old_picture)){
            fail(picture);
        }
        if (!(whole ? remove_file(box) : rename_file(new_box, box))){
            //  The box is still the old one, and gets its picture back.
            const bool back = !had_picture || rename_file(old_picture, picture);
            fail(box, back ? "" : ". The old goal is lost too: save the goal again.");
        }
        if (had_picture){
            remove_file(old_picture);
        }
    }
    if (!rename_file(new_picture, picture)){
        fail(picture, Filesystem::exists(picture) ? "" : ". There is no goal now: save it again.");
    }
    logger.log("Goal picture saved: " + picture.string() + ", to compare " + part_text(part) + ".", COLOR_BLUE);
    if (had_picture){
        logger.log(
            "It took the place of the goal picture that had this name. Give each picture a name of its own to "
            "keep both.",
            COLOR_ORANGE
        );
    }
}


double macro_goal_difference(MacroGoal& goal, const ImageViewRGB32& frame){
    if (!frame || !goal.picture){
        return MACRO_GOAL_NO_PICTURE;
    }
    const bool whole = is_whole_screen(goal.part);
    if (!whole && !part_problem(goal.part, "the video", frame.width(), frame.height()).empty()){
        //  The video became smaller: of so few pixels anything looks the same.
        return MACRO_GOAL_NO_PICTURE;
    }
    //  Of a part: the cells that fit in the smaller of the two pictures.
    const size_t columns = whole ? (size_t)ClaudePlays::ScreenThumb::WIDTH : part_cells(
        goal.part.width * (double)std::min(goal.picture.width(), frame.width()), ClaudePlays::ScreenThumb::WIDTH
    );
    const size_t rows = whole ? (size_t)ClaudePlays::ScreenThumb::HEIGHT : part_cells(
        goal.part.height * (double)std::min(goal.picture.height(), frame.height()), ClaudePlays::ScreenThumb::HEIGHT
    );
    auto in_small = [&](const ImageViewRGB32& picture){
        return whole ? ClaudePlays::screen_thumb(picture) : part_thumb(picture, goal.part, columns, rows);
    };
    if (columns != goal.columns || rows != goal.rows){
        goal.columns = columns;
        goal.rows = rows;
        goal.thumb = in_small(goal.picture);
    }
    const ClaudePlays::ScreenThumb now = in_small(frame);
    return now.valid() ? ClaudePlays::thumb_difference(now, goal.thumb) : MACRO_GOAL_NO_PICTURE;
}


namespace{

//  How close the screen came to the goal, when it was never close enough.
std::string closest_text(double closest, uint32_t allowed){
    if (closest > 1){
        return "there was no picture of the console to compare it with";
    }
    //  Rounded up: never the same number as what is allowed.
    return
        "the closest it came was " + tostr_fixed(std::ceil(closest * 1000 - 0.001) / 10, 1) +
        "% different, and at most " + std::to_string(allowed) + "% is allowed";
}

//  Stops the play when the screen looks like the goal picture.
class GoalWatcher : public VisualInferenceCallback{
public:
    GoalWatcher(MacroGoal goal, double most_difference)
        : VisualInferenceCallback("Macro goal")
        , m_goal(std::move(goal))
        , m_most_difference(most_difference)
    {}
    virtual void make_overlays(VideoOverlaySet& items) const override{
        if (!is_whole_screen(m_goal.part)){
            items.add(COLOR_RED, m_goal.part, "Compared with the goal");
        }
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
        const double difference = macro_goal_difference(m_goal, frame);
        if (difference > 1){
            return false;
        }
        m_last = difference;
        if (difference < m_closest){
            m_closest = difference;
        }
        return difference <= m_most_difference;
    }
    double last() const{ return m_last; }
    //  The smallest difference of all rounds. More than 1: no picture seen.
    double closest() const{ return m_closest; }

private:
    MacroGoal m_goal;
    const double m_most_difference;
    std::atomic<double> m_last{1.0};
    std::atomic<double> m_closest{MACRO_GOAL_NO_PICTURE};
};

}


void Macro::play_rounds(
    SingleSwitchProgramEnvironment& env, CancellableScope& scope,
    const std::function<uint64_t(AbstractControllerContext& context)>& one_round,
    const bool* stop
){
    Macro_Descriptor::Stats& stats = env.current_stats<Macro_Descriptor::Stats>();

    std::unique_ptr<GoalWatcher> watcher;
    if ((Until)UNTIL == Until::GOAL){
        const VideoSnapshot now = env.console.video().snapshot();
        MacroGoal goal = load_macro_goal(env.logger(), NAME, now ? ImageViewRGB32(*now.frame) : ImageViewRGB32());
        const std::string unused = GOAL_PART.enabled() ? unused_box_text(GOAL_PART.part(), goal.part) : "";
        if (!unused.empty()){
            env.log(unused, COLOR_ORANGE);
        }
        watcher = std::make_unique<GoalWatcher>(std::move(goal), GOAL_DIFFERENCE / 100.0);
    }
    auto log_no_goal = [&](const std::string& end){
        env.log(
            end + ", and the screen never looked like the goal: " +
            closest_text(watcher->closest(), GOAL_DIFFERENCE) + ".",
            COLOR_ORANGE
        );
    };

    for (uint32_t round = 0; LOOPS == 0 || round < LOOPS; round++){
        bool last = LOOPS != 0 && round + 1 >= LOOPS;
        uint64_t played = 0;
        auto body = [&](AbstractControllerContext& context){
            played = one_round(context);
            last = last || (stop != nullptr && *stop);
            //  Let go of everything at the end of the round, then the pause.
            release_all(context, std::chrono::milliseconds(last || PAUSE_MS == 0 ? 1 : (uint32_t)PAUSE_MS));
        };
        AbstractControllerContext context(scope, env.console.controller());
        if (watcher){
            int found = -1;
            try{
                found = run_until<AbstractControllerContext>(
                    env.console, context, std::move(body), {*watcher}
                );
            }catch (ProgramCancelledException&){
                //  Stop: with 0 rounds, the only end without the goal.
                log_no_goal("Stopped");
                throw;
            }
            if (found == 0){
                //  What was still to come is cancelled: nothing stays held.
                AbstractControllerContext after(scope, env.console.controller());
                release_all(after, std::chrono::milliseconds(1));
                after.wait_for_all_requests();
                stats.steps += played;
                stats.loops++;
                env.update_stats();
                env.log(
                    "The screen looks like the goal (picture \"" + std::string(NAME) + "\", " +
                    std::to_string((int)(watcher->last() * 100 + 0.5)) + "% differs) in round " +
                    std::to_string(round + 1) + ": stopped.",
                    COLOR_BLUE
                );
                return;
            }
        }else{
            body(context);
            context.wait_for_all_requests();
        }
        stats.steps += played;
        stats.loops++;
        env.update_stats();
        if (last){
            break;
        }
    }
    if (watcher && !(stop != nullptr && *stop)){
        log_no_goal("The rounds are over");
    }
}


//  The file of a macro, checked: it is there, it was recorded with the
//  controller in use, and it has steps.
JsonValue load_macro(Logger& logger, AbstractController& controller, const std::string& name){
    const std::string path = macro_path(name);
    if (!Filesystem::exists(Filesystem::Path(path))){
        throw UserSetupError(logger, "There is no macro with this name: " + path);
    }
    JsonValue json = load_json_file(path);
    const JsonObject& file = json.to_object_throw();
    const ControllerClass recorded = CONTROLLER_CLASS_STRINGS().get_enum(file.get_string_throw("controller_class"));
    const ControllerClass type = controller.controller_class();
    if (recorded != type){
        throw UserSetupError(
            logger,
            "The macro \"" + name + "\" was recorded with another kind of controller (" +
            CONTROLLER_CLASS_STRINGS().get_string(recorded) + "). Pick that one, or record it again."
        );
    }
    const JsonArray& steps = file.get_array_throw("history");
    if (steps.empty()){
        throw UserSetupError(logger, "The macro \"" + name + "\" has no steps.");
    }
    return json;
}
uint64_t play_macro(AbstractControllerContext& context, const JsonValue& macro, uint32_t speed_percent){
    return play_steps(context, macro.to_object_throw().get_array_throw("history"), speed_percent);
}
void release_macro(AbstractControllerContext& context, std::chrono::milliseconds duration){
    release_all(context, duration);
}


void Macro::play(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    const JsonValue json = load_macro(env.logger(), env.console.controller(), NAME);
    const JsonArray& steps = json.to_object_throw().get_array_throw("history");

    const uint32_t speed = SPEED;
    env.log(
        "Playing \"" + std::string(NAME) + "\": " + std::to_string(steps.size()) + " steps, speed " +
        std::to_string(speed) + "%.",
        COLOR_BLUE
    );
    play_rounds(env, scope, [&](AbstractControllerContext& context){
        return play_steps(context, steps, speed);
    });
}


void require_macro(SingleSwitchProgramEnvironment& env, const std::string& name){
    load_macro(env.logger(), env.console.controller(), name);
}

uint64_t play_macro_once(
    SingleSwitchProgramEnvironment& env, CancellableScope& scope,
    const std::string& name, uint32_t speed_percent
){
    const JsonValue json = load_macro(env.logger(), env.console.controller(), name);
    AbstractControllerContext context(scope, env.console.controller());
    const uint64_t played = play_macro(context, json, speed_percent);
    release_all(context, std::chrono::milliseconds(1));
    context.wait_for_all_requests();
    return played;
}


void Macro::play_list(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    if (env.console.controller().controller_class() == ControllerClass::HID_Keyboard){
        throw UserSetupError(
            env.logger(),
            "The list has the buttons of a Switch pad, and this board plays a keyboard: record a macro instead."
        );
    }
    play_rounds(env, scope, [&](AbstractControllerContext& context){
        LIST.run(context, context.controller());
        return (uint64_t)0;
    });
}


namespace{

//  The macros and pictures of the steps, read before the first press.
struct LoadedSteps{
    std::map<std::string, JsonValue> macros;
    std::map<std::string, MacroGoal> pictures;
};

//  Looks for the picture of a step, only at frames from after the start of the
//  look: a capture card that stopped sending leaves its last frame behind, and
//  the inference shows that one again and again.
class StepWatcher : public VisualInferenceCallback{
public:
    StepWatcher(MacroGoal& picture, double most_difference, WallClock start)
        : VisualInferenceCallback("Macro step")
        , m_picture(picture)
        , m_most_difference(most_difference)
        , m_start(start)
        , m_newest(WallClock::min())
        , m_least(1.0)
    {}
    virtual void make_overlays(VideoOverlaySet& items) const override{
        if (!is_whole_screen(m_picture.part)){
            items.add(COLOR_RED, m_picture.part, "Compared with the picture");
        }
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        if (timestamp < m_start){
            return false;
        }
        const double difference = macro_goal_difference(m_picture, frame);
        if (difference > 1){
            return false;
        }
        m_newest = std::max(m_newest, timestamp);
        m_least = std::min(m_least, difference);
        return difference <= m_most_difference;
    }

    //  Between two looks, not while one runs.
    bool has_frame() const{ return m_newest != WallClock::min(); }
    WallClock newest() const{ return m_newest; }
    //  The closest it came.
    double least() const{ return m_least; }

private:
    //  Only one look runs at a time.
    MacroGoal& m_picture;
    const double m_most_difference;
    const WallClock m_start;
    WallClock m_newest;
    double m_least;
};

//  Plays and looks for one round of the steps with pictures.
class ConsoleStepsHost : public MacroStepsHost{
public:
    ConsoleStepsHost(
        Logger& logger, VideoStream& console, AbstractControllerContext& context,
        const std::function<void(uint64_t)>& played,
        LoadedSteps& loaded, uint32_t speed, double most_difference,
        std::chrono::milliseconds picture_delay, WallClock& last_press
    )
        : m_logger(logger)
        , m_console(console)
        , m_context(context)
        , m_played(played)
        , m_loaded(loaded)
        , m_speed(speed)
        , m_most_difference(most_difference)
        , m_picture_delay(picture_delay)
        , m_last_press(last_press)
    {}

    virtual void play(const std::string& macro) override{
        const JsonArray& steps = m_loaded.macros.at(macro).to_object_throw().get_array_throw("history");
        const uint64_t played = play_steps(m_context, steps, m_speed);
        release_all(m_context, std::chrono::milliseconds(1));
        //  The board has the steps ahead of time: what follows is after them.
        m_context.wait_for_all_requests();
        m_last_press = current_time();
        //  Here and not at the end of the round: a round can be cut short.
        m_played(played);
    }

    virtual void pause(uint32_t seconds) override{
        m_context.wait_for(std::chrono::seconds(seconds));
    }

    virtual Look look(const std::string& picture, uint32_t seconds, bool until_stop) override{
        //  Once is a few frames, so that one bad frame does not decide it.
        const std::chrono::milliseconds ONCE(300);
        //  A capture card that is opened again (the video watchdog, or the
        //  user) gives nothing for a few seconds.
        const std::chrono::seconds NO_PICTURE(30);
        //  The picture is late: before this, it is still from before the last
        //  press.
        m_context.wait_until(m_last_press + m_picture_delay);

        const WallClock start = current_time();
        const WallClock end = until_stop
            ? WallClock::max()
            : start + std::max<std::chrono::milliseconds>(ONCE, std::chrono::seconds(seconds));
        StepWatcher watcher(m_loaded.pictures.at(picture), m_most_difference, start);

        //  In parts, to notice a picture that is gone. By the clock: a time that
        //  the user gave is not stretched for a slow computer
        //  (AIPlaysAll_WaitTimes.h).
        int found = -1;
        WallClock part = start + ONCE;
        while (true){
            found = wait_until(m_console, m_context, part, {watcher});
            if (found >= 0){
                break;
            }
            const WallClock now = current_time();
            const WallClock newest = watcher.has_frame() ? watcher.newest() : start;
            const bool alive = watcher.has_frame() && now - newest < std::chrono::seconds(2);
            if (alive && now >= end){
                break;
            }
            if (now - newest >= NO_PICTURE){
                throw UserSetupError(
                    m_logger, "There is no picture of the console: check the capture card."
                );
            }
            //  Not much shorter than a second: each part asks for a new frame,
            //  which takes a slow computer a moment.
            part = alive
                ? std::min<WallClock>(now + std::chrono::seconds(60), end)
                : now + std::chrono::seconds(1);
        }

        Look ret;
        ret.seen = found >= 0;
        ret.difference = watcher.least();
        return ret;
    }

    virtual void log(const std::string& line) override{
        m_logger.log(line);
    }

private:
    Logger& m_logger;
    VideoStream& m_console;
    AbstractControllerContext& m_context;
    const std::function<void(uint64_t)>& m_played;
    LoadedSteps& m_loaded;
    const uint32_t m_speed;
    const double m_most_difference;
    const std::chrono::milliseconds m_picture_delay;
    WallClock& m_last_press;
};

}


struct MacroStepsPlayer::Data{
    Logger& logger;
    VideoStream& console;
    const std::vector<MacroStep> steps;
    const uint32_t speed;
    const double most_difference;
    const std::chrono::milliseconds picture_delay;
    LoadedSteps loaded;
    WallClock last_press = WallClock::min();
};

MacroStepsPlayer::~MacroStepsPlayer() = default;
MacroStepsPlayer::MacroStepsPlayer(
    Logger& logger, VideoStream& console, AbstractController& controller,
    std::vector<MacroStep> steps, uint32_t speed_percent, double most_difference,
    std::chrono::milliseconds picture_delay
)
    : m_data(new Data{
        logger, console, std::move(steps), speed_percent, most_difference, picture_delay, {}
    })
{
    LoadedSteps& loaded = m_data->loaded;
    const VideoSnapshot now = console.video().snapshot();
    for (const MacroStep& step : m_data->steps){
        for (const std::string& name : step.macros()){
            if (loaded.macros.find(name) == loaded.macros.end()){
                loaded.macros.emplace(name, load_macro(logger, controller, name));
            }
        }
        if (step.looks() && loaded.pictures.find(step.picture) == loaded.pictures.end()){
            loaded.pictures.emplace(
                step.picture,
                load_macro_goal(logger, step.picture, now ? ImageViewRGB32(*now.frame) : ImageViewRGB32())
            );
        }
    }
    if (!loaded.pictures.empty() && !now){
        throw UserSetupError(logger, "There is no picture of the console: check the capture card.");
    }
}
size_t MacroStepsPlayer::macros() const{
    return m_data->loaded.macros.size();
}
size_t MacroStepsPlayer::pictures() const{
    return m_data->loaded.pictures.size();
}
MacroStepsEnd MacroStepsPlayer::play(
    AbstractControllerContext& context, const std::function<void(uint64_t)>& played, std::string& why
){
    ConsoleStepsHost host(
        m_data->logger, m_data->console, context, played,
        m_data->loaded, m_data->speed, m_data->most_difference, m_data->picture_delay, m_data->last_press
    );
    return run_macro_steps(m_data->steps, host, why);
}

std::chrono::milliseconds macro_picture_delay(GameId game){
    //  As AI Plays waits after a press.
    const ClaudePlays::InputTiming& timing = ClaudePlays::console_traits(game_profile(game).console).timing;
    return std::chrono::milliseconds(timing.settle_ms + timing.video_delay_ms);
}
std::string macro_steps_problem(const std::vector<MacroStep>& steps){
    return macro_steps_problem(
        steps,
        [](const std::string& name){
            return !macro_file_name(name).empty() && Filesystem::exists(Filesystem::Path(macro_path(name)));
        },
        [](const std::string& name){
            return !macro_file_name(name).empty() && Filesystem::exists(Filesystem::Path(macro_goal_path(name)));
        }
    );
}


void Macro::play_with_pictures(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    const std::vector<MacroStep> steps = STEPS.steps();
    const std::string problem = macro_steps_problem(steps);
    if (!problem.empty()){
        throw UserSetupError(env.logger(), problem);
    }

    if ((Until)UNTIL == Until::GOAL && !Filesystem::exists(Filesystem::Path(macro_goal_path(NAME)))){
        //  Not a picture of the table: say which option asks for it.
        throw UserSetupError(
            env.logger(),
            "\"Stop playing\" looks for the goal picture \"" + std::string(NAME) + "\" (the name at \"Name of the "
            "macro\"), and there is none yet. Pick \"Save the screen as the goal\" and press Start while the screen "
            "shows it, or set \"Stop playing\" to \"After the rounds\"."
        );
    }

    const uint32_t speed = SPEED;
    MacroStepsPlayer player(
        env.logger(), env.console, env.console.controller(),
        steps, speed, GOAL_DIFFERENCE / 100.0, macro_picture_delay(m_game)
    );
    env.log(
        "Playing the steps with pictures (rows: " + std::to_string(steps.size()) + ", macros: " +
        std::to_string(player.macros()) + ", pictures: " + std::to_string(player.pictures()) +
        "), speed " + std::to_string(speed) + "%.",
        COLOR_BLUE
    );
    const auto count_steps = [&](uint64_t played){
        env.current_stats<Macro_Descriptor::Stats>().steps += played;
        env.update_stats();
    };
    bool stop = false;
    play_rounds(env, scope, [&](AbstractControllerContext& context){
        std::string why;
        switch (player.play(context, count_steps, why)){
        case MacroStepsEnd::ROUND_OVER:
            break;
        case MacroStepsEnd::STOP_SEEN:
            env.log(why + " Stopped.", COLOR_BLUE);
            stop = true;
            break;
        case MacroStepsEnd::NOT_SEEN:
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                why + " The option \"The screen looks like the goal\" allows " + std::to_string(GOAL_DIFFERENCE) +
                "%: raise it if this was the right screen, or give the step more seconds."
            );
        }
        //  The host counted the steps.
        return (uint64_t)0;
    }, &stop);
}


void Macro::save_goal(SingleSwitchProgramEnvironment& env){
    const VideoSnapshot snapshot = env.console.video().snapshot();
    if (!snapshot){
        throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
    }
    save_macro_goal(env.logger(), NAME, *snapshot.frame, GOAL_PART.part());
}




namespace{

//  The inputs of a Titan Two by the places of a Switch pad (its own names:
//  BUTTON_15 is the right face button, CIRCLE, B on an Xbox, A on a Switch).
struct TitanInput{
    Button button;
    const char* name;
};
const TitanInput TITAN_BUTTONS[] = {
    {BUTTON_HOME,    "BUTTON_1"},
    {BUTTON_MINUS,   "BUTTON_2"},
    {BUTTON_PLUS,    "BUTTON_3"},
    {BUTTON_R,       "BUTTON_4"},
    {BUTTON_ZR,      "BUTTON_5"},
    {BUTTON_RCLICK,  "BUTTON_6"},
    {BUTTON_L,       "BUTTON_7"},
    {BUTTON_ZL,      "BUTTON_8"},
    {BUTTON_LCLICK,  "BUTTON_9"},
    {BUTTON_UP,      "BUTTON_10"},
    {BUTTON_DOWN,    "BUTTON_11"},
    {BUTTON_LEFT,    "BUTTON_12"},
    {BUTTON_RIGHT,   "BUTTON_13"},
    {BUTTON_X,       "BUTTON_14"},
    {BUTTON_A,       "BUTTON_15"},
    {BUTTON_B,       "BUTTON_16"},
    {BUTTON_Y,       "BUTTON_17"},
    {BUTTON_CAPTURE, "BUTTON_18"},
};
//  The sticks: STICK_1 is the right one, STICK_2 the left; y is down.
const char* const TITAN_STICKS[] = {"STICK_2_X", "STICK_2_Y", "STICK_1_X", "STICK_1_Y"};

//  The d-pad as the four buttons it presses.
Button dpad_buttons(DpadPosition dpad){
    switch (dpad){
    case DPAD_UP:           return BUTTON_UP;
    case DPAD_UP_RIGHT:     return BUTTON_UP | BUTTON_RIGHT;
    case DPAD_RIGHT:        return BUTTON_RIGHT;
    case DPAD_DOWN_RIGHT:   return BUTTON_DOWN | BUTTON_RIGHT;
    case DPAD_DOWN:         return BUTTON_DOWN;
    case DPAD_DOWN_LEFT:    return BUTTON_DOWN | BUTTON_LEFT;
    case DPAD_LEFT:         return BUTTON_LEFT;
    case DPAD_UP_LEFT:      return BUTTON_UP | BUTTON_LEFT;
    default:                return BUTTON_NONE;
    }
}

//  One step as the values of the Titan Two's inputs (-100 to 100), by the
//  places of TITAN_BUTTONS and then TITAN_STICKS.
std::vector<double> titan_values(const JsonObject& step){
    std::vector<double> values(std::size(TITAN_BUTTONS) + std::size(TITAN_STICKS), 0.0);
    if (step.get_boolean_default("is_neutral", false)){
        return values;
    }
    Button held = BUTTON_NONE;
    std::string text;
    if (step.read_string(text, "buttons") && !text.empty()){
        held = string_to_button(text, " ");
    }
    if (step.read_string(text, "dpad") && !text.empty()){
        held |= dpad_buttons(string_to_dpad(text));
    }
    for (size_t c = 0; c < std::size(TITAN_BUTTONS); c++){
        if ((held & TITAN_BUTTONS[c].button) != 0){
            values[c] = 100.0;
        }
    }
    double x, y;
    const size_t at = std::size(TITAN_BUTTONS);
    if (read_stick(step, "lxf", "lyf", x, y)){
        values[at + 0] = std::clamp(x, -1.0, 1.0) * 100.0;
        values[at + 1] = -std::clamp(y, -1.0, 1.0) * 100.0;
    }
    if (read_stick(step, "rxf", "ryf", x, y)){
        values[at + 2] = std::clamp(x, -1.0, 1.0) * 100.0;
        values[at + 3] = -std::clamp(y, -1.0, 1.0) * 100.0;
    }
    return values;
}

const char* titan_name(size_t c){
    return c < std::size(TITAN_BUTTONS) ? TITAN_BUTTONS[c].name : TITAN_STICKS[c - std::size(TITAN_BUTTONS)];
}

std::string titan_number(double value){
    char text[32];
    snprintf(text, sizeof(text), "%.1f", std::round(value * 10.0) / 10.0 + 0.0);
    return text;
}

//  A wait in the combo, in parts of at most 4 seconds.
void titan_wait(std::string& out, uint64_t ms){
    while (ms > 0){
        const uint64_t part = std::min<uint64_t>(ms, 4000);
        out += "    wait(" + std::to_string(part) + ");\n";
        ms -= part;
    }
}

}

std::string titan_two_script(
    const std::string& name, const JsonArray& steps,
    uint32_t speed_percent, uint32_t rounds, uint32_t pause_ms
){
    //  The inputs that some step uses: those are set in every step (to 0
    //  when let go), the others stay with the pad in the Titan Two.
    std::vector<std::vector<double>> values;
    std::vector<uint64_t> times;
    std::vector<bool> used(std::size(TITAN_BUTTONS) + std::size(TITAN_STICKS), false);
    bool any = false;
    for (const JsonValue& item : steps){
        const JsonObject* step = item.to_object();
        if (step == nullptr){
            continue;
        }
        values.push_back(titan_values(*step));
        uint64_t ms = 0;
        if (!step->read_integer(ms, "ms")){
            step->read_integer(ms, "duration_in_ms");
        }
        times.push_back((uint64_t)scaled_ms(ms, speed_percent).count());
        for (size_t c = 0; c < used.size(); c++){
            if (std::abs(values.back()[c]) >= 0.05){
                used[c] = true;
                any = true;
            }
        }
    }
    if (!any){
        return std::string();
    }
    std::string safe;
    for (char ch : name){
        safe += (ch == '"' || ch == '\\' || ch == '\n' || ch == '\r') ? '_' : ch;
    }
    uint64_t total = 0;
    for (uint64_t ms : times){
        total += ms;
    }

    std::string out;
    out += "#pragma METAINFO(\"" + safe + "\", 1, 0, \"AIPlaysAll\")\n";
    out += "\n";
    out += "//  Made by AIPlaysAll from its macro \"" + safe + "\": " + std::to_string(times.size()) + (times.size() == 1 ? " step, " : " steps, ") +
        std::to_string(total) + " ms a round, at a speed of " + std::to_string(speed_percent) + "%.\n";
    out += "//  Hold ZL (LT, L2) and press MINUS (VIEW, SHARE) to start it; the same again stops it.\n";
    out += "//  " + (rounds == 0 ? std::string("It plays until it is stopped") : "It plays " + std::to_string(rounds) + " round" + (rounds == 1 ? "" : "s")) +
        ", " + std::to_string(pause_ms) + " ms apart. The buttons are by their places on the pad.\n";
    out += "\n";
    out += "int playing = 0;\n";
    out += "int rounds = 0;\n";
    out += "\n";
    out += "main {\n";
    out += "    if (get_actual(BUTTON_8)) {\n";
    out += "        set_val(BUTTON_2, 0.0);\n";
    out += "        if (event_active(BUTTON_2)) {\n";
    out += "            if (playing) {\n";
    out += "                playing = 0;\n";
    out += "                combo_stop(AIPlaysAllMacro);\n";
    out += "            } else {\n";
    out += "                playing = 1;\n";
    out += "                rounds = 0;\n";
    out += "            }\n";
    out += "        }\n";
    out += "    }\n";
    out += "    if (playing && !combo_running(AIPlaysAllMacro)) {\n";
    if (rounds > 0){
        out += "        if (rounds >= " + std::to_string(rounds) + ") {\n";
        out += "            playing = 0;\n";
        out += "        } else {\n";
        out += "            rounds = rounds + 1;\n";
        out += "            combo_run(AIPlaysAllMacro);\n";
        out += "        }\n";
    }else{
        out += "        combo_run(AIPlaysAllMacro);\n";
    }
    out += "    }\n";
    out += "}\n";
    out += "\n";
    out += "combo AIPlaysAllMacro {\n";
    for (size_t s = 0; s < values.size(); s++){
        for (size_t c = 0; c < used.size(); c++){
            if (used[c]){
                out += "    set_val(" + std::string(titan_name(c)) + ", " + titan_number(values[s][c]) + ");\n";
            }
        }
        titan_wait(out, times[s]);
    }
    //  Everything let go, and the pause before the next round.
    for (size_t c = 0; c < used.size(); c++){
        if (used[c]){
            out += "    set_val(" + std::string(titan_name(c)) + ", 0.0);\n";
        }
    }
    titan_wait(out, std::max<uint64_t>(pause_ms, 10));
    out += "}\n";
    return out;
}


void Macro::export_titan_two(SingleSwitchProgramEnvironment& env){
    const std::string path = macro_path(NAME);
    if (!Filesystem::exists(Filesystem::Path(path))){
        throw UserSetupError(env.logger(), "There is no macro with this name: " + path);
    }
    const JsonValue json = load_json_file(path);
    const JsonObject& file = json.to_object_throw();
    const ControllerClass recorded = CONTROLLER_CLASS_STRINGS().get_enum(file.get_string_throw("controller_class"));
    if (recorded != ControllerClass::NintendoSwitch_ProController){
        throw UserSetupError(
            env.logger(),
            "A Titan Two plays a whole pad: only a macro of a Pro Controller (or NS1: Wired Controller) can be "
            "written for it. This one is of " + CONTROLLER_CLASS_STRINGS().get_string(recorded) + "."
        );
    }
    const JsonArray& steps = file.get_array_throw("history");
    const std::string script = titan_two_script(NAME, steps, SPEED, LOOPS, PAUSE_MS);
    if (script.empty()){
        throw UserSetupError(env.logger(), "This macro presses nothing: there is nothing to write.");
    }
    std::string out_path = path;
    if (out_path.size() > 5 && out_path.compare(out_path.size() - 5, 5, ".json") == 0){
        out_path.resize(out_path.size() - 5);
    }
    out_path += ".gpc";
    QFile out(QString::fromStdString(out_path));
    const QByteArray bytes = QByteArray::fromStdString(script);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(bytes) != bytes.size()){
        throw UserSetupError(env.logger(), "The script could not be written: " + out_path);
    }
    env.log(
        "Written: " + out_path + ". Open it in Gtuner IV, put it in a slot of the Titan Two, and hold ZL and "
        "press MINUS on the pad in the Titan Two to start it (experimental: check that it compiles).",
        COLOR_BLUE
    );
}


void Macro::show(SingleSwitchProgramEnvironment& env){
    const std::string path = macro_path(NAME);
    if (!Filesystem::exists(Filesystem::Path(path))){
        throw UserSetupError(env.logger(), "There is no macro with this name: " + path);
    }
    const JsonValue json = load_json_file(path);
    const JsonArray& steps = json.to_object_throw().get_array_throw("history");
    const PadKind pad = game_profile(m_game).pad;
    uint64_t total = 0;
    size_t index = 0;
    for (const JsonValue& item : steps){
        const JsonObject& step = item.to_object_throw();
        env.log(std::to_string(++index) + ". " + describe_step(pad, step));
        uint64_t ms = 0;
        if (step.read_integer(ms, "ms") || step.read_integer(ms, "duration_in_ms")){
            total += ms;
        }
    }
    env.log(
        "\"" + std::string(NAME) + "\": " + std::to_string(steps.size()) + " steps, " +
        std::to_string(total) + " ms in all.",
        COLOR_BLUE
    );
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_TitanTwo : public UnitTest{
public:
    Test_TitanTwo()
        : UnitTest("AIPlaysAll::Macro - a macro as a script for a Titan Two")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        JsonArray steps;
        {
            JsonObject step;
            step["buttons"] = "A";
            step["dpad"] = "up-right";
            step["ms"] = (int64_t)120;
            steps.push_back(std::move(step));
        }
        {
            JsonObject step;
            step["lxf"] = 1.0;
            step["lyf"] = 1.0;
            step["ms"] = (int64_t)9000;
            steps.push_back(std::move(step));
        }
        const std::string script = titan_two_script("Test \"one\"", steps, 100, 3, 500);
        const auto has = [&](const std::string& text){
            return script.find(text) != std::string::npos;
        };
        check(has("#pragma METAINFO(\"Test _one_\", 1, 0, \"AIPlaysAll\")"), "the name, without its quotes");
        check(has("combo AIPlaysAllMacro {"), "one combo");
        //  A of a Switch is the right face button: BUTTON_15. Up-right is UP and RIGHT.
        check(has("    set_val(BUTTON_10, 100.0);\n    set_val(BUTTON_13, 100.0);\n    set_val(BUTTON_15, 100.0);\n"), "A and the d-pad");
        check(has("    wait(120);\n"), "the first step's time");
        //  The left stick up and right: STICK_2, with y down.
        check(has("    set_val(STICK_2_X, 100.0);\n    set_val(STICK_2_Y, -100.0);\n"), "the stick");
        check(has("    set_val(BUTTON_15, 0.0);"), "A let go in the next step");
        check(has("    wait(4000);\n    wait(4000);\n    wait(1000);\n"), "a long wait in parts");
        check(has("    wait(500);\n}"), "the pause at the end of a round");
        check(has("if (rounds >= 3)"), "three rounds");
        check(!has("BUTTON_16"), "only the inputs the macro uses");
        check(titan_two_script("Nothing", JsonArray(), 100, 1, 0).empty(), "no steps, no script");
        check(titan_two_script("Fast", steps, 200, 0, 0).find("    wait(60);\n") != std::string::npos, "at twice the speed");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_Macro : public UnitTest{
public:
    Test_Macro()
        : UnitTest("AIPlaysAll::Macro - names, speed and the steps by the names of each console")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(macro_file_name("My macro") == "My macro", "plain name");
        check(macro_file_name("../x:y") == "___x_y", "no folders in a name");
        check(macro_file_name("  ") == "", "only spaces");
        check(macro_file_name("//") == "", "only signs");

        check(scaled_ms(100, 100).count() == 100, "speed 100");
        check(scaled_ms(100, 200).count() == 50, "speed 200");
        check(scaled_ms(100, 50).count() == 200, "speed 50");
        check(scaled_ms(1, 1000).count() == 1, "at least 1 ms");
        check(scaled_ms(0, 100).count() == 0, "a step of 0 stays 0");

        JsonObject step;
        step["buttons"] = "B";
        step["dpad"] = "up";
        step["ms"] = (int64_t)120;
        check(describe_step(PadKind::PS3_CONTROLLER, step) == "CROSS + UP, 120 ms", "PS3: " + describe_step(PadKind::PS3_CONTROLLER, step));
        check(describe_step(PadKind::XBOX360_CONTROLLER, step) == "A + UP, 120 ms", "Xbox 360: " + describe_step(PadKind::XBOX360_CONTROLLER, step));
        check(describe_step(PadKind::GAMECUBE_CONTROLLER, step) == "A + UP, 120 ms", "GameCube: " + describe_step(PadKind::GAMECUBE_CONTROLLER, step));
        check(describe_step(PadKind::PRO_CONTROLLER, step) == "B + UP, 120 ms", "Switch: " + describe_step(PadKind::PRO_CONTROLLER, step));

        JsonObject stick;
        stick["lxf"] = 1.0;
        stick["lyf"] = 1.0;
        stick["rxf"] = 0.0;
        stick["ryf"] = 1.0;
        stick["ms"] = (int64_t)300;
        check(
            describe_step(PadKind::N64_CONTROLLER, stick) == "stick up-right + C buttons up, 300 ms",
            "N64 sticks: " + describe_step(PadKind::N64_CONTROLLER, stick)
        );

        JsonObject nothing;
        nothing["ms"] = (int64_t)50;
        check(describe_step(PadKind::PS4_CONTROLLER, nothing) == "nothing, 50 ms", "nothing held");

        JsonObject start;
        start["buttons"] = "+";
        start["ms"] = (int64_t)80;
        check(describe_step(PadKind::XBOXONE_CONTROLLER, start) == "MENU, 80 ms", "Xbox One: " + describe_step(PadKind::XBOXONE_CONTROLLER, start));
        check(describe_step(PadKind::PS4_CONTROLLER, start) == "OPTIONS, 80 ms", "PS4: " + describe_step(PadKind::PS4_CONTROLLER, start));

        JsonObject keys;
        JsonArray codes;
        codes.push_back((int64_t)KEY_LEFT_SHIFT);
        codes.push_back((int64_t)KEY_TAB);
        keys["keys"] = std::move(codes);
        keys["ms"] = (int64_t)90;
        check(
            describe_step(PadKind::IPHONE_KEYBOARD, keys) == "TAB + LEFT_SHIFT, 90 ms",
            "iPhone keys: " + describe_step(PadKind::IPHONE_KEYBOARD, keys)
        );
        KeyboardMacroState back;
        back.load_json(KeyboardMacroState(std::set<KeyboardKey>{KEY_ENTER, KEY_A}).to_json());
        check(back.keys == std::vector<KeyboardKey>{KEY_A, KEY_ENTER}, "keys to a file and back");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  A screen of a game: a background that moves, and a panel in the top right
//  corner that stands still, with an icon in it or without.
const ImageFloatBox TEST_PANEL(0.85, 0.04, 0.10, 0.12);
ImageRGB32 test_screen(size_t width, size_t height, double moved, bool icon, int noise = 0){
    ImageRGB32 picture(width, height);
    //  Pixels of the panel and the icon get their share, as in a scaled video.
    auto share = [](double inside){ return std::clamp(inside + 0.5, 0.0, 1.0); };
    uint32_t random = 1;
    for (size_t row = 0; row < height; row++){
        const double y = ((double)row + 0.5) / (double)height;
        for (size_t column = 0; column < width; column++){
            const double x = ((double)column + 0.5) / (double)width;
            const double panel =
                share((double)width * std::min(x - TEST_PANEL.x, TEST_PANEL.x + TEST_PANEL.width - x)) *
                share((double)height * std::min(y - TEST_PANEL.y, TEST_PANEL.y + TEST_PANEL.height - y));
            const double from_icon = std::hypot((x - 0.90) * 16 / 9, y - 0.10);
            const double drawn = icon ? share((double)height * (0.035 - from_icon)) : 0;
            random = random * 1103515245 + 12345;
            const int off = noise == 0 ? 0 : (int)((random >> 16) % (uint32_t)(2 * noise + 1)) - noise;
            auto color = [&](double background, double of_panel, double of_icon){
                double value = background + (of_panel - background) * panel;
                value += (of_icon - value) * drawn;
                return (uint32_t)std::clamp(value + off, 0.0, 255.0);
            };
            const double wave = std::sin(12 * x + moved);
            picture.pixel(column, row) = 0xff000000 |
                (color(128 + 80 * wave, 40, 250) << 16) |
                (color(128 + 80 * std::sin(9 * y - moved), 40, 210) << 8) |
                color(128 - 60 * wave, 60, 40);
        }
    }
    return picture;
}

//  A goal without files.
MacroGoal test_goal(const ImageViewRGB32& picture, const ImageFloatBox& part){
    MacroGoal goal;
    goal.picture = picture.copy();
    goal.part = part;
    return goal;
}

//  Counts the boxes that are on the video.
struct CountingOverlay : public DummyVideoOverlay{
    virtual void add_box(const OverlayBox&) override{ boxes++; }
    virtual void remove_box(const OverlayBox&) override{ boxes--; }
    int boxes = 0;
};

class Test_MacroGoal : public UnitTest{
public:
    Test_MacroGoal()
        : UnitTest("AIPlaysAll::Macro - the goal picture against the whole screen and against a part of it")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto percent = [](double difference){ return ": " + tostr_fixed(difference * 100, 1) + "%"; };
        const ImageFloatBox whole(0, 0, 1, 1);
        const double allowed = 0.10;

        const ImageRGB32 goal = test_screen(1920, 1080, 0, true);
        const ImageRGB32 same_no_icon = test_screen(1920, 1080, 0, false);
        const ImageRGB32 moved_icon = test_screen(1920, 1080, 2, true, 12);
        const ImageRGB32 moved_no_icon = test_screen(1920, 1080, 2, false, 12);
        const ImageRGB32 small_icon = test_screen(1280, 720, 2, true, 12);
        const ImageRGB32 small_no_icon = test_screen(1280, 720, 2, false, 12);

        //  The whole screen: as it always was, and blind for the icon.
        {
            MacroGoal compared = test_goal(goal, whole);
            for (const ImageRGB32* frame : {&goal, &same_no_icon, &moved_icon, &small_icon}){
                check(
                    macro_goal_difference(compared, *frame) == ClaudePlays::thumb_difference(
                        ClaudePlays::screen_thumb(*frame), ClaudePlays::screen_thumb(goal)
                    ),
                    "the whole screen: the comparison of the small pictures of AI Plays"
                );
            }
            double difference = macro_goal_difference(compared, same_no_icon);
            check(difference > 0 && difference <= allowed, "whole screen, only the icon is missing" + percent(difference));
            difference = macro_goal_difference(compared, moved_icon);
            check(difference > allowed, "whole screen, the icon is there and the rest moved" + percent(difference));
            check(macro_goal_difference(compared, ImageViewRGB32()) > 1, "whole screen, no picture");
        }

        //  A part: the panel, a box close around the icon, and the smallest
        //  that is taken (12 x 12 pixels of 1280 x 720), of the icon's edge.
        const ImageFloatBox tight(0.88, 0.06, 0.04, 0.08);
        const ImageFloatBox smallest(0.913, 0.092, 12.01 / 1280, 12.01 / 720);
        for (const ImageFloatBox& part : {TEST_PANEL, tight, smallest}){
            const std::string name = "part " + tostr_fixed(part.width * 1920, 0) + " x " + tostr_fixed(part.height * 1080, 0);
            check(part_problem(part, "the video", 1280, 720).empty(), name + " is large enough");
            MacroGoal compared = test_goal(goal, part);
            check(macro_goal_difference(compared, goal) == 0, name + ", the goal itself");
            double difference = macro_goal_difference(compared, moved_icon);
            check(difference <= allowed, name + ", the icon is there" + percent(difference));
            difference = macro_goal_difference(compared, moved_no_icon);
            check(difference > allowed, name + ", no icon" + percent(difference));
            //  The video at another resolution than the goal picture, and back.
            difference = macro_goal_difference(compared, small_icon);
            check(difference <= allowed, name + ", the icon is there at 720p" + percent(difference));
            difference = macro_goal_difference(compared, small_no_icon);
            check(difference > allowed, name + ", no icon at 720p" + percent(difference));
            difference = macro_goal_difference(compared, moved_icon);
            check(difference <= allowed, name + ", the icon is there at 1080p again" + percent(difference));
            check(macro_goal_difference(compared, ImageViewRGB32()) > 1, name + ", no picture");
        }
        {
            //  Up to the last pixel of the screen.
            MacroGoal compared = test_goal(goal, ImageFloatBox(0.7, 0.7, 0.3, 0.3));
            check(macro_goal_difference(compared, goal) == 0, "the bottom right corner, the goal itself");
            check(macro_goal_difference(compared, moved_icon) > allowed, "the bottom right corner, moved");
        }

        //  A box that is too small is refused, for either of the two pictures.
        const ImageFloatBox icon_only(0.9, 0.1, 13.0 / 1920, 13.0 / 1080);
        check(part_problem(whole, "the video", 640, 480).empty(), "the whole screen is large enough");
        check(part_problem(icon_only, "the goal picture", 1920, 1080).empty(), "13 x 13 pixels are enough");
        const std::string problem = part_problem(icon_only, "the video", 1280, 720);
        check(
            problem.find(" 8 x 8 pixels of the video (1280 x 720)") != std::string::npos &&
            problem.find("at least 12 x 12") != std::string::npos,
            "too small at 720p: " + problem
        );
        check(!part_problem(ImageFloatBox(0.5, 0.5, 0, 0), "the video", 1920, 1080).empty(), "a box without a size");
        for (size_t left = 0; left <= 1908; left++){
            //  From two corners, as a drag gives it: also when the last digits are short.
            const double x = (double)left / 1920;
            const ImageFloatBox twelve(x, 0, (double)(left + 12) / 1920 - x, 1);
            if (!part_problem(twelve, "the video", 1920, 1080).empty()){
                check(false, "exactly 12 pixels from " + std::to_string(left));
                break;
            }
        }
        {
            //  A video that becomes too small while it plays is no goal, with
            //  the icon and without it; and at its old size it is looked at again.
            MacroGoal compared = test_goal(goal, icon_only);
            check(macro_goal_difference(compared, goal) == 0, "13 x 13 pixels, the goal itself");
            check(macro_goal_difference(compared, small_icon) > 1, "13 x 13 pixels, the video became 720p");
            check(macro_goal_difference(compared, small_no_icon) > 1, "13 x 13 pixels, 720p without the icon");
            check(macro_goal_difference(compared, goal) == 0, "13 x 13 pixels, back at 1080p");
        }

        //  How close it came, over all frames.
        {
            GoalWatcher watcher(test_goal(goal, TEST_PANEL), allowed);
            check(
                closest_text(watcher.closest(), 10) == "there was no picture of the console to compare it with",
                "nothing seen yet"
            );
            check(!watcher.process_frame(ImageViewRGB32(), current_time()) && watcher.closest() > 1, "no picture");
            const ImageViewRGB32 far_off = goal.sub_image(0, 0, 960, 540);
            check(!watcher.process_frame(far_off, current_time()), "another screen is not the goal");
            const double first = watcher.closest();
            check(!watcher.process_frame(moved_no_icon, current_time()), "no icon is not the goal");
            const double second = watcher.closest();
            check(second < first && second > allowed, "closer" + percent(second));
            watcher.process_frame(far_off, current_time());
            check(watcher.closest() == second, "the closest stays");
            check(watcher.process_frame(moved_icon, current_time()), "the icon is the goal");

            //  The video shows the box that is compared, and none for the whole screen.
            CountingOverlay overlay;
            VideoOverlaySet shown(overlay);
            GoalWatcher(test_goal(goal, whole), allowed).make_overlays(shown);
            check(overlay.boxes == 0, "no box on the video for the whole screen");
            watcher.make_overlays(shown);
            check(overlay.boxes == 1, "the box on the video");
        }
        check(
            closest_text(0.234, 10) == "the closest it came was 23.4% different, and at most 10% is allowed",
            closest_text(0.234, 10)
        );
        check(closest_text(0.1001, 10).find(" 10.1% ") != std::string::npos, "just over: " + closest_text(0.1001, 10));

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_MacroGoalPart : public UnitTest{
public:
    Test_MacroGoalPart()
        : UnitTest("AIPlaysAll::Macro - the option for the box of the goal picture")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const GoalPartOption& option, const ImageFloatBox& wanted, const std::string& what){
            const ImageFloatBox part = option.part();
            const double off = std::max({
                std::abs(part.x - wanted.x), std::abs(part.y - wanted.y),
                std::abs(part.width - wanted.width), std::abs(part.height - wanted.height)
            });
            if (off > 0.00001){
                failures += what + ": " +
                    tostr_fixed(part.x, 3) + ", " + tostr_fixed(part.y, 3) + ", " +
                    tostr_fixed(part.width, 3) + ", " + tostr_fixed(part.height, 3) + "\n";
            }
        };
        CountingOverlay overlay;
        auto check_shown = [&](int wanted, const std::string& what){
            if (overlay.boxes != wanted){
                failures += what + ": " + std::to_string(overlay.boxes) + " boxes on the video\n";
            }
        };
        const ImageFloatBox whole(0, 0, 1, 1);
        GoalPartOption option("Part", overlay);
        check(option, whole, "off at first: the whole screen");
        check_shown(0, "off at first");
        option.on_mouse_press(0.2, 0.2);
        option.on_mouse_move(0.6, 0.6);
        option.on_mouse_release(0.6, 0.6);
        check(option, whole, "a drag while it is off");

        option.set_enabled(true);
        check_shown(1, "on");
        option.on_mouse_press(0.6, 0.5);
        option.on_mouse_move(0.4, 0.9);
        option.on_mouse_move(0.2, 1.3);
        option.on_mouse_release(0.2, 1.3);
        const ImageFloatBox drawn(0.2, 0.5, 0.4, 0.5);
        check(option, drawn, "a drag to the left and out of the screen");
        check_shown(1, "after a drag");
        option.on_mouse_move(0.9, 0.9);
        check(option, drawn, "the mouse without a button");
        option.on_mouse_press(0.3, 0.3);
        option.on_mouse_move(0.301, 0.302);
        option.on_mouse_release(0.301, 0.302);
        check(option, drawn, "a click");
        //  Around a small icon: 29 x 32 pixels at 1080p, and 58 x 13.
        for (const ImageFloatBox& icon : {ImageFloatBox(0.7, 0.1, 0.015, 0.03), ImageFloatBox(0.7, 0.1, 0.03, 0.012)}){
            option.on_mouse_press(icon.x, icon.y);
            option.on_mouse_move(icon.x + icon.width, icon.y + icon.height);
            option.on_mouse_release(icon.x + icon.width, icon.y + icon.height);
            check(option, icon, "a small drag");
        }
        option.on_mouse_press(0.2, 0.5);
        option.on_mouse_move(0.6, 1);
        option.on_mouse_release(0.6, 1);
        check(option, drawn, "a large drag again");
        option.report_program_state(true);
        check_shown(0, "while the program runs (it shows the box that was saved)");
        option.on_mouse_press(0.1, 0.1);
        option.on_mouse_move(0.9, 0.9);
        option.on_mouse_release(0.9, 0.9);
        option.report_program_state(false);
        check(option, drawn, "a drag while the program runs");
        check_shown(1, "after the program");

        //  The box as a text is not read back: with a system that writes 0,5
        //  every number in it reads as 0.
        option.BOX_COORDINATES.set("0, 0, 0, 0");
        check(option, drawn, "the box as a text");
        {
            GoalPartOption loaded("Part", overlay);
            loaded.load_json(option.to_json());
            check(loaded, drawn, "saved and loaded");
            check_shown(2, "loaded");
        }
        check_shown(1, "another program closed");
        option.WIDTH.set(1);
        check(option, ImageFloatBox(0.2, 0.5, 0.8, 0.5), "typed in, wider than the screen");
        option.set_enabled(false);
        check(option, whole, "off again");
        check_shown(0, "off again");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  Keeps what is written to the log.
class LogKeeper : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string& msg, Color, LogLevel) override{ text += msg + "\n"; }
    std::string text;
};

//  The name of a goal for a test, in the folder of the macros of this
//  installation. Its files are gone again after the test, and so are the
//  folders that were not there before.
class TestGoalName{
public:
    TestGoalName()
        : name("AIPlaysAll test " + std::to_string(std::random_device{}()))
        , m_settings(SETTINGS_PATH())
        , m_folder(SETTINGS_PATH() + "Macros/")
        , m_had_settings(Filesystem::exists(m_settings))
        , m_had_folder(Filesystem::exists(m_folder))
    {
        Filesystem::create_directories(m_folder);
    }
    ~TestGoalName(){
        std::error_code error;
        for (const Filesystem::Path& file : files()){
            Filesystem::remove_all(file, error);
        }
        if (!m_had_folder){
            Filesystem::remove_no_throw(m_folder);
        }
        if (!m_had_settings){
            Filesystem::remove_no_throw(m_settings);
        }
    }
    //  Every file of this goal, also one that was left behind.
    std::vector<Filesystem::Path> files() const{
        std::vector<Filesystem::Path> found;
        for (const Filesystem::Path& file : Filesystem::list_directory(m_folder)){
            if (file.filename().string().rfind(name, 0) == 0){
                found.push_back(file);
            }
        }
        return found;
    }

    const std::string name;

private:
    const Filesystem::Path m_settings;
    const Filesystem::Path m_folder;
    const bool m_had_settings;
    const bool m_had_folder;
};

class Test_MacroGoalFiles : public UnitTest{
public:
    Test_MacroGoalFiles()
        : UnitTest("AIPlaysAll::Macro - the goal picture and its box as files")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto has = [](const std::string& text, const std::string& part){
            return text.find(part) != std::string::npos;
        };
        auto same_box = [](const ImageFloatBox& x, const ImageFloatBox& y){
            return x.x == y.x && x.y == y.y && x.width == y.width && x.height == y.height;
        };
        auto same_picture = [](const ImageViewRGB32& x, const ImageViewRGB32& y){
            if (x.width() != y.width() || x.height() != y.height()){
                return false;
            }
            for (size_t row = 0; row < x.height(); row++){
                for (size_t column = 0; column < x.width(); column++){
                    if (x.pixel(column, row) != y.pixel(column, row)){
                        return false;
                    }
                }
            }
            return true;
        };
        //  What the user is told, or empty when it goes well.
        auto told = [](const std::function<void()>& action) -> std::string{
            try{
                action();
            }catch (const UserSetupError& error){
                return error.message();
            }
            return "";
        };

        const ImageFloatBox whole(0, 0, 1, 1);
        const ImageRGB32 screen = test_screen(640, 360, 0, true);
        const ImageRGB32 no_icon = test_screen(640, 360, 0, false);
        const ImageRGB32 moved = test_screen(1280, 720, 2, true, 12);
        LogKeeper log;
        const TestGoalName goal;
        const std::string& name = goal.name;
        const std::string picture = macro_goal_path(name);
        const std::string box = macro_goal_box_path(name);
        auto there = [](const std::string& path){ return Filesystem::exists(Filesystem::Path(path)); };
        auto why_not_loaded = [&]{ return told([&]{ load_macro_goal(log, name); }); };

        //  No file of a macro is the box of a goal, whatever its name is.
        check(macro_path(name + ".goal") != box && macro_path(name) != box, "the box as a macro");

        std::string problem = why_not_loaded();
        check(has(problem, "no goal picture for \"" + name), "nothing saved yet: " + problem);
        problem = told([&]{ load_macro_goal(log, "??"); });
        check(has(problem, "has no name"), "loaded without a name: " + problem);

        //  The whole screen: the picture alone, as before.
        save_macro_goal(log, name, screen, whole);
        check(there(picture) && !there(box) && goal.files().size() == 1, "the whole screen: only the picture");
        log.text.clear();
        {
            const MacroGoal loaded = load_macro_goal(log, name, moved);
            check(same_box(loaded.part, whole), "no box file: the whole screen");
            check(same_picture(loaded.picture, screen), "the picture as it was saved");
            check(log.text.empty(), "the whole screen, in the log: " + log.text);
        }

        //  A box: to the last digit, also of numbers that do not end.
        for (const ImageFloatBox& part : {
            ImageFloatBox(1.0 / 3, 2.0 / 7, 1.0 / 9, 1 - 2.0 / 7), ImageFloatBox(0, 0.5, 1, 0.5), TEST_PANEL
        }){
            const std::string what = part_text(part);
            log.text.clear();
            save_macro_goal(log, name, screen, part);
            check(has(log.text, what), what + ", saved, in the log: " + log.text);
            check(there(picture) && there(box) && goal.files().size() == 2, what + ": the picture and the box");
            log.text.clear();
            MacroGoal loaded = load_macro_goal(log, name, moved);
            check(same_box(loaded.part, part), what + " came back as " + part_text(loaded.part));
            check(same_picture(loaded.picture, screen), what + ": the picture is of the whole screen");
            check(has(log.text, "Only a part") && has(log.text, name) && has(log.text, what), what + ", loaded, in the log: " + log.text);
            MacroGoal kept = test_goal(screen, part);
            for (const ImageRGB32* frame : {&screen, &no_icon, &moved}){
                check(
                    macro_goal_difference(loaded, *frame) == macro_goal_difference(kept, *frame),
                    what + ": the comparison of a saved goal"
                );
            }
        }
        {
            //  With a "." on a system that writes 0,85 too.
            std::string text;
            check(file_to_string(box, text) && has(text, "0.85") && has(text, "0.12"), "the numbers in the file: " + text);
        }

        //  A box in a small video is too small to compare.
        problem = told([&]{ load_macro_goal(log, name, ImageRGB32(96, 54)); });
        check(has(problem, name) && has(problem, "of the video (96 x 54)"), "the box in a small video: " + problem);
        {
            //  Twelve pixels in the last corner of the screen, saved and loaded.
            save_macro_goal(log, name, screen, ImageFloatBox(628.0 / 640, 348.0 / 360, 12.0 / 640, 12.0 / 360));
            problem = why_not_loaded();
            check(problem.empty(), "12 x 12 pixels in the corner: " + problem);
            save_macro_goal(log, name, screen, TEST_PANEL);
        }

        //  What is refused leaves the goal as it was.
        problem = told([&]{ save_macro_goal(log, name, no_icon, ImageFloatBox(0.5, 0.5, 0.01, 0.01)); });
        check(has(problem, "too small: 6 x 3 pixels of the video (640 x 360)"), "too small to save: " + problem);
        problem = told([&]{ save_macro_goal(log, name, no_icon, ImageFloatBox(1, 0.5, 0, 0.5)); });
        check(has(problem, "too small: 0 x 180 pixels"), "no width: " + problem);
        problem = told([&]{ save_macro_goal(log, name, no_icon, ImageFloatBox(0.5, 0.5, 0.6, 0.5)); });
        check(has(problem, "not within the screen"), "saved outside the screen: " + problem);
        problem = told([&]{ save_macro_goal(log, "  ", no_icon, whole); });
        check(has(problem, "a name first"), "no name: " + problem);
        {
            const MacroGoal loaded = load_macro_goal(log, name);
            check(same_box(loaded.part, TEST_PANEL) && same_picture(loaded.picture, screen), "refused, and the old goal is gone");
        }

        //  A box file that is no good is an error, never the whole screen.
        const std::string numbers = "does not have the four numbers";
        const std::string outside = "not within the screen";
        for (const auto& [text, wanted] : std::initializer_list<std::pair<std::string, std::string>>{
            {"", numbers},
            {"{\"x\": 0.1, \"y\": 0.1, \"width\"", numbers},
            {"{\"x\": 0,1, \"y\": 0,1, \"width\": 0,5, \"height\": 0,5}", numbers},
            {"[0.1, 0.1, 0.5, 0.5]", numbers},
            {"{\"x\": 0.1, \"y\": 0.1, \"width\": 0.5}", numbers},
            {"{\"x\": \"0.1\", \"y\": 0.1, \"width\": 0.5, \"height\": 0.5}", numbers},
            {"{\"x\": -0.1, \"y\": 0.1, \"width\": 0.5, \"height\": 0.5}", outside},
            {"{\"x\": 0.1, \"y\": 1.5, \"width\": 0.5, \"height\": 0.5}", outside},
            {"{\"x\": 0.6, \"y\": 0.1, \"width\": 0.5, \"height\": 0.5}", outside},
            {"{\"x\": 192, \"y\": 108, \"width\": 960, \"height\": 540}", outside},
            {"{\"x\": 0.1, \"y\": 0.1, \"width\": 0.5, \"height\": -0.5}", outside},
        }){
            string_to_file(box, text);
            problem = why_not_loaded();
            check(has(problem, wanted) && has(problem, box), "a box file with " + text + ": " + problem);
        }
        string_to_file(box, "{\"x\": 0.1, \"y\": 0.1, \"width\": 0.5, \"height\": 0}");
        problem = why_not_loaded();
        check(has(problem, "too small"), "a box file without a height: " + problem);
        //  Whole numbers, typed by hand.
        string_to_file(box, "{\"x\": 0, \"y\": 0, \"width\": 1, \"height\": 0.5}");
        check(same_box(load_macro_goal(log, name).part, ImageFloatBox(0, 0, 1, 0.5)), "the top half, typed by hand");

        //  Another goal for the whole screen, in its place: the box goes too.
        save_macro_goal(log, name, no_icon, whole);
        check(there(picture) && !there(box) && goal.files().size() == 1, "the old box is still there");
        {
            const MacroGoal loaded = load_macro_goal(log, name);
            check(same_box(loaded.part, whole) && same_picture(loaded.picture, no_icon), "the whole screen again");
        }

        //  A picture that is no good, and an empty file.
        string_to_file(picture, "no picture");
        problem = why_not_loaded();
        check(has(problem, "could not be read") && has(problem, picture), "a broken picture: " + problem);
        FileIO(Filesystem::Path(picture), FileMode::WRITE).close();
        problem = why_not_loaded();
        check(has(problem, "could not be read") && has(problem, picture), "an empty picture: " + problem);

        //  Files that cannot be replaced: a folder with something in it has
        //  their name. First the picture: nothing changed.
        const std::string in_folder = "/in the way.txt";
        save_macro_goal(log, name, screen, TEST_PANEL);
        Filesystem::remove(Filesystem::Path(picture));
        Filesystem::create_directories(Filesystem::Path(picture));
        string_to_file(picture + in_folder, "");
        problem = told([&]{ save_macro_goal(log, name, no_icon, whole); });
        check(has(problem, "could not be saved") && has(problem, picture), "the picture cannot be written: " + problem);
        check(there(box) && goal.files().size() == 2, "the picture cannot be written: the box is still there");
        Filesystem::remove_all(Filesystem::Path(picture));
        //  Then the box, when the old picture has another name already: it gets
        //  its own name back.
        for (const ImageFloatBox& part : {whole, TEST_PANEL}){
            Filesystem::remove_all(Filesystem::Path(box));
            save_macro_goal(log, name, screen, whole);
            Filesystem::create_directories(Filesystem::Path(box));
            string_to_file(box + in_folder, "");
            problem = told([&]{ save_macro_goal(log, name, no_icon, part); });
            check(has(problem, "could not be saved") && has(problem, box), "the box cannot be written: " + problem);
            check(goal.files().size() == 2, "the box cannot be written: " + std::to_string(goal.files().size()) + " files");
            check(there(picture) && same_picture(read_goal_picture(picture), screen), "the old picture is back");
        }

        //  The box of the option is another than the one of the goal.
        check(unused_box_text(TEST_PANEL, TEST_PANEL).empty(), "the same box");
        check(unused_box_text(whole, whole).empty(), "the same whole screen");
        check(
            unused_box_text(ImageFloatBox(0.8501, 0.0399, 0.1001, 0.1199), TEST_PANEL).empty(),
            "the same box, but for the last digits"
        );
        std::string unused = unused_box_text(ImageFloatBox(0.85, 0.05, 0.10, 0.12), TEST_PANEL);
        check(
            has(unused, "saved with the box x 0.85, y 0.04, width 0.1, height 0.12") &&
            has(unused, "\"Save the screen as the goal\" again"),
            "another box: " + unused
        );
        unused = unused_box_text(TEST_PANEL, whole);
        check(has(unused, "saved with the whole screen"), "a box for a goal of the whole screen: " + unused);

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_Macro(UnitTestDatabase& database){
    database.add<Test_Macro>();
    database.add<Test_MacroGoal>();
    database.add<Test_MacroGoalPart>();
    database.add<Test_MacroGoalFiles>();
    database.add<Test_TitanTwo>();
    add_tests_MacroSteps(database);
    add_tests_MacroShare(database);
}



}
}
