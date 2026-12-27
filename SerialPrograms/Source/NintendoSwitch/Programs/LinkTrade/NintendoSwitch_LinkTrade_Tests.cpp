/*  Link Trade - Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The flow and the ways of the games are played against a made-up game with a
 *  made-up partner. The game keeps its own books: a press that would give away
 *  a Pokemon that was not chosen, or that goes to a screen the program does not
 *  know, fails the test. The menus of the made-up game follow what guides say
 *  about the real ones; no test has seen a real trade.
 *
 *  The readers are tried on the pictures of boxes and menus of the other
 *  programs: they must not find a trade in them.
 *
 */

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "NintendoSwitch/Inference/NintendoSwitch_NumberPadReader.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Programs/Trading/PokemonLZA_LinkTrade.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_GradientArrowDetector.h"
#include "VideoGames/PokemonSV/Programs/Trading/PokemonSV_LinkTrade.h"
#include "NintendoSwitch_LinkTradeFlow.h"
#include "NintendoSwitch_LinkTradeWords.h"
#include "NintendoSwitch_LinkTrade_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

using namespace std::chrono_literals;

namespace{

using Kind = LinkScreen::Kind;
using End = LinkTradeEnd;

const std::string CODE = "40718263";


struct Partner{
    //  After the search began. Never when it is longer than the test waits.
    Milliseconds comes = 5s;
    //  To offer a Pokemon, and to agree.
    Milliseconds answers = 3s;
    //  After this many trades. Counted with the offer that is open then.
    size_t leaves_after = 1000;
    //  Takes back its first offers.
    size_t takes_back = 0;
    //  Says no to the trade itself, this many times.
    size_t says_no = 0;
};

struct Rules{
    bool legends_za = false;
    Partner partner = {};
    //  The game asks this many times that a Pokemon should learn a move.
    size_t questions_after_trade = 0;
    //  A screen of the game that the program does not know comes in place of the
    //  first question about the trade.
    bool unknown_question = false;
    //  The game opens a menu for a Pokemon that the program does not read.
    bool unknown_menu = false;
    //  The connection breaks while a trade is agreed on.
    bool connection_lost = false;
    //  The first digits do not arrive, this many times.
    size_t lost_digits = 0;
    //  Digits of an earlier code are in the field.
    std::string old_code = {};
    //  The field cannot be read.
    bool code_unreadable = false;
    //  No box has its own name.
    bool boxes_renamed = false;
    //  The number of this box is read as another one.
    int misread_box = 0;
    int misread_as = 0;
    int open_box = 1;
    //  Box 1 comes after this one.
    int boxes = LINK_TRADE_BOXES;
    //  The game asks whether to see what the partner offers.
    bool asks_to_see = false;
    //  The partner offers first.
    bool offers_first = false;
    //  The game asks to save before each trade.
    bool asks_to_save = false;
    //  The game asks something else, with the cursor on Yes, before the first trade.
    bool asks_something = false;
    //  From A on a Pokemon to its menu. The boxes still show.
    Milliseconds menu_after = 0ms;
};


class MadeUpGame{
    enum class Where{
        OVERWORLD,
        MENU,
        PORTAL,             //  S/V: the Poke Portal. Z-A: Link Play, not readable.
        LINK_MENU,
        PAD,
        SEARCH,
        BOX,
        MENU_COMES,
        SLOT_MENU,
        OFFERED,            //  Waits for the offer of the partner.
        QUESTION,           //  "Trade it"
        AGREED,             //  Waits for the partner to agree.
        FILM,
        MESSAGE,
        LEARN_MOVE,
        ASKS_TO_SEE,
        ASKS_TO_SAVE,
        ASKS_SOMETHING,
        STUCK,              //  A screen that the program does not know.
    };

public:
    explicit MadeUpGame(Rules rules)
        : m_rules(std::move(rules))
        , m_field(m_rules.old_code)
        , m_box(m_rules.open_box)
    {
        for (size_t slot = 0; slot < m_filled.size(); slot++){
            m_filled[slot] = true;
        }
    }

    LinkTradeConsole console(){
        return {
            .look = [this]{ return look(); },
            .press = [this](Button button, Milliseconds hold, Milliseconds release){
                press(button);
                pass(hold + release);
            },
            .wait = [this](Milliseconds duration){ pass(duration); },
            .now = [this]{ return m_now; },
            .log = [this](const std::string& line){ m_log += line + "\n"; },
        };
    }

    void set_slot(int box, int row, int col, bool filled, bool shiny = false){
        m_filled[index(box, row, col)] = filled;
        m_shiny[index(box, row, col)] = shiny;
    }
    void empty_box(int box){
        for (int slot = 0; slot < 30; slot++){
            set_slot(box, slot / 6, slot % 6, false);
        }
    }
    //  What the program may give away.
    void allow(int first_box, int boxes){
        for (int c = 0; c < boxes; c++){
            m_allowed.emplace_back(first_box + c);
        }
    }

    const std::vector<std::string>& given() const{ return m_given; }
    size_t searches() const{ return m_searches; }
    //  The first press that must not have been. Empty when there was none.
    const std::string& mistake() const{ return m_mistake; }
    const std::string& log() const{ return m_log; }
    Milliseconds played() const{ return std::chrono::duration_cast<Milliseconds>(m_now - m_start); }


private:
    static size_t index(int box, int row, int col){
        return (size_t)((box - 1) * 30 + row * 6 + col);
    }
    std::string slot() const{
        return std::format("{}/{}/{}", m_box, m_row + 1, m_col + 1);
    }
    void go(Where where){
        m_where = where;
        m_since = m_now;
    }
    void wrong(const std::string& what){
        if (m_mistake.empty()){
            m_mistake = what;
        }
    }
    void leave(){
        m_left = true;
        go(Where::MESSAGE);
    }

