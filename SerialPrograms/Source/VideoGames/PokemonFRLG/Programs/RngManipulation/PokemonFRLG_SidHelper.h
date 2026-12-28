/*  SID Helper
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SidHelper_H
#define PokemonAutomation_PokemonFRLG_SidHelper_H

#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SelectionArrowDetector.h"
#include "PokemonFRLG_RngDisplays.h"
#include <string>
#include <utility>
#include <vector>


namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

class SidHelper_Descriptor : public SingleSwitchProgramDescriptor{
public:
    SidHelper_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class SidHelper : public SingleSwitchProgramInstance {
public:
    using Descriptor = SidHelper_Descriptor;
    SidHelper();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override {}

private:
    StaticTextOption GAME_OPTIONS;

    OCR::LanguageOCROption LANGUAGE;

    SimpleIntegerOption<uint32_t> TARGET_ADVANCES;
    SimpleIntegerOption<uint8_t> NUM_CANDIDATES;

    SidHelperDisplay SIDS_DISPLAY;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_SIDS;
    EventNotificationsOption NOTIFICATIONS;
};


//  AIPlaysAll: the steps of the program above, for Trainer ID Finder as well.

//  The wait before the last A of the introduction, for the SID to be set
//  after "target_advances" (odd), and whether the last text takes one A more.
struct SidTiming{
    uint64_t delay = 0;
    bool extra_press_at_end = false;
};
SidTiming sid_timing(Language language, uint32_t target_advances);

//  From the naming screen with the player's name on it: START and A for OK,
//  and blind through the rest of the introduction to its last A.
void set_sid_from_name_screen(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    const uint64_t& SID_DELAY,
    bool extra_press_at_end
);

//  From there to the player's room, to the Trainer Card, and its ID.
//  "player": the line of the START menu with the player's name. It is the second one as long
//  as there is no Pokemon and no Pokedex.
void finish_intro_animations(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
void navigate_to_trainer_card(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    SelectionArrowPositionStartMenu player = SelectionArrowPositionStartMenu(1)
);
uint16_t read_tid(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Language lang);

//  The SIDs around "target_advances": "3001 Advances", "12345".
std::vector<std::pair<std::string, std::string>> get_sid_messages(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    uint16_t tid,
    uint32_t TARGET_ADVANCES,
    uint8_t NUM_CANDIDATES
);

}
}
}
     



#endif
