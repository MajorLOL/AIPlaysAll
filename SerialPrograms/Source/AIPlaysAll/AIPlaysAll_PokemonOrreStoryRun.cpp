/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: playing the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrreMtBattle.h"
#include "AIPlaysAll_PokemonOrreStoryRun.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace std::chrono_literals;


namespace{

//  Walking around for this long and not finding it: somebody else has to look.
constexpr auto SEARCH_LIMIT = 3min;
//  What was found after more legs than this is no way to remember.
constexpr size_t LONGEST_FOUND = 40;
//  At the end of a way: a little further, and A.
constexpr int NUDGES = 3;
constexpr uint32_t PRESS_MS = 120;

//  From the disc: less sure than this is not worth it.
constexpr double SURE_ENOUGH = 0.8;
//  Units of the room, on each axis: more than this and he can be behind a wall.
constexpr double LOST_ERROR = 16;

//  The counter where a climb of Mt. Battle begins.
const char* const MT_BATTLE = "D2_pc_1F";

const char* name_of(OrreDo what){
    switch (what){
    case OrreDo::NEW_GAME:  return "NEW_GAME";
    case OrreDo::GO:        return "GO";
    case OrreDo::TRAVEL:    return "TRAVEL";
    case OrreDo::TALK:      return "TALK";
    case OrreDo::USE:       return "USE";
    case OrreDo::STEP_ON:   return "STEP_ON";
    case OrreDo::WATCH:     return "WATCH";
    case OrreDo::BATTLE:    return "BATTLE";
    case OrreDo::HEAL:      return "HEAL";
    case OrreDo::SAVE:      return "SAVE";
    case OrreDo::BUY:       return "BUY";
    case OrreDo::PUZZLE:    return "PUZZLE";
    case OrreDo::TRAIN:     return "TRAIN";
    case OrreDo::BY_HAND:   return "BY_HAND";
    }
    return "";
}

//  Also after a lost battle in Colosseum, when it was done before.
bool always_again(const OrreStoryStep& step){
    switch (step.what){
    case OrreDo::GO:
    case OrreDo::TRAVEL:
    case OrreDo::HEAL:
    case OrreDo::SAVE:
    case OrreDo::PUZZLE:
        return true;
    default:
        return false;
    }
}
//  Then only the way there is walked, if it is known: the next way begins at its
//  end.
bool only_walk_again(const OrreStoryStep& step){
    switch (step.what){
    case OrreDo::TALK:
    case OrreDo::USE:
    case OrreDo::STEP_ON:
        return true;
    case OrreDo::BATTLE:
        return !step.comes;
    default:
        return false;
    }
}

//  The way is as long as what has to be done: at its end it is done.
bool is_done_at_the_end(const OrreStoryStep& step){
    return step.what == OrreDo::PUZZLE;
}

std::string goal_for_ai(const OrreStoryStep& step, OrreGame game){
    std::string ret = "You help with one step of the story of ";
    ret += game == OrreGame::XD ? "Pokemon XD" : "Pokemon Colosseum";
    ret += ". ";
    if (!step.room.empty()){
        ret += "The player is in " + orre_room_name(step.room) + ". ";
    }
    ret += "The step: " + step.label + ". " + step.hint + " ";
    switch (step.what){
    case OrreDo::GO:
        ret += "The goal is reached when the player has come into " + orre_room_name(step.to) + ".";
        break;
    case OrreDo::TRAVEL:
        ret += "The goal is reached when the player has arrived there over the map of Orre: " + step.to + ".";
        break;
    case OrreDo::BATTLE:
        ret += "Only walk there and talk. The goal is reached as soon as the battle begins: do not play it.";
        break;
    case OrreDo::SAVE:
        ret += "The goal is reached when the player stands in front of the PC.";
        break;
    default:
        ret += "The goal is reached when that is done and the player can walk again.";
        break;
    }
    ret += " Do nothing else of the story. Never save the game: the program does that.";
    return ret;
}
//  After an AI said that it got there, this still has to happen.
bool goes_on_after_ai(const OrreStoryStep& step){
    return step.what == OrreDo::BATTLE || step.what == OrreDo::SAVE;
}

std::string how_for_player(const OrreStoryStep& step, OrreGame game){
    std::string ret = step.hint;
    if (!step.moves.empty()){
        ret += " (" + step.moves + ")";
    }
    switch (step.what){
    case OrreDo::PUZZLE:
    case OrreDo::TRAIN:
    case OrreDo::BY_HAND:
        return ret + " When it is done, stand still, open the menu of the game (X) and close it again.";
    case OrreDo::SAVE:
        if (game == OrreGame::COLOSSEUM){
            return ret +
                " At the menu of the PC the program goes on by itself. If it cannot save, save the game yourself, and then "
                "open the menu of the game (X) and close it again.";
        }
        return ret +
            " Stand where you can walk, open the menu of the game (X) and close it again: then the program saves. "
            "If it cannot do that, save the game yourself, and do the same.";
    case OrreDo::TRAVEL:
        ret += " On the map the program goes on by itself.";
        break;
    case OrreDo::BUY:
        ret += " When the shop shows BUY and SELL, the program goes on by itself.";
        break;
    case OrreDo::BATTLE:
        ret += " In the battle the program goes on by itself.";
        break;
    default:
        ret += " Then stand still: the program goes on by itself.";
        break;
    }
    ret += " If it does not, or if this was done already, open the menu of the game (X) and close it again.";
    return ret;
}

}   //  namespace


std::string orre_step_name(const OrreStoryStep& step){
    std::string ret = std::string(name_of(step.what)) + " " + step.room;
    switch (step.what){
    case OrreDo::GO:
    case OrreDo::TRAVEL:
        return ret + " " + step.to;
    case OrreDo::HEAL:
    case OrreDo::SAVE:
        return ret;
    default:
        return ret + " " + step.label;
    }
}



//
//  Ways from the player's own disc
//

OrreWay orre_way_of_route(const OrreRoute& route, bool with_a){
    OrreWay ret;
    for (const OrreRoute::Move& move : route.moves){
        ret.emplace_back(OrreWayStep{move.x, move.y, move.ms, false});
    }
    if (route.press_a && !ret.empty()){
        //  Already on the way there: he talks as soon as he is close enough.
        OrreWayStep last = ret.back();
        const uint32_t part = std::min<uint32_t>(last.ms / 2, 400);
        ret.back().ms -= part;
        last.ms = PRESS_MS;
        last.a = true;
        ret.emplace_back(last);
        if (part > PRESS_MS){
            last.ms = part - PRESS_MS;
            last.a = false;
            ret.emplace_back(last);
        }
    }
    if (with_a){
        ret.emplace_back(OrreWayStep{0, 0, PRESS_MS, true});
    }
    return ret;
}

