/*  Basic RNG manipulation 
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSwSh/Inference/RNG/PokemonSwSh_OrbeetleAttackAnimationDetector.h"
#include "VideoGames/PokemonSwSh/Programs/RNG/PokemonSwSh_BasicRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

Xoroshiro128PlusState find_rng_state(
    VideoStream& stream,
    ProControllerContext& context,
    bool save_screenshots,
    bool log_image_values
){
    OrbeetleAttackAnimationDetector detector(stream, context);
    uint64_t last_bits0 = 0;
    uint64_t last_bits1 = 0;

    for (size_t i = 0; i < 128; i++){
        context.wait_for_all_requests();
        std::string text = std::to_string(i + 1) + "/128";
        stream.log("RNG: Attack animation " + text);
        OrbeetleAttackAnimationDetector::Detection detection = detector.run(save_screenshots, log_image_values);
        uint64_t last_bit = 0;
        switch (detection){
        case OrbeetleAttackAnimationDetector::NO_DETECTION:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Attack animation could not be detected.",
                stream
            );
        case OrbeetleAttackAnimationDetector::SPECIAL:
            text += " : Special";
            last_bit = 1;
            break;
        case OrbeetleAttackAnimationDetector::PHYSICAL:
            text += " : Physical";
            last_bit = 0;
            break;
        }
        stream.overlay().add_log(text, COLOR_BLUE);
        pbf_wait(context, 1440ms);

        if (i < 64){
            last_bits0 += last_bit << (63 - i);
        }else{
            last_bits1 += last_bit << (63 - (i - 64));
        }
    }
    Xoroshiro128Plus rng = Xoroshiro128Plus::xoroshiro128plus_from_last_bits(std::pair(last_bits0, last_bits1));

    for (size_t j = 0; j < 128; j++){
        rng.next();
    }
    stream.log("RNG: state[0] = " + tostr_hex(rng.get_state().s0));
    stream.log("RNG: state[1] = " + tostr_hex(rng.get_state().s1));
    return rng.get_state();
}

AnimationMatch match_animations(
    const std::vector<bool>& last_bit_sequence,
    size_t start_positions,
    size_t confirmations,
    const std::function<bool()>& next_animation
){
    std::vector<bool> animations;
    size_t confirmed = 0;
    while (start_positions + animations.size() < last_bit_sequence.size()){
        animations.emplace_back(next_animation());

        size_t matches = 0;
        size_t start = 0;
        for (size_t i = 0; i < start_positions; i++){
            if (std::equal(animations.begin(), animations.end(), last_bit_sequence.begin() + i)){
                matches++;
                start = i;
            }
        }
        if (matches == 0){
            break;
        }
        if (matches == 1 && confirmed++ >= confirmations){
            return { true, start, animations.size() };
        }
    }
    return { false, 0, animations.size() };
}

Xoroshiro128PlusState refind_rng_state(
    VideoStream& stream,
    ProControllerContext& context,
    Xoroshiro128PlusState last_known_state,
    size_t min_advances,
    size_t max_advances,
    bool save_screenshots,
    bool log_image_values,
    size_t confirmations
){
    return refind_rng_state_and_animations(stream, context, last_known_state, min_advances, max_advances, save_screenshots, log_image_values, confirmations).first;
}

std::pair<Xoroshiro128PlusState, uint64_t> refind_rng_state_and_animations(
    VideoStream& stream,
    ProControllerContext& context,
    Xoroshiro128PlusState last_known_state,
    size_t min_advances,
    size_t max_advances,
    bool save_screenshots,
    bool log_image_values,
    size_t confirmations
)
{
    Xoroshiro128Plus rng(last_known_state.s0, last_known_state.s1);
    for (size_t i = 0; i < min_advances; i++){
        rng.next();
    }
    OrbeetleAttackAnimationDetector detector(stream, context);
    size_t start_positions = max_advances - min_advances + 1;
    // 128 animations are enough to tell any two states apart.
    std::vector<bool> last_bit_sequence = rng.generate_last_bit_sequence(start_positions + 128 + confirmations);

    size_t i = 0;
    AnimationMatch match = match_animations(last_bit_sequence, start_positions, confirmations, [&]{
        context.wait_for_all_requests();

        std::string text = std::to_string(++i) + "/?";
        OrbeetleAttackAnimationDetector::Detection detection = detector.run(save_screenshots, log_image_values);
        bool is_special = false;
        switch (detection){
        case OrbeetleAttackAnimationDetector::NO_DETECTION:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Attack animation could not be detected.",
                stream
            );
        case OrbeetleAttackAnimationDetector::SPECIAL:
            text += " : Special";
            is_special = true;
            break;
        case OrbeetleAttackAnimationDetector::PHYSICAL:
            text += " : Physical";
            break;
        }
        stream.overlay().add_log(text, COLOR_BLUE);
        pbf_wait(context, 1440ms);
        return is_special;
    });
    if (!match.found){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Detected sequence of attack motions does not exist in expected range.",
            stream
        );
    }

    size_t distance = match.start + match.animations;
    stream.log("RNG: needed " + std::to_string(match.animations) + " animations.");
    stream.log("RNG: new state is " + std::to_string(distance + min_advances) + " advances from last known state.");
    for (size_t advance = 0; advance < distance; advance++){
        rng.next();
    }
    stream.log("RNG: state[0] = " + tostr_hex(rng.get_state().s0));
    stream.log("RNG: state[1] = " + tostr_hex(rng.get_state().s1));

    return { rng.get_state(), match.animations };
}


void do_rng_advances(
    VideoStream& stream, ProControllerContext& context,
    Xoroshiro128Plus& rng,
    size_t advances,
    Milliseconds press_duration,
    Milliseconds release_duration
){
    Milliseconds tv = context->timing_variation();
    for (size_t i = 0; i < advances; i++){
        if ((i + 1) % 10 == 0){
            std::string text = std::to_string(i + 1) + "/" + std::to_string(advances);
            stream.log("RNG advance: " + text);
            stream.overlay().add_log("Advancing: " + text, COLOR_GREEN);
        }
        pbf_press_button(
            context,
            BUTTON_RCLICK,
            press_duration + tv,
            release_duration + tv
        );
        rng.next();
    }
    pbf_wait(context, 1000ms);
}

void advance_to_target(
    Xoroshiro128Plus& rng,
    const std::function<size_t(Xoroshiro128PlusState)>& needed_advances,
    const std::function<void(size_t advances, bool checked)>& click,
    const std::function<Xoroshiro128PlusState(Xoroshiro128PlusState before, size_t min_advances, size_t max_advances)>& read_again
){
    while (true){
        const size_t left = needed_advances(rng.get_state());
        if (left <= MAX_UNCHECKED_ADVANCES){
            click(left, false);
            for (size_t c = 0; c < left; c++){
                rng.next();
            }
            return;
        }
        const size_t advances = left - ADVANCES_LEFT_AFTER_CHECK;
        click(advances, true);
        //  Half of the clicks may be lost: a wide range costs only a few more animations.
        rng.state = read_again(rng.get_state(), advances / 2, advances + 10);
    }
}

void do_rng_advances_to_target(
    VideoStream& stream, ProControllerContext& context,
    Xoroshiro128Plus& rng,
    const std::function<size_t(Xoroshiro128PlusState)>& needed_advances,
    Milliseconds press_duration,
    Milliseconds release_duration,
    bool save_screenshots,
    bool log_values
){
    //  Players of another program with this method lost clicks at ten a second, and none at five.
    const Milliseconds SAFE_CLICK = 200ms;
    size_t clicks = 0;
    advance_to_target(
        rng, needed_advances,
        [&](size_t advances, bool checked){
            clicks = advances;
            Xoroshiro128Plus expected = rng;
            do_rng_advances(
                stream, context, expected, advances, press_duration,
                checked ? release_duration : std::max(release_duration, SAFE_CLICK - press_duration)
            );
        },
        [&](Xoroshiro128PlusState before, size_t min_advances, size_t max_advances){
            //  Let the last animation end: the detector compares with the picture before its own.
            pbf_wait(context, 2000ms);
            const std::pair<Xoroshiro128PlusState, uint64_t> found = refind_rng_state_and_animations(
                stream, context, before, min_advances, max_advances, save_screenshots, log_values
            );
            const std::pair<bool, uint64_t> distance = Xoroshiro128Plus(before).advances_to_state(found.first, max_advances + found.second);
            if (distance.first && distance.second < clicks + found.second){
                stream.log(
                    "RNG: " + std::to_string(clicks + found.second - distance.second) + " of " + std::to_string(clicks) +
                    " clicks were lost. The program goes on from where the game is. If this happens often, make the "
                    "Advance Release Duration longer.",
                    COLOR_ORANGE
                );
            }
            return found.first;
        }
    );
}

Xoroshiro128PlusState predict_state_after_menu_close(Xoroshiro128PlusState current_state, uint8_t num_npcs){
    Xoroshiro128Plus rng(current_state);

    for (size_t i = 0; i < num_npcs; i++){
        rng.nextInt(91);
    }
    rng.next();
    rng.nextInt(61);

    return rng.get_state();
}

std::vector<uint8_t> possible_npc_counts(
    Xoroshiro128PlusState state_before_menu_close,
    Xoroshiro128PlusState current_state,
    uint64_t animations,
    uint8_t max_npcs
){
    std::vector<uint8_t> counts;
    for (size_t npcs = 0; npcs <= max_npcs; npcs++){
        Xoroshiro128Plus rng(predict_state_after_menu_close(state_before_menu_close, (uint8_t)npcs));
        for (uint64_t i = 0; i < animations; i++){
            rng.next();
        }
        if (rng.state.s0 == current_state.s0 && rng.state.s1 == current_state.s1){
            counts.emplace_back((uint8_t)npcs);
        }
    }
    return counts;
}

NpcCount count_npcs(
    Logger& logger,
    Xoroshiro128Plus& rng,
    uint8_t max_npcs, size_t max_checks, size_t needed,
    const std::function<std::pair<Xoroshiro128PlusState, uint64_t>(Xoroshiro128PlusState)>& reopen_party
){
    NpcCount ret;
    std::vector<size_t> fits((size_t)max_npcs + 1, 0);
    while (ret.checks < max_checks){
        const Xoroshiro128PlusState before = rng.get_state();
        const std::pair<Xoroshiro128PlusState, uint64_t> after = reopen_party(before);
        rng.state = after.first;
        ret.checks++;

        std::string numbers;
        for (uint8_t npcs : possible_npc_counts(before, after.first, after.second, max_npcs)){
            fits[npcs]++;
            numbers += (numbers.empty() ? "" : " or ") + std::to_string(npcs);
        }
        if (numbers.empty()){
            ret.unexplained++;
            logger.log("NPC check " + std::to_string(ret.checks) + ": no number up to " + std::to_string(max_npcs) + " fits.", COLOR_RED);
            continue;
        }
        logger.log("NPC check " + std::to_string(ret.checks) + ": " + numbers);

        const auto best = std::max_element(fits.begin(), fits.end());
        if (*best >= needed && std::count(fits.begin(), fits.end(), *best) == 1){
            ret.npcs = (uint8_t)(best - fits.begin());
            break;
        }
    }
    return ret;
}


}
}
}
