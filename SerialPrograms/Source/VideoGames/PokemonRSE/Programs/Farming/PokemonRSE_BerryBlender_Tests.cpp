/*  Berry Blender Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The arrow, the markers and the windows are read from pictures that are drawn here (plain shapes in the colors and
 *  places of the game, none of its graphics), and the timing plays against a blender that hides its delay.
 *
 */

#include <algorithm>
#include <cmath>
#include <deque>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BerryPocketReader.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_BlenderDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_BlenderBerryTable.h"
#include "PokemonRSE_BlenderTiming.h"
#include "PokemonRSE_BerryBlender_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


constexpr double PI = 3.14159265358979323846;

//  A picture of 1280 x 720 with the game in its box. Coordinates in pixels of the GBA.
class DrawnGame{
public:
    explicit DrawnGame(uint32_t color)
        : m_image(1280, 720)
        , m_box(GameSettings::instance().GAME_BOX)
    {
        m_image.fill(0xff101010);
        box(0, 0, 240, 160, color);
    }
    const ImageRGB32& image() const{ return m_image; }

    //  Everything for which "inside" is true.
    template <typename Inside>
    void shape(double x0, double y0, double width, double height, uint32_t color, const Inside& inside){
        const double left = m_box.x * 1280;
        const double top = m_box.y * 720;
        const double scale_x = m_box.width * 1280 / 240;
        const double scale_y = m_box.height * 720 / 160;
        const size_t end_x = std::min(static_cast<size_t>(left + (x0 + width) * scale_x + 0.5), m_image.width());
        const size_t end_y = std::min(static_cast<size_t>(top + (y0 + height) * scale_y + 0.5), m_image.height());
        for (size_t y = static_cast<size_t>(top + y0 * scale_y + 0.5); y < end_y; y++){
            for (size_t x = static_cast<size_t>(left + x0 * scale_x + 0.5); x < end_x; x++){
                if (inside((static_cast<double>(x) + 0.5 - left) / scale_x, (static_cast<double>(y) + 0.5 - top) / scale_y)){
                    m_image.pixel(x, y) = color;
                }
            }
        }
    }
    void box(double x, double y, double width, double height, uint32_t color){
        shape(x, y, width, height, color, [](double, double){ return true; });
    }
    void disc(double middle_x, double middle_y, double radius, uint32_t color){
        shape(middle_x - radius, middle_y - radius, 2 * radius, 2 * radius, color, [&](double x, double y){
            return std::hypot(x - middle_x, y - middle_y) <= radius;
        });
    }

private:
    ImageRGB32 m_image;
    ImageFloatBox m_box;
};

constexpr uint32_t MACHINE_BLUE = 0xffb4c5e6;
constexpr uint32_t PAPER = 0xffffffff;
constexpr uint32_t MARKER_RED = 0xffff3100;
constexpr uint32_t MARKER_DARK = 0xff7b2010;

//  The machine with an arrow that points to this place.
DrawnGame drawn_machine(double position, bool left, bool right){
    DrawnGame ret(MACHINE_BLUE);
    ret.box(0, 4, 240, 2, 0xff080052);
    ret.disc(120, 80, 38, 0xff7391b4);
    ret.disc(72, 32, 11, left ? MARKER_RED : MARKER_DARK);
    ret.disc(168, 32, 11, right ? MARKER_RED : MARKER_DARK);
    ret.disc(72, 128, 11, MARKER_RED);
    ret.disc(168, 128, 11, MARKER_RED);
    const double angle = position / BLENDER_TURN * 2 * PI;
    const double tip_x = -std::sin(angle);
    const double tip_y = -std::cos(angle);
    const double middle_x = 120 + 14 * tip_x;
    const double middle_y = 80 + 14 * tip_y;
    ret.shape(60, 20, 120, 120, 0xfff67352, [&](double x, double y){
        const double dx = x - middle_x;
        const double dy = y - middle_y;
        const double along = (dx * tip_x + dy * tip_y) / 17;
        const double across = (dx * tip_y - dy * tip_x) / 4.5;
        return along * along + across * across <= 1;
    });
    return ret;
}


