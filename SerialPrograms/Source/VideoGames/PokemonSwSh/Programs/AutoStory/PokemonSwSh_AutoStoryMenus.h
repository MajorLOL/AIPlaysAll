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

#include "PokemonSwSh_AutoStoryBackend.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


StoryResult open_story_menu(SwShStoryBackend& backend);
StoryResult close_story_menu(SwShStoryBackend& backend);

//  The player can walk: the Y-Comm icon shows, or the X menu opens (and is
//  closed again).
StoryResult confirm_story_control(SwShStoryBackend& backend);

//  From the overworld, and back to it.
StoryResult save_story(SwShStoryBackend& backend);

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
    Milliseconds timeout = std::chrono::minutes(10);
};

//  Through text, scenes and battles, until the player can walk. A battle is
//  fought with the third move, and on with the move the cursor is on.
StoryResult mash_story(SwShStoryBackend& backend, const StoryMash& mash);

//  Talks to who or what is in front of the player, and on as mash_story().
StoryResult talk_story(SwShStoryBackend& backend, bool until_battle);



}
}
}
#endif
