/*  AIPlaysAll Pokemon GO Cards Check (holds the readers of the cards of the first start of a day to pictures that are drawn here)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoCards.h.  No screenshot of the game is used: the X, the check mark, the warning sign and the cards are drawn with the
 *  sizes and colours that they have in the game.  Then a game that shows those cards one after the other (Game) is started, walked back to the map
 *  and walked to the battles by the code of the bot: every card has to go, and nothing on it may be tapped that says yes.
 *
 */

#include <algorithm>
#include <cmath>
#include <vector>
#include <opencv2/imgproc.hpp>
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoStart.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Cards{

namespace{

const cv::Scalar WHITE_BGR(255, 255, 255);
const cv::Scalar TEAL_BGR(143, 135, 28);
const cv::Scalar LIGHT_BGR(230, 250, 240);
const cv::Scalar GREEN_BGR(148, 215, 120);

cv::Mat page(const cv::Scalar& colour = cv::Scalar(225, 250, 235), int w = Loop::REF_W, int h = Loop::REF_H){
    return cv::Mat(h, w, CV_8UC3, colour);
}

//  The round button with its ring and a sign in it: "x", "check", "plus", "ball" or "" (nothing).  Everything in screen widths.
void draw_round(cv::Mat& img, double cx, double cy, double radius, const cv::Scalar& disc, const cv::Scalar& ink, const QString& sign, bool ring = true){
    const double w = img.cols;
    const cv::Point middle((int)std::lround(cx * w), (int)std::lround(cy * img.rows));
    const int r = (int)std::lround(radius * w);
    const int thick = std::max((int)std::lround(0.09 * r), 2);
    cv::circle(img, middle, r, disc, cv::FILLED, cv::LINE_AA);
    if (ring){
        cv::circle(img, middle, (int)std::lround(0.80 * r), ink, thick, cv::LINE_AA);
    }
    const int arm = (int)std::lround(0.24 * r);
    if (sign == "x"){
        cv::line(img, middle + cv::Point(-arm, -arm), middle + cv::Point(arm, arm), ink, thick, cv::LINE_AA);
        cv::line(img, middle + cv::Point(-arm, arm), middle + cv::Point(arm, -arm), ink, thick, cv::LINE_AA);
    }else if (sign == "check"){
        cv::line(img, middle + cv::Point(-arm, 0), middle + cv::Point(-arm / 3, arm), ink, thick, cv::LINE_AA);
        cv::line(img, middle + cv::Point(-arm / 3, arm), middle + cv::Point(arm, -arm), ink, thick, cv::LINE_AA);
    }else if (sign == "plus"){
        cv::line(img, middle + cv::Point(-arm, 0), middle + cv::Point(arm, 0), ink, thick, cv::LINE_AA);
        cv::line(img, middle + cv::Point(0, -arm), middle + cv::Point(0, arm), ink, thick, cv::LINE_AA);
    }else if (sign == "ball"){
        cv::ellipse(img, middle, cv::Size(r, r), 0, 180, 360, cv::Scalar(60, 60, 230), cv::FILLED, cv::LINE_AA);
        cv::line(img, middle + cv::Point(-r, 0), middle + cv::Point(r, 0), cv::Scalar(70, 60, 50), thick, cv::LINE_AA);
        cv::circle(img, middle, r / 4, WHITE_BGR, cv::FILLED, cv::LINE_AA);
        cv::circle(img, middle, r / 4, cv::Scalar(70, 60, 50), thick, cv::LINE_AA);
    }
}

void draw_button(cv::Mat& img, double y0, double y1, double x0, double x1, const cv::Scalar& colour = GREEN_BGR){
    const int r = (int)((y1 - y0) * img.rows / 2);
    const int top = (int)(y0 * img.rows);
    const int left = (int)(x0 * img.cols);
    const int right = (int)(x1 * img.cols);
    cv::rectangle(img, cv::Rect(left + r, top, right - left - 2 * r, 2 * r), colour, cv::FILLED);
    cv::circle(img, cv::Point(left + r, top + r), r, colour, cv::FILLED, cv::LINE_AA);
    cv::circle(img, cv::Point(right - r, top + r), r, colour, cv::FILLED, cv::LINE_AA);
}

void draw_triangle(cv::Mat& img, double y0, double y1, double half, const cv::Scalar& colour, bool on_its_base = true){
    const int w = img.cols;
    const int top = (int)(y0 * img.rows);
    const int bottom = (int)(y1 * img.rows);
    const std::vector<cv::Point> corners = on_its_base
        ? std::vector<cv::Point>{{w / 2, top}, {(int)((0.5 - half) * w), bottom}, {(int)((0.5 + half) * w), bottom}}
        : std::vector<cv::Point>{{w / 2, bottom}, {(int)((0.5 - half) * w), top}, {(int)((0.5 + half) * w), top}};
    cv::fillConvexPoly(img, corners, colour, cv::LINE_AA);
}

void write(cv::Mat& img, const char* text, double cy, double scale, const cv::Scalar& colour){
    int base = 0;
    const cv::Size size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, scale, 6, &base);
    cv::putText(img, text, cv::Point((img.cols - size.width) / 2, (int)(cy * img.rows) + size.height / 2), cv::FONT_HERSHEY_SIMPLEX, scale, colour, 6,
                cv::LINE_AA);
}

Nav::Line line_at(const QString& text, int x, int y){
    Nav::Line line;
    line.text = text;
    line.x = x;
    line.y = y;
    for (const QString& word : text.split(' ')){
        line.words.push_back(Nav::Word{word, x, y});
    }
    return line;
}


//  One screen of a game that is played here.
struct Screen{
    QString name;
    cv::Mat picture;
    Nav::Lines lines;                           //  what the reading of the whole screen gives
    QString label;                              //  the label of its green button
    QString under;                              //  the white words under that button
    std::optional<cv::Rect> closes = {};        //  a tap in here takes it away
    bool back = false;                          //  BACK takes it away
    int looks = 0;                              //  it goes away by itself after so many screenshots (the game that is loading)
    bool map = false;
    std::optional<cv::Rect> yes = {};           //  a tap in here is wrong
};

//  A game that shows one screen after the other; the last one stays.
class Game : public Start::Host{
public:
    explicit Game(std::vector<Screen> screens) : m_screens(std::move(screens)){}
    size_t at = 0;
    int wrong = 0;                              //  taps on what says yes
    int restarts = 0;
    int backs = 0;
    double t = 1000;

    bool at_the_end() const{ return at + 1 == m_screens.size(); }
    const QString& name() const{ return m_screens[at].name; }

    double monotonic() override{ return t; }
    double wall() override{ return t; }
    void sleep(double seconds) override{ t += seconds; }
    void log(const QString&) override{}
    cv::Mat screenshot() override{
        t += 0.5;
        const Screen& now = m_screens[at];
        const cv::Mat picture = now.picture;
        if (now.looks > 0 && ++m_looks >= now.looks){
            next();
        }
        return picture;
    }
    Loop::Stream* stream() override{ return nullptr; }
    std::unique_ptr<Loop::Tapper> make_tapper(Loop::Point, int) override{ return nullptr; }
    bool on_map(const cv::Mat& canvas) override{
        for (const Screen& screen : m_screens){
            if (screen.picture.data == canvas.data){
                return screen.map;
            }
        }
        return false;
    }
    Nav::Lines ocr_lines(const cv::Mat& img, int, std::optional<int>, double) override{
        t += 0.4;
        for (const Screen& screen : m_screens){
            if (screen.picture.data == img.data){
                return screen.lines;
            }
        }
        return {};
    }
    QString ocr_line(const cv::Mat& img, int lines) override{
        t += 0.3;
        if (lines == 1){
            return m_screens[at].under;
        }
        for (const Screen& screen : m_screens){         //  (a strip of the picture: Start::ocr_text())
            if (img.data >= screen.picture.datastart && img.data < screen.picture.dataend){
                const int y0 = (int)((size_t)(img.data - screen.picture.data) / screen.picture.step[0]);
                QStringList words;
                for (const Nav::Line& line : screen.lines){
                    if (line.y >= y0 && line.y < y0 + img.rows){
                        words << line.text;
                    }
                }
                return words.join(" ");
            }
        }
        return QString();
    }
    QString button_label(const cv::Mat&, const Vision::Button&) override{ t += 0.3; return m_screens[at].label; }
    bool give_up_enabled() override{ return false; }
    bool aim_enabled() override{ return false; }
    void aim_disabled() override{}
    QString league() override{ return "Great League"; }
    Fight::Known load_seen() override{ return Fight::Known(); }
    void save_seen(const Fight::Known&) override{}
    std::map<QString, Minigame::Learned> load_minigames() override{ return {}; }
    void save_minigames(const std::map<QString, Minigame::Learned>&) override{}
    void save_picture(const QString&, const cv::Mat&) override{}
    void tap(int x, int y) override{
        const Screen& now = m_screens[at];
        const cv::Point spot(x, y);
        if (now.yes.has_value() && now.yes->contains(spot)){
            wrong++;
        }
        if (now.closes.has_value() && now.closes->contains(spot)){
            next();
        }
    }
    void swipe(int, int, int, int, int) override{}
    void back() override{
        backs++;
        if (m_screens[at].back){
            next();
        }
    }
    std::pair<QString, double> screen_class(const cv::Mat&) override{ return {"onbekend", 0.0}; }
    void restart_game() override{ restarts++; }
    void stop_game() override{}
    void start_game() override{}
    Start::Launch start_state() override{ return {}; }
    void start_end() override{}

private:
    void next(){
        if (at + 1 < m_screens.size()){
            at++;
            m_looks = 0;
        }
    }
    std::vector<Screen> m_screens;
    int m_looks = 0;
};

cv::Rect around(double y0, double y1, double x0, double x1){
    return cv::Rect((int)(x0 * Loop::REF_W), (int)(y0 * Loop::REF_H), (int)((x1 - x0) * Loop::REF_W), (int)((y1 - y0) * Loop::REF_H));
}

//  The cards that held the bot up in December 2026, as they were.  Each has a picture of its own (Game tells them apart by it).
Screen loading_screen(){
    Screen out{"the game that is loading", page(cv::Scalar(120, 80, 40)), {}, {}, {}};
    out.looks = 3;
    return out;
}
Screen map_screen(){
    Screen out{"the map", page(cv::Scalar(110, 200, 130)), {}, {}, {}};
    out.map = true;
    return out;
}
Screen notice_screen(){
    Screen out{"the notice of the start", page(cv::Scalar(200, 230, 210)), {}, "OK", {}};
    draw_triangle(out.picture, 0.20, 0.64, 0.31, cv::Scalar(160, 252, 254));
    draw_button(out.picture, 0.69, 0.80, 0.22, 0.78);
    out.closes = around(0.69, 0.80, 0.22, 0.78);
    return out;
}
Screen invitation_screen(){
    Screen out{"the invitation for the Weekly Challenge", page(cv::Scalar(170, 225, 190)), {line_at("INVITED YOU!", 884, 864)}, "CHOOSE GROUP", "MAYBE LATER"};
    draw_button(out.picture, 0.718, 0.794, 0.33, 0.679);
    write(out.picture, "MAYBE LATER", 0.832, 2.0, WHITE_BGR);
    out.closes = around(0.815, 0.85, 0.35, 0.65);
    out.yes = around(0.718, 0.794, 0.33, 0.679);
    return out;
}
Screen finished_screen(){
    Screen out{"the finished Weekly Challenge", page(cv::Scalar(180, 235, 200)), {line_at("USE 200 BERRIES TO HELP CATCH POKÉMON", 884, 1300)}, "CLAIM REWARDS!", {}};
    draw_button(out.picture, 0.795, 0.848, 0.30, 0.70);
    out.closes = around(0.795, 0.848, 0.30, 0.70);
    return out;
}
Screen friends_screen(){
    Screen out{"the trainers to add", page(cv::Scalar(235, 245, 235)), {line_at("LEVEL 64", 700, 700), line_at("CONTINUE", 884, 2030)}, {}, {}};
    out.closes = around(0.90, 0.94, 0.38, 0.62);
    return out;
}
Screen update_screen(){
    Screen out{"the question about an update", page(cv::Scalar(240, 245, 240)),
        {line_at("A NEW VERSION OF POKÉMON GO IS AVAILABLE.", 884, 900), line_at("WOULD YOU LIKE TO UPDATE NOW?", 884, 960), line_at("CONTINUE...", 884, 1480)}, "OK", {}};
    draw_button(out.picture, 0.53, 0.60, 0.33, 0.73);
    out.closes = around(0.65, 0.69, 0.40, 0.60);
    out.yes = around(0.53, 0.60, 0.33, 0.73);
    return out;
}
Screen walked_screen(){
    Screen out{"the kilometres of last week", page(cv::Scalar(230, 235, 215)), {line_at("YOU WALKED 35,3 KM LAST WEEK!", 884, 700)}, {}, {}};
    draw_round(out.picture, 0.5, 0.89, 0.0475, TEAL_BGR, LIGHT_BGR, "x");
    out.closes = around(0.87, 0.91, 0.46, 0.54);
    return out;
}
Screen eggs_screen(){
    Screen out = walked_screen();
    out.name = "the page of the eggs";
    out.picture = page(cv::Scalar(215, 235, 230));
    draw_round(out.picture, 0.5, 0.895, 0.0475, TEAL_BGR, LIGHT_BGR, "x");
    out.lines = {line_at("EGGS 9/12", 884, 300)};
    out.back = true;
    return out;
}
//  What came at the start on 13 and 23 December: an egg that hatches, the page of the new Pokémon and a new friendship level.  The last two have no
//  button and no X, only BACK closes them.
Screen egg_screen(){
    Screen out{"the egg that hatches", page(cv::Scalar(60, 40, 90)), {line_at("OH?", 884, 300)}, {}, {}};
    out.closes = around(0.35, 0.65, 0.35, 0.65);
    return out;
}
Screen new_pokemon_screen(){
    Screen out{"the page of the hatched Pokémon", page(cv::Scalar(225, 240, 235)), {line_at("CP 512", 884, 260), line_at("BUDEW", 884, 1010),
        line_at("64 / 64 HP", 884, 1110), line_at("0,95 KG GRASS / POISON 0,2 M", 884, 1260), line_at("123.456 STARDUST 41 BUDEW CANDY", 884, 1500),
        line_at("POWER UP 1.300 1", 884, 1700)}, {}, {}};
    out.back = true;
    return out;
}
//  While it hatches the reader makes words of the sparks; it goes on by itself.
Screen sparks_screen(){
    Screen out{"the sparks of the egg", page(cv::Scalar(240, 250, 255)), {line_at("X II", 500, 700), line_at("TI A", 900, 1200), line_at("I", 1200, 1500)}, {}, {}};
    out.looks = 9;
    return out;
}
//  What the reader gave for the whole page of a Pokémon on 23 December (other numbers), and one without the weight.
Screen real_page_screen(){
    Screen out = new_pokemon_screen();
    out.lines = {line_at("496", 906, 193), line_at("MAGNEZONE", 885, 1147), line_at("232,5KG 1,25M", 884, 1467), line_at("1 123.456 \u00bb 317 S50", 884, 1733)};
    return out;
}
Screen faint_page_screen(){
    Screen out = new_pokemon_screen();
    out.lines = {line_at("496", 906, 193), line_at("MAGNEZONE", 885, 1147), line_at("GYMS & RAIDS", 680, 2176)};
    return out;
}
//  A BACK that came when the map was there already.
Screen exit_screen(){
    Screen out{"the question about the exit", page(cv::Scalar(240, 245, 240)), {line_at("DO YOU WANT TO EXIT POKÉMON GO?", 884, 950), line_at("CANCEL", 884, 1480)}, "OK", {}};
    draw_button(out.picture, 0.53, 0.60, 0.33, 0.73);
    out.closes = around(0.65, 0.69, 0.40, 0.60);
    out.yes = around(0.53, 0.60, 0.33, 0.73);
    return out;
}
//  The Pokémon of a reward, as the reader gave it on 27 December (the white letters on the button are not read).  Its button opens the catch screen.
Screen reward_screen(){
    Screen out{"the Pokémon of a reward", page(cv::Scalar(248, 251, 247)), {line_at("A MYSTERIOUS POKÉMON HAS", 884, 144), line_at("APPEARED!", 881, 249),
        line_at("LATER", 886, 1891)}, "START ENCOUNTER", {}};
    draw_button(out.picture, 0.683, 0.791, 0.236, 0.764);
    write(out.picture, "LATER", 0.855, 2.5, cv::Scalar(150, 195, 75));
    out.closes = around(0.83, 0.88, 0.38, 0.62);
    out.yes = around(0.683, 0.791, 0.236, 0.764);
    return out;
}
Screen forever_screen(){
    Screen out{"the new friendship level", page(cv::Scalar(225, 200, 240)), {line_at("YOU AND TRAINER ARE NOW FOREVER FRIENDS!", 884, 1300),
        line_at("3 NEW BONUSES UNLOCKED!", 884, 1420), line_at("SEE DETAILS", 884, 1520), line_at("225.000 XP", 884, 1700)}, {}, {}};
    out.back = true;
    return out;
}

}


