/*  PokemonSwSh AutoStory: a new game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cctype>
#include <format>
#include "NintendoSwitch/Programs/FastCodeEntry/NintendoSwitch_KeyboardEntryMappings.h"
#include "PokemonSwSh_AutoStoryNewGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{

Pokemon::StoryFailure failed(std::string detail){
    return Pokemon::StoryFailure{.code = "new_game_failed", .detail = std::move(detail)};
}

//  One press toward a place in a grid, sideways first. None: it is there.
std::optional<DpadPosition> grid_step(size_t from_column, size_t from_row, size_t to_column, size_t to_row){
    if (from_column != to_column){
        return from_column < to_column ? DPAD_RIGHT : DPAD_LEFT;
    }
    if (from_row != to_row){
        return from_row < to_row ? DPAD_DOWN : DPAD_UP;
    }
    return std::nullopt;
}

double degrees_of(DpadPosition direction){
    switch (direction){
    case DPAD_RIGHT:
        return 90;
    case DPAD_DOWN:
        return 180;
    case DPAD_LEFT:
        return 270;
    default:
        return 0;
    }
}

StoryResult pick_language(SwShStoryBackend& backend, size_t target){
    if (!backend.wait_for(60s, [&]{ return backend.read_new_game_screen().language.has_value(); })){
        return failed(
            "the list of languages did not show within a minute. Is there a save already for this user? "
            "A new game needs a user without one"
        );
    }
    for (size_t c = 0; c < 20; c++){
        const std::optional<size_t> cursor = backend.read_new_game_screen().language;
        if (!cursor){
            backend.wait(250ms);
            continue;
        }
        const std::optional<DpadPosition> step = grid_step(
            *cursor / NEW_GAME_LANGUAGE_ROWS, *cursor % NEW_GAME_LANGUAGE_ROWS,
            target / NEW_GAME_LANGUAGE_ROWS, target % NEW_GAME_LANGUAGE_ROWS
        );
        if (!step){
            backend.tap(BUTTON_A, 500ms);
            return std::nullopt;
        }
        backend.tap(*step, 500ms);
    }
    return failed("the cursor did not get to the language");
}

//  The same twice in a row: the highlight moves for a moment.
std::optional<size_t> read_settled_look(SwShStoryBackend& backend){
    std::optional<size_t> previous;
    for (size_t c = 0; c < 14; c++){
        const std::optional<size_t> look = backend.read_new_game_screen().look;
        if (look && look == previous){
            return look;
        }
        previous = look;
        backend.wait(150ms);
    }
    return std::nullopt;
}

StoryResult pick_look(SwShStoryBackend& backend, size_t target){
    auto tilt = [&](DpadPosition direction){
        backend.stick(degrees_of(direction), 150ms, 500ms, Pokemon::StoryPace::WALK);
    };
    if (!backend.wait_for(20s, [&]{ return backend.read_new_game_screen().look.has_value(); })){
        return failed("the choice of looks did not show");
    }
    size_t unread = 0;
    for (size_t c = 0; c < 24; c++){
        const std::optional<size_t> cursor = read_settled_look(backend);
        if (!cursor){
            if (++unread > 6){
                break;
            }
            tilt(DPAD_LEFT);
            continue;
        }
        const std::optional<DpadPosition> step = grid_step(
            (*cursor - 1) % NEW_GAME_LOOK_COLUMNS, (*cursor - 1) / NEW_GAME_LOOK_COLUMNS,
            (target - 1) % NEW_GAME_LOOK_COLUMNS, (target - 1) / NEW_GAME_LOOK_COLUMNS
        );
        if (!step){
            backend.tap(BUTTON_A, 500ms);
            return std::nullopt;
        }
        tilt(*step);
    }
    return failed("the cursor did not get to the look");
}

StoryResult submit_name(SwShStoryBackend& backend){
    for (size_t c = 0; c < 3; c++){
        backend.tap(BUTTON_PLUS, 500ms);
        if (backend.wait_for(5s, [&]{ return backend.read_new_game_screen().confirm_yes; })){
            return std::nullopt;
        }
    }
    return failed("the question whether all is right did not show after the name");
}

StoryResult confirm(SwShStoryBackend& backend){
    for (size_t c = 0; c < 3; c++){
        backend.tap(BUTTON_A, 500ms);
        if (backend.wait_for(10s, [&]{ return !backend.read_new_game_screen().confirm_yes; })){
            return std::nullopt;
        }
    }
    return failed("the question whether all is right stayed after A on Yes");
}

}   //  namespace


size_t story_name_limit(StoryLanguage language){
    switch (language){
    case StoryLanguage::JAPANESE_KANA:
    case StoryLanguage::JAPANESE_KANJI:
    case StoryLanguage::CHINESE_SIMPLIFIED:
    case StoryLanguage::CHINESE_TRADITIONAL:
        return 6;
    default:
        return 12;
    }
}

std::optional<std::string> new_game_problem(const StoryNewGameChoices& choices){
    if (choices.look < 1 || choices.look > NEW_GAME_LOOKS){
        return std::format("The player look is 1 to {}.", NEW_GAME_LOOKS);
    }
    if (choices.name.empty()){
        return "The player name is empty.";
    }
    const auto& keys = KEYBOARD_POSITIONS(KeyboardLayout::QWERTY);
    for (const char ch : choices.name){
        if (!keys.contains((char)std::toupper((unsigned char)ch))){
            return "The player name can only have letters without accents, digits and - / : ' , . ? !";
        }
    }
    const size_t limit = story_name_limit(choices.language);
    if (choices.name.size() > limit){
        return std::format(
            "The player name has {} characters. The game takes at most {} in this language.",
            choices.name.size(), limit
        );
    }
    return std::nullopt;
}

StoryResult make_story_new_game(
    SwShStoryBackend& backend, const StoryNewGameChoices& choices,
    const std::function<StoryResult()>& launch,
    const std::function<StoryResult(const std::string& name)>& type_name
){
    if (std::optional<std::string> problem = new_game_problem(choices)){
        return Pokemon::StoryFailure{.code = "new_game_choices", .detail = std::move(*problem), .repeats = true};
    }
    if (StoryResult failure = launch()){
        return failure;
    }
    if (StoryResult failure = pick_language(backend, (size_t)choices.language)){
        return failure;
    }
    if (StoryResult failure = pick_look(backend, choices.look)){
        return failure;
    }
    if (!backend.wait_for(20s, [&]{ return backend.read_new_game_screen().keyboard; })){
        return failed("the keyboard for the name did not show");
    }
    //  It drops presses while it slides in.
    backend.wait(1s);
    if (StoryResult failure = type_name(choices.name)){
        return failure;
    }
    if (StoryResult failure = submit_name(backend)){
        return failure;
    }
    return confirm(backend);
}



}
}
}