class Test_BlenderArrow : public UnitTest{
public:
    Test_BlenderArrow()
        : UnitTest("PokemonRSE::Berry Blender - Arrow")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (int position = 100; position < 65536; position += 1777){
            const DrawnGame game = drawn_machine(position, true, true);
            const std::optional<double> read = read_blender_arrow(game.image());
            if (!read){
                return "No arrow at " + std::to_string(position);
            }
            //  The game draws in steps of 256 and is half a step further on average. Here it is exactly there.
            const double off = blender_distance(*read, position + 128);
            if (std::abs(off) > 250){
                return "The arrow at " + std::to_string(position) + " was read as " + std::to_string(*read);
            }
        }
        if (read_blender_arrow(DrawnGame(MACHINE_BLUE).image())){
            return "An arrow where there is none";
        }
        if (std::abs(blender_distance(100, 65436) - 200) > 0.01 || std::abs(blender_distance(65436, 100) + 200) > 0.01){
            return "The distance over the top is wrong";
        }
        return true;
    }
};


class Test_BlenderScreens : public UnitTest{
public:
    Test_BlenderScreens()
        : UnitTest("PokemonRSE::Berry Blender - Screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const DrawnGame four = drawn_machine(0x4000, true, true);
        const DrawnGame three = drawn_machine(0x4000, false, true);
        if (read_blender_view(four.image()) != BlenderView::MACHINE){
            return "The machine was not recognized";
        }
        const double lit = read_blender_marker(four.image(), BlenderSide::TOP_LEFT).red;
        const double dark = read_blender_marker(three.image(), BlenderSide::TOP_LEFT).red;
        if (lit < 0.2 || dark > 0.02 || read_blender_marker(three.image(), BlenderSide::TOP_RIGHT).red < 0.2){
            return "The markers were read wrong: " + std::to_string(lit) + ", " + std::to_string(dark);
        }

        DrawnGame signs = drawn_machine(0x2000, true, true);
        signs.disc(82, 38, 6, 0xffffff00);
        signs.disc(158, 40, 6, 0xff62ffff);
        const BlenderMarker best = read_blender_marker(signs.image(), BlenderSide::TOP_LEFT);
        const BlenderMarker miss = read_blender_marker(signs.image(), BlenderSide::TOP_RIGHT);
        if (best.yellow < 0.1 || best.blue > 0.01 || miss.blue < 0.1 || miss.yellow > 0.01){
            return "The signs were read wrong";
        }

        DrawnGame text = drawn_machine(0x4000, true, true);
        text.box(16, 120, 216, 32, PAPER);
        if (read_blender_view(text.image()) != BlenderView::MESSAGE){
            return "The text was not recognized";
        }
        text.box(168, 72, 40, 32, PAPER);
        if (read_blender_view(text.image()) != BlenderView::QUESTION){
            return "The question was not recognized";
        }
        DrawnGame table = drawn_machine(0x4000, true, true);
        table.box(40, 24, 168, 112, PAPER);
        if (read_blender_view(table.image()) != BlenderView::TABLE){
            return "The ranking was not recognized";
        }
        if (read_blender_view(DrawnGame(PAPER).image()) != BlenderView::NONE || read_blender_view(DrawnGame(0xff000000).image()) != BlenderView::NONE){
            return "A blender where there is none";
        }

        //  The bag of Emerald, and that of Ruby and Sapphire.
        for (const bool emerald : {true, false}){
            for (int row = 0; row < BAG_LIST_ROWS; row++){
                DrawnGame bag(emerald ? 0xff83c562 : 0xff62b4e6);
                bag.box(108, 4, 128, 12, emerald ? 0xffffe68b : 0xffffc55a);
                bag.box(108, 16, 128, 130, emerald ? 0xffffffcd : 0xffffe6ac);
                if (emerald){
                    bag.box(113, 20 + 16 * row, 4, 9, 0xff4a4a4a);
                }else{
                    bag.box(112, 16 + 16 * row, 2, 16, 0xffee6252);
                    bag.box(112, 16 + 16 * row, 120, 1, 0xffee6252);
                }
                if (!bag_list_shown(bag.image())){
                    return "The bag was not recognized";
                }
                if (bag_list_cursor(bag.image()) != row){
                    return "The cursor in row " + std::to_string(row) + " was read as " + std::to_string(bag_list_cursor(bag.image()));
                }
            }
        }
        if (bag_list_shown(four.image()) || bag_list_shown(DrawnGame(PAPER).image())){
            return "A bag where there is none";
        }
        return true;
    }
};