std::optional<OrreTarget> orre_target_of_step(const OrreStoryStep& step, const OrreRoom& room){
    auto person = [&](const std::string& name) -> std::optional<OrreTarget>{
        if (name.size() > 1 && name[0] == '#' && name.find_first_not_of("0123456789", 1) == std::string::npos && name.size() < 6){
            return OrreTarget::person(std::stoi(name.substr(1)));
        }
        const OrrePerson* found = nullptr;
        for (const OrrePerson& x : room.people){
            if (x.is_item || x.silent || x.name.empty() || !orre_same_words(x.name, name)){
                continue;
            }
            if (found){
                //  Which of them?
                return std::nullopt;
            }
            found = &x;
        }
        if (!found || found->wanders){
            return std::nullopt;
        }
        return OrreTarget::person(found->index);
    };
    auto only_event = [&](auto&& is_it) -> std::optional<OrreTarget>{
        const OrreEvent* found = nullptr;
        for (const OrreEvent& x : room.events){
            if (!is_it(x)){
                continue;
            }
            if (found){
                return std::nullopt;
            }
            found = &x;
        }
        return found ? std::optional<OrreTarget>(OrreTarget::event(found->id)) : std::nullopt;
    };

    switch (step.what){
    case OrreDo::GO:
        if (std::none_of(room.events.begin(), room.events.end(), [&](const OrreEvent& x){ return x.to == step.to; })){
            return std::nullopt;
        }
        return OrreTarget::way_out(step.to);
    case OrreDo::SAVE:
        return only_event([](const OrreEvent& x){ return x.pc; });
    case OrreDo::HEAL:
        return person("NURSE");
    case OrreDo::USE:
        if (step.who == "PC"){
            return only_event([](const OrreEvent& x){ return x.pc; });
        }
        if (step.who == "item"){
            const OrrePerson* found = nullptr;
            for (const OrrePerson& x : room.people){
                if (x.is_item && found){
                    return std::nullopt;
                }
                found = x.is_item ? &x : found;
            }
            return found ? std::optional<OrreTarget>(OrreTarget::person(found->index)) : std::nullopt;
        }
        return std::nullopt;
    case OrreDo::TALK:
    case OrreDo::BUY:
    case OrreDo::BATTLE:
        return step.who.empty() ? std::nullopt : person(step.who);
    default:
        return std::nullopt;
    }
}


OrreDiscWays::OrreDiscWays(
    Rooms rooms, const OrreMotionRules& rules, const OrreErrors& errors, std::function<void()> check
)
    : m_rooms(std::move(rooms))
    , m_rules(rules)
    , m_errors(errors)
    , m_check(std::move(check))
{}

std::optional<OrreWay> OrreDiscWays::find(const OrreStoryStep& step, std::string& why){
    m_end.reset();
    if (!m_at || m_at->room != step.room){
        why = "it is not known where the player stands";
        return std::nullopt;
    }
    if (m_at->error > LOST_ERROR){
        why = "it is not known well enough where the player stands";
        return std::nullopt;
    }
    const std::shared_ptr<const OrreRoom> room = m_rooms(step.room);
    if (!room){
        why = "the disc has no such room";
        return std::nullopt;
    }
    const std::optional<OrreTarget> target = orre_target_of_step(step, *room);
    if (!target){
        why = "the disc does not say where it is";
        return std::nullopt;
    }
    OrreErrors errors = m_errors;
    errors.start = std::max(errors.start, m_at->error);
    const OrreRoute route = OrreRouteFinder(*room, m_rules, errors, m_check).find(m_at->place, *target);
    if (!route.problem.empty()){
        why = route.problem;
        return std::nullopt;
    }
    if (route.reliability < SURE_ENOUGH){
        why = "no way is sure enough";
        return std::nullopt;
    }
    m_end = At{step.room, route.end, route.end_error};
    return orre_way_of_route(route, step.what != OrreDo::GO);
}
void OrreDiscWays::arrived(){
    m_at = std::exchange(m_end, std::nullopt);
}
void OrreDiscWays::entered(const std::string& from, const std::string& to){
    m_at.reset();
    m_end.reset();
    const std::shared_ptr<const OrreRoom> room = m_rooms(from);
    const std::shared_ptr<const OrreRoom> next = m_rooms(to);
    if (!room || !next){
        return;
    }
    int entry = -1;
    for (const OrreEvent& event : room->events){
        if (event.to != to){
            continue;
        }
        if (event.entry < 0 || (entry >= 0 && entry != event.entry)){
            //  A lift, or two doors: it is not known through which one he came.
            return;
        }
        entry = event.entry;
    }
    if (entry >= 0 && (size_t)entry < next->entries.size()){
        m_at = At{to, next->entries[(size_t)entry], m_errors.start};
    }
}



//
//  The story
//

struct OrreStoryRun::StepRun{
    StepRun(const OrreStoryStep& step, OrreGame game, const std::vector<DqWords>& favourites, WallClock now)
        : task(step, game, favourites, now)
        , last_look(now)
        , since(now)
    {}

    OrreStoryTask task;
    std::string key;
    std::vector<By> helpers;
    size_t at = 0;
    By by = By::NOBODY;
    //  How many of them walked.
    int used = 0;

    //  BOOK, DISC
    OrreWay way;
    size_t from = 0;
    int nudges = 0;
    //  The disc: he stands at the end of it.
    bool walked_all = false;

    //  SEARCH
    OrreWalk search;
    OrreWay legs;
    bool dark = false;

    WallClock last_look;
    WallClock since;
};


OrreStoryRun::OrreStoryRun(
    const OrreStory& story, OrreGame game, const OrreStoryPlan& plan,
    OrreStoryHost& host, OrreWayBook& book, OrreDiscWays* disc
)
    : m_game(game)
    , m_plan(plan)
    , m_host(host)
    , m_book(book)
    , m_disc(disc)
{
    const std::vector<const OrreStorySegment*> segments = story.segments();
    for (size_t segment = 0; segment < segments.size(); segment++){
        const std::vector<OrreStoryStep>& steps = segments[segment]->steps;
        for (size_t step = 0; step < steps.size(); step++){
            if (steps[step].what == OrreDo::GO){
                m_doors.emplace(steps[step].room, steps[step].to);
                m_doors.emplace(steps[step].to, steps[step].room);
            }
            if (OrreStoryPlace{segment, step} == plan.first){
                m_first = m_items.size();
            }
            if (segment <= plan.last_segment){
                m_items.emplace_back(Item{{segment, step}, &steps[step], step + 1 == steps.size()});
            }
        }
    }
    m_end = m_items.size();
}

