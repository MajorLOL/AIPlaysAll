/*  AIPlaysAll Auto Story of the DS games: plays one step of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Walks a path, talks, fights, heals, buys, trains: what one step of the story
 *  file asks for, whatever comes between. It looks at the game's memory at
 *  every picture. What it can't put right itself it throws, and then
 *  DsStory_Runner goes back to the last checkpoint. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_StepPlayer_H
#define PokemonAutomation_AIPlaysAll_DsStory_StepPlayer_H

#include <stddef.h>
#include <stdint.h>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#include "DsStory_Battle.h"
#include "DsStory_Console.h"
#include "DsStory_Memory.h"
#include "DsStory_Menus.h"
#include "DsStory_Runner.h"
#include "DsStory_StoryFile.h"
#include "DsStory_Walker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//  A step that went wrong. Another try may go better.
class StepError : public std::runtime_error{
public:
    //  "state" is what the game showed.
    StepError(const std::string& problem, std::string state);
    const std::string& state() const{ return m_state; }

private:
    std::string m_state;
};
class LostBattle : public StepError{
public:
    LostBattle(std::string opponent, std::string state);
    const std::string& opponent() const{ return m_opponent; }

private:
    std::string m_opponent;
};
//  Not errors: thrown out of the middle of a step.
struct ShinyLeftOpen{};
struct StoryIsOver{};


//  Hands every picture on, and tells somebody now and then that time passes.
class WatchedConsole : public DsConsole{
public:
    WatchedConsole(DsConsole& console, uint32_t every, std::function<void()> tell);

    virtual void frame(uint16_t buttons, std::optional<Touch> touch) override;
    virtual uint64_t frames() const override{ return m_console.frames(); }
    virtual const uint8_t* ram() const override{ return m_console.ram(); }
    virtual std::vector<uint32_t> picture() const override{ return m_console.picture(); }
    virtual std::vector<uint8_t> save_state() override{ return m_console.save_state(); }
    virtual bool load_state(const std::vector<uint8_t>& state) override{ return m_console.load_state(state); }
    virtual void reset() override{ m_console.reset(); }

private:
    DsConsole& m_console;
    uint32_t m_every;
    uint32_t m_left;
    std::function<void()> m_tell;
};


//  Like "12:34" or "1:02:03", of the game's own time.
std::string time_text(uint64_t pictures);
//  The starter in the party, by its line; the highest level counts. -1: none.
int fighter_slot(const std::vector<Pokemon>& party, uint16_t starter);
//  What a state of the story file says and the game doesn't, in plain English.
//  "perhaps": trainers who don't count.
std::vector<std::string> differences(const GameMemory& memory, const StoryState& state, const std::set<uint16_t>& perhaps);


class StepPlayer{
public:
    using Log = std::function<void(const std::string&)>;
    //  After a visit to a nurse: a good moment to keep the DS as it is.
    using Rested = std::function<void(bool in_training)>;

    //  "tell" is called now and then while the game runs.
    StepPlayer(
        DsConsole& console, const StoryFile& story, const StorySettings& settings,
        StoryProgress& progress, Log log, std::function<void()> tell
    );

    const GameMemory& memory() const{ return m_menus.memory(); }
    FieldMenus& menus(){ return m_menus; }

    //  Before the first step of a checkpoint.
    void begin(size_t checkpoint);
    //  A battle was lost: into the next ones with nearly full HP.
    void be_careful(bool careful){ m_careful = careful; }
    //  "in_training": goes on in the middle of a training, on its grass.
    void play(size_t step, int extra_levels, bool in_training, const Rested& rested);

    //  Until the player can walk, whatever is going on. Says no to questions.
    void calm_down();
    bool stands_on(const StorySpot& spot) const;
    //  Over the loaded map, and through the doors that the story knows.
    void go_to(const StorySpot& spot);

    //  Trains in the grass of a step that was played before, starting from a
    //  tile on the way from the nurse to it and ending there. False: its way
    //  doesn't pass here.
    bool train_again(const StoryStep& step, const StorySpot& here, int levels);

    //  What the game shows, and what happened last: for a tester's report.
    std::string look() const;
    //  Level, HP and badges into the progress.
    void look_at_party();

private:
    enum class Now : uint8_t{ FREE, MOVING, BUSY };
    enum class Walked : uint8_t{
        ON,             //  all legs are done
        HERE,           //  the next leg isn't walked, or something comes of it
        BUSY,
        BLOCKED,
        OFF,            //  he stands beside the path
    };
    struct Settled{
        bool busy = false;          //  something was going on
        bool other_battle = false;  //  a battle that nobody told of: it may have pushed a scene away
    };
    //  A path that is being walked.
    struct Track{
        std::vector<Leg> legs;
        size_t next = 0;
        StorySpot end;
        const StoryPath* path = nullptr;
        bool beside_will_do = false;    //  somebody may stand on the end by now
        uint32_t tries = 0;         //  of a leg that something has to come of
        uint32_t waits = 0;         //  because something is in the way
        uint32_t detours = 0;
        uint32_t chases = 0;        //  after somebody who walks about
        uint64_t since = 0;         //  the picture at which it got on last

        bool is_over() const{ return next >= legs.size(); }
        const Leg& leg() const{ return legs[next]; }
        std::set<std::tuple<int, int, Facing>> no_use;
    };
    using Enough = std::function<bool()>;

    [[noreturn]] void fail(const std::string& problem) const;
    void detail(const std::string& text);
    void picture(uint16_t buttons = BUTTON_NONE);

    Now now() const;
    PlayerState player() const;
    std::vector<Pokemon> party() const;
    Bag bag() const;
    std::string where() const;
    std::optional<MapObject> person_at(int x, int z, double height) const;
    std::optional<MapObject> person(int id) const;
    bool stands_on(const StorySpot& spot, const PlayerState& player) const;

    //  Walking.
    void follow(const StoryPath& path, const StorySpot& from, const Enough& enough = nullptr, bool beside_will_do = false);
    void follow(Track& track, const Enough& enough);
    Walked walk(Track& track);
    void act(Track& track);
    void finish(Track& track);
    void nothing_came(Track& track);
    void got_on(Track& track);
    void forget_beaten(Track& track) const;
    bool ends_beside(Track& track) const;
    bool ends_early(Track& track) const;
    bool find_place(Track& track, const PlayerState& player) const;
    //  After something that nobody told of, which began on this tile.
    void look_where_it_led(Track& track, const Place& from);
    void blocked(Track& track);
    //  "around": past what is in the way of the next leg. False: no way.
    bool rejoin(Track& track, bool around);
    void must_rejoin(Track& track);
    void step_back(Track& track);
    bool wait_until(uint32_t pictures, const std::function<bool()>& done);
    uint16_t buttons_for(const Track& track, const PlayerState& player) const;
    bool is_slope_ahead(const Track& track, const PlayerState& player) const;
    WaySearch search_from(const PlayerState& player) const;
    bool is_loaded(const StorySpot& spot, const PlayerState& player) const;

    //  Presses.
    bool press_towards(Facing direction, uint32_t pictures, const std::function<bool()>& done);
    bool press_button(uint16_t button);
    bool would_roll(const PlayerState& player) const;
    bool press_a_against(Facing direction);
    bool face(Facing direction);
    void press_a(Track& track);
    bool walk_up_to(Track& track, const MapObject& object);
    std::optional<Facing> side_of(const MapObject& object) const;
    void push(Track& track);
    void slide(Track& track);
    void ride(bool on);

    //  What comes up.
    Settled settle(const Track& track);
    ScriptAnswers answers_for(const Track& track) const;
    void screen(Scene scene);
    void hall_of_fame();
    void shop();
    bool battle_begins() const;
    //  False: none came.
    bool fight();
    bool goes_on_after_loss();
    BattlePlan plan_for(const BattleState& state) const;
    const StoryBattle* battle_of(const BattleState& state) const;
    ForgetChoice forget_choice() const;

    //  The fighter.
    double health() const;
    int attacks_left() const;
    bool is_tired() const;
    size_t tiles_to_nurse() const;
    int battles_to_nurse() const;
    std::vector<ItemStack> reserve() const;
    //  From the bag, until so much of its HP is there. "all": with what is kept
    //  for hard battles too, and PP and the helpers.
    void heal_from_bag(double wanted, bool all);
    bool use(uint16_t item, int slot, int move = 0);
    void look_after(const Track& track);
    void hide_from_wild();

    //  Steps.
    void new_game();
    void beat(const StoryStep& step);
    void beat(uint16_t trainer, int object, const StorySpot& end);
    void beat_who_looked_away(const Leg& leg);
    void heal(const StoryStep& step);
    void mend();
    void wake_helper(int least);
    void buy(const StoryStep& step);
    void catch_one(const StoryStep& step);
    void teach(const StoryStep& step);
    void visit_nurse(const StoryStep& step);
    void train(const StoryStep& step, int wanted, bool in_training, const Rested& rested);
    void doors(const StoryStep& step);
    void use_item(const StoryStep& step);
    void patrol(const StoryStep& step, const Enough& enough);

    //  A door that the story goes through.
    struct Door{
        StorySpot at;
        Facing direction = Facing::UP;
        bool by_step = false;
        uint16_t to = 0;
    };
    //  The first door on the way from here to there.
    std::optional<Door> door_to(const StorySpot& spot, const PlayerState& player) const;

private:
    WatchedConsole m_console;
    const StoryFile& m_story;
    const StorySettings& m_settings;
    StoryProgress& m_progress;
    Log m_log;
    FieldMenus m_menus;
    std::deque<std::string> m_details;

    size_t m_checkpoint = 0;
    size_t m_step = 0;
    uint16_t m_pressing = 0;
    uint32_t m_unseen = 0;
    const StoryStep* m_shopping = nullptr;
    //  Where scenes start and doors are, by map.
    std::map<uint16_t, std::set<std::pair<int, int>>> m_avoid;
    //  Holes that can't be seen, and the tiles that the story walks on there.
    std::map<uint16_t, std::set<std::pair<int, int>>> m_holes;
    std::map<uint16_t, std::set<std::pair<int, int>>> m_known;
    std::map<uint16_t, std::vector<Door>> m_doors;
    bool m_hard_is_told = false;            //  the file says which battles are

    std::vector<uint16_t> m_wanted;         //  species to catch now
    bool m_training = false;
    bool m_careful = false;
    std::vector<uint16_t> m_no_effect;      //  items that didn't help just now
    bool m_had_battle = false;              //  since the last look after the fighter
    bool m_had_wild = false;
    uint16_t m_caught = 0;
    bool m_bought = false;
    uint16_t m_last_trainer = 0;            //  of the last battle, 0 a wild one
};


}
}
}
#endif
