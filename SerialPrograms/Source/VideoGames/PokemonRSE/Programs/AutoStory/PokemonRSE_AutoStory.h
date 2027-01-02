/*  Pokemon RSE AutoStory (Emerald, Ruby and Sapphire)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the story from the moving truck to the fifth gym (Norman, the Balance
 *  Badge), on routes generated from the map data of pret/pokeemerald and
 *  pret/pokeruby by SerialPrograms/Tools/FRLGStoryGen (generate --game emerald
 *  and --game ruby), with the route engine of the FireRed/LeafGreen AutoStory.
 *  The story is split in segments that end with a save: the program notes each
 *  save as a checkpoint and goes on from it after a reset.
 *
 *  One program for the three games. Each game has its own starter and its own
 *  place to go on from (AutoStory::Place). Where the screens differ, the parts
 *  of the program look at Story::game.
 *
 *  Experimental: not tried on a console yet. The English games only for now,
 *  the boy player.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStory_H
#define PokemonAutomation_PokemonRSE_AutoStory_H

#include <stddef.h>
#include <memory>
#include <string>
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
    struct StoryScript;
}
namespace PokemonRSE{


class AutoStory_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AutoStory_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AutoStory : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = AutoStory_Descriptor;
    ~AutoStory();
    AutoStory();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    //  The GBA picture is not checked for black borders: the RSE settings
    //  say where it is (GAME_BOX).
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

    enum class Game{
        EMERALD,
        RUBY,
        SAPPHIRE,
    };
    enum class Starter{
        TREECKO,
        TORCHIC,
        MUDKIP,
    };

    //  The options that each game has for itself: another game can be played
    //  in between, and then this one goes on where it was. Only those of the
    //  chosen game are shown.
    struct Place{
        explicit Place(Game game);

        //  "prefix": what the names in the settings begin with. Emerald's have
        //  none: they are the names of the builds that had only Emerald.
        void add_to(BatchOption& options, const std::string& prefix);
        void set_visibility(ConfigOptionState visibility);

        EnumDropdownOption<Starter> STARTER;
        BooleanCheckBoxOption NEW_GAME;
        IntegerEnumDropdownOption START_SEGMENT;
        SimpleIntegerOption<uint16_t> START_STEP;
        IntegerEnumDropdownOption END_SEGMENT;
        SimpleIntegerOption<uint8_t> STARTER_LEVEL;
        //  Never shown: the last segment of the story when it was last played,
        //  see end_in_longer_story().
        StringOption STORY_END;
    };
    const Place& place(Game game) const;
    Place& place(Game game);

private:
    virtual void on_config_value_changed(void* object) override;

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<Game> GAME;
    Place m_emerald;
    Place m_ruby;
    Place m_sapphire;
    SimpleIntegerOption<uint8_t> EXTRA_LEVELS;
    SimpleIntegerOption<uint8_t> RETRIES;
    SimpleIntegerOption<uint8_t> BATTLE_TRIES;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


//  The generated stories (their data is compiled into PokemonRSE_AutoStory.cpp).
const PokemonFRLG::StoryScript& autostory_routes(AutoStory::Game game, AutoStory::Starter starter);

//  The settings keep "End after segment" by the id of the segment. In a build
//  with more of the story, an end that was the story's last segment ("story_end",
//  an id) moves to its new last one; an end that was chosen stays. Returns the
//  index of the end, "chosen" being the one of the settings.
size_t end_in_longer_story(const PokemonFRLG::StoryScript& script, size_t chosen, const std::string& story_end);


}
}
}
#endif
