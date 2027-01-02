/*  PokemonLZA - Claim Mystery Gifts
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The Vivillon with the Poke Ball pattern that the game gives away over the
 *  Internet until 26 February 2027, 01:59 UTC, and the gifts of codes.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_ClaimMysteryGift_H
#define PokemonAutomation_PokemonLZA_ClaimMysteryGift_H

#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonLZA_GiftClaim.h"
#include "PokemonLZA_GiftCodes.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  Whether the time is up, by the clock of the computer.
bool free_vivillon_is_over();

struct ClaimedGift{
    GiftClaim claim;
    //  When it was received: whether the program saved the game after it.
    bool saved = false;
    bool on_overworld = false;

    bool received() const{ return claim.outcome == GiftOutcome::RECEIVED; }
    bool failed() const{ return claim.outcome == GiftOutcome::NOT_LISTED || claim.outcome == GiftOutcome::FAILED; }
};

//  From the overworld or the main menu, to the overworld. Saves the game when
//  it was received. Throws OperationFailedException only before the claim,
//  when neither of the two shows.
ClaimedGift claim_free_vivillon(ConsoleHandle& console, ProControllerContext& context, Language language);

//  The same for the gift of a code, as normalize_gift_code() gives it.
ClaimedGift claim_code_gift(ConsoleHandle& console, ProControllerContext& context, const std::string& code);

//  What came of it and, if anything, what to do, for people.
std::string tell_free_vivillon(const ClaimedGift& result);
//  `gift`: what the code gives, or nothing when that is not known.
std::string tell_code_gift(const ClaimedGift& result, const std::string& code, const std::string& gift);

//  For what went wrong with it.
extern const std::string GET_VIVILLON_LATER;

//  One after the other. A gift that fails does not keep the next one from
//  coming, but two in a row end it: the next would meet the same.
struct GiftToClaim{
    //  Within a sentence.
    std::string name;
    //  Can throw OperationFailedException, as claim_free_vivillon() does.
    std::function<ClaimedGift()> claim;
    std::function<std::string(const ClaimedGift& result)> tell;
};
struct GiftRound{
    std::vector<std::string> told;
    //  The names of those after the two that failed.
    std::vector<std::string> not_tried;
    size_t received = 0;
    size_t failed = 0;
    //  The game has no Mystery Gift yet. Ends it too.
    bool not_unlocked = false;
    //  What showed when one failed.
    VideoSnapshot frame = {};
};
//  `on_gift`: after each one, with what is told of it.
GiftRound claim_gifts(
    const std::vector<GiftToClaim>& gifts,
    const std::function<void(const ClaimedGift& result, const std::string& told)>& on_gift
);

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
    //  `over`: what to tell of a chosen one whose time is up.
    std::vector<GiftToClaim> chosen_gifts(ConsoleHandle& console, ProControllerContext& context, std::vector<std::string>& over);

    OCR::LanguageOCROption LANGUAGE;
    BooleanCheckBoxOption VIVILLON;
    BooleanCheckBoxOption XERNEAS;
    BooleanCheckBoxOption YVELTAL;
    BooleanCheckBoxOption ITEMS;
    StringOption MORE_CODES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
