/*  BDSP Trainer ID RNG
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <optional>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceSession.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/PokemonBDSP_Settings.h"
#include "PokemonBDSP/Inference/Rng/PokemonBDSP_BlinkExtraction.h"
#include "PokemonBDSP/Rng/PokemonBDSP_AdvanceClock.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngAttempt.h"
#include "PokemonBDSP_MunchlaxWatch.h"
#include "PokemonBDSP_TrainerIdRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//  About nine minutes of blinks and three to close the game, start it and get through the texts.
const double SECONDS_PER_TRY = 12 * 60;

//  Without restarts, look this far: more than two weeks.
const uint64_t FARTHEST_ADVANCE = 200000;

//  Pressing a direction on the looks.
const Milliseconds LOOK_PRESS = 80ms;
const Milliseconds LOOK_WAIT = 120ms;
//  The presses of A after picking a look: whatever is asked or said before the name.
const size_t EXTRA_PRESSES = 3;
const Milliseconds EXTRA_INTERVAL = 500ms;

//  What Munchlax may not blink in, after the look is picked.
const double PICK_LOOK_SECONDS = 0.1;
const double CONFIRM_LOOK_SECONDS = 1.6;
const double NAME_YES_SECONDS = 5.6;
//  Room for a blink that was timed a little off.
const double MARGIN_SECONDS = 0.4;


TrainerIdRng_Descriptor::TrainerIdRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:TrainerIdRng",
        STRING_POKEMON + " BDSP", "Trainer ID RNG",
        "",
        "Start a new game with the ID No. that you want, by watching Munchlax blink in the intro. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct TrainerIdRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : restarts(m_stats["Restarts"])
        , seeds(m_stats["Seeds"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Restarts");
        m_display_order.emplace_back("Seeds");
        m_display_order.emplace_back(Stat("Errors", HIDDEN_IF_ZERO));
    }
    std::atomic<uint64_t>& restarts;
    std::atomic<uint64_t>& seeds;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> TrainerIdRng_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


TrainerIdRng::TrainerIdRng()
    : HOW_TO(
        "<b>How it works:</b><br>Only for a user without a save. The program never saves, but it closes the game, "
        "and with a save the game would then go on with that save."
        "<br>1. Start a new game. Press A until the last text before you choose how you look: Munchlax is on screen "
        "and the text box has no arrow in its corner. Start this program there."
        "<br>2. It watches Munchlax blink. After about ten minutes it knows every ID No. that is coming. If the ones "
        "you want are too far away, it closes the game and begins again."
        "<br>3. At the right moment it picks your look and stops where you type your name. Type it, and answer Yes at "
        "once: Munchlax may blink again while you wait. Don't answer No, that changes your ID."
        "<br>4. See the ID No. in the summary of your starter. Is it another one? Then run SID Finder there: it says how "
        "many advances after the seeds your ID was made. The log of this program says what to do with that number."
    )
    , NUMBERS(
        false,
        "<b>ID No.s you want:</b><br>Six digits each, with a comma between them. The more there are, the sooner one comes.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "123456, 000042"
    )
    , SAME_DIGITS(
        "<b>Six times the same digit:</b><br>Such as 777777.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , STRAIGHTS(
        "<b>Six digits in a row:</b><br>Such as 123456 or 987654.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , PALINDROMES(
        "<b>The same from back to front:</b><br>Such as 123321.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , TWO_DIGITS(
        "<b>At most two different digits:</b><br>Such as 122121.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , BELOW_1000(
        "<b>Below 1000:</b><br>000000 to 000999.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , LOOK_RIGHT(
        "<b>Your look, steps to the right:</b><br>How often to press right, from the look that the game points at first.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 7     // default, min, max
    )
    , LOOK_DOWN(
        "<b>Your look, steps down:</b><br>How often to press down.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 7
    )
    , MAX_RESTARTS(
        "<b>Restarts:</b><br>Close the game and begin again at most this often. 0 = never: then it waits for the first "
        "ID No. that you want, even if that takes days.",
        LockMode::LOCK_WHILE_RUNNING,
        200, 0, 10000
    )
    , LONGEST_WAIT_MINUTES(
        "<b>Longest wait (minutes):</b><br>Begin again when the first ID No. that you want is farther away than this. "
        "0 = let the program choose what is fastest on average.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 20000
    )
    , ID_MOMENT(
        "<b>What makes the ID:</b><br>The guides don't agree. The moment to press is the same for all three, but the later "
        "ones need a longer pause between two blinks. Choose a later one if your ID is sometimes right and sometimes not.",
        {
            {IdMoment::PickLook,    "pick-look",    "Picking the look"},
            {IdMoment::ConfirmLook, "confirm-look", "Confirming the look"},
            {IdMoment::NameYes,     "name-yes",     "Yes after the name"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        IdMoment::PickLook
    )
    , ADVANCES_CORRECTION(
        "<b>ID advances correction:</b><br>How many advances later than planned the game makes your ID. After a try, the "
        "log and SID Finder tell you what to fill in.",
        LockMode::LOCK_WHILE_RUNNING,
        0, -100, 100
    )
    , AFTER_BLINK(
        "<b>Wait after the blink:</b><br>From the blink to the A that opens the looks.",
        LockMode::LOCK_WHILE_RUNNING,
        200ms, 8000ms, "600 ms"
    )
    , OPEN_LOOKS(
        "<b>Time to open the looks:</b><br>From that A until a look can be picked.",
        LockMode::LOCK_WHILE_RUNNING,
        300ms, 8000ms, "1500 ms"
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_ID("Look Picked", true, true)
    , NOTIFICATIONS({
        &NOTIFICATION_ID,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(NUMBERS);
    PA_ADD_OPTION(SAME_DIGITS);
    PA_ADD_OPTION(STRAIGHTS);
    PA_ADD_OPTION(PALINDROMES);
    PA_ADD_OPTION(TWO_DIGITS);
    PA_ADD_OPTION(BELOW_1000);
    PA_ADD_OPTION(LOOK_RIGHT);
    PA_ADD_OPTION(LOOK_DOWN);
    PA_ADD_OPTION(COLLECTION_DISPLAY);
    PA_ADD_OPTION(STATE_DISPLAY);
    PA_ADD_OPTION(TARGET_DISPLAY);
    PA_ADD_OPTION(MAX_RESTARTS);
    PA_ADD_OPTION(LONGEST_WAIT_MINUTES);
    PA_ADD_OPTION(ID_MOMENT);
    PA_ADD_OPTION(ADVANCES_CORRECTION);
    PA_ADD_OPTION(AFTER_BLINK);
    PA_ADD_OPTION(OPEN_LOOKS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


static std::string duration_to_string(double seconds){
    const double minutes = seconds / 60;
    if (minutes < 1.5){
        return tostr_fixed(seconds, 0) + " seconds";
    }
    if (minutes < 120){
        return tostr_fixed(minutes, 0) + " minutes";
    }
    return tostr_fixed(minutes / 60, 1) + " hours";
}

static double to_seconds(Milliseconds duration){
    return std::chrono::duration<double>(duration).count();
}


WantedTrainerIds TrainerIdRng::wanted_ids(Logger& logger) const{
    const std::string text = NUMBERS;
    std::optional<std::vector<uint32_t>> numbers = parse_shown_ids(text);
    if (!numbers){
        throw UserSetupError(
            logger,
            "ID No.s you want: write all six digits of each number, with a comma between them. Such as: 123456, 000042"
        );
    }
    TrainerIdWishes wishes;
    wishes.numbers = std::move(*numbers);
    wishes.same_digits = SAME_DIGITS;
    wishes.straights = STRAIGHTS;
    wishes.palindromes = PALINDROMES;
    wishes.two_digits = TWO_DIGITS;
    wishes.below_1000 = BELOW_1000;
    WantedTrainerIds wanted(wishes);
    if (wanted.count() == 0){
        throw UserSetupError(logger, "Choose at least one kind of ID No., or type the numbers that you want.");
    }
    return wanted;
}

Milliseconds TrainerIdRng::time_to_pick() const{
    const int steps = LOOK_RIGHT + LOOK_DOWN;
    return OPEN_LOOKS.get() + (LOOK_PRESS + LOOK_WAIT) * steps;
}

TrainerIdPlan TrainerIdRng::make_plan() const{
    double after_pick = PICK_LOOK_SECONDS;
    switch (ID_MOMENT.get()){
    case IdMoment::PickLook:
        break;
    case IdMoment::ConfirmLook:
        after_pick = CONFIRM_LOOK_SECONDS;
        break;
    case IdMoment::NameYes:
        after_pick = NAME_YES_SECONDS;
        break;
    }
    TrainerIdPlan plan;
    plan.advances_correction = ADVANCES_CORRECTION;
    plan.needed_seconds = to_seconds(AFTER_BLINK.get()) + to_seconds(time_to_pick()) + after_pick + MARGIN_SECONDS;
    return plan;
}


void TrainerIdRng::restart_to_text(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const ImageViewRGB32& start_text
) const{
    ConsoleHandle& console = env.console;
    go_home(console, context);
    from_home_close_and_reopen_game(
        console, context, ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
    );
    if (!openedgame_to_gamemenu(console, context, GameSettings::instance().START_GAME_WAIT0)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, "The game did not start.", console
        );
    }

    console.log("Pressing A until Rowan says the text that you started at.");
    if (press_a_until_intro_text(console, context, start_text, 6min)){
        console.log("Rowan is at that text again.", COLOR_BLUE);
        return;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Rowan did not get to the text that you started at within 6 minutes. "
        "Is there a save for this user? Then this program can't begin again by itself.",
        console
    );
}


bool TrainerIdRng::pick_look(ProControllerContext& context, Logger& logger, WallClock when) const{
    const double late = press_at(context, logger, when, [&]{
        //  Close the text.
        pbf_press_button(context, BUTTON_A, 80ms, OPEN_LOOKS.get() - 80ms);
        for (uint16_t c = 0; c < LOOK_RIGHT; c++){
            pbf_press_dpad(context, DPAD_RIGHT, LOOK_PRESS, LOOK_WAIT);
        }
        for (uint16_t c = 0; c < LOOK_DOWN; c++){
            pbf_press_dpad(context, DPAD_DOWN, LOOK_PRESS, LOOK_WAIT);
        }
        //  Pick the look. The rest is for a question or a text after it, and for when the looks
        //  were not there yet. Where the name is typed, A only adds a letter.
        pbf_press_button(context, BUTTON_A, 80ms, 0ms);
        context.wait_for_all_requests();
        const WallClock released = current_time();
        for (size_t c = 0; c < EXTRA_PRESSES; c++){
            pbf_wait(context, EXTRA_INTERVAL - 80ms);
            pbf_press_button(context, BUTTON_A, 80ms, 0ms);
        }
        context.wait_for_all_requests();
        return released;
    });
    return late >= 0;
}


TrainerIdRng::Outcome TrainerIdRng::run_attempt(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const WantedTrainerIds& wanted, const TrainerIdPlan& plan, uint64_t longest_wait,
    const ImageViewRGB32& start_text,
    TrainerIdTarget& target
){
    TrainerIdRng_Descriptor::Stats& stats = env.current_stats<TrainerIdRng_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    COLLECTION_DISPLAY.reset();
    STATE_DISPLAY.reset();
    TARGET_DISPLAY.reset();

    const EyeCaptureResult captured = record_munchlax_eye(env, context);
    if (!captured.success){
        const std::string message = "Could not record Munchlax's eye: " + captured.failure_reason;
        if (stats.restarts == 0){
            throw UserSetupError(console, message + " Start the program with Munchlax on screen.");
        }
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, message, console);
    }
    EyeBlinkWatcher watcher(
        MUNCHLAX_EYE.label, captured.eyes[0], MUNCHLAX_EYE.search_box, console.overlay(), COLOR_CYAN
    );
    std::vector<PeriodicInferenceCallback> callbacks;
    callbacks.emplace_back(watcher, 16ms);
    CancellableHolder<CancellableScope> subcontext(static_cast<CancellableScope&>(context));
    InferenceSession session(subcontext, console, callbacks);

    const MunchlaxSolution solution = watch_munchlax_for_state(env, context, subcontext, watcher, COLLECTION_DISPLAY);
    if (!solution.result.success){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, solution.result.failure_reason, console
        );
    }
    const Xorshift128State state = solution.result.state;
    stats.seeds++;
    env.update_stats();
    STATE_DISPLAY.set_state(state, solution.blinks - 1);
    console.log("Seed confirmed: " + STATE_DISPLAY.seeds() + ".", COLOR_BLUE);
    try{
        save_intro_state(intro_state_file(), {state, current_time_to_str()});
    }catch (const FileException&){
        console.log("Could not save the seeds for SID Finder. Paste them there yourself.", COLOR_RED);
    }

    //  From here on, all times are in seconds since the first picture.
    const std::vector<BlinkMatchSample> all_samples = watcher.samples();
    const WallClock origin = all_samples[0].timestamp;
    auto blink_seconds = [&](const std::vector<BlinkMatchSample>& samples){
        std::vector<double> seconds;
        for (const Blink& blink : extract_blinks(samples, solution.threshold, origin)){
            seconds.emplace_back(blink.seconds);
        }
        return seconds;
    };
    MunchlaxTracker tracker(state);
    if (!tracker.start(blink_seconds(all_samples))){
        console.log("The last blinks don't fit the seeds.", COLOR_ORANGE);
        return Outcome::Lost;
    }

    MunchlaxNudge nudge;
    while (true){
        uint64_t first_blink = tracker.last_blink() + 1;
        while (tracker.expected_seconds(first_blink) < seconds_between(origin, current_time()) + 3){
            first_blink++;
        }
        const std::optional<TrainerIdTarget> found = find_trainer_id(
            tracker.timeline(), wanted, plan, first_blink, first_blink + longest_wait
        );
        if (!found){
            const std::optional<TrainerIdTarget> farther = find_trainer_id(
                tracker.timeline(), wanted, plan, first_blink, first_blink + FARTHEST_ADVANCE
            );
            const std::string note = farther
                ? "ID No. " + shown_id_to_string(farther->id.shown()) + " is too far away: " + duration_to_string(
                    tracker.expected_seconds(farther->blink) - tracker.expected_seconds(first_blink)
                )
                : "No ID No. that you want is anywhere near";
            console.log(note + ".", COLOR_ORANGE);
            TARGET_DISPLAY.set_note(note);
            return Outcome::TooFar;
        }
        target = *found;
        console.log(
            "Aiming at ID No. " + shown_id_to_string(target.id.shown()) + " (TID " + std::to_string(target.id.tid()) +
            ", SID " + std::to_string(target.id.sid()) + "), " + std::to_string(target.advance) + " advances after the seeds, in " +
            duration_to_string(tracker.expected_seconds(target.blink) - seconds_between(origin, current_time())) +
            ". The pause between the two blinks there is " + tostr_fixed(target.gap_seconds, 1) + " seconds.",
            COLOR_BLUE
        );
        TARGET_DISPLAY.target_advance.set(tostr_u_commas((int64_t)target.advance));

        //  Follow the blinks until it is time to press.
        WallClock press_time;
        std::string shown;
        while (true){
            watcher.discard_before(current_time() - 130s);
            tracker.update(blink_seconds(watcher.samples()));
            STATE_DISPLAY.set_advances(tracker.last_blink());
            if (tracker.lost(seconds_between(origin, current_time()))){
                console.log("Munchlax no longer blinks as the seeds say.", COLOR_ORANGE);
                return Outcome::Lost;
            }

            press_time = origin + to_duration(tracker.expected_seconds(target.blink)) + AFTER_BLINK.get();
            const double left = seconds_between(current_time(), press_time);
            const std::string details =
                "ID No. " + shown_id_to_string(target.id.shown()) + ", in " + duration_to_string(std::max(left, 0.0));
            if (details != shown){
                shown = details;
                TARGET_DISPLAY.details.set(details);
            }
            if (left <= 0.3){
                break;
            }
            if (left > 30){
                nudge.run_if_due(context);
            }
            subcontext.wait_for(left > 15 ? 1000ms : 100ms);
        }

        if (!pick_look(context, console, press_time)){
            console.log("Too late for this one. Aiming at the next.", COLOR_ORANGE);
            continue;
        }
        console.log("The look is picked.", COLOR_BLUE);

        //  The text goes away as soon as the first press arrives.
        const VideoSnapshot screen = console.video().snapshot();
        if (screen && is_same_intro_text(read_intro_text(screen), start_text)){
            console.log("Rowan's text is still there, so the presses did nothing. Aiming at the next.", COLOR_ORANGE);
            continue;
        }
        return Outcome::Pressed;
    }
}


void TrainerIdRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    TrainerIdRng_Descriptor::Stats& stats = env.current_stats<TrainerIdRng_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    reset_displays(COLLECTION_DISPLAY, STATE_DISPLAY, TARGET_DISPLAY);

    const WantedTrainerIds wanted = wanted_ids(console);
    const TrainerIdPlan plan = make_plan();
    const double gap_share = munchlax_gap_share(plan.needed_seconds);
    if (gap_share <= 0){
        throw UserSetupError(
            console,
            "Munchlax never waits " + tostr_fixed(plan.needed_seconds, 1) + " seconds between two blinks. "
            "Make the wait after the blink or the time to open the looks shorter."
        );
    }

    //  How long will this take?
    const double chance = (double)wanted.count() / SHOWN_ID_COUNT * gap_share;
    const bool can_restart = MAX_RESTARTS > 0;
    uint64_t longest_wait = can_restart ? best_longest_wait(chance, SECONDS_PER_TRY) : FARTHEST_ADVANCE;
    if (LONGEST_WAIT_MINUTES > 0){
        longest_wait = (uint64_t)(LONGEST_WAIT_MINUTES * 60 / munchlax_seconds_per_advance());
    }
    console.log(
        std::to_string(wanted.count()) + " of the 1,000,000 ID No.s are wanted, and " + tostr_fixed(gap_share * 100, 0) +
        "% of the pauses between two blinks are long enough (" + tostr_fixed(plan.needed_seconds, 1) + " seconds). "
        "Munchlax blinks " + tostr_fixed(60 / munchlax_seconds_per_advance(), 1) + " times a minute."
    );
    console.log(
        can_restart
            ? "On average this takes " + duration_to_string(average_search_seconds(chance, longest_wait, SECONDS_PER_TRY)) +
                ", beginning again when the first one is more than " +
                duration_to_string((double)longest_wait * munchlax_seconds_per_advance()) + " away."
            : "On average this takes " + duration_to_string(munchlax_seconds_per_advance() / chance) +
                " without beginning again.",
        COLOR_BLUE
    );

    const VideoSnapshot start_screen = console.video().snapshot();
    const ImageRGB32 start_text = start_screen ? read_intro_text(start_screen) : ImageRGB32();
    if (!start_text){
        throw UserSetupError(
            console,
            "There is no text box on the screen. Start the program at Rowan's last text before you choose how you look."
        );
    }
    if (intro_text_has_arrow(start_screen)){
        console.log(
            "The text box has an arrow, so this is probably not Rowan's last text before the looks. "
            "Stop the program and press A until there is no arrow.",
            COLOR_RED
        );
    }

    TrainerIdTarget target;
    size_t failures = 0;
    bool restart = false;
    while (true){
        try{
            if (restart){
                stats.restarts++;
                env.update_stats();
                restart_to_text(env, context, start_text);
            }
            const Outcome outcome = run_attempt(env, context, wanted, plan, longest_wait, start_text, target);
            if (outcome == Outcome::Pressed){
                break;
            }
            if (outcome == Outcome::Lost){
                //  Munchlax may still be there, so look for the state again.
                stats.errors++;
                env.update_stats();
                restart = false;
                if (++failures >= 3){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT, "Could not follow Munchlax' blinks, three times in a row.", console
                    );
                }
                continue;
            }
            failures = 0;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            if (++failures >= 3 || stats.restarts >= MAX_RESTARTS){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
        }
        restart = true;
        if (stats.restarts >= MAX_RESTARTS){
            throw UserSetupError(
                console,
                "No ID No. that you want was near enough, after " + std::to_string(stats.restarts) + " restarts. "
                "Choose more kinds, a longer wait or more restarts."
            );
        }
    }

    //  The game stands still where the name is typed, so there is time to read this.
    const std::string id_no = shown_id_to_string(target.id.shown());
    const double left = target.gap_seconds
        - to_seconds(AFTER_BLINK.get()) - to_seconds(time_to_pick()) - to_seconds(EXTRA_INTERVAL) * (double)EXTRA_PRESSES;
    console.log(
        "Expected: ID No. " + id_no + ". Now type your name (delete the letters that are there already) and answer Yes at once" +
        (left > 0 ? ": Munchlax may blink about " + tostr_fixed(left, 0) + " seconds after the game goes on." : "."),
        COLOR_BLUE
    );
    console.log(
        "Check the ID No. in the summary of your starter. If it is another one, run SID Finder there. It should say " +
        std::to_string(target.advance) + " advances after the seeds. Fill in at ID advances correction: " +
        std::to_string(plan.advances_correction) + " + what SID Finder says - " + std::to_string(target.advance) + "."
    );
    send_program_notification(
        env, NOTIFICATION_ID, COLOR_BLUE,
        "Look picked for ID No. " + id_no,
        {
            {"ID No.", id_no},
            {"TID", std::to_string(target.id.tid())},
            {"SID", std::to_string(target.id.sid())},
            {"Advances after the seeds", std::to_string(target.advance)},
        },
        "Type your name and answer Yes at once. Then check the ID No. in the summary of your starter."
    );

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