    //  What the game and the partner do by themselves.
    void pass(Milliseconds duration){
        const WallClock end = m_now + duration;
        while (m_now < end){
            m_now = std::min(end, m_now + 50ms);
            step();
        }
    }
    void step(){
        const Milliseconds waited = std::chrono::duration_cast<Milliseconds>(m_now - m_since);
        switch (m_where){
        case Where::SEARCH:
            if (m_now - *m_first_search >= m_rules.partner.comes){
                if (m_searched_code != CODE){
                    wrong("a search with the code \"" + m_searched_code + "\"");
                }
                go(Where::BOX);
            }else if (m_rules.legends_za && waited >= 61s){
                go(Where::LINK_MENU);
            }
            return;
        case Where::BOX:
            if (m_rules.offers_first && !m_seen && waited >= 1s){
                m_seen = true;
                go(m_rules.asks_to_see ? Where::ASKS_TO_SEE : Where::QUESTION);
                return;
            }
            [[fallthrough]];
        case Where::SLOT_MENU:
            if (m_given.size() >= m_rules.partner.leaves_after){
                leave();
            }
            return;
        case Where::MENU_COMES:
            if (waited >= m_rules.menu_after){
                go(Where::SLOT_MENU);
            }
            return;
        case Where::OFFERED:
            if (waited < m_rules.partner.answers){
                return;
            }
            if (m_given.size() + 1 > m_rules.partner.leaves_after){
                leave();
            }else if (m_taken_back < m_rules.partner.takes_back){
                m_taken_back++;
                go(Where::MESSAGE);
            }else if (m_rules.asks_something){
                go(Where::ASKS_SOMETHING);
            }else if (m_rules.asks_to_see){
                go(Where::ASKS_TO_SEE);
            }else{
                go(m_rules.unknown_question ? Where::STUCK : Where::QUESTION);
            }
            return;
        case Where::AGREED:
            if (waited < m_rules.partner.answers){
                return;
            }
            if (m_rules.connection_lost){
                leave();
            }else if (m_said_no < m_rules.partner.says_no){
                m_said_no++;
                go(Where::MESSAGE);
            }else{
                m_given.emplace_back(slot());
                m_questions = m_rules.questions_after_trade;
                m_seen = false;
                m_offered = false;
                go(Where::FILM);
            }
            return;
        case Where::FILM:
            if (waited >= 25s){
                go(m_questions != 0 ? Where::LEARN_MOVE : Where::BOX);
            }
            return;
        default:
            return;
        }
    }

    LinkScreen box_screen() const{
        LinkScreen ret{.kind = Kind::BOX, .row = m_row, .col = m_col};
        //  The name of the Pokemon covers the title.
        if (m_row > 0 && !m_rules.boxes_renamed){
            ret.box = m_box == m_rules.misread_box ? m_rules.misread_as : m_box;
        }
        ret.filled = m_filled[index(m_box, m_row, m_col)];
        ret.shiny = ret.filled && m_shiny[index(m_box, m_row, m_col)];
        return ret;
    }

    LinkScreen look() const{
        const Milliseconds waited = std::chrono::duration_cast<Milliseconds>(m_now - m_since);
        //  A fade between two screens.
        if (waited < 200ms){
            return {};
        }
        switch (m_where){
        case Where::OVERWORLD:      return {.kind = Kind::OVERWORLD};
        case Where::MENU:           return {.kind = Kind::MAIN_MENU, .row = m_line, .col = m_side};
        case Where::PORTAL:
            if (m_rules.legends_za){
                return {};
            }
            return {.kind = Kind::PORTAL, .text = m_line == 2 ? "linktrade" : "something else"};
        case Where::LINK_MENU:      return {.kind = Kind::LINK_MENU, .text = "setlinkcode / beginsearching"};
        case Where::PAD:            return {.kind = Kind::CODE_PAD, .cursor = m_key, .text = m_rules.code_unreadable ? "" : m_field};
        case Where::SEARCH:
            return m_rules.legends_za ? LinkScreen{} : LinkScreen{.kind = Kind::LINK_MENU, .text = "setlinkcode / stopsearching"};
        case Where::BOX:
        case Where::MENU_COMES:     return box_screen();
        case Where::SLOT_MENU:
            return m_rules.unknown_menu ? LinkScreen{} : LinkScreen{.kind = Kind::TRADE_LINE};
        //  The boxes show while the game waits for the partner.
        case Where::OFFERED:        return box_screen();
        case Where::QUESTION:       return {.kind = Kind::TRADE_LINE};
        case Where::AGREED:         return box_screen();
        case Where::FILM:           return waited < 2s ? LinkScreen{.kind = Kind::BLACK} : LinkScreen{};
        case Where::MESSAGE:        return {.kind = Kind::LINE};
        case Where::LEARN_MOVE:     return {.kind = Kind::QUESTION_NO};
        case Where::ASKS_TO_SEE:
        case Where::ASKS_TO_SAVE:   return {.kind = Kind::QUESTION_FREE};
        case Where::ASKS_SOMETHING: return {.kind = Kind::QUESTION_YES};
        case Where::STUCK:          return {};
        }
        return {};
    }

