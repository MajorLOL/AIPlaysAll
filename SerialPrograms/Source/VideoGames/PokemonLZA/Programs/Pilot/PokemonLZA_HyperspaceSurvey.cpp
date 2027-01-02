/*  PokemonLZA - Hyperspace survey
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_CatchFight.h"
#include "PokemonLZA_HyperspaceSurvey.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

double seconds(WallDuration duration){
    return std::chrono::duration<double>(duration).count();
}

} // namespace


const char* to_string(HyperspaceOutcome outcome){
    switch (outcome){
    case HyperspaceOutcome::CLOCK_RAN_OUT:  return "the calories ran out";
    case HyperspaceOutcome::SURVEY_FULL:    return "the survey is full";
    case HyperspaceOutcome::KNOCKED_OUT:    return "the player was knocked out";
    case HyperspaceOutcome::LEFT:           return "left by the portal";
    case HyperspaceOutcome::LOST_TRACK:     return "nothing known showed any more, or it took too long";
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown end of a Hyperspace visit.");
}

const char* to_string(ArenaOutcome outcome){
    switch (outcome){
    case ArenaOutcome::CAUGHT:          return "the fight ended after a ball";
    case ArenaOutcome::CLOCK_RAN_OUT:   return "the calories ran out";
    case ArenaOutcome::LOST:            return "the fight was lost";
    case ArenaOutcome::NEVER_BEGAN:     return "there was nothing to fight";
    case ArenaOutcome::STUCK:           return "neither the arena nor the city came back";
    case ArenaOutcome::TIME_UP:         return "the fight took too long";
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown end of a fight in an arena.");
}


//
//  The clock
//

namespace{

//  A zone of five stars takes 10 calories a second.
constexpr double FASTEST_CLOCK = 10;
constexpr double SLOWEST_CLOCK = 0.5;

} // namespace


bool CalorieClock::follows(const Reading& before, const Reading& after){
    const double drop = before.calories - after.calories;
    return drop >= -5 && drop <= 10 + 1.2 * FASTEST_CLOCK * seconds(after.when - before.when);
}

void CalorieClock::read(int calories, WallClock now){
    constexpr size_t LOOKS_TO_BELIEVE = 3;
    const Reading reading{calories, now};
    if (m_last && follows(*m_last, reading)){
        m_last = reading;
        m_doubtful.clear();
        return;
    }
    if (!m_doubtful.empty() && !follows(m_doubtful.back(), reading)){
        m_doubtful.clear();
    }
    m_doubtful.push_back(reading);
    if (m_doubtful.size() >= (m_last ? LOOKS_TO_BELIEVE : 2)){
        m_first = m_doubtful.front();
        m_last = reading;
        m_doubtful.clear();
    }
}

double CalorieClock::rate() const{
    constexpr double ENOUGH_SECONDS = 5;
    if (!m_last || seconds(m_last->when - m_first->when) < ENOUGH_SECONDS){
        return FASTEST_CLOCK;
    }
    const double measured = (m_first->calories - m_last->calories) / seconds(m_last->when - m_first->when);
    return std::clamp(measured, SLOWEST_CLOCK, FASTEST_CLOCK);
}

std::optional<double> CalorieClock::left(WallClock now) const{
    if (!m_last){
        return std::nullopt;
    }
    return std::max(0.0, m_last->calories - rate() * seconds(now - m_last->when));
}

bool CalorieClock::ran_out(WallClock now) const{
    const std::optional<double> calories = left(now);
    return calories && *calories <= std::max(12.0, 4 * rate());
}


//
//  The panel
//

std::optional<SurveyWay> SurveyCount::Task::way() const{
    const auto most = std::max_element(raised.begin(), raised.end());
    return *most > 0 ? std::optional<SurveyWay>((SurveyWay)(most - raised.begin())) : std::nullopt;
}

namespace{

constexpr size_t NO_TASK = SIZE_MAX;
constexpr size_t MOST_ROWS = 6;

bool is_same_task(const HyperspaceTask& known, const HyperspaceTask& row){
    return row.need == known.need && row.done >= known.done && row.done <= row.need &&
        (row.points == known.points || row.points == 0 || known.points == 0);
}

} // namespace

//  As many rows as possible, in the order of the tasks; of those the way that
//  keeps them in their places, and then the one with the least new progress.
std::optional<std::vector<size_t>> SurveyCount::match(const std::vector<HyperspaceTask>& rows) const{
    struct Fit{
        size_t matched = 0;
        size_t moved = 0;
        int progress = 0;
    };
    const auto is_better = [](const Fit& a, const Fit& b){
        if (a.matched != b.matched){
            return a.matched > b.matched;
        }
        return a.moved != b.moved ? a.moved < b.moved : a.progress < b.progress;
    };
    Fit best;
    std::vector<size_t> best_tasks;
    std::vector<size_t> chosen(rows.size(), NO_TASK);
    const auto search = [&](const auto& self, size_t row, size_t from, const Fit& fit) -> void{
        if (row == rows.size()){
            if (is_better(fit, best)){
                best = fit;
                best_tasks = chosen;
            }
            return;
        }
        for (size_t c = from; c < m_tasks.size(); c++){
            const HyperspaceTask& task = m_tasks[c].task;
            if (is_same_task(task, rows[row])){
                chosen[row] = c;
                self(self, row + 1, c + 1, Fit{
                    fit.matched + 1, fit.moved + (task.row != rows[row].row), fit.progress + rows[row].done - task.done
                });
            }
        }
        chosen[row] = NO_TASK;
        self(self, row + 1, from, fit);
    };
    search(search, 0, 0, Fit());
    return best.matched > 0 ? std::optional(std::move(best_tasks)) : std::nullopt;
}

bool SurveyCount::can_be(int have) const{
    if (!m_have || m_tasks.empty()){
        return true;
    }
    int most = 0;
    for (const Task& task : m_tasks){
        if (task.task.points <= 0){
            return true;
        }
        most += task.task.points;
    }
    //  Points do not go away either.
    return have >= *m_have && have <= *m_have + most;
}

bool SurveyCount::is_news(const HyperspacePanel& panel) const{
    if ((panel.have && panel.have != m_have) || (panel.need && panel.need != m_need)){
        return true;
    }
    if (panel.full && !m_full){
        return true;
    }
    if (panel.tasks.empty() || panel.tasks.size() > MOST_ROWS){
        return false;
    }
    const std::optional<std::vector<size_t>> tasks = match(panel.tasks);
    if (!tasks){
        return true;
    }
    for (size_t row = 0; row < tasks->size(); row++){
        const size_t task = (*tasks)[row];
        if (task == NO_TASK || panel.tasks[row].done != m_tasks[task].task.done){
            return true;
        }
    }
    return false;
}

double SurveyCount::add(const HyperspacePanel& panel, std::optional<SurveyWay> way){
    constexpr double UNREAD_POINTS = 1000;
    double worth = 0;
    int paid = 0;       //  By the tasks that are done with this look.
    const auto raise = [&](Task& task, int done){
        const int more = done - task.task.done;
        if (more <= 0){
            return;
        }
        const double points = task.task.points > 0 ? task.task.points : UNREAD_POINTS;
        worth += points * more / task.task.need;
        if (way){
            task.raised[(size_t)*way] += more;
        }
        task.task.done = done;
        if (!task.open()){
            m_done++;
            m_task_points += task.task.points;
            paid += task.task.points;
        }
    };

    //  This many times, then it was the number before that was misread.
    constexpr size_t TIMES_TO_BELIEVE = 3;
    int more_points = 0;
    if (!panel.have || panel.have == m_have){
        m_odd_times = 0;
    }else if (!m_have || !m_first_have){
        m_first_have = panel.have;
        m_have = panel.have;
    }else if (can_be(*panel.have)){
        more_points = *panel.have - *m_have;
        m_have = panel.have;
        m_odd_times = 0;
    }else{
        m_odd_times = panel.have == m_odd_have ? m_odd_times + 1 : 1;
        m_odd_have = panel.have;
        if (m_odd_times >= TIMES_TO_BELIEVE){
            m_first_have = *panel.have - (*m_have - *m_first_have);
            m_have = panel.have;
            m_odd_times = 0;
        }
    }
    m_need = panel.need ? panel.need : m_need;
    m_rows = panel.rows;
    m_share = panel.share;
    m_full |= panel.full;
    if (panel.full && m_have && m_need && *m_have < *m_need){
        more_points = *m_need - *m_have;
        m_have = m_need;
    }

    if (panel.tasks.size() > MOST_ROWS){
        return more_points;
    }
    //  Without rows all tasks are missing ones.
    const std::optional<std::vector<size_t>> matched =
        panel.tasks.empty() ? std::vector<size_t>() : match(panel.tasks);
    if (!matched){
        //  The first look, or other tasks than before.
        m_tasks.clear();
        for (const HyperspaceTask& row : panel.tasks){
            if (row.need > 0){
                m_tasks.emplace_back(Task{.task = row});
            }
        }
        return more_points;
    }

    std::vector<bool> seen(m_tasks.size(), false);
    std::vector<HyperspaceTask> strangers;
    for (size_t row = 0; row < matched->size(); row++){
        const HyperspaceTask& now = panel.tasks[row];
        const size_t index = (*matched)[row];
        if (index == NO_TASK){
            strangers.emplace_back(now);
            continue;
        }
        seen[index] = true;
        Task& task = m_tasks[index];
        task.task.points = now.points > 0 ? now.points : task.task.points;
        task.task.row = now.row;
        raise(task, now.done);
    }
    for (size_t c = 0; c < seen.size(); c++){
        Task& task = m_tasks[c];
        if (seen[c]){
            continue;
        }
        //  A task may leave the panel once it is done.
        if (task.open() && task.task.points > 0 && task.task.points <= more_points - paid){
            raise(task, task.task.need);
        }else if (!strangers.empty() && panel.tasks.size() == m_tasks.size()){
            task = Task{.task = strangers.front()};
            strangers.erase(strangers.begin());
        }
    }
    for (const HyperspaceTask& row : strangers){
        if (row.need > 0 && m_tasks.size() < panel.tasks.size()){
            m_tasks.emplace_back(Task{.task = row});
        }
    }
    return worth > 0 ? worth : more_points;
}

bool SurveyCount::full() const{
    if (m_full || !m_have || !m_need || *m_need <= 0){
        return m_full;
    }
    //  A digit too few in the second number also makes it full: the bar itself
    //  tells, when it was seen.
    return *m_have >= *m_need && m_share.value_or(1) >= 0.9;
}

bool SurveyCount::all_done() const{
    return !m_tasks.empty() && m_tasks.size() >= m_rows && std::none_of(m_tasks.begin(), m_tasks.end(), [](const Task& task){ return task.open(); });
}

int SurveyCount::points() const{
    return m_have && m_first_have ? *m_have - *m_first_have : m_task_points;
}


//
//  The survey
//

namespace{

//  1.5 seconds: some 10 metres, about as far as a lock-on reaches.
constexpr Milliseconds STEP = 1500ms;
constexpr Milliseconds LOOK_AGAIN = 300ms;
//  A menu gets so many before a press: that would take its first row.
constexpr size_t LOOKS_AT_OPENING = 4;
//  Looks, however little time they take.
constexpr size_t MOST_LOOKS = 20000;

//  Out from the portal, to the right of where the camera looks on arrival.
constexpr double DIRECTIONS[] = {0, 45, -45, 90, -90, 135, -135, 180};


class Surveyor{
public:
    Surveyor(const HyperspaceHooks& hooks, const HyperspaceOptions& options)
        : m_hooks(hooks)
        , m_options(options)
        , m_start(hooks.now())
        , m_seen(m_start)
    {
        for (const double degrees : DIRECTIONS){
            m_directions.emplace_back(Direction{.degrees = degrees});
        }
    }

    HyperspaceVisit run();

private:
    struct Direction{
        double degrees = 0;
        size_t walks = 0;
        //  Walks since the last one that gave something.
        size_t in_vain = 0;
        double worth = 0;
        double seconds = 0;
    };
    enum class Over{
        NO,
        IN_CITY,
        BY_PORTAL,
        LOST,
        TIME,
    };
    struct Way{
        size_t tries = 0;
        size_t in_vain = 0;
    };

    void log(const std::string& line) const{
        if (m_hooks.log){
            m_hooks.log("[Hyperspace] " + line);
        }
    }

    //  Waits out what hides the game. False once the player is not in
    //  Hyperspace any more, or it has to end.
    bool still_here();
    //  There is a reason to do more than leave.
    bool more_to_do() const;
    bool wants_out() const;
    //  Reads the panel after `way`; returns what it was worth.
    double count(std::optional<SurveyWay> way);
    bool worth(SurveyWay way);
    //  An open task was seen to need it.
    bool is_known(SurveyWay way) const;

    Direction& choose();
    void walk(Direction& direction);
    HyperspaceRun run_on(double degrees, Milliseconds duration);
    //  True when it came past what is in the way.
    bool around();
    //  They return whether there was something.
    bool happened(HyperspaceRun ran);
    bool fight(bool defend);
    bool throw_ball();
    void strike();
    bool pick_up();
    bool back_to_portal();
    void leave();
    HyperspaceVisit finish();

private:
    const HyperspaceHooks& m_hooks;
    const HyperspaceOptions& m_options;
    HyperspaceVisit m_visit;

    const WallClock m_start;
    //  Hyperspace showed for sure, or after that a battle went on.
    WallClock m_seen;
    std::optional<WallClock> m_last_look;
    bool m_ever_seen = false;
    size_t m_looks = 0;
    Over m_over = Over::NO;
    WallClock m_gone;

    CalorieClock m_clock;
    SurveyCount m_count;
    std::optional<WallClock> m_all_done;
    std::optional<WallClock> m_leave_again;

    std::vector<Direction> m_directions;
    size_t m_last_direction = 0;
    //  From wherever the player is, when the way back did not work.
    Direction m_adrift{.degrees = 110};
    bool m_at_portal = true;
    size_t m_returns_in_vain = 0;
    //  The button there leads out of Hyperspace.
    size_t m_runs_near_portal = 0;
    //  Runs that go past an A button.
    size_t m_runs_past_prompts = 0;
    bool m_right = true;

    std::array<Way, SURVEY_WAYS> m_ways;
    size_t m_next_move = 0;
    std::optional<size_t> m_good_move;
    size_t m_good_move_in_vain = 0;
    size_t m_first_balls_in_vain = 0;
    size_t m_walks_without_target = 0;
    //  All that the panel counted, in points, half tasks too.
    double m_worth = 0;
};


bool Surveyor::still_here(){
    //  The films on the way out take less.
    constexpr Milliseconds LOST_AFTER = 90s;
    constexpr size_t LOOKS_AT_THE_CITY = 3;
    constexpr Milliseconds UNSURE_FOR = 60s;
    //  Without one sure look from the start on.
    constexpr Milliseconds BLIND_FOR = 5min;
    //  Nothing was done since the last look.
    constexpr Milliseconds STILL_TRUE_FOR = 250ms;
    //  "You are challenged by ..." has no box and waits for a button.
    constexpr Milliseconds FADE_LIMIT = 1s;
    //  A text that no button takes away, with the clock running on: it is none.
    constexpr size_t MOST_TEXTS_OVER_DIAL = 6;

    const WallClock begin = m_hooks.now();
    if (m_over == Over::NO && m_last_look && begin - *m_last_look < STILL_TRUE_FOR && m_looks < MOST_LOOKS){
        m_looks++;
        return true;
    }
    m_last_look.reset();
    WallClock now = begin;
    size_t in_city = 0;
    size_t texts_over_dial = 0;
    size_t opening = 0;
    while (m_over == Over::NO){
        if (now - m_start > m_options.time_limit || m_looks++ >= MOST_LOOKS){
            m_over = Over::TIME;
            break;
        }
        const HyperspaceLook look = m_hooks.look();
        now = m_hooks.now();
        if (look.calories){
            m_clock.read(*look.calories, now);
        }
        switch (look.screen){
        case HyperspaceScreen::HYPERSPACE:
            m_seen = now;
            m_ever_seen = true;
            m_last_look = now;
            return true;
        case HyperspaceScreen::SOMEWHERE:
            in_city = 0;
            if (now - m_seen < (m_ever_seen ? UNSURE_FOR : BLIND_FOR)){
                return true;
            }
            //  A room in the city, or nothing reads in here.
            m_over = m_ever_seen ? Over::IN_CITY : Over::LOST;
            break;
        case HyperspaceScreen::CITY:
            if (++in_city >= LOOKS_AT_THE_CITY){
                m_over = Over::IN_CITY;
            }
            break;
        case HyperspaceScreen::DIALOG:
        case HyperspaceScreen::MENU:
        case HyperspaceScreen::TRY_AGAIN:
        case HyperspaceScreen::OPENING:
            in_city = 0;
            if (look.dial_shows() && ++texts_over_dial > MOST_TEXTS_OVER_DIAL){
                m_last_look = now;
                return true;
            }
            if (look.screen != HyperspaceScreen::OPENING || ++opening > LOOKS_AT_OPENING){
                m_hooks.dismiss();
            }
            break;
        case HyperspaceScreen::OTHER:
            in_city = 0;
            if (now - begin >= FADE_LIMIT){
                m_hooks.dismiss();
            }
            break;
        }
        if (m_over != Over::NO){
            break;
        }
        if (now - begin > LOST_AFTER){
            m_over = Over::LOST;
            break;
        }
        m_hooks.wait(LOOK_AGAIN);
        now = m_hooks.now();
    }
    m_gone = now;
    return false;
}

bool Surveyor::wants_out() const{
    const WallClock now = m_hooks.now();
    if (!m_hooks.leave || (m_leave_again && now < *m_leave_again)){
        return false;
    }
    return m_count.full() || (m_all_done && now - *m_all_done >= m_options.bonus_ball);
}

bool Surveyor::more_to_do() const{
    return m_over == Over::NO && !wants_out();
}

double Surveyor::count(std::optional<SurveyWay> way){
    constexpr size_t MOST_LOOKS_AT_PANEL = 4;
    double gained = 0;
    std::optional<HyperspacePanel> panel = m_hooks.panel();
    for (size_t looks = 1; panel && m_count.is_news(*panel) && looks < MOST_LOOKS_AT_PANEL; looks++){
        m_hooks.wait(200ms);
        std::optional<HyperspacePanel> again = m_hooks.panel();
        const bool same = again && again->have == panel->have && again->need == panel->need &&
            again->full == panel->full && again->tasks == panel->tasks;
        if (same){
            const size_t done = m_count.tasks_done();
            gained = m_count.add(*again, way);
            m_worth += gained;
            if (m_count.tasks_done() > done){
                log(std::format("{} tasks done, {} points so far.", m_count.tasks_done(), m_count.points()));
            }
            break;
        }
        panel = std::move(again);
    }
    if (!m_count.all_done()){
        //  A row that did not read before, or other tasks.
        m_all_done.reset();
    }else if (!m_all_done){
        m_all_done = m_hooks.now();
        log("All tasks are done.");
    }
    if (way){
        Way& tried = m_ways[(size_t)*way];
        tried.tries++;
        tried.in_vain = gained > 0 ? 0 : tried.in_vain + 1;
    }
    return gained;
}

bool Surveyor::worth(SurveyWay way){
    constexpr size_t TRIES_WITHOUT_DOUBT = 6;
    if (m_all_done){
        return way == SurveyWay::STRIKE || way == SurveyWay::PICK_UP;
    }
    if (m_count.tasks().empty()){
        return true;
    }
    bool unknown_way = false;
    for (const SurveyCount::Task& task : m_count.tasks()){
        if (!task.open()){
            continue;
        }
        if (task.way() == way){
            return true;
        }
        unknown_way = unknown_way || !task.way();
    }
    //  Still now and then: a try can fail.
    const Way& tried = m_ways[(size_t)way];
    return unknown_way && (tried.in_vain < TRIES_WITHOUT_DOUBT || m_visit.walks % 3 == 0);
}


bool Surveyor::is_known(SurveyWay way) const{
    return std::any_of(m_count.tasks().begin(), m_count.tasks().end(), [&](const SurveyCount::Task& task){
        return task.open() && task.way() == way;
    });
}

Surveyor::Direction& Surveyor::choose(){
    //  The Pokemon near the portal are back after every flight to it.
    Direction& last = m_directions[m_last_direction];
    if (last.walks > 0 && last.in_vain == 0){
        return last;
    }
    size_t best = 0;
    double best_rate = -1;
    for (size_t c = 0; c < m_directions.size(); c++){
        const Direction& direction = m_directions[c];
        if (direction.walks == 0){
            best = c;
            break;
        }
        const double rate = (direction.worth + 20) / (direction.seconds + 10) / (double)(1 + direction.in_vain);
        if (rate > best_rate){
            best = c;
            best_rate = rate;
        }
    }
    m_last_direction = best;
    return m_directions[best];
}

HyperspaceRun Surveyor::run_on(double degrees, Milliseconds duration){
    const bool stop_at_prompt = m_runs_near_portal == 0 && m_runs_past_prompts == 0;
    const HyperspaceRun ran = m_hooks.run(degrees, duration, stop_at_prompt);
    if (ran == HyperspaceRun::DONE){
        m_runs_near_portal -= m_runs_near_portal > 0;
        m_runs_past_prompts -= m_runs_past_prompts > 0;
    }
    return ran;
}

bool Surveyor::around(){
    //  First one side, then back past the middle to the other.
    constexpr Milliseconds ASIDE[] = {900ms, 1900ms, 3000ms};
    for (const Milliseconds aside : ASIDE){
        if (!still_here() || !more_to_do()){
            return false;
        }
        (void)happened(run_on(m_right ? 75 : -75, aside));
        if (!still_here() || !more_to_do()){
            return false;
        }
        const HyperspaceRun ran = run_on(0, STEP);
        (void)happened(ran);
        if (ran != HyperspaceRun::STUCK){
            return true;
        }
        m_right = !m_right;
    }
    return false;
}

bool Surveyor::happened(HyperspaceRun ran){
    if (!still_here()){
        return false;
    }
    switch (ran){
    case HyperspaceRun::TARGET:
        return fight(/*defend=*/false);
    case HyperspaceRun::PROMPT:
        return pick_up();
    case HyperspaceRun::DONE:
    case HyperspaceRun::STUCK:
        break;
    }
    return false;
}

