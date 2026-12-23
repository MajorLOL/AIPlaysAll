/*  PokemonLZA - Follow the story
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Plays the story on from wherever it is, by the marker of the mission: walks
 *  to it, reads on through the talks, and battles. It knows no mission of its
 *  own, so a part that needs more than that is left to the player.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_FollowStory_H
#define PokemonAutomation_PokemonLZA_FollowStory_H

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


class FollowStory_Descriptor : public SingleSwitchProgramDescriptor{
public:
    FollowStory_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class FollowStory : public SingleSwitchProgramInstance{
public:
    using Descriptor = FollowStory_Descriptor;
    FollowStory();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    EnumDropdownOption<NewGameLanguage> GAME_LANGUAGE;
    BooleanCheckBoxOption ROYALE;
    SimpleIntegerOption<uint8_t> RELOADS;
    BattleAIOption BATTLE_AI;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
