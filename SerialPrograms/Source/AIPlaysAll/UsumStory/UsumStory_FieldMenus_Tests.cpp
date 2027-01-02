/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: tests of the questions and the menus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <set>
#include "UsumStory_FieldMenus.h"
#include "UsumStory_PretendGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


//  A Pokemon as the memory has it. (With the number 0 its four parts are in the order of
//  the alphabet.)
std::vector<uint8_t> scrambled(uint16_t species){
    std::vector<uint8_t> ret(UsumRng::POKEMON_BYTES, 0);
    ret[8] = (uint8_t)species;
    ret[9] = (uint8_t)(species >> 8);
    ret[0x1c] = 3;
    ret[0xf2 - 0x10] = 5;
    uint32_t sum = 0;
    for (size_t c = 8; c < ret.size(); c += 2){
        sum += ret[c] | (uint32_t)ret[c + 1] << 8;
    }
    ret[6] = (uint8_t)sum;
    ret[7] = (uint8_t)(sum >> 8);
    uint32_t key = 0;
    for (size_t c = 8; c < ret.size(); c += 2){
        key = key * 0x41c64e6d + 0x6073;
        ret[c] ^= (uint8_t)(key >> 16);
        ret[c + 1] ^= (uint8_t)(key >> 24);
    }
    return ret;
}


//  A game with conversations, questions, the menu of X, the options and saving.
class MenuGame : public MadeUpWorld{
public:
    static constexpr uint32_t LIST = 0x30700000;
    static constexpr uint32_t CURSOR = 0x30704000;
    static constexpr uint32_t OWNER = 0x30710000;
    static constexpr uint32_t MANAGER = 0x30720000;
    static constexpr uint32_t TALK = 0x30730000;
    static constexpr uint32_t TEXTS = 0x30731000;
    static constexpr uint32_t REPORT = 0x30740000;
    static constexpr uint32_t CONFIG = 0x30750000;
    static constexpr uint32_t CONFIG_MANAGER = 0x30751000;
    static constexpr uint32_t CONFIG_FRAME = 0x30752000;
    static constexpr uint32_t OPTIONS = SAVE + 0x3b30;
    static constexpr uint32_t MENU = SAVE + 0x3ae0;
    static constexpr uint32_t PARTY = 0x33f7fa44;

    //  How a question can be found.
    enum class Way{ STACK, SCENES, MANAGER, HEAP };

    MenuGame(){
        word(OPTIONS, 0x64f064);
        word(OPTIONS + 4, 0x12340001);
        few_entries();
        tick();
        pressed_now = [this](const UsumRng::Press& what, int hold_ms){
            const std::string button = what.buttons.empty() ? "" : what.buttons[0];
            const int x = what.touch_x;
            const int y = what.touch_y;
            presses.push_back(button.empty() ? "touch" : button);
            if (lost.count(presses.size()) || (lose_every > 0 && (int)presses.size() % lose_every == 0)){
                return;
            }
            at(now() + reaction_ms, [=, this]{ happens(button, x, y); });
            const bool pad = button == "DOWN" || button == "UP" || button == "RIGHT" || button == "LEFT";
            for (double ms = again_ms; pad && again_ms > 0 && ms < hold_ms; ms += again_ms){
                at(now() + reaction_ms + ms, [=, this]{ happens(button, x, y); });
            }
        };
    }

    //  ---- What a test sets
    Way way = Way::SCENES;
    uint32_t cursor_at = 0x35c;
    //  The cursor is in an object that the list points to.
    bool cursor_elsewhere = false;
    bool cursor_hidden = false;
    bool stops_at_the_ends = false;
    double reaction_ms = 60;
    //  While the D-pad is held the cursor goes on, each time after so long. 0: it does not.
    double again_ms = 0;
    std::set<size_t> lost;
    int lose_every = 0;
    bool menu_works = true;
    bool config_closes = true;
    bool config_shows_the_row = true;
    bool config_row_is_hidden = false;
    bool saving_fails = false;
    bool page_bit_is_right = true;
    //  Which first Pokemon each answer is.
    std::array<int, 3> starters{0, 1, 2};
    bool names_in_the_list = false;
    bool names_in_the_question = true;
    bool same_name_always = false;
    bool sets_the_counter = true;

    //  ---- What happened
    std::vector<std::string> presses;
    std::vector<int> answers;
    int given = -1;
    int saved = 0;
    int asked_to_keep = 0;
    int times_config = 0;
    int others_opened = 0;
    bool list_up = false;
    bool menu_up = false;
    bool config_up = false;
    bool report_up = false;
    int cursor = 0;