    void press(Button button){
        if (std::chrono::duration_cast<Milliseconds>(m_now - m_since) < 200ms){
            return;     //  (the fade: the game does not listen)
        }
        switch (m_where){
        case Where::OVERWORLD:
            if (button == BUTTON_X){
                m_line = 0;
                m_side = 0;
                go(Where::MENU);
            }
            return;
        case Where::MENU:
            press_menu(button);
            return;
        case Where::PORTAL:
            press_portal(button);
            return;
        case Where::LINK_MENU:
            press_link_menu(button);
            return;
        case Where::PAD:
            press_pad(button);
            return;
        case Where::SEARCH:
            wrong("a press during the search");
            return;
        case Where::BOX:
            press_box(button);
            return;
        case Where::SLOT_MENU:
            if (m_rules.unknown_menu){
                wrong("a press on a menu that the program does not know");
            }
            if (button == BUTTON_A){
                offer();
            }else if (button == BUTTON_B){
                go(Where::BOX);
            }
            return;
        case Where::MENU_COMES:
            wrong("a press while the menu of the Pokemon opens");
            return;
        case Where::OFFERED:
        case Where::AGREED:
            if (button == BUTTON_A){
                wrong("A while the game waits for the partner");
            }
            return;
        case Where::QUESTION:
            if (button == BUTTON_A){
                if (!m_offered){
                    wrong("A on the line to trade without an offer");
                }
                go(m_rules.asks_to_save ? Where::ASKS_TO_SAVE : Where::AGREED);
            }else if (button == BUTTON_B){
                go(Where::BOX);
            }
            return;
        case Where::ASKS_TO_SEE:
            if (button == BUTTON_A){
                go(Where::QUESTION);
            }else if (button == BUTTON_B){
                go(Where::BOX);
            }
            return;
        case Where::ASKS_TO_SAVE:
            if (button == BUTTON_A){
                go(Where::AGREED);
            }else if (button == BUTTON_B){
                go(Where::BOX);
            }
            return;
        case Where::ASKS_SOMETHING:
            wrong("a press on a question that the program does not know");
            return;
        case Where::FILM:
            wrong("a press during the film");
            return;
        case Where::MESSAGE:
            if (button == BUTTON_B || button == BUTTON_A){
                go(m_left ? Where::OVERWORLD : Where::BOX);
            }
            return;
        case Where::LEARN_MOVE:
            if (button == BUTTON_A){
                wrong("A on a question of the game");
            }
            if (button == BUTTON_B){
                m_questions--;
                go(m_questions != 0 ? Where::LEARN_MOVE : Where::BOX);
            }
            return;
        case Where::STUCK:
            wrong("a press on a screen that the program does not know");
            return;
        }
    }

    void press_menu(Button button){
        const int lines = m_rules.legends_za ? 6 : 7;
        if (button == BUTTON_DOWN){
            m_line = (m_line + 1) % lines;
        }else if (button == BUTTON_UP){
            m_line = (m_line + lines - 1) % lines;
        }else if (button == BUTTON_RIGHT || button == BUTTON_LEFT){
            m_side = 1 - m_side;
        }else if (button == BUTTON_A){
            const bool right = m_rules.legends_za ? m_line == 5 : m_side == 1 && m_line == 3;
            if (right){
                m_line = 0;
                m_portal_col = 0;
                go(Where::PORTAL);
            }else{
                wrong("A on another line of the main menu");
            }
        }
    }
    void press_portal(Button button){
        if (m_rules.legends_za){
            if (button == BUTTON_RIGHT || button == BUTTON_LEFT){
                m_portal_col = (m_portal_col + (button == BUTTON_RIGHT ? 1 : 2)) % 3;
            }else if (button == BUTTON_A){
                if (m_portal_col != 2){
                    wrong("A on another option of Link Play");
                }
                m_faraway = false;
                go(Where::LINK_MENU);
            }else if (button == BUTTON_B){
                m_line = 5;
                go(Where::MENU);
            }
        }else if (button == BUTTON_DOWN){
            m_line = (m_line + 1) % 7;
        }else if (button == BUTTON_A){
            if (m_line != 2){
                wrong("A on another line of the Poke Portal");
            }
            go(Where::LINK_MENU);
        }
    }
    void press_link_menu(Button button){
        if (m_rules.legends_za){
            if (button == BUTTON_RIGHT || button == BUTTON_LEFT){
                m_faraway = !m_faraway;
            }else if (button == BUTTON_A){
                if (!m_faraway){
                    wrong("a search for players nearby");
                }
                m_key = '1';
                go(Where::PAD);
            }else if (button == BUTTON_B){
                m_portal_col = 0;
                go(Where::PORTAL);
            }
        }else if (button == BUTTON_PLUS){
            m_key = '1';
            go(Where::PAD);
        }else if (button == BUTTON_A){
            search();
        }
    }
    void press_pad(Button button){
        static const std::string KEYS = "123456789 0 ";
        const size_t key = KEYS.find(m_key);
        size_t next = key;
        switch (button){
        case BUTTON_UP:     next = key >= 3 ? key - 3 : key; break;
        case BUTTON_DOWN:   next = key < 9 ? key + 3 : key; break;
        case BUTTON_LEFT:   next = key % 3 != 0 ? key - 1 : key; break;
        case BUTTON_RIGHT:  next = key % 3 != 2 ? key + 1 : key; break;
        case BUTTON_A:
            if (m_rules.lost_digits != 0){
                m_rules.lost_digits--;
            }else if (m_field.size() < LINK_CODE_DIGITS){
                m_field += m_key;
            }
            break;
        case BUTTON_B:
            if (!m_field.empty()){
                m_field.pop_back();
            }
            break;
        case BUTTON_PLUS:
            if (m_field.size() == LINK_CODE_DIGITS){
                if (m_field != CODE){
                    wrong("+ on the wrong code " + m_field);
                }
                m_searched_code = m_field;
                if (m_rules.legends_za){
                    search();
                }else{
                    go(Where::LINK_MENU);
                }
            }
            break;
        default:
            break;
        }
        if (KEYS[next] != ' '){
            m_key = KEYS[next];
        }
    }
    void search(){
        m_searches++;
        if (!m_first_search){
            m_first_search = m_now;
        }
        go(Where::SEARCH);
    }

