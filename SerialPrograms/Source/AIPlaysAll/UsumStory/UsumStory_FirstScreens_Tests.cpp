/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the tests of the screens before a new game begins
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Made-up screens for the language, the photo and the name. Where the real ones keep their
 *  cursor is not known, so these keep it at many different places, lose presses and are late.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <set>
#include <vector>
#include "UsumStory_FirstScreens.h"
#include "UsumStory_PretendGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


using Screen = FirstScreens::Screen;


//  What the three screens have in common: objects that point to each other, numbers that
//  change all the time, presses that come late or not at all.
class MadeUpScreen : public MadeUpWorld{
public:
    static constexpr uint32_t BASE = 0x6df000;
    static constexpr uint32_t TALK = 0x30400000;
    static constexpr uint32_t LOWER = 0x30401000;
    static constexpr uint32_t UPPER = 0x30402000;
    static constexpr uint32_t FRAME = 0x30403000;
    static constexpr uint32_t WIDGET = 0x30404000;
    static constexpr uint32_t WINDOW = 0x30405000;
    static constexpr uint32_t DEEP = 0x30406000;

    //  Where the cursor is, and how it counts.
    struct Spot{
        uint32_t address = UPPER + 0xac;
        bool byte = false;
        int from = 0;
    };

    MadeUpScreen(){
        pressed_now = [this](const UsumRng::Press& what, int hold_ms){
            presses++;
            if (lost.contains(presses)){
                return;
            }
            const std::string button = what.buttons.empty() ? "" : what.buttons[0];
            const int x = what.touch_x;
            const int y = what.touch_y;
            const bool pad = button == "DOWN" || button == "UP" || button == "RIGHT" || button == "LEFT";
            const double held = hold_ms + (uneven_ms > 0 ? std::fmod(presses * 37.7, uneven_ms) : 0);
            const int times = pad && again_ms > 0 ? std::max((int)std::ceil(held / again_ms), 1) : 1;
            for (int c = 0; c < times; c++){
                at(m_now + late_ms + c * again_ms, [this, button, x, y]{
                    if (x >= 0){
                        touched(x, y);
                    }else{
                        pushed(button);
                    }
                });
            }
        };
        frame();
    }

    virtual void pushed(const std::string& button) = 0;
    virtual void touched(int, int){}

    //  The objects of a screen with views. "upper" and so on: the classes.
    void views(const char* module, uint32_t upper, uint32_t lower, uint32_t own_frame, uint32_t listener){
        modules({{BASE, module}});
        if (on_the_screens){
            word(SCENES, TALK);
            word(SCENES + 4, LOWER);
            word(SCENES + 8, UPPER);
        }else{
            word(SCENES, TALK);
            word(SCENES + 4, 0);
        }
        word(TALK, 0x64787c);
        word(LOWER, BASE + lower);
        if (!unknown_classes){
            word(UPPER, BASE + upper);
            word(FRAME, BASE + own_frame);
            word(FRAME + 0x18, BASE + listener);
        }
        word(UPPER + 0x34, UPPER);
        word(UPPER + 0x8c, FRAME + 0x18);
        word(UPPER + 0xa8, WIDGET);
        word(UPPER + 0xb0, WINDOW);
        word(FRAME + 0x50, LOWER);
        word(FRAME + 0x54, UPPER);
        word(WIDGET, 0x648000);
        word(WIDGET + 0x10, DEEP);
        word(WINDOW, 0x648100);
        word(DEEP, 0x648200);
        //  And a lot that has nothing to do with it.
        for (uint32_t c = 0; c < 60; c++){
            const uint32_t other = 0x30500000 + 0x400 * c;
            word((c % 2 == 0 ? TALK : LOWER) + 0x94 + 4 * (c / 2), other);
            word(other, 0x649000 + 4 * c);
            word(other + 0x08, c);
            word(other + 0x0c, other + 0x100);
        }
    }
    void show(const Spot& spot, int value){
        const uint32_t number = (uint32_t)(value + spot.from);
        if (spot.byte){
            const uint32_t old = word(spot.address & ~3u);
            const uint32_t shift = 8 * (spot.address & 3);
            word(spot.address & ~3u, (old & ~(0xffu << shift)) | number << shift);
        }else{
            word(spot.address, number);
        }
    }

    int presses = 0;
    //  The numbers of the presses that do not arrive.
    std::set<int> lost;
    double late_ms = 80;
    //  While the D-pad is held the cursor goes on, each time after so long. (On a real 2DS: two
    //  places in 100 ms, three in 140.) 0: it does not.
    double again_ms = 0;
    //  The console may see it held for up to so much longer.
    double uneven_ms = 0;
    bool on_the_screens = true;
    bool unknown_classes = false;

private:
    void frame(){
        m_frames++;
        word(UPPER + 0xb4, m_frames % 50);
        word(WIDGET + 0x20, m_frames % 2);
        word(LOWER + 0x80, m_frames % 3);
        real(WIDGET + 0x24, (float)std::sin(m_frames * 0.1));
        at(m_now + 33, [this]{ frame(); });
    }
    uint32_t m_frames = 0;
};


//  ---- The language

class MadeUpLanguages : public MadeUpScreen{
public:
    enum class Stage{ LIST, KANA, QUESTION, SAVED, MESSAGE, GONE };
    enum class Writes{ AT_THE_END, WITH_THE_QUESTION, WITH_THE_CURSOR };
    struct Setup{
        Spot spot;
        int start = 0;
        bool around = false;
        Writes writes = Writes::AT_THE_END;
        int columns = 1;
        //  The cursor is a number that says nothing.
        bool hidden = false;
        bool nothing = false;
        //  So many languages are on the screen, and the list moves along. 0: all.
        int window = 0;
        //  The object of the upper screen has the list and the cursor, as on a real 2DS.
        bool as_real = false;
        bool on_the_screens = true;
        bool unknown_classes = false;
        std::vector<Language> list = {
            Language::ENGLISH, Language::SPANISH, Language::FRENCH, Language::GERMAN, Language::ITALIAN, Language::JAPANESE, Language::KOREAN,
            Language::CHINESE_SIMPLIFIED, Language::CHINESE_TRADITIONAL,
        };
    };

