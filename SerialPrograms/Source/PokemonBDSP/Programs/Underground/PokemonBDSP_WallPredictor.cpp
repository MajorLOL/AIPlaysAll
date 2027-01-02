/*  Wall Predictor
 *
 *  From: AIPlaysAll
 *
 */

#include <chrono>
#include <memory>
#include <utility>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/InferenceCallbacks/InferenceCallback.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/Inference/Rng/PokemonBDSP_EyeBlinkDetector.h"
#include "PokemonBDSP/Rng/PokemonBDSP_BlinkHold.h"
#include "PokemonBDSP/Rng/PokemonBDSP_BlinkRecovery.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngAttempt.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngDisplays.h"
#include "PokemonBDSP/Rng/PokemonBDSP_RngTools.h"
#include "PokemonBDSP_WallPredictor.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;
using namespace std::chrono_literals;


namespace{


//  The face of the player in front of a wall to the left or right. The place of the eye in it is
//  found from its blinks. Measured on a picture of xorokuro's page, in which the player looks left:
//  the eye was at 0.494, 0.490.
const ImageFloatBox FACE_BOX(0.455, 0.420, 0.095, 0.140);

//  The player, and the other character that the tunnels have by default. It can be one or two more.
const uint8_t MAX_CHARACTERS = 3;

//  How far the game can be past a known state. Hours in the tunnels.
const uint64_t MAX_ADVANCES = 1000000;

//  Each number that the player takes opens a moment of about a second to press in. xorokuro found
//  that it starts between 0.02 and 0.11 seconds after the eye shuts.
const WallDuration PRESS_AFTER_BLINK = 600ms;

//  Time to move on from watching the eye to the press.
const double LEAD_SECONDS = 3;
const size_t MAX_TICKS_TO_WAIT = 240;
//  Finding the eye, the blinks, the dig, and the way to the next wall.
const double SECONDS_BESIDES_WAIT = 180;

const size_t MAX_MOVES = 5;


BlinkRecoveryConfig blink_config(){
    BlinkRecoveryConfig ret;
    ret.slots = {0};
    //  33 blinks are 132 equations for 128 unknown bits. A state is checked against all seconds
    //  without a blink too, so a wrong one does not get through.
    ret.min_rolls_to_try = 33;
    ret.window_events = 52;
    ret.confirmation_events = 3;
    //  About 4 minutes of blinks is usual. If there is no answer by then, something else takes
    //  numbers, and more blinks don't help.
    ret.liveness_timeout = 420s;
    //  Sure enough with a single eye.
    ret.reidentify_min_eyes = 1;
    ret.reidentify_blinks = 8;
    ret.reidentify_timeout = 130s;
    return ret;
}


//  "known" is an earlier state of the game, if there is one.
BlinkRecovery find_state(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    BlinkCollectionDisplay& display,
    const Xorshift128State* known, uint8_t known_characters, bool from_scratch,
    std::vector<std::unique_ptr<EyeBlinkWatcher>>& watchers,
    std::vector<PeriodicInferenceCallback>& callbacks
){
    const std::vector<BdspEyeTemplate> face = player_eye(FACE_BOX);

    BlinkRecovery ret;
    std::vector<BdspEyeTemplate> eye = face;
    if (!watch_eyes(env, context, eye, watchers, callbacks, ret.failure_reason)){
        return ret;
    }

    BlinkRecoveryConfig config = blink_config();
    if (known != nullptr){
        env.log("Looking for the known state with a few blinks.");
        config.humanoids = known_characters;
        ret = reidentify_state_from_blinks(
            env, context, watchers, callbacks, display, config, *known, 0, MAX_ADVANCES
        );
        if (ret.success || !from_scratch){
            return ret;
        }
        env.log("The known state was not found again: " + ret.failure_reason + ".", COLOR_ORANGE);
    }
    env.log("Working out the state from about 36 blinks. This takes 5 minutes.");
    config.humanoids = 1;
    config.max_humanoids = MAX_CHARACTERS;
    return recover_state_or_find_eyes_again(env, context, face, watchers, callbacks, display, config);
}


}  //  namespace



