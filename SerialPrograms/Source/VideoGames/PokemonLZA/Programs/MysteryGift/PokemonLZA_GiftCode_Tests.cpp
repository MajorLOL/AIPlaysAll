/*  PokemonLZA - Gift code Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Typing is played on a drawn keyboard. That the real one of a Switch is read
 *  is tested on dayfine's GamePilot picture, in PokemonLZA_MysteryGift_Tests.
 *
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "PokemonLZA_ClaimMysteryGift.h"
#include "PokemonLZA_GiftClaim.h"
#include "PokemonLZA_GiftCode_Tests.h"
#include "PokemonLZA_GiftCodeTyping.h"
#include "PokemonLZA_GiftCodes.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;

using Layout = CodeKeyboard::Layout;

namespace{

constexpr size_t WIDTH = 640;
constexpr size_t HEIGHT = 360;

//  In parts of the picture, around its middle.
void draw(ImageRGB32& image, double x, double y, double width, double height, uint32_t color){
    const size_t left = (size_t)std::max((x - width / 2) * WIDTH, 0.0);
    const size_t top = (size_t)std::max((y - height / 2) * HEIGHT, 0.0);
    const size_t right = std::min((size_t)((x + width / 2) * WIDTH), WIDTH);
    const size_t bottom = std::min((size_t)((y + height / 2) * HEIGHT), HEIGHT);
    for (size_t row = top; row < bottom; row++){
        for (size_t col = left; col < right; col++){
            image.pixel(col, row) = color;
        }
    }
}

struct Places{
    double first_col;
    double col_step;
    std::array<double, CODE_KEY_ROWS> rows;
};
constexpr Places SWITCH1{0.0777, 0.0750, {0.5046, 0.5926, 0.6824, 0.7713}};
constexpr Places SWITCH2{0.1028, 0.0697, {0.5593, 0.6296, 0.7000, 0.7700}};

ImageRGB32 draw_keyboard(const MadeUpKeyboardOptions& options, const std::string& text, const CodeKey& cursor){
    const Places& places = options.switch2 ? SWITCH2 : SWITCH1;
    ImageRGB32 image(WIDTH, HEIGHT);
    image.fill(0xff101828);
    draw(image, 0.5, 0.72, 1.0, 0.50, options.switch2 ? 0xff202020 : 0xff464646);
    const auto x = [&](size_t col){ return places.first_col + places.col_step * (double)col; };
    //  The border of the key with the cursor, and the keys on it.
    const bool on_the_keys = cursor.row < CODE_KEY_ROWS && cursor.col < CODE_KEY_COLS;
    if (options.cursor_shows && on_the_keys){
        draw(image, x(cursor.col), places.rows[cursor.row], 0.081, options.switch2 ? 0.087 : 0.102, options.switch2 ? 0xffa0c0ff : 0xff28e0e0);
    }
    for (size_t row = 0; row < CODE_KEY_ROWS; row++){
        for (size_t col = 0; col < CODE_KEY_COLS; col++){
            if (CodeKey{row, col} == cursor){
                draw(image, x(col), places.rows[row], 0.068, options.switch2 ? 0.075 : 0.078, 0xff303030);
            }
            const bool types = code_keys(options.layout)[row][col] != '.';
            draw(image, x(col), places.rows[row], 0.006, 0.030, types ? 0xffe0e0e0 : 0xff606060);
        }
    }
    if (options.field_shows){
        for (size_t place = 0; place < GIFT_CODE_PLACES; place++){
            const double middle = 0.30 + 0.036 * (double)place + 0.012 * (double)(place / 4);
            draw(image, middle, 0.319, 0.030, 0.0085, 0xffd0d0d0);
            if (place < text.size()){
                draw(image, middle, 0.285, 0.006, 0.030, 0xffe0e0e0);
            }else if (place == text.size()){
                //  Where the next character comes, as far to the right as it can be.
                draw(image, middle - 0.014, 0.285, 0.005, 0.040, options.switch2 ? 0xff89c3e7 : 0xff55afe6);
            }
        }
    }
    return image;
}

} // namespace

MadeUpKeyboard::MadeUpKeyboard(const MadeUpKeyboardOptions& options)
    : m_options(options)
    , m_text(options.text)
    , m_shown(options.text)
    , m_cursor(options.start)
{}

void MadeUpKeyboard::press(Button button){
    m_presses++;
    if (m_presses == m_options.lost_press){
        return;
    }
    //  A wide key is as far from the others as a narrow one.
    switch (button){
    case BUTTON_LEFT:
        m_cursor.col -= m_cursor.col > 0 ? 1 : 0;
        return;
    case BUTTON_RIGHT:
        m_cursor.col += m_cursor.col < 11 ? 1 : 0;
        return;
    case BUTTON_UP:
        m_cursor.row -= m_cursor.row > 0 ? 1 : 0;
        return;
    case BUTTON_DOWN:
        m_cursor.row += m_cursor.row < CODE_KEY_ROWS ? 1 : 0;
        return;
    case BUTTON_B:
        if (m_text.empty()){
            m_wrong_press = "B without a character to take away";
            return;
        }
        m_text.pop_back();
        m_shown = m_text;
        return;
    case BUTTON_A:{
        const bool on_the_keys = m_cursor.row < CODE_KEY_ROWS && m_cursor.col < CODE_KEY_COLS;
        const char key = on_the_keys ? code_keys(m_options.layout)[m_cursor.row][m_cursor.col] : '.';
        if (key == '.'){
            m_wrong_press = "A on a key that types nothing";
        }else if (m_text.size() < GIFT_CODE_PLACES){
            m_text += key;
            m_until_shown = m_options.slow_field;
        }
        return;
    }
    default:
        m_wrong_press = "a button that is not for typing";
    }
}

ImageRGB32 MadeUpKeyboard::frame(){
    if (m_until_shown > 0){
        m_until_shown--;
    }else{
        m_shown = m_text;
    }
    return draw_keyboard(m_options, m_shown, m_cursor);
}


namespace{

std::string to_string(const CodeKey& key){
    return std::format("row {}, column {}", key.row + 1, key.col + 1);
}

//  The drawn keyboards read as what they show. Every cursor and every length.
class Test_ReadCodeKeyboard : public UnitTest{
public:
    Test_ReadCodeKeyboard(const std::string& name, const MadeUpKeyboardOptions& options)
        : UnitTest(std::format("PokemonLZA::GiftCode - read {}", name))
        , m_options(options)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t place = 0; place < CODE_KEY_ROWS * CODE_KEY_COLS; place++){
            const CodeKey cursor{place / CODE_KEY_COLS, place % CODE_KEY_COLS};
            const std::string text(place % (GIFT_CODE_PLACES + 1), 'X');
            const ImageRGB32 image = draw_keyboard(m_options, text, cursor);
            const std::optional<CodeKeyboard> read = read_code_keyboard(image);
            if (!read){
                return std::format("no keyboard with the cursor on {}", to_string(cursor));
            }
            if (read->layout != m_options.layout){
                return std::format("another layout with the cursor on {}", to_string(cursor));
            }
            if (read->cursor != (m_options.cursor_shows ? std::optional<CodeKey>(cursor) : std::nullopt)){
                return std::format("the cursor on {} reads as {}", to_string(cursor), read->cursor ? to_string(*read->cursor) : "none");
            }
            if (read->typed != (m_options.field_shows ? std::optional<size_t>(text.size()) : std::nullopt)){
                return std::format("{} characters read as {}", text.size(), read->typed ? std::to_string(*read->typed) : "none");
            }
        }
        return true;
    }
private:
    MadeUpKeyboardOptions m_options;
};

//  The shortest way, over keys that type only.
class Test_CodeKeyPath : public UnitTest{
public:
    explicit Test_CodeKeyPath(Layout layout)
        : UnitTest(std::format("PokemonLZA::GiftCode - ways between the keys {}", (size_t)layout))
        , m_layout(layout)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        constexpr size_t KEYS = CODE_KEY_ROWS * CODE_KEY_COLS;
        for (size_t c = 0; c < KEYS * KEYS; c++){
            const CodeKey from{c / KEYS / CODE_KEY_COLS, c / KEYS % CODE_KEY_COLS};
            const CodeKey to{c % KEYS / CODE_KEY_COLS, c % KEYS % CODE_KEY_COLS};
            if (code_keys(m_layout)[to.row][to.col] == '.'){
                continue;
            }
            CodeKey at = from;
            const std::vector<Button> path = code_key_path(m_layout, from, to);
            const bool island = from == CodeKey{3, 9} && m_layout != Layout::AZERTY;
            if (island){
                if (path != std::vector<Button>{BUTTON_UP}){
                    return std::format("no step up from {}", to_string(from));
                }
                continue;
            }
            for (const Button step : path){
                at.col += step == BUTTON_RIGHT ? 1 : step == BUTTON_LEFT ? (size_t)-1 : 0;
                at.row += step == BUTTON_DOWN ? 1 : step == BUTTON_UP ? (size_t)-1 : 0;
                if (at.row >= CODE_KEY_ROWS || at.col >= CODE_KEY_COLS || code_keys(m_layout)[at.row][at.col] == '.'){
                    return std::format("from {} to {} over {}", to_string(from), to_string(to), to_string(at));
                }
            }
            if (at != to){
                return std::format("from {} to {} ends on {}", to_string(from), to_string(to), to_string(at));
            }
            if (path.size() > 9 + 3 + 6){
                return std::format("from {} to {} takes {} presses", to_string(from), to_string(to), path.size());
            }
        }
        return true;
    }
private:
    Layout m_layout;
};


//  `expected`: what ends up in the field. Without a field that can be read, a
//  lost press gives a wrong code.
class Test_TypeCode : public UnitTest{
public:
    Test_TypeCode(const std::string& name, const MadeUpKeyboardOptions& keyboard, std::string code = "ENJ0YH0L1DAYS")
        : UnitTest(std::format("PokemonLZA::GiftCode - type: {}", name))
        , m_keyboard(keyboard)
        , m_code(std::move(code))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        MadeUpKeyboard keyboard(m_keyboard);
        const std::optional<std::string> problem = type_gift_code({
            .press = [&](Button button, Milliseconds, Milliseconds){
                scope.throw_if_cancelled();
                keyboard.press(button);
            },
            .wait = [](Milliseconds){},
            .frame = [&]{ return VideoSnapshot(keyboard.frame(), current_time()); },
            .find_gift = [](const ImageViewRGB32&) -> std::optional<size_t>{ return std::nullopt; },
            .log = [&](const std::string& line){ logger.log(line); },
        }, m_code);
        if (!keyboard.wrong_press().empty()){
            return keyboard.wrong_press();
        }
        if (problem){
            return *problem;
        }
        if (keyboard.text() != m_code){
            return std::format("typed {}", keyboard.text());
        }
        return true;
    }
private:
    MadeUpKeyboardOptions m_keyboard;
    std::string m_code;
};


//  A cursor that does not read, and that is not on the "1": it ends soon.
class Test_CursorElsewhere : public UnitTest{
public:
    Test_CursorElsewhere()
        : UnitTest("PokemonLZA::GiftCode - type: a cursor that is not where it is taken to be")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        MadeUpKeyboard keyboard({.switch2 = true, .cursor_shows = false, .start = {2, 8}});
        size_t presses = 0;
        const std::optional<std::string> problem = type_gift_code({
            .press = [&](Button button, Milliseconds, Milliseconds){
                presses++;
                keyboard.press(button);
            },
            .wait = [](Milliseconds){},
            .frame = [&]{ return VideoSnapshot(keyboard.frame(), current_time()); },
            .find_gift = [](const ImageViewRGB32&) -> std::optional<size_t>{ return std::nullopt; },
            .log = [&](const std::string& line){ logger.log(line); },
        }, "ENJ0YH0L1DAYS");
        if (!problem || !keyboard.text().empty()){
            return std::format("typed {}", keyboard.text());
        }
        if (presses > 10){
            return std::format("{} presses", presses);
        }
        return true;
    }
};


class Test_GiftCodes : public UnitTest{
public:
    Test_GiftCodes()
        : UnitTest("PokemonLZA::GiftCode - the codes")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace std::chrono;
        const std::vector<std::string> codes = split_gift_codes(" cele-brat e30th, ENJOYHOLIDAYS;\r\nprepar1ng,, CELEBRATE30TH ");
        if (codes != std::vector<std::string>{code_for_xerneas().code, code_for_yveltal().code, code_for_items().code}){
            return "the codes of a text";
        }
        if (split_gift_codes("ABCD\xEF\xBC\x8C" "EFGH\xE3\x80\x81PREPAR1NG") != std::vector<std::string>{"ABCD", "EFGH", "PREPAR1NG"}){
            return "the codes between the commas of other keyboards";
        }
        if (!split_gift_codes("").empty() || !split_gift_codes(" , ").empty()){
            return "codes in a text without one";
        }
        for (const GiftCode& code : {code_for_xerneas(), code_for_yveltal(), code_for_items()}){
            if (gift_code_problem(code.code) || normalize_gift_code(code.code) != code.code){
                return "a problem with " + code.code;
            }
        }
        for (const std::string bad : {"", "ABC!", "ZEBRA", "ABCDEFGHJKLMNPQRS"}){
            if (!gift_code_problem(bad)){
                return std::format("no problem with \"{}\"", bad);
            }
        }
        //  Whole characters only in what is told.
        const std::optional<std::string> foreign = gift_code_problem(normalize_gift_code("ABC\xC3\xA9"));
        if (!foreign || std::any_of(foreign->begin(), foreign->end(), [](char ch){ return (unsigned char)ch >= 0x80; })){
            return "a character that is not of the keyboard";
        }
        const sys_days xerneas_end(code_for_xerneas().last_day);
        if (gift_code_is_over(code_for_xerneas(), xerneas_end + days(2)) || !gift_code_is_over(code_for_xerneas(), xerneas_end + days(3))){
            return "when a code is over";
        }
        if (tell_day(code_for_xerneas().last_day) != "7 January 2027" || tell_day(code_for_items().last_day) != "31 March 2027"){
            return "how a day is told";
        }
        return true;
    }
};


struct RoundCase{
    std::string name;
    //  Nothing: it throws.
    std::vector<std::optional<GiftOutcome>> gifts;
    size_t tried;
    size_t received;
    size_t failed;
    bool not_unlocked;
};

const RoundCase ROUND_CASES[] = {
    {"all received", {GiftOutcome::RECEIVED, GiftOutcome::RECEIVED, GiftOutcome::RECEIVED}, 3, 3, 0, false},
    {"one fails", {GiftOutcome::FAILED, GiftOutcome::RECEIVED, std::nullopt, GiftOutcome::RECEIVED}, 4, 2, 2, false},
    {"two fail in a row", {GiftOutcome::RECEIVED, std::nullopt, GiftOutcome::NOT_LISTED, GiftOutcome::RECEIVED}, 3, 1, 2, false},
    {"used before", {GiftOutcome::FAILED, GiftOutcome::RECEIVED_BEFORE, GiftOutcome::FAILED, GiftOutcome::CODE_REFUSED, GiftOutcome::FAILED}, 5, 0, 3, false},
    {"no Link Play", {GiftOutcome::NOT_UNLOCKED, GiftOutcome::RECEIVED}, 1, 0, 0, true},
};

class Test_GiftRound : public UnitTest{
public:
    explicit Test_GiftRound(const RoundCase& test)
        : UnitTest(std::format("PokemonLZA::GiftCode - one after the other: {}", test.name))
        , m_test(test)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t tried = 0, told = 0;
        bool has_picture = false;
        std::vector<GiftToClaim> gifts;
        for (const std::optional<GiftOutcome> outcome : m_test.gifts){
            gifts.push_back({
                .name = "the code PREPAR1NG",
                .claim = [&tried, &has_picture, outcome]{
                    tried++;
                    if (!outcome){
                        throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "the overworld does not show");
                    }
                    ClaimedGift gift;
                    gift.claim.outcome = *outcome;
                    if (gift.failed()){
                        gift.claim.frame = VideoSnapshot(ImageRGB32(1, 1), current_time());
                        has_picture = true;
                    }
                    return gift;
                },
                .tell = [](const ClaimedGift& gift){ return tell_code_gift(gift, "PREPAR1NG", ""); },
            });
        }
        const GiftRound round = claim_gifts(gifts, [&](const ClaimedGift&, const std::string& line){
            told += !line.empty() && tried == told + 1 ? 1 : 0;
        });
        if (tried != m_test.tried || round.told.size() != tried || told != tried){
            return std::format("tried {}, told of {}, in time of {}", tried, round.told.size(), told);
        }
        if (round.not_tried.size() != (round.not_unlocked ? 0 : gifts.size() - tried)){
            return std::format("{} named that it did not try", round.not_tried.size());
        }
        if ((bool)round.frame != has_picture){
            return "the picture of a failure got lost";
        }
        if (round.received != m_test.received || round.failed != m_test.failed || round.not_unlocked != m_test.not_unlocked){
            return std::format("received {}, failed {}", round.received, round.failed);
        }
        return true;
    }
private:
    const RoundCase& m_test;
};

} // namespace


void add_tests_GiftCode(UnitTestDatabase& database){
    for (const Layout layout : {Layout::QWERTY, Layout::QWERTZ, Layout::AZERTY}){
        for (const bool switch2 : {false, true}){
            const std::string name = std::format("{} on a Switch{}", (size_t)layout, switch2 ? " 2" : "");
            database.add<Test_ReadCodeKeyboard>(name, MadeUpKeyboardOptions{.switch2 = switch2, .layout = layout});
            database.add<Test_TypeCode>(name, MadeUpKeyboardOptions{.switch2 = switch2, .layout = layout});
        }
        database.add<Test_CodeKeyPath>(layout);
    }
    database.add<Test_ReadCodeKeyboard>("without a cursor", MadeUpKeyboardOptions{.switch2 = true, .cursor_shows = false});
    database.add<Test_ReadCodeKeyboard>("without a field", MadeUpKeyboardOptions{.field_shows = false});

    database.add<Test_TypeCode>("without a cursor", MadeUpKeyboardOptions{.switch2 = true, .cursor_shows = false});
    database.add<Test_TypeCode>("without a field", MadeUpKeyboardOptions{.field_shows = false});
    database.add<Test_TypeCode>("without both", MadeUpKeyboardOptions{.switch2 = true, .cursor_shows = false, .field_shows = false});
    database.add<Test_TypeCode>("16 characters", MadeUpKeyboardOptions{}, "1AP9MXL0QWERTY77");
    database.add<Test_TypeCode>("from a key in the middle", MadeUpKeyboardOptions{.start = {2, 6}});
    database.add<Test_TypeCode>("from a key that types nothing", MadeUpKeyboardOptions{.start = {3, 8}});
    database.add<Test_TypeCode>("over what was typed before", MadeUpKeyboardOptions{.text = "ABCDE"});
    database.add<Test_TypeCode>("with a slow field", MadeUpKeyboardOptions{.slow_field = 8});
    //  Whichever press does not arrive, the code is right.
    for (size_t press = 1; press <= 60; press += 1){
        database.add<Test_TypeCode>(std::format("press {} gets lost", press), MadeUpKeyboardOptions{.switch2 = press % 2 == 0, .lost_press = press});
    }
    database.add<Test_CursorElsewhere>();
    database.add<Test_GiftCodes>();
    for (const RoundCase& test : ROUND_CASES){
        database.add<Test_GiftRound>(test);
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