    explicit MadeUpLanguages(const Setup& setup)
        : m_setup(setup)
        , m_cursor(setup.start)
    {
        on_the_screens = setup.on_the_screens;
        unknown_classes = setup.unknown_classes;
        views("LangSelect", 0x6700, 0x6680, 0x6624, 0x6660);
        writes_in(m_setup.list[(size_t)m_cursor]);
        for (size_t c = 0; setup.as_real && c < setup.list.size(); c++){
            word(UPPER + 0xb8 + 8 * (uint32_t)c, (uint32_t)setup.list[c]);
            word(UPPER + 0xbc + 8 * (uint32_t)c, setup.list[c] == Language::JAPANESE ? 0 : 0xffffffff);
        }
        show_it();
    }
    //  As the first real 2DS had it in its memory.
    static Setup on_2ds(int start){
        Setup ret;
        ret.as_real = true;
        ret.spot = {UPPER + 0x130, false, 0};
        ret.start = start;
        return ret;
    }
    static uint32_t text_number(Language language){
        switch (language){
        case Language::JAPANESE:            return 1;
        case Language::SPANISH:             return 6;
        case Language::KOREAN:              return 7;
        case Language::CHINESE_SIMPLIFIED:  return 8;
        case Language::CHINESE_TRADITIONAL: return 9;
        default:                            return (uint32_t)language;
        }
    }

    virtual void pushed(const std::string& button) override{
        const int count = (int)m_setup.list.size();
        switch (stage){
        case Stage::LIST:{
            const int step = button == "DOWN" ? m_setup.columns : button == "UP" ? -m_setup.columns :
                m_setup.columns == 1 ? 0 : button == "RIGHT" ? 1 : button == "LEFT" ? -1 : 0;
            int next = m_cursor + step;
            if (std::abs(step) == 1 && m_setup.columns > 1 && next / m_setup.columns != m_cursor / m_setup.columns){
                next = m_cursor;
            }
            if (next < 0 || next >= count){
                next = m_setup.around && m_setup.columns == 1 ? (next + count) % count : m_cursor;
            }
            m_cursor = next;
            if (button == "A"){
                chosen = m_setup.list[(size_t)m_cursor];
                m_answer = 0;
                stage = chosen == Language::JAPANESE ? Stage::KANA : Stage::QUESTION;
            }
            break;
        }
        case Stage::KANA:
        case Stage::QUESTION:
            m_answer = button == "DOWN" ? 1 : button == "UP" ? 0 : m_answer;
            if (button == "B" || (button == "A" && m_answer == 1 && stage == Stage::QUESTION)){
                stage = Stage::LIST;
                backs++;
            }else if (button == "A"){
                stage = stage == Stage::KANA ? Stage::QUESTION : Stage::SAVED;
                final_presses += stage == Stage::SAVED;
                m_answer = 0;
            }
            break;
        case Stage::SAVED:
        case Stage::MESSAGE:
            if (button == "A"){
                stage = stage == Stage::SAVED ? Stage::MESSAGE : Stage::GONE;
                if (stage == Stage::GONE){
                    at(m_now + 300, [this]{
                        modules({{BASE, "AppDemo"}});
                        word(SCENES, 0);
                    });
                }
            }
            break;
        case Stage::GONE:
            break;
        }
        if (
            m_setup.writes == Writes::WITH_THE_CURSOR || (stage == Stage::QUESTION && m_setup.writes == Writes::WITH_THE_QUESTION) ||
            (int)stage >= (int)Stage::SAVED
        ){
            writes_in(stage == Stage::LIST ? m_setup.list[(size_t)m_cursor] : chosen);
        }
        show_it();
    }
    void writes_in(Language language){ word(0x671a10, text_number(language)); }
    void show_it(){
        if (m_setup.nothing){
            return;
        }
        if (m_setup.hidden){
            word(WIDGET + 0x40, 0x9e3779b9u * (uint32_t)(m_cursor + 1));
        }else if (m_setup.window != 0){
            m_top = std::clamp(m_top, m_cursor - m_setup.window + 1, m_cursor);
            show(m_setup.spot, m_cursor - m_top);
            word(WIDGET + 0x40, (uint32_t)m_top);
        }else{
            show(m_setup.spot, m_cursor);
            real(WIDGET + 0x40, 20 + 16.5f * (float)m_cursor);
        }
        word(WINDOW + 0x10, (uint32_t)m_answer);
        word(WINDOW + 0x14, stage == Stage::QUESTION);
        word(FRAME + 4, (uint32_t)stage);
    }

    Stage stage = Stage::LIST;
    Language chosen = Language::JAPANESE;
    int backs = 0;
    int final_presses = 0;

private:
    const Setup m_setup;
    int m_cursor;
    int m_top = 0;
    int m_answer = 0;
};


class Test_Language : public UnitTest{
public:
    Test_Language()
        : UnitTest("AIPlaysAll::UsumStory - chooses the language, wherever the cursor is in the memory")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Spot = MadeUpScreen::Spot;
        using Writes = MadeUpLanguages::Writes;
        using Setup = MadeUpLanguages::Setup;
        Checks check;
        const auto play = [&](const std::string& what, const Setup& setup, Language wanted, const std::set<int>& lost = {}, double late_ms = 80){
            MadeUpLanguages game(setup);
            game.lost = lost;
            game.late_ms = late_ms;
            World world(game);
            FirstScreens screens(game, world);
            const std::string name = what + ", " + language_name(wanted);
            check(screens.look() == Screen::LANGUAGE, name + ": the screen");
            const bool chosen = screens.choose_language(wanted);
            check(chosen && game.stage == MadeUpLanguages::Stage::GONE && game.chosen == wanted, name + ": not chosen\n" + game.said);
            check(screens.look() == Screen::NONE && screens.language() == wanted, name + ": the screen is gone");
            check(game.now() < 180000, name + ": took " + std::to_string(game.now() / 1000) + " seconds");
            return game.said;
        };

