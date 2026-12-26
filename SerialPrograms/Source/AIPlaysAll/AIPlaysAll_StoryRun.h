/*  AIPlaysAll: the FireRed / LeafGreen AutoStory in the built-in mGBA, on its own
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Finds what goes wrong in the AutoStory without a console:
 *
 *      AIPlaysAll --play-story <folder>
 *
 *  plays the story in the program's own emulator (AIPlaysAll_MgbaBuiltIn.h)
 *  with nobody there: no window, no board, no capture card. The program sees
 *  only the picture and presses only buttons, as on a Switch. Waiting is
 *  skipped (Common/Cpp/Concurrency/VirtualClock.h), so hours of the game pass
 *  in a fraction of the time.
 *
 *  The game is the user's own, a file on this computer; the program has none
 *  and downloads none.
 *
 *  Everything of the run is in "folder", apart from the user's own settings:
 *
 *      run.json            what to do (StoryRunPlan). The only file needed.
 *      game.sav            the cartridge's save
 *      UserSettings/       the settings and files of the program for this run
 *      AIPlaysAll.log      the log
 *      checkpoints/<name>/ one for each save in the game: the save, the
 *                          program's options and files. A run can start from
 *                          any of them.
 *      failures/<name>/    one for each step that failed: the screen, the
 *                          last minute before it as one picture, a save state
 *                          of mGBA of that moment, and what the game itself
 *                          says (team, badges, money, place)
 *      report.md           all of it as a list, written again as it goes
 *      stop                make this file to stop the run
 *
 *  The exit code: 0 when the story went as far as asked (or was stopped by a
 *  limit or by "stop"), 1 when the program stopped with an error or before
 *  that, 2 when the run could not start.
 *
 *  What is read from the game's memory is only written down. It never helps
 *  the program: that would hide what goes wrong on a console.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StoryRun_H
#define PokemonAutomation_AIPlaysAll_StoryRun_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Json/JsonObject.h"

class QApplication;

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{


extern const char* const PLAY_STORY_OPTION;         //  "--play-story"


//  run.json. An unknown name in it is an error: a typing mistake in an option
//  would otherwise cost a night.
struct StoryRunPlan{
    //  "game": the file of FireRed or LeafGreen (.gba). In the folder of the
    //  run unless it is a whole path.
    std::string game;
    //  "start": "new" starts a new game, "last" goes on from the newest
    //  checkpoint (a new game when there is none), anything else is the name of
    //  a checkpoint, or its number.
    std::string start = "last";
    //  "options": the options of the AutoStory by the names they have in the
    //  settings ("STARTER": "charmander", ...), over the ones of the
    //  checkpoint.
    JsonObject options;
    //  "real_time": true plays as slowly as a console.
    bool real_time = false;
    //  "work_rate": how fast time goes while the program works, compared to
    //  the real one (VirtualClock). Below 1 makes this computer look faster.
    double work_rate = 1.0;
    //  "stop_after_minutes" (real ones) and "stop_after_game_hours" (hours
    //  played in this run): 0 = no limit.
    double stop_after_minutes = 0;
    double stop_after_game_hours = 0;
    //  "stop_without_save_hours": hours played without a save after which the
    //  run counts as stuck. 0 = never.
    double stop_without_save_hours = 8;
};

//  "error": what is wrong with it; empty = fine.
StoryRunPlan parse_story_run_plan(const JsonObject& json, std::string& error);


//  A save, or a failure, of the run: a folder with its about.json.
struct StoryRunEntry{
    bool failure = false;
    size_t number = 0;
    std::string name;               //  "0012-C1_05_BROCK-03"
    std::string part_id;            //  Where the program goes on from this save (a failure: from the save before it)
    size_t step = 0;                //  1-based, as the option "Start step"
    std::string doing;              //  "Battle: ... (step 5 of 12 of Defeat Brock)"
    std::string why;                //  A failure's message
    int64_t played_ms = 0;          //  Of the game, over all runs before it
    int64_t first_played_ms = 0;    //  The first save at this place (only the last one is kept)
    int64_t clock_ms = 0;           //  The time on the program's clock, since 1970: its files have times too
    std::string memory;             //  What the game's memory said
    std::string checkpoint;         //  A failure: the save it went back to
};
JsonObject story_run_entry_json(const StoryRunEntry& entry);
std::optional<StoryRunEntry> parse_story_run_entry(const JsonObject& json);

//  The checkpoint that "start" means ("last", a number, a name), or nothing.
const StoryRunEntry* find_story_checkpoint(const std::vector<StoryRunEntry>& entries, const std::string& start);

//  How the run stands, for the report.
struct StoryRunState{
    std::string game;               //  "FireRed (BPRE)"
    std::string started;            //  "a new game", "checkpoint 0012-..."
    std::string now;                //  "Defeat Brock, step 5 of 12: Battle"
    std::string end;                //  Empty while it runs
    int64_t played_ms = 0;          //  In this run
    int64_t real_ms = 0;
    size_t first_number = 0;        //  The entries from this number on are of this run
};
//  report.md: how far it came, and the failures, those that happen most first.
std::string story_run_report(const StoryRunState& state, const std::vector<StoryRunEntry>& entries);


//  The folder after the option, or nothing without the option. An empty
//  folder: the option was given without one.
std::optional<std::string> story_run_folder(int argc, char* argv[]);

//  At the start of the program, before its first thread and before it asks for
//  its folders: reads run.json, puts the data of this process in the folder and
//  turns on the clock that skips waiting. False (it is printed why): the program
//  ends with exit code 2.
bool prepare_story_run(const std::string& folder);

//  The run itself. Returns the exit code.
int run_story(QApplication& application);


void add_tests_StoryRun(UnitTestDatabase& database);


}
}
#endif