bool OrreStoryRun::search_does_no_harm(const OrreStoryStep& step) const{
    //  Outside there are ways out everywhere.
    if (step.room.empty() || step.room.find("_out") != std::string::npos){
        return false;
    }
    switch (step.what){
    case OrreDo::GO:{
        //  Only where there is no wrong door.
        const auto doors = std::count_if(m_doors.begin(), m_doors.end(), [&](const auto& door){
            return door.first == step.room;
        });
        return doors == 1;
    }
    case OrreDo::TALK:
    case OrreDo::USE:
    case OrreDo::HEAL:
    case OrreDo::BUY:
    case OrreDo::BATTLE:
        return true;
    case OrreDo::SAVE:
        return m_game == OrreGame::COLOSSEUM;
    default:
        return false;
    }
}

std::vector<OrreStoryRun::By> OrreStoryRun::who_walks(const OrreStoryStep& step, const std::string& key, bool again) const{
    const bool known = m_book.find(key) != nullptr;
    std::vector<By> ret;
    if (again && !always_again(step)){
        if (known && only_walk_again(step)){
            ret.emplace_back(By::BOOK);
        }
        return ret;
    }
    //  What only the player or an AI can do is never the same twice.
    const bool by_hand = step.what == OrreDo::BY_HAND || step.what == OrreDo::TRAIN;
    if (known && !by_hand){
        ret.emplace_back(By::BOOK);
    }
    if (m_disc && !by_hand){
        ret.emplace_back(By::DISC);
    }
    if (search_does_no_harm(step) && m_book.worth_a_search(key)){
        ret.emplace_back(By::SEARCH);
    }
    if (m_plan.ai){
        ret.emplace_back(By::AI);
    }
    ret.emplace_back(By::PLAYER);
    return ret;
}

bool OrreStoryRun::next_one(const OrreStoryStep& step, StepRun& run, const std::string& why, bool not_a_way){
    if (!why.empty()){
        m_host.log(why, true);
        m_problem = why;
    }
    if (run.by == By::BOOK && !not_a_way && m_book.failed(run.key)){
        m_host.log("This way did not work twice in a row. It is forgotten, and learned again the next time.", true);
    }
    if (run.by == By::SEARCH && !not_a_way){
        m_book.searched_in_vain(run.key);
    }
    if (m_disc && run.used > 0){
        m_disc->lost();
    }
    run.dark = false;
    while (run.at < run.helpers.size()){
        run.by = run.helpers[run.at++];
        run.since = m_host.now();
        switch (run.by){
        case By::NOBODY:
            break;
        case By::BOOK:
            if (not_a_way){
                break;
            }
            run.way = *m_book.find(run.key);
            run.from = 0;
            run.nudges = 0;
            run.used++;
            m_host.log("The way is known.", false);
            return true;
        case By::DISC:{
            if (not_a_way || run.used > 0){
                break;
            }
            std::string problem;
            std::optional<OrreWay> way = m_disc->find(step, problem);
            if (!way){
                m_host.log("No way from the disc: " + problem + ".", false);
                break;
            }
            run.way = std::move(*way);
            run.from = 0;
            run.nudges = 0;
            run.used++;
            run.since = m_host.now();
            m_host.log("The way is worked out from the disc.", false);
            return true;
        }
        case By::SEARCH:
            if (not_a_way){
                break;
            }
            run.used++;
            run.search.begin(0);
            m_host.log("The way is not known. The program looks for it.", false);
            return true;
        case By::AI:{
            if (not_a_way && step.what == OrreDo::SAVE){
                //  It does not save.
                break;
            }
            m_host.log("The AI is asked: " + step.label + ".", false);
            bool played = false;
            const std::string problem = m_host.ai_plays(goal_for_ai(step, m_game), played);
            if (played){
                run.used++;
                m_counts.asked_ai++;
                if (m_disc){
                    m_disc->lost();
                }
            }
            if (!problem.empty()){
                m_host.log("The AI did not do it: " + problem, true);
                break;
            }
            if (goes_on_after_ai(step)){
                run.way.clear();
                run.from = 0;
                run.nudges = 0;
            }else{
                run.task.accept();
            }
            return true;
        }
        case By::PLAYER:
            run.used++;
            m_counts.asked_player++;
            m_host.ask_player(
                step.room.empty() ? step.label : step.label + " (" + orre_room_name(step.room) + ")",
                how_for_player(step, m_game)
            );
            run.task.others_play(m_host.now());
            run.last_look = m_host.now();
            return true;
        }
    }
    return false;
}

bool OrreStoryRun::walk_on(const OrreStoryStep& step, StepRun& run, bool again){
    switch (run.by){
    case By::NOBODY:
        return next_one(step, run, "", false);
    case By::PLAYER:
        return true;
    case By::SEARCH:{
        if (run.dark){
            return next_one(step, run, "The program walked out of the room.", false);
        }
        if (m_host.now() - run.since > SEARCH_LIMIT){
            return next_one(step, run, "The program did not find it.", false);
        }
        OrreWayStep leg;
        if (step.what == OrreDo::GO && run.legs.size() < 4){
            //  The door of a house is mostly at its front.
            leg = OrreWayStep{0, -1, 1200, false};
        }else{
            const OrreWalk::Leg next = run.search.next();
            leg = OrreWayStep{next.x(), next.y(), next.ms, false};
        }
        m_host.walk(leg);
        run.legs.emplace_back(leg);
        if (step.what != OrreDo::GO){
            const OrreWayStep a{0, 0, PRESS_MS, true};
            m_host.walk(a);
            run.legs.emplace_back(a);
        }
        return true;
    }
    case By::BOOK:
    case By::DISC:
    case By::AI:
        break;
    }

    if (run.from < run.way.size()){
        const size_t to = orre_way_part(run.way, run.from);
        while (run.from < to){
            const OrreWayStep& next = run.way[run.from++];
            if (orre_way_stop(next)){
                continue;
            }
            m_host.walk(next);
            if (m_host.was_dark()){
                //  Another room, or a battle: a look at the screen first.
                run.task.went_dark(m_host.now());
                run.dark = true;
                break;
            }
        }
        return true;
    }
    if (is_done_at_the_end(step) || (again && !always_again(step))){
        run.task.accept();
        return true;
    }
    if (run.nudges < NUDGES){
        run.nudges++;
        OrreWayStep last{0, 1, 0, false};
        for (const OrreWayStep& x : run.way){
            if (std::hypot(x.x, x.y) > 0.3){
                last = x;
            }
        }
        last.a = false;
        last.ms = step.what == OrreDo::GO ? 700 : 200;
        m_host.walk(last);
        if (step.what != OrreDo::GO){
            m_host.walk(OrreWayStep{0, 0, PRESS_MS, true});
        }
        return true;
    }
    return next_one(step, run, "The way did not lead there.", false);
}

void OrreStoryRun::read_level(const std::string& text){
    std::string name;
    m_level = std::max(m_level, read_orre_level(text, name));
}

