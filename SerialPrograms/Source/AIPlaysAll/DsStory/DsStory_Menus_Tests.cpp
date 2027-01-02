/*  AIPlaysAll Auto Story of the DS games: tests of the menus outside battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A made-up DS that acts as the screens of the game act: they fade in before
 *  they take a button, texts have pages and arrows, lists scroll, menus go
 *  round, the shop counts, the save blocks everything for a while. It writes
 *  the same memory as the game (DsStory_PretendMemory), so the real driver
 *  plays it, also when presses get lost or the game is slow.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "DsStory_Menus.h"
#include "DsStory_Memory_Layout.h"
#include "DsStory_PretendMemory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{

namespace{


class Failures{
public:
    explicit Failures(const Gen4Layout& the_game) : game(the_game){}

    //  The game that is played.
    const Gen4Layout& game;

    void check(bool ok, const std::string& what){
        if (!ok){
            m_text += m_where + what + "\n";
        }
    }
    void at(const std::string& where){
        m_where = where.empty() ? "" : where + ": ";
    }
    UnitTestResult result() const{
        if (m_text.empty()){
            return true;
        }
        return m_text;
    }

private:
    std::string m_where;
    std::string m_text;
};

//  Runs it and tells what went wrong, if anything.
std::string error_of(const std::function<void()>& run){
    try{
        run();
    }catch (const MenuError& error){
        return error.what();
    }
    return "";
}


constexpr uint16_t POKE_BALL    = 4;
constexpr uint16_t PREMIER_BALL = 12;
constexpr uint16_t POTION       = 17;
constexpr uint16_t ANTIDOTE     = 18;
constexpr uint16_t REVIVE       = 28;
constexpr uint16_t ETHER        = 38;
constexpr uint16_t RARE_CANDY   = 50;
constexpr uint16_t REPEL        = 79;
constexpr uint16_t LEFTOVERS    = 234;
constexpr uint16_t MACHINE_1    = 328;
constexpr uint16_t MACHINE_9    = 336;
constexpr uint16_t HIDDEN_1     = 420;
constexpr uint16_t OLD_KEY      = 445;
constexpr uint16_t BICYCLE      = 450;

constexpr uint16_t MOVE_CUT     = 15;
constexpr uint16_t MOVE_FLY     = 19;
constexpr uint16_t MOVE_OF_MACHINE_1 = 264;
constexpr uint16_t MOVE_OF_LEVEL = 172;

Pocket pocket_of(uint16_t item){
    switch (item){
    case POKE_BALL: case PREMIER_BALL: return Pocket::BALLS;
    case POTION: case ANTIDOTE: case REVIVE: case ETHER: case RARE_CANDY: return Pocket::MEDICINE;
    case MACHINE_1: case MACHINE_9: case HIDDEN_1: return Pocket::MACHINES;
    case OLD_KEY: case BICYCLE: return Pocket::KEY_ITEMS;
    default: return Pocket::ITEMS;
    }
}
uint32_t price_of(uint16_t item){
    switch (item){
    case POKE_BALL: return 200;
    case POTION: return 300;
    case ANTIDOTE: return 100;
    case REVIVE: return 1500;
    case REPEL: return 350;
    case MACHINE_1: return 3000;
    case HIDDEN_1: case OLD_KEY: case BICYCLE: return 0;
    default: return 1000;
    }
}
uint16_t move_of(uint16_t machine){
    return machine == MACHINE_1 ? MOVE_OF_MACHINE_1 : machine == HIDDEN_1 ? MOVE_CUT : (uint16_t)332;
}


//  What goes wrong on purpose.
struct Faults{
    const char* name = "all is well";
    uint32_t lost_presses = 0;      //  every so many-th press does nothing
    bool slow = false;              //  a loop takes 2 to 5 pictures
    bool surprise = false;          //  a text comes up when the player wants the menu
    uint32_t unseen_presses = 0;    //  every so many-th is never seen, however long it lasts
};
constexpr Faults ALL_FAULTS[] = {
    {"all is well", 0, false, false, 0},
    {"presses get lost", 3, false, false, 0},
    {"a slow game", 0, true, false, 0},
    {"a text comes up", 0, false, true, 0},
    {"presses are never seen", 0, false, false, 3},
    {"everything at once", 4, true, true, 7},
};


//  The buttons as the game sees them in one of its loops.
struct Keys{
    uint16_t held = 0;
    uint16_t fresh = 0;
    uint16_t repeated = 0;
    bool touches = false;           //  since this loop
    int x = 0;
    int y = 0;

    bool a_or_b() const{ return (fresh & (BUTTON_A | BUTTON_B)) != 0; }
};

//  Letters that appear, page by page.
class Letters{
public:
    void start(std::vector<int> pages){
        m_pages.assign(pages.begin(), pages.end());
        m_waits = false;
        m_fast = false;
        m_time = 0;
    }
    bool printing() const{ return !m_pages.empty() && !m_waits; }
    bool waits() const{ return m_waits; }
    //  True: it is all there.
    bool loop(const Keys& keys){
        if (m_pages.empty()){
            return true;
        }
        if (m_waits){
            if (keys.a_or_b()){
                m_waits = false;
                m_pages.pop_front();
            }
            return m_pages.empty();
        }
        m_fast = m_fast || keys.a_or_b();
        const bool quick = m_fast && (keys.held & (BUTTON_A | BUTTON_B)) != 0;
        m_time += quick ? 2 : 1;
        if (m_time >= m_pages.front() * 2){
            m_time = 0;
            if (m_pages.size() > 1){
                m_waits = true;
            }else{
                m_pages.clear();
            }
        }
        return m_pages.empty();
    }

private:
    std::deque<int> m_pages;
    bool m_waits = false;
    bool m_fast = false;
    int m_time = 0;
};

//  A menu that acts. Nothing: no choice yet.
std::optional<int32_t> act(MenuState& menu, const Keys& keys){
    const int count = (int)menu.values.size();
    if ((keys.fresh & BUTTON_A) != 0){
        return menu.value().value_or(MenuState::CANCEL);
    }
    if ((keys.fresh & BUTTON_B) != 0 && menu.cancel_with_b){
        return MenuState::CANCEL;
    }
    const uint16_t moves = menu.list ? keys.repeated : keys.fresh;
    int row = menu.selected();
    const int rows = count / menu.columns;
    if ((moves & BUTTON_UP) != 0){
        row = row > 0 ? row - 1 : menu.wraps ? count - 1 : 0;
    }else if ((moves & BUTTON_DOWN) != 0){
        row = row < count - 1 ? row + 1 : menu.wraps ? 0 : count - 1;
    }else if ((moves & BUTTON_LEFT) != 0 && menu.columns > 1 && row >= rows){
        row -= rows;
    }else if ((moves & BUTTON_RIGHT) != 0 && menu.columns > 1 && row + rows < count){
        row += rows;
    }
    if (!menu.list){
        menu.cursor = row;
        return std::nullopt;
    }
    menu.scroll = std::clamp(menu.scroll, row - menu.visible + 1, row);
    menu.cursor = row - menu.scroll;
    return std::nullopt;
}
MenuState small_menu(std::vector<int32_t> values, bool with_b = true){
    MenuState menu;
    menu.values = std::move(values);
    menu.visible = (int)menu.values.size();
    menu.wraps = menu.values.size() >= 4;
    menu.cancel_with_b = with_b;
    menu.accepts_input = true;
    return menu;
}
MenuState long_list(std::vector<int32_t> values, int visible){
    MenuState menu;
    menu.list = true;
    menu.values = std::move(values);
    menu.visible = std::min(visible, (int)menu.values.size());
    menu.cancel_with_b = true;
    menu.accepts_input = true;
    return menu;
}
MenuState yes_no_menu(){
    return small_menu({0, MenuState::CANCEL});
}
//  The count of the shop and of the bag.
bool act_on_count(int& count, int max, const Keys& keys){
    const int before = count;
    if ((keys.repeated & BUTTON_UP) != 0){
        count = count >= max ? 1 : count + 1;
    }else if ((keys.repeated & BUTTON_DOWN) != 0){
        count = count <= 1 ? max : count - 1;
    }else if ((keys.repeated & BUTTON_LEFT) != 0){
        count = std::max(1, count - 10);
    }else if ((keys.repeated & BUTTON_RIGHT) != 0){
        count = std::min(max, count + 10);
    }
    return before != count;
}


//  One step of a script.
struct ScriptStep{
    ScriptWait wait = ScriptWait::NONE;
    int message = -1;
    std::vector<int> pages;
    int time = 0;
    std::optional<MenuState> menu;
    std::function<void(int32_t)> then;
};
ScriptStep say(int message, std::vector<int> pages){
    ScriptStep step;
    step.wait = ScriptWait::PRINTING;
    step.message = message;
    step.pages = std::move(pages);
    return step;
}
ScriptStep wait_for(ScriptWait wait, int time = 0){
    ScriptStep step;
    step.wait = wait;
    step.time = time;
    return step;
}
ScriptStep ask(std::function<void(int32_t)> then){
    ScriptStep step;
    step.wait = ScriptWait::YES_NO;
    step.menu = yes_no_menu();
    step.then = std::move(then);
    return step;
}
ScriptStep choose(MenuState menu, std::function<void(int32_t)> then){
    ScriptStep step;
    step.wait = ScriptWait::MENU;
    step.menu = std::move(menu);
    step.time = 3;
    step.then = std::move(then);
    return step;
}
ScriptStep call(std::function<void()> what){
    ScriptStep step;
    step.then = [run = std::move(what)](int32_t){ run(); };
    return step;
}


class MadeUpGame;

//  One screen, or one thing that goes on in the field.
class Part{
public:
    virtual ~Part() = default;
    virtual void loop(const Keys& keys) = 0;
    virtual void show() = 0;

    bool printing() const{ return m_text.printing(); }
    bool waits() const{ return m_text.waits(); }

protected:
    Letters m_text;
};


class MadeUpGame : public DsConsole{
public:
    explicit MadeUpGame(const Gen4Layout& game, const Faults& the_faults = Faults())
        : memory(game)
        , faults(the_faults)
        , m_random(12345)
    {
        for (uint32_t c = 0; c < 4; c++){
            Pokemon pokemon;
            pokemon.personality = 1000 + c * 7919;
            pokemon.species = (uint16_t)(c == 0 ? 387 : 390 + c * 3);
            pokemon.level = (uint8_t)(10 + c);
            pokemon.max_hp = (uint16_t)(40 + c);
            pokemon.hp = pokemon.max_hp;
            for (size_t i = 0; i < 4; i++){
                pokemon.moves[i] = MoveSlot{(uint16_t)(33 + c * 10 + i), 10, 0};
            }
            party.emplace_back(pokemon);
        }
        party[2].moves[3] = MoveSlot();
        party[3].moves[1] = MoveSlot{MOVE_CUT, 30, 0};
        party[3].moves[2] = MoveSlot{MOVE_FLY, 15, 0};
        bag[Pocket::ITEMS] = {{REPEL, 3}, {LEFTOVERS, 1}, {90, 1}, {91, 1}, {92, 1}, {93, 5}, {94, 1}, {95, 1}, {96, 1}, {97, 1}, {98, 1}, {99, 7}};
        bag[Pocket::MEDICINE] = {{POTION, 5}, {ANTIDOTE, 2}, {REVIVE, 1}, {ETHER, 1}, {RARE_CANDY, 9}};
        bag[Pocket::BALLS] = {{POKE_BALL, 3}};
        bag[Pocket::MACHINES] = {{MACHINE_1, 1}, {MACHINE_9, 1}, {HIDDEN_1, 1}};
        bag[Pocket::KEY_ITEMS] = {{OLD_KEY, 1}, {BICYCLE, 1}};
        player.name = "Robin";
        player.money = 3000;
        player.starter = 387;
        player.has_bag = true;
        player.on_map = true;
        player.place = Place{411, 116, 886};
        save.exists = true;
        save.count = 41;
        show();
    }

public:
    //  DsConsole.
    virtual void frame(uint16_t buttons = BUTTON_NONE, std::optional<Touch> touch = std::nullopt) override{
        if (m_frames == stop_at){
            throw std::string("stopped");
        }
        m_frames++;
        any_button = any_button || buttons != 0 || touch;
        if ((buttons & ~m_sent) != 0 && faults.unseen_presses != 0 && ++m_new_presses % faults.unseen_presses == 0){
            m_unseen = buttons;
        }
        m_sent = buttons;
        m_unseen &= buttons;
        buttons = (uint16_t)(buttons & ~m_unseen);
        if (m_blocked > 0){
            m_blocked--;
            return;
        }
        if (++m_picture < m_pictures){
            return;
        }
        m_picture = 0;
        m_pictures = faults.slow ? 2 + (uint32_t)(m_random() % 4) : 2;

        Keys keys;
        keys.held = buttons;
        keys.fresh = (uint16_t)(buttons & ~m_held);
        keys.repeated = keys.fresh;
        if (buttons != 0 && buttons == m_held){
            if (--m_repeat == 0){
                keys.repeated = buttons;
                m_repeat = 3;
            }
        }else{
            m_repeat = 8;
        }
        keys.touches = touch && !m_touched;
        if (touch){
            keys.x = touch->x;
            keys.y = touch->y;
        }
        m_held = buttons;
        m_pressed = keys.fresh;
        m_touched = touch;
        if ((keys.fresh != 0 || keys.touches) && faults.lost_presses != 0 && ++m_presses % faults.lost_presses == 0){
            keys.fresh = 0;
            keys.repeated = 0;
            keys.touches = false;
        }
        loop(keys);
        m_loops += m_pictures > 2 ? 1 : 2;
        show();
    }
    virtual uint64_t frames() const override{ return m_frames; }
    virtual const uint8_t* ram() const override{ return memory.ram(); }
    virtual std::vector<uint32_t> picture() const override{ return std::vector<uint32_t>(WIDTH * HEIGHT); }
    virtual std::vector<uint8_t> save_state() override{ return {}; }
    virtual bool load_state(const std::vector<uint8_t>&) override{ return false; }
    virtual void reset() override{}

public:
    //  What the parts use.

    //  Another screen, after a while in which nothing is there.
    void change(std::function<void()> then, int loops = 6){
        m_next = std::move(then);
        m_loading = loops;
        m_leaves = true;
    }
    template <typename Type, typename... Args>
    void open(Args&&... args){
        m_part = std::make_unique<Type>(*this, std::forward<Args>(args)...);
        m_fade = 5;
    }
    //  These two at the end of the loop: the part that asks for it still runs.
    void walk(){ m_walks = true; }
    void shop_is_over(){ m_shop_is_over = true; }
    //  The same for a screen that a script opened, which then goes on.
    void back_to_field(){
        m_part.reset();
        m_field = true;
        m_fade = 5;
    }
    bool walks() const{ return m_field && !m_part && tasks.empty() && m_loading == 0; }
    void turn_on();
    void enter_field();
    void start_menu();
    void shop(std::vector<uint16_t> items);
    void shop_again(std::vector<uint16_t> items);
    void run(uint16_t id, std::vector<ScriptStep> steps){
        tasks.insert(tasks.begin(), FieldTask::SCRIPT);
        m_script_id = id;
        m_script.assign(std::make_move_iterator(steps.begin()), std::make_move_iterator(steps.end()));
        m_position = 0x100;
        begin_step();
    }
    //  Before what is still to come.
    void go_on_with(std::vector<ScriptStep> steps){
        m_script.insert(m_script.begin(), std::make_move_iterator(steps.begin()), std::make_move_iterator(steps.end()));
    }
    void back_to_party(uint8_t mode, uint16_t item, uint16_t move, int slot, std::function<void()> then, int row);
    void block(uint32_t pictures){
        m_blocked = pictures;
    }

    void take(uint16_t item, int count){
        for (std::vector<ItemStack>& pocket : bag.pockets){
            for (size_t c = 0; c < pocket.size(); c++){
                if (pocket[c].item == item){
                    pocket[c].count = (uint16_t)(pocket[c].count - count);
                    if (pocket[c].count == 0){
                        pocket.erase(pocket.begin() + (ptrdiff_t)c);
                    }
                    return;
                }
            }
        }
    }
    void put(uint16_t item, int count){
        std::vector<ItemStack>& pocket = bag[pocket_of(item)];
        for (ItemStack& stack : pocket){
            if (stack.item == item){
                stack.count = (uint16_t)(stack.count + count);
                return;
            }
        }
        pocket.emplace_back(ItemStack{item, (uint16_t)count});
    }

private:
    void loop(const Keys& keys){
        do_loop(keys);
        if (m_leaves){
            m_leaves = false;
            m_part.reset();
            m_field = false;
        }
        if (m_shop_is_over){
            m_shop_is_over = false;
            m_part.reset();
            tasks = {FieldTask::SCRIPT};
        }
        if (m_walks){
            m_walks = false;
            m_part.reset();
            tasks.clear();
            m_script.clear();
            m_field = true;
        }
    }
    void do_loop(const Keys& keys){
        if (m_loading > 0){
            if (--m_loading == 0){
                const std::function<void()> next = std::move(m_next);
                m_next = nullptr;
                next();
            }
            return;
        }
        if (m_fade > 0){
            m_fade--;
            return;
        }
        if (m_field && !tasks.empty() && tasks[0] == FieldTask::SCRIPT){
            loop_script(keys);
        }else if (m_part){
            m_part->loop(keys);
        }else{
            loop_field(keys);
        }
    }

    void loop_field(const Keys& keys){
        if (m_busy > 0){
            if (--m_busy == 0){
                tasks.clear();
                //  A script that starts right after the map is there.
                if (text_on_continue > 0){
                    text_on_continue--;
                    run(8, {say(30, {20, 14}), wait_for(ScriptWait::BUTTON)});
                }
            }
            return;
        }
        if (!tasks.empty() && tasks[0] == FieldTask::ITEM_MESSAGE){
            if (keys.a_or_b()){
                tasks.clear();
            }
            return;
        }
        if ((keys.fresh & BUTTON_X) != 0){
            x_presses++;
            if (faults.surprise && surprises < 1){
                surprises++;
                run(77, {
                    say(5, {12, 20}), wait_for(ScriptWait::MOVEMENT, 9), say(6, {9}),
                    ask([this](int32_t value){ said_yes_to_surprise = value == 0; }), wait_for(ScriptWait::BUTTON),
                });
                return;
            }
            start_menu();
        }else if ((keys.fresh & BUTTON_Y) != 0 && bag.registered != 0){
            if (indoors){
                tasks = {FieldTask::ITEM_MESSAGE};
            }else{
                player.avatar = player.avatar == Avatar::CYCLING ? Avatar::WALKING : Avatar::CYCLING;
                tasks = {FieldTask::BICYCLE};
                m_busy = 6;
            }
        }else if ((keys.fresh & BUTTON_A) != 0){
            //  Somebody stands in front of the player, always.
            talks++;
            run(3, {say(1, {30}), wait_for(ScriptWait::BUTTON)});
        }
    }

    void begin_step(){
        while (!m_script.empty()){
            ScriptStep& step = m_script.front();
            m_position += 7;
            if (step.wait != ScriptWait::NONE){
                m_script_text.start(step.pages);
                return;
            }
            const std::function<void(int32_t)> then = std::move(step.then);
            m_script.pop_front();
            then(0);
            if (m_leaves || m_walks){
                return;
            }
        }
        if (!tasks.empty() && tasks[0] == FieldTask::SCRIPT){
            tasks.erase(tasks.begin());
        }
    }
    void loop_script(const Keys& keys){
        if (m_script.empty()){
            begin_step();
            return;
        }
        ScriptStep& step = m_script.front();
        if (step.wait != ScriptWait::YES_NO && step.wait != ScriptWait::MENU && (keys.fresh & BUTTON_A) != 0){
            a_in_texts++;
        }
        bool over = false;
        int32_t value = 0;
        switch (step.wait){
        case ScriptWait::PRINTING:
            over = m_script_text.loop(keys);
            break;
        case ScriptWait::BUTTON:
        case ScriptWait::SIGNPOST:
        case ScriptWait::OTHER:
            over = keys.a_or_b();
            break;
        case ScriptWait::BUTTON_OR_PAD:
            over = keys.fresh != 0;
            break;
        case ScriptWait::TIMER_OR_BUTTON:
            over = keys.a_or_b() || --step.time <= 0;
            break;
        case ScriptWait::YES_NO:
        case ScriptWait::MENU:
            if (step.time > 0){
                step.time--;
            }else if (std::optional<int32_t> chosen = act(*step.menu, keys)){
                over = true;
                value = *chosen;
            }
            break;
        default:
            over = --step.time <= 0;
            break;
        }
        if (over){
            const std::function<void(int32_t)> then = std::move(step.then);
            m_script.pop_front();
            if (then){
                then(value);
            }
            begin_step();
        }
    }

public:
    //  Writes all of it to the memory.
    void show(){
        memory.set_player(player);
        memory.set_party(party);
        memory.set_bag(bag);
        memory.set_save_info(save);
        UiFrame ui;
        ui.loops = m_loops;
        ui.held = m_held;
        ui.pressed = m_pressed;
        ui.touching = m_touched.has_value();
        if (m_touched){
            ui.touch_x = (uint8_t)m_touched->x;
            ui.touch_y = (uint8_t)m_touched->y;
        }
        ui.fade_running = m_fade > 0;
        if (m_loading > 0){
            memory.show(Scene::LOADING);
            memory.set_frame(ui);
            return;
        }
        if (m_part && !m_field){
            m_part->show();
        }else{
            FieldState field;
            field.loaded = true;
            field.tasks = tasks;
            memory.show_field(field);
            const bool scripted = std::find(tasks.begin(), tasks.end(), FieldTask::SCRIPT) != tasks.end();
            if (scripted){
                ScriptState script;
                script.id = m_script_id;
                script.position = m_position;
                script.bank = 200;
                script.message_open = true;
                if (!m_script.empty()){
                    const ScriptStep& step = m_script.front();
                    script.wait = step.wait;
                    script.message = step.wait == ScriptWait::PRINTING ? step.message : -1;
                    script.menu = step.menu;
                    if (script.menu){
                        script.menu->accepts_input = step.time == 0;
                    }
                }
                memory.set_script(script);
            }
            if (m_part){
                m_part->show();
            }
            if (scripted && tasks[0] == FieldTask::SCRIPT){
                ui.text_printing = m_script_text.printing();
                ui.text_waits_for_button = m_script_text.waits();
                memory.set_frame(ui);
                return;
            }
        }
        if (m_part){
            ui.text_printing = m_part->printing();
            ui.text_waits_for_button = m_part->waits();
        }
        memory.set_frame(ui);
    }

public:
    PretendMemory memory;
    Faults faults;

    PlayerState player;
    std::vector<Pokemon> party;
    Bag bag;
    SaveInfo save;
    std::string rival;
    std::vector<FieldTask> tasks;       //  of the field

    //  How the game is.
    bool indoors = false;
    bool repel_works = false;
    int failing_saves = 0;
    bool no_room = false;
    bool evolves = false;
    uint16_t stubborn_move = 57;        //  can't be forgotten
    int text_on_continue = 0;
    bool starts_with_lesson = false;    //  the professor
    bool journal = false;
    bool save_is_damaged = false;
    int alerts = 0;
    uint64_t stop_at = UINT64_MAX;

    //  What happened.
    int talks = 0;
    int a_in_texts = 0;                 //  of scripts: a late one would start a talk
    int x_presses = 0;
    int surprises = 0;
    bool said_yes_to_surprise = false;
    bool any_button = false;
    bool took_lesson = false;
    int sold_for = 0;
    int move_with_ether = -1;
    std::vector<std::string> closed;

    //  Where the cursors of the bag and of the start menu were left.
    int last_pocket = 0;
    std::array<int, 8> last_rows{};
    int last_entry = 0;

private:
    std::mt19937 m_random;
    uint64_t m_frames = 0;
    uint32_t m_picture = 0;
    uint32_t m_pictures = 2;
    uint32_t m_loops = 0;
    uint32_t m_blocked = 0;
    uint16_t m_held = 0;
    uint16_t m_pressed = 0;
    int m_repeat = 8;
    uint32_t m_presses = 0;
    uint16_t m_sent = 0;
    uint16_t m_unseen = 0;
    uint32_t m_new_presses = 0;
    std::optional<Touch> m_touched;

    std::unique_ptr<Part> m_part;
    //  There is a map; a part then belongs to it: the start menu, the shop.
    bool m_field = true;
    int m_fade = 0;
    int m_busy = 0;
    int m_loading = 0;
    bool m_leaves = false;
    bool m_walks = false;
    bool m_shop_is_over = false;
    std::function<void()> m_next;

    uint16_t m_script_id = 0;
    uint32_t m_position = 0;
    std::deque<ScriptStep> m_script;
    Letters m_script_text;
};



//
//  Screens
//

//  One that only shows something, until a button closes it.
class Page : public Part{
public:
    Page(MadeUpGame& game, Scene scene, uint16_t buttons, std::function<void()> then, int deaf = 0, std::vector<int> text = {})
        : m_game(game), m_scene(scene), m_buttons(buttons), m_then(std::move(then)), m_deaf(deaf)
    {
        m_text.start(std::move(text));
    }
    virtual void loop(const Keys& keys) override{
        if (!m_text.loop(keys) || m_deaf-- > 0){
            return;
        }
        m_deaf = 0;
        //  The title only takes a button that is alone.
        if ((keys.fresh & m_buttons) != 0 && (keys.held & ~m_buttons) == 0){
            m_game.closed.emplace_back(to_string(m_scene));
            m_game.change(m_then);
        }
    }
    virtual void show() override{ m_game.memory.show(m_scene, 1); }

private:
    MadeUpGame& m_game;
    Scene m_scene;
    uint16_t m_buttons;
    std::function<void()> m_then;
    int m_deaf;
};


class SummaryScreen : public Part{
public:
    SummaryScreen(MadeUpGame& game, int slot, uint16_t new_move, std::function<void(int)> then)
        : m_game(game), m_slot(slot), m_new_move(new_move), m_then(std::move(then))
    {}
    virtual void loop(const Keys& keys) override{
        if (m_message){
            m_message = !(m_text.loop(keys) && keys.a_or_b());
            return;
        }
        if ((keys.fresh & BUTTON_DOWN) != 0){
            m_cursor = (m_cursor + 1) % 5;
        }else if ((keys.fresh & BUTTON_UP) != 0){
            m_cursor = (m_cursor + 4) % 5;
        }else if ((keys.fresh & BUTTON_B) != 0){
            leave(4);
        }else if ((keys.fresh & BUTTON_A) != 0){
            if (m_cursor < 4 && m_game.party[(size_t)m_slot].moves[(size_t)m_cursor].id == m_game.stubborn_move){
                m_message = true;
                m_text.start({12});
                return;
            }
            leave(m_cursor);
        }
    }
    virtual void show() override{
        SummaryState state;
        state.selecting_move = true;
        state.accepts_input = !m_message;
        state.message = m_message;
        state.page = 3;
        state.cursor = m_cursor;
        state.new_move = m_new_move;
        state.pokemon = m_slot;
        m_game.memory.show(state);
    }

private:
    void leave(int row){
        const std::function<void(int)> then = m_then;
        m_game.change([then, row]{ then(row); });
    }

private:
    MadeUpGame& m_game;
    int m_slot;
    uint16_t m_new_move;
    std::function<void(int)> m_then;
    int m_cursor = 0;
    bool m_message = false;
};


class EvolutionScreen : public Part{
public:
    EvolutionScreen(MadeUpGame& game, int slot, std::function<void()> then)
        : m_game(game), m_slot(slot), m_then(std::move(then)), m_from(game.party[(size_t)slot].species)
    {
        m_text.start({15});
    }
    virtual void loop(const Keys& keys) override{
        switch (m_step){
        case EvolutionStep::PRINTING:
            if (m_text.loop(keys)){
                m_step = EvolutionStep::ANIMATING;
            }
            break;
        case EvolutionStep::ANIMATING:
            if ((keys.fresh & BUTTON_B) != 0){
                m_game.change(m_then);
            }else if (--m_time <= 0){
                m_game.party[(size_t)m_slot].species++;
                m_step = EvolutionStep::ENDING;
                m_text.start({14, 20, 6});
            }
            break;
        default:
            if (m_text.loop(keys)){
                m_game.change(m_then);
            }
            break;
        }
    }
    virtual void show() override{
        EvolutionState state;
        state.from = m_from;
        state.into = (uint16_t)(m_from + 1);
        state.step = m_step;
        state.b_stops_it = true;
        m_game.memory.show(state);
    }

private:
    MadeUpGame& m_game;
    int m_slot;
    std::function<void()> m_then;
    uint16_t m_from;
    EvolutionStep m_step = EvolutionStep::PRINTING;
    int m_time = 60;
};


//  Texts, boxes and questions one after the other, as the screens of the bag and
//  of the party have them.
class Queue{
public:
    struct Item{
        std::vector<int> text;
        bool then_button = false;
        bool box = false;               //  no text, only a button
        int time = 0;                   //  nothing: a bar that moves
        PartyQuestion question = PartyQuestion::OTHER;
        std::function<void(bool)> answered;
        std::function<void()> then;
    };

    bool empty() const{ return m_items.empty(); }
    const Item& now() const{ return m_items.front(); }
    bool asks() const{ return !empty() && m_text_is_over && now().answered; }
    bool text_is_over() const{ return m_text_is_over; }
    const MenuState& menu() const{ return m_menu; }

    void add(Item item, Letters& text){
        m_items.emplace_back(std::move(item));
        if (m_items.size() == 1){
            begin(text);
        }
    }
    void loop(const Keys& keys, Letters& text){
        Item& item = m_items.front();
        if (item.time > 0){
            item.time--;
            return;
        }
        if (!m_text_is_over){
            m_text_is_over = text.loop(keys);
            if (!m_text_is_over || item.then_button || item.answered){
                return;
            }
        }
        std::function<void()> then = item.then;
        if (item.answered){
            const std::optional<int32_t> chosen = act(m_menu, keys);
            if (!chosen){
                return;
            }
            then = [answered = item.answered, yes = *chosen == 0]{ answered(yes); };
        }else if ((item.then_button || item.box) && !keys.a_or_b()){
            return;
        }
        m_items.pop_front();
        if (then){
            then();
        }
        if (!m_items.empty()){
            begin(text);
        }
    }

private:
    void begin(Letters& text){
        text.start(m_items.front().text);
        m_text_is_over = m_items.front().text.empty();
        m_menu = yes_no_menu();
    }

private:
    std::deque<Item> m_items;
    bool m_text_is_over = false;
    MenuState m_menu;
};


class PartyScreen : public Part{
public:
    PartyScreen(MadeUpGame& game, uint8_t mode, uint16_t item, int slot, std::function<void()> then)
        : m_game(game), m_mode(mode), m_item(item), m_slot(slot), m_then(std::move(then))
    {
        if (mode == 6){
            m_move = move_of(item);
        }
    }

    //  Back from the choice of the move to forget.
    void forgot(uint16_t new_move, int row){
        m_move = new_move;
        if (row == 4){
            give_up();
            return;
        }
        tell({20});
        learn(row);
    }

    virtual void loop(const Keys& keys) override{
        if (!m_queue.empty()){
            m_queue.loop(keys, m_text);
            return;
        }
        if (m_closes){
            m_game.change(m_then);
            return;
        }
        if (m_menu){
            const std::optional<int32_t> chosen = act(*m_menu, keys);
            if (chosen && m_mode == 5){
                //  Which move gets the PP.
                m_menu.reset();
                if (*chosen >= 0){
                    m_game.move_with_ether = *chosen;
                    m_game.take(m_item, 1);
                    m_closes = true;
                    tell({12});
                }
            }else if (chosen){
                const PartyAction action = *chosen < 0 ? PartyAction::CANCEL : m_actions[(size_t)*chosen];
                m_menu.reset();
                m_actions.clear();
                act_on(action);
            }
            return;
        }
        if (m_switching){
            move_cursor(keys);
            if ((keys.fresh & BUTTON_B) != 0 || ((keys.fresh & BUTTON_A) != 0 && m_slot == m_target)){
                m_switching = false;
            }else if ((keys.fresh & BUTTON_A) != 0 && m_slot < (int)m_game.party.size()){
                m_switching = false;
                Queue::Item bar;
                bar.time = 20;
                bar.then = [this]{ std::swap(m_game.party[(size_t)m_slot], m_game.party[(size_t)m_target]); };
                m_queue.add(std::move(bar), m_text);
            }
            return;
        }
        if ((keys.fresh & BUTTON_B) != 0 || ((keys.fresh & BUTTON_A) != 0 && m_slot == PartyMenuState::CANCEL_SLOT)){
            m_game.change(m_then);
        }else if ((keys.fresh & BUTTON_A) != 0){
            choose();
        }else{
            move_cursor(keys);
        }
    }
    virtual void show() override{
        PartyMenuState state;
        state.mode = m_mode;
        state.slot = m_slot;
        state.target = m_target;
        state.item = m_item;
        state.move = m_move;
        if (!m_queue.empty()){
            const bool long_text = m_queue.now().text.size() > 1 && !m_queue.text_is_over();
            state.phase =
                m_queue.asks() ? PartyPhase::YES_NO :
                m_queue.now().time > 0 || long_text ? PartyPhase::BUSY : PartyPhase::MESSAGE;
            if (m_queue.asks()){
                state.question = m_queue.now().question;
                state.menu = m_queue.menu();
            }
        }else if (m_menu){
            state.phase = m_mode == 5 ? PartyPhase::MOVE_LIST : PartyPhase::CONTEXT_MENU;
            state.menu = m_menu;
            state.actions = m_actions;
        }else if (m_switching){
            state.phase = PartyPhase::SWITCH_TARGET;
        }else{
            state.phase = m_closes ? PartyPhase::BUSY : PartyPhase::CHOOSE_POKEMON;
        }
        m_game.memory.show(state);
    }

private:
    Pokemon& pokemon(){ return m_game.party[(size_t)m_slot]; }

    void move_cursor(const Keys& keys){
        const int count = (int)m_game.party.size();
        const int now = m_slot < count ? m_slot : count;
        int next = now;
        if ((keys.repeated & BUTTON_RIGHT) != 0){
            next = (now + 1) % (count + 1);
        }else if ((keys.repeated & BUTTON_LEFT) != 0){
            next = (now + count) % (count + 1);
        }
        m_slot = next == count ? PartyMenuState::CANCEL_SLOT : next;
    }
    void tell(std::vector<int> text, std::function<void()> then = nullptr){
        Queue::Item item;
        item.text = std::move(text);
        item.then_button = true;
        item.then = std::move(then);
        m_queue.add(std::move(item), m_text);
    }
    void question(PartyQuestion what, std::vector<int> text, std::function<void(bool)> answered){
        Queue::Item item;
        item.text = std::move(text);
        item.question = what;
        item.answered = std::move(answered);
        m_queue.add(std::move(item), m_text);
    }
    void open_menu(std::vector<PartyAction> actions){
        std::vector<int32_t> values;
        for (size_t c = 0; c < actions.size(); c++){
            values.emplace_back(actions[c] == PartyAction::CANCEL ? MenuState::CANCEL : (int32_t)c);
        }
        m_actions = std::move(actions);
        m_menu = small_menu(std::move(values));
    }

    void choose(){
        Pokemon& mine = pokemon();
        if (m_mode == 0){
            std::vector<PartyAction> actions{PartyAction::SUMMARY};
            for (const MoveSlot& move : mine.moves){
                if (move.id == MOVE_CUT){
                    actions.emplace_back(PartyAction::CUT);
                }else if (move.id == MOVE_FLY){
                    actions.emplace_back(PartyAction::FLY);
                }
            }
            actions.emplace_back(PartyAction::SWITCH);
            actions.emplace_back(PartyAction::ITEM);
            actions.emplace_back(PartyAction::CANCEL);
            open_menu(std::move(actions));
            return;
        }
        m_closes = true;
        if (m_mode == 9){
            if (m_item == 99){
                tell({16});
                return;
            }
            if (mine.item == 0){
                mine.item = m_item;
                m_game.take(m_item, 1);
                tell({18});
                return;
            }
            tell({12, 14});
            question(PartyQuestion::SWAP_ITEMS, {10}, [this](bool yes){
                if (yes){
                    m_game.put(pokemon().item, 1);
                    pokemon().item = m_item;
                    m_game.take(m_item, 1);
                    tell({22});
                }
            });
            return;
        }
        if (m_mode == 6){
            learn_or_ask();
            return;
        }
        Queue::Item bar;
        bar.time = 25;
        switch (m_item){
        case POTION:
            if (mine.hp == 0 || mine.hp == mine.max_hp){
                tell({14});
                return;
            }
            mine.hp = (uint16_t)std::min(mine.hp + 20, (int)mine.max_hp);
            m_game.take(m_item, 1);
            m_queue.add(std::move(bar), m_text);
            tell({14});
            return;
        case REVIVE:
            if (mine.hp != 0){
                tell({14});
                return;
            }
            mine.hp = (uint16_t)(mine.max_hp / 2);
            m_game.take(m_item, 1);
            m_queue.add(std::move(bar), m_text);
            tell({14});
            return;
        case ETHER:
            m_closes = false;
            m_menu = small_menu({0, 1, 2, 3, MenuState::CANCEL});
            return;
        case RARE_CANDY:{
            mine.level++;
            m_game.take(m_item, 1);
            tell({16});
            //  Two boxes with numbers.
            for (int c = 0; c < 2; c++){
                Queue::Item box;
                box.box = true;
                m_queue.add(std::move(box), m_text);
            }
            if (mine.level == 11){
                m_move = MOVE_OF_LEVEL;
                learn_or_ask();
            }
            if (m_game.evolves){
                evolve_at_the_end();
            }
            return;
        }
        default:
            tell({14});
            return;
        }
    }
    void evolve_at_the_end(){
        const int slot = m_slot;
        MadeUpGame& game = m_game;
        const std::function<void()> then = m_then;
        m_then = [&game, slot, then]{
            game.evolves = false;
            game.open<EvolutionScreen>(slot, then);
        };
    }
    void act_on(PartyAction action){
        switch (action){
        case PartyAction::SWITCH:
            m_switching = true;
            m_target = m_slot;
            break;
        case PartyAction::ITEM:
            open_menu({PartyAction::GIVE, PartyAction::TAKE, PartyAction::CANCEL});
            break;
        case PartyAction::TAKE:
            if (pokemon().item != 0){
                m_game.put(pokemon().item, 1);
                pokemon().item = 0;
            }
            tell({15});
            break;
        case PartyAction::CUT:
            if (m_game.indoors){
                tell({15});
            }else{
                MadeUpGame& game = m_game;
                m_game.change([&game]{ game.walk(); });
            }
            break;
        case PartyAction::FLY:{
            MadeUpGame& game = m_game;
            m_game.change([&game]{ game.open<Page>(Scene::TOWN_MAP, (uint16_t)BUTTON_B, [&game]{ game.walk(); }); });
            break;
        }
        default:
            break;
        }
    }

    //  A new move.
    void learn(int row){
        pokemon().moves[(size_t)row] = MoveSlot{m_move, 10, 0};
        if (m_mode == 6 && m_item != HIDDEN_1){
            m_game.take(m_item, 1);
        }
        tell({18});
        m_closes = true;
    }
    void learn_or_ask(){
        m_closes = true;
        std::array<MoveSlot, 4>& moves = pokemon().moves;
        for (size_t c = 0; c < 4; c++){
            if (moves[c].id == m_move){
                tell({14});
                return;
            }
        }
        //  The second one can't learn anything from machines.
        if (m_mode == 6 && m_slot == 1){
            tell({14});
            return;
        }
        for (size_t c = 0; c < 4; c++){
            if (moves[c].id == 0){
                learn((int)c);
                return;
            }
        }
        ask_to_forget();
    }
    void ask_to_forget(){
        question(PartyQuestion::FORGET_MOVE, {20, 26, 18}, [this](bool yes){
            if (!yes){
                give_up();
                return;
            }
            tell({12}, [this]{
                MadeUpGame& game = m_game;
                const uint8_t mode = m_mode;
                const uint16_t item = m_item;
                const uint16_t move = m_move;
                const int slot = m_slot;
                const std::function<void()> then = m_then;
                m_game.change([&game, mode, item, move, slot, then]{
                    game.open<SummaryScreen>(slot, move, [&game, mode, item, move, slot, then](int row){
                        game.back_to_party(mode, item, move, slot, then, row);
                    });
                });
            });
        });
    }
    void give_up(){
        m_closes = true;
        question(PartyQuestion::GIVE_UP_MOVE, {16}, [this](bool yes){
            if (yes){
                tell({14});
            }else{
                ask_to_forget();
            }
        });
    }

private:
    MadeUpGame& m_game;
    uint8_t m_mode;
    uint16_t m_item;
    uint16_t m_move = 0;
    int m_slot;
    int m_target = 0;
    std::function<void()> m_then;
    std::vector<PartyAction> m_actions;
    std::optional<MenuState> m_menu;
    bool m_switching = false;
    bool m_closes = false;
    Queue m_queue;
};

void MadeUpGame::back_to_party(uint8_t mode, uint16_t item, uint16_t move, int slot, std::function<void()> then, int row){
    std::unique_ptr<PartyScreen> screen = std::make_unique<PartyScreen>(*this, mode, item, slot, std::move(then));
    screen->forgot(move, row);
    m_part = std::move(screen);
    m_fade = 5;
}


class BagScreen : public Part{
public:
    BagScreen(MadeUpGame& game, BagMode mode, std::function<void()> then)
        : m_game(game), m_mode(mode), m_then(std::move(then))
    {}
    virtual void loop(const Keys& keys) override{
        if (m_turning > 0){
            m_turning--;
            return;
        }
        if (!m_queue.empty()){
            m_queue.loop(keys, m_text);
            return;
        }
        if (m_menu){
            const std::optional<int32_t> chosen = act(*m_menu, keys);
            if (chosen){
                const BagAction action = *chosen < 0 ? BagAction::CANCEL : m_actions[(size_t)*chosen];
                m_menu.reset();
                m_actions.clear();
                act_on(action);
            }
            return;
        }
        if (m_count > 0){
            if (act_on_count(m_count, m_max, keys)){
                return;
            }
            if ((keys.fresh & BUTTON_B) != 0){
                m_count = 0;
            }else if ((keys.fresh & BUTTON_A) != 0){
                sell(m_count);
                m_count = 0;
            }
            return;
        }

        const int items = (int)stacks().size();
        int& row = m_game.last_rows[(size_t)m_game.last_pocket];
        row = std::min(row, items);
        if ((keys.repeated & (BUTTON_LEFT | BUTTON_RIGHT)) != 0){
            m_game.last_pocket = (m_game.last_pocket + ((keys.repeated & BUTTON_RIGHT) != 0 ? 1 : 7)) % 8;
            m_turning = 10;
        }else if ((keys.repeated & BUTTON_UP) != 0){
            row = std::max(0, row - 1);
        }else if ((keys.repeated & BUTTON_DOWN) != 0){
            row = std::min(items, row + 1);
        }else if ((keys.fresh & BUTTON_B) != 0 || ((keys.fresh & BUTTON_A) != 0 && row == items)){
            m_game.change(m_then);
        }else if ((keys.fresh & BUTTON_A) != 0){
            if (m_mode == BagMode::SELL){
                start_sale();
            }else{
                open_actions();
            }
        }
    }
    virtual void show() override{
        BagMenuState state;
        state.mode = m_mode;
        state.pocket = (Pocket)m_game.last_pocket;
        state.pocket_count = 8;
        const int row = m_game.last_rows[(size_t)m_game.last_pocket];
        state.selected = row < (int)stacks().size() ? row : -1;
        state.count = m_count;
        state.max_count = m_max;
        if (m_turning > 0){
            state.phase = BagPhase::BUSY;
        }else if (!m_queue.empty()){
            state.phase =
                m_using ? BagPhase::USING_ITEM :
                m_queue.asks() ? BagPhase::CONFIRM_SALE :
                m_queue.now().then_button ? BagPhase::MESSAGE : BagPhase::BUSY;
            if (state.phase == BagPhase::CONFIRM_SALE){
                state.menu = m_queue.menu();
            }
        }else if (m_menu){
            state.phase = BagPhase::CHOOSE_ACTION;
            state.menu = m_menu;
            state.actions = m_actions;
        }else{
            state.phase = m_count > 0 ? BagPhase::SELL_COUNT : BagPhase::CHOOSE_ITEM;
        }
        m_game.memory.show(state);
    }

private:
    const std::vector<ItemStack>& stacks() const{ return m_game.bag.pockets[(size_t)m_game.last_pocket]; }
    ItemStack stack() const{ return stacks()[(size_t)m_game.last_rows[(size_t)m_game.last_pocket]]; }

    void tell(std::vector<int> text, std::function<void()> then = nullptr, bool button = true){
        Queue::Item item;
        item.text = std::move(text);
        item.then_button = button;
        item.then = std::move(then);
        m_queue.add(std::move(item), m_text);
    }
    void open_actions(){
        const Pocket pocket = (Pocket)m_game.last_pocket;
        if (pocket == Pocket::KEY_ITEMS){
            m_actions = {BagAction::USE};
            if (stack().item == BICYCLE){
                m_actions.emplace_back(m_game.bag.registered == BICYCLE ? BagAction::DESELECT : BagAction::REGISTER);
            }
        }else if (pocket == Pocket::BALLS){
            m_actions = {BagAction::GIVE, BagAction::THROW_AWAY};
        }else{
            m_actions = {BagAction::USE, BagAction::GIVE, BagAction::THROW_AWAY};
        }
        m_actions.emplace_back(BagAction::CANCEL);
        std::vector<int32_t> values;
        for (size_t c = 0; c < m_actions.size(); c++){
            values.emplace_back(m_actions[c] == BagAction::CANCEL ? MenuState::CANCEL : (int32_t)c);
        }
        m_menu = small_menu(std::move(values));
    }
    void to_party(uint8_t mode){
        MadeUpGame& game = m_game;
        const uint16_t item = stack().item;
        const std::function<void()> then = m_then;
        const BagMode bag_mode = m_mode;
        m_game.change([&game, mode, item, then, bag_mode]{
            game.open<PartyScreen>(mode, item, 0, [&game, then, bag_mode]{
                game.change([&game, then, bag_mode]{ game.open<BagScreen>(bag_mode, then); }, 3);
            });
        });
    }
    void act_on(BagAction action){
        const uint16_t item = stack().item;
        switch (action){
        case BagAction::REGISTER:
            m_game.bag.registered = item;
            break;
        case BagAction::DESELECT:
            m_game.bag.registered = 0;
            break;
        case BagAction::GIVE:
            to_party(9);
            break;
        case BagAction::USE:
            if (item == REPEL){
                m_using = true;
                if (!m_game.repel_works){
                    m_game.repel_works = true;
                    m_game.take(REPEL, 1);
                }
                tell({17}, [this]{ m_using = false; });
            }else if (item == OLD_KEY || item == BICYCLE){
                tell({24, 12});
            }else if (pocket_of(item) == Pocket::MACHINES){
                m_using = true;
                tell({12});
                Queue::Item question;
                question.text = {22, 9};
                question.answered = [this](bool yes){
                    m_using = false;
                    if (yes){
                        to_party(6);
                    }
                };
                m_queue.add(std::move(question), m_text);
            }else{
                to_party(5);
            }
            break;
        default:
            break;
        }
    }

    void start_sale(){
        const ItemStack what = stack();
        if (price_of(what.item) == 0){
            tell({15});
            return;
        }
        if (what.count == 1){
            sell(1);
            return;
        }
        m_max = std::min<int>(what.count, 99);
        tell({14}, [this]{ m_count = 1; }, false);
    }
    void sell(int count){
        Queue::Item question;
        question.text = {20};
        question.answered = [this, count](bool yes){
            if (yes){
                const uint16_t item = stack().item;
                m_game.sold_for += (int)price_of(item) / 2 * count;
                m_game.player.money += price_of(item) / 2 * (uint32_t)count;
                m_game.take(item, count);
                tell({16});
            }
        };
        m_queue.add(std::move(question), m_text);
    }

private:
    MadeUpGame& m_game;
    BagMode m_mode;
    std::function<void()> m_then;
    int m_turning = 0;
    std::optional<MenuState> m_menu;
    std::vector<BagAction> m_actions;
    Queue m_queue;
    bool m_using = false;
    int m_count = 0;
    int m_max = 0;
};


class OptionsScreen : public Part{
public:
    OptionsScreen(MadeUpGame& game, std::function<void()> then)
        : m_game(game), m_then(std::move(then))
    {
        const GameOptions& now = game.player.options;
        m_values = {now.text_speed, now.sound, now.scene_off, now.battle_style, now.buttons, now.frame};
        m_before = m_values;
    }
    virtual void loop(const Keys& keys) override{
        static constexpr int CHOICES[] = {3, 2, 2, 2, 3, 20};
        const auto& facts = m_game.memory.layout().options;
        if (m_asks){
            if (!m_text.loop(keys)){
                return;
            }
            const bool ready = m_ready;
            m_ready = true;
            if (ready && keys.a_or_b()){
                if ((keys.fresh & BUTTON_A) != 0){
                    keep();
                }
                m_game.change(m_then);
            }
            return;
        }
        for (size_t c = 0; c < 6; c++){
            if (facts.rows[c] == m_row && (keys.fresh & (BUTTON_LEFT | BUTTON_RIGHT)) != 0){
                const int step = (keys.fresh & BUTTON_RIGHT) != 0 ? 1 : CHOICES[c] - 1;
                m_values[c] = (uint8_t)((m_values[c] + step) % CHOICES[c]);
            }
        }
        if ((keys.fresh & BUTTON_UP) != 0){
            m_row = (m_row + 6) % 7;
        }else if ((keys.fresh & BUTTON_DOWN) != 0){
            m_row = (m_row + 1) % 7;
        }else if ((keys.fresh & BUTTON_B) != 0 || ((keys.fresh & BUTTON_A) != 0 && m_row == 6)){
            if (!facts.asks_to_save){
                if ((keys.fresh & BUTTON_A) != 0){
                    keep();
                }
                m_game.change(m_then);
            }else if (m_values == m_before){
                m_game.change(m_then);
            }else{
                m_asks = true;
                m_text.start({18});
            }
        }
    }
    virtual void show() override{
        OptionsState state;
        state.cursor = m_row;
        state.values = m_values;
        state.changed = m_values != m_before;
        state.accepts_input = !m_asks;
        state.asks_to_save = m_asks && m_ready;
        m_game.memory.show(state);
    }

private:
    void keep(){
        m_game.player.options = GameOptions{m_values[0], m_values[1], m_values[2], m_values[3], m_values[4], m_values[5]};
    }

    MadeUpGame& m_game;
    std::function<void()> m_then;
    int m_row = 0;
    std::array<uint8_t, 6> m_values{};
    std::array<uint8_t, 6> m_before{};
    bool m_asks = false;
    bool m_ready = false;
};


class StartMenu : public Part{
public:
    explicit StartMenu(MadeUpGame& game) : m_game(game){
        m_entries = {StartMenuEntry::POKEDEX, StartMenuEntry::POKEMON, StartMenuEntry::BAG, StartMenuEntry::TRAINER_CARD, StartMenuEntry::SAVE, StartMenuEntry::OPTIONS, StartMenuEntry::EXIT};
    }
    virtual void loop(const Keys& keys) override{
        if (m_time > 0){
            m_time--;
            return;
        }
        int& row = m_game.last_entry;
        const int count = (int)m_entries.size();
        if ((keys.fresh & BUTTON_UP) != 0){
            row = (row + count - 1) % count;
        }else if ((keys.fresh & BUTTON_DOWN) != 0){
            row = (row + 1) % count;
        }else if ((keys.fresh & (BUTTON_B | BUTTON_X)) != 0){
            m_game.walk();
        }else if ((keys.fresh & BUTTON_A) != 0){
            choose(m_entries[(size_t)row]);
        }
    }
    virtual void show() override{
        StartMenuState state;
        state.entries = m_entries;
        state.cursor = m_game.last_entry;
        state.accepts_input = m_time == 0;
        m_game.memory.set_start_menu(state);
    }

private:
    void choose(StartMenuEntry entry){
        MadeUpGame& game = m_game;
        const std::function<void()> back = [&game]{ game.start_menu(); };
        switch (entry){
        case StartMenuEntry::POKEMON:
            game.change([&game, back]{ game.open<PartyScreen>((uint8_t)0, (uint16_t)0, 0, back); });
            break;
        case StartMenuEntry::BAG:
            game.change([&game, back]{ game.open<BagScreen>(BagMode::NORMAL, back); });
            break;
        case StartMenuEntry::OPTIONS:
            game.change([&game, back]{ game.open<OptionsScreen>(back); });
            break;
        case StartMenuEntry::POKEDEX:
            game.change([&game, back]{ game.open<Page>(Scene::POKEDEX, (uint16_t)BUTTON_B, back); });
            break;
        case StartMenuEntry::TRAINER_CARD:
            game.change([&game, back]{ game.open<Page>(Scene::TRAINER_CARD, (uint16_t)BUTTON_B, back); });
            break;
        case StartMenuEntry::SAVE:
            m_time = 1000000;
            save();
            break;
        default:
            game.walk();
            break;
        }
    }
    void save(){
        MadeUpGame& game = m_game;
        const std::function<void()> again = [this]{ m_time = 5; };
        const std::function<void()> write = [&game, again]{
            const bool works = game.failing_saves <= 0;
            game.failing_saves--;
            game.save.count++;
            //  Nothing runs while it writes.
            game.block(200);
            game.go_on_with({
                wait_for(ScriptWait::TIMER, 3),
                call([&game, works, again]{
                    if (works){
                        game.save.exists = true;
                        game.go_on_with({say(18, {30}), wait_for(ScriptWait::SOUND, 10), wait_for(ScriptWait::TIMER_OR_BUTTON, 30), call([&game]{ game.walk(); })});
                    }else{
                        game.save.count--;
                        game.go_on_with({say(19, {30, 12}), wait_for(ScriptWait::BUTTON), call(again)});
                    }
                }),
            });
        };
        game.run(2005, {say(15, {24}), ask([&game, again, write](int32_t value){
            if (value != 0){
                game.go_on_with({call(again)});
            }else if (game.save.exists){
                game.go_on_with({say(16, {22, 16}), ask([&game, again, write](int32_t second){
                    if (second != 0){
                        game.go_on_with({call(again)});
                    }else{
                        game.go_on_with({say(17, {40}), call(write)});
                    }
                })});
            }else{
                game.go_on_with({say(17, {40}), call(write)});
            }
        })});
    }

private:
    MadeUpGame& m_game;
    std::vector<StartMenuEntry> m_entries;
    int m_time = 5;
};
void MadeUpGame::start_menu(){
    m_part = std::make_unique<StartMenu>(*this);
    m_field = true;
    tasks = {FieldTask::START_MENU};
}


class Shop : public Part{
public:
    Shop(MadeUpGame& game, std::vector<uint16_t> items, bool selling)
        : m_game(game)
    {
        m_state.items = std::move(items);
        to(selling ? ShopPhase::BUSY : ShopPhase::CHOOSE_ACTION);
        m_time = selling ? 8 : 0;
        m_after = ShopPhase::CHOOSE_ACTION;
    }
    virtual void loop(const Keys& keys) override{
        if (m_time > 0){
            if (--m_time == 0){
                to(m_after);
            }
            return;
        }
        const bool finished = m_text.loop(keys);
        const uint16_t item = m_state.item;
        switch (m_state.phase){
        case ShopPhase::CHOOSE_ACTION:
            if (const std::optional<int32_t> chosen = act(*m_state.menu, keys)){
                if (*chosen == ShopState::BUY){
                    busy(20, ShopPhase::CHOOSE_ITEM);
                }else if (*chosen == ShopState::SELL){
                    m_state.menu.reset();
                    m_state.phase = ShopPhase::SELLING;
                    MadeUpGame& game = m_game;
                    const std::vector<uint16_t> items = m_state.items;
                    game.change([&game, items]{
                        game.open<BagScreen>(BagMode::SELL, [&game, items]{ game.shop_again(items); });
                    });
                }else{
                    m_text.start({14});
                    to(ShopPhase::GOODBYE);
                }
            }
            break;
        case ShopPhase::CHOOSE_ITEM:
            if (const std::optional<int32_t> chosen = act(*m_state.menu, keys)){
                m_scroll = m_state.menu->scroll;
                m_cursor = m_state.menu->cursor;
                if (*chosen < 0){
                    busy(20, ShopPhase::CHOOSE_ACTION);
                    break;
                }
                m_state.item = (uint16_t)*chosen;
                m_state.price = price_of(m_state.item);
                m_state.count = 1;
                m_state.max_count = (int)std::min<uint32_t>(m_game.player.money / m_state.price, 99);
                m_text.start({12});
                if (m_state.max_count == 0){
                    m_adds = false;
                    to(ShopPhase::MESSAGE);
                }else{
                    to(ShopPhase::BUSY);
                }
            }
            break;
        case ShopPhase::BUSY:
            //  The clerk asks how many.
            if (finished){
                to(ShopPhase::COUNT);
            }
            break;
        case ShopPhase::COUNT:
            if (act_on_count(m_state.count, m_state.max_count, keys)){
                break;
            }
            if ((keys.fresh & BUTTON_A) != 0){
                if (m_game.bag.count(item) + m_state.count > 999 || m_game.no_room){
                    m_text.start({13});
                    m_adds = false;
                    to(ShopPhase::MESSAGE);
                }else{
                    m_text.start({25});
                    to(ShopPhase::PRINTING_CONFIRM);
                }
            }else if ((keys.fresh & BUTTON_B) != 0){
                to(ShopPhase::CHOOSE_ITEM);
            }
            break;
        case ShopPhase::PRINTING_CONFIRM:
            if (finished){
                to(ShopPhase::CONFIRM);
            }
            break;
        case ShopPhase::CONFIRM:
            if (const std::optional<int32_t> chosen = act(*m_state.menu, keys)){
                if (*chosen == 0){
                    m_text.start({16});
                    m_adds = true;
                    to(ShopPhase::MESSAGE);
                }else{
                    to(ShopPhase::CHOOSE_ITEM);
                }
            }
            break;
        case ShopPhase::MESSAGE:
            if (!finished){
                break;
            }
            if (m_adds){
                m_adds = false;
                m_game.put(item, m_state.count);
                m_game.player.money -= m_state.price * (uint32_t)m_state.count;
                m_gift = item == POKE_BALL && m_state.count >= 10;
            }else if (keys.a_or_b()){
                if (m_gift){
                    m_gift = false;
                    m_game.put(PREMIER_BALL, 1);
                    m_text.start({22});
                }else{
                    to(ShopPhase::CHOOSE_ITEM);
                }
            }
            break;
        case ShopPhase::GOODBYE:
            if (finished && keys.a_or_b()){
                m_game.shop_is_over();
            }
            break;
        default:
            break;
        }
    }
    virtual void show() override{ m_game.memory.set_shop(m_state); }

private:
    void busy(int loops, ShopPhase after){
        to(ShopPhase::BUSY);
        m_time = loops;
        m_after = after;
    }
    void to(ShopPhase phase){
        m_state.phase = phase;
        m_state.menu.reset();
        if (phase == ShopPhase::CHOOSE_ACTION){
            m_scroll = 0;
            m_cursor = 0;
            m_state.menu = small_menu({ShopState::BUY, ShopState::SELL, MenuState::CANCEL});
        }else if (phase == ShopPhase::CONFIRM){
            m_state.menu = yes_no_menu();
        }else if (phase == ShopPhase::CHOOSE_ITEM){
            std::vector<int32_t> values(m_state.items.begin(), m_state.items.end());
            values.emplace_back(MenuState::CANCEL);
            m_state.menu = long_list(std::move(values), 7);
            m_state.menu->scroll = m_scroll;
            m_state.menu->cursor = m_cursor;
        }
    }

private:
    MadeUpGame& m_game;
    ShopState m_state;
    int m_time = 0;
    ShopPhase m_after = ShopPhase::BUSY;
    int m_scroll = 0;
    int m_cursor = 0;
    bool m_adds = false;
    bool m_gift = false;
};

//  The clerk is a script, and the shop runs on top of it.
void MadeUpGame::shop(std::vector<uint16_t> items){
    run(9, {say(2, {25}), call([this, items]{
        m_script.emplace_front(wait_for(ScriptWait::MOVEMENT, 1));
        shop_again(items);
    })});
}
void MadeUpGame::shop_again(std::vector<uint16_t> items){
    const bool selling = !m_field;
    m_part = std::make_unique<Shop>(*this, std::move(items), selling);
    m_field = true;
    tasks = {FieldTask::SHOP, FieldTask::SCRIPT};
}


class Keyboard{
public:
    void open(NamingKind kind, int max_length){
        m_state = NamingState();
        m_state.kind = kind;
        m_state.max_length = max_length;
        m_state.cursor_y = 1;
        m_state.accepts_input = false;
        m_time = 6;
        make_keys();
    }
    const NamingState& state() const{ return m_state; }
    //  True: OK was pressed.
    bool loop(const Keys& keys){
        if (m_time > 0){
            m_time--;
            m_state.accepts_input = m_time == 0;
            return false;
        }
        move(keys);
        const uint16_t key = m_state.keys[(size_t)m_state.cursor_y][(size_t)m_state.cursor_x];
        if ((keys.fresh & BUTTON_SELECT) != 0){
            turn((m_state.page + 1) % 3);
        }else if ((keys.fresh & BUTTON_START) != 0){
            m_state.cursor_x = 12;
            m_state.cursor_y = 0;
        }else if ((keys.fresh & BUTTON_B) != 0){
            erase();
        }else if ((keys.fresh & BUTTON_A) != 0){
            switch (key){
            case NamingState::KEY_UPPER: turn(0); break;
            case NamingState::KEY_LOWER: turn(1); break;
            case NamingState::KEY_OTHERS: turn(2); break;
            case NamingState::KEY_BACK: erase(); break;
            case NamingState::KEY_OK: return true;
            default:
                if ((int)m_state.text.size() < m_state.max_length){
                    m_state.text += (char)gen4_letter(key);
                }
                break;
            }
        }
        return false;
    }

private:
    void erase(){
        if (!m_state.text.empty()){
            m_state.text.pop_back();
        }
    }
    void turn(int page){
        m_state.page = page;
        m_state.accepts_input = false;
        m_time = 8;
        make_keys();
    }
    void make_keys(){
        static constexpr const char* PAGES[3][5] = {
            {"ABCDEFGHIJ ,.", "KLMNOPQRST '-", "UVWXYZ       ", "             ", "0123456789   "},
            {"abcdefghij ,.", "klmnopqrst '-", "uvwxyz       ", "             ", "0123456789   "},
            {",.:;!?       ", "()           ", "+-*=         ", "             ", "             "},
        };
        constexpr uint16_t UPPER = NamingState::KEY_UPPER;
        constexpr uint16_t LOWER = NamingState::KEY_LOWER;
        constexpr uint16_t OTHERS = NamingState::KEY_OTHERS;
        constexpr uint16_t SKIP = NamingState::KEY_SKIP;
        constexpr uint16_t BACK = NamingState::KEY_BACK;
        constexpr uint16_t OK = NamingState::KEY_OK;
        m_state.keys[0] = {UPPER, UPPER, LOWER, LOWER, OTHERS, OTHERS, SKIP, SKIP, BACK, BACK, OK, OK, OK};
        for (size_t y = 0; y < 5; y++){
            for (size_t x = 0; x < (size_t)NamingState::COLUMNS; x++){
                m_state.keys[y + 1][x] = gen4_code((char32_t)PAGES[m_state.page][y][x]);
            }
        }
    }
    void move(const Keys& keys){
        const int dx = (keys.repeated & BUTTON_RIGHT) != 0 ? 1 : (keys.repeated & BUTTON_LEFT) != 0 ? -1 : 0;
        const int dy = dx != 0 ? 0 : (keys.repeated & BUTTON_DOWN) != 0 ? 1 : (keys.repeated & BUTTON_UP) != 0 ? -1 : 0;
        if (dx == 0 && dy == 0){
            return;
        }
        const uint16_t before = m_state.keys[(size_t)m_state.cursor_y][(size_t)m_state.cursor_x];
        int x = m_state.cursor_x;
        int y = m_state.cursor_y;
        uint16_t key = before;
        do{
            //  Down or up onto a gap goes on to the side.
            const bool aside = key == NamingState::KEY_SKIP && dy != 0;
            x = (x + (aside ? 1 : dx) + NamingState::COLUMNS) % NamingState::COLUMNS;
            y = (y + (aside ? 0 : dy) + NamingState::ROWS) % NamingState::ROWS;
            key = m_state.keys[(size_t)y][(size_t)x];
        }while (key == NamingState::KEY_SKIP || (key == before && key > 0xE001));
        m_state.cursor_x = x;
        m_state.cursor_y = y;
    }

private:
    NamingState m_state;
    int m_time = 0;
};

class NamingScreen : public Part{
public:
    NamingScreen(MadeUpGame& game, NamingKind kind, std::function<void(const std::string&)> then)
        : m_game(game), m_then(std::move(then))
    {
        m_keyboard.open(kind, kind == NamingKind::POKEMON ? 10 : 7);
    }
    virtual void loop(const Keys& keys) override{
        if (m_keyboard.loop(keys)){
            const std::string name = m_keyboard.state().text;
            const std::function<void(const std::string&)> then = m_then;
            m_game.change([then, name]{ then(name); }, 16);
        }
    }
    virtual void show() override{ m_game.memory.show(m_keyboard.state()); }

private:
    MadeUpGame& m_game;
    std::function<void(const std::string&)> m_then;
    Keyboard m_keyboard;
};


class StarterScreen : public Part{
public:
    StarterScreen(MadeUpGame& game, std::function<void(int)> then)
        : m_game(game), m_then(std::move(then))
    {
        m_text.start({30, 1});
    }
    virtual void loop(const Keys& keys) override{
        if (m_time > 0){
            m_time--;
            return;
        }
        if (m_state.phase == StarterPhase::BUSY){
            m_state.phase = m_opened ? StarterPhase::CONFIRM : StarterPhase::CHOOSE;
            m_text.start({});
            if (m_opened){
                m_state.menu = yes_no_menu();
            }
        }else if (m_state.phase == StarterPhase::CHOOSE){
            if ((keys.fresh & BUTTON_LEFT) != 0){
                m_state.cursor = std::max(0, m_state.cursor - 1);
            }else if ((keys.fresh & BUTTON_RIGHT) != 0){
                m_state.cursor = std::min(2, m_state.cursor + 1);
            }else if ((keys.fresh & BUTTON_A) != 0){
                m_opened = true;
                m_time = 25;
                m_state.phase = StarterPhase::BUSY;
            }
        }else if (const std::optional<int32_t> chosen = act(*m_state.menu, keys)){
            m_state.menu.reset();
            if (*chosen == 0){
                const std::function<void(int)> then = m_then;
                const int ball = m_state.cursor;
                m_game.change([then, ball]{ then(ball); });
            }else{
                m_opened = false;
                m_state.phase = StarterPhase::CHOOSE;
            }
        }
    }
    virtual void show() override{ m_game.memory.show(m_state); }

private:
    MadeUpGame& m_game;
    std::function<void(int)> m_then;
    StarterState m_state;
    bool m_opened = false;
    int m_time = 90;
};


class MainMenu : public Part{
public:
    explicit MainMenu(MadeUpGame& game) : m_game(game){
        m_state.present = {game.save.exists, true, false, true, false, true, false, false};
        m_state.cursor = game.save.exists ? 0 : 1;
        m_alerts = game.alerts;
        next();
    }
    virtual void loop(const Keys& keys) override;
    virtual void show() override{ m_game.memory.show(m_state); }

private:
    void next(){
        m_state.alert_open = m_alerts > 0;
        m_state.accepts_input = m_alerts <= 0;
        m_state.confirms_new_game = false;
        m_deaf = m_alerts-- > 0 ? 30 : 0;
    }

private:
    MadeUpGame& m_game;
    MainMenuState m_state;
    int m_alerts = 0;
    int m_deaf = 0;
};


//  The professor.
class Introduction : public Part{
public:
    explicit Introduction(MadeUpGame& game) : m_game(game){
        m_game.player.name = "";
        to(game.starts_with_lesson ? 20 : 0);
    }
    virtual void loop(const Keys& keys) override{
        switch (m_state.need){
        case RowanNeed::NOTHING:
            if (--m_time <= 0){
                to(m_after);
            }
            break;
        case RowanNeed::PRESS_A:
        case RowanNeed::PRESS_A_OR_B:
            //  At its end only A, and the last one goes on by itself.
            if (m_text.loop(keys) && ((keys.fresh & BUTTON_A) != 0 || m_state.state == 101) && std::exchange(m_ready, true)){
                to(m_after);
            }
            m_ready = m_ready || (!m_text.printing() && !m_text.waits());
            break;
        case RowanNeed::TOUCH_BALL:
            if (keys.touches && (keys.x - 128) * (keys.x - 128) + (keys.y - 100) * (keys.y - 100) < 16 * 16){
                to(48);
            }else if (keys.fresh != 0){
                to(49);
            }
            break;
        case RowanNeed::TOUCH_YES_NO:
            if (keys.touches && keys.x >= 96 && keys.x < 144 && keys.y >= 64 && keys.y < 96){
                to(7);
            }
            break;
        case RowanNeed::CHOOSE_GENDER:
            if ((keys.fresh & (BUTTON_LEFT | BUTTON_RIGHT)) != 0){
                m_state.gender ^= 1;
            }else if ((keys.fresh & BUTTON_A) != 0){
                to(68);
            }
            break;
        case RowanNeed::NAMING:
            if (m_wait > 0){
                m_wait--;
            }else if (m_keyboard.loop(keys)){
                const std::string& name = m_keyboard.state().text;
                if (m_state.state == 77){
                    m_game.player.name = name.empty() ? "Lucas" : name;
                    to(78);
                }else{
                    m_game.rival = name.empty() ? "Barry" : name;
                    to(94);
                }
            }
            break;
        default:
            if (!m_state.menu){
                m_state.menu = m_menu;
                break;
            }
            if (const std::optional<int32_t> chosen = act(*m_state.menu, keys)){
                choose(*chosen);
            }
            break;
        }
    }
    virtual void show() override{
        m_game.memory.show(m_state);
        if (m_state.need == RowanNeed::NAMING && m_wait == 0){
            m_game.memory.show(m_keyboard.state(), Scene::ROWAN_INTRO);
        }
    }

private:
    void choose(int32_t value){
        const bool yes = value == 0;
        switch (m_state.need){
        case RowanNeed::INFO_MENU:
            if (value != 2){
                m_game.took_lesson = m_game.took_lesson || value >= 0;
                break;
            }
            to(41);
            break;
        case RowanNeed::GENDER_YES_NO:
            if (yes){
                m_game.player.gender = m_state.gender;
            }
            to(yes ? 75 : 66);
            break;
        case RowanNeed::NAME_YES_NO:
            to(yes ? 81 : 76);
            break;
        case RowanNeed::RIVAL_NAMES:
            if (value > 0){
                m_game.rival = "Ready " + std::to_string(value);
            }
            if (value >= 0){
                to(value == 0 ? 92 : 91);
            }
            break;
        case RowanNeed::RIVAL_YES_NO:
            to(yes ? 97 : 89);
            break;
        default:
            break;
        }
    }
    void to(uint32_t state){
        m_state.state = state;
        m_state.menu.reset();
        m_state.need = RowanNeed::NOTHING;
        m_time = 6;
        m_after = state + 1;
        m_ready = false;
        switch (state){
        case 2: case 5: case 20: case 42: case 46: case 58: case 61: case 66: case 72: case 75: case 79: case 84: case 88: case 95: case 101:
            m_state.need = RowanNeed::PRESS_A;
            m_text.start({20, 12, 5});
            break;
        case 49:
            m_state.need = RowanNeed::PRESS_A;
            m_after = 47;
            m_text.start({10});
            break;
        case 48:
            m_after = 50;
            break;
        case 7:
            ask(RowanNeed::INFO_MENU, {0, 1, 2});
            break;
        case 22:
            m_state.need = RowanNeed::TOUCH_YES_NO;
            break;
        case 47:
            m_state.need = RowanNeed::TOUCH_BALL;
            break;
        case 67:
            m_state.need = RowanNeed::CHOOSE_GENDER;
            break;
        case 73:
            ask(RowanNeed::GENDER_YES_NO, {0, 1});
            break;
        case 77: case 93:
            m_state.need = RowanNeed::NAMING;
            m_wait = 10;
            m_keyboard.open(state == 77 ? NamingKind::PLAYER : NamingKind::RIVAL, 7);
            break;
        case 80:
            ask(RowanNeed::NAME_YES_NO, {0, 1});
            break;
        case 90:
            ask(RowanNeed::RIVAL_NAMES, {0, 1, 2, 3, 4});
            break;
        case 91:
            m_after = 95;
            break;
        case 96:
            ask(RowanNeed::RIVAL_YES_NO, {0, 1});
            break;
        case 110:{
            MadeUpGame& game = m_game;
            game.change([&game]{
                game.open<Page>(Scene::ROWAN_INTRO_TV, (uint16_t)(BUTTON_A | BUTTON_B), [&game]{
                    game.save.new_game = true;
                    game.enter_field();
                }, 240);
            });
            break;
        }
        default:
            break;
        }
    }
    void ask(RowanNeed need, std::vector<int32_t> values){
        m_state.need = need;
        m_menu = long_list(std::move(values), 5);
    }

private:
    MadeUpGame& m_game;
    RowanIntroState m_state;
    MenuState m_menu;
    Keyboard m_keyboard;
    int m_time = 0;
    int m_wait = 0;
    uint32_t m_after = 0;
    bool m_ready = false;
};

void MainMenu::loop(const Keys& keys){
    MadeUpGame& game = m_game;
    if (m_deaf > 0){
        m_deaf--;
        return;
    }
    if (m_state.alert_open){
        if (keys.a_or_b()){
            next();
        }
        return;
    }
    if (m_state.confirms_new_game){
        if ((keys.fresh & BUTTON_A) != 0){
            game.change([&game]{ game.open<Introduction>(); });
        }else if ((keys.fresh & BUTTON_B) != 0){
            next();
        }
        return;
    }
    const int step = (keys.fresh & BUTTON_DOWN) != 0 ? 1 : (keys.fresh & BUTTON_UP) != 0 ? -1 : 0;
    for (int row = m_state.cursor + step; step != 0 && row >= 0 && row < 8; row += step){
        if (m_state.present[(size_t)row]){
            m_state.cursor = row;
            break;
        }
    }
    if ((keys.fresh & BUTTON_A) == 0){
        return;
    }
    if (m_state.cursor == MainMenuState::CONTINUE){
        game.change([&game]{
            if (game.journal){
                game.open<Page>(Scene::JOURNAL, (uint16_t)BUTTON_B, [&game]{ game.enter_field(); });
            }else{
                game.enter_field();
            }
        });
    }else if (m_state.cursor == MainMenuState::NEW_GAME){
        m_state.confirms_new_game = true;
        m_state.accepts_input = false;
        m_deaf = 30;
    }
}

void MadeUpGame::enter_field(){
    m_part.reset();
    m_field = true;
    tasks = {FieldTask::MAP_CHANGE};
    m_busy = 15;
    m_fade = 8;
}
//  From the first film to the menu.
void MadeUpGame::turn_on(){
    m_field = false;
    open<Page>(Scene::OPENING, (uint16_t)(BUTTON_A | BUTTON_START), [this]{
        open<Page>(Scene::TITLE, (uint16_t)BUTTON_A, [this]{
            const std::function<void()> go_on = [this]{
                if (save.exists){
                    open<MainMenu>();
                }else{
                    open<Introduction>();
                }
            };
            if (save_is_damaged){
                open<Page>(Scene::OTHER_SCREEN, (uint16_t)BUTTON_A, go_on, 0, std::vector<int>{30, 12});
            }else{
                go_on();
            }
        }, 30);
    }, 80);
    show();
}



//
//  Tests
//

using Play = std::function<void(MadeUpGame& game, FieldMenus& menus, Failures& failures)>;

//  The same test for each game that is known.
class GameTest : public UnitTest{
public:
    GameTest(const std::string& name, const Gen4Layout& game)
        : UnitTest(&game == &gen4_layouts()[0] ? name : name + " (" + game.game_code + ")")
        , m_game(game)
    {}

protected:
    const Gen4Layout& m_game;
};


//  Plays it with everything that can go wrong. "prepare" makes the game as it is
//  at the start.
void play(Failures& failures, const std::string& what, const Play& prepare, const Play& run, bool walks_at_the_end = true){
    for (const Faults& faults : ALL_FAULTS){
        failures.at(what + ", " + faults.name);
        MadeUpGame game(failures.game, faults);
        FieldMenus menus(game);
        if (prepare){
            prepare(game, menus, failures);
            game.show();
        }
        const std::string error = error_of([&]{ run(game, menus, failures); });
        failures.check(error.empty(), error);
        failures.check(game.talks == 0, "It started to talk to somebody.");
        failures.check(game.a_in_texts == 0, "It pressed A in a text, and could start the next talk with it.");
        failures.check(!game.said_yes_to_surprise, "It said yes to a question that it knew nothing about.");
        failures.check(!walks_at_the_end || game.walks(), "The player can't walk at the end.");
    }
    failures.at("");
}
void play(Failures& failures, const std::string& what, const Play& run){
    play(failures, what, nullptr, run);
}
//  It has to give up, and to say why.
void refuse(Failures& failures, const std::string& what, const Play& prepare, const Play& run, const std::string& why){
    failures.at(what);
    MadeUpGame game(failures.game);
    FieldMenus menus(game);
    menus.set_patience(400, 400);
    if (prepare){
        prepare(game, menus, failures);
        game.show();
    }
    const std::string error = error_of([&]{ run(game, menus, failures); });
    failures.check(error.find(why) != std::string::npos, "It should say \"" + why + "\", not \"" + error + "\".");
    failures.check(error.find("The game shows: ") != std::string::npos || error.empty(), "The error doesn't tell what the game showed.");
    failures.at("");
}


class Test_NewGame : public GameTest{
public:
    explicit Test_NewGame(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - A new game", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        const Play without_save = [](MadeUpGame& game, FieldMenus&, Failures&){
            game.save = SaveInfo();
            game.tasks.clear();
            game.turn_on();
        };
        play(failures, "names that are typed", without_save, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(!menus.has_save(), "There is no save.");
            f.check(!game.any_button, "It pressed a button to look for a save.");
            NewGame settings;
            settings.name = "Ann-Lee";
            settings.rival = "Bo 7.";
            menus.start_new_game(settings);
            f.check(game.player.name == "Ann-Lee", "The player is called \"" + game.player.name + "\".");
            f.check(game.rival == "Bo 7.", "The rival is called \"" + game.rival + "\".");
            f.check(game.player.gender == 0, "The player is no boy.");
            f.check(!game.took_lesson, "It took a lesson.");
        });
        play(failures, "a girl, and names of the game", without_save, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            NewGame settings;
            settings.girl = true;
            menus.start_new_game(settings);
            f.check(game.player.name == "Lucas", "The player is called \"" + game.player.name + "\".");
            f.check(game.rival == "Ready 1", "The rival is called \"" + game.rival + "\".");
            f.check(game.player.gender == 1, "The player is no girl.");
        });
        play(failures, "in the lesson of the professor", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.save = SaveInfo();
            game.starts_with_lesson = true;
            game.turn_on();
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.start_new_game();
            f.check(!game.took_lesson, "It took another lesson.");
        });

        const Play with_save = [](MadeUpGame& game, FieldMenus&, Failures&){
            game.alerts = 1;
            game.turn_on();
        };
        play(failures, "with another save, on purpose", with_save, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.has_save(), "There is a save.");
            NewGame settings;
            settings.with_another_save = true;
            menus.start_new_game(settings);
            f.check(game.save.exists && game.save.new_game, "The save of before is gone.");
            const std::string error = error_of([&]{ menus.save(); });
            f.check(error.find("another adventure") != std::string::npos, "It should not save over another adventure: " + error);
            f.check(game.save.count == 41, "It saved.");
        });
        refuse(failures, "with another save", with_save, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.start_new_game(); }, "there is a save already");
        refuse(failures, "in a game", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.start_new_game(); }, "a game is running already");
        refuse(failures, "a letter that isn't there", without_save, [](MadeUpGame&, FieldMenus& menus, Failures&){
            NewGame settings;
            settings.name = "A_B";
            menus.start_new_game(settings);
        }, "the keyboard doesn't have letter 2");
        refuse(failures, "a long name", without_save, [](MadeUpGame&, FieldMenus& menus, Failures&){
            NewGame settings;
            settings.name = "Bartholomew";
            menus.start_new_game(settings);
        }, "more than 7 letters");
        return failures.result();
    }
};


class Test_Continue : public GameTest{
public:
    explicit Test_Continue(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Going on with a save", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        const Play go_on = [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.has_save(), "There is a save.");
            menus.continue_game();
            f.check(game.player.name == "Robin", "This is another player.");
        };
        play(failures, "nothing special", [](MadeUpGame& game, FieldMenus&, Failures&){ game.turn_on(); }, go_on);
        play(failures, "messages of the clock and of the wireless", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.alerts = 3;
            game.turn_on();
        }, go_on);
        play(failures, "a journal and a text on the map", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.journal = true;
            game.text_on_continue = 1;
            game.turn_on();
        }, go_on);
        play(failures, "a damaged save", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.save_is_damaged = true;
            game.turn_on();
        }, go_on);
        play(failures, "in the game already", go_on);
        refuse(failures, "no save", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.save = SaveInfo();
            game.turn_on();
        }, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.continue_game(); }, "there is no save to go on with");
        return failures.result();
    }
};


class Test_OptionsAndSave : public GameTest{
public:
    explicit Test_OptionsAndSave(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Options and saving", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        play(failures, "options", [](MadeUpGame& game, FieldMenus&, Failures&){
            GameOptions& options = game.player.options;
            options.text_speed = 0;
            options.sound = 1;
            options.scene_off = 0;
            options.battle_style = 0;
            options.buttons = 0;
            options.frame = 7;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.set_options(), "Something had to be changed.");
            GameOptions wanted;
            wanted.text_speed = 2;
            wanted.sound = 1;
            wanted.scene_off = 1;
            wanted.battle_style = 1;
            wanted.buttons = 0;
            wanted.frame = 7;
            f.check(game.player.options == wanted, "The options are not what was wanted.");
            const int before = game.x_presses;
            f.check(!menus.set_options(), "There was nothing left to change.");
            f.check(game.x_presses == before, "It opened the menu for nothing.");
            StoryOptions back;
            back.text_speed.reset();
            back.scene_off = (uint8_t)0;
            back.battle_style.reset();
            f.check(menus.set_options(back), "The animations had to be changed.");
            wanted.scene_off = 0;
            f.check(game.player.options == wanted, "Only the animations should be on again.");
        });
        refuse(failures, "an option that isn't there", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){
            StoryOptions options;
            options.battle_style = (uint8_t)2;
            menus.set_options(options);
        }, "there is no option 2 in row 4");

        play(failures, "saving", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.save();
            f.check(game.save.count == 42, "It saved " + std::to_string(game.save.count - 41) + " times.");
            menus.save();
            f.check(game.save.count == 43, "The second save isn't there.");
        });
        play(failures, "the first save", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.save.exists = false;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.save();
            f.check(game.save.exists && game.save.count == 42, "It didn't save.");
        });
        play(failures, "a save that fails", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.failing_saves = 1;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.save();
            f.check(game.save.count == 42 && game.failing_saves == -1, "It should have tried it twice.");
        });
        refuse(failures, "a cartridge that can't be written", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.failing_saves = 100;
        }, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.save(); }, "could not write its save");
        return failures.result();
    }
};


class Test_Items : public GameTest{
public:
    explicit Test_Items(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Using things", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        play(failures, "healing", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.party[3].hp = 7;
            game.party[1].hp = 0;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.use_item_on(POTION, 3), "The potion had an effect.");
            f.check(game.party[3].hp == 27 && game.bag.count(POTION) == 4, "Not one potion was used on the fourth.");
            f.check(!menus.use_item_on(POTION, 0), "The first one is well already.");
            f.check(game.bag.count(POTION) == 4, "A potion was lost.");
            f.check(menus.use_item_on(REVIVE, 1), "The second one had fainted.");
            f.check(game.party[1].hp == 20 && game.bag.count(REVIVE) == 0, "The second one is still down.");
            f.check(menus.use_item_on(ETHER, 2, forget_nothing(), 2), "The Ether had an effect.");
            f.check(game.move_with_ether == 2, "The Ether went to move " + std::to_string(game.move_with_ether) + ".");
        });
        play(failures, "a new level", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.use_item_on(RARE_CANDY, 0, forget_slot(2)), "The candy had an effect.");
            f.check(game.party[0].level == 11, "The first one has level " + std::to_string(game.party[0].level) + ".");
            f.check(game.party[0].moves[2].id == MOVE_OF_LEVEL, "It didn't learn the move in place of the third one.");
            f.check(game.party[0].moves[1].id == 34 && game.party[0].moves[3].id == 36, "It forgot more than that.");
            f.check(menus.use_item_on(RARE_CANDY, 0), "The second candy had an effect.");
            f.check(game.party[0].level == 12 && game.bag.count(RARE_CANDY) == 7, "Not two candies were used.");
        });
        play(failures, "a new level without the move", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.use_item_on(RARE_CANDY, 0), "The candy had an effect.");
            f.check(game.party[0].level == 11 && game.party[0].moves[3].id == 36, "It should have kept its moves.");
        });
        play(failures, "a choice by the moves it knows", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.use_item_on(RARE_CANDY, 0, forget_moves({99, 34, 35}));
            f.check(game.party[0].moves[1].id == MOVE_OF_LEVEL, "It didn't forget move 34.");
        });
        play(failures, "a move that stays", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.party[0].moves[1].id = MOVE_CUT;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.use_item_on(RARE_CANDY, 0, forget_slot(1));
            f.check(game.party[0].moves[1].id == MOVE_CUT, "It forgot a hidden move.");
        });
        play(failures, "a move that the game doesn't let go", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.stubborn_move = 34;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.use_item_on(RARE_CANDY, 0, forget_slot(1));
            f.check(game.party[0].moves[1].id == 34 && game.party[0].level == 11, "It forgot the move.");
        });
        play(failures, "an evolution", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.evolves = true;
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.use_item_on(RARE_CANDY, 0, forget_slot(0));
            f.check(game.party[0].species == 388, "It is still species " + std::to_string(game.party[0].species) + ".");
            f.check(game.party[0].moves[0].id == MOVE_OF_LEVEL, "It didn't learn the move.");
        });
        play(failures, "a repel", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.use_repel(REPEL), "The first one works.");
            f.check(!menus.use_repel(REPEL), "The second one has to wait for the first one.");
            f.check(game.bag.count(REPEL) == 2, "Not one repel was used.");
        });
        refuse(failures, "nothing in the bag", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.use_item_on(24, 0); }, "item 24 isn't in the bag");
        refuse(failures, "nobody there", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.use_item_on(POTION, 4); }, "no Pokemon at place 5");
        refuse(failures, "an egg", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.party[1].egg = true;
        }, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.use_item_on(POTION, 1); }, "an egg has no use for it");
        return failures.result();
    }
};


class Test_Teach : public GameTest{
public:
    explicit Test_Teach(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Teaching moves", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        play(failures, "machines", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.teach(HIDDEN_1, 2, forget_nothing()) == TeachResult::LEARNED, "The third one had a free place.");
            f.check(game.party[2].moves[3].id == MOVE_CUT, "The third one doesn't know Cut.");
            f.check(game.bag.count(HIDDEN_1) == 1, "The hidden machine is gone.");
            f.check(menus.teach(HIDDEN_1, 2, forget_slot(0)) == TeachResult::KNEW_IT, "The third one knows Cut already.");
            f.check(menus.teach(MACHINE_1, 1, forget_slot(0)) == TeachResult::CANNOT_LEARN, "The second one can't learn from machines.");
            f.check(menus.teach(MACHINE_1, 0, forget_nothing()) == TeachResult::DID_NOT_LEARN, "It should not have learned it.");
            f.check(game.party[0].moves[0].id == 33 && game.bag.count(MACHINE_1) == 1, "It changed something all the same.");
            f.check(menus.teach(MACHINE_1, 0, forget_slot(3)) == TeachResult::LEARNED, "It should have learned it.");
            f.check(game.party[0].moves[3].id == MOVE_OF_MACHINE_1, "The move isn't in the fourth place.");
            f.check(game.bag.count(MACHINE_1) == 0, "The machine should be used up.");
            f.check(menus.teach(MACHINE_9, 3, forget_slot(2)) == TeachResult::DID_NOT_LEARN, "It should keep Fly.");
            f.check(game.party[3].moves[2].id == MOVE_FLY, "It forgot Fly.");
        });
        refuse(failures, "no machine", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.teach(POTION, 0, forget_slot(0)); }, "this is no TM or HM");
        return failures.result();
    }
};


class Test_BagAndParty : public GameTest{
public:
    explicit Test_BagAndParty(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Bag and party", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        play(failures, "the bicycle on Y", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.register_item(BICYCLE), "It wasn't there before.");
            f.check(game.bag.registered == BICYCLE, "The bicycle isn't on Y.");
            f.check(!menus.register_item(BICYCLE), "It was there already.");
            f.check(menus.use_registered(), "It can ride here.");
            f.check(game.player.avatar == Avatar::CYCLING, "It doesn't ride.");
            f.check(menus.use_registered(), "It can get off here.");
            f.check(game.player.avatar == Avatar::WALKING, "It still rides.");
            game.indoors = true;
            f.check(!menus.use_registered(), "It can't ride inside.");
            f.check(game.player.avatar == Avatar::WALKING, "It rides inside.");
        });
        refuse(failures, "nothing on Y", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.use_registered(); }, "no item is there");
        refuse(failures, "a potion on Y", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.register_item(POTION); }, "can't be put on a button");

        play(failures, "things to hold", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.give_item(LEFTOVERS, 2), "The third one can hold it.");
            f.check(game.party[2].item == LEFTOVERS && game.bag.count(LEFTOVERS) == 0, "The third one doesn't hold it.");
            f.check(menus.give_item(97, 2), "The third one can hold another thing.");
            f.check(game.party[2].item == 97 && game.bag.count(LEFTOVERS) == 1 && game.bag.count(97) == 0, "The two weren't changed.");
            f.check(!menus.give_item(99, 0), "Nobody can hold this.");
            f.check(menus.take_item(2), "The third one held something.");
            f.check(game.party[2].item == 0 && game.bag.count(97) == 1, "It isn't back in the bag.");
            f.check(!menus.take_item(2), "The third one holds nothing any more.");
        });
        play(failures, "another order", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            const std::vector<Pokemon> before = game.party;
            auto is = [&](size_t a, size_t b, size_t c, size_t d){
                const size_t order[] = {a, b, c, d};
                bool same = true;
                for (size_t i = 0; i < 4; i++){
                    same = same && game.party[i].personality == before[order[i]].personality;
                }
                return same;
            };
            menus.lead(3);
            f.check(is(3, 1, 2, 0), "The fourth one isn't in front.");
            menus.swap_party(2, 1);
            f.check(is(3, 2, 1, 0), "The second and the third one weren't changed.");
            menus.lead(0);
            menus.swap_party(1, 1);
            f.check(is(3, 2, 1, 0), "It changed something for nothing.");
        });
        refuse(failures, "a place that is empty", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.lead(5); }, "no Pokemon at place 6");

        play(failures, "moves in the field", nullptr, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.indoors = true;
            f.check(!menus.field_move(3, MOVE_CUT), "There is nothing to cut inside.");
            f.check(game.walks(), "It should be back to walking.");
            game.indoors = false;
            f.check(menus.field_move(3, MOVE_CUT), "It can cut here.");
            menus.close_all();
            f.check(menus.field_move(3, MOVE_FLY), "It can fly here.");
            f.check(menus.memory().scene().scene == Scene::TOWN_MAP, "The map isn't open.");
        }, false);
        refuse(failures, "a move that it doesn't know", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.field_move(0, MOVE_CUT); }, "doesn't know the move");
        refuse(failures, "a move for battles", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.field_move(0, 33); }, "nothing outside battles");
        return failures.result();
    }
};


std::string text_of(const std::vector<ItemStack>& stacks){
    std::string text;
    for (const ItemStack& stack : stacks){
        text += (text.empty() ? "" : ", ") + std::to_string(stack.count) + " of " + std::to_string(stack.item);
    }
    return text.empty() ? "nothing" : text;
}

class Test_Shop : public GameTest{
public:
    explicit Test_Shop(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Shops", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        const Play open = [](MadeUpGame& game, FieldMenus&, Failures&){
            game.shop({POKE_BALL, POTION, ANTIDOTE, REVIVE, REPEL, 91, 92, 93, 94, MACHINE_1});
        };
        auto check = [](Failures& f, const std::vector<ItemStack>& got, const std::vector<ItemStack>& wanted){
            f.check(got == wanted, "It was " + text_of(wanted) + ", but it says " + text_of(got) + ".");
        };
        play(failures, "buying", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.player.money = 100000;
            check(f, menus.buy({{MACHINE_1, 2}, {POKE_BALL, 27}, {POTION, 0}, {77, 1}, {ANTIDOTE, 1}}), {{MACHINE_1, 2}, {POKE_BALL, 27}, {ANTIDOTE, 1}, {PREMIER_BALL, 1}});
            f.check(game.bag.count(POKE_BALL) == 30 && game.bag.count(MACHINE_1) == 3 && game.bag.count(PREMIER_BALL) == 1, "The bag has something else.");
            f.check(game.player.money == 100000 - 6000 - 27 * 200 - 100, "It has " + std::to_string(game.player.money) + " left.");
        });
        play(failures, "little money", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.player.money = 1000;
            check(f, menus.buy({{POTION, 5}, {REVIVE, 1}, {ANTIDOTE, 3}}), {{POTION, 3}, {ANTIDOTE, 1}});
            f.check(game.player.money == 0, "It has money left.");
        });
        play(failures, "more than the counter holds", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.player.money = 100000;
            check(f, menus.buy({{ANTIDOTE, 120}}), {{ANTIDOTE, 120}});
        });
        play(failures, "almost full", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.player.money = 100000;
            game.bag[Pocket::MEDICINE][1].count = 990;
            game.show();
            check(f, menus.buy({{ANTIDOTE, 20}, {POTION, 1}}), {{ANTIDOTE, 9}, {POTION, 1}});
        });
        play(failures, "no room", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.no_room = true;
            check(f, menus.buy({{ANTIDOTE, 2}, {POTION, 1}}), {});
        });
        play(failures, "selling", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            check(f, menus.sell({{REVIVE, 1}, {POTION, 3}, {BICYCLE, 1}, {93, 9}, {77, 1}}), {{REVIVE, 1}, {POTION, 3}, {93, 5}});
            f.check(game.sold_for == 750 + 3 * 150 + 5 * 500, "It got " + std::to_string(game.sold_for) + " for it.");
            f.check(game.bag.count(POTION) == 2 && game.bag.count(BICYCLE) == 1, "It sold something else.");
        });
        play(failures, "nothing to buy", open, [&](MadeUpGame&, FieldMenus& menus, Failures& f){
            check(f, menus.buy({}), {});
        });
        play(failures, "from the list and from the counter", open, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            auto push = [&](uint16_t button){
                for (int c = 0; c < 16; c++){
                    game.frame(button);
                }
                for (int c = 0; c < 160; c++){
                    game.frame();
                }
            };
            auto phase = [&]{
                const std::optional<ShopState> shop = menus.memory().shop();
                return shop ? shop->phase : ShopPhase::BUSY;
            };
            //  The list is open.
            menus.advance_text(ScriptAnswers());
            while (phase() != ShopPhase::CHOOSE_ITEM){
                push(BUTTON_A);
            }
            check(f, menus.buy({{ANTIDOTE, 2}}), {{ANTIDOTE, 2}});

            //  "How many Poke Balls?", which nobody wants.
            game.shop({POKE_BALL, ANTIDOTE});
            game.show();
            menus.advance_text(ScriptAnswers());
            while (phase() != ShopPhase::COUNT){
                push(BUTTON_A);
            }
            check(f, menus.buy({{ANTIDOTE, 1}}), {{ANTIDOTE, 1}});
            f.check(game.bag.count(POKE_BALL) == 3, "It bought Poke Balls.");
        });
        refuse(failures, "no shop", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.buy({{POTION, 1}}); }, "no shop is open");
        refuse(failures, "no shop for selling", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.sell({{POTION, 1}}); }, "no shop is open");
        return failures.result();
    }
};


class Test_Texts : public GameTest{
public:
    explicit Test_Texts(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Texts and questions", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        using Why = TextEnd::Why;

        play(failures, "a long talk", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            game.run(40, {
                wait_for(ScriptWait::MOVEMENT, 30), say(1, {30, 40, 12}), wait_for(ScriptWait::BUTTON),
                wait_for(ScriptWait::SOUND, 25), say(2, {8}), wait_for(ScriptWait::TIMER_OR_BUTTON, 60),
                wait_for(ScriptWait::FADE, 12), say(3, {25, 25}), wait_for(ScriptWait::BUTTON_OR_PAD),
                wait_for(ScriptWait::TIMER, 40), say(4, {9}), wait_for(ScriptWait::SIGNPOST),
                say(5, {3}), wait_for(ScriptWait::OTHER),
            });
            const TextEnd end = menus.advance_text(ScriptAnswers());
            f.check(end.why == Why::FREE && end.questions.empty(), "It ended with something else.");
            f.check(game.walks(), "It is not over yet.");
        });
        failures.at("the speed of letters");
        {
            //  A letter takes two loops of two pictures, or one while a button is
            //  held that went down during this text.
            MadeUpGame game(failures.game);
            game.run(40, {say(1, {60, 40}), say(2, {100}), wait_for(ScriptWait::BUTTON)});
            game.show();
            FieldMenus menus(game);
            menus.advance_text(ScriptAnswers());
            failures.check(game.frames() < 440, "It took " + std::to_string(game.frames()) + " pictures.");
        }
        play(failures, "a talk on the Cycling Road", nullptr, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            //  The Bicycle goes on by itself: nobody ever stands still there.
            game.player.avatar = Avatar::CYCLING;
            game.player.motion = Motion::MOVING;
            game.player.moving = true;
            game.run(44, {say(1, {20, 12}), wait_for(ScriptWait::BUTTON)});
            game.show();
            const TextEnd end = menus.advance_text(ScriptAnswers());
            f.check(end.why == Why::FREE && game.tasks.empty(), "The talk should be over.");
        }, false);
        play(failures, "no talk", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.advance_text(ScriptAnswers()).why == Why::FREE, "The player is free.");
            f.check(!game.any_button, "It pressed a button for nothing.");
        });

        play(failures, "questions", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            std::vector<int32_t> heard;
            auto listen = [&heard](int32_t value){ heard.emplace_back(value); };
            std::vector<int32_t> many;
            for (int32_t c = 0; c < 20; c++){
                many.emplace_back(100 + c);
            }
            MenuState no_way_out = small_menu({5, 6, 7}, false);
            MenuState in_columns = small_menu({0, 1, 2, 3, 4, 5});
            in_columns.columns = 2;
            in_columns.wraps = false;
            game.run(41, {
                say(1, {10}), ask(listen),
                say(2, {10}), ask(listen),
                say(3, {10}), choose(small_menu({0, 1, 2, 3, MenuState::CANCEL}), listen),
                say(4, {10}), choose(long_list(many, 7), listen),
                say(5, {10}), choose(no_way_out, listen),
                say(6, {10}), choose(small_menu({0, 1, MenuState::CANCEL}), listen),
                say(7, {10}), choose(in_columns, listen),
                say(8, {10}), ask(listen),
            });
            ScriptAnswers answers;
            answers.yes_no = false;
            answers.menu = ScriptAnswers::Menu::LAST;
            ScriptAnswer yes;
            yes.bank = (uint16_t)200;
            yes.message = (uint16_t)2;
            answers.answers.emplace_back(yes);
            ScriptAnswer third;
            third.message = (uint16_t)3;
            third.value = 3;
            answers.answers.emplace_back(third);
            ScriptAnswer far_down;
            far_down.message = (uint16_t)4;
            far_down.value = 117;
            answers.answers.emplace_back(far_down);
            ScriptAnswer leave;
            leave.message = (uint16_t)6;
            leave.value = 0xFFFE;
            answers.answers.emplace_back(leave);
            ScriptAnswer by_row;
            by_row.message = (uint16_t)7;
            by_row.value = 4;
            by_row.by_row = true;
            by_row.every_time = true;
            answers.answers.emplace_back(by_row);
            ScriptAnswer elsewhere;
            elsewhere.bank = (uint16_t)201;
            answers.answers.emplace_back(elsewhere);

            const TextEnd end = menus.advance_text(answers);
            const std::vector<int32_t> wanted = {MenuState::CANCEL, 0, 3, 117, 7, MenuState::CANCEL, 4, MenuState::CANCEL};
            std::string all;
            for (int32_t value : heard){
                all += " " + std::to_string(value);
            }
            f.check(heard == wanted, "The game heard" + all + ".");
            f.check(end.questions.size() == wanted.size(), "It tells of " + std::to_string(end.questions.size()) + " questions.");
            for (size_t c = 0; c < std::min(wanted.size(), end.questions.size()); c++){
                const AskedQuestion& question = end.questions[c];
                const int32_t value = question.yes_no && wanted[c] == MenuState::CANCEL ? 1 : wanted[c];
                f.check(question.value == value, "Question " + std::to_string(c + 1) + " was answered with " + std::to_string(question.value) + ".");
                f.check(question.message == (int)c + 1 && question.bank == 200 && question.script == 41, "Question " + std::to_string(c + 1) + " has another name.");
                f.check(question.by_default == (c == 0 || c == 4 || c == 7), "Question " + std::to_string(c + 1) + " was answered by somebody else.");
            }
            f.check(answers.answers.size() == 2, "The answers that were used should be gone, the others not.");
        });
        const Play one_question = [](MadeUpGame& game, FieldMenus&, Failures&){
            game.run(42, {say(1, {10}), ask([](int32_t){}), say(2, {10}), choose(small_menu({4, 5}), [](int32_t){})});
        };
        refuse(failures, "a question that nobody has an answer to", one_question, [](MadeUpGame&, FieldMenus& menus, Failures&){
            menus.advance_text(ScriptAnswers());
        }, "nobody told what to answer here");
        refuse(failures, "a menu that nobody has an answer to", one_question, [](MadeUpGame&, FieldMenus& menus, Failures&){
            ScriptAnswers answers;
            answers.yes_no = true;
            menus.advance_text(answers);
        }, "nobody told what to choose here");
        refuse(failures, "an answer that isn't there", one_question, [](MadeUpGame&, FieldMenus& menus, Failures&){
            ScriptAnswers answers;
            answers.yes_no = true;
            ScriptAnswer six;
            six.message = (uint16_t)2;
            six.value = 6;
            answers.answers.emplace_back(six);
            menus.advance_text(answers);
        }, "doesn't have the answer 6");

        play(failures, "a battle", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.run(43, {say(1, {20, 12}), wait_for(ScriptWait::BUTTON), call([&game]{
                game.change([&game]{ game.open<Page>(Scene::BATTLE, (uint16_t)0, nullptr); });
            }), say(2, {10}), wait_for(ScriptWait::BUTTON)});
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            const TextEnd end = menus.advance_text(refuse_everything());
            f.check(end.why == Why::BATTLE && end.scene == Scene::BATTLE, "It should have ended with a battle.");
            game.back_to_field();
            game.show();
            f.check(menus.advance_text(refuse_everything()).why == Why::FREE, "The talk goes on after the battle.");
        });
        play(failures, "a shop", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.shop({POTION});
        }, [](MadeUpGame&, FieldMenus& menus, Failures& f){
            f.check(menus.advance_text(refuse_everything()).why == Why::SHOP, "It should have ended with a shop.");
            f.check(menus.buy({{POTION, 2}}).size() == 1, "It bought nothing.");
        });
        return failures.result();
    }
};


class Test_SingleScreens : public GameTest{
public:
    explicit Test_SingleScreens(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Single screens", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        for (const uint16_t species : {(uint16_t)387, (uint16_t)390, (uint16_t)393}){
            int taken = -1;
            play(failures, "starter " + std::to_string(species), [&](MadeUpGame& game, FieldMenus&, Failures&){
                taken = -1;
                game.run(50, {say(1, {20}), call([&]{
                    game.change([&]{ game.open<StarterScreen>([&](int ball){
                        taken = ball;
                        game.back_to_field();
                    }); });
                }), say(2, {20}), wait_for(ScriptWait::BUTTON)});
            }, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
                const TextEnd end = menus.advance_text(ScriptAnswers());
                f.check(end.why == TextEnd::Why::SCREEN && end.scene == Scene::CHOOSE_STARTER, "The briefcase should be open.");
                menus.choose_starter(species);
                f.check(taken == (species - 387) / 3, "It took ball " + std::to_string(taken) + ".");
                f.check(!game.walks(), "It read on by itself.");
                f.check(menus.advance_text(ScriptAnswers()).why == TextEnd::Why::FREE, "The talk ends after it.");
            });
        }
        refuse(failures, "no starter", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.choose_starter(25); }, "isn't one of the three");
        refuse(failures, "no briefcase", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.choose_starter(387); }, "the briefcase isn't open");

        std::string name;
        const Play nickname = [&](MadeUpGame& game, FieldMenus&, Failures&){
            name = "-";
            game.run(51, {wait_for(ScriptWait::MOVEMENT, 20), say(1, {30, 10}), ask([&](int32_t value){
                if (value == 0){
                    game.change([&]{ game.open<NamingScreen>(NamingKind::POKEMON, [&](const std::string& typed){
                        name = typed;
                        game.back_to_field();
                    }); });
                }
            }), say(2, {15}), wait_for(ScriptWait::BUTTON)});
        };
        play(failures, "no nickname", nickname, [&](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.answer_nickname(false), "There was a question.");
            f.check(name == "-", "It gave a name.");
            f.check(!game.walks(), "It read on by itself.");
            menus.advance_text(ScriptAnswers());
            f.check(!menus.answer_nickname(false), "Nobody asks any more.");
        });
        play(failures, "a nickname", nickname, [&](MadeUpGame&, FieldMenus& menus, Failures& f){
            f.check(menus.answer_nickname(true), "There was a question.");
            menus.type_name("Zoe (9)!");
            f.check(name == "Zoe (9)!", "It is called \"" + name + "\".");
            menus.advance_text(ScriptAnswers());
        });
        refuse(failures, "no keyboard", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.type_name("A"); }, "no keyboard is open");

        int forgotten = -1;
        const Play summary = [&](MadeUpGame& game, FieldMenus&, Failures&){
            forgotten = -1;
            game.change([&]{ game.open<SummaryScreen>(3, (uint16_t)200, [&](int row){
                forgotten = row;
                game.walk();
            }); });
        };
        for (const int row : {0, 3, 4}){
            play(failures, "forgetting move " + std::to_string(row), summary, [&](MadeUpGame&, FieldMenus& menus, Failures& f){
                menus.choose_move_to_forget(row);
                f.check(forgotten == row, "It chose row " + std::to_string(forgotten) + ".");
                menus.close_all();
            });
        }
        play(failures, "a hidden move to forget", summary, [&](MadeUpGame&, FieldMenus& menus, Failures& f){
            menus.choose_move_to_forget(2);
            f.check(forgotten == 4, "It chose row " + std::to_string(forgotten) + ".");
            menus.close_all();
        });

        play(failures, "a page of the Pokedex", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.run(52, {say(1, {12}), call([&game]{
                game.change([&game]{ game.open<Page>(Scene::POKEDEX, (uint16_t)(BUTTON_A | BUTTON_B), [&game]{ game.back_to_field(); }, 20); });
            }), say(2, {12}), wait_for(ScriptWait::BUTTON)});
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            f.check(menus.advance_text(ScriptAnswers()).scene == Scene::POKEDEX, "The page should be open.");
            menus.close_pokedex_page();
            f.check(game.closed.size() == 1, "The page isn't closed.");
            menus.advance_text(ScriptAnswers());
        });
        play(failures, "an evolution", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.change([&game]{ game.open<EvolutionScreen>(1, [&game]{ game.walk(); }); });
        }, [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.watch_evolution(forget_nothing());
            f.check(game.party[1].species == 394, "It didn't evolve.");
            menus.close_all();
        });
        refuse(failures, "no evolution", nullptr, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.watch_evolution(forget_nothing()); }, "nothing evolves");
        return failures.result();
    }
};


//  Whatever is going on, close_all() leads out of it.
class Test_CloseAll : public GameTest{
public:
    explicit Test_CloseAll(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Out of everything", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        play(failures, "from walking", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.close_all();
            f.check(!game.any_button, "It pressed a button for nothing.");
        });
        play(failures, "from the start menu", [](MadeUpGame& game, FieldMenus& menus, Failures& f){
            menus.open_start_menu();
            f.check(!game.walks(), "The menu isn't open.");
            menus.close_all();
        });
        {
            failures.at("a trainer who saw the player");
            MadeUpGame game(failures.game);
            game.change([&game]{ game.open<Page>(Scene::BATTLE, (uint16_t)0, nullptr); });
            FieldMenus menus(game);
            const std::string error = error_of([&]{ menus.close_all(); });
            failures.check(error.empty(), error);
        }

        struct Scenario{
            const char* name;
            Play run;
        };
        const Scenario scenarios[] = {
            {"options", [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.set_options(); }},
            {"saving", [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.save(); }},
            {"a new level", [](MadeUpGame& game, FieldMenus& menus, Failures&){
                game.evolves = true;
                menus.use_item_on(RARE_CANDY, 0, forget_slot(2));
            }},
            {"a machine", [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.teach(MACHINE_1, 0, forget_slot(0)); }},
            {"an ether", [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.use_item_on(ETHER, 1, forget_nothing(), 1); }},
            {"things to hold", [](MadeUpGame& game, FieldMenus& menus, Failures&){
                game.party[2].item = 95;
                menus.give_item(LEFTOVERS, 2);
                menus.take_item(2);
            }},
            {"another order", [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.lead(2); }},
            {"buying", [](MadeUpGame& game, FieldMenus& menus, Failures&){
                game.shop({POKE_BALL, POTION});
                menus.buy({{POKE_BALL, 10}});
            }},
            {"selling", [](MadeUpGame& game, FieldMenus& menus, Failures&){
                game.shop({POKE_BALL, POTION});
                menus.sell({{POTION, 3}});
            }},
            {"flying", [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.field_move(3, MOVE_FLY); }},
        };
        for (const Scenario& scenario : scenarios){
            bool over = false;
            for (uint64_t stop_at = 40; !over && stop_at < 20000; stop_at += 61){
                const Faults& faults = ALL_FAULTS[stop_at % std::size(ALL_FAULTS)];
                failures.at(std::string(scenario.name) + ", " + faults.name + ", left at picture " + std::to_string(stop_at));
                MadeUpGame game(failures.game, faults);
                game.stop_at = stop_at;
                {
                    FieldMenus menus(game);
                    try{
                        scenario.run(game, menus, failures);
                        over = true;
                    }catch (const std::string&){
                    }catch (const MenuError& error){
                        failures.check(false, error.what());
                        over = true;
                    }
                }
                game.stop_at = UINT64_MAX;
                FieldMenus menus(game);
                const std::string error = error_of([&]{ menus.close_all(); });
                failures.check(error.empty(), error);
                failures.check(game.walks(), "The player can't walk.");
                failures.check(game.talks == 0, "It started to talk to somebody.");
                failures.check(game.party.size() == 4 && !game.said_yes_to_surprise, "It did something that nobody wanted.");
            }
            failures.check(over, "It never came to its end.");
        }
        return failures.result();
    }
};


class Test_Trouble : public GameTest{
public:
    explicit Test_Trouble(const Gen4Layout& game) : GameTest("AIPlaysAll::DsStory::Menus - Trouble", game){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Failures failures(m_game);
        refuse(failures, "a game that hangs", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.block(1000000);
        }, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.save(); }, "nothing happens any more");
        refuse(failures, "another game", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.memory.set_game("ABCD", 0);
        }, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.open_start_menu(); }, "While opening the start menu: ");
        refuse(failures, "in a battle", [](MadeUpGame& game, FieldMenus&, Failures&){
            game.change([&game]{ game.open<Page>(Scene::BATTLE, (uint16_t)0, nullptr); });
        }, [](MadeUpGame&, FieldMenus& menus, Failures&){ menus.save(); }, "this screen can't just be closed");

        failures.at("a player who stops the program");
        MadeUpGame game(failures.game);
        game.stop_at = 100;
        FieldMenus menus(game);
        bool stopped = false;
        try{
            menus.save();
        }catch (const std::string&){
            stopped = true;
        }
        failures.check(stopped, "What frame() throws should go through.");
        failures.check(game.frames() == 100, "It went on after that.");
        return failures.result();
    }
};


}

void add_tests_DsStoryMenus(UnitTestDatabase& database){
    for (const Gen4Layout& game : gen4_layouts()){
        database.add<Test_NewGame>(game);
        database.add<Test_Continue>(game);
        database.add<Test_OptionsAndSave>(game);
        database.add<Test_Items>(game);
        database.add<Test_Teach>(game);
        database.add<Test_BagAndParty>(game);
        database.add<Test_Shop>(game);
        database.add<Test_Texts>(game);
        database.add<Test_SingleScreens>(game);
        database.add<Test_CloseAll>(game);
        database.add<Test_Trouble>(game);
    }
}


}
}
}
