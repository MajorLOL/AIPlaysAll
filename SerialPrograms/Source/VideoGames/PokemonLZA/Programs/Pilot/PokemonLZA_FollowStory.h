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
#include <functional>
#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_BattleAIOption.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryNewGame.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "PokemonLZA_StoryPilot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  How to follow the story, and who is told what happens.
struct FollowStoryRun{
    //  Battles in the Z-A Royale when the minimap shows no mission.
    bool royale = true;
    //  Loads of the save without a mission completed in between.
    size_t reloads = 1;
    //  The main mission that the story is at; 0 = the mission's marker tells.
    int mission = 0;
    EventNotificationOption& recoverable;
    //  What was done since the last call.
    std::function<void(const PilotProgress& more)> on_progress;
    std::function<void()> on_reload;
    //  Right before it throws.
    std::function<void()> on_stop;
};

//  Plays the story on from the overworld, after Main Mission 3. Returns what to
//  tell when the mission list has no main mission left; throws when it has to stop.
std::string follow_story(SingleSwitchProgramEnvironment& env, StoryEnv& story, PlzaBackend& backend, const FollowStoryRun& run);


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
    SimpleIntegerOption<uint8_t> MAIN_MISSION;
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
