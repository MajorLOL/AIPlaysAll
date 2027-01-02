/*  Pokemon LGPE AutoStory: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The boxes, buttons and bars of the game, by their colors and places. Nothing
 *  here reads text, so it works in every language of the game. The places were
 *  measured on public recordings of the game (December 2026).
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryScreens_H
#define PokemonAutomation_PokemonLGPE_AutoStoryScreens_H

#include <stddef.h>
#include <optional>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonLGPE_AutoStoryGround.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


enum class StoryShows{
    //  Nothing of the below: the player walks around, or a scene plays.
    OTHER,
    BLACK,
    WHITE,
    //  Somebody speaks: the white box in the middle, or the bar of a battle.
    TEXT,
    //  The same, with a question: a small box above the end of the text.
    CHOICE,
    //  FIGHT, POKEMON and BAG.
    BATTLE_MENU,
    //  The moves to choose from.
    MOVES,
    //  Two against two: which of the opponents a move is for.
    TARGETS,
    //  A wild Pokemon: Get ready, Bag, Help and Run away.
    CATCH_MENU,
    //  After "Get ready": the ball is in the hand, and waits for a throw.
    BALL,
    //  A Pokemon that knows four moves wants to learn another: which one goes?
    LEARN,
    //  The moves that somebody in a Pokemon Center teaches the partner, or the
    //  floors of a lift.
    LESSON,
    //  The menu of X: the row of Pokedex, bag, party and so on.
    MAIN_MENU,
    //  "Save your progress" or "Back to your adventure".
    SAVE_PAGE,
    //  The options of the game.
    OPTIONS,
    //  Another page with the bar of button hints at the bottom.
    PAGE,
    //  The keyboard of the console, for a name.
    KEYBOARD,
    //  A new game: the nine languages to choose from.
    LANGUAGES,
};
const char* name_of(StoryShows shows);

struct StoryScreen{
    StoryShows shows = StoryShows::OTHER;
    //  MOVES, CATCH_MENU, LESSON, SAVE_PAGE, OPTIONS, LANGUAGES: the row of the
    //  cursor, from the top.
    //  TARGETS: the opponent from the left.
    //  MAIN_MENU: the icon from the left. None: not seen.
    std::optional<size_t> cursor;
    //  MOVES: how many there are. LEARN: with the new one, 5.
    size_t rows = 0;
    //  MOVES, LEARN: the row of a move of the type Fighting. None: there is none.
    std::optional<size_t> fighting;
    //  The same for the type Electric. MOVES: the last one of them.
    std::optional<size_t> electric;
    //  BATTLE_MENU: that of the second Pokemon, two against two. It has BACK.
    bool second = false;
    //  TEXT, CHOICE: it is in the bar of a battle, or below the cards of the
    //  party that get experience.
    bool battle = false;
    bool experience = false;
};

StoryScreen read_story_screen(const ImageViewRGB32& frame);

//  How full the HP bar of the opponent is, 0 to 1. None: it does not show.
std::optional<double> read_opponent_hp(const ImageViewRGB32& frame);

//  The picture made small and gray, for GroundView.
GroundPicture make_ground_picture(const ImageViewRGB32& frame);

//  The name of a wild Pokemon, at the top right.
extern const ImageFloatBox STORY_WILD_NAME_BOX;



}
}
}
#endif
