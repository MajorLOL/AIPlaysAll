/*  SID Search
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Written from the game's code (pret/pokefirered: main.c, new_game.c, pokemon.c,
 *  wild_encounter.c), not from another tool.
 *
 */

#include <algorithm>
#include <array>
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_SidSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


namespace{

//  The 8 SIDs that a PID leaves only differ in their last 3 bits.
const size_t SID_GROUPS = 65536 / 8;

//  With more PIDs than this per group of SIDs, hundreds of groups or more would be left.
const double MAX_PIDS_PER_GROUP = 0.1;

//  The game can be interrupted (once a frame) while it makes a wild Pokemon, and that takes
//  one random number: between the PID and the IVs ("Method 2"), or between the two halves of
//  the IVs ("Method 4"). Without that it is "Method 1". How often is an estimate.
const double METHOD1_LIKELIHOOD = 0.8;
const double METHOD2_LIKELIHOOD = 0.1;
const double METHOD4_LIKELIHOOD = 0.1;

//  The interrupt can also come before the PID. Then the numbers before it don't look as they
//  should, so a PID with the wrong numbers before it is unlikely, but not impossible.
const double BROKEN_ROLL_LIKELIHOOD = 0.05;

//  The advances from the name to the SID, as SID Helper counts them: 2 a frame on the Switch.
//  SID Helper needs 2,275 with the shortest names. The last one is after an hour.
const uint64_t MIN_ADVANCES = 2000;
const uint64_t MAX_ADVANCES = 60 * 7200;

//  SID Helper only sees SIDs on an odd advance on the Switch, someone else has seen one on an
//  even advance.
const double EVEN_ADVANCE_LIKELIHOOD = 0.25;


//  The IVs as the game takes them from one random number: 3 x 5 bits, the top bit is unused.
std::vector<uint8_t> allowed_iv_numbers(const IvRange& first, const IvRange& second, const IvRange& third){
    std::vector<uint8_t> allowed(32768, 0);
    for (int a = first.low; a <= first.high; a++){
        for (int b = second.low; b <= second.high; b++){
            for (int c = third.low; c <= third.high; c++){
                allowed[size_t(a | (b << 5) | (c << 10))] = 1;
            }
        }
    }
    return allowed;
}

std::array<const IvRange*, 6> iv_ranges(const ShinyForSidSearch& shiny){
    const IvRanges& ivs = shiny.ivs;
    return {&ivs.hp, &ivs.attack, &ivs.defense, &ivs.spatk, &ivs.spdef, &ivs.speed};
}
double size(const IvRange& range){
    return range.high - range.low + 1;
}

//  A wild Pokemon: the game first rolls a nature, then PIDs until one has that nature.
//  "before" is the last random number before the PID. Returns how many of the earlier
//  numbers could have been the roll of the nature.
int count_nature_rolls(uint32_t before, uint32_t nature){
    int rolls = 0;
    while (true){
        if ((before >> 16) % 25 == nature){
            rolls++;
        }
        //  Or it was the high half of a PID that was refused. One with the right nature would
        //  not have been.
        const uint32_t low = lcrng_previous(before);
        const uint32_t pid = (before & 0xffff0000) | (low >> 16);
        if (pid % 25 == nature){
            return rolls;
        }
        before = lcrng_previous(low);
    }
}


class PidCollector{
public:
    PidCollector(const ShinyForSidSearch& shiny)
        : m_shiny(shiny)
        , m_likelihoods(SID_GROUPS, 0)
    {}

    //  "second": the random number with the second half of the PID.
    void add(uint32_t second, double likelihood){
        const uint32_t first = lcrng_previous(second);
        const uint32_t pid = m_shiny.unown
            ? (first & 0xffff0000) | (second >> 16)
            : (second & 0xffff0000) | (first >> 16);

        const uint32_t nature = uint32_t(m_shiny.nature);
        if (m_shiny.nature != AdvNature::Any && pid % 25 != nature){
            return;
        }
        if (m_shiny.ability != AdvAbility::Any && AdvAbility(pid & 1) != m_shiny.ability){
            return;
        }
        if (m_shiny.gender != AdvGender::Any &&
            gender_from_gender_value(uint8_t(pid), m_shiny.gender_threshold) != m_shiny.gender
        ){
            return;
        }

        //  An Unown is rolled until it has the letter of the place, its nature is not rolled.
        if (m_shiny.wild && !m_shiny.unown && m_shiny.nature != AdvNature::Any){
            likelihood *= std::max<double>(
                count_nature_rolls(lcrng_previous(first), nature),
                BROKEN_ROLL_LIKELIHOOD
            );
        }

        const uint16_t sid = uint16_t(pid >> 16) ^ uint16_t(pid) ^ m_shiny.tid;
        m_likelihoods[sid / 8] += likelihood;
    }

