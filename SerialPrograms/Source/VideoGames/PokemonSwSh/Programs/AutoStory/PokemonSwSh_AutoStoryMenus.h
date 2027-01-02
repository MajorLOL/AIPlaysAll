/*  PokemonSwSh AutoStory: menus, text and battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Ported from GamePilot (https://github.com/dayfine/GamePilot, MIT,
 *  Copyright (c) 2026 dayfine), with its timings.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryMenus_H
#define PokemonAutomation_PokemonSwSh_AutoStoryMenus_H

#include <functional>
#include <string>
#include <vector>
#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Presses X again when it did nothing, at most "presses" times in all.
StoryResult open_story_menu(SwShStoryBackend& backend, size_t presses = 3);
StoryResult close_story_menu(SwShStoryBackend& backend);

//  Opens the X menu if it is not open and puts its cursor on a tile. The game
//  keeps the cursor where it was the last time.
StoryResult go_to_story_menu_tile(SwShStoryBackend& backend, size_t tile);

//  The player can walk: the Y-Comm icon shows, or the X menu opens (and is
//  closed again).
StoryResult confirm_story_control(SwShStoryBackend& backend, size_t presses = 3);

//  The goal of the story, from the overworld and back to it. It can be empty: the
//  menu shows none, or it did not open.
StoryGoal look_at_story_goal(SwShStoryBackend& backend);
//  Against the goal "before". NOT_SEEN: one of the two is empty.
enum class StoryGoalChange{
    NEW,
    SAME,
    NOT_SEEN,
};
StoryGoalChange look_for_new_story_goal(SwShStoryBackend& backend, const StoryGoal& before);
//  A failure when the menu still gives the goal "before". "what" is what should
//  have changed it. What is not seen passes.
StoryResult expect_new_story_goal(SwShStoryBackend& backend, const StoryGoal& before, const std::string& what);

//  From the overworld, and back to it, with a second try. Calls "note" when the
//  game saved, also when the program is stopped in it: the game finishes a save
//  that it has started by itself. A failure: the game did not save.
StoryResult save_story(SwShStoryBackend& backend, const std::function<void()>& note);

//  From the start of the game through its title screen into its save, up to the
//  player who can walk: the X menu opened and was closed again. The Y-Comm icon
//  is not enough here, it shows a moment before the player can walk.
StoryResult enter_story_save(SwShStoryBackend& backend);

//  A Potion, the first item of the bag, for the first of the party.
StoryResult use_story_potion(SwShStoryBackend& backend);

//  The options the story is played with: fast text, no battle effects, battle
//  style Set, new Pokemon to the boxes, no nicknames, no autosave, movies
//  skipped.
StoryResult set_story_options(SwShStoryBackend& backend);


struct StoryMash{
    //  Through text and scenes with B instead of A, where A would talk to
    //  someone again.
    bool with_b = false;
    //  Run from a battle first (twice), and only then fight it.
    bool flee = false;
    //  Until the battle menu shows, instead of until the player can walk.
    bool until_battle = false;
    //  The story goes on when the player loses. Else a lost battle is a failure.
    bool may_lose = false;
    Milliseconds timeout = std::chrono::minutes(10);
};

//  Through text, scenes and battles, until the player can walk. A battle is
//  fought as the backend's battle plan says, and the backend's battle_end says how
//  the last one ended.
StoryResult mash_story(SwShStoryBackend& backend, const StoryMash& mash);

struct StoryTalk{
    //  The directions to look in, one after the other, until A starts a text, or the
    //  battle that "mash" wants. None: the way the player looks now.
    std::vector<double> faces = {};
    //  They start to talk themselves, so nothing is pressed until then.
    bool wait_for_them = false;
    //  For the text or the scene to start.
    Milliseconds start_timeout = std::chrono::milliseconds(2500);
    //  What comes after it.
    StoryMash mash = {};
};

//  Talks to who or what is in front of the player, and on as mash_story().
StoryResult talk_story(SwShStoryBackend& backend, const StoryTalk& talk);

//  Whether the player can walk, seen from X, which opens the menu then. It is
//  closed again.
bool story_control_is_free(SwShStoryBackend& backend, StoryResult& failure);



}
}
}
#endif