    int count(const std::string& button) const{
        return (int)std::count(presses.begin(), presses.end(), button);
    }
    bool told(const std::string& text) const{
        return said.find(text) != std::string::npos;
    }
    bool walking(){
        return !list_up && !menu_up && !config_up && !report_up && word(FIELD + 0x3e0) == 0 && word(SCENES) == FIELD;
    }

    //  ---- Conversations: each step is a text, or a question

    using Steps = std::vector<std::function<void()>>;
    void conversation(Steps steps){
        m_steps = std::move(steps);
        m_step = 0;
        state(0x11);
        go_on();
    }
    std::function<void()> page(const std::string& line){
        return [=, this]{ show_text(line); m_page = true; };
    }
    std::function<void()> question(int how_many, std::function<void(int)> then = nullptr, std::function<void()> before = nullptr){
        return [=, this]{
            if (before){
                before();
            }
            show_list(how_many, then);
        };
    }
    void back_to(size_t step){ m_step = step; }

    //  As on Route 1: texts, the choice, a text, the question, and that about a nickname.
    void first_pokemon(Steps first = {}){
        for (uint32_t c = 0; c < 3; c++){
            string_at(TEXTS + 0x1000 + 0x200 * c, names_in_the_list ? NAMES[starters[c]] : "");
            word(LIST + 0x100 + 4 * c, TEXTS + 0x1000 + 0x200 * c);
        }
        Steps steps = std::move(first);
        steps.push_back(page("These are Pokemon."));
        const size_t choice = steps.size();
        steps.push_back(question(3, [this](int answer){ m_picked = starters[(size_t)answer]; }));
        steps.push_back(page("Oh."));
        steps.push_back(question(2, [this, choice](int answer){
            if (answer != 0){
                //  (With one text more.)
                back_to(choice - 1);
                return;
            }
            given = m_picked;
            at(now() + 300, [this]{
                const std::vector<uint8_t> all = scrambled((uint16_t)(722 + 3 * given));
                for (size_t c = 0; c < all.size(); c += 4){
                    word(PARTY + (uint32_t)c, all[c] | (uint32_t)all[c + 1] << 8 | (uint32_t)all[c + 2] << 16 | (uint32_t)all[c + 3] << 24);
                }
                if (sets_the_counter){
                    work(148, (uint32_t)given);
                }
            });
        }, [this]{
            show_text(std::string("So you want ") + (!names_in_the_question ? "it" : NAMES[same_name_always ? 0 : m_picked]) + "?");
        }));
        steps.push_back(page("Now you are a team."));
        steps.push_back(question(2));
        steps.push_back(page("Let us go."));
        conversation(std::move(steps));
    }

    //  ---- The menu