void Surveyor::walk(Direction& direction){
    constexpr size_t STEPS = 9;
    constexpr size_t MORE_STEPS_EACH_TIME = 3;
    constexpr size_t MOST_STEPS = 24;
    //  Steps in a row with nothing.
    constexpr size_t DRY_STEPS = 5;
    constexpr double TOO_FAR = 110;
    constexpr double SAME_PLACE = 4;

    m_visit.walks++;
    const WallClock begin = m_hooks.now();
    const double worth_before = m_worth;
    //  Farther out each time that nearer by there was nothing.
    const size_t steps = std::min(MOST_STEPS, STEPS + MORE_STEPS_EACH_TIME * direction.in_vain);
    const size_t dry_steps = std::min(steps, DRY_STEPS + 2 * direction.in_vain);
    m_runs_near_portal = m_at_portal ? 2 : 0;
    log(std::format("Walk {}: {:.0f} degrees{}.", m_visit.walks, direction.degrees, m_at_portal ? " from the portal" : ""));

    if (direction.degrees != 0){
        (void)happened(run_on(direction.degrees, /*duration=*/500ms));
        m_hooks.look_ahead();
    }
    bool anything = false;
    std::optional<HyperspaceSpot> last_place;
    for (size_t step = 0, dry = 0; step < steps; step++){
        //  A task needs Pokemon, and near the portal there are new ones.
        const bool for_pokemon = is_known(SurveyWay::FIGHT) || is_known(SurveyWay::BALL);
        if (dry >= (for_pokemon && anything ? 2 : dry_steps)){
            break;
        }
        if (!still_here() || !more_to_do()){
            break;
        }
        const double before = m_worth;
        const HyperspaceRun ran = run_on(0, STEP);
        bool something = happened(ran);
        if (something){
            m_hooks.look_ahead();
        }
        if (ran == HyperspaceRun::STUCK && !around()){
            break;
        }
        //  Most of them hit nothing.
        const size_t every = is_known(SurveyWay::STRIKE) ? 1 : for_pokemon ? 4 : 2;
        if ((step + 1) % every == 0 && more_to_do()){
            strike();
        }
        something = something || m_worth > before;
        anything = anything || something;
        dry = something ? 0 : dry + 1;

        if (m_hooks.place && dry > 0 && dry % 3 == 0 && more_to_do()){
            const std::optional<HyperspaceSpot> place = m_hooks.place();
            if (place && std::hypot(place->right, place->down) > TOO_FAR){
                break;
            }
            const bool same_place = place && last_place &&
                std::hypot(place->right - last_place->right, place->down - last_place->down) < SAME_PLACE;
            if (same_place && !around()){
                break;
            }
            last_place = place;
        }
    }
    if (!anything && m_visit.walks % 3 == 1 && still_here() && more_to_do() && m_hooks.look_around() && still_here()){
        anything = fight(/*defend=*/false);
    }
    m_walks_without_target = anything ? 0 : m_walks_without_target + 1;
    if (m_walks_without_target > 0 && m_hooks.send_out && still_here()){
        //  With nobody out nothing can be locked on to.
        m_hooks.send_out();
    }

    direction.walks++;
    direction.worth += m_worth - worth_before;
    direction.in_vain = m_worth > worth_before ? 0 : direction.in_vain + 1;
    direction.seconds += seconds(m_hooks.now() - begin);
}

