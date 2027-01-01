/*  PokemonSwSh AutoStory: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStory_Tests_H
#define PokemonAutomation_PokemonSwSh_AutoStory_Tests_H

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


void add_tests_AutoStory(UnitTestDatabase& database);

//  Its parts.
void add_tests_AutoStoryBattle(UnitTestDatabase& database);
void add_tests_AutoStoryTravel(UnitTestDatabase& database);
void add_tests_AutoStoryBoxes(UnitTestDatabase& database);
void add_tests_AutoStoryWild(UnitTestDatabase& database);
void add_tests_AutoStoryGoal(UnitTestDatabase& database);
void add_tests_AutoStoryGyms(UnitTestDatabase& database);
void add_tests_AutoStoryWoolooScreens(UnitTestDatabase& database);
void add_tests_AutoStoryWoolooBoard(UnitTestDatabase& database);
void add_tests_AutoStoryWooloo(UnitTestDatabase& database);


}
}
}
#endif
