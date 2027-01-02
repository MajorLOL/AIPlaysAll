/*  AIPlaysAll Collection Import
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the programs tell the collection (AIPlaysAll_Collection.h): what they
 *  caught, which Pokemon they read in the boxes, and what the table of the
 *  FireRed and LeafGreen story has.
 *
 *  None of these throws, and a program goes on when the collection cannot be
 *  written: it is there for the page "Collection" only.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CollectionImport_H
#define PokemonAutomation_AIPlaysAll_CollectionImport_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace Pokemon{
struct CollectedPokemonInfo;
}
namespace AIPlaysAll{
namespace Collection{


//  Of this installation. "program": the identifier of a program, or the game
//  that it starts with ("PokemonSV:AutoStory", "PokemonSV"). "version": empty
//  when the program does not know which one it plays.

//  One Pokemon was caught. More than one slug: it was one of these, which is
//  not enough to write down.
void program_caught(const std::string& program, const std::set<std::string>& slugs, const std::string& version = std::string());

//  Names as a game writes them ("PIDGEY", "Mr. Mime"): the save has or had them.
void names_registered(const std::string& program, const std::vector<std::string>& names, const std::string& version = std::string());
//  The same by their numbers in the National Pokedex.
void numbers_registered(const std::string& program, const std::vector<int>& numbers, const std::string& version = std::string());

//  What was read in the boxes. "all": these are all boxes of the save.
void boxes_seen(const std::string& program, const std::vector<std::optional<Pokemon::CollectedPokemonInfo>>& boxes, bool all);

//  A table with how often each species was caught, at a save of the game, and
//  the same at the save before (the same table: nothing new, as at the start).
struct Tally{
    int caught = 0;
    int shiny = 0;
};
void table_saved(
    const std::string& program, const std::string& version,
    const std::map<std::string, Tally>& before, const std::map<std::string, Tally>& now
);

//  What programs of this installation wrote down before there was a
//  collection: the table of the FireRed and LeafGreen story.
void import_known();

//  "MR.MIME" -> "mr-mime"; empty: no Pokemon, or more than one (NIDORAN).
std::string slug_of_name(const std::string& name);


void add_tests_CollectionImport(UnitTestDatabase& database);


}
}
}
#endif
