/*  Pokemon LZA - Box Trade With a Link Code
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#ifndef PokemonAutomation_PokemonLZA_BoxTradeWithCode_H
#define PokemonAutomation_PokemonLZA_BoxTradeWithCode_H

#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_LinkTradePrograms.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class BoxTradeWithCode_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BoxTradeWithCode_Descriptor();
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class BoxTradeWithCode : public BoxTradeWithCodeProgram{
public:
    using Descriptor = BoxTradeWithCode_Descriptor;

    BoxTradeWithCode();
};



}
}
}
#endif
