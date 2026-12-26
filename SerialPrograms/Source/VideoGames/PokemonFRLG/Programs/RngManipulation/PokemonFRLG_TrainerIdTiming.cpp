/*  Trainer ID Timing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <algorithm>
#include "PokemonFRLG_TrainerIdTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

const int IDS = 65536;

//  The frames of the naming screen's arrow (see the header).
const int CLOSINGS = 8;

//  The widths (standard deviations, in ticks) of the scatter of one pair, and
//  of the difference between the pairs.
const double NEAR_WIDTHS[] = {1, 2, 3.5, 5, 7, 10, 14};
const double FAR_WIDTHS[] = {10, 20, 40, 80, 160, 320, 640, 1280};
const size_t NEAR_COUNT = sizeof(NEAR_WIDTHS) / sizeof(NEAR_WIDTHS[0]);
const size_t FAR_COUNT = sizeof(FAR_WIDTHS) / sizeof(FAR_WIDTHS[0]);

//  The numbers below were chosen by simulating searches: games with a scatter
//  of 2 to 7 ticks, a difference between pairs of 40 to 600, and 20% to 40% of
//  the tries a frame off (see the tests).
const double SCATTER_AT_FIRST = 10;     //  Ticks, until pairs were tried twice.
const double SAME_CLOSING = 4;          //  How much more a pair counts.
const double SAME_OPENING = 2;
const double NEW_PAIR = 3;              //  A new pair also teaches: rate it higher than its chance.
const double PATIENCE = 0.3;            //  The expected hits after which a pair without one has half its chance.
const double ANYWHERE_FAR = 0.15;       //  The share of pairs that nothing explains.

uint16_t to_id(int64_t ticks){
    return (uint16_t)(ticks & 0xffff);
}

//  The table smoothed with a bell of this standard deviation (three times a
//  moving mean comes close enough), going round at the ends.
std::vector<float> smooth(std::vector<float> table, double width){
    const int radius = std::max(1, (int)std::lround(width - 0.5));
    const double count = 2.0 * radius + 1;
    for (int pass = 0; pass < 3; pass++){
        std::vector<float> out(IDS);
        double sum = 0;
        for (int c = -radius; c <= radius; c++){
            sum += table[to_id(c)];
        }
        for (int c = 0; c < IDS; c++){
            out[c] = (float)(std::max(sum, 0.0) / count);
            sum += (double)table[to_id(c + radius + 1)] - table[to_id(c - radius)];
        }
        table = std::move(out);
    }
    return table;
}

//  The index of the width closest to this one, as a ratio.
size_t closest_width(const double* widths, size_t count, double width){
    size_t c = 0;
    while (c + 1 < count && widths[c] * widths[c + 1] < width * width){
        c++;
    }
    return c;
}

}   //  namespace



std::string trainer_id_text(uint16_t tid){
    std::string text = std::to_string(tid);
    return std::string(5 - text.size(), '0') + text;
}

int trainer_id_distance(uint16_t a, uint16_t b){
    const int difference = (uint16_t)(a - b);
    return std::min(difference, IDS - difference);
}

bool parse_trainer_ids(const std::string& text, std::vector<uint16_t>& ids, std::string& error){
    ids.clear();
    std::vector<bool> wanted(IDS, false);
    bool any = false;
    size_t at = 0;
    while (at < text.size()){
        const char c = text[at];
        if (c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\r' || c == '\n'){
            at++;
            continue;
        }
        size_t end = at;
        while (end < text.size() && ((text[end] >= '0' && text[end] <= '9') || text[end] == '?')){
            end++;
        }
        const std::string word = text.substr(at, end - at);
        const bool ends_well = end == text.size() || text.find_first_of(",; \t\r\n", end) == end;
        if (word.size() != 5 || !ends_well){
            error = "Write each Trainer ID with five digits, as on the Trainer Card, and commas between them. "
                "A ? is any digit. Examples: 00000, 55555, 123??";
            return false;
        }
        bool fits = false;
        for (int id = 0; id < IDS; id++){
            const std::string digits = trainer_id_text((uint16_t)id);
            bool same = true;
            for (size_t c1 = 0; c1 < 5; c1++){
                same &= word[c1] == '?' || word[c1] == digits[c1];
            }
            if (same){
                wanted[id] = true;
                fits = true;
            }
        }
        if (!fits){
            error = "No Trainer ID fits " + word + ": the highest is 65535.";
            return false;
        }
        any = true;
        at = end;
    }
    if (!any){
        error = "Write the Trainer ID you want, with five digits. Example: 00000";
        return false;
    }
    for (int id = 0; id < IDS; id++){
        if (wanted[id]){
            ids.push_back((uint16_t)id);
        }
    }
    return true;
}



TrainerIdTiming::TrainerIdTiming(const std::vector<uint16_t>& targets, double seconds)
    : m_seconds(std::max(seconds, 1.0))
    , m_targets(targets)
    , m_anywhere((double)targets.size() / IDS)
    , m_arm_at((size_t)OPENINGS * WAITS, -1)
    , m_gaps(GAPS, 0)
    , m_scatter(SCATTER_AT_FIRST)
    , m_width(-1)
    , m_weight(0)
{
    std::sort(m_targets.begin(), m_targets.end());

    Table wanted(IDS, 0.0f);
    for (uint16_t tid : m_targets){
        wanted[tid] = 1.0f;
    }

    std::vector<Table> smoothed;
    for (double width : FAR_WIDTHS){
        smoothed.emplace_back(smooth(wanted, width));
    }

    //  Another pair: most of them within the difference that the pairs show,
    //  some of them four times as far.
    for (size_t w = 0; w < FAR_COUNT; w++){
        const Table& close = smoothed[w];
        const Table& wide = smoothed[std::min(w + 2, FAR_COUNT - 1)];
        Table table(IDS);
        for (int c = 0; c < IDS; c++){
            table[c] = (float)(0.55 * close[c] + 0.30 * wide[c] + ANYWHERE_FAR * m_anywhere);
        }
        m_far.emplace_back(std::move(table));
    }

    //  The same pair again: two of three within the scatter, the others some
    //  hundreds of ticks off, or a frame.
    const Table& hundred = smoothed[closest_width(FAR_WIDTHS, FAR_COUNT, 80)];
    const Table& hundreds = smoothed[closest_width(FAR_WIDTHS, FAR_COUNT, 320)];
    for (double width : NEAR_WIDTHS){
        Table table = smooth(wanted, width);
        for (int c = 0; c < IDS; c++){
            table[c] = (float)(0.65 * table[c] + 0.02 * hundred[c] + 0.05 * hundreds[c] + 0.05 * m_anywhere);
        }
        m_near.emplace_back(std::move(table));
    }
}

bool TrainerIdTiming::is_target(uint16_t tid) const{
    return std::binary_search(m_targets.begin(), m_targets.end(), tid);
}
uint16_t TrainerIdTiming::closest_target(uint16_t tid) const{
    uint16_t best = tid;
    int distance = IDS;
    for (uint16_t target : m_targets){
        const int d = trainer_id_distance(target, tid);
        if (d < distance){
            distance = d;
            best = target;
        }
    }
    return best;
}

bool TrainerIdTiming::explains(const Try& result) const{
    const int CLOSE = 600;
    size_t agree = 0;
    for (const Arm& arm : m_arms){
        const int frames = result.moment.wait - arm.moment.wait;
        for (int late = -1; late <= 1; late++){
            const uint16_t moved = to_id(arm.middle + (int64_t)TICKS_PER_FRAME * (frames + late));
            if (trainer_id_distance(moved, result.tid) <= CLOSE){
                agree++;
                break;
            }
        }
    }
    //  Some of hundreds of pairs agree with any ID.
    return agree > 0 && agree * 10 >= m_arms.size();
}

void TrainerIdTiming::add(const Try& result){
    const int opening = std::clamp(result.moment.opening, 0, OPENINGS - 1);
    const int wait = std::clamp(result.moment.wait, 0, WAITS - 1);

    //  Before the try counts: what was expected of it.
    update_width();
    const double expected = chance(opening, wait);

    m_tries.emplace_back(Try{{opening, wait}, result.tid});

    int& index = m_arm_at[(size_t)opening * WAITS + wait];
    if (index < 0){
        index = (int)m_arms.size();
        Arm arm;
        arm.moment = {opening, wait};
        arm.tids.emplace_back(result.tid);
        arm.distances.emplace_back(0);
        arm.middle = result.tid;
        arm.expected = expected;
        m_arms.emplace_back(std::move(arm));
        add_to_others(m_arms.back(), +1);
        return;
    }

    Arm& arm = m_arms[index];
    //  Undo the discount in "expected": it says how often the pair should have
    //  hit if the estimate were right.
    arm.expected += expected * (PATIENCE + arm.expected) / PATIENCE;
    int64_t distances = 0;
    for (size_t c = 0; c < arm.tids.size(); c++){
        const int gap = trainer_id_distance(arm.tids[c], result.tid);
        if (gap < GAPS){
            m_gaps[gap]++;
        }
        arm.distances[c] += std::min(500, gap);
        distances += std::min(500, gap);
    }
    arm.tids.emplace_back(result.tid);
    arm.distances.emplace_back(distances);
    update_scatter();

    const size_t closest = std::min_element(arm.distances.begin(), arm.distances.end()) - arm.distances.begin();
    const uint16_t middle = arm.tids[closest];
    if (middle != arm.middle){
        add_to_others(arm, -1);
        arm.middle = middle;
        add_to_others(arm, +1);
    }
}

//  From the differences between two IDs of the same pair: their middle one is
//  0.95 standard deviations.
void TrainerIdTiming::update_scatter(){
    //  (A few of what is expected before anything is known.)
    const int AT_FIRST = (int)(SCATTER_AT_FIRST * 0.954 + 0.5);
    const int64_t EXTRA = 3;
    int64_t count = EXTRA;
    for (int64_t gaps : m_gaps){
        count += gaps;
    }
    int64_t below = 0;
    int middle = 0;
    for (; middle < GAPS - 1; middle++){
        below += m_gaps[middle] + (middle == AT_FIRST ? EXTRA : 0);
        if (below > count / 2){
            break;
        }
    }
    m_scatter = std::max(0.5, middle / 0.954);
}

//  How different the pairs are: the shortest range that holds 45% of what they
//  give without the wait. The more pairs, the finer the look.
size_t TrainerIdTiming::pick_width() const{
    const size_t count = m_arms.size();
    if (count < 3){
        return closest_width(FAR_WIDTHS, FAR_COUNT, 320);
    }
    std::vector<uint16_t> rest;
    for (const Arm& arm : m_arms){
        rest.emplace_back(to_id(arm.middle - (int64_t)TICKS_PER_FRAME * arm.moment.wait));
    }
    std::sort(rest.begin(), rest.end());
    const size_t part = std::max<size_t>(2, (count * 45 + 99) / 100);
    int range = IDS;
    for (size_t c = 0; c < count; c++){
        range = std::min<int>(range, (uint16_t)(rest[(c + part - 1) % count] - rest[c]));
    }
    const double deviation = std::max(range / 1.2, 10.0);
    return closest_width(FAR_WIDTHS, FAR_COUNT - 1, deviation * std::pow((double)count, -0.2));
}

void TrainerIdTiming::add_to_others(const Arm& arm, double weight){
    const Table& table = m_far[m_width];
    const int opening = arm.moment.opening;
    const int closing = (opening + arm.moment.wait) % CLOSINGS;
    m_weight += weight;
    m_weight_closing[closing] += weight;
    m_weight_opening[opening] += weight;
    for (int wait = 0; wait < WAITS; wait++){
        const uint16_t moved = to_id(arm.middle + (int64_t)TICKS_PER_FRAME * (wait - arm.moment.wait));
        const double value = weight * table[moved];
        m_sum[wait] += value;
        m_sum_closing[(size_t)wait * CLOSINGS + closing] += value;
        m_sum_opening[(size_t)wait * OPENINGS + opening] += value;
    }
}

double TrainerIdTiming::chance(int opening, int wait) const{
    const int closing = (opening + wait) % CLOSINGS;
    const double weight = m_weight
        + (SAME_CLOSING - 1) * m_weight_closing[closing]
        + (SAME_OPENING - 1) * m_weight_opening[opening];
    double others = m_anywhere;
    if (weight > 0.5){
        others = (m_sum[wait]
            + (SAME_CLOSING - 1) * m_sum_closing[(size_t)wait * CLOSINGS + closing]
            + (SAME_OPENING - 1) * m_sum_opening[(size_t)wait * OPENINGS + opening]
        ) / weight;
    }

    const int index = m_arm_at[(size_t)opening * WAITS + wait];
    if (index < 0){
        return others;
    }

    //  The more tries, the finer the look.
    const Arm& arm = m_arms[index];
    const double count = (double)arm.tids.size();
    const Table& table = m_near[closest_width(NEAR_WIDTHS, NEAR_COUNT, 1.2 * m_scatter * std::pow(count, -0.25))];
    double sum = others;
    for (uint16_t tid : arm.tids){
        sum += table[tid];
    }
    return sum / (1 + count) * PATIENCE / (PATIENCE + arm.expected);
}

void TrainerIdTiming::update_width(){
    const int width = (int)pick_width();
    if (width == m_width){
        return;
    }
    m_width = width;
    m_sum.assign(WAITS, 0);
    m_sum_closing.assign((size_t)WAITS * CLOSINGS, 0);
    m_sum_opening.assign((size_t)WAITS * OPENINGS, 0);
    m_weight = 0;
    m_weight_closing.assign(CLOSINGS, 0);
    m_weight_opening.assign(OPENINGS, 0);
    for (const Arm& arm : m_arms){
        add_to_others(arm, +1);
    }
}

TrainerIdTiming::Choice TrainerIdTiming::next(){
    update_width();

    Choice best;
    double best_rate = -1;
    for (int wait = 0; wait < WAITS; wait++){
        for (int opening = 0; opening < OPENINGS; opening++){
            const double hit = chance(opening, wait);
            const bool is_new = m_arm_at[(size_t)opening * WAITS + wait] < 0;
            const double rate = (is_new ? NEW_PAIR : 1) * hit / (m_seconds + (opening + wait) / 60.0);
            if (rate > best_rate){
                best_rate = rate;
                best.moment = {opening, wait};
                best.chance = std::min(hit, 1.0);
            }
        }
    }
    return best;
}



TrainerIdSearch::TrainerIdSearch(std::vector<uint16_t> targets, double seconds, const std::vector<TrainerIdTiming::Try>& learned)
    : m_targets(std::move(targets))
    , m_seconds(seconds)
{
    start(learned);
    if (!learned.empty()){
        m_before = std::make_unique<TrainerIdTiming>(*m_timing);
    }
}

void TrainerIdSearch::start(const std::vector<TrainerIdTiming::Try>& tries){
    m_timing = std::make_unique<TrainerIdTiming>(m_targets, m_seconds);
    for (const TrainerIdTiming::Try& result : tries){
        m_timing->add(result);
    }
}

bool TrainerIdSearch::add(const TrainerIdTiming::Try& result){
    m_timing->add(result);
    if (!m_before){
        return true;
    }
    m_new.emplace_back(result);
    m_strange += m_before->explains(result) ? 0 : 1;
    const bool fits = m_strange < CHECKED - 1;
    if (!fits){
        start(m_new);
    }
    if (!fits || m_new.size() >= CHECKED){
        m_before.reset();
    }
    return fits;
}



}
}
}
