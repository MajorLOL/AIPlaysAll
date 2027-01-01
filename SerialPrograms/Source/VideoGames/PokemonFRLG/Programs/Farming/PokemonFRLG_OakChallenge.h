/*  Professor Oak Challenge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Before each gym, register every Pokemon that can be had by then: caught in
 *  the wild, bought, traded for in the game, and evolved by training or with a
 *  stone. Then beat the gym leader. Up to and including Misty. It starts in
 *  front of the nurse of Viridian City (or of a later town), and keeps its
 *  progress in the page's table.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_OakChallenge_H
#define PokemonAutomation_PokemonFRLG_OakChallenge_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTableOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Options/LabelCellOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_OakChallengeSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  A species of the challenge: where it comes from, what it takes, and how far
//  it is.
class OakChallengeRow : public StaticTableRow{
public:
    OakChallengeRow(std::string slug, OakStatus first_status);

    LabelCellOption species;
    LabelCellOption source;
    LabelCellOption battles;
    LabelCellOption time;
    EnumDropdownCell<OakStatus> status;
};

//  The rows of the starter are the same three for each starter ("starter-1"
//  to "starter-3").
class OakChallengeTable : public StaticTableOption{
public:
    //  All species of these parts.
    OakChallengeTable(const std::vector<OakPart>& parts);
    virtual std::vector<std::string> make_header() const override;

    //  The names and numbers of this starter.
    void show_starter(int starter);
    OakTable read(int starter) const;
    void write(const OakTable& table, int starter);

private:
    const std::vector<OakPart>& m_parts;
};


class OakChallenge_Descriptor : public SingleSwitchProgramDescriptor{
public:
    OakChallenge_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class OakChallenge : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = OakChallenge_Descriptor;
    OakChallenge();
    ~OakChallenge();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

    enum class Starter{
        BULBASAUR,
        SQUIRTLE,
        CHARMANDER,
    };

    enum class Version{
        FIRERED,
        LEAFGREEN,
    };
    enum class Until{
        BEFORE_BROCK,
        BROCK,
        BEFORE_MISTY,
        MISTY,
    };

    //  What the page says about the length of it all (the tests hold it to
    //  oak_battles_total()). Before Brock, and from him to Misty.
    static constexpr int PAGE_BATTLES = 4100;
    static constexpr int PAGE_HOURS = 45;
    static constexpr int PAGE_BATTLES_BULBASAUR = 3700;
    static constexpr int PAGE_HOURS_BULBASAUR = 40;
    static constexpr int PAGE_BATTLES_MISTY = 1550;
    static constexpr int PAGE_HOURS_MISTY = 17;

private:
    virtual void on_config_value_changed(void* object) override;

private:
    StaticTextOption SETUP_TEXT;
    DeferredStopButtonOption STOP_AFTER_CURRENT;
    EnumDropdownOption<Starter> STARTER;
    EnumDropdownOption<Version> VERSION;
    EnumDropdownOption<Until> UNTIL;
    IntegerEnumDropdownOption PLACE;
    OakChallengeTable PROGRESS;
    BooleanCheckBoxOption BUY_BALLS;
    BooleanCheckBoxOption HIT_FIRST;
    BooleanCheckBoxOption STOP_AT_SHINY;
    BooleanCheckBoxOption SAVE;
    SimpleIntegerOption<uint16_t> SAVE_EVERY;
    BooleanCheckBoxOption FAST_BATTLES;
    BooleanCheckBoxOption OVERLAY_NOTES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    //  A shiny in a wild battle, with its picture, and whether it was caught.
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
