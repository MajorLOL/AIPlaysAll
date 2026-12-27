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


std::string english_seed_list_message(Language language){
    switch (language){
    case Language::Spanish:
    case Language::French:
    case Language::German:
    case Language::Italian:
        break;
    default:
        return "";
    }
    const std::string name = language_data(language).name;
    return "There is no list of seeds for the " + name + " game yet, so this program uses the one that was measured on "
        "the English game. It is not known whether the " + name + " game has the same seeds. "
        "If the program keeps finding no matches although your settings are right, the seeds may be other ones. "
        "What you can do then: if you have a seed that was measured on a " + name + " game, use RNG Helper and type the "
        "delay of that seed yourself. Or hunt with a program that needs no seeds, such as Gift Reset (the starters too) "
        "or Legendary Reset.";
}

std::string nonshiny_hit_message(){
    return "The target was hit, but it is not shiny for this save. "
        "If you picked a target that is not shiny on purpose, you have it now. "
        "If you expected a shiny: the timing is right, so the Trainer ID or the Secret ID that the target was "
        "searched with is most likely not the one of this save. Compare the Trainer ID with the Trainer Card. "
        "If that is right, the Secret ID is wrong.";
}

//  As the options of "RNG Method" write them.
static std::string method_name(AdvRngMethod method){
    switch (method){
    case AdvRngMethod::Method1:
        return "Method1";
    case AdvRngMethod::Method2:
        return "Method2";
    case AdvRngMethod::Method3:
        return "Method3";
    case AdvRngMethod::Method4:
        return "Method4";
    case AdvRngMethod::Any:
        break;
    }
    return "any method";
}

std::string other_method_message(AdvRngMethod wanted, const std::vector<AdvRngMethod>& found){
    std::string methods;
    for (AdvRngMethod method : found){
        methods += (methods.empty() ? "" : " or ") + method_name(method);
    }
    return "The right frame was hit, but the game used " + methods + " there and the target is one of "
        + method_name(wanted) + ": the nature is the same, the IVs are not. "
        "If you want certain IVs, search a new target for " + methods + " and set \"RNG Method\" to it. "
        "If you expected a shiny, the method is not the reason: compare the Trainer ID with the Trainer Card. "
        "If that is right, the Secret ID is wrong.";
}

std::string egg_method_name(AdvRngMethod method){
    switch (method){
    case AdvRngMethod::Method1:
        return "Normal";
    case AdvRngMethod::Method2:
        return "Split";
    case AdvRngMethod::Method3:
        return "Alternate";
    case AdvRngMethod::Method4:
        return "Mixed";
    case AdvRngMethod::Any:
        break;
    }
    return "any method";
}

std::string other_egg_method_message(AdvRngMethod wanted, const std::vector<AdvRngMethod>& found){
    std::string methods;
    for (AdvRngMethod method : found){
        methods += (methods.empty() ? "" : " or ") + egg_method_name(method);
    }
    return "The right frame was hit, but the game made the egg with the method " + methods + " and the target is one of "
        + egg_method_name(wanted) + ": the nature is the same, the IVs are not. "
        "If you want certain IVs, pick another number of Pickup Advances, or search a new target for " + methods
        + " and set \"Egg Method\" to it. The egg is still waiting in the save, so do not save now: restart the game, "
        "load that save, and start again with \"Starting Point\" at \"Pickup Frame Calibration\". "
        "If you expected a shiny, the method is not the reason: compare the Trainer ID with the Trainer Card. "
        "If that is right, the Secret ID is wrong.";
}

std::string no_sid_left_message(uint16_t tid){
    return "None of the possible SIDs is right for Trainer ID " + std::to_string(tid) + ". "
        "Compare the Trainer ID with the Trainer Card first: with a mistyped one, every SID looks wrong. "
        "If it is right, give more SIDs, or run SID Helper again (that starts a new game, with a new Trainer ID).";
}

static std::string roamer_name(const std::string& slug){
    return slug == "raikou" ? "Raikou" : slug == "entei" ? "Entei" : slug == "suicune" ? "Suicune" : "";
}

std::string other_roamer_message(const std::string& target, const std::string& caught){
    const std::string wanted = roamer_name(target);
    const std::string roams = roamer_name(caught);
    if (wanted.empty() || roams.empty() || wanted == roams){
        return "";
    }
    return "Target is set to " + wanted + ", but " + roams + " is the one that roams in this save. "
        "The starter decides that: Entei for Bulbasaur, Suicune for Charmander, Raikou for Squirtle. "
        "Set Target to " + roams + " and start again. The Target Seed and the Advances can stay: "
        "they give each of the three the same nature and IVs.";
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
