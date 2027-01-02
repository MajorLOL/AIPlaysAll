/*  AIPlaysAll Pokémon Ultra Sun and Ultra Moon: "Auto Story"
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The beginning of a new game (UsumStory_Beginning.h) with its settings, the file with
 *  the way that was learned, and the file of the run.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumStory_Story_Program_H
#define PokemonAutomation_AIPlaysAll_UsumStory_Story_Program_H

#include <memory>
#include "ComputerPrograms/ComputerProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


class AutoStory_Descriptor : public ComputerProgramDescriptor{
public:
    AutoStory_Descriptor();
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


}
}
}
#endif
