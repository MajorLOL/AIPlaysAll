/*  AIPlaysAll Pokemon GO Quests Check (the quests of the GO Pass, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_quests_golden.py holds little stories of what gamebot.py does with the quests: the check whether the quest button is gold,
 *  whether it is time to look at it, and the visit to the GO PASS (the tab, the pages, VIEW REWARDS, CLAIM ALL, a Pokémon that comes as a reward, the X
 *  that closes it).  The visits are played on a pretend phone that changes its screen with every touch (see Mobile/tools/make_quests_golden.py).  What the
 *  code was GIVEN: the screenshots, the lines of the text reader and what the screen classifier said.  What it DID: the taps, swipes, waits, log lines and
 *  pictures that are kept, and at the end of every call what it returned (or raised) and the time of its last look.  The first event that differs ends
 *  that story.
 *
 *  The stories have a text reader that reads every button.  On a phone it does not see white letters on orange or green (AIPlaysAll_PokemonGoQuests.h),
 *  so the bot plays a pretend game as well (Season): drawn here with the places and colours that the game has on an unfolded phone, and with a reader that
 *  gives those letters only for the picture of the darkest colours, and that misses names in the row under the tabs as the one of the phone does.
 *
 */

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoQuests.h"
#include "AIPlaysAll_PokemonGoStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Quests{

namespace{

using Story::Abort;
using Story::describe;


class Replay : public Story::Host{
public:
    Replay(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache)
        : Story::Host(test_case, start, cache)
    {
    }

    //  ---- Loop::Host (the check for the map is the real one: the pictures decide; in a story with pictures of another size than the canvas the frames say)
    bool on_map(const cv::Mat& img) override{
        if (spec().value("fake_map").toBool()){
            return spec().value("frames").toArray().at(index_of(img)).toObject().value("is_map").toBool();
        }
        return Loop::map_visible(img);
    }

