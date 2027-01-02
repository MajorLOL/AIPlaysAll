/*  Trade Helper: what the programs of the games share
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <array>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_TradeGuide.h"
#include "Pokemon/Pokemon_TradePlanner.h"
#include "AIPlaysAll/AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll/AIPlaysAll_TradeCollection.h"
#include "NintendoSwitch_TradeHelperProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

using namespace Pokemon;


TradeHelperStats::TradeHelperStats()
    : m_read(m_stats["Read"])
    , m_trades(m_stats["Trades"])
    , m_evolved(m_stats["Evolved"])
    , m_errors(m_stats["Errors"])
{
    m_display_order.emplace_back("Read");
    m_display_order.emplace_back("Trades");
    m_display_order.emplace_back("Evolved");
    m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
}


const char* const TRADE_HELPER_NAME = "Trade Helper";
const char* const TRADE_HELPER_DESCRIPTION =
    "Find in the boxes of two Switches what the other game can only get by trading, trade it, and trade it back.";

TradeHelperProgram::TradeHelperProgram(const TradeHelperGame& game, Button connect_button)
    : m_game(game)
    , m_connect_button(connect_button)
    , INSTRUCTIONS(
        "<b>You need:</b> two Switches with the game, and for each a board and a capture card of its own. "
        "Console 0 starts with the ones of the setup page: choose the other two at Console 1.<br>"
        "<b>Start:</b> with both games in a trade with each other, each in the first box to look through. Or let the program connect them: "
        "see the link code below.<br>"
        "<b>What it does:</b> it reads the boxes of both games and trades what evolves in a trade, what only one of the versions has, "
        "and the other starters. Everything comes back to its own slot, and stays in the Pokédex of both games. What the collection has for a "
        "game already is skipped, and what is new is added to it.<br>"
        "<b>One goes along:</b> where only one of the two has something to trade, a " + STRING_POKEMON + " of the other goes the other way and comes back. "
        "Each game needs one in those boxes that does not evolve in a trade.<br>"
        "<b>Do not stop it between a trade and the trade back:</b> then each game still has the other's " + STRING_POKEMON + ". The log says which.<br>"
        "<b>Experimental:</b> not tried on two Switches yet. Stay with it the first time, and tell us how it goes."
    )
    , LANGUAGE_0(
        "<b>Game Language of Console 0:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , LANGUAGE_1(
        "<b>Game Language of Console 1:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , BOXES(
        "<b>Number of Boxes to Look Through:</b><br>In each game, from the box that is open to the right.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, LINK_TRADE_BOXES
    )
    , WITH_ITEMS(
        "<b>Also Those That Need an Item:</b><br>"
        "Such as Scyther, Onix and Slowpoke: they evolve in a trade only while they hold their item. The program cannot see whether they do.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(INSTRUCTIONS);
    if (m_game.by_name){
        PA_ADD_OPTION(LANGUAGE_0);
        PA_ADD_OPTION(LANGUAGE_1);
    }
    PA_ADD_OPTION(BOXES);
    PA_ADD_OPTION(WITH_ITEMS);
    PA_ADD_OPTION(CONNECT_WITH_CODE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

constexpr int BOX_SLOTS = LINK_TRADE_BOX_ROWS * LINK_TRADE_BOX_COLUMNS;

//  A slot of all boxes together.
std::string slot_text(int slot){
    return "box " + std::to_string(slot / BOX_SLOTS + 1) +
        ", row " + std::to_string(slot % BOX_SLOTS / LINK_TRADE_BOX_COLUMNS + 1) +
        ", column " + std::to_string(slot % LINK_TRADE_BOX_COLUMNS + 1);
}
std::string place_text(size_t side, int slot){
    return "Console " + std::to_string(side) + ", " + slot_text(slot);
}
std::string name_text(const std::string& slug){
    return slug.empty() ? "(not recognized)" : slug;
}

//  One that is not wanted and goes along: not one that would evolve.
int goes_along(const TradeGuide::Game& game, const std::string& slug){
    if (slug.empty()){
        return 1;
    }
    return TradeGuide::evolutions_of(game, slug).empty() ? 2 : 0;
}

}


void TradeHelperProgram::program(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    TradeHelperStats& stats = env.current_stats<TradeHelperStats>();
    const TradeGuide::Game* guide = TradeGuide::find_game(m_game.id);
    if (guide == nullptr){
        throw InternalProgramError(&env.logger(), PA_CURRENT_FUNCTION, "No trade guide for " + m_game.id);
    }
    const Language languages[2] = {LANGUAGE_0, LANGUAGE_1};
    const int slot_count = BOXES * BOX_SLOTS;

    AIPlaysAll::TradeCollection::TwoSaves collection(
        env.logger(), m_game.id,
        AIPlaysAll::TradeCollection::installations_of(
            AIPlaysAll::current_instance(),
            {
                AIPlaysAll::TradeCollection::board_port(env.console(0)),
                AIPlaysAll::TradeCollection::board_port(env.console(1))
            },
            AIPlaysAll::TradeCollection::installation_boards()
        )
    );

    env.run_in_parallel<ProController>(scope, [&](ConsoleHandle& console, ProControllerContext& context){
        assert_16_9_720p_min(console, console);
        require_player(console, context, m_connect_button);
    });
    if (CONNECT_WITH_CODE.enabled()){
        connect_consoles_with_code(env, scope, CONNECT_WITH_CODE, m_game.link());
    }

    //  The box that each console has open, from the one it began in.
    int open_box[2] = {0, 0};
    auto go_to = [&](ConsoleHandle& console, ProControllerContext& context, int slot){
        int& box = open_box[console.index()];
        const int target = slot / BOX_SLOTS;
        while (box != target){
            m_game.change_box(context, box < target);
            box += box < target ? 1 : -1;
        }
        const int in_box = slot % BOX_SLOTS;
        m_game.go_to(env.program_info(), console, context, in_box / LINK_TRADE_BOX_COLUMNS, in_box % LINK_TRADE_BOX_COLUMNS);
    };
    auto read = [&](ConsoleHandle& console, ProControllerContext& context, int slot){
        const int in_box = slot % BOX_SLOTS;
        return m_game.read(
            console, context, languages[console.index()],
            in_box / LINK_TRADE_BOX_COLUMNS, in_box % LINK_TRADE_BOX_COLUMNS
        );
    };

    //  What they have.
    env.log("Reading the boxes of both games.", COLOR_BLUE);
    std::array<TradePlanner::Offers, 2> offers;
    env.run_in_parallel<ProController>(scope, [&](ConsoleHandle& console, ProControllerContext& context){
        TradePlanner::Offers& own = offers[console.index()];
        for (int slot = 0; slot < slot_count; slot++){
            go_to(console, context, slot);
            const TradeHelperSlot seen = read(console, context, slot);
            own.emplace_back(TradePlanner::Offer{seen.there, seen.slug});
            if (seen.there){
                console.log(slot_text(slot) + ": " + name_text(seen.slug));
                stats.m_read++;
                env.update_stats();
            }
        }
    });
    for (size_t side = 0; side < 2; side++){
        size_t there = 0;
        size_t named = 0;
        for (const TradePlanner::Offer& offer : offers[side]){
            there += offer.there ? 1 : 0;
            named += offer.slug.empty() ? 0 : 1;
            collection.registered(side, offer.slug);
        }
        if (there == 0){
            throw UserSetupError(env.logger(), "Console " + std::to_string(side) + ": there is no Pokemon in the boxes that it looked through.");
        }
        if (named == 0){
            throw UserSetupError(
                env.logger(),
                "Console " + std::to_string(side) + ": none of the " + std::to_string(there) + " Pokemon was recognized." +
                (m_game.by_name ? " Is its game language right?" : "")
            );
        }
    }

    //  What to trade.
    TradePlanner::Rules rules;
    rules.with_items = WITH_ITEMS;
    rules.goes_along = [&](const std::string& slug){ return goes_along(*guide, slug); };
    const TradePlanner::Plan plan = TradePlanner::plan(*guide, offers, collection.read(), rules);
    for (const TradePlanner::Exchange& exchange : plan.exchanges){
        for (size_t side = 0; side < 2; side++){
            if (exchange.why[side] != TradeGuide::Why::NO_TRADE){
                const std::string& slug = offers[side][(size_t)exchange.slot[side]].slug;
                env.log(
                    place_text(side, exchange.slot[side]) + " goes: " + slug + ", " +
                    TradePlanner::reason(*guide, slug, exchange.why[side]) + "."
                );
            }
        }
    }
    for (const TradePlanner::Plan::Stays& stays : plan.stays){
        env.log(place_text((size_t)stays.side, stays.slot) + " stays: " + stays.why + ".");
    }

    //  Each of them there and back.
    std::string note;
    try{
        for (size_t c = 0; c < plan.exchanges.size(); c++){
            const TradePlanner::Exchange& exchange = plan.exchanges[c];
            const std::string both_text = place_text(0, exchange.slot[0]) + ", and " + place_text(1, exchange.slot[1]);
            std::array<std::string, 2> here{
                offers[0][(size_t)exchange.slot[0]].slug,
                offers[1][(size_t)exchange.slot[1]].slug
            };
            const std::array<std::string, 2> home = here;

            for (int round = 0; round < 2; round++){
                env.log(
                    "Pair " + std::to_string(c + 1) + " of " + std::to_string(plan.exchanges.size()) +
                    (round == 0 ? ": trading " : ": trading back ") + both_text + ".",
                    COLOR_BLUE
                );
                env.update_stats();
                send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

                //  Both on the right one, before one of them offers it.
                env.run_in_parallel<ProController>(scope, [&](ConsoleHandle& console, ProControllerContext& context){
                    const size_t own = console.index();
                    go_to(console, context, exchange.slot[own]);
                    const TradeHelperSlot seen = read(console, context, exchange.slot[own]);
                    if (!seen.there || (!here[own].empty() && seen.slug != here[own])){
                        OperationFailedExceptionWithScreenshot::fire(
                            ErrorReportMode::NO_ERROR_REPORT,
                            place_text(own, exchange.slot[own]) + ": " + (seen.there ? name_text(seen.slug) : "nothing") +
                            " is there and not " + here[own] + ". It was not offered.",
                            console
                        );
                    }
                });

                note = "It ended in the middle of a trade of " + both_text + ". Look in both games who has which Pokemon.";
                MultiConsoleErrorState tracker;
                env.run_in_parallel<ProController>(scope, [&](ConsoleHandle& console, ProControllerContext& context){
                    m_game.trade(console, context, tracker);
                });
                stats.m_trades++;
                note = round == 0
                    ? "Not traded back yet: " + both_text + " still have each other's Pokemon. Trade them back by hand."
                    : "";

                //  What came.
                std::array<std::string, 2> came;
                env.run_in_parallel<ProController>(scope, [&](ConsoleHandle& console, ProControllerContext& context){
                    const size_t own = console.index();
                    go_to(console, context, exchange.slot[own]);
                    came[own] = read(console, context, exchange.slot[own]).slug;
                });
                for (size_t own = 0; own < 2; own++){
                    const std::string gave = here[1 - own];
                    if (gave.empty()){
                        continue;       //  (A nickname: nothing to compare with.)
                    }
                    collection.registered(own, gave);
                    if (came[own] == gave){
                        if (round == 0 && exchange.why[1 - own] == TradeGuide::Why::EVOLUTION && !TradeGuide::evolutions_of(*guide, gave).empty()){
                            env.log(gave + " did not evolve. Does it hold an Everstone, or not the item it needs?", COLOR_ORANGE);
                        }
                        continue;
                    }
                    bool evolved = false;
                    for (const TradeGuide::Evolution& evolution : TradeGuide::evolutions_of(*guide, gave)){
                        evolved |= evolution.to == came[own];
                    }
                    if (!evolved){
                        OperationFailedExceptionWithScreenshot::fire(
                            ErrorReportMode::NO_ERROR_REPORT,
                            place_text(own, exchange.slot[own]) + ": " + name_text(came[own]) + " is there after the trade, and not " + gave + ".",
                            env.console(own)
                        );
                    }
                    env.log(gave + " evolved into " + came[own] + ".", COLOR_BLUE);
                    stats.m_evolved++;
                    collection.registered(own, came[own]);
                }
                here = came;
            }

            //  Home again, as another species maybe.
            for (size_t own = 0; own < 2; own++){
                if (here[own] != home[own]){
                    collection.evolved(own, home[own], here[own]);
                }
            }
        }
    }catch (OperationFailedException& e){
        stats.m_errors++;
        env.update_stats();
        if (note.empty()){
            throw;
        }
        env.log(note, COLOR_RED);
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            e.message() + "\n" + note,
            env.console(0)
        );
    }catch (...){
        if (!note.empty()){
            env.log(note, COLOR_RED);
        }
        throw;
    }

    env.update_stats();
    const std::string result = plan.exchanges.empty()
        ? "Nothing was traded: neither game has one in these boxes that the other misses and can only get by trading."
        : "Everything is traded, and traded back.";
    env.log(result, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, result);
}



}
}