void OrreStoryRun::learn_way(const OrreStoryStep& step, StepRun& run){
    OrreWay way;
    if (run.by == By::PLAYER){
        way = m_host.player_is_done();
    }
    if (run.used == 1){
        switch (run.by){
        case By::BOOK:
            m_book.worked(run.key);
            break;
        case By::DISC:
            way = std::move(run.way);
            break;
        case By::SEARCH:
            if (run.legs.size() <= LONGEST_FOUND){
                way = std::move(run.legs);
            }
            break;
        default:
            break;
        }
        const bool by_hand = step.what == OrreDo::BY_HAND || step.what == OrreDo::TRAIN;
        if (!way.empty() && !by_hand && run.by != By::BOOK){
            const std::string problem = m_book.learn(run.key, std::move(way));
            if (!problem.empty()){
                m_host.log("The way could not be saved: " + problem, true);
            }else if (m_book.find(run.key)){
                m_counts.learned++;
                m_host.log("The program knows this way now.", false);
            }
        }
    }
}

void OrreStoryRun::step_is_done(const OrreStoryStep& step, StepRun& run){
    m_counts.snagged += (uint32_t)run.task.snagged().size();
    m_have.insert(run.task.snagged().begin(), run.task.snagged().end());
    learn_way(step, run);

    if (m_disc){
        if (step.what == OrreDo::GO){
            m_disc->entered(step.room, step.to);
        }else if (run.used == 1 && run.by == By::DISC && run.nudges == 0 && run.walked_all){
            m_disc->arrived();
        }else if (run.used > 0 || step.what == OrreDo::WATCH || step.what == OrreDo::TRAVEL){
            m_disc->lost();
        }
    }
    m_after = orre_step_name(step);
}

OrreStoryRun::End OrreStoryRun::play_step(const OrreStoryStep& step, bool again){
    using Action = OrreStoryTask::Action;

    const std::string key = orre_step_name(step) + " < " + m_after;
    OrreStoryStep wanted = step;
    std::erase_if(wanted.snag, [&](const std::string& pokemon){ return m_have.contains(pokemon); });
    StepRun run(wanted, m_game, m_plan.favourites, m_host.now());
    run.key = key;
    run.task.battles_before(m_trainers_before);
    run.helpers = who_walks(step, key, again);
    if (run.helpers.empty()){
        return End::SKIPPED;
    }
    m_problem.clear();

    auto stuck = [&](const std::string& why){
        if (run.by == By::PLAYER){
            m_host.player_is_done();
        }
        if (m_disc){
            m_disc->lost();
        }
        if (step.optional){
            m_host.log(why + " The story can do without it, and goes on.", true);
            //  Nobody knows where he stands now.
            m_after = "not " + orre_step_name(step);
            return End::SKIPPED;
        }
        m_problem = why;
        return End::STUCK;
    };

    while (true){
        if (m_host.was_dark()){
            run.task.went_dark(m_host.now());
            run.dark = true;
        }
        const OrreStoryTask::Seen seen = m_host.look(run.task.reads_all(), run.task.reads_above());
        const WallClock now = m_host.now();
        read_level(seen.look.text);
        if (run.by == By::PLAYER && m_host.player_played()){
            run.task.others_played(now);
        }
        //  (Later the way has another owner.)
        run.walked_all = run.from >= run.way.size();
        const OrreStoryTask::Next next = run.task.next(seen, now);
        for (const std::string& remark : run.task.remarks()){
            m_host.log(remark, false);
        }
        if (run.task.in_battle()){
            run.dark = false;
        }
        if ((run.by == By::PLAYER || run.by == By::NOBODY) && run.task.busy()){
            //  (Also before he is asked for the next step: he can be on his way.)
            m_host.player_was_busy(run.last_look, now);
        }
        run.last_look = now;

        switch (next.action){
        case Action::PRESS:
            m_host.press(next.step, seen.look, run.task.in_battle());
            break;
        case Action::WALK:
            if (!walk_on(step, run, again)){
                return stuck(m_problem.empty() ? "The way is not known." : m_problem);
            }
            break;
        case Action::CHOOSE:
            run.task.chose(m_host.choose(next.words), m_host.now());
            break;
        case Action::MAP:
            run.task.chose(m_host.choose_on_map(next.words), m_host.now());
            break;
        case Action::SHOP:
            run.task.shopped(m_host.shop(step.items), m_host.now());
            break;
        case Action::THROW:{
            const std::string problem = m_host.throw_ball(run.task.second_target(), step.ball);
            if (!problem.empty()){
                m_host.log("No ball: " + problem + ".", true);
            }
            run.task.thrown(problem.empty(), m_host.now());
            break;
        }
        case Action::SAVE:
            run.task.saved(m_host.save(), m_host.now());
            break;
        case Action::TRY_MENU:
            run.task.menu_opened(m_host.menu_opens(), m_host.now());
            break;
        case Action::HELP:
            //  Nobody who only walks can help with that.
            if (run.by == By::PLAYER || !next_one(step, run, next.words, true)){
                return stuck(next.words);
            }
            break;
        case Action::DONE:
            step_is_done(step, run);
            return End::DONE;
        case Action::LOST:
            if (step.what == OrreDo::BATTLE){
                //  The way there was right.
                learn_way(step, run);
            }else if (run.by == By::PLAYER){
                m_host.player_is_done();
            }
            return End::LOST;
        case Action::STUCK:
            return stuck(next.words);
        }
    }
}

OrreStoryRun::End OrreStoryRun::train(const OrreStoryStep& step){
    if (m_level >= step.level){
        m_host.log("A Pokemon is level " + std::to_string(m_level) + " already.", false);
        return End::SKIPPED;
    }
    if (step.room == MT_BATTLE){
        //  Up to the counter, and then the climb.
        OrreStoryStep counter;
        counter.what = OrreDo::TALK;
        counter.room = step.room;
        counter.who = "RECEPTIONIST";
        counter.label = "The challenge of Mt. Battle";
        counter.hint = step.hint;
        counter.optional = step.optional;
        const End end = play_step(counter, false);
        if (end != End::DONE){
            return end;
        }
        const std::string problem = m_host.mt_battle(step.level);
        if (m_disc){
            m_disc->lost();
        }
        if (problem.empty()){
            m_level = std::max(m_level, step.level);
            m_after = orre_step_name(step);
            return End::DONE;
        }
        m_host.log("Mt. Battle: " + problem, true);
        m_after = "not " + orre_step_name(step);
    }
    return play_step(step, false);
}


