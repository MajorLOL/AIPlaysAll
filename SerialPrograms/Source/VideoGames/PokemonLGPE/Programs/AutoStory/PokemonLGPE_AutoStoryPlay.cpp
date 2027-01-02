/*  Pokemon LGPE AutoStory: plays the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <iterator>
#include <utility>
#include "PokemonLGPE_AutoStoryPlay.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

using namespace std::chrono_literals;

namespace{

//  Milliseconds, as StoryLook::at_ms.
constexpr double SECOND = 1000;
constexpr double MINUTE = 60 * SECOND;

StoryResult failed(std::string code, std::string detail){
    return Pokemon::StoryFailure{.code = std::move(code), .detail = std::move(detail)};
}

//  The menu of X. False: it does not open.
bool open_menu(LgpeStoryBackend& backend, const std::function<StoryLook()>& look){
    backend.let_go();
    for (size_t c = 0; c < 5; c++){
        backend.tap(BUTTON_X, 1000ms);
        for (size_t i = 0; i < 6; i++){
            const StoryShows shows = look().screen.shows;
            if (shows == StoryShows::MAIN_MENU){
                return true;
            }
            backend.wait(150ms);
        }
        //  Something else is open.
        backend.tap(BUTTON_B, 500ms);
    }
    return false;
}

}   //  namespace


StoryPlayer::StoryPlayer(LgpeStoryBackend& backend)
    : m_backend(backend)
{}

void StoryPlayer::tell(const std::string& line){
    m_backend.log_detail("Auto Story: " + line);
}

StoryLook StoryPlayer::look(){
    const StoryLook ret = m_backend.look();
    m_now = ret.at_ms;
    if (ret.screen.shows != m_shown){
        m_shown = ret.screen.shows;
        m_shown_since = m_now;
        if (m_shown != StoryShows::OTHER){
            tell(std::string("the screen shows ") + name_of(m_shown));
        }
    }
    if (ret.screen.shows != StoryShows::OTHER){
        m_busy = m_now;
    }
    if (ret.screen.experience && m_throws > 0){
        m_caught = true;
    }
    return ret;
}

bool StoryPlayer::at_start(const Route& route, const StoryLook& look) const{
    if (look.screen.shows != StoryShows::OTHER || route.empty()){
        return false;
    }
    //  First where it should stand: the floor can look alike a few tiles further.
    RouteTracker tracker(route, 0);
    tracker.update(look.ground, {});
    const std::optional<RoutePosition>& position = tracker.position();
    return position && position->along < 3 && (position->at - route.places().front().at).length() < 3;
}

void StoryPlayer::in_the_world(){
    m_battle = Battle();
    m_answers = 0;
    m_learn_pages = 0;
    m_busy = m_now;
}


bool StoryPlayer::act(const StoryLook& look){
    switch (look.screen.shows){
    case StoryShows::OTHER:
        return false;
    case StoryShows::BLACK:
    case StoryShows::WHITE:
    case StoryShows::LANGUAGES:
        m_backend.wait(50ms);
        return true;
    case StoryShows::TEXT:
        m_battle.on |= look.screen.battle;
        m_backend.tap(BUTTON_A, 200ms);
        return true;
    case StoryShows::CHOICE:
        m_battle.on |= look.screen.battle;
        if (m_quiz.on && !look.screen.battle){
            answer_quiz(look);
        }else{
            answer(look);
        }
        return true;
    case StoryShows::BATTLE_MENU:
        start_turn(look);
        return true;
    case StoryShows::MOVES:
        choose_move(look);
        return true;
    case StoryShows::TARGETS:
        choose_target();
        return true;
    case StoryShows::CATCH_MENU:
        run_away(look);
        return true;
    case StoryShows::BALL:
        //  Back to its menu.
        m_backend.tap(BUTTON_B, 800ms);
        return true;
    case StoryShows::LESSON:
        choose_lesson();
        return true;
    case StoryShows::LEARN:
        learn_move(look);
        return true;
    case StoryShows::MAIN_MENU:
    case StoryShows::SAVE_PAGE:
        m_backend.tap(BUTTON_B, 700ms);
        return true;
    case StoryShows::OPTIONS:
        m_backend.tap(BUTTON_B, 1200ms);
        return true;
    case StoryShows::PARTNER:
    case StoryShows::MAP:
    case StoryShows::FLIGHT:
        //  Only fly() wants to be here.
        m_backend.tap(BUTTON_B, 1000ms);
        return true;
    case StoryShows::SHOP:
    case StoryShows::AMOUNT:
        //  And only shop() here.
        m_backend.tap(BUTTON_B, 800ms);
        return true;
    case StoryShows::PAGE:
    case StoryShows::BAG:
    case StoryShows::POCKET:
    case StoryShows::ITEM:
        //  (Only use_medicine() wants to be in the bag.)
        leave_page(look);
        return true;
    case StoryShows::KEYBOARD:
        //  For a nickname: no thanks. Where the game insists on a name, the one
        //  that it proposes is fine.
        if (m_now - m_closed_keyboard < 5 * SECOND){
            m_backend.tap(BUTTON_PLUS, 1000ms);
        }else{
            m_closed_keyboard = m_now;
            m_backend.tap(BUTTON_B, 1000ms);
        }
        return true;
    }
    return false;
}

void StoryPlayer::answer(const StoryLook& look){
    //  The first answer is the one that goes on: yes, run away, forget a move.
    m_answers = m_now - m_answered < 15 * SECOND ? m_answers + 1 : 1;
    m_answered = m_now;
    bool yes = true;
    if (m_now - m_gave_up_move < 10 * SECOND){
        //  "Then it does not learn it?"
        yes = true;
    }else if (m_now - m_closed_keyboard < 10 * SECOND){
        //  "Give it a nickname?", again.
        yes = false;
    }else if (m_learn_pages >= 2 || m_now - m_closed_page < 5 * SECOND){
        //  It led to a page with nothing to do.
        yes = false;
    }else if (m_answers % 4 == 0){
        //  It comes back each time.
        yes = false;
    }
    m_backend.tap(yes ? BUTTON_A : BUTTON_B, 500ms);
}


void StoryPlayer::answer_quiz(const StoryLook& look){
    //  Magmar, eight, not very effective, false, and any: how many answers are below
    //  the right one. A wrong one is no loss: the game goes on after a battle.
    static constexpr std::array<size_t, 5> BELOW{1, 0, 0, 1, 0};
    //  The cursor does not show, or does not go there.
    constexpr size_t ENOUGH = 8;
    if (m_now - m_quiz.seen > 2 * SECOND){
        m_quiz.question++;
        m_quiz.flicks = 0;
    }
    m_quiz.seen = m_now;
    const size_t question = m_quiz.question;
    const std::optional<size_t>& below = look.screen.answers_below;
    const bool known = question >= 1 && question < BELOW.size();
    if (!known || m_quiz.flicks >= ENOUGH || below == BELOW[question - 1]){
        m_backend.tap(BUTTON_A, 400ms);
        return;
    }
    m_quiz.flicks++;
    if (below){
        m_backend.flick(*below > BELOW[question - 1] ? 180 : 0, 250ms);
    }else{
        //  It can still slide in.
        m_backend.wait(150ms);
    }
}


void StoryPlayer::start_turn(const StoryLook& look){
    Battle& battle = m_battle;
    battle.on = true;
    if (look.screen.second){
        battle.two = true;
        battle.choice = std::nullopt;
        battle.presses = 0;
        battle.targets = 0;
        if (battle.from_back){
            m_backend.flick(90, 200ms);
        }
        battle.second_menu = m_now;
        m_backend.tap(BUTTON_A, 500ms);
        return;
    }
    if (battle.two && m_now - battle.second_menu < 2.5 * SECOND){
        //  The second menu only went back to this one.
        battle.from_back = !battle.from_back;
    }else{
        battle.turns++;
    }
    battle.targets = 0;
    if (look.opponent_hp && !battle.two){
        const double hp = *look.opponent_hp;
        if (battle.slot && battle.hp){
            if (hp > *battle.hp + 0.04){
                //  Another opponent. The last move finished the one before it.
                battle.best = battle.slot;
                battle.took.fill(std::nullopt);
                tell("a new opponent");
            }else{
                const double took = std::max(0., *battle.hp - hp);
                battle.took[*battle.slot] = took;
                tell(std::format("move {} took {:.0f}% of its HP", *battle.slot + 1, took * 100));
            }
        }
        battle.hp = hp;
    }
    battle.slot = std::nullopt;
    battle.choice = std::nullopt;
    battle.presses = 0;
    //  FIGHT is the first of the three, and the cursor starts on it.
    m_backend.tap(BUTTON_A, 500ms);
}

void StoryPlayer::choose_move(const StoryLook& look){
    Battle& battle = m_battle;
    battle.on = true;
    const size_t rows = std::min<size_t>(look.screen.rows, 4);
    if (!battle.choice){
        //  A move that takes a quarter wins the battle. Otherwise the next one is
        //  tried: a double kick first where the opponents are rocks, what the
        //  partner learnt in Celadon City where they are plants, its electric move
        //  elsewhere, and then the ones that attack in the starter's list.
        std::vector<size_t> order;
        const std::optional<size_t>& fighting = look.screen.fighting;
        const std::optional<size_t>& electric = look.screen.electric;
        const std::optional<size_t>& first =
            m_first_move == MoveKind::FIGHTING ? fighting :
            m_first_move == MoveKind::AGAINST_GRASS ? look.screen.against_grass :
            electric ? electric : fighting;
        if (first){
            order.emplace_back(*first);
        }
        if (battle.best){
            order.emplace_back(*battle.best);
        }
        if (fighting && electric && *electric < 4 && battle.took[*electric] && *battle.took[*electric] < 0.03){
            //  Ground: nothing electric does anything to it.
            order.emplace_back(*fighting);
        }
        for (size_t slot : {0, 3, 2, 1}){
            order.emplace_back(slot);
        }
        std::erase_if(order, [&](size_t slot){ return slot >= rows || battle.empty[slot]; });

        std::optional<size_t> strongest;
        for (size_t slot : order){
            if (battle.took[slot] && (!strongest || *battle.took[slot] > *battle.took[*strongest])){
                strongest = slot;
            }
        }
        if (strongest && *battle.took[*strongest] < 0.22){
            for (size_t slot : order){
                if (!battle.took[slot]){
                    strongest = slot;
                    break;
                }
            }
        }
        if (!strongest){
            strongest = order.empty() ? 0 : order.front();
        }
        if (battle.two){
            strongest = move_for_two(look, order);
        }
        battle.choice = strongest;
        battle.presses = 0;
    }

    const size_t cursor = look.screen.cursor.value_or(0);
    if (cursor != *battle.choice){
        m_backend.flick(cursor < *battle.choice ? 180 : 0, 200ms);
        return;
    }
    if (battle.presses >= 3){
        tell(std::format("move {} has no PP left", *battle.choice + 1));
        battle.empty[*battle.choice] = true;
        battle.choice = std::nullopt;
        if (std::all_of(battle.empty.begin(), battle.empty.begin() + (ptrdiff_t)rows, [](bool empty){ return empty; })){
            battle.empty.fill(false);
        }
        return;
    }
    battle.presses++;
    battle.slot = battle.choice;
    m_backend.tap(BUTTON_A, 700ms);
    battle.hp = look.opponent_hp ? look.opponent_hp : battle.hp;
}

size_t StoryPlayer::move_for_two(const StoryLook& look, const std::vector<size_t>& order) const{
    const std::optional<size_t>& electric = look.screen.electric;
    if (order.empty()){
        return 0;
    }
    if (electric && std::find(order.begin(), order.end(), *electric) != order.end()){
        return *electric;
    }
    //  What a move does is not known: every third turn another one.
    return order[(m_battle.turns / 3) % order.size()];
}

void StoryPlayer::choose_target(){
    Battle& battle = m_battle;
    battle.on = true;
    battle.two = true;
    battle.targets++;
    if (battle.targets % 4 == 0){
        //  Not that one.
        m_backend.flick(90, 200ms);
    }
    m_backend.tap(BUTTON_A, 600ms);
}

void StoryPlayer::choose_lesson(){
    if (!m_lesson.on || m_lesson.refused || m_lesson.presses >= 4){
        m_backend.tap(BUTTON_B, 1000ms);
        return;
    }
    if (m_lesson.presses == 0){
        m_backend.wait(500ms);
        for (size_t c = 0; c < m_lesson.row; c++){
            m_backend.flick(180, 300ms);
        }
    }
    m_lesson.presses++;
    m_backend.tap(BUTTON_A, 1000ms);
}

void StoryPlayer::learn_move(const StoryLook& look){
    m_learn_pages++;
    const bool grass = m_lesson.wanted == MoveKind::AGAINST_GRASS;
    if (m_lesson.on && (grass ? look.screen.against_grass : look.screen.electric) && m_learn_pages <= 4){
        //  Instead of the second move, Growl, or of the fourth one, Quick Attack.
        if (m_learn_pages == 1){
            tell(grass
                ? "learns the move, instead of the fourth one"
                : "learns the electric move, instead of the second one"
            );
            m_backend.wait(500ms);
            for (size_t c = 0; c < (grass ? 3u : 1u); c++){
                m_backend.flick(180, 300ms);
            }
        }
        m_lesson.learnt = true;
        m_backend.tap(BUTTON_A, 1500ms);
        return;
    }
    m_lesson.refused = true;
    if (look.screen.fighting && m_learn_pages <= 2 && !m_lesson.on){
        //  Double Kick, for the first gym. The partner forgets its third move:
        //  Tail Whip.
        tell("learns the move, instead of the third one");
        m_backend.wait(500ms);
        m_backend.flick(180, 300ms);
        m_backend.flick(180, 300ms);
        m_backend.tap(BUTTON_A, 1500ms);
        return;
    }
    m_gave_up_move = m_now;
    m_backend.tap(BUTTON_B, 1000ms);
}

void StoryPlayer::leave_page(const StoryLook&){
    if (m_now - m_shown_since < 500){
        //  The bar at the bottom is there before the rest of a page that is known.
        m_backend.wait(100ms);
        return;
    }
    if (m_battle.on && m_now - m_closed_page < 6 * SECOND){
        //  B does not close it: the party, after a Pokemon fainted.
        m_battle.next_pokemon = m_battle.next_pokemon % 5 + 1;
        tell(std::format("sends out Pokemon {}", m_battle.next_pokemon + 1));
        for (size_t c = 0; c < m_battle.next_pokemon; c++){
            m_backend.flick(90, 250ms);
        }
        m_backend.tap(BUTTON_A, 600ms);
        m_backend.tap(BUTTON_A, 1000ms);
        //  It has other moves.
        m_battle.took.fill(std::nullopt);
        m_battle.empty.fill(false);
        m_battle.best = std::nullopt;
        m_battle.slot = std::nullopt;
        m_closed_page = -1e9;
        return;
    }
    if (m_shows_one && !m_battle.on && m_page_presses < 3){
        //  The party, with the cursor on its first Pokemon.
        tell("shows the first Pokemon of the party");
        m_page_presses++;
        m_backend.tap(BUTTON_A, 1000ms);
        return;
    }
    //  That of the Pokedex, after a catch, only has "A Next".
    m_page_presses = m_now - m_closed_page < 3 * SECOND ? m_page_presses + 1 : 0;
    m_closed_page = m_now;
    m_backend.tap(m_page_presses % 3 == 2 ? BUTTON_A : BUTTON_B, 800ms);
}

void StoryPlayer::run_away(const StoryLook& look){
    constexpr size_t RUN_AWAY = 3;
    const size_t cursor = look.screen.cursor.value_or(0);
    if (cursor != RUN_AWAY){
        //  Up from the first row is the last one.
        m_backend.flick(cursor == 0 ? 0 : 180, 200ms);
        return;
    }
    m_backend.tap(BUTTON_A, 600ms);
}

void StoryPlayer::poke_when_quiet(const StoryLook& look){
    if (look.screen.shows == StoryShows::OTHER
        && m_now - m_busy > m_poke_after
        && m_now - m_poked > std::min(m_poke_after, 2200.)
    ){
        m_poked = m_now;
        m_backend.tap(BUTTON_A, 100ms);
    }
}


StoryResult StoryPlayer::throw_ball(const StoryLook& first){
    if (first.screen.shows == StoryShows::BALL){
        return swing_ball();
    }
    //  "Get ready" is the first row. Then the ball is in the hand. The first time,
    //  the game says how to throw before that.
    if (first.screen.cursor.value_or(0) != 0){
        m_backend.flick(0, 200ms);
        return std::nullopt;
    }
    m_backend.tap(BUTTON_A, 400ms);
    look();
    const double pressed = m_now;
    while (m_now - pressed < 4 * SECOND){
        const StoryShows shows = look().screen.shows;
        if (shows == StoryShows::CATCH_MENU ? m_now - pressed > SECOND : shows != StoryShows::OTHER){
            return std::nullopt;
        }
    }
    //  Nothing, so the sign of the ball in the hand was not seen.
    return swing_ball();
}

StoryResult StoryPlayer::swing_ball(){
    //  What the game takes for a swing was never tried by this program on a console,
    //  so it goes through all the ways until one throws the ball.
    constexpr size_t ENOUGH = 5 * LgpeStoryBackend::THROW_WAYS;
    auto next_way = [this]{
        m_throw_way = (m_throw_way + 1) % LgpeStoryBackend::THROW_WAYS;
        m_throw_known = false;
        m_misses = 0;
    };

    if (m_throws >= ENOUGH){
        return failed("throw_failed", std::format(
            "{} throws did not catch it. The game may not take the way the controller moves for a throw", m_throws
        ));
    }
    m_throws++;
    tell(std::format("throws a ball (way {})", m_throw_way + 1));
    m_backend.swing(m_throw_way);

    //  Does it leave the hand?
    look();
    const double swung = m_now;
    std::optional<double> left;
    while (!left || m_now - *left < 400){
        if (m_now - swung > 2 * SECOND){
            next_way();
            return std::nullopt;
        }
        if (look().screen.shows == StoryShows::BALL){
            left = std::nullopt;
        }else if (!left){
            left = m_now;
        }
    }
    if (!m_throw_known){
        tell(std::format("way {} throws the ball", m_throw_way + 1));
    }
    m_throw_known = true;

    //  When it hits, it takes about ten seconds until a text comes. When it misses,
    //  the menu is back after one or two.
    while (m_now - swung < 20 * SECOND){
        switch (look().screen.shows){
        case StoryShows::OTHER:
        case StoryShows::WHITE:
            break;
        case StoryShows::CATCH_MENU:
        case StoryShows::BALL:
            m_misses++;
            if (m_misses >= 3){
                //  Perhaps another way throws straighter.
                next_way();
            }
            return std::nullopt;
        default:
            m_misses = 0;
            return std::nullopt;
        }
    }
    //  Neither: then the ball never was in the hand.
    next_way();
    m_backend.tap(BUTTON_B, 800ms);
    return std::nullopt;
}


StoryResult StoryPlayer::scene(const Route& next, bool catches){
    constexpr double ENOUGH = 12 * MINUTE;
    //  A scene can stand still for a moment where the next walk starts.
    constexpr double SURE = 1500;
    //  Without a text, a battle or the place.
    constexpr double SILENCE = 2.5 * MINUTE;
    //  A lost battle ends in front of the nurse of a Pokemon Center, and the talk
    //  with her has no end.
    constexpr double AFTER_BATTLE = 5 * MINUTE;

    m_backend.let_go();
    m_training_ended = std::nullopt;
    m_caught = false;
    m_throws = 0;
    look();
    const double started = m_now;
    std::optional<double> battled;
    m_busy = m_now;
    double alive = m_now;
    std::optional<double> since;
    double seen = 0;
    while (true){
        const StoryLook now = look();
        m_lost_battle = battled.has_value();
        if (battled && m_now - *battled > AFTER_BATTLE){
            return failed("battle_lost", "the story does not go on after the battle, so it was probably lost");
        }
        if (!battled && m_now - started > ENOUGH){
            return failed("scene_too_long", "it did not end within 12 minutes");
        }
        if (now.screen.shows != StoryShows::OTHER){
            alive = m_now;
            if (now.screen.battle){
                battled = m_now;
            }
            since = std::nullopt;
            if (catches && (now.screen.shows == StoryShows::CATCH_MENU || now.screen.shows == StoryShows::BALL)){
                if (StoryResult failure = throw_ball(now)){
                    return failure;
                }
                continue;
            }
            act(now);
            continue;
        }
        if (at_start(next, now)){
            seen = m_now;
            if (!since){
                since = m_now;
            }else if (m_now - *since >= SURE){
                in_the_world();
                m_lost_battle = false;
                return std::nullopt;
            }
            continue;
        }
        if (since && m_now - seen > 500){
            since = std::nullopt;
        }
        if (m_now - alive > SILENCE){
            return failed("scene_stuck", "nothing happens, and the player does not stand where the story goes on");
        }
        poke_when_quiet(now);
    }
}


bool StoryPlayer::came_through(const Route& route, const Route* next){
    look();
    const double started = m_now;
    double known = m_now;
    bool white = false;
    double text_since = -1;
    while (m_now - started < 20 * SECOND){
        const StoryLook now = look();
        if (now.screen.shows == StoryShows::BLACK || now.screen.shows == StoryShows::WHITE){
            known = m_now;
            white |= now.screen.shows == StoryShows::WHITE;
            act(now);
            continue;
        }
        if (now.screen.shows == StoryShows::CATCH_MENU || now.screen.shows == StoryShows::BALL || now.screen.battle){
            //  A wild Pokemon or a trainer right before the door is no door.
            return false;
        }
        if (now.screen.shows == StoryShows::TEXT){
            //  Somebody talks behind the door, or a wild Pokemon appears: its menu
            //  comes right after this.
            if (text_since < 0){
                text_since = m_now;
            }
            if (m_now - text_since > 5 * SECOND){
                return true;
            }
            known = m_now;
            if (m_now - text_since > 2.5 * SECOND){
                act(now);
            }
            continue;
        }
        if (now.screen.shows != StoryShows::OTHER){
            return true;
        }
        if (next != nullptr && at_start(*next, now)){
            return true;
        }
        if (find_on_route(route, now.ground, route.length() - 4, route.length())){
            return false;
        }
        if (m_now - known > (next == nullptr && !white ? 1 : 3) * SECOND){
            //  The next walk looks for the player with more patience. White can also
            //  be the start of a wild Pokemon.
            return true;
        }
    }
    return true;
}

StoryShows StoryPlayer::press_and_look(){
    m_backend.tap(BUTTON_A, 100ms);
    look();
    const double pressed = m_now;
    while (m_now - pressed < 1.3 * SECOND){
        const StoryShows shows = look().screen.shows;
        if (shows != StoryShows::OTHER){
            return shows;
        }
    }
    return StoryShows::OTHER;
}
bool StoryPlayer::somebody_answers(){
    return press_and_look() != StoryShows::OTHER;
}

namespace{
//  Of talk(): then it has to be tried again.
constexpr const char* WILD_POKEMON = "wild_pokemon";
}
StoryResult StoryPlayer::talk(const Route& route, double degrees){
    for (size_t c = 0; c < 8; c++){
        //  Turns to it, and goes a bit nearer each time.
        m_backend.stick(degrees, Milliseconds(80 + 40 * c), 250ms, Pokemon::StoryPace::RUN);
        const StoryShows answer = press_and_look();
        if (answer == StoryShows::WHITE || answer == StoryShows::CATCH_MENU || answer == StoryShows::BALL){
            return failed(WILD_POKEMON, "a wild Pokemon instead of an answer");
        }
        if (answer != StoryShows::OTHER){
            return std::nullopt;
        }
    }
    return failed("nobody_answers", std::format(
        "at the end of the walk ({:.1f} tiles) there is nothing to talk to", route.length()
    ));
}

void StoryPlayer::step_aside(double way, size_t times_lost){
    static constexpr double ASIDE[] = {180, 0, 90, 270};
    m_backend.steer(std::fmod(way + ASIDE[(times_lost - 1) % 4], 360.), 1);
}

StoryResult StoryPlayer::walk(
    const Route& route, WalkEnd end,
    std::optional<double> degrees, const Route* next, bool exact
){
    //  Without coming forward, and without anything on the screen.
    constexpr double PATIENCE = 75 * SECOND;
    //  Without coming forward, and without a battle: somebody who stands in the
    //  way and says the same each time.
    constexpr double ENOUGH = 4 * MINUTE;
    //  Without seeing it on the walk, and without a battle against a trainer. With
    //  one wild Pokemon after another something is always on the screen.
    constexpr double NOT_HERE = 5 * MINUTE;
    const bool stop_at_end = end == WalkEnd::STAND || end == WalkEnd::TALK;

    if (route.empty()){
        return failed("no_route", "the walk has no places");
    }
    std::optional<RouteFollower> follower;
    look();
    double alive = m_now;           //  The last time it came forward, or something was on the screen.
    double forward = m_now;         //  The same, and of what was on the screen only battles.
    double found = m_now;           //  The last time it was on the walk, or in a trainer's battle.
    double shown = -1e9;            //  The last time something was on the screen.
    double farthest = -1;
    double near_end = -1e9;         //  The last time the player was near the end.
    double at_end_since = -1;
    //  Where the player was last seen on the walk. It begins at its start, or
    //  where a training on its first part ended.
    std::optional<double> about = m_training_ended.value_or(0);
    m_training_ended = std::nullopt;
    //  Since when it is seen there. A single picture of a battle can look like the
    //  ground somewhere near.
    double seen_since = -1;
    std::string status = "not found on the walk";
    size_t times_lost = 0;
    double way = degrees ? *degrees : 0;
    double looks_since = m_now;
    m_busy = m_now;

    while (true){
        const StoryLook now = look();
        const StoryShows shows = now.screen.shows;
        if (shows != StoryShows::OTHER){
            m_backend.let_go();
            alive = m_now;
            shown = m_now;
            if (m_battle.on || shows == StoryShows::CATCH_MENU){
                forward = m_now;
            }
            if (m_battle.on){
                found = m_now;
            }
            follower.reset();
            const bool here = m_now - near_end < 3 * SECOND;
            if (here && end == WalkEnd::SCENE){
                return std::nullopt;
            }
            if (here && end == WalkEnd::DOOR && (shows == StoryShows::BLACK || shows == StoryShows::WHITE)){
                if (came_through(route, next)){
                    return std::nullopt;
                }
                near_end = -1e9;
                continue;
            }
            act(now);
            continue;
        }

        if (!follower){
            //  Twice not found: then it can be wrong about where it was.
            follower.emplace(route, stop_at_end, about, times_lost >= 2, exact);
            looks_since = m_now;
            seen_since = -1;
        }
        const RouteFollower::Order order = follower->update(now.ground, m_now);
        const std::optional<RoutePosition>& position = follower->position();
        if (position && position->score > 0){
            in_the_world();
            found = m_now;
            times_lost = 0;
            if (seen_since < 0){
                seen_since = m_now;
            }
            if (m_now - seen_since > 0.5 * SECOND){
                about = position->along;
            }
            status = follower->status();
            if (position->along > farthest + 0.5 || position->along < farthest - 3){
                farthest = position->along;
                alive = m_now;
                forward = m_now;
            }
            if (route.length() - position->along < 3){
                near_end = m_now;
            }
        }
        if (m_now - alive > PATIENCE){
            m_backend.let_go();
            return failed("player_does_not_move", status);
        }
        if (m_now - found > NOT_HERE){
            m_backend.let_go();
            return failed("not_on_the_walk", status);
        }
        if (m_now - forward > ENOUGH){
            m_backend.let_go();
            return failed("somebody_in_the_way", status);
        }

        switch (order.state){
        case RouteFollower::State::LOOKING:
            if (end == WalkEnd::DOOR && next != nullptr && m_now - near_end < 9 * SECOND){
                //  A warp panel can take it on without the screen going dark. It is
                //  on its way for some seconds then.
                m_backend.let_go();
                if (at_start(*next, now)){
                    return std::nullopt;
                }
            }else if (times_lost > 0 && m_now - looks_since < 0.5 * SECOND){
                step_aside(way, times_lost);
            }else{
                m_backend.let_go();
            }
            break;
        case RouteFollower::State::LOST:
            m_backend.let_go();
            //  It can be on already: a door or a scene that went by between two
            //  pictures.
            if (!stop_at_end && next != nullptr && at_start(*next, now)){
                return std::nullopt;
            }
            tell(status + ": looks for the player again");
            times_lost++;
            follower.reset();
            poke_when_quiet(now);
            break;
        case RouteFollower::State::GOING:
            m_backend.steer(order.degrees, order.tilt);
            if (order.tilt > 0){
                way = order.degrees;
            }
            if (end == WalkEnd::SCENE && position && route.length() - position->along < 0.6){
                //  It should have started. Somebody may wait for an A.
                if (at_end_since < 0){
                    at_end_since = m_now;
                }else if (m_now - at_end_since > 1.5 * SECOND){
                    at_end_since = m_now;
                    m_backend.let_go();
                    m_backend.tap(BUTTON_A, 150ms);
                }
            }
            break;
        case RouteFollower::State::ARRIVED:{
            m_backend.let_go();
            if (m_now - shown < 3 * SECOND){
                //  The first pictures of a wild Pokemon can look like the ground.
                break;
            }
            if (end == WalkEnd::TALK){
                const std::vector<RoutePlace>& places = route.places();
                const double facing = degrees ? *degrees : direction_of(
                    places.back().at - route.at(std::max(0., route.length() - 1.5))
                );
                const StoryResult failure = talk(route, facing);
                if (failure && failure->code == WILD_POKEMON){
                    near_end = -1e9;
                    follower.reset();
                    break;
                }
                return failure;
            }
            return std::nullopt;
        }
        case RouteFollower::State::STUCK:
            m_backend.let_go();
            if (end == WalkEnd::DOOR && m_now - near_end < 3 * SECOND && degrees){
                //  Beside the door.
                m_backend.stick(*degrees, 600ms, 100ms, Pokemon::StoryPace::RUN);
            }
            tell(status + ": stands still, and tries it again");
            if (m_now - near_end > 3 * SECOND){
                //  Something to pick up can lie in the way.
                m_backend.tap(BUTTON_A, 300ms);
            }
            follower.reset();
            break;
        }
    }
}


StoryResult StoryPlayer::catch_wild(const Route& grass, const std::vector<std::string>& slugs, size_t count){
    return catch_some(grass, slugs, count, Catches::ALL);
}
StoryResult StoryPlayer::train(const Route& place, size_t count){
    m_too_weak = false;
    return catch_some(place, {}, count, Catches::UP_TO);
}

StoryResult StoryPlayer::catch_kinds(const Route& place, size_t count, bool for_a_while){
    size_t others = count - 1;      //  Than the partner.
    if (m_too_few_kinds){
        others = std::max(others, m_kinds.size() + 2);
        m_too_few_kinds = false;
    }
    if (m_kinds.size() >= others){
        tell(std::format("{} kinds are caught: enough", m_kinds.size() + 1));
        return std::nullopt;
    }
    return catch_some(place, {}, others - m_kinds.size(), Catches::NEW_KINDS, for_a_while ? 5 * MINUTE : 0);
}

void StoryPlayer::loaded(){
    m_training_ended = std::nullopt;
    m_kinds = m_saved_kinds;
}

StoryResult StoryPlayer::catch_some(
    const Route& grass, const std::vector<std::string>& slugs, size_t count, Catches what, double patience
){
    const bool must = what == Catches::ALL;
    const double ENOUGH = (must || patience > 0 ? 25 : std::max(10., 1.5 * (double)count)) * MINUTE;
    //  For the experience alone, one that breaks out again and again is not worth
    //  the balls.
    constexpr size_t THROWS_FOR_ONE = 8;
    const Route back = grass.reversed();
    //  Without seeing the player on the place.
    constexpr double NOT_HERE = 5 * MINUTE;

    look();
    const double started = m_now;
    double last_catch = m_now;
    double found = m_now;
    //  Where the player was last seen, and since when: a battle leaves it there.
    //  Another training was on the same place.
    std::optional<double> about = m_training_ended;
    m_training_ended = std::nullopt;
    double seen_since = -1;
    bool forward = true;
    std::optional<RouteFollower> follower;
    m_caught = false;
    m_throws = 0;
    std::optional<bool> wanted;     //  The wild Pokemon on the screen.
    std::string name;
    double met = -1;                //  Since when.
    size_t times_lost = 0;
    double way = 0;
    double looks_since = m_now;
    size_t left_alone = 0;
    bool done = false;              //  Only back to the world.
    std::string status;
    while (true){
        const StoryLook now = look();
        if (!must && !done && m_now - started > ENOUGH){
            tell(std::format("{} fewer than planned: that is enough", count));
            done = true;
        }
        if (!done && patience > 0 && m_now - last_catch > patience){
            tell(std::format("nothing new for {:.0f} minutes: that is enough here", patience / MINUTE));
            done = true;
        }
        if (m_now - started > ENOUGH + (must ? 0 : 3 * MINUTE)){
            m_backend.let_go();
            return failed("nothing_caught", std::format("{} still to catch after 25 minutes. {}", count, status));
        }
        const StoryShows shows = now.screen.shows;
        if (shows != StoryShows::OTHER){
            m_backend.let_go();
            follower.reset();
            if (shows == StoryShows::CATCH_MENU || shows == StoryShows::BALL){
                if (!wanted && shows == StoryShows::CATCH_MENU){
                    //  The game has a mark for a kind that was caught before, on the
                    //  panel with the name. That slides in.
                    const std::optional<bool> before = now.screen.caught_before;
                    if (met < 0){
                        met = m_now;
                    }
                    if (what == Catches::NEW_KINDS && m_now - met < (before ? 0.5 : 3.) * SECOND){
                        continue;
                    }
                    name = m_backend.wild_name();
                    if (before.value_or(false) && !name.empty() && m_kinds.insert(name).second
                        && what == Catches::NEW_KINDS
                    ){
                        //  From before the program was started.
                        count--;
                        done |= count == 0;
                    }
                    wanted = what == Catches::NEW_KINDS
                        ? before ? !*before : !name.empty() && m_kinds.count(name) == 0
                        : slugs.empty() || std::find(slugs.begin(), slugs.end(), name) != slugs.end();
                    tell(*wanted ? "this one" : "not this one");
                }
                if (!must && wanted.value_or(false) && m_throw_known && m_throws >= THROWS_FOR_ONE){
                    wanted = false;
                    left_alone++;
                    done |= left_alone >= 2;
                }
                if (wanted.value_or(false) && !done){
                    found = m_now;
                    StoryResult failure = throw_ball(now);
                    if (failure && must){
                        return failure;
                    }
                    if (failure){
                        tell(failure->code + ": " + failure->detail);
                        done = true;
                    }
                    continue;
                }
            }
            act(now);
            continue;
        }
        if (!follower){
            std::optional<double> here = about;
            if (here && !forward){
                here = grass.length() - *here;
            }
            follower.emplace(forward ? grass : back, true, here, times_lost >= 2);
            looks_since = m_now;
            seen_since = -1;
        }
        const RouteFollower::Order order = follower->update(now.ground, m_now);
        if (m_now - found > NOT_HERE){
            m_backend.let_go();
            return failed("not_on_the_walk", status);
        }
        if (follower->position() && follower->position()->score > 0){
            in_the_world();
            found = m_now;
            if (seen_since < 0){
                seen_since = m_now;
            }
            if (m_now - seen_since > 0.5 * SECOND){
                const double along = follower->position()->along;
                about = forward ? along : grass.length() - along;
            }
            times_lost = 0;
            status = follower->status();
            wanted = std::nullopt;
            met = -1;
            m_throws = 0;
            if (m_caught){
                m_caught = false;
                last_catch = m_now;
                count--;
                if (!name.empty()){
                    m_kinds.insert(name);
                }
                m_backend.log(std::format("Caught one, {} to go.", count));
            }
            if (count == 0 || done){
                m_backend.let_go();
                m_training_ended = about;
                return std::nullopt;
            }
        }
        switch (order.state){
        case RouteFollower::State::GOING:
            m_backend.steer(order.degrees, order.tilt);
            if (order.tilt > 0){
                way = order.degrees;
            }
            break;
        case RouteFollower::State::LOOKING:
            if (times_lost > 0 && m_now - looks_since < 0.5 * SECOND){
                step_aside(way, times_lost);
            }else{
                m_backend.let_go();
            }
            break;
        case RouteFollower::State::LOST:
            m_backend.let_go();
            times_lost++;
            follower.reset();
            poke_when_quiet(now);
            break;
        case RouteFollower::State::ARRIVED:
        case RouteFollower::State::STUCK:
            m_backend.let_go();
            forward = !forward;
            follower.reset();
            break;
        }
    }
}


StoryResult StoryPlayer::push(int degrees, std::optional<size_t> count){
    //  Who leans against a block for 0.8 second pushes it a tile on. The player
    //  stays behind for a moment, and can then walk up to it and go on.
    //  How far the middle of the block seems to be when the player stands against it.
    const double against = degrees == 0 ? 2.25 : degrees == 180 ? 1.25 : 1.45;
    //  Below this it is not surely seen.
    constexpr double SEEN = 2;
    //  Without the block moving. Somebody may first have to say that the partner
    //  is to do it.
    constexpr double PATIENCE = 4 * SECOND;
    constexpr size_t TRIES = 5;
    //  How far beside the way a block seems to be that is straight ahead: it
    //  stands up from the ground, so that is a bit to the back.
    const bool sideways = degrees == 90 || degrees == 270;
    const double straight = sideways ? 0.6 : 0.1;
    //  Who does not see it any more for so long walks past it.
    constexpr double PAST = 1.2 * SECOND;

    size_t pushed = 0;
    size_t tries = 0;
    std::optional<double> nearest;      //  The block, since the player stands against it.
    size_t away = 0;                    //  The pictures in a row in which it is a tile further.
    double flash = -1e9;                //  The last time the screen went white: a battle begins so.
    double beside = 0;                  //  How far the block is beside the way, when last seen.
    size_t aside = 0;                   //  The steps aside before the first push.
    auto step_aside = [&]{
        const int across = sideways ? (beside > 0 ? 0 : 180) : (beside > 0 ? 90 : 270);
        m_backend.stick(
            across, Milliseconds((int)std::clamp(std::abs(beside) * 220, 50., 220.)),
            100ms, Pokemon::StoryPace::RUN
        );
    };
    look();
    double since = m_now;
    double last_seen = m_now;
    while (true){
        const StoryLook now = look();
        if (now.screen.shows != StoryShows::OTHER){
            m_backend.let_go();
            last_seen = m_now;
            if (now.screen.shows == StoryShows::WHITE || now.screen.shows == StoryShows::BLACK){
                flash = m_now;
            }
            if (!count && !m_battle.on && now.screen.shows == StoryShows::TEXT && m_now - flash > 6 * SECOND){
                //  Something happened: the scene after this goes on with it.
                return std::nullopt;
            }
            act(now);
            since = m_now;
            continue;
        }
        if (pushed == 0 && !nearest && aside < 2){
            //  In the pictures of somebody who pushes one it is at most half a tile
            //  beside the way.
            const GroundView::Block there = now.ground.block_ahead(degrees, 0.75);
            beside = there.aside - straight;
            if (there.score >= SEEN && std::abs(beside) > 0.6){
                aside++;
                m_backend.let_go();
                step_aside();
                continue;
            }
        }
        const GroundView::Block block = now.ground.block_ahead(degrees);
        const bool seen = block.score >= SEEN;
        if (seen){
            beside = block.aside - straight;
            last_seen = m_now;
        }
        if (seen && nearest && block.distance > *nearest + 0.7){
            away++;
        }else{
            away = 0;
            if (seen && block.distance < against){
                nearest = nearest ? std::min(*nearest, block.distance) : block.distance;
            }else if (!seen && degrees == 180 && !nearest){
                //  The player stands behind it and hides what there is of it.
                nearest = 1;
            }
        }
        if (away >= 2){
            in_the_world();
            pushed++;
            tries = 0;
            away = 0;
            nearest = std::nullopt;
            since = m_now;
            tell(std::format("the block moved {} times", pushed));
            if (count && pushed >= *count){
                m_backend.let_go();
                m_backend.wait(700ms);
                return std::nullopt;
            }
        }
        const bool past = degrees != 180 && m_now - last_seen > (nearest ? 1 : 2) * PAST;
        if (past || m_now - since > PATIENCE){
            m_backend.let_go();
            if (past){
                m_backend.stick(
                    (degrees + 180) % 360, Milliseconds((int)(m_now - last_seen)),
                    100ms, Pokemon::StoryPace::RUN
                );
                const GroundView::Block there = look().ground.block_ahead(degrees, 0.75);
                beside = there.score >= SEEN ? there.aside - straight : 0;
                last_seen = m_now;
            }
            if (++tries >= TRIES){
                return failed("block_does_not_move", std::format("the block moved {} times, and then no more", pushed));
            }
            m_backend.tap(BUTTON_A, 300ms);
            if ((seen || past) && std::abs(beside) > 0.25){
                //  The player stands too much beside it.
                step_aside();
            }else if (tries >= 2){
                //  A bit to the one side, then more to the other.
                m_backend.stick(
                    (degrees + (tries % 2 == 0 ? 90 : 270)) % 360,
                    Milliseconds(50 + 50 * tries), 100ms, Pokemon::StoryPace::RUN
                );
            }
            since = m_now;
            continue;
        }
        m_backend.steer(degrees, 1);
    }
}


StoryResult StoryPlayer::heal(const Route& outside){
    //  Every Pokemon Center is the same inside: the nurse stands behind the
    //  counter, straight ahead of the door.
    constexpr double UP = 0;
    constexpr double DOWN = 180;
    //  A bit to one side and then to the other: the way, and how long.
    struct Aside{
        double degrees;
        Milliseconds time;
    };
    static constexpr Aside ASIDE[] = {
        {UP, 1300ms}, {UP, 400ms}, {270, 120ms}, {90, 240ms}, {270, 360ms}, {90, 480ms}, {270, 600ms}, {90, 720ms},
    };
    bool answered = false;
    m_backend.let_go();
    m_training_ended = std::nullopt;
    for (const Aside& aside : ASIDE){
        m_backend.stick(aside.degrees, aside.time, 150ms, Pokemon::StoryPace::RUN);
        if (aside.degrees != UP){
            m_backend.stick(UP, 200ms, 150ms, Pokemon::StoryPace::RUN);
        }
        answered = somebody_answers();
        if (answered){
            break;
        }
    }
    if (!answered){
        return failed("nobody_answers", "the nurse of the Pokemon Center does not answer");
    }

    //  She asks whether she should, and it takes a moment without a text.
    constexpr double SILENCE = 6 * SECOND;
    look();
    const double talked = m_now;
    m_busy = m_now;
    while (m_now - m_busy < SILENCE){
        if (m_now - talked > 2 * MINUTE){
            return failed("nurse_keeps_talking", "the talk with the nurse of the Pokemon Center did not end within 2 minutes");
        }
        act(look());
    }
    tell("the party is healed");

    //  Out again. Beside the door, it goes along the wall.
    static constexpr double WAYS[] = {DOWN, 200, 160, 215, 145};
    look();
    const double leaves = m_now;
    double dark = -1;
    while (m_now - leaves < 40 * SECOND){
        const StoryLook now = look();
        const StoryShows shows = now.screen.shows;
        if (shows == StoryShows::BLACK || shows == StoryShows::WHITE){
            m_backend.let_go();
            dark = m_now;
            continue;
        }
        if (shows != StoryShows::OTHER){
            m_backend.let_go();
            act(now);
            continue;
        }
        if (dark >= 0){
            if (at_start(outside, now)){
                in_the_world();
                return std::nullopt;
            }
            if (m_now - dark < 8 * SECOND){
                continue;
            }
            break;
        }
        m_backend.steer(WAYS[(size_t)((m_now - leaves) / (4 * SECOND)) % std::size(WAYS)], 1);
    }
    m_backend.let_go();
    return failed("not_outside", "the player did not come out of the Pokemon Center");
}


StoryResult StoryPlayer::use_medicine(){
    //  The bag is next to the party in the menu of X, and its medicine in the second
    //  pocket.
    constexpr size_t BAG = 1;
    constexpr size_t MEDICINE = 1;
    constexpr size_t COLUMNS = 4;
    constexpr size_t ON_SCREEN = 8;
    //  Who has more than this needs nothing.
    constexpr double WELL = 0.7;
    constexpr size_t AT_MOST = 3;
    //  Kinds that did not help.
    constexpr size_t TRIES = 4;
    constexpr double ENOUGH = 1.5 * MINUTE;
    constexpr double WORLD = 2.5 * SECOND;
    constexpr double UNSEEN = 1.5 * SECOND;

    m_backend.let_go();
    m_training_ended = std::nullopt;
    look();
    const double started = m_now;
    bool done = false;
    size_t used = 0;
    size_t useless = 0;
    size_t looks_down = 0;
    //  Who gets it, and how full the bar was before.
    size_t patient = 0;
    double before = 0;
    bool given = false;
    double given_at = 0;
    bool taken = false;
    std::array<std::optional<double>, 6> party{};
    double world = m_now - MINUTE;
    double patience = 0;
    double unseen = -1;
    size_t blind = 0;
    while (m_now - started < 2 * ENOUGH){
        const StoryLook now = look();
        const StoryScreen& screen = now.screen;
        if (!done && m_now - started > ENOUGH){
            tell("the medicine takes too long");
            done = true;
        }
        if (screen.shows == StoryShows::OTHER){
            if (world < 0){
                world = m_now;
            }else if (done && m_now - world > WORLD){
                tell(std::format("used {} out of the medicine pocket", used));
                in_the_world();
                return std::nullopt;
            }else if (!done && m_now - world > patience){
                patience = 5 * SECOND;
                world = m_now;
                m_backend.tap(BUTTON_X, 1000ms);
            }
            continue;
        }
        world = -1;
        switch (screen.shows){
        case StoryShows::MAIN_MENU:
            if (done){
                m_backend.tap(BUTTON_B, 800ms);
            }else if (!screen.cursor){
                //  On light ground it cannot be seen. It starts on the party.
                if (unseen < 0){
                    unseen = m_now;
                }else if (m_now - unseen > UNSEEN){
                    unseen = -1;
                    if (blind++ % 2 == 0){
                        m_backend.flick(270, 300ms);
                    }else{
                        m_backend.tap(BUTTON_A, 800ms);
                    }
                }
            }else if (*screen.cursor == BAG){
                m_backend.tap(BUTTON_A, 800ms);
            }else{
                m_backend.flick(
                    *screen.cursor == StoryScreen::THE_PARTNER ? 180 : *screen.cursor < BAG ? 90 : 270, 300ms
                );
            }
            break;
        case StoryShows::BAG:
            if (done){
                m_backend.tap(BUTTON_B, 800ms);
            }else if (screen.cursor == MEDICINE){
                m_backend.tap(BUTTON_A, 800ms);
            }else if (screen.cursor){
                const size_t column = *screen.cursor % COLUMNS;
                m_backend.flick(*screen.cursor >= COLUMNS ? 0 : column < MEDICINE ? 90 : 270, 250ms);
            }
            break;
        case StoryShows::ITEM:
            if (done){
                m_backend.tap(BUTTON_B, 800ms);
            }else if (screen.cursor == size_t(0)){
                m_backend.tap(BUTTON_A, 600ms);
            }else{
                m_backend.flick(0, 250ms);
            }
            break;
        case StoryShows::POCKET:
            if (screen.target){
                if (done || (given && taken)){
                    m_backend.tap(BUTTON_B, 800ms);
                }else if (*screen.target == patient){
                    //  The cursor goes away while the bar rises.
                    if (!given || m_now - given_at > 1.5 * SECOND){
                        given = true;
                        given_at = m_now;
                        m_backend.tap(BUTTON_A, 800ms);
                    }
                }else{
                    m_backend.flick(*screen.target < patient ? 90 : 270, 250ms);
                }
                break;
            }
            if (done){
                m_backend.tap(BUTTON_B, 800ms);
                break;
            }
            taken |= given;
            if (!screen.cursor){
                break;
            }
            {
                //  The bars are in two pictures the same.
                bool steady = true;
                for (size_t c = 0; c < party.size(); c++){
                    steady &= party[c].has_value() == screen.party[c].has_value()
                        && std::abs(party[c].value_or(0) - screen.party[c].value_or(0)) < 0.03;
                }
                party = screen.party;
                if (!steady){
                    break;
                }
            }
            if (given){
                given = false;
                taken = false;
                if (party[patient].value_or(0) > before + 0.03){
                    used++;
                }else{
                    tell("that did not help");
                    useless++;
                }
            }
            {
                const auto ill = std::find_if(party.begin(), party.end(), [](const std::optional<double>& hp){
                    //  Who fainted needs something else.
                    return hp && *hp > 0.01 && *hp < WELL;
                });
                if (ill == party.end() || used >= AT_MOST || useless >= std::min(TRIES, screen.things)){
                    done = true;
                    break;
                }
                patient = (size_t)(ill - party.begin());
                before = **ill;
            }
            //  With so many there can be more below them.
            if (screen.things == ON_SCREEN && useless == 0 && looks_down < 4){
                if (*screen.cursor < COLUMNS && looks_down > 0){
                    //  Back at the top: those were all.
                    looks_down = 4;
                    m_backend.flick(0, 300ms);
                }else{
                    looks_down += *screen.cursor < COLUMNS ? 0 : 1;
                    m_backend.flick(180, 300ms);
                }
                break;
            }
            {
                const size_t wanted = screen.things - 1 - useless;
                if (*screen.cursor == wanted){
                    m_backend.tap(BUTTON_A, 800ms);
                }else if (*screen.cursor / COLUMNS != wanted / COLUMNS){
                    m_backend.flick(*screen.cursor < wanted ? 180 : 0, 250ms);
                }else{
                    m_backend.flick(*screen.cursor < wanted ? 90 : 270, 250ms);
                }
            }
            break;
        default:
            //  A text: what it did, or that it does nothing for this one.
            taken |= given;
            act(now);
            break;
        }
    }
    return failed("bag_stays_open", "the bag did not close");
}
StoryResult StoryPlayer::the_end(){
    //  The talks after the battle and the Hall of Fame have texts. Then the credits
    //  roll for more than three minutes. Who does not recognize them sees no text
    //  for long, and the menu of X does not open.
    constexpr double CREDITS = 6 * SECOND;
    constexpr double QUIET = 45 * SECOND;
    constexpr double AFTER_BATTLE = 10 * MINUTE;
    constexpr double ENOUGH = 40 * MINUTE;
    constexpr double NO_BATTLE = 8 * MINUTE;

    m_backend.let_go();
    look();
    const double started = m_now;
    std::optional<double> battled;
    double alive = m_now;
    double no_credits = m_now;
    while (true){
        const StoryLook now = look();
        m_lost_battle = battled.has_value();
        if (now.screen.credits && battled){
            if (m_now - no_credits > CREDITS){
                tell("the credits roll");
                in_the_world();
                m_lost_battle = false;
                return std::nullopt;
            }
            continue;
        }
        no_credits = m_now;
        switch (now.screen.shows){
        case StoryShows::OTHER:
            poke_when_quiet(now);
            break;
        case StoryShows::BLACK:
        case StoryShows::WHITE:
            act(now);
            break;
        default:
            alive = m_now;
            if (now.screen.battle){
                battled = m_now;
            }
            act(now);
            break;
        }
        if (!battled){
            if (m_now - started > NO_BATTLE){
                return failed("no_battle", "the last battle did not start within 8 minutes");
            }
            continue;
        }
        if (m_now - alive < QUIET && m_now - *battled < AFTER_BATTLE && m_now - started < ENOUGH){
            continue;
        }
        if (open_menu(m_backend, [this]{ return look(); })){
            m_backend.tap(BUTTON_B, 800ms);
            return failed("battle_lost", "the player walks around after the last battle, so it was probably lost");
        }
        in_the_world();
        m_lost_battle = false;
        tell("the story is over");
        return std::nullopt;
    }
}

StoryResult StoryPlayer::lesson(double degrees, MoveKind wanted){
    //  The list of the second teacher also has the moves of the first one that the
    //  partner does not know: up to five.
    const size_t MOVES = wanted == MoveKind::ELECTRIC ? 3 : 5;
    constexpr double SILENCE = 4 * SECOND;
    m_backend.let_go();
    for (size_t row = 0; row < MOVES && !m_lesson.learnt; row++){
        m_lesson = Lesson{.on = true, .wanted = wanted, .row = row};
        m_learn_pages = 0;
        m_answers = 0;
        bool answers = false;
        for (size_t c = 0; c < 6 && !answers; c++){
            m_backend.stick(degrees, Milliseconds(80 + 40 * c), 250ms, Pokemon::StoryPace::RUN);
            answers = somebody_answers();
        }
        if (!answers){
            tell("nobody teaches anything here");
            break;
        }
        look();
        const double talked = m_now;
        m_busy = m_now;
        while (m_now - m_busy < SILENCE && m_now - talked < 3 * MINUTE){
            act(look());
        }
    }
    tell(m_lesson.learnt ? "the partner knows the move" : "goes on without the move");
    m_lesson = Lesson();
    in_the_world();
    return std::nullopt;
}


StoryResult StoryPlayer::shop(double degrees, size_t row, size_t tens){
    constexpr double SILENCE = 4 * SECOND;
    m_backend.let_go();
    bool answers = false;
    for (size_t c = 0; c < 6 && !answers; c++){
        m_backend.stick(degrees, Milliseconds(80 + 40 * c), 250ms, Pokemon::StoryPace::RUN);
        answers = somebody_answers();
    }
    if (!answers){
        tell("nobody sells anything here");
        in_the_world();
        return std::nullopt;
    }
    //  To buy, sell or neither. The list. How many. Is that OK? And from the list
    //  back again.
    //  The list is longer than the screen. In its middle the cursor stays where it
    //  is, and the list moves: from there on only the presses count.
    constexpr size_t MIDDLE = 4;
    bool counted = false;
    bool pays = false;
    bool leaves = false;
    bool bought = false;
    size_t chosen = 0;
    look();
    const double talked = m_now;
    m_busy = m_now;
    while (m_now - m_busy < SILENCE && m_now - talked < 2 * MINUTE){
        const StoryLook now = look();
        switch (now.screen.shows){
        case StoryShows::TEXT:
            m_backend.tap(leaves ? BUTTON_B : BUTTON_A, 200ms);
            break;
        case StoryShows::CHOICE:
            m_backend.tap(leaves ? BUTTON_B : BUTTON_A, 800ms);
            leaves |= pays;
            break;
        case StoryShows::SHOP:
            if (pays){
                //  It can show for a moment before the question.
                if (leaves || m_now - m_shown_since > 1.5 * SECOND){
                    leaves = true;
                    m_backend.tap(BUTTON_B, 800ms);
                }
            }else if (now.screen.cursor && *now.screen.cursor != std::min(row, MIDDLE)){
                m_backend.flick(*now.screen.cursor < row ? 180 : 0, 250ms);
            }else if (now.screen.cursor && row > MIDDLE && !counted){
                counted = true;
                m_backend.wait(300ms);
                for (size_t c = MIDDLE; c < row; c++){
                    m_backend.flick(180, 400ms);
                }
            }else if (now.screen.cursor){
                //  Chosen again and again: there is no money for it.
                chosen++;
                pays = leaves = chosen > 3;
                m_backend.tap(leaves ? BUTTON_B : BUTTON_A, 800ms);
            }
            break;
        case StoryShows::AMOUNT:
            bought = true;
            if (!pays){
                //  More than there is money for cannot be chosen.
                for (size_t c = 0; c < tens; c++){
                    m_backend.flick(90, 250ms);
                }
                pays = true;
            }
            m_backend.tap(BUTTON_A, 800ms);
            break;
        default:
            act(now);
            break;
        }
    }
    tell(bought ? "bought some" : "goes on without buying anything");
    in_the_world();
    return std::nullopt;
}


StoryResult StoryPlayer::lift(const Route& next, double degrees, size_t row, bool from_end){
    //  Of a longer list, ten rows are on the screen, and it moves below the cursor.
    //  Only from its end is it known what stands where.
    constexpr size_t LAST_ROW = 9;
    if (from_end){
        row = LAST_ROW - row;
    }
    look();
    for (size_t c = 0; c < 6; c++){
        if (c % 2 == 0){
            m_backend.stick(degrees, 400ms, 100ms, Pokemon::StoryPace::RUN);
        }else{
            m_backend.tap(BUTTON_A, 100ms);
        }
        //  The player is walked into it. An A too many would take the first floor.
        look();
        const double started = m_now;
        size_t presses = 0;
        double chosen = -1;
        double listed = started;
        bool been_at_end = !from_end;
        while (m_now - (chosen < 0 ? listed : chosen) < 4 * SECOND && m_now - started < MINUTE){
            const StoryLook now = look();
            if (now.screen.shows == StoryShows::LESSON && now.screen.cursor){
                listed = m_now;
                been_at_end |= *now.screen.cursor == LAST_ROW;
                if (!been_at_end){
                    m_backend.flick(180, 250ms);
                }else if (*now.screen.cursor != row){
                    m_backend.flick(*now.screen.cursor < row ? 180 : 0, 250ms);
                }else if (presses < 4){
                    presses++;
                    m_backend.tap(BUTTON_A, 800ms);
                    chosen = m_now;
                }
            }else if (now.screen.shows == StoryShows::BLACK && chosen >= 0){
                return scene(next);
            }else if (now.screen.shows == StoryShows::TEXT){
                m_backend.tap(BUTTON_A, 200ms);
            }
        }
        if (chosen >= 0){
            return scene(next);
        }
    }
    return failed("no_lift", "the lift does not ask for a floor");
}


StoryResult StoryPlayer::fly(const StoryMapSquare& town, const Route& next){
    m_training_ended = std::nullopt;
    //  The menu of X, the partner above its icons, "Secret Techniques", the map, a
    //  town on it, and yes.
    constexpr size_t SECRET_TECHNIQUES = 1;
    constexpr size_t SKY_DASH = 1;
    constexpr double ENOUGH = 3 * MINUTE;
    //  On light ground the cursor cannot be seen: then it tries a press and an A in
    //  turn.
    constexpr double UNSEEN = 1.5 * SECOND;

    m_backend.let_go();
    look();
    const double started = m_now;
    //  The last time that something of it was on the screen, or that X was pressed.
    double busy = m_now - MINUTE;
    double patience = 0;
    double unseen = -1;
    //  What was done without seeing the cursor: in the menu, and on the two pages of
    //  the partner. The techniques open on the last one that was used, and the locked
    //  ones do nothing: there an A comes first, and later the others, down and up.
    size_t tries_menu = 0;
    size_t tries_partner = 0;
    size_t tries_technique = 1;
    StoryShows shown = StoryShows::OTHER;
    size_t rows = 0;
    bool says_yes = false;
    double there = -1;              //  On the map: since when the cursor is on the town.
    //  To this row of a menu, and A there.
    auto choose = [&](const StoryLook& now, size_t& tries, bool on_it, double way){
        if (!now.screen.cursor){
            if (unseen < 0){
                unseen = m_now;
            }
            if (m_now - unseen < UNSEEN){
                return;
            }
            on_it = tries % 2 == 1;
            if (now.screen.rows == 5 && now.screen.shows == StoryShows::PARTNER){
                way = tries % 16 < 9 ? 180 : 0;
            }
            tries++;
        }
        unseen = now.screen.cursor ? -1 : m_now;
        if (on_it){
            m_backend.tap(BUTTON_A, 800ms);
        }else{
            m_backend.flick(way, 300ms);
        }
    };
    while (m_now - started < ENOUGH){
        const StoryLook now = look();
        const StoryShows shows = now.screen.shows;
        if (shows != shown || now.screen.rows != rows){
            shown = shows;
            rows = now.screen.rows;
            unseen = -1;
        }
        if (says_yes && (shows == StoryShows::OTHER || shows == StoryShows::BLACK)){
            return scene(next);
        }
        if (shows != StoryShows::OTHER){
            busy = m_now;
        }
        switch (shows){
        case StoryShows::OTHER:
            //  The world, or something between two pages.
            if (m_now - busy > patience){
                patience = 5 * SECOND;
                busy = m_now;
                m_backend.tap(BUTTON_X, 1000ms);
            }
            break;
        case StoryShows::MAIN_MENU:
            choose(now, tries_menu, now.screen.cursor == StoryScreen::THE_PARTNER, 0);
            break;
        case StoryShows::PARTNER:{
            const bool first = now.screen.rows == 2;
            const size_t row = first ? SECRET_TECHNIQUES : SKY_DASH;
            choose(
                now, first ? tries_partner : tries_technique,
                now.screen.cursor == row, now.screen.cursor.value_or(0) < row ? 180 : 0
            );
            break;
        }
        case StoryShows::MAP:
            if (!now.screen.square){
                break;
            }
            if (*now.screen.square == town){
                //  The sign for it comes a moment after the cursor.
                if (there < 0){
                    there = m_now;
                }
                if (now.screen.can_fly){
                    m_backend.tap(BUTTON_A, 800ms);
                }else if (m_now - there > 4 * SECOND){
                    return failed("no_flight", "the map does not offer to fly to this town");
                }
                break;
            }
            there = -1;
            if (now.screen.square->column != town.column){
                m_backend.flick(now.screen.square->column < town.column ? 90 : 270, 250ms);
            }else{
                m_backend.flick(now.screen.square->row < town.row ? 180 : 0, 250ms);
            }
            break;
        case StoryShows::FLIGHT:
            if (now.screen.cursor == size_t(0)){
                says_yes = true;
                m_backend.tap(BUTTON_A, 800ms);
            }else{
                m_backend.flick(0, 300ms);
            }
            break;
        default:
            act(now);
            break;
        }
    }
    return failed("no_flight", "the partner did not fly off within 3 minutes");
}


StoryResult StoryPlayer::new_game(const StoryNewGame& choices, const Route& bedroom){
    constexpr double ENOUGH = 10 * MINUTE;
    m_backend.let_go();
    look();
    const double started = m_now;
    bool chosen = false;
    size_t names = 0;
    std::optional<double> since;
    m_busy = m_now;
    m_poke_after = 1200;
    StoryResult ret;
    while (true){
        const StoryLook now = look();
        if (!chosen && m_now - started > 3 * MINUTE){
            ret = failed("new_game_failed",
                "the list of languages of a new game did not show. This user of the console may have a save of the game already"
            );
            ret->repeats = true;
            break;
        }
        if (m_now - started > ENOUGH){
            ret = failed("new_game_failed", "the player did not come to the bedroom within 10 minutes");
            break;
        }
        const StoryShows shows = now.screen.shows;
        if (shows == StoryShows::LANGUAGES){
            const size_t cursor = now.screen.cursor.value_or(0);
            if (cursor != choices.language){
                m_backend.flick(cursor < choices.language ? 180 : 0, 250ms);
            }else{
                tell("chooses the language");
                chosen = true;
                m_backend.tap(BUTTON_A, 1200ms);
            }
            continue;
        }
        if (!chosen && (shows == StoryShows::MAIN_MENU || shows == StoryShows::CATCH_MENU || shows == StoryShows::BATTLE_MENU)){
            ret = failed("new_game_failed", "the game went on with a save");
            ret->repeats = true;
            break;
        }
        if (shows == StoryShows::KEYBOARD){
            ret = m_backend.type_name(names % 2 == 0 ? choices.player : choices.rival);
            if (ret){
                break;
            }
            names++;
            continue;
        }
        if (shows != StoryShows::OTHER){
            since = std::nullopt;
            act(now);
            continue;
        }
        if (chosen && names >= 2 && at_start(bedroom, now)){
            if (!since){
                since = m_now;
            }else if (m_now - *since > 1500){
                in_the_world();
                break;
            }
            continue;
        }
        since = std::nullopt;
        poke_when_quiet(now);
    }
    m_poke_after = 3500;
    return ret;
}


StoryResult StoryPlayer::set_options(){
    if (!open_menu(m_backend, [this]{ return look(); })){
        return failed("options_failed", "the menu did not open");
    }
    m_backend.tap(BUTTON_Y, 1500ms);
    //  From the top: Pokemon GO, controllers, text speed, battle effects, battle
    //  style. A new game has them at normal, on and switch. One to the right is
    //  fast, off and set: no question before each opponent.
    for (size_t row = 2; row < 5; row++){
        bool there = false;
        std::optional<size_t> last;
        for (size_t c = 0; c < 40 && !there; c++){
            const StoryLook now = look();
            if (now.screen.shows != StoryShows::OPTIONS || !now.screen.cursor || now.screen.cursor != last){
                //  It opens, or the yellow of the row comes after the cursor.
                last = now.screen.shows == StoryShows::OPTIONS ? now.screen.cursor : std::nullopt;
                m_backend.wait(150ms);
                continue;
            }
            there = *last == row;
            if (!there){
                m_backend.flick(*last < row ? 180 : 0, 350ms);
                last = std::nullopt;
            }
        }
        if (!there){
            return failed("options_failed", "the page of the options did not open, or its cursor does not move");
        }
        m_backend.flick(90, 300ms);
    }
    //  "Would you like to make these changes?" Yes comes first.
    m_backend.tap(BUTTON_B, 1200ms);
    look();
    const double closed = m_now;
    double world = -1;
    while (m_now - closed < 20 * SECOND){
        const StoryLook now = look();
        if (now.screen.shows == StoryShows::OTHER){
            if (world < 0){
                world = m_now;
            }else if (m_now - world > 1200){
                return std::nullopt;
            }
            continue;
        }
        world = -1;
        if (now.screen.shows == StoryShows::PAGE){
            m_backend.tap(BUTTON_B, 1200ms);
        }else{
            act(now);
        }
    }
    return failed("options_failed", "the menu did not close");
}

StoryResult StoryPlayer::save(){
    constexpr size_t SAVE = 4;
    for (size_t attempt = 0; attempt < 3; attempt++){
        if (!open_menu(m_backend, [this]{ return look(); })){
            return failed("save_failed", "the menu did not open");
        }
        bool there = false;
        std::optional<size_t> last;
        for (size_t c = 0; c < 30 && !there; c++){
            const StoryLook now = look();
            if (now.screen.shows != StoryShows::MAIN_MENU || !now.screen.cursor || now.screen.cursor != last){
                last = now.screen.shows == StoryShows::MAIN_MENU ? now.screen.cursor : std::nullopt;
                m_backend.wait(100ms);
                continue;
            }
            there = *last == SAVE;
            if (!there){
                //  From the partner down to the icons, and then to the right.
                m_backend.flick(*last == StoryScreen::THE_PARTNER ? 180 : 90, 300ms);
                last = std::nullopt;
            }
        }
        if (!there){
            m_backend.tap(BUTTON_B, 800ms);
            continue;
        }
        m_backend.tap(BUTTON_A, 800ms);

        //  The page with "Save your progress", and then the text that it did.
        look();
        const double pressed = m_now;
        size_t texts = 0;
        double world = -1;
        StoryShows before = StoryShows::MAIN_MENU;
        while (m_now - pressed < 40 * SECOND){
            const StoryLook now = look();
            const StoryShows shows = now.screen.shows;
            if (shows == StoryShows::OTHER){
                //  Not a moment between two texts.
                if (world < 0){
                    world = m_now;
                }else if (m_now - world > (texts > 0 ? 2 : 6) * SECOND){
                    break;
                }
                before = shows;
                continue;
            }
            world = -1;
            if (shows == StoryShows::MAIN_MENU){
                if (texts > 0 || m_now - pressed > 5 * SECOND){
                    m_backend.tap(BUTTON_B, 800ms);
                }
            }else if (shows == StoryShows::SAVE_PAGE){
                if (now.screen.cursor == size_t(0)){
                    m_backend.tap(BUTTON_A, 500ms);
                }else{
                    m_backend.flick(0, 300ms);
                }
            }else if (shows == StoryShows::TEXT){
                texts += shows != before ? 1 : 0;
                m_backend.tap(BUTTON_A, 200ms);
            }else{
                act(now);
            }
            before = shows;
        }
        if (texts > 0 && world >= 0){
            m_saved_kinds = m_kinds;
            return std::nullopt;
        }
        tell("the game did not ask to save");
    }
    return failed("save_failed", "the game did not save");
}



}
}
}