        const Setup normal;
        for (const Language wanted : normal.list){
            const std::string said = play("normal", normal, wanted);
            check(said.find("LangSelect:6700 +ac") != std::string::npos, "the log says where the cursor is\n" + said);
        }
        //  The cursor is at other places, and counts from 1, in a byte, or from 20.
        int which = 0;
        for (const Spot& spot : {
            Spot{MadeUpScreen::UPPER + 0x99, true, 1}, Spot{MadeUpScreen::FRAME + 0x4c, true, 0}, Spot{MadeUpScreen::WIDGET + 0xdc, false, 20},
            Spot{MadeUpScreen::FRAME + 0x28, false, 1}, Spot{MadeUpScreen::DEEP + 0x30, false, 0},
        }){
            Setup setup;
            setup.spot = spot;
            setup.around = which % 2 == 0;
            setup.writes = which % 3 == 0 ? Writes::WITH_THE_QUESTION : Writes::AT_THE_END;
            play("another place " + std::to_string(which), setup, setup.list[(size_t)(3 * which + 1) % 9]);
            which++;
        }
        //  It begins with another language.
        for (const int start : {2, 7, 8}){
            for (const bool around : {false, true}){
                Setup setup;
                setup.start = start;
                setup.around = around;
                play("from " + std::to_string(start), setup, Language::ENGLISH);
                play("from " + std::to_string(start), setup, Language::CHINESE_TRADITIONAL);
            }
        }
        //  Presses get lost, and come late.
        play("lost", normal, Language::GERMAN, {1});
        play("lost", normal, Language::ITALIAN, {2, 13, 17, 30});
        play("lost", normal, Language::FRENCH, {5, 9, 20, 21, 33, 36, 40});
        play("late", normal, Language::KOREAN, {}, 330);
        play("late and lost", normal, Language::SPANISH, {4, 18, 41, 42}, 250);
        //  Two columns; and the objects are not in the list of what is on the screens.
        Setup columns;
        columns.columns = 2;
        play("columns", columns, Language::ITALIAN);
        columns.list.insert(columns.list.begin() + 6, Language::JAPANESE);
        play("columns and Japanese twice", columns, Language::FRENCH);
        Setup window;
        for (const Language wanted : {Language::ENGLISH, Language::GERMAN, Language::ITALIAN, Language::CHINESE_TRADITIONAL}){
            window.window = window.window == 5 ? 7 : 5;
            window.start = window.window == 5 ? 0 : 8;
            play("the list moves along", window, wanted);
        }
        Setup away;
        away.on_the_screens = false;
        play("searched", away, Language::FRENCH);

        //  The list has another order: the game shows it, by the language that it writes in.
        Setup other;
        std::reverse(other.list.begin(), other.list.end());
        other.start = 8;
        other.writes = Writes::WITH_THE_CURSOR;
        const std::string said = play("another order", other, Language::GERMAN);
        check(said.find("another one than expected") != std::string::npos, "says that the order is another");

        //  The cursor cannot be read: the presses are counted.
        Setup hidden;
        hidden.hidden = true;
        check(play("counted", hidden, Language::FRENCH).find("counts the presses") != std::string::npos, "says that it counts");
        play("counted", hidden, Language::ENGLISH);
        hidden.start = 6;
        play("counted", hidden, Language::SPANISH, {4, 20, 29});
        return check.result();
    }
};


//  The first real 2DS: the list goes on while the D-pad is held, and each reading takes long.
class Test_Language_Real : public UnitTest{
public:
    Test_Language_Real()
        : UnitTest("AIPlaysAll::UsumStory - chooses the language as on a real 2DS, and soon")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Setup = MadeUpLanguages::Setup;
        Checks check;
        const auto play = [&](const std::string& what, const Setup& setup, Language wanted, double seconds, double uneven_ms, double again_ms, bool a_question = false){
            MadeUpLanguages game(setup);
            game.read_ms = 95;
            game.again_ms = again_ms;
            game.uneven_ms = uneven_ms;
            if (a_question){
                game.pushed("A");
            }
            World world(game);
            FirstScreens screens(game, world);
            const std::string name = what + ", " + language_name(wanted);
            const bool chosen = screens.choose_language(wanted);
            check(chosen && game.stage == MadeUpLanguages::Stage::GONE && game.chosen == wanted, name + ": not chosen\n" + game.said);
            check(game.now() < seconds * 1000, name + ": took " + std::to_string(game.now() / 1000) + " seconds\n" + game.said);
        };
        for (const int start : {0, 1, 8}){
            for (const Language wanted : Setup().list){
                play("real", MadeUpLanguages::on_2ds(start), wanted, 45, 0, 66.7);
                play("real, uneven", MadeUpLanguages::on_2ds(start), wanted, 90, 60, 66.7);
                play("real, one press is one place", MadeUpLanguages::on_2ds(start), wanted, 60, 0, 0);
            }
        }
        play("real, with the question up", MadeUpLanguages::on_2ds(3), Language::ENGLISH, 60, 0, 66.7, true);
        Setup other = MadeUpLanguages::on_2ds(4);
        std::swap(other.list[1], other.list[6]);
        play("another order", other, Language::KOREAN, 45, 0, 66.7);
        //  The list is not there: then the cursor is searched, which takes longer.
        Setup searched = MadeUpLanguages::on_2ds(1);
        searched.as_real = false;
        play("searched", searched, Language::ENGLISH, 90, 0, 66.7);
        play("searched", searched, Language::GERMAN, 90, 0, 66.7);
        play("searched, uneven", searched, Language::ENGLISH, 180, 60, 66.7);
        //  Nothing is found: it does not take long until the player has to do it.
        searched.nothing = true;
        MadeUpLanguages game(searched);
        game.read_ms = 95;
        World world(game);
        FirstScreens screens(game, world);
        check(!screens.choose_language(Language::ENGLISH) && screens.left_to_the_user() && game.final_presses == 0, "nothing found: it chose\n" + game.said);
        check(game.now() < 300000, "nothing found: took " + std::to_string(game.now() / 1000) + " seconds\n" + game.said);
        return check.result();
    }
};