    void few_entries(){
        //  Only the options, and they stand in front.
        menu_table({11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 1u << 26 | 2);
    }
    void all_entries(){
        menu_table({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 10}, 0xfffu << 15 | 6);
    }
    void menu_table(const std::array<uint8_t, 12>& table, uint32_t bits){
        m_table = table;
        word(MENU, 0x64f510);
        for (uint32_t c = 0; c < 3; c++){
            word(MENU + 0x0c + 4 * c, table[4 * c] | (uint32_t)table[4 * c + 1] << 8 | (uint32_t)table[4 * c + 2] << 16 | (uint32_t)table[4 * c + 3] << 24);
        }
        word(MENU + 0x30, bits);
    }

private:
    static constexpr const char* NAMES[3] = {"Rowlet", "Litten", "Popplio"};

    //  What changes by itself: a clock, and something that blinks.
    void tick(){
        m_ticks++;
        word(LIST + 0x200, (uint32_t)m_ticks);
        word(LIST + 0x204, (uint32_t)(m_ticks / 2 % 2));
        at(now() + 50, [this]{ tick(); });
    }
    void string_at(uint32_t address, const std::string& line){
        word(address, 0x64b0bc);
        word(address + 4, address + 0x40);
        word(address + 8, 64 | (uint32_t)line.size() << 16);
        for (size_t c = 0; c < line.size(); c += 2){
            word(address + 0x40 + 2 * (uint32_t)c, (uint8_t)line[c] | (c + 1 < line.size() ? (uint32_t)(uint8_t)line[c + 1] << 16 : 0));
        }
    }
    void show_text(const std::string& line){
        word(TALK, 0x64787c);
        word(TALK + 0x6c, 1);
        word(TALK + 0x8c, TEXTS);
        string_at(TEXTS, line);
    }
    void go_on(){
        m_page = false;
        if (m_step >= m_steps.size()){
            m_steps.clear();
            word(TALK, 0x6486d4);
            word(TALK + 0x6c, 0);
            state(0);
            return;
        }
        m_steps[m_step++]();
    }
    void show_list(int how_many, std::function<void(int)> then){
        list_up = true;
        cursor = 0;
        m_count = how_many;
        m_then = std::move(then);
        word(LIST, 0x647b9c);
        word(LIST + 0x6c, 1);
        word(LIST + 0x354, (uint32_t)how_many);
        //  (A number that is right by chance.)
        word(LIST + 0x90, 2);
        word(LIST + 0x120, CURSOR);
        word(OWNER, FIELD_RO + 0xd5fa0);
        word(OWNER + 0x30, LIST);
        if (way != Way::HEAP){
            word(MANAGER, FIELD_RO + 0xd5fb0);
            word(MANAGER + 4, OWNER);
        }
        if (way == Way::SCENES){
            word(FIELD + 0x90, MANAGER);
        }
        if (way == Way::STACK){
            word(SCENES + 8, LIST);
        }
        show_cursor();
    }
    void show_cursor(){
        if (!cursor_hidden){
            word(cursor_elsewhere ? CURSOR + 0x14 : LIST + cursor_at, (uint32_t)cursor);
        }
    }
    void answer_list(int which){
        list_up = false;
        word(LIST, 0x6486d4);
        word(LIST + 0x6c, 0);
        word(SCENES + 8, 0);
        answers.push_back(which);
        if (m_then){
            m_then(which);
        }
        at(now() + 400, [this]{ go_on(); });
    }

    void happens(const std::string& button, int x, int y){
        if (list_up){
            if (button == "DOWN" || button == "UP"){
                const int to = cursor + (button == "DOWN" ? 1 : -1);
                cursor = stops_at_the_ends ? std::clamp(to, 0, m_count - 1) : (to + m_count) % m_count;
                show_cursor();
            }else if (button == "A"){
                answer_list(cursor);
            }else if (button == "B" && m_count == 2){
                answer_list(1);
            }
        }else if (report_up){
            if (m_report_state == 3 && button == "A"){
                write();
            }else if (m_report_state == 3 && button == "B"){
                close_report();
            }
        }else if (config_up){
            in_config(button);
        }else if (menu_up){
            in_menu(button, x, y);
        }else if (word(SCENES) != FIELD){
            if (button == "B"){
                open_menu();
            }
        }else if (!m_steps.empty()){
            if (m_page && (button == "A" || button == "B")){
                go_on();
            }
        }else if (button == "X" && menu_works){
            m_menu_page = 0;
            open_menu();
        }
    }

    void open_menu(){
        field(m_zone, m_x, m_z);
        menu_up = true;
        state(4);
        show_page();
    }
    void show_page(){
        const uint32_t old = word(MENU + 0x30) & ~1u;
        word(MENU + 0x30, old | (page_bit_is_right ? (uint32_t)m_menu_page : 1u - (uint32_t)m_menu_page));
    }
    void in_menu(const std::string& button, int x, int y){
        if (button == "B" || button == "X"){
            menu_up = false;
            state(0);
        }else if (button == "Y"){
            report_up = true;
            report_state(3);
            word(REPORT, FIELD_MENU + 0x180b4);
            word(SCENES + 8, REPORT);
        }else if (button.empty() && y < 24 && (word(MENU + 0x30) & 4) != 0){
            m_menu_page = x > 290 ? 1 : x < 30 ? 0 : m_menu_page;
            show_page();
        }else if (button.empty() && y >= 24){
            const size_t slot = (size_t)((x > 160 ? 1 : 0) + 2 * std::clamp((y - 18) / 60, 0, 2) + 6 * m_menu_page);
            const uint8_t id = m_table[slot];
            if ((word(MENU + 0x30) >> (15 + id) & 1) == 0){
                return;
            }
            menu_up = false;
            if (id == 11){
                open_config();
            }else{
                others_opened++;
                modules({{FIELD_RO, "Bag"}});
                word(CONFIG, FIELD_RO + 0x1234);
                word(SCENES, CONFIG);
                word(SCENES + 4, 0);
            }
        }
    }

    void open_config(){
        config_up = true;
        times_config++;
        m_row = 0;
        m_changed = word(OPTIONS + 4);
        m_keep = false;
        modules({{FIELD_RO, "Config"}});
        word(SCENES, CONFIG);
        word(SCENES + 4, 0);
        word(CONFIG, FIELD_RO + 0x62cc);
        word(CONFIG + 0x30, CONFIG_MANAGER);
        word(CONFIG_MANAGER + 0x08, CONFIG_FRAME);
        word(CONFIG_FRAME, config_shows_the_row ? FIELD_RO + 0x62fc : FIELD_RO + 0x6300);
        word(CONFIG_FRAME + 0x2c, 0);
    }
    void in_config(const std::string& button){
        static constexpr int SHIFT[5] = {0, 2, 3, 13, 15};
        static constexpr uint32_t MASK[5] = {3, 1, 1, 3, 1};
        if (m_keep){
            if (button == "A"){
                word(OPTIONS + 4, m_changed);
            }
            if (button == "A" || button == "B"){
                config_up = false;
                open_menu();
            }
            return;
        }
        if (button == "DOWN" || button == "UP"){
            m_row = (m_row + (button == "DOWN" ? 1 : 4)) % 5;
            word(CONFIG_FRAME + 0x2c, config_row_is_hidden ? 0 : (uint32_t)m_row);
        }else if (button == "LEFT" || button == "RIGHT"){
            const int value = (int)(m_changed >> SHIFT[m_row] & MASK[m_row]);
            const int next = std::clamp(value + (button == "RIGHT" ? 1 : -1), 0, m_row == 0 ? 2 : 1);
            m_changed = (m_changed & ~(MASK[m_row] << SHIFT[m_row])) | (uint32_t)next << SHIFT[m_row];
        }else if (button == "A" && config_closes){
            word(OPTIONS + 4, m_changed);
            config_up = false;
            open_menu();
        }else if (button == "B"){
            if (m_changed != word(OPTIONS + 4)){
                m_keep = true;
                asked_to_keep++;
            }else{
                config_up = false;
                open_menu();
            }
        }
    }

    void report_state(int value, int answer = 255){
        m_report_state = value;
        word(REPORT + 0xe8, (uint32_t)answer | (uint32_t)value << 8);
    }
    void close_report(){
        report_up = false;
        word(REPORT, 0x6486d4);
        word(SCENES + 8, 0);
    }
    void write(){
        report_state(4, 0);
        at(now() + 800, [this]{ report_state(5, 0); });
        at(now() + 3000, [this]{
            report_state(saving_fails ? 8 : 6, 0);
            saved += saving_fails ? 0 : 1;
        });
        at(now() + 4200, [this]{ report_state(10, 0); });
        at(now() + 4400, [this]{
            close_report();
            menu_up = false;
            state(0);
        });
    }

    int m_ticks = 0;
    Steps m_steps;
    size_t m_step = 0;
    bool m_page = false;
    int m_count = 0;
    std::function<void(int)> m_then;
    int m_picked = 0;
    std::array<uint8_t, 12> m_table{};
    int m_menu_page = 0;
    int m_row = 0;
    uint32_t m_changed = 0;
    bool m_keep = false;
    int m_report_state = 0;
};


struct Player{
    explicit Player(MenuGame& with)
        : game(with)
        , world(with)
        , menus(with, world)
    {}
    //  The player walks first, so that it knows what is usual.
    void begin(){
        (void)menus.question();
    }
    //  Goes on in a conversation as the program of the story does, until the player has a
    //  Pokemon, or no more.
    void talk(int starter, int most = 40){
        for (int c = 0; c < most && game.given < 0 && !game.walking(); c++){
            if (menus.starter_choice_is_up()){
                if (tries >= 3){
                    //  (Then the player has to do it.)
                    return;
                }
                chose = menus.choose_starter(starter);
                tries++;
                continue;
            }
            if (menus.question()){
                (void)menus.answer(0);
                continue;
            }
            press("B");
        }
    }
    void press(const char* button){
        UsumRng::Press what;
        what.buttons.emplace_back(button);
        game.press(what, 90);
        game.wait(500);
    }

