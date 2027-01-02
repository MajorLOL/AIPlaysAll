/*  PokemonLZA - Claim Mystery Gifts
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <atomic>
#include <chrono>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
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
#include "PokemonLZA_GiftCodeTyping.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using namespace Pokemon;


ClaimMysteryGift_Descriptor::ClaimMysteryGift_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:ClaimMysteryGift",
        std::format("{} LZA", STRING_POKEMON), "Claim Mystery Gifts",
        "Programs/PokemonLZA/ClaimMysteryGift.html",
        "Get the free Vivillon with the Poke Ball pattern and the gifts of codes, such as a shiny Xerneas and a shiny Yveltal, from Mystery Gift. "
        "Start it on the overworld or in the main menu (X), once Mable has given you the Rewards of her research in Main Mission 3. "
        "The console must be on the Internet, and its user linked to a Nintendo Account. "
        "<b>A code works only once, also when you play on another save: load the save that you want its gift in.</b>",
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

namespace{

//  `language`: for the name of a gift in the list.
ClaimedGift claim_and_save(
    ConsoleHandle& console, ProControllerContext& context, Language language,
    const std::function<GiftClaim(const GiftConsole& console)>& claim
){
    overworld_to_main_menu(console, context);
    context.wait_for_all_requests();
    ClaimedGift result;
    result.claim = claim({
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

const std::string NO_LINK_PLAY =
    "The main menu has no Link Play yet, which has the Mystery Gifts. Play on until Mable gives you the Rewards of her research (Main Mission 3).";

const std::string CHECK_THE_CONSOLE =
    "Check that the console is on the Internet and that its user is linked to a Nintendo Account.";

} // namespace

ClaimedGift claim_free_vivillon(ConsoleHandle& console, ProControllerContext& context, Language language){
    return claim_and_save(console, context, language, claim_internet_gift);
}

ClaimedGift claim_code_gift(ConsoleHandle& console, ProControllerContext& context, const std::string& code){
    return claim_and_save(console, context, Language::None, [&](const GiftConsole& gift_console){
        return claim_gift_with_code(gift_console, code);
    });
}

const std::string GET_VIVILLON_LATER =
    "Run the program Claim Mystery Gifts with only Free Vivillon on, or get it by hand: Link Play, Mystery Gift, Get via Internet.";

std::string tell_free_vivillon(const ClaimedGift& result){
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
        return NO_LINK_PLAY;
    case GiftOutcome::CODE_REFUSED:
    case GiftOutcome::FAILED:
        break;
    }
    return std::format("The free Vivillon was not received: {}. {} {}", result.claim.problem, CHECK_THE_CONSOLE, GET_VIVILLON_LATER);
}

std::string tell_code_gift(const ClaimedGift& result, const std::string& code, const std::string& gift){
    static const std::string BY_HAND = "Try it by hand: Link Play, Mystery Gift, Get with Code/Password.";
    const std::string name = gift.empty() ? std::format("The gift of the code {}", code) : std::format("The gift of the code {} ({})", code, gift);
    switch (result.claim.outcome){
    case GiftOutcome::RECEIVED:
        return result.saved
            ? name + " was received."
            : name + " was received, but the program could not save the game after it. Save the game yourself.";
    case GiftOutcome::RECEIVED_BEFORE:
        return std::format("The game shows a message instead of a gift for the code {}: it was probably used before, on this save or on another one.", code);
    case GiftOutcome::CODE_REFUSED:
        return std::format("The game gives nothing for the code {}: it is over, it is not right, or the console lost the Internet. {}", code, BY_HAND);
    case GiftOutcome::NOT_UNLOCKED:
        return NO_LINK_PLAY;
    case GiftOutcome::NOT_LISTED:
    case GiftOutcome::FAILED:
        break;
    }
    return std::format("{} was not received: {}. {} {}", name, result.claim.problem, CHECK_THE_CONSOLE, BY_HAND);
}

GiftRound claim_gifts(
    const std::vector<GiftToClaim>& gifts,
    const std::function<void(const ClaimedGift& result, const std::string& told)>& on_gift
){
    GiftRound round;
    size_t failed_in_a_row = 0;
    for (const GiftToClaim& gift : gifts){
        if (failed_in_a_row >= 2){
            round.not_tried.emplace_back(gift.name);
            continue;
        }
        ClaimedGift result;
        std::string told;
        try{
            result = gift.claim();
            told = gift.tell(result);
        }catch (OperationFailedException&){
            //  It is in the log.
            told = std::format(
                "The program did not try {}: neither the overworld nor the main menu (X) shows. Start it on one of the two.",
                gift.name
            );
        }
        on_gift(result, told);
        round.told.emplace_back(std::move(told));
        if (result.claim.outcome == GiftOutcome::NOT_UNLOCKED){
            round.not_unlocked = true;
            break;
        }
        round.received += result.received() ? 1 : 0;
        if (!result.failed()){
            failed_in_a_row = 0;
            continue;
        }
        round.failed++;
        failed_in_a_row++;
        if (result.claim.frame){
            round.frame = result.claim.frame;
        }
    }
    return round;
}


ClaimMysteryGift::ClaimMysteryGift()
    : LANGUAGE(
        "<b>Game Language:</b><br>For the name of the free Vivillon in the list of gifts.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        /*required=*/true
    )
    , VIVILLON(
        "<b>Free Vivillon:</b><br>The one with the Poke Ball pattern, once for each save. Until 26 February 2027, 01:59 UTC.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , XERNEAS(
        "<b>Shiny Xerneas:</b><br>Level 100, with the code CELEBRATE30TH. Until 7 January 2027.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , YVELTAL(
        "<b>Shiny Yveltal:</b><br>Level 100, with the code ENJ0YH0L1DAYS. Until 4 February 2027.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , ITEMS(
        "<b>Items:</b><br>5 Max Revive, 10 Full Restore and 10 Ultra Ball, with the code PREPAR1NG. Until 31 March 2027.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , MORE_CODES(
        false,
        "<b>Other codes:</b><br>With a comma between them.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(VIVILLON);
    PA_ADD_OPTION(XERNEAS);
    PA_ADD_OPTION(YVELTAL);
    PA_ADD_OPTION(ITEMS);
    PA_ADD_OPTION(MORE_CODES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

std::vector<GiftToClaim> ClaimMysteryGift::chosen_gifts(ConsoleHandle& console, ProControllerContext& context, std::vector<std::string>& over){
    std::vector<GiftToClaim> gifts;
    if (VIVILLON){
        if (free_vivillon_is_over()){
            over.emplace_back("The free Vivillon ended on 26 February 2027.");
        }else{
            gifts.push_back({
                .name = "the free Vivillon",
                .claim = [this, &console, &context]{ return claim_free_vivillon(console, context, LANGUAGE); },
                .tell = tell_free_vivillon,
            });
        }
    }
    const auto add_code = [&](const std::string& code, const std::string& gift){
        gifts.push_back({
            .name = gift.empty() ? std::format("the code {}", code) : std::format("the code {} ({})", code, gift),
            .claim = [&console, &context, code]{ return claim_code_gift(console, context, code); },
            .tell = [code, gift](const ClaimedGift& result){ return tell_code_gift(result, code, gift); },
        });
    };
    std::vector<std::string> more = split_gift_codes(MORE_CODES);
    for (const std::string& code : more){
        if (const std::optional<std::string> problem = gift_code_problem(code)){
            throw UserSetupError(console, std::format("The code {} cannot be right: {}.", code, *problem));
        }
    }
    const std::pair<bool, const GiftCode&> known[] = {
        {XERNEAS, code_for_xerneas()},
        {YVELTAL, code_for_yveltal()},
        {ITEMS, code_for_items()},
    };
    for (const auto& [chosen, code] : known){
        //  One that is written down too is typed, over or not.
        const bool written = std::erase(more, code.code) > 0;
        if (chosen && !written && gift_code_is_over(code, std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()))){
            over.emplace_back(std::format("The code {} ({}) ended on {}.", code.code, code.gift, tell_day(code.last_day)));
        }else if (chosen || written){
            add_code(code.code, code.gift);
        }
    }
    for (const std::string& code : more){
        add_code(code, "");
    }
    if (gifts.empty() && over.empty()){
        throw UserSetupError(console, "No gift is chosen.");
    }
    return gifts;
}

void ClaimMysteryGift::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ClaimMysteryGift_Descriptor::Stats& stats = env.current_stats<ClaimMysteryGift_Descriptor::Stats>();
    std::vector<std::string> over;
    const std::vector<GiftToClaim> gifts = chosen_gifts(env.console, context, over);
    assert_16_9_720p_min(env.logger(), env.console);
    require_player(env.console, context, BUTTON_L);
    context.wait_for_all_requests();
    if (const VideoSnapshot frame = env.console.video().snapshot(); frame && HomeMenuDetector(env.console, COLOR_RED).detect(frame)){
        throw UserSetupError(env.console, "Go into Pokemon Legends: Z-A first, to the overworld or the main menu, and start the program again.");
    }

    std::string all;
    const auto tell = [&](const std::string& line){
        env.console.log(line, COLOR_BLUE);
        all += all.empty() ? line : "\n" + line;
    };
    for (const std::string& line : over){
        tell(line);
    }
    //  After each gift, so that a Stop keeps what came before it.
    const GiftRound round = claim_gifts(gifts, [&](const ClaimedGift& result, const std::string& line){
        tell(line);
        stats.gifts += result.received() ? 1 : 0;
        stats.errors += result.failed() ? 1 : 0;
        env.update_stats();
    });
    if (!round.not_tried.empty()){
        std::string names;
        for (const std::string& name : round.not_tried){
            names += names.empty() ? name : ", " + name;
        }
        tell(std::format("Not tried after two failures in a row: {}.", names));
    }
    if (round.not_unlocked){
        throw UserSetupError(env.console, round.told.back());
    }
    if (round.failed > 0){
        if (round.frame){
            OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, all, env.console, round.frame.frame);
        }
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, all, env.console);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, all);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
