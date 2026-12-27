/*  PokemonLZA - Claim the free Vivillon
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The Vivillon with the Poke Ball pattern that the game gives away over the
 *  Internet until 26 February 2027, 01:59 UTC.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_ClaimMysteryGift_H
#define PokemonAutomation_PokemonLZA_ClaimMysteryGift_H

#include <string>
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonLZA_GiftClaim.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  Whether the time is up, by the clock of the computer.
bool free_vivillon_is_over();

struct FreeVivillon{
    GiftClaim claim;
    //  When it was received: whether the program saved the game after it.
    bool saved = false;
    bool on_overworld = false;

    bool received() const{ return claim.outcome == GiftOutcome::RECEIVED; }
};

//  From the overworld or the main menu, to the overworld. Saves the game when
//  it was received. Throws OperationFailedException only before the claim,
//  when neither of the two shows.
FreeVivillon claim_free_vivillon(ConsoleHandle& console, ProControllerContext& context, Language language);

//  What came of it and, if anything, what to do, for people.
std::string tell_free_vivillon(const FreeVivillon& result);

//  For what went wrong with it.
extern const std::string GET_VIVILLON_LATER;

//  Out of the main menu or the boxes. False when no such screen shows.
bool back_to_overworld(ConsoleHandle& console, ProControllerContext& context);


class ClaimMysteryGift_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ClaimMysteryGift_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ClaimMysteryGift : public SingleSwitchProgramInstance{
public:
    using Descriptor = ClaimMysteryGift_Descriptor;
    ClaimMysteryGift();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    OCR::LanguageOCROption LANGUAGE;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
