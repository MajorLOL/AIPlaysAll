/*  RSE Trainer IDs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonRSE_RngCore.h"
#include "PokemonRSE_TrainerIds.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


uint16_t emerald_sid(uint16_t tid, uint32_t advance){
    return rng_output(rng_state(tid, advance));
}
std::vector<IdPair> emerald_sids(uint16_t tid, uint32_t middle, size_t count){
    std::vector<IdPair> ret;
    for (uint32_t distance = 0; ret.size() < count && distance < 100000; distance++){
        if (middle > distance){
            ret.emplace_back(IdPair{middle - distance, tid, emerald_sid(tid, middle - distance)});
        }
        if (distance > 0 && ret.size() < count){
            ret.emplace_back(IdPair{middle + distance, tid, emerald_sid(tid, middle + distance)});
        }
    }
    return ret;
}


IdPair dry_battery_ids(uint32_t advance){
    const uint32_t state = rng_state(DRY_BATTERY_SEED, advance);
    return IdPair{advance, rng_output(rng_next(state)), rng_output(state)};
}
std::vector<IdPair> dry_battery_ids_with(uint16_t tid, uint32_t first, uint32_t last, size_t max_results){
    std::vector<IdPair> ret;
    uint32_t state = rng_state(DRY_BATTERY_SEED, first);
    for (uint32_t advance = first; advance <= last && ret.size() < max_results; advance++){
        const uint32_t next = rng_next(state);
        if (rng_output(next) == tid){
            ret.emplace_back(IdPair{advance, tid, rng_output(state)});
        }
        state = next;
    }
    return ret;
}


std::vector<PokemonFRLG::PossibleSid> possible_sids(SidSource source, uint16_t tid){
    //  From the fastest introduction to two hours.
    const uint32_t FIRST = 600;
    const uint32_t LAST = 430000;
    std::vector<PokemonFRLG::PossibleSid> ret;
    switch (source){
    case SidSource::EMERALD:{
        uint32_t state = rng_state(tid, FIRST);
        for (uint32_t advance = FIRST; advance <= LAST; advance++){
            ret.emplace_back(PokemonFRLG::PossibleSid{rng_output(state), advance, 1. / advance});
            state = rng_next(state);
        }
        break;
    }
    case SidSource::DRY_BATTERY:
        for (const IdPair& ids : dry_battery_ids_with(tid, FIRST, LAST, LAST)){
            ret.emplace_back(PokemonFRLG::PossibleSid{ids.sid, ids.advance, 1. / ids.advance});
        }
        break;
    case SidSource::CLOCK:
        for (uint32_t sid = 0; sid < 65536; sid++){
            ret.emplace_back(PokemonFRLG::PossibleSid{static_cast<uint16_t>(sid), 0, 1});
        }
        break;
    }
    return ret;
}


namespace{

//  From the last press to the draw: the player gets small in 48 pictures and
//  white in 25. The reset itself takes some, too.
const double OFFSET_AT_FIRST = 60;
//  A TID turns up by chance once in 65,536: within these limits a wrong one is
//  taken for a right one once in a hundred.
const double FIRST_SEARCH = 400;
const double LATER_SEARCH = 60;
const size_t LAST_FEW = 5;
//  Two hours of waiting.
const uint32_t LONGEST_WAIT = 430000;

}   //  namespace

double DryBatteryTiming::offset() const{
    if (m_offsets.empty()){
        return OFFSET_AT_FIRST;
    }
    const size_t count = std::min(LAST_FEW, m_offsets.size());
    std::vector<double> last(m_offsets.end() - static_cast<ptrdiff_t>(count), m_offsets.end());
    std::sort(last.begin(), last.end());
    return last[count / 2];
}

bool DryBatteryTiming::add(double pictures, uint16_t tid){
    const double middle = pictures + offset();
    const double search = learned() ? LATER_SEARCH : FIRST_SEARCH;
    const uint32_t first = static_cast<uint32_t>(std::max(1.0, middle - search));
    const uint32_t last = static_cast<uint32_t>(std::max(1.0, middle + search));
    const std::vector<IdPair> found = dry_battery_ids_with(tid, first, last, 100);
    if (found.empty()){
        return false;
    }
    double best = 0;
    double distance = 1e9;
    for (const IdPair& ids : found){
        const double away = std::abs(ids.advance - middle);
        if (away < distance){
            distance = away;
            best = ids.advance - pictures;
        }
    }
    m_offsets.emplace_back(best);
    return true;
}

std::optional<DryBatteryTiming::Plan> DryBatteryTiming::next(const std::vector<uint16_t>& tids, double min_pictures) const{
    std::vector<bool> wanted(65536, false);
    for (uint16_t tid : tids){
        wanted[tid] = true;
    }
    const uint32_t first = static_cast<uint32_t>(std::max(1.0, std::ceil(min_pictures + offset())));
    uint32_t state = rng_state(DRY_BATTERY_SEED, first);
    for (uint32_t advance = first; advance < first + LONGEST_WAIT; advance++){
        const uint32_t next = rng_next(state);
        if (wanted[rng_output(next)]){
            return Plan{IdPair{advance, rng_output(next), rng_output(state)}, advance - offset()};
        }
        state = next;
    }
    return std::nullopt;
}



////////////////////////////////////////////////////////////////////////////////
//  Tests

namespace{

class Test_TrainerIds : public UnitTest{
public:
    Test_TrainerIds()
        : UnitTest("PokemonRSE::Rng - Trainer IDs")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Emerald: pairs that players published, with the number they were found at.
        const IdPair EMERALD[] = {
            {1020, 43004, 4161},
            {726, 46495, 58826},
            {1405, 27503, 61391},
            {1408, 31808, 3866},
        };
        for (const IdPair& ids : EMERALD){
            if (emerald_sid(ids.tid, ids.advance) != ids.sid){
                return "Emerald: TID " + std::to_string(ids.tid) + " has another SID at " + std::to_string(ids.advance) + ".";
            }
            const std::vector<IdPair> around = emerald_sids(ids.tid, ids.advance + 3, 9);
            size_t place = 0;
            while (place < around.size() && around[place].sid != ids.sid){
                place++;
            }
            if (around.size() != 9 || place != 5){
                return "Emerald: the SID of " + std::to_string(ids.tid) + " is in place " + std::to_string(place) + " and not 5.";
            }
        }

        //  Ruby and Sapphire with a dry battery.
        const IdPair DRY[] = {
            {4560, 18360, 1935},
            {5242, 31371, 5086},
        };
        for (const IdPair& ids : DRY){
            const IdPair made = dry_battery_ids(ids.advance);
            if (made.tid != ids.tid || made.sid != ids.sid){
                return "Dry battery: other IDs at " + std::to_string(ids.advance) + ".";
            }
            const std::vector<IdPair> found = dry_battery_ids_with(ids.tid, 3000, 8000, 10);
            if (found.empty() || found[0].advance != ids.advance || found[0].sid != ids.sid){
                return "Dry battery: the search does not find " + std::to_string(ids.tid) + ".";
            }
        }

        //  A game that adds a number of its own to the pictures, and a press that is a picture late now and then.
        for (const double hidden : {-37.0, 12.0, 60.0, 301.0}){
            DryBatteryTiming timing;
            const std::vector<uint16_t> wanted = {0, 7777, 55555, 12345, 65535};
            double pictures = 4100;
            int tries = 0;
            bool hit = false;
            for (; tries < 6 && !hit; tries++){
                if (timing.learned()){
                    const std::optional<DryBatteryTiming::Plan> plan = timing.next(wanted, 4100);
                    if (!plan){
                        return "Dry battery: no plan.";
                    }
                    pictures = plan->pictures;
                }
                const double late = tries == 1 || tries == 3 ? 1 : 0;
                const uint16_t tid = dry_battery_ids(static_cast<uint32_t>(std::lround(pictures + hidden + late))).tid;
                if (!timing.add(pictures, tid)){
                    return "Dry battery: the TID of try " + std::to_string(tries) + " was not found back.";
                }
                hit = std::find(wanted.begin(), wanted.end(), tid) != wanted.end();
            }
            if (!hit){
                return "Dry battery: no hit in six tries with an offset of " + std::to_string(hidden) + ".";
            }
        }
        {
            //  Another seed: nearly every TID is unknown.
            DryBatteryTiming timing;
            int known = 0;
            for (uint32_t c = 0; c < 100; c++){
                known += timing.add(4100, rng_output(rng_state(0x1234, 4100 + 37 * c))) ? 1 : 0;
            }
            if (known > 5){
                return "Dry battery: does not see that the seed is another one.";
            }
        }
        return true;
    }
};

}   //  namespace

void add_tests_TrainerIds(UnitTestDatabase& database){
    database.add<Test_TrainerIds>();
}



}
}
}
