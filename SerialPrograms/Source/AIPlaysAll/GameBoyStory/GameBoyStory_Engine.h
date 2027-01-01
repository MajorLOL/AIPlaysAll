/*  AIPlaysAll: plays the story of a Game Boy Pokemon game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the segments of a StoryScript (GameBoyStory_Script.h) one after the
 *  other. In a segment it is always the first step that is not done that comes
 *  next: after every routine the engine looks at the memory of the game, so a
 *  battle, a text or a lost fight in between changes nothing but the way there.
 *  A segment ends with a save in the game.
 *
 *  - The team is healed when the first Pokemon is weak, and before that wild
 *    Pokemon are beaten on the way as long as they bring something.
 *  - After a lost battle the game goes on from the Pokemon Center by itself, with
 *    what was learned. The team then trains some levels at the segment's place
 *    and tries again.
 *  - When nothing changes any more, or a step does not work, the game is reset
 *    and goes on from the last save, some frames earlier or later: another try
 *    with other luck.
 *
 *  No Qt here. The console throws to stop it (OperationCancelledException); the
 *  engine lets that through.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GameBoyStory_Engine_H
#define PokemonAutomation_AIPlaysAll_GameBoyStory_Engine_H

#include <stdint.h>
#include <deque>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
#include "GameBoyStory_Script.h"
#include "GameBoyStory_Side.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{


struct EngineOptions{
    //  Of StoryScript::starters. In a game that goes on it is seen in the team.
    int starter = 0;
    bool new_game = false;
    //  Also when none was asked for, but the cartridge has no saved game (then
    //  nothing is lost), unless "start" says where to begin.
    bool new_game_if_none = false;
    int start = -1;                 //  Of StoryScript::segments; -1: the first that is not done
    int end = -1;                   //  The last one that is played; -1: all
    int retries = 3;                //  From one save: so often when something goes wrong
    int battle_tries = 10;          //  In one segment: so many lost battles
    int extra_levels = 0;           //  On top of what the story trains to
    bool save_after_healing = false;
    uint32_t seed = 0;
};


class EngineListener{
public:
    virtual ~EngineListener() = default;

    enum class Tone{ PLAIN, GOOD, BAD };
    virtual void log(const std::string& text, Tone tone){ (void)text; (void)tone; }
    //  What a routine did, for a log: "talk person_number=1: ...".
    virtual void routine(const std::string& text){ (void)text; }
    //  A segment begins. "badges": how many the player has.
    virtual void segment(size_t index, size_t badges){ (void)index; (void)badges; }
    virtual void segment_done(size_t index, uint64_t frames){ (void)index; (void)frames; }
    //  A step begins (1 is the first one), and what it does in words.
    virtual void step(size_t number, size_t count, const std::string& doing){ (void)number; (void)count; (void)doing; }
    //  Saved in the game: "next" is the segment to go on with.
    virtual void saved(size_t next){ (void)next; }
    //  A badge was won: how many there are now.
    virtual void badge(size_t badges){ (void)badges; }
    virtual void battle(bool trainer){ (void)trainer; }
    virtual void lost(const std::string& where, int times){ (void)where; (void)times; }
    virtual void level(const std::string& species, int level){ (void)species; (void)level; }
    virtual void caught(const std::string& species){ (void)species; }
    //  A step failed; the game is still as the failure left it.
    virtual void failed(size_t index, size_t number, const std::string& why){ (void)index; (void)number; (void)why; }
    //  Reset, and on from the last save (or from a new game): the "tries"th
    //  time in a row.
    virtual void reset(int tries, bool to_save){ (void)tries; (void)to_save; }
};


struct StoryEnd{
    bool done = false;
    //  Not done: where, and why.
    size_t segment = 0;
    size_t step = 0;                //  1 is the first one
    std::string why;
    //  It ended because the same battles were lost again and again.
    bool lost = false;
};


//  "C1_03_BROCK (Defeat Brock (Boulder Badge))"
std::string segment_words(const Segment& segment);
//  "Brock (Pewter City Gym)": the label, or words made of what the step says.
std::string step_words(const GameSide& side, const Step& step);
//  "3h 12m" of the game.
std::string game_time(uint64_t frames);

//  Whether any group of the conditions holds. None: "nothing".
bool conditions_hold(GameSide& side, const StoryScript& script, uint32_t first, uint16_t count, bool nothing);
//  The step is for this starter and this edition.
bool is_for(const Step& step, int starter, int edition);
//  The first segment that is not done. A segment without conditions is done
//  when a later one is. segment_count: all are done.
size_t first_open_segment(GameSide& side, const StoryScript& script);


//  The segments of all stories of a family in one list: each id once, in the
//  order of the stories.
struct ListedSegment{
    std::string id;
    std::string title;
    std::string only_in;                    //  "Yellow"; empty: in every story
};
std::vector<ListedSegment> listed_segments(const std::vector<const StoryScript*>& stories);
//  -1: the story has none with this id.
int segment_with_id(const StoryScript& story, const std::string& id);


//  What to do with a new move when four are known.
struct MoveChoice{
    bool learn = false;
    std::string forget;             //  Learned instead of this one
};
//  "must": the story needs it, whatever it is worth.
MoveChoice choose_move(const GameSide& side, const Mate& mate, int move, bool must);


class Engine{
public:
    Engine(
        const StoryScript& script, GameSide& side, StoryConsole& console,
        const EngineOptions& options, EngineListener& listener
    );

    //  Until the last segment is done, or it does not work.
    StoryEnd run();

    //  The last routines and what came of them, for a report.
    const std::deque<std::string>& last() const{ return m_last; }

private:
    //  A step does not work: on from the last save.
    struct Trouble{ std::string why; };
    //  A battle was lost: the player is back at the last Pokemon Center.
    struct Lost{ std::string where; };
    enum class Mode{ STORY, TRAIN, CATCH };

    const StoryScript& m_script;
    GameSide& m_side;
    StoryConsole& m_console;
    const EngineOptions m_options;
    EngineListener& m_listener;
    std::mt19937 m_random;
    std::deque<std::string> m_last;

    //  --- The run
    //  It ends here: no more tries, or nothing that trying again would change.
    struct GiveUp{ std::string why; bool lost = false; };

    int m_starter;
    bool m_new_game;                //  This run began with a new one
    size_t m_segment = 0;
    size_t m_saved = 0;             //  The segment that the last save belongs to
    bool m_has_save = false;        //  Made in this run
    bool m_options_set = false;
    int m_tries = 0;                //  Since the last segment that worked
    int m_losses = 0;               //  In this segment
    int m_train_to = 0;             //  After a lost battle; 0: go on
    int m_badges = -1;              //  -1: not looked yet
    std::map<int, int> m_levels;    //  By family
    std::map<uint16_t, int> m_prices;

    //  --- The segment: what is done of it since it (or its last try) began
    std::vector<bool> m_done;
    std::set<size_t> m_left_out;    //  Optional ones that did not work
    size_t m_at = 0;                //  The step that is played
    const Step* m_step = nullptr;   //  Null: none yet, or the training after a loss

    //  --- The step
    int m_no_way = 0;
    int m_refused = 0;              //  What was tried did not work
    int m_texts = 0;                //  A walk that was ended by a text
    int m_heals = 0;                //  Ways to a Pokemon Center
    bool m_no_center = false;       //  There is no way to one from here
    bool m_from_talk = false;       //  What comes now comes from the talk of the step
    size_t m_answer = 0;            //  The next of the step's answers
    std::map<std::string, int> m_asked;
    bool m_said_yes = false;
    std::string m_forget;           //  The move that goes for a new one; "-": none
    int m_battles = 0;

    //  --- To see that nothing goes on
    struct Watch{
        uint64_t mark = 0;
        Place place;
        int battles = 0;
        size_t step = (size_t)-1;
        int same = 0;
        uint64_t since = 0;
        uint64_t begun = 0;         //  This step
        std::set<uint16_t> maps;
    };
    Watch m_watch;

    void log(const std::string& text, EngineListener::Tone tone = EngineListener::Tone::PLAIN);
    Did run_tool(const std::string& tool, const Input& input);
    Did choose(const std::vector<std::string>& words);
    void note(const std::string& what, const Did& did);

    void begin();
    void find_starter();
    void begin_new_game();
    //  False: there is none.
    bool load_save();
    void go_back();
    void play_segment();
    void play_on(const Segment& segment);
    void begin_pass();
    void begin_step(size_t number, size_t count);
    void lost(const std::string& where);
    void save(size_t next);
    void look_at_team();
    void watch(int minutes);

    //  --- Steps
    const Step& step_at(size_t number) const;
    bool applies(size_t number) const;
    bool lasts(const Step& step) const;
    //  It is a way out of a map: needed for itself.
    bool leaves(const Step& step) const;
    bool holds(const Step& step);
    bool is_done(size_t number);
    //  The end of the segment: all are done.
    size_t next_step();

    //  True: it was carried out. False: it goes on, call it again.
    bool play(const Step& step);
    bool walk(const Step& step);
    //  The bag is full, and somebody wants to give something: something of
    //  little worth goes, or else a TM that nobody of the story learns any more.
    void make_room();
    bool talk(const Step& step);
    bool buy(const Step& step);
    bool sell(const Step& step);
    bool teach(const Step& step);
    bool use(const Step& step);
    bool catch_one(const Step& step);
    bool field(const Step& step);
    bool fly(uint16_t map);
    bool push(const Step& step);
    bool elevator(const Step& step);
    bool lead(const Step& step);
    bool puzzle(const Step& step);

    //  Goes on to that map; true: there.
    bool walk_to_map(uint16_t map);
    //  Up to a person or a thing and A; true: something was said, or happened.
    bool go_and_talk(uint16_t map, int person, int x, int y);
    //  The routine says that it did not get there (yet), or not at all.
    bool is_under_way(const Did& did);
    //  Counts what did not work; too often: the step is given up.
    void refused(const std::string& why);
    //  Some steps to and fro around the place until a battle has come.
    void wander(uint16_t map, int x, int y);

    //  --- What comes in between
    //  Until the player can walk: battles, texts and questions.
    void settle();
    void fight();
    bool wants_to_catch(int dex) const;
    void answer(const Question& question);
    bool answer_new_move(const Question& question);
    //  True: something was done for the team, look again.
    bool care();
    bool heal_with_items(int until_percent);
    bool heal_at_center();
    //  The places in the team of those that are meant, the best one first.
    std::vector<int> members_for(const std::string& who);
};


}
}
}
#endif
