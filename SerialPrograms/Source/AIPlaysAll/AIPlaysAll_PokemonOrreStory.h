/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the story, step by step
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the Auto Story does, for both games: chapters of segments, segments of
 *  steps, as in the FireRed Auto Story. Every segment ends with a save, and the
 *  next one begins there.
 *
 *  The story itself is in AIPlaysAll_PokemonOrreStory_Colosseum.cpp and
 *  AIPlaysAll_PokemonOrreStory_XD.cpp. It names rooms as the games do ("M1_out")
 *  and says in plain English what to do and where to walk ("hint"). The hint is
 *  for whoever has to find the way when the program does not know it: the player
 *  or an AI. The pages with the chapters, docs/COLOSSEUM-AUTOSTORY.md and
 *  docs/XD-AUTOSTORY.md, are written from the same steps (orre_story_guide()).
 *
 *  Nothing here is a text of the games: "words" are single words or a few of
 *  them, to know that the right thing was said.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreStory_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreStory_H

#include <string>
#include <utility>
#include <vector>
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class OrreDo{
    //  From the title of the game to where the player can walk for the first
    //  time: the menu, the name, the film.
    NEW_GAME,
    //  Walk out of "room" to the room "to".
    GO,
    //  Leave "room" for the map of Orre, and choose the line "to" there.
    TRAVEL,
    //  Walk to "who", press A and read to the end.
    TALK,
    //  The same with a thing: a machine, a switch, a box, an item on the floor.
    USE,
    //  Walk to where something begins by itself.
    STEP_ON,
    //  Read, or watch, until the player can walk again. (With "to": he stands in
    //  that room then.) It begins by itself: when he has to walk for it, it is a
    //  STEP_ON.
    WATCH,
    //  A battle that has to be won: with "who", who is talked to, or who comes
    //  by himself ("comes").
    BATTLE,
    HEAL,
    SAVE,
    //  "items" from "who".
    BUY,
    //  Pushes and steps that are always the same: "moves".
    PUZZLE,
    //  Until the first Pokemon has "level".
    TRAIN,
    //  Something in a menu, or that nobody could describe well enough: the
    //  player (or an AI) does what "hint" says.
    BY_HAND,
};

struct OrreStoryStep{
    OrreDo what = OrreDo::WATCH;
    //  In a few words, for the log and the guide: "Miror B.", "To Phenac City".
    std::string label;
    //  The room it is done in, by the game's own name.
    std::string room;
    //  GO: a room. TRAVEL: the words of a line of the map.
    std::string to;
    //  The name of a person as the text box writes it, or "#3" for the fourth in
    //  the list of the room. Of a thing: "PC", "item", or empty.
    std::string who;
    //  What to do and where to walk, in one to three sentences.
    std::string hint;

    //  At least one of these has to be read before the step counts as done.
    //  Empty: that anything happened is enough.
    std::vector<std::string> words;
    //  Questions that need another answer than the one that goes on: words of
    //  the question, and of the line to choose.
    std::vector<std::pair<std::string, std::string>> answers;

    //  BATTLE: he comes by himself.
    bool comes = false;
    //  BATTLE: the Shadow Pokemon to snag, as the games write it: "MAKUHITA".
    std::vector<std::string> snag;
    //  BATTLE: the ball for it, before those that the player chose.
    std::string ball;
    //  BATTLE: the story goes on after losing it too.
    bool may_lose = false;
    //  BUY: how many of what.
    std::vector<std::pair<std::string, int>> items;
    //  PUZZLE: "up 1, right 2": how often to push or step, and which way.
    std::string moves;
    //  TRAIN.
    int level = 0;

    //  The program can leave it out: something useful, not a part of the story.
    bool optional = false;
    //  No source says this for sure: a guess, or two sources that differ.
    bool unsure = false;
};

struct OrreStorySegment{
    //  "C1_02_PHENAC_GYM": chapter, number, name. It stays the same for good,
    //  because it is what the program's option remembers.
    std::string id;
    std::string title;
    std::vector<OrreStoryStep> steps;
};

struct OrreStoryChapter{
    int number = 0;
    std::string title;
    std::vector<OrreStorySegment> segments;
};

struct OrreStory{
    std::vector<OrreStoryChapter> chapters;

    //  All segments, in order.
    std::vector<const OrreStorySegment*> segments() const;
};
const OrreStory& orre_story(OrreGame game);

//  In the file of each game.
OrreStory make_colosseum_story();
OrreStory make_xd_story();

//  What is wrong with it (a segment without a save, a way out that no step
//  explains), one line each. Empty: nothing.
std::vector<std::string> orre_story_problems(const OrreStory& story);

//  The page with the chapters, as Markdown.
std::string orre_story_guide(OrreGame game);

//  "M1_pc_1F" is "Phenac City, Pokemon Center, floor 1". What it does not know
//  comes back as it is.
std::string orre_room_name(const std::string& room);
//  The words of the places on the map of Orre.
const std::vector<std::string>& orre_map_places(OrreGame game);


//
//  To write the story with
//
//  Each makes one step. What it needs is in its arguments; the rest is set by
//  name: talk("M1_houseA_1F", "MAYOR", "The mayor", "Upstairs ...",
//  {.words = {"MAYOR"}}).
//
struct OrreMore{
    std::vector<std::string> words;
    std::vector<std::pair<std::string, std::string>> answers;
    bool comes = false;
    std::vector<std::string> snag;
    std::string ball;
    bool may_lose = false;
    bool optional = false;
    bool unsure = false;
};
namespace OrreStorySpec{

using Room = const char*;
using Text = const char*;

OrreStoryStep new_game(Text label, Text hint, OrreMore more = {});
OrreStoryStep go(Room room, Room to, Text hint, OrreMore more = {});
OrreStoryStep travel(Room room, Text to, Text hint, OrreMore more = {});
OrreStoryStep talk(Room room, Text who, Text label, Text hint, OrreMore more = {});
OrreStoryStep use(Room room, Text who, Text label, Text hint, OrreMore more = {});
OrreStoryStep step_on(Room room, Text label, Text hint, OrreMore more = {});
OrreStoryStep watch(Room room, Text label, Text hint, OrreMore more = {});
//  A scene that ends in another room: the game walks, not the player.
OrreStoryStep ends_in(Room room, Room to, Text label, Text hint, OrreMore more = {});
OrreStoryStep battle(Room room, Text who, Text label, Text hint, OrreMore more = {});
OrreStoryStep heal(Room room, Text hint, OrreMore more = {});
OrreStoryStep save(Room room, Text hint, OrreMore more = {});
OrreStoryStep buy(
    Room room, Text who, Text label, Text hint,
    std::vector<std::pair<std::string, int>> items, OrreMore more = {}
);
OrreStoryStep puzzle(Room room, Text label, Text hint, Text moves, OrreMore more = {});
OrreStoryStep train(Room room, int level, Text hint, OrreMore more = {});
OrreStoryStep by_hand(Room room, Text label, Text hint, OrreMore more = {});

}


void add_tests_PokemonOrreStory(UnitTestDatabase& database);



}
}
#endif