    //  ---- Flow::Host
    void swipe(int x1, int y1, int x2, int y2, int ms) override{
        const QString doing = QString("a swipe (%1, %2) to (%3, %4) in %5 ms").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out("swipe", doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail("the swipe differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }
    std::pair<QString, double> screen_class(const cv::Mat&) override{
        const QJsonArray event = out("class", "the screen classifier");
        return {event.at(2).toString(), event.at(3).toDouble()};
    }

    //  A reading of the darkest colours (a picture of one colour) is something of the port alone: the Python code had none, and the stories know nothing of it.
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{
        return img.channels() == 1 ? Nav::Lines() : Story::Host::ocr_lines(img, y0, y1, scale);
    }
    //  ... and so is the reading of the words of one orange bar.
    QString ocr_line(const cv::Mat&, int) override{ return QString(); }
};


//  One call of a story; returns what it returned, as the stories hold it.
QJsonValue run_call(Replay& host, State& state, EggState& eggs, const QJsonObject& call){
    const QString fn = call.value("fn").toString();
    if (fn == "quest_gold"){
        return quest_gold(host.picture(call.value("img").toInt()));
    }
    if (fn == "quests_due"){
        return quests_due(host, state, host.picture(call.value("img").toInt()));
    }
    if (fn == "claim_quests"){
        return claim_quests(host, state);
    }
    if (fn == "eggs_due"){
        return eggs_due(host, eggs, cv::Mat());             //  (the stories have no picture for it)
    }
    if (fn == "incubate_eggs"){
        return incubate_eggs(host, eggs);
    }
    host.fail("the story has a call that the check does not know: " + fn);
}

//  Plays one story; says what went another way (nothing: it did the same as the Python code).
QString play(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache){
    Replay host(test_case, start, cache);
    try{
        for (const QJsonValue& v : host.spec().value("calls").toArray()){
            const QJsonObject call = v.toObject();
            host.begin(call);
            const bool has_state = call.contains("st");
            State state;
            if (has_state){
                state.t = call.value("st").toObject().value("t").toDouble();
            }
            const bool has_eggs = call.contains("es");
            EggState eggs;
            if (has_eggs){
                eggs.t = call.value("es").toObject().value("t").toDouble();
            }
            QJsonValue result;
            QString what;
            bool threw = false;
            try{
                result = run_call(host, state, eggs, call);
            }catch (const Abort&){
                throw;
            }catch (const std::exception& e){
                threw = true;
                what = QString::fromUtf8(e.what());
            }
            if (threw){
                host.raised(what);
            }else{
                host.result(result);
            }
            QJsonObject after{{"st", has_state ? QJsonValue(QJsonObject{{"t", state.t}}) : QJsonValue(QJsonValue::Null)}};
            if (has_eggs){
                after.insert("es", QJsonObject{{"t", eggs.t}});
            }
            host.state(after);
        }
        host.finish_story();
    }catch (const Abort&){
    }
    return host.failed ? host.message : QString();
}


//  ---- the pretend game

const int W = CANVAS_W;
const int H = CANVAS_H;
const cv::Scalar ORANGE(62, 155, 240);                      //  (blue, green, red)
const cv::Scalar GREEN(146, 205, 100);
const cv::Scalar TEAL(125, 135, 35);
const cv::Scalar LIGHT(190, 245, 150);                      //  the ring and the cross of the round X
const cv::Scalar WHITE(255, 255, 255);
const cv::Scalar NIGHT(36, 30, 19);                         //  behind the research
const cv::Scalar GOLD(48, 106, 138);                        //  behind a pass
const cv::Scalar INK(100, 90, 55);
const cv::Scalar PINK(180, 128, 231);
const int TABS_Y = 356;                                     //  the row GO PASS | RESEARCH
const int ROW_Y = 541;                                      //  the row under it
const cv::Point ROUND_X(884, 1976);                         //  the round X at the bottom
const int ROUND_X_R = 104;

//  Something on the screen: what it looks like, what is written on it and what a tap on it is.
struct Thing{
    cv::Rect box;
    cv::Scalar colour;
    bool round = false;                                     //  (with round ends)
    QString text;                                           //  the middle of its first word is at (x, y)
    int x = 0;
    int y = 0;
    bool white = false;                                     //  white letters on orange or green: not in the grey picture
    QString is;
};

//  A game that is drawn from such things, and read and touched by them.
class Painted : public Pretend::Game{
public:
    QStringList taps;                                       //  what has been tapped
    QStringList wrong;                                      //  ... and what of it is never to be tapped: it costs something, or throws something away

    Nav::Lines lines() override{ return read(false); }
    Nav::Lines white_lines() override{ return read(true); }
    void touch(int x, int y) override{
        const std::vector<Thing> all = things();
        for (size_t i = all.size(); i-- > 0;){
            if (!all[i].is.isEmpty() && all[i].box.contains(cv::Point(x, y))){
                taps << all[i].is;
                act(all[i].is);
                return;
            }
        }
        taps << "nothing";
    }

protected:
    //  What is on the screen now, the top ones last; and a tap on one of them.
    virtual std::vector<Thing> things() = 0;
    virtual void act(const QString& what) = 0;

    cv::Mat paint(const cv::Scalar& ground){
        cv::Mat img(H, W, CV_8UC3, ground);
        for (const Thing& thing : things()){
            draw(img, thing);
        }
        return img;
    }
    static Thing round_x(){
        return Thing{cv::Rect(ROUND_X.x - ROUND_X_R, ROUND_X.y - ROUND_X_R, 2 * ROUND_X_R, 2 * ROUND_X_R), TEAL, true, QString(), 0, 0, false, "X"};
    }

private:
    static cv::Scalar at(const cv::Mat& img, int x, int y){
        const cv::Vec3b c = img.at<cv::Vec3b>(std::clamp(y, 0, img.rows - 1), std::clamp(x, 0, img.cols - 1));
        return cv::Scalar(c[0], c[1], c[2]);
    }
    static void draw(cv::Mat& img, const Thing& thing){
        const cv::Rect& b = thing.box;
        if (thing.is == "PANEL"){                           //  (half of it shows what is under it)
            cv::Mat part = img(b);
            cv::addWeighted(part, 0.35, cv::Mat(part.size(), part.type(), WHITE), 0.65, 0, part);
        }else if (thing.round){
            const int r = b.height / 2;
            if (b.width > 2 * r){
                cv::rectangle(img, cv::Rect(b.x + r, b.y, b.width - 2 * r, b.height), thing.colour, cv::FILLED);
            }
            cv::circle(img, cv::Point(b.x + r, b.y + r), r, thing.colour, cv::FILLED, cv::LINE_AA);
            cv::circle(img, cv::Point(b.x + b.width - r - 1, b.y + r), r, thing.colour, cv::FILLED, cv::LINE_AA);
            if (thing.is == "X"){                           //  (its ring and its cross, as Cards::round_x() looks for them)
                const cv::Point middle(b.x + r, b.y + r);
                const cv::Point arm((int)(0.26 * r), (int)(0.26 * r));
                cv::circle(img, middle, (int)(0.80 * r), LIGHT, 5, cv::LINE_AA);
                cv::line(img, middle - arm, middle + arm, LIGHT, 5, cv::LINE_AA);
                cv::line(img, middle + cv::Point(-arm.x, arm.y), middle + cv::Point(arm.x, -arm.y), LIGHT, 5, cv::LINE_AA);
            }
        }else{
            cv::rectangle(img, b, thing.colour, cv::FILLED);
        }
        if (thing.text.isEmpty() || thing.y < 0 || thing.y >= H){
            return;
        }
        const cv::Scalar under = at(img, thing.x, thing.y);
        const bool light = thing.white || under[0] + under[1] + under[2] < 300;
        const std::string text = thing.text.toStdString();
        const int first = (int)thing.text.section(' ', 0, 0).size();
        cv::putText(img, text, cv::Point(thing.x - (int)(LETTER * W * first / 2), thing.y + 20), cv::FONT_HERSHEY_SIMPLEX, 1.5,
            light ? WHITE : INK, 7, cv::LINE_AA);
    }

    //  What the text reader gives: nothing that is under the round X, and white letters on a button only in the picture of the darkest colours.
    Nav::Lines read(bool white){
        Nav::Lines out;
        for (const Thing& thing : things()){
            if (thing.text.isEmpty() || (thing.white && !white) || std::hypot(thing.x - ROUND_X.x, thing.y - ROUND_X.y) < ROUND_X_R + 60){
                continue;
            }
            Nav::Line line;
            line.text = thing.text;
            line.x = thing.x;
            line.y = thing.y;
            double x = thing.x;
            const QStringList words = thing.text.split(' ');
            for (qsizetype i = 0; i < words.size(); i++){
                x += i == 0 ? 0 : LETTER * W * ((double)(words[i - 1].size() + words[i].size()) / 2 + 0.9);
                line.words.push_back(Nav::Word{words[i], (int)x, thing.y});
            }
            //  (what stands in one row is one line)
            const auto same = std::find_if(out.begin(), out.end(), [&](const Nav::Line& other){ return other.y == line.y; });
            if (same == out.end()){
                out.push_back(line);
                continue;
            }
            same->words.insert(same->words.end(), line.words.begin(), line.words.end());
            std::sort(same->words.begin(), same->words.end(), [](const Nav::Word& a, const Nav::Word& b){ return a.x < b.x; });
            QStringList all;
            for (const Nav::Word& word : same->words){
                all << word.text;
            }
            same->text = all.join(' ');
            same->x = same->words.front().x;
        }
        std::sort(out.begin(), out.end(), [](const Nav::Line& a, const Nav::Line& b){ return a.y < b.y; });
        return out;
    }
};


//  ---- the quests of a season

struct Pass{
    QString name;
    int x = 884;
    int rewards = 0;
};

class Season : public Painted{
public:
    enum class Screen{RESEARCH, PASS, LIST, APPEARED, BAG, FULL, GOT};
    //  What lies over the list of rewards after CLAIM ALL.  (Nobody has seen it yet: the log only says that one X is not enough.)
    enum class After{NOTHING, SCREEN, ANY_TAP, LOST_TAP, MOVING, MOVING_TO_MAP, POKEMON_LATER};

    //  What the game holds.
    std::vector<Pass> passes{{"DECEMBER", 884, 0}};
    std::vector<std::vector<bool>> research{{false, false, false, false}, {false}, {false, false}};     //  TODAY, EVENTS, SPECIAL: is the task done?
    bool new_things = false;                                //  the quest button is gold until the quests have been opened
    bool pokemon = false;                                   //  a Pokémon is one of the rewards of a pass
    bool bag_full = false;
    bool box_full = false;                                  //  the Pokémon storage is full, and one of the rewards of the first pass is a Pokémon
    After after = After::NOTHING;
    bool row_goes_along = false;                            //  the two rows of tabs scroll with the page
    bool dots = false;                                      //  a pass with something to claim has a dot beside its name, as the tabs of the research do
    int list_down = 0;                                      //  how far the list of rewards has been scrolled
    int view_at = 3560;                                     //  where VIEW REWARDS is on the page of a pass
    int first_task = 1485;                                  //  where the first task of a tab of the research is
    enum class Refuses{NOTHING, POPUP, SILENT, APPEARED};
    Refuses refuses = Refuses::NOTHING;                     //  the storage is full, and the reward of the first task is a Pokémon: what a tap on it does

    int claimed = 0;                                        //  what happened
    int refused = 0;

    Season(){ map = true; }

    bool gold() const{
        bool any = new_things;
        for (const Pass& pass : passes){
            any = any || pass.rewards > 0;
        }
        for (const std::vector<bool>& tab : research){
            any = any || std::find(tab.begin(), tab.end(), true) != tab.end();
        }
        return any;
    }

    cv::Mat map_picture() override{
        cv::Mat img = Game::map_picture();
        cv::circle(img, cv::Point((int)(BUTTON_X * W), (int)(BUTTON_Y * H)), 64, gold() ? ORANGE : WHITE, cv::FILLED);
        if (box_full || refuses != Refuses::NOTHING){
            cv::circle(img, cv::Point(884, 1985), 30, cv::Scalar(60, 190, 240), cv::FILLED);
        }
        return img;
    }
    cv::Mat picture() override{
        return paint(m_screen == Screen::RESEARCH ? NIGHT : m_screen == Screen::PASS ? GOLD : WHITE);
    }
    void sleep(double seconds) override{
        Painted::sleep(seconds);
        if (m_screen == Screen::GOT && after != After::SCREEN && after != After::ANY_TAP && t >= m_until){
            m_screen = Screen::LIST;
            map = after == After::MOVING_TO_MAP;
        }
    }

    void touch(int x, int y) override{
        if (map){
            if (std::hypot(x - BUTTON_X * W, y - BUTTON_Y * H) < 64){
                map = false;
                new_things = false;
                show(Screen::RESEARCH);
                m_tab = 0;
            }else{
                wrong << "the map";
            }
            return;
        }
        Painted::touch(x, y);
    }
    void drag(int, int y1, int, int y2) override{
        if (m_screen == Screen::RESEARCH || m_screen == Screen::PASS){
            m_down = std::clamp(m_down + y1 - y2, 0, page() - H);
        }
    }
    void go_back() override{ act("X"); }
    //  (24 December, on a screenshot of the phone: of the top of the page alone, in grey, the reader gives the two tabs and nothing of the row under them)
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{
        Nav::Lines out = Painted::ocr_lines(img, y0, y1, scale);
        const int row = ROW_Y - (row_goes_along ? m_down : 0);
        if (img.channels() == 3 && y1.has_value() && *y1 < H / 2 && (m_screen == Screen::RESEARCH || m_screen == Screen::PASS)){
            out.erase(std::remove_if(out.begin(), out.end(), [&](const Nav::Line& line){ return line.y == row; }), out.end());
        }
        //  (26 December, 20:32: of an orange bar at the bottom edge of the screen the reader of a part of the page gives '|')
        for (Nav::Line& line : out){
            if (img.channels() == 1 && line.text == "CLAIM REWARD" && line.y + 227 > H){
                line.text = "|";
                line.words = {Nav::Word{"|", line.x, line.y}};
            }
        }
        return out;
    }
    //  The reader of one line of black letters on white: CLAIM REWARD, when nearly every letter of it is whole.
    QString ocr_line(const cv::Mat& img, int) override{
        cv::Mat words(200, 1000, CV_8UC1, cv::Scalar(255));
        cv::putText(words, "CLAIM REWARD", cv::Point(50, 100), cv::FONT_HERSHEY_SIMPLEX, 1.5, cv::Scalar(0), 7, cv::LINE_AA);
        words = words(cv::boundingRect(words < 128)) < 128;
        const cv::Mat ink = img < 128;
        const cv::Rect box = cv::boundingRect(ink);
        if (img.type() != CV_8UC1 || std::abs(box.width - words.cols) > 12 || std::abs(box.height - words.rows) > 6){
            return "|";
        }
        cv::Mat seen;
        cv::resize(ink(box), seen, words.size(), 0, 0, cv::INTER_NEAREST);
        return cv::countNonZero(seen & words) >= 0.85 * cv::countNonZero(words) ? "CLAIM REWARD" : "CLAIh VARD";
    }

private:
    Screen m_screen = Screen::RESEARCH;
    Screen m_under = Screen::RESEARCH;                      //  what is under the pop-up of the full bag or storage
    double m_until = 0;                                     //  the screen after CLAIM ALL goes by itself then
    bool m_lost = false;                                    //  the next tap does nothing
    size_t m_tab = 0;
    size_t m_pass = 0;
    int m_down = 0;                                         //  how far the page has been scrolled

    void show(Screen screen){
        m_screen = screen;
        m_down = 0;
    }
    //  The height of the page.
    int page() const{
        return m_screen == Screen::PASS ? 5000 : std::max(H, first_task + 479 * (int)research[m_tab].size() + 300);
    }

    std::vector<Thing> things() override{
        std::vector<Thing> out;
        const int down = m_down;
        const auto letters = [&](const QString& text, int x, int y){ out.push_back(Thing{cv::Rect(), WHITE, false, text, x, y, false, QString()}); };
        if (m_screen == Screen::RESEARCH){
            for (size_t i = 0; i < research[m_tab].size(); i++){
                const int top = first_task + 479 * (int)i - down;
                const bool done = research[m_tab][i];
                out.push_back(Thing{cv::Rect(46, top, 1667, 447), done ? ORANGE : WHITE, false, done ? "CLAIM REWARD" : "CATCH A POKEMON", done ? 700 : 300,
                    top + 220, done, done ? QString("CLAIM %1").arg(i) : QString("TASK")});
                if (!done){
                    out.push_back(Thing{cv::Rect(1600, top + 20, 100, 100), cv::Scalar(180, 180, 180), false, QString(), 0, 0, false, "TRASH"});
                }
            }
        }else if (m_screen == Screen::PASS){
            out.push_back(Thing{cv::Rect(840, 1050 - down, 420, 140), cv::Scalar(70, 200, 240), true, "GET DELUXE", 980, 1120 - down, false, "DELUXE"});
            out.push_back(Thing{cv::Rect(62, 1340 - down, 1645, 3500), WHITE, false, "GO PASS: " + passes[m_pass].name, 180, 1475 - down, false, QString()});
            //  (the words and their places on a screenshot of the phone, 7 December: the list of rewards has the same, but for the capitals of ENDS IN)
            letters("Ends in 2 days and 6 hours", 190, 1712 - down);
            letters("Next rank: 65/100", 420, 1859 - down);
            letters("Bonuses:", 440, 1984 - down);
            if (passes[m_pass].rewards > 0){
                letters(QString("CLAIMABLE REWARDS: %1").arg(passes[m_pass].rewards), 700, view_at - 237 - down);
            }
            out.push_back(Thing{cv::Rect(418, view_at - 118 - down, 932, 236), GREEN, true, "VIEW REWARDS", 670, view_at - down, true, "VIEW"});
            letters("DAILY TASKS", 800, view_at + 500 - down);
        }else if (m_screen == Screen::LIST){
            out.push_back(Thing{cv::Rect(0, 0, 47, H), cv::Scalar(60, 178, 232), false, QString(), 0, 0, false, QString()});
            letters("ENDS IN 2 DAYS AND 6 HOURS", 500, 550);
            letters("Next rank: 65/100", 420, 700);
            letters("Bonuses:", 400, 825);
            out.push_back(Thing{cv::Rect(1000, 760, 620, 140), GREEN, true, "UPGRADE", 1310, 830, true, "UPGRADE"});
            for (int top = 1010 - list_down; top < H; top += 404){
                out.push_back(Thing{cv::Rect(303, top, 635, 325), passes[m_pass].rewards > 0 ? ORANGE : cv::Scalar(250, 235, 215), false, QString(), 0, 0, false, "CARD"});
            }
            if (passes[m_pass].rewards > 0){
                out.push_back(Thing{cv::Rect(0, 1850, 533, 235), WHITE, false, QString(), 0, 0, false, "PANEL"});
                out.push_back(Thing{cv::Rect(108, 1899, 370, 142), ORANGE, true, "CLAIM ALL", 220, 1970, true, "CLAIM ALL"});
            }
        }else if (m_screen == Screen::APPEARED){
            letters("A POKÉMON HAS APPEARED!", 404, 487);
            letters("YOU HAVE 5 POKÉMON LEFT TO CATCH.", 340, 1375);
            out.push_back(Thing{cv::Rect(418, 1519, 932, 236), GREEN, true, "START ENCOUNTER", 660, 1637, true, "START"});
            out.push_back(Thing{cv::Rect(700, 1880, 370, 110), WHITE, false, "LATER", 884, 1934, false, "LATER"});
            return out;
        }else if (m_screen == Screen::GOT){
            letters("THANK YOU", 750, 900);
            if (after == After::SCREEN){
                out.push_back(round_x());
            }else if (after == After::ANY_TAP){
                out.push_back(Thing{cv::Rect(0, 0, W, H), WHITE, false, QString(), 0, 0, false, "X"});
            }
            return out;
        }else if (m_screen == Screen::FULL){
            letters("YOUR POKÉMON STORAGE IS FULL.", 400, 620);
            out.push_back(Thing{cv::Rect(388, 1176, 992, 240), GREEN, true, "MANAGE POKÉMON", 660, 1298, true, "MANAGE"});
            out.push_back(Thing{cv::Rect(530, 1540, 710, 110), WHITE, false, "GO TO UPGRADES", 560, 1594, false, "UPGRADE"});
            out.push_back(Thing{cv::Rect(780, 1909, 208, 208), TEAL, true, QString(), 0, 0, false, "X"});
            return out;
        }else{
            letters("YOUR ITEM BAG IS FULL!", 500, 700);
            out.push_back(Thing{cv::Rect(418, 1200, 932, 236), GREEN, true, "MANAGE ITEMS", 660, 1318, true, "MANAGE"});
            out.push_back(Thing{cv::Rect(418, 1500, 932, 236), GREEN, true, "UPGRADE", 884, 1618, true, "UPGRADE"});
            out.push_back(Thing{cv::Rect(780, 1909, 208, 208), TEAL, true, QString(), 0, 0, false, "X"});
            return out;
        }
        if (m_screen != Screen::LIST){
            const int up = row_goes_along ? down : 0;
            const bool dot = m_screen == Screen::RESEARCH && std::any_of(passes.begin(), passes.end(), [](const Pass& pass){ return pass.rewards > 0; });
            out.push_back(Thing{cv::Rect(0, -up, W, 640), m_screen == Screen::PASS ? GOLD : NIGHT, false, QString(), 0, 0, false, QString()});
            out.push_back(Thing{cv::Rect(0, 150 - up, 884, 290), m_screen == Screen::PASS ? GOLD : NIGHT, false, "GO PASS", 425, TABS_Y - up, dot, "PASS"});
            out.push_back(Thing{cv::Rect(884, 150 - up, 884, 290), m_screen == Screen::PASS ? GOLD : NIGHT, false, "RESEARCH", 1270, TABS_Y - up, false, "RESEARCH"});
            if (dot){                                       //  (what the reader makes of the dot and the name beside it)
                out.push_back(Thing{cv::Rect(317, TABS_Y - 18 - up, 36, 36), ORANGE, true, QString(), 0, 0, false, "PASS"});
            }
            if (m_screen == Screen::RESEARCH){
                //  (EVENTS has something new: a pink dot beside it, and the reader misses the name in the grey picture)
                const std::vector<std::pair<QString, int>> tabs{{"TODAY", 335}, {"EVENTS", 909}, {"SPECIAL", 1430}};
                for (const auto& [name, x] : tabs){
                    out.push_back(Thing{cv::Rect(x - 250, 480 - up, 500, 120), NIGHT, false, name, x, ROW_Y - up, name == "EVENTS", name});
                }
                out.push_back(Thing{cv::Rect(768, ROW_Y - 20 - up, 40, 40), PINK, true, QString(), 0, 0, false, "EVENTS"});
            }else{
                for (size_t i = 0; i < passes.size(); i++){
                    const int first = (int)passes[i].name.section(' ', 0, 0).size();
                    const int x = passes[i].x - (int)(LETTER * W * (double)(passes[i].name.size() - first) / 2);
                    const QString is = QString("NAME %1").arg(i);
                    const bool marked = dots && passes[i].rewards > 0;
                    out.push_back(Thing{cv::Rect(passes[i].x - 400, 480 - up, 800, 120), GOLD, false, passes[i].name, x, ROW_Y - up, marked, is});
                    if (marked){
                        out.push_back(Thing{cv::Rect(x - (int)(LETTER * W * (first + 3) / 2) - 20, ROW_Y - 20 - up, 40, 40), ORANGE, true, QString(), 0, 0, false, is});
                    }
                }
            }
        }
        out.push_back(round_x());
        return out;
    }

    void act(const QString& what) override{
        if (m_lost){
            m_lost = false;
        }else if (what == "PASS"){
            show(Screen::PASS);
        }else if (what == "RESEARCH"){
            show(Screen::RESEARCH);
            m_tab = 0;
        }else if (what == "TODAY" || what == "EVENTS" || what == "SPECIAL"){
            show(Screen::RESEARCH);
            m_tab = what == "TODAY" ? 0 : what == "EVENTS" ? 1 : 2;
        }else if (what.startsWith("NAME ")){
            show(Screen::PASS);
            m_pass = (size_t)what.mid(5).toInt();
        }else if (what == "VIEW"){
            m_screen = Screen::LIST;
        }else if (what == "CLAIM ALL" || what.startsWith("CLAIM ")){
            if (bag_full){
                m_under = m_screen;
                m_screen = Screen::BAG;
            }else if (what == "CLAIM 0" && m_tab == 0 && refuses != Refuses::NOTHING){
                refused++;
                m_under = m_screen;
                m_screen = refuses == Refuses::POPUP ? Screen::FULL : refuses == Refuses::APPEARED ? Screen::APPEARED : m_screen;
            }else if (what == "CLAIM ALL" && box_full && m_pass == 0){
                m_under = m_screen;
                m_screen = Screen::FULL;
            }else if (what == "CLAIM ALL"){
                claimed += passes[m_pass].rewards;
                passes[m_pass].rewards = 0;
                m_until = t + 6;
                m_lost = after == After::LOST_TAP;
                m_screen = pokemon ? Screen::APPEARED : after == After::NOTHING || m_lost || after == After::POKEMON_LATER ? m_screen : Screen::GOT;
            }else{
                claimed++;
                research[m_tab].erase(research[m_tab].begin() + what.mid(6).toInt());
                m_down = std::clamp(m_down, 0, page() - H);
            }
        }else if (what == "X"){
            if (m_screen == Screen::BAG || m_screen == Screen::FULL){
                m_screen = m_under;
            }else if (m_screen == Screen::GOT){
                m_screen = Screen::LIST;
            }else if (m_screen == Screen::LIST){
                m_screen = after == After::POKEMON_LATER ? Screen::APPEARED : Screen::PASS;     //  (as far down as it was)
            }else{
                map = true;
            }
        }else if (what != "START" && what != "CARD" && what != "TASK" && what != "PANEL"){
            wrong << what;                                  //  LATER, TRASH, DELUXE, UPGRADE, MANAGE
        }
    }
};

const std::vector<Pass> TWO_PASSES{{"TROPICAL PARADISE", 472, 0}, {"DECEMBER", 1294, 0}};

int run_season_checks(QStringList& report){
    int failed = 0;
    const auto check = [&](bool good, const QString& what){
        if (!good){
            failed++;
            report << "FAILED: the pretend game of the quests: " + what;
        }
    };
    const auto end = [&](const Season& game, const QString& result, const QString& got, const QString& what){
        check(got == result && game.wrong.isEmpty() && (game.map || result == "catch"), QString("%1: it said '%2', tapped %3%4; the log: %5")
            .arg(what, got, game.taps.join(", "), game.wrong.isEmpty() ? QString() : " (never to be tapped: " + game.wrong.join(", ") + ")", game.told.join(" / ")));
    };
    const auto told = [](const Season& game, const QString& text){
        return std::any_of(game.told.begin(), game.told.end(), [&](const QString& line){ return line.contains(text); });
    };

    //  ---- the readers of the colours, wherever the page has been scrolled to
    {
        Season game;
        game.passes[0].rewards = 4;
        game.research[0] = {false, true, false};
        game.touch((int)(BUTTON_X * W), (int)(BUTTON_Y * H));
        const std::optional<Loop::Point> dot = pass_dot(game.picture(), TABS_Y);
        check(dot.has_value() && std::abs(dot->x - 335) <= 3 && std::abs(dot->y - TABS_Y) <= 3, "the orange dot of the tab GO PASS");
        for (int down = 0; down <= 600; down += 50){
            const std::vector<cv::Rect> bars = claim_bars(game.picture());
            const int top = 1485 + 479 - down;
            const bool right = top > H - 90 || (bars.size() == 1 && std::abs(bars[0].y - top) <= 3 && std::abs(bars[0].width - 1667) <= 6);
            check(right, QString("the orange bar of a task that is done, %1 down: %2 seen").arg(down).arg(bars.size()));
            game.drag(0, 50, 0, 0);
        }
        game.research[0] = {false, false, false};
        check(claim_bars(game.picture()).empty(), "no orange bar when no task is done");
        game.passes[0].rewards = 0;
        check(!pass_dot(game.picture(), TABS_Y).has_value(), "no dot when the pass has nothing to claim");
    }
    {
        Season game;
        game.passes[0].rewards = 4;
        game.touch((int)(BUTTON_X * W), (int)(BUTTON_Y * H));
        game.touch(425, TABS_Y);
        for (int k = 0; k < 2; k++){
            game.drag(0, 1700, 0, 900);
        }
        game.touch(600, game.view_at - 1600);
        for (game.list_down = 0; game.list_down < 404; game.list_down += 25){
            const std::optional<Loop::Point> button = claim_all_button(game.picture());
            check(button.has_value() && std::abs(button->x - 293) <= 4 && std::abs(button->y - 1970) <= 4, QString("CLAIM ALL by its colour, the list %1 down").arg(game.list_down));
        }
        game.passes[0].rewards = 0;
        check(!claim_all_button(game.picture()).has_value(), "no CLAIM ALL when everything has been claimed");
    }

    //  ---- the visit: VIEW REWARDS anywhere on the page, also under the round X
    for (const int at : {3560, 3576, 2700, 3000, 3300, 3700, 4000}){
        Season game;
        game.view_at = at;
        game.passes[0].rewards = 4;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "claimed", got, QString("the dot, VIEW REWARDS at %1 and CLAIM ALL").arg(at));
        check(game.claimed == 4 && !game.gold() && game.kept.contains("g_quest_claimed.png"), "the four rewards of the pass are claimed: " + game.taps.join(", "));
    }
    for (const bool along : {false, true}){
        for (const bool dots : {false, true}){
            Season game;
            game.row_goes_along = along;
            game.dots = dots;
            game.passes = TWO_PASSES;
            game.passes[1].rewards = 3;
            State state;
            const QString got = claim_quests(game, state);
            end(game, "claimed", got, QString("two passes, the second has the rewards%1%2").arg(along ? " (the tabs scroll along)" : "", dots ? " (and a dot)" : ""));
            check(game.claimed == 3 && game.taps.contains("NAME 0") && game.taps.contains("NAME 1"), "both passes are looked at: " + game.taps.join(", "));
            check(told(game, "quests: passes side by side: TROPICAL PARADISE | DECEMBER"), "the log names them: " + game.told.join(" / "));
        }
    }
    {
        Season game;
        game.passes = TWO_PASSES;
        game.new_things = true;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "nothing", got, "two passes with nothing to claim");
        check(game.taps.contains("NAME 0") && game.taps.contains("NAME 1") && !told(game, "is not in the row"), "both are looked at: " + game.taps.join(", "));
    }
    {
        Season game;
        game.passes = TWO_PASSES;
        game.passes[0].rewards = 2;
        game.passes[1].rewards = 3;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "claimed", got, "two passes with rewards");
        check(game.claimed == 5 && game.taps.count("CLAIM ALL") == 2, "both are claimed in one visit: " + game.taps.join(", "));
    }
    //  (26 December 2026, 00:45, 13:30 and 13:48: one X after CLAIM ALL, and the row with the passes was not there)
    for (const bool along : {false, true}){
        const std::vector<std::pair<Season::After, QString>> ways{
            {Season::After::SCREEN, "a screen of its own over the list"}, {Season::After::ANY_TAP, "a screen without an X, that goes at a tap"},
            {Season::After::LOST_TAP, "a tap that is lost"},
            {Season::After::MOVING, "something that moves, without an X"},
        };
        for (const auto& [after, what] : ways){
            Season game;
            game.row_goes_along = along;
            game.after = after;
            game.passes = TWO_PASSES;
            game.passes[0].rewards = 2;
            game.passes[1].rewards = 3;
            State state;
            const QString got = claim_quests(game, state);
            end(game, "claimed", got, "after CLAIM ALL there is " + what);
            check(game.claimed == 5 && !game.gold() && !told(game, "is not in the row") && told(game, "quests: back at the passes"),
                "after CLAIM ALL there is " + what + (along ? " (the tabs scroll along)" : "") + ", and the second pass is claimed too: " + game.taps.join(", "));
        }
    }
    {
        Season game;
        game.after = Season::After::MOVING_TO_MAP;
        game.passes = TWO_PASSES;
        game.passes[0].rewards = 2;
        game.passes[1].rewards = 3;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "claimed", got, "the map comes back after CLAIM ALL");
        check(game.claimed == 2 && told(game, "quests: the map is back"), "nothing is tapped on the map: " + game.taps.join(", "));
    }
    for (const bool full : {false, true}){
        Season game;
        game.after = Season::After::POKEMON_LATER;
        game.passes = TWO_PASSES;
        game.passes[0].rewards = 2;
        State state;
        state.box_full = full;
        const QString got = claim_quests(game, state);
        end(game, "catch", got, "a Pokémon that appears after the X");
        check(game.taps.last() == "START" && std::abs(state.t - (game.t - EVERY + (full ? FULL : 60))) < 1,
            QString("its encounter is opened, and the next look is %1 later").arg(full ? "two hours (a full storage)" : "a minute"));
    }
    {
        //  A full storage, and a Pokémon among the rewards of the first pass.
        Season game;
        game.box_full = true;
        game.passes = TWO_PASSES;
        game.passes[0].rewards = 2;
        game.passes[1].rewards = 3;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "claimed", got, "the rewards of the first pass do not fit");
        check(game.claimed == 3 && game.taps.count("CLAIM ALL") == 2 && told(game, "Your Pokémon storage is full."), "those of the second are claimed: " + game.taps.join(", "));
        const QString again = claim_quests(game, state);
        end(game, "full", again, "... and at the next look nothing is left that fits");
        check(std::abs(state.t - (game.t + FULL - EVERY)) < 1, "then the quests wait two hours");
    }
    {
        Season game;
        State state;
        cv::Mat map = game.map_picture();
        cv::circle(map, cv::Point((int)(BUTTON_X * W), (int)(BUTTON_Y * H)), 64, ORANGE, cv::FILLED);
        cv::Mat gold_ball = map.clone();
        cv::circle(gold_ball, cv::Point(884, 1985), 30, cv::Scalar(60, 190, 240), cv::FILLED);
        check(quests_due(game, state, gold_ball) && state.box_full, "a gold ball on the map: the storage is full");
        check(quests_due(game, state, map) && !state.box_full, "... and there is room again");
    }
    {
        Season game;
        game.research[0] = {true, false, true};
        State state;
        const QString got = claim_quests(game, state);
        end(game, "claimed", got, "a task of TODAY that is done");
        check(game.claimed >= 1 && told(game, "quests: CLAIM REWARD of the research"), "CLAIM REWARD, read in the darkest colours: " + game.taps.join(", "));
    }
    //  (26 December 2026, 20:32: a task that was done, its orange bar cut off by the bottom edge of the screen, was not claimed)
    for (const bool along : {false, true}){
        for (int top = along ? 1600 : 1400; top <= 2110; top += along ? 170 : 100){
            Season game;
            game.row_goes_along = along;
            game.first_task = top;
            game.research[0] = {true, false, false};
            game.passes = TWO_PASSES;
            game.passes[1].rewards = 3;
            State state;
            const QString got = claim_quests(game, state);
            end(game, "claimed", got, QString("a task that is done at %1").arg(top));
            check(game.claimed == 4 && !game.gold() && told(game, "quests: CLAIM REWARD of the research"),
                QString("the task at %1%2 and the pass are claimed: ").arg(top).arg(along ? " (the tabs scroll along)" : "") + game.taps.join(", "));
        }
    }
    {
        Season game;
        game.first_task = 1954;
        game.research[0] = {true, true, false, true};
        State state;
        QString got = claim_quests(game, state);
        end(game, "claimed", got, "three tasks that are done, the first at the bottom edge");
        check(game.claimed == 3 && !game.gold(), "all three are claimed: " + game.taps.join(", "));
    }
    //  A full storage, and a Pokémon as the reward of a task: six hours of looks at the map.  What the game does with such a reward has not been seen, but
    //  for the pop-up: the other rewards are claimed, and it is tried again every two hours, not every fifteen minutes.
    struct Refusal{ Season::Refuses refuses; int top; QString what; };
    for (const Refusal& refusal : {Refusal{Season::Refuses::POPUP, 1485, "a pop-up"}, Refusal{Season::Refuses::SILENT, 1954, "nothing at all"},
        Refusal{Season::Refuses::APPEARED, 1485, "a Pokémon that has appeared"}}){
        Season game;
        game.refuses = refusal.refuses;
        game.first_task = refusal.top;
        game.research[0] = {true, false};
        game.passes = TWO_PASSES;
        game.passes[1].rewards = 3;
        State state;
        int visits = 0;
        for (const double until = game.t + 6 * 3600; game.t < until; game.sleep(300)){
            if (quests_due(game, state, game.map_picture())){
                visits++;
                if (claim_quests(game, state) == "nothing"){
                    claim_rest(game, state);
                }
                game.map = true;                            //  (the encounter is not a part of this check)
            }
        }
        check(game.wrong.isEmpty() && visits <= 5 && 1 <= game.refused && game.refused <= 4 && state.box_full, QString("a full storage, and CLAIM REWARD at %1 "
            "gives %2: %3 visits, tapped %4 times %5; the log: ").arg(refusal.top).arg(refusal.what).arg(visits).arg(game.refused).arg(game.wrong.join(", "))
            + game.told.join(" / "));
        check(refusal.refuses == Season::Refuses::APPEARED || game.claimed == 3, "the rewards of the pass are claimed all the same: " + game.taps.join(", "));
        game.refuses = Season::Refuses::NOTHING;
        game.sleep(FULL);
        if (quests_due(game, state, game.map_picture())){
            claim_quests(game, state);
        }
        check(!game.gold(), "and with room in the storage it is claimed: " + game.taps.join(", "));
    }
    {
        Season game;
        game.passes[0].rewards = 1;
        game.pokemon = true;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "catch", got, "a Pokémon as a reward");
        check(!game.taps.isEmpty() && game.taps.last() == "START" && std::abs(state.t - (game.t - EVERY + 60)) < 1, "START ENCOUNTER, and another look a minute later");
    }
    {
        Season game;
        game.passes[0].rewards = 1;
        game.bag_full = true;
        State state;
        const QString got = claim_quests(game, state);
        end(game, "failed", got, "a full bag");
        check(game.claimed == 0 && told(game, "Your Item Bag is full!") && std::abs(state.t - (game.t + NOTHING - EVERY)) < 1, "it is closed with its X, and the next look is an hour away");
    }

    //  ---- the rest of the research
    {
        Season game;
        game.research[0] = {false, false, false, true};
        State state;
        const QString first = claim_quests(game, state);
        const QString got = first == "nothing" ? claim_rest(game, state) : first;
        end(game, "claimed", got, "a task that is done further down TODAY");
        check(first == "nothing" && game.claimed == 1 && !game.gold(), "it is claimed: " + game.taps.join(", "));
    }
    for (const bool along : {false, true}){
        Season game;
        game.row_goes_along = along;
        game.research[2] = {false, true};
        State state;
        state.t = game.t;
        const QString got = claim_rest(game, state);
        end(game, "nothing", got, "a task that is done in SPECIAL");
        check(game.taps.contains("TODAY") && game.taps.contains("EVENTS") && game.taps.contains("SPECIAL") && !told(game, "is not in the row"),
            "all three tabs of the research are opened: " + game.taps.join(", "));
        check(game.claimed == 0 && told(game, "SPECIAL has a reward to claim, which is left to you") && game.kept.count("g_quest_special.png") == 2
            && std::abs(state.t - (game.t + REST - EVERY)) < 1, "it is left to the person, and said: " + game.taps.join(", "));
    }
    {
        Season game;
        game.new_things = true;
        State state;
        const QString first = claim_quests(game, state);
        const QStringList before = game.taps;
        const QString got = claim_rest(game, state);
        end(game, "nothing", got, "a button that is white again");
        check(first == "nothing" && game.taps == before, "the quests are not opened again");
    }
    {
        Season game;
        game.research[0] = {false, true};
        game.bag_full = true;
        State state;
        const QString got = claim_rest(game, state);
        end(game, "failed", got, "a full bag at a reward of the research");
        check(game.claimed == 0 && std::abs(state.t - (game.t + NOTHING - EVERY)) < 1, "the next look is an hour away");
    }
    if (failed == 0){
        report << "quests: the pretend game was played, with the buttons that the text reader does not see";
    }
    return failed;
}