class Test_Language_Careful : public UnitTest{
public:
    Test_Language_Careful()
        : UnitTest("AIPlaysAll::UsumStory - does not choose a language when it is not sure")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Setup = MadeUpLanguages::Setup;
        using Stage = MadeUpLanguages::Stage;
        Checks check;
        const auto refuses = [&](const std::string& what, const Setup& setup, Language wanted, const std::set<int>& lost = {}){
            MadeUpLanguages game(setup);
            game.lost = lost;
            World world(game);
            FirstScreens screens(game, world);
            check(!screens.choose_language(wanted) && game.final_presses == 0 && game.stage == Stage::LIST, what + ": it chose\n" + game.said);
            check(screens.left_to_the_user() && game.said.find("yourself") != std::string::npos, what + ": tells the user\n" + game.said);
            (void)screens.look();
            check(screens.left_to_the_user(), what + ": still");
            game.modules({{MadeUpScreen::BASE, "AppDemo"}});
            (void)screens.look();
            check(!screens.left_to_the_user(), what + ": and then no more");
        };
        //  The objects cannot be found: no press at all. Only the language that is there can be taken.
        Setup none;
        none.on_the_screens = false;
        none.unknown_classes = true;
        refuses("no objects", none, Language::FRENCH);
        {
            MadeUpLanguages game(none);
            World world(game);
            check(FirstScreens(game, world).choose_language(Language::ENGLISH) && game.chosen == Language::ENGLISH, "the language that is there\n" + game.said);
        }
        //  Nothing in the objects follows the D-pad.
        Setup still;
        still.nothing = true;
        refuses("nothing changes", still, Language::ENGLISH);
        //  The cursor cannot be read, and a press got lost: where it is now is not sure.
        Setup hidden;
        hidden.hidden = true;
        hidden.around = true;
        refuses("a lost press", hidden, Language::ENGLISH, {3});
        refuses("a list without an end", hidden, Language::GERMAN);
        //  Another number of places than expected.
        Setup fewer;
        fewer.list.erase(fewer.list.begin() + 2);
        refuses("eight languages", fewer, Language::GERMAN);

        //  The question is up already when the program begins: back to the list first.
        {
            MadeUpLanguages game({});
            game.pushed("DOWN");
            game.pushed("DOWN");
            game.pushed("A");
            World world(game);
            check(
                FirstScreens(game, world).choose_language(Language::GERMAN) && game.chosen == Language::GERMAN && game.backs == 1 && game.final_presses == 1,
                "back from the question\n" + game.said
            );
        }
        //  The game is closed somewhere in between.
        for (const double ms : {50, 900, 5000, 14000, 22000, 30000}){
            MadeUpLanguages game({});
            game.at(ms, [&]{ game.gone = true; });
            World world(game);
            FirstScreens screens(game, world);
            bool gone = false;
            try{
                (void)screens.choose_language(Language::FRENCH);
            }catch (World::Gone&){
                gone = true;
            }
            check(gone, "the game is gone after " + std::to_string(ms) + "\n" + game.said);
        }
        //  Not up at all.
        MadeUpWorld game;
        World world(game);
        FirstScreens screens(game, world);
        check(screens.look() == Screen::NONE && !screens.choose_language(Language::ENGLISH) && !screens.choose_photo(1) && !screens.type_name("Ash"), "another screen");
        game.modules({{MadeUpScreen::BASE, "TitleMenu"}});
        check(screens.look() == Screen::TITLE_MENU, "the title");
        return check.result();
    }
};


//  ---- The photo

class MadeUpPhotos : public MadeUpScreen{
public:
    struct Setup{
        int start = 0;
        int columns = 4;
        bool around = false;
        //  At the end of a row it goes on in the next one.
        bool goes_on = false;
        bool two_numbers = false;
        bool hidden = false;
        Spot spot;
        Spot row = {UPPER + 0xb8, true, 0};
    };

    explicit MadeUpPhotos(const Setup& setup)
        : m_setup(setup)
        , m_cursor(setup.start)
    {
        views("HeroSelect", 0x43ec, 0x4390, 0x434c, 0x437c);
        show_it();
    }
    virtual void pushed(const std::string& button) override{
        if (m_question){
            m_answer = button == "DOWN" ? 1 : button == "UP" ? 0 : m_answer;
            if (button == "B" || (button == "A" && m_answer == 1)){
                m_question = false;
            }else if (button == "A"){
                chosen = m_cursor;
                word(0x3301281c, 32 | (uint32_t)(m_cursor / 4) << 8);
                word(0x33012818 + 0x54, (uint32_t)(m_cursor % 4 * 2 + m_cursor / 4) << 2);
                at(m_now + 500, [this]{
                    modules({{BASE, "AppDemo"}});
                    word(SCENES, 0);
                });
            }
        }else if (button == "A"){
            m_question = true;
            m_answer = 0;
        }else{
            const int columns = m_setup.columns;
            const int rows = 8 / columns;
            int row = m_cursor / columns;
            int column = m_cursor % columns;
            const int down = button == "DOWN" ? 1 : button == "UP" ? -1 : 0;
            const int right = button == "RIGHT" ? 1 : button == "LEFT" ? -1 : 0;
            if (m_setup.goes_on && right != 0){
                m_cursor = (m_cursor + right + 8) % 8;
            }else{
                row = m_setup.around ? (row + down + rows) % rows : std::clamp(row + down, 0, rows - 1);
                column = m_setup.around ? (column + right + columns) % columns : std::clamp(column + right, 0, columns - 1);
                m_cursor = row * columns + column;
            }
        }
        show_it();
    }
    void show_it(){
        if (m_setup.hidden){
            word(WIDGET + 0x40, 0x9e3779b9u * (uint32_t)(m_cursor + 1));
        }else if (m_setup.two_numbers){
            show(m_setup.spot, m_cursor % m_setup.columns);
            show(m_setup.row, m_cursor / m_setup.columns);
        }else{
            show(m_setup.spot, m_cursor);
        }
        word(WINDOW + 0x10, (uint32_t)m_answer);
        word(WINDOW + 0x14, m_question);
    }

