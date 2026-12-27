/*  PokemonLZA - New species finder
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <atomic>
#include <format>
#include <optional>
#include <string>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_MoveEffectivenessSymbol.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_HyperspaceCalorieDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_LockTargetPlate.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_LockOnSweep.h"
#include "PokemonLZA_NewSpeciesFinder.h"
#include "PokemonLZA_NewSpeciesSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using namespace Pokemon;


NewSpeciesFinder_Descriptor::NewSpeciesFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:NewSpeciesFinder",
        std::format("{} LZA", STRING_POKEMON), "New Species Finder",
        "Programs/PokemonLZA/NewSpeciesFinder.html",
        "Refresh the wild Pok\u00e9mon around a fly spot until one shows up that you have not caught yet, "
        "then stop in the HOME menu so that you can catch it. "
        "It locks on to each and looks for the Pok\u00e9 Ball on the name plate. "
        "It only sees what it can lock on to from the fly spot, and does not tell which species it is. "
        "The first Pok\u00e9mon of your party needs a move that does damage.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct NewSpeciesFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , caught(m_stats["Already Caught"])
        , unsure(m_stats["Unsure"])
        , empty(m_stats["Nothing There"])
        , found(m_stats["Found"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Already Caught");
        m_display_order.emplace_back("Unsure", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Nothing There", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& unsure;
    std::atomic<uint64_t>& empty;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> NewSpeciesFinder_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


NewSpeciesFinder::~NewSpeciesFinder(){
    PLACE.remove_listener(*this);
}
NewSpeciesFinder::NewSpeciesFinder()
    : PLACE(
        "<b>Place:</b><br>Stand at the fly spot of a Wild Zone, or at the portal inside a Hyperspace Wild Zone. "
        "The program flies there again and again.",
        {
            {Place::WILD_ZONE, "wild-zone", "Wild Zone"},
            {Place::HYPERSPACE, "hyperspace", "Hyperspace Wild Zone"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Place::WILD_ZONE
    )
    , REFRESHES(
        "<b>Resets:</b><br>Stop after this many flights without a find. 0 = no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/0, /*min_value=*/0
    )
    , LEAST_CALORIES(
        "<b>Least Calories:</b><br>Stop when this few Cal. are left, so that you can still catch something. "
        "Up to 9999 Cal.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/1000, /*min_value=*/0, /*max_value=*/9999
    )
    , NOTIFICATION_FOUND("New Species", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(REFRESHES);
    PA_ADD_OPTION(LEAST_CALORIES);
    PA_ADD_OPTION(NOTIFICATIONS);

    NewSpeciesFinder::on_config_value_changed(this);
    PLACE.add_listener(*this);
}

