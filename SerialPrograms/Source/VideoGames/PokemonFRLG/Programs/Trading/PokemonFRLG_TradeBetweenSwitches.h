/*  Pokemon FRLG Trade Between Two Switches
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 *  Trades between two Switches that are both connected to this computer,
 *  each with a board and a capture card of its own: for the Pokemon that
 *  evolve only when they are traded, and for those that only the other
 *  version has. It finds them by itself (Pokemon_TradeGuide.h), and looks in
 *  the collection (AIPlaysAll_Collection.h) for what each save has already.
 *  It meets the other game at the DIRECT CORNER on the second
 *  floor of a Pokemon Center, walks to the chairs of the TRADE CENTER and
 *  trades, and trades back.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_TradeBetweenSwitches_H
#define PokemonAutomation_PokemonFRLG_TradeBetweenSwitches_H

#include <array>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_MultiSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class TradeBetweenSwitches_Descriptor : public MultiSwitchProgramDescriptor{
public:
    TradeBetweenSwitches_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class TradeBetweenSwitches : public MultiSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = TradeBetweenSwitches_Descriptor;
    ~TradeBetweenSwitches();
    TradeBetweenSwitches();
    virtual void program(MultiSwitchProgramEnvironment& env, CancellableScope& scope) override;

    //  The game has black borders of its own.
    virtual void start_program_border_check(
        VideoStream& stream, size_t console_index,
        FeedbackType feedback_type
    ) override{}
    //  Says which console has no picture.
    virtual void start_program_feedback_check(
        const GameConsole::MultiConsoleProgramDescriptor& descriptor,
        size_t console_index, VideoStream& stream
    ) override;

private:
    virtual void on_config_value_changed(void* object) override;

private:
    StaticTextOption SETUP_TEXT;

    enum class Mode{
        POKEDEX,
        EVOLVE,
        BACK_AND_FORTH,
        FOR_GOOD,
    };
    EnumDropdownOption<Mode> MODE;

    OCR::LanguageOCROption LANGUAGE_0;
    OCR::LanguageOCROption LANGUAGE_1;
    BooleanCheckBoxOption WITH_ITEMS;
    BooleanCheckBoxOption NATIONAL_DEX;

    class Slots : public GroupOption{
    public:
        Slots();
        std::array<bool, 6> ticked() const;
        void tick(int slot, bool on);

    private:
        BooleanCheckBoxOption SLOT_1;
        BooleanCheckBoxOption SLOT_2;
        BooleanCheckBoxOption SLOT_3;
        BooleanCheckBoxOption SLOT_4;
        BooleanCheckBoxOption SLOT_5;
        BooleanCheckBoxOption SLOT_6;
    };
    Slots SLOTS;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
