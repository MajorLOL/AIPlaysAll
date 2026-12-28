/*  AIPlaysAll Macro
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program "Macro" in the list of every console that has no programs of
 *  its own (the PlayStations, the Xboxes, the retro consoles) and in Other
 *  Games: record what you press, save it under a name, and play it back as
 *  often as you like.
 *
 *    - Record: what you press on the keyboard, or on a controller plugged
 *      into the computer, while the program runs goes to the console as
 *      always, and is written down with its timing (the input sniffer of
 *      Pokemon Automation's Record Keyboard Controller). Stop ends the
 *      recording, or a time limit does. It is saved in
 *      UserSettings/Macros/<name>.json, in the format of Record Keyboard
 *      Controller, so that program's files play here too.
 *    - Play: the steps of a macro, as often as asked (0: until Stop), with a
 *      pause between two rounds and a speed.
 *    - Play the list: a list of steps typed in by hand (the table of Turbo
 *      Macro, with the names of the Switch).
 *    - Play the steps with pictures: a table of macros that looks at the
 *      screen between them: wait for a picture, play one macro when it is
 *      there and another when it is not, stop (AIPlaysAll_MacroSteps.h).
 *    - Show: the steps of a macro in the log, by the names of the console's
 *      own controller (CROSS on a PlayStation, A on an Xbox).
 *    - Save the goal: the screen as it is now becomes the macro's goal
 *      picture (UserSettings/Macros/<name>.png). Playing can then stop as
 *      soon as the screen looks like it, in the middle of a round too: the
 *      video is looked at every 50 ms while the steps play, and what is
 *      still to come is cancelled (the small picture of AI Plays,
 *      ClaudePlays_AnyGame.h, screen_thumb()). It compares the whole screen,
 *      or only the box drawn on the video (GoalPartOption). That box belongs
 *      to the goal picture and is saved next to it (<name>.goal.json), for
 *      each goal its own; the picture itself is always of the whole screen,
 *      and is cut when it is compared.
 *
 *    - Share: a macro, or the table with its macros and pictures, as one file
 *      for another user, and such a file added here (two buttons on the page,
 *      AIPlaysAll_MacroSharePanel.h).
 *
 *  For the reaction time: the steps go to the board ahead of time, and the
 *  board holds each for its time itself, so there is no wait for the
 *  computer between two steps. Steps are not written to the log while they
 *  play.
 *
 *  The iPhone (a board that plays a keyboard) records and plays its keys
 *  (AIPlaysAll_KeyboardState.h); the list of steps is for a Switch pad only.
 *  Everything typed while it records is in the file: no passwords then.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Macro_H
#define PokemonAutomation_AIPlaysAll_Macro_H

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ControllerInput/Keyboard/KeyboardHidButtons.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Options/BoxOption.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Controllers/ControllerStateTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Games.h"
#include "AIPlaysAll_MacroSharePanel.h"
#include "AIPlaysAll_MacroSteps.h"

namespace PokemonAutomation{

class JsonObject;
class JsonArray;

namespace AIPlaysAll{


//  Adds the section "Macro" with the program to the list of a game.
void add_macro(std::vector<PanelEntry>& list, ClaudePlays::GameId game);

//  The name of a macro as a file name: letters, digits, spaces, "-" and "_"
//  stay, anything else becomes "_". Empty when nothing is left.
std::string macro_file_name(const std::string& name);
//  Where a macro is kept: "<settings>/Macros/<name>.json".
std::string macro_path(const std::string& name);

//  A step of a macro by the names of the pad: "CROSS + UP, 120 ms",
//  "left stick up-right, 300 ms", "nothing, 50 ms".
std::string describe_step(ClaudePlays::PadKind pad, const JsonObject& step);

//  The name of a key of a keyboard: "A", "ENTER", "LEFT_SHIFT". A code
//  without a name: "0x87".
std::string keyboard_key_name(KeyboardKey key);

//  The time a step is held at a speed in percent (100: as recorded, 200:
//  twice as fast). At least 1 ms when it was more than 0.
std::chrono::milliseconds scaled_ms(uint64_t ms, uint32_t speed_percent);

//  Plays the macro saved under "name" once, at a speed in percent, and lets
//  go of everything after it; for the programs of a game that play a part
//  the user recorded (Breath of the Wild's Snowball bowling). The steps it
//  played. A missing macro, or one recorded with another kind of
//  controller, is a UserSetupError.
uint64_t play_macro_once(
    NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope,
    const std::string& name, uint32_t speed_percent
);

//  The parts of the program for one console, for the one that plays on several
//  (AIPlaysAll_MacroSeveral.h).

//  The file of a macro, checked: a UserSetupError as for require_macro().
JsonValue load_macro(Logger& logger, AbstractController& controller, const std::string& name);
//  Plays its steps once, at a speed in percent. How many that were.
uint64_t play_macro(AbstractControllerContext& context, const JsonValue& macro, uint32_t speed_percent);
//  Lets go of everything, for this long.
void release_macro(AbstractControllerContext& context, std::chrono::milliseconds duration);

//  The table "Steps with pictures".
class MacroStepsPlayer{
public:
    ~MacroStepsPlayer();
    //  Reads the macros and the pictures of the steps. A UserSetupError when one
    //  is missing or no good, or when there is no picture of the console.
    MacroStepsPlayer(
        Logger& logger, VideoStream& console, AbstractController& controller,
        std::vector<MacroStep> steps, uint32_t speed_percent, double most_difference,
        std::chrono::milliseconds picture_delay
    );

    size_t macros() const;
    size_t pictures() const;

    //  One round. "played" gets the number of steps of each macro. "why": see
    //  run_macro_steps().
    MacroStepsEnd play(
        AbstractControllerContext& context, const std::function<void(uint64_t)>& played, std::string& why
    );

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};
//  How long after a press the picture of a console shows what it did.
std::chrono::milliseconds macro_picture_delay(ClaudePlays::GameId game);
//  macro_steps_problem() with the macros and pictures that are saved.
std::string macro_steps_problem(const std::vector<MacroStep>& steps);

//  The steps of a macro of a Pro Controller as a script for a Titan Two
//  (ConsoleTuner's GPC2, for Gtuner IV): one combo with the steps, played
//  "rounds" times (0: until it is stopped) with "pause_ms" between two,
//  started and stopped on the Titan Two itself by holding ZL (LT, L2) and
//  pressing MINUS (VIEW, SHARE). The Titan Two then plays it on a PS4, Xbox
//  One, Series or Switch without the computer, by the places of the buttons
//  (PS5 games need a P5General adapter as well). Empty when no step has a
//  button, the d-pad or a stick (a keyboard macro).
std::string titan_two_script(
    const std::string& name, const JsonArray& steps,
    uint32_t speed_percent, uint32_t rounds, uint32_t pause_ms
);

//  Its checks without playing: a UserSetupError when the macro is missing,
//  has no steps, or was recorded with another kind of controller.
void require_macro(NintendoSwitch::SingleSwitchProgramEnvironment& env, const std::string& name);

void add_tests_Macro(UnitTestDatabase& database);



//  The goal picture of a macro: "<settings>/Macros/<name>.png".
std::string macro_goal_path(const std::string& name);
//  The part of the screen that counts for that picture:
//  "<settings>/Macros/<name>.goal.json", with "x", "y", "width" and "height"
//  as parts of the screen (0 to 1). No file: the whole screen. It is never
//  the file of a macro: macro_file_name() leaves no "." in a name.
std::string macro_goal_box_path(const std::string& name);

//  A goal: a picture of the whole screen, and the part of it that counts.
struct MacroGoal{
    ImageRGB32 picture;
    ImageFloatBox part{0, 0, 1, 1};

    //  That part of the picture in small, for the cells of the last frame:
    //  macro_goal_difference() keeps it here, so the two above stay as they
    //  are once it was called.
    ClaudePlays::ScreenThumb thumb;
    size_t columns = 0;
    size_t rows = 0;
};

//  Loads the goal of a macro. The log gets the part that counts, when it is
//  not the whole screen: load a goal once, before the steps start.
//  UserSetupError when there is no name or no picture, when one of
//  the two files is no good, or when the part is too small to compare: in the
//  picture, or in "screen", the video as it is now (no picture: not checked).
MacroGoal load_macro_goal(
    Logger& logger, const std::string& name, const ImageViewRGB32& screen = ImageViewRGB32()
);

//  Saves a picture of the screen as the goal of a macro, with the part of it
//  that counts (0, 0, 1, 1: the whole screen, without a box file), in place
//  of the picture and the box that were there. UserSetupError when the part
//  is too small, or a file cannot be written: then the old goal is still
//  there (or none, which the message says), and never a picture with the box
//  of another.
void save_macro_goal(
    Logger& logger, const std::string& name, const ImageViewRGB32& screen, const ImageFloatBox& part
);

//  How much of the part that counts differs from the goal, 0 to 1. Without a
//  picture of the screen, or with one that is too small for that part:
//  MACRO_GOAL_NO_PICTURE, more than any difference that can be allowed.
//  It keeps the small picture in the goal, so each thread (and each inference
//  callback) needs a goal of its own, loaded for it.
constexpr double MACRO_GOAL_NO_PICTURE = 2;
double macro_goal_difference(MacroGoal& goal, const ImageViewRGB32& frame);



//  The part of the screen that is saved with the next goal picture. Off: the
//  whole screen. On: the box is shown on the video until the program runs,
//  and dragging the mouse across the video sets it (as the developers' Box
//  Draw does). Playing does not use it, but the part saved with the goal.
class GoalPartOption : public BoxOption, public VideoDisplayHidListener{
public:
    ~GoalPartOption();
    GoalPartOption(std::string label, VideoOverlay& overlay);

    //  The part to save, cut off at the edges of the screen.
    ImageFloatBox part() const;

    virtual void on_config_value_changed(void* object) override;
    virtual void on_set_enabled(bool enabled) override;
    virtual void report_program_state(bool program_is_running) override;

    virtual void on_mouse_press(double x, double y) override;
    virtual void on_mouse_release(double x, double y) override;
    virtual void on_mouse_move(double x, double y) override;

private:
    void show_box();

private:
    StaticTextOption HINT;

    VideoOverlay& m_overlay;
    std::atomic<bool> m_running;
    std::optional<std::pair<double, double>> m_drag_start;
    std::mutex m_shown_lock;
    VideoOverlaySet m_shown;
};



class Macro_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    explicit Macro_Descriptor(ClaudePlays::GameId game);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;

private:
    const ClaudePlays::GameId m_game;
};


class Macro
    : public NintendoSwitch::SingleSwitchProgramInstance
    , public AbstractController::InputSniffer
    , private ConfigOption::Listener
{
public:
    Macro(ClaudePlays::GameId game, VideoOverlay& overlay);
    ~Macro();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the console may have black borders.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    enum class Mode{
        RECORD,
        PLAY,
        PLAY_LIST,
        PLAY_STEPS,
        SHOW,
        SAVE_GOAL,
        TITAN_TWO,
    };
    enum class Until{
        ROUNDS,
        GOAL,
    };

private:
    virtual void on_command_input(WallClock timestamp, const ControllerState& state) override;
    //  The table of steps with pictures shows only when it is what to do.
    virtual void on_config_value_changed(void* object) override;

    void record(NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope);
    void play(NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope);
    void play_list(NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope);
    void play_with_pictures(NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope);
    void show(NintendoSwitch::SingleSwitchProgramEnvironment& env);
    void save_goal(NintendoSwitch::SingleSwitchProgramEnvironment& env);
    void export_titan_two(NintendoSwitch::SingleSwitchProgramEnvironment& env);

    //  Runs "rounds" rounds of "one_round" with the pause between them, and
    //  stops early when the goal is seen (UNTIL). "stop": one_round sets it
    //  when no round may follow the one it played.
    void play_rounds(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope,
        const std::function<uint64_t(AbstractControllerContext& context)>& one_round,
        const bool* stop = nullptr
    );

    //  What was recorded, as a macro: the file's contents.
    JsonValue recording_to_json(ControllerClass controller_class);

    //  The settings that go along with a shared macro.
    MacroPage shared_page() const;
    void fill_in(const MacroPage& page);

private:
    const ClaudePlays::GameId m_game;

    StaticTextOption HOW_TO;
    StaticTextOption BUTTON_NAMES;
    MacroShareOption SHARE;
    EnumDropdownOption<Mode> MODE;
    StringOption NAME;
    BooleanCheckBoxOption OVERWRITE;
    SimpleIntegerOption<uint32_t> RECORD_SECONDS;
    SimpleIntegerOption<uint32_t> LOOPS;
    SimpleIntegerOption<uint32_t> PAUSE_MS;
    SimpleIntegerOption<uint32_t> SPEED;
    EnumDropdownOption<Until> UNTIL;
    SimpleIntegerOption<uint32_t> GOAL_DIFFERENCE;
    GoalPartOption GOAL_PART;
    ControllerCommandTables LIST;
    MacroStepTable STEPS;

    struct Snapshot{
        WallClock time;
        JsonValue state;
    };
    std::mutex m_lock;
    std::vector<Snapshot> m_history;
};



}
}
#endif