//  ---- the eggs and their incubators

const cv::Scalar RED(53, 96, 238);                          //  the rims of the infinite incubator
const cv::Scalar BLUE(235, 125, 40);                        //  ... of one with a number of uses
const cv::Scalar PURPLE(190, 60, 130);                      //  ... of one that is for sale
const cv::Scalar NEST(80, 185, 250);
const cv::Scalar TURQUOISE(216, 231, 24);                   //  the km walked by an egg in an incubator

struct Egg{
    double km = 0;
    QString walked;                                         //  '0', '9,5'
    bool incubated = false;
};

struct Tile{
    cv::Scalar colour;
    int uses = 0;                                           //  (0: endless)
    int price = 0;
    bool busy = false;                                      //  it holds an egg: pale, and it does not take another one
};
const Tile INFINITE_FREE{RED, 0, 0, false};
const Tile INFINITE_BUSY{RED, 0, 0, true};
const Tile FOR_SALE{PURPLE, 0, 200, false};

class Hatchery : public Painted{
public:
    enum class Screen{MENU, STORAGE, EGGS, EGG, ROW, SHOP, FULL};

    //  What the game holds.
    std::vector<Egg> eggs{{10, "9,5", true}, {2, "0", true}, {5, "0", false}, {2, "0", false}, {12, "0", false}};
    std::vector<Tile> tiles;
    int button_at = 1500;                                   //  where INCUBATE is on the page of an egg
    int lost = 0;                                           //  this many taps on INCUBATE do nothing
    bool at_once = false;                                   //  INCUBATE puts the egg in an incubator without the row
    bool asks = false;                                      //  the row closes, and INCUBATE is for the one that was chosen
    bool refuses = false;                                   //  no incubator takes the egg
    bool sells = false;                                     //  INCUBATE opens the shop
    bool grey = false;                                      //  the km of an egg in an incubator are as dark as the others
    bool half = false;                                      //  an egg in an incubator has half the distance: '0/2,5KM'
    bool faint = false;                                     //  the km of an egg without an incubator are read at the full size of the picture only
    bool full = false;                                      //  the Pokémon storage is full: a notice comes, and no egg goes into an incubator
    bool full_late = false;                                 //  ... after the tap on an incubator, not after INCUBATE
    bool row_at_once = false;                               //  the page of an egg opens with the row
    bool to_tab = false;                                    //  an egg that went into an incubator: the game goes back to the tab EGGS, with Bonus Storage

