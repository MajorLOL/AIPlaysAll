/*  Egg RNG Checks
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <set>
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

bool egg_can_be_species(const std::string& species, uint16_t pid_low){
    //  Not the other way around: the father of a Nidoran (male) or Volbeat can be with a Ditto. Then every egg is one.
    return (species != "nidoran-f" && species != "illumise") || (pid_low & 0x8000) == 0;
}

std::string other_species_on_target_message(
    const std::string& species, uint16_t held_seed, uint64_t held_advances
){
    //  Any egg will do here: whether the parents make one is for no_egg_on_target_message().
    const std::vector<HeldEgg> eggs = held_eggs_around(held_seed, held_advances, 0, AdvEggCompatibility::high);
    if (eggs.empty() || egg_can_be_species(species, eggs[0].pid_low)){
        return "";
    }
    const bool nidoran = species == "nidoran-f";
    const std::string daughter = nidoran ? "female Nidoran" : "Illumise";
    const std::string son = nidoran ? "male Nidoran" : "Volbeat";
    return "The egg of Held Seed " + std::format("{:04X}", held_seed) + " with Held Advances "
        + std::to_string(held_advances) + " is a " + son + " and not a " + daughter
        + ". The game decides that when the parents make the egg, so it would never match. Set \"Egg Species\" to the "
        + son + ", or take other Held Advances.";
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


namespace{

uint64_t distance_between(uint64_t x, uint64_t y){
    return x > y ? x - y : y - x;
}

double offset_of(const RngCalibrations& calibrations){
    return calibrations.csf_offset + calibrations.ingame_offset;
}

//  A reset ends at most this many advances from what its timing says: two frames.
const int TIMING_SPREAD = 4;
//  Nearly always, that is. The others can be anywhere.
const double WITHIN_SPREAD = 0.9;
//  The part of the eggs that was read wrong, or that was too far away to be found.
const double LOST = 0.03;
//  A timing this far from what the options say is half as likely.
const double USUAL_DEVIATION = 40;
//  How sure a timing has to be.
const double SURE = 0.8;
//  Older ones than this many tell nothing new, and the timing can have changed since.
const size_t MAX_EGGS_FOR_TIMING = 20;

//  One way to explain the eggs, and for each of them the timings with which it does.
struct TimingSuspect{
    double weight;
    std::vector<std::vector<double>> timings;
};

//  What each timing weighs, from "first" on.
struct TimingWeights{
    int first = 0;
    std::vector<double> weights;
    double total = 0;

    //  Of this many timings from this one on.
    double sum(int from, int count) const{
        double ret = 0;
        for (int c = std::max(from - first, 0); c < std::min(from - first + count, int(weights.size())); c++){
            ret += weights[size_t(c)];
        }
        return ret;
    }
};

//  Weighs every suspect with every timing: the chance of the eggs that hatched if that was the truth.
TimingWeights weigh_timings(const std::vector<TimingSuspect>& suspects, double usual){
    const int LIMIT = 100000;
    int first = LIMIT;
    int last = -LIMIT;
    //  How often a suspect that is not the right one explains this egg.
    std::vector<double> by_chance;
    for (const TimingSuspect& suspect : suspects){
        by_chance.resize(suspect.timings.size());
        for (size_t egg = 0; egg < suspect.timings.size(); egg++){
            by_chance[egg] += double(suspect.timings[egg].size()) / double(suspects.size());
            for (double timing : suspect.timings[egg]){
                first = std::min(first, int(std::lround(timing)));
                last = std::max(last, int(std::lround(timing)));
            }
        }
    }
    if (first > last || last - first > LIMIT){
        return {};
    }

    const double FAR_AWAY = 1. / double(2 * SHINY_EGG_RADIUS + 1);
    const size_t count = size_t(last - first) + 1;
    std::vector<std::vector<double>> logs;
    double best = -INFINITY;
    for (const TimingSuspect& suspect : suspects){
        std::vector<double> log_chance(count, std::log(suspect.weight));
        for (size_t egg = 0; egg < suspect.timings.size(); egg++){
            if (by_chance[egg] <= 0){
                continue;
            }
            const std::vector<double>& timings = suspect.timings[egg];
            std::vector<double> chance(
                count, (LOST * by_chance[egg] + (1 - WITHIN_SPREAD) * double(timings.size())) * FAR_AWAY
            );
            for (double timing : timings){
                const int middle = int(std::lround(timing));
                for (int c = std::max(first, middle - TIMING_SPREAD); c <= std::min(last, middle + TIMING_SPREAD); c++){
                    chance[size_t(c - first)] += WITHIN_SPREAD / (2 * TIMING_SPREAD + 1);
                }
            }
            for (size_t c = 0; c < count; c++){
                log_chance[c] += std::log(chance[c]);
            }
        }
        for (size_t c = 0; c < count; c++){
            const double deviation = (first + double(c) - usual) / USUAL_DEVIATION;
            log_chance[c] -= std::log(1 + deviation * deviation);
            best = std::max(best, log_chance[c]);
        }
        logs.emplace_back(std::move(log_chance));
    }

    TimingWeights ret{first, std::vector<double>(count), 0};
    for (const std::vector<double>& log_chance : logs){
        for (size_t c = 0; c < count; c++){
            const double weight = std::exp(log_chance[c] - best);
            ret.weights[c] += weight;
            ret.total += weight;
        }
    }
    return ret;
}

std::optional<double> likely_timing(const TimingWeights& timings){
    //  The timings next to each other that weigh the most together.
    const int WIDTH = 2 * TIMING_SPREAD + 1;
    const int last = timings.first + int(timings.weights.size());
    int best = timings.first;
    for (int timing = timings.first; timing < last; timing++){
        if (timings.sum(timing, WIDTH) > timings.sum(best, WIDTH)){
            best = timing;
        }
    }
    const double weight = timings.sum(best, WIDTH);
    if (weight <= 0 || weight < SURE * timings.total){
        return std::nullopt;
    }
    double middle = 0;
    for (int timing = best; timing < best + WIDTH; timing++){
        middle += timing * timings.sum(timing, 1) / weight;
    }
    return middle;
}

//  The timing with which this egg was on this advance.
double timing_of(const EggSighting& egg, uint64_t advance){
    return double(advance) - double(egg.target_advances) - offset_of(egg.calibrations);
}

TimingWeights weigh_held_timings(const std::vector<EggSighting>& eggs, const RngCalibrations& initial){
    TimingSuspect suspect{1, {}};
    for (const EggSighting& egg : eggs){
        suspect.timings.emplace_back();
        for (const auto& hit : egg.hits){
            suspect.timings.back().emplace_back(timing_of(egg, hit.first.advance));
        }
    }
    return weigh_timings({suspect}, -offset_of(initial));
}

}

std::optional<uint16_t> seed_with_egg(
    const std::vector<InitialSeedEntry>& seeds, uint64_t held_advances,
    AdvEggCompatibility compatibility, uint64_t min_seed_time_ms
){
    const InitialSeedEntry* quickest = nullptr;
    for (const InitialSeedEntry& entry : seeds){
        if (entry.seed_time_ms >= min_seed_time_ms
            && (quickest == nullptr || entry.seed_time_ms < quickest->seed_time_ms)
            && egg_held_at_state(AdvRngSearcher(entry.seed, held_advances).state.s0, compatibility)
        ){
            quickest = &entry;
        }
    }
    return quickest == nullptr ? std::nullopt : std::optional<uint16_t>(quickest->seed);
}

std::string held_seed_not_found_message(std::optional<uint16_t> other_seed){
    std::string message =
        "The Held Seed is not in the seed list for this game version, language and sound setting. "
        "\"Make the egg shiny\" can use any seed of that list";
    return other_seed
        ? message + std::format(": fill in {:04X}. On these Held Advances it gives an egg.", *other_seed)
        : message + " on which these Held Advances give an egg, but there is none. Change the Held Advances a little.";
}

std::vector<AdvRngState> search_far_seeds_first(
    Logger& logger,
    const std::vector<uint16_t>& seed_values, int16_t seed_position, int seed_radius,
    uint64_t advances, uint64_t advances_radius,
    const std::function<std::vector<AdvRngState>(const std::vector<uint16_t>&, uint64_t, uint64_t)>& search
){
    int inner = -1;
    for (int factor = 1; factor <= WIDER_SEED_SEARCH; factor *= 2){
        const int outer = seed_radius * factor;
        const std::vector<uint16_t> seeds = seeds_around(seed_values, seed_position, inner, outer);
        if (!seeds.empty()){
            std::vector<AdvRngState> hits = search(
                seeds, advances - std::min(advances, advances_radius), advances + advances_radius
            );
            if (!hits.empty()){
                logger.log(
                    "Number of search hits: " + std::to_string(hits.size())
                    + (inner < 0 ? "" : ", more than " + std::to_string(inner) + " seeds from the target")
                );
                return hits;
            }
        }
        inner = outer;
    }
    return widening_search(logger, seed_values, seed_position, seed_radius, advances, advances_radius, search);
}

RngCalibrationHistory agreeing_seeds(
    const RngCalibrationHistory& wild_history, const std::vector<uint16_t>& seed_values, int16_t seed_position
){
    //  Two resets with the same timing end at most this many frames apart, nearly always.
    const double SEED_SPREAD = 3;

    //  Each reset by itself.
    std::vector<RngCalibrationHistory> resets;
    std::vector<double> offsets;
    for (size_t c = 0; c < wild_history.results.size(); c++){
        if (seed_position_in_list(wild_history.results[c].seed, seed_values) < 0){
            continue;
        }
        resets.push_back({{wild_history.calibrations[c]}, {wild_history.results[c]}, 1});
        offsets.emplace_back(get_seed_calibration_frames(resets.back(), seed_values, seed_position));
    }

    RngCalibrationHistory best;
    for (double middle : offsets){
        RngCalibrationHistory agreeing;
        for (size_t c = 0; c < resets.size(); c++){
            if (std::abs(offsets[c] - middle) <= SEED_SPREAD){
                agreeing.results.emplace_back(resets[c].results[0]);
                agreeing.calibrations.emplace_back(resets[c].calibrations[0]);
                agreeing.total_results++;
            }
        }
        if (agreeing.results.size() >= best.results.size()){
            best = std::move(agreeing);
        }
    }
    return best;
}

bool can_be_on_seed(const std::vector<AdvRngState>& wild_hits, uint16_t seed){
    return wild_hits.empty() || std::any_of(wild_hits.begin(), wild_hits.end(), [&](const AdvRngState& hit){
        return hit.seed == seed;
    });
}

std::optional<double> held_timing(const std::vector<EggSighting>& eggs, const RngCalibrations& initial){
    return likely_timing(weigh_held_timings(eggs, initial));
}

std::optional<double> pickup_timing(
    const std::vector<EggSighting>& eggs, const std::vector<HeldEgg>& held_eggs, const RngCalibrations& initial
){
    std::vector<TimingSuspect> suspects;
    for (const HeldEgg& held : held_eggs){
        TimingSuspect suspect{held.weight, {}};
        for (size_t c = eggs.size() - std::min(eggs.size(), MAX_EGGS_FOR_TIMING); c < eggs.size(); c++){
            suspect.timings.emplace_back();
            for (const auto& hit : eggs[c].hits){
                if (hit.first.seed == held.seed && hit.first.advance == held.advances){
                    suspect.timings.back().emplace_back(timing_of(eggs[c], hit.second.advance));
                }
            }
        }
        suspects.emplace_back(std::move(suspect));
    }
    return likely_timing(weigh_timings(suspects, -offset_of(initial)));
}

uint64_t expected_advances(double timing, uint64_t target_advances, const RngCalibrations& calibrations){
    return uint64_t(std::max(std::round(double(target_advances) + timing + offset_of(calibrations)), 0.));
}

RngCalibrations calibrations_of_timing(std::optional<double> timing, const RngCalibrations& initial, size_t retries){
    //  0, +1, -1, +2, -2...
    const double bump = (retries % 2 == 1 ? 1. : -1.) * double((retries + 1) / 2);
    const double offset = (timing ? -*timing : offset_of(initial)) + bump;
    //  A frame on the Continue screen is one advance and a frame in the game is two. So the odd one goes to the Continue
    //  screen, as get_calibrations() does it for the held part.
    RngCalibrations ret = initial;
    ret.csf_offset = std::fmod(initial.csf_offset + offset - offset_of(initial), 2);
    ret.ingame_offset = offset - ret.csf_offset;
    return ret;
}

RngCalibrationHistory pickups_of_timing(
    const std::vector<EggSighting>& eggs, double timing, const HeldEgg& held_egg,
    uint16_t target_seed, uint64_t target_advances
){
    static const size_t MAX_HISTORY_LENGTH = 5;

    RngCalibrationHistory ret;
    for (const EggSighting& egg : eggs){
        const uint64_t expected = expected_advances(timing, egg.target_advances, egg.calibrations);
        const AdvRngState* closest = nullptr;
        for (const auto& hit : egg.hits){
            const uint64_t distance = distance_between(hit.second.advance, expected);
            if (hit.first.seed == held_egg.seed && hit.first.advance == held_egg.advances
                && distance <= KNOWN_TIMING_RADIUS
                && (closest == nullptr || distance < distance_between(closest->advance, expected))
            ){
                closest = &hit.second;
            }
        }
        if (closest == nullptr){
            continue;
        }
        AdvRngState pickup = *closest;
        pickup.seed = target_seed;
        pickup.advance += target_advances - egg.target_advances;
        ret.results.emplace_back(pickup);
        ret.calibrations.emplace_back(egg.calibrations);
        ret.total_results++;
    }
    if (ret.results.size() > MAX_HISTORY_LENGTH){
        ret.results.erase(ret.results.begin(), ret.results.end() - MAX_HISTORY_LENGTH);
        ret.calibrations.erase(ret.calibrations.begin(), ret.calibrations.end() - MAX_HISTORY_LENGTH);
    }
    return ret;
}

std::optional<uint64_t> held_advances_to_save(
    const std::vector<EggSighting>& eggs, std::optional<double> timing,
    uint64_t target_advances, const RngCalibrations& calibrations
){
    if (timing && eggs.size() >= 2){
        return expected_advances(*timing, target_advances, calibrations);
    }
    return eggs.size() >= MAX_UNCLEAR_HELD_EGGS ? std::optional<uint64_t>(target_advances) : std::nullopt;
}

std::vector<HeldEgg> held_eggs_in_save(
    uint16_t held_seed, AdvEggCompatibility compatibility, const std::string& species,
    const std::vector<EggSighting>& eggs, const RngCalibrations& initial
){
    const EggSighting& saved = eggs.back();
    const TimingWeights timings = weigh_held_timings(eggs, initial);
    std::vector<HeldEgg> ret = held_eggs_around(held_seed, saved.target_advances, SHINY_EGG_RADIUS, compatibility);
    std::erase_if(ret, [&](const HeldEgg& egg){ return !egg_can_be_species(species, egg.pid_low); });
    for (HeldEgg& egg : ret){
        const int timing = int(std::lround(timing_of(saved, egg.advances)));
        const auto matches = std::count_if(saved.hits.begin(), saved.hits.end(), [&](const auto& hit){
            return hit.first.advance == egg.advances;
        });
        //  Never 0: it can have been read wrong, or be far from the others.
        const double unlikely = 1e-3;
        egg.weight =
            (timings.total <= 0 ? 1 : timings.sum(timing - TIMING_SPREAD, 2 * TIMING_SPREAD + 1) / timings.total + unlikely)
            * (saved.hits.empty() ? 1 : double(matches) / double(saved.hits.size()) + unlikely);
    }
    return ret;
}

std::optional<uint64_t> clear_held_advances(const std::vector<HeldEgg>& eggs){
    double total = 0;
    for (const HeldEgg& egg : eggs){
        total += egg.weight;
    }
    for (const HeldEgg& egg : eggs){
        if (egg.weight > total / 2){
            return egg.advances;
        }
    }
    return std::nullopt;
}

ShinyEggResult shiny_egg_result(const EggSighting& egg, std::optional<double> timing){
    ShinyEggResult ret;
    const uint64_t expected = timing ? expected_advances(*timing, egg.target_advances, egg.calibrations) : 0;
    if (timing){
        std::copy_if(egg.hits.begin(), egg.hits.end(), std::back_inserter(ret.hits), [&](const auto& hit){
            return distance_between(hit.second.advance, expected) <= KNOWN_TIMING_RADIUS;
        });
    }
    if (ret.hits.empty()){
        ret.hits = egg.hits;
    }
    auto on_target = [&](const auto& hit){ return hit.second.advance == egg.target_advances; };
    ret.on_target = timing && distance_between(expected, egg.target_advances) <= uint64_t(TIMING_SPREAD)
        && std::any_of(ret.hits.begin(), ret.hits.end(), on_target);
    ret.only_target_fits = !egg.hits.empty() && std::all_of(egg.hits.begin(), egg.hits.end(), on_target);
    return ret;
}

void move_seeds_to_target(
    RngCalibrationHistory& wild_history,
    const std::vector<uint16_t>& old_seeds, int16_t old_position,
    const std::vector<uint16_t>& new_seeds, int16_t new_position
){
    RngCalibrationHistory moved;
    moved.total_results = wild_history.total_results;
    for (size_t c = 0; c < wild_history.results.size(); c++){
        AdvRngState hit = wild_history.results[c];
        const int position_in_old = seed_position_in_list(hit.seed, old_seeds);
        const int position = new_position + position_in_old - old_position;
        if (position_in_old >= 0 && position >= 0 && size_t(position) < new_seeds.size()){
            hit.seed = new_seeds[size_t(position)];
            moved.results.emplace_back(hit);
            moved.calibrations.emplace_back(wild_history.calibrations[c]);
        }
    }
    wild_history = moved;
}

std::string no_shiny_egg_target_message(
    const ShinyEggFilters& filters, const std::function<bool(const ShinyEggFilters&)>& exists
){
    std::string message = "No pickup makes this egg a shiny one with these settings. ";
    if (filters.max_advances < filters.min_advances){
        return message + "The program takes the egg after at least " + std::to_string(filters.min_advances)
            + " advances, because of \"Fewest pickup advances\" or the time that it needs to get there: raise \"Most "
            "pickup advances\" above that.";
    }

    ShinyEggFilters any_nature = filters;
    any_nature.nature = AdvNature::Any;
    ShinyEggFilters any_ivs = filters;
    any_ivs.min_iv_total = 0;
    ShinyEggFilters more_advances = filters;
    more_advances.max_advances *= 4;
    std::string helps;
    auto check = [&](const ShinyEggFilters& loosened, bool changed, const std::string& what){
        if (changed && exists(loosened)){
            helps += (helps.empty() ? "" : ", or ") + what;
        }
    };
    check(any_nature, filters.nature != AdvNature::Any, "Nature on \"Any\"");
    check(any_ivs, filters.min_iv_total > 0, "a lower \"Fewest IVs in total\"");
    check(more_advances, true, "\"Most pickup advances\" up to four times as high");
    if (!helps.empty()){
        return message + "One of these is enough: " + helps + ".";
    }
    return message + "Loosen more than one of them: Nature on \"Any\", \"Fewest IVs in total\" on 0, and \"Most pickup "
        "advances\" much higher.";
}

std::string shiny_natures(const HeldEgg& egg, uint16_t tid, const std::vector<uint16_t>& sids){
    std::set<uint32_t> natures;
    for (uint16_t sid : sids){
        for (uint32_t c = 0; c < 8; c++){
            const uint32_t high = uint32_t(egg.pid_low ^ tid ^ sid) ^ c;
            natures.insert(((high << 16) | egg.pid_low) % 25);
        }
    }
    std::string ret;
    for (uint32_t nature : natures){
        ret += (ret.empty() ? "" : ", ") + nature_to_string(AdvNature(nature));
    }
    return ret;
}

std::string no_shiny_egg_left_message(){
    return "The eggs that hatched do not fit what the program was told, or one of them should have been shiny. "
        "Check the Trainer ID on the Trainer Card, the Possible SIDs, the Parent Compatibility and the Parent IVs. The "
        "Held Seed and Held Advances have to be about those on which the egg that waits was made: if you are not "
        "sure of them, take that egg, and let the program make a new one with \"Starting Point\" on \"Parents Dropped "
        "Off\". An In-Game Advances Calibration that is far off can be the reason too.";
}

std::string max_resets_without_shiny_egg_message(size_t sids_left){
    std::string message =
        "Max Resets reached before there was a shiny. The egg still waits in the save, so the program can go on with it. ";
    if (sids_left > 1){
        message += "There are still " + std::to_string(sids_left) + " possible SIDs. Each of them costs extra eggs, and "
            "without the right one among them there will never be a shiny. ";
    }
    return message + "If this took many more eggs than you expected, check the Trainer ID, the Possible SIDs, the Held "
        "Seed and the Held Advances.";
}


}
}
}
