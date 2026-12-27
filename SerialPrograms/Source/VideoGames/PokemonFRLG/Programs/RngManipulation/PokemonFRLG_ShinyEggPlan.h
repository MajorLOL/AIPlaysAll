/*  Shiny Egg Plan
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll. How Egg RNG makes the egg that waits a shiny one.
 *
 *  In FireRed and LeafGreen the PID of an egg comes in two halves (pret/pokefirered, daycare.c). The low half is
 *  made on the step that creates the egg, and it is in the save. The high half is made when the Day-Care Man hands
 *  the egg over. So the nature and the shine of an egg that waits are not decided yet: whatever its low half is,
 *  1 in 8,192 advances of the pickup makes it shiny.
 *
 *  Its low half has to be known for that. The program knows it from the advance on which the egg was made, give or
 *  take a few. Every egg that hatches from the same save has the same low half: its nature rules most of the others
 *  out. A pickup target that was hit without a shiny rules out what it was shiny for. The same goes for the SIDs, if
 *  more than one is possible.
 *
 *  Nothing here needs the console.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ShinyEggPlan_H
#define PokemonAutomation_PokemonFRLG_ShinyEggPlan_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"
#include "PokemonFRLG_RngTargetSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  An advance on which the egg that waits can have been made.
struct HeldEgg{
    uint16_t seed;
    uint64_t advances;
    //  The low half of the PID, as AdvRngEggSearcher::generate_egg() makes it.
    uint16_t pid_low;
    //  Relative likelihood. The weights need not add up to 1.
    double weight;
};

//  The advances of this seed, at most "radius" away, on which these parents get an egg. The closest ones weigh the
//  most. From low to high.
std::vector<HeldEgg> held_eggs_around(
    uint16_t held_seed, uint64_t held_advances, uint64_t radius,
    Pokemon::AdvEggCompatibility compatibility
);


//  An egg is shiny if (high ^ low ^ TID ^ SID) < 8, with the two halves of its PID. That is when high >> 3 is this.
//  "high" is the random number of the pickup.
uint16_t shiny_bucket(uint16_t pid_low, uint16_t tid, uint16_t sid);


//  What the shiny egg has to be, and which pickups the program can do.
struct ShinyEggFilters{
    //  AdvNature::Any: every nature.
    Pokemon::AdvNature nature = Pokemon::AdvNature::Any;
    //  The six IVs added up are at least this, with "method" and these parents. 0: every egg.
    int min_iv_total = 0;
    Pokemon::AdvRngMethod method = Pokemon::AdvRngMethod::Method1;
    Pokemon::AdvIVs parent_a;
    Pokemon::AdvIVs parent_b;

    uint64_t min_advances = 0;
    uint64_t max_advances = 0;
    uint64_t min_seed_time_ms = 0;
    RngTargetFilters::Parity parity = RngTargetFilters::Parity::ANY;
};

struct ShinyEggTarget{
    InitialSeedEntry seed;
    uint64_t advances;
    //  The share of what is still possible (egg and SID together) for which this pickup is shiny.
    double probability;
    //  The time that a shiny takes on average with targets like this one: one try (the title screen, the advances and
    //  about three minutes for the rest) divided by "probability".
    double ms_per_shiny;
    //  The likeliest of the eggs and SIDs that it is shiny for, and what hatches then.
    HeldEgg egg;
    uint16_t sid;
    Pokemon::AdvPokemonResult pokemon;
};


//  What an egg that hatched, and was not shiny, tells.
struct ShinyEggResult{
    //  The matches (held, pickup) of a search over eggs() and the pickup advances around the target, as far away as the
    //  calibration still finds likely. The narrower that is, the more an egg rules out. Empty if nothing fits.
    std::vector<std::pair<Pokemon::AdvRngState, Pokemon::AdvRngState>> hits;
    //  The calibration takes this pickup for the target.
    bool on_target = false;
    //  No pickup within the widest search radius fits this egg but the target itself.
    bool only_target_fits = false;
};

enum class ShinyEggStep{
    //  Try the same target again.
    SAME_TARGET,
    //  Something was ruled out or became less likely, or this target tells nothing more: ask next_target() which one to
    //  aim at now.
    LOOK_AGAIN,
    //  Everything is ruled out: the egg, the TID or the SIDs are not what they were said to be.
    NOTHING_LEFT,
};

class ShinyEggPlan{
public:
    ShinyEggPlan(std::vector<HeldEgg> eggs, uint16_t tid, std::vector<SidCandidate> sids);

    //  Those that are still possible with at least one of the SIDs left, each with what it weighs now.
    std::vector<HeldEgg> eggs() const;
    std::vector<uint16_t> sids() const;
    //  The likeliest one. Nothing if everything is ruled out.
    std::optional<HeldEgg> likeliest_egg() const;

    //  The best pickup for what is left: the lowest "ms_per_shiny". Nothing if no pickup passes the filters.
    //  Mostly this takes a few milliseconds. With filters that nothing passes it goes through every advance of every
    //  seed: about a second for a billion of them, and ten times that for a high IV total with dozens of SIDs.
    //  "cancelled" is asked before each seed. When it is true, this gives nothing.
    std::optional<ShinyEggTarget> best_target(
        const std::vector<InitialSeedEntry>& seeds, const ShinyEggFilters& filters,
        const std::function<bool()>& cancelled = nullptr
    ) const;

    //  Which one to aim at after LOOK_AGAIN. It stays with "current" as long as that one is shiny for something that is
    //  left and no other target is at least twice as good: a new target costs a few tries to calibrate.
    std::optional<ShinyEggTarget> next_target(
        const ShinyEggTarget& current,
        const std::vector<InitialSeedEntry>& seeds, const ShinyEggFilters& filters,
        const std::function<bool()>& cancelled = nullptr
    ) const;

    //  "target" is the one that the program aimed at.
    ShinyEggStep record(const ShinyEggTarget& target, const ShinyEggResult& result);

    //  "The egg that waits: 3 possibilities, the likeliest one on Held Advances 9995 (61%): male, first ability."
    std::string message(int16_t gender_threshold) const;

private:
    //  One egg together with one SID.
    struct Suspect{
        size_t egg;
        size_t sid;
        double weight;
        //  The eggs that hatched and that it does not explain: another nature, gender or ability, or IVs that no pickup
        //  around the target gives. One such egg proves nothing, since the pickup can have been further away.
        size_t misses = 0;
        //  The same less the eggs that it does explain, and never below 0.
        size_t doubt = 0;
        //  Points for the targets that were hit without a shiny and that were shiny for this one.
        size_t failed_hits = 0;
    };

    //  What each suspect weighs now. 0: ruled out, or so much less likely than the best one that it is left out.
    std::vector<double> weights() const;
    //  "pickup_s0": the state of the random number that the pickup takes, AdvRngState::s0.
    bool is_shiny(const Suspect& suspect, uint32_t pickup_s0) const;
    bool is_used(uint16_t seed, uint64_t advances) const;
    //  This pickup as a target. Nothing if it is shiny for nothing that is left, or has another nature.
    std::optional<ShinyEggTarget> make_target(
        const std::vector<double>& left, const InitialSeedEntry& seed, uint64_t advances, const ShinyEggFilters& filters
    ) const;

    const std::vector<HeldEgg> m_eggs;
    const uint16_t m_tid;
    const std::vector<SidCandidate> m_sids;
    std::vector<Suspect> m_suspects;

    //  Targets that look as if they were hit without a shiny, but another pickup would fit as well. They are not given
    //  again: hitting them once more would tell nothing new.
    std::vector<std::pair<uint16_t, uint64_t>> m_used_targets;
};


}
}
}
#endif