bool Surveyor::fight(bool defend){
    constexpr Milliseconds LIMIT = 60s;
    //  The next Pokemon of a Trainer takes a moment to come out.
    constexpr Milliseconds LIMIT_TRAINER = 150s;
    constexpr size_t MOST_BALLS_AT_ONE = 3;
    //  At one that stands there unhurt and has not seen the player.
    constexpr size_t FIRST_BALLS_IN_VAIN = 3;

    const bool catches = !m_options.battle_zone;
    if (!defend && !worth(SurveyWay::FIGHT) && !(catches && worth(SurveyWay::BALL))){
        return false;
    }
    m_visit.fights++;
    const auto balls_left = [&]{
        return catches && m_visit.balls_thrown < m_options.most_balls && worth(SurveyWay::BALL);
    };
    size_t balls = 0;
    if (!defend && m_first_balls_in_vain < FIRST_BALLS_IN_VAIN && balls_left()){
        balls++;
        const bool caught = throw_ball();
        m_first_balls_in_vain = caught ? 0 : m_first_balls_in_vain + 1;
        if (caught){
            return true;
        }
    }
    bool ball_just_now = balls > 0;

    const WallClock end = m_hooks.now() + (m_options.battle_zone ? LIMIT_TRAINER : LIMIT);
    const size_t most_misses = m_options.battle_zone ? 4 : 2;
    bool sent_out = false;
    size_t hits = 0;
    size_t hits_since_ball = 0;
    size_t misses = 0;
    while (still_here() && m_hooks.now() < end){
        if (hits_since_ball > 0 && balls < MOST_BALLS_AT_ONE && m_hooks.is_weak && balls_left() && m_hooks.is_weak()){
            hits_since_ball = 0;
            balls++;
            if (throw_ball()){
                return true;
            }
            ball_just_now = true;
            continue;
        }
        const bool after_ball = std::exchange(ball_just_now, false);
        if (m_hooks.attack()){
            if (m_ever_seen){
                m_seen = m_hooks.now();     //  A battle may hide the dial.
            }
            hits++;
            hits_since_ball++;
            misses = 0;
            continue;
        }
        misses++;
        if (!still_here()){
            break;
        }
        if (after_ball && count(SurveyWay::BALL) > 0){
            //  The panel takes a moment to count a catch.
            m_visit.caught++;
            return true;
        }
        if (hits_since_ball > 0){
            //  It went down just now: it can be caught for some seconds.
            (void)count(SurveyWay::FIGHT);
            hits_since_ball = 0;
            if (balls_left() && balls < MOST_BALLS_AT_ONE){
                balls++;
                if (throw_ball()){
                    return true;
                }
                ball_just_now = true;
                misses = 0;
                continue;
            }
        }
        if (misses >= most_misses){
            if (hits > 0 || sent_out || !m_hooks.send_out){
                break;
            }
            m_hooks.send_out();
            sent_out = true;
            misses--;
        }
    }
    return hits > 0 || balls > 0;
}

