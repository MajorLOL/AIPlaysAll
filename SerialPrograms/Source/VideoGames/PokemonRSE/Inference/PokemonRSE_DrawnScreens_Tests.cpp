/*  Drawn Screens Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <deque>
#include <functional>
#include <random>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "VideoGames/PokemonRSE/PokemonRSE_LeaveBattle.h"
#include "VideoGames/PokemonRSE/PokemonRSE_ResetWait.h"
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


//  A capture card that compresses the picture (MJPEG, 4:2:0) keeps little more
//  of the colour than the average of 16 x 16 pixels; the brightness stays.
ImageRGB32 compressed(const ImageRGB32& image){
    const size_t SIZE = 16;
    ImageRGB32 out(image.width(), image.height());
    for (size_t top = 0; top < image.height(); top += SIZE){
        for (size_t left = 0; left < image.width(); left += SIZE){
            const size_t bottom = std::min(top + SIZE, image.height());
            const size_t right = std::min(left + SIZE, image.width());
            auto light = [](uint32_t pixel){
                const Color color(pixel);
                return 0.299 * color.red() + 0.587 * color.green() + 0.114 * color.blue();
            };
            double blue = 0;
            double red = 0;
            for (size_t r = top; r < bottom; r++){
                for (size_t c = left; c < right; c++){
                    const Color color(image.pixel(c, r));
                    const double y = light(image.pixel(c, r));
                    blue += color.blue() - y;
                    red += color.red() - y;
                }
            }
            const double pixels = (double)((bottom - top) * (right - left));
            blue /= pixels;
            red /= pixels;
            const double green = -(0.299 * red + 0.114 * blue) / 0.587;
            for (size_t r = top; r < bottom; r++){
                for (size_t c = left; c < right; c++){
                    const double y = light(image.pixel(c, r));
                    auto part = [](double value){ return (uint8_t)std::clamp(value + 0.5, 0., 255.); };
                    out.pixel(c, r) = combine_rgb(part(y + red), part(y + green), part(y + blue));
                }
            }
        }
    }
    return out;
}


class Test_LoadMenuCompressed : public UnitTest{
public:
    Test_LoadMenuCompressed()
        : UnitTest("PokemonRSE::LoadMenuDetector - a compressed picture")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (bool emerald : {true, false}){
            for (bool four_rows : {false, true}){
                for (size_t chosen : {0u, 1u}){
                    for (size_t height : {480u, 720u, 1080u}){
                        LoadMenuDetector menu(COLOR_RED);
                        //  The first of the game's frames is dark green outside.
                        GbaScreen game = main_menu(emerald, true, four_rows, chosen);
                        for (size_t y = 0; y < (four_rows ? 160u : 128u); y += y == 0 ? 64 : 32){
                            game.rect(8, y + 1, 1, y == 0 ? 62 : 30, combine_rgb(57, 115, 57));
                            game.rect(231, y + 1, 1, y == 0 ? 62 : 30, combine_rgb(57, 115, 57));
                        }
                        const ImageRGB32 screen = compressed(game.screen(height * 16 / 9, height));
                        if (menu.detect(screen) != (chosen == 0)){
                            return std::string(emerald ? "Emerald" : "Ruby and Sapphire") + ", row " + std::to_string(chosen + 1)
                                + " at " + std::to_string(height) + "p: the menu was " + (chosen == 0 ? "not seen." : "seen.");
                        }
                    }
                }
            }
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
            //  Lines of another language, as long as the box. Not the words of the game.
            check(
                game + "a page with two lines as long as the box",
                battery_dry(emerald, "Die Batterie ist leer und die Uhr im Spiel", "Zeitgebundene Ereignisse im Spiel und mehr"),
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


//  ------------------------------------------------------------------
//  The battle: what is on the screen, and the way out of it.
//  ------------------------------------------------------------------

const uint32_t TEAL = combine_rgb(106, 164, 164);

//  Somewhere in the grass, with the player's HP in its box.
GbaScreen battle(){
    GbaScreen ret(combine_rgb(200, 232, 160));
    ret.rect(0, 64, 240, 48, combine_rgb(160, 208, 120));
    ret.rect(135, 74, 92, 36, combine_rgb(82, 106, 98));
    ret.rect(138, 77, 85, 26, combine_rgb(255, 255, 222));
    ret.rect(0, 112, 240, 48, combine_rgb(74, 65, 82));
    return ret;
}
GbaScreen battle_text(bool arrow){
    GbaScreen ret = battle();
    ret.rect(8, 117, 224, 40, TEAL);
    ret.text(20, 121, "Wild TRAPINCH");
    ret.text(20, 137, "appeared!");
    if (arrow){
        ret.rect(80, 142, 8, 5, combine_rgb(255, 57, 41));
    }
    return ret;
}
//  "wide_frame": as with half of the frames that the player can choose, whose
//  inner edge has a color. "cursor" on RUN: in Ruby and Sapphire an outline.
GbaScreen battle_menu(bool emerald, bool wide_frame = false, bool cursor = false){
    GbaScreen ret = battle();
    ret.rect(8, 117, 128, 40, TEAL);
    const size_t x = emerald ? 126 : 142;
    ret.rect(x - 6, 113, 240 - x, 46, combine_rgb(82, 98, 156));
    ret.rect(x, 117, 234 - x, 40, WHITE);
    if (wide_frame){
        const size_t edge = emerald ? 3 : 2;
        ret.rect(x, 117, 234 - x, edge, combine_rgb(222, 180, 82));
        ret.rect(x, 157 - edge - 2, 234 - x, edge + 2, combine_rgb(222, 180, 82));
    }
    if (cursor && !emerald){
        ret.rect(190, 136, 42, 16, combine_rgb(255, 57, 41));
        ret.rect(192, 138, 38, 12, WHITE);
    }
    ret.text(x + 10, 121, "FIGHT BAG");
    ret.text(x + 10, 137, "POKeMON RUN");
    return ret;
}
//  "right": the longest answer that a language has, in the second row.
GbaScreen battle_question(bool emerald, const std::string& yes, const std::string& no){
    GbaScreen ret = battle_text(false);
    ret.rect(192, 64, 48, 48, combine_rgb(82, 98, 156));
    ret.rect(200, 72, 32, 32, WHITE);
    //  Emerald has an arrow before the letters; Ruby and Sapphire have a frame
    //  round the row.
    if (emerald){
        ret.rect(201, 76, 4, 8, LETTER);
        ret.text(208, 73, yes);
        ret.text(208, 89, no);
    }else{
        ret.rect(200, 72, 32, 16, combine_rgb(255, 57, 41));
        ret.rect(202, 74, 28, 12, WHITE);
        ret.text(200, 72, yes);
        ret.text(200, 88, no);
    }
    return ret;
}
//  The numbers of a new level hide the right end of the text box in Emerald.
GbaScreen new_level(){
    GbaScreen ret = battle_text(false);
    ret.rect(152, 64, 80, 88, WHITE);
    ret.text(160, 72, "ATTACK");
    return ret;
}
GbaScreen party(bool emerald){
    GbaScreen ret(emerald ? combine_rgb(138, 153, 41) : combine_rgb(90, 120, 180));
    if (!emerald){
        ret.rect(4, 4, 232, 4, combine_rgb(139, 33, 23));
    }
    ret.rect(4, 132, 176, 24, WHITE);
    ret.text(10, 136, "Choose a POKeMON.");
    return ret;
}

class Test_BattleScreen : public UnitTest{
public:
    Test_BattleScreen()
        : UnitTest("PokemonRSE::read_battle_screen - drawn screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;
        auto check = [&](const std::string& name, const GbaScreen& gba, BattleScreen expected){
            for (size_t height : {720, 1080}){
                const BattleScreen seen = read_battle_screen(gba.screen(height * 16 / 9, height));
                if (seen != expected && error.empty()){
                    error = name + " (" + std::to_string(height) + "p) gives " + std::to_string((int)seen) +
                        " instead of " + std::to_string((int)expected) + ".";
                }
            }
        };
        for (bool emerald : {false, true}){
            const std::string game = emerald ? "Emerald, " : "Ruby/Sapphire, ";
            check(game + "the menu", battle_menu(emerald), BattleScreen::MENU);
            check(game + "the menu in a wide frame", battle_menu(emerald, true), BattleScreen::MENU);
            check(game + "the menu with the cursor on RUN", battle_menu(emerald, false, true), BattleScreen::MENU);
            check(game + "the menu in a wide frame with the cursor on RUN", battle_menu(emerald, true, true), BattleScreen::MENU);
            check(game + "YES/NO", battle_question(emerald, "YES", "NO"), BattleScreen::YES_NO);
            check(game + "JA/NEIN", battle_question(emerald, "JA", "NEIN"), BattleScreen::YES_NO);
            check(game + "the party", party(emerald), BattleScreen::PARTY);
            check(game + "a text box in the field", text_box(emerald), BattleScreen::OTHER);
        }
        check("a text", battle_text(false), BattleScreen::TEXT);
        check("a text with an arrow", battle_text(true), BattleScreen::ARROW);
        check("a new level", new_level(), BattleScreen::OTHER);
        check("a black screen", GbaScreen(combine_rgb(0, 0, 0)), BattleScreen::BLACK);
        check("a white screen", GbaScreen(WHITE), BattleScreen::OTHER);
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


//  A wild battle as the game plays it, a list of screens and what each button
//  does there.
class WildBattle{
public:
    struct Setup{
        std::string name;
        bool fight;             //  May the program attack?
        int refused = 0;        //  RUN refused before the turn, this many times.
        int failed = 0;         //  "Can't escape!", and the foe has its turn.
        int foe_hp = 3;         //  In hits.
        int faint_at = 0;       //  The lead faints in this turn of the foe.
        int fainted = 0;        //  So many that cannot be sent out after it.
        bool flees = false;     //  The foe itself, in its first turn (Latios).
        bool new_move = false;  //  After the win.
        bool evolution = false;
        bool sea = false;       //  Looks like the text box after the battle.
        int lost = 0;           //  So many of 100 buttons get lost.

        LeaveBattle::Action expected = LeaveBattle::Action::LEFT;
        int runs = 1;
        int turns = 0;
    };

    WildBattle(const Setup& setup, uint32_t seed)
        : m_setup(setup)
        , m_random(seed)
        , m_refused(setup.refused)
        , m_failed(setup.failed)
        , m_foe_hp(setup.foe_hp)
    {
        show(State::MENU);
    }

    enum class Button{ A, B, UP, DOWN, LEFT, RIGHT };

    BattleScreen screen() const{
        switch (m_state){
        case State::MENU:           return BattleScreen::MENU;
        case State::MOVES:          return BattleScreen::OTHER;
        case State::BAG:
        case State::BAG_MENU:       return BattleScreen::OTHER;
        case State::OWN_PARTY:
        case State::OWN_PARTY_MENU:
        case State::PARTY:
        case State::PARTY_MENU:
        case State::NO_ENERGY:      return BattleScreen::PARTY;
        case State::NEXT_ONE:
        case State::DELETE_MOVE:
        case State::STOP_LEARNING:  return BattleScreen::YES_NO;
        case State::PICK_MOVE:
        case State::LEVEL:          return BattleScreen::OTHER;
        case State::FADE:           return BattleScreen::BLACK;
        case State::EVOLVING:       return BattleScreen::TEXT;
        case State::FIELD:          return m_setup.sea ? BattleScreen::TEXT : BattleScreen::OTHER;
        case State::PRINTING:       return BattleScreen::TEXT;
        case State::WAITING:        return BattleScreen::ARROW;
        }
        return BattleScreen::OTHER;
    }

    void wait(int ms){
        m_ms += ms;
        if (m_state == State::PRINTING && m_ms >= m_duration){
            m_waits ? show(State::WAITING) : next();
        }else if (m_state == State::FADE && m_ms >= 600){
            next();
        }else if (m_state == State::EVOLVING && m_ms >= 9000){
            evolved = true;
            text(1500, true, [this]{ field(); });
        }
    }
    void press(Button button){
        if ((int)(m_random() % 100) < m_setup.lost){
            return;
        }
        const bool a = button == Button::A;
        const bool b = button == Button::B;
        switch (m_state){
        case State::MENU:
            if (move_cursor(button) || !a){
                break;
            }
            if (m_cursor == 0){
                show(State::MOVES);
            }else if (m_cursor == 3){
                run();
            }else if (m_cursor == 1){
                fade([this]{ show(State::BAG); });
            }else{
                fade([this]{ show(State::OWN_PARTY); });
            }
            break;
        case State::BAG:
        case State::OWN_PARTY:
            if (a){
                show(m_state == State::BAG ? State::BAG_MENU : State::OWN_PARTY_MENU);
            }else if (b){
                //  The battle fades in with its text box, before the menu.
                fade([this]{ text(400, false, [this]{ show(State::MENU); }); });
            }
            break;
        case State::BAG_MENU:
        case State::OWN_PARTY_MENU:
            if (a){
                bag_or_switch = true;
            }else if (b){
                show(m_state == State::BAG_MENU ? State::BAG : State::OWN_PARTY);
            }
            break;
        case State::MOVES:
            if (a){
                attacks++;
                m_foe_hp--;
                text(3000, false, [this]{ m_foe_hp > 0 ? foe() : won(); });
            }else if (b){
                show(State::MENU);
            }
            break;
        case State::WAITING:
            if (a || b){
                next();
            }
            break;
        case State::NEXT_ONE:
            if (a){
                fade([this]{ m_slot = 0; show(State::PARTY); });
            }else if (b){
                text(700, true, [this]{ fade([this]{ m_slot = 0; show(State::PARTY); }); });
            }
            break;
        case State::PARTY:
            if (button == Button::DOWN){
                m_slot = (m_slot + 1) % 7;
            }else if (a && m_slot < 6){
                show(State::PARTY_MENU);
            }
            break;
        case State::PARTY_MENU:
            if (b){
                show(State::PARTY);
            }else if (a && m_slot > m_setup.fainted){
                //  The next one is a Flying type: Arena Trap does not hold it.
                m_refused = 0;
                m_cursor = 0;
                fade([this]{ text(2500, false, [this]{ show(State::MENU); }); });
            }else if (a){
                show(State::NO_ENERGY);
            }
            break;
        case State::NO_ENERGY:
            if (a || b){
                show(State::PARTY);
            }
            break;
        case State::LEVEL:
            if (a || b){
                m_setup.new_move ? new_move() : over();
            }
            break;
        case State::DELETE_MOVE:
            if (a){
                fade([this]{ show(State::PICK_MOVE); });
            }else if (b){
                text(1000, false, [this]{ show(State::STOP_LEARNING); });
            }
            break;
        case State::PICK_MOVE:
            if (a){
                forgotten = true;
                over();
            }else if (b){
                fade([this]{ text(1000, false, [this]{ show(State::STOP_LEARNING); }); });
            }
            break;
        case State::STOP_LEARNING:
            if (a){
                text(1000, true, [this]{ over(); });
            }else if (b){
                new_move();
            }
            break;
        case State::EVOLVING:
            if (b && m_ms >= 1000){
                text(1000, true, [this]{ field(); });
            }
            break;
        default:
            break;
        }
    }

    bool in_field() const{ return m_state == State::FIELD; }

    int attacks = 0;
    bool bag_or_switch = false;
    bool forgotten = false;
    bool evolved = false;

private:
    enum class State{
        MENU, MOVES, BAG, BAG_MENU, OWN_PARTY, OWN_PARTY_MENU, PRINTING, WAITING,
        NEXT_ONE, PARTY, PARTY_MENU, NO_ENERGY, LEVEL,
        DELETE_MOVE, PICK_MOVE, STOP_LEARNING, EVOLVING, FADE, FIELD,
    };

    void show(State state){
        m_state = state;
        m_ms = 0;
    }
    void text(int ms, bool waits, std::function<void()> after){
        show(State::PRINTING);
        m_duration = ms;
        m_waits = waits;
        m_after = std::move(after);
    }
    void fade(std::function<void()> after){
        show(State::FADE);
        m_after = std::move(after);
    }
    //  A copy: what comes next can set m_after again.
    void next(){
        const std::function<void()> after = m_after;
        after();
    }
    void field(){
        fade([this]{ show(State::FIELD); });
    }

    bool move_cursor(Button button){
        switch (button){
        case Button::RIGHT: m_cursor |= 1; return true;
        case Button::LEFT:  m_cursor &= ~1; return true;
        case Button::DOWN:  m_cursor |= 2; return true;
        case Button::UP:    m_cursor &= ~2; return true;
        default:            return false;
        }
    }
    void run(){
        if (m_refused > 0){
            m_refused--;
            text(800, true, [this]{ show(State::MENU); });
        }else if (m_failed > 0){
            m_failed--;
            text(600, true, [this]{ foe(); });
        }else{
            text(700, true, [this]{ field(); });
        }
    }
    void foe(){
        m_foe_turns++;
        if (m_setup.flees){
            text(1200, false, [this]{ field(); });
        }else if (m_foe_turns == m_setup.faint_at){
            text(3000, true, [this]{ text(700, false, [this]{ show(State::NEXT_ONE); }); });
        }else{
            text(5000, false, [this]{ show(State::MENU); });
        }
    }
    void won(){
        text(2000, true, [this]{        //  "fainted!"
            text(2500, true, [this]{    //  "EXP. Points!", "grew to LV. 21!"
                show(State::LEVEL);
            });
        });
    }
    void new_move(){
        text(1200, true, [this]{
            text(1200, true, [this]{
                text(1200, false, [this]{ show(State::DELETE_MOVE); });
            });
        });
    }
    void over(){
        if (m_setup.evolution){
            fade([this]{ show(State::EVOLVING); });
        }else{
            field();
        }
    }

    const Setup m_setup;
    std::mt19937 m_random;
    State m_state = State::MENU;
    int m_ms = 0;
    int m_duration = 0;
    bool m_waits = false;
    std::function<void()> m_after;

    int m_refused;
    int m_failed;
    int m_foe_hp;
    int m_foe_turns = 0;
    int m_cursor = 0;
    int m_slot = 0;
};


class Test_LeaveBattle : public UnitTest{
public:
    Test_LeaveBattle(WildBattle::Setup setup)
        : UnitTest("PokemonRSE::LeaveBattle - " + setup.name)
        , m_setup(std::move(setup))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const uint32_t rounds = m_setup.lost > 0 ? 200 : 1;
        for (uint32_t seed = 0; seed < rounds; seed++){
            const std::string error = play(logger, seed);
            if (!error.empty()){
                return "Round " + std::to_string(seed) + ": " + error;
            }
        }
        return true;
    }

private:
    std::string play(Logger& logger, uint32_t seed) const{
        using Button = WildBattle::Button;
        using Action = LeaveBattle::Action;

        WildBattle game(m_setup, seed);
        LeaveBattle battle(m_setup.fight);
        //  The picture is 100 ms late.
        std::deque<BattleScreen> video(3, game.screen());
        int ms = 0;
        auto wait = [&](int duration){
            for (int c = 0; c < duration; c += 50){
                game.wait(50);
                ms += 50;
                video.push_back(game.screen());
                video.pop_front();
            }
        };
        //  As leave_battle() in PokemonRSE_Navigation.cpp presses them.
        auto press = [&](Button button, int duration){
            game.press(button);
            wait(duration);
        };
        Action action = Action::NONE;
        while (ms < 20 * 60 * 1000){
            action = battle.next(
                video.front(),
                WallClock(std::chrono::seconds(1000000)) + std::chrono::milliseconds(ms)
            );
            switch (action){
            case Action::NONE:
                wait(50);
                continue;
            case Action::RUN:
                press(Button::RIGHT, 300);
                press(Button::DOWN, 300);
                press(Button::A, 500);
                continue;
            case Action::FIGHT:
                press(Button::UP, 300);
                press(Button::LEFT, 300);
                press(Button::UP, 300);
                press(Button::LEFT, 300);
                press(Button::A, 800);
                press(Button::UP, 300);
                press(Button::LEFT, 300);
                press(Button::A, 800);
                continue;
            case Action::CLOSE:
                press(Button::B, 400);
                continue;
            case Action::YES:
                press(Button::A, 400);
                continue;
            case Action::NEXT_POKEMON:
                press(Button::B, 800);
                press(Button::DOWN, 500);
                press(Button::A, 800);
                press(Button::A, 1650);
                continue;
            case Action::LEFT:
            case Action::REFUSED:
            case Action::STUCK:
                break;
            }
            break;
        }
        if (seed == 0){
            logger.log(
                std::to_string(battle.runs()) + " x RUN, " + std::to_string(game.attacks) + " attacks, " +
                std::to_string(ms / 1000) + " seconds"
            );
        }
        if (action != m_setup.expected){
            return "It ended with " + std::to_string((int)action) + " after " + std::to_string(ms) + " ms.";
        }
        if (game.in_field() != (action == Action::LEFT)){
            return std::string("The battle is ") + (game.in_field() ? "" : "not ") + "over.";
        }
        if (game.bag_or_switch || game.forgotten || game.evolved){
            return "An item was used, the lead was switched, a move was forgotten, or the lead evolved.";
        }
        if (!m_setup.fight && game.attacks != 0){
            return "It attacked a Pokemon that has to be met again.";
        }
        if (m_setup.lost == 0 && (battle.runs() != m_setup.runs || game.attacks != m_setup.turns)){
            return std::to_string(battle.runs()) + " x RUN and " + std::to_string(game.attacks) + " attacks.";
        }
        return "";
    }

private:
    const WildBattle::Setup m_setup;
};


//  The wait after a reset, for a game with and without a working clock.
class Test_ResetWait : public UnitTest{
public:
    Test_ResetWait()
        : UnitTest("PokemonRSE::ResetWait")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        if (gba_frames(0) != Milliseconds(0) || gba_frames(1) != Milliseconds(16) || gba_frames(3600) != Milliseconds(60273)){
            return "The length of a frame.";
        }
        if (gba_frames(MAX_RESET_WAIT_FRAMES) < std::chrono::minutes(59) || gba_frames(MAX_RESET_WAIT_FRAMES) > std::chrono::minutes(61)){
            return "The longest wait.";
        }
        {
            ResetWaitOption option(true);
            for (size_t c = 0; c < 200; c++){
                const Milliseconds wait = option.next(logger, false);
                if (wait < Milliseconds(0) || wait > Milliseconds(5000) || option.FRAMES != 0){
                    return "With a clock: 0 to 5 seconds, and nothing is counted.";
                }
            }
        }
        {
            //  The message of the game is enough. A reset without it does not count.
            ResetWaitOption option(true);
            for (uint32_t c = 0; c < 200; c++){
                if (option.next(logger, true) != gba_frames(c)){
                    return "A dry battery: one frame more each time.";
                }
            }
            option.next(logger, false);
            if (option.FRAMES != 200){
                return "A dry battery: only its own resets count.";
            }
        }
        {
            //  A next run goes on. After the longest wait: from the start.
            ResetWaitOption option(true);
            option.SAME_NUMBERS = true;
            option.FRAMES.set(MAX_RESET_WAIT_FRAMES - 1);
            for (uint32_t frames : {MAX_RESET_WAIT_FRAMES - 1, MAX_RESET_WAIT_FRAMES, (uint32_t)0, (uint32_t)1}){
                if (option.next(logger, false) != gba_frames(frames)){
                    return "Going on where the last run stopped.";
                }
            }
        }
        return true;
    }
};


}


void add_tests_drawn_screens(UnitTestDatabase& database){
    database.add<Test_FishingText>();
    database.add<Test_BatteryDry>();
    database.add<Test_LoadMenuCompressed>();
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

    database.add<Test_BattleScreen>();
    using Action = LeaveBattle::Action;
    for (const WildBattle::Setup& setup : std::vector<WildBattle::Setup>{
        {.name = "away at once", .fight = true},
        {.name = "away at once, in front of the sea", .fight = true, .sea = true},
        {.name = "a slower lead", .fight = true, .failed = 3, .runs = 4},
        {.name = "a slower lead, a legendary", .fight = false, .failed = 7, .runs = 8},
        {.name = "the foe flees", .fight = true, .failed = 1, .flees = true, .runs = 1},
        {.name = "Arena Trap", .fight = true, .refused = 99, .runs = 5, .turns = 3},
        {.name = "Arena Trap, in front of the sea", .fight = true, .refused = 99, .sea = true, .runs = 5, .turns = 3},
        {.name = "Arena Trap, no fight", .fight = false, .refused = 99, .expected = Action::REFUSED, .runs = 10},
        {
            .name = "Arena Trap, a new move and an evolution",
            .fight = true, .refused = 99, .new_move = true, .evolution = true, .runs = 5, .turns = 3
        },
        {
            .name = "Arena Trap, the lead faints and two more had fainted",
            .fight = true, .refused = 99, .foe_hp = 9, .faint_at = 2, .fainted = 2, .runs = 1, .turns = 2
        },
        {
            .name = "a foe that does not faint",
            .fight = true, .refused = 99, .foe_hp = 999, .expected = Action::STUCK, .runs = 5, .turns = 30
        },
        {.name = "lost buttons", .fight = true, .failed = 2, .lost = 5},
        {.name = "lost buttons, a legendary", .fight = false, .failed = 2, .lost = 5},
        {
            .name = "lost buttons, Arena Trap and a new move",
            .fight = true, .refused = 99, .new_move = true, .evolution = true, .lost = 5
        },
    }){
        database.add<Test_LeaveBattle>(setup);
    }

    database.add<Test_ResetWait>();
}



}
}
}
