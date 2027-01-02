/*  PokemonLZA - Claim a Mystery Gift
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <format>
#include <utility>
#include <vector>
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_MysteryGiftScreens.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_TutorialCardDetector.h"
#include "PokemonLZA_GiftClaim.h"
#include "PokemonLZA_GiftCodeTyping.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;

namespace{

using Kind = GiftScreen::Kind;
using Text = GiftScreen::Text;

//  A screen counts once it has shown this long: a fade reads as another one
//  for a moment, and A on the gift list claims the gift that is selected.
constexpr Milliseconds LOOK_EVERY = 200ms;
constexpr size_t LOOKS_TO_SETTLE = 6;

//  Longest for a screen that the program knows and that began to show late.
constexpr Milliseconds SETTLE_LIMIT = 2s;

//  Longest without a screen that the program knows.
constexpr Milliseconds UNKNOWN_LIMIT = 60s;


class GiftClaimer{
public:
    //  An empty code: the gift of the list that the console finds.
    GiftClaimer(const GiftConsole& console, std::string code)
        : m_console(console)
        , m_code(std::move(code))
    {}

    GiftClaim run(){
        GiftClaim claim;
        claim.outcome = go();
        claim.frame = m_frame;
        claim.in_main_menu = leave();
        if (claim.outcome == GiftOutcome::FAILED && m_late_card){
            m_console.log("Mystery Gift: received after all.");
            claim.outcome = GiftOutcome::RECEIVED;
            m_problem.clear();
        }
        claim.problem = std::move(m_problem);
        return claim;
    }

private:
    GiftOutcome fail(std::string problem){
        m_console.log(std::format("Mystery Gift: {}", problem));
        m_problem = std::move(problem);
        return GiftOutcome::FAILED;
    }

    void press(Button button, Milliseconds release){
        m_console.press(button, 100ms, release);
        m_spent += 100ms + release;
    }
    void wait(Milliseconds duration){
        m_console.wait(duration);
        m_spent += duration;
    }

    //  The first screen that stays. Unknown when none does within `limit`.
    GiftScreen settled(Milliseconds limit){
        GiftScreen last;
        size_t looks = 0;
        for (Milliseconds waited = 0ms;; waited += LOOK_EVERY){
            m_frame = m_console.frame();
            const GiftScreen now = m_frame ? read_gift_screen(*m_frame.frame) : GiftScreen{};
            looks = now == last ? looks + 1 : 1;
            last = now;
            if (now.kind != Kind::UNKNOWN && looks >= LOOKS_TO_SETTLE){
                if (now != m_told){
                    m_told = now;
                    m_console.log(std::format("Mystery Gift: {}.", to_string(now)));
                }
                return now;
            }
            if (waited >= limit + (now.kind == Kind::UNKNOWN ? 0ms : SETTLE_LIMIT)){
                return {};
            }
            wait(LOOK_EVERY);
        }
    }

    GiftOutcome go(){
        using Step = std::optional<GiftOutcome> (GiftClaimer::*)();
        const std::vector<Step> steps = m_code.empty()
            ? std::vector<Step>{&GiftClaimer::open_gift_menu, &GiftClaimer::connect, &GiftClaimer::choose}
            : std::vector<Step>{&GiftClaimer::open_gift_menu, &GiftClaimer::open_keyboard, &GiftClaimer::enter_code};
        for (const Step step : steps){
            if (const std::optional<GiftOutcome> ended = (this->*step)()){
                return *ended;
            }
        }
        return claim();
    }

    //  Link Play is the last row, and Down goes from the last row to the first.
    std::optional<GiftOutcome> go_to_link_play(){
        for (size_t tries = 0; tries < 4; tries++){
            const GiftScreen screen = settled(5s);
            if (screen.kind != Kind::MAIN_MENU){
                return fail("the main menu does not show");
            }
            if (screen.row == LINK_PLAY_ROW){
                return std::nullopt;
            }
            for (size_t row = screen.row; row < LINK_PLAY_ROW; row++){
                press(BUTTON_DOWN, 300ms);
            }
        }
        m_console.log("Mystery Gift: the main menu has no Link Play.");
        return GiftOutcome::NOT_UNLOCKED;
    }

    //  After A on Link Play: whether the main menu went away.
    bool main_menu_closes(){
        for (Milliseconds waited = 0ms; waited < 4s; waited += LOOK_EVERY){
            m_frame = m_console.frame();
            if (m_frame && read_gift_screen(*m_frame.frame).kind != Kind::MAIN_MENU){
                return true;
            }
            wait(LOOK_EVERY);
        }
        m_console.log("Mystery Gift: Link Play did not open.");
        return false;
    }

    //  The options of Link Play are pressed without a look: Mystery Gift is
    //  two to the right and one down.
    std::optional<GiftOutcome> open_gift_menu(){
        constexpr size_t TRIES = 3;
        for (size_t tries = 1; tries <= TRIES; tries++){
            if (const std::optional<GiftOutcome> ended = go_to_link_play()){
                return ended;
            }
            //  Longer after a miss: the menu may open more slowly than that.
            const Milliseconds pause = 2000ms * (int)tries;
            press(BUTTON_A, pause);
            if (!main_menu_closes()){
                continue;
            }
            pass_tutorial_card();
            press(BUTTON_RIGHT, 300ms);
            press(BUTTON_RIGHT, 300ms);
            press(BUTTON_DOWN, 300ms);
            press(BUTTON_A, pause);
            if (settled(6s).kind == Kind::GIFT_MENU){
                return std::nullopt;
            }
            if (tries < TRIES && !leave()){
                break;
            }
        }
        return fail("Link Play did not open the Mystery Gift menu");
    }

    //  The game may explain Link Play the first time.
    void pass_tutorial_card(){
        for (size_t cards = 0; cards < 5; cards++){
            m_frame = m_console.frame();
            if (!m_frame || !tutorial_card_shows(*m_frame.frame)){
                return;
            }
            m_console.log("Mystery Gift: a card with an explanation.");
            press(BUTTON_A, 1500ms);
        }
    }

    //  "Get via Internet", and on through what the game says and asks. A is
    //  pressed only on what this knows: a new user of the console can get a
    //  screen of the console itself here.
    std::optional<GiftOutcome> connect(){
        //  Without an answer of the menu to A: about a minute.
        constexpr size_t MENU_LOOKS = 24;
        constexpr size_t LOOKS_PER_A = 3;
        Milliseconds unknown = 0ms;
        size_t menu_looks = 0;
        for (size_t c = 0; c < 80; c++){
            const GiftScreen screen = settled(5s);
            if (screen.kind != Kind::UNKNOWN){
                unknown = 0ms;
            }
            if (screen.text == Text::NO){
                return ask_not_known();
            }
            switch (screen.kind){
            case Kind::GIFT_LIST:
                if (screen.text == Text::NONE){
                    return std::nullopt;
                }
                break;
            case Kind::GIFT_MENU:
                if (screen.text != Text::NONE){
                    break;
                }
                if (screen.row != VIA_INTERNET_ROW){
                    press(BUTTON_UP, 500ms);
                    continue;
                }
                if (menu_looks >= MENU_LOOKS){
                    return fail("the game does not get to the list of gifts of the Internet");
                }
                if (menu_looks++ % LOOKS_PER_A != 0){
                    wait(1500ms);
                    continue;
                }
                break;
            case Kind::TEXT_ONLY:
            case Kind::NOTICE:
                break;
            case Kind::MAIN_MENU:
            case Kind::GIFT_CARD:
            case Kind::CODE_KEYBOARD:
                return fail(std::format("the {} shows instead of the list of gifts", to_string(screen)));
            case Kind::UNKNOWN:
                unknown += 5s;
                if (unknown >= UNKNOWN_LIMIT){
                    return fail("a screen shows on the way to the list of gifts that the program does not know");
                }
                continue;
            }
            press(BUTTON_A, 1500ms);
        }
        return fail("the game keeps asking on the way to the list of gifts");
    }

    //  The questions on the way open on Yes. One that opens on No is another.
    GiftOutcome ask_not_known(){
        return fail("the game asks a question that the program does not know");
    }

    //  "Get with Code/Password", and on through what the game says: a card that
    //  warns about the battery of the console is one of it.
    std::optional<GiftOutcome> open_keyboard(){
        constexpr size_t MENU_LOOKS = 24;
        constexpr size_t LOOKS_PER_A = 3;
        Milliseconds unknown = 0ms;
        size_t menu_looks = 0;
        bool moved = false;
        for (size_t c = 0; c < 80; c++){
            const GiftScreen screen = settled(5s);
            if (screen.text == Text::NO){
                return ask_not_known();
            }
            switch (screen.kind){
            case Kind::CODE_KEYBOARD:
                return std::nullopt;
            case Kind::GIFT_MENU:
                if (screen.text != Text::NONE){
                    break;
                }
                if (screen.row != WITH_CODE_ROW){
                    press(screen.row < WITH_CODE_ROW ? BUTTON_DOWN : BUTTON_UP, 500ms);
                    moved = screen.row < WITH_CODE_ROW;
                    continue;
                }
                moved = false;
                if (menu_looks >= MENU_LOOKS){
                    return fail("the game does not open the keyboard for the code");
                }
                if (menu_looks++ % LOOKS_PER_A != 0){
                    wait(1500ms);
                    continue;
                }
                break;
            case Kind::TEXT_ONLY:
            case Kind::NOTICE:
                break;
            case Kind::MAIN_MENU:
            case Kind::GIFT_LIST:
            case Kind::GIFT_CARD:
                return fail(std::format("the {} shows instead of the keyboard for the code", to_string(screen)));
            case Kind::UNKNOWN:
                //  One row down from a menu that did show: that row is not read
                //  the way it was measured, but it is the one.
                if (moved){
                    moved = false;
                    break;
                }
                unknown += 5s;
                if (unknown >= UNKNOWN_LIMIT){
                    return fail("a screen shows on the way to the keyboard for the code that the program does not know");
                }
                continue;
            }
            unknown = 0ms;
            press(BUTTON_A, 1500ms);
        }
        return fail("the game keeps asking on the way to the keyboard for the code");
    }

    //  The code, and what the game says to it. Its gift comes in a list, selected.
    std::optional<GiftOutcome> enter_code(){
        if (const std::optional<std::string> problem = type_gift_code(m_console, m_code)){
            return fail(*problem);
        }
        press(BUTTON_PLUS, 3s);
        constexpr size_t TRIES = 3;
        constexpr size_t LOOKS_PER_PLUS = 3;
        //  The menu can show without a word while the game asks the Internet:
        //  about a minute, and less once the game said something.
        constexpr size_t MENU_LOOKS = 24;
        constexpr size_t MENU_LOOKS_AFTER_LINE = 8;
        Milliseconds unknown = 0ms;
        size_t keyboard_looks = 0, menu_looks = 0;
        bool closed = false;
        bool line_passed = false;
        for (size_t c = 0; c < 80; c++){
            const GiftScreen screen = settled(5s);
            closed |= screen.kind != Kind::CODE_KEYBOARD && screen.kind != Kind::UNKNOWN;
            if (screen.text == Text::NO){
                return ask_not_known();
            }
            switch (screen.kind){
            case Kind::GIFT_LIST:
                if (screen.text == Text::NONE){
                    m_gift_row = screen.row;
                    m_gifts = count_gift_rows(*m_frame.frame);
                    return std::nullopt;
                }
                break;
            case Kind::GIFT_CARD:
                m_console.log("Mystery Gift: received.");
                return GiftOutcome::RECEIVED;
            case Kind::NOTICE:
                m_console.log("Mystery Gift: a message instead of the gift, as for a code that was used before.");
                return GiftOutcome::RECEIVED_BEFORE;
            case Kind::CODE_KEYBOARD:
                if (closed){
                    return refused();
                }
                if (++keyboard_looks >= TRIES * LOOKS_PER_PLUS){
                    return fail("the keyboard for the code stays open");
                }
                if (keyboard_looks % LOOKS_PER_PLUS == 0){
                    press(BUTTON_PLUS, 3s);
                }else{
                    wait(1500ms);
                }
                continue;
            case Kind::GIFT_MENU:
                if (screen.text != Text::NONE){
                    break;
                }
                if (++menu_looks >= (line_passed ? MENU_LOOKS_AFTER_LINE : MENU_LOOKS)){
                    return refused();
                }
                wait(1500ms);
                continue;
            case Kind::TEXT_ONLY:
                break;
            case Kind::MAIN_MENU:
                return fail("the game went back to the main menu instead of answering the code");
            case Kind::UNKNOWN:
                unknown += 5s;
                if (unknown >= UNKNOWN_LIMIT){
                    return fail("a screen shows after the code that the program does not know");
                }
                continue;
            }
            unknown = 0ms;
            line_passed = true;
            menu_looks = 0;
            press(BUTTON_A, 1500ms);
        }
        return fail("the game keeps asking after the code");
    }

    GiftOutcome refused(){
        m_console.log("Mystery Gift: the game gives nothing for the code.");
        return GiftOutcome::CODE_REFUSED;
    }

    //  The row of the gift, when the list shows.
    std::optional<size_t> find_gift() const{
        return m_code.empty() ? m_console.find_gift(*m_frame.frame) : std::optional<size_t>(m_gift_row);
    }

    //  The cursor onto the gift.
    std::optional<GiftOutcome> choose(){
        size_t scrolls = 0;
        for (size_t c = 0; c < 20; c++){
            const GiftScreen screen = settled(5s);
            if (screen.kind != Kind::GIFT_LIST){
                return fail("the list of gifts went away");
            }
            if (screen.text == Text::NO){
                return ask_not_known();
            }
            if (screen.text != Text::NONE){
                press(BUTTON_A, 1500ms);
                continue;
            }
            const std::optional<size_t> gift = find_gift();
            if (gift == screen.row){
                m_gift_row = screen.row;
                m_gifts = count_gift_rows(*m_frame.frame);
                return std::nullopt;
            }
            if (gift){
                const Button towards = *gift > screen.row ? BUTTON_DOWN : BUTTON_UP;
                const size_t rows = *gift > screen.row ? *gift - screen.row : screen.row - *gift;
                for (size_t row = 0; row < rows; row++){
                    press(towards, 300ms);
                }
                //  Its name is read again there; what counts is the row.
                if (settled(5s) == GiftScreen{.kind = Kind::GIFT_LIST, .row = *gift}){
                    m_gift_row = *gift;
                    m_gifts = count_gift_rows(*m_frame.frame);
                    return std::nullopt;
                }
                continue;
            }
            //  More gifts than fit: past the last row the list moves up.
            constexpr size_t LAST = GIFT_LIST_ROWS - 1;
            if (scrolls >= 10 || screen.row > LAST || !gift_row_is_filled(*m_frame.frame, LAST)){
                break;
            }
            for (size_t row = screen.row; row < LAST; row++){
                press(BUTTON_DOWN, 300ms);
            }
            press(BUTTON_DOWN, 300ms);
            scrolls++;
        }
        m_console.log("Mystery Gift: the gift is not in the list.");
        return GiftOutcome::NOT_LISTED;
    }

    GiftOutcome claim(){
        press(BUTTON_A, 2s);
        m_gift_asked = true;
        size_t still_listed = 0;
        size_t fewer = 0;
        for (const Milliseconds start = m_spent; m_spent - start < 90s;){
            const GiftScreen screen = settled(5s);
            if (screen.text == Text::NO){
                return ask_not_known();
            }
            switch (screen.kind){
            case Kind::GIFT_CARD:
                m_console.log("Mystery Gift: received.");
                return GiftOutcome::RECEIVED;
            case Kind::NOTICE:
                m_console.log("Mystery Gift: a message instead of the gift, as for one that was received before.");
                return GiftOutcome::RECEIVED_BEFORE;
            case Kind::GIFT_LIST:{
                if (screen.text != Text::NONE){
                    press(BUTTON_A, 1500ms);
                    break;
                }
                //  A gift that was received leaves the list: the A below can
                //  close its card before a look.
                if (count_gift_rows(*m_frame.frame) < m_gifts){
                    if (++fewer >= 2){
                        m_console.log("Mystery Gift: the gift left the list, so it was received.");
                        return GiftOutcome::RECEIVED;
                    }
                    wait(500ms);
                    break;
                }
                fewer = 0;
                if (screen.row != m_gift_row){
                    if (!m_code.empty() || choose()){
                        return fail("the list of gifts changed after the choice");
                    }
                    press(BUTTON_A, 2s);
                    break;
                }
                //  The A did not arrive, or the game still asks the Internet.
                if (++still_listed % 3 == 0 && find_gift() == screen.row){
                    press(BUTTON_A, 2s);
                }else{
                    wait(2s);
                }
                break;
            }
            case Kind::GIFT_MENU:
            case Kind::TEXT_ONLY:
                if (screen.text != Text::NONE){
                    press(BUTTON_A, 1500ms);
                }else{
                    wait(1500ms);
                }
                break;
            case Kind::MAIN_MENU:
                return fail("the game went back to the main menu instead of giving the gift");
            case Kind::CODE_KEYBOARD:
            case Kind::UNKNOWN:
                wait(LOOK_EVERY);
                break;
            }
        }
        return fail("no gift shows after the choice");
    }

    //  Back to the main menu: Yes to "stop receiving?" and "disconnect?", on
    //  past a line, and B everywhere else. A question on No is one that the
    //  program does not know, unless it comes back after B.
    bool leave(){
        Milliseconds unknown = 0ms;
        size_t on_no = 0;
        //  Longer after a Yes: B on a main menu that comes late closes it.
        Milliseconds limit = 4s;
        for (size_t c = 0; c < 40; c++){
            const GiftScreen screen = settled(limit);
            unknown = screen.kind == Kind::UNKNOWN ? unknown + limit : 0ms;
            limit = screen.text == Text::YES ? 10s : 4s;
            if (unknown >= UNKNOWN_LIMIT){
                break;
            }
            m_late_card |= m_gift_asked && screen.kind == Kind::GIFT_CARD;
            const bool gift_behind = screen.kind == Kind::GIFT_LIST || screen.kind == Kind::GIFT_CARD;
            if (screen.kind == Kind::MAIN_MENU){
                return true;
            }else if (screen.kind == Kind::CODE_KEYBOARD){
                //  B takes a character away there.
                press(BUTTON_X, 1500ms);
            }else if (screen.text == Text::NO && on_no++ % 2 != 0){
                press(BUTTON_UP, 500ms);
            }else if (screen.text == Text::YES || (screen.text == Text::LINE && !gift_behind)){
                press(BUTTON_A, 2500ms);
            }else{
                press(BUTTON_B, 1500ms);
            }
        }
        m_console.log("Mystery Gift: the main menu did not come back.");
        return false;
    }

    const GiftConsole& m_console;
    const std::string m_code;
    VideoSnapshot m_frame;
    GiftScreen m_told;
    std::string m_problem;
    size_t m_gift_row = 0;
    size_t m_gifts = 0;
    //  What the presses and the waits took so far.
    Milliseconds m_spent = 0ms;
    bool m_gift_asked = false;
    //  The gift came after the program had given up on it.
    bool m_late_card = false;
};

} // namespace


GiftClaim claim_internet_gift(const GiftConsole& console){
    return GiftClaimer(console, "").run();
}

GiftClaim claim_gift_with_code(const GiftConsole& console, const std::string& code){
    return GiftClaimer(console, code).run();
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
