/*  LGPE Hidden Item RNG - Program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the texts about the sleeping partner, calculates when the item in
 *  front of the player is a Master Ball, and picks it up then. How it is
 *  calculated is in PokemonLGPE_HiddenItemRNG.h.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_HiddenItemRNG_Program_H
#define PokemonAutomation_PokemonLGPE_HiddenItemRNG_Program_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonLGPE_HiddenItemRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  How to come to "Play with Pikachu/Eevee" in the menu, as far as that is
//  known: where the cursor is depends on what the menu remembers.
struct PartnerCursor{
    enum class Way{
        UP_ONCE,        //  Up when the menu was opened, and it stays there.
        ALWAYS_UP,      //  Up before each text.
        NEVER_UP,       //  It is there already.
    };
    Way way = Way::UP_ONCE;
    //  Both texts came that way.
    bool works = false;
    //  What came every time, with the ways that were tried.
    std::vector<std::string> same_texts;

    void next();
};


class HiddenItemRNG_Descriptor : public SingleSwitchProgramDescriptor{
public:
    HiddenItemRNG_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class HiddenItemRNG : public SingleSwitchProgramInstance{
public:
    using Descriptor = HiddenItemRNG_Descriptor;
    HiddenItemRNG();
    virtual void program(SingleSwitchProgramEnvironment& env, CancellableScope& scope) override;

private:
    enum class Step{
        FIND_NUMBERS,
        PICK_UP,
    };

    void find_numbers(SingleSwitchProgramEnvironment& env, JoyconContext& context);
    void pick_up_item(SingleSwitchProgramEnvironment& env, JoyconContext& context);

    //  Whether the first kind of text is "sleeping peacefully": from its words,
    //  or from the text that was kept. 1, 0, or -1 when that is not known.
    int first_is_peaceful(const SleepTextSorter& sorter) const;

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<Step> STEP;
    OCR::LanguageOCROption LANGUAGE;
    StringOption NUMBERS;
    StringOption PEACEFUL_TEXT;
    SimpleIntegerOption<uint32_t> RANGE;
    BooleanCheckBoxOption SKIP_DAYS;
    SimpleIntegerOption<uint16_t> LEAD;
    BooleanCheckBoxOption FIX_TIME_WHEN_DONE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_NUMBERS;
    EventNotificationOption NOTIFICATION_ITEM;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;

    //  From one step to the next. Only used while the program runs.
    PartnerCursor m_cursor;
};


}
}
}
#endif
