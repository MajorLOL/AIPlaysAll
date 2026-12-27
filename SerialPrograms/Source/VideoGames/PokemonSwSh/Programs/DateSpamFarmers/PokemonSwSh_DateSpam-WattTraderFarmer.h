/*  Watt Trader Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_WattTraderFarmer_H
#define PokemonAutomation_PokemonSwSh_WattTraderFarmer_H

#include <string>
#include "CommonTools/Options/LanguageOCROption.h"
#include "CommonTools/Options/StringSelectTableOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


class WattTraderFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    WattTraderFarmer_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};



class WattTraderFarmer : public SingleSwitchProgramInstance{
public:
    using Descriptor = WattTraderFarmer_Descriptor;
    WattTraderFarmer();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    void buy_one(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  AIPlaysAll: whether to buy the item that the arrow points to. Always yes if the list is empty.
    enum class Choice{
        BUY,
        NOT_WANTED,
        CANT_READ,
    };
    std::string read_item(SingleSwitchProgramEnvironment& env);
    Choice read_choice(SingleSwitchProgramEnvironment& env);

private:
    //  AIPlaysAll: only buy these.
    OCR::LanguageOCROption LANGUAGE;
    StringSelectTableOption ITEMS;

    size_t m_names_read = 0;
};



}
}
}
#endif