    void press_box(Button button){
        switch (button){
        case BUTTON_UP:     m_row = std::max(m_row - 1, 0); return;
        case BUTTON_DOWN:   m_row = std::min(m_row + 1, 4); return;
        case BUTTON_LEFT:   m_col = std::max(m_col - 1, 0); return;
        case BUTTON_RIGHT:  m_col = std::min(m_col + 1, 5); return;
        case BUTTON_R:      m_box = m_box % m_rules.boxes + 1; return;
        case BUTTON_L:      m_box = m_box == 1 ? m_rules.boxes : m_box - 1; return;
        case BUTTON_A:
            m_offered = false;
            if (m_filled[index(m_box, m_row, m_col)]){
                go(m_rules.menu_after == 0ms ? Where::SLOT_MENU : Where::MENU_COMES);
            }else{
                wrong("A on an empty slot " + slot());
            }
            return;
        case BUTTON_B:
            wrong("B on the boxes");
            return;
        default:
            return;
        }
    }
    void offer(){
        if (std::find(m_allowed.begin(), m_allowed.end(), m_box) == m_allowed.end()){
            wrong("an offer from a box that was not chosen: " + slot());
        }
        if (m_shiny[index(m_box, m_row, m_col)]){
            wrong("an offer of a shiny: " + slot());
        }
        if (std::find(m_given.begin(), m_given.end(), slot()) != m_given.end()){
            wrong("an offer of the Pokemon of the partner: " + slot());
        }
        m_offered = true;
        go(Where::OFFERED);
    }


private:
    Rules m_rules;
    const WallClock m_start = WallClock() + 1h;
    WallClock m_now = m_start;
    Where m_where = Where::OVERWORLD;
    WallClock m_since = WallClock();

    int m_line = 0;
    int m_side = 0;
    int m_portal_col = 0;
    bool m_faraway = false;
    char m_key = '1';
    std::string m_field;
    std::string m_searched_code;
    std::optional<WallClock> m_first_search;
    size_t m_searches = 0;

    int m_box;
    int m_row = 0;
    int m_col = 0;
    std::array<bool, LINK_TRADE_BOXES * 30> m_filled{};
    std::array<bool, LINK_TRADE_BOXES * 30> m_shiny{};
    std::vector<int> m_allowed;

    bool m_left = false;
    bool m_seen = false;
    bool m_offered = false;
    size_t m_taken_back = 0;
    size_t m_said_no = 0;
    size_t m_questions = 0;
    std::vector<std::string> m_given;

    std::string m_mistake;
    std::string m_log;
};


struct Story{
    std::string name;
    Rules rules = {};
    LinkTradePlan plan = {};
    std::function<void(MadeUpGame&)> setup = nullptr;

    End end = End::DONE;
    size_t trades = 0;
    size_t cancelled = 0;
    std::function<std::string(const MadeUpGame&, const LinkTradeCounts&)> check = nullptr;
};

std::vector<Story> stories(){
    const LinkTradePlan three{.max_trades = 3};
    std::vector<Story> ret;
    ret.push_back({
        .name = "three trades",
        .plan = three,
        .trades = 3,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.given() == std::vector<std::string>{"1/1/1", "1/1/2", "1/1/3"} ? "" : "other Pokemon were given";
        },
    });
    ret.push_back({
        .name = "a whole box and the next one, from another box",
        .rules = {.open_box = 7},
        .plan = {.first_box = 31, .boxes = 2},
        .trades = 60,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.given().front() == "31/1/1" && game.given()[30] == "32/1/1" && game.given().back() == "32/5/6"
                ? "" : "other Pokemon were given";
        },
    });
    ret.push_back({
        .name = "a game with 12 boxes, opened after the chosen one",
        .rules = {.open_box = 12, .boxes = 12},
        .plan = {.first_box = 3, .max_trades = 2},
        .trades = 2,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.given().front() == "3/1/1" ? "" : "other Pokemon were given";
        },
    });
    ret.push_back({
        .name = "the last box of a game with 12 boxes is open and chosen",
        .rules = {.open_box = 12, .boxes = 12},
        .plan = {.first_box = 12, .max_trades = 2},
        .trades = 2,
    });
    ret.push_back({
        .name = "a chosen box that the game does not have",
        .rules = {.open_box = 12, .boxes = 12},
        .plan = {.first_box = 12, .boxes = 2},
        .end = End::BOX_NOT_READ,
        .trades = 30,
    });
    ret.push_back({
        .name = "more boxes than there are after the first one",
        .rules = {.open_box = 32},
        .plan = {.first_box = 32, .boxes = 2},
        .trades = 30,
    });
    ret.push_back({
        .name = "the partner offers first, and the game asks to see it",
        .rules = {.asks_to_see = true, .offers_first = true},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "the partner offers first, and the game shows it at once",
        .rules = {.offers_first = true},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "the game asks to save before a trade",
        .rules = {.asks_to_save = true},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "another question before a trade",
        .rules = {.asks_something = true},
        .plan = three,
        .end = End::UNKNOWN_SCREEN,
    });
    ret.push_back({
        .name = "the partner never comes",
        .rules = {.partner = {.comes = 10h}},
        .plan = three,
        .end = End::NO_PARTNER,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.searches() >= 1 ? "" : "it did not search";
        },
    });
    ret.push_back({
        .name = "the partner is slow",
        .rules = {.partner = {.comes = 150s, .answers = 150s}},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "the partner does not answer",
        .rules = {.partner = {.answers = 10h}},
        .plan = three,
        .end = End::NO_ANSWER,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.played() < 6min ? "" : std::format("it waited {} ms", game.played().count());
        },
    });
    ret.push_back({
        .name = "the menu of a Pokemon opens slowly",
        .rules = {.menu_after = 3s},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "the partner leaves half way",
        .rules = {.partner = {.leaves_after = 2}},
        .plan = {.max_trades = 5},
        .end = End::PARTNER_LEFT,
        .trades = 2,
    });
    ret.push_back({
        .name = "the partner takes back two offers",
        .rules = {.partner = {.takes_back = 2}},
        .plan = three,
        .trades = 3,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.given().front() == "1/1/1" ? "" : "it did not offer the same Pokemon again";
        },
    });
    ret.push_back({
        .name = "the partner says no to the trade",
        .rules = {.partner = {.says_no = 1}},
        .plan = three,
        .trades = 3,
        .cancelled = 1,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.given().front() == "1/1/2" ? "" : "it offered a slot again that both agreed on";
        },
    });
    ret.push_back({
        .name = "the connection is lost during a trade",
        .rules = {.connection_lost = true},
        .plan = three,
        .end = End::PARTNER_LEFT,
    });
    ret.push_back({
        .name = "the boxes are empty",
        .plan = {.first_box = 3, .boxes = 2},
        .setup = [](MadeUpGame& game){
            game.empty_box(3);
            game.empty_box(4);
        },
        .check = [](const MadeUpGame&, const LinkTradeCounts& counts) -> std::string{
            return counts.empty == 60 ? "" : std::format("{} empty slots", counts.empty);
        },
    });
    ret.push_back({
        .name = "empty slots and shinies",
        .plan = three,
        .setup = [](MadeUpGame& game){
            game.set_slot(1, 0, 0, false);
            game.set_slot(1, 0, 1, true, true);
            game.set_slot(1, 0, 3, false);
        },
        .trades = 3,
        .check = [](const MadeUpGame& game, const LinkTradeCounts& counts) -> std::string{
            return game.given() == std::vector<std::string>{"1/1/3", "1/1/5", "1/1/6"} && counts.shinies == 1 && counts.empty == 2
                ? "" : "other Pokemon were given";
        },
    });
    ret.push_back({
        .name = "a question that the program does not know",
        .rules = {.unknown_question = true},
        .plan = three,
        .end = End::NO_ANSWER,
    });
    ret.push_back({
        .name = "a menu that the program does not know",
        .rules = {.unknown_menu = true},
        .plan = three,
        .end = End::UNKNOWN_SCREEN,
    });
    ret.push_back({
        .name = "questions about a move after each trade",
        .rules = {.questions_after_trade = 2},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "another code in the field, and digits that get lost",
        .rules = {.lost_digits = 3, .old_code = "11112222"},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "the right code is in the field already",
        .rules = {.old_code = CODE},
        .plan = three,
        .trades = 3,
    });
    ret.push_back({
        .name = "the code cannot be read",
        .rules = {.code_unreadable = true},
        .plan = three,
        .end = End::CODE_NOT_SET,
        .check = [](const MadeUpGame& game, const LinkTradeCounts&) -> std::string{
            return game.searches() == 0 ? "" : "it searched all the same";
        },
    });
    ret.push_back({
        .name = "boxes with another name",
        .rules = {.boxes_renamed = true},
        .plan = three,
        .end = End::BOX_NOT_READ,
    });
    //  Box 11 opens, and is read as Box 1.
    ret.push_back({
        .name = "the number of a box is misread",
        .rules = {.misread_box = 11, .misread_as = 1, .open_box = 11},
        .plan = three,
        .end = End::BOX_NOT_READ,
    });
    return ret;
}


