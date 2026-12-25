/*  RNG Messages
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "PokemonFRLG_RngMessages.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


std::string nonshiny_hit_message(){
    return "The target was hit, but it is not shiny for this save. "
        "If you picked a target that is not shiny on purpose, you have it now. "
        "If you expected a shiny: the timing is right, so the Trainer ID or the Secret ID that the target was "
        "searched with is most likely not the one of this save. Compare the Trainer ID with the Trainer Card. "
        "If that is right, the Secret ID is wrong.";
}

std::string no_sid_left_message(uint16_t tid){
    return "None of the possible SIDs is right for Trainer ID " + std::to_string(tid) + ". "
        "Compare the Trainer ID with the Trainer Card first: with a mistyped one, every SID looks wrong. "
        "If it is right, give more SIDs, or run SID Helper again (that starts a new game, with a new Trainer ID).";
}

bool parent_ivs_not_set(const AdvIVs& parent_a, const AdvIVs& parent_b){
    for (const AdvIVs& ivs : {parent_a, parent_b}){
        if (ivs.hp != 31 || ivs.attack != 31 || ivs.defense != 31 || ivs.spatk != 31 || ivs.spdef != 31 || ivs.speed != 31){
            return false;
        }
    }
    return true;
}

std::string no_egg_matches_message(bool pickup_frame, bool parents_not_set){
    std::string message =
        "No egg matched 5 times in a row, although the wild Pokemon did: the seed is right, but not what the egg is "
        "compared with. Check the Parent IVs, the Egg Species and the Parent Compatibility. "
        "An In-Game Advances Calibration that is far off gives the same result.";
    if (parents_not_set){
        message += " Every Parent IV is still 31, the default: fill in the IVs of your two parents.";
    }
    if (pickup_frame){
        message +=
            " If those are right, the egg in the save may not be the one of the Held Seed and Held Advances: "
            "repeat the in-game setup and start at \"Parents Dropped Off\".";
    }
    return message;
}


}
}
}