bool Surveyor::throw_ball(){
    (void)count(std::nullopt);
    m_hooks.throw_ball();
    m_visit.balls_thrown++;
    if (!still_here()){
        return false;
    }
    const bool caught = count(SurveyWay::BALL) > 0;
    m_visit.caught += caught;
    return caught;
}

void Surveyor::strike(){
    constexpr size_t MOVES = 4;
    constexpr size_t MOST_IN_A_ROW = 8;
    constexpr size_t GOOD_MOVE_IN_VAIN = 3;
    if (!worth(SurveyWay::STRIKE)){
        return;
    }
    for (size_t c = 0; c < MOST_IN_A_ROW && more_to_do(); c++){
        const size_t move = m_good_move ? *m_good_move : m_next_move++ % MOVES;
        m_hooks.strike(move);
        if (!still_here()){
            return;
        }
        if (count(SurveyWay::STRIKE) > 0){
            //  There may be more of it.
            m_good_move = move;
            m_good_move_in_vain = 0;
            continue;
        }
        if (m_good_move && ++m_good_move_in_vain >= GOOD_MOVE_IN_VAIN){
            m_good_move.reset();
            m_good_move_in_vain = 0;
        }
        return;
    }
}

bool Surveyor::pick_up(){
    m_hooks.pick_up();
    if (!still_here()){
        return false;
    }
    const bool good = count(SurveyWay::PICK_UP) > 0;
    //  The same button may show again: somebody to talk to, or a ladder.
    m_runs_past_prompts = good ? 1 : m_ways[(size_t)SurveyWay::PICK_UP].in_vain < 6 ? 2 : 6;
    return good;
}

