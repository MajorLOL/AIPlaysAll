/*  AIPlaysAll Auto Story of the DS games: the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Platinum from a new game to the Hall of Fame, in a DS emulator
 *  inside the program (DsStory_Emulator.h): no DS, capture card or board. The
 *  player brings the file of an emulator core and the file of the game.
 *
 *  The story itself is the file Resources/ds-story/platinum.json, which a
 *  generator makes and checks from the community's source of the game
 *  (SerialPrograms/Tools/SinnohStoryGen). What the program does in each part:
 *  docs/PLATINUM-AUTOSTORY.md.
 *
 *  Experimental: played to the end in a model of the game, not with the real
 *  one yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Program_H
#define PokemonAutomation_AIPlaysAll_DsStory_Program_H

#include <memory>
#include <string>
#include "ComputerPrograms/ComputerProgram.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace DsStory{


//  For the list of the tile "Pokemon DS games".
class PlatinumAutoStory_Descriptor : public ComputerProgramDescriptor{
public:
    explicit PlatinumAutoStory_Descriptor(std::string category);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


void add_tests_DsStoryProgram(UnitTestDatabase& database);


}
}
}
#endif
