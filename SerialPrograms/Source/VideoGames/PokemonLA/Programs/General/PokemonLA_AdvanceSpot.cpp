/*  Advance a Spot
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <functional>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLA/PokemonLA_Settings.h"
#include "VideoGames/PokemonLA/PokemonLA_TravelLocations.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_BlackOutDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_WildPokemonFocusDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattleMenuDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattleSpriteWatcher.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_ArcPhoneDetector.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_BattleRoutines.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_FlagNavigationAir.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameEntry.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameSave.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPicture.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_TimeOfDayChange.h"
#include "PokemonLA_AdvanceSpot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
    using namespace Pokemon;



//  ---------------------------------------------------------------------
//  The steps
//  ---------------------------------------------------------------------

bool advance_steps_one_at_a_time(
    bool empty, size_t now, size_t target, size_t margin,
    std::vector<uint8_t>& steps, std::string& error
){
    steps.clear();
    if (margin > target){
        error = "The margin is larger than the advance you want.";
        return false;
    }
    const size_t last = target - margin;
    if (!empty && last <= now){
        error = "Advance " + std::to_string(now) + " is on the spot already: nothing to do before advance " + std::to_string(last) + ".";
        return false;
    }
    //  An empty spot: the first rest brings advance 0, nobody has to leave.
    if (empty){
        steps.push_back(0);
        now = 0;
    }
    for (size_t c = now; c < last; c++){
        steps.push_back(1);
    }
    return true;
}

bool advance_steps_from_path(
    const std::string& path, size_t done, size_t margin,
    std::vector<uint8_t>& steps, std::string& error
){
    steps.clear();
    std::vector<uint8_t> all;
    size_t c = 0;
    while (c < path.size()){
        const char ch = path[c];
        if (ch >= '0' && ch <= '9'){
            size_t number = 0;
            while (c < path.size() && path[c] >= '0' && path[c] <= '9'){
                number = number * 10 + (size_t)(path[c] - '0');
                if (number > 4){
                    error = "A step of the path is more than 4 Pokemon: no spot has more.";
                    return false;
                }
                c++;
            }
            all.push_back((uint8_t)number);
            continue;
        }
        if (ch == '-' || ch == '>' || ch == ',' || ch == '|' || ch == ' ' || ch == '\t'){
            c++;
            continue;
        }
        error = std::string("The path has a sign that is not a number or an arrow: ") + ch;
        return false;
    }
    if (all.empty()){
        error = "The path is empty. Copy it from the path tracker, like 2->2->1.";
        return false;
    }
    //  The first step counts Pokemon 1 and 2, which were caught already.
    if (all[0] < 2){
        error = "The first step of the path is less than 2: it should count Pokemon 1 and 2.";
        return false;
    }
    all[0] = (uint8_t)(all[0] - 2);
    if (done + margin >= all.size()){
        error = "Nothing is left of the path of " + std::to_string(all.size()) + " steps.";
        return false;
    }
    steps.assign(all.begin() + (ptrdiff_t)done, all.end() - (ptrdiff_t)margin);
    return true;
}


namespace{

enum class StepEnd{
    DONE,
    RELOAD,     //  something went wrong that the last save undoes
    STOP,
};
struct StepOutcome{
    StepEnd end = StepEnd::DONE;
    AdvanceStop stop = AdvanceStop::DONE;
    std::string message;
};

StepOutcome play_one_step(StepGame& game, const AdvancePlan& plan, AdvanceProgress& progress, size_t count){
    StepOutcome out;
    if (count > 0 || plan.visit_always){
        if (!game.to_spot()){
            out.end = StepEnd::RELOAD;
            out.message = "The way to the spot failed.";
            return out;
        }
        size_t remaining = count;
        for (size_t fight = 0; remaining > 0; fight++){
            if (fight >= plan.fights_per_step){
                out.end = StepEnd::RELOAD;
                out.message = "Not all Pokemon left after " + std::to_string(plan.fights_per_step) + " fights.";
                return out;
            }
            const LeaveResult result = game.make_leave(remaining);
            switch (result.seen){
            case LeaveSeen::LEFT:
                if (result.left > remaining){
                    out.end = StepEnd::RELOAD;
                    out.message = std::to_string(result.left) + " Pokemon left, where the step asks for " + std::to_string(remaining) + ".";
                    return out;
                }
                remaining -= result.left;
                progress.left += result.left;
                break;
            case LeaveSeen::NO_FIGHT:
                out.end = StepEnd::RELOAD;
                out.message = "No fight with the Pokemon of the spot.";
                return out;
            case LeaveSeen::END_NOT_SEEN:
                out.end = StepEnd::STOP;
                out.stop = AdvanceStop::FIGHT_END_NOT_SEEN;
                out.message = "A fight began at the spot, but its end was not seen. Look at the game: how many Pokemon left is not known.";
                return out;
            case LeaveSeen::LOST:
                out.end = StepEnd::STOP;
                out.stop = AdvanceStop::LOST;
                out.message = "Your Pokemon lost the fight at the spot. Put a stronger one first in your party.";
                return out;
            }
        }
        if (count == 0){
            game.look_at_spot();
        }
        if (!game.to_camp()){
            out.end = StepEnd::RELOAD;
            out.message = "The way back to the camp failed.";
            return out;
        }
    }
    for (size_t r = 0; r < plan.rests_per_step; r++){
        if (!game.change_time(progress.rests)){
            out.end = StepEnd::RELOAD;
            out.message = "Resting in the tent failed.";
            return out;
        }
        progress.rests++;
    }
    return out;
}

bool save_now(StepGame& game, AdvanceProgress& progress){
    if (!game.save()){
        return false;
    }
    progress.saves++;
    progress.saved = true;
    progress.saved_steps = progress.steps_done;
    progress.saved_rests = progress.rests;
    return true;
}

}


AdvanceResult play_advance_steps(StepGame& game, const AdvancePlan& plan, AdvanceProgress& progress){
    AdvanceResult result;
    if (progress.steps_done >= plan.steps.size()){
        result.stop = AdvanceStop::NOTHING_TO_DO;
        result.message = "There are no steps to play.";
        return result;
    }

    //  Start at the camp, and save there: a reload then comes back here and
    //  never to a save in Jubilife Village.
    if (!game.to_camp()){
        result.stop = AdvanceStop::NO_SAVE;
        result.message = "The fast travel to the camp failed. Start the program outside Jubilife Village, in the area of the spot.";
        return result;
    }
    if (plan.save_every > 0 && !save_now(game, progress)){
        result.stop = AdvanceStop::SAVE_FAILED;
        result.message = "The game could not be saved at the camp.";
        return result;
    }

    size_t reloads_in_a_row = 0;
    while (progress.steps_done < plan.steps.size()){
        const StepOutcome out = play_one_step(game, plan, progress, plan.steps[progress.steps_done]);
        if (out.end == StepEnd::STOP){
            result.stop = out.stop;
            result.message = out.message;
            return result;
        }
        if (out.end == StepEnd::RELOAD){
            if (!progress.saved){
                result.stop = AdvanceStop::NO_SAVE;
                result.message = out.message + " Without a save of this run the program stops here: it does not know how far the spot is. "
                    "Turn on saving to let it go back to the last save.";
                return result;
            }
            if (reloads_in_a_row >= plan.reloads_in_a_row){
                result.stop = AdvanceStop::TOO_MANY_RELOADS;
                result.message = out.message + " That went wrong " + std::to_string(reloads_in_a_row + 1) + " times in a row.";
                return result;
            }
            reloads_in_a_row++;
            progress.reloads++;
            game.reload();
            progress.steps_done = progress.saved_steps;
            progress.rests = progress.saved_rests;
            continue;
        }
        reloads_in_a_row = 0;
        progress.steps_done++;
        const bool last = progress.steps_done == plan.steps.size();
        if (plan.save_every > 0 && (last || progress.steps_done % plan.save_every == 0)){
            if (!save_now(game, progress)){
                result.stop = AdvanceStop::SAVE_FAILED;
                result.message = "The game could not be saved after step " + std::to_string(progress.steps_done) + ".";
                return result;
            }
        }
    }
    result.stop = AdvanceStop::DONE;
    result.message = "All " + std::to_string(plan.steps.size()) + " steps are played.";
    return result;
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

AdvanceSpot_Descriptor::AdvanceSpot_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:AdvanceSpot",
        STRING_POKEMON + " LA", "Advance a Spot",
        "",
        "Play the advances of a spawn spot up to the one you want.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
class AdvanceSpot_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : steps(m_stats["Advances"])
        , left(m_stats["Pokemon Left"])
        , rests(m_stats["Rests"])
        , saves(m_stats["Saves"])
        , reloads(m_stats["Reloads"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Advances");
        m_display_order.emplace_back("Pokemon Left");
        m_display_order.emplace_back("Rests");
        m_display_order.emplace_back("Saves", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Reloads", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    void set(const AdvanceProgress& progress){
        steps = progress.steps_done;
        left = progress.left;
        rests = progress.rests;
        saves = progress.saves;
        reloads = progress.reloads;
    }

    std::atomic<uint64_t>& steps;
    std::atomic<uint64_t>& left;
    std::atomic<uint64_t>& rests;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& reloads;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AdvanceSpot_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


AdvanceSpot::AdvanceSpot()
    : HOW_TO(
        "<b>Experimental:</b> not tried on a console.<br>"
        "<b>What it does:</b> it plays the advances of one spawn spot up to the one you want. It flies to your flag at the "
        "spot, defeats the Pok\xc3\xa9mon there with the first move, flies back to the camp and rests in the tent until "
        "another time of day: that is one advance. Find the advance you want with the Spawn Search or pla-reverse-gui.<br>"
        "<b>Before you start:</b> put your flag on the spot, choose your first Pok\xc3\xa9mon (not an item) at the bottom "
        "right, and stand outside Jubilife Village, in the area of the spot.<br>"
        "<b>Jubilife Village:</b> going back there gives the spot a new seed, so the program never goes there. When "
        "something goes wrong it loads its own last save at the camp: saving and closing the game keeps the seed.<br>"
        "<b>Saving:</b> the program saves over your save, at the camp at the start and every few advances.<br>"
        "<b>Not here:</b> catching (there is no check yet that a catch worked), legendaries and the weather. The weather "
        "counts for a fixed alpha too: check it before the last advance."
    )
    , CAMP(
        "<b>Camp:</b><br>The camp nearest to the spot. The program rests in its tent.",
        {
            {Camp::FIELDLANDS_FIELDLANDS,   "fieldlands-fieldlands",    "Fieldlands Camp"},
            {Camp::FIELDLANDS_HEIGHTS,      "fieldlands-heights",       "Heights Camp"},
            {Camp::MIRELANDS_MIRELANDS,     "mirelands-mirelands",      "Mirelands Camp"},
            {Camp::MIRELANDS_BOGBOUND,      "mirelands-bogbound",       "Bogbound Camp"},
            {Camp::COASTLANDS_BEACHSIDE,    "coastlands-beachside",     "Beachside Camp"},
            {Camp::COASTLANDS_COASTLANDS,   "coastlands-coastlands",    "Coastlands Camp"},
            {Camp::HIGHLANDS_HIGHLANDS,     "highlands-highlands",      "Highlands Camp"},
            {Camp::HIGHLANDS_MOUNTAIN,      "highlands-mountain",       "Mountain Camp"},
            {Camp::HIGHLANDS_SUMMIT,        "highlands-summit",         "Summit Camp"},
            {Camp::ICELANDS_SNOWFIELDS,     "icelands-snowfields",      "Snowfields Camp"},
            {Camp::ICELANDS_ICEPEAK,        "icelands-icepeak",         "Icepeak Camp"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Camp::FIELDLANDS_FIELDLANDS
    )
    , KIND(
        "<b>Spot:</b>",
        {
            {SpotKind::ONE_AT_A_TIME,   "one",      "One Pok\xc3\xa9mon at a time"},
            {SpotKind::MORE_AT_A_TIME,  "more",     "More Pok\xc3\xa9mon at a time (path tracker)"},
            {SpotKind::FIXED_ALPHA,     "alpha",    "A fixed alpha"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        SpotKind::ONE_AT_A_TIME
    )
    , LEAVE(
        "<b>How the Pok\xc3\xa9mon leave:</b>",
        {
            {Leave::DEFEAT,     "defeat",   "Defeat them with the first move"},
            {Leave::NOTHING,    "nothing",  "Nothing: they leave by themselves at the time change"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Leave::DEFEAT
    )
    , SPOT_EMPTY(
        "<b>The spot is empty now:</b><br>You just caught Pok\xc3\xa9mon 2 and did not rest since. The first rest then brings advance 0.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , NOW(
        "<b>Advance on the spot now:</b><br>When the spot is not empty.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , TARGET(
        "<b>Advance you want:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        50, 0, 60000
    )
    , PATH(
        false,
        "<b>Path (more at a time):</b><br>As the path tracker shows it, like 2->2->1. Its first step counts "
        "Pok\xc3\xa9mon 1 and 2, which you caught already.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "2->2->1"
    )
    , PATH_DONE(
        "<b>Steps of the path played already:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , MARGIN(
        "<b>Stop this many before:</b><br>Do the last ones yourself, and check the Pok\xc3\xa9mon.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , ALPHA_RESTS(
        "<b>Rests per advance (fixed alpha):</b><br>A fixed alpha comes back only after more than one rest. Check the "
        "number in your guide.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 1, 10
    )
    , FIRST_TIME(
        "<b>First rest until:</b><br>Not the time of day it is now.",
        {
            {TimeOfDay::MORNING,    "morning",  "Morning"},
            {TimeOfDay::MIDDAY,     "midday",   "Midday"},
            {TimeOfDay::EVENING,    "evening",  "Evening"},
            {TimeOfDay::MIDNIGHT,   "midnight", "Midnight"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        TimeOfDay::EVENING
    )
    , SECOND_TIME(
        "<b>Then until:</b><br>The rests take turns between the two. The last one should end at the time of day of your target.",
        {
            {TimeOfDay::MORNING,    "morning",  "Morning"},
            {TimeOfDay::MIDDAY,     "midday",   "Midday"},
            {TimeOfDay::EVENING,    "evening",  "Evening"},
            {TimeOfDay::MIDNIGHT,   "midnight", "Midnight"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        TimeOfDay::MORNING
    )
    , SAVE_EVERY(
        "<b>Save every this many advances:</b><br>0: never. Then a mistake stops the program, instead of going back to "
        "its last save.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 0, 1000
    )
    , STOP_DISTANCE(
        "<b>Distance to the flag:</b><br>The program has arrived at the spot when it is this close to the flag.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 3, 100
    )
    , NAVIGATION_TIMEOUT(
        "<b>Seconds to the flag:</b><br>Give up when the flag is not reached in this many seconds.",
        LockMode::LOCK_WHILE_RUNNING,
        120, 30
    )
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CAMP);
    PA_ADD_OPTION(KIND);
    PA_ADD_OPTION(LEAVE);
    PA_ADD_OPTION(SPOT_EMPTY);
    PA_ADD_OPTION(NOW);
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(PATH);
    PA_ADD_OPTION(PATH_DONE);
    PA_ADD_OPTION(MARGIN);
    PA_ADD_OPTION(ALPHA_RESTS);
    PA_ADD_OPTION(FIRST_TIME);
    PA_ADD_OPTION(SECOND_TIME);
    PA_ADD_OPTION(SAVE_EVERY);
    PA_ADD_OPTION(STOP_DISTANCE);
    PA_ADD_OPTION(NAVIGATION_TIMEOUT);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

const TravelLocation& camp_location(Camp camp){
    const TravelLocations& locations = TravelLocations::instance();
    switch (camp){
    case Camp::FIELDLANDS_FIELDLANDS:   return locations.Fieldlands_Fieldlands;
    case Camp::FIELDLANDS_HEIGHTS:      return locations.Fieldlands_Heights;
    case Camp::MIRELANDS_MIRELANDS:     return locations.Mirelands_Mirelands;
    case Camp::MIRELANDS_BOGBOUND:      return locations.Mirelands_Bogbound;
    case Camp::COASTLANDS_BEACHSIDE:    return locations.Coastlands_Beachside;
    case Camp::COASTLANDS_COASTLANDS:   return locations.Coastlands_Coastlands;
    case Camp::HIGHLANDS_HIGHLANDS:     return locations.Highlands_Highlands;
    case Camp::HIGHLANDS_MOUNTAIN:      return locations.Highlands_Mountain;
    case Camp::HIGHLANDS_SUMMIT:        return locations.Highlands_Summit;
    case Camp::ICELANDS_SNOWFIELDS:     return locations.Icelands_Snowfields;
    case Camp::ICELANDS_ICEPEAK:        return locations.Icelands_Icepeak;
    }
    return locations.Fieldlands_Fieldlands;
}

}


class AdvanceSpot::OnConsole : public StepGame{
public:
    OnConsole(
        AdvanceSpot& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const AdvanceProgress& progress, bool only_one
    )
        : m_program(program)
        , m_env(env)
        , m_context(context)
        , m_progress(progress)
        , m_camp(program.CAMP)
        , m_location(camp_location(program.CAMP))
        , m_only_one(only_one)
    {}

    virtual bool to_spot() override{
        try{
            FlagNavigationAir session(
                m_env, m_env.console, m_context,
                m_program.STOP_DISTANCE, 1.0,
                std::chrono::seconds(m_program.NAVIGATION_TIMEOUT)
            );
            session.run_session();
            get_on_foot(m_env.console, m_context);
            m_at_tent = false;
            return true;
        }catch (OperationFailedException& e){
            return failed(e);
        }
    }

    virtual LeaveResult make_leave(size_t count) override{
        LeaveResult result;
        try{
            result = fight(count);
        }catch (OperationFailedException& e){
            failed(e);
            result.seen = LeaveSeen::END_NOT_SEEN;
        }
        update();
        return result;
    }

    virtual void look_at_spot() override{
        pbf_wait(m_context, 3000ms);
        m_context.wait_for_all_requests();
    }

    virtual bool to_camp() override{
        if (!is_wild_land(m_location.region)){
            throw InternalProgramError(&m_env.logger(), PA_CURRENT_FUNCTION, "The camp is not in a wild area.");
        }
        try{
            fast_travel_from_overworld(m_env, m_env.console, m_context, m_location);
            m_at_tent = false;
            return true;
        }catch (OperationFailedException& e){
            return failed(e);
        }
    }

    virtual bool change_time(size_t nth) override{
        //  The way to the tent starts where the fast travel ends.
        if (m_at_tent && !to_camp()){
            return false;
        }
        const TimeOfDay time = nth % 2 == 0 ? (TimeOfDay)m_program.FIRST_TIME : (TimeOfDay)m_program.SECOND_TIME;
        try{
            change_time_of_day_at_tent(m_env.console, m_context, time, m_camp);
            m_at_tent = true;
        }catch (OperationFailedException& e){
            return failed(e);
        }
        update();
        return true;
    }

    virtual bool save() override{
        try{
            const bool saved = save_game_from_overworld(m_env, m_env.console, m_context);
            update();
            return saved;
        }catch (OperationFailedException& e){
            return failed(e);
        }
    }

    virtual void reload() override{
        m_env.log("Back to the last save.", COLOR_ORANGE);
        pbf_press_button(m_context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
        reset_game_from_home(m_env, m_env.console, m_context);
        //  Where the save was made: maybe at the tent.
        m_at_tent = true;
    }

private:
    bool failed(OperationFailedException& e){
        AdvanceSpot_Descriptor::Stats& stats = m_env.current_stats<AdvanceSpot_Descriptor::Stats>();
        stats.errors++;
        m_env.update_stats();
        m_env.log("Went wrong: " + e.message(), COLOR_RED);
        return false;
    }
    void update(){
        m_env.current_stats<AdvanceSpot_Descriptor::Stats>().set(m_progress);
        m_env.update_stats();
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS);
    }

    //  Throw the first Pokemon of the party at the Pokemon in focus, and fight.
    LeaveResult fight(size_t count){
        ConsoleHandle& console = m_env.console;
        LeaveResult result;

        //  Hold ZL, and look while it is held: a Pokemon in focus, and
        //  whether another one could be focused.
        pbf_press_button(m_context, BUTTON_ZL, 2500ms, 0ms);
        m_context.wait_for(std::chrono::milliseconds(1500));
        const VideoSnapshot frame = console.video().snapshot();
        m_context.wait_for_all_requests();
        WildPokemonFocusDetector focus(console.logger(), console.overlay());
        if (!frame || !focus.process_frame(frame, frame.timestamp)){
            console.log("No Pokemon to focus on at the spot.", COLOR_ORANGE);
            return result;
        }
        if (m_only_one && detect_change_focus(console.logger(), console.overlay(), frame)){
            console.log("More than one Pokemon near the spot: which one is of the spot is not known.", COLOR_ORANGE);
            return result;
        }
        pbf_press_button(m_context, BUTTON_ZL, 600ms, 0ms);
        pbf_press_button(m_context, BUTTON_ZL | BUTTON_ZR, 240ms, 0ms);
        pbf_press_button(m_context, BUTTON_ZL, 400ms, 0ms);
        m_context.wait_for_all_requests();

        //  The battle begins: count the wild Pokemon in it (none seen: one).
        BattleSpriteWatcher sprites(console.logger(), console.overlay());
        {
            BattleMenuDetector menu(console.logger(), console.overlay(), true);
            const int started = wait_until(console, m_context, std::chrono::seconds(20), {{menu}, {sprites}});
            if (started < 0){
                console.log("No battle after the throw.", COLOR_ORANGE);
                return result;
            }
        }
        size_t in_battle = 0;
        for (bool appeared : sprites.sprites_appeared()){
            in_battle += appeared;
        }
        if (in_battle == 0){
            in_battle = 1;
        }
        console.log("Wild Pokemon in the battle: " + std::to_string(in_battle));

        //  At the battle menu.
        size_t cur_move = 0;
        for (size_t turn = 0; turn < 30; turn++){
            size_t remaining = 0;
            for (bool there : sprites.detect_sprites(*console.video().snapshot().frame)){
                remaining += there;
            }
            const size_t gone = in_battle > remaining ? in_battle - remaining : 0;
            if (gone >= count && remaining > 0){
                //  Enough left: run from the rest.
                console.log("Running from the battle.");
                pbf_press_button(m_context, BUTTON_B, 160ms, 1800ms);
                pbf_press_button(m_context, BUTTON_A, 160ms, 800ms);
                m_context.wait_for_all_requests();
                ArcPhoneDetector phone(console.logger(), console.overlay(), std::chrono::milliseconds(100), true);
                const int ran = wait_until(console, m_context, std::chrono::seconds(30), {{phone}});
                if (ran < 0){
                    result.seen = LeaveSeen::END_NOT_SEEN;
                    return result;
                }
                result.seen = LeaveSeen::LEFT;
                result.left = gone;
                return result;
            }

            pbf_press_button(m_context, BUTTON_A, 80ms, 800ms);
            m_context.wait_for_all_requests();
            use_next_move_with_pp(console, m_context, 0, cur_move);

            BattleMenuDetector menu(console.logger(), console.overlay(), true);
            ArcPhoneDetector phone(console.logger(), console.overlay(), std::chrono::milliseconds(100), true);
            BlackOutDetector black_out(console.logger(), console.overlay());
            const int ret = wait_until(console, m_context, std::chrono::seconds(60), {{menu}, {phone}, {black_out}});
            switch (ret){
            case 0:
                continue;
            case 1:
                console.log("The battle is over.");
                result.seen = LeaveSeen::LEFT;
                result.left = in_battle;
                return result;
            case 2:
                result.seen = LeaveSeen::LOST;
                return result;
            default:
                result.seen = LeaveSeen::END_NOT_SEEN;
                return result;
            }
        }
        result.seen = LeaveSeen::END_NOT_SEEN;
        return result;
    }

private:
    AdvanceSpot& m_program;
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    const AdvanceProgress& m_progress;
    const Camp m_camp;
    const TravelLocation& m_location;
    const bool m_only_one;
    bool m_at_tent = false;
};


void AdvanceSpot::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AdvanceSpot_Descriptor::Stats& stats = env.current_stats<AdvanceSpot_Descriptor::Stats>();

    AdvancePlan plan;
    std::string error;
    const SpotKind kind = KIND;
    bool ok = true;
    if (kind == SpotKind::MORE_AT_A_TIME){
        ok = advance_steps_from_path(PATH, PATH_DONE, MARGIN, plan.steps, error);
    }else{
        ok = advance_steps_one_at_a_time(SPOT_EMPTY, NOW, TARGET, MARGIN, plan.steps, error);
    }
    if (!ok){
        throw UserSetupError(env.logger(), error);
    }
    if (FIRST_TIME == SECOND_TIME){
        throw UserSetupError(env.logger(), "The two times of day are the same: a rest has to go to another time of day.");
    }
    plan.rests_per_step = kind == SpotKind::FIXED_ALPHA ? (size_t)ALPHA_RESTS : 1;
    plan.save_every = SAVE_EVERY;
    if (LEAVE == Leave::NOTHING){
        for (uint8_t& step : plan.steps){
            step = 0;
        }
        plan.visit_always = true;
    }
    {
        std::string text;
        for (uint8_t step : plan.steps){
            text += text.empty() ? "" : " ";
            text += std::to_string(step);
        }
        env.log("Steps (Pokemon to leave before each rest): " + text);
    }

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    AdvanceProgress progress;
    OnConsole game(*this, env, context, progress, kind != SpotKind::MORE_AT_A_TIME);
    AdvanceResult result;
    try{
        result = play_advance_steps(game, plan, progress);
    }catch (...){
        stats.set(progress);
        env.update_stats();
        throw;
    }
    stats.set(progress);
    env.update_stats();

    std::string where;
    if (kind == SpotKind::MORE_AT_A_TIME){
        where = "Steps of the path played: " + std::to_string((size_t)PATH_DONE + progress.steps_done) + ".";
    }else if (SPOT_EMPTY && progress.steps_done == 0){
        where = "The spot is still empty.";
    }else{
        const size_t now = SPOT_EMPTY ? progress.steps_done - 1 : (size_t)NOW + progress.steps_done;
        where = "Advance " + std::to_string(now) + " is on the spot.";
    }
    if (result.stop == AdvanceStop::DONE){
        env.log(result.message + " " + where, COLOR_BLUE);
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, result.message + " " + where);
        return;
    }
    stats.errors++;
    env.update_stats();
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::NO_ERROR_REPORT,
        result.message + " " + where,
        env.console
    );
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

struct StopPressed{};

//  A made-up spot: a spawner with room for "room" Pokemon, a camp with a
//  tent, and Jubilife Village, where the player's own save is.
class MadeUpSpot : public StepGame{
public:
    enum class Place{ VILLAGE, FIELD, CAMP, TENT, SPOT };
    struct State{
        Place place = Place::VILLAGE;
        size_t on_spot = 0;
        size_t spawned_rests = 0;   //  rests that brought a Pokemon: advance + 1
        size_t rests = 0;
        size_t rests_waiting = 0;
    };

    size_t room = 1;
    size_t rests_per_spawn = 1;
    bool leave_by_rest = false;

    State now;
    State saved;
    bool renewed = false;

    std::set<size_t> no_fight_at;
    std::set<size_t> extra_at;
    std::set<size_t> end_not_seen_at;
    std::set<size_t> lost_at;
    std::set<size_t> stop_at_rest;
    size_t leave_calls = 0;
    size_t visits = 0;
    size_t left = 0;
    size_t reloads = 0;
    std::vector<size_t> saves;      //  the advance at each save
    std::string wrong;

    MadeUpSpot(){
        now.place = Place::FIELD;
        saved.place = Place::VILLAGE;
    }
    size_t advance() const{
        return now.spawned_rests - 1;
    }

    virtual bool to_spot() override{
        expect(now.place == Place::CAMP || now.place == Place::TENT, "to the spot not from the camp");
        now.place = Place::SPOT;
        visits++;
        return true;
    }
    virtual LeaveResult make_leave(size_t count) override{
        expect(now.place == Place::SPOT, "a fight away from the spot");
        const size_t call = leave_calls++;
        LeaveResult result;
        if (no_fight_at.contains(call) || now.on_spot == 0){
            return result;
        }
        if (end_not_seen_at.contains(call)){
            now.on_spot--;
            result.seen = LeaveSeen::END_NOT_SEEN;
            return result;
        }
        if (lost_at.contains(call)){
            result.seen = LeaveSeen::LOST;
            return result;
        }
        size_t gone = std::min(count, now.on_spot);
        if (extra_at.contains(call) && now.on_spot > gone){
            gone++;
        }
        now.on_spot -= gone;
        left += gone;
        result.seen = LeaveSeen::LEFT;
        result.left = gone;
        return result;
    }
    virtual void look_at_spot() override{
        expect(now.place == Place::SPOT, "looked away from the spot");
    }
    virtual bool to_camp() override{
        if (now.place == Place::VILLAGE){
            renewed = true;
        }
        now.place = Place::CAMP;
        return true;
    }
    virtual bool change_time(size_t nth) override{
        expect(now.place == Place::CAMP || now.place == Place::TENT, "a rest away from the camp");
        expect(nth == now.rests, "rest " + std::to_string(nth) + " counted as " + std::to_string(now.rests));
        if (stop_at_rest.contains(now.rests)){
            throw StopPressed();
        }
        now.rests++;
        now.place = Place::TENT;
        if (leave_by_rest){
            now.on_spot = 0;
        }
        if (now.on_spot < room){
            now.rests_waiting++;
            if (now.rests_waiting >= rests_per_spawn){
                now.on_spot = room;
                now.spawned_rests++;
                now.rests_waiting = 0;
            }
        }
        return true;
    }
    virtual bool save() override{
        expect(now.place != Place::VILLAGE, "saved in the village");
        saved = now;
        saves.push_back(advance());
        return true;
    }
    virtual void reload() override{
        reloads++;
        now = saved;
    }

private:
    void expect(bool ok, const std::string& what){
        if (!ok){
            wrong += what + "\n";
        }
    }
};

std::string check_end(const MadeUpSpot& game){
    if (!game.wrong.empty()){
        return game.wrong;
    }
    if (game.renewed){
        return "went through Jubilife Village";
    }
    return "";
}

class Test_AdvanceSpot_Steps : public UnitTest{
public:
    Test_AdvanceSpot_Steps() : UnitTest("PokemonLA::AdvanceSpot - steps from the options"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::vector<uint8_t> steps;
        std::string error;
        if (!advance_steps_one_at_a_time(true, 0, 3, 0, steps, error) || steps != std::vector<uint8_t>{0, 1, 1, 1}){
            return "empty spot to advance 3";
        }
        if (!advance_steps_one_at_a_time(true, 0, 0, 0, steps, error) || steps != std::vector<uint8_t>{0}){
            return "empty spot to advance 0";
        }
        if (!advance_steps_one_at_a_time(false, 5, 9, 2, steps, error) || steps != std::vector<uint8_t>{1, 1}){
            return "advance 5 to 9, 2 before";
        }
        if (advance_steps_one_at_a_time(false, 7, 7, 0, steps, error) || advance_steps_one_at_a_time(true, 0, 3, 4, steps, error)){
            return "nothing to do, or a margin past the target";
        }
        if (!advance_steps_from_path("2->2->1", 0, 0, steps, error) || steps != std::vector<uint8_t>{0, 2, 1}){
            return "path 2->2->1: " + error;
        }
        if (!advance_steps_from_path(" 3 -> 2 ->1 -> 4", 1, 1, steps, error) || steps != std::vector<uint8_t>{2, 1}){
            return "path with one played and one left out: " + error;
        }
        for (const char* path : {"", "1->2", "2->5", "2->a", "2->12"}){
            if (advance_steps_from_path(path, 0, 0, steps, error)){
                return std::string("a wrong path taken: ") + path;
            }
        }
        if (advance_steps_from_path("2->2", 1, 1, steps, error)){
            return "nothing left of the path";
        }
        return true;
    }
};

class Test_AdvanceSpot_Play : public UnitTest{
public:
    Test_AdvanceSpot_Play() : UnitTest("PokemonLA::AdvanceSpot - a made-up spot"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;

        {   //  One at a time, from an empty spot to advance 7, a save every 3.
            MadeUpSpot game;
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 7, 0, plan.steps, error);
            plan.save_every = 3;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            const std::string end = check_end(game);
            if (!end.empty()){
                return "one at a time: " + end;
            }
            if (result.stop != AdvanceStop::DONE || game.advance() != 7 || progress.steps_done != 8 || game.now.rests != 8){
                return "one at a time: advance " + std::to_string(game.advance()) + ", " + result.message;
            }
            //  The save at the start (nothing spawned yet), after 3, 6 and the last step.
            if (game.saves.size() != 4 || game.saves[1] != 2 || game.saves[2] != 5 || game.saves[3] != 7 || progress.saves != 4){
                return "one at a time: the saves";
            }
            if (game.left != 7 || game.visits != 7){
                return "one at a time: " + std::to_string(game.left) + " left in " + std::to_string(game.visits) + " visits";
            }
        }
        {   //  A Pokemon on the spot, a margin of 2.
            MadeUpSpot game;
            game.now.on_spot = 1;
            game.now.spawned_rests = 13;    //  advance 12
            AdvancePlan plan;
            advance_steps_one_at_a_time(false, 12, 20, 2, plan.steps, error);
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::DONE || game.advance() != 18 || !game.saves.empty()){
                return "margin: advance " + std::to_string(game.advance());
            }
        }
        {   //  More at a time: a spot for 3, one left after Pokemon 1 and 2.
            MadeUpSpot game;
            game.room = 3;
            game.now.on_spot = 1;
            game.now.spawned_rests = 0;
            AdvancePlan plan;
            advance_steps_from_path("3->3->3->3", 0, 0, plan.steps, error);
            plan.save_every = 2;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::DONE || game.now.spawned_rests != 4 || game.left != 10 || progress.left != 10){
                return "more at a time: " + std::to_string(game.left) + " left, " + check_end(game);
            }
        }
        {   //  A fixed alpha: three rests before it comes back.
            MadeUpSpot game;
            game.rests_per_spawn = 3;
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 2, 0, plan.steps, error);
            plan.rests_per_step = 3;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::DONE || game.advance() != 2 || game.now.rests != 9){
                return "fixed alpha: advance " + std::to_string(game.advance());
            }
        }
        {   //  They leave by themselves at the rest: a look at the spot, no fight.
            MadeUpSpot game;
            game.leave_by_rest = true;
            AdvancePlan plan;
            plan.steps = {0, 0, 0, 0};
            plan.visit_always = true;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::DONE || game.advance() != 3 || game.leave_calls != 0 || game.visits != 4){
                return "leave by the rest";
            }
        }
        {   //  No fight seen, and once one too many left: back to the last save.
            MadeUpSpot game;
            game.room = 2;
            game.no_fight_at = {3};
            game.extra_at = {7};
            AdvancePlan plan;
            plan.steps = {0, 1, 2, 1, 2, 1, 2, 1};
            plan.save_every = 2;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::DONE || game.reloads != 2 || progress.reloads != 2
                || game.now.spawned_rests != 8 || game.now.rests != 8
            ){
                return "back to the save: " + std::to_string(game.reloads) + " reloads, " + result.message + check_end(game);
            }
        }
        {   //  Without saves: a mistake stops it, and it never loads the save in the village.
            MadeUpSpot game;
            game.no_fight_at = {2};
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 6, 0, plan.steps, error);
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::NO_SAVE || game.reloads != 0 || progress.steps_done != 3){
                return "no save: " + std::to_string(progress.steps_done) + " steps, " + check_end(game);
            }
        }
        {   //  The end of a fight not seen: stop, without a reload.
            MadeUpSpot game;
            game.end_not_seen_at = {1};
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 6, 0, plan.steps, error);
            plan.save_every = 1;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::FIGHT_END_NOT_SEEN || game.reloads != 0 || progress.steps_done != 2){
                return "fight end not seen";
            }
        }
        {   //  The player's Pokemon lost.
            MadeUpSpot game;
            game.lost_at = {0};
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 6, 0, plan.steps, error);
            plan.save_every = 1;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (result.stop != AdvanceStop::LOST || progress.steps_done != 1){
                return "lost";
            }
        }
        {   //  It keeps going wrong: three reloads, then stop.
            MadeUpSpot game;
            for (size_t c = 2; c < 100; c++){
                game.no_fight_at.insert(c);
            }
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 6, 0, plan.steps, error);
            plan.save_every = 1;
            AdvanceProgress progress;
            const AdvanceResult result = play_advance_steps(game, plan, progress);
            if (!check_end(game).empty() || result.stop != AdvanceStop::TOO_MANY_RELOADS || game.reloads != 3 || progress.steps_done != 3){
                return "too many reloads: " + std::to_string(game.reloads);
            }
        }
        {   //  The Stop button during a rest: what is counted was done.
            MadeUpSpot game;
            game.stop_at_rest = {5};
            AdvancePlan plan;
            advance_steps_one_at_a_time(true, 0, 9, 0, plan.steps, error);
            plan.save_every = 2;
            AdvanceProgress progress;
            bool stopped = false;
            try{
                play_advance_steps(game, plan, progress);
            }catch (StopPressed&){
                stopped = true;
            }
            if (!stopped || progress.steps_done != 5 || progress.rests != 5 || game.now.rests != 5 || progress.saves != 3){
                return "stop: " + std::to_string(progress.steps_done) + " steps";
            }
        }
        {   //  Nothing to do.
            MadeUpSpot game;
            AdvancePlan plan;
            AdvanceProgress progress;
            if (play_advance_steps(game, plan, progress).stop != AdvanceStop::NOTHING_TO_DO || game.now.place != MadeUpSpot::Place::FIELD){
                return "nothing to do";
            }
        }
        return true;
    }
};

}

void add_tests_AdvanceSpot(UnitTestDatabase& database){
    database.add<Test_AdvanceSpot_Steps>();
    database.add<Test_AdvanceSpot_Play>();
}



}
}
}
