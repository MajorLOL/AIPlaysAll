/*  Raid Item Farmer (OHKO)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_RaidItemFarmerOHKO_H
#define PokemonAutomation_PokemonSwSh_RaidItemFarmerOHKO_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "NintendoSwitch/NintendoSwitch_MultiSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


class RaidItemFarmerOHKO_Descriptor : public MultiSwitchProgramDescriptor{
public:
    RaidItemFarmerOHKO_Descriptor();
};



//  AIPlaysAll: What each Switch does in the raid.
class RaidItemFarmerOHKO_Console : public GroupOption{
public:
    RaidItemFarmerOHKO_Console(std::string label, bool host);

    bool catches() const{ return !m_host && CATCH; }

private:
    const bool m_host;

public:
    StaticTextOption HOST_LABEL;
    SimpleIntegerOption<uint8_t> MOVE_SLOT;
    BooleanCheckBoxOption CATCH;
};


class RaidItemFarmerOHKO : public MultiSwitchProgramInstance{
public:
    using Descriptor = RaidItemFarmerOHKO_Descriptor;
    RaidItemFarmerOHKO();

    virtual void update_active_consoles(size_t switch_count) override;
    virtual void program(MultiSwitchProgramEnvironment& env, CancellableScope& scope) override;

private:
    const RaidItemFarmerOHKO_Console& console_options(size_t index) const;
    void wait_for_catch_menu(ConsoleHandle& console, ProControllerContext& context) const;

private:
    BooleanCheckBoxOption BACKUP_SAVE;
    RaidItemFarmerOHKO_Console CONSOLE0;
    RaidItemFarmerOHKO_Console CONSOLE1;
    RaidItemFarmerOHKO_Console CONSOLE2;
    RaidItemFarmerOHKO_Console CONSOLE3;
//    SectionDivider m_advanced_options;
    MillisecondsOption WAIT_FOR_STAMP_DELAY0;
    MillisecondsOption ENTER_STAMP_MASH_DURATION0;
    MillisecondsOption RAID_START_MASH_DURATION0;
    MillisecondsOption RAID_START_TO_ATTACK_DELAY0;
    MillisecondsOption ATTACK_TO_CATCH_DELAY0;
    MillisecondsOption RETURN_TO_OVERWORLD_DELAY0;
    MillisecondsOption CATCH_TO_OVERWORLD_DELAY0;
    MillisecondsOption TOUCH_DATE_INTERVAL0;
};




}
}
}
#endif