    int chosen = -1;

private:
    const Setup m_setup;
    int m_cursor;
    int m_answer = 0;
    bool m_question = false;
};


class Test_Photo : public UnitTest{
public:
    Test_Photo()
        : UnitTest("AIPlaysAll::UsumStory - chooses each of the photos")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Setup = MadeUpPhotos::Setup;
        Checks check;
        const auto play = [&](const std::string& what, const Setup& setup, int photo, const std::set<int>& lost = {}, double late_ms = 80){
            MadeUpPhotos game(setup);
            game.lost = lost;
            game.late_ms = late_ms;
            World world(game);
            FirstScreens screens(game, world);
            const std::string name = what + ", photo " + std::to_string(photo);
            check(screens.look() == Screen::PHOTO, name + ": the screen");
            const bool chosen = screens.choose_photo(photo);
            check(chosen && game.chosen == photo, name + ": chose " + std::to_string(game.chosen) + "\n" + game.said);
            check(screens.look() == Screen::NONE, name + ": the screen is gone");
            return game.said;
        };
        for (int photo = 0; photo < 8; photo++){
            const std::string said = play("normal", {}, photo);
            check(said.find(photo < 4 ? "a boy, skin" : "a girl, skin") != std::string::npos, "what the save says\n" + said);
            Setup two;
            two.two_numbers = true;
            two.around = true;
            play("two numbers", two, photo);
            Setup columns;
            columns.columns = 2;
            columns.start = photo == 3 ? 7 : 0;
            play("two columns", columns, photo, {}, photo % 2 == 0 ? 300 : 60);
        }
        Setup on;
        on.goes_on = true;
        on.spot.from = 1;
        play("goes on", on, 6);
        on.start = 5;
        play("goes on", on, 3, {3, 12, 19});
        Setup around;
        around.around = true;
        around.start = 6;
        play("around", around, 1, {1, 2, 3, 4, 5, 6});
        play("lost", {}, 7, {14, 15, 16, 24, 31, 34});
        Setup hidden;
        hidden.hidden = true;
        hidden.start = 7;
        for (int photo = 0; photo < 8; photo++){
            play("counted", hidden, photo, {3, 9, 27});
            hidden.columns = photo % 2 == 0 ? 2 : 4;
        }

        MadeUpPhotos game({});
        game.pushed("A");
        World world(game);
        check(FirstScreens(game, world).choose_photo(2) && game.chosen == 2, "back from the question\n" + game.said);
        for (const double ms : {300, 9000, 25000}){
            MadeUpPhotos closed({});
            closed.at(ms, [&]{ closed.gone = true; });
            World its_world(closed);
            bool gone = false;
            try{
                (void)FirstScreens(closed, its_world).choose_photo(5);
            }catch (World::Gone&){
                gone = true;
            }
            check(gone, "the game is gone after " + std::to_string(ms));
        }
        return check.result();
    }
};


//  ---- The name

class MadeUpKeyboard : public MadeUpScreen{
public:
    static constexpr uint32_t OLD_TEXT = 0x31400000;
    enum class Layout{ QWERTY, QWERTZ, AZERTY };
    struct Setup{
        Layout layout = Layout::QWERTY;
        bool pointed_to = true;
        bool shift = true;
        int page = 1;
        std::u16string text;
        //  How often the game refuses the name after "done".
        int refuses = 0;
        uint32_t language = 2;
        uint32_t text_at = 0x31500000;
        //  So long after the start it opens. Less than 0: not by itself.
        double opens_ms = 1500;
    };

    explicit MadeUpKeyboard(const Setup& setup)
        : TEXT(setup.text_at)
        , m_setup(setup)
        , m_shift(setup.shift)
        , m_page(setup.page)
        , text(setup.text)
    {
        modules({{BASE, "AppDemo"}, {0x7e0000, "StrInput"}});
        word(0x671a10, setup.language);
        word(SCENES, TALK);
        word(SCENES + 4, 0);
        word(TALK, 0x64787c);
        word(FRAME, 0x7e0000 + 0xbfe4);
        word(FRAME + 0x1c, TEXT);
        if (setup.pointed_to){
            word(TALK + 0xb0, WIDGET);
            word(WIDGET, 0x648000);
            word(WIDGET + 0xb4, FRAME);
        }
        //  What is left of one that was closed.
        word(OLD_TEXT, 0x7e0000 + 0xbfc0);
        word(OLD_TEXT + 0x64, 12);
        if (setup.opens_ms >= 0){
            at(setup.opens_ms, [this]{ open(); });
        }
    }
    void open(){
        m_open = true;
        m_opened = m_now;
        word(TEXT, 0x7e0000 + 0xbfc0);
        show_it();
    }