void NewSpeciesFinder::on_config_value_changed(void*){
    LEAST_CALORIES.set_visibility(PLACE == Place::HYPERSPACE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}


namespace{

//  ZL held without a gap: letting go drops the lock.
class LockHold{
public:
    LockHold(ConsoleHandle& console, ProControllerContext& context)
        : m_console(console)
        , m_context(context)
    {}

    //  Reads the plate for 1.6 s, after the time that the camera needs.
    std::optional<SearchTarget> look(bool next){
        constexpr Milliseconds FLICK = 150ms;
        constexpr Milliseconds SETTLE = 700ms;
        constexpr Milliseconds BETWEEN = 200ms;
        constexpr size_t LOOKS = 8;
        //  Longer than the looks: the reading takes time too, and the next
        //  flick has to come in before ZL is let go.
        constexpr Milliseconds HOLD = 4000ms;

        if (next){
            hold(FLICK, /*camera=*/0.8);
        }
        const WallClock start = std::max(m_end, current_time());
        hold(HOLD, /*camera=*/0);

        const WallClock first_look = start + SETTLE;
        const WallClock now = current_time();
        if (first_look > now){
            m_context.wait_for(std::chrono::duration_cast<Milliseconds>(first_look - now));
        }
        PlateLooks looks;
        std::optional<SearchTarget> target;
        MoveEffectivenessSymbolDetector moves(COLOR_RED, &m_console.overlay());
        for (size_t c = 0; c < LOOKS; c++){
            const VideoSnapshot frame = m_console.video().snapshot();
            if (frame){
                const LockTargetPlate plate = read_lock_target_plate(frame);
                looks.add(plate.reading, moves.detect(frame));
                if (plate.reading != PlateReading::NO_PLATE){
                    target = SearchTarget{.x = plate.x, .y = plate.y};
                    m_frame = frame;
                }
            }
            m_context.wait_for(BETWEEN);
        }
        if (target){
            target->verdict = looks.verdict();
        }
        return target;
    }

    void let_go(){
        //  The rest of the hold, about a second.
        m_context.wait_for_all_requests();
        m_end = current_time();
    }

    //  The last look that had a plate.
    const VideoSnapshot& frame() const{
        return m_frame;
    }

private:
    void hold(Milliseconds time, double camera){
        pbf_controller_state(
            m_context, BUTTON_ZL, DPAD_NONE,
            /*left_joystick=*/{0, 0}, /*right_joystick=*/{camera, 0}, time
        );
        m_end = std::max(m_end, current_time()) + time;
    }

    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    WallClock m_end = current_time();
    VideoSnapshot m_frame;
};


//  Flies to the spot where the player stands.
SpotRefresh fly_in_place(
    ConsoleHandle& console, ProControllerContext& context,
    bool& zoom_out, CalorieGuard* calories
){
    try{
        open_map(console, context, /*zoom_to_max=*/zoom_out, /*require_icons=*/false);
        if (calories == nullptr){
            zoom_out = false;
            //  From the player's arrow to the icon of the fly spot.
            pbf_move_left_joystick(context, {0, +0.5}, 100ms, 200ms);
        }
        std::shared_ptr<const ImageRGB32> overworld;
        const FastTravelState flight = fly_from_map(console, context, &overworld);
        if (flight != FastTravelState::SUCCESS){
            console.log(
                flight == FastTravelState::PURSUED
                    ? "Wild Pokemon are after the player: no flight now."
                    : "The cursor of the map is not on a fly spot.",
                COLOR_RED
            );
            map_to_overworld(console, context);
            context.wait_for(5s);
            return SpotRefresh::FAILED;
        }
        if (calories != nullptr && overworld){
            HyperspaceCalorieDetector detector(console.logger());
            std::optional<uint16_t> left;
            if (detector.detect(*overworld)){
                left = detector.calorie_number();
                console.log(std::format("{} Cal. left.", *left));
            }
            if (calories->add(left)){
                return SpotRefresh::OUT_OF_CALORIES;
            }
        }
        return SpotRefresh::DONE;
    }catch (OperationFailedException& e){
        console.log("The flight failed: " + e.message(), COLOR_RED);
        pbf_mash_button(context, BUTTON_B, 3000ms);
        context.wait_for_all_requests();
        return SpotRefresh::FAILED;
    }
}

} // namespace


void NewSpeciesFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    NewSpeciesFinder_Descriptor::Stats& stats = env.current_stats<NewSpeciesFinder_Descriptor::Stats>();
    assert_16_9_720p_min(env.logger(), env.console);
    require_player(env.console, context, BUTTON_B);

    const bool hyperspace = PLACE == Place::HYPERSPACE;
    CalorieGuard calories(LEAST_CALORIES);
    bool zoom_out = true;
    LockHold lock(env.console, context);
    SearchProgress told;

    const SearchEnd end = search_new_species(SearchHooks{
        .lock_on = [&]() -> std::optional<SearchTarget>{
            lock.let_go();
            if (!lock_on_by_sweep(env.console, context, /*camera_x=*/0.5, /*rounds=*/4)){
                return std::nullopt;
            }
            return lock.look(/*next=*/false);
        },
        .next = [&]{ return lock.look(/*next=*/true); },
        .refresh = [&]{
            lock.let_go();
            return fly_in_place(env.console, context, zoom_out, hyperspace ? &calories : nullptr);
        },
        .on_progress = [&](const SearchProgress& now){
            stats.resets += now.refreshes - told.refreshes;
            stats.caught += now.caught - told.caught;
            stats.unsure += now.unsure - told.unsure;
            stats.empty += now.empty - told.empty;
            told = now;
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS);
        },
    }, SearchLimits{.refreshes = REFRESHES});
    lock.let_go();

    std::string message;
    switch (end){
    case SearchEnd::FOUND:
        stats.found++;
        env.update_stats();
        env.log("A Pokemon that was not caught yet.", COLOR_BLUE);
        send_program_notification(
            env, NOTIFICATION_FOUND, COLOR_GREEN,
            "Found a " + STRING_POKEMON + " that you have not caught yet",
            {{"Resets:", std::to_string(told.refreshes)}}, "",
            lock.frame() ? ImageViewRGB32(lock.frame()) : ImageViewRGB32(), /*keep_file=*/true
        );
        //  Behind the HOME menu the Pokemon stays, nothing attacks, and no
        //  Calories go.
        go_home(env.console, context);
        return;
    case SearchEnd::REFRESHES_DONE:
        message = "All resets are done: nothing new showed up.";
        break;
    case SearchEnd::OUT_OF_CALORIES:
        message = "Few Calories are left, or their number does not read: nothing new showed up.";
        break;
    case SearchEnd::NOTHING_HERE:
    case SearchEnd::CANNOT_REFRESH:
        stats.errors++;
        env.update_stats();
        //  Out of the reach of whatever is after the player.
        go_home(env.console, context);
        throw UserSetupError(
            env.console,
            end == SearchEnd::NOTHING_HERE
                ? "There is nothing to lock on to here. Choose a fly spot with wild Pokemon close to it, "
                    "and put a Pokemon with a move that does damage first in your party."
                : "It cannot fly here again and again. Stand on a fly spot where no wild Pokemon come after you."
        );
    }
    env.log(message, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message);
    go_home(env.console, context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
