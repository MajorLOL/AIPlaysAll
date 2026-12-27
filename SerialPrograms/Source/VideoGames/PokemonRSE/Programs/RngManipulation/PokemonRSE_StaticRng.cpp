/*  RSE Static RNG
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
#include "PokemonRSE_RngStatics.h"
#include "PokemonRSE_StaticRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


StaticRng_Descriptor::StaticRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:StaticRng",
        STRING_POKEMON + " RSE", "Static RNG",
        "",
        "Meet a legendary, or take a gift, at the moment that gives the one you want. Ruby, Sapphire and Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct StaticRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , found(m_stats["Found"])
        , not_caught(m_stats["Not Caught"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Not Caught", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& not_caught;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> StaticRng_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


StaticRng::StaticRng()
    : HOW_TO(
        "<b>Before you start:</b> at most five Pokémon in the party, the text speed on Fast, and save where one more "
        "press starts it: in front of the Pokémon (Latias, Latios: the stone on Southern Island), the Poké Ball on the "
        "table or the person who gives it, or one step below the place where the scene starts (Kyogre, Groudon, Ho-Oh). "
        "Deoxys: solve the stone up to its last step.<br>"
        "The program resets, presses at the calculated moment, catches the Pokémon and looks at its summary. "
        "From what came it learns how far off the press was, so the first tries miss. A Master Ball is best: "
        "the program never saves, so after each reset you have it back. When it stops, save yourself.<br><br>"
        "Experimental: tested against a drawn game, not on a console yet. Roaming Latias and Latios are not in the list."
    )
    , LANGUAGE("<b>Game Language:</b>", rng_languages(), LockMode::LOCK_WHILE_RUNNING, true)
    , TARGET("<b>Pokémon:</b>", static_pokemon_database(true), LockMode::LOCK_WHILE_RUNNING, "rayquaza-e")
    , BALL_POSITION(
        "<b>Place of the ball:</b><br>Which ball of the ball pocket to throw, counted from the top. Not used for a gift.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 13
    )
    , MAX_THROWS(
        "<b>Most throws:</b><br>After this many balls the program resets and tries again.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 1, 99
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
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(BALL_POSITION);
    PA_ADD_OPTION(MAX_THROWS);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void StaticRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    StaticRng_Descriptor::Stats& stats = env.current_stats<StaticRng_Descriptor::Stats>();

    const StaticPokemon& pokemon = static_pokemon()[static_pokemon_index(TARGET.slug())];
    if (!is_in_game(pokemon, GAME.game())){
        throw UserSetupError(env.console, std::string(pokemon.display) + " is not in this game. Choose the other game or another Pokemon.");
    }
    const std::string species = pokemon.species;
    const int16_t threshold = gender_threshold_of(species);
    const uint16_t seed = GAME.seed();

    RngSession session(env.console, context, GAME.game(), LANGUAGE);
    session.check_start();
    const SummaryReading last_one = session.read_saved_newest();

    TimedPresses start = session.start_row();
    const double first_ms = add_static_presses(start, pokemon, session.field_ms());

    OffsetEstimator estimator(static_offset_settings(pokemon, session.first_offset(0)));
    const uint32_t first_advance = static_cast<uint32_t>(session.to_pictures(first_ms) + estimator.offset() + 3 * pokemon.uncertainty + 40);
    RngTarget target = choose_method1_target(env.console, WANTED, seed, threshold, first_advance);

    RngJudge judge(env.console, WANTED.filters(), threshold, WANTED.advance() > 0);
    MissedTarget missed;
    int failures = 0;
    int not_caught = 0;
    int nothing_new = 0;
    for (uint32_t tries = 1; MAX_TRIES == 0 || tries <= MAX_TRIES; tries++){
        if (estimator.settled() && session.to_ms(estimator.press_for(target.advance)) < first_ms){
            //  The offset is another one than was guessed, and the first target came too early for it.
            env.log("The game cannot be there in time for this target. Looking for a later one.", COLOR_ORANGE);
            target = choose_method1_target(
                env.console, WANTED, seed, threshold,
                static_cast<uint32_t>(session.to_pictures(first_ms) + estimator.offset() + 2)
            );
            missed.reset();
        }
        const double press_ms = std::max(std::round(session.to_ms(estimator.press_for(target.advance))), first_ms);
        const double picture = session.to_pictures(press_ms);
        env.log("Try " + std::to_string(tries) + ": the last press at " + std::to_string(static_cast<int64_t>(press_ms)) + " ms after the reset.");

        TimedPresses row = start;
        add_static_final_press(row, pokemon, press_ms);
        row.run(context);
        stats.resets++;
        env.update_stats();

        bool there = pokemon.gift;
        if (!pokemon.gift && session.wait_for_battle_menu(std::chrono::seconds(90))){
            const BallResult result = session.catch_foe(BALL_POSITION, MAX_THROWS);
            if (result == BallResult::BROKE_FREE){
                stats.not_caught++;
                env.update_stats();
                if (++not_caught >= 10){
                    throw UserSetupError(
                        env.console,
                        "Ten times in a row no ball kept it. Without catching it the program learns nothing: use better balls."
                    );
                }
                continue;
            }
            there = result == BallResult::CAUGHT;
        }
        std::optional<SummaryReading> reading;
        if (there && session.open_newest_summary()){
            reading = session.read_summary();
        }
        if (!reading){
            stats.errors++;
            env.update_stats();
            if (++failures >= 4){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The new Pokemon was not reached or not read four times in a row. "
                    "Was the game saved at the right place, with a free place in the party?",
                    env.console
                );
            }
            continue;
        }
        failures = 0;
        not_caught = 0;
        if (same_pokemon(*reading, last_one)){
            env.log("The last Pokemon of the party is still the one that was there.", COLOR_RED);
            if (++nothing_new >= 2){
                throw UserSetupError(
                    env.console,
                    "Twice in a row the last Pokemon of the party was no new one. Is there a free place in the party?"
                );
            }
            continue;
        }
        nothing_new = 0;
        if (reading->level != pokemon.level){
            throw UserSetupError(
                env.console,
                "The last Pokemon of the party has level " + std::to_string(reading->level) + ", and this one comes at level "
                + std::to_string(pokemon.level) + ". Is there a free place in the party, and is it the right Pokemon?"
            );
        }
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
