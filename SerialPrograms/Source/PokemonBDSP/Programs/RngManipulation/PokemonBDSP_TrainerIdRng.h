/*  BDSP Trainer ID RNG
 *
 *  From: AIPlaysAll
 *
 *  Starts a new game with an ID No. that the user wants.
 *
 *  What the guides say about the intro (27 December 2026):
 *   - The screens: Rowan with Munchlax, choosing the look, typing the name, Yes or No.
 *   - Each blink of Munchlax takes one number of the RNG. He goes on blinking behind the looks.
 *     Nothing moves while the name is typed. No after the name takes about five numbers.
 *   - What makes the ID: picking the look (billo-guides.github.io), confirming the look
 *     (note.com/junky_poke_) or Yes after the name (pokemonrng.com). But all three time the same
 *     press: picking the look right after a blink, and then not letting Munchlax blink again.
 *  So that is what this program does. It ends where the name is typed.
 *
 *  Which numbers are wanted and when they come is in PokemonBDSP_TrainerIdSearch.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_TrainerIdRng_H
#define PokemonAutomation_PokemonBDSP_TrainerIdRng_H

#include <stdint.h>
#include <memory>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngDisplays.h"
#include "PokemonBDSP/Rng/PokemonBDSP_TrainerIdSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


class TrainerIdRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    TrainerIdRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class TrainerIdRng : public SingleSwitchProgramInstance{
public:
    using Descriptor = TrainerIdRng_Descriptor;
    TrainerIdRng();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class IdMoment{
        PickLook,
        ConfirmLook,
        NameYes,
    };
    enum class Outcome{
        Pressed,    //  The look is picked at the target.
        TooFar,     //  No wanted ID is near enough.
        Lost,       //  The blinks no longer fit the state.
    };

    WantedTrainerIds wanted_ids(Logger& logger) const;
    TrainerIdPlan make_plan() const;

    //  From the first press to picking the look.
    Milliseconds time_to_pick() const;

    //  Closes the game, starts a new one and stops at the text that the user began at.
    void restart_to_text(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const ImageViewRGB32& start_text
    ) const;

    Outcome run_attempt(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const WantedTrainerIds& wanted, const TrainerIdPlan& plan, uint64_t longest_wait,
        const ImageViewRGB32& start_text,
        TrainerIdTarget& target
    );

    //  Opens the looks at "when" and picks one. Returns false if that moment has passed.
    bool pick_look(ProControllerContext& context, Logger& logger, WallClock when) const;

private:
    StaticTextOption HOW_TO;

    StringOption NUMBERS;
    BooleanCheckBoxOption SAME_DIGITS;
    BooleanCheckBoxOption STRAIGHTS;
    BooleanCheckBoxOption PALINDROMES;
    BooleanCheckBoxOption TWO_DIGITS;
    BooleanCheckBoxOption BELOW_1000;

    SimpleIntegerOption<uint16_t> LOOK_RIGHT;
    SimpleIntegerOption<uint16_t> LOOK_DOWN;

    BlinkCollectionDisplay COLLECTION_DISPLAY;
    RngStateDisplay STATE_DISPLAY;
    RngTargetDisplay TARGET_DISPLAY;

    SimpleIntegerOption<uint16_t> MAX_RESTARTS;
    SimpleIntegerOption<uint16_t> LONGEST_WAIT_MINUTES;

    EnumDropdownOption<IdMoment> ID_MOMENT;
    SimpleIntegerOption<int16_t> ADVANCES_CORRECTION;
    MillisecondsOption AFTER_BLINK;
    MillisecondsOption OPEN_LOOKS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_ID;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