    double likelihood(size_t group) const{
        return m_likelihoods[group];
    }

private:
    const ShinyForSidSearch& m_shiny;
    std::vector<double> m_likelihoods;
};


void collect_pids(PidCollector& pids, const ShinyForSidSearch& shiny){
    const std::vector<uint8_t> first_allowed =
        allowed_iv_numbers(shiny.ivs.hp, shiny.ivs.attack, shiny.ivs.defense);
    const std::vector<uint8_t> second_allowed =
        allowed_iv_numbers(shiny.ivs.speed, shiny.ivs.spatk, shiny.ivs.spdef);

    //  "first": the random number with HP, Attack and Defense.
    auto add_methods_1_and_2 = [&](uint32_t first){
        const uint32_t before = lcrng_previous(first);
        if (shiny.wild){
            pids.add(before, METHOD1_LIKELIHOOD);
            pids.add(lcrng_previous(before), METHOD2_LIKELIHOOD);
        }else{
            pids.add(before, 1);
        }
    };
    auto add_method_4 = [&](uint32_t first){
        pids.add(lcrng_previous(first), METHOD4_LIKELIHOOD);
    };

    //  Go over every random number that has one half of the IVs right and look at the other
    //  half. Start with the half that is known best: that is the least work.
    const bool start_with_first =
        size(shiny.ivs.hp) * size(shiny.ivs.attack) * size(shiny.ivs.defense) <=
        size(shiny.ivs.speed) * size(shiny.ivs.spatk) * size(shiny.ivs.spdef);
    const std::vector<uint8_t>& known = start_with_first ? first_allowed : second_allowed;

    for (uint32_t high = 0; high < 65536; high++){
        if (!known[high & 0x7fff]){
            continue;
        }
        for (uint32_t low = 0; low < 65536; low++){
            const uint32_t state = (high << 16) | low;
            if (start_with_first){
                const uint32_t next = lcrng_next(state);
                if (second_allowed[(next >> 16) & 0x7fff]){
                    add_methods_1_and_2(state);
                }
                if (shiny.wild && second_allowed[(lcrng_next(next) >> 16) & 0x7fff]){
                    add_method_4(state);
                }
            }else{
                const uint32_t previous = lcrng_previous(state);
                if (first_allowed[(previous >> 16) & 0x7fff]){
                    add_methods_1_and_2(previous);
                }
                if (shiny.wild){
                    const uint32_t earlier = lcrng_previous(previous);
                    if (first_allowed[(earlier >> 16) & 0x7fff]){
                        add_method_4(earlier);
                    }
                }
            }
        }
    }
}

//  How many PIDs of this shiny an average group of SIDs has.
double pids_per_group(const ShinyForSidSearch& shiny){
    double pids = 4294967296. / double(SID_GROUPS);
    for (const IvRange* range : iv_ranges(shiny)){
        pids *= size(*range) / 32;
    }
    if (shiny.nature != AdvNature::Any){
        pids /= 25;
    }
    if (shiny.ability != AdvAbility::Any){
        pids /= 2;
    }
    if (shiny.gender != AdvGender::Any){
        int values = 0;
        for (int value = 0; value < 256; value++){
            values += gender_from_gender_value(uint8_t(value), shiny.gender_threshold) == shiny.gender;
        }
        pids *= values / 256.;
    }
    return pids;
}


//  How likely each group of SIDs is from the TID alone, and the likeliest SID in it.
struct SidGroup{
    double likelihood = 0;
    double best_likelihood = 0;
    uint16_t sid = 0;
    uint64_t advances = 0;
};
void add_sid(std::vector<SidGroup>& groups, uint16_t sid, uint64_t advances, double likelihood){
    SidGroup& group = groups[sid / 8];
    group.likelihood += likelihood;
    if (likelihood > group.best_likelihood){
        group.best_likelihood = likelihood;
        group.sid = sid;
        group.advances = advances;
    }
}
std::vector<SidGroup> sids_from_tid(uint16_t tid){
    std::vector<SidGroup> groups(SID_GROUPS);
    uint32_t state = tid;
    for (uint64_t advances = 0; advances <= MAX_ADVANCES; advances++){
        state = lcrng_next(state);
        if (advances < MIN_ADVANCES){
            continue;
        }
        //  Taking twice as long is half as likely: most people are done in a minute or two,
        //  but nobody knows who put the console away for a while.
        double likelihood = 1 / double(advances);
        if (advances % 2 == 0){
            likelihood *= EVEN_ADVANCE_LIKELIHOOD;
        }
        add_sid(groups, uint16_t(state >> 16), advances, likelihood);
    }
    return groups;
}

SidSearchResult search_groups(
    const ShinyForSidSearch& shiny, const std::vector<SidGroup>& groups, const std::set<uint16_t>& only
){
    SidSearchResult result;
    for (const IvRange* range : iv_ranges(shiny)){
        if (range->low < 0 || range->low > range->high || range->high > 31){
            //  No IV gives these stats, so no SID does.
            result.enough_known = true;
            return result;
        }
    }
    if (pids_per_group(shiny) > MAX_PIDS_PER_GROUP){
        return result;
    }
    result.enough_known = true;

    std::vector<uint8_t> allowed(SID_GROUPS, only.empty());
    for (uint16_t sid : only){
        allowed[sid / 8] = 1;
    }

    PidCollector pids(shiny);
    collect_pids(pids, shiny);

    double total = 0;
    for (size_t c = 0; c < SID_GROUPS; c++){
        const double likelihood = allowed[c] ? pids.likelihood(c) * groups[c].likelihood : 0;
        if (likelihood > 0){
            total += likelihood;
            result.sids.push_back({groups[c].sid, groups[c].advances, likelihood});
        }
    }
    for (PossibleSid& sid : result.sids){
        sid.share /= total;
    }
    std::sort(
        result.sids.begin(), result.sids.end(),
        [](const PossibleSid& a, const PossibleSid& b){
            return a.share != b.share ? a.share > b.share : a.advances < b.advances;
        }
    );
    return result;
}

}