bool Surveyor::back_to_portal(){
    constexpr size_t TRIES = 3;
    //  Each try takes seconds: not after every walk when it never works.
    constexpr size_t ASK_EVERY = 4;
    if (m_returns_in_vain >= TRIES && m_visit.walks % ASK_EVERY != 0){
        return false;
    }
    const size_t tries = m_returns_in_vain == 0 ? TRIES : 1;
    for (size_t c = 0; c < tries && still_here(); c++){
        //  The last seconds are not for a flight.
        if (const std::optional<double> left = m_clock.left(m_hooks.now()); left && *left < 5 * m_clock.rate()){
            return false;
        }
        if (m_hooks.to_portal()){
            m_returns_in_vain = 0;
            return still_here();
        }
        if (!still_here()){
            return false;
        }
        //  Something is after the player, or the map did not open.
        (void)fight(/*defend=*/true);
    }
    if (m_over == Over::NO){
        m_returns_in_vain++;
        log("No way back to the portal: on from here.");
    }
    return false;
}

void Surveyor::leave(){
    m_hooks.wait(1s);
    (void)count(std::nullopt);
    if (!wants_out()){
        return;
    }
    log(m_count.full() ? "The survey is full: back to the city." : "No task is left: back to the city.");
    if (m_hooks.leave()){
        m_gone = m_hooks.now();
        m_over = Over::BY_PORTAL;
        return;
    }
    if (still_here()){
        (void)fight(/*defend=*/true);
    }
    //  From another place then.
    m_leave_again = m_hooks.now() + 20s;
    m_at_portal = false;
}