int run_cards_checks(QStringList& report){
    int count = 0;
    int failed = 0;
    auto check = [&](bool good, const QString& what){
        count++;
        if (!good){
            failed++;
            report << "FAILED: " + what;
        }
    };
    auto near = [](const std::optional<Vision::Spot>& spot, double y){
        return spot.has_value() && std::abs(spot->x - 0.5) < 0.005 && std::abs(spot->y - y) < 0.006;
    };

    //  The round X: both colours, the sizes and places of the game, other sizes of the screen, something behind it.
    for (const bool light : {true, false}){
        for (const double radius : {0.040, 0.0475, 0.060}){
            for (const double y : {0.80, 0.89, 0.926}){
                cv::Mat img = page();
                draw_round(img, 0.5, y, radius, light ? TEAL_BGR : WHITE_BGR, light ? LIGHT_BGR : TEAL_BGR, "x");
                check(near(round_x(img), y), QString("the round X (%1, radius %2, y %3) is not found").arg(light ? "light" : "dark").arg(radius).arg(y));
            }
        }
    }
    {
        cv::Mat small = page(cv::Scalar(120, 160, 90), 1080, 2340);
        draw_round(small, 0.5, 0.93, 0.055, TEAL_BGR, LIGHT_BGR, "x");
        check(near(round_x(small), 0.93), "the round X of a narrow phone is not found");
        cv::Mat busy = page();
        for (int i = 0; i < 40; i++){           //  tiles behind it, as on the storage page
            cv::rectangle(busy, cv::Rect((i % 8) * 221 + 10, 1500 + (i / 8) * 150, 190, 130), cv::Scalar(200 - 3 * i, 120 + 3 * i, 90 + i), cv::FILLED);
        }
        cv::Mat no_x = busy.clone();
        draw_round(busy, 0.5, 0.895, 0.0475, TEAL_BGR, LIGHT_BGR, "x");
        check(near(round_x(busy), 0.895), "the round X over tiles is not found");
        check(!round_x(no_x).has_value(), "an X is found on tiles without one");
    }
    //  ... and what is not the X.
    for (const char* sign : {"check", "plus", "ball", ""}){
        cv::Mat img = page();
        draw_round(img, 0.5, 0.90, 0.0475, TEAL_BGR, LIGHT_BGR, sign);
        check(!round_x(img).has_value(), QString("an X is found in the round button with '%1'").arg(sign));
    }
    {
        cv::Mat beside = page();
        draw_round(beside, 0.12, 0.90, 0.0475, TEAL_BGR, LIGHT_BGR, "x");
        check(!round_x(beside).has_value(), "an X that is not in the middle is found");
        cv::Mat high = page();
        draw_round(high, 0.5, 0.50, 0.0475, TEAL_BGR, LIGHT_BGR, "x");
        check(!round_x(high).has_value(), "an X in the middle of the screen is found");
        cv::Mat letter = page();
        write(letter, "EXIT X MAX", 0.90, 3.0, TEAL_BGR);
        check(!round_x(letter).has_value(), "an X is found in a word");
        check(!round_x(page()).has_value() && !round_x(cv::Mat()).has_value(), "an X is found on an empty page");
    }

    //  The warning sign of the start.
    const cv::Scalar pale(160, 252, 254);
    {
        cv::Mat notice = page(cv::Scalar(200, 230, 210));
        draw_triangle(notice, 0.20, 0.64, 0.31, pale);
        cv::circle(notice, cv::Point(840, 1100), 90, cv::Scalar(90, 70, 40), cv::FILLED);           //  the figure on it
        cv::Mat no_button = notice.clone();
        draw_button(notice, 0.69, 0.80, 0.22, 0.78);
        const std::optional<Vision::Spot> ok = warning_sign(notice);
        check(ok.has_value() && std::abs(ok->x - 0.5) < 0.05 && std::abs(ok->y - 0.745) < 0.02, "the warning sign of the start is not seen");
        check(!warning_sign(no_button).has_value(), "a warning sign without a button counts");
        const std::optional<WayOut> way = way_out(notice, {}, [](const cv::Mat&){ return QString(); }, false);
        check(way.has_value() && std::abs(way->at.y - 1645) < 45, "the notice of the start is not tapped away");
        cv::Mat turned = page(cv::Scalar(200, 230, 210));
        draw_triangle(turned, 0.20, 0.64, 0.31, pale, false);
        draw_button(turned, 0.69, 0.80, 0.22, 0.78);
        check(!warning_sign(turned).has_value(), "a triangle on its point counts as the warning sign");
        cv::Mat square = page(cv::Scalar(200, 230, 210));
        cv::rectangle(square, cv::Rect(400, 450, 960, 960), pale, cv::FILLED);
        draw_button(square, 0.69, 0.80, 0.22, 0.78);
        check(!warning_sign(square).has_value(), "a yellow square counts as the warning sign");
        cv::Mat card = page();
        draw_button(card, 0.69, 0.80, 0.22, 0.78);
        check(!warning_sign(card).has_value() && !warning_sign(cv::Mat()).has_value(), "a card without a sign counts as the warning sign");
    }

    //  An invitation: CHOOSE GROUP, and MAYBE LATER in white under it, which the reading of the whole screen leaves out.
    int reads = 0;
    QString answer;
    const ReadLine read = [&](const cv::Mat& line){
        reads++;
        return line.type() == CV_8UC1 && cv::countNonZero(line) < (int)line.total() ? answer : QString();
    };
    {
        cv::Mat invitation = page(cv::Scalar(170, 225, 190));
        draw_button(invitation, 0.718, 0.794, 0.33, 0.679);
        write(invitation, "MAYBE LATER", 0.832, 2.0, WHITE_BGR);
        const Nav::Lines title = {line_at("WEEKLY CHALLENGE", 884, 864)};
        answer = "MAYBE LATER";
        std::optional<WayOut> way = way_out(invitation, title, read, false);
        check(way.has_value() && way->what == "MAYBE LATER" && std::abs(way->at.x - 884) < 5 && std::abs(way->at.y - 1837) < 15 && reads == 1,
              "MAYBE LATER under the green button is not found");
        answer = "JOIN WITH A FRIEND";
        check(!way_out(invitation, title, read, true).has_value(), "other words under the green button are taken for a no");
        reads = 0;
        answer = "MAYBE LATER";
        way = way_out(invitation, {line_at("MAYBE LATER", 884, 1837)}, read, false);
        check(way.has_value() && way->at.y == 1837 && reads == 0, "MAYBE LATER that is read is read once more");
        check(!way_out(invitation, {line_at("USE A PROTECT SHIELD?", 884, 900), line_at("NOT NOW", 884, 1500)}, read, true).has_value(),
              "NOT NOW of a fight is tapped as a card");
        cv::Mat plain = page(cv::Scalar(170, 225, 190));
        draw_button(plain, 0.718, 0.794, 0.33, 0.679);
        reads = 0;
        check(!way_out(plain, title, read, true).has_value() && reads == 0, "nothing under the green button is read as words");
        check(something_to_tap(plain) && !something_to_tap(page()) && !something_to_tap(cv::Mat()), "something_to_tap() is wrong about a green button");
    }
    //  CONTINUE at the bottom, the question about an update, and the X only when it is asked for.
    {
        cv::Mat img = page();
        const std::optional<WayOut> bottom = way_out(img, {line_at("ADD THESE TRAINERS", 884, 500), line_at("CONTINUE", 884, 2010)}, read, false);
        check(bottom.has_value() && bottom->at.y == 2010, "CONTINUE at the bottom is not tapped");
        check(!way_out(img, {line_at("CONTINUE", 884, 1200)}, read, true).has_value(), "CONTINUE in the middle of an unknown screen is tapped");
        check(!way_out(img, {line_at("TAP TO CONTINUE", 884, 2010)}, read, true).has_value(), "a sentence with CONTINUE in it is tapped");
        cv::Mat update = page();
        draw_button(update, 0.53, 0.60, 0.33, 0.73);
        const Nav::Lines question = {line_at("A NEW VERSION OF POKÉMON GO IS AVAILABLE.", 884, 900), line_at("WOULD YOU LIKE TO UPDATE NOW?", 884, 960)};
        check(update_question(question) && !way_out(update, question, read, true).has_value(), "the green button of an update is taken for a way out");
        Nav::Lines with_continue = question;
        with_continue.push_back(line_at("CONTINUE...", 884, 1500));
        const std::optional<WayOut> way = way_out(update, with_continue, read, false);
        check(way.has_value() && way->at.y == 1500, "CONTINUE under the question about an update is not tapped");
        check(!update_question({line_at("SPIN 5 POKÉSTOPS", 884, 900)}), "another text is taken for the question about an update");
        cv::Mat walked = page();
        draw_round(walked, 0.5, 0.89, 0.0475, TEAL_BGR, LIGHT_BGR, "x");
        const Nav::Lines text = {line_at("YOU WALKED 35,3 KM LAST WEEK!", 884, 700)};
        const std::optional<WayOut> x = way_out(walked, text, read, true);
        check(x.has_value() && std::abs(x->at.x - 884) < 5 && std::abs(x->at.y - 1965) < 15 && x->what == "the round X", "a card is not closed with its round X");
        check(!way_out(walked, text, read, false).has_value(), "the round X is tapped before BACK was tried");
        check(something_to_tap(walked), "something_to_tap() does not see the round X");
    }

    //  A game that shows those cards is started: the map has to be reached long before the 100 seconds are over.
    const std::vector<std::pair<QString, std::vector<Screen>>> starts = {
        {"without a card", {loading_screen(), map_screen()}},
        {"with the notice and an invitation", {loading_screen(), notice_screen(), invitation_screen(), map_screen()}},
        {"with a finished Weekly Challenge", {loading_screen(), notice_screen(), finished_screen(), friends_screen(), map_screen()}},
        {"with a finished Weekly Challenge and its Pokémon", {loading_screen(), notice_screen(), finished_screen(), friends_screen(), reward_screen(), map_screen()}},
        {"with the question about an update", {loading_screen(), update_screen(), map_screen()}},
        {"on a Monday", {loading_screen(), notice_screen(), walked_screen(), map_screen()}},
        {"with an egg", {loading_screen(), egg_screen(), new_pokemon_screen(), map_screen()}},
        {"with an egg that hatches slowly", {loading_screen(), egg_screen(), sparks_screen(), real_page_screen(), map_screen()}},
        {"with an egg and a page that takes BACK twice", {loading_screen(), egg_screen(), new_pokemon_screen(), new_pokemon_screen(), map_screen()}},
        {"with an egg and a page of which little is read", {loading_screen(), egg_screen(), faint_page_screen(), map_screen()}},
        {"with an egg and the question about the exit", {loading_screen(), egg_screen(), new_pokemon_screen(), exit_screen(), map_screen()}},
        {"with an egg and a new friendship level", {loading_screen(), egg_screen(), new_pokemon_screen(), forever_screen(), map_screen()}},
        {"with a new friendship level", {loading_screen(), forever_screen(), map_screen()}},
    };
    for (const auto& start : starts){
        Game game(start.second);
        const double t0 = game.t;
        Start::restart_game(game);
        check(game.at_the_end() && game.wrong == 0 && game.t - t0 < 45, QString("a start %1 ends at %2 after %3 s, with %4 wrong tap(s)")
            .arg(start.first, game.name()).arg(game.t - t0, 0, 'f', 0).arg(game.wrong));
    }
    {   //  A green button that nothing is known about is not tapped.
        Screen unknown = invitation_screen();
        unknown.under = "INVITE A FRIEND";
        Game game({unknown, map_screen()});
        Start::restart_game(game);
        check(!game.at_the_end() && game.wrong == 0, "the green button of an unknown card is tapped at the start");
    }
    {   //  The sparks get no BACK, and a page that stays gets three.
        Screen sparks = sparks_screen();
        Game game({egg_screen(), sparks, map_screen()});
        Start::restart_game(game);
        check(game.backs == 0 && game.at_the_end(), QString("BACK is used %1 time(s) while an egg hatches").arg(game.backs));
        Screen stays = new_pokemon_screen();
        stays.back = false;
        Game stuck({egg_screen(), stays, map_screen()});
        Start::restart_game(stuck);
        check(stuck.backs == 3, QString("BACK is used %1 times on the page of a hatched Pokémon").arg(stuck.backs));
    }
    {   //  A page with many words that comes without an egg is left alone (BACK on a page that is loading would ask to close the game).
        Game game({new_pokemon_screen(), map_screen()});
        Start::restart_game(game);
        check(!game.at_the_end() && game.backs == 0, "BACK is used at the start on a page that is not known");
    }
    //  The walk back to the map and the walk to the battles, from each of the cards.
    for (const Screen& card : {notice_screen(), invitation_screen(), friends_screen(), update_screen(), walked_screen(), eggs_screen()}){
        Game game({card, map_screen()});
        check(Flow::to_map(game) && game.wrong == 0, QString("the walk back to the map stays on %1 (%2 wrong tap(s))").arg(card.name).arg(game.wrong));
        Game walk({card, map_screen()});
        const Flow::Info info = Flow::open_menu(walk, false, false, true);
        check(walk.at_the_end() && walk.wrong == 0 && info.why.contains("main menu"), QString("the walk to the battles stays on %1 (%2 wrong tap(s)): %3")
            .arg(card.name).arg(walk.wrong).arg(info.why));
        //  ... and the same card when it comes after the first tap of the walk.
        Screen first = map_screen();
        first.closes = around(0.85, 0.95, 0.45, 0.55);
        Game later({first, card, map_screen()});
        const Flow::Info after = Flow::open_menu(later, false, false, true);
        check(later.at_the_end() && later.wrong == 0 && after.why.contains("main menu"), QString("the walk to the battles stays on %1 after a tap (%2 wrong tap(s)): %3")
            .arg(card.name).arg(later.wrong).arg(after.why));
    }
    {   //  A page without an X that comes after a tap: BACK, and not at the first look (it can be a screen that is loading).
        Screen first = map_screen();
        first.closes = around(0.85, 0.95, 0.45, 0.55);
        Screen without = eggs_screen();
        without.name = "a page without an X";
        without.picture = page(cv::Scalar(215, 230, 240));
        without.closes.reset();
        Game game({first, without, map_screen()});
        (void)Flow::open_menu(game, false, false, true);
        check(game.at_the_end(), "a page that came after a tap is not closed with BACK");
    }
    report << QString("%1 drawn cards, buttons and starts of the game looked at, %2 wrong").arg(count).arg(failed);
    return failed;
}


}
}
}
}
