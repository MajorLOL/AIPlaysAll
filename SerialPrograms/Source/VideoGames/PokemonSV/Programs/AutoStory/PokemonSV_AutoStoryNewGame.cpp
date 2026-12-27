/*  AutoStory - New Game
 *
 *  AIPlaysAll's own.
 *
 */

#include <functional>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramInfo.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "NintendoSwitch/Programs/FastCodeEntry/NintendoSwitch_SystemKeyboardTyping.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryNewGame.h"
#include "PokemonSV_AutoStoryNewGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  How long to look for the first screen: the game takes about 9 seconds from HOME to the list.
constexpr Milliseconds FIRST_SCREEN_LIMIT = 15000ms;
constexpr Milliseconds RESTART_LIMIT = 90000ms;
//  From one screen to the next: the longest is from "Ready!" to the form, about 8 seconds.
constexpr Milliseconds NEXT_SCREEN_LIMIT = 30000ms;

constexpr size_t LOOK_COLUMNS = 4;

[[noreturn]] void fail(ConsoleHandle& console, const std::string& message){
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "New game: " + message,
        console
    );
}

//  Stops the program. Trying again would end the same way.
[[noreturn]] void stop(ConsoleHandle& console, const std::string& message){
    dump_image(console.logger(), ProgramInfo("AutoStory"), console.video(), "NewGame");
    throw UserSetupError(console.logger(), "New game: " + message);
}

void tell(ConsoleHandle& console, const std::string& message){
    console.log("New game: " + message);
    console.overlay().add_log(message, COLOR_WHITE);
}

VideoSnapshot snapshot(ConsoleHandle& console, ProControllerContext& context){
    context.wait_for_all_requests();
    return console.video().snapshot();
}

NewGameScreen current_screen(ConsoleHandle& console, ProControllerContext& context){
    const VideoSnapshot frame = snapshot(console, context);
    return frame ? detect_new_game_screen(frame) : NewGameScreen::NONE;
}

//  Returns false if it still shows after "timeout". One look is not enough:
//  the cursor of the keyboard pulses, and can be too dark to see for a moment.
bool wait_until_gone(ConsoleHandle& console, ProControllerContext& context, NewGameScreen screen, Milliseconds timeout){
    const WallClock deadline = current_time() + timeout;
    for (size_t gone = 0; gone < 4;){
        gone = current_screen(console, context) == screen ? 0 : gone + 1;
        if (gone == 0 && current_time() >= deadline){
            return false;
        }
        context.wait_for(200ms);
    }
    return true;
}


struct Step{
    int right = 0;
    int down = 0;
};

//  Moves a cursor with the D-pad or the left stick. Not every screen takes both,
//  so it changes to the other one when the cursor stayed where it was.
class CursorMover{
public:
    CursorMover(ProControllerContext& context, bool stick)
        : m_context(context)
        , m_stick(stick)
    {}

    void move(std::optional<size_t> from, const Step& step){
        if (m_moved && from == m_last){
            m_stick = !m_stick;
        }
        m_moved = true;
        m_last = from;
        if (m_stick){
            pbf_move_left_joystick(m_context, {(double)step.right, -(double)step.down}, 120ms, 380ms);
            return;
        }
        const DpadPosition direction =
            step.right > 0 ? DPAD_RIGHT :
            step.right < 0 ? DPAD_LEFT :
            step.down > 0 ? DPAD_DOWN : DPAD_UP;
        pbf_press_dpad(m_context, direction, 80ms, 420ms);
    }

private:
    ProControllerContext& m_context;
    bool m_stick;
    bool m_moved = false;
    std::optional<size_t> m_last;
};

using CursorReader = std::function<std::optional<size_t>(const ImageViewRGB32& screen)>;

//  Moves the cursor until it is on "target", read twice in a row. Returns false if it does not get there.
bool move_cursor_to(
    ConsoleHandle& console, ProControllerContext& context,
    const CursorReader& read_cursor, size_t target,
    const std::function<Step(std::optional<size_t> cursor)>& next_step,
    bool stick
){
    CursorMover mover(context, stick);
    for (size_t attempt = 0; attempt < 30; attempt++){
        const VideoSnapshot frame = snapshot(console, context);
        const std::optional<size_t> cursor = frame ? read_cursor(frame) : std::nullopt;
        context.wait_for(120ms);
        const VideoSnapshot again = snapshot(console, context);
        if (cursor != (again ? read_cursor(again) : std::nullopt)){
            continue;
        }
        if (cursor == target){
            return true;
        }
        mover.move(cursor, next_step(cursor));
    }
    return false;
}


