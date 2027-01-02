/*  AIPlaysAll Auto Story of the DS games: the menus outside battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "DsStory_Menus.h"
#include "DsStory_Memory_Layout.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{



//
//  Facts about the games
//

struct FieldMoveFact{
    uint16_t move;
    PartyAction action;
    //  Can't be forgotten outside the house of the move deleter.
    bool hidden_machine;
};

struct MenuFacts{
    const char* game_code;
    //  In the order of the briefcase.
    std::array<uint16_t, 3> starters;
    std::span<const FieldMoveFact> field_moves;
    //  Ten of the one come with one of the other.
    uint16_t ball;
    uint16_t ball_as_gift;
    //  The first machine and the last one; more than this many of one don't fit.
    uint16_t first_machine;
    uint16_t last_machine;
    int most_machines;
    int most_of_others;
};

namespace{

constexpr FieldMoveFact FIELD_MOVES_4[] = {
    { 15, PartyAction::CUT, true},
    { 19, PartyAction::FLY, true},
    { 57, PartyAction::SURF, true},
    { 70, PartyAction::STRENGTH, true},
    {127, PartyAction::WATERFALL, true},
    {249, PartyAction::ROCK_SMASH, true},
    {431, PartyAction::ROCK_CLIMB, true},
    {432, PartyAction::DEFOG, true},
    { 91, PartyAction::DIG, false},
    {100, PartyAction::TELEPORT, false},
    {135, PartyAction::SOFTBOILED, false},
    {148, PartyAction::FLASH, false},
    {208, PartyAction::MILK_DRINK, false},
    {230, PartyAction::SWEET_SCENT, false},
    {448, PartyAction::CHATTER, false},
};

constexpr MenuFacts FACTS[] = {
    {"CPUE", {387, 390, 393}, FIELD_MOVES_4, 4, 12, 328, 427, 99, 999},
    {"ADAE", {387, 390, 393}, FIELD_MOVES_4, 4, 12, 328, 427, 99, 999},
    {"APAE", {387, 390, 393}, FIELD_MOVES_4, 4, 12, 328, 427, 99, 999},
};

}



//
//  How fast
//

namespace{

//  All in pictures. A press that nothing came of is done again after so many.
constexpr uint64_t TRY_AGAIN = 20;
//  A button is held no longer than this when the game doesn't look at it.
constexpr uint32_t LONGEST_PRESS = 40;
//  A press that the game missed is missed for as long as it lasts. So after
//  this many it is let go, and pressed anew.
constexpr uint32_t UNSEEN_PRESS = 12;
//  After a change of map a script can still start: the player is free when he
//  was it for this long.
constexpr uint64_t SURELY_FREE = 8;
//  Longer than any step of a player who nobody tells to walk.
constexpr uint64_t LONGEST_STEP = 40;
//  A script that waits for something that isn't known may want a button.
constexpr uint64_t TRY_B_AFTER = 300;
//  Two loops of the game, as UiFrame::loops counts them.
constexpr uint32_t TWO_LOOPS = 4;
//  No menu needs so many presses.
constexpr uint32_t MOST_PRESSES = 20000;

constexpr int YES_ROW = 0;
constexpr int NO_ROW = 1;
constexpr int DO_NOT_LEARN = 4;

std::string to_hex(uint32_t value){
    char text[16];
    std::snprintf(text, sizeof(text), "0x%X", (unsigned)value);
    return text;
}

//  Empty: this is no UTF-8.
std::optional<std::u32string> letters_of(const std::string& text){
    std::u32string letters;
    for (size_t c = 0; c < text.size();){
        const uint8_t first = (uint8_t)text[c];
        const size_t more = first < 0x80 ? 0 : (first & 0xE0) == 0xC0 ? 1 : (first & 0xF0) == 0xE0 ? 2 : 4;
        if (more == 4 || c + more >= text.size()){
            return std::nullopt;
        }
        char32_t letter = more == 0 ? first : more == 1 ? first & 0x1F : first & 0x0F;
        for (size_t i = 1; i <= more; i++){
            const uint8_t next = (uint8_t)text[c + i];
            if ((next & 0xC0) != 0x80){
                return std::nullopt;
            }
            letter = (letter << 6) | (next & 0x3F);
        }
        letters.push_back(letter);
        c += more + 1;
    }
    return letters;
}

}



//
//  What the game shows
//

MenuScreen look_at_screen(const GameMemory& memory){
    MenuScreen screen;
    screen.scene = memory.scene();
    const UiFrame ui = memory.frame();
    screen.printing = ui.text_printing;
    screen.waits = ui.text_waits_for_button;
    screen.fade = ui.fade_running;
    switch (screen.scene.scene){
    case Scene::FIELD:
        screen.field = memory.field();
        if (screen.field){
            if (screen.field->has_task(FieldTask::SCRIPT)){
                screen.script = memory.script();
            }
            if (screen.field->has_task(FieldTask::START_MENU)){
                screen.start_menu = memory.start_menu();
            }
            if (screen.field->has_task(FieldTask::SHOP)){
                screen.shop = memory.shop();
            }
        }
        break;
    case Scene::LOADING:
        screen.field = memory.field();
        break;
    case Scene::BAG:
        screen.bag = memory.bag_menu();
        break;
    case Scene::PARTY_MENU:
        screen.party = memory.party_menu();
        break;
    case Scene::SUMMARY:
        screen.summary = memory.summary();
        break;
    case Scene::OPTIONS:
        screen.options = memory.options();
        break;
    case Scene::NAMING:
        screen.naming = memory.naming();
        break;
    case Scene::CHOOSE_STARTER:
        screen.starter = memory.starter();
        break;
    case Scene::MAIN_MENU:
        screen.main_menu = memory.main_menu();
        break;
    case Scene::ROWAN_INTRO:
        screen.rowan = memory.rowan_intro();
        break;
    case Scene::EVOLUTION:
        screen.evolution = memory.evolution();
        break;
    case Scene::MOVE_TUTOR:
        screen.tutor = memory.move_tutor();
        break;
    case Scene::TOWN_MAP:
        screen.town_map = memory.town_map();
        break;
    default:
        break;
    }
    return screen;
}


namespace{

//  A screen is only closed when the next one is there: what was chosen in it is
//  done with in between.
bool is_there(const MenuScreen& screen){
    return screen.scene.scene != Scene::LOADING && screen.scene.scene != Scene::UNKNOWN && screen.scene.running;
}

std::string describe_menu(const MenuState& menu){
    std::string text = ", menu row " + std::to_string(menu.selected()) + " of [";
    for (size_t c = 0; c < menu.values.size() && c < 24; c++){
        text += (c == 0 ? "" : " ") + std::to_string(menu.values[c]);
    }
    text += menu.values.size() > 24 ? " ...]" : "]";
    if (!menu.accepts_input){
        text += " (busy)";
    }
    return text;
}
std::string describe_menu(const std::optional<MenuState>& menu){
    return menu ? describe_menu(*menu) : std::string();
}

}

std::string describe(const MenuScreen& screen){
    std::string text = to_string(screen.scene.scene);
    if (screen.scene.below != screen.scene.scene){
        text += std::string(" on ") + to_string(screen.scene.below);
    }
    text += " (state " + std::to_string(screen.scene.state) + (screen.scene.running ? "" : ", not running");
    if (screen.scene.scene == Scene::OTHER_SCREEN || screen.scene.scene == Scene::UNKNOWN){
        text += ", overlay " + to_hex(screen.scene.overlay) + ", function " + to_hex(screen.scene.function);
    }
    text += ")";
    if (screen.printing || screen.waits){
        text += screen.waits ? ", a text waits for a button" : ", a text is printed";
    }
    if (screen.fade){
        text += ", the picture fades";
    }
    if (screen.field){
        text += screen.field->player_free ? ", the player is free" : "";
        text += screen.field->loaded ? "" : ", no map";
        text += screen.field->paused ? ", paused" : "";
        for (FieldTask task : screen.field->tasks){
            text += std::string(", task ") + to_string(task);
        }
        if (screen.field->task() == FieldTask::OTHER){
            text += " " + to_hex(screen.field->task_function);
        }
    }
    if (screen.script){
        const ScriptState& script = *screen.script;
        text += ", script " + std::to_string(script.id) + " at " + to_hex(script.position) + " waits for " + to_string(script.wait);
        if (script.has_sub_script){
            text += ", beside it " + to_hex(script.sub_position) + " waits for " + to_string(script.sub_wait);
        }
        if (script.asks() == ScriptWait::OTHER){
            text += " " + to_hex(script.wait_function);
        }
        text += ", text " + std::to_string(script.message) + " of file " + std::to_string(script.bank) + describe_menu(script.menu);
    }
    if (screen.start_menu){
        text += ", start menu row " + std::to_string(screen.start_menu->cursor) + " of " + std::to_string(screen.start_menu->entries.size()) +
            (screen.start_menu->accepts_input ? "" : " (busy)");
    }
    if (screen.shop){
        const ShopState& shop = *screen.shop;
        text += ", shop phase " + std::to_string((int)shop.phase) + ", item " + std::to_string(shop.item) + ", " +
            std::to_string(shop.count) + " of " + std::to_string(shop.max_count) + describe_menu(shop.menu);
    }
    if (screen.bag){
        const BagMenuState& bag = *screen.bag;
        text += ", mode " + std::to_string((int)bag.mode) + ", phase " + std::to_string((int)bag.phase) + ", pocket " + std::to_string((int)bag.pocket) +
            ", row " + std::to_string(bag.selected) + ", item " + std::to_string(bag.item) + ", " +
            std::to_string(bag.count) + " of " + std::to_string(bag.max_count) + describe_menu(bag.menu);
    }
    if (screen.party){
        const PartyMenuState& party = *screen.party;
        text += ", mode " + std::to_string((int)party.mode) + ", phase " + std::to_string((int)party.phase) + ", slot " + std::to_string(party.slot) +
            ", item " + std::to_string(party.item) + ", move " + std::to_string(party.move) + ", question " + std::to_string((int)party.question) +
            describe_menu(party.menu);
    }
    if (screen.summary){
        text += ", page " + std::to_string(screen.summary->page) + ", row " + std::to_string(screen.summary->cursor) +
            (screen.summary->selecting_move ? ", which move to forget" : "") + (screen.summary->message ? ", a message" : "") +
            (screen.summary->accepts_input ? "" : " (busy)");
    }
    if (screen.options){
        text += ", row " + std::to_string(screen.options->cursor) + ", values";
        for (uint8_t value : screen.options->values){
            text += " " + std::to_string((int)value);
        }
        text += screen.options->asks_to_save ? ", asks to keep them" : screen.options->accepts_input ? "" : " (busy)";
    }
    if (screen.naming){
        text += ", keyboard " + std::to_string((int)screen.naming->kind) + ", page " + std::to_string(screen.naming->page) + ", key " +
            std::to_string(screen.naming->cursor_x) + "/" + std::to_string(screen.naming->cursor_y) + ", " +
            std::to_string(screen.naming->text.size()) + " letters" + (screen.naming->accepts_input ? "" : " (busy)");
    }
    if (screen.starter){
        text += ", phase " + std::to_string((int)screen.starter->phase) + ", ball " + std::to_string(screen.starter->cursor) + describe_menu(screen.starter->menu);
    }
    if (screen.main_menu){
        text += ", row " + std::to_string(screen.main_menu->cursor) + (screen.main_menu->alert_open ? ", a message" : "") +
            (screen.main_menu->confirms_new_game ? ", asks about a new game" : "") + (screen.main_menu->accepts_input ? "" : " (busy)");
    }
    if (screen.rowan){
        text += ", step " + std::to_string(screen.rowan->state) + ", needs " + std::to_string((int)screen.rowan->need) + describe_menu(screen.rowan->menu);
    }
    if (screen.evolution){
        text += ", " + std::to_string(screen.evolution->from) + " into " + std::to_string(screen.evolution->into) + ", step " +
            std::to_string((int)screen.evolution->step) + describe_menu(screen.evolution->menu);
    }
    if (screen.tutor){
        text += ", phase " + std::to_string((int)screen.tutor->phase) + describe_menu(screen.tutor->menu);
    }
    if (screen.town_map){
        text += ", mode " + std::to_string((int)screen.town_map->mode) + ", cell " + std::to_string(screen.town_map->cursor_x) + "/" +
            std::to_string(screen.town_map->cursor_z) + (screen.town_map->accepts_input ? "" : " (busy)");
    }
    return text;
}


MenuError::MenuError(const std::string& problem, std::string state)
    : std::runtime_error(problem + " The game shows: " + state + ".")
    , m_state(std::move(state))
{}

ScriptAnswers refuse_everything(){
    ScriptAnswers answers;
    answers.yes_no = false;
    answers.menu = ScriptAnswers::Menu::CANCEL;
    return answers;
}

ForgetChoice forget_nothing(){
    return [](const Pokemon&, uint16_t){ return DO_NOT_LEARN; };
}
ForgetChoice forget_slot(int slot){
    return [slot](const Pokemon&, uint16_t){ return slot; };
}
ForgetChoice forget_moves(std::vector<uint16_t> moves){
    return [known = std::move(moves)](const Pokemon& pokemon, uint16_t){
        for (uint16_t move : known){
            for (int slot = 0; slot < 4; slot++){
                if (pokemon.moves[(size_t)slot].id == move){
                    return slot;
                }
            }
        }
        return DO_NOT_LEARN;
    };
}



//
//  Pressing
//

FieldMenus::FieldMenus(DsConsole& console, Log log)
    : m_console(console)
    , m_memory(console)
    , m_log(std::move(log))
    , m_menu_patience(3600)
    , m_text_patience(3 * 3600)
{}

void FieldMenus::set_patience(uint32_t menus, uint32_t texts){
    m_menu_patience = menus;
    m_text_patience = texts;
}

bool FieldMenus::Action::same_as(const Action& other) const{
    return kind == other.kind && buttons == other.buttons && touch.x == other.touch.x && touch.y == other.touch.y;
}

void FieldMenus::fail(const std::string& problem) const{
    throw MenuError("While " + m_task + ": " + problem, describe(look_at_screen(m_memory)));
}
void FieldMenus::log(const std::string& text) const{
    if (m_log){
        m_log(text);
    }
}

void FieldMenus::picture(uint16_t buttons, std::optional<Touch> touch){
    const bool unseen = buttons != BUTTON_NONE && buttons == m_pressing && (m_memory.frame().held & buttons) != buttons;
    m_pressing = buttons;
    m_unseen = unseen ? m_unseen + 1 : 0;
    if (m_unseen > UNSEEN_PRESS){
        m_unseen = m_unseen >= UNSEEN_PRESS + 4 ? 0 : m_unseen;
        buttons = BUTTON_NONE;
    }
    m_console.frame(buttons, touch);
}

void FieldMenus::let_go(){
    for (uint32_t c = 0; c < LONGEST_PRESS; c++){
        const UiFrame ui = m_memory.frame();
        if (ui.held == 0 && !ui.touching){
            return;
        }
        picture(BUTTON_NONE);
    }
}

//  Until the game has seen it, has seen it go, and has had two loops to act on
//  it. So what is read after this is what the press did.
void FieldMenus::do_press(uint16_t buttons, std::optional<Touch> touch){
    //  What is down already is not new to the game.
    let_go();

    auto is_down = [&](const UiFrame& ui){
        return touch ? ui.touching : (ui.held & buttons) == buttons;
    };
    std::optional<uint32_t> seen_at;
    for (uint32_t c = 0; c < LONGEST_PRESS && !seen_at; c++){
        picture(buttons, touch);
        const UiFrame ui = m_memory.frame();
        if (is_down(ui)){
            seen_at = ui.loops;
        }
    }
    for (uint32_t c = 0; c < LONGEST_PRESS; c++){
        picture(BUTTON_NONE);
        const UiFrame ui = m_memory.frame();
        if (!seen_at || (ui.held == 0 && !ui.touching && ui.loops - *seen_at >= TWO_LOOPS)){
            break;
        }
    }
}

//  One picture of a text. Letters come faster while the button is held, but
//  only when it went down after the text began. At an arrow, and at the end of
//  a text, it has to go down anew.
void FieldMenus::read_text(uint16_t button, bool waits, uint32_t position){
    const UiFrame ui = m_memory.frame();
    if (m_console.frames() != m_text_at || position != m_text_position){
        m_text_let_go = true;
        m_text_position = position;
    }
    const bool is_down = (ui.held & button) != 0;
    m_text_let_go = m_text_let_go && is_down;
    const bool down = !m_text_let_go && (!waits || !is_down);
    picture(down ? button : (uint16_t)BUTTON_NONE);
    m_text_at = m_console.frames();
}

void FieldMenus::drive(const std::string& task, uint32_t patience, const Decide& decide){
    m_task = task;
    m_free_since.reset();
    m_quiet_since.reset();
    m_same_since = m_console.frames();
    if (!m_memory.problem().empty()){
        fail(m_memory.problem());
    }

    std::optional<MenuScreen> last;
    //  The last press: what it was, on which screen, and when.
    std::optional<Action> pressed;
    MenuScreen pressed_on;
    uint64_t pressed_at = 0;
    uint32_t presses = 0;

    while (true){
        MenuScreen screen = look_at_screen(m_memory);
        const uint64_t now = m_console.frames();
        if (!last || *last != screen){
            last = screen;
            m_same_since = now;
        }else if (now - m_same_since > patience){
            fail("nothing happens any more.");
        }
        if (!screen.field || !screen.field->player_free || screen.scene.scene != Scene::FIELD){
            m_free_since.reset();
        }else if (!m_free_since){
            m_free_since = now;
        }
        //  The Bicycle rolls down the Cycling Road and never stands still there.
        if (
            !screen.field || !screen.field->loaded || screen.field->paused || !screen.field->tasks.empty() ||
            screen.fade || screen.scene.scene != Scene::FIELD
        ){
            m_quiet_since.reset();
        }else if (!m_quiet_since){
            m_quiet_since = now;
        }

        const Action action = decide(screen);
        switch (action.kind){
        case Action::Kind::WAIT:
            picture(BUTTON_NONE);
            break;
        case Action::Kind::HOLD:
            picture(action.buttons);
            break;
        case Action::Kind::READ:
        case Action::Kind::GO_ON:{
            const uint32_t position =
                !screen.script ? screen.scene.state :
                screen.script->has_sub_script ? screen.script->sub_position : screen.script->position;
            read_text(action.buttons, screen.waits || action.kind == Action::Kind::GO_ON, position);
            break;
        }
        case Action::Kind::PRESS:
        case Action::Kind::TAP:
            if (pressed && pressed->same_as(action) && pressed_on == screen && now - pressed_at < TRY_AGAIN){
                picture(BUTTON_NONE);
                break;
            }
            if (++presses > MOST_PRESSES){
                fail("there is no end to it.");
            }
            pressed = action;
            pressed_on = std::move(screen);
            do_press(action.buttons, action.kind == Action::Kind::TAP ? std::optional<Touch>(action.touch) : std::nullopt);
            pressed_at = m_console.frames();
            break;
        case Action::Kind::DONE:
            let_go();
            return;
        }
    }
}

bool FieldMenus::walks(const MenuScreen& screen) const{
    return screen.field && screen.field->player_free && m_free_since && m_console.frames() - *m_free_since >= SURELY_FREE;
}



//
//  The next step towards something
//

//  A text that has to be read away. When no letters come and no arrow is there
//  it is at its end, or not quite there yet.
FieldMenus::Action FieldMenus::message(const MenuScreen& screen, uint16_t button){
    if (screen.printing || screen.waits){
        return Action{Action::Kind::READ, button, {}};
    }
    return press(button);
}

FieldMenus::Action FieldMenus::choose_in_line(int now, int wanted, int count, bool wraps){
    if (now == wanted){
        return press(BUTTON_A);
    }
    const int down = (wanted - now + count) % count;
    const bool goes_down = wraps ? down <= count - down : wanted > now;
    return press(goes_down ? BUTTON_DOWN : BUTTON_UP);
}
FieldMenus::Action FieldMenus::choose_row(const MenuState& menu, int row){
    if (!menu.accepts_input){
        return wait();
    }
    const int count = (int)menu.values.size();
    const int now = menu.selected();
    const int distance = row - now;
    if (menu.columns > 1){
        const int rows = count / menu.columns;
        if (distance >= rows || distance <= -rows){
            return press(distance > 0 ? BUTTON_RIGHT : BUTTON_LEFT);
        }
        return choose_in_line(now, row, count, false);
    }
    if (menu.list && (distance >= 5 || distance <= -5)){
        return hold(distance > 0 ? BUTTON_DOWN : BUTTON_UP);
    }
    return choose_in_line(now, row, count, menu.wraps);
}
FieldMenus::Action FieldMenus::choose_yes_no(const std::optional<MenuState>& menu, bool yes){
    if (!menu || menu->values.size() < 2){
        return wait();
    }
    return choose_row(*menu, yes ? YES_ROW : NO_ROW);
}

//  Up and down change it by one and go round, left and right change it by ten
//  and stop at the ends.
FieldMenus::Action FieldMenus::set_count(int count, int wanted, int max){
    if (count == wanted){
        return press(BUTTON_A);
    }
    if (max <= 0 || count < 1 || count > max || wanted > max){
        return wait();
    }
    //  From the end backwards: how many presses it takes from everywhere.
    std::vector<int> steps((size_t)max + 1, -1);
    std::vector<int> open{count};
    steps[(size_t)count] = 0;
    struct Step{
        uint16_t button;
        int count;
    };
    auto next = [max](int from){
        return std::array<Step, 4>{{
            {BUTTON_RIGHT, std::min(from + 10, max)},
            {BUTTON_LEFT, std::max(from - 10, 1)},
            {BUTTON_UP, from == max ? 1 : from + 1},
            {BUTTON_DOWN, from == 1 ? max : from - 1},
        }};
    };
    std::vector<uint16_t> first((size_t)max + 1, BUTTON_NONE);
    for (size_t c = 0; c < open.size(); c++){
        const int from = open[c];
        if (from == wanted){
            return press(first[(size_t)from]);
        }
        for (const Step& step : next(from)){
            if (steps[(size_t)step.count] >= 0){
                continue;
            }
            steps[(size_t)step.count] = steps[(size_t)from] + 1;
            first[(size_t)step.count] = from == count ? step.button : first[(size_t)from];
            open.emplace_back(step.count);
        }
    }
    return wait();
}

FieldMenus::Action FieldMenus::close_menus(const MenuScreen& screen){
    ScriptAnswers no = refuse_everything();
    switch (screen.scene.scene){
    case Scene::UNKNOWN:
    case Scene::LOADING:
    case Scene::CUTSCENE:
        return wait();

    case Scene::FIELD:
        if (walks(screen)){
            return done();
        }
        if (!screen.field){
            return wait();
        }
        if (screen.start_menu && screen.start_menu->accepts_input){
            return press(BUTTON_B);
        }
        if (screen.field->task() == FieldTask::SHOP && screen.shop){
            switch (screen.shop->phase){
            case ShopPhase::CHOOSE_ACTION:
            case ShopPhase::CHOOSE_ITEM:
            case ShopPhase::COUNT:
            case ShopPhase::CONFIRM:
                return press(BUTTON_B);
            case ShopPhase::MESSAGE:
            case ShopPhase::GOODBYE:
                return message(screen, BUTTON_B);
            default:
                return wait();
            }
        }
        return script_step(screen, no);

    case Scene::BAG:
        if (!screen.bag || screen.bag->phase == BagPhase::BUSY){
            return screen.waits ? message(screen, BUTTON_B) : wait();
        }
        if (screen.bag->phase == BagPhase::MESSAGE || screen.bag->phase == BagPhase::USING_ITEM){
            return message(screen, BUTTON_B);
        }
        return press(BUTTON_B);

    case Scene::PARTY_MENU:
        if (!screen.party || screen.party->phase == PartyPhase::BUSY){
            return screen.waits ? message(screen, BUTTON_B) : wait();
        }
        if (screen.party->phase == PartyPhase::MESSAGE){
            return message(screen, BUTTON_B);
        }
        if (screen.party->phase == PartyPhase::YES_NO){
            return choose_yes_no(screen.party->menu, screen.party->question == PartyQuestion::GIVE_UP_MOVE);
        }
        if (screen.party->phase == PartyPhase::CHOOSE_POKEMON && screen.party->cannot_cancel){
            fail("a Pokemon must be chosen here.");
        }
        return press(BUTTON_B);

    case Scene::SUMMARY:
        return screen.summary && (screen.summary->message || screen.summary->accepts_input) ? press(BUTTON_B) : wait();

    case Scene::OPTIONS:
        return screen.options && (screen.options->asks_to_save || screen.options->accepts_input) ? press(BUTTON_B) : wait();

    case Scene::NAMING:
        return screen.naming ? type(*screen.naming, "") : wait();

    case Scene::EVOLUTION:
        if (const std::optional<Action> action = learn_move(screen, forget_nothing(), -1)){
            return *action;
        }
        //  B would stop it.
        return screen.printing || screen.waits ? message(screen, BUTTON_A) : wait();

    case Scene::MOVE_TUTOR:
        if (!screen.tutor || screen.tutor->phase == MoveTutorPhase::BUSY){
            return screen.waits ? message(screen, BUTTON_B) : wait();
        }
        if (screen.tutor->phase == MoveTutorPhase::CHOOSE_MOVE){
            m_leaves_tutor = true;
            return press(BUTTON_B);
        }
        //  Then it asks whether to give up.
        return choose_yes_no(screen.tutor->menu, m_leaves_tutor);

    case Scene::TRAINER_CARD:
    case Scene::POKEDEX:
    case Scene::JOURNAL:
    case Scene::TOWN_MAP:
    case Scene::MAIL:
    case Scene::PC_BOXES:           //  asks "go on with the boxes?": B is no
    case Scene::EGG_HATCH:
    case Scene::OTHER_SCREEN:
        return screen.scene.running ? message(screen, BUTTON_B) : wait();

    default:
        fail("this screen can't just be closed.");
    }
}

FieldMenus::Action FieldMenus::to_start_menu(const MenuScreen& screen){
    if (walks(screen)){
        return press(BUTTON_X);
    }
    if (screen.start_menu && screen.start_menu->accepts_input){
        return wait();
    }
    return close_menus(screen);
}

FieldMenus::Action FieldMenus::to_entry(const MenuScreen& screen, StartMenuEntry entry){
    if (!screen.start_menu || !screen.start_menu->accepts_input){
        return to_start_menu(screen);
    }
    const std::vector<StartMenuEntry>& entries = screen.start_menu->entries;
    const auto found = std::find(entries.begin(), entries.end(), entry);
    if (found == entries.end()){
        fail("the start menu doesn't have what is needed (entry " + std::to_string((int)entry) + ").");
    }
    return choose_in_line(screen.start_menu->cursor, (int)(found - entries.begin()), (int)entries.size(), entries.size() >= 4);
}

FieldMenus::Action FieldMenus::to_bag_item(const BagMenuState& bag, uint16_t item){
    const Bag& contents = bag_now();
    for (int pocket = 0; pocket < (int)contents.pockets.size(); pocket++){
        const std::vector<ItemStack>& stacks = contents.pockets[(size_t)pocket];
        const auto found = std::find_if(stacks.begin(), stacks.end(), [item](const ItemStack& stack){ return stack.item == item; });
        if (found == stacks.end()){
            continue;
        }
        if ((int)bag.pocket != pocket){
            const int right = (pocket - (int)bag.pocket + 8) % 8;
            return press(right <= 4 ? BUTTON_RIGHT : BUTTON_LEFT);
        }
        const int wanted = (int)(found - stacks.begin());
        //  "Close" is the row behind the last item.
        const int now = bag.selected < 0 ? (int)stacks.size() : bag.selected;
        if (now == wanted){
            return bag.item == item ? press(BUTTON_A) : wait();
        }
        const uint16_t button = wanted > now ? BUTTON_DOWN : BUTTON_UP;
        return wanted - now >= 5 || now - wanted >= 5 ? hold(button) : press(button);
    }
    fail("item " + std::to_string(item) + " isn't in the bag.");
}
FieldMenus::Action FieldMenus::to_bag_action(const BagMenuState& bag, BagAction wanted, bool& missing) const{
    if (!bag.menu){
        return wait();
    }
    const auto found = std::find(bag.actions.begin(), bag.actions.end(), wanted);
    missing = found == bag.actions.end();
    return missing ? press(BUTTON_B) : choose_row(*bag.menu, (int)(found - bag.actions.begin()));
}

//  Right goes through all of them and then to "cancel", left goes back.
FieldMenus::Action FieldMenus::to_party_slot(const PartyMenuState& party, int slot){
    if (party.slot == slot){
        return press(BUTTON_A);
    }
    const int count = (int)party_now().size();
    const int places = count + 1;
    const int now = party.slot < count ? party.slot : count;
    const int right = (slot - now + places) % places;
    return press(right <= places - right ? BUTTON_RIGHT : BUTTON_LEFT);
}
FieldMenus::Action FieldMenus::to_party_action(const PartyMenuState& party, PartyAction wanted, bool& missing) const{
    if (!party.menu){
        return wait();
    }
    const auto found = std::find(party.actions.begin(), party.actions.end(), wanted);
    missing = found == party.actions.end();
    return missing ? press(BUTTON_B) : choose_row(*party.menu, (int)(found - party.actions.begin()));
}

std::optional<FieldMenus::Action> FieldMenus::learn_move(const MenuScreen& screen, const ForgetChoice& forget, int slot){
    enum class Asks{ FORGET, GIVE_UP, WHICH } asks;
    uint16_t move;
    const std::optional<MenuState>* menu = nullptr;
    if (screen.party && screen.party->phase == PartyPhase::YES_NO && screen.party->question == PartyQuestion::FORGET_MOVE){
        asks = Asks::FORGET;
        move = screen.party->move;
        menu = &screen.party->menu;
    }else if (screen.party && screen.party->phase == PartyPhase::YES_NO && screen.party->question == PartyQuestion::GIVE_UP_MOVE){
        asks = Asks::GIVE_UP;
        move = screen.party->move;
        menu = &screen.party->menu;
    }else if (screen.evolution && screen.evolution->step == EvolutionStep::LEARN_MOVE_YES_NO){
        asks = Asks::FORGET;
        move = screen.evolution->new_move;
        menu = &screen.evolution->menu;
    }else if (screen.evolution && screen.evolution->step == EvolutionStep::STOP_LEARNING_YES_NO){
        asks = Asks::GIVE_UP;
        move = screen.evolution->new_move;
        menu = &screen.evolution->menu;
    }else if (screen.summary && screen.summary->selecting_move){
        asks = Asks::WHICH;
        move = screen.summary->new_move;
        slot = slot < 0 ? screen.summary->pokemon : slot;
    }else{
        return std::nullopt;
    }

    if (m_new_move != move){
        const std::vector<Pokemon>& party = party_now();
        if (slot < 0 && screen.evolution){
            for (size_t c = 0; c < party.size(); c++){
                if (party[c].species == screen.evolution->into || (slot < 0 && party[c].species == screen.evolution->from)){
                    slot = (int)c;
                }
            }
        }
        const Pokemon pokemon = slot >= 0 && slot < (int)party.size() ? party[(size_t)slot] : Pokemon();
        m_new_move = move;
        m_forget = forget ? forget(pokemon, move) : DO_NOT_LEARN;
        if (m_forget < 0 || m_forget > DO_NOT_LEARN){
            m_forget = DO_NOT_LEARN;
        }
        if (m_forget < DO_NOT_LEARN && is_hidden_move(pokemon.moves[(size_t)m_forget].id)){
            log("Move " + std::to_string(pokemon.moves[(size_t)m_forget].id) + " can't be forgotten, so move " + std::to_string(move) + " isn't learned.");
            m_forget = DO_NOT_LEARN;
        }
    }

    if (menu != nullptr){
        return choose_yes_no(*menu, (asks == Asks::FORGET) == (m_forget < DO_NOT_LEARN));
    }
    if (screen.summary->message){
        //  "This move can't be forgotten."
        m_forget = DO_NOT_LEARN;
        return press(BUTTON_B);
    }
    if (!screen.summary->accepts_input){
        return wait();
    }
    return choose_in_line(screen.summary->cursor, m_forget, 5, true);
}



//
//  Scripts
//

void FieldMenus::question_is_over(ScriptAnswers& answers){
    if (!m_question){
        return;
    }
    if (!m_question->by_default && m_answer < answers.answers.size() && !answers.answers[m_answer].every_time){
        answers.answers.erase(answers.answers.begin() + (ptrdiff_t)m_answer);
    }
    log(
        "Question " + std::to_string(m_question->message) + " of file " + std::to_string(m_question->bank) + ": " +
        (m_question->yes_no ? (m_question->value == 0 ? "yes" : "no") : "row " + std::to_string(m_question->row)) +
        (m_question->by_default ? " (nothing was told about it)" : "") + "."
    );
    m_asked.emplace_back(*m_question);
    m_question.reset();
}

FieldMenus::Action FieldMenus::answer(const ScriptState& script, ScriptAnswers& answers){
    if (!script.menu || !script.menu->accepts_input || script.menu->values.empty()){
        return wait();
    }
    const MenuState& menu = *script.menu;
    const bool yes_no = script.asks() == ScriptWait::YES_NO;
    if (!m_question){
        AskedQuestion question;
        question.script = script.id;
        question.position = script.has_sub_script ? script.sub_position : script.position;
        question.bank = m_last_bank;
        question.message = m_last_message;
        question.yes_no = yes_no;
        question.by_default = true;
        question.row = -1;
        for (size_t c = 0; c < answers.answers.size(); c++){
            const ScriptAnswer& given = answers.answers[c];
            if (
                (given.bank && *given.bank != question.bank) ||
                (given.message && (int)*given.message != question.message) ||
                (given.script && *given.script != question.script)
            ){
                continue;
            }
            question.by_default = false;
            question.value = given.value == 0xFFFE ? MenuState::CANCEL : given.value;
            m_answer = c;
            if (given.by_row){
                question.row = given.value;
                if (question.row < 0 || question.row >= (int)menu.values.size()){
                    fail("the question doesn't have row " + std::to_string(given.value) + ".");
                }
                question.value = yes_no ? question.row : menu.values[(size_t)question.row];
            }else if (yes_no){
                question.row = question.value == 0 ? YES_ROW : NO_ROW;
            }else{
                question.row = menu.row_of(question.value);
                if (question.row < 0 && !(question.value == MenuState::CANCEL && menu.cancel_with_b)){
                    fail("the question doesn't have the answer " + std::to_string(given.value) + ".");
                }
            }
            break;
        }
        if (question.by_default && yes_no){
            if (!answers.yes_no){
                fail("nobody told what to answer here.");
            }
            question.value = *answers.yes_no ? 0 : 1;
            question.row = *answers.yes_no ? YES_ROW : NO_ROW;
        }else if (question.by_default){
            question.row = answers.menu == ScriptAnswers::Menu::FIRST ? 0 : (int)menu.values.size() - 1;
            switch (answers.menu){
            case ScriptAnswers::Menu::GIVEN:
                fail("nobody told what to choose here.");
            case ScriptAnswers::Menu::CANCEL:
                if (menu.cancel_with_b){
                    question.row = -1;
                }else if (menu.row_of(MenuState::CANCEL) >= 0){
                    question.row = menu.row_of(MenuState::CANCEL);
                }
                break;
            default:
                break;
            }
            question.value = question.row < 0 ? MenuState::CANCEL : menu.values[(size_t)question.row];
        }
        m_question = question;
    }
    return m_question->row < 0 ? press(BUTTON_B) : choose_row(menu, m_question->row);
}

FieldMenus::Action FieldMenus::script_step(const MenuScreen& screen, ScriptAnswers& answers){
    const Action read{Action::Kind::READ, BUTTON_B, {}};
    if (!screen.script){
        question_is_over(answers);
        const FieldTask task = screen.field ? screen.field->task() : FieldTask::NONE;
        if (screen.waits){
            return read;
        }
        if ((task == FieldTask::BLACK_OUT || task == FieldTask::ITEM_MESSAGE) && !screen.fade){
            return message(screen, BUTTON_B);
        }
        return wait();
    }

    const ScriptState& script = *screen.script;
    const ScriptWait asks = script.asks();
    if (asks != ScriptWait::YES_NO && asks != ScriptWait::MENU){
        question_is_over(answers);
    }
    //  At a question the memory only tells which text stands before it in the
    //  script. HeartGold and SoulSilver each jump over the other one's there, so
    //  the one that was printed counts.
    const bool printed = asks == ScriptWait::YES_NO && m_last_message >= 0 && m_last_bank == script.bank;
    if (script.message >= 0 && !printed){
        m_last_bank = script.bank;
        m_last_message = script.message;
    }
    switch (asks){
    case ScriptWait::YES_NO:
    case ScriptWait::MENU:
        return answer(script, answers);
    case ScriptWait::PRINTING:
        return screen.printing || screen.waits ? read : wait();
    case ScriptWait::BUTTON:
    case ScriptWait::BUTTON_OR_PAD:
    case ScriptWait::TIMER_OR_BUTTON:
    case ScriptWait::SIGNPOST:
        return screen.printing || screen.waits ? read : Action{Action::Kind::GO_ON, BUTTON_B, {}};
    case ScriptWait::OTHER:
        if (screen.waits){
            return read;
        }
        return m_console.frames() - m_same_since >= TRY_B_AFTER ? press(BUTTON_B) : wait();
    default:
        return screen.waits ? read : wait();
    }
}

bool FieldMenus::rolls(const MenuScreen& screen) const{
    return screen.field && !screen.field->player_free && m_quiet_since && m_console.frames() - *m_quiet_since >= LONGEST_STEP;
}

TextEnd FieldMenus::advance_text(ScriptAnswers& answers){
    m_question.reset();
    m_asked.clear();
    m_last_message = -1;
    m_last_bank = 0;
    TextEnd end;
    drive("reading a text", m_text_patience, [&](const MenuScreen& screen){
        end.scene = screen.scene.scene;
        switch (screen.scene.scene){
        case Scene::UNKNOWN:
        case Scene::LOADING:
        case Scene::CUTSCENE:
            return wait();
        case Scene::BATTLE:
            end.why = TextEnd::Why::BATTLE;
            return done();
        case Scene::FIELD:
            break;
        default:
            end.why = TextEnd::Why::SCREEN;
            return screen.scene.running ? done() : wait();
        }
        if (walks(screen) || rolls(screen)){
            end.why = TextEnd::Why::FREE;
            return done();
        }
        if (!screen.field || screen.field->player_free){
            return wait();
        }
        if (screen.field->task() == FieldTask::SHOP){
            end.why = TextEnd::Why::SHOP;
            return done();
        }
        if (screen.start_menu && screen.start_menu->accepts_input){
            return press(BUTTON_B);
        }
        return script_step(screen, answers);
    });
    question_is_over(answers);
    end.questions = std::move(m_asked);
    m_asked.clear();
    return end;
}

bool FieldMenus::answer_yes_no(bool yes){
    ScriptAnswers answers = refuse_everything();
    answers.yes_no = yes;
    m_question.reset();
    m_asked.clear();
    m_last_message = -1;
    m_last_bank = 0;
    bool asked = false;
    drive("answering a question", m_text_patience, [&](const MenuScreen& screen){
        for (const AskedQuestion& question : m_asked){
            asked = asked || question.yes_no;
        }
        if (asked || walks(screen) || (screen.scene.scene != Scene::FIELD && screen.scene.scene != Scene::LOADING)){
            return done();
        }
        return script_step(screen, answers);
    });
    //  The answer may have opened another screen at once: the keyboard.
    asked = asked || (m_question && m_question->yes_no);
    m_question.reset();
    m_asked.clear();
    return asked;
}



//
//  The keyboard, the briefcase, single screens
//

FieldMenus::Action FieldMenus::type(const NamingState& naming, const std::string& name){
    if (!naming.accepts_input){
        return wait();
    }
    const Action finish = naming.keys[(size_t)naming.cursor_y][(size_t)naming.cursor_x] == NamingState::KEY_OK ? press(BUTTON_A) : press(BUTTON_START);
    if (name.empty() || naming.text == name){
        return finish;
    }
    const std::optional<std::u32string> wanted = letters_of(name);
    const std::optional<std::u32string> there = letters_of(naming.text);
    if (!wanted || !there){
        fail("the name can't be read.");
    }
    if (naming.max_length > 0 && wanted->size() > (size_t)naming.max_length){
        fail("the name has more than " + std::to_string(naming.max_length) + " letters.");
    }
    if (there->size() >= wanted->size() || wanted->compare(0, there->size(), *there) != 0){
        return press(BUTTON_B);
    }

    const uint16_t code = gen4_code((*wanted)[there->size()]);
    int key_x = -1;
    int key_y = -1;
    int best = 0;
    for (int y = 1; y < NamingState::ROWS && code != 0; y++){
        for (int x = 0; x < NamingState::COLUMNS; x++){
            if (naming.keys[(size_t)y][(size_t)x] != code){
                continue;
            }
            const int right = (x - naming.cursor_x + NamingState::COLUMNS) % NamingState::COLUMNS;
            const int distance = std::min(right, NamingState::COLUMNS - right) + std::max(y - naming.cursor_y, naming.cursor_y - y);
            if (key_x < 0 || distance < best){
                key_x = x;
                key_y = y;
                best = distance;
            }
        }
    }
    if (naming.text != m_typed){
        m_typed = naming.text;
        m_pages_without = 0;
    }
    if (key_x < 0){
        m_pages_without |= 1u << (naming.page & 31);
        if (code == 0 || (m_pages_without & 7) == 7){
            fail("the keyboard doesn't have letter " + std::to_string(there->size() + 1) + " of the name.");
        }
        return press(BUTTON_SELECT);
    }
    if (naming.cursor_y != key_y){
        return press(key_y > naming.cursor_y ? BUTTON_DOWN : BUTTON_UP);
    }
    if (naming.cursor_x != key_x){
        const int right = (key_x - naming.cursor_x + NamingState::COLUMNS) % NamingState::COLUMNS;
        return press(right * 2 <= NamingState::COLUMNS ? BUTTON_RIGHT : BUTTON_LEFT);
    }
    return press(BUTTON_A);
}

void FieldMenus::type_name(const std::string& name){
    bool open = false;
    m_pages_without = 0;
    drive("typing a name", m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene == Scene::NAMING){
            open = true;
            return screen.naming ? type(*screen.naming, name) : wait();
        }
        //  The script that asked for it opens the keyboard a moment later.
        if (!open && walks(screen)){
            fail("no keyboard is open.");
        }
        return open && is_there(screen) ? done() : wait();
    });
}

void FieldMenus::choose_starter(uint16_t species){
    m_task = "choosing the first Pokemon";
    const std::array<uint16_t, 3>& starters = facts().starters;
    const auto found = std::find(starters.begin(), starters.end(), species);
    if (found == starters.end()){
        fail("species " + std::to_string(species) + " isn't one of the three.");
    }
    const int wanted = (int)(found - starters.begin());
    bool open = false;
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene != Scene::CHOOSE_STARTER){
            if (!open && walks(screen)){
                fail("the briefcase isn't open.");
            }
            return open && is_there(screen) ? done() : wait();
        }
        open = true;
        if (!screen.starter || screen.starter->phase == StarterPhase::BUSY){
            return wait();
        }
        const int cursor = screen.starter->cursor;
        if (screen.starter->phase == StarterPhase::CONFIRM){
            return choose_yes_no(screen.starter->menu, cursor == wanted);
        }
        return press(cursor == wanted ? BUTTON_A : cursor < wanted ? BUTTON_RIGHT : BUTTON_LEFT);
    });
}

void FieldMenus::choose_move_to_forget(int row){
    m_new_move.reset();
    const ForgetChoice forget = forget_slot(row);
    bool open = false;
    drive("choosing the move to forget", m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene != Scene::SUMMARY){
            if (!open && walks(screen)){
                fail("no Pokemon has to forget a move.");
            }
            return open && is_there(screen) ? done() : wait();
        }
        if (!screen.summary){
            return wait();
        }
        if (!screen.summary->selecting_move){
            fail("no Pokemon has to forget a move.");
        }
        open = true;
        return learn_move(screen, forget, -1).value_or(wait());
    });
}

void FieldMenus::close_pokedex_page(){
    bool open = false;
    drive("closing the Pokedex", m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene == Scene::POKEDEX){
            open = true;
            return screen.scene.running ? press(BUTTON_B) : wait();
        }
        return (open && is_there(screen)) || walks(screen) ? done() : wait();
    });
}

void FieldMenus::watch_evolution(const ForgetChoice& forget){
    m_new_move.reset();
    bool open = false;
    drive("watching an evolution", m_menu_patience, [&](const MenuScreen& screen){
        const bool here = screen.scene.scene == Scene::EVOLUTION || screen.scene.below == Scene::EVOLUTION;
        if (!here){
            if (!open && walks(screen)){
                fail("nothing evolves.");
            }
            return open && is_there(screen) ? done() : wait();
        }
        open = true;
        if (const std::optional<Action> action = learn_move(screen, forget, -1)){
            return *action;
        }
        //  B would stop it.
        return screen.printing || screen.waits ? message(screen, BUTTON_A) : wait();
    });
}



//
//  From a DS that was just turned on
//

bool FieldMenus::has_save(){
    std::optional<SaveInfo> info;
    drive("looking for a save", m_menu_patience, [&](const MenuScreen& screen){
        //  With the first picture of the game it has read the cartridge.
        if (screen.scene.scene == Scene::UNKNOWN || screen.scene.scene == Scene::LOADING){
            return wait();
        }
        info = m_memory.save_info();
        return info ? done() : wait();
    });
    return info->exists;
}

FieldMenus::Action FieldMenus::before_the_field(const MenuScreen& screen, const NewGame* new_game){
    switch (screen.scene.scene){
    case Scene::OPENING:
    case Scene::TITLE:
        //  Nothing else may be held: some other buttons together erase the save.
        return screen.scene.running ? press(BUTTON_A) : wait();
    case Scene::OTHER_SCREEN:
        //  "The save is damaged, the one before it is used": only A helps.
        return screen.scene.running ? message(screen, BUTTON_A) : wait();
    case Scene::MAIN_MENU:{
        if (!screen.main_menu){
            return wait();
        }
        const MainMenuState& menu = *screen.main_menu;
        if (menu.confirms_new_game){
            return press(new_game != nullptr ? BUTTON_A : BUTTON_B);
        }
        if (menu.alert_open){
            return press(BUTTON_A);
        }
        if (!menu.accepts_input){
            return wait();
        }
        const int wanted = new_game != nullptr ? MainMenuState::NEW_GAME : MainMenuState::CONTINUE;
        if (!menu.present[(size_t)wanted]){
            fail(new_game != nullptr ? "the game doesn't offer a new game." : "there is no save to go on with.");
        }
        if (new_game != nullptr && menu.present[(size_t)MainMenuState::CONTINUE] && !new_game->with_another_save){
            fail("there is a save already, and the game would refuse to save another adventure over it. Start without a save file for a new game.");
        }
        return press(menu.cursor == wanted ? BUTTON_A : menu.cursor < wanted ? BUTTON_DOWN : BUTTON_UP);
    }
    default:
        return wait();
    }
}

FieldMenus::Action FieldMenus::introduction(const MenuScreen& screen, const NewGame& settings){
    const RowanIntroState& intro = *screen.rowan;
    const uint8_t gender = settings.girl ? 1 : 0;
    switch (intro.need){
    case RowanNeed::NOTHING:
    case RowanNeed::NAMING:
        return screen.waits ? message(screen, BUTTON_A) : wait();
    case RowanNeed::PRESS_A:
    case RowanNeed::PRESS_A_OR_B:
        return message(screen, BUTTON_A);
    case RowanNeed::INFO_MENU:
        //  The last row: no lesson.
        return intro.menu ? choose_row(*intro.menu, (int)intro.menu->values.size() - 1) : wait();
    case RowanNeed::TOUCH_YES_NO:
        //  "Is that clear?"
        return tap(RowanTouch::YES.middle());
    case RowanNeed::TOUCH_BALL:
        return tap(RowanTouch::BALL.middle());
    case RowanNeed::CHOOSE_GENDER:
        return press(intro.gender == gender ? BUTTON_A : BUTTON_RIGHT);
    case RowanNeed::GENDER_YES_NO:
        return choose_yes_no(intro.menu, intro.gender == gender);
    case RowanNeed::NAME_YES_NO:
    case RowanNeed::RIVAL_YES_NO:
        return choose_yes_no(intro.menu, true);
    case RowanNeed::RIVAL_NAMES:
        //  The first row is the keyboard.
        return intro.menu && intro.menu->values.size() > 1 ? choose_row(*intro.menu, settings.rival.empty() ? 1 : 0) : wait();
    }
    return wait();
}

void FieldMenus::start_new_game(const NewGame& settings){
    ScriptAnswers no = refuse_everything();
    bool introduced = false;
    m_pages_without = 0;
    drive("starting a new game", m_menu_patience, [&](const MenuScreen& screen){
        switch (screen.scene.scene){
        case Scene::ROWAN_INTRO:
            introduced = true;
            return screen.rowan ? introduction(screen, settings) : wait();
        case Scene::ROWAN_INTRO_TV:
            introduced = true;
            return screen.scene.running ? message(screen, BUTTON_B) : wait();
        case Scene::NAMING:
            return screen.naming ? type(*screen.naming, screen.naming->kind == NamingKind::RIVAL ? settings.rival : settings.name) : wait();
        case Scene::FIELD:
            if (!introduced){
                fail("a game is running already. Turn the DS off first.");
            }
            return walks(screen) ? done() : script_step(screen, no);
        default:
            return before_the_field(screen, &settings);
        }
    });
    log("A new game has started.");
}

void FieldMenus::continue_game(){
    ScriptAnswers no = refuse_everything();
    drive("going on with the save", m_menu_patience, [&](const MenuScreen& screen){
        switch (screen.scene.scene){
        case Scene::ROWAN_INTRO:
        case Scene::ROWAN_INTRO_TV:
            fail("there is no save to go on with, a new game started.");
        case Scene::JOURNAL:
            return screen.scene.running ? press(BUTTON_B) : wait();
        case Scene::FIELD:
            return walks(screen) ? done() : script_step(screen, no);
        case Scene::BATTLE:
            fail("a battle is going on.");
        default:
            return before_the_field(screen, nullptr);
        }
    });
    log("The game goes on from its save.");
}



//
//  From walking, and back to it
//

const MenuFacts& FieldMenus::facts() const{
    const Gen4Layout* layout = m_memory.layout();
    if (layout != nullptr){
        for (const MenuFacts& entry : FACTS){
            if (std::string(entry.game_code) == layout->game_code){
                return entry;
            }
        }
    }
    fail("this game isn't known.");
}

bool FieldMenus::is_hidden_move(uint16_t move) const{
    for (const FieldMoveFact& fact : facts().field_moves){
        if (fact.move == move){
            return fact.hidden_machine;
        }
    }
    return false;
}

const std::vector<Pokemon>& FieldMenus::party_now(){
    //  For a loop at most it can't be read: then as it was.
    if (std::optional<std::vector<Pokemon>> party = m_memory.party()){
        m_party = std::move(*party);
    }
    return m_party;
}
const Bag& FieldMenus::bag_now(){
    if (std::optional<Bag> bag = m_memory.bag()){
        m_bag = std::move(*bag);
    }
    return m_bag;
}
void FieldMenus::check_slot(int slot){
    const std::vector<Pokemon>& party = party_now();
    if (slot < 0 || slot >= (int)party.size()){
        fail("there is no Pokemon at place " + std::to_string(slot + 1) + ".");
    }
}
void FieldMenus::need_item(uint16_t item){
    if (item == 0 || bag_now().count(item) == 0){
        fail("item " + std::to_string(item) + " isn't in the bag.");
    }
}

void FieldMenus::open_start_menu(){
    drive("opening the start menu", m_menu_patience, [&](const MenuScreen& screen){
        return screen.start_menu && screen.start_menu->accepts_input ? done() : to_start_menu(screen);
    });
}

void FieldMenus::close_all(){
    m_new_move.reset();
    m_leaves_tutor = false;
    m_pages_without = 0;
    drive("going back to walking", m_menu_patience, [&](const MenuScreen& screen){
        //  A trainer may have seen the player as soon as the last one was closed.
        return screen.scene.scene == Scene::BATTLE ? done() : close_menus(screen);
    });
    m_question.reset();
    m_asked.clear();
}

bool FieldMenus::set_options(const StoryOptions& options){
    struct Row{
        int option;             //  in OptionsState::values
        std::optional<uint8_t> wanted;
        int choices;
    };
    const Row rows[] = {
        {0, options.text_speed, 3},
        {2, options.scene_off, 2},
        {3, options.battle_style, 2},
    };
    auto all_set = [&]{
        const std::optional<PlayerState> player = m_memory.player();
        return
            player &&
            player->options.text_speed == options.text_speed.value_or(player->options.text_speed) &&
            player->options.scene_off == options.scene_off.value_or(player->options.scene_off) &&
            player->options.battle_style == options.battle_style.value_or(player->options.battle_style);
    };
    m_task = "setting the options";
    for (const Row& row : rows){
        if (row.wanted && *row.wanted >= row.choices){
            fail("there is no option " + std::to_string((int)*row.wanted) + " in row " + std::to_string(row.option + 1) + ".");
        }
    }
    if (all_set()){
        close_all();
        return false;
    }

    drive("setting the options", m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene != Scene::OPTIONS){
            return all_set() ? done() : to_entry(screen, StartMenuEntry::OPTIONS);
        }
        if (!screen.options){
            return wait();
        }
        const OptionsState& now = *screen.options;
        if (now.asks_to_save){
            return press(BUTTON_A);
        }
        if (!now.accepts_input){
            return wait();
        }
        auto to_row = [&](int row){
            const int down = (row - now.cursor + OptionsState::CLOSE_ROW + 1) % (OptionsState::CLOSE_ROW + 1);
            return press(down * 2 <= OptionsState::CLOSE_ROW + 1 ? BUTTON_DOWN : BUTTON_UP);
        };
        for (const Row& row : rows){
            const int value = now.values[(size_t)row.option];
            if (!row.wanted || value == *row.wanted){
                continue;
            }
            if (now.cursor != now.rows[(size_t)row.option]){
                return to_row(now.rows[(size_t)row.option]);
            }
            const int right = (*row.wanted - value + row.choices) % row.choices;
            return press(right * 2 <= row.choices ? BUTTON_RIGHT : BUTTON_LEFT);
        }
        if (now.b_forgets){
            return now.cursor == OptionsState::CLOSE_ROW ? press(BUTTON_A) : to_row(OptionsState::CLOSE_ROW);
        }
        return press(BUTTON_B);
    });
    close_all();
    return true;
}

void FieldMenus::save(){
    m_task = "saving";
    const std::optional<SaveInfo> before = m_memory.save_info();
    if (!before){
        fail("the save can't be read.");
    }
    if (before->exists && before->new_game){
        fail("the cartridge holds the save of another adventure, and the game refuses to save over that. Start without a save file.");
    }
    ScriptAnswers yes = refuse_everything();
    yes.yes_no = true;
    bool asked = false;
    int failed = 0;
    drive("saving", m_menu_patience, [&](const MenuScreen& screen){
        const bool written = m_memory.save_info().value_or(*before).count != before->count;
        const bool menu_is_back = screen.start_menu && screen.start_menu->accepts_input;
        if (walks(screen) || menu_is_back){
            //  The number goes up when it begins to write, and back when that failed.
            if (written){
                return menu_is_back ? press(BUTTON_B) : done();
            }
            if (asked && ++failed >= 3){
                fail("the game could not write its save.");
            }
            asked = false;
        }
        //  Its questions are a script on top of the start menu. Any other script
        //  gets a no.
        if (screen.script && screen.field && screen.field->has_task(FieldTask::START_MENU)){
            asked = asked || screen.script->asks() == ScriptWait::YES_NO;
            return script_step(screen, yes);
        }
        return to_entry(screen, StartMenuEntry::SAVE);
    });
    m_question.reset();
    m_asked.clear();
    log("Saved.");
}



//
//  Things and Pokemon
//

//  From the bag, on a Pokemon when "slot" isn't -1, until the bag or the field
//  is back.
FieldMenus::ItemUse FieldMenus::use_from_bag(uint16_t item, BagAction what, int slot, const ForgetChoice& forget, int move){
    ItemUse use;
    bool aimed = false;
    m_new_move.reset();
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (const std::optional<Action> action = learn_move(screen, forget, slot)){
            use.asked_about_move = true;
            return *action;
        }
        switch (screen.scene.scene){
        case Scene::BAG:{
            if (!screen.bag){
                return wait();
            }
            const BagMenuState& bag = *screen.bag;
            switch (bag.phase){
            case BagPhase::BUSY:
                return screen.waits ? message(screen, BUTTON_A) : wait();
            case BagPhase::CHOOSE_ITEM:
                return use.tried || use.refused ? done() : to_bag_item(bag, item);
            case BagPhase::CHOOSE_ACTION:
                return bag.item == item ? to_bag_action(bag, what, use.refused) : press(BUTTON_B);
            case BagPhase::MESSAGE:
                use.refused = true;
                return message(screen, BUTTON_B);
            case BagPhase::USING_ITEM:
                //  A text; for a machine a question comes after it, and A is yes.
                use.tried = use.tried || slot < 0;
                return message(screen, BUTTON_A);
            default:
                return press(BUTTON_B);
            }
        }
        case Scene::PARTY_MENU:{
            if (!screen.party){
                return wait();
            }
            const PartyMenuState& party = *screen.party;
            if (party.mode == 0 || slot < 0){
                return close_menus(screen);
            }
            if (party.move != 0){
                use.move = party.move;
            }
            if (party.phase == PartyPhase::CHOOSE_POKEMON){
                if (use.tried){
                    return press(BUTTON_B);
                }
                aimed = party.slot == slot;
                return to_party_slot(party, slot);
            }
            use.tried = use.tried || aimed;
            switch (party.phase){
            case PartyPhase::MOVE_LIST:
                return party.menu ? choose_row(*party.menu, move) : wait();
            case PartyPhase::MESSAGE:
                return message(screen, BUTTON_A);
            case PartyPhase::YES_NO:
                return choose_yes_no(party.menu, party.question == PartyQuestion::SWAP_ITEMS);
            case PartyPhase::BUSY:
                return screen.waits ? message(screen, BUTTON_A) : wait();
            default:
                return press(BUTTON_B);
            }
        }
        case Scene::EVOLUTION:
            use.tried = true;
            return screen.printing || screen.waits ? message(screen, BUTTON_A) : wait();
        case Scene::LOADING:
        case Scene::UNKNOWN:
            return wait();
        default:
            return use.tried ? done() : to_entry(screen, StartMenuEntry::BAG);
        }
    });
    close_all();
    return use;
}

bool FieldMenus::use_item_on(uint16_t item, int slot, const ForgetChoice& forget, int move){
    m_task = "using item " + std::to_string(item) + " on Pokemon " + std::to_string(slot + 1);
    need_item(item);
    check_slot(slot);
    if (party_now()[(size_t)slot].egg){
        fail("an egg has no use for it.");
    }
    if (move < 0 || move > 3){
        fail("a Pokemon has four moves.");
    }
    const uint16_t before = bag_now().count(item);
    use_from_bag(item, BagAction::USE, slot, forget, move);
    return bag_now().count(item) < before;
}

bool FieldMenus::use_repel(uint16_t item){
    m_task = "using item " + std::to_string(item);
    need_item(item);
    const uint16_t before = bag_now().count(item);
    use_from_bag(item, BagAction::USE, -1, nullptr, 0);
    return bag_now().count(item) < before;
}

TeachResult FieldMenus::teach(uint16_t item, int slot, const ForgetChoice& forget){
    m_task = "teaching with item " + std::to_string(item) + " to Pokemon " + std::to_string(slot + 1);
    need_item(item);
    check_slot(slot);
    const Pokemon before = party_now()[(size_t)slot];
    if (before.egg){
        fail("an egg learns nothing.");
    }
    if (item < facts().first_machine || item > facts().last_machine){
        fail("this is no TM or HM.");
    }
    const std::string task = m_task;
    const ItemUse use = use_from_bag(item, BagAction::USE, slot, forget, 0);
    m_task = task;
    if (use.refused || use.move == 0){
        fail("the machine can't be used here.");
    }
    auto knows = [&](const Pokemon& pokemon){
        return std::any_of(pokemon.moves.begin(), pokemon.moves.end(), [&](const MoveSlot& known){ return known.id == use.move; });
    };
    if (knows(before)){
        return TeachResult::KNEW_IT;
    }
    if (knows(party_now()[(size_t)slot])){
        return TeachResult::LEARNED;
    }
    return use.asked_about_move ? TeachResult::DID_NOT_LEARN : TeachResult::CANNOT_LEARN;
}

bool FieldMenus::give_item(uint16_t item, int slot){
    m_task = "giving item " + std::to_string(item) + " to Pokemon " + std::to_string(slot + 1);
    need_item(item);
    check_slot(slot);
    if (party_now()[(size_t)slot].egg){
        fail("an egg can't hold anything.");
    }
    if (party_now()[(size_t)slot].item == item){
        close_all();
        return true;
    }
    use_from_bag(item, BagAction::GIVE, slot, nullptr, 0);
    return party_now()[(size_t)slot].item == item;
}

bool FieldMenus::register_item(uint16_t item){
    m_task = "putting item " + std::to_string(item) + " on Y";
    need_item(item);
    if (bag_now().registered == item){
        close_all();
        return false;
    }
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene != Scene::BAG){
            return to_entry(screen, StartMenuEntry::BAG);
        }
        if (!screen.bag){
            return wait();
        }
        const BagMenuState& bag = *screen.bag;
        if (bag.phase == BagPhase::CHOOSE_ITEM){
            return bag_now().registered == item ? done() : to_bag_item(bag, item);
        }
        if (bag.phase == BagPhase::CHOOSE_ACTION && bag.item == item){
            bool missing = false;
            const Action action = to_bag_action(bag, BagAction::REGISTER, missing);
            if (missing){
                fail("this can't be put on a button.");
            }
            return action;
        }
        return close_menus(screen);
    });
    close_all();
    return true;
}

bool FieldMenus::use_registered(){
    m_task = "using the item on Y";
    if (bag_now().registered == 0){
        fail("no item is there.");
    }
    ScriptAnswers no = refuse_everything();
    const std::optional<PlayerState> before = m_memory.player();
    bool used = false;
    bool pressed_y = false;
    bool refused = false;
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene != Scene::FIELD){
            const bool open = is_there(screen);
            if (open && !used){
                return close_menus(screen);
            }
            return open ? done() : wait();
        }
        if (screen.field && screen.field->task() != FieldTask::NONE){
            const FieldTask task = screen.field->task();
            if (task == FieldTask::START_MENU){
                return close_menus(screen);
            }
            refused = refused || task == FieldTask::ITEM_MESSAGE;
            //  Something else than what was there before Y.
            used = used || pressed_y;
            return script_step(screen, no);
        }
        if (!walks(screen)){
            return wait();
        }
        const std::optional<PlayerState> now = m_memory.player();
        if (used || (before && now && now->avatar != before->avatar)){
            return done();
        }
        pressed_y = true;
        return press(BUTTON_Y);
    });
    return !refused;
}

//  In the party screen as the start menu opens it. Nothing: something else is
//  there, and this leads to it.
std::optional<FieldMenus::Action> FieldMenus::to_party_screen(const MenuScreen& screen){
    if (screen.scene.scene != Scene::PARTY_MENU){
        return to_entry(screen, StartMenuEntry::POKEMON);
    }
    if (!screen.party){
        return wait();
    }
    if (screen.party->mode != 0){
        return close_menus(screen);
    }
    if (screen.party->phase == PartyPhase::BUSY){
        return screen.waits ? message(screen, BUTTON_B) : wait();
    }
    return std::nullopt;
}

bool FieldMenus::take_item(int slot){
    m_task = "taking the item of Pokemon " + std::to_string(slot + 1);
    check_slot(slot);
    if (party_now()[(size_t)slot].item == 0 || party_now()[(size_t)slot].egg){
        close_all();
        return false;
    }
    bool tried = false;
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (const std::optional<Action> action = to_party_screen(screen)){
            return *action;
        }
        const PartyMenuState& party = *screen.party;
        switch (party.phase){
        case PartyPhase::CHOOSE_POKEMON:
            return tried ? done() : to_party_slot(party, slot);
        case PartyPhase::CONTEXT_MENU:{
            if (party.slot != slot || tried){
                return press(BUTTON_B);
            }
            const bool box = std::find(party.actions.begin(), party.actions.end(), PartyAction::TAKE) != party.actions.end();
            bool missing = false;
            const Action action = to_party_action(party, box ? PartyAction::TAKE : PartyAction::ITEM, missing);
            //  It holds a mail: that stays.
            tried = missing;
            return action;
        }
        case PartyPhase::MESSAGE:
            tried = true;
            return message(screen, BUTTON_B);
        default:
            return close_menus(screen);
        }
    });
    close_all();
    return party_now()[(size_t)slot].item == 0;
}

void FieldMenus::swap_party(int first, int second){
    m_task = "swapping Pokemon " + std::to_string(first + 1) + " and " + std::to_string(second + 1);
    check_slot(first);
    check_slot(second);
    if (first == second){
        close_all();
        return;
    }
    const Pokemon was_first = party_now()[(size_t)first];
    const Pokemon was_second = party_now()[(size_t)second];
    auto swapped = [&]{
        const std::vector<Pokemon>& party = party_now();
        return
            party[(size_t)first].personality == was_second.personality && party[(size_t)first].species == was_second.species &&
            party[(size_t)second].personality == was_first.personality && party[(size_t)second].species == was_first.species;
    };
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (const std::optional<Action> action = to_party_screen(screen)){
            return *action;
        }
        const PartyMenuState& party = *screen.party;
        switch (party.phase){
        case PartyPhase::CHOOSE_POKEMON:
            return swapped() ? done() : to_party_slot(party, first);
        case PartyPhase::CONTEXT_MENU:{
            if (party.slot != first){
                return press(BUTTON_B);
            }
            bool missing = false;
            const Action action = to_party_action(party, PartyAction::SWITCH, missing);
            if (missing){
                fail("this Pokemon can't change its place.");
            }
            return action;
        }
        case PartyPhase::SWITCH_TARGET:
            return party.target == first ? to_party_slot(party, second) : press(BUTTON_B);
        default:
            return close_menus(screen);
        }
    });
    close_all();
}

bool FieldMenus::field_move(int slot, uint16_t move){
    m_task = "using move " + std::to_string(move) + " of Pokemon " + std::to_string(slot + 1);
    check_slot(slot);
    std::optional<PartyAction> wanted;
    for (const FieldMoveFact& fact : facts().field_moves){
        if (fact.move == move){
            wanted = fact.action;
        }
    }
    if (!wanted){
        fail("this move does nothing outside battles.");
    }
    bool chosen = false;
    bool refused = false;
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene != Scene::PARTY_MENU && chosen && !refused){
            //  It left the party screen by itself.
            return is_there(screen) ? done() : wait();
        }
        if (const std::optional<Action> action = to_party_screen(screen)){
            return *action;
        }
        const PartyMenuState& party = *screen.party;
        switch (party.phase){
        case PartyPhase::CHOOSE_POKEMON:
            return refused ? done() : to_party_slot(party, slot);
        case PartyPhase::CONTEXT_MENU:{
            if (party.slot != slot || refused){
                return press(BUTTON_B);
            }
            bool missing = false;
            const Action action = to_party_action(party, *wanted, missing);
            if (missing){
                fail("this Pokemon doesn't know the move.");
            }
            chosen = action.kind == Action::Kind::PRESS && action.buttons == BUTTON_A;
            return action;
        }
        case PartyPhase::MESSAGE:
            refused = refused || chosen;
            return message(screen, BUTTON_B);
        default:
            return close_menus(screen);
        }
    });
    if (refused){
        close_all();
    }
    return !refused;
}



//
//  Shops
//

namespace{

//  A list of things that is worked off one by one.
class ShoppingList{
public:
    explicit ShoppingList(const std::vector<ItemStack>& items)
        : m_items(items)
    {
        next(0);
    }
    bool is_done() const{ return m_index >= m_items.size(); }
    uint16_t item() const{ return m_items[m_index].item; }
    int left() const{ return m_left; }

    void skip(){
        next(m_index + 1);
    }
    void got(int count){
        m_left -= count;
        if (count <= 0 || m_left <= 0){
            skip();
        }
    }

private:
    void next(size_t index){
        while (index < m_items.size() && (m_items[index].count == 0 || m_items[index].item == 0)){
            index++;
        }
        m_index = index;
        m_left = index < m_items.size() ? m_items[index].count : 0;
    }

private:
    const std::vector<ItemStack>& m_items;
    size_t m_index = 0;
    int m_left = 0;
};

//  What there is more of now, of these items.
std::vector<ItemStack> more_of(const std::vector<uint16_t>& items, const Bag& before, const Bag& now){
    std::vector<ItemStack> more;
    for (uint16_t item : items){
        const bool known = std::any_of(more.begin(), more.end(), [item](const ItemStack& stack){ return stack.item == item; });
        const int count = (int)now.count(item) - (int)before.count(item);
        if (!known && count > 0){
            more.emplace_back(ItemStack{item, (uint16_t)count});
        }
    }
    return more;
}

}

std::vector<ItemStack> FieldMenus::buy(const std::vector<ItemStack>& wanted){
    m_task = "buying";
    const MenuFacts& game = facts();
    const Bag before = bag_now();
    ShoppingList list(wanted);
    ScriptAnswers no = refuse_everything();
    bool in_shop = false;
    //  An item was chosen, and so many of it were in the bag then.
    bool chosen = false;
    int had = 0;
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (!screen.shop){
            if (in_shop){
                return done();
            }
            if (walks(screen)){
                fail("no shop is open.");
            }
            //  The clerk says hello.
            return screen.scene.scene == Scene::FIELD ? script_step(screen, no) : close_menus(screen);
        }
        in_shop = true;
        const ShopState& shop = *screen.shop;
        switch (shop.phase){
        case ShopPhase::CHOOSE_ACTION:
            if (!shop.menu){
                return wait();
            }
            return choose_row(*shop.menu, list.is_done() ? (int)shop.menu->values.size() - 1 : std::max(0, shop.menu->row_of(ShopState::BUY)));
        case ShopPhase::CHOOSE_ITEM:{
            if (chosen){
                const int got = (int)bag_now().count(list.item()) - had;
                if (got <= 0){
                    log("The shop gave none of item " + std::to_string(list.item()) + ": no money or no room.");
                }
                list.got(got);
                chosen = false;
            }
            while (!list.is_done() && std::find(shop.items.begin(), shop.items.end(), list.item()) == shop.items.end()){
                log("This shop doesn't have item " + std::to_string(list.item()) + ".");
                list.skip();
            }
            if (list.is_done()){
                return press(BUTTON_B);
            }
            if (!shop.menu){
                return wait();
            }
            had = (int)bag_now().count(list.item());
            return choose_row(*shop.menu, (int)(std::find(shop.items.begin(), shop.items.end(), list.item()) - shop.items.begin()));
        }
        case ShopPhase::COUNT:{
            if (list.is_done() || shop.item != list.item()){
                return press(BUTTON_B);
            }
            chosen = true;
            const bool machine = shop.item >= game.first_machine && shop.item <= game.last_machine;
            const int room = (machine ? game.most_machines : game.most_of_others) - had;
            const int count = std::min({list.left(), shop.max_count, room});
            return count > 0 ? set_count(shop.count, count, shop.max_count) : press(BUTTON_B);
        }
        case ShopPhase::PRINTING_CONFIRM:
            return screen.printing || screen.waits ? message(screen, BUTTON_A) : wait();
        case ShopPhase::CONFIRM:
            return choose_yes_no(shop.menu, chosen);
        case ShopPhase::MESSAGE:
            chosen = !list.is_done();
            return message(screen, BUTTON_A);
        case ShopPhase::GOODBYE:
            return message(screen, BUTTON_B);
        default:
            return wait();
        }
    });
    close_all();

    std::vector<uint16_t> items;
    for (const ItemStack& stack : wanted){
        items.emplace_back(stack.item);
    }
    items.emplace_back(game.ball_as_gift);
    return more_of(items, before, bag_now());
}

std::vector<ItemStack> FieldMenus::sell(const std::vector<ItemStack>& offered){
    m_task = "selling";
    const Bag before = bag_now();
    ShoppingList list(offered);
    ScriptAnswers no = refuse_everything();
    bool in_shop = false;
    bool chosen = false;
    int had = 0;
    drive(m_task, m_menu_patience, [&](const MenuScreen& screen){
        if (screen.scene.scene == Scene::BAG && in_shop){
            if (!screen.bag){
                return wait();
            }
            const BagMenuState& bag = *screen.bag;
            switch (bag.phase){
            case BagPhase::BUSY:
                return screen.waits ? message(screen, BUTTON_A) : wait();
            case BagPhase::CHOOSE_ITEM:
                if (chosen){
                    const int sold = had - (int)bag_now().count(list.item());
                    if (sold <= 0){
                        log("The shop doesn't want item " + std::to_string(list.item()) + ".");
                    }
                    list.got(sold);
                    chosen = false;
                }
                while (!list.is_done() && bag_now().count(list.item()) == 0){
                    list.skip();
                }
                if (list.is_done()){
                    return press(BUTTON_B);
                }
                had = (int)bag_now().count(list.item());
                return to_bag_item(bag, list.item());
            case BagPhase::SELL_COUNT:
                chosen = true;
                return set_count(bag.count, std::min(list.left(), bag.max_count), bag.max_count);
            case BagPhase::CONFIRM_SALE:
                chosen = true;
                return choose_yes_no(bag.menu, true);
            case BagPhase::MESSAGE:
                chosen = !list.is_done();
                return message(screen, BUTTON_A);
            default:
                return press(BUTTON_B);
            }
        }
        if (!screen.shop){
            if (screen.scene.scene == Scene::LOADING || screen.scene.scene == Scene::UNKNOWN){
                return wait();
            }
            if (in_shop){
                return done();
            }
            if (walks(screen)){
                fail("no shop is open.");
            }
            return screen.scene.scene == Scene::FIELD ? script_step(screen, no) : close_menus(screen);
        }
        in_shop = true;
        if (screen.shop->phase == ShopPhase::CHOOSE_ACTION && screen.shop->menu){
            const MenuState& menu = *screen.shop->menu;
            const int row = list.is_done() ? (int)menu.values.size() - 1 : menu.row_of(ShopState::SELL);
            if (row < 0){
                fail("this shop buys nothing.");
            }
            return choose_row(menu, row);
        }
        return close_menus(screen);
    });
    close_all();

    std::vector<uint16_t> items;
    for (const ItemStack& stack : offered){
        items.emplace_back(stack.item);
    }
    //  What there was more of before.
    return more_of(items, bag_now(), before);
}


}
}
}
