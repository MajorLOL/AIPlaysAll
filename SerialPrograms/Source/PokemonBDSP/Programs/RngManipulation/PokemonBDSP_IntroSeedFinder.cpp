/*  BDSP Intro Seed Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <stdint.h>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Time.h"
#include "CommonTools/Async/InferenceSession.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/Rng/PokemonBDSP_SidSearch.h"
#include "PokemonBDSP_MunchlaxWatch.h"
#include "PokemonBDSP_IntroSeedFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
    using namespace Pokemon;


IntroSeedFinder_Descriptor::IntroSeedFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:IntroSeedFinder",
        STRING_POKEMON + " BDSP", "Intro Seed Finder",
        "Programs/PokemonBDSP/IntroSeedFinder.html",
        "Recover the RNG seed from the intro cutscene by watching Munchlax blink. The seed is shown "
        "and written to the log in the form that tools such as PokeFinder use. SID Finder can then work "
        "out your Secret ID from it.",
        PanelQualityStanding::OFFICIAL_BETA,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}


IntroSeedFinder::IntroSeedFinder()
    : GO_HOME_WHEN_DONE(false)
{
    PA_ADD_OPTION(COLLECTION_DISPLAY);
    PA_ADD_OPTION(STATE_DISPLAY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
}


void IntroSeedFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    STATE_DISPLAY.reset();
    COLLECTION_DISPLAY.reset();

    EyeCaptureResult captured = record_munchlax_eye(env, context);
    if (!captured.success){
        throw UserSetupError(env.logger(),
            "Could not record Munchlax's eye: " + captured.failure_reason
            + " Start the program with Munchlax on screen."
        );
    }
    EyeBlinkWatcher watcher(
        MUNCHLAX_EYE.label, captured.eyes[0], MUNCHLAX_EYE.search_box, env.console.overlay(), COLOR_CYAN
    );
    std::vector<PeriodicInferenceCallback> callbacks;
    callbacks.emplace_back(watcher, 16ms);

    //  Held across the whole run
    CancellableHolder<CancellableScope> subcontext(static_cast<CancellableScope&>(context));
    InferenceSession session(subcontext, env.console, callbacks);

    MunchlaxSolution solution = watch_munchlax_for_state(env, context, subcontext, watcher, COLLECTION_DISPLAY);
    if (!solution.result.success){
        throw UserSetupError(env.logger(), solution.result.failure_reason);
    }
    const PokemonBlinkSolveResult& confirmed = solution.result;
    const size_t confirmed_blinks = solution.blinks;

    uint64_t seed0 = 0;
    uint64_t seed1 = 0;
    xorshift128_state_to_seed_pair(confirmed.state, seed0, seed1);

    env.log("Seed confirmed. State: " + confirmed.state.to_string() + " (PokeFinder seeds "
        + tostr_hex_padded(16, seed0) + " " + tostr_hex_padded(16, seed1) + ").", COLOR_BLUE);
    try{
        save_intro_state(intro_state_file(), {confirmed.state, current_time_to_str()});
        env.log("For your Secret ID: play on without closing the game, and start SID Finder when "
            "your ID No. is on screen.");
    }catch (const FileException&){
        env.log("Could not save the seeds for SID Finder. Paste them there yourself.", COLOR_RED);
    }

    STATE_DISPLAY.set_state(confirmed.state, confirmed_blinks);
    COLLECTION_DISPLAY.set_progress(confirmed_blinks, confirmed_blinks);

    GO_HOME_WHEN_DONE.run_end_of_program(context);
}




}
}
}