    MenuGame& game;
    World world;
    FieldMenus menus;
    bool chose = false;
    int tries = 0;
};


class Test_Questions : public UnitTest{
public:
    Test_Questions()
        : UnitTest("AIPlaysAll::UsumStory - questions: it finds the cursor and chooses the answer")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto ask = [&](const std::string& name, const std::function<void(MenuGame&)>& how, std::vector<std::pair<int, int>> questions){
            MenuGame game;
            how(game);
            Player player(game);
            player.begin();
            MenuGame::Steps steps;
            for (const auto& [count, which] : questions){
                steps.push_back(game.question(count));
                steps.push_back(game.page("Yes."));
            }
            game.conversation(std::move(steps));
            std::vector<int> wanted;
            for (const auto& [count, which] : questions){
                std::optional<FieldMenus::Question> seen;
                for (int c = 0; c < 20 && !seen; c++){
                    seen = player.menus.question();
                    if (!seen){
                        game.wait(700);
                    }
                }
                check(seen.has_value(), name + ": it does not see the question");
                check(seen && (seen->answers == count || game.cursor_hidden), name + ": " + (seen ? std::to_string(seen->answers) : "no") + " answers, not " + std::to_string(count));
                check(seen && (seen->cursor == 0 || game.cursor_hidden), name + ": the cursor");
                check(player.menus.answer(which), name + ": the answer");
                check(!game.list_up, name + ": the question is still up");
                wanted.push_back(which);
                for (int c = 0; c < 4 && !game.list_up && !game.walking(); c++){
                    game.wait(500);
                    player.press("A");
                    game.wait(game.reaction_ms);
                }
            }
            check(game.answers == wanted, name + ": other answers");
            if (check.failures.find(name) != std::string::npos){
                check.failures += game.said;
            }
            return game.said;
        };
        const std::vector<std::pair<int, int>> both{{2, 1}, {3, 2}, {2, 0}, {3, 1}, {5, 3}};
        const std::string log = ask("below the scenes", [](MenuGame&){}, both);
        check(log.find("keeps the chosen answer at +35c") != std::string::npos, "the log does not say where the cursor is:\n" + log);
        check(log.find("that number can be at +354.") != std::string::npos, "the log does not say where the number of answers is:\n" + log);
        check(log.find("FieldRo") == std::string::npos || log.find("?+") == std::string::npos, "the names of the classes");
        ask("on the stack", [](MenuGame& game){ game.way = MenuGame::Way::STACK; }, both);
        ask("below the manager", [](MenuGame& game){ game.way = MenuGame::Way::MANAGER; }, both);
        ask("only in the heap", [](MenuGame& game){ game.way = MenuGame::Way::HEAP; }, both);
        ask("it cannot search", [](MenuGame& game){ game.searches = false; game.way = MenuGame::Way::STACK; }, both);
        const auto as_slow = [](MenuGame& game){
            game.read_ms = 95;
            game.search_mb_ms = 230;
        };
        ask("as slow as a real 2DS", as_slow, both);
        ask("as slow as a real 2DS, in the heap", [&](MenuGame& game){ as_slow(game); game.way = MenuGame::Way::HEAP; }, both);
        ask("stops at the ends", [](MenuGame& game){ game.stops_at_the_ends = true; }, both);
        ask("the cursor is in another object", [](MenuGame& game){ game.cursor_elsewhere = true; }, both);
        ask("another place", [](MenuGame& game){ game.cursor_at = 0xac; }, both);
        ask("a slow game", [](MenuGame& game){ game.reaction_ms = 650; }, both);
        for (int c = 1; c <= 9; c++){
            ask("press " + std::to_string(c) + " is lost", [&](MenuGame& game){ game.lost = {(size_t)c}; }, {{2, 1}, {3, 2}});
        }
        ask("it goes on while the D-pad is held", [](MenuGame& game){ game.again_ms = 66.7; game.stops_at_the_ends = true; }, {{2, 1}, {3, 1}, {2, 0}, {5, 3}});
        ask("every fourth press is lost", [](MenuGame& game){ game.lose_every = 4; }, {{3, 2}, {2, 1}});
        const std::string blind = ask("no cursor to see", [](MenuGame& game){ game.cursor_hidden = true; }, {{2, 1}, {3, 2}, {2, 0}});
        check(blind.find("counts from the first one to answer 2") != std::string::npos, "the log does not say that it counts:\n" + blind);
        //  What blinks goes along with the presses by chance, if the readings come in step with it.
        for (int c = 20; c <= 110; c += 5){
            const std::string text = "no cursor to see, a reading takes " + std::to_string(c) + " ms";
            const std::string log2 = ask(text, [&](MenuGame& game){ game.cursor_hidden = true; game.read_ms = c; }, {{2, 1}, {3, 2}});
            check(log2.find("keeps the chosen answer at +204") == std::string::npos, text + ": it takes what blinks for the cursor:\n" + log2);
        }
        return check.result();
    }
};


