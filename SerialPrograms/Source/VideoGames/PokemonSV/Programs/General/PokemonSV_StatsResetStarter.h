/*  Stats Reset - Starter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Takes the first partner Pokemon (Sprigatito, Fuecoco or Quaxly) in Nemona's
 *  house, reads its nature and its stats on the summary, and resets the game
 *  until they fit the filters.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StatsResetStarter_H
#define PokemonAutomation_PokemonSV_StatsResetStarter_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "Pokemon/Pokemon_StatsCalculation.h"
#include "Pokemon/Options/Pokemon_StatsHuntFilter.h"
#include "PokemonSV_StatsResetEventBattle.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


enum class ResetStarter{
    Sprigatito,
    Fuecoco,
    Quaxly,
};

//  The starters are given at this level.
constexpr uint8_t RESET_STARTER_LEVEL = 5;

BaseStats reset_starter_base_stats(ResetStarter starter);

//  The nature that raises and lowers these stats. The five natures that change
//  nothing look the same on the summary: they give "Neutral".
NatureCheckerValue nature_from_adjustments(const NatureAdjustments& nature);


//  What the summary of the new starter showed.
struct StarterReads{
    //  -1 if it could not be read.
    int16_t level = -1;
    bool nature_read = false;
    NatureAdjustments nature = {
        NatureAdjustment::NEUTRAL,
        NatureAdjustment::NEUTRAL,
        NatureAdjustment::NEUTRAL,
        NatureAdjustment::NEUTRAL,
        NatureAdjustment::NEUTRAL,
    };
    StatReads stats;
};

enum class StarterVerdict{
    //  It fits a filter.
    KEEP,
    //  It can't fit any filter, also not with what could not be read.
    DISCARD,
    //  It could fit a filter, but something could not be read.
    UNREADABLE,
    //  What was read does not belong to this starter at level 5.
    NOT_THIS_STARTER,
};

//  "ranges" gets the IVs that are possible with these stats (-1 = unread).
StarterVerdict judge_starter(
    IvRanges& ranges,
    const StatsHuntIvRangeFilterTable& filters,
    ResetStarter starter, const StarterReads& reads
);

void add_tests_StatsResetStarter(UnitTestDatabase& database);



class StatsResetStarter_Descriptor : public SingleSwitchProgramDescriptor{
public:
    StatsResetStarter_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class StatsResetStarter : public SingleSwitchProgramInstance{
public:
    using Descriptor = StatsResetStarter_Descriptor;
    StatsResetStarter();
    virtual std::string check_validity() const override;
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  From the save in front of the starter to the overworld with the starter.
    void take_starter(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    //  From the overworld to the page with the stats of the first Pokemon.
    void open_stats_page(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    //  Read that page. Never returns a verdict that is not sure: it throws
    //  UserSetupError and leaves the page open if it can't read it.
    bool check_starter(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    EnumDropdownOption<ResetStarter> STARTER;
    IvDisplay CALCULATED_IVS;
    StatsHuntIvRangeFilterTable FILTERS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
