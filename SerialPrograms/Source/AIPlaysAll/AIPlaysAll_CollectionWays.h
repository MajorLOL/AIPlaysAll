/*  AIPlaysAll Collection Ways
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What to do for a Pokemon that a save misses: the program that catches or
 *  finds it, with its options already filled in, an AI that plays the game for
 *  it, or what has to happen first (evolve, trade, another version).
 *
 *  Nothing here looks at a screen or presses a button. The page "Collection"
 *  shows it, and opens the program.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CollectionWays_H
#define PokemonAutomation_AIPlaysAll_CollectionWays_H

#include <set>
#include <string>
#include <utility>
#include <vector>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_CollectionData.h"

namespace PokemonAutomation{
class JsonObject;
class UnitTestDatabase;
namespace AIPlaysAll{
namespace Collection{


//  A game as one player has it.
struct Player{
    std::string game;               //  "PokemonFRLG"
    std::string version;            //  "firered"
    std::set<std::string> owned;    //  what it has or had
};

struct Way{
    enum class Kind{
        CATCH,          //  a program catches it
        FIND,           //  a program finds it, the player catches it
        AI,             //  an AI plays the game and gets it
        EVOLVE,         //  out of "from"
        TRADE,          //  out of "from", which has to be traded
        BREED,          //  the egg of "from"
        SHINY,          //  a program hunts it as a shiny: that can take days
        IN_GAME,        //  it is in the game; no program does it
        CHOICE,         //  the save took another one of its group
        OTHER_VERSION,  //  only the version "from" has it
        OTHER_GAME,     //  it comes from another game
        EVENT,          //  only from an event
    };
    Kind kind = Kind::IN_GAME;
    std::string program;    //  the identifier of its program; empty: none
    QJsonObject options;    //  what to fill in there; the rest stays as the player has it
    bool many = false;      //  the program looks for more than one species at once
    std::string from;
    std::string item;       //  TRADE: what "from" has to hold
};

//  All ways to get a species, the best first; never empty.
std::vector<Way> ways_to(const CollectionData& data, const Player& player, const std::string& slug);

//  What a save misses, by what to do for it.
struct Step{
    Way way;                //  of all its species if it is "many", else of the first
    std::vector<std::string> slugs;
};
//  What a program can do comes first, and the most species.
std::vector<Step> plan(const CollectionData& data, const Player& player);

//  Puts "options" in the settings of a program. An object is filled in, all
//  else takes the place of what was there.
void merge_options(JsonObject& settings, const QJsonObject& options);

//  All that can be filled in, by program: for the test that looks whether the
//  programs take it (check_filled_options() in PanelLists.h).
std::vector<std::pair<std::string, std::vector<QJsonObject>>> all_fillings(const CollectionData& data);


//  ---- in words, in the language of the interface

//  "Catch it with Auto Story", "Trade it", ...: what the button or the line of
//  a step says. "program": the name of the program.
QString way_title(const Way& way, const QString& program);
//  A sentence more about it.
QString way_words(const CollectionData& data, const Way& way);
//  "In the wild: Route 1 (50%)", "Evolves from Pidgey at level 18".
QString record_words(const GameInfo& game, const Record& record);

//  The versions of other games in which it can be had, as in "Sword".
std::vector<std::pair<const GameInfo*, const VersionInfo*>> other_games(const CollectionData& data, const std::string& game, const std::string& slug);


void add_tests_CollectionWays(UnitTestDatabase& database);


}
}
}
#endif
