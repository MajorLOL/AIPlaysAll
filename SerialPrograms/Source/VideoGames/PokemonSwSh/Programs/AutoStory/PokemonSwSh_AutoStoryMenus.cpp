/*  PokemonSwSh AutoStory: menus, text and battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <format>
#include <utility>
#include "PokemonSwSh_AutoStoryBattle.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWatch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//
//  The X menu
//

StoryResult open_story_menu(SwShStoryBackend& backend, size_t presses){
    if (backend.read_screen().main_menu){
        return std::nullopt;
    }
    //  The menu is there within a second. The game does not take an X while it
    //  still fades out of a save or a scene, so there is another one for a
    //  player who seems to be free.
    for (size_t c = 0; c < 3; c++){
        if (c == 0 || (c < presses && seen_on(backend.read_screen()) == StorySeen::OVERWORLD)){
            backend.tap(BUTTON_X, 500ms);
        }
        if (backend.wait_for_screen(1700ms, [](const StoryScreen& screen){ return screen.main_menu; })){
            return std::nullopt;
        }
    }
    return StoryFailure{.code = "menu_not_open", .detail = "X did not open the menu"};
}

StoryResult close_story_menu(SwShStoryBackend& backend){
    if (!backend.read_screen().main_menu){
        return std::nullopt;
    }
    backend.tap(BUTTON_B, 500ms);
    if (backend.wait_for_screen(5s, [](const StoryScreen& screen){ return !screen.main_menu; })){
        return std::nullopt;
    }
    return StoryFailure{.code = "menu_not_closed", .detail = "B did not close the menu"};
}

StoryResult go_to_story_menu_tile(SwShStoryBackend& backend, size_t tile){
    if (StoryResult failure = open_story_menu(backend)){
        return failure;
    }
    //  Two of these for every press that is needed at most.
    constexpr size_t MAX_PRESSES = 10;
    std::optional<size_t> before;
    for (size_t presses = 0;; presses++){
        //  The one before still shows for a moment after a press.
        std::optional<size_t> now;
        backend.wait_for_screen(1500ms, [&](const StoryScreen& screen){
            now = screen.menu_tile;
            return now && now != before;
        });
        if (!now){
            return StoryFailure{.code = "menu_cursor_not_seen", .detail = "the cursor of the menu is not seen"};
        }
        if (*now == tile){
            return std::nullopt;
        }
        if (presses >= MAX_PRESSES){
            return StoryFailure{
                .code = "menu_tile_not_reached",
                .detail = std::format("the cursor of the menu is on tile {} instead of {}", *now + 1, tile + 1)
            };
        }
        const size_t row = *now / X_MENU_COLUMNS;
        const size_t column = *now % X_MENU_COLUMNS;
        if (row != tile / X_MENU_COLUMNS){
            backend.tap(row < tile / X_MENU_COLUMNS ? DPAD_DOWN : DPAD_UP, 400ms);
        }else{
            backend.tap(column < tile % X_MENU_COLUMNS ? DPAD_RIGHT : DPAD_LEFT, 400ms);
        }
        before = now;
    }
}

StoryResult confirm_story_control(SwShStoryBackend& backend, size_t presses){
    if (backend.read_screen().y_comm){
        return std::nullopt;
    }
    if (StoryResult failure = open_story_menu(backend, presses)){
        return failure;
    }
    return close_story_menu(backend);
}

StoryGoal look_at_story_goal(SwShStoryBackend& backend){
    StoryGoal ret;
    if (open_story_menu(backend)){
        return ret;
    }
    //  The menu slides in.
    backend.wait_for(2s, [&]{
        ret = backend.read_goal();
        return ret.shows();
    });
    if (close_story_menu(backend)){
        backend.log_detail("The menu did not close after a look at the goal.");
    }
    if (!ret.text.empty()){
        backend.log_detail(std::format("The goal of the story: \"{}\"", ret.text));
    }
    return ret;
}

StoryGoalChange look_for_new_story_goal(SwShStoryBackend& backend, const StoryGoal& before){
    if (!before.shows()){
        return StoryGoalChange::NOT_SEEN;
    }
    StoryGoal goal = look_at_story_goal(backend);
    if (!goal.shows()){
        //  The next scene can have started just then.
        backend.wait(1s);
        goal = look_at_story_goal(backend);
    }
    if (!goal.shows()){
        return StoryGoalChange::NOT_SEEN;
    }
    return same_story_goal(goal, before) ? StoryGoalChange::SAME : StoryGoalChange::NEW;
}

StoryResult expect_new_story_goal(SwShStoryBackend& backend, const StoryGoal& before, const std::string& what){
    switch (look_for_new_story_goal(backend, before)){
    case StoryGoalChange::NEW:
        backend.log_detail(std::format("{}: the game gives the next goal.", what));
        //  So the way up to here was right.
        backend.last_door = {};
        return std::nullopt;
    case StoryGoalChange::SAME:
        return StoryFailure{.code = "same_goal", .detail = std::format("{}: the menu still gives the same goal", what)};
    case StoryGoalChange::NOT_SEEN:
        break;
    }
    if (backend.battle_end == StoryBattleEnd::LOST){
        return StoryFailure{.code = "battle_lost", .detail = std::format("{}: the battle was lost, and the goal in the menu is not seen", what)};
    }
    backend.log(std::format("{}: the goal in the menu is not seen, so this is not sure. Going on.", what));
    return std::nullopt;
}

namespace{

//  After the save screen, the game takes no button for a moment.
constexpr Milliseconds SAVE_FADES_OUT = 1000ms;

//  "saves": the game took the A that starts a save.
StoryResult try_to_save(SwShStoryBackend& backend, bool& saves){
    if (StoryResult failure = open_story_menu(backend)){
        return failure;
    }
    auto shows = [&](StorySaveScreen wanted, Milliseconds timeout){
        return backend.wait_for_screen(timeout, [=](const StoryScreen& screen){ return screen.save == wanted; });
    };
    backend.tap(BUTTON_R, 500ms);
    if (!shows(StorySaveScreen::PROMPT, 5s)){
        return StoryFailure{.code = "save_no_prompt", .detail = "R did not open the save screen"};
    }
    const bool saved_before = saves;
    backend.tap(BUTTON_A, 0ms);
    //  Until the console has it.
    backend.wait(0ms);
    saves = true;
    backend.wait(500ms);
    if (!shows(StorySaveScreen::SAVING_OR_DONE, 12s)){
        saves = saved_before;
        return StoryFailure{.code = "save_not_started", .detail = "A did not start the save"};
    }
    if (!shows(StorySaveScreen::NOT_SHOWN, 12s)){
        return StoryFailure{.code = "save_not_finished", .detail = "the save screen did not close"};
    }
    //  Back to the player.
    backend.wait(SAVE_FADES_OUT);
    return std::nullopt;
}

} // namespace

StoryResult save_story(SwShStoryBackend& backend, const std::function<void()>& note){
    bool saves = false;
    StoryResult failure;
    try{
        failure = try_to_save(backend, saves);
        if (failure){
            backend.log_detail(std::format("The save failed: {}. Trying once more.", *failure));
            //  Out of whatever menu it is in.
            if (!mash_story(backend, StoryMash{.with_b = true, .timeout = 30s})){
                failure = try_to_save(backend, saves);
            }
        }
    }catch (...){
        //  The Stop button, or a board that is gone.
        if (saves){
            try{
                backend.log("Stopped while the game saved: the save is noted all the same.");
                note();
            }catch (...){}
        }
        throw;
    }
    if (saves){
        note();
        return std::nullopt;
    }
    return failure;
}

StoryResult enter_story_save(SwShStoryBackend& backend){
    const WallClock start = backend.now();
    const WallClock deadline = start + backend.fitted_timeout(45s);
    //  The save can be in front of someone whom A talks to. So no A anymore once
    //  the player is there, and B out of a text. Only so many times: the title
    //  screen could look like it.
    size_t without_a = 8;
    backend.wait(8s);
    while (backend.now() < deadline){
        if (backend.now() - start >= 14s){
            if (!backend.read_screen().main_menu){
                backend.tap(BUTTON_X, 500ms);
            }
            if (backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return screen.main_menu; })){
                return close_story_menu(backend);
            }
        }
        const StoryScreen screen = backend.read_screen();
        if (without_a > 0 && (screen.y_comm || screen.dialog == StoryDialog::WHITE)){
            without_a--;
            if (screen.y_comm){
                backend.wait(1s);
            }else{
                backend.tap(BUTTON_B, 1s);
            }
            continue;
        }
        backend.tap(BUTTON_A, 2s);
    }
    return StoryFailure{.code = "enter_save_timeout", .detail = "the title screen did not lead into the save"};
}


StoryResult use_story_potion(SwShStoryBackend& backend){
    if (StoryResult failure = go_to_story_menu_tile(backend, X_MENU_BAG)){
        return failure;
    }
    backend.tap(BUTTON_A, 1400ms);
    //  The first item, "Use this item", the first of the party, the text.
    backend.tap(BUTTON_A, 700ms);
    backend.tap(BUTTON_A, 700ms);
    backend.tap(BUTTON_A, 1800ms);
    backend.tap(BUTTON_A, 700ms);
    for (size_t presses = 0; !backend.read_screen().main_menu; presses++){
        if (presses >= 6){
            return StoryFailure{.code = "bag_not_closed", .detail = "B did not go back from the bag to the menu"};
        }
        backend.tap(BUTTON_B, 700ms);
        backend.wait_for_screen(700ms, [](const StoryScreen& screen){ return screen.main_menu; });
    }
    return close_story_menu(backend);
}


//
//  The Options menu
//

namespace{

struct OptionsTarget{
    size_t row;
    StoryOptionsColumn column;
    const char* what;
};
constexpr std::array<OptionsTarget, 7> OPTIONS_TARGETS{{
    {0,  StoryOptionsColumn::RIGHT, "Text Speed: Fast"},
    {1,  StoryOptionsColumn::RIGHT, "Battle Effects: Off"},
    {2,  StoryOptionsColumn::RIGHT, "Battle Style: Set"},
    {3,  StoryOptionsColumn::RIGHT, "Send to Boxes: Automatic"},
    {4,  StoryOptionsColumn::RIGHT, "Give Nicknames: Don't give"},
    {8,  StoryOptionsColumn::RIGHT, "Autosave: Off"},
    {11, StoryOptionsColumn::LEFT,  "Skip Movies: On"},
}};

//  From the X menu, whichever tile the cursor is on.
StoryResult find_options(SwShStoryBackend& backend){
    for (size_t tile = 0; tile < 10; tile++){
        backend.tap(BUTTON_A, 600ms);
        if (backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return screen.options; })){
            return std::nullopt;
        }
        //  Another tile opened: back to the menu.
        if (!backend.read_screen().main_menu){
            backend.tap(BUTTON_B, 600ms);
            backend.wait_for_screen(5s, [](const StoryScreen& screen){ return screen.main_menu; });
        }
        backend.tap(DPAD_RIGHT, 350ms);
    }
    return StoryFailure{.code = "options_not_found", .detail = "Options did not open from the menu"};
}

StoryResult set_option(SwShStoryBackend& backend, const OptionsTarget& target){
    for (size_t presses = 0; backend.read_screen().options_column != target.column; presses++){
        if (presses >= 3){
            return StoryFailure{.code = "options_value_not_set", .detail = std::format("\"{}\" could not be set", target.what)};
        }
        backend.tap(target.column == StoryOptionsColumn::LEFT ? DPAD_LEFT : DPAD_RIGHT, 350ms);
    }
    return std::nullopt;
}

//  Out of Options to the X menu, with yes to keeping the changes.
StoryResult leave_options(SwShStoryBackend& backend){
    backend.tap(BUTTON_B, 600ms);
    for (size_t presses = 0; !backend.read_screen().main_menu; presses++){
        if (presses >= 6){
            return StoryFailure{.code = "options_not_closed", .detail = "the Options menu did not close"};
        }
        backend.tap(BUTTON_A, 600ms);
        backend.wait_for_screen(1200ms, [](const StoryScreen& screen){ return screen.main_menu; });
    }
    return std::nullopt;
}

}   //  namespace

StoryResult set_story_options(SwShStoryBackend& backend){
    if (backend.read_screen().options){
        if (StoryResult failure = leave_options(backend)){
            return failure;
        }
    }
    if (StoryResult failure = open_story_menu(backend)){
        return failure;
    }
    if (StoryResult failure = find_options(backend)){
        return failure;
    }
    size_t row = 0;
    for (const OptionsTarget& target : OPTIONS_TARGETS){
        for (; row < target.row; row++){
            backend.tap(DPAD_DOWN, 350ms);
        }
        backend.log_detail(std::format("Options: {}", target.what));
        if (StoryResult failure = set_option(backend, target)){
            return failure;
        }
    }
    if (StoryResult failure = leave_options(backend)){
        return failure;
    }
    return close_story_menu(backend);
}


//
//  Text, scenes and battles
//

namespace{

constexpr Milliseconds MASH_RELEASE = 250ms;
//  Turns in a row with the same move before the next one is tried.
constexpr size_t SAME_MOVE_TURNS = 4;
//  Battles in a row that cannot be read before the next ones are not tried. Each look
//  for what is not there takes most of a minute.
constexpr size_t MOST_UNREAD_BATTLES = 2;

//  X in the overworld opens the menu. Right after a scene that can take a
//  moment longer, and an A then would open the Pokedex in it.
StoryScreen press_x_to_look(SwShStoryBackend& backend, bool or_battle){
    backend.tap(BUTTON_X, 550ms);
    const StoryScreen screen = backend.read_screen();
    if (screen.main_menu || screen.fade != StoryFade::NONE || (or_battle && screen.battle_slot)){
        return screen;
    }
    backend.wait(400ms);
    return backend.read_screen();
}

class StoryMasher{
public:
    StoryMasher(SwShStoryBackend& backend, const StoryMash& mash)
        : m_backend(backend)
        , m_mash(mash)
        , m_button(mash.with_b ? BUTTON_B : BUTTON_A)
        , m_only_press(backend.unread_battles >= MOST_UNREAD_BATTLES)
    {}

    StoryResult run(){
        m_backend.battle_end = StoryBattleEnd::NO_BATTLE;
        const WallClock deadline = m_backend.now() + m_mash.timeout;
        while (true){
            const StoryScreen screen = m_backend.read_screen();
            if (screen.main_menu){
                return in_control();
            }
            if (m_backend.now() >= deadline){
                if (screen.battle_slot || m_signs.in_battle()){
                    m_backend.battle_end = StoryBattleEnd::UNCLEAR;
                }
                return StoryFailure{
                    .code = "mash_timeout",
                    .detail = std::format("the player could not walk after {} s", m_mash.timeout.count() / 1000)
                };
            }
            BattleView view;
            if (m_signs.in_battle() && !screen.battle_slot){
                view = m_backend.read_battle();
                m_signs.on_look(m_backend, screen, view);
            }
            if (screen.battle_slot){
                if (m_mash.until_battle){
                    return std::nullopt;
                }
                m_signs.on_menu();
                m_answers.on_menu();
                on_battle_menu(*screen.battle_slot, deadline);
            }else if (screen.dialog_or_fade()){
                if (view.scene == BattleScene::QUESTION && screen.dialog == StoryDialog::BLACK){
                    //  The one that shows has to be gone before the next one can count.
                    const Button answer = m_answers.answer(m_backend, m_signs);
                    for (size_t presses = 0; presses < 3 && !press_story_answer(m_backend, answer); presses++);
                }else if (screen.dialog == StoryDialog::BLACK){
                    m_answers.press_text(m_backend, m_signs, m_button, MASH_RELEASE);
                }else{
                    m_backend.tap(m_button, MASH_RELEASE);
                }
                m_quiet = 0;
                m_nudges = 0;
                m_text_reads++;
            }else if (m_quiet < 2){
                m_backend.wait(300ms);
                m_quiet++;
            }else{
                //  Nothing known on the screen: can the player walk?
                const StoryScreen after = press_x_to_look(m_backend, m_mash.until_battle);
                if (after.main_menu){
                    return in_control();
                }
                if (m_mash.until_battle && after.battle_slot){
                    return std::nullopt;
                }
                if (after.fade != StoryFade::NONE){
                    m_signs.on_fade();
                }
                nudge();
                m_quiet = 0;
                m_nudges++;
            }
        }
    }

private:
    StoryResult in_control(){
        m_backend.battle_end = m_signs.end();
        if (m_backend.battle_end == StoryBattleEnd::WON){
            m_backend.maybe_lost = false;
        }else if (m_picked_move || m_chose_moves){
            //  Else the player ran from it.
            m_backend.maybe_lost = true;
        }
        StoryResult failure = close_story_menu(m_backend);
        if (!failure && m_backend.battle_end == StoryBattleEnd::LOST){
            m_backend.log("Battle: lost.");
            if (!m_mash.may_lose){
                return StoryFailure{.code = "battle_lost", .detail = "the battle was lost"};
            }
        }
        if (!failure && m_mash.until_battle){
            return StoryFailure{.code = "battle_not_started", .detail = "the player could walk again before a battle menu showed"};
        }
        return failure;
    }

    void on_battle_menu(size_t slot, WallClock deadline){
        m_quiet = 0;
        m_nudges = 0;
        m_text_reads = 0;
        m_refusals = 0;

        if (m_mash.flee && m_flee_tries < 2){
            if (slot == BATTLE_SLOT_RUN){
                m_flee_tries++;
                m_backend.tap(BUTTON_A, MASH_RELEASE);
            }else{
                //  Up from Fight goes round to Run.
                m_backend.tap(slot == BATTLE_SLOT_FIGHT ? DPAD_UP : DPAD_DOWN, MASH_RELEASE);
            }
            return;
        }
        if (m_backend.battle_plan.style == StoryBattleStyle::CHOOSE && !m_only_press){
            choose_moves(deadline);
            return;
        }
        if (slot != BATTLE_SLOT_FIGHT){
            //  Down from Run goes round to Fight.
            m_backend.tap(slot == BATTLE_SLOT_RUN ? DPAD_DOWN : DPAD_UP, MASH_RELEASE);
            return;
        }
        const bool change_move = m_backend.battle_plan.change_move && m_turns >= SAME_MOVE_TURNS;
        m_backend.tap(BUTTON_A, MASH_RELEASE);
        if (m_picked_move && !change_move){
            m_turns++;
            return;
        }
        if (!m_backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return !screen.battle_slot; })){
            return;
        }
        m_backend.wait(300ms);
        if (change_move){
            m_backend.log("Battle: still not over with this move: on to the next one.");
            m_backend.tap(DPAD_DOWN, 300ms);
        }else{
            pick_move();
        }
        m_backend.tap(BUTTON_A, MASH_RELEASE);
        m_picked_move = true;
        m_turns = 1;
    }

    //  Up to the end of the battle, or to where the program that reads it cannot go
    //  on. It gets another chance at the next battle menu.
    void choose_moves(WallClock deadline){
        constexpr size_t MOST_LOST_TRACKS = 2;
        switch (play_story_battle(m_backend, m_signs, deadline)){
        case StoryBattleStop::NO_BATTLE:
            if (m_lost_tracks == 0){
                m_backend.unread_battles = 0;
            }
            break;
        case StoryBattleStop::NO_TIME:
            break;
        case StoryBattleStop::LOST_TRACK:
            if (m_lost_tracks == 0 && ++m_backend.unread_battles == MOST_UNREAD_BATTLES){
                m_backend.log("Battle: another one that cannot be read. The next ones of this checkpoint are not tried.");
            }
            m_lost_tracks++;
            m_only_press = m_lost_tracks >= MOST_LOST_TRACKS;
            break;
        case StoryBattleStop::DOUBLE_BATTLE:
            m_only_press = true;
            break;
        }
        if (m_only_press){
            m_backend.log("Battle: on with one move, turn after turn.");
        }
        //  The cursor can be on any move now.
        m_chose_moves = true;
        m_picked_move = false;
        m_turns = 0;
    }

    //  The list keeps its cursor for the next turns, and for the next battles.
    void pick_move(){
        constexpr size_t MOVES = 4;
        const size_t slot = m_backend.read_move_slot().value_or(0);
        const size_t down = (m_backend.battle_plan.move + MOVES - slot) % MOVES;
        for (size_t c = 0; c < down; c++){
            m_backend.tap(DPAD_DOWN, 300ms);
        }
    }

    //  X did not open the menu: the list of moves, the party after a faint, or
    //  a scene without a text box.
    void nudge(){
        constexpr size_t BEFORE_RECOVERY = 6;
        const bool fights = m_picked_move || m_chose_moves;
        if (fights && is_after_turn()){
            return;
        }
        if (fights && m_nudges < 3){
            press_move();
            return;
        }
        if (m_mash.flee && !fights && m_nudges < BEFORE_RECOVERY && !m_backend.read_move_slot()){
            //  The menu of a battle can have come up right before the X. Then that opened
            //  the list of balls, and an A would throw one.
            m_backend.tap(BUTTON_B, MASH_RELEASE);
            return;
        }
        const size_t step = m_nudges < BEFORE_RECOVERY ? 1 : (m_nudges - BEFORE_RECOVERY) % 4;
        switch (step){
        case 0:
            m_backend.tap(DPAD_DOWN, MASH_RELEASE);
            m_backend.tap(BUTTON_A, MASH_RELEASE);
            break;
        case 2:
            m_backend.tap(BUTTON_B, MASH_RELEASE);
            break;
        default:
            m_backend.tap(m_button, MASH_RELEASE);
        }
    }

    //  After a faint of theirs no list of moves of a turn can show before the next battle
    //  menu. What shows can be the list of the old moves, where an A gives up the first
    //  one. After the dark it is rather an evolution, which B stops, but not for so long.
    //  Returns whether it did something about it.
    bool is_after_turn(){
        constexpr size_t TRIES = 3;
        constexpr size_t EVOLUTION = 12;
        if (!m_signs.dark() && !(m_signs.foe_fainted() && !m_signs.own_fainted())){
            return false;
        }
        const size_t from = m_signs.dark() ? EVOLUTION : 0;
        if (m_nudges < from){
            m_backend.wait(MASH_RELEASE);
            return true;
        }
        if (m_nudges < from + TRIES){
            m_backend.tap(BUTTON_B, MASH_RELEASE);
            m_answers.on_left_list();
            return true;
        }
        return false;
    }

    //  A move without PP gives one short text and the list again. After two of
    //  those the next move is tried.
    void press_move(){
        if (m_text_reads > 2){
            m_refusals = 0;
        }else if (m_text_reads > 0){
            m_refusals++;
        }
        m_text_reads = 0;
        if (m_refusals >= 2){
            m_backend.log("Battle: the move did nothing (no PP left?): on to the next one.");
            m_backend.move_refused = true;
            m_refusals = 0;
            m_turns = 0;
            m_backend.tap(DPAD_DOWN, MASH_RELEASE);
        }
        m_backend.tap(BUTTON_A, MASH_RELEASE);
    }

    SwShStoryBackend& m_backend;
    const StoryMash& m_mash;
    const Button m_button;
    StoryBattleSigns m_signs;
    StoryBattleAnswers m_answers;

    //  Looks in a row with nothing known on the screen.
    size_t m_quiet = 0;
    //  Times in a row that X did not open the menu.
    size_t m_nudges = 0;
    size_t m_flee_tries = 0;
    bool m_picked_move = false;
    //  Turns in a row with the move that the cursor is on.
    size_t m_turns = 0;
    //  Looks at a text or a fade since the last A on a move, and how many
    //  times in a row a move was refused.
    size_t m_text_reads = 0;
    size_t m_refusals = 0;
    //  Whether the program that reads a battle had this one, how often it was lost
    //  there, and whether that is enough.
    bool m_chose_moves = false;
    size_t m_lost_tracks = 0;
    bool m_only_press;
};

}   //  namespace

StoryResult mash_story(SwShStoryBackend& backend, const StoryMash& mash){
    return StoryMasher(backend, mash).run();
}

bool story_control_is_free(SwShStoryBackend& backend, StoryResult& failure){
    if (!press_x_to_look(backend, false).main_menu){
        return false;
    }
    failure = close_story_menu(backend);
    return !failure;
}


namespace{

//  A text or a scene started within the time.
bool talk_starts(SwShStoryBackend& backend, const StoryTalk& talk){
    if (!talk.wait_for_them){
        backend.tap(BUTTON_A, 400ms);
    }
    return backend.wait_for_screen(talk.start_timeout, [](const StoryScreen& screen){ return screen.dialog_or_fade(); });
}

}   //  namespace

StoryResult talk_story(SwShStoryBackend& backend, const StoryTalk& talk){
    if (talk.faces.empty()){
        if (talk_starts(backend, talk)){
            return mash_story(backend, talk.mash);
        }
        if (talk.wait_for_them){
            return StoryFailure{.code = "scene_no_text", .detail = "no text or scene started"};
        }
    }
    StoryFailure none{.code = "talk_no_text", .detail = "A did not start a text or a scene"};
    for (double degrees : talk.faces){
        backend.stick(degrees, 150ms, 300ms, Pokemon::StoryPace::WALK);
        if (talk_starts(backend, talk)){
            StoryResult result = mash_story(backend, talk.mash);
            if (!result || result->code != "battle_not_started"){
                return result;
            }
            //  Someone who was beaten before can stand beside the one who fights.
            none = std::move(*result);
            backend.log_detail(std::format("Talk: no battle with who is at {:.0f} degrees.", degrees));
            continue;
        }
        backend.log_detail(std::format("Talk: nobody at {:.0f} degrees.", degrees));
    }
    return none;
}



}
}
}