SidSearchResult search_sids(const ShinyForSidSearch& shiny, const std::set<uint16_t>& only){
    return search_groups(shiny, sids_from_tid(shiny.tid), only);
}

SidSearchResult search_sids(
    const ShinyForSidSearch& shiny, const std::vector<PossibleSid>& possible, const std::set<uint16_t>& only
){
    std::vector<SidGroup> groups(SID_GROUPS);
    for (const PossibleSid& sid : possible){
        add_sid(groups, sid.sid, sid.advances, sid.share);
    }
    return search_groups(shiny, groups, only);
}

IvRanges ivs_from_stats(
    const BaseStats& base_stats, AdvNature nature,
    const std::vector<StatsOnLevel>& levels
){
    std::vector<IvRanges> ranges;
    for (const StatsOnLevel& item : levels){
        ranges.emplace_back(calc_iv_ranges(
            base_stats, item.level, EVs(), item.stats, nature_to_adjustment(nature)
        ));
    }

    IvRanges ret;
    for (IvRange IvRanges::* stat : {
        &IvRanges::hp, &IvRanges::attack, &IvRanges::defense,
        &IvRanges::spatk, &IvRanges::spdef, &IvRanges::speed,
    }){
        size_t most = 1;
        for (int8_t iv = 0; iv < 32; iv++){
            const size_t fits = size_t(std::count_if(ranges.begin(), ranges.end(), [&](const IvRanges& item){
                return (item.*stat).low >= 0 && (item.*stat).low <= iv && iv <= (item.*stat).high;
            }));
            if (fits > most || (fits == most && (ret.*stat).low < 0)){
                most = fits;
                ret.*stat = {iv, iv};
            }else if (fits == most){
                (ret.*stat).high = iv;
            }
        }
    }
    return ret;
}

bool same_for_shinies(uint16_t sid0, uint16_t sid1){
    return sid0 / 8 == sid1 / 8;
}


bool is_first_experience_of_level(uint8_t level, uint32_t experience){
    const int64_t n = level;
    const int64_t cube = n * n * n;
    if (n < 2){
        return experience == 0;
    }

    //  The growth rates of the game (experience_tables.h), rounded down where the game does.
    const int64_t erratic =
        n <= 50 ? (100 - n) * cube / 50 :
        n <= 68 ? (150 - n) * cube / 100 :
        n <= 98 ? (1911 - 10 * n) / 3 * cube / 500 :
                  (160 - n) * cube / 100;
    const int64_t fluctuating =
        n <= 15 ? ((n + 1) / 3 + 24) * cube / 50 :
        n <= 36 ? (n + 14) * cube / 50 :
                  (n / 2 + 32) * cube / 50;
    for (int64_t start : {
        cube,                                                   //  Medium fast
        5 * cube / 4,                                           //  Slow
        4 * cube / 5,                                           //  Fast
        6 * cube / 5 - 15 * n * n + 100 * n - 140,              //  Medium slow
        erratic,
        fluctuating,
    }){
        if (start == int64_t(experience)){
            return true;
        }
    }
    return false;
}



}
}
}