    virtual void pushed(const std::string& button) override{
        if (button == "B" && m_open && !text.empty()){
            text.pop_back();
            show_it();
        }
    }
    virtual void touched(int x, int y) override{
        if (!m_open || m_now < m_opened + 500){
            return;
        }
        const auto in = [&](int left, int top, int right, int bottom){ return x >= left && x <= right && y >= top && y <= bottom; };
        if (m_page == 0){
            m_page = in(296, 132, 312, 148) ? 1 : 0;
        }else if (in(10, 132, 24, 148)){
            m_page = 0;
        }else if (in(240, 60, 289, 88)){
            if (!text.empty()){
                text.pop_back();
            }
            m_shift = false;
        }else if (in(221, 200, 289, 228)){
            m_shift = !m_shift;
        }else if (in(230, 95, 289, 123)){
            if (!text.empty()){
                finished();
            }
        }else if (const char16_t letter = letter_at(x, y)){
            if (text.size() < 12){
                text += letter;
                m_shift = false;
            }
        }
        show_it();
    }
    void finished(){
        done = text;
        m_open = false;
        if (m_refused++ < m_setup.refuses){
            at(m_now + 700, [this]{ open(); });
        }else{
            closed();
        }
    }
    //  After the name.
    virtual void closed(){
        at(m_now + 1500, [this]{ modules({{BASE, "AppDemo"}}); });
    }
    char16_t letter_at(int x, int y) const{
        struct Row{
            int left;
            int top;
            std::u16string low;
            std::u16string high;
        };
        static const Row ROWS[] = {
            {21, 60, u"!1234567890", u"!\ue08e\ue08f+-*/=%()"},
            {31, 95, u"qwertyuiop", u"QWERTYUIOP"},
            {41, 130, u"asdfghjkl\u2019:\u00e9", u"ASDFGHJKL\u2019:\u00c9"},
            {51, 165, u"zxcvbnm,.?\u201c\u201d", u"ZXCVBNM,.?\u201c\u201d"},
        };
        char16_t ret = 0;
        for (const Row& row : ROWS){
            if (y >= row.top && y <= row.top + 28 && x >= row.left && (x - row.left) % 20 <= 17 && (size_t)((x - row.left) / 20) < row.low.size()){
                ret = (m_shift ? row.high : row.low)[(size_t)((x - row.left) / 20)];
            }
        }
        if (x >= 20 && x <= 218 && y >= 200 && y <= 228){
            ret = u' ';
        }
        //  Pairs that have changed places.
        const std::u16string pairs = m_setup.layout == Layout::QWERTZ ? u"yzYZ" : m_setup.layout == Layout::AZERTY ? u"aqAQzwZWm\u2019M\u2019" : u"";
        for (size_t c = 0; c < pairs.size(); c++){
            if (pairs[c] == ret){
                //  (An M with Shift off is small.)
                const char16_t other = pairs[c ^ 1];
                return other == u'm' && m_shift ? u'M' : other;
            }
        }
        return ret;
    }
    void show_it(){
        for (uint32_t c = 0; c < 16; c += 2){
            const auto letter = [&](size_t which){ return (uint32_t)(which < text.size() ? text[which] : u'\0'); };
            word(TEXT + 0x30 + 2 * c, letter(c) | letter(c + 1) << 16);
        }
        word(TEXT + 0x54, (uint32_t)m_page);
        word(TEXT + 0x5c, m_shift);
        word(TEXT + 0x60, (uint32_t)text.size());
        word(TEXT + 0x64, 12);
        word(TEXT + 0x90, m_open);
    }
    void save_the_name(){
        for (uint32_t c = 0; c < 14; c += 2){
            const auto letter = [&](size_t which){ return (uint32_t)(which < done.size() ? done[which] : u'\0'); };
            word(0x33012818 + 0x38 + 2 * c, letter(c) | letter(c + 1) << 16);
        }
    }

    std::u16string done;

private:
    const uint32_t TEXT;
    const Setup m_setup;
    bool m_shift;
    int m_page;

protected:
    bool m_open = false;

private:
    double m_opened = 0;
    int m_refused = 0;

public:
    std::u16string text;
};


class Test_Name : public UnitTest{
public:
    Test_Name()
        : UnitTest("AIPlaysAll::UsumStory - types the name, also on a keyboard of another language")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Setup = MadeUpKeyboard::Setup;
        using Layout = MadeUpKeyboard::Layout;
        Checks check;
        const auto play = [&](const std::string& name, const std::u16string& expected, const Setup& setup, const std::set<int>& lost = {}, double late_ms = 80){
            MadeUpKeyboard game(setup);
            game.lost = lost;
            game.late_ms = late_ms;
            World world(game);
            FirstScreens screens(game, world);
            for (int c = 0; c < 400 && screens.look() != Screen::KEYBOARD; c++){
                game.wait(100);
            }
            check(screens.look() == Screen::KEYBOARD && game.now() < 20000, name + ": the screen, after " + std::to_string(game.now()));
            check(!screens.name_in_save(name), name + ": no name yet");
            const bool typed = screens.type_name(name);
            check(typed && game.done == expected, name + ": not typed\n" + game.said);
            game.save_the_name();
            check(screens.name_in_save(name) == true && screens.name_in_save("Somebody") == false, name + ": the name in the save");
            check(screens.look() == Screen::NONE, name + ": the keyboard is closed");
            game.wait(3000);
            check(screens.look() == Screen::NONE, name + ": the keyboard is gone");
            check(game.said.find(name) == std::string::npos, name + ": the name is in the log");
            return game.now();
        };
        const Setup normal;
        play("Ash", u"Ash", normal);
        play("aB cD9!(", u"aB cD9!(", normal);
        play("O'Neil-Zoe.", u"O\u2019Neil-Zoe.", normal);
        play("Zo\xc3\xa9\xe2\x99\x80", u"Zo\u00e9\ue08f", normal);
        play("QWERTYUIOPas", u"QWERTYUIOPas", normal);
        play("dfghjklzxcvb", u"dfghjklzxcvb", normal);
        play("nm0123456789", u"nm0123456789", normal, {}, 250);
        //  Taps get lost, a text is there already, the other page is up, Shift is off.
        play("Brendan", u"Brendan", normal, {2, 3, 6, 9, 12, 13, 14}, 200);
        Setup odd;
        odd.shift = false;
        odd.page = 0;
        odd.text = u"Something";
        odd.pointed_to = false;
        play("Red", u"Red", odd, {1, 5});
        //  Keys at other places.
        for (const Layout layout : {Layout::QWERTZ, Layout::AZERTY}){
            Setup other;
            other.layout = layout;
            other.language = layout == Layout::QWERTZ ? 5 : 3;
            const double ms = play("Yazmyq Mwz", u"Yazmyq Mwz", other);
            check(ms < 120000, "another keyboard took " + std::to_string(ms));
        }
        return check.result();
    }
};


