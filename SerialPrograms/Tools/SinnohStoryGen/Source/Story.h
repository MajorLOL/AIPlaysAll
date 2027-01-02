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

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <ostream>
#include <memory>
#include <set>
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
    int32_t y = 0;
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
    //  Only on the DS (PlatinumSteps.cpp).
    std::vector<Footstep> grass;                //  The ends of a row to walk up and down
    int level = 0;                              //  To train to
    int chance = 0, low = 0, high = 0;          //  A wild one: % of the battles here, and its levels
    int item = 0;
    int move = 0;
    int slot = -1;                              //  In the party
    int money = 0;                              //  What the player surely has, before he buys
    std::vector<std::pair<int, int>> list;      //  Items to buy, and how many
    bool fighter = false;                       //  Teach and use_item: the starter
    std::vector<int> only;                      //  Teach: only when it was one of these
    std::vector<std::pair<int, int>> beat;      //  Trainers that the player makes sure of: object, trainer
    bool bicycle = false;                       //  On it when the step starts
    size_t heal = 0, back = 0;                  //  Where the ways to the nurse and back start in happenings()
    //  One of several doors is the right one: its number in the game's memory,
    //  and the world after going through it. The story takes the first.
    std::vector<std::pair<int, std::shared_ptr<const World>>> doors;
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
    //  On the DS: what the game remembers at its end, for DsStoryJson.cpp.
    std::set<int> flags;
    std::map<int, int> vars;
    std::map<int, int> items;
    std::vector<PartyMon> party;
    int money = 0;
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
    void lift(int x, int z);                //  Platinum: with this one of several
    void down_the_water();                  //  Platinum: to the next floor
    void boulder(int object, int x, int z); //  Platinum: onto this tile, or down the hole there
    void heal();                            //  At the nurse of the Pokemon Center we stand in
    void visit_center(const std::string& center);
    void item(int object);                  //  An item on the ground
    void buy(const std::string& item, int count);   //  Not played: only noted
    void catch_one(const std::string& species);     //  Not played: the party grows
    void fly(const std::string& map);
    void note(const std::string& text);

    //  On the DS (PlatinumSteps.cpp): what the game leaves to its player there.
    void start_game();                      //  The names and the options
    //  In the grass of this map. Bought balls are for this.
    void catch_wild(const std::string& species);
    void teach(const std::string& item, const std::string& species);
    //  The program decides which of its moves goes, or that none does. `only`: the
    //  starters for which it is worth it.
    void teach_fighter(const std::string& item, const std::vector<std::string>& only = {});
    using Shopping = std::vector<std::pair<std::string, int>>;
    void shop(int clerk, const Shopping& list);
    //  To the clerk of a mart who sells the usual things, and back.
    void visit_mart(const std::string& mart, const Shopping& list);
    void use_item(const std::string& item, int count);
    void use_on_fighter(const std::string& item, int count = 1);
    //  Trainers on the way, for the experience and the money: into their sight, or
    //  up to them.
    void beat(int object);
    void beat(std::initializer_list<int> objects);
    void stand_by(int object);              //  In front of a hard fight
    void mend();                            //  The party is made well with what is in the bag
    void bicycle(bool on);
    //  The game drew one door of this room: the number it keeps of each, and its warp.
    void right_door(const std::vector<std::pair<int, size_t>>& doors);
    //  In the grass of this map, up to the level of platinum_level() or
    //  diamond_level(). The other maps lead to a nurse, the last one is where she is.
    void train(const std::string& fight, std::initializer_list<const char*> way);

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
    void to_grass(StoryStep& step, const std::string& for_what);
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
    int m_level = 5;                    //  The starter has at least this one
    std::vector<Checkpoint> m_checkpoints;
};


struct Chapter{
    const char* id;
    const char* title;
    void (*play)(Story& story);
};
const std::vector<Chapter>& chapters();
const std::vector<Chapter>& platinum_chapters();    //  PlatinumStory.cpp
const std::vector<Chapter>& diamond_chapters();     //  DiamondStory.cpp: Diamond and Pearl on the DS
//  The level that the starter needs before a fight (PlatinumLevels.cpp, DiamondLevels.cpp).
int platinum_level(const std::string& fight, int starter);
int diamond_level(const std::string& fight, int starter);

//  Plays the story up to and with a checkpoint (empty: all of it). True if
//  nothing stopped it. `until` is a chapter ("04") or a checkpoint ("04.02").
bool play_story(Story& story, const std::string& until, std::ostream& out);


}
}
#endif
