/*  PokemonSwSh AutoStory: a new game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryNewGame_H
#define PokemonAutomation_PokemonSwSh_AutoStoryNewGame_H

#include <functional>
#include <optional>
#include <string>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  By their place in the game's list: down the left column, then down the right
//  one. The list has one more, Korean (7).
enum class StoryLanguage{
    ENGLISH = 0,
    SPANISH = 1,
    FRENCH  = 2,
    GERMAN  = 3,
    ITALIAN = 4,
    JAPANESE_KANA       = 5,    //  Without kanji.
    JAPANESE_KANJI      = 6,
    CHINESE_SIMPLIFIED  = 8,
    CHINESE_TRADITIONAL = 9,
};

struct StoryNewGameChoices{
    StoryLanguage language = StoryLanguage::ENGLISH;
    //  1 to 8.
    size_t look = 1;
    std::string name = "Shield";
};

//  The characters that a name can have at most.
size_t story_name_limit(StoryLanguage language);

//  Why these cannot be played, for the user. None: they can.
std::optional<std::string> new_game_problem(const StoryNewGameChoices& choices);

//  From the game's start ("launch" starts it) to the opening scene. "type_name"
//  types on the Switch's keyboard, which shows then.
StoryResult make_story_new_game(
    SwShStoryBackend& backend, const StoryNewGameChoices& choices,
    const std::function<StoryResult()>& launch,
    const std::function<StoryResult(const std::string& name)>& type_name
);



}
}
}
#endif
