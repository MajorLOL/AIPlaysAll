/*  Pokemon SV - Trade Helper
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonSV_TradeHelper_H
#define PokemonAutomation_PokemonSV_TradeHelper_H

#include "NintendoSwitch/Programs/LinkTrade/NintendoSwitch_TradeHelperProgram.h"

namespace PokemonAutomation{
    class Logger;
    class UnitTestDatabase;
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSV{


//  The species of the Pokemon under the cursor in the boxes, as a slug. Empty:
//  a nickname, or it could not be read.
std::string read_trade_helper_species(Logger& logger, Language language, const ImageViewRGB32& screen);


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


void add_tests_TradeHelper(UnitTestDatabase& database);



}
}
}
#endif
