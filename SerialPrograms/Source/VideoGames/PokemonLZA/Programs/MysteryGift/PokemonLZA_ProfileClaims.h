/*  PokemonLZA - The free Vivillon for several users
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Which user is next, and when it is safer to stop. The hooks keep it apart
 *  from the console, so that it also runs with a made-up one.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_ProfileClaims_H
#define PokemonAutomation_PokemonLZA_ProfileClaims_H

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "PokemonLZA_ClaimMysteryGift.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


constexpr uint8_t MOST_SWITCH_USERS = 8;

struct GiftProfile{
    //  From the left on "Who is using this software?", from 1.
    uint8_t user = 1;
    Language language = Language::None;
};

//  What is wrong with the list, if anything.
std::optional<std::string> check_gift_profiles(const std::vector<GiftProfile>& profiles);


struct ProfileStart{
    enum Outcome{
        ON_OVERWORLD,
        NO_SAVE,        //  The game runs, but does not come to the overworld.
        STOP,           //  A window that the program does not know. `problem` tells.
    };
    Outcome outcome = STOP;
    std::string problem = {};
};

struct ProfileResult{
    GiftProfile profile;
    //  None: the game did not get that far.
    std::optional<FreeVivillon> gift;
    //  For people.
    std::string told;
};

struct ProfileHooks{
    //  Closes the game that runs and starts it as this user.
    std::function<ProfileStart(const GiftProfile& profile)> start;
    //  From the overworld; none when it did not get to the claim.
    std::function<std::optional<FreeVivillon>(const GiftProfile& profile)> claim;
    //  The gift ended.
    std::function<bool()> is_over;
    //  Called after each user. Optional.
    std::function<void(const ProfileResult& result)> on_result = nullptr;
};

struct ProfileRun{
    std::vector<ProfileResult> results;
    //  Why it stopped before the last user.
    std::optional<std::string> stopped;

    size_t received() const;
};

ProfileRun claim_for_profiles(const std::vector<GiftProfile>& profiles, const ProfileHooks& hooks);

//  A line for each user.
std::string tell_profile_run(const ProfileRun& run);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
