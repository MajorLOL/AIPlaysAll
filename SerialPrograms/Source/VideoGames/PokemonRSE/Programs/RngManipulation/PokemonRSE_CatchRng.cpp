/*  RSE Catch RNG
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
#include "PokemonRSE_CatchRng.h"
#include "PokemonRSE_RngSession.h"
#include "PokemonRSE_RngStatics.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


CatchRng_Descriptor::CatchRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:CatchRng",
        STRING_POKEMON + " RSE", "Catch RNG",
        "",
        "Throw the ball at the moment at which it holds: a legendary with an ordinary ball. "
        "Ruby, Sapphire and Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct CatchRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , throws(m_stats["Throws"])
        , caught(m_stats["Caught"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Throws");
        m_display_order.emplace_back("Caught");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& throws;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> CatchRng_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


CatchRng::CatchRng()
    : HOW_TO(
        "<b>Before you start:</b> save where one more press starts the battle: in front of the Pokémon (Latias, Latios: "
        "the stone on Southern Island), or one step below the place where the scene starts (Kyogre, Groudon, Ho-Oh). "
        "Text speed on Fast, and the ball in the bag. English game only.<br>"
        "The program throws one ball at the Pokémon at full health and resets when it breaks free, so no ball is lost. "
        "How often the ball shook tells it where the random numbers of the game are; after some throws it knows the moment at "
        "which the ball holds. It never saves: when it stops, the Pokémon is caught and you save yourself. "
        "It does not look whether the Pokémon is shiny.<br><br>"
        "<b>This is the least certain of the RNG programs:</b> in a battle the game also uses random numbers for other things, "
        "and twice as many as on the map. Expect 10 to 30 throws for a legendary with an Ultra Ball instead of more than a hundred. "
        "Experimental: tested against a drawn game, not on a console yet."
    )
    , TARGET("<b>Pokémon:</b>", static_pokemon_database(false), LockMode::LOCK_WHILE_RUNNING, "rayquaza-e")
    , BALL(
        "<b>Ball:</b>",
        {
            {Ball::POKE,    "poke",     "Poké Ball, Luxury Ball or Premier Ball"},
            {Ball::GREAT,   "great",    "Great Ball"},
            {Ball::ULTRA,   "ultra",    "Ultra Ball"},
            {Ball::NET,     "net",      "Net Ball"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Ball::ULTRA
    )
    , BALL_POSITION(
        "<b>Place of the ball:</b><br>Which ball of the ball pocket to throw, counted from the top.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 13
    )
    , MAX_TRIES(
        "<b>Most tries:</b><br>0: no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        100
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_CAUGHT("Pokémon caught", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_CAUGHT,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(BALL);
    PA_ADD_OPTION(BALL_POSITION);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(NOTIFICATIONS);
}


//  B at every text of the battle, always at the same times.
static constexpr int64_t TEXT_PERIOD_MS = 600;
//  How long the program can wait in the bag for the right moment.
static constexpr double WINDOW_MS = 30000;
//  On top of the time that the battle menu needed.
static constexpr double MENU_MARGIN_MS = 2500;


void CatchRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    CatchRng_Descriptor::Stats& stats = env.current_stats<CatchRng_Descriptor::Stats>();

    const StaticPokemon& pokemon = static_pokemon()[static_pokemon_index(TARGET.slug())];
    if (!is_in_game(pokemon, GAME.game())){
        throw UserSetupError(env.console, std::string(pokemon.display) + " is not in this game. Choose the other game or another Pokemon.");
    }
    const uint16_t seed = GAME.seed();
    const uint32_t threshold = catch_threshold(*species_facts(pokemon.species), pokemon.level, BALL);
    char percent[32];
    snprintf(percent, sizeof(percent), "%.2f%%", catch_chance(threshold) * 100);
    env.log("At any moment this ball holds in " + std::string(percent) + " of the throws.", COLOR_BLUE);

    RngSession session(env.console, context, GAME.game(), Language::English);
    session.check_start();

    //  Everything up to the bag goes by the clock, so that each try is the same up to there.
    TimedPresses start = session.start_row();
    const double battle_ms = add_static_presses(start, pokemon, session.field_ms());
    add_static_final_press(start, pokemon, battle_ms);
    const double texts_ms = static_cast<double>(start.end()) + 1000;

    //  Once by looking: when is the battle menu there?
    double menu_ms = 0;
    for (int c = 0; c < 3 && menu_ms == 0; c++){
        TimedPresses row = start;
        row.run(context, texts_ms);
        context.wait_for_all_requests();
        const WallClock from = current_time();
        stats.resets++;
        env.update_stats();
        if (session.wait_for_battle_menu(std::chrono::seconds(90))){
            menu_ms = texts_ms + static_cast<double>(std::chrono::duration_cast<Milliseconds>(current_time() - from).count()) + MENU_MARGIN_MS;
        }
    }
    if (menu_ms == 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "No battle came after the reset. Was the game saved at the right place?",
            env.console
        );
    }
    env.log("The battle menu is there " + std::to_string(static_cast<int64_t>(menu_ms)) + " ms after the reset.");

    //  FIGHT, right to BAG, right to the balls, down to the ball, and its menu with USE. In the bag the game takes one number
    //  per picture, so every number can be reached by waiting there.
    start.repeat(texts_ms, menu_ms - 1500, BUTTON_B, TEXT_PERIOD_MS);
    const double bag_ms = menu_ms + 500;
    start.press(menu_ms, DPAD_RIGHT).press(bag_ms, BUTTON_A).press(bag_ms + 2500, DPAD_RIGHT);
    double first_ms = bag_ms + 3700;
    for (int c = 1; c < BALL_POSITION; c++){
        start.press(first_ms, DPAD_DOWN);
        first_ms += 350;
    }
    start.press(first_ms, BUTTON_A);
    first_ms += 1000;

    //  Two numbers per picture from the start of the battle to the bag, and again from the bag to the ball. The presses each land
    //  a little differently, and three of them count here.
    const double battle_pictures = session.to_pictures(bag_ms - battle_ms) - pokemon.delay - 150;
    OffsetEstimator estimator({
        .guess = session.first_offset(0) + std::max(battle_pictures, 0.) + 200,
        .uncertainty = 150. + pokemon.uncertainty,
        .range = 700 + 3 * pokemon.uncertainty,
        .per_picture = 1,
        .jitter = 1.2,
        //  One throw tells little: how often a ball shook fits a third or more of all numbers. So the older ones keep counting.
        .memory = 0.98,
    });
    auto shakes_at = [&](int64_t advance){
        return ball_shakes(rng_state(seed, static_cast<uint32_t>(advance)), threshold);
    };

    int failures = 0;
    for (uint32_t tries = 1; MAX_TRIES == 0 || tries <= MAX_TRIES; tries++){
        const OffsetEstimator::Best best = estimator.best_press(
            session.to_pictures(first_ms), session.to_pictures(first_ms + WINDOW_MS),
            [&](int64_t advance){ return shakes_at(advance) == 4 ? 1. : 0.; }
        );
        const double press_ms = std::max(std::round(session.to_ms(best.picture)), first_ms);
        snprintf(percent, sizeof(percent), "%.1f%%", best.chance * 100);
        env.log(
            "Try " + std::to_string(tries) + ": the ball at " + std::to_string(static_cast<int64_t>(press_ms))
            + " ms after the reset. The chance is now " + percent + "."
        );

        TimedPresses row = start;
        row.press(press_ms, BUTTON_A);
        row.run(context);
        stats.resets++;
        env.update_stats();

        const int shakes = session.read_shakes(pokemon.species, std::chrono::seconds(25));
        BallResult result = shakes >= 0 && shakes < 4 ? BallResult::BROKE_FREE : session.finish_throw();
        if (shakes == 4 && result == BallResult::LOST){
            //  The text said that it was caught: never reset that away, also when the field is not recognized after it.
            result = BallResult::CAUGHT;
        }
        //  "Caught" in the text and the battle menu after it: one of the two was read wrong, so it teaches nothing.
        if (result == BallResult::LOST || ((shakes < 0 || shakes == 4) && result == BallResult::BROKE_FREE)){
            stats.errors++;
            env.update_stats();
            if (++failures >= 4){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "What the ball did was not read four times in a row. Is the ball at the place that was given, and the game in English?",
                    env.console
                );
            }
            continue;
        }
        failures = 0;
        stats.throws++;
        if (result == BallResult::CAUGHT){
            stats.caught++;
            env.update_stats();
            const std::string text = std::string(pokemon.display) + " is caught after " + std::to_string(tries) + " tries. Save the game yourself.";
            env.log(text, COLOR_BLUE);
            send_program_notification(
                env, NOTIFICATION_CAUGHT, COLOR_YELLOW, text, {}, "", env.console.video().snapshot(), true
            );
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        env.update_stats();

        estimator.add(session.to_pictures(press_ms), [&](int64_t advance){ return double(shakes_at(advance) == shakes); });
        env.log(
            "The most likely place holds " + std::to_string(static_cast<int>(estimator.confidence() * 100)) + "% of the chance."
        );
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }
    env.log("The most tries are used up.", COLOR_RED);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "It was not caught in the number of tries you gave.");
}



}
}
}