HyperspaceVisit Surveyor::run(){
    if (still_here()){
        (void)count(std::nullopt);
        if (m_hooks.send_out){
            m_hooks.send_out();
        }
    }
    while (still_here()){
        (void)count(std::nullopt);
        if (wants_out()){
            leave();
            continue;
        }
        if (m_at_portal){
            walk(choose());
        }else{
            m_adrift.degrees = -m_adrift.degrees;
            walk(m_adrift);
        }
        m_at_portal = more_to_do() && back_to_portal();
    }
    return finish();
}

HyperspaceVisit Surveyor::finish(){
    m_visit.in_city = m_over == Over::IN_CITY || m_over == Over::BY_PORTAL;
    m_visit.points = m_count.points();
    m_visit.tasks_done = m_count.tasks_done();
    m_visit.have = m_count.have();
    m_visit.need = m_count.need();
    if (const std::optional<double> left = m_clock.left(m_gone)){
        m_visit.calories_left = (int)*left;
    }
    if (m_count.full()){
        m_visit.outcome = HyperspaceOutcome::SURVEY_FULL;
    }else if (m_over == Over::BY_PORTAL){
        m_visit.outcome = HyperspaceOutcome::LEFT;
    }else if (m_over == Over::IN_CITY){
        m_visit.outcome = !m_clock.known() || m_clock.ran_out(m_gone) ? HyperspaceOutcome::CLOCK_RAN_OUT : HyperspaceOutcome::KNOCKED_OUT;
    }
    log(std::format(
        "Over: {}. {} points, {} tasks, {} walks, {} fights, {} balls.", to_string(m_visit.outcome),
        m_visit.points, m_visit.tasks_done, m_visit.walks, m_visit.fights, m_visit.balls_thrown
    ));
    return m_visit;
}

} // namespace


