/*  Sinnoh Story Generator: the story, as steps
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A chapter is a list of steps: where to go, whom to talk to, which scene to
 *  start. Each step is played in the World, so a step that Diamond's own
 *  scripts and maps do not allow stops the run. One file per badge
 *  (StoryChapter00.cpp ...).
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Story_H
#define PokemonAutomation_SinnohStoryGen_Story_H

#include "World.h"

#include <functional>
#include <initializer_list>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  Where the player stands.
struct Stand{
    int map = 0;
    int x = 0, z = 0;
    Dir facing = Dir::North;
};

struct StoryStep{
    std::string kind;       //  "go", "warp", "walk", "talk", "check", "trigger", "press", "push",
                            //  "heal", "item", "buy", "catch", "fly", "note"
    std::string text;
    Stand from;
    Stand to;
    //  What it is about, as far as it has it.
    int target_map = -1;
    int object = -1;
    std::string gfx;
    int x = -1, z = -1;     //  The tile of the person or the thing (or to walk to)
    int script = -1;
    int warp = -1;
    std::string what;       //  The item or the Pokemon
    int count = 0;
    std::vector<int> answers;
    //  The part of World::happenings() that belongs to it.
    size_t first = 0;
    size_t last = 0;
};

//  A part of the story that starts and ends where the player can save.
struct Checkpoint{
    std::string id;
    std::string title;
    Stand start;
    Stand end;
    std::vector<StoryStep> steps;
    std::vector<std::string> checks;
    Journal journal;
    int badges = 0;
};

class Story{
public:
    Story(World& world, std::ostream& out);

    World& world(){ return m_world; }

public:
    //  The report of the last one, and the start of the next one.
    void checkpoint(const std::string& id, const std::string& title);
    void finish();
    //  Called when a checkpoint has started: what goes before its own steps.
    void on_checkpoint(std::function<void(const std::string& id)> started){ m_started = std::move(started); }
    //  The story stops when this one is done.
    void stop_after(const std::string& id){ m_until = id; }

    //  Steps. Maps by their name in pret/pokediamond ("ROUTE_201").
    //  To a map that joins this one, or through the nearest warp to it.
    void go(const std::string& map);
    //  Several in a row.
    void go(std::initializer_list<const char*> maps);
    //  Through a warp of this map by its number, for maps with more of them.
    void warp(size_t index);
    void walk(int x, int z);
    //  By the tile as the runtime's map counts it (Maps.h).
    void walk_local(int x, int z);
    void walk_near(int x, int z);           //  Next to it
    void talk(int object);                  //  By its number on the map
    void talk(int object, const std::vector<int>& answers);
    void check(int x, int z);               //  A on a sign, a switch, a hidden item
    void check(int x, int z, const std::vector<int>& answers);
    void trigger(int script);               //  Step on the tiles that start a scene
    void answer(int value);                 //  For the next question
    void press(Dir dir, int times = 1);
    void push(Dir dir, int times = 1);      //  A boulder
    void heal();                            //  At the nurse of the Pokemon Center we stand in
    void visit_center(const std::string& center);
    void item(int object);                  //  An item on the ground
    void buy(const std::string& item, int count);   //  Not played: only noted
    void catch_one(const std::string& species);     //  Not played: the party grows
    void fly(const std::string& map);
    void note(const std::string& text);

    //  Checks: the run stops when it is not so.
    void expect_map(const std::string& map);
    void expect_badge(int badge);
    bool has_item(const std::string& item) const;
    void expect_item(const std::string& item);
    void expect_flag(int flag, bool on = true);
    void expect_var(int var, int value);
    void expect_beaten(int trainer);
    //  The rival has a team for each starter: `first` is his with Turtwig, against
    //  Piplup, then the ones against Turtwig and Chimchar.
    void expect_rival_beaten(int first);

    const std::vector<Checkpoint>& checkpoints() const{ return m_checkpoints; }
    int item_number(const std::string& name) const;

private:
    //  The steps: begin() before the player moves, done() after it.
    StoryStep begin(const std::string& kind) const;
    void done(StoryStep step, const std::string& text);
    Stand stand() const;
    void about(StoryStep& step, int object) const;
    void checked(const std::string& text);
    void report();
    [[noreturn]] void fail(const std::string& text);

private:
    World& m_world;
    std::ostream& m_out;
    std::string m_until;
    std::function<void(const std::string& id)> m_started;
    bool m_open = false;
    std::vector<int> m_given;           //  The answers for the next step
    std::vector<Checkpoint> m_checkpoints;
};


struct Chapter{
    const char* id;
    const char* title;
    void (*play)(Story& story);
};
const std::vector<Chapter>& chapters();

//  Plays the story up to and with a checkpoint (empty: all of it). True if
//  nothing stopped it. `until` is a chapter ("04") or a checkpoint ("04.02").
bool play_story(Story& story, const std::string& until, std::ostream& out);


}
}
#endif
