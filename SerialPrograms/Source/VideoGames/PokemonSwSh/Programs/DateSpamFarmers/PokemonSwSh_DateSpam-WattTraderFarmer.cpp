/*  Watt Trader Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogTriangleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MenuRowReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_WattTraderItems.h"
#include "PokemonSwSh_DateSpam-WattTraderFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


WattTraderFarmer_Descriptor::WattTraderFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:WattTraderFarmer",
        STRING_POKEMON + " SwSh", "Date Spam - Watt Trader Farmer",
        "Programs/PokemonSwSh/DateSpam-WattTraderFarmer.html",
        "Buy as much stuff from a watt trader as possible - day skipping as needed to reroll items.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_PerformanceClassSensitive,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

class WattTraderFarmer_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : day_skips(m_stats["Day Skips"])
        , items_probed(m_stats["Items Probed"])
        , failed(m_stats["Failed"])
        , success(m_stats["Success"])
        , errors(m_stats["Errors"])
        , not_wanted(m_stats["Not Wanted"])
        , not_read(m_stats["Name Not Read"])
    {
        m_display_order.insert(m_display_order.begin() + 0, Stat("Day Skips"));
        m_display_order.insert(m_display_order.begin() + 1, Stat("Items Probed"));
        m_display_order.insert(m_display_order.begin() + 2, Stat("Failed"));
        m_display_order.insert(m_display_order.begin() + 3, Stat("Success"));
        m_display_order.insert(m_display_order.begin() + 4, Stat("Errors"));
        m_display_order.insert(m_display_order.begin() + 5, Stat("Not Wanted", HIDDEN_IF_ZERO));
        m_display_order.insert(m_display_order.begin() + 6, Stat("Name Not Read", HIDDEN_IF_ZERO));
    }

public:
    std::atomic<uint64_t>& day_skips;
    std::atomic<uint64_t>& items_probed;
    std::atomic<uint64_t>& failed;
    std::atomic<uint64_t>& success;
    std::atomic<uint64_t>& errors;
    std::atomic<uint64_t>& not_wanted;
    std::atomic<uint64_t>& not_read;
};
std::unique_ptr<StatsTracker> WattTraderFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



WattTraderFarmer::WattTraderFarmer()
    : LANGUAGE(
        "<b>Game Language:</b><br>Only needed if you list items below.",
        watt_trader_languages(),
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , ITEMS(
        "<b>Items to Buy:</b><br>"
        "Leave this empty to buy everything. Otherwise the program reads the name of each item and only buys these, as many as you have Watts for. "
        "An item with a name that it can't read is not bought. "
        "The dealers in the Wild Area sell something else every day: one kind of Ball, Wishing Pieces and five TRs. "
        "Experimental: reading the names is not tested on a console yet.",
        "Item", WattTraderItems_Database(), "wishing-piece"
    )
{
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(ITEMS);
}



class BuyCursorDetector : public SelectionArrowFinder{
public:
    BuyCursorDetector(VideoOverlay& overlay)
        : SelectionArrowFinder(overlay, ImageFloatBox(0.448775, 0.087129, 0.062361, 0.596040))
    {}
};
class BuyQuantityDetector : public VisualInferenceCallback{
public:
    BuyQuantityDetector()
        : VisualInferenceCallback("BuyQuantityDetector")
        , m_box(0.814031, 0.681188, 0.170379, 0.045545)
    {}
    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(COLOR_GREEN, m_box);
    }
    virtual bool process_frame(const VideoSnapshot& frame) override{
        ImageStats stats = image_stats(extract_box_reference(frame, m_box));
        return is_solid(stats, {0.62963, 0.37037, 0.});
    }

private:
    ImageFloatBox m_box;
};



//  AIPlaysAll: the item that the arrow points to. Empty if it can't be read.
std::string WattTraderFarmer::read_item(SingleSwitchProgramEnvironment& env){
    VideoSnapshot screen = env.console.video().snapshot();
    BuyCursorDetector arrow(env.console);
    if (!screen || !arrow.detect(screen)){
        env.log("The arrow of the shop is gone.", COLOR_RED);
        return "";
    }
    //  The price may stand in the first box or not, depending on how long the name is.
    for (double right : {0.800, 0.970}){
        std::vector<std::string> readings = read_menu_row(env.console, LANGUAGE, screen, arrow.last_detection().back(), right);
        std::string item = parse_watt_trader_item(env.console, LANGUAGE, readings);
        if (!item.empty()){
            return item;
        }
    }
    return "";
}

WattTraderFarmer::Choice WattTraderFarmer::read_choice(SingleSwitchProgramEnvironment& env){
    const std::vector<std::string> wanted = ITEMS.all_slugs();
    if (wanted.empty()){
        return Choice::BUY;
    }

    std::string item = read_item(env);
    for (size_t c = 0; c < 3 && !item.empty(); c++){
        if (std::find(wanted.begin(), wanted.end(), item) == wanted.end()){
            m_names_read++;
            env.log("Not on your list: " + item, COLOR_BLUE);
            return Choice::NOT_WANTED;
        }
        //  Read it again before buying: the arrow may only just have moved.
        std::string again = read_item(env);
        if (item == again){
            m_names_read++;
            env.log("On your list: " + item, COLOR_GREEN);
            return Choice::BUY;
        }
        item = std::move(again);
    }
    env.log("Can't read the name of this item. Not buying it.", COLOR_RED);
    return Choice::CANT_READ;
}


void WattTraderFarmer::buy_one(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    WattTraderFarmer_Descriptor::Stats& stats = env.current_stats<WattTraderFarmer_Descriptor::Stats>();

    //  AIPlaysAll: with a list, only buy what was read and chosen here. The presses that open the shop
    //  may already have chosen the first item.
    const bool only_these = !ITEMS.all_slugs().empty();
    bool chosen = !only_these;
    size_t failures = 0;
    auto add_failure = [&]{
        failures++;
        if (only_these && failures > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The list of the shop does not come. Do you stand in front of a Watt Trader?",
                env.console
            );
        }
    };

    bool purchased = false;
    while (true){
        DialogTriangleWatcher dialog;
        BuyCursorDetector item_select(env.console);
        BuyQuantityDetector quantity;
        context.wait_for_all_requests();
        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(10),
            {
                dialog,
                item_select,
                quantity,
            }
        );
        context.wait_for(200ms);
        switch (ret){
        case 0:
            env.log("Detected dialog...", COLOR_BLUE);
            if (!purchased){
                stats.failed++;
                env.update_stats();
            }
            pbf_press_button(context, BUTTON_B, 200ms, 800ms);
            return;
        case 1:
            env.log("Detected item select...", COLOR_BLUE);
            if (purchased){
                return;
            }
            //  AIPlaysAll: only what is on the list, if there is one.
            switch (read_choice(env)){
            case Choice::BUY:
                chosen = true;
                break;
            case Choice::NOT_WANTED:
                stats.not_wanted++;
                env.update_stats();
                return;
            case Choice::CANT_READ:
                stats.not_read++;
                env.update_stats();
                return;
            }
            pbf_press_button(context, BUTTON_A, 200ms, 800ms);
            continue;
        case 2:
            env.log("Detected quantity select...", COLOR_BLUE);
            if (!chosen){
                add_failure();
                env.log("This is not chosen from your list. Going back.", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_B, 200ms, 800ms);
                continue;
            }
            stats.success++;
            env.update_stats();
            pbf_press_dpad(context, DPAD_DOWN, 200ms, 800ms);
            pbf_press_button(context, BUTTON_A, 200ms, 800ms);
            pbf_press_button(context, BUTTON_A, 200ms, 800ms);
            purchased = true;
            continue;
        default:
            env.log("No recognized state after 5 seconds.", COLOR_RED);
            stats.errors++;
            env.update_stats();
            chosen = !only_these;
            add_failure();
            pbf_mash_button(context, BUTTON_B, 5000ms);
            pbf_press_button(context, BUTTON_A, 200ms, 800ms);
            pbf_press_button(context, BUTTON_A, 200ms, 800ms);
            continue;
        }
    }
}



void WattTraderFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    WattTraderFarmer_Descriptor::Stats& stats = env.current_stats<WattTraderFarmer_Descriptor::Stats>();

    //  AIPlaysAll: a list of items needs the language of the game.
    const bool only_these = !ITEMS.all_slugs().empty();
    if (only_these && LANGUAGE == Language::None){
        throw UserSetupError(env.console, "Choose the Game Language, or empty the list \"Items to Buy\" to buy everything.");
    }
    size_t days_without_names = 0;

    //  Connect the controller.
    require_player(env.console, context, BUTTON_B);

    uint8_t year = MAX_YEAR;
    while (true){
        m_names_read = 0;

        pbf_press_button(context, BUTTON_A, 200ms, 800ms);
        pbf_press_button(context, BUTTON_A, 200ms, 800ms);

        for (size_t c = 0; c < 7; c++){
            buy_one(env, context);
            stats.items_probed++;
            env.update_stats();
            pbf_press_dpad(context, DPAD_DOWN, 200ms, 200ms);
        }

        //  AIPlaysAll: not one name in three days means that something is wrong. Don't skip days for nothing.
        days_without_names = (only_these && m_names_read == 0) ? days_without_names + 1 : 0;
        if (days_without_names >= 3){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "Can't read the name of any item. Is the Game Language right, and do you stand in front of a Watt Trader?",
                env.console
            );
        }

        pbf_mash_button(context, BUTTON_B, 5000ms);

        //  Tap HOME and quickly spam B. The B spamming ensures that we don't
        //  accidentally update the system if the system update window pops up.
        ssf_press_button(context, BUTTON_HOME, 120ms, 160ms);
        pbf_mash_button(context, BUTTON_B, GameSettings::instance().GAME_TO_HOME_DELAY_FAST0.get() - 120ms);

        home_roll_date_enter_game_autorollback(env.console, context, year);
        pbf_mash_button(context, BUTTON_B, 720ms);
        stats.day_skips++;
            env.update_stats();
    }
}





}
}
}
