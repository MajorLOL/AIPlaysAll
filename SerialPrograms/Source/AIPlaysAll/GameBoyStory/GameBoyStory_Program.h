/*  AIPlaysAll: the Auto Story of the Game Boy Pokemon games (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two programs, in the tile of their games: Red, Blue and Yellow, and Gold,
 *  Silver and Crystal. They play from a new game to the Hall of Fame in the
 *  built-in mGBA, with the user's own game. The story is data, made by
 *  SerialPrograms/Tools/GBStoryGen (docs/RBY-AUTOSTORY.md and
 *  docs/GSC-AUTOSTORY.md); GameBoyStory_Engine.h plays it.
 *
 *  As in the Auto Story of FireRed the game is played with buttons only: nothing
 *  is written into its memory. What is different is that the program does not
 *  have to look at the picture: it reads the memory of the game.
 *
 *  The game runs as fast as the computer can, or slower for who wants to watch.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_GameBoyStory_Program_H
#define PokemonAutomation_AIPlaysAll_GameBoyStory_Program_H

#include <stdint.h>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "GameBoyStory_Engine.h"
#include "GameBoyStory_Script.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{


//  Adds the section of the AutoStory to the list of the tile.
void add_red_blue_yellow_story(std::vector<PanelEntry>& list);
void add_gold_silver_crystal_story(std::vector<PanelEntry>& list);


//  The stories of one tile, and what differs in the words.
struct Family{
    int generation;                         //  1 or 2
    std::vector<const StoryScript*> stories;
    std::string identifier;                 //  "PokemonRBY:AutoStory"
    std::string category;                   //  " RBY"
    std::string games;                      //  "Pokemon Red, Blue or Yellow"
    std::string file;                       //  ".gb"
};
const Family& red_blue_yellow();
const Family& gold_silver_crystal();


class AutoStory_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    explicit AutoStory_Descriptor(const Family& family);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;

private:
    const Family& m_family;
};


enum class Speed : uint8_t{
    FASTEST,
    FOUR_TIMES,
    CONSOLE,
};

class AutoStory : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    explicit AutoStory(const Family& family);

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  It is an emulator: the picture has no border.
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    const Family& m_family;
    const std::vector<ListedSegment> m_segments;

    StaticTextOption SETUP;
    IntegerEnumDropdownOption STARTER;
    BooleanCheckBoxOption NEW_GAME;
    IntegerEnumDropdownOption START_SEGMENT;
    IntegerEnumDropdownOption END_SEGMENT;
    SimpleIntegerOption<uint8_t> EXTRA_LEVELS;
    SimpleIntegerOption<uint8_t> RETRIES;
    SimpleIntegerOption<uint8_t> BATTLE_TRIES;
    BooleanCheckBoxOption SAVE_AFTER_HEALING;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    EnumDropdownOption<Speed> SPEED;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
