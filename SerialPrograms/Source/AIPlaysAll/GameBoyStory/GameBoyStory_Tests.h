/*  AIPlaysAll: the tests of the Game Boy stories
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GameBoyStory_Tests_H
#define PokemonAutomation_AIPlaysAll_GameBoyStory_Tests_H

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace GameBoyStory{


//  The engine on a small made-up game, and the tables of the stories.
void add_tests_GameBoyStory(UnitTestDatabase& database);


}
}
}
#endif
