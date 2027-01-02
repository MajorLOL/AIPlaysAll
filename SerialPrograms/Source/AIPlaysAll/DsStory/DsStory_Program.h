/*  AIPlaysAll Auto Story of the DS games: the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Platinum, Diamond or Pearl from a new game to the Hall of Fame, in a
 *  DS emulator inside the program (DsStory_Emulator.h): no DS, capture card or
 *  board. The player brings the file of an emulator core and the file of the
 *  game, and that file says which game it is.
 *
 *  The stories themselves are the files Resources/ds-story/<game>.json, which a
 *  generator makes and checks from the community's sources of the games
 *  (SerialPrograms/Tools/SinnohStoryGen). What the program does in each part:
 *  docs/PLATINUM-AUTOSTORY.md and docs/DIAMOND-PEARL-AUTOSTORY.md.
 *
 *  Experimental: played to the end in a model of the games, not with the real
 *  ones yet.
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
class AutoStory_Descriptor : public ComputerProgramDescriptor{
public:
    explicit AutoStory_Descriptor(std::string category);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


void add_tests_DsStoryProgram(UnitTestDatabase& database);


}
}
}
#endif
