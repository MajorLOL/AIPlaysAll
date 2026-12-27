/*  Link Trade: the way to a partner with a link code, and the trades of a box
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstdlib>
#include <format>
#include <optional>
#include <random>
#include <utility>
#include "NintendoSwitch_LinkTradeFlow.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

using namespace std::chrono_literals;

namespace{

using Kind = LinkScreen::Kind;

//  A screen counts once it has shown this long. A fade reads as another one for
//  a moment.
constexpr Milliseconds LOOK_EVERY = 250ms;
constexpr size_t LOOKS_TO_SETTLE = 3;

//  Longer before a Pokemon is offered: its shiny symbol can come later than
//  the rest.
constexpr size_t LOOKS_BEFORE_OFFER = 6;

//  Longest without a screen that the program knows, where the game does not
//  wait for the partner. Loading and saving take part of it.
constexpr Milliseconds UNKNOWN_LIMIT = 60s;

//  Longest for the way to the first search. The game may connect and save.
constexpr Milliseconds WAY_LIMIT = 5min;

//  A search that ends sooner did not start.
constexpr Milliseconds SHORTEST_SEARCH = 5s;

//  The film of a trade is longer than this, and the program knows none of it.
constexpr Milliseconds SHORTEST_FILM = 8s;

//  Longest for the film and everything the game says after it, on top of the
//  time for the partner.
constexpr Milliseconds FILM_LIMIT = 4min;

constexpr size_t MAX_TRIES = 6;         //  On one screen that does not change.
constexpr size_t MAX_LINES = 30;        //  That the game says in a row.
constexpr size_t MAX_WRONG_PAGES = 3;
constexpr size_t MAX_STUCK_PAGES = 5;
constexpr size_t MAX_AGREED = 6;        //  Presses on "Trade it" for one Pokemon.
constexpr size_t MAX_OFFERS = 3;        //  Of one Pokemon, when the partner takes back.


bool is_menu(Kind kind){
    switch (kind){
    case Kind::OVERWORLD:
    case Kind::MAIN_MENU:
    case Kind::PORTAL:
    case Kind::LINK_MENU:
        return true;
    default:
        return false;
    }
}

int seconds(Milliseconds duration){
    return (int)std::chrono::duration_cast<std::chrono::seconds>(duration).count();
}

std::string slot_name(int box, int row, int col){
    return std::format("Box {}, row {}, column {}", box, row + 1, col + 1);
}


class LinkTrader{
public:
    explicit LinkTrader(const LinkTradeConsole& console)
        : m_console(console)
    {}


    LinkTradeResult connect(const LinkTradeWay& way, const std::string& code, Milliseconds partner_wait){
        if (!is_link_code(code)){
            return {LinkTradeEnd::CODE_NOT_SET, std::format("The link code must have {} digits.", LINK_CODE_DIGITS)};
        }
        const WallClock start = m_console.now();
        WallClock known = start;
        std::optional<WallClock> first_search;
        std::optional<WallClock> search;
        bool code_set = false;
        bool after_search = false;
        size_t short_searches = 0;
        std::string menu_before;
        LinkScreen before;
        size_t tries = 0;

        while (true){
            const LinkScreen screen = settled(3s, LOOKS_TO_SETTLE);
            const WallClock now = m_console.now();
            if (screen.kind != Kind::UNKNOWN && screen.kind != Kind::BLACK){
                known = now;
            }

            if (first_search && (screen.kind == Kind::QUESTION_FREE || screen.kind == Kind::TRADE_LINE)){
                //  The partner is there and offers something already.
                press(BUTTON_B, 800ms);
                continue;
            }
            if (first_search && screen.kind == Kind::BOX){
                if (settled(4s, LOOKS_BEFORE_OFFER).kind == Kind::BOX){
                    tell("The partner is there: the boxes of the trade show.");
                    return {LinkTradeEnd::CONNECTED, "Connected."};
                }
                continue;
            }
            if (first_search && now - *first_search >= partner_wait){
                return {
                    LinkTradeEnd::NO_PARTNER,
                    std::format("Nobody came with this link code within {} seconds.", seconds(partner_wait))
                };
            }

            if (search){
                const Milliseconds searched = std::chrono::duration_cast<Milliseconds>(now - *search);
                if (!search_is_over(way, screen, searched, menu_before, short_searches)){
                    //  Such as a message that the connection was bad.
                    if (screen.kind == Kind::LINE && !way.to_code(m_console, screen, 0, false)){
                        return no_way_on(screen);
                    }
                    m_console.wait(1s);
                    continue;
                }
                short_searches = searched < 4 * SHORTEST_SEARCH ? short_searches + 1 : 0;
                if (short_searches >= MAX_TRIES){
                    return {LinkTradeEnd::NOT_POSSIBLE, "The search for the partner does not start."};
                }
                tell("The search ended without the partner. The program searches again.");
                search.reset();
                after_search = true;
            }
            if (screen.kind == Kind::OVERWORLD || screen.kind == Kind::MAIN_MENU){
                after_search = false;
            }

            if (screen.kind == Kind::BOX){
                return {
                    LinkTradeEnd::NOT_POSSIBLE,
                    "Boxes show before the search began. Start the program on the overworld, or turn off connecting with a code if the consoles are connected already."
                };
            }
            if (now - known >= UNKNOWN_LIMIT){
                return unknown_screen("on the way to the link code");
            }
            if (!first_search && now - start >= WAY_LIMIT){
                return {LinkTradeEnd::NOT_POSSIBLE, "The program did not get to the search for the partner within 5 minutes."};
            }

            tries = is_same(screen, before) ? tries + 1 : 0;
            before = screen;
            if (tries >= (screen.kind == Kind::LINE ? MAX_LINES : MAX_TRIES)){
                return {LinkTradeEnd::NOT_POSSIBLE, std::format("The game stays on this screen: {}.", to_string(screen))};
            }

            switch (screen.kind){
            case Kind::UNKNOWN:
            case Kind::BLACK:
                tries = 0;
                m_console.wait(LOOK_EVERY);
                continue;

            case Kind::CODE_PAD:
                switch (enter_code(code)){
                case CodeEntry::SET:
                    code_set = true;
                    tries = 0;
                    if (!way.start_search){
                        search = m_console.now();
                    }
                    break;
                case CodeEntry::PAD_AWAY:
                    code_set = false;
                    break;
                case CodeEntry::FAILED:
                    return {
                        LinkTradeEnd::CODE_NOT_SET,
                        "The program could not read the right link code in the field, so it did not search. Without the right code the game would look for a stranger."
                    };
                }
                break;

            case Kind::LINK_MENU:
                if (code_set && way.start_search){
                    menu_before = screen.text;
                    way.start_search(m_console);
                    search = m_console.now();
                    break;
                }
                [[fallthrough]];

            default:
                //  The game can forget the code with its menu.
                if (screen.kind != Kind::LINE){
                    code_set = false;
                }
                if (!way.to_code(m_console, screen, tries, after_search)){
                    return no_way_on(screen);
                }
                break;
            }
            if (search && !first_search){
                first_search = search;
                tell(std::format("The code is set. The program waits up to {} seconds for the partner.", seconds(partner_wait)));
            }
        }
    }


    LinkTradeResult go_to(int box, int row, int col){
        int known_box = 0;
        size_t not_read = 0;
        size_t wrong_pages = 0;
        size_t stuck_pages = 0;
        //  The box before a page was turned, and the one that comes after it.
        int page_before = 0;
        int page_next = 0;
        size_t lines = 0;
        size_t menus = 0;
        std::optional<WallClock> unknown;
        for (size_t steps = 0; steps < 300; steps++){
            const LinkScreen screen = settled(3s, LOOKS_TO_SETTLE);
            if (screen.kind != Kind::BOX){
                known_box = 0;
                page_before = 0;
                if (const std::optional<LinkTradeResult> ended = pass(screen, lines, menus, unknown)){
                    return *ended;
                }
                continue;
            }
            lines = 0;
            menus = 0;
            unknown.reset();

            if (screen.box != 0){
                //  A misread number must not make another box the chosen one: the
                //  numbers change by one with each page.
                if (page_before != 0 && screen.box == page_before){
                    if (++stuck_pages >= MAX_STUCK_PAGES){
                        return {LinkTradeEnd::NOT_POSSIBLE, std::format("The game does not go from Box {} to Box {}.", screen.box, page_next)};
                    }
                }else if (page_before != 0 && screen.box != page_next){
                    if (++wrong_pages >= MAX_WRONG_PAGES){
                        return box_not_read(std::format("Box {} came instead of Box {}", screen.box, page_next));
                    }
                    m_checked_page = false;
                }else if (page_before != 0){
                    stuck_pages = 0;
                    m_checked_page = true;
                }
                page_before = 0;
                known_box = screen.box;
                not_read = 0;
            }

            if (known_box == 0){
                //  In Z-A the name of a Pokemon in the first row covers the title.
                if (screen.row <= 0){
                    press(BUTTON_DOWN, 300ms);
                }else{
                    m_console.wait(500ms);
                }
                if (++not_read >= 6){
                    return box_not_read("its title is not \"Box\" with a number");
                }
                continue;
            }

            //  Never past the last box: a game can have fewer than 32 of them, and
            //  Box 1 comes after the last one.
            //  Without a page turned, the number was read only once: to the box
            //  next to it, and back here again.
            if (known_box != box || !m_checked_page){
                const bool up = known_box < box || (known_box == box && box == 1);
                page_before = known_box;
                page_next = known_box + (up ? 1 : -1);
                press(up ? BUTTON_R : BUTTON_L, 800ms);
                known_box = 0;
                continue;
            }

            if (screen.row == row && screen.col == col){
                return {LinkTradeEnd::DONE, ""};
            }
            if (screen.col != col){
                if (screen.box == 0){
                    //  Along a row the cursor could get into another box, so not
                    //  where the number does not show.
                    press(screen.row <= 0 ? BUTTON_DOWN : BUTTON_UP, 300ms);
                    continue;
                }
                if (screen.row < 0){
                    press(BUTTON_DOWN, 300ms);
                    continue;
                }
                if (screen.row >= LINK_TRADE_BOX_ROWS){
                    press(BUTTON_UP, 300ms);
                    continue;
                }
                press(screen.col < col ? BUTTON_RIGHT : BUTTON_LEFT, 300ms);
                known_box = 0;
                continue;
            }
            press(screen.row < row ? BUTTON_DOWN : BUTTON_UP, 300ms);
        }
        return {LinkTradeEnd::NOT_POSSIBLE, std::format("The cursor does not get to {}.", slot_name(box, row, col))};
    }


    LinkTradeResult trade(const LinkTradePlan& plan, LinkTradeCounts& counts, const std::function<void()>& on_change){
        m_partner_wait = plan.partner_wait;
        const int end_box = std::min(plan.first_box + plan.boxes, LINK_TRADE_BOXES + 1);
        for (int box = plan.first_box; box < end_box; box++){
            for (int row = 0; row < LINK_TRADE_BOX_ROWS; row++){
                for (int col = 0; col < LINK_TRADE_BOX_COLUMNS; col++){
                    if (plan.max_trades != 0 && counts.trades >= plan.max_trades){
                        return {LinkTradeEnd::DONE, std::format("The wanted number of trades is done: {}.", counts.trades)};
                    }
                    const std::optional<LinkTradeResult> ended = offer(plan, counts, box, row, col);
                    on_change();
                    if (ended){
                        return *ended;
                    }
                }
            }
        }
        if (counts.trades + counts.cancelled + counts.refused == 0){
            return {LinkTradeEnd::DONE, "The chosen boxes have no Pokemon to offer."};
        }
        return {LinkTradeEnd::DONE, std::format("The chosen boxes are done: {} trades.", counts.trades)};
    }


private:
    enum class CodeEntry{
        SET,
        PAD_AWAY,
        FAILED,
    };
    enum class Answer{
        TRADED,
        CANCELLED,      //  After both agreed. The slot is not offered again.
        TAKEN_BACK,     //  Before that: the slot has the same Pokemon.
        STOP,
    };


    void tell(const std::string& line){
        m_console.log("Link Trade: " + line);
    }
    void press(Button button, Milliseconds release){
        m_console.press(button, 120ms, release);
    }

    //  The first screen that stays for `looks`. Unknown when none does within
    //  `limit`.
    LinkScreen settled(Milliseconds limit, size_t looks){
        const WallClock start = m_console.now();
        LinkScreen last;
        size_t same = 0;
        while (true){
            const LinkScreen now = m_console.look();
            if (now.kind == Kind::BLACK){
                m_saw_black = true;
            }
            same = same != 0 && is_same(now, last) ? same + 1 : 1;
            last = now;
            const bool known = now.kind != Kind::UNKNOWN;
            if (known && same >= looks){
                if (!is_same(now, m_told)){
                    m_told = now;
                    tell(to_string(now));
                }
                return now;
            }
            if (m_console.now() - start >= limit + (known ? 2s : 0s)){
                return {};
            }
            //  Everything is looked at on an unknown screen, which takes longer.
            m_console.wait(known ? LOOK_EVERY : 2 * LOOK_EVERY);
        }
    }

    LinkTradeResult unknown_screen(const std::string& where) const{
        return {LinkTradeEnd::UNKNOWN_SCREEN, std::format("The game shows a screen {} that the program does not know, so it pressed nothing.", where)};
    }
    LinkTradeResult no_way_on(const LinkScreen& screen) const{
        return {LinkTradeEnd::NOT_POSSIBLE, std::format("There is no way on to the link code from this screen: {}.", to_string(screen))};
    }
    LinkTradeResult box_not_read(const std::string& reason) const{
        return {
            LinkTradeEnd::BOX_NOT_READ,
            std::format("The program could not be sure which box shows: {}. It finds a box by its own name, \"Box\" with its number. Give the boxes that name back, and set the game to English.", reason)
        };
    }

    static bool search_is_over(
        const LinkTradeWay& way, const LinkScreen& screen, Milliseconds searched,
        const std::string& menu_before, size_t short_searches
    ){
        //  The + did not arrive, or the game asks for the code again.
        if (screen.kind == Kind::CODE_PAD){
            return true;
        }
        if (searched < SHORTEST_SEARCH || (screen.kind == Kind::LINK_MENU && searched < way.search_lasts)){
            return false;
        }
        if (way.menus_while_searching){
            //  A menu with exactly the same text as before the press: it did
            //  not arrive. Any change can be the search.
            return screen.kind == Kind::LINK_MENU && screen.text == menu_before && short_searches < 2;
        }
        return is_menu(screen.kind);
    }


    CodeEntry enter_code(const std::string& code){
        constexpr size_t ROUNDS = 4;
        for (size_t round = 0; round < ROUNDS; round++){
            LinkScreen pad = settled(3s, LOOKS_TO_SETTLE);
            if (pad.kind != Kind::CODE_PAD){
                return CodeEntry::PAD_AWAY;
            }
            if (pad.text == code){
                tell("The code in the field is right.");
                press(BUTTON_PLUS, 1500ms);
                return CodeEntry::SET;
            }
            if (round + 1 == ROUNDS){
                break;
            }
            if (round != 0){
                tell("The field does not have the right code. The program types it again.");
            }
            const bool had_text = !pad.text.empty();
            for (size_t c = 0; c < LINK_CODE_DIGITS + 4 && !pad.text.empty(); c++){
                press(BUTTON_B, 200ms);
                pad = settled(3s, LOOKS_TO_SETTLE);
                if (pad.kind != Kind::CODE_PAD){
                    return CodeEntry::PAD_AWAY;
                }
            }
            if (!pad.text.empty()){
                break;
            }
            //  A single digit is so small that it can go unread.
            if (had_text || round != 0){
                press(BUTTON_B, 200ms);
                pad = settled(3s, LOOKS_TO_SETTLE);
                if (pad.kind != Kind::CODE_PAD){
                    return CodeEntry::PAD_AWAY;
                }
            }
            if (pad.cursor == 0){
                press(BUTTON_LEFT, 300ms);
                continue;
            }
            type(pad.cursor, code);
            m_console.wait(500ms);
        }
        return CodeEntry::FAILED;
    }

    //  The 0 is alone in its row, below the 8: to it and from it only through
    //  the 8.
    void type(char cursor, const std::string& code){
        const auto place = [](char digit){
            const int number = digit == '0' ? 10 : digit - '1';
            return std::pair<int, int>(number / 3, number % 3);
        };
        const auto move = [&](int distance, Button forward, Button back){
            for (int c = 0; c < std::abs(distance); c++){
                press(distance > 0 ? forward : back, 120ms);
            }
        };
        for (char digit : code){
            const auto [from_row, from_col] = place(cursor);
            const auto [to_row, to_col] = place(digit);
            if (cursor == '0'){
                move(to_row - from_row, BUTTON_DOWN, BUTTON_UP);
                move(to_col - from_col, BUTTON_RIGHT, BUTTON_LEFT);
            }else{
                move(to_col - from_col, BUTTON_RIGHT, BUTTON_LEFT);
                move(to_row - from_row, BUTTON_DOWN, BUTTON_UP);
            }
            press(BUTTON_A, 150ms);
            cursor = digit;
        }
    }


    //  A screen that shows where the boxes should. A result when that is the end.
    std::optional<LinkTradeResult> pass(
        const LinkScreen& screen, size_t& lines, size_t& menus, std::optional<WallClock>& unknown
    ){
        const WallClock now = m_console.now();
        if (is_menu(screen.kind) || screen.kind == Kind::CODE_PAD){
            if (++menus >= 3){
                return partner_left();
            }
            m_console.wait(500ms);
            return std::nullopt;
        }
        menus = 0;

        bool known = false;
        switch (screen.kind){
        case Kind::LINE:
            known = true;
            break;
        case Kind::QUESTION_YES:
        case Kind::QUESTION_NO:
            //  After a trade: a Pokemon can learn a move. B is No to it.
            known = m_traded_before;
            break;
        case Kind::QUESTION_FREE:
            //  The partner can offer first. What it is shows later too.
        case Kind::TRADE_LINE:
            //  Of a Pokemon that the program did not choose: B closes it.
            known = true;
            break;
        default:
            break;
        }
        if (known){
            unknown.reset();
            if (++lines >= MAX_LINES){
                return LinkTradeResult{LinkTradeEnd::NOT_POSSIBLE, "The game keeps saying something and does not go back to the boxes."};
            }
            press(BUTTON_B, 800ms);
            return std::nullopt;
        }
        if (!unknown){
            unknown = now;
        }else if (now - *unknown >= UNKNOWN_LIMIT){
            return unknown_screen("instead of the boxes");
        }
        return std::nullopt;
    }
    LinkTradeResult partner_left() const{
        return {LinkTradeEnd::PARTNER_LEFT, "The partner left, or the connection was lost: the game went back to its menus."};
    }


    std::optional<LinkTradeResult> offer(const LinkTradePlan& plan, LinkTradeCounts& counts, int box, int row, int col){
        size_t offers = 0;
        for (size_t tries = 0; tries < 4 * MAX_OFFERS; tries++){
            const LinkTradeResult there = go_to(box, row, col);
            if (!there.good()){
                return there;
            }
            const LinkScreen slot = settled(4s, LOOKS_BEFORE_OFFER);
            if (slot.kind != Kind::BOX || slot.row != row || slot.col != col || (slot.box != 0 && slot.box != box)){
                continue;
            }
            if (!slot.filled){
                counts.empty++;
                return std::nullopt;
            }
            if (slot.shiny && plan.skip_shinies){
                tell(slot_name(box, row, col) + " is shiny: not offered.");
                counts.shinies++;
                return std::nullopt;
            }

            tell(slot_name(box, row, col) + ": the program offers this Pokemon.");
            bool refused = false;
            std::optional<LinkTradeResult> ended;
            if (!open_menu(slot, refused, ended)){
                if (ended){
                    return ended;
                }
                if (refused){
                    tell(slot_name(box, row, col) + ": the game does not offer this one.");
                    counts.refused++;
                    return std::nullopt;
                }
                continue;
            }
            switch (wait_for_trade(ended)){
            case Answer::TRADED:
                m_traded_before = true;
                counts.trades++;
                return std::nullopt;
            case Answer::CANCELLED:
                tell("The trade was cancelled. The program goes on with the next Pokemon.");
                counts.cancelled++;
                return std::nullopt;
            case Answer::TAKEN_BACK:
                if (++offers >= MAX_OFFERS){
                    tell("The partner did not take this one. The program goes on with the next Pokemon.");
                    counts.cancelled++;
                    return std::nullopt;
                }
                continue;
            case Answer::STOP:
                if (m_film_shown){
                    counts.trades++;
                }
                return ended;
            }
        }
        return LinkTradeResult{LinkTradeEnd::NOT_POSSIBLE, std::format("The program could not offer {}.", slot_name(box, row, col))};
    }

    //  A on the slot, until its menu is on the line that offers it. Only once: a
    //  second A could be for a menu that the program does not see, and offer or
    //  trade the Pokemon there.
    bool open_menu(const LinkScreen& slot, bool& refused, std::optional<LinkTradeResult>& ended){
        press(BUTTON_A, 600ms);
        size_t boxes = 0;
        size_t lines = 0;
        size_t menus = 0;
        std::optional<WallClock> unknown;
        while (true){
            const LinkScreen screen = settled(3s, LOOKS_TO_SETTLE);
            if (screen.kind == Kind::TRADE_LINE){
                m_no_menu = 0;
                return true;
            }
            if (screen.kind == Kind::BOX){
                if (refused){
                    m_no_menu = 0;
                    return false;
                }
                if (screen.row != slot.row || screen.col != slot.col){
                    return false;
                }
                if (++boxes < 6){
                    m_console.wait(LOOK_EVERY);
                    continue;
                }
                if (++m_no_menu >= 2){
                    ended = {LinkTradeEnd::NOT_POSSIBLE, "The game opens no menu to offer a Pokemon that the program knows. The game must be in English."};
                }
                refused = true;
                return false;
            }
            refused |= screen.kind == Kind::LINE;
            ended = pass(screen, lines, menus, unknown);
            if (ended){
                return false;
            }
        }
    }

    //  With the menu on the line that offers the Pokemon: until the boxes are
    //  back.
    Answer wait_for_trade(std::optional<LinkTradeResult>& ended){
        size_t agreed = 0;
        size_t lines = 0;
        size_t menus = 0;
        bool said = false;
        bool away = false;
        bool asked = false;
        std::optional<WallClock> unknown;
        WallClock since = m_console.now();
        m_saw_black = false;
        m_film_shown = false;

        const auto agree = [&]{
            press(BUTTON_A, 800ms);
            agreed++;
            said = false;
            away = false;
            m_saw_black = false;
            since = m_console.now();
        };
        agree();

        while (true){
            const LinkScreen screen = settled(2s, LOOKS_TO_SETTLE);
            const WallClock now = m_console.now();
            if (screen.kind == Kind::UNKNOWN){
                if (!unknown){
                    unknown = now;
                }
                away |= now - *unknown >= SHORTEST_FILM;
            }else if (screen.kind != Kind::BLACK){
                unknown.reset();
            }
            //  There is no film before the second line to trade.
            m_film_shown = agreed >= 2 && (m_saw_black || away);
            asked = false;
            if (!is_menu(screen.kind) && screen.kind != Kind::CODE_PAD){
                menus = 0;
            }

            switch (screen.kind){
            case Kind::TRADE_LINE:
                //  Of the next trade: the partner is faster than the boxes.
                if (m_film_shown){
                    return Answer::TRADED;
                }
                if (agreed >= MAX_AGREED){
                    ended = {LinkTradeEnd::NOT_POSSIBLE, "The game keeps asking for the trade."};
                    return Answer::STOP;
                }
                agree();
                continue;

            case Kind::QUESTION_FREE:
                if (m_film_shown){
                    return Answer::TRADED;
                }
                if (++lines >= MAX_LINES){
                    ended = {LinkTradeEnd::NOT_POSSIBLE, "The game keeps asking the same thing."};
                    return Answer::STOP;
                }
                press(BUTTON_A, 800ms);
                continue;

            case Kind::QUESTION_YES:
            case Kind::QUESTION_NO:
                //  Whether a Pokemon should learn a move, after the film. Before
                //  it the program knows no other question.
                if (!m_film_shown){
                    asked = true;
                    break;
                }
                [[fallthrough]];
            case Kind::LINE:
                said = true;
                if (++lines >= MAX_LINES){
                    ended = {LinkTradeEnd::NOT_POSSIBLE, "The game keeps saying something and does not go back to the boxes."};
                    return Answer::STOP;
                }
                press(BUTTON_B, 800ms);
                continue;

            case Kind::BOX:
                if (m_film_shown){
                    return Answer::TRADED;
                }
                if (agreed >= 2 && said){
                    return Answer::CANCELLED;
                }
                if (agreed == 1 && (said || away)){
                    return Answer::TAKEN_BACK;
                }
                break;

            case Kind::OVERWORLD:
            case Kind::MAIN_MENU:
            case Kind::PORTAL:
            case Kind::LINK_MENU:
            case Kind::CODE_PAD:
                if (++menus >= 3){
                    ended = partner_left();
                    return Answer::STOP;
                }
                break;

            case Kind::UNKNOWN:
            case Kind::BLACK:
                break;
            }

            if (now - since >= m_partner_wait + (agreed >= 2 ? FILM_LIMIT : 0ms)){
                if (m_film_shown){
                    ended = unknown_screen("after the trade");
                }else if (asked){
                    ended = {LinkTradeEnd::UNKNOWN_SCREEN, "The game asks something that the program does not know, so it pressed nothing."};
                }else{
                    ended = {
                        LinkTradeEnd::NO_ANSWER,
                        std::format("The partner did not answer the offer within {} seconds.", seconds(std::chrono::duration_cast<Milliseconds>(now - since)))
                    };
                }
                return Answer::STOP;
            }
            m_console.wait(LOOK_EVERY);
        }
    }


private:
    const LinkTradeConsole& m_console;
    LinkScreen m_told;
    Milliseconds m_partner_wait = 3min;
    bool m_saw_black = false;
    //  Of the last offer: the game showed its film, so the trade was made.
    bool m_film_shown = false;
    bool m_traded_before = false;
    //  Pokemon in a row for which A opened no menu.
    size_t m_no_menu = 0;
    //  Whether the number of the box was seen to change with a page.
    bool m_checked_page = false;
};

}


bool is_same(const LinkScreen& a, const LinkScreen& b){
    return a.kind == b.kind
        && a.row == b.row
        && a.col == b.col
        && a.box == b.box
        && a.filled == b.filled
        && a.shiny == b.shiny
        && a.cursor == b.cursor
        //  Of a whole menu one letter can read another way in each look.
        && (a.text == b.text || (a.kind != Kind::CODE_PAD && a.kind != Kind::PORTAL));
}

std::string to_string(const LinkScreen& screen){
    switch (screen.kind){
    case Kind::UNKNOWN:         return "a screen that the program does not know";
    case Kind::BLACK:           return "a black screen";
    case Kind::OVERWORLD:       return "the overworld";
    case Kind::MAIN_MENU:       return std::format("the main menu, on line {}", screen.row + 1);
    case Kind::PORTAL:          return screen.text.empty() ? "the menu for playing together" : std::format("the menu for playing together, on \"{}\"", screen.text);
    case Kind::LINK_MENU:       return "the menu of the Link Trade";
    //  Not the code: logs go into reports.
    case Kind::CODE_PAD:        return std::format("the number pad, with {} digits in its field", screen.text.size());
    case Kind::LINE:            return "a message of the game";
    case Kind::QUESTION_YES:    return "a question of the game, on Yes";
    case Kind::QUESTION_NO:     return "a question of the game";
    case Kind::QUESTION_FREE:   return "a question of the game about the offer of the partner or saving, on Yes";
    case Kind::BOX:
        return std::format(
            "{}, row {}, column {}{}{}",
            screen.box == 0 ? "a box" : std::format("Box {}", screen.box),
            screen.row + 1, screen.col + 1,
            screen.filled ? "" : ", empty", screen.shiny ? ", shiny" : ""
        );
    case Kind::TRADE_LINE:      return "the line to trade the Pokemon";
    }
    return "";
}


bool is_link_code(const std::string& code){
    return code.size() == LINK_CODE_DIGITS
        && std::all_of(code.begin(), code.end(), [](char ch){ return ch >= '0' && ch <= '9'; });
}

bool is_common_link_code(const std::string& code){
    if (code.size() < 2){
        return true;
    }
    //  Every digit the same, or each one more (or less) than the one before.
    for (int step : {0, 1, 9}){
        bool common = true;
        for (size_t c = 1; c < code.size(); c++){
            common &= (code[c] - code[c - 1] + 10) % 10 == step;
        }
        if (common){
            return true;
        }
    }
    //  A half twice, such as 12341234 or 12121212.
    return code.substr(0, code.size() / 2) == code.substr(code.size() / 2);
}

std::string random_link_code(){
    std::random_device random;
    std::uniform_int_distribution<int> digit(0, 9);
    while (true){
        std::string ret;
        for (size_t c = 0; c < LINK_CODE_DIGITS; c++){
            ret += (char)('0' + digit(random));
        }
        if (!is_common_link_code(ret)){
            return ret;
        }
    }
}


LinkTradeResult connect_with_link_code(
    const LinkTradeConsole& console, const LinkTradeWay& way,
    const std::string& code, Milliseconds partner_wait
){
    return LinkTrader(console).connect(way, code, partner_wait);
}

LinkTradeResult go_to_trade_slot(const LinkTradeConsole& console, int box, int row, int col){
    return LinkTrader(console).go_to(box, row, col);
}

LinkTradeResult trade_boxes(
    const LinkTradeConsole& console, const LinkTradePlan& plan,
    LinkTradeCounts& counts, const std::function<void()>& on_change
){
    return LinkTrader(console).trade(plan, counts, on_change);
}



}
}
