/*  PokemonLZA - The free Vivillon for several users, Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  A made-up console whose users have saves of all kinds.
 *
 */

#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonLZA_ProfileClaims.h"
#include "PokemonLZA_ProfileClaims_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

class ProfileTest : public UnitTest{
public:
    using Check = UnitTestResult (*)();
    ProfileTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::MysteryGift - Several users - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return m_check();
    }
private:
    Check m_check;
};


enum class Save{
    READY,
    HAD_IT,
    TOO_EARLY,      //  No Link Play in the menu yet.
    OFFLINE,
    NONE,
    CANNOT_SAVE,
    MENU_LOST,      //  The overworld shows, but the claim does not get to the menu.
    WINDOW,         //  The Switch asks something when this user starts the game.
};

class MadeUpSwitch{
public:
    explicit MadeUpSwitch(std::map<int, Save> saves) : m_saves(std::move(saves)) {}

    std::vector<int> started;
    std::vector<int> claimed;
    std::vector<int> told;
    //  The gift ends after so many users.
    size_t over_after = 100;

    ProfileHooks hooks(){
        return ProfileHooks{
            .start = [this](const GiftProfile& profile) -> ProfileStart{
                started.emplace_back(profile.user);
                switch (m_saves.at(profile.user)){
                case Save::NONE:
                    return {.outcome = ProfileStart::NO_SAVE};
                case Save::WINDOW:
                    return {.outcome = ProfileStart::STOP, .problem = "a window"};
                default:
                    return {.outcome = ProfileStart::ON_OVERWORLD};
                }
            },
            .claim = [this](const GiftProfile& profile) -> std::optional<FreeVivillon>{
                claimed.emplace_back(profile.user);
                FreeVivillon gift;
                gift.on_overworld = true;
                Save& save = m_saves.at(profile.user);
                switch (save){
                case Save::READY:
                    gift.claim.outcome = GiftOutcome::RECEIVED;
                    gift.saved = true;
                    save = Save::HAD_IT;
                    break;
                case Save::CANNOT_SAVE:
                    gift.claim.outcome = GiftOutcome::RECEIVED;
                    break;
                case Save::HAD_IT:
                    gift.claim.outcome = GiftOutcome::RECEIVED_BEFORE;
                    break;
                case Save::TOO_EARLY:
                    gift.claim.outcome = GiftOutcome::NOT_UNLOCKED;
                    break;
                case Save::MENU_LOST:
                    return std::nullopt;
                default:
                    gift.claim.outcome = GiftOutcome::FAILED;
                    gift.claim.problem = "no Internet";
                    break;
                }
                return gift;
            },
            .is_over = [this]{ return started.size() >= over_after; },
            .on_result = [this](const ProfileResult& result){ told.emplace_back(result.profile.user); },
        };
    }

private:
    std::map<int, Save> m_saves;
};

using Numbers = std::vector<int>;


UnitTestResult lists(){
    struct Case{
        const char* what;
        std::vector<GiftProfile> profiles;
        bool good;
    };
    const Case CASES[] = {
        {"nobody", {}, false},
        {"one", {{1, Language::English}}, true},
        {"three languages", {{1, Language::English}, {3, Language::Japanese}, {8, Language::French}}, true},
        {"the same user twice", {{2, Language::English}, {2, Language::German}}, false},
        {"two users with one language", {{1, Language::German}, {2, Language::German}}, true},
        {"no language", {{1, Language::None}}, false},
        {"user 0", {{0, Language::English}}, false},
        {"user 9", {{9, Language::English}}, false},
    };
    for (const Case& test : CASES){
        if (check_gift_profiles(test.profiles).has_value() == test.good){
            return std::format("{}: {}", test.what, check_gift_profiles(test.profiles).value_or("accepted"));
        }
    }
    return true;
}

UnitTestResult goes_on(){
    MadeUpSwitch console({
        {1, Save::READY}, {2, Save::HAD_IT}, {3, Save::TOO_EARLY}, {4, Save::NONE},
        {5, Save::OFFLINE}, {6, Save::MENU_LOST}, {7, Save::READY},
    });
    const ProfileRun run = claim_for_profiles({
        {1, Language::English}, {2, Language::French}, {3, Language::German}, {4, Language::Spanish},
        {5, Language::Italian}, {6, Language::Korean}, {7, Language::Japanese},
    }, console.hooks());
    if (run.stopped || run.received() != 2 || run.results.size() != 7){
        return tell_profile_run(run);
    }
    if (console.started != Numbers{1, 2, 3, 4, 5, 6, 7} || console.claimed != Numbers{1, 2, 3, 5, 6, 7} || console.told != console.started){
        return "not every user had a turn";
    }
    const std::string told = tell_profile_run(run);
    if (!told.starts_with("2 of 7 users") || told.find("\nUser 5 (Italian): ") == std::string::npos || told.find("Stopped") != std::string::npos){
        return told;
    }
    return true;
}

//  The Vivillon is only in the memory of the game: no user after it.
UnitTestResult keeps_an_unsaved_gift(){
    MadeUpSwitch console({{1, Save::READY}, {2, Save::CANNOT_SAVE}, {3, Save::READY}});
    const ProfileRun run = claim_for_profiles(
        {{1, Language::English}, {2, Language::French}, {3, Language::German}}, console.hooks()
    );
    if (!run.stopped || run.received() != 2 || console.started != Numbers{1, 2}){
        return tell_profile_run(run);
    }
    return true;
}

UnitTestResult stops_at_a_window(){
    MadeUpSwitch console({{1, Save::READY}, {2, Save::WINDOW}, {3, Save::READY}});
    const ProfileRun run = claim_for_profiles(
        {{1, Language::English}, {2, Language::French}, {3, Language::German}}, console.hooks()
    );
    if (!run.stopped || run.stopped->find("a window") == std::string::npos || run.received() != 1 || console.started != Numbers{1, 2}){
        return tell_profile_run(run);
    }
    return true;
}

UnitTestResult stops_when_over(){
    MadeUpSwitch console({{1, Save::READY}, {2, Save::READY}});
    console.over_after = 1;
    const ProfileRun run = claim_for_profiles({{1, Language::English}, {2, Language::French}}, console.hooks());
    if (!run.stopped || run.received() != 1 || console.started != Numbers{1}){
        return tell_profile_run(run);
    }
    return true;
}

} // namespace


void add_tests_ProfileClaims(UnitTestDatabase& database){
    database.add<ProfileTest>("the list", lists);
    database.add<ProfileTest>("goes on after a user without the gift", goes_on);
    database.add<ProfileTest>("keeps a gift that is not saved", keeps_an_unsaved_gift);
    database.add<ProfileTest>("stops at a window it does not know", stops_at_a_window);
    database.add<ProfileTest>("stops when the gift is over", stops_when_over);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