std::string OrreStoryRun::play(const std::function<void(const Counts& counts)>& progress){
    //  The save before it.
    for (size_t c = m_first; c > 0; c--){
        const OrreStoryStep& step = *m_items[c - 1].step;
        if (m_plan.optional || !step.optional){
            m_after = orre_step_name(step);
            break;
        }
    }
    size_t at = m_first;
    size_t saved_at = m_first;
    std::string after_save = m_after;
    int level_at_save = 0;
    std::set<std::string> have_at_save;
    //  Up to here it was done before.
    size_t done = m_first;
    std::map<size_t, uint32_t> losses;

    while (at < m_end){
        const Item& item = m_items[at];
        const OrreStoryStep& step = *item.step;
        const bool again = at < done;
        if (step.optional && !m_plan.optional){
            at++;
            m_counts.segments += item.last_of_segment && !again;
            continue;
        }
        m_host.step_begins(item.place, step);
        const End end = step.what == OrreDo::TRAIN && !again ? train(step) : play_step(step, again);
        if (end != End::SKIPPED){
            m_trainers_before.clear();
        }else if (again && step.what == OrreDo::BATTLE && !step.who.empty()){
            m_trainers_before.emplace_back(step.who);
        }
        switch (end){
        case End::DONE:
        case End::SKIPPED:
            at++;
            if (!again){
                m_counts.steps += end == End::DONE;
                m_counts.segments += item.last_of_segment;
            }
            if (end == End::DONE && step.what == OrreDo::SAVE){
                saved_at = at;
                after_save = m_after;
                level_at_save = m_level;
                have_at_save = m_have;
                m_counts.saves++;
                m_host.saved(at < m_end ? m_items[at].place : OrreStoryPlace{item.place.segment + 1, 0});
            }
            break;
        case End::LOST:{
            m_counts.losses++;
            if (m_disc){
                m_disc->lost();
            }
            if (++losses[at] >= m_plan.most_losses){
                return "Lost " + std::to_string(losses[at]) + " times at " + step.label + ". The team needs more levels.";
            }
            m_host.log("The battle is lost. The story goes on from the last save.", true);
            const std::string problem = m_host.back_to_save();
            if (!problem.empty()){
                return "After a lost battle: " + problem + ".";
            }
            if (m_game == OrreGame::XD){
                m_after = after_save;
                m_level = level_at_save;
                m_have = have_at_save;
                done = saved_at;
            }else{
                //  The game chose the place.
                m_after = "lost, " + after_save;
                done = std::max(done, at);
            }
            at = saved_at;
            break;
        }
        case End::STUCK:
            return m_items[at].step->label + ": " + m_problem;
        }
        done = std::max(done, at);
        if (progress){
            progress(m_counts);
        }
    }
    return "";
}



//
//  Tests
//

namespace{

//  A few rooms with doors and people, and a clock. The "player" of it knows every
//  way: he walks there when he is asked to.
class SmallWorld : public OrreStoryHost{
public:
    struct Person{
        std::string name;
        double x = 0;
        double y = 0;
    };
    struct Door{
        std::string to;
        //  In this room, and where he stands in the other one.
        double x = 0;
        double y = 0;
        double to_x = 0;
        double to_y = 0;
    };
    struct Room{
        double width = 0;
        double height = 0;
        std::vector<Door> doors;
        std::vector<Person> people;
    };
    //  All that the game itself remembers.
    struct Memory{
        std::string room = "M1_pc_1F";
        double x = 10;
        double y = 12;
        std::set<std::string> beaten;
        std::set<std::string> bought;
    };

    SmallWorld(OrreGame game, int losses)
        : m_game(game)
        , m_losses(losses)
        , m_now(WallClock(1000s))
        , m_screen_since(m_now)
    {
        m_rooms["M1_pc_1F"] = {20, 16, {{"M1_out", 10, 0, 30, 30}}, {{"NURSE", 10, 14}, {"PC", 16, 14}}};
        m_rooms["M1_out"] = {60, 40, {{"M1_pc_1F", 30, 34, 10, 3}, {"M1_shop_1F", 50, 34, 8, 3}}, {
            {"MAYOR", 10, 20}, {"KOSS", 40, 10}, {"RIVAL", 52, 8}, {"STONE", 4, 4},
        }};
        m_rooms["M1_shop_1F"] = {16, 16, {{"M1_out", 8, 0, 50, 30}}, {{"CLERK", 3, 12}}};
        m_save = m_memory;
    }

    virtual WallClock now() override{ return m_now; }
    virtual void log(const std::string& text, bool warning) override{
        m_log += (warning ? "! " : "  ") + text + "\n";
    }
    virtual OrreStoryTask::Seen look(bool all, bool) override{
        if (m_helping){
            help();
        }
        OrreStoryTask::Seen seen;
        seen.dark = m_now < m_dark_until;
        if (!seen.dark){
            if (m_now < m_menu_until){
                seen.all = "POKEMON\nP*DA\nITEMS\nEXIT";
            }else if (!m_battle.empty()){
                if (m_turn == 0 && m_now - m_screen_since < 2s){
                    seen.look.text = m_battle + " would like\nto battle!";
                }else if (m_turn < 4){
                    seen.look.text = "ESPEON\nFIGHT ITEM\nPOKEMON CALL";
                    seen.look.chosen = 0;
                }else{
                    seen.look.text = m_loses ? "KEV has no more\nusable POKEMON!" : "HUNTER " + m_battle + " was\ndefeated!";
                }
            }else if (!m_pages.empty()){
                seen.look.text = m_pages.front();
                if (m_pages.front() == "SAVE"){
                    seen.look.text.clear();
                    seen.all = "ITEM STORAGE\nSAVE\nEXIT";
                }else if (m_pages.front() == "SHOP"){
                    seen.look.text.clear();
                    seen.all = "BUY\nSELL\nEXIT";
                }
            }
        }
        if (seen.all.empty()){
            seen.all = seen.look.text;
        }
        if (!all){
            seen.all.clear();
        }
        pass(250ms);
        return seen;
    }
    virtual bool was_dark() override{ return std::exchange(m_was_dark, false); }
    virtual void press(const OrreStep& step, const OrreLook&, bool) override{
        const bool a = step.press == OrrePress::A;
        const bool b = step.press == OrrePress::B;
        if (a || b){
            press_button(a);
        }
        pass(Milliseconds(step.wait_ms));
    }
    virtual void walk(const OrreWayStep& step) override{
        m_writes = false;
        m_walked += step.ms;
        move(step);
    }
    virtual bool choose(const std::string&) override{ return false; }
    virtual bool choose_on_map(const std::string&) override{ return false; }
    virtual bool menu_opens() override{
        pass(2s);
        return can_walk();
    }
    virtual std::string shop(const std::vector<std::pair<std::string, int>>& items) override{
        if (m_pages.empty() || m_pages.front() != "SHOP"){
            return "no shop is open";
        }
        for (const auto& [item, count] : items){
            m_memory.bought.insert(item);
        }
        m_pages.clear();
        pass(5s);
        return "";
    }
    virtual std::string throw_ball(bool, const std::string&) override{ return "there are no balls"; }
    virtual std::string save() override{
        if (m_game == OrreGame::COLOSSEUM && (m_pages.empty() || m_pages.front() != "SAVE")){
            return "no PC is open";
        }
        if (m_game == OrreGame::XD && !can_walk()){
            return "the menu did not open";
        }
        if (m_bad_saves > 0){
            m_bad_saves--;
            pass(3s);
            return "the Memory Card is full";
        }
        m_pages.clear();
        pass(5s);
        m_save = m_memory;
        return "";
    }
    virtual std::string mt_battle(int) override{ return "there is no mountain"; }
    virtual std::string back_to_save() override{
        m_writes = false;
        pass(10s);
        if (m_game == OrreGame::XD){
            m_memory = m_save;
        }else{
            m_memory.room = m_save.room;
            m_memory.x = 10;
            m_memory.y = 12;
        }
        m_battle.clear();
        m_pages.clear();
        m_was_dark = false;
        return can_walk() ? "" : "the player cannot walk";
    }
    virtual std::string ai_plays(const std::string& goal, bool& played) override{
        m_ai_goals += goal + "\n";
        played = m_ai_plays;
        return m_ai_plays ? "it got lost" : "there is no AI";
    }
    virtual bool player_played() override{ return m_helping; }