//  The bag of Ruby and Sapphire with berries in it. In each row: a dark "No" and the number of the berry, its name, a
//  cross, and how many there are up to pixel 232. Under the last one CLOSE BAG, which is not there at the blender.
class DrawnBerryBag{
public:
    static constexpr uint32_t LETTER = 0xff4a4a4a;
    static constexpr uint32_t SHADOW = 0xffd5d5cd;
    static constexpr uint32_t CURSOR = 0xffff635a;

    explicit DrawnBerryBag(const std::vector<int>& quantities)
        : m_game(0xff62b4e6)
    {
        m_game.box(108, 4, 128, 12, 0xffffc55a);
        m_game.box(108, 16, 128, 130, 0xffffe6ac);
        for (size_t row = 0; row < quantities.size(); row++){
            const double y = static_cast<double>(16 + 16 * row);
            m_game.box(112, y + 5, 2, 8, LETTER);
            m_game.box(115, y + 5, 1, 8, LETTER);
            m_game.box(117, y + 8, 2, 5, LETTER);
            letters(120, y, 2);
            letters(136, y, 8);
            letters(208, y, 1);
            const std::string number = std::to_string(quantities[row]);
            for (size_t c = 0; c < number.size(); c++){
                digit(static_cast<double>(232 - 6 * (number.size() - c)), y + 2, number[c] - '0');
            }
        }
        if (quantities.size() < static_cast<size_t>(BAG_LIST_ROWS)){
            letters(112, static_cast<double>(16 + 16 * quantities.size()), 9);
        }
    }
    //  The red frame around a piece of a line: 16 pixels high.
    void cursor(double x, double y, double width){
        m_game.box(x, y, width, 1, CURSOR);
        m_game.box(x, y + 15, width, 1, CURSOR);
        m_game.box(x - 1, y + 1, 1, 14, CURSOR);
        m_game.box(x + width, y + 1, 1, 14, CURSOR);
    }
    const ImageRGB32& image() const{ return m_game.image(); }

private:
    //  Something like letters with their shadow, six pixels from one to the next.
    void letters(double x, double y, int count){
        for (int c = 0; c < count; c++){
            for (int shadow = 1; shadow >= 0; shadow--){
                const double left = x + 6 * c + shadow;
                const uint32_t color = shadow == 1 ? SHADOW : LETTER;
                m_game.box(left, y + 2, 1, 11, color);
                m_game.box(left + 4, y + 2, 1, 11, color);
                m_game.box(left, y + 7, 5, 1, color);
            }
        }
    }
    //  Five pixels wide and eleven high.
    void digit(double x, double y, int value){
        struct Stroke{ int x; int y; int width; int height; };
        static const std::vector<Stroke> DIGITS[10] = {
            {{2, 0, 2, 1}, {1, 1, 1, 9}, {4, 1, 1, 9}, {2, 10, 2, 1}},
            {{1, 0, 2, 1}, {2, 1, 1, 10}, {1, 10, 3, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 3}, {4, 1, 1, 4}, {3, 5, 1, 2}, {2, 7, 1, 1}, {1, 8, 1, 1}, {0, 9, 1, 1}, {0, 10, 5, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 2}, {4, 1, 1, 4}, {2, 5, 2, 1}, {4, 6, 1, 4}, {0, 9, 1, 1}, {1, 10, 3, 1}},
            {{2, 0, 2, 1}, {1, 1, 1, 2}, {3, 1, 1, 10}, {0, 3, 1, 6}, {0, 8, 5, 1}},
            {{0, 0, 5, 1}, {0, 1, 1, 4}, {1, 4, 3, 1}, {4, 5, 1, 5}, {0, 9, 1, 1}, {1, 10, 3, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 9}, {4, 1, 1, 1}, {1, 4, 3, 1}, {4, 5, 1, 5}, {1, 10, 3, 1}},
            {{0, 0, 5, 1}, {4, 1, 1, 4}, {3, 5, 1, 2}, {2, 7, 1, 4}},
            {{1, 0, 3, 1}, {0, 1, 1, 4}, {4, 1, 1, 4}, {1, 5, 3, 1}, {0, 6, 1, 4}, {4, 6, 1, 4}, {1, 10, 3, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 4}, {4, 1, 1, 9}, {1, 5, 3, 1}, {0, 9, 1, 1}, {1, 10, 3, 1}},
        };
        for (const Stroke& stroke : DIGITS[value]){
            m_game.box(x + stroke.x, y + stroke.y, stroke.width, stroke.height, LETTER);
        }
    }

private:
    DrawnGame m_game;
};

