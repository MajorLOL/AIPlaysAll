/*  AIPlaysAll Pokemon XD: the Eevee of a new game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <set>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_PokemonXdEevee.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr uint32_t RNG_MULTIPLY = 0x343FD;
constexpr uint32_t RNG_ADD = 0x269EC3;

//  Eevee: HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
constexpr XdStats EEVEE_BASE{{55, 55, 50, 45, 65, 55}};
constexpr int EEVEE_LEVEL = 10;
//  One in eight Eevees is female.
constexpr uint32_t EEVEE_FEMALE_BELOW = 31;

//  Two steps for each of the 59.94 pictures a second, until it is measured.
constexpr double EXPECTED_SPEED = 119.88;
constexpr double SLOWEST_SPEED = 20;
constexpr double FASTEST_SPEED = 400;
//  Pressing a button and loading take a little longer in one try than in
//  another one.
constexpr int64_t LOOSE_STEPS = 300;
//  Two tries this close together after different waits: it stands still.
constexpr int64_t STANDING_STILL_STEPS = 150;
//  More states than this for one try say too little, and take too long to
//  compare. (The ID and the nature together leave about 2600.)
constexpr size_t MOST_STATES = 10000;
//  A target that was missed this often may be one that never comes: the next
//  one.
constexpr int MOST_MISSED = 30;
//  The most steps for one picture that are believed. (Two or four are likely.)
constexpr int64_t MOST_STEPS_AT_ONCE = 8;
//  With less tries than this, nothing is said about how many it takes at once.
constexpr size_t FIRST_TRIES = 6;
//  With this many different tries it is known how many it takes at once.
constexpr size_t ENOUGH_TRIES = 8;
//  For a Trainer ID so many more for each try that says something else: often
//  only one comes within the longest wait.
constexpr size_t MORE_TRIES = 4;
//  This many tries in a row may not fit before the older ones are given up.
constexpr int MAX_MISFITS = 2;

//  Shorter than this, and the game may not have come back yet.
constexpr double SHORTEST_WAIT = 4;
constexpr double FIRST_WAIT = 6;
//  A closer one is tried again before one that comes later, when at least this
//  many come in the usual wait, with four steps for each picture: any shiny
//  one, or a few Trainer IDs.
constexpr double USUAL_WAIT = 20 * 60;
constexpr double ENOUGH_TARGETS = 4;
//  A Trainer ID that takes longer than this waits until the first tries are
//  done. They are short, and without them half of the long ones and more would
//  be for a moment that never comes.
constexpr double LONG_WAIT = 3 * 60;
//  Between the first try and the second one, to measure the speed.
constexpr double WAIT_BETWEEN = 15;


uint16_t next_number(uint32_t& state){
    state = state * RNG_MULTIPLY + RNG_ADD;
    return (uint16_t)(state >> 16);
}

double median(std::vector<double> values){
    std::sort(values.begin(), values.end());
    const size_t middle = values.size() / 2;
    return values.size() % 2 == 1 ? values[middle] : (values[middle - 1] + values[middle]) / 2;
}

std::string letters_of(const std::string& text){
    std::string ret;
    for (char ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            ret += (char)(ch - 'A' + 'a');
        }else if (ch >= 'a' && ch <= 'z'){
            ret += ch;
        }
    }
    return ret;
}

}   //  namespace


uint32_t xd_rng_advance(uint32_t state, uint32_t steps){
    //  A step is "times a, plus b". So are two steps, four, eight, ...
    uint32_t multiply = RNG_MULTIPLY;
    uint32_t add = RNG_ADD;
    for (; steps != 0; steps >>= 1){
        if (steps & 1){
            state = state * multiply + add;
        }
        add = add * multiply + add;
        multiply *= multiply;
    }
    return state;
}

uint32_t xd_rng_steps(uint32_t from, uint32_t to){
    //  The lowest bit of the state changes with every step, the lowest two
    //  repeat after four steps, and so on: each bit that is not right yet says
    //  one bit of the answer.
    uint32_t multiply = RNG_MULTIPLY;
    uint32_t add = RNG_ADD;
    uint32_t steps = 0;
    for (uint32_t bit = 1; bit != 0; bit <<= 1){
        if ((from ^ to) & bit){
            from = from * multiply + add;
            steps |= bit;
        }
        add = add * multiply + add;
        multiply *= multiply;
    }
    return steps;
}

XdEevee xd_new_game(uint32_t seed){
    XdEevee ret;
    ret.trainer_id = (uint16_t)(seed >> 16);
    ret.secret_id = next_number(seed);
    next_number(seed);
    next_number(seed);
    const uint32_t ivs1 = next_number(seed);
    const uint32_t ivs2 = next_number(seed);
    next_number(seed);      //  The ability.
    const uint32_t high = next_number(seed);
    const uint32_t low = next_number(seed);

    ret.pid = (high << 16) | low;
    ret.nature = (int)(ret.pid % 25);
    ret.male = (ret.pid & 0xff) >= EEVEE_FEMALE_BELOW;
    ret.shiny = (ret.trainer_id ^ ret.secret_id ^ high ^ low) < 8;
    ret.ivs = {{
        (int)(ivs1 & 31), (int)((ivs1 >> 5) & 31), (int)((ivs1 >> 10) & 31),
        (int)((ivs2 >> 5) & 31), (int)((ivs2 >> 10) & 31), (int)(ivs2 & 31),
    }};

    for (size_t c = 0; c < ret.stats.size(); c++){
        ret.stats[c] = (2 * EEVEE_BASE[c] + ret.ivs[c]) * EEVEE_LEVEL / 100 + (c == 0 ? EEVEE_LEVEL + 10 : 5);
    }
    //  Attack, Defense, Speed, Sp. Atk, Sp. Def: the order the nature goes by.
    static const size_t ORDER[5] = {1, 2, 5, 3, 4};
    const size_t up = ORDER[ret.nature / 5];
    const size_t down = ORDER[ret.nature % 5];
    if (up != down){
        ret.stats[up] = ret.stats[up] * 110 / 100;
        ret.stats[down] = ret.stats[down] * 90 / 100;
    }
    return ret;
}

bool XdWanted::fits(int nature_, const XdStats& ivs) const{
    if (nature >= 0 && nature != nature_){
        return false;
    }
    for (size_t c = 0; c < ivs.size(); c++){
        if (ivs[c] < least_ivs[c]){
            return false;
        }
    }
    return true;
}
bool XdWanted::fits(const XdEevee& new_game) const{
    const bool id = trainer_ids.empty() || std::any_of(trainer_ids.begin(), trainer_ids.end(), [&](const auto& range){
        return new_game.trainer_id >= range.first && new_game.trainer_id <= range.second;
    });
    return id && (!shiny || new_game.shiny) && fits(new_game.nature, new_game.ivs);
}
double XdWanted::share() const{
    double ret = shiny ? 1. / 8192 : 1.;
    if (nature >= 0){
        ret /= 25;
    }
    for (int iv : least_ivs){
        ret *= (32 - iv) / 32.;
    }
    if (!trainer_ids.empty()){
        //  Ranges can have IDs in common.
        std::vector<char> ids(0x10000);
        for (const auto& [from, to] : trainer_ids){
            std::fill(ids.begin() + from, ids.begin() + to + 1, (char)1);
        }
        ret *= (double)std::count(ids.begin(), ids.end(), (char)1) / 0x10000;
    }
    return ret;
}

const std::array<std::string, 25>& xd_nature_names(){
    static const std::array<std::string, 25> NAMES{{
        "Hardy", "Lonely", "Brave", "Adamant", "Naughty",
        "Bold", "Docile", "Relaxed", "Impish", "Lax",
        "Timid", "Hasty", "Serious", "Jolly", "Naive",
        "Modest", "Mild", "Quiet", "Bashful", "Rash",
        "Calm", "Gentle", "Sassy", "Careful", "Quirky",
    }};
    return NAMES;
}

int xd_read_nature(const std::string& text){
    //  Without the word "nature" itself. "Relaxed" has "Lax" in it: the
    //  longest name counts.
    const std::string screen = letters_of(text);
    int found = -1;
    size_t length = 0;
    for (size_t c = 0; c < xd_nature_names().size(); c++){
        const std::string name = letters_of(xd_nature_names()[c]);
        if (name.size() > length && screen.find(name) != std::string::npos){
            found = (int)c;
            length = name.size();
        }
    }
    return found;
}

std::string XdEeveeSeen::to_str() const{
    std::string ret = "ID " + (trainer_id < 0 ? std::string("?") : std::to_string(trainer_id));
    ret += ", " + (nature < 0 ? std::string("nature ?") : xd_nature_names()[(size_t)nature]);
    ret += male ? (*male ? ", male" : ", female") : ", gender ?";
    ret += ", stats ";
    for (size_t c = 0; c < stats.size(); c++){
        ret += (c == 0 ? "" : "/") + (stats[c] < 0 ? std::string("?") : std::to_string(stats[c]));
    }
    return ret;
}

std::vector<uint32_t> xd_new_games_like(const XdEeveeSeen& seen){
    std::vector<uint32_t> ret;
    if (seen.trainer_id < 0 || seen.trainer_id > 0xffff){
        return ret;
    }
    for (uint32_t low = 0; low < 0x10000; low++){
        const uint32_t seed = ((uint32_t)seen.trainer_id << 16) | low;
        const XdEevee eevee = xd_new_game(seed);
        if (seen.nature >= 0 && seen.nature != eevee.nature){
            continue;
        }
        if (seen.male && *seen.male != eevee.male){
            continue;
        }
        bool same = true;
        for (size_t c = 0; c < seen.stats.size(); c++){
            same &= seen.stats[c] < 0 || seen.stats[c] == eevee.stats[c];
        }
        if (same){
            ret.emplace_back(seed);
        }
    }
    return ret;
}



//
//  The hunt
//

XdEeveeHunt::XdEeveeHunt(XdWanted wanted, double max_wait)
    : m_wanted(std::move(wanted))
    , m_max_wait(std::max(max_wait, FIRST_WAIT + 2 * WAIT_BETWEEN))
    , m_usual_wait(m_max_wait)
{
    if (m_wanted.share() * USUAL_WAIT * EXPECTED_SPEED / 4 >= ENOUGH_TARGETS){
        m_usual_wait = std::min(m_max_wait, USUAL_WAIT);
    }
}

double XdEeveeHunt::speed_of(const std::vector<Point>& points){
    //  The middle one of the speeds between every two tries: one try that was
    //  late does not spoil it.
    std::vector<double> speeds;
    for (size_t a = 0; a < points.size(); a++){
        for (size_t b = a + 1; b < points.size(); b++){
            const double seconds = points[b].wait - points[a].wait;
            if (std::abs(seconds) >= WAIT_BETWEEN / 2){
                speeds.emplace_back((double)(points[b].steps - points[a].steps) / seconds);
            }
        }
    }
    return speeds.empty() ? EXPECTED_SPEED : median(std::move(speeds));
}
double XdEeveeHunt::steps_at(const std::vector<Point>& points, double wait){
    //  From the tries whose wait was closest to this one: the speed is never
    //  known exactly.
    const double speed = speed_of(points);
    std::vector<Point> closest = points;
    std::stable_sort(closest.begin(), closest.end(), [&](const Point& a, const Point& b){
        return std::abs(a.wait - wait) < std::abs(b.wait - wait);
    });
    size_t count = 0;
    while (count < closest.size() && (count == 0 || std::abs(closest[count].wait - closest[0].wait) < 3)){
        count++;
    }
    std::vector<double> steps;
    for (size_t c = 0; c < count; c++){
        steps.emplace_back((double)closest[c].steps + (wait - closest[c].wait) * speed);
    }
    return median(std::move(steps));
}
int64_t XdEeveeHunt::steps_at_once(const std::vector<Point>& points){
    //  Two steps for each picture: then half of the states never come. With
    //  more steps for each, even less of them. This can be too high as long as
    //  the tries end on the same few states: then the next one is for another
    //  state, and shows it. (One in eight tries may have been read wrong.)
    if (points.size() < FIRST_TRIES){
        return 1;
    }
    for (int64_t ret = MOST_STEPS_AT_ONCE; ret > 1; ret--){
        const auto others = std::count_if(
            points.begin(), points.end(), [&](const Point& point){ return point.steps % ret != 0; }
        );
        if ((size_t)others <= points.size() / 8){
            return ret;
        }
    }
    return 1;
}
bool XdEeveeHunt::stands_still(const std::vector<Point>& points){
    const auto [first, last] = std::minmax_element(
        points.begin(), points.end(), [](const Point& a, const Point& b){ return a.wait < b.wait; }
    );
    return last->wait - first->wait >= WAIT_BETWEEN / 2 && std::all_of(
        points.begin(), points.end(), [](const Point& point){ return std::abs(point.steps) <= STANDING_STILL_STEPS; }
    );
}
double XdEeveeHunt::crookedness(const std::vector<Point>& points){
    //  How far the tries are from a straight line, all together.
    const double speed = speed_of(points);
    std::vector<double> starts;
    for (const Point& point : points){
        starts.emplace_back((double)point.steps - point.wait * speed);
    }
    const double start = median(starts);
    double ret = 0;
    for (double value : starts){
        ret += std::abs(value - start);
    }
    return ret;
}
void XdEeveeHunt::keep_straightest(std::vector<Track>& tracks){
    //  Two Eevees that look the same can be close together. Then there are two
    //  tracks with the same begin or the same end, and no later try takes one
    //  of them away. The one with the wrong Eevee has a bend.
    if (tracks.size() < 2 || tracks[0].points.size() < 3){
        return;
    }
    std::vector<double> bends;
    for (const Track& track : tracks){
        bends.emplace_back(crookedness(track.points));
    }
    for (bool end : {false, true}){
        std::map<uint32_t, size_t> best;
        auto state = [&](const Track& track){
            return end ? xd_rng_advance(track.base, (uint32_t)track.points.back().steps) : track.base;
        };
        for (size_t c = 0; c < tracks.size(); c++){
            const auto [iter, added] = best.emplace(state(tracks[c]), c);
            if (!added && bends[c] < bends[iter->second]){
                iter->second = c;
            }
        }
        std::vector<Track> kept;
        std::vector<double> kept_bends;
        for (size_t c = 0; c < tracks.size(); c++){
            if (best.at(state(tracks[c])) == c){
                kept.emplace_back(std::move(tracks[c]));
                kept_bends.emplace_back(bends[c]);
            }
        }
        tracks = std::move(kept);
        bends = std::move(kept_bends);
    }
}
double XdEeveeHunt::steps_per_second() const{
    return m_tracks.size() == 1 ? speed_of(m_tracks[0].points) : EXPECTED_SPEED;
}

XdEeveeHunt::Plan XdEeveeHunt::next(){
    m_target_steps.reset();
    m_target.reset();
    Plan plan;
    if (m_tracks.empty()){
        plan.wait = FIRST_WAIT;
        return plan;
    }
    const std::vector<Point>& points = m_tracks[0].points;
    const double later = points.back().wait + WAIT_BETWEEN;
    const double other_wait = later <= m_max_wait ? later : FIRST_WAIT;
    if (m_tracks.size() > 1){
        plan.wait = other_wait;
        return plan;
    }

    const int64_t at_once = steps_at_once(points);
    plan.at_once = at_once;
    for (double max_wait : {m_usual_wait, m_max_wait}){
        bool missed = false;
        if (find_target(plan, max_wait, at_once, missed)){
            if (!m_wanted.trainer_ids.empty() && points.size() < FIRST_TRIES && plan.wait > LONG_WAIT){
                m_target_steps.reset();
                m_target.reset();
                plan.target.reset();
                plan.wait = other_wait;
            }
            return plan;
        }
        if (missed){
            //  All of them were missed that often: from the first one again.
            m_missed.clear();
            return next();
        }
    }
    plan.wait = other_wait;
    //  Maybe there is one after all, when it takes less steps at once.
    std::set<int64_t> different;
    for (const Point& point : points){
        different.emplace(point.steps);
    }
    size_t enough = ENOUGH_TRIES;
    if (!m_wanted.trainer_ids.empty()){
        //  Was one read wrong, or does it show that it takes less at once?
        for (int64_t steps : different){
            enough += steps % at_once != 0 ? MORE_TRIES : 0;
        }
    }
    plan.out_of_reach = at_once == 1 || different.size() >= enough;
    return plan;
}

bool XdEeveeHunt::look_ahead(const Track& track, double max_wait, const Look& look){
    const std::vector<Point>& points = track.points;
    const double speed = std::clamp(speed_of(points), SLOWEST_SPEED, FASTEST_SPEED);
    const double from = SHORTEST_WAIT;
    const int64_t first = (int64_t)std::ceil(steps_at(points, from));
    const int64_t last = (int64_t)std::floor(steps_at(points, from) + (max_wait - from) * speed);
    uint32_t state = xd_rng_advance(track.base, (uint32_t)first);
    for (int64_t steps = first; steps <= last; steps++, next_number(state)){
        if (look(steps, xd_new_game(state))){
            return true;
        }
    }
    return false;
}
double XdEeveeHunt::wait_for(const std::vector<Point>& points, int64_t steps, double max_wait){
    //  A few times, as the closest tries can be other ones there.
    const double speed = std::clamp(speed_of(points), SLOWEST_SPEED, FASTEST_SPEED);
    double wait = SHORTEST_WAIT;
    for (int c = 0; c < 4; c++){
        wait += ((double)steps - steps_at(points, wait)) / speed;
    }
    return std::clamp(wait, SHORTEST_WAIT, max_wait);
}

bool XdEeveeHunt::find_target(Plan& plan, double max_wait, int64_t at_once, bool& missed){
    //  The first one that comes.
    const std::vector<Point>& points = m_tracks[0].points;
    plan.passed_over = 0;
    return look_ahead(m_tracks[0], max_wait, [&](int64_t steps, const XdEevee& eevee){
        if (!m_wanted.fits(eevee)){
            return false;
        }
        if (steps % at_once != 0){
            plan.passed_over++;
            return false;
        }
        const double wait = wait_for(points, steps, max_wait);
        //  The second try is not for one right after the first: the time
        //  between them is what tells the speed.
        if (points.size() == 1 && std::abs(wait - points[0].wait) < WAIT_BETWEEN){
            return false;
        }
        const auto iter = m_missed.find(steps);
        if (iter != m_missed.end() && iter->second >= MOST_MISSED){
            missed = true;
            return false;
        }
        plan.wait = wait;
        plan.target = eevee;
        m_target_steps = steps;
        m_target = eevee;
        return true;
    });
}

std::vector<XdEeveeHunt::OtherId> XdEeveeHunt::other_ids(size_t count) const{
    std::vector<OtherId> ret;
    if (m_tracks.size() != 1 || m_wanted.trainer_ids.empty()){
        return ret;
    }
    const std::vector<Point>& points = m_tracks[0].points;
    XdWanted rest = m_wanted;
    rest.trainer_ids.clear();
    auto distance = [&](uint16_t id){
        int closest = 0x10000;
        for (const auto& [from, to] : m_wanted.trainer_ids){
            closest = std::min(closest, id < from ? from - id : id > to ? id - to : 0);
        }
        return closest;
    };
    //  After a few tries it is not known yet how many steps are taken at once:
    //  what comes with four of them comes with two too.
    const int64_t at_once = points.size() < FIRST_TRIES ? 4 : steps_at_once(points);
    for (double max_wait : {std::min(m_max_wait, USUAL_WAIT), m_max_wait}){
        std::map<uint16_t, int64_t> soonest;
        look_ahead(m_tracks[0], max_wait, [&](int64_t steps, const XdEevee& eevee){
            if (steps % at_once == 0 && rest.fits(eevee)){
                soonest.emplace(eevee.trainer_id, steps);
            }
            return false;
        });
        std::vector<std::pair<int, uint16_t>> closest;
        for (const auto& item : soonest){
            const int away = distance(item.first);
            if (away != 0){
                closest.emplace_back(away, item.first);
            }
        }
        if (closest.size() < count && max_wait < m_max_wait){
            continue;
        }
        std::sort(closest.begin(), closest.end());
        closest.resize(std::min(closest.size(), count));
        for (const auto& item : closest){
            ret.emplace_back(OtherId{item.second, wait_for(points, soonest.at(item.second), max_wait)});
        }
        break;
    }
    return ret;
}

bool XdEeveeHunt::is_target(const XdEeveeSeen& seen) const{
    //  Two of these three. Another Eevee has that once in thousands of tries.
    return m_target &&
        (int)(seen.trainer_id == m_target->trainer_id) +
        (int)(seen.nature == m_target->nature) +
        (int)(seen.stats == m_target->stats) >= 2;
}
bool XdEeveeHunt::is_on_screen(const XdEeveeSeen& seen) const{
    if (m_wanted.shiny || m_wanted.least_ivs != XdStats{} || seen.trainer_id < 0){
        return false;
    }
    XdEevee read;
    read.trainer_id = (uint16_t)seen.trainer_id;
    read.nature = seen.nature;
    return m_wanted.fits(read);
}

XdEeveeHunt::Result XdEeveeHunt::add(double wait, const XdEeveeSeen& seen){
    const int misfits = m_misfits;
    Result ret = add_seen(wait, seen);
    const bool wrong = ret.outcome == Outcome::IMPOSSIBLE || ret.outcome == Outcome::DOES_NOT_FIT;
    XdEeveeSeen without_stats = seen;
    without_stats.stats = XdEeveeSeen().stats;
    //  (Also when another one that looks the same is possible: this one is
    //  where it was expected.)
    if ((wrong || ret.outcome == Outcome::STARTED_AGAIN || ret.outcome == Outcome::LEARNING) && is_target(seen)){
        ret = Result();
        ret.outcome = Outcome::FOUND;
        ret.eevee = m_target;
        ret.read_differently =
            seen.trainer_id != m_target->trainer_id || seen.nature != m_target->nature ||
            (seen.stats != m_target->stats && seen.stats != without_stats.stats);
        return ret;
    }
    if (wrong && seen.stats != without_stats.stats){
        //  Six numbers: one of them is the first thing to be read wrong.
        m_misfits = misfits;
        ret = add_seen(wait, without_stats);
    }
    if (ret.outcome != Outcome::FOUND && is_on_screen(seen)){
        //  Whatever the calculation says of it: there it is.
        ret.read_differently = ret.outcome != Outcome::FITS && ret.outcome != Outcome::LEARNING;
        ret.outcome = Outcome::FOUND;
        return ret;
    }
    if (ret.outcome == Outcome::STARTED_AGAIN){
        m_missed.clear();
    }else if (ret.outcome == Outcome::FITS && m_target_steps){
        m_missed[*m_target_steps]++;
    }
    return ret;
}

XdEeveeHunt::Result XdEeveeHunt::add_seen(double wait, const XdEeveeSeen& seen){
    Result ret;
    const std::vector<uint32_t> seeds = xd_new_games_like(seen);
    if (seeds.empty() || (seeds.size() > MOST_STATES && m_tracks.size() != 1)){
        ret.outcome = Outcome::IMPOSSIBLE;
        return ret;
    }

    const bool first = m_tracks.empty();
    std::vector<Track> tracks;
    for (const Track& track : m_tracks){
        const double after = track.points.size() == 1 ? wait - track.points[0].wait : 0;
        for (uint32_t seed : seeds){
            const int64_t steps = (int32_t)xd_rng_steps(track.base, seed);
            bool fits;
            if (track.points.size() == 1){
                const double slow = after * SLOWEST_SPEED;
                const double fast = after * FASTEST_SPEED;
                fits = std::abs(steps) <= STANDING_STILL_STEPS || (
                    (double)steps >= std::min(slow, fast) - LOOSE_STEPS &&
                    (double)steps <= std::max(slow, fast) + LOOSE_STEPS
                );
            }else{
                double closest = std::abs(wait - track.points[0].wait);
                for (const Point& point : track.points){
                    closest = std::min(closest, std::abs(wait - point.wait));
                }
                const double expected = steps_at(track.points, wait);
                fits = std::abs((double)steps - expected) <= 2 * LOOSE_STEPS + 0.1 * closest * speed_of(track.points);
            }
            if (fits){
                tracks.emplace_back(track);
                tracks.back().points.emplace_back(Point{wait, steps});
            }
        }
    }

    ret.outcome = Outcome::FITS;
    if (tracks.empty() && !first && m_tracks[0].points.size() > 1 && m_misfits < MAX_MISFITS){
        m_misfits++;
        ret.outcome = Outcome::DOES_NOT_FIT;
        return ret;
    }
    m_misfits = 0;
    if (tracks.empty()){
        for (uint32_t seed : seeds){
            tracks.emplace_back(Track{seed, {{wait, 0}}});
        }
        ret.outcome = first ? Outcome::LEARNING : Outcome::STARTED_AGAIN;
    }
    keep_straightest(tracks);
    m_tracks = std::move(tracks);

    if (m_tracks.size() > 1){
        if (ret.outcome == Outcome::FITS){
            //  The very same Eevee after another wait: whichever of its states
            //  it is, no later try tells them apart.
            const bool same = std::any_of(m_tracks.begin(), m_tracks.end(), [](const Track& track){
                return stands_still(track.points) && std::all_of(
                    track.points.begin(), track.points.end(), [](const Point& point){ return point.steps == 0; }
                );
            });
            ret.outcome = same ? Outcome::STANDS_STILL : Outcome::LEARNING;
        }
        return ret;
    }
    const Track& track = m_tracks[0];
    ret.eevee = xd_new_game(xd_rng_advance(track.base, (uint32_t)track.points.back().steps));
    if (m_target_steps && ret.outcome == Outcome::FITS){
        ret.steps_off = track.points.back().steps - *m_target_steps;
    }
    if (m_wanted.fits(*ret.eevee) || (m_wanted.shiny && ret.eevee->shiny)){
        ret.outcome = Outcome::FOUND;
    }else if (stands_still(track.points)){
        ret.outcome = Outcome::STANDS_STILL;
    }
    return ret;
}



//
//  Tests
//

namespace{

//  Shiny Eevees that players show in videos: what their summary says, and the
//  state that gives it.
struct VideoEevee{
    int trainer_id;
    const char* nature;
    uint32_t seed;
};
const VideoEevee VIDEO_EEVEES[] = {
    {35024, "LAX",      0x88d0e61a},
    {33541, "RASH",     0x8305d10a},
    {31957, "NAUGHTY",  0x7cd5b62d},
    {57065, "SERIOUS",  0xdee9c59e},
    {30249, "NAUGHTY",  0x7629c399},
    {62655, "MILD",     0xf4bffe26},
    { 3342, "JOLLY",    0x0d0ebe85},
};

class Test_PokemonXdEevee_Calculation : public UnitTest{
public:
    Test_PokemonXdEevee_Calculation()
        : UnitTest("AIPlaysAll::PokemonXdEevee - the Eevee of a new game")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The generator.
        check(xd_rng_advance(0, 1) == RNG_ADD, "one step");
        uint32_t state = 0x12345678;
        for (int c = 0; c < 1000; c++){
            next_number(state);
        }
        check(xd_rng_advance(0x12345678, 1000) == state, "a thousand steps at once");
        check(xd_rng_steps(0x12345678, state) == 1000, "and counted");
        check(xd_rng_steps(state, 0x12345678) == (uint32_t)-1000, "and the way back");
        check(xd_rng_steps(state, state) == 0, "none");

        //  The Eevees of the videos.
        for (const VideoEevee& video : VIDEO_EEVEES){
            const std::string name = std::to_string(video.trainer_id);
            const XdEevee eevee = xd_new_game(video.seed);
            check(eevee.shiny && eevee.male && eevee.trainer_id == video.trainer_id, "shiny: " + name);
            check(eevee.nature == xd_read_nature(video.nature), "nature: " + name);
        }
        const XdEevee serious = xd_new_game(0xdee9c59e);
        check(serious.stats == XdStats{{31, 17, 17, 14, 18, 18}}, "the stats of 57065");
        check(serious.ivs == XdStats{{0, 13, 23, 4, 0, 28}}, "the IVs of 57065");

        //  One that was not shiny, with its stats.
        XdEeveeSeen quiet;
        quiet.trainer_id = 12301;
        quiet.nature = xd_read_nature("QUIET nature.");
        quiet.male = true;
        quiet.stats = {{31, 18, 17, 17, 18, 16}};
        const std::vector<uint32_t> seeds = xd_new_games_like(quiet);
        check(
            seeds == std::vector<uint32_t>{0x300d4045, 0x300daf69, 0x300de1ac, 0x300dfbe7},
            "four states give the Eevee of 12301: " + std::to_string(seeds.size())
        );
        quiet.stats[0] = 40;
        check(xd_new_games_like(quiet).empty(), "no Eevee has 40 HP at level 10");
        quiet.trainer_id = -1;
        check(xd_new_games_like(quiet).empty(), "without the ID nothing is known");

        //  Natures.
        check(xd_read_nature("RELAXED nature.") == 7, "Relaxed is not Lax");
        check(xd_read_nature("LAX nature.") == 9, "Lax");
        check(xd_read_nature("QuirKy  nature") == 24, "capitals do not count");
        check(xd_read_nature("Obtained from KEV's dad.") == -1, "no nature");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

//  A Switch that loads the suspend point: the generator goes on from the same
//  state every time, a little earlier or later.
struct MadeUpGame{
    uint32_t loaded;
    double speed;
    double late;            //  Seconds: how much later or earlier at most.
    uint32_t at_once;       //  Steps for each picture.
    std::mt19937 random;

    XdEevee play(double wait){
        const double seconds = wait + std::uniform_real_distribution<double>(-late, late)(random);
        const uint32_t steps = 1051 + at_once * (uint32_t)(seconds * speed / at_once);
        return xd_new_game(xd_rng_advance(loaded, steps));
    }
};

//  How the summary is read.
enum class Reading{
    RIGHT,
    WITHOUT_STATS,
    WRONG_ID_NOW_AND_THEN,
    WRONG_HP_ALWAYS,
    WRONG_ID_OF_THE_SHINY,
    WRONG_HP_OF_THE_SHINY,
    WRONG_NATURE_OF_THE_SHINY,
};
XdEeveeSeen read_made_up(const XdEevee& eevee, Reading reading, int tries){
    XdEeveeSeen seen;
    seen.trainer_id = eevee.trainer_id;
    seen.nature = eevee.nature;
    if (reading != Reading::WITHOUT_STATS){
        seen.stats = eevee.stats;
    }
    if (reading == Reading::WRONG_ID_NOW_AND_THEN ? tries % 4 == 0 : reading == Reading::WRONG_ID_OF_THE_SHINY && eevee.shiny){
        seen.trainer_id ^= 8;
    }
    if (reading == Reading::WRONG_HP_ALWAYS || (reading == Reading::WRONG_HP_OF_THE_SHINY && eevee.shiny)){
        seen.stats[0] += 6;
    }
    if (reading == Reading::WRONG_NATURE_OF_THE_SHINY && eevee.shiny){
        seen.nature = (seen.nature + 7) % 25;
    }
    return seen;
}

XdWanted shiny_one(int nature){
    XdWanted ret;
    ret.shiny = true;
    ret.nature = nature;
    return ret;
}

class Test_PokemonXdEevee_Hunt : public UnitTest{
public:
    Test_PokemonXdEevee_Hunt()
        : UnitTest("AIPlaysAll::PokemonXdEevee - the waits lead to a shiny one")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Outcome = XdEeveeHunt::Outcome;
        constexpr uint32_t GAMES = 4;

        auto hunt = [&](MadeUpGame game, int nature, double max_wait, Reading reading, double& minutes){
            XdEeveeHunt calculation(shiny_one(nature), max_wait);
            minutes = 0;
            for (int tries = 1; tries <= 400; tries++){
                const XdEeveeHunt::Plan plan = calculation.next();
                if (plan.wait < 4 || plan.wait > max_wait || plan.out_of_reach){
                    return -1;
                }
                minutes += (plan.wait + 110) / 60;
                const XdEevee eevee = game.play(plan.wait);
                const XdEeveeHunt::Result result = calculation.add(plan.wait, read_made_up(eevee, reading, tries));
                if (result.outcome == Outcome::FOUND){
                    return result.eevee && result.eevee->shiny && result.eevee->pid == eevee.pid ? tries : -2;
                }
                if (result.outcome == Outcome::STANDS_STILL){
                    return -4;
                }
                //  One that comes before anything is known is not noticed.
                if (eevee.shiny && plan.target){
                    return -5;
                }
            }
            return -3;
        };

        for (const auto& [name, speed, late, at_once, reading] : {
            std::tuple<const char*, double, double, uint32_t, Reading>
            {"two steps a picture", 119.88, 0.03, 2, Reading::RIGHT},
            {"four steps a picture", 119.88, 0.03, 4, Reading::RIGHT},
            {"another speed", 180, 0.03, 1, Reading::RIGHT},
            {"slow", 60, 0.05, 1, Reading::RIGHT},
            {"without the stats", 119.88, 0.03, 2, Reading::WITHOUT_STATS},
            {"a wrong digit now and then", 119.88, 0.03, 2, Reading::WRONG_ID_NOW_AND_THEN},
            {"the HP are never read right", 119.88, 0.03, 2, Reading::WRONG_HP_ALWAYS},
            {"the ID of the shiny one is read wrong", 119.88, 0.03, 2, Reading::WRONG_ID_OF_THE_SHINY},
            {"the HP of the shiny one", 119.88, 0.03, 2, Reading::WRONG_HP_OF_THE_SHINY},
            {"the nature of the shiny one", 119.88, 0.03, 2, Reading::WRONG_NATURE_OF_THE_SHINY},
        }){
            int most = 0;
            double all_minutes = 0;
            for (uint32_t seed = 1; seed <= GAMES; seed++){
                double minutes = 0;
                const int tries = hunt(
                    MadeUpGame{seed * 0x9e3779b9, speed, late, at_once, std::mt19937(seed)}, -1, 900, reading, minutes
                );
                check(tries > 0, std::string(name) + ": game " + std::to_string(seed) + " gives " + std::to_string(tries));
                most = std::max(most, tries);
                all_minutes += minutes;
            }
            logger.log(
                std::string(name) + ": " + std::to_string(all_minutes / GAMES) + " minutes, " + std::to_string(most)
                + " tries at most"
            );
        }

        //  One with a nature.
        double minutes = 0;
        const int modest = hunt(MadeUpGame{0x31415926, 119.88, 0.03, 2, std::mt19937(5)}, 15, 7200, Reading::RIGHT, minutes);
        check(modest > 0, "a Modest one: " + std::to_string(modest));
        logger.log("Modest: " + std::to_string(modest) + " tries, " + std::to_string(minutes) + " minutes");

        //  Tries of games in which it once went wrong: seconds, and steps from
        //  the first one.
        using Tries = std::vector<std::pair<double, uint32_t>>;
        auto after = [&](uint32_t base, const Tries& tries, Reading reading, Outcome& outcome){
            XdEeveeHunt ret(shiny_one(-1), 10800);
            for (const auto& [wait, steps] : tries){
                ret.next();
                outcome = ret.add(wait, read_made_up(xd_new_game(xd_rng_advance(base, steps)), reading, 1)).outcome;
            }
            return ret;
        };
        Outcome outcome = Outcome::LEARNING;
        XdEeveeHunt::Plan plan = after(
            0xad7a60b8, {{6, 0}, {175.228, 20288}, {175.219, 20288}, {175.215, 20288}, {175.211, 20288}, {175.209, 20288}},
            Reading::RIGHT, outcome
        ).next();
        check(plan.target && plan.wait < 1200, "four steps a picture, and five times the same one: " + std::to_string(plan.wait));
        plan = after(
            0xb95f6701, {{6, 0}, {105.87, 11972}, {105.86, 11972}, {105.85, 11972}, {105.83, 11968}, {105.82, 11968}, {30, 2876}, {45, 4676}},
            Reading::RIGHT, outcome
        ).next();
        check(plan.target && plan.wait > 1200 && plan.wait < 2400, "none in the first twenty minutes: " + std::to_string(plan.wait));
        after(
            0xee95717c, {{6, 0}, {21, 1800}, {36, 3596}, {24.437, 2216}, {24.404, 2210}, {24.412, 2208}, {39.412, 4006}},
            Reading::WITHOUT_STATS, outcome
        );
        check(outcome == Outcome::FITS, "two that look the same, close together");

        //  The European version.
        for (Reading reading : {Reading::RIGHT, Reading::WITHOUT_STATS}){
            MadeUpGame europe{0x27182818, 0.5, 0.03, 1, std::mt19937(7)};
            XdEeveeHunt still(shiny_one(-1), 600);
            outcome = Outcome::LEARNING;
            for (int c = 0; c < 6 && outcome != Outcome::STANDS_STILL; c++){
                const double wait = still.next().wait;
                outcome = still.add(wait, read_made_up(europe.play(wait), reading, 0)).outcome;
            }
            check(outcome == Outcome::STANDS_STILL, "a generator that stands still is noticed");
        }

        //  What cannot be.
        XdEeveeSeen wrong;
        wrong.stats = {{31, 17, 17, 17, 18, 16}};
        XdEeveeHunt other(shiny_one(-1), 600);
        check(other.add(6, wrong).outcome == Outcome::IMPOSSIBLE, "nothing without the ID");
        wrong.trainer_id = 12345;
        wrong.stats[1] = 99;
        check(other.add(6, wrong).outcome == Outcome::IMPOSSIBLE, "stats that cannot be, and no nature");
        check(!other.next().target, "and nothing is learned from them");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_PokemonXdEevee_TrainerId : public UnitTest{
public:
    Test_PokemonXdEevee_TrainerId()
        : UnitTest("AIPlaysAll::PokemonXdEevee - the waits lead to a wanted Trainer ID")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Outcome = XdEeveeHunt::Outcome;
        using Ids = std::vector<std::pair<uint16_t, uint16_t>>;
        auto wanted = [](Ids ids, bool shiny, int nature){
            XdWanted ret;
            ret.trainer_ids = std::move(ids);
            ret.shiny = shiny;
            ret.nature = nature;
            return ret;
        };
        auto about = [](double value, double expected){ return std::abs(value / expected - 1) < 1e-9; };

        //  How much of all new games is that?
        check(about(wanted({{777, 777}}, false, -1).share(), 1. / 65536), "one ID");
        check(about(wanted({{100, 199}, {150, 249}, {100, 100}}, false, -1).share(), 150. / 65536), "ranges that overlap");
        check(about(wanted({{0, 65535}}, true, 3).share(), 1. / 8192 / 25), "every ID, shiny, one nature");
        check(about(XdWanted().share(), 1), "everything");

        //  Tries until it is there. -1: out of reach.
        auto hunt = [&](
            MadeUpGame game, const XdWanted& what, double max_wait, Reading reading, double& minutes,
            XdEeveeHunt::Plan& last, std::vector<XdEeveeHunt::OtherId>& others
        ){
            XdEeveeHunt calculation(what, max_wait);
            minutes = 0;
            for (int tries = 1; tries <= 400; tries++){
                last = calculation.next();
                if (last.out_of_reach){
                    others = calculation.other_ids(5);
                    return -1;
                }
                if (last.wait < 4 || last.wait > max_wait || (last.target && !what.fits(*last.target))){
                    return -2;
                }
                minutes += (last.wait + 110) / 60;
                const XdEevee eevee = game.play(last.wait);
                const XdEeveeHunt::Result result = calculation.add(last.wait, read_made_up(eevee, reading, tries));
                const bool there = what.fits(eevee);
                if (result.outcome == Outcome::FOUND){
                    return there ? tries : -3;
                }
                //  A shiny one that comes before anything is known is not
                //  noticed. An ID always is, when it is read right.
                if (there && !what.shiny && reading == Reading::RIGHT){
                    return -4;
                }
            }
            return -5;
        };

        for (const auto& [name, what, at_once, reading] : {
            std::tuple<const char*, XdWanted, uint32_t, Reading>
            {"one ID, two steps a picture", wanted({{12345, 12345}}, false, -1), 2, Reading::RIGHT},
            {"one ID, four steps a picture", wanted({{12345, 12345}}, false, -1), 4, Reading::RIGHT},
            {"one ID, a wrong digit now and then", wanted({{12345, 12345}}, false, -1), 2, Reading::WRONG_ID_NOW_AND_THEN},
            {"three IDs", wanted({{777, 777}, {12345, 12345}, {54321, 54321}}, false, -1), 4, Reading::RIGHT},
            {"a range of a hundred", wanted({{10000, 10099}}, false, -1), 4, Reading::RIGHT},
            {"a range of a hundred, the HP are never read right", wanted({{10000, 10099}}, false, -1), 2, Reading::WRONG_HP_ALWAYS},
            {"a wide range", wanted({{10000, 19999}}, false, -1), 4, Reading::RIGHT},
            {"a range and a nature", wanted({{10000, 10099}}, false, 15), 2, Reading::RIGHT},
            {"a wide range and shiny", wanted({{10000, 19999}}, true, -1), 2, Reading::RIGHT},
            {"a nature alone", wanted({}, false, 3), 2, Reading::RIGHT},
        }){
            constexpr uint32_t GAMES = 3;
            int most = 0;
            double all_minutes = 0;
            for (uint32_t seed = 1; seed <= GAMES; seed++){
                double minutes = 0;
                XdEeveeHunt::Plan last;
                std::vector<XdEeveeHunt::OtherId> others;
                const int tries = hunt(
                    MadeUpGame{seed * 0x9e3779b9, 119.88, 0.03, at_once, std::mt19937(seed)}, what, 180 * 60, reading,
                    minutes, last, others
                );
                check(tries > 0, std::string(name) + ": game " + std::to_string(seed) + " gives " + std::to_string(tries));
                most = std::max(most, tries);
                all_minutes += minutes;
            }
            logger.log(
                std::string(name) + ": " + std::to_string(all_minutes / GAMES) + " minutes, " + std::to_string(most)
                + " tries at most"
            );
        }

        //  The game goes on by two steps, and in the next quarter of an hour
        //  this ID only lies between them.
        constexpr double MAX_WAIT = 900;
        const uint32_t loaded = 0x31415926;
        const uint32_t first = xd_rng_advance(loaded, 1051);
        std::map<uint16_t, std::array<int, 2>> comes;
        for (uint32_t steps = 0; steps < 110000; steps++){
            comes[xd_new_game(xd_rng_advance(first, steps)).trainer_id][steps % 2]++;
        }
        int odd_id = -1;
        for (const auto& [id, times] : comes){
            if (odd_id < 0 && id >= 20000 && times[0] == 0 && times[1] != 0){
                odd_id = id;
            }
        }
        double minutes = 0;
        XdEeveeHunt::Plan last;
        std::vector<XdEeveeHunt::OtherId> others;
        int tries = hunt(
            MadeUpGame{loaded, 119.88, 0.03, 2, std::mt19937(3)}, wanted({{(uint16_t)odd_id, (uint16_t)odd_id}}, false, -1),
            MAX_WAIT, Reading::RIGHT, minutes, last, others
        );
        check(tries == -1 && last.at_once == 2 && last.passed_over > 0, "only between the steps: " + std::to_string(tries));
        check(others.size() == 5, "five others: " + std::to_string(others.size()));
        logger.log("Only between the steps: known after " + std::to_string(minutes) + " minutes.");
        for (const XdEeveeHunt::OtherId& other : others){
            check(other.trainer_id != odd_id && other.wait >= 4 && other.wait <= MAX_WAIT, "another one within reach");
            check(comes[other.trainer_id][0] != 0, "that comes: " + std::to_string(other.trainer_id));
            check(std::abs(other.trainer_id - odd_id) < 200, "and is close: " + std::to_string(other.trainer_id));
        }
        if (!others.empty()){
            const uint16_t id = others[0].trainer_id;
            tries = hunt(
                MadeUpGame{loaded, 119.88, 0.03, 2, std::mt19937(4)}, wanted({{id, id}}, false, -1), MAX_WAIT,
                Reading::RIGHT, minutes, last, others
            );
            check(tries > 0, "and the closest one is found: " + std::to_string(tries));
        }

        //  One ID and a shiny Eevee: not within three hours, but there are IDs
        //  that have one.
        const XdWanted too_much = wanted({{12345, 12345}}, true, -1);
        tries = hunt(
            MadeUpGame{loaded, 119.88, 0.03, 2, std::mt19937(3)}, too_much, 180 * 60, Reading::RIGHT, minutes, last, others
        );
        check(tries == -1 && last.passed_over == 0 && minutes < 10, "one ID and shiny: " + std::to_string(tries));
        check(others.size() == 5, "five others with a shiny one: " + std::to_string(others.size()));
        for (const XdEeveeHunt::OtherId& other : others){
            logger.log("Shiny with ID " + std::to_string(other.trainer_id) + " after " + std::to_string(other.wait) + " seconds");
            check(other.wait <= 180 * 60, "within the longest wait");
        }
        XdEeveeHunt without_ids(shiny_one(-1), 180 * 60);
        check(without_ids.other_ids(5).empty(), "no other IDs without IDs");

        //  What is on the screen counts, whatever the calculation says.
        const XdEevee came = xd_new_game(0x12345678);
        const XdWanted this_id = wanted({{came.trainer_id, came.trainer_id}}, false, -1);
        XdEeveeHunt first_try(this_id, 600);
        XdEeveeHunt::Result result = first_try.add(6, read_made_up(came, Reading::RIGHT, 1));
        check(result.outcome == Outcome::FOUND && !result.read_differently, "in the first try");
        XdEeveeSeen only_id;
        only_id.trainer_id = came.trainer_id;
        XdEeveeHunt id_alone(this_id, 600);
        result = id_alone.add(6, only_id);
        check(result.outcome == Outcome::FOUND && result.read_differently, "only the ID could be read");
        XdEeveeHunt with_nature(wanted({{came.trainer_id, came.trainer_id}}, false, came.nature), 600);
        check(with_nature.add(6, only_id).outcome != Outcome::FOUND, "the nature is wanted too, and was not read");

        //  The European version, with an Eevee that four states give.
        const XdEeveeSeen same = read_made_up(xd_new_game(0x300d4045), Reading::RIGHT, 1);
        XdEeveeHunt europe(this_id, 600);
        check(europe.add(6, same).outcome == Outcome::LEARNING, "the first Eevee");
        check(europe.add(21, same).outcome == Outcome::STANDS_STILL, "the same one after another wait");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace

void add_tests_PokemonXdEevee(UnitTestDatabase& database){
    database.add<Test_PokemonXdEevee_Calculation>();
    database.add<Test_PokemonXdEevee_Hunt>();
    database.add<Test_PokemonXdEevee_TrainerId>();
}



}
}
