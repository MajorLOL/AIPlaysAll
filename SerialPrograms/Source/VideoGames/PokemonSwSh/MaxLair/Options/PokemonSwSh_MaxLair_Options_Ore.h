/*  Max Lair Options (Dynite Ore)
 *
 *  AIPlaysAll: how much ore to keep, and when to earn it back.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_Options_Ore_H
#define PokemonAutomation_PokemonSwSh_MaxLair_Options_Ore_H

#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_Ore.h"
#include "PokemonSwSh_MaxLair_Options.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


class OreOptions : public GroupOption{
public:
    //  Earning ore back is only for the programs that reset the game.
    explicit OreOptions(bool can_earn);

    OreLimits limits() const;

    using ConfigOption::check_validity;

    //  "boss_slot": the path that the host plays, zero is any.
    //  "host_resets": the host resets to keep its path.
    std::string check_validity(size_t boss_slot, bool host_resets) const;

private:
    const bool m_can_earn;

public:
    SimpleIntegerOption<uint16_t> KEEP;
    SimpleIntegerOption<uint16_t> EARN_BELOW;
    SimpleIntegerOption<uint16_t> EARN_UNTIL;
    StaticTextOption EARN_DESCRIPTION;
};




}
}
}
}
#endif