//  Empty when the story went as it should.
std::string play(const Story& story, bool legends_za){
    Rules rules = story.rules;
    rules.legends_za = legends_za;
    MadeUpGame game(std::move(rules));
    game.allow(story.plan.first_box, story.plan.boxes);
    if (story.setup){
        story.setup(game);
    }
    const LinkTradeConsole console = game.console();
    LinkTradeCounts counts;
    LinkTradeResult result = connect_with_link_code(
        console,
        legends_za ? PokemonLZA::link_trade_way(true) : PokemonSV::link_trade_way(),
        CODE, story.plan.partner_wait
    );
    if (result.good()){
        result = trade_boxes(console, story.plan, counts, []{});
    }
    std::string problem;
    if (!game.mistake().empty()){
        problem = "a wrong press: " + game.mistake();
    }else if (result.end != story.end){
        problem = std::format("it ended with {} ({}), not with {}", (int)result.end, result.message, (int)story.end);
    }else if (result.message.empty()){
        problem = "it gave no message";
    }else if (counts.trades != story.trades || game.given().size() != story.trades){
        problem = std::format("{} trades counted and {} made, not {}", counts.trades, game.given().size(), story.trades);
    }else if (counts.cancelled != story.cancelled){
        problem = std::format("{} cancelled trades, not {}", counts.cancelled, story.cancelled);
    }else if (story.check){
        problem = story.check(game, counts);
    }
    return problem.empty() ? "" : problem + "\n" + game.log();
}

class Test_LinkTradeStory : public UnitTest{
public:
    Test_LinkTradeStory(Story story, bool legends_za)
        : UnitTest(std::format("NintendoSwitch::LinkTrade - {}: {}", legends_za ? "Legends: Z-A" : "Scarlet/Violet", story.name))
        , m_story(std::move(story))
        , m_legends_za(legends_za)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string problem = play(m_story, m_legends_za);
        if (!problem.empty()){
            return problem;
        }
        return true;
    }
private:
    Story m_story;
    bool m_legends_za;
};



//  Screens in any order, also ones that make no sense. The program may press
//  what it likes on those, except what gives a Pokemon away: A on the line to
//  trade only right after A on a slot that it may offer.
class Test_LinkTradeRandomScreens : public UnitTest{
public:
    Test_LinkTradeRandomScreens()
        : UnitTest("NintendoSwitch::LinkTrade - random screens never lead to a wrong trade")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        for (unsigned seed = 0; seed < 3000; seed++){
            scope.throw_if_cancelled();
            const std::string problem = play_random(seed);
            if (!problem.empty()){
                return std::format("seed {}: {}", seed, problem);
            }
        }
        return true;
    }

