/*  Pokemon LZA - Trade Helper
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_TradeHelper_H
#define PokemonAutomation_PokemonLZA_TradeHelper_H

#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_TradeHelperProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class TradeHelper_Descriptor : public MultiSwitchProgramDescriptor{
public:
    TradeHelper_Descriptor();
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class TradeHelper : public TradeHelperProgram{
public:
    using Descriptor = TradeHelper_Descriptor;

    TradeHelper();
};



}
}
}
#endif
