/*  AIPlaysAll Arknights (the phone, over USB)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tile of Arknights: a daily round, a stage again and again with the
 *  game's own Auto Deploy, Recruit, and a list of the player's operators (how
 *  they play: AIPlaysAll_ArknightsPlay.h), and AI Plays for what is new each
 *  time (AIPlaysAll_ArknightsAI.h).
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Arknights_H
#define PokemonAutomation_AIPlaysAll_Arknights_H

#include "CommonFramework/Panels/PanelList.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


class ArknightsList : public PanelListDescriptor{
public:
    ArknightsList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};


}
}
}
#endif