private:
    static std::string play_random(unsigned seed){
        std::mt19937 random(seed);
        const auto roll = [&](int sides){ return (int)(random() % (unsigned)sides); };
        const LinkTradePlan plan{.first_box = 1 + roll(3), .boxes = 1 + roll(2), .partner_wait = 60s};

        WallClock now = WallClock() + 1h;
        WallClock change = now;
        LinkScreen screen;
        //  The last box whose number the program saw, and whether it can have
        //  changed since.
        int shown_box = 0;
        bool opened = false;
        std::string problem;

        const auto next_screen = [&]{
            screen = {};
            change = now + Milliseconds(200 + roll(4000));
            static const Kind KINDS[] = {
                Kind::UNKNOWN, Kind::BLACK, Kind::OVERWORLD, Kind::MAIN_MENU, Kind::PORTAL, Kind::LINK_MENU, Kind::CODE_PAD,
                Kind::LINE, Kind::QUESTION_YES, Kind::QUESTION_NO, Kind::QUESTION_FREE,
                Kind::BOX, Kind::BOX, Kind::BOX, Kind::BOX, Kind::BOX, Kind::TRADE_LINE, Kind::TRADE_LINE, Kind::TRADE_LINE,
            };
            screen.kind = KINDS[roll((int)std::size(KINDS))];
            if (screen.kind == Kind::BOX){
                screen.row = roll(7) - 1;
                screen.col = roll(7) - 1;
                screen.box = roll(3) == 0 ? 0 : 1 + roll(4);
                screen.filled = roll(4) != 0;
                screen.shiny = roll(4) == 0;
            }
        };
        const auto pass = [&](Milliseconds duration){
            now += duration;
            if (now >= change){
                next_screen();
            }
        };
        const LinkTradeConsole console{
            .look = [&]{
                if (screen.kind == Kind::BOX && screen.box != 0){
                    shown_box = screen.box;
                }
                return screen;
            },
            .press = [&](Button button, Milliseconds hold, Milliseconds release){
                if (button == BUTTON_A && problem.empty()){
                    switch (screen.kind){
                    case Kind::BOX:{
                        const int place = shown_box - plan.first_box;
                        if (!screen.filled || screen.shiny || shown_box == 0 || place < 0 || place >= plan.boxes || screen.row < 0 || screen.row > 4 || screen.col < 0 || screen.col > 5){
                            problem = "A on " + to_string(screen);
                        }
                        opened = true;
                        break;
                    }
                    case Kind::TRADE_LINE:
                        if (!opened){
                            problem = "A on the line to trade of a Pokemon that it did not choose";
                        }
                        break;
                    case Kind::QUESTION_FREE:
                        break;
                    default:
                        problem = "A on " + to_string(screen);
                    }
                }
                if (button == BUTTON_R || button == BUTTON_L){
                    shown_box = 0;
                }
                if (button != BUTTON_A && button != BUTTON_B){
                    opened = false;
                }
                //  The slot can be the right one by the presses of the program.
                if (screen.kind == Kind::BOX && roll(2) == 0){
                    screen.row += button == BUTTON_DOWN ? 1 : button == BUTTON_UP ? -1 : 0;
                    screen.col += button == BUTTON_RIGHT ? 1 : button == BUTTON_LEFT ? -1 : 0;
                    if (screen.box != 0 && (button == BUTTON_R || button == BUTTON_L)){
                        screen.box = (screen.box + (button == BUTTON_R ? 0 : 2)) % 4 + 1;
                    }
                    if (button == BUTTON_A && roll(2) == 0){
                        screen = {.kind = Kind::TRADE_LINE};
                    }
                }
                pass(hold + release);
            },
            .wait = pass,
            .now = [&]{ return now; },
            .log = [](const std::string&){},
        };
        next_screen();
        LinkTradeCounts counts;
        trade_boxes(console, plan, counts, []{});
        return problem;
    }
};


class Test_LinkCodes : public UnitTest{
public:
    Test_LinkCodes()
        : UnitTest("NintendoSwitch::LinkTrade - codes and words")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (const char* code : {"00000000", "77777777", "12345678", "01234567", "98765432", "67890123", "12341234", "12121212"}){
            if (!is_common_link_code(code)){
                return std::format("{} counts as a good code", code);
            }
        }
        for (const char* code : {"40718263", "12345687", "11111112", "13579246"}){
            if (is_common_link_code(code)){
                return std::format("{} counts as a common code", code);
            }
        }
        for (const char* code : {"", "1234567", "123456789", "1234567a", "1234 567"}){
            if (is_link_code(code)){
                return std::format("\"{}\" counts as a code", code);
            }
        }
        for (size_t c = 0; c < 100; c++){
            const std::string code = random_link_code();
            if (!is_link_code(code) || is_common_link_code(code)){
                return "a random code is " + code;
            }
        }

        const std::pair<const char*, int> titles[] = {
            {"Box 1", 1}, {"Box 32", 32}, {"Box15", 15}, {"box 7 ", 7},
            {"Box 33", 0}, {"Box 0", 0}, {"Box 01", 0}, {"Box", 0}, {"", 0}, {"Boite 5", 0}, {"My Box 5", 0},
            {"Lv. 75) Box 26", 0}, {"Box 5a", 0}, {"5", 0}, {"Box 100", 0}, {"Trade 4", 0},
        };
        for (const auto& [title, number] : titles){
            if (box_number(title) != number){
                return std::format("\"{}\" reads as Box {}", title, box_number(title));
            }
        }

        for (const char* text : {"Trade it", "Offer up", "TRADE IT", " Trade it ", "rade it", ">Offer up"}){
            if (!is_trade_line(text)){
                return std::format("\"{}\" is not the line to trade", text);
            }
        }
        for (const char* text : {"", "Trade", "Don't trade it", "Check summary", "Stop trading", "Yes", "No", "Cancel", "Offer", "Quit", "Link Trade", "Do not trade it"}){
            if (is_trade_line(text)){
                return std::format("\"{}\" is the line to trade", text);
            }
        }