    cv::Scalar ground = WHITE;                              //  the colour of the page with the eggs

    explicit Hatchery(const std::vector<Tile>& row) : tiles(row){ map = true; }

    Screen screen() const{ return m_screen; }
    //  The page of the fourth egg, with the row open.
    void open_row(){
        map = false;
        m_egg = 3;
        m_screen = Screen::ROW;
    }

    cv::Mat picture() override{ return paint(m_screen == Screen::EGGS ? ground : WHITE); }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{
        Nav::Lines out = Painted::ocr_lines(img, y0, y1, scale);
        if (faint && scale < 1 && m_screen == Screen::EGGS){
            for (Nav::Line& line : out){                    //  (the eggs of one row are read as one line)
                for (const Egg& egg : eggs){
                    std::erase_if(line.words, [&](const Nav::Word& word){ return !egg.incubated && word.text == distance(egg); });
                }
            }
        }
        return out;
    }
    void touch(int x, int y) override{
        if (map){
            map = false;
            m_screen = Screen::MENU;
            return;
        }
        Painted::touch(x, y);
    }
    void drag(int, int, int, int) override{}
    void go_back() override{ act("X"); }

private:
    Screen m_screen = Screen::MENU;
    size_t m_egg = 0;
    std::optional<size_t> m_chosen;