class Test_BlenderBagRubySapphire : public UnitTest{
public:
    Test_BlenderBagRubySapphire()
        : UnitTest("PokemonRSE::Berry Blender - The berries of Ruby and Sapphire")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  A full list, and two that end with CLOSE BAG: its first letter is as dark as Emerald's arrow.
        const std::vector<int> LISTS[] = {
            {1, 23, 456, 789, 90, 7, 999, 48},
            {15, 102, 63, 8},
            {5},
        };
        for (const std::vector<int>& list : LISTS){
            const int rows = std::min(static_cast<int>(list.size()) + 1, BAG_LIST_ROWS);
            for (int row = 0; row < rows; row++){
                DrawnBerryBag bag(list);
                bag.cursor(112, 16 + 16 * row, 120);
                if (!bag_list_shown(bag.image())){
                    return "The bag was not recognized";
                }
                if (bag_list_cursor(bag.image()) != row){
                    return "The cursor in row " + std::to_string(row) + " was read as " + std::to_string(bag_list_cursor(bag.image()));
                }
                for (size_t c = 0; c < static_cast<size_t>(BAG_LIST_ROWS); c++){
                    const int expected = c < list.size() ? list[c] : -1;
                    const int read = read_bag_quantity(bag.image(), static_cast<int>(c));
                    if (read != expected){
                        return std::to_string(expected) + " berries were read as " + std::to_string(read);
                    }
                }
            }
        }
        return true;
    }
};


//  A blender that turns with the rules of the game, one to three other players, and a delay that the program does not
//  know.
class HiddenBlender{
public:
    HiddenBlender(double delay, int others, int pictures, unsigned seed)
        : m_delay(delay)
        , m_others(others)
        , m_pictures(pictures)
        , m_random(seed)
        , m_place(static_cast<double>(seed * 7919 % 65536))
    {}
    HiddenBlender(const HiddenBlender&) = delete;
    void operator=(const HiddenBlender&) = delete;

    //  What the player got. Without the first presses, which are there to learn from.
    int best = 0;
    int worse = 0;

    void play(BlenderDelay& delay){
        const BlenderSide side = m_others == 3 ? BlenderSide::TOP_LEFT : BlenderSide::TOP_RIGHT;
        BlenderArrow arrow;
        BlenderPresses presses(side);
        const double target = blender_target(side);
        double next_frame = 0;
        double last_picture = 0;
        int presses_seen = 0;
        int frame = 0;
        for (int now = 0; now < 300000 && m_progress < 1000; now++){
            //  The game.
            while (next_frame <= now){
                const double last_place = m_place;
                m_place += m_speed;
                Picture picture{next_frame + m_delay * 0.6, m_place, false, BlenderMark::MISS};
                if (!m_buttons.empty() && m_buttons.front() + m_delay * 0.4 <= next_frame){
                    m_buttons.pop_front();
                    const double off = blender_distance(m_place, target);
                    const BlenderMark mark =
                        off >= -BLENDER_BEST_REACH && off < BLENDER_BEST_REACH ? BlenderMark::BEST :
                        off >= -BLENDER_GOOD_REACH && off < BLENDER_GOOD_REACH ? BlenderMark::GOOD : BlenderMark::MISS;
                    if (++presses_seen > 4){
                        (mark == BlenderMark::BEST ? best : worse)++;
                    }
                    hit(mark);
                    picture.answer = true;
                    picture.mark = mark;
                }
                for (int c = 0; c < m_others; c++){
                    const double marker = target + BLENDER_TURN / 4 * (c + 1);
                    if (blender_distance(last_place, marker) < 0 && blender_distance(m_place, marker) >= 0 && m_speed < 16000){
                        const int luck = static_cast<int>(m_random() % 100);
                        if (luck < 35){
                            hit(BlenderMark::BEST);
                        }else if (luck < 75){
                            hit(BlenderMark::GOOD);
                        }else if (luck < 85){
                            hit(BlenderMark::MISS);
                        }
                    }
                }
                if (++frame % 6 == 0 && m_speed > 128){
                    m_speed--;
                }
                //  A capture card that leaves some out.
                if (static_cast<int>(m_random() % 100) < m_pictures){
                    if (m_answer_missed){
                        picture.answer = true;
                        picture.mark = m_missed_mark;
                        m_answer_missed = false;
                    }
                    m_shown.emplace_back(picture);
                }else if (picture.answer){
                    m_answer_missed = true;
                    m_missed_mark = picture.mark;
                }
                next_frame += FRAME;
            }
            //  The program.
            while (!m_shown.empty() && m_shown.front().time <= now){
                const Picture picture = m_shown.front();
                m_shown.pop_front();
                const double step = std::floor(picture.place / 256) * 256 + 128;
                const double noise = static_cast<double>(m_random() % 401) - 200;
                double read = std::fmod(step + noise, BLENDER_TURN);
                read = read < 0 ? read + BLENDER_TURN : read;
                const double time = now + static_cast<double>(m_random() % 30) / 10;
                arrow.add(time, read);
                if (picture.answer && arrow.known()){
                    delay.learn(blender_distance(read, target), arrow.speed(), picture.mark, time - last_picture);
                }
                last_picture = time;
            }
            const std::optional<double> press = presses.next(arrow, delay, now);
            if (press && *press < now + 1 && now > 1000){
                presses.pressed(arrow, delay, now);
                m_buttons.emplace_back(now);
            }
        }
    }

private:
    void hit(BlenderMark mark){
        const int parts = m_others + 1;
        switch (mark){
        case BlenderMark::BEST:
            m_speed += (m_speed < 1500 ? 384 : 128) / parts;
            m_progress += m_speed / 55;
            break;
        case BlenderMark::GOOD:
            m_speed += m_speed < 1500 ? 256 / parts : 0;
            m_progress += m_speed / 70;
            break;
        case BlenderMark::MISS:
            m_speed = std::max(m_speed - 256 / parts, 128);
            break;
        }
    }

private:
    static constexpr double FRAME = 1000 / 59.7275;
    struct Picture{
        double time;
        double place;
        bool answer;
        BlenderMark mark;
    };
    const double m_delay;
    const int m_others;
    const int m_pictures;
    std::mt19937 m_random;
    double m_place;
    int m_speed = 128;
    int m_progress = 0;
    bool m_answer_missed = false;
    BlenderMark m_missed_mark = BlenderMark::MISS;
    std::deque<double> m_buttons;
    std::deque<Picture> m_shown;
};