        const std::pair<std::vector<std::string>, bool> questions[] = {
            {{"doyouwanttoseewhatpokemontheother", "playerisofferingforthetrade", "yes", "no"}, true},
            {{"yourgamewillbesaved", "isthatok", "yes", "no"}, true},
            {{"doyouwanttostoptrading", "yes", "no"}, false},
            {{"doyouwanttosaveandstoptrading", "yes", "no"}, false},
            {{"doyouwanttotradethispokemon", "yes", "no"}, false},
            {{"theofferingisgone"}, false},
            {{}, false},
        };
        for (const auto& [lines, is_free] : questions){
            if (is_free_question(lines) != is_free){
                return std::format("\"{}\" is {}a question to say yes to", joined(lines), is_free ? "not " : "");
            }
        }
        for (const char* text : {"Yes", "es", " Yes "}){
            if (!is_yes(text)){
                return std::format("\"{}\" is not yes", text);
            }
        }
        for (const char* text : {"", "No", "Yes, stop trading", "Yesterday"}){
            if (is_yes(text)){
                return std::format("\"{}\" is yes", text);
            }
        }

        const std::pair<const char*, const char*> fields[] = {
            {"1234 5678", "12345678"}, {"0/8", ""}, {"8/8", ""}, {"1I|", "11"}, {"4O", "40"}, {"Enter an 8-digit code", ""}, {"", ""},
        };
        for (const auto& [line, digits] : fields){
            if (number_pad_digits(line) != digits){
                return std::format("\"{}\" reads as \"{}\"", line, number_pad_digits(line));
            }
        }
        return true;
    }
};



//  The number pad as rectangles: `cursor` is the key with the border, `digits`
//  whether the keys have something on them.
ImageRGB32 draw_number_pad(bool dark, char cursor, bool digits = true, size_t height = 1080){
    constexpr int KEY_X[] = {678, 960, 1241};
    constexpr int KEY_Y[] = {627, 723, 819, 915};
    ImageRGB32 image(height * 16 / 9, height);
    const uint32_t background = dark ? 0xff4b4b4b : 0xfff4f4f4;
    const uint32_t key_color = dark ? 0xff565654 : 0xffebebeb;
    const uint32_t ink = dark ? 0xfffafafa : 0xff2d2d2d;
    const auto fill = [&](int left, int top, int right, int bottom, uint32_t color){
        for (size_t y = (size_t)top * height / 1080; y < (size_t)bottom * height / 1080; y++){
            for (size_t x = (size_t)left * height / 1080; x < (size_t)right * height / 1080; x++){
                image.pixel(x, y) = color;
            }
        }
    };
    fill(0, 0, 1920, 480, 0xff203050);
    fill(0, 480, 1920, 1080, background);
    for (char digit = '0'; digit <= '9'; digit++){
        const int number = digit == '0' ? 10 : digit - '1';
        const int x = KEY_X[number % 3];
        const int y = KEY_Y[number / 3];
        if (digit == cursor){
            fill(x - 145, y - 52, x + 145, y + 52, dark ? 0xff28a5dc : 0xff20dcdc);
        }
        fill(x - 138, y - 45, x + 138, y + 45, digit == cursor ? (dark ? 0xff3b4346 : 0xffffffff) : key_color);
        if (digits){
            fill(x - 12, y - 22, x - 4, y + 22, ink);
            fill(x + 4, y - 22, x + 12, y + 22, ink);
        }
    }
    return image;
}

class Test_NumberPad : public UnitTest{
public:
    Test_NumberPad()
        : UnitTest("NintendoSwitch::LinkTrade - drawn number pads")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (bool dark : {false, true}){
            for (size_t height : {720, 1080, 2160}){
                for (char cursor : std::string("0123456789x")){
                    const std::optional<NumberPad> pad = read_number_pad(draw_number_pad(dark, cursor, true, height));
                    if (!pad){
                        return std::format("no pad: {}, {} lines, cursor on {}", dark ? "dark" : "light", height, cursor);
                    }
                    if (pad->cursor != (cursor == 'x' ? 0 : cursor)){
                        return std::format("the cursor is on {}, not {}: {}, {} lines", pad->cursor, cursor, dark ? "dark" : "light", height);
                    }
                }
            }
            if (read_number_pad(draw_number_pad(dark, '1', false))){
                return std::string("keys without digits are a number pad");
            }
        }
        for (uint32_t color : {0xff000000, 0xff4b4b4b, 0xfff4f4f4, 0xffffffff, 0xff20dcdc}){
            ImageRGB32 plain(1920, 1080);
            plain.fill(color);
            if (read_number_pad(plain)){
                return std::string("a screen with one color is a number pad");
            }
        }
        return true;
    }
};

//  A single digit of a real keyboard of the console, with the text cursor
//  behind it. The field of the number pad is the same one.
class Test_NumberPadText : public ImageUnitTest{
public:
    Test_NumberPadText(const std::string& image, std::string expected)
        : ImageUnitTest("NintendoSwitch::LinkTrade - text of " + image, {image})
        , m_expected(std::move(expected))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        if (read_number_pad(images[0])){
            return std::string("the keyboard with letters is a number pad");
        }
        const std::string text = read_number_pad_text(images[0]);
        if (text != m_expected){
            return std::format("read \"{}\"", text);
        }
        return true;
    }
private:
    std::string m_expected;
};


//  `box` 0: its title is not read, or it is no box.
class Test_LinkScreen : public ImageUnitTest{
public:
    Test_LinkScreen(const std::string& image, LinkScreen expected)
        : ImageUnitTest("NintendoSwitch::LinkTrade - screen " + image, {image})
        , m_expected(std::move(expected))
        , m_legends_za(image.starts_with("PokemonLZA/"))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        const LinkScreen screen = m_legends_za ? PokemonLZA::read_link_screen(images[0]) : PokemonSV::read_link_screen(images[0]);
        if (!is_same(screen, m_expected)){
            return std::format("read {}, not {}", to_string(screen), to_string(m_expected));
        }
        return true;
    }
