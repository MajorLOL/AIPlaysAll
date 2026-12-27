/*  PokemonLZA - The free Vivillon for several users
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <array>
#include <format>
#include <utility>
#include "PokemonLZA_ProfileClaims.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


std::optional<std::string> check_gift_profiles(const std::vector<GiftProfile>& profiles){
    if (profiles.empty()){
        return "Add a row for each user of the Switch that should get the free Vivillon.";
    }
    std::array<bool, MOST_SWITCH_USERS + 1> seen{};
    for (const GiftProfile& profile : profiles){
        if (profile.user < 1 || profile.user > MOST_SWITCH_USERS){
            return std::format("A Switch has users 1 to {}, not {}.", MOST_SWITCH_USERS, profile.user);
        }
        if (profile.language == Language::None){
            return std::format("Choose the game language of user {}.", profile.user);
        }
        if (std::exchange(seen[profile.user], true)){
            return std::format(
                "User {} is in the list twice. A user has one save of this game, and each save gets the Vivillon once.",
                profile.user
            );
        }
    }
    return std::nullopt;
}

size_t ProfileRun::received() const{
    size_t count = 0;
    for (const ProfileResult& result : results){
        count += result.gift && result.gift->received();
    }
    return count;
}

ProfileRun claim_for_profiles(const std::vector<GiftProfile>& profiles, const ProfileHooks& hooks){
    ProfileRun run;
    for (const GiftProfile& profile : profiles){
        if (hooks.is_over()){
            run.stopped = "The free Vivillon ended on 26 February 2027.";
            return run;
        }

        const ProfileStart start = hooks.start(profile);
        if (start.outcome == ProfileStart::STOP){
            run.stopped = std::format("User {}: {}", profile.user, start.problem);
            return run;
        }
        ProfileResult result{.profile = profile, .gift = std::nullopt, .told = {}};
        if (start.outcome == ProfileStart::ON_OVERWORLD){
            result.gift = hooks.claim(profile);
        }
        result.told = result.gift
            ? tell_free_vivillon(*result.gift)
            : "The game did not come to the overworld. Does this user have a save of this game, after the start of the story?";
        run.results.emplace_back(result);
        if (hooks.on_result){
            hooks.on_result(result);
        }

        //  The next user closes the game: the Vivillon would be gone with it.
        if (result.gift && result.gift->received() && !result.gift->saved){
            run.stopped = std::format("User {}: save the game yourself now, before you close it.", profile.user);
            return run;
        }
    }
    return run;
}

std::string tell_profile_run(const ProfileRun& run){
    std::string told = std::format("{} of {} users got the free Vivillon.", run.received(), run.results.size());
    for (const ProfileResult& result : run.results){
        told += std::format("\nUser {} ({}): {}", result.profile.user, language_data(result.profile.language).name, result.told);
    }
    if (run.stopped){
        told += "\nStopped. " + *run.stopped;
    }
    return told;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