    QString distance(const Egg& egg) const{
        const double km = half && egg.incubated ? egg.km / 2 : egg.km;
        return QString("%1/%2KM").arg(egg.walked, QString::number(km).replace('.', ','));
    }
    static cv::Scalar pale(const cv::Scalar& colour){ return colour * 0.45 + WHITE * 0.55; }

    std::vector<Thing> things() override{
        std::vector<Thing> out;
        const auto letters = [&](const QString& text, int x, int y, const QString& is = QString()){
            out.push_back(Thing{is.isEmpty() ? cv::Rect() : cv::Rect(x - 150, y - 60, 300, 120), WHITE, false, text, x, y, false, is});
        };
        const auto shape = [&](const cv::Rect& box, const cv::Scalar& colour, const QString& is = QString()){
            out.push_back(Thing{box, colour, true, QString(), 0, 0, false, is});
        };
        if (m_screen == Screen::MENU){
            letters("SETTINGS", 300, 520);
            letters("ITEMS", 1300, 1500);
            letters("POKEMON", 400, 1500);
            shape(cv::Rect(300, 1600, 200, 200), TEAL, "STORAGE");
            return out;
        }
        if (m_screen == Screen::STORAGE || m_screen == Screen::EGGS){
            letters("TAGS", 341, 217, "TAGS");
            letters("POKEMON", 883, 217, "STORAGE");
            letters("EGGS", 1425, 217, "EGGS");
            for (size_t i = 0; m_screen == Screen::EGGS && i < eggs.size(); i++){
                const int x = 330 + 560 * (int)(i % 3);
                const int y = 1096 + 587 * (int)(i / 3);
                shape(cv::Rect(x - 100, y - 300, 200, 240), NEST, QString("EGG %1").arg(i));
                letters(distance(eggs[i]), x, y);
                if (eggs[i].incubated && !grey){
                    out.push_back(Thing{cv::Rect(x - 112, y - 25, 19, 49), TURQUOISE, false, QString(), 0, 0, false, QString()});   //  (as many px as the 0 of the game)
                }
            }
            if (m_screen == Screen::EGGS && to_tab){
                letters("BONUS STORAGE IS FULL", 330, 2150);
            }
        }else if (m_screen == Screen::FULL){                //  (the words and places of g_eggs_incubators.png of 25 December, 08:14)
            letters("YOUR POKÉMON STORAGE IS FULL.", 401, 620);
            letters("YOU CAN TRANSFER POKÉMON TO PROFESSOR WILLOW, OR UPGRADE YOUR", 450, 842);
            out.push_back(Thing{cv::Rect(388, 1176, 992, 240), GREEN, true, "MANAGE POKÉMON", 670, 1298, true, "MANAGE POKÉMON"});
            letters("GO TO UPGRADES", 595, 1594, "GO TO UPGRADES");
        }else if (m_screen == Screen::SHOP){
            letters("SHOP", 884, 200);
            out.push_back(Thing{cv::Rect(418, 900, 932, 236), GREEN, true, "BUY", 884, 1018, false, "BUY"});
        }else{
            const Egg& egg = eggs[m_egg];
            letters(distance(egg), 882, button_at - 540);
            if (!egg.incubated){
                letters("USE AN INCUBATOR TO HATCH THIS EGG.", 351, button_at - 300);
                out.push_back(Thing{cv::Rect(418, button_at - 118, 932, 236), GREEN, true, "INCUBATE", 884, button_at, true, "INCUBATE"});
            }
            if (m_screen == Screen::ROW){
                out.push_back(Thing{cv::Rect(0, 895, W, H - 895), cv::Scalar(245, 255, 245), false, "INCUBATORS", 885, 1019, false, "THE ROW"});
                for (size_t i = 0; i < tiles.size(); i++){
                    const Tile& tile = tiles[i];
                    const int x = 208 + 466 * (int)i;
                    const cv::Scalar colour = tile.busy ? pale(tile.colour) : tile.colour;
                    const QString is = QString("TILE %1").arg(i);
                    shape(cv::Rect(x - 130, 1170, 260, 390), cv::Scalar(240, 240, 230), is);        //  the glass
                    shape(cv::Rect(x - 118, 1262, 236, 18), colour, is);                            //  its rim, and the ring at the bottom of it
                    shape(cv::Rect(x - 112, 1420, 224, 110), colour, is);
                    shape(cv::Rect(x - 80, 1440, 160, 70), tile.busy ? pale(NEST) : NEST, is);
                    if (tile.price > 0){
                        letters("CO", x - 90, 1634);                                                //  (the coin, as the reader can see it)
                        letters(QString::number(tile.price), x + 45, 1634);
                    }else if (tile.uses > 0){
                        letters(QString("%1 USE").arg(tile.uses), x - 60, 1634);
                    }
                }
                shape(cv::Rect(1410, 1860, 220, 220), TEAL, "SHOP");
            }
        }
        out.push_back(round_x());
        return out;
    }