void press_a_on_title(ConsoleHandle& console, ProControllerContext& context){
    tell(console, "Title: press A");
    pbf_press_button(context, BUTTON_A, 160ms, 2000ms);
}

std::optional<size_t> find_language(ConsoleHandle& console, ProControllerContext& context, Language language){
    const std::optional<LanguageListRows> rows = language_list_rows(language);
    for (size_t attempt = 0; attempt < 4 && rows; attempt++){
        const VideoSnapshot frame = snapshot(console, context);
        std::string all_text;
        for (size_t row : {rows->first, rows->second, rows->third}){
            std::string text;
            if (frame && language_list_row_is(frame, row, language, text)){
                console.log("New game: row " + std::to_string(row + 1) + " of the list of languages is \"" + text + "\".");
                return row;
            }
            all_text += " \"" + text + "\"";
        }
        console.log(
            "New game: " + language_data(language).name + " is not among the rows of the list where it can be:" + all_text,
            COLOR_ORANGE
        );
        context.wait_for(500ms);
    }
    return std::nullopt;
}

void pick_language(ConsoleHandle& console, ProControllerContext& context, Language language){
    const std::string& name = language_data(language).name;
    tell(console, "Language: " + name);
    const std::optional<size_t> row = find_language(console, context, language);
    if (!row){
        stop(
            console,
            "the language of the option Game Language (" + name + ") was not found in the list on the screen. "
            "Choose it by hand and start the program again: it goes on from the screen that shows."
        );
    }
    //  Only down: the list goes on at the top after the last row.
    if (!move_cursor_to(
        console, context, read_language_list_cursor, *row,
        [](std::optional<size_t>){ return Step{0, 1}; }, false
    )){
        fail(console, "the highlight did not get to " + name + " in the list of languages.");
    }
    pbf_press_button(context, BUTTON_A, 160ms, 1200ms);
}

void pick_look(ConsoleHandle& console, ProControllerContext& context, size_t look){
    tell(console, "Look: " + std::to_string(look + 1));
    //  No portrait is highlighted at first. The first move highlights one, not always the same.
    const auto next_step = [look](std::optional<size_t> cursor){
        if (!cursor){
            return Step{-1, 0};
        }
        const size_t column = *cursor % LOOK_COLUMNS;
        const size_t target_column = look % LOOK_COLUMNS;
        if (column != target_column){
            return Step{column < target_column ? 1 : -1, 0};
        }
        return Step{0, *cursor < look ? 1 : -1};
    };
    if (!move_cursor_to(console, context, read_look_picker_cursor, look, next_step, true)){
        fail(console, "the highlight did not get to look " + std::to_string(look + 1) + ".");
    }
    pbf_press_button(context, BUTTON_A, 160ms, 1200ms);
}

void clear_name(ConsoleHandle& console, ProControllerContext& context){
    for (size_t presses = 0; presses < 20; presses++){
        const VideoSnapshot frame = snapshot(console, context);
        if (!frame || is_name_field_empty(frame)){
            return;
        }
        pbf_press_button(context, BUTTON_B, 80ms, 320ms);
    }
    fail(console, "the letters that were there already could not be removed.");
}

void type_name(ConsoleHandle& console, ProControllerContext& context, const NewGameChoices& choices, NameKeys keys){
    tell(console, "Name: " + choices.name);
    //  The first presses get lost while the keyboard slides in.
    context.wait_for(1000ms);
    clear_name(console, context);
    const VideoSnapshot frame = snapshot(console, context);
    if (frame && keyboard_suggests_words(frame)){
        PokemonLZA::switch_name_keyboard_to_letters(console, context, choices.language);
    }

    std::string text = choices.name;
    if (keys == NameKeys::QWERTZ){
        for (char& ch : text){
            switch (ch){
            case 'y': ch = 'z'; break;
            case 'z': ch = 'y'; break;
            case 'Y': ch = 'Z'; break;
            case 'Z': ch = 'Y'; break;
            default: break;
            }
        }
    }
    FastCodeEntry::type_on_system_keyboard(
        console, context, text,
        keys == NameKeys::AZERTY ? KeyboardLayout::AZERTY : KeyboardLayout::QWERTY
    );

    //  One + is enough, except on a Chinese keyboard: it takes the first one for the letters.
    for (size_t presses = 0; presses < 3; presses++){
        pbf_press_button(context, BUTTON_PLUS, 160ms, 840ms);
        if (wait_until_gone(console, context, NewGameScreen::NAME_KEYBOARD, 3000ms)){
            return;
        }
    }
    fail(console, "the keyboard did not close after +. The game may not take the name \"" + choices.name + "\".");
}