private:
    LinkScreen m_expected;
    bool m_legends_za;
};

LinkScreen box_screen(int box, int row, int col, bool filled = true, bool shiny = false){
    return {.kind = Kind::BOX, .row = row, .col = col, .box = box, .filled = filled, .shiny = shiny};
}

void add_screens(UnitTestDatabase& database){
    const std::pair<const char*, LinkScreen> screens[] = {
        {"PokemonLZA/BoxCellInfoDetector/mac_box_magikarp_2_0_Regular_L032.jpg",        box_screen(9, 1, 0)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_igglybuff_2_3_Regular_H076.jpg",       box_screen(7, 1, 3)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_hippopotas_3_3_Alpha_L118.jpg",        box_screen(26, 2, 3)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_florges_5_5_Regular_L040.jpg",         box_screen(16, 4, 5)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_mareep_3_4_Shiny_L024.jpg",            box_screen(32, 2, 4, true, true)},
        {"PokemonLZA/BoxCellInfoDetector/k3lpoke/bright_box_gourgeist_4_2_ShinyAlpha_L205.jpg", box_screen(15, 3, 2, true, true)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_4_4_Empty_None.jpg",                   box_screen(24, 3, 4, false)},
        //  In the first row the title does not count. The party is above it.
        {"PokemonLZA/BoxCellInfoDetector/mac_box_tyrunt_1_0_Regular_L193.jpg",          box_screen(0, 0, 0)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_victreebel_1_3_Alpha_L076.jpg",        box_screen(0, 0, 3)},
        {"PokemonLZA/BoxCellInfoDetector/mac_box_dragonite_0_5_Regular_L147.jpg",       box_screen(16, -1, 5, false)},
        //  In French the box is not "Box".
        {"PokemonLZA/BoxCellInfoDetector/french_box_gyarados_2_1_Regular_L033.jpg",     box_screen(0, 1, 1)},
        {"PokemonLZA/MainMenuDetector/mac_main_menu_True.png",                          {.kind = Kind::MAIN_MENU, .row = 0}},
        {"PokemonLZA/SelectionArrowDetector/french_1_Fossil_True.png",                  {}},
        {"PokemonLZA/SelectionArrowDetector/french_7_Fossil_True.png",                  {}},

        {"PokemonSV/BoxPokemonInfoDetector/Dragapult_2_False_2.png",                    box_screen(29, 1, 2)},
        {"PokemonSV/BoxPokemonInfoDetector/Magnemite_False_3.png",                      box_screen(7, 4, 4)},
        {"PokemonSV/BoxPokemonInfoDetector/Deerling_True_1.png",                        box_screen(30, 2, 2, true, true)},
        {"PokemonSV/BoxPokemonInfoDetector/Salamence_False_2.png",                      box_screen(0, 0, 1)},
        {"PokemonSV/BoxPokemonInfoDetector/Tauros_False_1.png",                         box_screen(0, 0, 1)},
        {"PokemonSV/BoxPartyEggDetector/Dark_screen_5.png",                             box_screen(24, 0, -1, false)},
        {"PokemonSV/BoxPartyEggDetector/Ditto_Sprigatito_Egg_1.png",                    box_screen(0, 2, 0)},
        {"PokemonSV/DialogBoxDetector/French_True.png",                                 {.kind = Kind::LINE}},
        {"PokemonSV/OverworldDetector/ZeroGateDay_True.png",                            {.kind = Kind::OVERWORLD}},
    };
    for (const auto& [image, screen] : screens){
        database.add<Test_LinkScreen>(image, screen);
    }
}


//  The line that an arrow points at, on menus of the games that are not of a trade.
class Test_ArrowLine : public ImageUnitTest{
public:
    Test_ArrowLine(const std::string& image, std::string expected)
        : ImageUnitTest("NintendoSwitch::LinkTrade - arrow of " + image, {image})
        , m_expected(std::move(expected))
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        ImageFloatBox arrow;
        if (!PokemonSV::GradientArrowDetector(COLOR_RED, PokemonSV::GradientArrowType::RIGHT, {0, 0, 1, 1}).detect(arrow, images[0])){
            return std::string("no arrow");
        }
        const std::string line = read_words_after_arrow(images[0], arrow, 0.20);
        if (plain_words(line).find(m_expected) == std::string::npos){
            return std::format("read \"{}\"", line);
        }
        if (is_trade_line(line)){
            return std::string("it is the line to trade");
        }
        return true;
    }
private:
    std::string m_expected;
};

}


void add_tests_LinkTrade(UnitTestDatabase& database){
    for (const Story& story : stories()){
        database.add<Test_LinkTradeStory>(story, false);
        database.add<Test_LinkTradeStory>(story, true);
    }
    database.add<Test_LinkTradeRandomScreens>();
    database.add<Test_LinkCodes>();
    database.add<Test_NumberPad>();
    database.add<Test_NumberPadText>("NintendoSwitch/SystemKeyboardDetector/BDSP-FriendName-Typed.png", "1");
    database.add<Test_NumberPadText>("NintendoSwitch/SystemKeyboardDetector/PLZA-English-Empty.png", "");
    database.add<Test_NumberPadText>("NintendoSwitch/SystemKeyboardDetector/PLZA-English-Empty-Dark.png", "");
    database.add<Test_ArrowLine>("PokemonSV/MapFlyMenuDetector/AtSouthGate_True.png", "lyhere");
    database.add<Test_ArrowLine>("PokemonSV/MapFlyMenuDetector/SouthGate_False.png", "etasdestination");
    database.add<Test_ArrowLine>("PokemonSV/TeraSilhouetteReader/Scarlet_1star_applin.png", "hallengeasagroup");
    add_screens(database);
}



}
}