class Test_NoQuestion : public UnitTest{
public:
    Test_NoQuestion()
        : UnitTest("AIPlaysAll::UsumStory - questions: none is up, and it presses nothing")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        MenuGame game;
        Player player(game);
        check(!player.menus.question(), "a question while the player walks");
        check(!player.menus.starter_choice_is_up(), "a choice while the player walks");
        game.conversation({game.page("Hello."), game.question(2), game.page("Good.")});
        check(!player.menus.question(), "a question in a text");
        check(!player.menus.answer(0), "an answer to nothing");
        check(game.presses.empty(), "it pressed something");
        player.press("A");
        //  (A search of the whole memory is not done all the time.)
        game.wait(20000);
        game.presses.clear();
        const auto question = player.menus.question();
        check(question && question->answers == 2, "the question");
        check(game.count("A") == 0 && game.count("B") == 0, "it answered too early");
        check(!player.menus.answer(5), "an answer that is not there");
        check(game.list_up && game.answers.empty(), "it answered");
        //  The list is still in the memory, but not shown.
        check(player.menus.answer(1), "the answer");
        game.word(MenuGame::LIST, 0x647b9c);
        check(!player.menus.question(), "a list that is not shown");
        //  The menu of X is no question.
        MenuGame other;
        Player second(other);
        second.begin();
        second.press("X");
        other.word(MenuGame::LIST, 0x6487c0);
        other.word(MenuGame::LIST + 0x6c, 1);
        other.word(MadeUpWorld::SCENES + 8, MenuGame::LIST);
        check(other.menu_up && !second.menus.question(), "a question in the menu");
        if (!check.failures.empty()){
            check.failures += game.said;
        }
        return check.result();
    }
};


