/*  PokemonSwSh AutoStory: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The places and limits are those of GamePilot's Sword and Shield readers
 *  (https://github.com/dayfine/GamePilot, MIT, Copyright (c) 2026 dayfine),
 *  measured on 1080p frames of a Switch. White and the red of the X menu are
 *  wider here, for capture cards that show the game darker or with more contrast.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryScreens_H
#define PokemonAutomation_PokemonSwSh_AutoStoryScreens_H

#include <stddef.h>
#include <optional>

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class StoryDialog{
    NONE,
    WHITE,
    BLACK,
};
enum class StoryFade{
    NONE,
    BLACK,
    WHITE,
};
enum class StorySaveScreen{
    NOT_SHOWN,
    PROMPT,
    SAVING_OR_DONE,
};
//  The highlighted value of a row of the Options menu.
enum class StoryOptionsColumn{
    LEFT,
    MIDDLE,
    RIGHT,
};

//  The rows of the battle menu.
constexpr size_t BATTLE_SLOT_FIGHT = 0;
constexpr size_t BATTLE_SLOT_RUN = 3;


//  Where the X menu has its tiles, from left to right and from top to bottom,
//  once the Pokedex and the League Card are in it.
constexpr size_t X_MENU_COLUMNS = 5;
constexpr size_t X_MENU_TILES = 10;
constexpr size_t X_MENU_POKEDEX = 0;
constexpr size_t X_MENU_POKEMON = 1;
constexpr size_t X_MENU_BAG = 2;
constexpr size_t X_MENU_TOWN_MAP = 5;


struct StoryScreen{
    //  The X menu, and the tile that its cursor is on.
    bool main_menu = false;
    std::optional<size_t> menu_tile = std::nullopt;
    //  The highlighted row of the battle menu, when it shows.
    std::optional<size_t> battle_slot = std::nullopt;
    StoryDialog dialog = StoryDialog::NONE;
    StoryFade fade = StoryFade::NONE;
    StorySaveScreen save = StorySaveScreen::NOT_SHOWN;
    //  The Y-Comm icon in the corner: only while the player can walk.
    bool y_comm = false;
    bool options = false;
    std::optional<size_t> options_row = std::nullopt;
    std::optional<StoryOptionsColumn> options_column = std::nullopt;

    bool dialog_or_fade() const{
        return dialog != StoryDialog::NONE || fade != StoryFade::NONE;
    }
    bool operator==(const StoryScreen&) const = default;
};

StoryScreen read_story_screen(const ImageViewRGB32& frame);

//  Whether the frame shows something else than the player walking: a battle
//  menu, a fade or a dialog. Reads less than read_story_screen(), for the
//  frames of a walk.
bool story_left_overworld(const ImageViewRGB32& frame);


//  The screens of a new game. They are only read while one is made.

constexpr size_t NEW_GAME_LANGUAGE_ROWS = 5;
constexpr size_t NEW_GAME_LANGUAGES = 10;
constexpr size_t NEW_GAME_LOOK_COLUMNS = 4;
constexpr size_t NEW_GAME_LOOKS = 8;

//  The highlighted language, down the left column and then the right one.
std::optional<size_t> read_new_game_language(const ImageViewRGB32& frame);
//  The highlighted look: 1 to 4 along the top row, 5 to 8 along the bottom.
std::optional<size_t> read_new_game_look(const ImageViewRGB32& frame);
//  "Yes" highlighted on the question whether all is right.
bool new_game_confirm_yes(const ImageViewRGB32& frame);

struct StoryNewGameScreen{
    std::optional<size_t> language = std::nullopt;
    std::optional<size_t> look = std::nullopt;
    bool keyboard = false;
    bool confirm_yes = false;
};
//  "keyboard" is the Switch's own and is not read here.
StoryNewGameScreen read_new_game_screen(const ImageViewRGB32& frame);



}
}
}
#endif
