/*  Game Boy Story Generator: what gen2_check plays on the model of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The orders, divided by ";" (or a line each with --by-hand). X and Y are the
 *  game's own places on a map; a map, item, event and Pokemon has the name of
 *  the disassembly's constant; "_" in an answer or an argument is a space.
 *
 *  Of the program:
 *      new, options, save, load        a new game, the options, START's SAVE, CONTINUE
 *      go MAP [X Y]                    walks there, fights on the way
 *      scene MAP X Y                   the same, and ends well too when the scene of that map goes on
 *      push MAP X Y WAY TIMES          the boulder that lies there
 *      talk X Y [ANSWERS]              to who or what is there; reads on, answers, fights
 *      person N [ANSWERS]              the same with a person's number on the map
 *      asks ORDER                      the order has to end at a question
 *      fails ORDER                     the order has to fail
 *      meets talk X Y, meets person N  the same as those two, up to the battle, that waits then
 *      choose A|B|C                    answers with the first of these that is there
 *      wild MAP X Y                    to and fro in the grass there until a wild Pokemon comes
 *      quiet MAP X Y                   the same, but none may come
 *      heal                            to the nurse of a Pokemon Center and healed
 *      win, flee, catch BALL, read     the battle or the text that runs
 *      run TOOL KEY=WORD ...           any of the program's routines
 *  Of the model:
 *      put MAP X Y, event NAME, noevent NAME, item NAME COUNT, mon NAME LEVEL,
 *      badge N (1 to 8 Johto, 9 to 16 Kanto), money N, clock MINUTES (later at once),
 *      reset, press BUTTON [TIMES], hold BUTTON MS, wait SECONDS, strong [no] (heals the team before every walk)
 *  To look:
 *      is EVENT, isnot EVENT           an event or a flag of the engine
 *      shows WORDS, lacks WORDS        in what the model says of itself (show prints it)
 *      said WORDS                      in what the last routine said
 *      show, plan, trace, strict       for --by-hand
 *
 */

#ifndef GBStoryGen_Model_Gen2_CheckParts_H
#define GBStoryGen_Model_Gen2_CheckParts_H

#include <string>
#include <vector>

namespace GBStoryGen{
namespace Gen2{


struct Part{
    const char* name;
    const char* editions;       //  "C", "GS", ...
    const char* orders;

    bool is_of(const std::string& edition) const{ return std::string(editions).find(edition[0]) != std::string::npos; }
};

//  Single places. The first one begins the game; every other one goes on from there.
const std::vector<Part>& places();
//  From the title screen to Red, one after the other.
const std::vector<Part>& whole_game();


}
}
#endif
