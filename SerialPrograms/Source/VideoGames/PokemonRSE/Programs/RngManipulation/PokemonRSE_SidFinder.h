/*  RSE SID Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two ways to the Secret ID of a save that exists already:
 *   -  SidFinder: from a shiny that was caught in it.
 *   -  SidList: from the Trainer ID alone, as a list to try. No game needed.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_SidFinder_H
#define PokemonAutomation_PokemonRSE_SidFinder_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/Options/Pokemon_NameSelectOption.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngDisplays.h"
#include "PokemonRSE_TrainerIds.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class SidFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    SidFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class SidFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = SidFinder_Descriptor;
    SidFinder();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    enum class Origin{
        WILD,
        STATIC,
    };

    StaticTextOption HOW_TO;
    PokemonFRLG::SidHelperDisplay SIDS_DISPLAY;
    EnumDropdownOption<SidSource> GAME;
    OCR::LanguageOCROption LANGUAGE;
    Pokemon::PokemonNameSelectOption SPECIES;
    EnumDropdownOption<Origin> ORIGIN;
    SimpleIntegerOption<uint8_t> MAX_RARE_CANDIES;
    TextEditOption EARLIER_SIDS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_SIDS;
    EventNotificationsOption NOTIFICATIONS;
};


class SidList_Descriptor : public ComputerProgramDescriptor{
public:
    SidList_Descriptor();
};

class SidList : public ComputerProgramInstance{
public:
    using Descriptor = SidList_Descriptor;
    SidList();

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<SidSource> GAME;
    SimpleIntegerOption<uint16_t> TRAINER_ID;
    SimpleIntegerOption<uint32_t> SECONDS;
    SimpleIntegerOption<uint32_t> COUNT;
    PokemonFRLG::SidHelperDisplay SIDS_DISPLAY;
};


}
}
}
#endif
