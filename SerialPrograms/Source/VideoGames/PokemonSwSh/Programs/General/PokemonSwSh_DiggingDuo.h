/*  Digging Duo
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: pays one of the Digging Duo (Watts for items) or Digging Pa (Armorite Ore for Watts)
 *  again and again.
 */

#ifndef PokemonAutomation_PokemonSwSh_DiggingDuo_H
#define PokemonAutomation_PokemonSwSh_DiggingDuo_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class DiggingHelper{
    DIGGING_DUO,
    DIGGING_PA,
};

//  What was on the screen in one talk, from "hello" to the last page.
struct DiggingTalk{
    bool menu = false;          //  The first list of choices came: "Dig for me!"
    size_t questions = 0;       //  Yes/no questions after that.
    size_t pages = 0;           //  Pages of text after that.
    bool lost = false;          //  Then came a screen that is not known.
};

enum class DiggingResult{
    NO_MENU,    //  Never got to the choices.
    DUG,        //  Paid, and there was digging.
    REFUSED,    //  The talk ended too soon: you can't pay.
    UNSURE,     //  Could be either.
};

//  Whether he asked "Shall I keep digging?".
bool asked_to_go_on(DiggingHelper helper, const DiggingTalk& talk);

//  The game shows no picture that says "you have too few Watts", but the talk is much shorter then.
DiggingResult judge_digging_talk(DiggingHelper helper, const DiggingTalk& talk);

//  How many times you can still be asked to pay. 0 for "times" or "limit" is no limit.
//  Returns UINT64_MAX if neither is set.
uint64_t digging_times_allowed(uint32_t times, uint32_t limit, uint32_t price);



class DiggingDuo_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DiggingDuo_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class DiggingDuo : public SingleSwitchProgramInstance{
public:
    using Descriptor = DiggingDuo_Descriptor;
    DiggingDuo();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    DiggingTalk talk(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    StaticTextOption m_about;

    StartInGripOrGameOption START_LOCATION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EnumDropdownOption<DiggingHelper> HELPER;
    SimpleIntegerOption<uint32_t> TIMES;
    SimpleIntegerOption<uint32_t> LIMIT;

    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_DiggingDuo(UnitTestDatabase& database);


}
}
}
#endif