    virtual void ask_player(const std::string& what, const std::string&) override{
        m_asked += what + "\n";
        m_helping = m_player;
        m_talked = false;
        if (!std::exchange(m_writes, true)){
            m_recorder = OrreWayRecorder();
            m_recorder.input(m_now, 0, 0, false);
        }
    }
    virtual OrreWay player_is_done() override{
        m_helping = false;
        OrreWay ret = m_recorder.take(m_now);
        if (m_hurries && can_walk()){
            //  He does not wait until he is asked for the next step.
            m_recorder.input(m_now, 0, 1, false);
            move({0, 1, 400, false});
            m_recorder.input(m_now, 0, 0, false);
        }
        return ret;
    }
    virtual void player_was_busy(WallClock from, WallClock to) override{ m_recorder.busy(from, to); }

    virtual void step_begins(const OrreStoryPlace&, const OrreStoryStep& step) override{
        m_step = &step;
        m_steps += step.label + "\n";
    }
    virtual void saved(const OrreStoryPlace& next) override{ m_next = next; }

    const Memory& memory() const{ return m_memory; }

    std::string m_log;
    std::string m_steps;
    std::string m_asked;
    std::string m_wrong;
    uint64_t m_walked = 0;
    OrreStoryPlace m_next;
    //  Nobody is there.
    bool m_player = true;
    bool m_hurries = false;
    //  An AI is there, and does not find anything.
    bool m_ai_plays = false;
    std::string m_ai_goals;
    //  The game does not save for so many times.
    int m_bad_saves = 0;

private:
    bool can_walk() const{ return m_battle.empty() && m_pages.empty() && m_now >= m_dark_until; }
    void pass(Milliseconds time){
        for (Milliseconds c = 0ms; c < time; c += 10ms){
            m_now += 10ms;
            m_was_dark |= m_now < m_dark_until;
        }
    }

    //  Ten units a second. It stops in the dark, and where somebody stands.
    void move(const OrreWayStep& step){
        if (step.a){
            press_button(true);
        }
        for (uint32_t c = 0; c < step.ms; c += 10){
            pass(10ms);
            if (!can_walk()){
                if (m_now < m_dark_until){
                    return;
                }
                continue;
            }
            const Room& room = m_rooms.at(m_memory.room);
            m_memory.x = std::clamp(m_memory.x + step.x * 0.1, 1.0, room.width - 1);
            m_memory.y = std::clamp(m_memory.y + step.y * 0.1, 1.0, room.height - 1);
            for (const Door& door : room.doors){
                if (std::abs(m_memory.x - door.x) < 2 && std::abs(m_memory.y - door.y) < 1.5){
                    m_memory.x = door.to_x;
                    m_memory.y = door.to_y;
                    m_memory.room = std::string(door.to);
                    m_dark_until = m_now + 900ms;
                    return;
                }
            }
        }
    }

    void press_button(bool a){
        if (m_now < m_dark_until){
            return;
        }
        if (!m_battle.empty()){
            if (m_turn >= 4){
                end_battle();
            }else if (a && m_now - m_screen_since >= 2s){
                m_turn++;
                pass(8s);
            }
            return;
        }
        if (!m_pages.empty()){
            if (m_pages.front() == "SAVE" || m_pages.front() == "SHOP"){
                if (!a){
                    m_pages.clear();
                }
                return;
            }
            const std::string page = m_pages.front();
            m_pages.erase(m_pages.begin());
            if (m_pages.empty() && page.ends_with("battle me!")){
                m_battle = m_talks_to;
                m_turn = 0;
                m_screen_since = m_now;
                m_loses = m_battle == "RIVAL" && m_losses > 0;
            }
            return;
        }
        if (!a){
            return;
        }
        for (const Person& person : m_rooms.at(m_memory.room).people){
            if (std::hypot(person.x - m_memory.x, person.y - m_memory.y) > 3){
                continue;
            }
            m_talks_to = person.name;
            m_talked = true;
            if (person.name == "PC"){
                m_pages = {"KEV turned on the PC.", "SAVE"};
            }else if (person.name == "CLERK"){
                m_pages = {"Welcome to the shop.", "SHOP"};
            }else if (person.name == "KOSS" || person.name == "RIVAL"){
                m_pages = m_memory.beaten.contains(person.name)
                    ? std::vector<std::string>{"You are too strong for me."}
                    : std::vector<std::string>{"So you are here now.", "Come and battle me!"};
            }else{
                m_pages = {"I am the " + person.name + ".", "It is a nice town."};
            }
            return;
        }
    }
    void end_battle(){
        if (m_loses){
            m_losses--;
        }else{
            m_memory.beaten.insert(m_battle);
        }
        m_battle.clear();
        m_dark_until = m_now + 1500ms;
    }

