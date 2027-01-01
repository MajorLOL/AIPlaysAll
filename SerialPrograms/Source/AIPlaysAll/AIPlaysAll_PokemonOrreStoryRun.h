/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: playing the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Goes through the steps of AIPlaysAll_PokemonOrreStory.h, one after the other.
 *  OrreStoryTask knows when a step is done; this knows who walks there. In this
 *  order, until one of them gets there:
 *
 *    1. a way that is known: the player showed it before, or the program found it;
 *    2. a way that is worked out from the player's own disc (OrreRouteFinder);
 *    3. a search: walking around in the room and pressing A, only where that does
 *       no harm;
 *    4. an AI, when that is switched on;
 *    5. the player, who is asked to.
 *
 *  What worked is kept (OrreWayBook), so that the next time it is a way that is
 *  known.
 *
 *  After a lost battle the story goes on from the last save. Pokemon XD is reset
 *  for that, and everything since then has to be done again. Colosseum cannot be
 *  reset: it brings the player back to the last PC he saved at, and what happened
 *  stays. Then only the way is walked again.
 *
 *  It has no controller and no video, but an OrreStoryHost, so that a test can
 *  play through a small made-up game (add_tests_PokemonOrreStoryRun()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreStoryRun_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreStoryRun_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonOrreRoute.h"
#include "AIPlaysAll_PokemonOrreStory.h"
#include "AIPlaysAll_PokemonOrreStoryTask.h"
#include "AIPlaysAll_PokemonOrreWays.h"
#include "AIPlaysAll_PokemonOrreWorld.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A step of the story by its place: which segment, and which step of that.
struct OrreStoryPlace{
    size_t segment = 0;
    size_t step = 0;

    bool operator==(const OrreStoryPlace&) const = default;
};


//  The eyes and the hands.
class OrreStoryHost{
public:
    virtual ~OrreStoryHost() = default;

    //  The time that went into something else than looking and playing can be left
    //  out of it.
    virtual WallClock now() = 0;
    virtual void log(const std::string& text, bool warning) = 0;

    //  Reads the screen. A question about a new move is answered in here.
    virtual OrreStoryTask::Seen look(bool all, bool above) = 0;
    //  The screen was dark for a moment since the last time this was asked.
    virtual bool was_dark() = 0;

    virtual void press(const OrreStep& step, const OrreLook& look, bool in_battle) = 0;
    //  Stops when it gets dark.
    virtual void walk(const OrreWayStep& step) = 0;
    //  A line of the menu that is open, and A.
    virtual bool choose(const std::string& line) = 0;
    virtual bool choose_on_map(const std::string& place) = 0;
    //  Opens the menu of the game and closes it again: can the player walk?
    virtual bool menu_opens() = 0;

    //  What went wrong, or nothing.
    virtual std::string shop(const std::vector<std::pair<std::string, int>>& items) = 0;
    //  "ball": this one first, if there is one in the bag.
    virtual std::string throw_ball(bool second_target, const std::string& ball) = 0;
    virtual std::string save() = 0;
    //  From the first trainer of an area of Mt. Battle, until a Pokemon has this
    //  level, and then back to the counter.
    virtual std::string mt_battle(int level) = 0;
    //  After a lost battle: until the player can walk again.
    virtual std::string back_to_save() = 0;
    //  An AI does this. Not possible, too expensive or it did not work: why.
    //  "played": it was asked, so nobody knows where the player stands now.
    virtual std::string ai_plays(const std::string& goal, bool& played) = 0;

    //  Tells the player, and writes down what he does. When nobody else walked
    //  since player_is_done(), what he did in between belongs to it.
    virtual void ask_player(const std::string& what, const std::string& how) = 0;
    //  The player did something since the last time that this was asked.
    virtual bool player_played() = 0;
    //  He is done: the way that he walked.
    virtual OrreWay player_is_done() = 0;
    //  In this time there was a text or a battle.
    virtual void player_was_busy(WallClock from, WallClock to) = 0;

    virtual void step_begins(const OrreStoryPlace& place, const OrreStoryStep& step) = 0;
    //  It is saved: the story can go on from here another time.
    virtual void saved(const OrreStoryPlace& next) = 0;
};


//  Ways from the player's own disc. It knows where the player stands as long as
//  every step says so.
class OrreDiscWays{
public:
    using Rooms = std::function<std::shared_ptr<const OrreRoom>(const std::string& name)>;

    //  "check": see OrreRouteFinder.
    OrreDiscWays(Rooms rooms, const OrreMotionRules& rules, const OrreErrors& errors, std::function<void()> check = {});

    //  Nothing: it is not known where he stands or where he has to go, or no way
    //  is good enough. "why" says so.
    std::optional<OrreWay> find(const OrreStoryStep& step, std::string& why);
    //  The way that find() gave was walked, and it was right.
    void arrived();
    //  He came through the door between these two rooms.
    void entered(const std::string& from, const std::string& to);
    void lost(){ m_at.reset(); }

private:
    struct At{
        std::string room;
        OrreEntry place;
        double error = 0;
    };
    Rooms m_rooms;
    OrreMotionRules m_rules;
    OrreErrors m_errors;
    std::function<void()> m_check;
    std::optional<At> m_at;
    std::optional<At> m_end;
};
//  A route as steps of a way. An A at its end, unless he walks out of the room.
OrreWay orre_way_of_route(const OrreRoute& route, bool with_a);
//  What the step wants in this room, as far as the disc tells it.
std::optional<OrreTarget> orre_target_of_step(const OrreStoryStep& step, const OrreRoom& room);


struct OrreStoryPlan{
    OrreStoryPlace first;
    size_t last_segment = 0;
    std::vector<DqWords> favourites;
    //  Also the steps that the story can do without.
    bool optional = true;
    bool ai = false;
    uint32_t most_losses = 10;
};

class OrreStoryRun{
public:
    struct Counts{
        uint32_t steps = 0;
        uint32_t segments = 0;
        uint32_t saves = 0;
        uint32_t losses = 0;
        uint32_t asked_player = 0;
        uint32_t asked_ai = 0;
        uint32_t learned = 0;
        uint32_t snagged = 0;
    };

    //  "disc" can be nullptr.
    OrreStoryRun(
        const OrreStory& story, OrreGame game, const OrreStoryPlan& plan,
        OrreStoryHost& host, OrreWayBook& book, OrreDiscWays* disc
    );

    //  Up to the end of the last segment. What went wrong, or nothing. "progress"
    //  is told the counts after every step.
    std::string play(const std::function<void(const Counts& counts)>& progress = {});

    const Counts& counts() const{ return m_counts; }

private:
    enum class By{ NOBODY, BOOK, DISC, SEARCH, AI, PLAYER };
    enum class End{ DONE, SKIPPED, LOST, STUCK };

    struct Item{
        OrreStoryPlace place;
        const OrreStoryStep* step = nullptr;
        bool last_of_segment = false;
    };
    struct StepRun;

    End play_step(const OrreStoryStep& step, bool again);
    End train(const OrreStoryStep& step);
    std::vector<By> who_walks(const OrreStoryStep& step, const std::string& key, bool again) const;
    bool search_does_no_harm(const OrreStoryStep& step) const;
    //  Somebody else walks now: false when nobody is left. "not_a_way": what is
    //  wrong has nothing to do with the way.
    bool next_one(const OrreStoryStep& step, StepRun& run, const std::string& why, bool not_a_way);
    bool walk_on(const OrreStoryStep& step, StepRun& run, bool again);
    //  Whoever walked: the program remembers his way.
    void learn_way(const OrreStoryStep& step, StepRun& run);
    void step_is_done(const OrreStoryStep& step, StepRun& run);
    void read_level(const std::string& text);

    const OrreGame m_game;
    const OrreStoryPlan m_plan;
    OrreStoryHost& m_host;
    OrreWayBook& m_book;
    OrreDiscWays* m_disc;

    std::vector<Item> m_items;
    size_t m_first = 0;
    size_t m_end = 0;
    //  After a lost battle: the trainers of the battles that were won before, just
    //  before the step of now.
    std::vector<std::string> m_trainers_before;
    //  The rooms that the story goes to and comes from, by room.
    std::set<std::pair<std::string, std::string>> m_doors;

    //  Where the player is: after which step.
    std::string m_after;
    int m_level = 0;
    //  The Shadow Pokemon that were snagged in this run.
    std::set<std::string> m_have;
    std::string m_problem;
    Counts m_counts;
};

//  "GO M1_pc_1F M1_out": the same for the same way in another segment.
std::string orre_step_name(const OrreStoryStep& step);


void add_tests_PokemonOrreStoryRun(UnitTestDatabase& database);



}
}
#endif
