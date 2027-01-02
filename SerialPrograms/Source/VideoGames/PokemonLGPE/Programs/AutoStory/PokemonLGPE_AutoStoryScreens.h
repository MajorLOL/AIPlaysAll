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
#include <array>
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
    //  The partner up close, with icons on the right: to play with it and its
    //  secret techniques, or the five of those.
    PARTNER,
    //  The map of Kanto, to choose where to fly to.
    MAP,
    //  "Go to Lavender Town using the Secret Technique Sky Dash?"
    FLIGHT,
    //  What a Poke Mart sells, and how many of one thing to buy.
    SHOP,
    AMOUNT,
    //  The bag, with its pockets first.
    BAG,
    //  What is in one of them, above the party; and "Which Pokemon will you use
    //  it on?"
    POCKET,
    //  "Use this item", "Move this item" and "Cancel".
    ITEM,
    //  Another page with the bar of button hints at the bottom.
    PAGE,
    //  The keyboard of the console, for a name.
    KEYBOARD,
    //  A new game: the nine languages to choose from.
    LANGUAGES,
};
const char* name_of(StoryShows shows);

//  A square of the map: its cursor goes from one to the next.
struct StoryMapSquare{
    int column = 0;
    int row = 0;
    bool operator==(const StoryMapSquare&) const = default;
};

struct StoryScreen{
    StoryShows shows = StoryShows::OTHER;
    //  MOVES, CATCH_MENU, LESSON, SAVE_PAGE, OPTIONS, LANGUAGES, PARTNER, FLIGHT,
    //  SHOP, ITEM: the row of the cursor, from the top.
    //  BAG, POCKET: the thing that it is on, in rows of four.
    //  TARGETS: the opponent from the left.
    //  MAIN_MENU: the icon from the left, or THE_PARTNER: the one above them.
    //  None: not seen.
    std::optional<size_t> cursor;
    static constexpr size_t THE_PARTNER = 5;
    //  MOVES: how many there are. LEARN: with the new one, 5. PARTNER: 2, or 5
    //  for the secret techniques.
    size_t rows = 0;
    //  MOVES, LEARN: the row of a move of the type Fighting. None: there is none.
    std::optional<size_t> fighting;
    //  The same for the type Electric. MOVES: the last one of them.
    std::optional<size_t> electric;
    //  The same for the types Flying and Psychic: what works on the Pokemon of
    //  Erika, and the partner learns in Celadon City.
    std::optional<size_t> against_grass;
    //  CHOICE: how many answers there are below the one of the cursor. None: not
    //  seen.
    std::optional<size_t> answers_below;
    //  BATTLE_MENU: that of the second Pokemon, two against two. It has BACK.
    bool second = false;
    //  TEXT, CHOICE: it is in the bar of a battle, or below the cards of the
    //  party that get experience.
    bool battle = false;
    bool experience = false;
    //  MAP: where the cursor is. None: not seen.
    std::optional<StoryMapSquare> square;
    //  MAP: the partner can fly to the town below the cursor.
    bool can_fly = false;
    //  CATCH_MENU: one of this kind was caught before. None: the panel with the
    //  name of the wild Pokemon does not show yet.
    std::optional<bool> caught_before;
    //  The credits roll. What it shows is not to be trusted then: now and then the
    //  names look like a text.
    bool credits = false;
    //  POCKET: how many things are on the screen, up to eight.
    size_t things = 0;
    //  POCKET: the Pokemon of the cursor, where it is to choose one.
    std::optional<size_t> target;
    //  POCKET: how full the HP bar of each Pokemon of the party is, 0 to 1. None:
    //  there is none, or the cursor is on it.
    std::array<std::optional<double>, 6> party{};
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
