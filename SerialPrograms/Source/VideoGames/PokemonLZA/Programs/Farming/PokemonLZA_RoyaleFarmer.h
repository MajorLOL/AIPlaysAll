/*  PokemonLZA - Royale farmer
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Battles in the Z-A Royale, night after night, for its points and money.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_RoyaleFarmer_H
#define PokemonAutomation_PokemonLZA_RoyaleFarmer_H

#include <memory>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_BattleAIOption.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryNewGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class RoyaleFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    RoyaleFarmer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class RoyaleFarmer : public SingleSwitchProgramInstance{
public:
    using Descriptor = RoyaleFarmer_Descriptor;
    RoyaleFarmer();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    EnumDropdownOption<NewGameLanguage> GAME_LANGUAGE;
    SimpleIntegerOption<uint32_t> NIGHTS;
    SimpleIntegerOption<uint32_t> BATTLES;
    BooleanCheckBoxOption BENCH;
    SimpleIntegerOption<uint8_t> RELOADS;
    BattleAIOption BATTLE_AI;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
