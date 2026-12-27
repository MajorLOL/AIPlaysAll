/*  AIPlaysAll Azur Lane (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tile of Azur Lane: a daily round, and a stage again and again with the
 *  game's own Auto-Search. How they play: AIPlaysAll_AzurLanePlay.h.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_AzurLane_H
#define PokemonAutomation_AIPlaysAll_AzurLane_H

#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace AzurLane{


class AzurLaneList : public PanelListDescriptor{
public:
    AzurLaneList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};


}
}
}
#endif
