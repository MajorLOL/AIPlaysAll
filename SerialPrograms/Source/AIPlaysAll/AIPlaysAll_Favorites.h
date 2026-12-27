/*  AIPlaysAll Favorites
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs with a star: they are at the top of the list of their game (the
 *  programs page, see AIPlaysAll_Setup.cpp). They are one list for every
 *  installation, in the settings folder of installation 1. A star is an entry of
 *  its own in the file, so two installations that each give one at the same time
 *  keep both.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Favorites_H
#define PokemonAutomation_AIPlaysAll_Favorites_H

#include <set>
#include <QString>

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{


//  The programs (HomeProgram::id) with a star, as the file has them now. In a
//  run of the tests nothing is read or kept: they begin without any.
std::set<QString> favorites();

//  Gives a program its star, or takes it away. False when it could not be kept.
bool set_favorite(const QString& id, bool favorite);

void add_tests_Favorites(UnitTestDatabase& database);



}
}
#endif
