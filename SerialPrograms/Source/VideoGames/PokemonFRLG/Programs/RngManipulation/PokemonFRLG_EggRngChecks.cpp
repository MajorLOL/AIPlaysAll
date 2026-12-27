/*  Egg RNG Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_EggRngChecks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


std::vector<uint64_t> nearest_egg_advances(
    uint16_t held_seed, uint64_t held_advances,
    AdvEggCompatibility compatibility, size_t count
){
    //  Even the worst parents make an egg on one advance in five.
    const uint64_t RADIUS = 500;
    std::vector<uint64_t> ret;
    AdvRngSearcher searcher(held_seed, std::max(held_advances, MIN_HELD_ADVANCES + RADIUS) - RADIUS);
    for (; searcher.state.advance <= held_advances + RADIUS; searcher.advance_state()){
        if (egg_held_at_state(searcher.state.s0, compatibility)){
            ret.emplace_back(searcher.state.advance);
        }
    }
    auto distance = [&](uint64_t advances){
        return advances < held_advances ? held_advances - advances : advances - held_advances;
    };
    std::stable_sort(ret.begin(), ret.end(), [&](uint64_t a, uint64_t b){ return distance(a) < distance(b); });
    ret.resize(std::min(ret.size(), count));
    std::sort(ret.begin(), ret.end());
    return ret;
}


//  As the options of "Parent Compatibility" write them.
static std::string day_care_man_says(AdvEggCompatibility compatibility){
    switch (compatibility){
    case AdvEggCompatibility::low:
        return "\"The two don't seem to like each other\"";
    case AdvEggCompatibility::medium:
        return "\"The two seem to get along\"";
    case AdvEggCompatibility::high:
        break;
    }
    return "\"The two seem to get along very well\"";
}

std::string no_egg_on_target_message(
    uint16_t held_seed, uint64_t held_advances,
    AdvEggCompatibility compatibility, bool egg_waits
){
    const uint32_t state = AdvRngSearcher(held_seed, held_advances).state.s0;
    if (egg_held_at_state(state, compatibility)){
        return "";
    }

    const std::string no_egg = " On Held Seed " + std::format("{:04X}", held_seed) + " with Held Advances "
        + std::to_string(held_advances) + " the game makes none for Parent Compatibility " + day_care_man_says(compatibility);
    std::string message = egg_waits
        ? "The egg that waits in the save cannot be the one of these settings." + no_egg
            + ", so no egg that hatches would match. Fill in what the held part was done with. "
        : "These settings can never give an egg." + no_egg
            + ", whatever the timing is, so every reset would be for nothing. ";

    const bool better_parents = egg_held_at_state(state, AdvEggCompatibility::high);
    if (!better_parents){
        message += "No Parent Compatibility gives an egg on this advance. ";
    }else{
        message += "With ";
        if (egg_held_at_state(state, AdvEggCompatibility::medium)){
            message += day_care_man_says(AdvEggCompatibility::medium) + " or ";
        }
        message += day_care_man_says(AdvEggCompatibility::high) + " there is an egg on this very advance: ";
        //  He only talks about the egg as long as one waits.
        message += egg_waits
            ? "choose what the Day-Care Man said of your two Pokemon before there was an egg. "
            : "ask the Day-Care Man what he says of your two Pokemon. ";
    }

    const std::vector<uint64_t> nearest = nearest_egg_advances(held_seed, held_advances, compatibility, 3);
    std::string list;
    for (size_t c = 0; c < nearest.size(); c++){
        list += (c == 0 ? "" : c + 1 < nearest.size() ? ", " : " and ") + std::to_string(nearest[c]);
    }
    message += "The nearest Held Advances that do give an egg with your Parent Compatibility are " + list
        + (egg_waits ? ". " : ", but each of them is another egg than the one you searched for. ");

    return message + "Usual causes: a typing error in the seed or the advances, " + (better_parents
        ? "a number of frames instead of advances, or the wrong Parent Compatibility."
        : "or a number of frames instead of advances.");
}


void EggMethodCounts::add(const std::vector<std::pair<AdvRngState, AdvRngState>>& hits){
    m_eggs++;
    if (!hits.empty() && std::all_of(hits.begin(), hits.end(), [&](const auto& hit){
        return hit.second.method == hits[0].second.method;
    })){
        m_counts[hits[0].second.method]++;
    }
}

std::string EggMethodCounts::message() const{
    if (m_eggs < 2 || m_counts.empty()){
        return "";
    }
    std::vector<std::pair<AdvRngMethod, size_t>> counts(m_counts.begin(), m_counts.end());
    std::stable_sort(counts.begin(), counts.end(), [](const auto& a, const auto& b){ return a.second > b.second; });
    std::string list;
    for (const auto& [method, count] : counts){
        list += (list.empty() ? "" : ", ") + egg_method_name(method) + " " + std::to_string(count);
    }
    return "Egg methods so far: " + list;
}


}
}
}
