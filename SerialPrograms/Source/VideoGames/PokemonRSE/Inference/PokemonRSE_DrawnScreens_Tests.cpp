/*  Drawn Screens Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <deque>
#include <random>
#include <string>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_FishingDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BatteryDryDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_LoadMenuDetector.h"
#include "PokemonRSE_DrawnScreens_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


//  ------------------------------------------------------------------
//  The picture of the game (240 x 160), and of the console.
//  ------------------------------------------------------------------

const uint32_t WHITE = combine_rgb(255, 255, 255);
const uint32_t LETTER = combine_rgb(98, 98, 98);
const uint32_t SHADOW = combine_rgb(213, 213, 205);

class GbaScreen{
public:
    GbaScreen(uint32_t color)
        : m_image(240, 160)
    {
        m_image.fill(color);
    }

    void rect(size_t x, size_t y, size_t width, size_t height, uint32_t color){
        for (size_t r = y; r < y + height; r++){
            for (size_t c = x; c < x + width; c++){
                m_image.pixel(c, r) = color;
            }
        }
    }

    //  Letters of 5 pixels wide in the rows where the game's font has them:
    //  3 to 11 of 16 for a tall one, 6 to 11 for a small one, 7 and 8 for the
    //  dot of the fishing, 10 and 11 for a period.
    void text(size_t x, size_t y, const std::string& letters){
        for (char ch : letters){
            if (ch == ' '){
                x += 3;
                continue;
            }
            if (ch == '*' || ch == '.'){
                const size_t top = y + (ch == '*' ? 7 : 10);
                rect(x, top, 3, 3, SHADOW);
                rect(x, top, 2, 2, LETTER);
                x += ch == '*' ? 8 : 3;
                continue;
            }
            const bool tall = std::isupper((unsigned char)ch) != 0 || std::string("bdfhklt!").find(ch) != std::string::npos;
            const size_t top = tall ? 3 : 6;
            rect(x + 1, y + top, 1, 13 - top, SHADOW);
            rect(x, y + top, 1, 12 - top, LETTER);
            if (ch != '!'){
                rect(x + 5, y + top, 1, 13 - top, SHADOW);
                rect(x + 4, y + top, 1, 12 - top, LETTER);
                rect(x, y + 11, 5, 1, LETTER);
                x += 4;
            }
            x += 2;
        }
    }

    //  A window with a frame round it.
    void window(size_t x, size_t y, size_t width, size_t height, uint32_t frame, uint32_t inside){
        rect(x - 7, y - 7, width + 14, height + 14, frame);
        rect(x, y, width, height, inside);
    }

    //  As the capture card shows it: the picture of the game in its box.
    ImageRGB32 screen(size_t width, size_t height) const{
        const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
        const ImageFloatBox box = GAME_BOX.inner_to_outer({0, 0, 1, 1});
        ImageRGB32 out(width, height);
        for (size_t r = 0; r < height; r++){
            const double y = (((double)r + 0.5) / (double)height - box.y) / box.height * 160;
            for (size_t c = 0; c < width; c++){
                const double x = (((double)c + 0.5) / (double)width - box.x) / box.width * 240;
                out.pixel(c, r) = x < 0 || x >= 240 || y < 0 || y >= 160
                    ? combine_rgb(0, 0, 0)
                    : m_image.pixel((size_t)x, (size_t)y);
            }
        }
        return out;
    }

private:
    ImageRGB32 m_image;
};


//  The field with the text box at the bottom.
GbaScreen text_box(bool emerald){
    GbaScreen ret(combine_rgb(80, 140, 220));
    for (size_t y = 0; y < 160; y += 32){
        ret.rect(0, y, 240, 16, combine_rgb(200, 220, 180));
    }
    ret.rect(0, 113, 240, 47, emerald ? combine_rgb(1, 202, 188) : combine_rgb(124, 186, 229));
    ret.rect(8, 118, 224, 36, WHITE);
    return ret;
}
//  "Oh! A bite!" and the dots of Ruby and Sapphire are two tiles more to the
//  right than Emerald's, and every line a pixel higher.
GbaScreen dots(bool emerald, size_t count, bool bite){
    GbaScreen ret = text_box(emerald);
    const size_t x = emerald ? 16 : 32;
    ret.text(x, emerald ? 121 : 120, std::string(count, '*'));
    if (bite){
        ret.text(x, emerald ? 137 : 136, "Oh! A bite!");
    }
    return ret;
}
GbaScreen words(bool emerald, const std::string& first, const std::string& second = ""){
    GbaScreen ret = text_box(emerald);
    ret.text(16, emerald ? 121 : 120, first);
    ret.text(16, emerald ? 137 : 136, second);
    return ret;
}

//  The screens after "PRESS START". What is not chosen is darkened: in Ruby
//  and Sapphire the background too.
GbaScreen start_screen(bool emerald){
    return GbaScreen(emerald ? combine_rgb(139, 148, 255) : combine_rgb(75, 81, 139));
}
const uint32_t FRAME = combine_rgb(132, 123, 181);
const uint32_t GREY = combine_rgb(143, 143, 143);

GbaScreen battery_dry(bool emerald, const std::string& first, const std::string& second){
    GbaScreen ret = start_screen(emerald);
    const size_t x = emerald ? 16 : 24;
    ret.window(x, 120, emerald ? 208 : 192, 32, FRAME, WHITE);
    ret.text(x, emerald ? 121 : 120, first);
    ret.text(x, emerald ? 137 : 136, second);
    return ret;
}
//  "chosen": the row of the cursor.
GbaScreen main_menu(bool emerald, bool has_save, bool four_rows, size_t chosen){
    GbaScreen ret = start_screen(emerald);
    size_t y = 8;
    size_t row = 0;
    if (has_save){
        ret.window(16, y, 208, 48, FRAME, chosen == row++ ? WHITE : GREY);
        ret.text(16, y + 1, "CONTINUE");
        ret.text(16, y + 17, "PLAYER   TOM       TIME       BO");
        ret.text(16, y + 33, "POKEDEX        BADGES");
        y += 64;
    }
    for (const char* name : {"NEW GAME", "MYSTERY GIFT", "OPTION"}){
        if (!four_rows && std::string(name) == "MYSTERY GIFT"){
            continue;
        }
        ret.window(16, y, 208, 16, FRAME, chosen == row++ ? WHITE : GREY);
        ret.text(16, y + 1, name);
        y += 32;
    }
    return ret;
}


const char* text_name(FishingText text){
    switch (text){
    case FishingText::NO_BOX:   return "NO_BOX";
    case FishingText::DOTS:     return "DOTS";
    case FishingText::BITE:     return "BITE";
    case FishingText::MESSAGE:  return "MESSAGE";
    }
    return "?";
}


class Test_FishingText : public UnitTest{
public:
    Test_FishingText()
        : UnitTest("PokemonRSE::FishingTextDetector - drawn screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;
        auto check = [&](const std::string& what, const GbaScreen& game, FishingText expected){
            for (size_t height : {480u, 720u, 1080u}){
                FishingTextDetector detector(COLOR_RED);
                const FishingText seen = detector.read(game.screen(height * 16 / 9, height));
                if (seen != expected && error.empty()){
                    error = what + " at " + std::to_string(height) + "p was read as " + text_name(seen) +
                        " instead of " + text_name(expected) + ".";
                }
            }
        };
        for (bool emerald : {true, false}){
            const std::string game = emerald ? "Emerald: " : "Ruby and Sapphire: ";
            for (size_t count = 0; count <= 10; count++){
                check(game + std::to_string(count) + " dots", dots(emerald, count, false), FishingText::DOTS);
                check(game + std::to_string(count) + " dots and the bite", dots(emerald, count, true), FishingText::BITE);
            }
            check(game + "nibble", words(emerald, "Not even a nibble..."), FishingText::MESSAGE);
            check(game + "got away", words(emerald, "It got away..."), FishingText::MESSAGE);
            check(game + "on the hook", words(emerald, "A POKEMONs on the hook!"), FishingText::MESSAGE);
            check(
                game + "no rod registered",
                words(emerald, "An item in the BAG can be", "registered to SELECT for easy use."),
                FishingText::MESSAGE
            );
        }
        GbaScreen field(combine_rgb(80, 140, 220));
        check("the field", field, FishingText::NO_BOX);
        check("a black screen", GbaScreen(combine_rgb(0, 0, 0)), FishingText::NO_BOX);
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


class Test_BatteryDry : public UnitTest{
public:
    Test_BatteryDry()
        : UnitTest("PokemonRSE::BatteryDryDetector - drawn screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;
        //  load_menu: 1 seen, 0 not seen, -1 does not matter.
        auto check = [&](const std::string& what, const GbaScreen& game, bool message, int load_menu){
            for (size_t height : {480u, 720u, 1080u}){
                const ImageRGB32 screen = game.screen(height * 16 / 9, height);
                BatteryDryDetector message_detector(COLOR_RED);
                LoadMenuDetector menu(COLOR_RED);
                if (!error.empty()){
                    return;
                }
                if (message_detector.detect(screen) != message){
                    error = what + " at " + std::to_string(height) + "p: the message was " + (message ? "not seen." : "seen.");
                }else if (load_menu >= 0 && menu.detect(screen) != (load_menu == 1)){
                    error = what + " at " + std::to_string(height) + "p: the menu was " + (load_menu == 1 ? "not seen." : "seen.");
                }
            }
        };
        for (bool emerald : {true, false}){
            const std::string game = emerald ? "Emerald: " : "Ruby and Sapphire: ";
            check(game + "the empty message", battery_dry(emerald, "", ""), true, 0);
            check(
                game + "the first page",
                battery_dry(emerald, "The internal battery has run dry.", "The game can be played."),
                true, 0
            );
            check(
                game + "the second page",
                battery_dry(emerald, "However, clock-based events will", "no longer occur."),
                true, 0
            );
            for (bool four_rows : {false, true}){
                for (size_t chosen = 0; chosen < (four_rows ? 4u : 3u); chosen++){
                    check(
                        game + "the menu on row " + std::to_string(chosen + 1),
                        main_menu(emerald, true, four_rows, chosen),
                        false, chosen == 0 ? 1 : 0
                    );
                }
            }
            check(game + "the menu without a save", main_menu(emerald, false, false, 0), false, 1);
            check(game + "the menu without a save, on OPTION", main_menu(emerald, false, false, 1), false, 0);
            check(game + "a text box in the field", words(emerald, "Hello!", "Again!"), false, 0);
            check(game + "the fade to the start", start_screen(emerald), false, 0);
        }
        //  The fade between the title and the menu: LoadMenuDetector takes
        //  the white for the menu, so wait_for_load_menu() looks again.
        check("a white screen", GbaScreen(WHITE), false, -1);
        check("a black screen", GbaScreen(combine_rgb(0, 0, 0)), false, 0);
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


//  ------------------------------------------------------------------
//  A cast in Hoenn, frame by frame, as Task_Fishing() plays it.
//  ------------------------------------------------------------------

class FishingGame{
public:
    enum class Result{ NONE, NIBBLE, GOT_AWAY, HOOKED };

    //  rod: 0 Old, 1 Good, 2 Super.
    FishingGame(int rod, std::minstd_rand& rng)
        : m_rod(rod)
        , m_rng(rng)
    {
        const int more[] = {1, 3, 6};
        m_rounds_needed = 1 + random(more[rod]);
    }

    //  A frame of the game; "a" and "b": the button went down in this frame.
    void frame(bool a, bool b){
        switch (m_state){
        case State::ROD_OUT:
            if (++m_counter >= 60){
                start_dots();
            }
            break;
        case State::DOTS:
            m_counter++;
            if (a){
                early_a = true;
                end(m_rounds == 0 ? Result::NIBBLE : Result::GOT_AWAY);
                break;
            }
            if (m_counter < 20){
                break;
            }
            m_counter = 0;
            if (m_dots < m_dots_needed){
                m_dots++;
                break;
            }
            m_rounds++;
            if (m_rounds == 1 && random(2) == 0){
                end(Result::NIBBLE);
                break;
            }
            m_state = State::BITE;
            m_text = FishingText::BITE;
            bites++;
            break;
        case State::BITE:{
            const int timeouts[] = {36, 33, 30};
            if (++m_counter >= timeouts[m_rod]){
                end(Result::GOT_AWAY);
            }else if (a){
                const int again[3][2] = {{0, 0}, {40, 10}, {70, 30}};
                if (m_rounds < m_rounds_needed || (m_rounds < 2 && again[m_rod][m_rounds] > random(100))){
                    start_dots();
                }else{
                    end(Result::HOOKED);
                }
            }
            break;
        }
        case State::MESSAGE:
            //  The rod goes away first, with the old text still there.
            if (++m_counter < 22){
                break;
            }
            m_text = FishingText::MESSAGE;
            if (m_counter > 60 && (a || b)){
                m_text = FishingText::NO_BOX;
                m_state = State::OVER;
            }
            break;
        case State::OVER:
            break;
        }
    }

    FishingText text() const{ return m_text; }
    bool over() const{ return m_state == State::OVER; }
    Result result() const{ return m_result; }

    bool early_a = false;
    int bites = 0;

private:
    enum class State{ ROD_OUT, DOTS, BITE, MESSAGE, OVER };

    int random(int values){
        return (int)(m_rng() / 7 % (unsigned)values);
    }
    void start_dots(){
        const int value = random(10);
        m_dots_needed = m_rounds == 0 ? std::min(value + 4, 10) : value + 1;
        m_dots = 0;
        m_counter = 0;
        m_state = State::DOTS;
        m_text = FishingText::DOTS;
    }
    void end(Result how){
        m_result = how;
        m_state = State::MESSAGE;
        m_counter = 0;
    }

    const int m_rod;
    std::minstd_rand& m_rng;
    State m_state = State::ROD_OUT;
    FishingText m_text = FishingText::NO_BOX;
    Result m_result = Result::NONE;
    int m_counter = 0;
    int m_dots = 0;
    int m_dots_needed = 0;
    int m_rounds = 0;
    int m_rounds_needed = 0;
};


class Test_FishingReactions : public UnitTest{
public:
    //  Delays in frames of the game: how old the picture is when it is looked
    //  at, and how long a button takes to arrive.
    Test_FishingReactions(int rod, int video_delay, int input_delay, bool in_time)
        : UnitTest(
            "PokemonRSE::FishingReactions - rod " + std::to_string(rod) + ", " +
            std::to_string(video_delay) + " + " + std::to_string(input_delay) + " frames late"
        )
        , m_rod(rod)
        , m_video_delay(video_delay)
        , m_input_delay(input_delay)
        , m_in_time(in_time)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::minstd_rand rng(1);
        int hooked = 0;
        int nibbles = 0;
        int got_away = 0;
        for (int cast = 0; cast < 2000; cast++){
            FishingGame game(m_rod, rng);
            FishingReactions reactions;
            std::deque<FishingText> video(m_video_delay + 1, FishingText::NO_BOX);
            int a_at = -1;
            int b_at = -1;
            int busy_until = 0;
            int frame = 0;
            for (; frame < 3000 && !game.over(); frame++){
                game.frame(frame == a_at, frame == b_at);
                video.push_back(game.text());
                video.pop_front();
                if (frame < busy_until){
                    continue;
                }
                const WallClock now = WallClock(std::chrono::seconds(1000000 + cast * 100)) +
                    std::chrono::microseconds((int64_t)frame * 16743);
                switch (reactions.on_frame(video.front(), now)){
                case FishingReactions::Action::PULL:
                    //  A is held for 100 ms, and the program waits for it.
                    a_at = frame + m_input_delay;
                    busy_until = frame + 6;
                    break;
                case FishingReactions::Action::CLOSE:
                    b_at = frame + m_input_delay;
                    busy_until = frame + 12;
                    break;
                case FishingReactions::Action::NONE:
                    break;
                }
            }
            if (!game.over()){
                return "Cast " + std::to_string(cast + 1) + " did not end.";
            }
            if (game.early_a){
                return "Cast " + std::to_string(cast + 1) + ": A was pressed in the dots.";
            }
            if (!reactions.fishing() || reactions.bites() != game.bites){
                return "Cast " + std::to_string(cast + 1) + ": saw " + std::to_string(reactions.bites()) +
                    " bites of " + std::to_string(game.bites) + ".";
            }
            switch (game.result()){
            case FishingGame::Result::HOOKED:   hooked++; break;
            case FishingGame::Result::GOT_AWAY: got_away++; break;
            default:                            nibbles++; break;
            }
        }
        const std::string summary = std::to_string(hooked) + " on the hook, " + std::to_string(got_away) +
            " got away, " + std::to_string(nibbles) + " without a bite";
        logger.log(summary);
        if (nibbles < 800 || nibbles > 1200){
            return "The game does not bite half of the time: " + summary;
        }
        if (m_in_time ? got_away != 0 : hooked != 0){
            return "Not what the delay should give: " + summary;
        }
        return true;
    }

private:
    const int m_rod;
    const int m_video_delay;
    const int m_input_delay;
    const bool m_in_time;
};


//  A text that is not of the fishing: closed, and the rod was not in the water.
class Test_FishingOtherText : public UnitTest{
public:
    Test_FishingOtherText()
        : UnitTest("PokemonRSE::FishingReactions - another text")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        FishingReactions reactions;
        const WallClock start = WallClock(std::chrono::seconds(1000000));
        FishingReactions::Action action = FishingReactions::Action::NONE;
        int ms = 0;
        for (; ms < 3000 && action == FishingReactions::Action::NONE; ms += 17){
            //  The box is empty for its first quarter of a second.
            const FishingText text = ms < 300
                ? FishingText::NO_BOX
                : ms < 550 ? FishingText::DOTS : FishingText::MESSAGE;
            action = reactions.on_frame(text, start + std::chrono::milliseconds(ms));
        }
        if (action != FishingReactions::Action::CLOSE || ms > 750){
            return "The text was not closed.";
        }
        if (reactions.fishing() || reactions.bites() != 0){
            return "It was taken for fishing.";
        }
        return true;
    }
};


//  On a busy computer more frames come before the program has closed the wait.
class Test_FishingWatcher : public UnitTest{
public:
    Test_FishingWatcher()
        : UnitTest("PokemonRSE::FishingWatcher - a frame after the bite")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const ImageRGB32 bite = dots(true, 5, true).screen(1280, 720);
        const WallClock start = WallClock(std::chrono::seconds(1000000));
        FishingWatcher watcher(COLOR_RED);
        for (int frame = 0; frame < 3; frame++){
            if (!watcher.process_frame(bite, start + std::chrono::milliseconds(17 * frame))){
                return "The wait does not end at the bite.";
            }
        }
        if (watcher.take_action() != FishingReactions::Action::PULL){
            return "The bite was wiped out by the frame after it.";
        }
        if (watcher.process_frame(bite, start + std::chrono::milliseconds(150)) ||
            watcher.take_action() != FishingReactions::Action::NONE ||
            watcher.reactions().bites() != 1
        ){
            return "The same bite was pulled in twice.";
        }
        return true;
    }
};


}


void add_tests_drawn_screens(UnitTestDatabase& database){
    database.add<Test_FishingText>();
    database.add<Test_BatteryDry>();
    database.add<Test_FishingOtherText>();
    database.add<Test_FishingWatcher>();
    //  From a fast setup to a slow one (300 to 400 ms in all), and one that is
    //  too late for every rod.
    for (int rod = 0; rod < 3; rod++){
        database.add<Test_FishingReactions>(rod, 2, 1, true);
        database.add<Test_FishingReactions>(rod, 6, 3, true);
        database.add<Test_FishingReactions>(rod, 14, 10, true);
        database.add<Test_FishingReactions>(rod, 30, 10, false);
    }
}



}
}
}