    //  The player does a bit of what he was asked for.
    void help(){
        if (!m_battle.empty() || m_now < m_dark_until){
            return;
        }
        if (!m_pages.empty()){
            if (m_pages.size() != m_pages_read){
                //  He reads it first.
                m_pages_read = m_pages.size();
                return;
            }
            if (m_pages.front() == "SHOP"){
                m_memory.bought.insert("GREAT BALL");
                m_pages.clear();
            }else if (m_pages.front() == "SAVE"){
                m_save = m_memory;
                m_pages = {"The game was saved."};
            }else{
                m_recorder.input(m_now, 0, 0, true);
                press_button(true);
                pass(100ms);
                m_recorder.input(m_now, 0, 0, false);
            }
            return;
        }
        m_pages_read = 0;
        const Room& room = m_rooms.at(m_memory.room);
        double x = 0;
        double y = 0;
        bool found = false;
        const bool go = m_step->what == OrreDo::GO;
        if (go){
            if (m_memory.room != m_step->room){
                return;
            }
            for (const Door& door : room.doors){
                if (door.to == m_step->to){
                    x = door.x;
                    y = door.y;
                    found = true;
                }
            }
        }else{
            const std::string who = m_step->what == OrreDo::HEAL ? "NURSE" : m_step->who.empty() ? "STONE" : m_step->who;
            if (m_talked){
                if (m_step->what == OrreDo::BY_HAND){
                    m_menu_until = m_now + 1500ms;
                }
                m_helping = false;
                return;
            }
            for (const Person& person : room.people){
                if (person.name == who){
                    x = person.x;
                    y = person.y;
                    found = true;
                }
            }
        }
        if (!found){
            m_wrong += "The player cannot help with " + m_step->label + " in " + m_memory.room + ".\n";
            m_helping = false;
            return;
        }
        x -= m_memory.x;
        y -= m_memory.y;
        const double distance = std::hypot(x, y);
        if (!go && distance < 2.5){
            m_recorder.input(m_now, 0, 0, true);
            move({0, 0, 120, true});
            m_recorder.input(m_now, 0, 0, false);
            return;
        }
        const OrreWayStep step{x / distance, y / distance, 200, false};
        m_recorder.input(m_now, step.x, step.y, false);
        move(step);
        m_recorder.input(m_now, 0, 0, false);
    }

    const OrreGame m_game;
    std::map<std::string, Room> m_rooms;
    Memory m_memory;
    Memory m_save;
    int m_losses;

    WallClock m_now;
    WallClock m_screen_since;
    WallClock m_dark_until;
    WallClock m_menu_until;
    bool m_was_dark = false;

    std::vector<std::string> m_pages;
    size_t m_pages_read = 0;
    std::string m_talks_to;
    std::string m_battle;
    int m_turn = 0;
    bool m_loses = false;

