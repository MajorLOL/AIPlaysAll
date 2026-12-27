/*  BDSP Trainer ID Search
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include "PokemonBDSP_BlinkModel.h"
#include "PokemonBDSP_TrainerIdSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//
//  What is wanted.
//

//  The first digit first.
static std::array<int, 6> digits_of(uint32_t shown_id){
    std::array<int, 6> digits{};
    for (size_t c = digits.size(); c-- > 0;){
        digits[c] = (int)(shown_id % 10);
        shown_id /= 10;
    }
    return digits;
}

bool is_same_digits(uint32_t shown_id){
    return shown_id % 111111 == 0 && shown_id < SHOWN_ID_COUNT;
}
bool is_straight(uint32_t shown_id){
    const std::array<int, 6> digits = digits_of(shown_id);
    const int step = digits[1] - digits[0];
    if (step != 1 && step != -1){
        return false;
    }
    for (size_t c = 1; c < digits.size(); c++){
        if (digits[c] - digits[c - 1] != step){
            return false;
        }
    }
    return true;
}
bool is_palindrome(uint32_t shown_id){
    const std::array<int, 6> digits = digits_of(shown_id);
    return digits[0] == digits[5] && digits[1] == digits[4] && digits[2] == digits[3];
}
bool is_two_digits(uint32_t shown_id){
    const std::array<int, 6> digits = digits_of(shown_id);
    int other = -1;
    for (int digit : digits){
        if (digit == digits[0] || digit == other){
            continue;
        }
        if (other >= 0){
            return false;
        }
        other = digit;
    }
    return true;
}

std::optional<std::vector<uint32_t>> parse_shown_ids(const std::string& text){
    std::vector<uint32_t> ids;
    size_t digits = 0;
    uint32_t id = 0;
    for (size_t c = 0; c <= text.size(); c++){
        const char ch = c < text.size() ? text[c] : ',';
        if ('0' <= ch && ch <= '9'){
            digits++;
            if (digits > 6){
                return std::nullopt;
            }
            id = id * 10 + (uint32_t)(ch - '0');
            continue;
        }
        if (('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z')){
            return std::nullopt;
        }
        if (digits == 0){
            continue;
        }
        if (digits != 6){
            return std::nullopt;
        }
        ids.emplace_back(id);
        digits = 0;
        id = 0;
    }
    return ids;
}

WantedTrainerIds::WantedTrainerIds(const TrainerIdWishes& wishes)
    : m_wanted(SHOWN_ID_COUNT)
{
    for (uint32_t number : wishes.numbers){
        if (number < SHOWN_ID_COUNT){
            m_wanted[number] = true;
        }
    }
    for (uint32_t id = 0; id < SHOWN_ID_COUNT; id++){
        if ((wishes.same_digits && is_same_digits(id))
            || (wishes.straights && is_straight(id))
            || (wishes.palindromes && is_palindrome(id))
            || (wishes.two_digits && is_two_digits(id))
            || (wishes.below_1000 && id < 1000)
        ){
            m_wanted[id] = true;
        }
    }
    m_count = (size_t)std::count(m_wanted.begin(), m_wanted.end(), true);
}


//
//  When the blinks come.
//

MunchlaxTimeline::MunchlaxTimeline(const Xorshift128State& state)
    : m_rng(state)
{}

void MunchlaxTimeline::extend(uint64_t blink){
    while (m_numbers.size() <= blink){
        m_seconds.emplace_back(
            m_numbers.empty() ? 0 : m_seconds.back() + bdsp_pokemon_blink_interval(m_numbers.back())
        );
        m_numbers.emplace_back(m_rng.next());
    }
}
double MunchlaxTimeline::seconds_at(uint64_t blink){
    extend(blink);
    return m_seconds[blink];
}
double MunchlaxTimeline::gap_after(uint64_t blink){
    extend(blink);
    return bdsp_pokemon_blink_interval(m_numbers[blink]);
}
BdspTrainerId MunchlaxTimeline::id_at(uint64_t advance){
    extend(advance);
    return BdspTrainerId{bdsp_gen_transform(m_numbers[advance])};
}


//  How many blinks before the last one to compare with, and how many of them have to fit.
const uint64_t COMPARED_BLINKS = 8;
const uint64_t FITTING_BLINKS = 5;
//  A time can be this far off, and a little more for each blink in between.
const double BLINK_TOLERANCE_SECONDS = 0.10;
const double DRIFT_SECONDS = 0.02;
//  Not seeing this many blinks in a row is not bad luck.
const uint64_t LOST_AFTER_BLINKS = 5;

MunchlaxTracker::MunchlaxTracker(const Xorshift128State& state)
    : m_timeline(state)
{}

bool MunchlaxTracker::match(const std::vector<double>& blinks, uint64_t expected, uint64_t reach){
    if (blinks.empty()){
        return false;
    }
    const double last = blinks.back();
    uint64_t best = 0;
    uint64_t best_fitting = 0;
    bool tied = false;

    //  Try every number that the last blink can have, and see whether the ones before it are
    //  where they should be then.
    for (uint64_t blink = expected > reach ? expected - reach : 0; blink <= expected + reach; blink++){
        const double at_blink = m_timeline.seconds_at(blink);
        uint64_t fitting = 0;
        for (uint64_t c = 1; c <= COMPARED_BLINKS && c <= blink; c++){
            const double earlier = last - (at_blink - m_timeline.seconds_at(blink - c));
            const double tolerance = BLINK_TOLERANCE_SECONDS + DRIFT_SECONDS * (double)c;
            const auto found_it = std::lower_bound(blinks.begin(), blinks.end(), earlier - tolerance);
            if (found_it != blinks.end() && *found_it <= earlier + tolerance){
                fitting++;
            }
        }
        if (fitting > best_fitting){
            best = blink;
            best_fitting = fitting;
            tied = false;
        }else if (fitting == best_fitting){
            tied = true;
        }
    }
    if (best_fitting < FITTING_BLINKS || tied){
        return false;
    }
    m_last_blink = best;
    m_last_seconds = last;
    return true;
}

bool MunchlaxTracker::start(const std::vector<double>& blinks){
    //  The state is right even when a few of the last blinks were missed or read wrong, so
    //  counting them is not enough. The very last one can be no blink at all.
    std::vector<double> until(blinks);
    for (size_t c = 0; c < 4 && !until.empty(); c++){
        if (match(until, until.size() - 1, 8)){
            return true;
        }
        until.pop_back();
    }
    return false;
}

bool MunchlaxTracker::update(const std::vector<double>& blinks){
    if (blinks.empty() || blinks.back() < m_last_seconds - BLINK_TOLERANCE_SECONDS){
        return false;
    }
    //  The blink that is due nearest to that time.
    uint64_t expected = m_last_blink;
    while (std::abs(expected_seconds(expected + 1) - blinks.back()) < std::abs(expected_seconds(expected) - blinks.back())){
        expected++;
    }
    return match(blinks, expected, 1);
}

double MunchlaxTracker::expected_seconds(uint64_t blink){
    return m_last_seconds + (m_timeline.seconds_at(blink) - m_timeline.seconds_at(m_last_blink));
}

bool MunchlaxTracker::lost(double now){
    return now > expected_seconds(m_last_blink + LOST_AFTER_BLINKS) + 1;
}


//
//  The plan.
//

std::optional<TrainerIdTarget> find_trainer_id(
    MunchlaxTimeline& timeline,
    const WantedTrainerIds& wanted, const TrainerIdPlan& plan,
    uint64_t first_blink, uint64_t last_blink
){
    for (uint64_t blink = first_blink; blink <= last_blink; blink++){
        //  Without a correction, the ID takes the number after the one of the blink.
        const int64_t advance = (int64_t)blink + 1 + plan.advances_correction;
        if (advance < 0){
            continue;
        }
        const BdspTrainerId id = timeline.id_at((uint64_t)advance);
        //  The game takes the next number when it gets a zero.
        if (id.full == 0 || !wanted.wants(id.shown())){
            continue;
        }
        const double gap = timeline.gap_after(blink);
        if (gap < plan.needed_seconds){
            continue;
        }
        return TrainerIdTarget{blink, (uint64_t)advance, id, gap};
    }
    return std::nullopt;
}

int64_t next_advances_correction(
    int64_t correction, uint64_t aimed_advance, int64_t actual_advance
){
    return correction + (actual_advance - (int64_t)aimed_advance);
}


//
//  How long it takes.
//

double munchlax_seconds_per_advance(){
    return (BDSP_POKEMON_BLINK_MIN_SECONDS + BDSP_POKEMON_BLINK_MAX_SECONDS) / 2
        + BDSP_POKEMON_BLINK_OFFSET_SECONDS;
}

double munchlax_gap_share(double needed_seconds){
    const double longest = BDSP_POKEMON_BLINK_MAX_SECONDS + BDSP_POKEMON_BLINK_OFFSET_SECONDS;
    const double span = BDSP_POKEMON_BLINK_MAX_SECONDS - BDSP_POKEMON_BLINK_MIN_SECONDS;
    return std::clamp((longest - needed_seconds) / span, 0.0, 1.0);
}

double average_search_seconds(double chance, uint64_t longest_wait, double seconds_per_try){
    if (!(chance > 0) || longest_wait == 0){
        return 0;
    }
    //  The chance that none of the numbers in reach is a target.
    const double none = std::pow(1 - chance, (double)longest_wait);
    const double found = 1 - none;
    //  The average distance of the first target, when there is one in reach.
    const double distance = 1 / chance - (double)longest_wait * none / found;
    return seconds_per_try / found + distance * munchlax_seconds_per_advance();
}

uint64_t best_longest_wait(double chance, double seconds_per_try){
    if (!(chance > 0)){
        return 0;
    }
    //  Waiting is worth it as long as it takes less time than beginning again takes on average.
    //  That average depends on the longest wait itself, so repeat until it stays the same.
    uint64_t wait = (uint64_t)std::ceil(1 / chance);
    for (size_t c = 0; c < 50; c++){
        const double seconds = average_search_seconds(chance, wait, seconds_per_try);
        const uint64_t better = std::max<uint64_t>(
            (uint64_t)std::llround(seconds / munchlax_seconds_per_advance()), 1
        );
        if (better == wait){
            break;
        }
        wait = better;
    }
    return wait;
}


}
}
}
