/*  PokemonSwSh AutoStory: menus, text and battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <format>
#include "PokemonSwSh_AutoStoryMenus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//
//  The X menu
//

StoryResult open_story_menu(SwShStoryBackend& backend){
    if (backend.read_screen().main_menu){
        return std::nullopt;
    }
    backend.tap(BUTTON_X, 500ms);
    if (backend.wait_for_screen(5s, [](const StoryScreen& screen){ return screen.main_menu; })){
        return std::nullopt;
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

StoryResult confirm_story_control(SwShStoryBackend& backend){
    if (backend.read_screen().y_comm){
        return std::nullopt;
    }
    if (StoryResult failure = open_story_menu(backend)){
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

StoryResult expect_new_story_goal(SwShStoryBackend& backend, const StoryGoal& before, const std::string& what){
    const StoryGoal goal = look_at_story_goal(backend);
    if (!goal.shows() || !before.shows()){
        backend.log(std::format("{}: the goal in the menu is not seen, so this is not sure. Going on.", what));
        return std::nullopt;
    }
    if (same_story_goal(goal, before)){
        return StoryFailure{.code = "same_goal", .detail = std::format("{}: the menu still gives the same goal", what)};
    }
    backend.log_detail(std::format("{}: the game gives the next goal.", what));
    return std::nullopt;
}

namespace{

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

//  X in the overworld opens the menu. Right after a scene that can take a
//  moment longer, and an A then would open the Pokedex in it.
StoryScreen press_x_to_look(SwShStoryBackend& backend, bool or_battle){
    backend.tap(BUTTON_X, 550ms);
    const StoryScreen screen = backend.read_screen();
    if (screen.main_menu || (or_battle && screen.battle_slot)){
        return screen;
    }
    backend.wait(400ms);
    return backend.read_screen();
}

//  Who won a battle, from what shows after its last menu: whose HP bar was empty,
//  the prize, and what the game says to the loser. The last battle menu shows in
//  every battle that goes on, so all of it starts over there.
class BattleSigns{
public:
    bool in_battle() const{
        return m_in_battle;
    }
    void on_menu(){
        *this = BattleSigns();
        m_in_battle = true;
    }
    void on_look(SwShStoryBackend& backend, const StoryScreen& screen){
        const BattleView view = backend.read_battle();
        m_dark |= screen.fade != StoryFade::NONE;
        //  People speak in the white box once the battle is over. What looks like
        //  a bar then is none.
        m_talk |= screen.dialog == StoryDialog::WHITE;
        if (!m_talk){
            m_own_empty += view.own_hp == 0;
            m_opponent_empty += view.opponent_hp == 0;
        }
        if (screen.dialog == StoryDialog::NONE){
            return;
        }
        //  The words are only known in English, and a number alone can be the
        //  money of the loser. Reading is slow: only when the battle can be over.
        m_texts++;
        constexpr size_t TEXTS_OF_A_TURN = 6;
        if (m_lost || m_prize || !backend.is_english() ||
            !(m_dark || m_own_empty || m_opponent_empty || m_texts > TEXTS_OF_A_TURN)
        ){
            return;
        }
        const std::string says = backend.read_text_box();
        //  "Lv. 100" is no prize.
        constexpr uint32_t LEAST_PRIZE = 200;
        if (says_battle_lost(says)){
            m_lost = true;
        }else if (parse_battle_money(says).value_or(0) >= LEAST_PRIZE){
            m_prize = true;
        }
    }
    StoryBattleEnd end() const{
        if (!m_in_battle){
            return StoryBattleEnd::NO_BATTLE;
        }
        if (m_lost){
            return StoryBattleEnd::LOST;
        }
        if (m_prize){
            return StoryBattleEnd::WON;
        }
        //  Poison or a recoil can empty both. And a loss makes the program go
        //  back to its save, so one picture is not enough for it.
        if (m_opponent_empty > 0){
            return m_own_empty == 0 ? StoryBattleEnd::WON : StoryBattleEnd::UNCLEAR;
        }
        return m_own_empty >= 2 ? StoryBattleEnd::LOST : StoryBattleEnd::UNCLEAR;
    }

private:
    bool m_in_battle = false;
    bool m_dark = false;
    bool m_talk = false;
    bool m_lost = false;
    bool m_prize = false;
    size_t m_own_empty = 0;
    size_t m_opponent_empty = 0;
    size_t m_texts = 0;
};

class StoryMasher{
public:
    StoryMasher(SwShStoryBackend& backend, const StoryMash& mash)
        : m_backend(backend)
        , m_mash(mash)
        , m_button(mash.with_b ? BUTTON_B : BUTTON_A)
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
                return StoryFailure{
                    .code = "mash_timeout",
                    .detail = std::format("the player could not walk after {} s", m_mash.timeout.count() / 1000)
                };
            }
            if (m_signs.in_battle() && !screen.battle_slot){
                m_signs.on_look(m_backend, screen);
            }
            if (screen.battle_slot){
                if (m_mash.until_battle){
                    return std::nullopt;
                }
                m_signs.on_menu();
                on_battle_menu(*screen.battle_slot);
            }else if (screen.dialog_or_fade()){
                m_backend.tap(m_button, MASH_RELEASE);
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
                nudge();
                m_quiet = 0;
                m_nudges++;
            }
        }
    }

private:
    StoryResult in_control(){
        m_backend.battle_end = m_signs.end();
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

    void on_battle_menu(size_t slot){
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
        if (m_picked_move && m_nudges < 3){
            press_move();
            return;
        }
        constexpr size_t BEFORE_RECOVERY = 6;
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
            m_refusals = 0;
            m_turns = 0;
            m_backend.tap(DPAD_DOWN, MASH_RELEASE);
        }
        m_backend.tap(BUTTON_A, MASH_RELEASE);
    }

    SwShStoryBackend& m_backend;
    const StoryMash& m_mash;
    const Button m_button;
    BattleSigns m_signs;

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
    for (double degrees : talk.faces){
        backend.stick(degrees, 150ms, 300ms, Pokemon::StoryPace::WALK);
        if (talk_starts(backend, talk)){
            return mash_story(backend, talk.mash);
        }
        backend.log_detail(std::format("Talk: nobody at {:.0f} degrees.", degrees));
    }
    return StoryFailure{.code = "talk_no_text", .detail = "A did not start a text or a scene"};
}



}
}
}
