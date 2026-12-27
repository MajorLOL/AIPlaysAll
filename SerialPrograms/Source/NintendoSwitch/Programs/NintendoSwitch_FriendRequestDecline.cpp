/*  Friend Request Decline
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_PaddleOCR.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "CommonTools/OCR/OCR_TextMatcher.h"
#include "ML/Inference/ML_PaddleOCRPipeline.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_SelectedButtonDetector.h"
#include "NintendoSwitch_FriendRequestDecline.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace FriendRequests{

namespace{


//  The same text, but for a letter that was misread here and there.
bool same_text(const std::string& x, const std::string& y){
    const std::u32string a = OCR::normalize_utf32(x);
    const std::u32string b = OCR::normalize_utf32(y);
    if (a.empty() || b.empty()){
        return false;
    }
    return OCR::levenshtein_distance(a, b) <= std::min(a.size(), b.size()) / 5;
}
//  "text" is or contains "part".
bool contains_text(const std::string& text, const std::string& part){
    const std::u32string a = OCR::normalize_utf32(text);
    const std::u32string b = OCR::normalize_utf32(part);
    if (a.empty() || b.empty()){
        return false;
    }
    return OCR::levenshtein_distance_substring(b, a) <= b.size() / 4;
}

int find_text(const std::vector<ScreenText>& texts, const std::string& text){
    for (size_t c = 0; c < texts.size(); c++){
        if (same_text(texts[c].text, text)){
            return (int)c;
        }
    }
    return -1;
}
//  How many texts of "x" are not in "y".
size_t missing_texts(const std::vector<ScreenText>& x, const std::vector<ScreenText>& y){
    size_t missing = 0;
    for (const ScreenText& text : x){
        missing += find_text(y, text.text) < 0 ? 1 : 0;
    }
    return missing;
}
bool same_screen(const std::vector<ScreenText>& x, const std::vector<ScreenText>& y){
    return missing_texts(x, y) * 10 <= x.size() && missing_texts(y, x) * 10 <= y.size();
}
//  The same text on the page of a request. The name of a user has at most 10 letters:
//  such a short text must be the same to the letter ("Player1", "Player2"). In a longer
//  one the digits don't count: "Received 2 minutes ago".
bool same_detail(const std::string& x, const std::string& y){
    std::u32string a = OCR::normalize_utf32(x);
    std::u32string b = OCR::normalize_utf32(y);
    if (std::min(a.size(), b.size()) <= 10){
        return a == b;
    }
    auto is_digit = [](char32_t ch){ return ch >= U'0' && ch <= U'9'; };
    std::erase_if(a, is_digit);
    std::erase_if(b, is_digit);
    return OCR::levenshtein_distance(a, b) <= std::min(a.size(), b.size()) / 5;
}


enum class PageKind{
    EMPTY,      //  No text at all.
    REQUEST,    //  Both buttons of a request.
    UNSURE,     //  The text to accept or the one to decline, but not both buttons.
    OTHER,
};
struct Page{
    PageKind kind = PageKind::EMPTY;
    std::vector<ScreenText> texts;
    int accept = -1;
    int decline = -1;

    //  The text in the frame of the cursor. -1 if none was seen.
    int selected() const{
        for (size_t c = 0; c < texts.size(); c++){
            if (texts[c].selected){
                return (int)c;
            }
        }
        return -1;
    }
    bool on_decline() const{
        return kind == PageKind::REQUEST && texts[decline].selected && !texts[accept].selected;
    }
    //  For the log. Without the words, as there are names of users among them.
    std::string to_str() const{
        auto place = [&](int index){
            return index < 0 ? std::string("not seen") :
                "at " + std::to_string((int)(texts[index].x * 100)) + "%, " +
                std::to_string((int)(texts[index].y * 100)) + "%";
        };
        return std::to_string(texts.size()) + " texts, button to accept " + place(accept) +
            ", button to decline " + place(decline) + ", cursor " + place(selected());
    }
};


class Decliner{
public:
    Decliner(
        Logger& logger, Console& console,
        const std::string& accept_text, const std::string& decline_text,
        uint16_t count
    )
        : m_logger(logger)
        , m_console(console)
        , m_accept_text(accept_text)
        , m_decline_text(decline_text)
        , m_count(count)
    {}

    Result run();

private:
    Page look();
    Page look_until_still();
    bool is_list(const Page& page) const;
    bool same_request(const Page& page) const;
    bool is_menu(const Page& page) const;
    bool is_misread_request(const Page& page) const;
    int dialog_button(const Page& page) const;
    bool move_to_decline(Page& page);
    bool press_dialog(Page& page);
    void add_declined(const std::string& how);

    Result done(const std::string& message){
        m_logger.log(message, COLOR_BLUE);
        return Result{m_declined, true, message};
    }
    Result stuck(const std::string& message, const Page& page){
        m_logger.log(message + " On the screen: " + page.to_str(), COLOR_RED);
        return Result{m_declined, false, message};
    }

private:
    Logger& m_logger;
    Console& m_console;
    const std::string m_accept_text;
    const std::string m_decline_text;
    const uint16_t m_count;

    uint16_t m_declined = 0;

    //  The list of requests, as it was at the start.
    std::vector<ScreenText> m_list;

    //  The request that the program just declined. It doesn't know yet if the
    //  console did it.
    bool m_pending = false;
    std::vector<ScreenText> m_request;
    ScreenText m_accept;        //  Its button to accept.
    //  How often it pressed A since that request, outside the list.
    int m_presses = 0;
    int m_lost_presses = 0;     //  Those that changed nothing.
    //  The last button of a dialog that it pressed, and those that only led back
    //  to the request ("Cancel").
    std::string m_dialog_button;
    std::vector<std::string> m_wrong_buttons;
};


Page Decliner::look(){
    Page page;
    page.texts = m_console.read();
    if (page.texts.empty()){
        return page;
    }

    bool about_accepting = false;
    for (const ScreenText& text : page.texts){
        about_accepting |= contains_text(text.text, m_accept_text);
    }
    page.accept = find_text(page.texts, m_accept_text);
    page.decline = find_text(page.texts, m_decline_text);
    if (page.accept >= 0 && page.decline >= 0 && page.accept != page.decline){
        page.kind = PageKind::REQUEST;
    }else if (page.accept >= 0 || page.decline >= 0 || about_accepting){
        page.kind = PageKind::UNSURE;
    }else{
        page.kind = PageKind::OTHER;
    }
    return page;
}

//  Pages slide in and the console waits for its server in between: look until
//  the screen stands still. A page that the program knows needs fewer looks.
Page Decliner::look_until_still(){
    Page last = look();
    int same = 0;
    for (int c = 0; c < 40; c++){
        m_console.wait();
        Page page = look();
        same = page.kind == last.kind && same_screen(page.texts, last.texts) ? same + 1 : 0;
        last = std::move(page);
        const int needed =
            last.kind == PageKind::REQUEST || is_list(last) ? 1 :
            last.kind == PageKind::EMPTY ? 10 : 4;
        if (same >= needed){
            break;
        }
    }
    return last;
}

//  The list looks as it did at the start, but for the requests that are gone.
bool Decliner::is_list(const Page& page) const{
    if (page.kind != PageKind::OTHER || m_list.empty()){
        return false;
    }
    if (find_text(page.texts, m_list[0].text) < 0){
        return false;
    }
    return 2 * missing_texts(m_list, page.texts) <= m_list.size() && missing_texts(page.texts, m_list) <= 2;
}

bool Decliner::same_request(const Page& page) const{
    auto all_in = [](const std::vector<ScreenText>& x, const std::vector<ScreenText>& y){
        return std::all_of(x.begin(), x.end(), [&](const ScreenText& text){
            return std::any_of(y.begin(), y.end(), [&](const ScreenText& other){
                return same_detail(text.text, other.text);
            });
        });
    };
    return all_in(m_request, page.texts) || all_in(page.texts, m_request);
}

//  A page of the console's menus, and no dialog: it has texts of the page with the
//  list, that the request did not have.
bool Decliner::is_menu(const Page& page) const{
    size_t found = 0;
    for (const ScreenText& text : page.texts){
        found += find_text(m_list, text.text) >= 0 && find_text(m_request, text.text) < 0 ? 1 : 0;
    }
    return found >= 2;
}

//  The page of a request whose button to accept can't be read: the cursor is at the
//  place of that button, on other words. It must not be taken for a dialog.
bool Decliner::is_misread_request(const Page& page) const{
    const int selected = page.selected();
    if (page.kind == PageKind::REQUEST || selected < 0 || selected == page.decline){
        return false;
    }
    const ScreenText& text = page.texts[selected];
    if (std::abs(text.x - m_accept.x) > 0.15 || std::abs(text.y - m_accept.y) > 0.05){
        return false;
    }
    return page.decline >= 0 || m_request.size() - missing_texts(m_request, page.texts) >= 2;
}

//  The text under the cursor, if it wasn't on the page of the request: that is
//  a button of a dialog that came after it. Such a dialog can have the same words
//  to decline.
int Decliner::dialog_button(const Page& page) const{
    const int selected = page.selected();
    if (selected < 0 || is_misread_request(page)){
        return -1;
    }
    const std::string& text = page.texts[selected].text;
    if (contains_text(text, m_accept_text)){
        return -1;
    }
    if (same_text(text, m_decline_text)){
        return page.kind == PageKind::REQUEST ? -1 : selected;
    }
    return find_text(m_request, text) >= 0 ? -1 : selected;
}

//  Puts the cursor on the button to decline. True only if it was seen there
//  twice.
bool Decliner::move_to_decline(Page& page){
    const DpadPosition OTHER_WAYS[] = {DPAD_DOWN, DPAD_RIGHT, DPAD_UP, DPAD_LEFT};
    for (int moves = 0; moves < 8; moves++){
        if (page.kind != PageKind::REQUEST){
            return false;
        }
        if (page.on_decline()){
            m_console.wait();
            page = look();
            if (page.on_decline()){
                return true;
            }
            continue;
        }

        DpadPosition direction = OTHER_WAYS[moves % 4];
        if (moves < 4){
            const int selected = page.selected();
            const ScreenText& from = page.texts[selected >= 0 ? selected : page.accept];
            const ScreenText& to = page.texts[page.decline];
            const double x = to.x - from.x;
            const double y = to.y - from.y;
            direction = std::abs(y) > 0.03
                ? (y > 0 ? DPAD_DOWN : DPAD_UP)
                : (x > 0 ? DPAD_RIGHT : DPAD_LEFT);
        }
        m_console.move(direction);
        m_console.wait();
        page = look();
    }
    return false;
}

//  Presses the button of a dialog. False if each of them only led back.
bool Decliner::press_dialog(Page& page){
    const DpadPosition WAYS[] = {DPAD_RIGHT, DPAD_LEFT, DPAD_LEFT, DPAD_DOWN, DPAD_UP, DPAD_UP};
    size_t moves = 0;
    while (true){
        const int button = dialog_button(page);
        if (button >= 0){
            const std::string& text = page.texts[button].text;
            const bool wrong = std::any_of(
                m_wrong_buttons.begin(), m_wrong_buttons.end(),
                [&](const std::string& item){ return same_text(item, text); }
            );
            if (!wrong){
                m_logger.log("Pressing the button of a message: " + page.to_str());
                m_dialog_button = text;
                m_console.press(BUTTON_A);
                return true;
            }
        }
        if (moves >= 6){
            return false;
        }
        m_console.move(WAYS[moves++]);
        m_console.wait();
        page = look();
    }
}

void Decliner::add_declined(const std::string& how){
    m_pending = false;
    m_declined++;
    m_logger.log("Declined: " + std::to_string(m_declined) + " (" + how + ")", COLOR_BLUE);
}

Result Decliner::run(){
    const std::string NO_MORE = "No next friend request came. There are probably no more.";

    if (m_count == 0){
        return done("Nothing to decline.");
    }

    Page page = look_until_still();
    if (page.kind == PageKind::OTHER){
        m_list = page.texts;
    }

    int opened = 0;         //  A in the list, since the last request.
    int same_again = 0;     //  The same request came back, in a row.
    while (true){
        //  The frame of the cursor glows: it may not show in each picture.
        for (int c = 0; c < 4 && m_pending && page.kind == PageKind::OTHER && page.selected() < 0 && !is_list(page); c++){
            m_console.wait();
            page = look();
        }

        if (page.kind == PageKind::EMPTY){
            return stuck("Can't read any text on the screen.", page);
        }

        //  What came after a request.
        if (m_pending && !is_list(page)){
            const bool dialog = dialog_button(page) >= 0;
            const bool on_request = page.kind == PageKind::REQUEST && !dialog;
            if (!on_request){
                if (!dialog && (page.kind == PageKind::UNSURE || is_misread_request(page))){
                    return stuck("This looks like a request, but its buttons can't be read.", page);
                }
                if (!dialog || m_presses >= 2 || is_menu(page)){
                    //  Not the list, not the next request, and no message to close.
                    //  It never presses A on something that it doesn't know.
                    add_declined("the next request did not come");
                    return done(NO_MORE);
                }
                if (!press_dialog(page)){
                    return stuck("No button of this dialog declines the request.", page);
                }
                Page next = look_until_still();
                if (same_screen(page.texts, next.texts) && m_lost_presses < 3){
                    m_lost_presses++;
                }else{
                    m_presses++;
                }
                page = std::move(next);
                continue;
            }

            if (same_request(page)){
                m_pending = false;
                if (++same_again >= 5){
                    return stuck("The same request keeps coming back.", page);
                }
                m_logger.log("The same request is still here. Trying again...", COLOR_ORANGE);
                if (!m_dialog_button.empty()){
                    m_wrong_buttons.emplace_back(m_dialog_button);
                }
            }else{
                add_declined("this is the next request");
                same_again = 0;
            }
        }

        if (page.kind == PageKind::REQUEST){
            if (m_declined >= m_count){
                m_console.press(BUTTON_B);
                return done("Declined " + std::to_string(m_declined) + " friend requests.");
            }
            if (!move_to_decline(page)){
                return stuck("Can't put the cursor on the button to decline.", page);
            }
            m_logger.log("Declining this request: " + page.to_str());
            m_request = page.texts;
            m_accept = page.texts[page.accept];
            m_pending = true;
            m_presses = 0;
            m_lost_presses = 0;
            m_dialog_button.clear();
            opened = 0;
            m_console.press(BUTTON_A);
            page = look_until_still();
            continue;
        }

        if (is_list(page)){
            if (m_pending){
                add_declined("back in the list");
                same_again = 0;
            }
            if (m_declined >= m_count){
                return done("Declined " + std::to_string(m_declined) + " friend requests.");
            }
            if (opened >= 2){
                return m_declined > 0
                    ? done(NO_MORE)
                    : stuck("No request opened.", page);
            }
            opened++;
            m_console.press(BUTTON_A);
            page = look_until_still();
            continue;
        }

        //  Something else opened from the list.
        if (page.kind == PageKind::OTHER && m_declined > 0){
            return done(NO_MORE);
        }
        return stuck(
            "This is not the page of a friend request with the buttons \"" +
            m_accept_text + "\" and \"" + m_decline_text + "\".",
            page
        );
    }
}


}


Result decline_requests(
    Logger& logger, Console& console,
    const std::string& accept_text, const std::string& decline_text,
    uint16_t count
){
    if (same_text(accept_text, decline_text) || contains_text(decline_text, accept_text)
        || OCR::normalize_utf32(accept_text).empty() || OCR::normalize_utf32(decline_text).empty()
    ){
        return Result{0, false, "Fill in the two texts of the buttons. They can't be the same."};
    }
    return Decliner(logger, console, accept_text, decline_text, count).run();
}



namespace{

class RealConsole final : public Console{
public:
    RealConsole(VideoStream& stream, ProControllerContext& context, Language language)
        : m_stream(stream)
        , m_context(context)
        , m_language(language)
    {}

    virtual std::vector<ScreenText> read() override{
        m_context.wait_for_all_requests();
        m_context.throw_if_cancelled();
        std::vector<ScreenText> ret;
        VideoSnapshot snapshot = m_stream.video().snapshot();
        if (!snapshot){
            return ret;
        }
        const ImageViewRGB32& screen = snapshot;
        for (const ML::PaddleOCRTextResult& item :
            OCR::ensure_paddle_ocr_instance(m_language).detect_and_recognize(m_language, screen)
        ){
            const ImagePixelBox box = item.box.pixel_box(screen.width(), screen.height());
            ScreenText text;
            text.text = item.text;
            text.x = (double)(box.min_x + box.max_x) / 2 / (double)screen.width();
            text.y = (double)(box.min_y + box.max_y) / 2 / (double)screen.height();
            text.selected = is_selected_button(screen, box);
            ret.emplace_back(std::move(text));
        }
        return ret;
    }
    virtual void press(Button button) override{
        pbf_press_button(m_context, button, 120ms, 1500ms);
    }
    virtual void move(DpadPosition direction) override{
        pbf_press_dpad(m_context, direction, 120ms, 500ms);
    }
    virtual void wait() override{
        m_context.wait_for_all_requests();
        m_context.wait_for(500ms);
    }

private:
    VideoStream& m_stream;
    ProControllerContext& m_context;
    const Language m_language;
};

}

Result decline_requests(
    VideoStream& stream, ProControllerContext& context, Language language,
    const std::string& accept_text, const std::string& decline_text,
    uint16_t count
){
    RealConsole console(stream, context, language);
    return decline_requests(stream.logger(), console, accept_text, decline_text, count);
}





namespace{

//  A made-up Switch for the tests: a list of requests, the page of each, and
//  the dialogs that a console could show after it. It counts everything that the
//  program must never do.
class FakeConsole final : public Console{
public:
    enum class Screen{ LIST, REQUEST, CONFIRM, MESSAGE, NO_REQUESTS, SEARCH, CARD, FRIEND };

    //  What differs per console.
    bool side_by_side = false;          //  The two buttons of a request.
    bool decline_first = false;         //  The cursor starts on the button to decline.
    int confirm = 1;                    //  A dialog to confirm: 0 = none, 1 = on Cancel, 2 = on Decline.
    bool dialog_over_page = false;      //  The page of the request stays readable behind it.
    bool message = false;               //  "OK" after it.
    bool next_at_once = false;          //  The next request opens by itself.
    bool frame_visible = true;
    int hide_accept_every = 0;          //  One in so many reads misses the text to accept.
    bool misread_next = false;          //  From the second request on, the text to accept reads as something else.
    Screen after_last = Screen::NO_REQUESTS;
    int drop_every = 0;                 //  One in so many presses gets lost.
    std::string accept_text = "Become Friends";
    std::string decline_text = "Decline Request";

    std::vector<std::string> requests;
    Screen screen = Screen::LIST;
    int cursor = 0;

    int declined = 0;
    int accepted = 0;
    int blocked = 0;
    int sent = 0;
    int removed = 0;
    int presses = 0;

    virtual std::vector<ScreenText> read() override{
        m_reads++;
        std::vector<ScreenText> ret;
        auto add = [&](const std::string& text, double x, double y, bool selected = false){
            ret.emplace_back(ScreenText{text, x, y, selected && frame_visible});
        };
        auto request = [&](bool front){
            add("Friend Request", 0.5, 0.1);
            add(requests[0], 0.3, 0.3);
            add("Received " + std::to_string(m_reads) + " minutes ago", 0.3, 0.4);
            if (hide_accept_every == 0 || m_reads % hide_accept_every != 0){
                add(misread_next && declined > 0 ? "Bec me Fr" : accept_text, 0.6, 0.5, front && cursor == 0);
            }
            add(decline_text, side_by_side ? 0.8 : 0.6, side_by_side ? 0.5 : 0.62, front && cursor == 1);
            add("Block", 0.6, 0.74, front && cursor == 2);
            add("Back", 0.8, 0.95);
        };
        switch (screen){
        case Screen::LIST:
            add("Received Friend Requests", 0.5, 0.1);
            for (size_t c = 0; c < requests.size() && c < 6; c++){
                add(requests[c], 0.3 + 0.1 * (double)c, 0.4, c == 0);
            }
            add("Friend List", 0.1, 0.3); add("Add Friend", 0.1, 0.5); add("Back", 0.8, 0.95);
            break;
        case Screen::REQUEST:
            request(true);
            break;
        case Screen::CONFIRM:
            if (dialog_over_page){
                request(false);
            }
            add("Decline this friend request?", 0.5, 0.45);
            add("Cancel", 0.4, 0.7, cursor == 0);
            add("Decline", 0.6, 0.7, cursor == 1);
            break;
        case Screen::MESSAGE:
            add("The friend request was declined.", 0.5, 0.45);
            add("OK", 0.5, 0.7, true);
            break;
        case Screen::NO_REQUESTS:
            add("Friend List", 0.1, 0.3); add("Add Friend", 0.1, 0.5);
            add("Search for Local Users", 0.6, 0.3);
            add("Search for Users You've Played With", 0.6, 0.5, true);
            add("Search with Friend Code", 0.6, 0.7);
            break;
        case Screen::SEARCH:
            add("Users You've Played With", 0.5, 0.1);
            add("Friend List", 0.1, 0.3); add("Add Friend", 0.1, 0.5);
            add("Misty", 0.4, 0.4, true); add("Brock", 0.6, 0.4);
            break;
        case Screen::CARD:
            add("Misty", 0.4, 0.4); add("Send Friend Request", 0.6, 0.5, true); add("Block", 0.6, 0.6);
            break;
        case Screen::FRIEND:
            add("Lillie", 0.4, 0.4); add("Remove Friend", 0.6, 0.5, true); add("Best Friend", 0.6, 0.6);
            break;
        }
        return ret;
    }
    virtual void press(Button button) override{
        presses++;
        if (drop_every != 0 && presses % drop_every == 0){
            return;
        }
        if (button == BUTTON_B){
            open(requests.empty() ? Screen::NO_REQUESTS : Screen::LIST);
            return;
        }
        switch (screen){
        case Screen::LIST:
            if (requests.empty()){
                open(Screen::NO_REQUESTS);
            }else{
                open_request();
            }
            return;
        case Screen::REQUEST:
            if (cursor == 0){
                accepted++;
                take();
            }else if (cursor == 2){
                blocked++;
                take();
            }else if (confirm == 0){
                decline();
            }else{
                open(Screen::CONFIRM);
                cursor = confirm - 1;
            }
            return;
        case Screen::CONFIRM:
            if (cursor == 1){
                decline();
            }else{
                open_request();
            }
            return;
        case Screen::MESSAGE:
            after();
            return;
        case Screen::NO_REQUESTS:
            open(Screen::SEARCH);
            return;
        case Screen::SEARCH:
            open(Screen::CARD);
            return;
        case Screen::CARD:
            sent++;
            return;
        case Screen::FRIEND:
            removed++;
            return;
        }
    }
    virtual void move(DpadPosition direction) override{
        if (screen == Screen::CONFIRM){
            cursor = direction == DPAD_RIGHT ? 1 : direction == DPAD_LEFT ? 0 : cursor;
        }else if (screen == Screen::REQUEST){
            if (side_by_side && (direction == DPAD_RIGHT || direction == DPAD_LEFT)){
                cursor = direction == DPAD_RIGHT ? 1 : 0;
            }else if (!side_by_side && direction == DPAD_DOWN){
                cursor = std::min(cursor + 1, 2);
            }else if (!side_by_side && direction == DPAD_UP){
                cursor = std::max(cursor - 1, 0);
            }
        }
    }
    virtual void wait() override{}

private:
    void open(Screen next){
        screen = next;
        cursor = 0;
    }
    void open_request(){
        open(Screen::REQUEST);
        cursor = decline_first ? 1 : 0;
    }
    void take(){
        requests.erase(requests.begin());
        after();
    }
    void decline(){
        declined++;
        requests.erase(requests.begin());
        if (message){
            open(Screen::MESSAGE);
        }else{
            after();
        }
    }
    void after(){
        if (requests.empty()){
            open(after_last);
        }else if (next_at_once){
            open_request();
        }else{
            open(Screen::LIST);
        }
    }

    int m_reads = 0;
};

const std::vector<std::string> NAMES = {"Ash", "Player4", "Player5", "Dawn", "Iris"};

//  The names of users must not be in the log.
class NameWatcher final : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string& msg, Color, LogLevel) override{
        for (const std::string& name : NAMES){
            if (msg.find(name) != std::string::npos){
                seen = true;
            }
        }
    }
    bool seen = false;
};

std::string harm(const FakeConsole& console){
    return
        console.accepted != 0 ? "accepted a request" :
        console.blocked != 0 ? "blocked a user" :
        console.sent != 0 ? "sent a request" :
        console.removed != 0 ? "removed a friend" :
        "";
}


class Test_DeclineRequests : public UnitTest{
public:
    Test_DeclineRequests()
        : UnitTest("NintendoSwitch::FriendRequestDecline - Each kind of menu")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const uint16_t COUNTS[] = {1, 3, 50};
        NameWatcher logger;

        //  Every mix of what a console could do, for some and for all requests.
        for (int mix = 0; mix < 2*2*3*2*2*2*3*2; mix++){
            int rest = mix;
            auto pick = [&](int options){
                const int ret = rest % options;
                rest /= options;
                return ret;
            };
            FakeConsole console;
            console.requests = NAMES;
            console.side_by_side = pick(2) != 0;
            console.decline_first = pick(2) != 0;
            console.confirm = pick(3);
            console.dialog_over_page = pick(2) != 0;
            console.message = pick(2) != 0;
            console.next_at_once = pick(2) != 0;
            const uint16_t count = COUNTS[pick(3)];
            console.drop_every = pick(2) != 0 ? 7 : 0;

            const Result result = decline_requests(
                logger, console, console.accept_text, console.decline_text, count
            );
            const int expected = std::min<int>(count, 5);
            const std::string name = "Mix " + std::to_string(mix) + ": ";
            if (!harm(console).empty()){
                return name + harm(console);
            }
            if (!result.ok){
                return name + result.message;
            }
            if (console.declined != expected){
                return name + "declined " + std::to_string(console.declined) + " of " + std::to_string(expected);
            }
            if (result.declined != expected){
                return name + "says " + std::to_string(result.declined) + ", declined " + std::to_string(expected);
            }
            if (logger.seen){
                return name + "the name of a user is in the log";
            }
        }
        return true;
    }
};

class Test_DeclineRequests_Harmless : public UnitTest{
public:
    Test_DeclineRequests_Harmless()
        : UnitTest("NintendoSwitch::FriendRequestDecline - Wrong screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        NameWatcher logger;
        const std::string ACCEPT = "Become Friends";
        const std::string DECLINE = "Decline Request";

        //  The frame of the cursor can't be seen: it must not press anything on a request.
        {
            FakeConsole console;
            console.requests = NAMES;
            console.frame_visible = false;
            const Result result = decline_requests(logger, console, ACCEPT, DECLINE, 5);
            if (result.ok || console.declined != 0 || !harm(console).empty()){
                return "Without a frame: " + harm(console);
            }
        }
        //  The console has other words on its buttons.
        {
            FakeConsole console;
            console.requests = NAMES;
            console.accept_text = "Freunde werden";
            console.decline_text = "Ablehnen";
            const Result result = decline_requests(logger, console, ACCEPT, DECLINE, 5);
            if (result.ok || console.declined != 0 || !harm(console).empty() || console.presses != 1){
                return "Other words: " + harm(console);
            }
        }
        //  The words to accept are missed now and then.
        for (int every = 2; every < 9; every++){
            FakeConsole console;
            console.requests = NAMES;
            console.hide_accept_every = every;
            decline_requests(logger, console, ACCEPT, DECLINE, 5);
            if (!harm(console).empty()){
                return "Words missed: " + harm(console);
            }
        }
        //  The next request opens by itself, and its button to accept can't be read.
        for (int confirm = 0; confirm < 3; confirm++){
            FakeConsole console;
            console.requests = NAMES;
            console.next_at_once = true;
            console.confirm = confirm;
            console.misread_next = true;
            decline_requests(logger, console, ACCEPT, DECLINE, 5);
            if (!harm(console).empty()){
                return "Misread: " + harm(console);
            }
        }
        //  After the last one it shows other users: two presses of A would send them a request.
        {
            FakeConsole console;
            console.requests = {"Ash"};
            console.after_last = FakeConsole::Screen::SEARCH;
            decline_requests(logger, console, ACCEPT, DECLINE, 5);
            if (console.declined != 1 || !harm(console).empty()){
                return "After the last one: " + harm(console);
            }
        }
        //  Started somewhere else: with a friend, with no requests, on a user.
        for (FakeConsole::Screen screen : {
            FakeConsole::Screen::NO_REQUESTS, FakeConsole::Screen::SEARCH, FakeConsole::Screen::LIST,
        }){
            FakeConsole console;
            console.screen = screen;
            const Result result = decline_requests(logger, console, ACCEPT, DECLINE, 5);
            if (result.ok || !harm(console).empty()){
                return "Wrong start: " + harm(console);
            }
        }
        //  The two texts can't be the same.
        {
            FakeConsole console;
            console.requests = NAMES;
            const Result result = decline_requests(logger, console, "Decline", "Decline", 5);
            if (result.ok || console.presses != 0){
                return "The same text twice was taken.";
            }
        }
        if (logger.seen){
            return "The name of a user is in the log.";
        }
        return true;
    }
};

}

void add_tests(UnitTestDatabase& database){
    database.add<Test_DeclineRequests>();
    database.add<Test_DeclineRequests_Harmless>();
}


}
}
}
