/*  AIPlaysAll Auto Story of the DS games: plays the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays a story file (DsStory_StoryFile.h) on a DsConsole, from a new game or
 *  from the save, to the Hall of Fame. The game's memory is the truth: before
 *  every press it knows where the player stands and what the game waits for, so
 *  a wild Pokemon, a trainer who turns round or a person in the way is only a
 *  detour. After every checkpoint it compares what the game remembers with the
 *  story file, saves in the game, and keeps the whole state of the DS: what
 *  goes wrong after that starts there again, with other luck. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Runner_H
#define PokemonAutomation_AIPlaysAll_DsStory_Runner_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include "DsStory_BattleChoice.h"
#include "DsStory_Console.h"
#include "DsStory_Memory.h"
#include "DsStory_Menus.h"
#include "DsStory_StoryFile.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace DsStory{


struct StorySettings{
    uint16_t starter = 390;             //  387, 390 or 393: the one of the story file
    NewGame new_game;                   //  names, boy or girl
    bool start_new_game = false;        //  a new game, or go on from the save
    //  The checkpoint to play first. Empty: found by itself from the save. The
    //  player must stand where it starts.
    std::string start_at;
    std::string stop_after;             //  a checkpoint. Empty: to the end
    WildPolicy wild = WildPolicy::FIGHT;//  on the way, while the fighter is healthy
    ShinyPolicy shiny = ShinyPolicy::CATCH;
    int extra_levels = 0;               //  on top of each training
    uint32_t tries = 5;                 //  per checkpoint, before it gives up
    //  For testers: when the game remembers something else than the story file
    //  after a checkpoint, and it does so at every try, go on all the same.
    bool go_on_with_other_state = false;
};

struct StoryProgress{                   //  for the screen, the log and the counters
    std::string checkpoint;             //  its id. Empty: not started yet
    std::string title;
    std::string step;
    size_t checkpoint_index = 0;
    size_t checkpoint_count = 0;
    size_t step_index = 0;
    size_t step_count = 0;
    int badges = 0;
    int level = 0;                      //  of the starter, and its HP
    int hp = 0;
    int max_hp = 0;
    uint64_t battles = 0;
    uint64_t wins = 0;
    uint64_t losses = 0;
    uint64_t caught = 0;
    uint64_t resets = 0;                //  back to a state or to the save
    uint64_t saves = 0;
};

//  What the story needs of the program around it.
class StoryHost{
public:
    virtual ~StoryHost() = default;

    virtual void log(const std::string& text) = 0;
    virtual void progress(const StoryProgress& progress) = 0;
    //  Before each new try: what went wrong, and what the game showed.
    virtual void failed(const std::string& problem, const std::string& state){ (void)problem; (void)state; }

    //  Whole states of the DS, kept by name on the disk. An empty state: this
    //  one isn't needed any more.
    virtual void keep_state(const std::string& name, const std::vector<uint8_t>& state) = 0;
    //  Empty: there is none.
    virtual std::vector<uint8_t> kept_state(const std::string& name) = 0;
};

enum class StoryEnd : uint8_t{
    HALL_OF_FAME,
    STOPPED_AFTER,                      //  the checkpoint of the settings is done
    LEFT_OPEN_SHINY,                    //  a shiny Pokemon, and the player goes on
};
const char* to_string(StoryEnd end);

//  Says where, why, and what the player can do about it.
class StoryError : public std::runtime_error{
public:
    StoryError(const std::string& problem, std::string state);
    //  What the game showed (describe() of DsStory_Menus.h).
    const std::string& state() const{ return m_state; }

private:
    std::string m_state;
};

//  Plays until the end of the story, the checkpoint to stop after, or a shiny
//  Pokemon that the settings leave to the player. Throws a StoryError when it
//  can't go on. What DsConsole::frame() throws (the player stops the program)
//  goes through untouched.
StoryEnd play_story(DsConsole& console, const StoryFile& story, const StorySettings& settings, StoryHost& host);


//  Where in the story a game is.
struct StoryPosition{
    //  How many checkpoints are done: the next one to play. Nothing: it doesn't
    //  fit, and "text" says which one comes closest and what is different.
    std::optional<size_t> done;
    //  The player stands where that checkpoint ended.
    bool at_its_end = false;
    std::string text;
};
//  For the button "where am I". Of the game that runs, with its map loaded.
StoryPosition find_position(const GameMemory& memory, const StoryFile& story, const StorySettings& settings);


void add_tests_DsStoryRunner(UnitTestDatabase& database);


}
}
}
#endif
