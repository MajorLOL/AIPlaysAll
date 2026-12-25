/*  PokemonSwSh AutoStory: menus, text and battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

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

StoryResult confirm_story_control(SwShStoryBackend& backend){
    if (backend.read_screen().y_comm){
        return std::nullopt;
    }
    if (StoryResult failure = open_story_menu(backend)){
        return failure;
    }
    return close_story_menu(backend);
}

StoryResult save_story(SwShStoryBackend& backend){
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
    backend.tap(BUTTON_A, 500ms);
    if (!shows(StorySaveScreen::SAVING_OR_DONE, 12s)){
        return StoryFailure{.code = "save_not_started", .detail = "A did not start the save"};
    }
    if (!shows(StorySaveScreen::NOT_SHOWN, 12s)){
        return StoryFailure{.code = "save_not_finished", .detail = "the save screen did not close"};
    }
    return std::nullopt;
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
    if (StoryResult failure = open_story_menu(backend)){
        return failure;
    }
    //  The bag, two tiles to the right of where the cursor is kept.
    backend.tap(DPAD_RIGHT, 400ms);
    backend.tap(DPAD_RIGHT, 400ms);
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
    backend.tap(DPAD_LEFT, 400ms);
    backend.tap(DPAD_LEFT, 400ms);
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

class StoryMasher{
public:
    StoryMasher(SwShStoryBackend& backend, const StoryMash& mash)
        : m_backend(backend)
        , m_mash(mash)
        , m_button(mash.with_b ? BUTTON_B : BUTTON_A)
    {}

    StoryResult run(){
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
            if (screen.battle_slot){
                if (m_mash.until_battle){
                    return std::nullopt;
                }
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
                const StoryScreen after = press_x();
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
        StoryResult failure = close_story_menu(m_backend);
        if (!failure && m_mash.until_battle){
            return StoryFailure{.code = "battle_not_started", .detail = "the player could walk again before a battle menu showed"};
        }
        return failure;
    }

    StoryScreen press_x(){
        m_backend.tap(BUTTON_X, 550ms);
        const StoryScreen screen = m_backend.read_screen();
        if (screen.main_menu || (m_mash.until_battle && screen.battle_slot)){
            return screen;
        }
        //  Right after a scene the menu can take longer to show. An A then
        //  would open the Pokedex in it.
        m_backend.wait(400ms);
        return m_backend.read_screen();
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
        m_backend.tap(BUTTON_A, MASH_RELEASE);
        if (m_picked_move){
            return;
        }
        //  The starter's Water, Fire or Grass move. The list keeps its cursor
        //  for the next turns.
        if (!m_backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return !screen.battle_slot; })){
            return;
        }
        m_backend.wait(300ms);
        m_backend.tap(DPAD_DOWN, 300ms);
        m_backend.tap(DPAD_DOWN, 300ms);
        m_backend.tap(BUTTON_A, MASH_RELEASE);
        m_picked_move = true;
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
            m_backend.tap(DPAD_DOWN, MASH_RELEASE);
        }
        m_backend.tap(BUTTON_A, MASH_RELEASE);
    }

    SwShStoryBackend& m_backend;
    const StoryMash& m_mash;
    const Button m_button;

    //  Looks in a row with nothing known on the screen.
    size_t m_quiet = 0;
    //  Times in a row that X did not open the menu.
    size_t m_nudges = 0;
    size_t m_flee_tries = 0;
    bool m_picked_move = false;
    //  Looks at a text or a fade since the last A on a move, and how many
    //  times in a row a move was refused.
    size_t m_text_reads = 0;
    size_t m_refusals = 0;
};

}   //  namespace

StoryResult mash_story(SwShStoryBackend& backend, const StoryMash& mash){
    return StoryMasher(backend, mash).run();
}

StoryResult talk_story(SwShStoryBackend& backend, bool until_battle){
    backend.tap(BUTTON_A, 400ms);
    if (!backend.wait_for_screen(2500ms, [](const StoryScreen& screen){ return screen.dialog_or_fade(); })){
        return StoryFailure{.code = "talk_no_text", .detail = "A did not start a text or a scene"};
    }
    return mash_story(backend, StoryMash{.until_battle = until_battle});
}



}
}
}