class Test_Name_Careful : public UnitTest{
public:
    Test_Name_Careful()
        : UnitTest("AIPlaysAll::UsumStory - names that the game does not take, and keyboards that cannot be used")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Setup = MadeUpKeyboard::Setup;
        Checks check;
        for (const char* good : {"A", "Ash", "TwelveLetter", "a b", "No. 1", "\xc3\x89mile"}){
            check(problem_with_name(good).empty(), std::string(good) + ": " + problem_with_name(good));
        }
        for (const char* bad : {"", " ", " Ash", "Ash ", "ThirteenLette", "A_b", "J\xc3\xb6rg", "\xf0\x9f\x98\x80", "a\xc3"}){
            check(!problem_with_name(bad).empty(), std::string("no problem: ") + bad);
        }

        const auto try_it = [&](const Setup& setup, const std::function<void(MadeUpKeyboard&)>& prepare, bool& typed, int& presses){
            MadeUpKeyboard game(setup);
            if (prepare){
                prepare(game);
            }
            World world(game);
            FirstScreens screens(game, world);
            game.wait(2000);
            (void)screens.look();
            typed = screens.type_name("Ash");
            presses = game.presses;
            return game.said;
        };
        bool typed = false;
        int presses = 0;
        Setup refuses;
        refuses.refuses = 1;
        std::string said = try_it(refuses, nullptr, typed, presses);
        check(!typed && said.find("does not take this name") != std::string::npos, "the game refuses the name\n" + said);
        Setup japanese;
        japanese.language = 0;
        said = try_it(japanese, nullptr, typed, presses);
        check(!typed && presses == 0 && said.find("Japanese") != std::string::npos, "a Japanese keyboard\n" + said);
        //  Nothing arrives.
        said = try_it({}, [](MadeUpKeyboard& game){
            for (int c = 1; c < 1000; c++){
                game.lost.insert(c);
            }
        }, typed, presses);
        check(!typed && presses < 60, "no tap arrives: " + std::to_string(presses) + "\n" + said);

        //  Loaded, but no keyboard to be found: after a while type_name() has to tell the user.
        MadeUpKeyboard game({});
        game.at(1600, [&]{
            game.word(MadeUpKeyboard::Setup().text_at, 0);
            game.word(MadeUpKeyboard::OLD_TEXT, 0);
        });
        World world(game);
        FirstScreens screens(game, world);
        game.wait(2000);
        check(screens.look() == Screen::NONE, "no keyboard yet");
        for (int c = 0; c < 400 && screens.look() != Screen::KEYBOARD; c++){
            game.wait(200);
        }
        check(screens.look() == Screen::KEYBOARD && !screens.type_name("Ash") && game.said.find("yourself") != std::string::npos, "tells the user\n" + game.said);

        for (const double ms : {2100, 5000, 9000}){
            MadeUpKeyboard closed({});
            closed.at(ms, [&]{ closed.gone = true; });
            World its_world(closed);
            FirstScreens its_screens(closed, its_world);
            closed.wait(2000);
            bool gone = false;
            try{
                (void)its_screens.type_name("QWERTYUIOPas");
            }catch (World::Gone&){
                gone = true;
            }
            check(gone, "the game is gone after " + std::to_string(ms));
        }
        return check.result();
    }
};


//  ---- The photo and the name, as they were on a real 2DS

//  Both parts of the game are loaded together, and stay until the name is done. An A too many
//  is a letter on the keyboard.
class MadeUpOpening : public MadeUpKeyboard{
public:
    enum class Step{ COMING, LIST, PHOTO_QUESTION, KEYBOARD, NAME_QUESTION, FILM };

    static Setup on_2ds(uint32_t text_at){
        Setup ret;
        ret.pointed_to = false;
        ret.text_at = text_at;
        ret.opens_ms = -1;
        return ret;
    }
    MadeUpOpening(Step start, const Setup& setup, int photo = 0)
        : MadeUpKeyboard(setup)
        , step(start)
        , m_cursor(photo)
    {
        views("HeroSelect", 0x43ec, 0x4390, 0x434c, 0x437c);
        modules({{BASE, "HeroSelect"}, {0x7e0000, "StrInput"}});
        again_ms = 66.7;
        read_ms = 95;
        search_mb_ms = 230;
        switch (start){
        case Step::COMING:
            at(4000, [this]{ go_to(Step::LIST); });
            break;
        case Step::KEYBOARD:
            open();
            break;
        case Step::NAME_QUESTION:
            done = text;
            break;
        default:
            break;
        }
        show_the_photos();
    }

    virtual void pushed(const std::string& button) override{
        const bool pad = button != "A" && button != "B";
        switch (step){
        case Step::LIST:
            if (button == "A"){
                go_to(Step::PHOTO_QUESTION);
            }else if (pad){
                const int row = std::clamp(m_cursor / 4 + (button == "DOWN") - (button == "UP"), 0, 1);
                const int column = std::clamp(m_cursor % 4 + (button == "RIGHT") - (button == "LEFT"), 0, 3);
                m_cursor = 4 * row + column;
            }
            break;
        case Step::PHOTO_QUESTION:
        case Step::NAME_QUESTION:
            m_answer = button == "DOWN" ? 1 : button == "UP" ? 0 : m_answer;
            if (pad || m_now < m_since + 300){
                break;
            }
            if (button == "A" && m_answer == 0){
                if (step == Step::NAME_QUESTION){
                    at(m_now + 1500, [this]{
                        go_to(Step::FILM);
                        modules({{BASE, "AppDemo"}});
                        word(SCENES, 0);
                    });
                }else{
                    chosen = m_cursor;
                    to_the_keyboard();
                }
            }else if (step == Step::NAME_QUESTION){
                to_the_keyboard();
            }else{
                go_to(Step::LIST);
            }
            break;
        case Step::KEYBOARD:
            if (button == "A" && m_open){
                mistakes++;
                //  (With 12 letters it is on the key for done.)
                if (text.size() == 12){
                    finished();
                }else{
                    text += u'!';
                }
                show_it();
            }else if (button == "B"){
                MadeUpKeyboard::pushed(button);
            }
            break;
        default:
            break;
        }
        show_the_photos();
    }
    virtual void closed() override{
        at(m_now + 900, [this]{ go_to(Step::NAME_QUESTION); });
    }

