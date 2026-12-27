/*  BDSP SID Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_SidFinder_H
#define PokemonAutomation_PokemonBDSP_SidFinder_H

#include <set>
#include <vector>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Rng/PokemonBDSP_SidSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


class SidFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    SidFinder_Descriptor();
};


class TrainerIdDisplay : public GroupOption{
public:
    TrainerIdDisplay();

    void set(const SidMatch& match, const std::string& how_sure);
    void reset();

public:
    StringOption id_no;
    StringOption tid;
    StringOption sid;
    StringOption certainty;
};


//  Finds the Secret ID of a new game from what Intro Seed Finder left and the ID No. on the
//  screen. It only looks: it presses no buttons.
//  The search itself is in PokemonBDSP_SidSearch.
class SidFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = SidFinder_Descriptor;
    SidFinder();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    bool seeds_from_option() const;
    Pokemon::Xorshift128State get_state(Logger& logger) const;
    std::vector<SidMatch> search_id_on_screen(
        VideoStream& stream, CancellableScope& scope,
        const Pokemon::Xorshift128State& state,
        std::set<uint32_t>& seen
    ) const;

private:
    StaticTextOption HOW_TO;

    TrainerIdDisplay RESULT;

    SimpleIntegerOption<uint32_t> ID_NO;
    StringOption SEEDS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_SID;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