bool WallPredictor::press_for_shards(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    BlinkCollectionDisplay& display,
    BdspGameVersion version, WallTurn turn, bool from_scratch,
    std::string& failure_reason
){
    m_press = std::nullopt;
    context.wait_for_all_requests();
    display.reset();

    //  The callbacks point to the watchers.
    std::vector<std::unique_ptr<EyeBlinkWatcher>> watchers;
    std::vector<PeriodicInferenceCallback> callbacks;
    BlinkRecovery recovery = find_state(
        env, context, display,
        m_known ? &m_known->state : nullptr, m_known ? m_known->characters : (uint8_t)1, from_scratch,
        watchers, callbacks
    );
    if (!recovery.success){
        failure_reason = recovery.failure_reason;
        return false;
    }
    log_rng_state(env.logger(), recovery);

    const uint8_t characters = recovery.clock.humanoids;
    const AdvanceClock& clock = recovery.clock;
    BlinkRecoveryConfig config = blink_config();
    config.humanoids = characters;
    RngStateDisplay state_display;

    for (size_t moves = 0;; moves++){
        m_known = Known{recovery.state, characters};
        if (moves >= MAX_MOVES){
            failure_reason = "the state keeps moving while waiting";
            return false;
        }

        const uint64_t soonest = clock.advance_at(current_time() + to_duration(LEAD_SECONDS + 1)) + 1;
        const std::optional<WallChoice> choice = choose_wall(
            recovery.state, characters, soonest, MAX_TICKS_TO_WAIT, clock.tick_seconds, SECONDS_BESIDES_WAIT,
            m_chances.get(characters, turn), version
        );
        if (!choice){
            failure_reason = "no wall of the next minutes has a Mysterious Shard";
            return false;
        }
        const WallClock about = clock.time_of_advance(choice->advance);
        env.log(
            "Pressing A in " + tostr_fixed(seconds_between(current_time(), about), 0) + " seconds, for: " +
            choice->wall.to_string() + ". Worth " + tostr_fixed(choice->expected, 1) + " small shards on average.",
            COLOR_BLUE
        );
        display.set_note("A in " + tostr_fixed(seconds_between(current_time(), about), 0) + " seconds");

        const HoldResult hold = hold_and_reanchor(
            env, context, watchers, callbacks, recovery, config, choice->advance, LEAD_SECONDS, state_display
        );
        if (hold.outcome == HoldOutcome::StateMoved){
            continue;
        }
        if (hold.outcome == HoldOutcome::ReadyUnconfirmed){
            env.log("The last blinks did not fit. The wall can be another one.", COLOR_ORANGE);
        }

        if (!wait_until_moment(context, env.logger(), clock.time_of_advance(choice->advance) + PRESS_AFTER_BLINK)){
            continue;
        }
        pbf_press_button(context, BUTTON_A, 104ms, 256ms);
        context.wait_for_all_requests();

        Xorshift128 rng(recovery.state);
        rng.advance(choice->advance);
        m_known->state = rng.state();
        m_press = Press{version, turn};
        return true;
    }
}


std::vector<KnownItem> WallPredictor::find_items(
    Logger& logger, const MiningCells& cells, const MiningTile& cursor, int announced_items
){
    //  Less sure than this, and it says nothing about the next wall.
    const double MIN_CERTAINTY_TO_LEARN = 0.95;

    if (!m_known || !m_press){
        return {};
    }
    const Press press = *m_press;
    m_press = std::nullopt;

    std::optional<WallMatch> match = recognize_wall(
        m_known->state, press.version, cells, cursor, announced_items,
        m_chances.get(m_known->characters, press.turn)
    );
    if (!match){
        logger.log("This is not one of the walls that were worked out.", COLOR_RED);
        return {};
    }
    logger.log(
        "This wall was made " + std::to_string(match->past) + " random numbers after the press, with " +
        std::to_string(m_known->characters) + " taken each second (" +
        std::to_string((int)(match->certainty * 100 + 0.5)) + "% sure). " +
        std::to_string((int)(match->agreement * 100 + 0.5)) + "% of its tiles are as worked out. In it: " +
        match->wall.to_string() + ".",
        shard_value(match->wall) > 0 ? COLOR_GREEN : COLOR_ORANGE
    );
    if (match->certainty >= MIN_CERTAINTY_TO_LEARN){
        m_chances.add(m_known->characters, press.turn, match->past);
    }
    return std::move(match->wall.items);
}


}
}
}
