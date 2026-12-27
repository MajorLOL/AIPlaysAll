/*  RSE Starter RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonRSE_RngSession.h"
#include "PokemonRSE_StarterRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


StarterRng_Descriptor::StarterRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:StarterRng",
        STRING_POKEMON + " RSE", "Starter RNG",
        "",
        "Take the starter at the moment that gives the one you want. Ruby, Sapphire and Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct StarterRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , found(m_stats["Found"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> StarterRng_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


StarterRng::StarterRng()
    : HOW_TO(
        "<b>Before you start:</b> save in front of Prof. Birch's bag, facing it, with the text speed on Fast. "
        "The program resets the game, takes the starter at the calculated moment and looks at its summary in the first "
        "battle. From what came it learns how far off the press was, so the first tries miss. "
        "It never saves: when it stops, win the battle and save yourself.<br><br>"
        "Experimental: tested against a drawn game, not on a console yet."
    )
    , LANGUAGE("<b>Game Language:</b>", rng_languages(), LockMode::LOCK_WHILE_RUNNING, true)
    , STARTER(
        "<b>Starter:</b>",
        {
            {Starter::TREECKO,  "treecko",  "Treecko"},
            {Starter::TORCHIC,  "torchic",  "Torchic"},
            {Starter::MUDKIP,   "mudkip",   "Mudkip"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Starter::TREECKO
    )
    , MAX_TRIES(
        "<b>Most tries:</b><br>0: no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        100
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_FOUND("Target found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_FOUND,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void StarterRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    StarterRng_Descriptor::Stats& stats = env.current_stats<StarterRng_Descriptor::Stats>();

    static const char* const SPECIES[] = {"treecko", "torchic", "mudkip"};
    const std::string species = SPECIES[static_cast<size_t>(STARTER.get())];
    const int16_t threshold = gender_threshold_of(species);
    const uint16_t seed = GAME.seed();

    RngSession session(env.console, context, GAME.game(), LANGUAGE);
    session.check_start();

    //  A opens the bag, left or right goes to the ball, A takes it, and "Do you choose this POKeMON?" comes with the
    //  cursor on YES. There the program waits: nothing on that screen uses the generator.
    const double field_ms = session.field_ms();
    const double choice_ms = field_ms + 6500;

    //  The starter is made right after the press.
    OffsetEstimator estimator({.guess = session.first_offset(3), .uncertainty = 20});
    const uint32_t first_advance = static_cast<uint32_t>(session.to_pictures(choice_ms) + estimator.offset() + 60);
    RngTarget target = choose_method1_target(env.console, WANTED, seed, threshold, first_advance);

    RngJudge judge(env.console, WANTED.filters(), threshold, WANTED.advance() > 0);
    MissedTarget missed;
    int failures = 0;
    for (uint32_t tries = 1; MAX_TRIES == 0 || tries <= MAX_TRIES; tries++){
        if (estimator.settled() && session.to_ms(estimator.press_for(target.advance)) < choice_ms){
            //  The offset is another one than was guessed, and the first target came too early for it.
            env.log("The game cannot be there in time for this target. Looking for a later one.", COLOR_ORANGE);
            target = choose_method1_target(
                env.console, WANTED, seed, threshold,
                static_cast<uint32_t>(session.to_pictures(choice_ms) + estimator.offset() + 2)
            );
            missed.reset();
        }
        const double press_ms = std::max(std::round(session.to_ms(estimator.press_for(target.advance))), choice_ms);
        const double picture = session.to_pictures(press_ms);
        env.log("Try " + std::to_string(tries) + ": YES at " + std::to_string(static_cast<int64_t>(press_ms)) + " ms after the reset.");

        TimedPresses row = session.start_row();
        row.press(field_ms, BUTTON_A);
        if (STARTER != Starter::TORCHIC){
            row.press(field_ms + 2500, STARTER == Starter::TREECKO ? DPAD_LEFT : DPAD_RIGHT);
        }
        row.press(field_ms + 3500, BUTTON_A);
        row.press(press_ms, BUTTON_A);
        row.run(context);
        stats.resets++;
        env.update_stats();

        std::optional<SummaryReading> reading;
        if (session.wait_for_battle_menu(std::chrono::seconds(60)) && session.open_summary_in_battle(true)){
            reading = session.read_summary();
        }
        if (!reading){
            stats.errors++;
            env.update_stats();
            if (++failures >= 4){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The summary of the starter was not reached or not read four times in a row. "
                    "Was the game saved in front of the bag, facing it?",
                    env.console
                );
            }
            continue;
        }
        failures = 0;
        if (estimator.settled()){
            missed.add(estimator.chance(picture, target.advance));
        }

        const AdvRngFilters filters = reading_to_filters(*reading, species);
        const auto pokemon_at = [&](uint32_t advance){
            return method1_pokemon(rng_state(seed, advance));
        };
        const RngJudge::Verdict verdict = judge.judge(
            estimator, picture, target.advance,
            [&](int64_t advance){
                return double(fits_reading(pokemon_at(static_cast<uint32_t>(advance)), filters, threshold));
            },
            pokemon_at, *reading
        );
        if (verdict != RngJudge::Verdict::GO_ON){
            stats.found++;
            env.update_stats();
            const std::string text = judge.message(verdict, target.pokemon);
            env.log(text, COLOR_BLUE);
            send_program_notification(
                env, NOTIFICATION_FOUND, COLOR_YELLOW, text,
                {{"Read:", describe_reading(*reading)}}, "", reading->screen, true
            );
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        if (missed.next_target(env.logger(), WANTED.advance() > 0)){
            target = choose_method1_target(env.console, WANTED, seed, threshold, target.advance + 1);
        }
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }
    env.log("The most tries are used up.", COLOR_RED);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "The target was not hit in the number of tries you gave.");
}



}
}
}
