/*  AIPlaysAll Pokémon Ultra Sun and Ultra Moon: "Record My Walk"
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Writes what the recorder (UsumStory_Recorder.h) sees in a file, for the walks of an
 *  Auto Story. The player plays; the program only watches.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_Program_H
#define PokemonAutomation_AIPlaysAll_UsumStory_Program_H

#include <memory>
#include "ComputerPrograms/ComputerProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


class RecordMyWalk_Descriptor : public ComputerProgramDescriptor{
public:
    RecordMyWalk_Descriptor();
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


}
}
}
#endif