HyperspaceVisit survey_hyperspace(const HyperspaceHooks& hooks, const HyperspaceOptions& options){
    return Surveyor(hooks, options).run();
}


//
//  The arena of a Rogue Mega Pokemon
//

ArenaVisit fight_in_arena(const ArenaHooks& hooks, const ArenaOptions& options){
    constexpr Milliseconds LOOK_AGAIN_IN = 300ms;
    //  The film of the Mega Evolution, or of a catch with its texts.
    constexpr Milliseconds FILM_LIMIT = 90s;
    //  What shows longer may wait for a button, such as the screen of a catch.
    constexpr Milliseconds FADE_LIMIT = 1s;
    //  After a ball the game shows what was caught: that hides the arena longer
    //  than the ball itself may.
    constexpr Milliseconds CATCH_SHOWS = 1500ms;
    constexpr size_t STEPS_TO_IT = 20;
    constexpr size_t TURNS_AT_BONUS_BALL = 5;

    ArenaVisit visit;
    CalorieClock clock;
    HyperspaceScreen screen = HyperspaceScreen::OTHER;
    const WallClock start = hooks.now();
    WallClock gone = start;
    size_t looks = 0;
    size_t balls_in_vain = 0;
    bool caught = false;
    //  The same as after a catch, but then an attack landed.
    bool film_after_ball = false;
    //  The player got up to it.
    bool fighting = false;
    //  The dial showed since the arrival, and when it did last.
    bool arrived = false;
    WallClock last_dial = start;
    Milliseconds hidden_for = 0ms;

    const auto time_is_up = [&]{
        return hooks.now() - start > options.time_limit || looks >= MOST_LOOKS || balls_in_vain >= options.balls_in_vain;
    };
    //  Waits for the arena, or for an end.
    const auto look = [&]{
        constexpr size_t LOOKS_AT_AN_END = 3;
        constexpr size_t MOST_TEXTS_OVER_DIAL = 20;
        constexpr size_t MOST_NOES = 3;
        //  Without the dial: the fall of the player and the film of a loss.
        constexpr Milliseconds LOSS_TAKES = 2500ms;
        const WallClock begin = hooks.now();
        WallClock dial_shown = begin;
        size_t at_an_end = 0;
        size_t texts_over_dial = 0;
        size_t opening = 0;
        size_t questions = 0;
        size_t noes = 0;
        bool text = false;
        hidden_for = 0ms;
        while (true){
            looks++;
            HyperspaceLook seen = hooks.look();
            const WallClock now = hooks.now();
            hidden_for = std::max(hidden_for, std::chrono::duration_cast<Milliseconds>(now - dial_shown));
            if (seen.calories){
                clock.read(*seen.calories, now);
            }
            if (seen.dial_shows()){
                dial_shown = now;
                last_dial = now;
                arrived = true;
            }
            text |= seen.screen == HyperspaceScreen::DIALOG && seen.rows == 0;
            const bool two_rows = seen.screen == HyperspaceScreen::DIALOG && seen.rows == 2;
            questions = two_rows ? questions + 1 : 0;
            if (two_rows && !seen.dial_shows()){
                //  "Retry" and "Give up", without the HP that was left, or the
                //  question at the portal whether to leave. That one comes before
                //  the fight, and "no" ends it. After a catch the story may ask
                //  something, but it says something first.
                const bool lost = caught ? !text : fighting || (arrived && now - last_dial >= LOSS_TAKES) || noes >= MOST_NOES;
                if (lost){
                    seen.screen = HyperspaceScreen::TRY_AGAIN;
                }
            }
            const bool end = seen.screen == HyperspaceScreen::CITY || seen.screen == HyperspaceScreen::TRY_AGAIN;
            at_an_end = end && seen.screen == screen ? at_an_end + 1 : (size_t)end;
            screen = seen.screen;
            //  A text that stays while the clock runs on is none.
            texts_over_dial += seen.dial_shows() && screen != HyperspaceScreen::HYPERSPACE;
            if (screen == HyperspaceScreen::HYPERSPACE || screen == HyperspaceScreen::SOMEWHERE || texts_over_dial > MOST_TEXTS_OVER_DIAL){
                return FightScreen::BATTLE;
            }
            if (at_an_end >= LOOKS_AT_AN_END){
                gone = at_an_end == LOOKS_AT_AN_END ? begin : gone;
                return FightScreen::OVERWORLD;
            }
            if (now - begin > FILM_LIMIT || looks >= MOST_LOOKS){
                return FightScreen::NOTHING;
            }
            if (screen == HyperspaceScreen::DIALOG && two_rows && !caught && noes < MOST_NOES){
                //  Not at the first look: "no" at the menu after a loss gives up.
                if (questions > 1){
                    noes++;
                    hooks.say_no();
                }
            }else if (screen == HyperspaceScreen::DIALOG || screen == HyperspaceScreen::MENU ||
                (screen == HyperspaceScreen::OPENING && ++opening > LOOKS_AT_OPENING) ||
                (screen == HyperspaceScreen::OTHER && now - begin >= FADE_LIMIT)
            ){
                hooks.press_on();
            }
            hooks.wait(LOOK_AGAIN_IN);
        }
    };

    const FightEnd end = fight_and_catch(CatchFightHooks{
        .wait_for_battle = [&]{
            for (size_t step = 0; step < STEPS_TO_IT && !time_is_up(); step++){
                if (look() != FightScreen::BATTLE){
                    return false;
                }
                if (hooks.step_closer()){
                    fighting = true;
                    return true;
                }
            }
            return false;
        },
        .look = [&]{
            return caught ? FightScreen::OVERWORLD : look();
        },
        .attack = [&]{
            if (!hooks.attack()){
                return false;
            }
            balls_in_vain = 0;
            film_after_ball = false;
            hooks.circle(visit.attacks++);
            return true;
        },
        .throw_ball = [&]{
            hooks.throw_ball();
            visit.balls_thrown++;
            balls_in_vain++;
        },
        .look_after_ball = [&]{
            const FightScreen after = look();
            if (after != FightScreen::BATTLE || hidden_for < CATCH_SHOWS){
                return after;
            }
            //  Back in the arena: with nothing there any more it was a catch.
            caught = !hooks.attack();
            if (!caught){
                film_after_ball = true;
                balls_in_vain = 0;
                visit.attacks++;
            }
            return caught ? FightScreen::OVERWORLD : FightScreen::BATTLE;
        },
        .wait_a_moment = [&]{
            hooks.wait(caught ? 300ms : 3000ms);
        },
        .time_is_up = time_is_up,
        .send_next = hooks.send_next,
        .lost = [&](bool after_ball){
            //  The attack may have been at the golden ball: that ends the mission.
            const bool perhaps_won = after_ball || film_after_ball;
            return !caught && (!perhaps_won || screen == HyperspaceScreen::TRY_AGAIN || clock.ran_out(gone));
        },
    }, options.misses_before_ball);

    const auto is_over = [&]{
        return screen == HyperspaceScreen::CITY || screen == HyperspaceScreen::TRY_AGAIN;
    };
    const auto lost = [&]{
        return clock.ran_out(gone) ? ArenaOutcome::CLOCK_RAN_OUT : ArenaOutcome::LOST;
    };
    switch (end){
    case FightEnd::AFTER_BALL:
    case FightEnd::GONE:
        visit.outcome = ArenaOutcome::CAUGHT;
        break;
    case FightEnd::LOST:
        visit.outcome = lost();
        break;
    case FightEnd::NEVER_BEGAN:
        visit.outcome = is_over() ? lost() : ArenaOutcome::NEVER_BEGAN;
        break;
    case FightEnd::STUCK:
        visit.outcome = ArenaOutcome::STUCK;
        break;
    case FightEnd::TIME_UP:
        //  It was down at the last of them, and did not get up again.
        visit.outcome = balls_in_vain >= options.balls_in_vain && visit.attacks > 0 ? ArenaOutcome::CAUGHT : ArenaOutcome::TIME_UP;
        break;
    }
    visit.saw_catch = caught;

    if (visit.outcome == ArenaOutcome::CAUGHT && !is_over() && hooks.strike_around){
        for (size_t turn = 0; turn < TURNS_AT_BONUS_BALL && looks < MOST_LOOKS; turn++){
            hooks.strike_around(turn);
            const FightScreen after = look();
            if (screen == HyperspaceScreen::TRY_AGAIN){
                visit.outcome = lost();     //  It was no catch.
                break;
            }
            if (after != FightScreen::BATTLE || hidden_for >= CATCH_SHOWS){
                visit.bonus_ball = after != FightScreen::NOTHING && !(is_over() && clock.ran_out(gone));
                break;
            }
        }
    }

    visit.try_again_shows = screen == HyperspaceScreen::TRY_AGAIN;
    visit.in_city = screen == HyperspaceScreen::CITY;
    if (const std::optional<double> left = clock.left(is_over() ? gone : hooks.now())){
        visit.calories_left = (int)*left;
    }
    if (hooks.log){
        hooks.log(std::format(
            "[Arena] Over: {}. {} attacks, {} balls.", to_string(visit.outcome), visit.attacks, visit.balls_thrown
        ));
    }
    return visit;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