class Test_Starter : public UnitTest{
public:
    Test_Starter()
        : UnitTest("AIPlaysAll::UsumStory - the first Pokemon: always the one that is wanted")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto choose = [&](const std::string& name, const std::function<void(MenuGame&)>& how, int which, bool can = true, MenuGame::Steps first = {}){
            MenuGame game;
            game.field(3, 500, 500);
            how(game);
            Player player(game);
            player.begin();
            game.first_pokemon(std::move(first));
            player.talk(which);
            const std::string text = name + ", " + std::to_string(which);
            const size_t before = check.failures.size();
            check(game.given == (can ? which : -1), text + ": it took " + std::to_string(game.given));
            check(player.chose == can, text + ": what it says of itself");
            if (can){
                game.wait(1000);
                check(player.menus.starter_chosen() == which, text + ": what the memory says");
                //  The question about the nickname is for the program of the story.
                check(!player.menus.starter_choice_is_up(), text + ": the choice again");
                check(game.answers.back() == 0, text + ": the last answer");
            }
            if (check.failures.size() != before){
                check.failures += game.said;
            }
            return game.said;
        };
        const auto as_it_is = [](MenuGame&){};
        for (int which = 0; which < 3; which++){
            const std::string log = choose("as it is", as_it_is, which);
            check(log.find("The names of the answers cannot be read") != std::string::npos, "the log does not say how it knows the order:\n" + log);
            choose("names in the list", [](MenuGame& game){ game.names_in_the_list = true; game.starters = {2, 0, 1}; game.names_in_the_question = false; }, which);
            choose("another order", [](MenuGame& game){ game.starters = {2, 0, 1}; }, which);
            choose("another order 2", [](MenuGame& game){ game.starters = {1, 0, 2}; }, which);
            choose("no names", [](MenuGame& game){ game.names_in_the_question = false; }, which);
            choose("an old name", [](MenuGame& game){ game.same_name_always = true; }, which);
            choose("no counter", [](MenuGame& game){ game.sets_the_counter = false; }, which);
            choose("in the heap", [](MenuGame& game){ game.way = MenuGame::Way::HEAP; }, which);
            choose("on the stack", [](MenuGame& game){ game.way = MenuGame::Way::STACK; }, which);
            choose("slow", [](MenuGame& game){ game.reaction_ms = 600; }, which);
            choose("as slow as a real 2DS", [](MenuGame& game){ game.read_ms = 95; game.search_mb_ms = 230; }, which);
            choose("it cannot search", [](MenuGame& game){ game.searches = false; game.way = MenuGame::Way::STACK; }, which);
            choose("lost presses", [](MenuGame& game){ game.lose_every = 5; }, which);
            choose("the cursor in another object", [](MenuGame& game){ game.cursor_elsewhere = true; game.stops_at_the_ends = true; }, which);
            //  It sees no cursor: then only the name in the question decides.
            choose("no cursor", [](MenuGame& game){ game.cursor_hidden = true; }, which);
            choose("no cursor, another order", [](MenuGame& game){ game.cursor_hidden = true; game.starters = {1, 2, 0}; }, which);
            //  And without that it does not say Yes.
            choose("no cursor and no names", [](MenuGame& game){ game.cursor_hidden = true; game.names_in_the_question = false; }, which, false);
        }
        return check.result();
    }
};