//  The name can't be changed later, so look at it before "Ready!".
void check_name(ConsoleHandle& console, ProControllerContext& context, const std::string& name, NameKeys& keys){
    const VideoSnapshot frame = snapshot(console, context);
    const std::string read = frame ? read_ready_menu_name(frame) : "";
    console.log("New game: the name reads as \"" + read + "\".");
    if (keys == NameKeys::QWERTY){
        const std::optional<NameKeys> other_keys = find_other_keys(name, read);
        if (other_keys){
            keys = *other_keys;
            fail(
                console,
                "the keyboard of this console has other places for some letters, so \"" + name +
                "\" became \"" + read + "\". The next try types it right."
            );
        }
    }
    if (!may_be_same_name(name, read)){
        fail(console, "the name reads as \"" + read + "\", not \"" + name + "\".");
    }
}

void press_ready(ConsoleHandle& console, ProControllerContext& context){
    tell(console, "Ready!");
    if (!move_cursor_to(
        console, context, read_ready_menu_cursor, 0,
        [](std::optional<size_t>){ return Step{0, -1}; }, false
    )){
        fail(console, "the highlight did not get to \"Ready!\".");
    }
    pbf_press_button(context, BUTTON_A, 160ms, 1000ms);
}

[[noreturn]] void no_next_screen(ConsoleHandle& console, NewGameScreen last){
    if (last == NewGameScreen::TITLE){
        stop(
            console,
            "the game did not ask for a language after its title, so this user of the console already has a save of it. "
            "A new game needs a user without a save. To go on with the save, choose the start point where it is."
        );
    }
    fail(
        console,
        last == NewGameScreen::NONE
            ? std::string("neither the title nor the list of languages showed after the game was opened.")
            : std::string("no next screen after the ") + new_game_screen_name(last) + "."
    );
}

}   //  namespace


std::optional<std::string> new_game_choices_problem(const NewGameChoices& choices){
    if (!language_list_rows(choices.language)){
        return "Choose the language of the new game in the option Game Language.";
    }
    if (choices.look >= NEW_GAME_LOOKS){
        return "There is no look " + std::to_string(choices.look + 1) + ".";
    }
    if (choices.name.empty()){
        return "Fill in a name for your character in the option Player Name.";
    }
    for (char ch : choices.name){
        const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
        if (!letter){
            return "The program can only type the letters A to Z and digits in the option Player Name, not \"" + choices.name + "\".";
        }
    }
    const bool short_names =
        choices.language == Language::Japanese ||
        choices.language == Language::Korean ||
        choices.language == Language::ChineseSimplified ||
        choices.language == Language::ChineseTraditional;
    const size_t limit = short_names ? 6 : 12;
    if (choices.name.size() > limit){
        return "The name \"" + choices.name + "\" is too long: the game takes " + std::to_string(limit) + " letters in this language.";
    }
    return std::nullopt;
}

