/*  RNG Calibration
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_RngCalibration_H
#define PokemonAutomation_PokemonFRLG_RngCalibration_H

#include <functional>
#include <string>
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_AdvRng.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_BlindNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


static const double FRLG_FRAMERATE = 59.999977; // FPS
static const double FRLG_FRAME_DURATION = 1000.0 / FRLG_FRAMERATE;

// AIPlaysAll: the RNG advances of one frame while the Teachy TV shows its static.
// Counted in the game's code (pret/pokefirered), not measured on a console with this program. Someone
// else's measurement on a Switch gave the same (niart120/Project_NyX, calibration_log.md of frlg_wild_rng):
//  312: the static, 12 x 26 tiles with a random number each (teachy_tv.c, TeachyTvBg2AnimController())
//    1: every vertical blank (main.c, VBlankIntr())
//    1: the wireless adapter (link_rfu_2.c, RfuMain1()). The main menu looks for an adapter when a
//       game is chosen (link.c, IsWirelessAdapterConnected()) and this runs every frame from then on.
// The last two are the 2 advances per frame of the rest of the game on the Switch. A GBA without a
// wireless adapter does not have the last one: that is the 313 of the older guides.
static const int TEACHY_TV_ADVANCES_PER_FRAME = 314;

struct RngCalibrations{
    double seed_offset; // frames. The options hold milliseconds: divide by FRLG_FRAME_DURATION
    double csf_offset;
    double ingame_offset;

    bool operator==(const RngCalibrations& other) const {
        return (
               seed_offset   == other.seed_offset
            && csf_offset    == other.csf_offset
            && ingame_offset == other.ingame_offset
        );
    }
};

struct RngUncertainHistory{
    std::vector<RngCalibrations> calibrations;
    std::vector<std::vector<AdvRngState>> results;
};

struct RngCalibrationHistory{
    std::vector<RngCalibrations> calibrations;
    std::vector<AdvRngState> results;
    // AIPlaysAll: every result ever added. "results" only keeps the newest ones.
    size_t total_results = 0;
};


void check_seed_validity(ConsoleHandle& console, std::string seed_string);
uint16_t parse_seed(ConsoleHandle& console, std::string seed_string);
std::vector<uint16_t> parse_seed_list(ConsoleHandle& console, std::string seed_list_string);
int16_t seed_position_in_list(uint16_t seed, std::vector<uint16_t> list);

std::string to_hex_string(const uint16_t& val);
std::string to_hex_string(const uint32_t& val);


// true if a search hit matches the target seed and advance
bool have_hit_target(uint32_t target_seed, uint64_t target_advances, const AdvRngState& hit);

// The RNG methods among the search hits on the target seed and advance. On one frame each method gives
// the same nature and shininess, but other IVs.
std::vector<AdvRngMethod> methods_on_target(
    uint32_t target_seed, uint64_t target_advances, const std::vector<AdvRngState>& hits
);

// AIPlaysAll: the game throws PIDs of a wild Pokemon away until one has the right nature (or the right letter of Unown),
// so several advances of one seed can give the very same Pokemon. Which of them was hit cannot be told then.
// When every search hit is on the target seed and gives the target itself (its species, level and PID), this returns
// only the hits on the target's own advance. In every other case it returns the hits as they are.
// It changes the state of the searcher.
std::vector<AdvRngState> only_target_hits(
    const std::vector<AdvRngState>& hits,
    AdvRngWildSearcher& searcher,
    uint32_t target_seed,
    uint64_t target_advances,
    const AdvWildPokemonResult& target,
    bool super_rod
);

// if previous resets had uncertain advances, slightly nudge the seed offset to try
// to land on a different target. Cycles through {0, +1, -1, +2, -2} frames.
void apply_seed_bump(RngCalibrations& calibrations, const RngUncertainHistory& uncertain_history);

// increment the failed-search counter when a search returned no hits, otherwise reset it.
// templated so it accepts both plain hit vectors and the egg searcher's pair vectors.
template <typename HitType>
void update_failed_searches(uint16_t& failed_searches, const std::vector<HitType>& search_hits){
    if (search_hits.size() == 0){
        failed_searches++;
    }else{
        failed_searches = 0;
    }
}

// log the species, level, PID, gender, nature, ability, and IVs of a target pokemon result
// a level of 0 is not logged
void log_target_pokemon(
    ConsoleHandle& console,
    const AdvPokemonResult& result,
    const std::string& species,
    uint8_t level,
    const std::string& egg_method = ""
);
// same as above, plus the encounter slot
void log_target_pokemon(ConsoleHandle& console, const AdvWildPokemonResult& result);

// log the three calibration offsets (seed/CSF/in-game), in frames
void log_calibrations(ConsoleHandle& console, const RngCalibrations& calibrations, bool initial = false);

RngTimings prepare_timings(
    ConsoleHandle& console,
    PokemonFRLG_RngTarget target,
    uint64_t SEED_DELAY,
    uint64_t CONTINUE_SCREEN_FRAMES,
    uint64_t INGAME_ADVANCES,
    bool USE_TEACHY_TV,
    const RngCalibrations& calibrations,
    int64_t FIXED_SEED_OFFSET,
    Language LANGUAGE = Language::None
);

// AIPlaysAll: a search that finds nothing within the Nearby Seed Radius goes on up to this many times that radius.
// Give SeedsDatabase::find_seed() the radius times this, so that SEED_VALUES has the seeds for it.
static constexpr int WIDER_SEED_SEARCH = 8;

// The seeds that are more than "inner" and at most "outer" places away from the target's own. inner = -1: from the target on.
std::vector<uint16_t> seeds_around(
    const std::vector<uint16_t>& seed_values, int16_t seed_position,
    int inner, int outer
);

// Calls search(seeds, min_advances, max_advances) with a wider and wider range until it finds something:
// first more advances, then the seeds beyond the Nearby Seed Radius.
std::vector<AdvRngState> widening_search(
    Logger& logger,
    const std::vector<uint16_t>& seed_values, int16_t seed_position, int seed_radius,
    uint64_t advances, uint64_t advances_radius,
    const std::function<std::vector<AdvRngState>(const std::vector<uint16_t>&, uint64_t, uint64_t)>& search
);

// get search hits for any of the provided seed values and advances range
std::vector<AdvRngState> get_search_results(
    ConsoleHandle& console,
    AdvRngSearcher& searcher, 
    AdvRngFilters& filters,
    const std::vector<uint16_t>& SEED_VALUES,
    int16_t SEED_POSITION,
    int SEED_RADIUS,
    uint64_t ADVANCES, 
    uint64_t advances_radius,
    int16_t gender_threshold = 126,
    uint16_t tid_xor_sid = 0
);

std::vector<AdvRngState> get_wild_search_results(
    ConsoleHandle& console,
    AdvRngWildSearcher& searcher, 
    AdvRngFilters& filters,
    const std::vector<uint16_t>& SEED_VALUES,
    int16_t SEED_POSITION,
    int SEED_RADIUS,
    uint64_t ADVANCES, 
    uint64_t advances_radius,
    int16_t gender_threshold = 126,
    bool super_rod = false,
    uint16_t tid_xor_sid = 0
);

std::vector<std::pair<AdvRngState,AdvRngState>> get_egg_search_results(
    ConsoleHandle& console,
    AdvRngEggSearcher& searcher, 
    AdvRngFilters& filters,
    const std::vector<uint16_t>& HELD_SEED_VALUES,
    const std::vector<uint16_t>& PICKUP_SEED_VALUES,
    uint64_t HELD_ADVANCES, 
    uint64_t held_advances_radius,
    uint64_t PICKUP_ADVANCES, 
    uint64_t pickup_advances_radius,
    AdvIVs& parentA,
    AdvIVs& parentB,
    AdvEggCompatibility compatibility,
    int16_t gender_threshold,
    uint16_t tid_xor_sid
);

// double-check read level against possible encounter slots for the observed species and return true if valid
// if stats from the original read are invalid, this tries all possible levels and checks whether IVs are valid,
// returning true if exactly one level produces valid IV ranges
bool validate_level(
    AdvRngFilters& filters, 
    AdvObservedPokemon& pokemon, 
    const std::vector<AdvEncounterSlot>& ENCOUNTER_SLOTS, 
    const BaseStats& BASE_STATS
);

// update IV ranges for RNG search filters with new stats/EVs after leveling up
void update_filters(
    AdvRngFilters& filters, 
    AdvObservedPokemon& pokemon, 
    const StatReads& stats, 
    const EVs& evyield, 
    const BaseStats& BASE_STATS,
    AdvRngMethod method = AdvRngMethod::Method1
);

// get the search radius across advances based on the length of the RNG calibration history
uint64_t get_advances_radius(
    ConsoleHandle& console, 
    const RngCalibrationHistory& calibration_history,
    uint64_t initial_radius
);

// get seed calibration based on average offset in the RNG calibration history
double get_seed_calibration_frames(
    const RngCalibrationHistory& history, 
    const std::vector<uint16_t>& seed_values, 
    int16_t seed_position
);

// get advances calibration based on average offset in the RNG calibration history
double get_advances_calibration(const RngCalibrationHistory& calibration_history, uint64_t advances);

// get RngCalibrations from the RNG calibration history
RngCalibrations get_calibrations(
    ConsoleHandle& console,
    const RngCalibrationHistory& history,
    const std::vector<uint16_t>& seed_values,
    int16_t seed_position,
    uint64_t advances,
    bool csf_first = false
);

// infer hit seeds/advances, update the calibration history, and return whether or not the search is finished
bool update_history(
    ConsoleHandle& console,
    RngUncertainHistory& advance_history,
    RngCalibrationHistory& calibration_history, 
    uint16_t max_history_length,
    const RngCalibrations calibrations,
    const std::vector<AdvRngState>& search_hits,
    uint32_t max_advance_possibilities = 1,
    uint32_t advance_radius = 2,
    bool force_finish = false
);

bool all_equal(const std::vector<AdvRngState>& search_hits);

bool all_indistinguishable(const std::vector<AdvRngState>& hits, AdvRngSearcher& searcher, int16_t gender_threshold);
bool all_indistinguishable(const std::vector<AdvRngState>& hits, AdvRngWildSearcher& searcher, int16_t gender_threshold, bool super_rod);
bool all_indistinguishable(
    const std::vector<std::pair<AdvRngState, AdvRngState>>& hits, 
    AdvRngEggSearcher& searcher,
    int16_t gender_threshold,
    AdvIVs& parentA_ivs, AdvIVs& parentB_ivs
);

bool same_seeds(std::vector<AdvRngState> hits);


}
}
}
#endif
