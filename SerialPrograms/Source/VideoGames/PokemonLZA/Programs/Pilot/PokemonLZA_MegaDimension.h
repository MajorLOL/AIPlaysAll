/*  PokemonLZA - Auto Story: Mega Dimension
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Plays the story of the expansion: to each mission as Follow the Story does,
 *  and donuts, distortions and the surveys of Hyperspace in between.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_MegaDimension_H
#define PokemonAutomation_PokemonLZA_MegaDimension_H

#include <memory>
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


class MegaDimension_Descriptor : public SingleSwitchProgramDescriptor{
public:
    MegaDimension_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class MegaDimension : public SingleSwitchProgramInstance{
public:
    using Descriptor = MegaDimension_Descriptor;
    MegaDimension();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    EnumDropdownOption<NewGameLanguage> GAME_LANGUAGE;
    IntegerEnumDropdownOption MISSION;
    SimpleIntegerOption<uint8_t> RELOADS;
    BattleAIOption BATTLE_AI;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