class Test_StarterLate : public UnitTest{
public:
    Test_StarterLate()
        : UnitTest("AIPlaysAll::UsumStory - the first Pokemon: another question first, or one press too many")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        for (int which = 0; which < 3; which++){
            for (const bool names : {true, false}){
                //  A press came too early: one is chosen already, and the game asks about it.
                MenuGame game;
                game.field(3, 500, 500);
                game.names_in_the_question = names;
                Player player(game);
                player.begin();
                game.first_pokemon();
                player.press("A");
                player.press("A");
                player.press("A");
                game.wait(500);
                check(game.list_up && game.answers == std::vector<int>{0}, "the test itself");
                player.talk(which);
                check(game.given == which, std::string("after a press too many it took ") + std::to_string(game.given) + ", not " + std::to_string(which) + "\n" + game.said);
                check(player.chose, "it does not say that it chose");
            }
            //  Another question before it.
            MenuGame game;
            game.field(3, 500, 500);
            Player player(game);
            player.begin();
            game.first_pokemon({game.page("Hey."), game.question(2), game.page("Well."), game.page("Here.")});
            player.talk(which);
            check(game.given == which && player.chose, "after another question it took " + std::to_string(game.given) + "\n" + game.said);
        }
        //  Somewhere else a list of three is not that choice.
        MenuGame game;
        Player player(game);
        player.begin();
        game.conversation({game.question(3)});
        game.wait(500);
        check(!player.menus.starter_choice_is_up(), "a choice on Route 2");
        check(!player.menus.choose_starter(7), "a Pokemon that is not there");
        return check.result();
    }
};


class Test_Options : public UnitTest{
public:
    Test_Options()
        : UnitTest("AIPlaysAll::UsumStory - options: it changes only what is different")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto set = [&](const std::string& name, const std::function<void(MenuGame&)>& how, uint32_t from, const GameOptions& options, uint32_t to, bool can = true){
            MenuGame game;
            game.word(MenuGame::OPTIONS + 4, from);
            how(game);
            Player player(game);
            player.begin();
            const bool ok = player.menus.set_options(options);
            const uint32_t now = game.word(MenuGame::OPTIONS + 4);
            const size_t before = check.failures.size();
            check(ok == can, name + ": what it says of itself");
            check(now == to, name + ": the options are " + std::to_string(now & 0xffff) + ", not " + std::to_string(to & 0xffff));
            check(game.walking(), name + ": the menu is still open");
            if (check.failures.size() != before){
                check.failures += game.said;
            }
            return game.times_config;
        };
        const auto as_it_is = [](MenuGame&){};
        //  Fast, without films, switch: as the program sets them. 1 is how a new game has it.
        const GameOptions usual;
        check(set("new game", as_it_is, 0x12340001, usual, 0x12340006) == 1, "it went to the options more than once");
        check(set("nothing to do", as_it_is, 0x12340006, usual, 0x12340006) == 0, "it opened the options for nothing");
        set("party by itself stays", as_it_is, 0x8001, usual, 0x8006);
        set("everything", as_it_is, 0x0002, GameOptions{0, false, true, true}, 0x200c);
        set("everything back", as_it_is, 0x200c, GameOptions{2, true, false, false}, 0x0002);
        for (uint32_t from = 0; from < 3; from++){
            for (int to = 0; to < 3; to++){
                set("speed " + std::to_string(from) + " to " + std::to_string(to), as_it_is, from, GameOptions{to, true, false, false}, (uint32_t)to);
            }
        }
        set("no row to see", [](MenuGame& game){ game.config_shows_the_row = false; }, 0x0001, GameOptions{2, false, true, true}, 0x200e);
        set("the row does not show", [](MenuGame& game){ game.config_row_is_hidden = true; }, 0x200c, GameOptions{1, true, true, true}, 0x2009);
        set("all entries", [](MenuGame& game){ game.all_entries(); }, 0x0001, usual, 0x0006);
        set("the page is not what it seems", [](MenuGame& game){ game.all_entries(); game.page_bit_is_right = false; }, 0x0001, usual, 0x0006);
        set("slow", [](MenuGame& game){ game.reaction_ms = 320; }, 0x0001, GameOptions{2, false, true, true}, 0x200e);
        for (int c = 1; c <= 14; c++){
            set("press " + std::to_string(c) + " is lost", [&](MenuGame& game){ game.lost = {(size_t)c}; }, 0x0001, usual, 0x0006);
            set("press " + std::to_string(c) + " is lost, no row", [&](MenuGame& game){ game.lost = {(size_t)c}; game.config_shows_the_row = false; }, 0x0001, usual, 0x0006);
        }
        set("every sixth press is lost", [](MenuGame& game){ game.lose_every = 6; }, 0x0001, GameOptions{2, false, true, true}, 0x200e);
        set("no menu", [](MenuGame& game){ game.menu_works = false; }, 0x0001, usual, 0x0001, false);
        set("locked", [](MenuGame& game){ game.menu_table({11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 2); }, 0x0001, usual, 0x0001, false);

        //  The screen does not close with A: B, and then the question whether to keep it.
        {
            MenuGame game;
            game.config_closes = false;
            Player player(game);
            player.begin();
            check(!player.menus.set_options(usual), "it says that it set them");
            check(game.asked_to_keep == 1 && game.word(MenuGame::OPTIONS + 4) == 0x12340001, "the question at B");
            check(game.walking(), "it is still in the options");
            check(game.told("Not as it should be: text speed, battle effects."), "what it could not do:\n" + game.said);
        }
        //  What it reads, and what it cannot read.
        {
            MenuGame game;
            game.word(MenuGame::OPTIONS + 4, 0x200e);
            Player player(game);
            const std::optional<GameOptions> seen = player.menus.options();
            check(seen && seen->text_speed == 2 && !seen->battle_effects && seen->battle_style_set && seen->l_is_a, "the options that it reads");
            game.word(MenuGame::OPTIONS, 0x64f068);
            check(!player.menus.options() && !player.menus.set_options(usual) && game.presses.empty(), "options that cannot be read");
        }
        //  During a conversation the menu cannot be opened.
        {
            MenuGame game;
            Player player(game);
            game.conversation({game.question(2)});
            check(!player.menus.set_options(usual) && game.presses.empty(), "the options during a conversation");
        }
        return check.result();
    }
};