    void take(size_t i){
        eggs[m_egg].incubated = true;
        tiles[i].busy = true;
        m_screen = to_tab ? Screen::EGGS : Screen::EGG;
        m_chosen.reset();
    }
    void act(const QString& what) override{
        if (what == "STORAGE"){
            m_screen = Screen::STORAGE;
        }else if (what == "EGGS"){
            m_screen = Screen::EGGS;
        }else if (what.startsWith("EGG ")){
            m_egg = (size_t)what.mid(4).toInt();
            m_screen = row_at_once && !eggs[m_egg].incubated ? Screen::ROW : Screen::EGG;
        }else if (what == "INCUBATE" && m_screen == Screen::EGG){
            if (lost > 0){
                lost--;
            }else if (full && !full_late){
                m_screen = Screen::FULL;
            }else if (sells){
                m_screen = Screen::SHOP;
            }else if (m_chosen.has_value()){
                take(*m_chosen);
            }else if (at_once){
                take(0);
            }else{
                m_screen = Screen::ROW;
            }
        }else if (what.startsWith("TILE ")){
            const size_t i = (size_t)what.mid(5).toInt();
            if (tiles[i].price > 0){
                wrong << QString("the one for %1 PokéCoins").arg(tiles[i].price);
            }else if (full){
                m_screen = Screen::FULL;
            }else if (asks && !tiles[i].busy){
                m_chosen = i;
                m_screen = Screen::EGG;
            }else if (!refuses && !tiles[i].busy){
                take(i);
            }
        }else if (what == "X"){
            if (m_screen == Screen::ROW || m_screen == Screen::SHOP || m_screen == Screen::FULL){
                m_screen = Screen::EGG;
            }else if (m_screen == Screen::EGG){
                m_screen = Screen::EGGS;
            }else{
                map = true;
            }
        }else if (what == "SHOP" || what == "BUY" || what == "MANAGE POKÉMON" || what == "GO TO UPGRADES"){
            wrong << what;
        }
    }
};

