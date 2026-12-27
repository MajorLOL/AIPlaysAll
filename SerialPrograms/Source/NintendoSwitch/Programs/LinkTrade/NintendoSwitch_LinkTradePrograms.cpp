/*  Link Trade: what the programs of the games share
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <format>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch_LinkTradePrograms.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

using namespace std::chrono_literals;


LinkTradeConsole make_link_trade_console(
    ConsoleHandle& console, ProControllerContext& context,
    LinkScreen (*read)(const ImageViewRGB32& screen)
){
    return {
        .look = [&console, &context, read]{
            context.wait_for_all_requests();
            const VideoSnapshot screen = console.video().snapshot();
            return screen ? read(screen) : LinkScreen{};
        },
        .press = [&context](Button button, Milliseconds hold, Milliseconds release){
            pbf_press_button(context, button, hold, release);
        },
        .wait = [&context](Milliseconds duration){
            context.wait_for_all_requests();
            context.wait_for(duration);
        },
        .now = []{
            return current_time();
        },
        .log = [&console](const std::string& line){
            console.log(line, COLOR_BLUE);
        },
    };
}



LinkTradeWhereOption::LinkTradeWhereOption()
    : EnumDropdownOption<LinkTradeWhere>(
        "<b>Partner:</b><br>Over the Internet, the game needs Nintendo Switch Online.",
        {
            {LinkTradeWhere::INTERNET,  "internet", "Over the Internet"},
            {LinkTradeWhere::NEARBY,    "nearby",   "Nearby, without the Internet"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        LinkTradeWhere::INTERNET
    )
{}

PartnerWaitOption::PartnerWaitOption(std::string label)
    : SimpleIntegerOption<uint32_t>(
        std::move(label),
        LockMode::LOCK_WHILE_RUNNING,
        180, 30, 3600
    )
{}
Milliseconds PartnerWaitOption::milliseconds() const{
    return std::chrono::seconds((uint32_t)*this);
}


ConnectWithCodeOption::ConnectWithCodeOption()
    : GroupOption(
        "Connect With a Link Code First (experimental)",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::DEFAULT_DISABLED
    )
    , INSTRUCTIONS(
        "Start with both consoles on the overworld, not in a trade. The program opens the Link Trade on both, types the same code and goes on once they are connected. "
        "Only between your own two consoles. Both games must be in English. Not tried on two consoles yet: stay with it the first time."
    )
    , RANDOM_CODE(
        "<b>Random Link Code:</b><br>The program makes a new code each time and types it on both consoles.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , CODE(
        "<b>Own Link Code:</b><br>Only without a random code. Not one that others choose too, such as 1234 5678.",
        LINK_CODE_DIGITS, "0000 0000"
    )
    , PARTNER_WAIT("<b>Wait for the Connection (seconds):</b><br>How long the two consoles may look for each other.")
    , FIRST_BOX_1(
        "<b>First Box of the First Console:</b><br>The number in its name, such as Box 5. With 0 the trade begins in the box that opens.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, LINK_TRADE_BOXES
    )
    , FIRST_BOX_2(
        "<b>First Box of the Second Console:</b><br>The number in its name, such as Box 5. With 0 the trade begins in the box that opens.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, LINK_TRADE_BOXES
    )
{
    PA_ADD_STATIC(INSTRUCTIONS);
    PA_ADD_OPTION(RANDOM_CODE);
    PA_ADD_OPTION(CODE);
    PA_ADD_OPTION(WHERE);
    PA_ADD_OPTION(PARTNER_WAIT);
    PA_ADD_OPTION(FIRST_BOX_1);
    PA_ADD_OPTION(FIRST_BOX_2);
}


namespace{

//  Of the option: "1234 5678" is "12345678".
void check_link_code(Logger& logger, const std::string& code){
    if (!is_link_code(code)){
        throw UserSetupError(logger, std::format("The link code must have {} digits.", LINK_CODE_DIGITS));
    }
    if (is_common_link_code(code)){
        throw UserSetupError(logger, "Choose another link code. Other players use this one too, and the game could connect you with a stranger.");
    }
}

//  Ends the wait of a console for another one that already failed.
struct OtherConsoleFailed{};

}

void connect_consoles_with_code(
    MultiSwitchProgramEnvironment& env, CancellableScope& scope,
    const ConnectWithCodeOption& option, const LinkTradeGame& game
){
    const std::string code = option.RANDOM_CODE ? random_link_code() : option.CODE.to_str();
    check_link_code(env.logger(), code);
    const bool internet = option.WHERE == LinkTradeWhere::INTERNET;
    const int first_boxes[] = {option.FIRST_BOX_1, option.FIRST_BOX_2};

    std::vector<LinkTradeResult> results(env.consoles());
    std::atomic<bool> failed(false);
    env.run_in_parallel<ProController>(scope, [&](ConsoleHandle& console, ProControllerContext& context){
        assert_16_9_720p_min(console, console);
        LinkTradeResult& result = results[console.index()];
        LinkTradeConsole trade_console = make_link_trade_console(console, context, game.read);
        trade_console.look = [&failed, look = std::move(trade_console.look)]{
            if (failed){
                throw OtherConsoleFailed();
            }
            return look();
        };
        try{
            result = game.connect(env.program_info(), console, context, trade_console, code, internet, option.PARTNER_WAIT.milliseconds());
            const int first_box = console.index() < 2 ? first_boxes[console.index()] : 0;
            if (result.good() && first_box != 0){
                //  Not to the first row, where the name of the box can be covered.
                result = go_to_trade_slot(trade_console, first_box, 1, 0);
            }
        }catch (const OtherConsoleFailed&){
            return;
        }
        if (!result.good()){
            failed = true;
        }
    });
    if (!failed){
        env.log("Both consoles are connected.", COLOR_BLUE);
        return;
    }

    bool connected = false;
    for (const LinkTradeResult& result : results){
        connected |= result.good();
    }
    for (size_t c = 0; c < results.size(); c++){
        if (results[c].good() || results[c].message.empty()){
            continue;
        }
        std::string message = std::format("Console {} did not connect: {}", c + 1, results[c].message);
        if (connected && results[c].end == LinkTradeEnd::NO_PARTNER){
            message += " The other console did get a partner, so somebody else can have the same code. Leave that trade.";
        }
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, std::move(message), env.console(c));
    }
}



LinkTradeStats::LinkTradeStats()
    : m_trades(m_stats["Trades"])
    , m_cancelled(m_stats["Cancelled"])
    , m_empty(m_stats["Empty Slots"])
    , m_shinies(m_stats["Shinies Kept"])
    , m_refused(m_stats["Not Tradable"])
    , m_errors(m_stats["Errors"])
{
    m_display_order.emplace_back("Trades");
    m_display_order.emplace_back("Cancelled", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Empty Slots", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Shinies Kept", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Not Tradable", HIDDEN_IF_ZERO);
    m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
}


const char* const BOX_TRADE_WITH_CODE_NAME = "Box Trade With a Link Code";
const char* const BOX_TRADE_WITH_CODE_DESCRIPTION =
    "Connect with a link code and trade the chosen boxes one by one, with one console. "
    "<b>Only with a partner you agreed this with:</b> your own second console, or a friend. What you trade away is gone. "
    "Start on the overworld. The game must be in English, and the boxes must have their own names (Box 1, Box 2...). "
    "<b>Experimental:</b> not tried in a real trade yet. Stay with it the first time, and begin with Pokémon that you can do without.";

BoxTradeWithCodeProgram::BoxTradeWithCodeProgram(const LinkTradeGame& game, Button connect_button)
    : m_game(game)
    , m_connect_button(connect_button)
    , CODE(
        "<b>Link Code:</b><br>The code you agreed on. Not one that others choose too, such as 1234 5678.",
        LINK_CODE_DIGITS, "0000 0000"
    )
    , FIRST_BOX(
        "<b>First Box:</b><br>The number in its name, such as Box 5. 0: not chosen yet. The program offers <b>every</b> Pokémon in the chosen boxes.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, LINK_TRADE_BOXES
    )
    , BOXES(
        "<b>Number of Boxes:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, LINK_TRADE_BOXES
    )
    , MAX_TRADES(
        "<b>Maximum Number of Trades:</b><br>Stop after this many. 0: only at the end of the boxes.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , PARTNER_WAIT("<b>Wait for the Partner (seconds):</b><br>How long the partner may take to connect, and to answer each offer.")
    , SKIP_SHINIES(
        "<b>Do Not Offer Shinies:</b><br>The program knows them by the symbol that the box shows.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(CODE);
    PA_ADD_OPTION(WHERE);
    PA_ADD_OPTION(FIRST_BOX);
    PA_ADD_OPTION(BOXES);
    PA_ADD_OPTION(MAX_TRADES);
    PA_ADD_OPTION(PARTNER_WAIT);
    PA_ADD_OPTION(SKIP_SHINIES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void BoxTradeWithCodeProgram::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const std::string code = CODE.to_str();
    check_link_code(env.logger(), code);
    if (FIRST_BOX == 0){
        throw UserSetupError(env.logger(), "Choose the first box to trade. The program offers every Pokemon in it.");
    }
    if (FIRST_BOX + BOXES - 1 > LINK_TRADE_BOXES){
        throw UserSetupError(env.logger(), std::format(
            "From Box {} there are only {} boxes to trade. The program does not go on in Box 1.",
            (int)FIRST_BOX, LINK_TRADE_BOXES + 1 - (int)FIRST_BOX
        ));
    }
    assert_16_9_720p_min(env.logger(), env.console);
    require_player(env.console, context, m_connect_button);

    LinkTradeStats& stats = env.current_stats<LinkTradeStats>();
    env.update_stats();

    const LinkTradeConsole trade_console = make_link_trade_console(env.console, context, m_game.read);
    LinkTradeCounts counts;
    LinkTradeResult result = m_game.connect(
        env.program_info(), env.console, context, trade_console,
        code, WHERE == LinkTradeWhere::INTERNET, PARTNER_WAIT.milliseconds()
    );
    if (result.good()){
        const LinkTradePlan plan{
            .first_box = FIRST_BOX,
            .boxes = BOXES,
            .max_trades = MAX_TRADES,
            .partner_wait = PARTNER_WAIT.milliseconds(),
            .skip_shinies = SKIP_SHINIES,
        };
        result = trade_boxes(trade_console, plan, counts, [&]{
            stats.m_trades = counts.trades;
            stats.m_cancelled = counts.cancelled;
            stats.m_empty = counts.empty;
            stats.m_shinies = counts.shinies;
            stats.m_refused = counts.refused;
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        });
    }
    context.wait_for_all_requests();

    if (!result.good()){
        stats.m_errors++;
        env.update_stats();
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            std::format("{} Trades: {}.", result.message, counts.trades),
            env.console
        );
    }
    env.console.log(result.message, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, result.message);
}



}
}