void play_new_game_screens(
    ConsoleHandle& console, ProControllerContext& context,
    const NewGameChoices& choices, NewGameProgress& progress
){
    console.log("New game: looking for the screens of a new game...");
    NewGameScreen last = NewGameScreen::NONE;
    size_t times = 0;
    bool typed = false;
    WallClock since = current_time();
    while (true){
        const NewGameScreen screen = current_screen(console, context);
        context.wait_for(250ms);

        if (screen == NewGameScreen::NONE){
            const Milliseconds limit =
                last != NewGameScreen::NONE ? NEXT_SCREEN_LIMIT :
                progress.restarted ? RESTART_LIMIT : FIRST_SCREEN_LIMIT;
            if (current_time() - since < limit){
                continue;
            }
            if (last != NewGameScreen::NONE || progress.restarted){
                no_next_screen(console, last);
            }
            const VideoSnapshot frame = snapshot(console, context);
            if (frame && HomeMenuDetector(console, COLOR_RED).detect_only(frame)){
                stop(console, "the console shows its Home menu. Open Scarlet or Violet, and start the program again.");
            }
            console.log("New game: none of its screens shows, so its choices are taken to be made already.");
            progress.started_by_hand = true;
            return;
        }

        //  Not on the way in or out.
        if (current_screen(console, context) != screen){
            continue;
        }

        if (last == NewGameScreen::NONE && !progress.restarted){
            progress.started_by_hand =
                screen == NewGameScreen::NAME_KEYBOARD ||
                screen == NewGameScreen::READY_MENU ||
                screen == NewGameScreen::ENROLLMENT_FORM;
        }
        times = screen == last ? times + 1 : 1;
        if (times > 4){
            fail(console, std::string("the game stays on the ") + new_game_screen_name(screen) + ".");
        }
        last = screen;
        console.log(std::string("New game: the ") + new_game_screen_name(screen) + " shows.");

        //  Before the first press on a screen that needs them.
        if (screen == NewGameScreen::LANGUAGE_LIST ||
            screen == NewGameScreen::LOOK_PICKER ||
            screen == NewGameScreen::NAME_KEYBOARD
        ){
            const std::optional<std::string> problem = new_game_choices_problem(choices);
            if (problem){
                throw UserSetupError(console.logger(), *problem);
            }
        }

        switch (screen){
        case NewGameScreen::TITLE:
            press_a_on_title(console, context);
            break;
        case NewGameScreen::LANGUAGE_LIST:
            pick_language(console, context, choices.language);
            break;
        case NewGameScreen::LOOK_PICKER:
            pick_look(console, context, choices.look);
            break;
        case NewGameScreen::NAME_KEYBOARD:
            type_name(console, context, choices, progress.keys);
            typed = true;
            break;
        case NewGameScreen::READY_MENU:
            //  A name that the user typed is the user's business.
            if (typed){
                check_name(console, context, choices.name, progress.keys);
            }
            press_ready(console, context);
            break;
        case NewGameScreen::ENROLLMENT_FORM:
            tell(console, "Enrollment form: press A");
            pbf_press_button(context, BUTTON_A, 160ms, 1000ms);
            if (wait_until_gone(console, context, NewGameScreen::ENROLLMENT_FORM, 3000ms)){
                return;
            }
            break;
        case NewGameScreen::NONE:
            break;
        }
        since = current_time();
    }
}

void restart_new_game(ConsoleHandle& console, ProControllerContext& context){
    console.log("New game: closing the game and opening it again.");
    go_home(console, context);
    from_home_close_and_reopen_game(console, context, true);
    context.wait_for_all_requests();
}



class Test_AutoStoryNewGame : public UnitTest{
public:
    Test_AutoStoryNewGame()
        : UnitTest("PokemonSV::AutoStoryNewGame - choices")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::pair<NewGameChoices, bool> cases[] = {
            {{Language::English, 0, "Player"},              true},
            {{Language::English, 7, "d"},                   true},
            {{Language::German, 3, "Abcdefghij12"},         true},
            {{Language::German, 3, "Abcdefghij123"},        false},
            {{Language::Japanese, 3, "Player"},             true},
            {{Language::Korean, 3, "Player1"},              false},
            {{Language::ChineseTraditional, 3, "Player1"},  false},
            {{Language::English, 8, "Player"},              false},
            {{Language::English, 0, ""},                    false},
            {{Language::English, 0, "Mr. X"},               false},
            {{Language::English, 0, "Zo\xc3\xab"},          false},
            {{Language::None, 0, "Player"},                 false},
        };
        for (const auto& [choices, fine] : cases){
            if (new_game_choices_problem(choices).has_value() == fine){
                return language_data(choices.language).code + ", look " + std::to_string(choices.look) + ", \"" + choices.name + "\"";
            }
        }
        return true;
    }
};

void add_tests_AutoStoryNewGame(UnitTestDatabase& database){
    database.add<Test_AutoStoryNewGame>();
}


}
}
}
