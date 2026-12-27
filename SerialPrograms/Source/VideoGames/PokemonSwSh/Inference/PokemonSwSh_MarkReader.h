/*  Mark Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The marks of wild Pokemon ("Rare Mark", "the Recluse"). The game shows them with
 *  the ribbons, on the last page of the summary. This finds the mark in the text that
 *  is read there.
 */

#ifndef PokemonAutomation_PokemonSwSh_MarkReader_H
#define PokemonAutomation_PokemonSwSh_MarkReader_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  In the order of the game.
enum class Mark{
    NONE,
    UNKNOWN,    //  There is a mark, but not which one.

    Lunchtime,
    SleepyTime,
    Dusk,
    Dawn,
    Cloudy,
    Rainy,
    Stormy,
    Snowy,
    Blizzard,
    Dry,
    Sandstorm,
    Misty,
    Fishing,
    Curry,
    Uncommon,
    Rare,
    Rowdy,
    AbsentMinded,
    Jittery,
    Excited,
    Charismatic,
    Calmness,
    Intense,
    ZonedOut,
    Joyful,
    Angry,
    Smiley,
    Teary,
    Upbeat,
    Peeved,
    Intellectual,
    Ferocious,
    Crafty,
    Scowling,
    Kindly,
    Flustered,
    PumpedUp,
    ZeroEnergy,
    Prideful,
    Unsure,
    Humble,
    Thorny,
    Vigor,
    Slump,

    END_LIST,
};
std::string mark_to_string(Mark mark);

struct MarkResult{
    Mark mark = Mark::NONE;
    std::string text;   //  Where it was read.
};

//  Finds a mark in the lines of text of a screen by its name. With "titles" also by the title
//  that it gives: only where no moves, abilities and natures are, which can look like one
//  ("Gentile" is a nature and nearly "il Gentile").
MarkResult find_mark(Language language, const std::vector<std::string>& lines, bool titles);



enum class MarkFilter{
    ANYTHING,       //  Also no mark at all.
    ANY_MARK,
    TIME_OR_WEATHER,
    PERSONALITY,

    //  "FIRST_MARK + (int)mark" is that mark.
    FIRST_MARK = 100,
};
const EnumDropdownDatabase<MarkFilter>& MarkFilter_Database();

//  A mark that can't be read well enough to say which one it is matches every filter:
//  better to stop once too often than to throw the right one away.
bool mark_filter_match(MarkFilter filter, Mark mark);



void add_tests_MarkReader(UnitTestDatabase& database);



}
}
}
#endif