class Test_Saving : public UnitTest{
public:
    Test_Saving()
        : UnitTest("AIPlaysAll::UsumStory - saving: once, and it sees whether it went well")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto save = [&](const std::string& name, const std::function<void(MenuGame&)>& how, int saved){
            MenuGame game;
            how(game);
            Player player(game);
            player.begin();
            const size_t before = check.failures.size();
            check(player.menus.save() == (saved > 0), name + ": what it says of itself");
            check(game.saved == saved, name + ": saved " + std::to_string(game.saved) + " times");
            check(game.walking(), name + ": the menu is still open");
            if (check.failures.size() != before){
                check.failures += game.said;
            }
            return game.said;
        };
        const std::string log = save("as it is", [](MenuGame&){}, 1);
        check(log.find("Saving went through: 3 4 5 6") != std::string::npos, "the log does not say how it went:\n" + log);
        save("slow", [](MenuGame& game){ game.reaction_ms = 900; }, 1);
        for (int c = 1; c <= 4; c++){
            save("press " + std::to_string(c) + " is lost", [&](MenuGame& game){ game.lost = {(size_t)c}; }, 1);
        }
        save("the game cannot save", [](MenuGame& game){ game.saving_fails = true; }, 0);
        save("no menu", [](MenuGame& game){ game.menu_works = false; }, 0);
        return check.result();
    }
};


class Test_GameGone : public UnitTest{
public:
    Test_GameGone()
        : UnitTest("AIPlaysAll::UsumStory - questions and menus: a game that disappears")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto gone_in = [&](const std::string& name, double ms, const std::function<void(Player&)>& what){
            MenuGame game;
            game.field(3, 500, 500);
            Player player(game);
            player.begin();
            if (name == "the first Pokemon"){
                game.first_pokemon();
            }else if (name == "a question"){
                game.conversation({game.question(3)});
            }
            game.wait(300);
            game.at(game.now() + ms, [&]{ game.gone = true; });
            bool thrown = false;
            try{
                what(player);
            }catch (const World::Gone&){
                thrown = true;
            }
            check(thrown, name + ": after " + std::to_string((int)ms) + " ms it did not say that the game is gone\n" + game.said);
        };
        for (const double ms : {100.0, 700.0, 1500.0, 2600.0}){
            gone_in("a question", ms, [](Player& player){ (void)player.menus.question(); (void)player.menus.answer(2); (void)player.menus.question(); });
            gone_in("the first Pokemon", 4 * ms, [](Player& player){ player.talk(2); });
            gone_in("the options", ms, [](Player& player){ (void)player.menus.set_options(GameOptions()); });
            gone_in("saving", ms, [](Player& player){ (void)player.menus.save(); });
        }
        return check.result();
    }
};


}   //  namespace



void add_tests_FieldMenus(UnitTestDatabase& database){
    database.add<Test_Questions>();
    database.add<Test_NoQuestion>();
    database.add<Test_Starter>();
    database.add<Test_StarterLate>();
    database.add<Test_Options>();
    database.add<Test_Saving>();
    database.add<Test_GameGone>();
}


}
}
}
