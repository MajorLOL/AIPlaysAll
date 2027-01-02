/*  PokemonLZA - Mystery Gift Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  On the pictures of dayfine's GamePilot: its own captures of a Switch, with
 *  everything that its readers do not look at made grey. The claim is played
 *  against a made-up game that shows them.
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Language.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_MysteryGiftScreens.h"
#include "PokemonLZA_GiftClaim.h"
#include "PokemonLZA_GiftCode_Tests.h"
#include "PokemonLZA_MysteryGift_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;

namespace{

using Kind = GiftScreen::Kind;
using Text = GiftScreen::Text;

std::string picture(const std::string& name){
    if (name.starts_with("NintendoSwitch/")){
        return name + ".png";
    }
    return std::format("PokemonLZA/{}{}.png", name.find('/') == std::string::npos ? "MysteryGift/" : "", name);
}


struct ScreenCase{
    std::string file;
    GiftScreen expected;
};

//  Not GamePilot's main menus of 360 lines: too small for MainMenuDetector.
const ScreenCase SCREEN_CASES[] = {
    {"menu-six-rows-cursor-on-1",            {.kind = Kind::MAIN_MENU, .row = 0}},
    {"menu-six-rows-cursor-on-6",            {.kind = Kind::MAIN_MENU, .row = 5}},
    {"MainMenuDetector/french_main_menu_True", {.kind = Kind::MAIN_MENU, .row = 0}},
    {"MainMenuDetector/mac_main_menu_True",    {.kind = Kind::MAIN_MENU, .row = 0}},
    {"gift-menu-ja-360p",                    {.kind = Kind::GIFT_MENU}},
    {"gift-menu-ja-connected-message-360p",  {.kind = Kind::GIFT_MENU, .text = Text::LINE}},
    {"gift-menu-ja-report-question-360p",    {.kind = Kind::GIFT_MENU, .text = Text::YES}},
    {"gift-list-cursor-on-1",                {.kind = Kind::GIFT_LIST, .row = 0}},
    {"gift-list-fr-cursor-on-1",             {.kind = Kind::GIFT_LIST, .row = 0}},
    {"gift-list-zh-hans-cursor-on-1",        {.kind = Kind::GIFT_LIST, .row = 0}},
    {"gift-list-ja-after-claim-360p",        {.kind = Kind::GIFT_LIST, .row = 0}},
    {"gift-list-dimmed",                     {}},
    {"gift-list-ja-choose-prompt-360p",      {.kind = Kind::GIFT_LIST, .text = Text::LINE, .row = 0}},
    {"gift-list-ja-question-opening-360p",   {.kind = Kind::GIFT_LIST, .text = Text::LINE, .row = 0}},
    {"gift-list-ja-stop-receiving",          {.kind = Kind::GIFT_LIST, .text = Text::LINE, .row = 0}},
    {"gift-list-ja-stop-receiving-yes-360p", {.kind = Kind::GIFT_LIST, .text = Text::YES, .row = 0}},
    {"gift-list-ja-stop-receiving-no-360p",  {.kind = Kind::GIFT_LIST, .text = Text::NO, .row = 0}},
    {"card-vivillon-ja",                     {.kind = Kind::GIFT_CARD, .text = Text::LINE}},
    {"card-vivillon-ja-360p",                {.kind = Kind::GIFT_CARD, .text = Text::LINE}},
    {"card-item-ja-360p",                    {.kind = Kind::GIFT_CARD}},
    {"claim-white-fade",                     {}},
    {"NintendoSwitch/CheckOnlineDetector/French_whiteBackground_True", {}},
    {"NintendoSwitch/UpdateMenuDetector/English_White_2_True",         {}},
    {"gift-received-before-ja-360p",         {.kind = Kind::NOTICE}},
    {"gift-received-before-zh-hans",         {.kind = Kind::NOTICE}},
    {"code-used-before-ja-360p",             {.kind = Kind::NOTICE}},
    {"code-used-before-zh-hans-360p",        {.kind = Kind::NOTICE}},
    {"code-used-before-zh-hans-2-360p",      {.kind = Kind::NOTICE}},
    {"plza-code-dark-cursor-on-1",           {.kind = Kind::CODE_KEYBOARD}},
};

class Test_GiftScreen : public ImageUnitTest{
public:
    explicit Test_GiftScreen(const ScreenCase& test)
        : ImageUnitTest(std::format("PokemonLZA::MysteryGift - screen {}", test.file), {picture(test.file)})
        , m_expected(test.expected)
    {}
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        //  No capture card gives the program less than 720 lines.
        const ImageRGB32& image = images[0];
        const GiftScreen read = read_gift_screen(image.height() < 720 ? image.scale_to(1280, 720) : image.copy());
        if (read != m_expected){
            return std::format("expected \"{}\", read \"{}\"", to_string(m_expected), to_string(read));
        }
        return true;
    }
private:
    GiftScreen m_expected;
};


struct ListCase{
    std::string file;
    Language language;
    size_t gifts;
    std::optional<size_t> vivillon;
};

const ListCase LIST_CASES[] = {
    {"gift-list-cursor-on-1",         Language::English,           4, 3},
    {"gift-list-fr-cursor-on-1",      Language::French,            4, 3},
    {"gift-list-ja-stop-receiving",   Language::Japanese,          4, 3},
    {"gift-list-ja-after-claim-360p", Language::Japanese,          3, std::nullopt},
    {"gift-list-zh-hans-cursor-on-1", Language::ChineseSimplified, 4, 3},
};

//  The picture with a gift's row as it is when selected: dark on white.
ImageRGB32 with_row_selected(const ImageRGB32& image, size_t row){
    ImageRGB32 ret = image.copy();
    const double scale = (double)image.height() / 1080;
    const size_t top = (size_t)((302 + 84 * (double)row) * scale);
    for (size_t y = top; y < top + (size_t)(62 * scale); y++){
        for (size_t x = (size_t)(576 * scale); x < (size_t)(1320 * scale); x++){
            const Color pixel(image.pixel(x, y));
            const bool text = pixel.red() > 0x90 && pixel.green() > 0x90 && pixel.blue() > 0x90;
            ret.pixel(x, y) = text ? 0xff202028 : 0xfffdfdfd;
        }
    }
    return ret;
}

class Test_FindVivillon : public ImageUnitTest{
public:
    explicit Test_FindVivillon(const ListCase& test)
        : ImageUnitTest(std::format("PokemonLZA::MysteryGift - the Vivillon in {}", test.file), {picture(test.file)})
        , m_test(test)
    {
        m_memory += PADDLE_OCR_SINGLE_LINE_MEMORY_ESTIMATE;
    }
    virtual UnitTestResult run_on_images(Logger& logger, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        for (size_t row = 0; row < GIFT_LIST_ROWS; row++){
            if (gift_row_is_filled(images[0], row) != (row < m_test.gifts)){
                return std::format("row {} reads as {}", row + 1, row < m_test.gifts ? "empty" : "filled");
            }
        }
        const auto name = [](std::optional<size_t> row){
            return row ? std::format("row {}", *row + 1) : std::string("no row");
        };
        const std::optional<size_t> found = find_vivillon_gift(logger, m_test.language, images[0]);
        if (found != m_test.vivillon){
            return std::format("expected the Vivillon in {}, found it in {}", name(m_test.vivillon), name(found));
        }
        if (found){
            const std::optional<size_t> selected = find_vivillon_gift(logger, m_test.language, with_row_selected(images[0], *found));
            if (selected != found){
                return std::format("once its row is selected, found it in {}", name(selected));
            }
        }
        return true;
    }
private:
    const ListCase& m_test;
};


struct NameCase{
    std::string text;
    Language language;
    bool is_vivillon;
};

const NameCase NAME_CASES[] = {
    {"Vivillon (Poké Ball Pattern) Gift", Language::English, true},
    {"Vivillon (Pokéball-Muster)", Language::German, true},
    {"Prismillon (Motif Poké Ball)", Language::French, true},
    {"ボールのもようの ビビヨン", Language::Japanese, true},
    {"球球花纹的彩粉蝶", Language::ChineseSimplified, true},
    {"球球花紋的彩粉蝶", Language::ChineseTraditional, true},
    {"볼 모양 비비용", Language::Korean, true},
    {"Vivi11on (Poke Bal1 Pattern)", Language::English, true},
    {"ボールのもようの ビビヨソ", Language::Japanese, true},
    {"Shine Bright like a Gemstone", Language::English, false},
    {"Special distortion detected!", Language::English, false},
    {"Virizion Gift", Language::English, false},
    {"彩虹的礼物", Language::ChineseSimplified, false},
    {"蝶结熊", Language::ChineseSimplified, false},
    {"ビリジオン", Language::Japanese, false},
};

class Test_VivillonName : public UnitTest{
public:
    explicit Test_VivillonName(const NameCase& test)
        : UnitTest(std::format("PokemonLZA::MysteryGift - the name {}", test.text))
        , m_test(test)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::optional<double> likeness = likeness_to_vivillon(m_test.language, m_test.text);
        if (likeness.has_value() != m_test.is_vivillon){
            return likeness ? std::format("taken for a Vivillon ({:.2f})", *likeness) : std::string("not taken for a Vivillon");
        }
        return true;
    }
private:
    const NameCase& m_test;
};


//  The keyboard of a Switch, as GamePilot has it.
class Test_RealCodeKeyboard : public ImageUnitTest{
public:
    Test_RealCodeKeyboard()
        : ImageUnitTest("PokemonLZA::MysteryGift - the keyboard for a code", {picture("plza-code-dark-cursor-on-1")})
    {}
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        //  The field is grey in the picture.
        const CodeKeyboard expected{.layout = CodeKeyboard::Layout::QWERTY, .cursor = CodeKey{0, 0}, .typed = {}};
        for (const size_t height : {1080, 720, 360}){
            if (read_code_keyboard(images[0].scale_to(height * 16 / 9, height)) != expected){
                return std::format("read something else with {} lines", height);
            }
        }
        return true;
    }
};


enum class CodeAnswer{
    GIFT,
    USED_BEFORE,
    //  A line in the gift menu, and back to that menu.
    REFUSED,
    //  The same, and back to the keyboard.
    REFUSED_ON_KEYBOARD,
    //  The keyboard does not close.
    NONE,
};

//  The game between the overworld and the gift, with what can go wrong.
struct MadeUpOptions{
    size_t start_row = 0;
    bool has_link_play = true;
    //  The gift is the last of this many; 0: not listed.
    size_t gift_row = 3;
    bool gift_listed = true;
    bool received_before = false;
    //  A console without a linked account: a screen of the console itself,
    //  which B may not close.
    bool console_asks = false;
    bool console_stays = false;
    //  A question that nobody has seen yet, after the choice.
    bool asks_on_no = false;
    //  The main menu shows only after this many looks on the way back.
    size_t slow_return = 0;
    //  The first connection asks whether the game may save.
    bool asks_to_save = false;
    //  This press does not arrive (from 1).
    size_t lost_press = 0;
    //  The game answers A in the list only after this many looks.
    size_t slow_looks = 0;
    //  The code that is asked for; empty: the gift of the list.
    std::string code = {};
    CodeAnswer answer = CodeAnswer::GIFT;
    MadeUpKeyboardOptions keyboard = {};
    //  The selected second row of the gift menu looks different than measured.
    bool second_row_reads = true;
    //  The gift menu shows without a word for this many looks after the code.
    size_t slow_answer = 0;
    //  Then a line, and that many looks without a word again.
    bool line_first = false;
};

//  The pictures of the game, and those that are made of them once.
class MadeUpPictures{
public:
    using Picture = std::shared_ptr<const ImageRGB32>;

    explicit MadeUpPictures(const std::vector<ImageRGB32>& images)
        : m_images(images)
        , m_black(192, 108)
    {
        m_black.fill(0xff000000);
    }

    Picture black(){
        return made({m_images.size(), 0}, [&]{ return m_black.copy(); });
    }
    Picture image(size_t number){
        return made({number, 0}, [&]{ return m_images[number].copy(); });
    }

    //  Rows of a list, in pixels of a 1080p frame.
    struct Rows{
        double top, pitch, height, left, right;
    };
    //  With the row of the cursor and another one exchanged: the cursor there.
    Picture with_cursor_on(size_t number, size_t cursor, size_t row, const Rows& rows){
        return made({number, row + 1}, [&]{ return with_rows_exchanged(m_images[number], cursor, row, rows); });
    }

private:
    Picture made(std::pair<size_t, size_t> key, const std::function<ImageRGB32()>& make){
        Picture& picture = m_made[key];
        if (!picture){
            picture = std::make_shared<const ImageRGB32>(make());
        }
        return picture;
    }

    static ImageRGB32 with_rows_exchanged(const ImageRGB32& image, size_t from, size_t to, const Rows& rows){
        ImageRGB32 ret = image.copy();
        const double scale = (double)image.height() / 1080;
        const auto line = [&](size_t row, size_t y){ return (size_t)((rows.top + rows.pitch * (double)row) * scale) + y; };
        for (size_t y = 0; y < (size_t)(rows.height * scale); y++){
            for (size_t x = (size_t)(rows.left * scale); x < (size_t)(rows.right * scale); x++){
                ret.pixel(x, line(from, y)) = image.pixel(x, line(to, y));
                ret.pixel(x, line(to, y)) = image.pixel(x, line(from, y));
            }
        }
        return ret;
    }

    const std::vector<ImageRGB32>& m_images;
    ImageRGB32 m_black;
    std::map<std::pair<size_t, size_t>, Picture> m_made;
};

class MadeUpGame{
public:
    enum class State{
        OVERWORLD,
        MAIN_MENU,
        LINK_PLAY,
        OTHER_OPTION,
        GIFT_MENU,
        CONNECTED,
        ASKS_TO_SAVE,
        CONSOLE_ASKS,
        CHOOSE_PROMPT,
        LIST,
        CARD,
        NOTICE,
        ASKS_ON_NO,
        ASKS_ON_YES,
        STOP_RECEIVING,
        DISCONNECT,
        BATTERY_WARNING,
        KEYBOARD,
        LINE_FIRST,
        REFUSED,
    };

    static std::vector<std::string> pictures(){
        std::vector<std::string> ret;
        for (const std::string name : {
            "menu-six-rows-cursor-on-6", "gift-menu-ja-360p", "gift-menu-ja-connected-message-360p", "gift-menu-ja-report-question-360p",
            "gift-list-ja-choose-prompt-360p", "gift-list-zh-hans-cursor-on-1", "card-vivillon-ja-360p", "gift-received-before-ja-360p",
            "gift-list-ja-stop-receiving-yes-360p", "gift-list-ja-stop-receiving-no-360p",
            "NintendoSwitch/CheckOnlineDetector/French_whiteBackground_True",
        }){
            ret.emplace_back(picture(name));
        }
        return ret;
    }

    MadeUpGame(const MadeUpOptions& options, MadeUpPictures& pictures)
        : m_options(options)
        , m_pictures(pictures)
        , m_keyboard(options.keyboard)
        , m_row(options.start_row)
    {}

    void press(Button button){
        m_presses++;
        if (m_presses == m_options.lost_press){
            return;
        }
        //  A game that fades does not take a press.
        if (m_fade > 0){
            return;
        }
        const State before = m_state;
        answer(button);
        if (m_state != before){
            m_fade = m_state == State::MAIN_MENU ? 2 + m_options.slow_return : 2;
        }
    }

    VideoSnapshot frame(){
        if (m_wait_answer > 0 && --m_wait_answer == 0){
            if (m_options.line_first && !m_line_said){
                m_line_said = true;
                m_state = State::LINE_FIRST;
            }else{
                answer_code();
            }
        }
        if (m_wait_card > 0 && --m_wait_card == 0){
            m_state = m_options.asks_on_no ? State::ASKS_ON_NO : m_options.received_before ? State::NOTICE : State::CARD;
            m_received = m_state == State::CARD;
        }
        if (m_fade > 0){
            m_fade--;
            return snapshot(m_pictures.black());
        }
        if (m_state == State::KEYBOARD){
            return VideoSnapshot(m_keyboard.frame(), current_time());
        }
        return snapshot(shown());
    }

    std::optional<size_t> find_gift() const{
        return m_state == State::LIST && gift_is_listed() ? std::optional<size_t>(m_options.gift_row) : std::nullopt;
    }

    State state() const{ return m_state; }
    bool received() const{ return m_received; }
    //  How often PLUS sent a code.
    size_t codes() const{ return m_codes; }
    //  A press that would have done something else than was asked.
    const std::string& wrong_press() const{
        return m_wrong_press.empty() ? m_keyboard.wrong_press() : m_wrong_press;
    }

private:
    static VideoSnapshot snapshot(MadeUpPictures::Picture picture){
        VideoSnapshot ret;
        ret.frame = std::move(picture);
        ret.timestamp = current_time();
        return ret;
    }

    //  PLUS on the keyboard.
    void take_code(){
        if (m_options.answer == CodeAnswer::NONE){
            return;
        }
        m_codes++;
        if (m_keyboard.text() != m_options.code){
            m_wrong_press = std::format("the code {}", m_keyboard.text());
        }
        m_wait_answer = m_options.slow_answer;
        if (m_wait_answer > 0){
            m_state = State::GIFT_MENU;
        }else{
            answer_code();
        }
    }

    void answer_code(){
        const bool right = m_keyboard.text() == m_options.code;
        m_state = right && m_options.answer == CodeAnswer::GIFT ? State::LIST
            : right && m_options.answer == CodeAnswer::USED_BEFORE ? State::NOTICE
            : State::REFUSED;
        m_selected = m_options.gift_row;
    }

    bool gift_is_listed() const{
        return m_options.gift_listed && !m_received;
    }

    size_t rows() const{
        return m_options.has_link_play ? MAIN_MENU_ROWS : MAIN_MENU_ROWS - 1;
    }

    void answer(Button button){
        switch (m_state){
        case State::OVERWORLD:
            return;
        case State::MAIN_MENU:
            if (button == BUTTON_DOWN){
                m_row = (m_row + 1) % rows();
            }else if (button == BUTTON_A && m_row == LINK_PLAY_ROW){
                m_state = State::LINK_PLAY;
                m_column = m_line = 0;
            }else if (button == BUTTON_B){
                m_state = State::OVERWORLD;
            }else{
                m_wrong_press = "a press in the main menu";
            }
            return;
        case State::LINK_PLAY:
            if (button == BUTTON_RIGHT){
                m_column++;
            }else if (button == BUTTON_DOWN){
                m_line++;
            }else if (button == BUTTON_A){
                m_state = m_column == 2 && m_line == 1 ? State::GIFT_MENU : State::OTHER_OPTION;
            }else if (button == BUTTON_B){
                m_state = State::MAIN_MENU;
            }
            return;
        case State::OTHER_OPTION:
            if (button == BUTTON_B){
                m_state = State::LINK_PLAY;
            }else{
                m_wrong_press = "A in another option of Link Play";
            }
            return;
        case State::GIFT_MENU:
            if (button == BUTTON_DOWN){
                m_menu_row = (m_menu_row + 1) % GIFT_MENU_ROWS;
            }else if (button == BUTTON_UP){
                m_menu_row = (m_menu_row + GIFT_MENU_ROWS - 1) % GIFT_MENU_ROWS;
            }else if (button == BUTTON_A && (m_menu_row == WITH_CODE_ROW) != !m_options.code.empty()){
                m_wrong_press = "A on another row of the gift menu";
            }else if (button == BUTTON_A && m_menu_row == WITH_CODE_ROW){
                m_state = m_options.console_asks ? State::CONSOLE_ASKS : State::BATTERY_WARNING;
            }else if (button == BUTTON_A){
                m_state = m_options.console_asks ? State::CONSOLE_ASKS : m_options.asks_to_save ? State::ASKS_TO_SAVE : State::CONNECTED;
            }else if (button == BUTTON_B){
                m_state = State::DISCONNECT;
            }
            return;
        case State::BATTERY_WARNING:
            m_state = button == BUTTON_A ? State::KEYBOARD : State::GIFT_MENU;
            return;
        case State::KEYBOARD:
            if (button == BUTTON_PLUS){
                take_code();
            }else if (button == BUTTON_X){
                m_state = State::GIFT_MENU;
            }else{
                m_keyboard.press(button);
            }
            return;
        case State::LINE_FIRST:
            m_state = State::GIFT_MENU;
            m_wait_answer = m_options.slow_answer;
            return;
        case State::REFUSED:
            m_state = m_options.answer == CodeAnswer::REFUSED_ON_KEYBOARD ? State::KEYBOARD : State::GIFT_MENU;
            return;
        case State::ASKS_TO_SAVE:
            m_state = button == BUTTON_A ? State::CONNECTED : State::GIFT_MENU;
            return;
        case State::CONSOLE_ASKS:
            if (button != BUTTON_B){
                m_wrong_press = "a press on a screen of the console";
            }else if (!m_options.console_stays){
                m_state = State::GIFT_MENU;
            }
            return;
        case State::CONNECTED:
            m_state = State::CHOOSE_PROMPT;
            return;
        case State::CHOOSE_PROMPT:
            m_state = State::LIST;
            m_selected = 0;
            return;
        case State::LIST:
            if (button == BUTTON_DOWN){
                m_selected++;
            }else if (button == BUTTON_UP && m_selected > 0){
                m_selected--;
            }else if (button == BUTTON_B){
                m_state = State::STOP_RECEIVING;
            }else if (button == BUTTON_A && m_wait_card == 0){
                if (!gift_is_listed() || m_selected != m_options.gift_row){
                    m_wrong_press = "A on another gift";
                }
                m_wait_card = 3 + m_options.slow_looks;
            }
            return;
        case State::CARD:
        case State::NOTICE:
            m_state = !m_options.code.empty() && m_options.answer == CodeAnswer::USED_BEFORE ? State::GIFT_MENU : State::LIST;
            m_selected = 0;
            return;
        case State::ASKS_ON_NO:
            if (button == BUTTON_UP){
                m_state = State::ASKS_ON_YES;
            }else{
                m_state = State::LIST;
            }
            return;
        case State::ASKS_ON_YES:
            if (button == BUTTON_A){
                m_wrong_press = "Yes to a question that the program does not know";
            }
            m_state = State::LIST;
            return;
        case State::STOP_RECEIVING:
            m_state = button == BUTTON_A ? State::GIFT_MENU : State::LIST;
            return;
        case State::DISCONNECT:
            m_state = button == BUTTON_A ? State::MAIN_MENU : State::GIFT_MENU;
            return;
        }
    }

    MadeUpPictures::Picture shown() const{
        switch (m_state){
        case State::MAIN_MENU:
            return m_pictures.with_cursor_on(0, 5, m_row, {259, 126.36, 54, 115, 614});
        case State::OVERWORLD:
        case State::LINK_PLAY:
        case State::OTHER_OPTION:
            return m_pictures.black();
        case State::CONSOLE_ASKS:
            return m_pictures.image(10);
        case State::GIFT_MENU:
            return m_menu_row != 0 && !m_options.second_row_reads
                ? m_pictures.black()
                : m_pictures.with_cursor_on(1, 0, m_menu_row, {341, 142, 112, 540, 1560});
        case State::CONNECTED:
        case State::LINE_FIRST:
        case State::REFUSED:
            return m_pictures.image(2);
        case State::ASKS_TO_SAVE:
        case State::DISCONNECT:
            return m_pictures.image(3);
        case State::CHOOSE_PROMPT:
            return m_pictures.image(4);
        case State::LIST:
            return m_pictures.with_cursor_on(5, 0, std::min(m_selected, GIFT_LIST_ROWS - 1), {302, 84, 62, 576, 1320});
        case State::CARD:
            return m_pictures.image(6);
        case State::NOTICE:
        case State::BATTERY_WARNING:
            return m_pictures.image(7);
        case State::KEYBOARD:
            break;
        case State::ASKS_ON_NO:
            return m_pictures.image(9);
        case State::ASKS_ON_YES:
        case State::STOP_RECEIVING:
            return m_pictures.image(8);
        }
        return m_pictures.black();
    }

    const MadeUpOptions& m_options;
    MadeUpPictures& m_pictures;
    MadeUpKeyboard m_keyboard;
    State m_state = State::MAIN_MENU;
    size_t m_menu_row = 0;
    size_t m_codes = 0;
    size_t m_row;
    size_t m_column = 0;
    size_t m_line = 0;
    size_t m_selected = 0;
    size_t m_presses = 0;
    size_t m_fade = 0;
    size_t m_wait_card = 0;
    size_t m_wait_answer = 0;
    bool m_line_said = false;
    bool m_received = false;
    std::string m_wrong_press;
};


struct ClaimCase{
    std::string name;
    MadeUpOptions game;
    GiftOutcome expected;
};

const ClaimCase CLAIM_CASES[] = {
    {"received", {}, GiftOutcome::RECEIVED},
    {"received, from Link Play itself", {.start_row = 5}, GiftOutcome::RECEIVED},
    {"received, from the middle of the menu", {.start_row = 3}, GiftOutcome::RECEIVED},
    {"received, the first gift of the list", {.gift_row = 0}, GiftOutcome::RECEIVED},
    {"received, after the question of the first time", {.asks_to_save = true}, GiftOutcome::RECEIVED},
    {"received, with a slow answer", {.slow_looks = 40}, GiftOutcome::RECEIVED},
    {"received before", {.received_before = true}, GiftOutcome::RECEIVED_BEFORE},
    {"not in the list", {.gift_listed = false}, GiftOutcome::NOT_LISTED},
    {"no Link Play yet", {.has_link_play = false}, GiftOutcome::NOT_UNLOCKED},
    {"no Link Play yet, from the last row", {.start_row = 4, .has_link_play = false}, GiftOutcome::NOT_UNLOCKED},
    {"the console asks something", {.console_asks = true}, GiftOutcome::FAILED},
    {"the console asks something and stays", {.console_asks = true, .console_stays = true}, GiftOutcome::FAILED},
    {"a question that opens on No", {.asks_on_no = true}, GiftOutcome::FAILED},
};

const std::string A_CODE = "CELEBRATE30TH";

const ClaimCase CODE_CASES[] = {
    {"received", {.code = A_CODE}, GiftOutcome::RECEIVED},
    {"received, on a Switch 2", {.code = A_CODE, .keyboard = {.switch2 = true}}, GiftOutcome::RECEIVED},
    {"received, on a keyboard that hardly reads", {.code = A_CODE, .keyboard = {.switch2 = true, .cursor_shows = false, .field_shows = false}}, GiftOutcome::RECEIVED},
    {"received, from a menu row that does not read", {.code = A_CODE, .second_row_reads = false}, GiftOutcome::RECEIVED},
    {"received, the only gift of its list", {.gift_row = 0, .code = A_CODE}, GiftOutcome::RECEIVED},
    {"received, with a slow answer", {.slow_looks = 40, .code = A_CODE}, GiftOutcome::RECEIVED},
    {"received, with a slow answer to the code", {.code = A_CODE, .slow_answer = 120}, GiftOutcome::RECEIVED},
    {"received, with a slow answer after a line", {.code = A_CODE, .slow_answer = 35, .line_first = true}, GiftOutcome::RECEIVED},
    {"used before", {.code = A_CODE, .answer = CodeAnswer::USED_BEFORE}, GiftOutcome::RECEIVED_BEFORE},
    {"used before, told after the choice", {.received_before = true, .code = A_CODE}, GiftOutcome::RECEIVED_BEFORE},
    {"refused", {.code = A_CODE, .answer = CodeAnswer::REFUSED}, GiftOutcome::CODE_REFUSED},
    {"refused, back on the keyboard", {.code = A_CODE, .answer = CodeAnswer::REFUSED_ON_KEYBOARD}, GiftOutcome::CODE_REFUSED},
    {"without an answer", {.code = A_CODE, .answer = CodeAnswer::NONE}, GiftOutcome::FAILED},
    {"with no Link Play yet", {.has_link_play = false, .code = A_CODE}, GiftOutcome::NOT_UNLOCKED},
    {"when the console asks something", {.console_asks = true, .code = A_CODE}, GiftOutcome::FAILED},
};

//  Claims one after the other: to load the pictures takes longer than a claim.
class Test_GiftClaim : public ImageUnitTest{
public:
    Test_GiftClaim(const std::string& name, std::vector<ClaimCase> cases)
        : ImageUnitTest(std::format("PokemonLZA::MysteryGift - claim: {}", name), MadeUpGame::pictures())
        , m_cases(std::move(cases))
    {
        m_memory = 2 * MadeUpGame::pictures().size() * MAX_TEST_IMAGE_RGB32_BYTES / 4;
    }
    virtual UnitTestResult run_on_images(Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images) const override{
        MadeUpPictures pictures(images);
        std::string failures;
        for (const ClaimCase& test : m_cases){
            const UnitTestResult result = claim(test, pictures, logger, scope);
            if (result.result != UnitTestResult::PASSED){
                failures += std::format("{}{}: {}", failures.empty() ? "" : "; ", test.name, result.message);
            }
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
private:
    static UnitTestResult claim(const ClaimCase& test, MadeUpPictures& pictures, Logger& logger, CancellableScope& scope){
        MadeUpGame game(test.game, pictures);
        const GiftConsole console{
            .press = [&](Button button, Milliseconds, Milliseconds){
                scope.throw_if_cancelled();
                game.press(button);
            },
            .wait = [](Milliseconds){},
            .frame = [&]{ return game.frame(); },
            .find_gift = [&](const ImageViewRGB32&){ return game.find_gift(); },
            .log = [&](const std::string& line){ logger.log(line); },
        };
        const GiftClaim claim = test.game.code.empty() ? claim_internet_gift(console) : claim_gift_with_code(console, test.game.code);
        if (!game.wrong_press().empty()){
            return std::format("wrong: {}", game.wrong_press());
        }
        if (claim.outcome != test.expected){
            return std::format("expected outcome {}, got {} ({})", (int)test.expected, (int)claim.outcome, claim.problem);
        }
        if (game.codes() > 1){
            return "the code was sent twice";
        }
        if (game.received() != (test.expected == GiftOutcome::RECEIVED)){
            return "the game does not agree on whether the gift was received";
        }
        if (claim.in_main_menu != (game.state() == MadeUpGame::State::MAIN_MENU)){
            return "it does not know whether it ended in the main menu";
        }
        if (claim.in_main_menu == test.game.console_stays){
            return claim.in_main_menu ? "it says that it left a screen that stays" : "it did not end in the main menu";
        }
        if ((claim.outcome == GiftOutcome::FAILED) == claim.problem.empty()){
            return "a problem without a failure, or a failure without a problem";
        }
        return true;
    }

    std::vector<ClaimCase> m_cases;
};

//  Claims that all end with the gift, twenty in a test.
void add_claims(UnitTestDatabase& database, const std::string& name, const std::vector<MadeUpOptions>& games, const std::function<std::string(const MadeUpOptions&)>& tell){
    constexpr size_t IN_A_TEST = 20;
    for (size_t first = 0; first < games.size(); first += IN_A_TEST){
        std::vector<ClaimCase> cases;
        for (size_t c = first; c < std::min(first + IN_A_TEST, games.size()); c++){
            cases.push_back({tell(games[c]), games[c], GiftOutcome::RECEIVED});
        }
        const std::string range = std::format("{}, {} to {}", name, cases.front().name, cases.back().name);
        database.add<Test_GiftClaim>(range, std::move(cases));
    }
}

} // namespace


void add_tests_MysteryGift(UnitTestDatabase& database){
    for (const ScreenCase& test : SCREEN_CASES){
        database.add<Test_GiftScreen>(test);
    }
    for (const ListCase& test : LIST_CASES){
        database.add<Test_FindVivillon>(test);
    }
    for (const ClaimCase& test : CLAIM_CASES){
        database.add<Test_GiftClaim>(test.name, std::vector<ClaimCase>{test});
    }
    for (const NameCase& test : NAME_CASES){
        database.add<Test_VivillonName>(test);
    }
    database.add<Test_RealCodeKeyboard>();
    for (const ClaimCase& test : CODE_CASES){
        database.add<Test_GiftClaim>("code " + test.name, std::vector<ClaimCase>{test});
    }
    std::vector<MadeUpOptions> late_menus, late_cards, late_cards_with_code, lost_presses, lost_presses_with_code;
    //  However late the main menu comes back, it is not closed.
    for (size_t looks = 1; looks <= 40; looks++){
        late_menus.push_back({.slow_return = looks});
    }
    //  However late the card comes, also while the program leaves.
    for (size_t looks = 100; looks <= 210; looks += 5){
        late_cards.push_back({.slow_looks = looks});
        late_cards_with_code.push_back({.slow_looks = looks, .code = A_CODE});
    }
    //  Whichever press does not arrive, the gift does, and no other one.
    for (size_t press = 1; press <= 24; press++){
        lost_presses.push_back({.lost_press = press});
    }
    for (size_t press = 1; press <= 100; press++){
        lost_presses_with_code.push_back({.lost_press = press, .code = A_CODE});
    }
    const auto menu_looks = [](const MadeUpOptions& game){ return std::format("after {} looks", game.slow_return); };
    const auto card_looks = [](const MadeUpOptions& game){ return std::format("after {} looks", game.slow_looks); };
    const auto lost_press = [](const MadeUpOptions& game){ return std::format("press {}", game.lost_press); };
    add_claims(database, "main menu back late", late_menus, menu_looks);
    add_claims(database, "card late", late_cards, card_looks);
    add_claims(database, "card late with a code", late_cards_with_code, card_looks);
    add_claims(database, "a press gets lost", lost_presses, lost_press);
    add_claims(database, "a press gets lost with a code", lost_presses_with_code, lost_press);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