    Step step;
    int chosen = -1;
    //  How many letters came on the keyboard by A.
    int mistakes = 0;

private:
    void go_to(Step next){
        step = next;
        m_answer = 0;
        m_since = m_now;
        show_the_photos();
    }
    void to_the_keyboard(){
        m_since = 1e9;
        at(m_now + 1100, [this]{
            go_to(Step::KEYBOARD);
            open();
        });
    }
    void show_the_photos(){
        word(UPPER + 0xbc, step == Step::LIST ? (uint32_t)m_cursor : 0xffffffff);
        word(WINDOW + 0x10, (uint32_t)m_answer);
    }

    int m_cursor;
    int m_answer = 0;
    double m_since = 0;
};


class Test_Opening : public UnitTest{
public:
    Test_Opening()
        : UnitTest("AIPlaysAll::UsumStory - from the photo to the name, as on a real 2DS")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Step = MadeUpOpening::Step;
        using Setup = MadeUpKeyboard::Setup;
        Checks check;
        constexpr uint32_t NEAR_BY = 0x30180000;
        constexpr uint32_t FAR_AWAY = 0x32345678;

        const auto play = [&](const std::string& what, Step start, int photo, const Setup& setup, const std::function<void(MadeUpOpening&)>& prepare = nullptr){
            MadeUpOpening game(start, setup, start == Step::PHOTO_QUESTION ? 5 : 0);
            if (prepare){
                prepare(game);
            }
            World world(game);
            FirstScreens screens(game, world);
            const std::string name = what + ", photo " + std::to_string(photo);
            //  (As the program does it.)
            bool by_hand = false;
            for (int c = 0; c < 200 && game.step != Step::FILM && !by_hand; c++){
                switch (screens.look()){
                case Screen::PHOTO:
                    (void)screens.choose_photo(photo);
                    by_hand = screens.left_to_the_user();
                    break;
                case Screen::KEYBOARD:
                    (void)screens.type_name("Brendan");
                    by_hand = screens.left_to_the_user();
                    break;
                default:
                    game.press({{"A"}}, 100);
                    game.wait(700);
                }
            }
            const std::string end = name + ", " + std::to_string((int)game.now() / 1000) + " seconds, " + std::to_string(game.mistakes) + " letters too many\n" + game.said;
            check(game.step == Step::FILM && !by_hand, "does not get to the film: " + end);
            check(start == Step::KEYBOARD || start == Step::NAME_QUESTION || game.chosen == photo, "chose " + std::to_string(game.chosen) + ": " + end);
            check(game.done == u"Brendan", "another name: " + end);
            return std::pair<double, int>(game.now(), game.mistakes);
        };

        for (int photo = 0; photo < 8; photo++){
            const auto [ms, mistakes] = play("from the beginning", Step::COMING, photo, MadeUpOpening::on_2ds(NEAR_BY));
            check(ms < 90000 && mistakes <= 1, "from the beginning: " + std::to_string(ms) + " ms, " + std::to_string(mistakes) + " letters too many");
            play("the keyboard is far away", Step::COMING, photo, MadeUpOpening::on_2ds(FAR_AWAY));
            play("presses get lost", Step::LIST, photo, MadeUpOpening::on_2ds(NEAR_BY), [&](MadeUpOpening& game){ game.lost = {1, 2, 5, 9 + photo, 17, 23}; });
            play("no search", Step::LIST, photo, MadeUpOpening::on_2ds(NEAR_BY), [&](MadeUpOpening& game){
                game.searches = false;
                game.word(MadeUpOpening::LOWER + 0x90, 0x30700000);
                game.word(0x30700000, 0x7e0000 + 0xbfe4);
                game.word(0x30700000 + 0x1c, NEAR_BY);
            });
        }
        play("from the question", Step::PHOTO_QUESTION, 3, MadeUpOpening::on_2ds(NEAR_BY));
        //  Where a version before this one left the game: a keyboard full of signs.
        for (const char16_t* const text : {u"", u"!!!!", u"!!!!!!!!!!!", u"!!!!!!!!!!!!"}){
            for (const uint32_t address : {NEAR_BY, FAR_AWAY}){
                Setup setup = MadeUpOpening::on_2ds(address);
                setup.text = text;
                const auto [ms, mistakes] = play("from the keyboard", Step::KEYBOARD, 2, setup);
                check(mistakes == 0, "from the keyboard: " + std::to_string(mistakes) + " letters too many");
            }
        }
        Setup wrong = MadeUpOpening::on_2ds(NEAR_BY);
        wrong.text = u"!!!!!!!!!!!!";
        play("from the question about the name", Step::NAME_QUESTION, 2, wrong);

        //  The keyboard cannot be found: no name of twelve signs, but a word to the player.
        MadeUpOpening game(Step::LIST, MadeUpOpening::on_2ds(0x100), 0);
        World world(game);
        FirstScreens screens(game, world);
        check(screens.look() == Screen::PHOTO && !screens.choose_photo(1) && screens.left_to_the_user(), "no keyboard to be found\n" + game.said);
        check(game.step == Step::KEYBOARD && game.done.empty() && game.said.find("type the name yourself") != std::string::npos, "the player types the name\n" + game.said);
        return check.result();
    }
};


}   //  namespace



void add_tests_FirstScreens(UnitTestDatabase& database){
    database.add<Test_Language>();
    database.add<Test_Language_Real>();
    database.add<Test_Language_Careful>();
    database.add<Test_Photo>();
    database.add<Test_Name>();
    database.add<Test_Name_Careful>();
    database.add<Test_Opening>();
}


}
}
}