class Test_BlenderDelay : public UnitTest{
public:
    Test_BlenderDelay()
        : UnitTest("PokemonRSE::Berry Blender - Delay")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        for (const double hidden : {20., 60., 100., 180., 260.}){
            for (const int others : {1, 2, 3}){
                for (const int pictures : {100, 80, 50, 30}){
                    int best = 0;
                    int worse = 0;
                    double off = 0;
                    for (unsigned seed = 1; seed <= 20; seed++){
                        BlenderDelay delay(100);
                        HiddenBlender game(hidden, others, pictures, seed);
                        game.play(delay);
                        best += game.best;
                        worse += game.worse;
                        //  The game looks at its buttons half a picture later on average.
                        off = std::max(off, std::abs(delay.milliseconds() - hidden - 8));
                    }
                    const std::string text =
                        "Delay " + std::to_string(static_cast<int>(hidden)) + ", " + std::to_string(others) + " others, "
                        + std::to_string(pictures) + "% of the pictures: " + std::to_string(best) + " Best and "
                        + std::to_string(worse) + " worse, off by " + std::to_string(off) + " ms at most";
                    logger.log(text);
                    if (off > 25 || best < (hidden > 200 || pictures < 80 ? 1 : 3) * worse){
                        return text;
                    }
                }
            }
        }
        return true;
    }
};


class Test_BlenderBerries : public UnitTest{
public:
    Test_BlenderBerries()
        : UnitTest("PokemonRSE::Berry Blender - Berries")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (hoenn_berries().size() != 43 || hoenn_berries().front() != "cheri-berry" || hoenn_berries().back() != "enigma-berry"){
            return "Wrong berries";
        }
        if (hoenn_berry_number("oran-berry") != 7 || hoenn_berry_number("pomeg-berry") != 21 || hoenn_berry_number("belue-berry") != 35 || hoenn_berry_number("") != 0){
            return "Wrong numbers";
        }
        return true;
    }
};


}   //  namespace


void add_tests_berry_blender(UnitTestDatabase& database){
    database.add<Test_BlenderArrow>();
    database.add<Test_BlenderScreens>();
    database.add<Test_BlenderBagRubySapphire>();
    database.add<Test_BlenderDelay>();
    database.add<Test_BlenderBerries>();
}


}
}
}