int run_egg_checks(QStringList& report){
    int failed = 0;
    const auto check = [&](bool good, const QString& what){
        if (!good){
            failed++;
            report << "FAILED: the pretend game of the eggs: " + what;
        }
    };
    //  One visit: what it said, which incubator took an egg (-1: none) and in how many seconds the next look comes.
    const auto visit = [&](Hatchery& game, const QString& result, int taken, double next, const QString& what){
        std::vector<bool> before;
        for (const Tile& tile : game.tiles){
            before.push_back(tile.busy);
        }
        EggState state;
        const QString got = incubate_eggs(game, state);
        bool right = got == result && game.wrong.isEmpty() && game.map;
        for (size_t i = 0; i < game.tiles.size(); i++){
            right = right && game.tiles[i].busy == (before[i] || (int)i == taken);
        }
        //  (the fourth egg: the one of 2 km that has no incubator yet)
        right = right && game.eggs[3].incubated == (result == "incubated") && !game.eggs[2].incubated && !game.eggs[4].incubated;
        const double wait = state.t + EGG_EVERY - game.t;
        right = right && wait <= next && wait > next - 120;
        check(right, QString("%1: it said '%2', the next look in %3 s, tapped %4%5; the log: %6").arg(what, got).arg(wait).arg(game.taps.join(", "),
            game.wrong.isEmpty() ? QString() : " (never to be tapped: " + game.wrong.join(", ") + ")", game.told.join(" / ")));
    };
    const Tile once{BLUE, 1, 0, false};
    const Tile twice{BLUE, 2, 0, false};

    //  ---- the infinite one by its colours, at every place in the row
    for (size_t at = 0; at < 4; at++){
        for (const bool busy : {false, true}){
            std::vector<Tile> row{once, twice, FOR_SALE};
            row.insert(row.begin() + (std::ptrdiff_t)at, busy ? INFINITE_BUSY : INFINITE_FREE);
            Hatchery game(row);
            game.open_row();
            const std::optional<Incubator> found = infinite_incubator(game.picture(), 1019);
            const int x = 208 + 466 * (int)at;
            check(busy ? !found.has_value() : found.has_value() && std::abs(found->x - x) <= 5 && std::abs(found->y - EGG_TILE_UP * W - 1396) <= 40,
                QString("the infinite incubator at place %1, %2").arg(at + 1).arg(busy ? "with an egg in it" : "free"));
        }
    }

    //  ---- the visit
    for (const int at : {1300, 1500, 1700, 1900, 1950, 1976, 2000, 2050}){
        Hatchery game({once, FOR_SALE, INFINITE_FREE});
        game.button_at = at;
        visit(game, "incubated", 2, EGG_EVERY, QString("the infinite one first, INCUBATE at %1").arg(at));
        check(game.kept.contains("g_eggs_incubators.png") && game.kept.contains("g_eggs_after.png"), "the pictures of the row and of what came after it are kept");
    }
    {
        Hatchery game({FOR_SALE, once, twice, INFINITE_BUSY});
        visit(game, "incubated", 1, EGG_EVERY, "the infinite one holds an egg: one with a number of uses");
    }
    {
        Hatchery game({FOR_SALE, INFINITE_BUSY});
        visit(game, "nothing", -1, EGG_NONE, "only one that is for sale");
        check(!game.told.isEmpty() && game.told.last() == "eggs: no free incubator that costs no PokéCoins", "it is said: " + game.told.join(" / "));
    }
    {
        Tile dear = INFINITE_FREE;
        dear.price = 150;
        Hatchery game({dear, once});
        visit(game, "incubated", 1, EGG_EVERY, "one with red rims that is for sale");
    }
    {
        Hatchery game({once, INFINITE_FREE});
        game.lost = 1;
        visit(game, "incubated", 1, EGG_EVERY, "the first tap on INCUBATE is lost");
    }
    {
        Hatchery game({once, INFINITE_FREE});
        game.asks = true;
        visit(game, "incubated", 1, EGG_EVERY, "INCUBATE once more after the choice");
    }
    {
        Hatchery game({INFINITE_FREE, FOR_SALE});
        game.at_once = true;
        visit(game, "incubated", 0, EGG_EVERY, "INCUBATE without a row");
    }
    {
        Hatchery game({once, FOR_SALE, INFINITE_FREE});
        game.refuses = true;
        visit(game, "failed", -1, EGG_NONE, "no incubator takes the egg");
        check(game.taps.contains("TILE 0") && game.taps.contains("TILE 2"), "both free ones are tried: " + game.taps.join(", "));
    }
    {
        Hatchery game({FOR_SALE});
        game.sells = true;
        visit(game, "failed", -1, EGG_NONE, "INCUBATE opens the shop");
        check(!game.told.isEmpty() && game.told.last() == "eggs: a screen to buy something came up - not touching it", "it is said: " + game.told.join(" / "));
    }
    //  ---- the Pokémon storage is full (the run of 25 December: 'the incubators did not open', a failure three times): the notice is closed with its X
    for (const int when : {0, 1, 2}){
        Hatchery game({once, INFINITE_FREE});
        game.full = true;
        game.full_late = when == 1;
        game.row_at_once = when == 2;
        visit(game, "nothing", -1, EGG_NONE, QString("the storage is full, said after %1").arg(when == 0 ? "INCUBATE" : when == 1 ? "the choice of an incubator"
            : "the choice in a row that was open already"));
        check(game.taps.count("X") == 1 && game.taps.filter("TILE ").size() == (when == 0 ? 0 : 1) && !game.told.isEmpty()
            && game.told.last().startsWith("eggs: 'Your Pokémon storage is full.'") && game.told.last().contains("make room in the Pokémon storage yourself"),
            QString("the notice is closed and said: tapped %1; the log: %2").arg(game.taps.join(", "), game.told.join(" / ")));
        game.full = false;
        game.row_at_once = false;
        visit(game, "incubated", 1, EGG_EVERY, "there is room again");
    }
    {
        Hatchery game({once, INFINITE_FREE});
        game.to_tab = true;
        visit(game, "incubated", 1, EGG_EVERY, "Bonus Storage under the eggs is not the notice of the full storage");
    }
    //  ---- the gold ball on the map says it before the first tap
    {
        Hatchery game({once, INFINITE_FREE});
        const cv::Mat room = game.map_picture();
        cv::Mat gold = room.clone();
        cv::circle(gold, cv::Point(884, 1985), 40, cv::Scalar(60, 190, 245), cv::FILLED);
        EggState state;
        state.t = game.t - EGG_EVERY;
        bool waits = true;
        for (int k = 0; k < 3; k++){
            waits = waits && !eggs_due(game, state, gold);
        }
        check(waits && game.told.size() == 1 && game.told[0].startsWith("eggs: the Pokémon storage is full (gold ball)"),
            "a full storage: the eggs wait, and that is said once: " + game.told.join(" / "));
        check(eggs_due(game, state, room) && game.told.size() == 1, "there is room again: the eggs are looked at at once");
        check(!eggs_due(game, state, gold) && game.told.size() == 2, "full once more: said once more");
        state = EggState();
        state.t = game.t;
        check(!eggs_due(game, state, gold) && !eggs_due(game, state, room) && game.told.size() == 2, "looked at just now: not yet, and nothing is said");
    }
    //  ---- eggs in an incubator that still stand at 0 km (the run of 24 December: the phone lies still, and one was tapped again half an hour later)
    {
        Hatchery game({INFINITE_FREE, FOR_SALE});
        visit(game, "incubated", 0, EGG_EVERY, "an egg of 0 km in an incubator stands before the free one");
        check(!game.taps.contains("EGG 1") && game.taps.contains("EGG 3"), "the egg in an incubator is not tapped: " + game.taps.join(", "));
        game.taps.clear();
        EggState state;
        QString got = incubate_eggs(game, state);
        check(got == "nothing" && game.map && !game.taps.contains("EGG 1") && !game.taps.contains("EGG 3") && game.taps.contains("EGG 2"),
            QString("the next look goes straight to the egg that has none: it said '%1', tapped %2").arg(got, game.taps.join(", ")));
        //  Every egg is in an incubator: no egg is tapped.  One hatches and a new one comes: that one is.
        for (Egg& egg : game.eggs){
            egg.incubated = true;
        }
        game.taps.clear();
        got = incubate_eggs(game, state);
        check(got == "nothing" && game.map && game.taps.filter("EGG ").isEmpty() && game.told.last() == "eggs: no egg without an incubator",
            QString("every egg is in an incubator: it said '%1', tapped %2").arg(got, game.taps.join(", ")));
        game.eggs[1] = Egg{2, "0", false};
        game.tiles[0] = INFINITE_FREE;
        game.taps.clear();
        got = incubate_eggs(game, state);
        check(got == "incubated" && game.eggs[1].incubated && game.wrong.isEmpty() && game.taps.filter("EGG ") == QStringList{"EGG 1"},
            QString("a new egg in the place of one that hatched: it said '%1', tapped %2").arg(got, game.taps.join(", ")));
    }
    {
        Hatchery game({INFINITE_FREE, FOR_SALE});
        game.grey = true;
        visit(game, "incubated", 0, EGG_EVERY, "the colour of the km is not seen");
        check(game.taps.contains("EGG 1"), "the page of the egg says it then: " + game.taps.join(", "));
    }
    //  ---- half the distance in an incubator (the run of 24 December, 17:09: the egg was in it, 'the incubators did not take the egg' was said, and the
    //  other free incubators waited for two hours)
    {
        Hatchery game({INFINITE_FREE, once, FOR_SALE});
        game.eggs = {{10, "4,5", true}, {5, "0", true}, {7, "0", false}, {5, "0", false}, {12, "0", false}};
        game.half = true;
        visit(game, "incubated", 0, EGG_EVERY, "half the distance in an incubator");
        check(!game.taps.contains("EGG 1") && game.told.last() == "eggs: the egg of 5 km is in the incubator the infinite one",
            QString("the egg of 0/2,5 km is known and not tapped: tapped %1; the log: %2").arg(game.taps.join(", "), game.told.join(" / ")));
        game.taps.clear();
        EggState state;
        const QString got = incubate_eggs(game, state);
        check(got == "incubated" && game.eggs[2].incubated && game.tiles[1].busy && game.wrong.isEmpty() && game.taps.filter("EGG ") == QStringList{"EGG 2"},
            QString("the next look takes the egg of 7 km: it said '%1', tapped %2").arg(got, game.taps.join(", ")));
    }
    //  ---- the free egg next to them is read at the full size only (the picture of 17:09), and a page that is turquoise all over
    {
        Hatchery game({INFINITE_FREE, once, FOR_SALE});
        game.eggs = {{5, "0", true}, {5, "0", true}, {10, "3", false}, {7, "0", false}, {12, "0", false}};
        game.half = true;
        game.faint = true;
        visit(game, "incubated", 0, EGG_EVERY, "the km of the free egg are read at the full size only");
        check(game.taps.filter("EGG ") == QStringList{"EGG 3"}, "only the free egg is tapped: " + game.taps.join(", "));
    }
    {
        Hatchery game({INFINITE_FREE, FOR_SALE});
        game.ground = TURQUOISE;
        visit(game, "incubated", 0, EGG_EVERY, "a page that is turquoise all over");
    }
    //  The words of that screen as they were read, at two qualities of the picture: signs of the round X and of the incubator stand between those of the km.
    {
        const auto labels = [](const std::vector<Nav::Word>& words){
            Nav::Line line;
            line.x = words[0].x;
            line.y = 1875;
            line.words = words;
            QStringList texts;
            for (const Nav::Word& word : words){
                texts << word.text;
            }
            line.text = texts.join(' ');
            QStringList out;
            for (const EggLabel& egg : egg_labels({line}, H)){
                out << QString("%1/%2 at %3,%4").arg(egg.walked).arg(egg.km).arg(egg.x).arg(egg.y);
            }
            return out.join("; ");
        };
        const QString one = labels({{"0/", 230, 1782}, {",", 337, 2108}, {"2,5", 339, 1787}, {"KM", 439, 1788}, {"0/", 790, 1783}, {"2,5", 898, 1790},
            {"@", 905, 2038}, {"KM", 999, 1788}, {"@", 1515, 2015}});
        check(one == "0/2.5 at 334,1782; 0/2.5 at 894,1783", "the km between the signs: " + one);
        const QString two = labels({{"0/", 230, 1783}, {",", 337, 2108}, {"2.5", 338, 1790}, {"KM", 439, 1788}, {"0/7", 1407, 1782}, {"@", 1515, 2015},
            {"KM", 1532, 1788}});
        check(two == "0/2.5 at 334,1783; 0/7 at 1469,1782", "the km between the signs, with a point: " + two);
    }
    if (failed == 0){
        report << "quests: the pretend game of the eggs was played";
    }
    return failed;
}

}


int run_quests_checks(const QString& golden, QStringList& report, bool stop_at_first){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of the quests are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const double start = root.value("start").toDouble(1000.0);
    int failed = 0;
    std::vector<Story::Scene> cache;
    for (const QJsonValue& v : cases){
        const QJsonObject test_case = v.toObject();
        const QString what = play(test_case, start, cache);
        if (!what.isEmpty()){
            report << QString("FAILED: in the story '%1' the port does something else than the Python code: %2").arg(test_case.value("id").toString(), what);
            failed++;
            if (stop_at_first){
                return failed;
            }
        }
    }
    if (cases.isEmpty()){
        report << "FAILED: the file of the quests has no stories";
        return failed + 1;
    }
    report << QString("quests: %1 stories played, %2 went another way").arg(cases.size()).arg(failed);
    failed += run_season_checks(report);
    failed += run_egg_checks(report);
    return failed;
}


}
}
}
}
