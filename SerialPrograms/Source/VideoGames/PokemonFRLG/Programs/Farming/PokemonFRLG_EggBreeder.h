/*  Pokemon FRLG Egg Breeder
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 *  Takes eggs from the Day-Care Man of Four Island and hatches them on the
 *  lawn in front of him. What it does there: PokemonFRLG_EggSession.h.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_EggBreeder_H
#define PokemonAutomation_PokemonFRLG_EggBreeder_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"
#include "PokemonFRLG_EggSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


enum class EggGenderFilter{
    ANY,
    MALE,
    FEMALE,
};

//  What is wanted, besides a shiny: a row per kind.
class EggWantedRow : public EditableTableRow{
public:
    EggWantedRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    EggWanted wanted() const;

private:
    EnumDropdownCell<EggGenderFilter> gender;
    EnumDropdownCell<Pokemon::NatureCheckerFilter> nature;
};
class EggWantedTable : public EditableTableOption_t<EggWantedRow>{
public:
    EggWantedTable();
    virtual std::vector<std::string> make_header() const override;

    std::vector<EggWanted> wanted() const;
};


class EggBreeder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    EggBreeder_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class EggBreeder : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = EggBreeder_Descriptor;
    ~EggBreeder();
    EggBreeder();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    virtual void on_config_value_changed(void* object) override;

    class GameIO;

    StaticTextOption SETUP_TEXT;
    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<EggGoal> GOAL;
    SimpleIntegerOption<uint16_t> EGGS;
    EggWantedTable WANTED;
    SimpleIntegerOption<uint32_t> MAX_RESETS;
    BooleanCheckBoxOption SAVE;
    AIPlaysAll::ResetPicturesOption RESET_PICTURES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    //  A shiny that hatched, with its picture.
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