    const OrreStoryStep* m_step = nullptr;
    bool m_helping = false;
    bool m_talked = false;
    OrreWayRecorder m_recorder;
    bool m_writes = false;
};

OrreStory small_story(){
    using namespace OrreStorySpec;
    OrreStory story;
    story.chapters = {{0, "A small town", {
        {"C0_01_TOWN", "The town", {
            go("M1_pc_1F", "M1_out", "Out."),
            talk("M1_out", "MAYOR", "The mayor", "On the left.", {.words = {"MAYOR"}}),
            battle("M1_out", "KOSS", "Koss", "At the front."),
            go("M1_out", "M1_shop_1F", "The door on the right."),
            buy("M1_shop_1F", "CLERK", "Balls", "On the left.", {{"GREAT BALL", 5}}),
            go("M1_shop_1F", "M1_out", "Out."),
            go("M1_out", "M1_pc_1F", "Back."),
            heal("M1_pc_1F", "The counter."),
            save("M1_pc_1F", "The PC."),
        }},
        {"C0_02_RIVAL", "The rival", {
            go("M1_pc_1F", "M1_out", "Out."),
            by_hand("M1_out", "The stone", "Look at the stone."),
            battle("M1_out", "RIVAL", "The rival", "On the right."),
            go("M1_out", "M1_pc_1F", "Back."),
            save("M1_pc_1F", "The PC."),
        }},
    }}};
    return story;
}

class Test_PokemonOrre_StoryRun : public UnitTest{
public:
    Test_PokemonOrre_StoryRun()
        : UnitTest("AIPlaysAll::PokemonOrre - a small story from its beginning to its end")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const OrreStory story = small_story();
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        for (OrreGame game : {OrreGame::COLOSSEUM, OrreGame::XD}){
            const std::string name = game == OrreGame::XD ? "XD, " : "Colosseum, ";
            OrreWayBook book("");
            OrreStoryPlan plan;
            plan.last_segment = 1;
            plan.favourites = split_words("Psychic");

            auto play = [&](const std::string& what, SmallWorld& world, const std::string& ends = "") -> OrreStoryRun::Counts{
                OrreStoryRun run(story, game, plan, world, book, nullptr);
                const std::string problem = run.play();
                if (problem.find(ends) == std::string::npos || problem.empty() != ends.empty()){
                    logger.log(world.m_log);
                    failures += name + what + ": it ends with \"" + problem + "\"\n";
                }
                check(world.m_wrong.empty(), name + what + ": " + world.m_wrong);
                return run.counts();
            };
            auto is_done = [&](const std::string& what, const SmallWorld& world){
                check(
                    world.memory().beaten == std::set<std::string>{"KOSS", "RIVAL"} && world.memory().bought.size() == 1 &&
                    world.memory().room == "M1_pc_1F" && world.m_next == OrreStoryPlace{2, 0},
                    name + what + ": not all of it happened"
                );
            };

            SmallWorld first(game, 0);
            const OrreStoryRun::Counts showed = play("the first time", first);
            is_done("the first time", first);
            check(showed.asked_player >= 4 && showed.learned >= 8, name + "the first time: " + std::to_string(showed.asked_player) + " times asked and " + std::to_string(showed.learned) + " ways learned");
            check(showed.saves == 2 && showed.segments == 2 && showed.steps == 14, name + "the first time: the counts are wrong");

            SmallWorld second(game, 0);
            const OrreStoryRun::Counts knew = play("the second time", second);
            is_done("the second time", second);
            check(knew.asked_player == 1 && second.m_asked.find("stone") != std::string::npos, name + "the second time it asks for\n" + second.m_asked);

            //  Lost once, and once too often.
            SmallWorld lost(game, 1);
            const OrreStoryRun::Counts again = play("after a loss", lost);
            is_done("after a loss", lost);
            check(again.losses == 1 && again.segments == 2, name + "after a loss: the counts are wrong");
            const size_t stones = lost.m_asked.find("stone") == lost.m_asked.rfind("stone") ? 1 : 2;
            check(stones == (game == OrreGame::XD ? 2u : 1u), name + "after a loss it asks for\n" + lost.m_asked);
            //  Lost on the first try: the way there is known all the same.
            OrreWayBook new_book("");
            SmallWorld lost_first(game, 1);
            OrreStoryRun new_run(story, game, plan, lost_first, new_book, nullptr);
            const std::string new_problem = new_run.play();
            check(
                new_problem.empty() && lost_first.m_asked.find("Koss") != std::string::npos &&
                lost_first.m_asked.find("Koss") == lost_first.m_asked.rfind("Koss"),
                name + "lost on the first try: " + new_problem + " it asks for\n" + lost_first.m_asked
            );
            plan.most_losses = 2;
            SmallWorld weak(game, 5);
            play("too weak", weak, "Lost 2 times");

            //  The second part alone.
            SmallWorld part(game, 0);
            plan.first = {1, 0};
            const OrreStoryRun::Counts half = play("the second part", part);
            check(half.segments == 1 && half.steps == 5 && part.memory().beaten.size() == 1, name + "the second part: something else happened");

            //  He walks on before he is asked, and the ways are right all the same.
            plan.first = {0, 0};
            OrreWayBook hurried("");
            SmallWorld hurries(game, 0);
            hurries.m_hurries = true;
            OrreStoryRun hurried_run(story, game, plan, hurries, hurried, nullptr);
            const std::string hurried_problem = hurried_run.play();
            SmallWorld after(game, 0);
            OrreStoryRun after_run(story, game, plan, after, hurried, nullptr);
            const std::string after_problem = after_run.play();
            check(hurried_problem.empty() && after_problem.empty(), name + "a hurry: " + hurried_problem + after_problem);
            check(after_run.counts().asked_player == 1, name + "after a hurry it asks for\n" + after.m_asked);

            //  An AI that cannot help, or that got lost. It never saves.
            for (const bool plays : {false, true}){
                OrreStoryPlan with_ai = plan;
                with_ai.ai = true;
                OrreWayBook ai_book("");
                SmallWorld ai(game, 0);
                ai.m_ai_plays = plays;
                //  (Nor when the program cannot do it.)
                ai.m_bad_saves = plays ? 2 : 0;
                OrreStoryRun ai_run(story, game, with_ai, ai, ai_book, nullptr);
                const std::string ai_problem = ai_run.play();
                check(ai_problem.empty(), name + "with an AI: " + ai_problem);
                is_done("with an AI", ai);
                check((ai_run.counts().asked_ai > 0) == plays, name + "with an AI: it is counted wrong");
                check(plays ? ai_run.counts().learned < showed.learned : ai_run.counts().learned >= showed.learned, name + "with an AI: " + std::to_string(ai_run.counts().learned) + " ways learned");
                size_t goals = 0;
                size_t never = 0;
                for (size_t c = 0; (c = ai.m_ai_goals.find('\n', c)) != std::string::npos; c++){ goals++; }
                for (size_t c = 0; (c = ai.m_ai_goals.find("Never save the game", c)) != std::string::npos; c++){ never++; }
                check(goals > 0 && goals == never, name + "with an AI: it is not told that it may not save");
            }

            //  Nobody is there to help.
            OrreWayBook empty("");
            SmallWorld alone(game, 0);
            alone.m_player = false;
            OrreStoryRun run(story, game, plan, alone, empty, nullptr);
            check(run.play().find("Nobody helped") != std::string::npos, name + "alone: it does not say that nobody helped");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  A room with four walls and a door in the wall at the back.
std::shared_ptr<const OrreRoom> small_room(const std::string& name, const std::string& to, int entry){
    constexpr float SIZE = 100;
    constexpr float HEIGHT = 30;
    OrreRoom room;
    room.name = name;
    OrreRoomPart part;
    auto square = [](std::vector<OrreTriangle>& list, OrrePoint a, OrrePoint b, OrrePoint c, OrrePoint d, OrrePoint normal, uint16_t event){
        list.emplace_back(OrreTriangle{{a, b, c}, normal, event});
        list.emplace_back(OrreTriangle{{a, c, d}, normal, event});
    };
    square(part.floor, {-SIZE, 0, -SIZE}, {-SIZE, 0, SIZE}, {SIZE, 0, SIZE}, {SIZE, 0, -SIZE}, {0, 1, 0}, 0);
    auto wall = [&](std::vector<OrreTriangle>& list, float x0, float z0, float x1, float z1, OrrePoint normal, uint16_t event){
        square(list, {x0, 0, z0}, {x1, 0, z1}, {x1, HEIGHT, z1}, {x0, HEIGHT, z0}, normal, event);
    };
    wall(part.walls, -SIZE, -SIZE, SIZE, -SIZE, {0, 0, 1}, 0);
    wall(part.walls, SIZE, SIZE, -SIZE, SIZE, {0, 0, -1}, 0);
    wall(part.walls, -SIZE, SIZE, -SIZE, -SIZE, {1, 0, 0}, 0);
    wall(part.walls, SIZE, -SIZE, SIZE, SIZE, {-1, 0, 0}, 0);
    wall(part.passages, 20, -SIZE + 12, 60, -SIZE + 12, {0, 0, 1}, 1);
    room.parts = {part};
    room.entries = {{{0, 0, 60}, 180}, {{40, 0, -60}, 0}};
    room.people = {{0, "MAYOR", {-60, 0, -20}}, {1, "CLERK", {60, 0, 20}}, {2, "CLERK", {60, 0, 60}}};
    room.events = {{1, OrreEvent::Kind::PASSAGE, to, entry}};
    return std::make_shared<const OrreRoom>(std::move(room));
}

class Test_PokemonOrre_DiscWays : public UnitTest{
public:
    Test_PokemonOrre_DiscWays()
        : UnitTest("AIPlaysAll::PokemonOrre - ways through two rooms from a disc")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace OrreStorySpec;
        std::map<std::string, std::shared_ptr<const OrreRoom>> rooms{
            {"M1_out", small_room("M1_out", "M1_houseA_1F", 0)},
            {"M1_houseA_1F", small_room("M1_houseA_1F", "M1_out", 1)},
        };
        OrreDiscWays ways(
            [&](const std::string& name){
                const auto iter = rooms.find(name);
                return iter == rooms.end() ? nullptr : iter->second;
            },
            OrreMotionRules::pokemon_xd(), OrreErrors()
        );
        std::string failures;
        auto check = [&](const char* what, const OrreStoryStep& step, bool wanted){
            std::string why;
            const std::optional<OrreWay> way = ways.find(step, why);
            if (way.has_value() != wanted || (way && way->empty())){
                failures += std::string(what) + ": " + (way ? "there is a way" : why) + "\n";
            }
            return way;
        };

        const OrreStoryStep mayor = talk("M1_houseA_1F", "MAYOR", "The mayor", "There.");
        check("nobody knows where he is", mayor, false);
        ways.entered("M1_out", "M1_houseA_1F");
        const std::optional<OrreWay> there = check("to the mayor", mayor, true);
        if (there && !there->back().a){
            failures += "to the mayor: he does not talk\n";
        }
        //  Nobody said that it worked.
        check("somebody that is there twice", talk("M1_houseA_1F", "CLERK", "The clerk", "There."), false);
        check("to the mayor again", mayor, true);
        ways.arrived();
        const std::optional<OrreWay> out = check("out again", go("M1_houseA_1F", "M1_out", "Out."), true);
        if (out && std::any_of(out->begin(), out->end(), [](const OrreWayStep& x){ return x.a; })){
            failures += "out again: he talks on the way\n";
        }
        ways.entered("M1_houseA_1F", "M1_out");
        check("a door that is not there", go("M1_out", "M1_shop_1F", "In."), false);
        check("back in", go("M1_out", "M1_houseA_1F", "In."), true);
        ways.lost();
        check("lost", go("M1_out", "M1_houseA_1F", "In."), false);

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreStoryRun(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_StoryRun>();
    database.add<Test_PokemonOrre_DiscWays>();
}



}
}
