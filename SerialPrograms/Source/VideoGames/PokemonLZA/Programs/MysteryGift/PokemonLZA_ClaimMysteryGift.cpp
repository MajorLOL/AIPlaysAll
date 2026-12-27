/*  PokemonLZA - Claim the free Vivillon
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <atomic>
#include <chrono>
#include <format>
#include <functional>
#include <memory>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_MysteryGiftScreens.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_MenuNavigation.h"
#include "PokemonLZA_ClaimMysteryGift.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using namespace Pokemon;


ClaimMysteryGift_Descriptor::ClaimMysteryGift_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:ClaimMysteryGift",
        std::format("{} LZA", STRING_POKEMON), "Claim the Free Vivillon",
        "Programs/PokemonLZA/ClaimMysteryGift.html",
        "Get the free Vivillon with the Poke Ball pattern from Mystery Gift, over the Internet (until 26 February 2027, 01:59 UTC). "
        "Start it on the overworld or in the main menu (X), once Mable has given you the Rewards of her research in Main Mission 3. "
        "The user of the console must be linked to a Nintendo Account. Each save gets it once.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ClaimMysteryGift_Descriptor::Stats : public StatsTracker{
    Stats()
        : gifts(m_stats["Gifts"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Gifts");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& gifts;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ClaimMysteryGift_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


bool free_vivillon_is_over(){
    using namespace std::chrono;
    constexpr sys_time<minutes> END = sys_days{year{2027} / February / 26} + 1h + 59min;
    return system_clock::now() >= END;
}

namespace{

//  False when it failed: what the claim gave must not get lost with that.
bool try_step(ConsoleHandle& console, const std::function<bool()>& step){
    try{
        return step();
    }catch (OperationFailedException& e){
        console.log(std::format("Mystery Gift: {}", e.message()), COLOR_RED);
        return false;
    }
}

} // namespace

bool back_to_overworld(ConsoleHandle& console, ProControllerContext& context){
    return try_step(console, [&]{
        box_system_to_overworld(console, context);
        return true;
    });
}

FreeVivillon claim_free_vivillon(ConsoleHandle& console, ProControllerContext& context, Language language){
    overworld_to_main_menu(console, context);
    context.wait_for_all_requests();
    FreeVivillon result;
    result.claim = claim_internet_gift({
        .press = [&](Button button, Milliseconds hold, Milliseconds release){
            pbf_press_button(context, button, hold, release);
        },
        .wait = [&](Milliseconds duration){
            context.wait_for_all_requests();
            context.wait_for(duration);
        },
        .frame = [&]{
            context.wait_for_all_requests();
            return console.video().snapshot();
        },
        .find_gift = [&](const ImageViewRGB32& frame){
            return find_vivillon_gift(console, language, frame);
        },
        .log = [&](const std::string& line){
            console.log(line, COLOR_BLUE);
        },
    });
    //  The game saves by itself after a gift, by Nintendo's own words. This
    //  does not count on it.
    constexpr size_t SAVE_ATTEMPTS = 2;
    for (size_t attempt = 0; result.received() && !result.saved && attempt < SAVE_ATTEMPTS; attempt++){
        result.saved = try_step(console, [&]{
            overworld_to_main_menu(console, context);
            return save_game_to_menu(console, context);
        });
    }
    result.on_overworld = back_to_overworld(console, context);
    return result;
}

const std::string GET_VIVILLON_LATER =
    "Run the program Claim the Free Vivillon for it, or get it by hand: Link Play, Mystery Gift, Get via Internet.";

std::string tell_free_vivillon(const FreeVivillon& result){
    switch (result.claim.outcome){
    case GiftOutcome::RECEIVED:
        return result.saved
            ? "The free Vivillon was received. It is in the party, or in the boxes when the party is full."
            : "The free Vivillon was received, but the program could not save the game after it. "
              "Look for the Vivillon in the party and the boxes, and save the game yourself.";
    case GiftOutcome::RECEIVED_BEFORE:
        return "The game shows a message instead of the free Vivillon: this save probably received it before.";
    case GiftOutcome::NOT_LISTED:
        return free_vivillon_is_over()
            ? "The free Vivillon is not in the list of gifts any more: it ended on 26 February 2027."
            : "The free Vivillon was not found in the list of gifts. Check the Game Language. " + GET_VIVILLON_LATER;
    case GiftOutcome::NOT_UNLOCKED:
        return "The main menu has no Link Play yet, which has the Mystery Gifts. Play on until Mable gives you the Rewards of her research (Main Mission 3).";
    case GiftOutcome::FAILED:
        break;
    }
    return std::format(
        "The free Vivillon was not received: {}. Check that the console is on the Internet and that its user is linked to a Nintendo Account. {}",
        result.claim.problem, GET_VIVILLON_LATER
    );
}


ClaimMysteryGift::ClaimMysteryGift()
    : LANGUAGE(
        "<b>Game Language:</b><br>For the name of the gift in the list.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        /*required=*/true
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void ClaimMysteryGift::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ClaimMysteryGift_Descriptor::Stats& stats = env.current_stats<ClaimMysteryGift_Descriptor::Stats>();
    assert_16_9_720p_min(env.logger(), env.console);
    require_player(env.console, context, BUTTON_L);
    context.wait_for_all_requests();
    if (const VideoSnapshot frame = env.console.video().snapshot(); frame && HomeMenuDetector(env.console, COLOR_RED).detect(frame)){
        throw UserSetupError(env.console, "Go into Pokemon Legends: Z-A first, to the overworld or the main menu, and start the program again.");
    }

    const FreeVivillon result = claim_free_vivillon(env.console, context, LANGUAGE);
    const std::string told = tell_free_vivillon(result);
    switch (result.claim.outcome){
    case GiftOutcome::RECEIVED:
        stats.gifts++;
        break;
    case GiftOutcome::RECEIVED_BEFORE:
        break;
    case GiftOutcome::NOT_UNLOCKED:
        throw UserSetupError(env.console, told);
    case GiftOutcome::NOT_LISTED:
    case GiftOutcome::FAILED:
        stats.errors++;
        env.update_stats();
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, told, env.console, result.claim.frame.frame);
    }
    env.update_stats();
    env.console.log(told, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, told);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
