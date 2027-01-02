/*  AIPlaysAll Fate/Grand Order: the tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The bots play a game that is only made up: a phone whose screens have the
 *  marks where the game has them, drawn with pictures that are made up as well
 *  (a pattern of its own for each name). No picture of the game is needed.
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <QCryptographicHash>
#include <QFile>
#include <QDir>
#include <QStringList>
#include <QTemporaryDir>
#include <QTransform>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "FateGrandOrder.h"
#include "FateGrandOrder_Bot.h"
#include "FateGrandOrder_Tests.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{

namespace{


//  ---- Pictures that are made up

//  A pattern that belongs to a name: 14 x 12, in blocks of 2 x 2.
cv::Mat made_up(const std::string& name, int columns = 7, int rows = 6){
    uint32_t state = 2166136261u;
    for (char c : name){
        state = (state ^ (unsigned char)c) * 16777619u;
    }
    cv::Mat ret(rows * 2, columns * 2, CV_8UC1);
    for (int y = 0; y < rows; y++){
        for (int x = 0; x < columns; x++){
            state = state * 1664525u + 1013904223u;
            const uchar value = (uchar)(40 + (state >> 24) * 3 / 4);
            ret(cv::Rect(x * 2, y * 2, 2, 2)).setTo(cv::Scalar(value));
        }
    }
    return ret;
}
std::vector<cv::Mat> made_up_source(const std::string& path){
    const bool support = path.find("Support/") == 0;
    return {support ? made_up(path, 16, 6) : made_up(path)};
}

//  The number of a wave: white with a dark edge, on a bar that can be seen through. "cloud": something light is behind it.
cv::Mat wave_number(int number, bool cloud){
    cv::Mat ret(27, 17, CV_8UC1, cv::Scalar(25));
    for (int y = 0; cloud && y < ret.rows; y++){
        for (int x = 0; x < ret.cols; x++){
            if (x * 2 + y >= 12){
                ret.at<uchar>(y, x) = (uchar)(130 + 5 * ((x + y) % 3));
            }
        }
    }
    for (const auto& [light, thick] : {std::pair<int, int>{35, 4}, {245, 2}}){
        cv::putText(ret, std::to_string(number), cv::Point(1, 22), cv::FONT_HERSHEY_SIMPLEX, 0.75, cv::Scalar(light), thick);
    }
    return ret;
}

const Pictures& english_pictures(){
    static const Pictures pictures(Server::EN, made_up_source);
    return pictures;
}

//  A phone with nothing on it but the ground.
QImage empty_screen(const Layout& layout, int width, int height, int ground = 110){
    QImage picture(width, height, QImage::Format_RGB32);
    picture.fill(qRgb(0, 0, 0));
    const QRect game = layout.game();
    for (int y = game.top(); y <= game.bottom(); y++){
        QRgb* line = (QRgb*)picture.scanLine(y);
        for (int x = game.left(); x <= game.right(); x++){
            //  Not one color: a plain picture is like nothing at all.
            const int value = ground + ((x / 7 + y / 5) % 5);
            line[x] = qRgb(value, value, value);
        }
    }
    return picture;
}

//  What a picture of the phone is drawn with, in FGA's units.
class Drawing{
public:
    Drawing(const Layout& layout, QImage ground)
        : m_layout(layout)
        , m_picture(std::move(ground))
    {}
    void mark(const cv::Mat& mark, const Area& area){
        //  In the middle, on a whole pixel of the picture that is searched.
        at(mark, Place{(area.x + (area.width - mark.cols * 2) / 2) / 2 * 2, (area.y + (area.height - mark.rows * 2) / 2) / 2 * 2});
    }
    void at(const cv::Mat& mark, Place place){
        const QPoint from = m_layout.pixel(place);
        const QPoint to = m_layout.pixel(Place{place.x + mark.cols * 2, place.y + mark.rows * 2});
        for (int y = from.y(); y < to.y(); y++){
            QRgb* line = (QRgb*)m_picture.scanLine(y);
            for (int x = from.x(); x < to.x(); x++){
                const int column = (x - from.x()) * mark.cols / (to.x() - from.x());
                const int row = (y - from.y()) * mark.rows / (to.y() - from.y());
                const uchar value = mark.at<uchar>(row, column);
                line[x] = qRgb(value, value, value);
            }
        }
    }
    //  The same as letters of a color, with a dark edge.
    void letters(const cv::Mat& mark, Place place, QRgb color){
        for (int y = 0; y < mark.rows; y += 2){
            for (int x = 0; x < mark.cols; x += 2){
                paint(Area{place.x + x * 2, place.y + y * 2, 4, 4}, mark.at<uchar>(y, x) > 0 ? color : qRgb(20, 30, 70));
            }
        }
    }
    void fill(const Area& area, int value){ paint(area, qRgb(value, value, value)); }
    void paint(const Area& area, QRgb color){
        const QPoint from = m_layout.pixel(Place{area.x, area.y});
        const QPoint to = m_layout.pixel(Place{area.x + area.width, area.y + area.height});
        for (int y = from.y(); y < to.y(); y++){
            QRgb* line = (QRgb*)m_picture.scanLine(y);
            std::fill(line + from.x(), line + to.x(), color);
        }
    }
    //  The HP of a Servant, 0 to 1, beside its mark.
    void health(const Places& places, int slot, double part){
        const Area area = places.servant_mark(slot);
        const Area mark{(area.x + (area.width - 28) / 2) / 2 * 2, (area.y + (area.height - 24) / 2) / 2 * 2, 28, 24};
        Area bar = places.health_bar(mark);
        fill(bar, 8);
        bar.width = (int)std::lround(bar.width * part);
        fill(bar, 120);
    }
    //  Everything that was drawn until now is behind a window.
    void dim(){
        for (int y = 0; y < m_picture.height(); y++){
            QRgb* line = (QRgb*)m_picture.scanLine(y);
            for (int x = 0; x < m_picture.width(); x++){
                const int value = qRed(line[x]) * 2 / 5;
                line[x] = qRgb(value, value, value);
            }
        }
    }
    const QImage& picture() const{ return m_picture; }
    QImage black_edge(int columns) const{
        QImage ret = m_picture;
        for (int y = 0; y < ret.height(); y++){
            QRgb* line = (QRgb*)ret.scanLine(y);
            std::fill(line, line + columns, qRgb(0, 0, 0));
        }
        return ret;
    }

private:
    const Layout& m_layout;
    QImage m_picture;
};


//  Something that is written: a pattern that belongs to the words.
cv::Mat written(const std::string& words){
    return made_up("written: " + words, 40, 8);
}
//  A short word, as letters: there is ink or there is none.
cv::Mat sign(const std::string& word){
    cv::Mat ret = made_up("sign: " + word, 24, 8);
    cv::threshold(ret, ret, 135, 255, cv::THRESH_BINARY);
    return ret;
}
//  What of it is on a picture that has so many pixels for each of FGA's units: what the text finder would give.
std::vector<PhoneGame::TextLine> read_written(
    const QImage& picture, const std::vector<std::string>& words, double unit, cv::Mat (*pattern)(const std::string&) = written
){
    std::vector<PhoneGame::TextLine> ret;
    const cv::Mat gray = gray_of(picture);
    const cv::Size size((int)std::lround(gray.cols / unit / 2), (int)std::lround(gray.rows / unit / 2));
    for (const std::string& one : words){
        const cv::Mat mark = pattern(one);
        if (gray.empty() || size.width < mark.cols || size.height < mark.rows){
            continue;
        }
        cv::Mat half;
        cv::resize(gray, half, size, 0, 0, cv::INTER_AREA);
        cv::Mat scores;
        cv::matchTemplate(half, mark, scores, cv::TM_CCOEFF_NORMED);
        double score = 0;
        cv::Point at;
        cv::minMaxLoc(scores, nullptr, &score, nullptr, &at);
        if (score >= 0.8){
            const QRect box(
                (int)std::lround(at.x * 2 * unit), (int)std::lround(at.y * 2 * unit),
                (int)std::lround(mark.cols * 2 * unit), (int)std::lround(mark.rows * 2 * unit)
            );
            ret.push_back(PhoneGame::TextLine{QString::fromStdString(one), 0.95, box});
        }
    }
    return ret;
}


//  ---- The game that is made up

struct GameSetup{
    int width = 1280;
    int height = 720;
    int strip = 0;                      //  black at the left
    int ap_battles = 1;                 //  how many battles the AP are enough for at first
    std::map<Fruit, int> fruits;        //  how many there are
    std::vector<int> turns{1, 1, 1};    //  for each wave
    bool clouds = false;                //  they pass behind the number of the wave
    std::vector<std::string> supports{"Merlin", "Waver", "Mash"};       //  one page of three after the other
    int servants = 3;
    std::set<int> asks_target;          //  skills that open the window
    int danger = -1;
    bool repeat = true;
    bool lose = false;
    int ignored_cards = 0;              //  so many taps on cards do not come through
    double long_move = 0;               //  so many seconds pass after the first cards
    int used = -1;                      //  a skill (0 to 8) that cannot be used at the start
    double slow_fruit = 0;              //  until the window with the AP goes away
    double slow_ap = 0;                 //  and until it comes
    double slow_withdraw = 0;           //  until the game answers that the battle was given up
    int lost_withdraws = 0;             //  so many taps on Withdraw do not come through
    int lost_starts = 0;                //  and on Start Quest
    bool dark = false;                  //  a dark field, with something bright where the cross of a window is
    bool dark_moves = false;            //  moves that are black at the sides now and then
    bool asks_before = false;           //  the question before each skill
    bool dead = false;                  //  the button Attack does nothing
    int edge = 0;                       //  black at the left for as long as the first turn takes, but a part of the game
    std::set<size_t> friends;           //  supports with the mark of a friend
    int room = 1000;                    //  so many battles until the inventory is full
    int entries = 1000;                 //  and until the entries of today are used up
    bool entries_after = false;         //  which the game says after the battle, and not after the tap on the quest
    int lost_quests = 0;                //  so many taps on the quest do not come through
    bool lost_connection = false;       //  once, before the supports
    bool reward = false;                //  the quest is cleared for the first time
    bool essence = false;               //  a Craft Essence for the bond
    int spells = 0;                     //  Command Spells
    double slow_support = 0;            //  so long the list stays after a tap on a support
    double lost_support = 0;            //  and so many seconds after that tap the connection is lost, once for each battle
    double slow_party = 0;              //  until the party is there
    double loading = 4;                 //  and until the battle is there
    int lost_parties = 0;               //  so many taps on a party do not come through
    double outage = 0;                  //  the quest does not start for so long, with a lost connection every 40 seconds
    double lost_fruit = 0;              //  so many seconds after OK the connection is lost
    double story = 0;                   //  a story that is over by itself
    bool order_change = false;          //  the third skill of the Master
    std::array<double, 3> health{1, 1, 1};      //  of the Servants, at the start of the battle
    //  The window of the Command Spells: what is written there and where, and the question after a tap on it.
    std::vector<std::pair<std::string, int>> spell_lines{{"Restore a Servant's HP", 480}, {"Fill a Servant's NP", 700}};
    std::string spell_question = "Use a Command Spell to restore HP?";
    std::map<SupportClass, std::vector<std::string>> classes;   //  other supports after a tap on a class
    bool eleven = false;                //  the classes of the supports are smaller, with one more of them
    int view = 0;                       //  of the skills of the supports: the skills, the append skills or both
    bool one_view = false;              //  the button for that does nothing
    bool bond_up = false;               //  the bond level of a Servant goes up
    int losses = 0;                     //  so many battles are lost
    //  The quests of a tower, one after the other: "Floor 1". "story: Floor 2" has no battle.
    std::vector<std::string> floors;
    double slow_floor = 0;              //  the old one is still there for so long
    double fade = 0;                    //  the list of quests is dark for so long at first
    double half_name = 0;               //  and the name of the first quest is not whole for so long
    bool alone = false;                 //  without a list of supports
    std::set<int> tired;                //  parties (1 to 15) that the tower does not let go
    bool question = false;              //  the game asks something before the quest starts
    bool message = false;               //  or says something, with a button Close
    double cancel_at = 0;               //  the program is stopped after so many seconds
};

class MadeUpGame : public PhoneGame::Host{
public:
    enum class Screen{ QUESTS, AP, AP_ASKED, SUPPORTS, REFRESHED, PARTY, STORY, BATTLE, WINDOW, QUESTION, MASTER, ORDER, SPELLS, SPELL, MOVES,
        CARDS, LOST, GIVE_UP, GIVEN_UP, CLOSED, RESULT, BOND_UP, EXP, DROPS, REWARD, ESSENCE, FRIEND, AGAIN, FULL, NO_ENTRIES, RETRY, CHOSEN, CHOSEN_RETRY,
        ASKED, MESSAGE, TIRED, NOTHING };

    explicit MadeUpGame(GameSetup setup, Screen start = Screen::QUESTS)
        : m_setup(std::move(setup))
        , m_layout(m_setup.width, m_setup.height, m_setup.strip, 0)
        , m_places(m_layout, Server::EN)
        , m_pictures(english_pictures())
        , m_ground(empty_screen(m_layout, m_setup.width, m_setup.height, m_setup.dark ? 20 : 110))
        , m_dark(empty_screen(m_layout, m_setup.width, m_setup.height, 20))
        , m_black(empty_screen(Layout(m_setup.width, m_setup.height, m_setup.strip + 60, 40), m_setup.width, m_setup.height))
        , m_screen(start)
        , m_ap(m_setup.ap_battles)
        , m_view(m_setup.view)
        , m_health(m_setup.health)
        , m_losses(m_setup.losses)
    {
        if (m_setup.used >= 0){
            m_used.insert(m_setup.used);
        }
    }

    const Pictures& pictures() const{ return m_pictures; }

    double clock = 0;
    std::vector<std::string> done;      //  what happened in the game
    std::vector<std::string> kept;
    std::string logged;

    bool did(const std::string& what) const{ return std::find(done.begin(), done.end(), what) != done.end(); }
    std::string all() const{
        std::string ret;
        for (const std::string& what : done){
            ret += (ret.empty() ? "" : " ") + what;
        }
        return ret;
    }

    virtual double now() override{ return clock; }
    virtual void wait(int msec) override{
        const double from = clock;
        clock += msec / 1000.;
        if (m_setup.cancel_at > 0 && clock >= m_setup.cancel_at){
            clock = std::max(from, m_setup.cancel_at);      //  the wait ends there
            throw OperationCancelledException();
        }
        if (clock > 20000){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The bot goes on forever: " + all());
        }
    }
    virtual void log(const QString& text, Color) override{ logged += text.toStdString() + "\n"; }
    virtual std::vector<PhoneGame::TextLine> read(const QImage& picture) override{
        clock += 1;
        std::vector<PhoneGame::TextLine> ret = read_written(picture, m_written, m_layout.game().height() / (double)m_layout.height());
        for (PhoneGame::TextLine& line : read_written(picture, m_levels, LEVEL_PIXELS, sign)){
            ret.push_back(std::move(line));
        }
        return ret;
    }
    virtual void swipe(int x1, int y1, int x2, int y2, int msec) override{
        clock += msec / 1000.;
        if (m_screen == Screen::SUPPORTS && y1 > y2 && x1 == std::clamp(x1, x2 - 100, x2 + 100)){
            done.push_back("scroll");
            m_page = std::min(m_page + 1, pages() - 1);
        }
    }
    virtual void back() override{}
    virtual void start_app(const QString&) override{}
    virtual void stop_app(const QString&) override{}
    virtual void keep_picture(const QImage&, const QString& what) override{ kept.push_back(what.toStdString()); }

    virtual QImage picture() override{
        clock += 0.3;
        animate();
        Drawing drawing(m_layout, m_screen == Screen::WINDOW ? m_dark : m_ground);
        const auto mark = [&](Pic pic, const Area& area){ drawing.mark(m_pictures.get(pic), area); };
        m_written.clear();
        m_levels.clear();
        const auto write = [&](const std::string& words, const Area& area){
            m_written.push_back(words);
            drawing.mark(written(words), area);
        };
        const auto servants = [&]{
            for (int slot = 0; slot < m_setup.servants; slot++){
                mark(Pic::SERVANT, m_places.servant_mark(slot));
                drawing.health(m_places, slot, m_health[(size_t)slot]);
            }
        };
        switch (m_screen){
        case Screen::QUESTS:
            mark(Pic::MENU, m_places.menu());
            if (!m_setup.floors.empty()){
                //  The names of the floors are the same but for the number at the end.
                const Area name = m_places.first_quest_name();
                drawing.mark(written("Floor"), name);
                const bool whole = clock >= m_quests_at + m_setup.half_name;
                drawing.at(made_up(whole ? m_setup.floors[shown_floor()] : "half", 4, 5), Place{(name.x + name.width / 2 + 100) / 2 * 2, name.y + 28});
            }
            if (clock < m_quests_at + m_setup.fade){
                drawing.dim();
            }
            break;
        case Screen::ASKED:
            mark(Pic::START_QUEST, m_places.pod_question());
            break;
        case Screen::MESSAGE:
            mark(Pic::CLOSE, m_places.pods_gone());
            break;
        case Screen::AP:
        case Screen::AP_ASKED:
            mark(Pic::STAMINA, m_places.ap_mark());
            drawing.mark(made_up("Restore AP", 100, 20), m_places.ap_title());
            drawing.fill(m_places.ap_close_look(), m_screen == Screen::AP ? 195 : 90);
            break;
        case Screen::FULL:
            mark(Pic::INVENTORY_FULL, m_places.inventory_full());
            break;
        case Screen::NO_ENTRIES:
            mark(Pic::CLOSE, m_places.pods_gone());
            break;
        case Screen::RETRY:
            mark(Pic::RETRY, m_places.retry());
            break;
        case Screen::NOTHING:
            break;
        case Screen::SUPPORTS:
        case Screen::CHOSEN:
        case Screen::CHOSEN_RETRY:
            mark(Pic::SUPPORT_SCREEN, m_places.support_mark());
            if (m_setup.eleven){
                cv::Mat smaller;
                cv::resize(m_pictures.get(Pic::SUPPORT_EXTRA), smaller, cv::Size(), 0.87, 0.87, cv::INTER_AREA);
                drawing.mark(smaller, m_places.support_extra());
            }else{
                mark(Pic::SUPPORT_EXTRA, m_places.support_extra());
            }
            if (list().empty()){
                mark(Pic::SUPPORT_NOT_FOUND, m_places.support_none());
            }
            mark(m_page == 0 ? Pic::SUPPORT_BAR_TOP : Pic::SUPPORT_BAR_MOVED, m_places.support_bar_top());
            if (m_page > 0 && m_page + 1 == pages()){
                mark(Pic::SUPPORT_BAR_BOTTOM, m_places.support_bar_bottom());
            }
            if (clock - m_list_at >= 10){
                mark(Pic::SUPPORT_REFRESH, m_places.support_refresh_mark());
            }
            for (int row = 0; row < 3 && (size_t)(m_page * 3 + row) < list().size(); row++){
                const Area one = support(row);
                if (m_setup.friends.count((size_t)(m_page * 3 + row))){
                    mark(Pic::FRIEND, one.within(m_places.support_friend()));
                }
                drawing.at(m_pictures.get(Pic::SUPPORT_SETUP), Place{m_places.support_setup().x + 40, one.y + 70});
                //  "Merlin/Kaleidoscope*": who, with which Craft Essence, at its highest limit break. "Merlin/": without
                //  one. "Merlin//Black Grail": a Grand Servant, whose Craft Essences are beside the picture.
                std::string name = list()[(size_t)(m_page * 3 + row)];
                //  "...@5:13:2": the level of the Noble Phantasm, the skills at level 10 and the append skills at level 10.
                const QStringList levels = QString::fromStdString(name).section('@', 1).split(':');
                name = name.substr(0, name.find('@'));
                if (levels.size() == 3){
                    const int setup_y = one.y + 70;
                    const Area line = m_places.support_phantasm(setup_y);
                    const QRgb color = levels[0] == "5" ? qRgb(240, 240, 30) : qRgb(235, 235, 235);
                    drawing.letters(sign("Garden of Avalon"), Place{line.x + 240, line.y + 52}, color);
                    m_levels.push_back("Lv." + levels[0].toStdString());
                    drawing.letters(sign(m_levels.back()), Place{line.x + 352, line.y + 52}, color);
                    const Area label = m_places.support_skill_label(setup_y);
                    if (m_view != 1){
                        drawing.paint(Area{label.x + 4, label.y + 4, 20, 20}, qRgb(230, 200, 60));
                    }
                    if (m_view != 0){
                        drawing.paint(Area{label.x + 32, label.y + 4, 20, 20}, qRgb(60, 200, 230));
                    }
                    for (int skill = 0; skill < (m_view == 0 ? 3 : 5) && m_view != 2; skill++){
                        const bool ten = levels[m_view + 1].contains(QString::number(skill + 1));
                        drawing.mark(ten ? m_pictures.get(Pic::SKILL_TEN) : made_up("level 9", 4, 4), m_places.support_skill_level(setup_y, skill, m_view == 1));
                    }
                }
                const bool broken = name.back() == '*';
                name = broken ? name.substr(0, name.size() - 1) : name;
                const size_t slash = name.find('/');
                const Area pictures = m_places.support_pictures();
                drawing.at(m_pictures.servant(name.substr(0, slash))[0], Place{pictures.x + 40, one.y + 100});
                if (slash != std::string::npos && name.size() > slash + 1 && name[slash + 1] == '/'){
                    const int setup = one.y + 70;
                    drawing.mark(m_pictures.get(Pic::GRAND_CE), m_places.support_grand_mark(setup));
                    const Area second = m_places.support_grand_essence(setup, 1);
                    drawing.mark(m_pictures.essence(name.substr(slash + 2))[0], second);
                    if (broken){
                        drawing.mark(m_pictures.get(Pic::LIMIT_BROKEN), m_places.support_grand_limit_break(second.y + 36));
                    }
                }else if (slash + 1 == name.size()){
                    drawing.at(m_pictures.get(Pic::SUPPORT_NO_CE), Place{pictures.x + 40, one.y + 260});
                }else if (slash != std::string::npos){
                    const int y = one.y + 260;
                    drawing.at(m_pictures.essence(name.substr(slash + 1))[0], Place{pictures.x + 40, y});
                    if (broken){
                        drawing.mark(m_pictures.get(Pic::LIMIT_BROKEN), m_places.support_limit_break(y));
                    }
                }
            }
            if (m_screen == Screen::CHOSEN_RETRY){
                drawing.dim();
                mark(Pic::RETRY, m_places.retry());
            }
            break;
        case Screen::PARTY:
        case Screen::TIRED:
            drawing.mark(m_pictures.get(Pic::SELECTED_PARTY), Area{m_places.party(m_party).x - 20, 80, 40, 40});
            if (m_screen == Screen::TIRED){
                drawing.dim();
                drawing.mark(made_up("a Servant is tired", 100, 40), m_layout.middle(Area{-600, 400, 1200, 500}));
            }
            break;
        case Screen::STORY:
            mark(Pic::STORY_SKIP, m_places.skip_mark());
            break;
        case Screen::BATTLE:
        case Screen::MASTER:
        case Screen::WINDOW:
        case Screen::QUESTION:
            mark(Pic::BATTLE, m_places.battle_mark());
            mark(Pic::BATTLE_MENU, m_places.battle_menu());
            drawing.mark(
                m_setup.clouds ? wave_number(m_wave + 1, m_turn % 2 == 1) : made_up("wave " + std::to_string(m_wave), 8, 13),
                m_places.wave(master())
            );
            if (m_setup.danger >= 0){
                mark(Pic::TARGET_DANGER, m_places.target_mark(m_setup.danger));
            }
            for (int slot = 0; slot < 3; slot++){
                if (slot < m_setup.servants){
                    mark(Pic::SERVANT, m_places.servant_mark(slot));
                    drawing.health(m_places, slot, m_health[(size_t)slot]);
                    const int who = m_who[(size_t)slot];
                    drawing.mark(made_up("servant " + std::to_string(who), 10, 20), m_places.servant_look(slot));
                    for (int skill = slot * 3; skill < slot * 3 + 3 && m_screen != Screen::WINDOW; skill++){
                        drawing.mark(made_up((m_used.count(skill) ? "used " : "ready ") + std::to_string(who * 3 + skill % 3), 7, 7), m_places.skill_icon(skill));
                    }
                }
            }
            if (m_setup.spells > 0){
                mark(Pic::COMMAND_SPELL, m_places.command_spell());
            }
            if (m_screen == Screen::WINDOW || m_setup.dark){
                drawing.fill(m_places.target_window_cross(), 220);
            }
            if (m_screen == Screen::QUESTION){
                drawing.dim();
                mark(Pic::SKILL_USE, m_places.skill_question());
            }
            if (m_wave == 0 && m_turn == 0 && m_setup.edge > 0){
                return drawing.black_edge(m_setup.edge);
            }
            break;
        case Screen::ORDER:
            break;
        case Screen::SPELLS:
            for (const auto& [words, y] : m_setup.spell_lines){
                write(words, m_layout.middle(Area{-300, y - 40, 600, 80}));
            }
            break;
        case Screen::SPELL:
            mark(Pic::CANCEL, m_places.command_spell_cancel());
            if (m_skill == "heal"){
                write(m_setup.spell_question, m_layout.middle(Area{-300, 500, 600, 80}));
            }
            break;
        case Screen::MOVES:
            if (m_setup.dark_moves && ((int)clock / 5) % 2 == 0){
                return m_black;         //  the moves are dark now and then
            }
            servants();
            break;
        case Screen::CARDS:
            servants();
            for (int card = 0; card < 5; card++){
                static const Pic TYPES[5] = {Pic::ARTS, Pic::QUICK, Pic::BUSTER, Pic::ARTS, Pic::BUSTER};
                mark(TYPES[card], m_places.card_type(card));
            }
            mark(Pic::RESIST, m_places.card_affinity(2));
            mark(Pic::WEAK, m_places.card_affinity(3));
            break;
        case Screen::LOST:
        case Screen::GIVE_UP:
        case Screen::GIVEN_UP:
        case Screen::CLOSED:
            mark(Pic::WITHDRAW, m_places.withdraw());
            if (m_screen != Screen::LOST){
                drawing.dim();
            }
            if (m_screen == Screen::CLOSED){
                mark(Pic::CLOSE, m_places.pods_gone());
            }
            break;
        case Screen::RESULT:    mark(Pic::RESULT, m_places.result()); break;
        case Screen::BOND_UP:   mark(Pic::BOND, m_places.bond()); break;
        case Screen::EXP:       mark(Pic::MASTER_EXP, m_places.master_exp()); break;
        case Screen::DROPS:     mark(Pic::DROPS, m_places.drops()); break;
        case Screen::REWARD:    mark(Pic::QUEST_REWARD, m_places.quest_reward()); break;
        case Screen::ESSENCE:   mark(Pic::CE_DETAILS, m_places.essence_details()); break;
        case Screen::FRIEND:    mark(Pic::SUPPORT_EXTRA, m_places.friend_request()); break;
        case Screen::AGAIN:     mark(Pic::REPEAT, m_places.repeat()); break;
        case Screen::REFRESHED:
            mark(Pic::SUPPORT_SCREEN, m_places.support_mark());
            break;
        }
        return drawing.picture();
    }

    using Host::tap;
    virtual void tap(int x, int y, int msec) override{
        clock += msec / 1000.;
        animate();
        const auto on = [&](const Place& place, int reach = 70){
            const QPoint at = m_layout.pixel(place);
            const double unit = m_layout.game().height() / (double)m_layout.height();
            return std::abs(x - at.x()) <= reach * unit && std::abs(y - at.y()) <= reach * unit;
        };
        const auto row = [&](int row_y, int reach = 130){
            const QPoint from = m_layout.pixel(m_layout.middle(Place{-680, row_y - reach}));
            const QPoint to = m_layout.pixel(m_layout.middle(Place{680, row_y + reach}));
            return x >= from.x() && x <= to.x() && y >= from.y() && y <= to.y();
        };
        switch (m_screen){
        case Screen::QUESTS:
            if (m_lost_at > 0){
                return;             //  it waits for the server
            }
            if (on(m_places.first_quest())){
                if (!m_setup.floors.empty()){
                    done.push_back("[" + m_setup.floors[shown_floor()] + "]");
                    if (shown_floor() != m_floor){
                        done.push_back("OLD-FLOOR");
                    }
                }
                if (m_setup.outage > 0){
                    m_outage_until = clock + m_setup.outage;
                    m_lost_at = clock + 40;
                    m_setup.outage = 0;
                    return;
                }
                done.push_back("quest");
                if (--m_setup.lost_quests < 0){
                    done.pop_back();
                    begin(false);
                }
            }
            return;
        case Screen::AP:
            //  Where the rows are is written here as it is in the game, and not as the bot has it: a row is as wide as the
            //  list. Saint Quartz is the first one.
            if (row(345)){
                done.push_back("QUARTZ");
            }else if (on(m_places.ap_scroll(Fruit::BRONZE))){
                m_down = true;
            }else if (on(m_places.ap_scroll(Fruit::GOLDEN))){
                m_down = false;
            }else if (m_down && row(980)){
                ask_fruit(Fruit::BRONZE);
            }else if (!m_down && row(634)){
                ask_fruit(Fruit::GOLDEN);
            }else if (!m_down && row(922)){
                ask_fruit(Fruit::SILVER);
            }else if (!m_down && row(1140, 60)){
                ask_fruit(Fruit::COBALT);
            }else if (on(m_places.ap_close())){
                done.push_back("wait");
                m_ap++;             //  by the time that it looks again
                m_screen = m_again ? Screen::AGAIN : Screen::QUESTS;
            }
            return;
        case Screen::AP_ASKED:
            if (on(m_places.ap_ok())){
                static const std::map<Fruit, std::string> NAMES{
                    {Fruit::BRONZE, "bronze"}, {Fruit::COBALT, "cobalt"}, {Fruit::SILVER, "silver"}, {Fruit::GOLDEN, "golden"},
                };
                done.push_back(NAMES.at(m_fruit));
                m_setup.fruits[m_fruit]--;
                m_ap++;
                if (m_setup.lost_fruit > 0){
                    m_lost_at = clock + m_setup.lost_fruit;
                }else if (m_setup.slow_fruit > 0){
                    m_fruit_at = clock + m_setup.slow_fruit;
                }else{
                    begin(m_again);
                }
            }
            return;
        case Screen::SUPPORTS:
            for (const auto& [which, name] : {std::pair{SupportClass::CASTER, "casters"}, {SupportClass::EXTRA, "extras"}, {SupportClass::MIX, "mix"}}){
                if (on(m_places.support_class(which, m_setup.eleven), 40)){
                    done.push_back(name);
                    m_class = which;
                    m_page = 0;
                    return;
                }
            }
            if (on(m_places.support_top())){
                m_page = 0;
            }else if (on(m_places.support_refresh())){
                done.push_back(clock - m_list_at >= 10 ? "refresh" : "TOO-SOON");
                m_screen = Screen::REFRESHED;
            }else if (on(m_places.support_skill_display(), 50)){
                m_view = m_setup.one_view ? m_view : (m_view + 1) % 3;
                done.push_back("view" + std::to_string(m_view));
            }else{
                for (int place = 0; place < 3; place++){
                    const Area one = support(place);
                    const size_t who = (size_t)(m_page * 3 + place);
                    if (on(one.middle(), 160) && who < list().size()){
                        done.push_back("support:" + list()[who]);
                        m_chosen_at = clock;
                        m_screen = Screen::CHOSEN;
                        animate();
                        return;
                    }
                }
            }
            return;
        case Screen::REFRESHED:
            if (on(m_places.support_refresh_yes())){
                supports();
            }
            return;
        case Screen::CHOSEN_RETRY:
            if (on(m_places.retry().middle(), 180)){
                done.push_back("retry");
                m_lost_support = true;
                m_chosen_at = clock;
                m_screen = Screen::CHOSEN;
            }
            return;
        case Screen::PARTY:
            for (int party = 0; party < 15; party++){
                if (on(m_places.party(party), 20) && --m_setup.lost_parties < 0){
                    m_party = party;
                }
            }
            if (on(m_places.start_quest()) && --m_setup.lost_starts < 0){
                if (m_setup.tired.count(m_party + 1)){
                    done.push_back("tired" + std::to_string(m_party + 1));
                    m_screen = Screen::TIRED;
                    return;
                }
                done.push_back("party" + std::to_string(m_party + 1));
                m_screen = Screen::STORY;
                m_story_at = clock;
            }
            return;
        case Screen::STORY:
            if (on(m_places.skip())){
                m_skip = true;
            }else if (m_skip && on(m_places.skip_yes())){
                done.push_back("skip");
                after_story();
            }
            return;
        case Screen::ASKED:
            if (on(m_places.pod_question().middle(), 100)){
                done.push_back("QUARTZ");
            }
            return;
        case Screen::MESSAGE:
            if (on(m_places.pods_gone_close())){
                m_screen = Screen::QUESTS;
            }
            return;
        case Screen::BATTLE:
            if (m_setup.dark && on(m_places.target_window_cross().middle())){
                done.push_back("COMMAND-SPELL");
            }
            if (m_setup.dead){
                return;
            }
            if (on(m_places.attack(), 100)){
                m_chosen.clear();
                then(Screen::CARDS, 1);
            }else if (on(m_places.master_skills(master()))){
                m_screen = Screen::MASTER;
            }else if (m_setup.spells > 0 && on(Place{m_places.command_spell().middle().x, 150}, 80)){
                m_screen = Screen::SPELLS;
            }else{
                for (int enemy = 0; enemy < 3; enemy++){
                    if (on(m_places.enemy(enemy))){
                        done.push_back("aim" + std::to_string(enemy + 1));
                    }
                }
                for (int skill = 0; skill < m_setup.servants * 3; skill++){
                    if (on(m_places.skill(skill))){
                        if (m_used.count(skill)){
                            done.push_back("not-ready");
                        }else{
                            ask(std::string(1, (char)('a' + skill)), skill);
                        }
                    }
                }
            }
            return;
        case Screen::MASTER:
            for (int skill = 0; skill < 3; skill++){
                if (on(m_places.master_skill(skill, master()))){
                    if (skill == 2 && m_setup.servants == 3 && m_setup.order_change){
                        m_from = m_to = -1;
                        m_screen = Screen::ORDER;
                        return;
                    }
                    ask(std::string(1, (char)('j' + skill)), 100 + skill);
                    return;
                }
            }
            return;
        case Screen::ORDER:
            for (int which = 0; which < 3; which++){
                m_from = on(m_places.order_change_field(which)) ? which : m_from;
                m_to = on(m_places.order_change_bench(which)) ? which : m_to;
            }
            if (on(m_places.order_change_ok()) && m_from >= 0 && m_to >= 0){
                done.push_back("x" + std::to_string(m_from + 1) + std::to_string(m_to + 1));
                m_who[(size_t)m_from] = 3 + m_to;
                for (int skill = 0; skill < 3; skill++){
                    m_used.erase(m_from * 3 + skill);
                }
                then(Screen::BATTLE, 5);
            }
            return;
        case Screen::SPELLS:
            for (const auto& [words, line_y] : m_setup.spell_lines){
                if (on(m_layout.middle(Place{0, line_y}), 60)){
                    m_skill = words.find("NP") != std::string::npos ? "o" : "heal";
                    m_screen = Screen::SPELL;
                }
            }
            return;
        case Screen::SPELL:
            if (on(m_places.skill_ok())){
                m_setup.spells--;
                m_screen = Screen::WINDOW;
            }
            return;
        case Screen::QUESTION:
            if (on(m_places.skill_ok())){
                use(m_skill, m_asked, m_setup.asks_target.count(m_asked) != 0);
            }else if (on(m_places.beside())){
                m_screen = Screen::BATTLE;
            }
            return;
        case Screen::WINDOW:
            for (const auto& [target, name] : {std::pair{Target::FIRST, "1"}, {Target::SECOND, "2"}, {Target::THIRD, "3"}, {Target::LEFT, "7"}, {Target::RIGHT, "8"}}){
                if (on(m_places.target(target), 40)){
                    done.push_back(m_skill + name);
                    if (m_skill == "heal" && target <= Target::THIRD){
                        m_health[(size_t)target] = 1;
                    }
                    then(Screen::BATTLE, 2);
                    return;
                }
            }
            if (on(m_places.target_window_cross().middle())){
                done.push_back("closed");
                m_screen = Screen::BATTLE;
            }
            return;
        case Screen::CARDS:
            if (on(m_places.cards_back())){
                done.push_back("back");
                m_screen = Screen::BATTLE;
                return;
            }
            if (on(m_places.battle_ground())){
                done.push_back("NP-BY-ACCIDENT");
            }
            for (int card = 0; card < 5; card++){
                if (on(m_places.card(card))){
                    if (m_setup.ignored_cards > 0){
                        m_setup.ignored_cards--;
                        return;
                    }
                    choose(std::to_string(card + 1));
                    return;
                }
            }
            for (int phantasm = 0; phantasm < m_setup.servants; phantasm++){
                if (on(m_places.phantasm(phantasm))){
                    choose("NP" + std::to_string(phantasm + 1));
                    return;
                }
            }
            return;
        case Screen::LOST:
            if (on(m_places.withdraw_yes())){
                done.push_back("REVIVED");
            }else if (on(m_places.withdraw().middle()) && --m_setup.lost_withdraws < 0){
                m_screen = Screen::GIVE_UP;
            }
            return;
        case Screen::GIVE_UP:
            if (on(m_places.withdraw_yes())){
                then(Screen::CLOSED, m_setup.slow_withdraw);
                m_screen = Screen::GIVEN_UP;
            }
            return;
        case Screen::CLOSED:
            if (on(m_places.withdraw_close())){
                done.push_back("withdrawn");
                m_screen = Screen::QUESTS;
            }
            return;
        case Screen::RESULT:
        case Screen::BOND_UP:
        case Screen::EXP:
            if (on(m_places.result_next())){
                if (m_screen == Screen::RESULT && m_setup.bond_up){
                    m_screen = Screen::BOND_UP;     //  at once, and the next tap takes it away
                    return;
                }
                then(m_screen == Screen::EXP ? Screen::DROPS : Screen::EXP, 1);
            }
            return;
        case Screen::DROPS:
            if (on(m_places.drops().middle())){
                m_screen = m_setup.reward ? Screen::REWARD : m_setup.essence ? Screen::ESSENCE : Screen::FRIEND;
            }
            return;
        case Screen::REWARD:
            if (on(m_places.result_next())){
                done.push_back("reward");
                if (m_story_only){
                    quests();
                }else{
                    m_screen = Screen::FRIEND;
                }
            }
            return;
        case Screen::ESSENCE:
            if (on(m_places.essence_details_close())){
                done.push_back("essence");
                m_screen = Screen::FRIEND;
            }
            return;
        case Screen::FRIEND:
            if (on(m_places.friend_request_no())){
                quests();
                m_screen = m_setup.entries_after && m_setup.entries <= 0 ? Screen::NO_ENTRIES : m_setup.repeat ? Screen::AGAIN : Screen::QUESTS;
            }
            return;
        case Screen::NO_ENTRIES:
            if (on(m_places.pods_gone_close())){
                m_screen = Screen::QUESTS;
            }
            return;
        case Screen::RETRY:
            if (on(m_places.retry().middle())){
                done.push_back("retry");
                if (m_fruit_lost){
                    m_fruit_lost = false;
                    m_screen = Screen::AP_ASKED;
                    m_fruit_at = clock + m_setup.slow_fruit;
                }else if (clock < m_outage_until){
                    m_screen = Screen::QUESTS;
                    m_lost_at = clock + 40;
                }else{
                    supports();
                }
            }
            return;
        case Screen::AGAIN:
            if (on(m_places.repeat().middle(), 100)){
                begin(true);
            }else if (on(m_places.repeat_no())){
                done.push_back("close");
                m_quests_at = clock;
                m_screen = Screen::QUESTS;
            }
            return;
        case Screen::GIVEN_UP:
        case Screen::MOVES:
        case Screen::FULL:
        case Screen::CHOSEN:
        case Screen::TIRED:
        case Screen::NOTHING:
            return;
        }
    }

private:
    Area support(int row) const{ return m_places.support(400 + 330 * row); }
    //  The supports of the class that is shown.
    const std::vector<std::string>& list() const{
        const auto iter = m_setup.classes.find(m_class);
        return iter == m_setup.classes.end() ? m_setup.supports : iter->second;
    }
    int pages() const{ return std::max(1, ((int)list().size() + 2) / 3); }
    //  The quest is done: the list has the next one, after a while.
    void quests(){
        m_before = m_floor;
        m_floor = std::min(m_floor + 1, m_setup.floors.empty() ? 0 : m_setup.floors.size() - 1);
        m_quests_at = clock;
        m_screen = Screen::QUESTS;
    }
    size_t shown_floor() const{ return clock < m_quests_at + m_setup.slow_floor ? m_before : m_floor; }
    void after_story(){
        m_skip = false;
        if (m_story_only){
            m_screen = m_setup.reward ? Screen::REWARD : Screen::QUESTS;
            if (!m_setup.reward){
                quests();
            }
        }else{
            battle();
        }
    }
    int master() const{ return m_places.battle_menu().middle().x; }

    //  Something moves, and then comes a screen.
    void then(Screen screen, double seconds){
        m_screen = Screen::MOVES;
        m_next = screen;
        m_next_at = clock + seconds;
    }
    void animate(){
        if ((m_screen == Screen::MOVES || m_screen == Screen::GIVEN_UP) && clock >= m_next_at){
            m_screen = m_next;
        }
        if (m_fruit_at > 0 && clock >= m_fruit_at){
            m_fruit_at = 0;
            begin(m_again);
        }
        if (m_lost_at > 0 && clock >= m_lost_at){
            m_lost_at = 0;
            m_fruit_lost = m_screen == Screen::AP_ASKED;
            m_screen = Screen::RETRY;
        }
        if (m_screen == Screen::STORY && m_setup.story > 0 && clock >= m_story_at + m_setup.story){
            after_story();
        }
        if (m_screen == Screen::CHOSEN){
            if (m_setup.lost_support > 0 && !m_lost_support){
                if (clock >= m_chosen_at + m_setup.lost_support){
                    m_screen = Screen::CHOSEN_RETRY;
                }
            }else if (clock >= m_chosen_at + m_setup.slow_support){
                m_lost_support = false;
                if (m_again){
                    battle();
                }else if (m_setup.slow_party > 0){
                    then(Screen::PARTY, m_setup.slow_party);
                }else{
                    m_screen = Screen::PARTY;
                }
            }
        }
    }
    void begin(bool again){
        m_again = again;
        if (m_ap <= 0){
            m_down = false;
            then(Screen::AP, m_setup.slow_ap);
        }else if (m_setup.room <= 0){
            m_screen = Screen::FULL;
        }else if (m_setup.entries <= 0){
            m_screen = Screen::NO_ENTRIES;
        }else if (m_setup.lost_connection){
            m_setup.lost_connection = false;
            m_screen = Screen::RETRY;
        }else if (m_setup.question || m_setup.message){
            m_screen = m_setup.question ? Screen::ASKED : Screen::MESSAGE;
        }else{
            m_story_only = !m_setup.floors.empty() && m_setup.floors[m_floor].find("story: ") == 0;
            if (m_story_only){
                m_screen = Screen::STORY;
                m_story_at = clock;
            }else if (m_setup.alone){
                m_screen = Screen::PARTY;
            }else{
                supports();
            }
        }
    }
    void supports(){
        m_page = 0;
        m_list_at = clock;
        m_screen = Screen::SUPPORTS;
    }
    void ask_fruit(Fruit fruit){
        if (m_setup.fruits[fruit] > 0){
            m_fruit = fruit;
            m_screen = Screen::AP_ASKED;
        }
    }
    void battle(){
        m_ap--;
        m_setup.room--;
        m_setup.entries--;
        m_wave = 0;
        m_turn = 0;
        m_who = {0, 1, 2};
        m_used.clear();
        m_health = m_setup.health;
        then(Screen::BATTLE, m_setup.loading);
        done.push_back("battle");
    }
    void ask(const std::string& name, int skill){
        if (m_setup.asks_before){
            m_skill = name;
            m_asked = skill;
            m_screen = Screen::QUESTION;
        }else{
            use(name, skill, m_setup.asks_target.count(skill) != 0);
        }
    }
    void use(const std::string& name, int skill, bool asks){
        m_used.insert(skill);
        if (asks){
            m_skill = name;
            m_screen = Screen::WINDOW;
        }else{
            done.push_back(name);
            then(Screen::BATTLE, 2);
        }
    }
    void choose(const std::string& card){
        if (std::find(m_chosen.begin(), m_chosen.end(), card) != m_chosen.end()){
            return;
        }
        m_chosen.push_back(card);
        if (m_chosen.size() < 3){
            return;
        }
        done.push_back(m_chosen[0] + "+" + m_chosen[1] + "+" + m_chosen[2]);
        if (m_setup.lose || m_losses-- > 0){
            then(Screen::LOST, 5);
            return;
        }
        if (++m_turn >= m_setup.turns[(size_t)m_wave]){
            m_turn = 0;
            m_wave++;
        }
        then((size_t)m_wave >= m_setup.turns.size() ? Screen::RESULT : Screen::BATTLE, 6 + m_setup.long_move);
        m_setup.long_move = 0;
    }

    GameSetup m_setup;
    const Layout m_layout;
    const Places m_places;
    const Pictures& m_pictures;
    const QImage m_ground;
    const QImage m_dark;
    const QImage m_black;       //  with more black at its sides than the phone has

    Screen m_screen;
    Screen m_next = Screen::QUESTS;
    double m_next_at = 0;
    double m_fruit_at = 0;
    double m_lost_at = 0;
    bool m_fruit_lost = false;
    double m_outage_until = 0;
    double m_story_at = 0;
    double m_chosen_at = 0;
    bool m_lost_support = false;
    int m_ap;
    int m_view;
    std::array<double, 3> m_health;
    int m_losses;
    SupportClass m_class = SupportClass::AS_IT_IS;
    std::vector<std::string> m_written;     //  on the last picture
    std::vector<std::string> m_levels;      //  and of the Noble Phantasms
    size_t m_floor = 0;
    size_t m_before = 0;
    double m_quests_at = -1000;
    bool m_story_only = false;
    bool m_again = false;
    bool m_down = false;
    Fruit m_fruit = Fruit::BRONZE;
    int m_page = 0;
    double m_list_at = 0;
    int m_party = 2;
    bool m_skip = false;
    int m_asked = 0;
    int m_wave = 0;
    int m_turn = 0;
    std::array<int, 3> m_who{0, 1, 2};      //  the Servants on the field; from 3 on they come from the bench
    int m_from = -1;
    int m_to = -1;
    std::set<int> m_used;
    std::string m_skill;
    std::vector<std::string> m_chosen;
};


class Checks{
public:
    void operator()(bool ok, const std::string& what){
        if (!ok){
            m_failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        return m_failures.empty() ? UnitTestResult(true) : UnitTestResult(m_failures);
    }

private:
    std::string m_failures;
};

SkillCommand command_of(const std::string& text){
    SkillCommand ret;
    std::string error;
    if (!SkillCommand::parse(text, ret, error)){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, error);
    }
    return ret;
}

//  A quest that is played with some setting, and what happens in the game.
struct QuestCase{
    const char* what;
    std::function<void(GameSetup&)> setup;
    std::function<void(QuestSettings&)> settings;
    std::string should;
    bool good;
    const char* why;
    MadeUpGame::Screen start = MadeUpGame::Screen::QUESTS;
};
void play_cases(Checks& check, const std::vector<QuestCase>& cases, const QSize& phone = QSize(1280, 720)){
    for (const QuestCase& one : cases){
        GameSetup setup;
        setup.width = phone.width();
        setup.height = phone.height();
        setup.ap_battles = 9;
        setup.turns = {1};
        one.setup(setup);
        MadeUpGame game(setup, one.start);
        QuestSettings settings;
        one.settings(settings);
        const Ending ending = QuestBot(game, game.pictures(), settings, nullptr).run();
        const std::string what = std::string(one.what) + " (" + std::to_string(phone.width()) + " x " + std::to_string(phone.height()) + ")";
        check(game.all() == one.should, what + "\n    is:     " + game.all() + "\n    should: " + one.should);
        check(ending.good == one.good && ending.why.find(one.why) == 0, what + ", the end: " + ending.why);
        check(ending.good || !game.kept.empty() || ending.why.find("The support that was wished for") == 0, what + ": no picture was kept");
        for (const char* never : {"QUARTZ", "REVIVED", "COMMAND-SPELL", "TOO-SOON", "NP-BY-ACCIDENT", "OLD-FLOOR"}){
            check(!game.did(never), what + ": " + never);
        }
    }
}
using G = GameSetup;
using Q = QuestSettings;


//  ---- The tests

class Test_Command : public UnitTest{
public:
    Test_Command()
        : UnitTest("AIPlaysAll::FateGrandOrder - the skill command and the card priority")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const SkillCommand command = command_of("ab2j[Ch2A]4n1,0,#,t2x13e(12)56,\n #,g[Ch3C]hMo1");
        check(command.waves() == 3 && !command.empty(), "three waves, with a space and a new line in the text");
        const std::vector<Action>& first = command.at(0, 0);
        check(first.size() == 4, "4 and n1 are one attack");
        if (first.size() == 4){
            check(first[0].kind == Action::Kind::SKILL && first[0].which == 0 && first[0].targets.empty(), "a");
            check(first[1].which == 1 && first[1].targets == std::vector<Target>{Target::SECOND}, "b2");
            check(first[2].kind == Action::Kind::MASTER_SKILL && first[2].targets == std::vector<Target>{Target::TWO_A}, "j[Ch2A]");
            check(first[3].kind == Action::Kind::ATTACK && first[3].phantasms == std::vector<int>{0} && first[3].cards_first == 1, "4n1");
        }
        check(command.at(0, 1).size() == 1 && command.at(0, 2).empty() && command.at(9, 9).empty(), "0, and nothing beyond the text");
        const std::vector<Action>& second = command.at(1, 0);
        check(
            second.size() == 4 && second[0].kind == Action::Kind::ENEMY && second[0].which == 1 &&
            second[1].kind == Action::Kind::ORDER_CHANGE && second[1].which == 0 && second[1].other == 2 &&
            second[2].targets == std::vector<Target>{Target::FIRST, Target::SECOND} &&
            second[3].phantasms == std::vector<int>{1, 2},
            "an enemy, an Order Change, two targets and two Noble Phantasms"
        );
        const std::vector<Action>& third = command.at(2, 0);
        check(
            third.size() == 3 && third[0].targets == std::vector<Target>{Target::THREE_C} &&
            third[1].targets == std::vector<Target>{Target::TRANSFORM} && third[2].kind == Action::Kind::COMMAND_SPELL,
            "a choice of three, a transformation and a Command Spell"
        );
        check(command_of("").empty() && command_of(",#,").empty(), "nothing to do");
        for (const char* wrong : {"z", "a[Ch2A", "a[Ch9]", "b(12", "b(9)", "x1", "x14", "t", "t4", "n3", "n1n2", "a,#,A"}){
            SkillCommand unused;
            std::string error;
            check(!SkillCommand::parse(wrong, unused, error) && !error.empty(), std::string("this is no command: ") + wrong);
        }

        const std::array<Card, 5> hand{
            Card{CardType::QUICK, Affinity::RESIST, false}, Card{CardType::ARTS, Affinity::NORMAL, false},
            Card{CardType::UNKNOWN, Affinity::NORMAL, true}, Card{CardType::BUSTER, Affinity::WEAK, false},
            Card{CardType::UNKNOWN, Affinity::NORMAL, false},
        };
        check(CardPriority().order(hand, 0, 0) == std::vector<int>{3, 1, 0, 4, 2}, "effective first, a stunned card last");
        CardPriority priority;
        std::string error;
        check(CardPriority::parse("RQ, wa, wb, wq, a, b, q, rb, ra\n\nWB,WA,WQ,A,B,Q,RA,RB,RQ", priority, error), "two waves: " + error);
        check(
            priority.order(hand, 0, 0)[0] == 0 && priority.order(hand, 1, 0)[0] == 3 && priority.order(hand, 7, 0) == priority.order(hand, 1, 0),
            "each wave has its own order, and the last one goes on"
        );
        for (size_t turn : {1, 2, 9}){
            check(
                priority.order(hand, 0, turn) == priority.order(hand, 0, 0) && priority.order(hand, 1, turn) == priority.order(hand, 1, 0),
                "a line without a semicolon is for every turn, as it was before there were any"
            );
        }
        const std::string QUICK = "RQ, WA, WB, WQ, A, B, Q, RB, RA";
        const std::string USUAL = "WB, WA, WQ, B, A, Q, RB, RA, RQ";
        const std::string ARTS = "A, WA, WB, WQ, B, Q, RB, RA, RQ";
        check(CardPriority::parse(QUICK + " ;" + USUAL + ";" + ARTS + "\n" + ARTS + ";\t" + QUICK, priority, error), "a part for each turn: " + error);
        check(
            priority.order(hand, 0, 0)[0] == 0 && priority.order(hand, 0, 1)[0] == 3 && priority.order(hand, 0, 2)[0] == 1 && priority.order(hand, 0, 8)[0] == 1,
            "three turns of the first wave, and the last one goes on"
        );
        check(
            priority.order(hand, 1, 0)[0] == 1 && priority.order(hand, 1, 1)[0] == 0 && priority.order(hand, 5, 0)[0] == 1 && priority.order(hand, 5, 5)[0] == 0,
            "the last wave goes on with its turns"
        );
        check(CardPriority::parse(" \n", priority, error) && priority.order(hand, 0, 0)[0] == 3, "no text is the usual order");
        for (const auto& [wrong, where] : {
            std::pair<std::string, const char*>{"WB", "wave 1: "},
            {"WB, WA, WQ, B, A, Q, RB, RA, XQ", "wave 1: \"XQ\""},
            {"WB, WA, WQ, B, A, Q, RB, RA, B", "wave 1: \"B\""},
            {"WB, WA, WQ, B, A, Q, RB, RA, R", "wave 1: \"R\""},
            {USUAL + "\n" + USUAL + "; WB, WA", "wave 2, turn 2: "},
            {USUAL + "; WB, WA, WQ, B, A, Q, RB, RA, X", "wave 1, turn 2: \"X\""},
            {USUAL + ";", "wave 1, turn 2: no cards"},
            {";" + USUAL, "wave 1, turn 1: no cards"},
            {";", "wave 1, turn 1: no cards"},
            {USUAL + ", " + USUAL, "wave 1: "},
        }){
            check(!CardPriority::parse(wrong, priority, error) && error.find(where) == 0, "this is no card priority: " + wrong + " (" + error + ")");
        }

        std::vector<int> numbers;
        check(parse_numbers("3, 1 3", 3, numbers, error) && numbers == std::vector<int>{2, 0}, "the skills 3 and 1");
        check(parse_numbers("25", 5, numbers, error) && numbers == std::vector<int>{1, 4}, "the append skills 2 and 5");
        check(parse_numbers(" ", 3, numbers, error) && numbers.empty(), "no skill");
        for (const char* wrong : {"4", "0", "10", "a", "1;2", "-1"}){
            check(!parse_numbers(wrong, 3, numbers, error) && !error.empty(), std::string("this is no skill: ") + wrong);
        }
        for (const auto& [text, level] : {
            std::pair<const char*, int>{"Excalibur Lv.5", 5}, {"Gate of Skye Lv. 1", 1}, {"Lv.2", 2}, {"XLv3", 3}, {"LV: 4", 4}, {"Revolver Lv.S", 5}, {"lv.l", 1},
            {"Lv.90", 0}, {"Lv.6", 0}, {"Lv.0", 0}, {"Lv.", 0}, {"Lv", 0}, {"Olympia 5", 0}, {"v5", 0}, {"", 0},
        }){
            check(phantasm_level(text).value_or(0) == level, std::string("the level in \"") + text + "\"");
        }
        return check.result();
    }
};


class Test_Vision : public UnitTest{
public:
    Test_Vision()
        : UnitTest("AIPlaysAll::FateGrandOrder - where the game is, and the search for its marks")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Checks check;
        struct Phone{
            int width;
            int height;
            QRect game;
            int units;
            bool wide;
        };
        for (const Phone& phone : {
            Phone{2560, 1440, QRect(0, 0, 2560, 1440), 2560, false},
            Phone{1920, 1200, QRect(0, 60, 1920, 1080), 2560, false},       //  a tablet: borders above and below
            Phone{2208, 1768, QRect(0, 263, 2208, 1242), 2560, false},      //  a phone that is folded open
            Phone{2160, 1080, QRect(120, 0, 1920, 1080), 2560, false},      //  18:9 is still 16:9 with borders
            Phone{2400, 1080, QRect(0, 0, 2400, 1080), 3200, true},
            Phone{2520, 1080, QRect(0, 0, 2520, 1080), 3360, true},
            Phone{2640, 1080, QRect(60, 0, 2520, 1080), 3360, true},        //  wider than 21:9
        }){
            const Layout layout(phone.width, phone.height);
            check(
                layout.game() == phone.game && layout.width() == phone.units && layout.wide() == phone.wide,
                "the game on a phone of " + std::to_string(phone.width) + " x " + std::to_string(phone.height)
            );
        }
        const Layout strip(2400, 1080, 100, 0);
        check(strip.game() == QRect(100, 0, 2300, 1080) && strip.pixel(Place{0, 0}) == QPoint(100, 0), "beside a black strip");

        //  Every mark that is looked for is a file of FGA's list, in English at least.
        std::set<std::string> asked;
        for (Server server : {Server::EN, Server::JP, Server::CN, Server::TW, Server::KR}){
            const Pictures pictures(server, [&](const std::string& path){
                asked.insert(path);
                return made_up_source(path);
            });
            check(!pictures.get(Pic::REPEAT).empty(), "the picture of a version");
        }
        check(asked.count("En/repeat.png") && asked.count("Jp/repeat.png") && !Pictures(Server::JP, made_up_source).translated(Pic::REPEAT).empty() && asked.count("Kr/repeat.png"), "each version has its own words");
        for (const std::string& path : asked){
            check(is_picture_file(path), "not in the list: " + path);
        }
        check(support_servants().size() >= 20 && support_essences().size() >= 20, "supports to choose from");
        const Pictures& english = english_pictures();
        for (int width : {1280, 1584}){
            const Places places(Layout(width, 720), Server::EN);
            for (Fruit fruit : {Fruit::BRONZE, Fruit::COBALT, Fruit::SILVER, Fruit::GOLDEN}){
                check(std::abs(places.ap_fruit(fruit).y - 345) > 200, "a fruit is not where Saint Quartz is");
            }
        }
        check(!english.servant("Merlin").empty() && english.servant("Nobody").empty(), "the pictures of a support by name");

        //  Each mark is seen in its own place on a small and on a large phone, and nowhere else.
        for (const QSize& size : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080), QSize(2208, 1768)}){
            const Layout layout(size.width(), size.height());
            const Places places(layout, Server::EN);
            const std::string phone = " (" + std::to_string(size.width()) + " x " + std::to_string(size.height()) + ")";
            Drawing drawing(layout, empty_screen(layout, size.width(), size.height()));
            drawing.mark(english.get(Pic::BATTLE), places.battle_mark());
            drawing.mark(english.get(Pic::BUSTER), places.card_type(3));
            const Sight sight(drawing.picture(), layout);
            const std::optional<Seen> battle = sight.find(english.get(Pic::BATTLE), places.battle_mark());
            check(battle.has_value(), "the button Attack" + phone);
            if (battle){
                const Place middle = places.battle_mark().middle();
                check(std::abs(battle->area.middle().x - middle.x) <= 4 && std::abs(battle->area.middle().y - middle.y) <= 4, "and its place" + phone);
            }
            check(!sight.has(english.get(Pic::BATTLE), places.menu().moved(-900, 0)) && !sight.has(english.get(Pic::MENU), places.menu()), "not elsewhere" + phone);
            for (int card = 0; card < 5; card++){
                check(sight.has(english.get(Pic::BUSTER), places.card_type(card)) == (card == 3), "a card" + phone);
            }
            check(!sight.has(cv::Mat(), places.menu()) && !sight.has(english.get(Pic::MENU), Area{-500, -500, 20, 20}), "nothing in nothing" + phone);
        }

        //  The number of a wave is the same one with a cloud behind it, and another number is not.
        for (const QSize& size : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            const Layout layout(size.width(), size.height());
            const Area area = Places(layout, Server::EN).wave(2400);
            const auto sight_of = [&](int number, bool cloud){
                Drawing drawing(layout, empty_screen(layout, size.width(), size.height()));
                drawing.mark(wave_number(number, cloud), area);
                return Sight(drawing.picture(), layout);
            };
            const std::string phone = " (" + std::to_string(size.width()) + " x " + std::to_string(size.height()) + ")";
            for (int number = 1; number <= 3; number++){
                const cv::Mat clear = sight_of(number, false).cut(area);
                const Sight cloudy = sight_of(number, true);
                check(!cloudy.has(clear, area, 0.85) && cloudy.has_white(clear, area, 0.9), "a cloud behind number " + std::to_string(number) + phone);
                for (int other = 1; other <= 3; other++){
                    for (bool cloud : {false, true}){
                        check(other == number || !sight_of(other, cloud).has_white(clear, area, 0.7), "number " + std::to_string(other) + " is not number " + std::to_string(number) + phone);
                    }
                }
            }
            const Sight nothing(empty_screen(layout, size.width(), size.height()), layout);
            check(!nothing.has_white(nothing.cut(area), area, 0.5) && !nothing.has_white(cv::Mat(), area, 0.5), "nothing white" + phone);
        }

        const Layout layout(1280, 720);
        Drawing list(layout, empty_screen(layout, 1280, 720));
        for (int y : {200, 530, 860}){
            list.at(english.get(Pic::SUPPORT_SETUP), Place{2150, y});
        }
        const std::vector<Seen> rows = Sight(list.picture(), layout).find_all(english.get(Pic::SUPPORT_SETUP), Places(layout, Server::EN).support_setup());
        check(rows.size() == 3 && rows[0].area.y == 200 && rows[1].area.y == 530 && rows[2].area.y == 860, "all rows of a list, from top to bottom");

        //  The end of a line with a Noble Phantasm, on phones of three sizes: without what stands before and behind it.
        for (double unit : {0.5, 0.75, 1.}){
            for (int variant = 0; variant < 8; variant++){
                const bool yellow = (variant & 1) != 0;
                const bool arrow = (variant & 2) != 0;
                const bool high = (variant & 4) != 0;       //  then the line stands higher, and what it stands on ends below it
                QImage line((int)std::lround(888 * unit), (int)std::lround(104 * unit), QImage::Format_RGB32);
                line.fill(qRgb(80, 115, 170));
                const auto fill = [&](int x, int y, int width, int height, QRgb color){
                    for (int v = std::max(0, (int)std::lround(y * unit)); v < (int)std::lround((y + height) * unit); v++){
                        for (int h = (int)std::lround(x * unit); h < (int)std::lround((x + width) * unit); h++){
                            line.setPixel(h, v, color);
                        }
                    }
                };
                const auto letters = [&](const std::string& word, int x, int y, QRgb color){
                    const cv::Mat mark = sign(word);
                    for (int v = 0; v < mark.rows; v += 2){
                        for (int h = 0; h < mark.cols; h += 2){
                            fill(x + h * 2, y + v * 2, 4, 4, mark.at<uchar>(v, h) > 0 ? color : qRgb(20, 30, 70));
                        }
                    }
                };
                const int top = high ? 24 : 52;
                const QRgb color = yellow ? qRgb(240, 240, 30) : qRgb(235, 235, 235);
                letters("Merlin", 230, -14, qRgb(235, 235, 235));       //  what is left of the name of the Servant
                fill(172, top - 4, 40, 48, qRgb(230, 90, 30));          //  the card of the Noble Phantasm
                letters("Garden of", 232, top, color);
                letters("Avalon", 336, top, color);
                letters("Lv.3", 448, top, color);
                if (arrow){
                    fill(552, top, 40, 32, qRgb(240, 240, 235));
                    fill(556, top + 4, 32, 24, qRgb(240, 120, 40));
                }
                if (high){
                    fill(0, 88, 888, 16, qRgb(225, 235, 245));
                }
                const PhantasmLine seen = phantasm_line(line);
                const std::string what = "the level of a Noble Phantasm, " + std::to_string(variant) + " at " + std::to_string(unit) + ": ";
                check(seen.yellow == yellow, what + "yellow");
                check(read_written(seen.level, {"Lv.3"}, LEVEL_PIXELS, sign).size() == 1, what + "it is there");
                check(read_written(seen.level, {"Avalon", "Garden of", "Lv.4"}, LEVEL_PIXELS, sign).empty(), what + "and nothing else");
                int oranges = 0;
                for (int y = 0; y < seen.level.height(); y++){
                    for (int x = 0; x < seen.level.width(); x++){
                        const QRgb pixel = seen.level.pixel(x, y);
                        oranges += qRed(pixel) > 200 && qGreen(pixel) < 150 ? 1 : 0;
                    }
                }
                check(oranges == 0, what + "without the arrow");
            }
        }
        QImage no_line(444, 52, QImage::Format_RGB32);
        no_line.fill(qRgb(80, 115, 170));
        check(!phantasm_line(no_line).yellow && phantasm_line(no_line).level.isNull() && phantasm_line(QImage()).level.isNull(), "no Noble Phantasm");

        QImage dark(1000, 500, QImage::Format_RGB32);
        dark.fill(qRgb(0, 0, 0));
        check(!black_strips(dark), "a black picture says nothing about strips");
        for (int y = 0; y < 500; y++){
            for (int x = 40; x < 990; x++){
                dark.setPixel(x, y, qRgb(90, 90, 90));
            }
        }
        check(black_strips(dark) == std::make_pair(40, 10), "the strips at the sides");

        //  The folder: a file that is not the right one is never used, and the user's own comes first.
        QTemporaryDir folder;
        int downloads = 0;
        PictureFolder files(logger, scope, folder.path(), [&](const std::string&){
            downloads++;
            return std::string("something else");
        });
        bool refused = false;
        try{
            files("En/battle.png");
        }catch (const Exception&){
            refused = true;
        }
        check(refused && downloads == 1 && !QFile::exists(folder.path() + "/pictures/En/battle.png"), "a wrong download is not used and not kept");
        //  The right one is downloaded once.
        const QString kept = folder.path() + "/one.png";
        QImage one_picture(12, 8, QImage::Format_RGB32);
        one_picture.fill(qRgb(200, 100, 50));
        check(one_picture.save(kept), "a picture to download");
        QFile kept_file(kept);
        const QByteArray content = kept_file.open(QIODevice::ReadOnly) ? kept_file.readAll() : QByteArray();
        const std::string sha256 = QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex().toStdString();
        const std::vector<PictureFile> one_file{PictureFile{"En/one.png", sha256.c_str()}};
        for (int c = 0; c < 2; c++){
            PictureFolder once(logger, scope, folder.path(), [&](const std::string&){
                downloads++;
                return content.toStdString();
            }, one_file);
            check(once("En/one.png").size() == 1 && once("En/one.png")[0].cols == 12 && downloads == 2, "a picture that is there is not downloaded again");
        }
        downloads = 1;
        QDir().mkpath(files.own_folder() + "/servant/Somebody");
        QImage own(20, 10, QImage::Format_RGB32);
        own.fill(qRgb(10, 200, 30));
        check(own.save(files.own_folder() + "/repeat.png") && own.save(files.own_folder() + "/servant/Somebody/1.png"), "a picture is saved");
        check(own.save(files.own_folder() + "/servant/Somebody.png"), "another one is saved");
        const std::vector<cv::Mat> repeat = files("Jp/repeat.png");
        check(repeat.size() == 1 && repeat[0].cols == 20 && repeat[0].rows == 10 && downloads == 1, "the user's own picture, for each version");
        check(files("servant/Somebody").size() == 2 && files("servant/Nobody").empty(), "the user's own supports");
        return check.result();
    }
};


class Test_Quest : public UnitTest{
public:
    Test_Quest()
        : UnitTest("AIPlaysAll::FateGrandOrder - a quest is played on a phone that is made up")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto play = [&](MadeUpGame& game, const QuestSettings& settings) -> Ending{
            return QuestBot(game, game.pictures(), settings, nullptr).run();
        };
        const auto same = [&](const std::string& what, const std::string& is, const std::string& should){
            check(is == should, what + "\n    is:     " + is + "\n    should: " + should);
        };

        //  Two runs with a command: the support further down the list, the party, the story, a fruit in between.
        for (const QSize& size : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            GameSetup setup;
            setup.width = size.width();
            setup.height = size.height();
            setup.fruits = {{Fruit::BRONZE, 1}, {Fruit::GOLDEN, 1}};
            setup.turns = {1, 2};
            setup.supports = {"Waver", "Mash", "Skadi", "Merlin/Black Grail", "Merlin/Kaleidoscope", "Merlin/Kaleidoscope*"};
            setup.asks_target = {1, 101};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.command = command_of("ab2,#,k34,d6n1");
            settings.party = 7;
            settings.runs = 2;
            settings.fruits = {Fruit::BRONZE, Fruit::GOLDEN};
            settings.most_fruits = 5;
            settings.support.servants = game.pictures().servant("Merlin");
            settings.support.essences = game.pictures().essence("Kaleidoscope");
            settings.support.limit_broken = true;
            const Ending ending = play(game, settings);
            const std::string phone = " (" + std::to_string(size.width()) + " x " + std::to_string(size.height()) + ")";
            //  The cards are A, Q, B that is resisted, A that is effective and B: 4, 5, 1, 2, 3.
            const std::string battle = "battle a b2 4+5+1 k3 NP1+4+5 d 4+NP3+5";
            same(
                "two runs" + phone, game.all(),
                "scroll support:Merlin/Kaleidoscope* party7 skip " + battle + " bronze scroll support:Merlin/Kaleidoscope* " + battle
            );
            check(ending.good && ending.why == "All runs are done. (2 runs, 1 fruit)", "the end" + phone + ": " + ending.why);
        }

        //  The fruits that may be used, until there are none left. Never Saint Quartz.
        {
            GameSetup setup;
            setup.ap_battles = 0;
            setup.fruits = {{Fruit::BRONZE, 0}, {Fruit::COBALT, 1}, {Fruit::SILVER, 1}, {Fruit::GOLDEN, 2}};
            setup.turns = {1};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.fruits = {Fruit::BRONZE, Fruit::COBALT, Fruit::SILVER, Fruit::GOLDEN};
            settings.most_fruits = 9;
            const Ending ending = play(game, settings);
            same(
                "the fruits", game.all(),
                "cobalt support:Merlin party3 skip battle 4+5+1 silver support:Merlin battle 4+5+1 "
                "golden support:Merlin battle 4+5+1 golden support:Merlin battle 4+5+1"
            );
            check(ending.good && ending.why.find("used up") != std::string::npos, "the end without AP: " + ending.why);
        }
        {
            GameSetup setup;
            setup.ap_battles = 0;
            setup.fruits = {{Fruit::GOLDEN, 9}};
            setup.turns = {1};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.fruits = {Fruit::GOLDEN};
            settings.most_fruits = 1;
            settings.wait_for_ap = true;
            settings.runs = 3;
            const Ending ending = play(game, settings);
            same(
                "one fruit, and then the time", game.all(),
                "golden support:Merlin party3 skip battle 4+5+1 wait support:Merlin battle 4+5+1 wait support:Merlin battle 4+5+1"
            );
            check(ending.good && game.clock > 120, "the end after waiting for AP: " + ending.why);
        }
        {
            GameSetup setup;
            setup.ap_battles = 0;
            setup.fruits = {{Fruit::GOLDEN, 9}};
            MadeUpGame game(setup);
            const Ending ending = play(game, QuestSettings());
            check(game.done.empty() && ending.good, "no fruit is taken that was not asked for: " + game.all());
        }

        //  Fruits that are used up while others are left, and a game that takes its time.
        {
            GameSetup setup;
            setup.ap_battles = 0;
            setup.fruits = {{Fruit::GOLDEN, 1}, {Fruit::COBALT, 5}};
            setup.slow_fruit = 40;
            setup.turns = {1};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.fruits = {Fruit::GOLDEN, Fruit::SILVER};
            settings.most_fruits = 9;
            const Ending ending = play(game, settings);
            same("a fruit that is used up", game.all(), "golden support:Merlin party3 skip battle 4+5+1");
            check(ending.good && ending.why == "The AP are used up, and the fruits that may be used as well. (1 run, 1 fruit)", "one fruit: " + ending.why);
        }

        //  A dangerous enemy: it is aimed at, and the Noble Phantasms are used. The skills when they are ready.
        {
            GameSetup setup;
            setup.width = 1584;
            setup.turns = {2};
            setup.danger = 1;
            setup.servants = 2;
            setup.asks_target = {2, 3};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.skills = Use::ALWAYS;
            settings.skill_target = Target::THIRD;
            settings.runs = 1;
            const Ending ending = play(game, settings);
            same(
                "ready skills", game.all(),
                "support:Merlin party3 skip battle aim2 a b c8 d8 e f NP1+NP2+4 NP1+NP2+4"
            );
            check(ending.good, "the end: " + ending.why);
        }
        //  A skill asks for a target that the command does not give: its window is closed.
        {
            GameSetup setup;
            setup.turns = {1};
            setup.asks_target = {0};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.command = command_of("ab");
            settings.runs = 1;
            play(game, settings);
            same("a target that is missing", game.all(), "support:Merlin party3 skip battle closed b 4+5+1");
        }
        //  Taps on the cards that are lost: back, and the same turn again without its skills.
        {
            GameSetup setup;
            setup.turns = {1, 1};
            setup.ignored_cards = 2;
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.command = command_of("a,#,b");
            settings.runs = 1;
            const Ending ending = play(game, settings);
            same("lost taps", game.all(), "support:Merlin party3 skip battle a back 4+5+1 b 4+5+1");
            check(ending.good, "the end after lost taps: " + ending.why);
        }

        //  The support: not there, and then the first one or the end.
        for (bool first : {true, false}){
            GameSetup setup;
            setup.turns = {1};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.support.servants = game.pictures().servant("Oberon");
            settings.support.refreshes = 1;
            settings.support.first_after_all = first;
            settings.runs = 1;
            const Ending ending = play(game, settings);
            check(ending.good == first, "a support that is not in the list: " + ending.why);
            std::string scrolls;
            for (int c = 0; c < 10; c++){
                scrolls += "scroll ";
            }
            same(
                "the support", game.all(),
                scrolls + "refresh " + scrolls.substr(0, scrolls.size() - 1) + (first ? " support:Merlin party3 skip battle 4+5+1" : "")
            );
        }

        //  A Servant without a Craft Essence is not what is meant, and a Grand Servant has them somewhere else.
        for (const char* essence : {"", "Black Grail", "Kaleidoscope"}){
            GameSetup setup;
            setup.width = 1584;
            setup.turns = {1};
            setup.supports = {"Merlin/", "Waver//Black Grail*", "Merlin//Black Grail", "Merlin//Black Grail*", "Merlin/Kaleidoscope*"};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.support.servants = game.pictures().servant("Merlin");
            if (*essence){
                settings.support.essences = game.pictures().essence(essence);
                settings.support.limit_broken = true;
            }
            settings.runs = 1;
            play(game, settings);
            const std::string wanted = !*essence ? "support:Merlin//Black Grail" : "scroll support:Merlin/" + std::string(*essence == 'B' ? "/" : "") + essence + "*";
            same("a Grand Servant", game.all(), wanted + " party3 skip battle 4+5+1");
        }

        //  A lost battle. The window with the question comes late or not at once, and so does the end.
        for (bool withdraw : {false, true}){
            for (double slow : {0., 1.5, 7.}){
                GameSetup setup;
                setup.ap_battles = 9;
                setup.lose = true;
                setup.repeat = false;
                setup.slow_withdraw = slow;
                setup.lost_withdraws = slow > 0 ? 2 : 0;
                MadeUpGame game(setup);
                QuestSettings settings;
                settings.withdraw = withdraw;
                int lost = 0;
                const Ending ending = QuestBot(game, game.pictures(), settings, [&](Event event){ lost += event == Event::WITHDRAWAL ? 1 : 0; }).run();
                const std::string battle = "support:Merlin party3 skip battle 4+5+1";
                same("a lost battle", game.all(), withdraw ? battle + " withdrawn " + battle + " withdrawn " + battle : battle);
                check(!ending.good && ending.why.find(withdraw ? "The battle was lost three times" : "The battle was lost.") == 0, "a lost battle is no good end: " + ending.why);
                check(lost == (withdraw ? 3 : 1), "lost battles: " + std::to_string(lost));
            }
        }

        //  Windows that come late, and a start on another screen than the quests.
        using Start = MadeUpGame::Screen;
        struct Beginning{
            const char* what;
            Start screen;
            const char* should;
        };
        for (const Beginning& one : {
            Beginning{"the party", Start::PARTY, "party3 skip battle 4+5+1"},
            Beginning{"the story", Start::STORY, "skip battle 4+5+1"},
            Beginning{"the AP", Start::AP, "golden support:Merlin party3 skip battle 4+5+1"},
            Beginning{"the cards", Start::CARDS, "back 4+5+1"},
        }){
            GameSetup setup;
            setup.fruits = {{Fruit::GOLDEN, 1}};
            setup.turns = {1};
            setup.lost_starts = 1;
            MadeUpGame game(setup, one.screen);
            QuestSettings settings;
            settings.fruits = {Fruit::GOLDEN};
            settings.most_fruits = 1;
            settings.runs = 1;
            const Ending ending = play(game, settings);
            same(std::string("started on ") + one.what, game.all(), one.should);
            check(ending.good, std::string("the end after a start on ") + one.what + ": " + ending.why);
        }
        {
            GameSetup setup;
            setup.ap_battles = 0;
            setup.fruits = {{Fruit::GOLDEN, 1}};
            setup.slow_ap = 6;
            setup.turns = {1};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.fruits = {Fruit::GOLDEN};
            settings.most_fruits = 1;
            const Ending ending = play(game, settings);
            same("a late window with the AP", game.all(), "golden support:Merlin party3 skip battle 4+5+1");
            check(ending.good, "the end after a late window: " + ending.why);
        }

        //  The question before each skill, when the first one of the command cannot be used.
        {
            GameSetup setup;
            setup.turns = {1};
            setup.asks_before = true;
            setup.asks_target = {1};
            setup.used = 0;
            MadeUpGame game(setup, Start::BATTLE);
            QuestSettings settings;
            settings.command = command_of("ab3j");
            settings.runs = 1;
            play(game, settings);
            same("the question before a skill", game.all(), "not-ready b3 j 4+5+1");
        }

        //  Battles that do not get further: a dark field is no window, and a phone that does not do what it is told ends the run.
        {
            GameSetup setup;
            setup.dark = true;
            setup.turns = {1};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.command = command_of("ab");
            settings.runs = 1;
            const Ending ending = play(game, settings);
            same("a dark field", game.all(), "support:Merlin party3 skip battle a b 4+5+1");
            check(ending.good, "the end on a dark field: " + ending.why);
        }
        for (bool dead : {true, false}){
            GameSetup setup;
            setup.servants = 2;
            setup.dead = dead;
            setup.ignored_cards = 1000;
            MadeUpGame game(setup, Start::BATTLE);
            const Ending ending = play(game, QuestSettings());
            check(!ending.good && !game.kept.empty() && game.clock < 700, "a phone that does nothing: " + ending.why);
            check(!game.did("NP-BY-ACCIDENT"), "nothing is touched beside the cards: " + game.all());
        }

        //  The settings and the stops of the page, each once.
        struct Option{
            const char* what;
            GameSetup setup;
            std::function<void(QuestSettings&)> settings;
            std::string should;
            bool good;
            const char* why;
        };
        const auto with = [](const auto& change){
            GameSetup ret;
            ret.ap_battles = 9;
            ret.turns = {1};
            change(ret);
            return ret;
        };
        std::string ten_scrolls;
        for (int c = 0; c < 10; c++){
            ten_scrolls += "scroll ";
        }
        for (const Option& one : {
            Option{
                "only friends", with([](G& g){ g.supports = {"Merlin", "Waver", "Merlin"}; g.friends = {1, 2}; }),
                [&](Q& q){ q.support.friends_only = true; q.support.servants = english_pictures().servant("Merlin"); q.runs = 1; },
                "support:Merlin party3 skip battle 4+5+1", true, "All runs are done. (1 run, 0 fruits)"
            },
            Option{
                "no friend who fits", with([](G& g){ g.friends = {1}; }),
                [&](Q& q){ q.support.friends_only = true; q.support.servants = english_pictures().servant("Merlin"); q.support.first_after_all = false; q.support.refreshes = 1; },
                ten_scrolls + "refresh " + ten_scrolls.substr(0, ten_scrolls.size() - 1), false, "The support that was wished for is not in the list."
            },
            Option{
                "the filter", with([](G&){}), [](Q& q){ q.support.filter = SupportClass::CASTER; q.runs = 1; },
                "casters support:Merlin party3 skip battle 4+5+1", true, "All runs are done."
            },
            Option{
                "an Order Change", with([](G& g){ g.order_change = true; }),
                [](Q& q){ q.command = command_of("abcx13"); q.skills = Use::ALWAYS; q.runs = 1; },
                "support:Merlin party3 skip battle a b c x13 a b c d e f g h i 4+5+1", true, "All runs are done."
            },
            Option{
                "a Command Spell", with([](G& g){ g.spells = 3; }), [](Q& q){ q.command = command_of("o25"); q.runs = 1; },
                "support:Merlin party3 skip battle o2 NP2+4+5", true, "All runs are done."
            },
            Option{
                "no Command Spell", with([](G&){}), [](Q& q){ q.command = command_of("o25"); },
                "support:Merlin party3 skip battle", false, "The command asks for a Command Spell, and there is none."
            },
            Option{
                "a Craft Essence", with([](G& g){ g.essence = true; }), [](Q& q){ q.stop_at_essence = true; },
                "support:Merlin party3 skip battle 4+5+1", true, "A Craft Essence was the reward. (1 run"
            },
            Option{
                "a reward", with([](G& g){ g.reward = true; }), [](Q& q){ q.stop_at_reward = true; },
                "support:Merlin party3 skip battle 4+5+1", true, "The quest gave the reward of its first clear. (1 run"
            },
            Option{
                "past a reward", with([](G& g){ g.reward = true; }), [](Q& q){ q.runs = 1; },
                "support:Merlin party3 skip battle 4+5+1 reward", true, "All runs are done."
            },
            Option{
                "past a Craft Essence", with([](G& g){ g.essence = true; }), [](Q& q){ q.runs = 1; },
                "support:Merlin party3 skip battle 4+5+1 essence", true, "All runs are done."
            },
            Option{
                "a full inventory", with([](G& g){ g.room = 1; }), [](Q&){},
                "support:Merlin party3 skip battle 4+5+1", true, "The inventory is full: sell or use something first. (1 run"
            },
            Option{
                "entries that are used up", with([](G& g){ g.entries = 1; }), [](Q&){},
                "support:Merlin party3 skip battle 4+5+1", true, "The entries of today are used up. (1 run"
            },
            Option{
                "entries that are used up after the battle", with([](G& g){ g.entries = 1; g.entries_after = true; }), [](Q&){},
                "support:Merlin party3 skip battle 4+5+1", true, "The entries of today are used up. (1 run"
            },
            Option{
                "a lost connection", with([](G& g){ g.lost_connection = true; }), [](Q& q){ q.runs = 1; },
                "retry support:Merlin party3 skip battle 4+5+1", true, "All runs are done."
            },
            Option{
                "a quest that starts late", with([](G& g){ g.lost_quests = 3; }), [](Q& q){ q.runs = 1; },
                "quest quest quest support:Merlin party3 skip battle 4+5+1", true, "All runs are done."
            },
            Option{
                "a server that is away", with([](G& g){ g.outage = 150; }), [](Q& q){ q.runs = 1; },
                "retry retry retry retry support:Merlin party3 skip battle 4+5+1", true, "All runs are done."
            },
            Option{
                "a connection that is lost after a fruit",
                with([](G& g){ g.ap_battles = 0; g.fruits = {{Fruit::GOLDEN, 1}}; g.lost_fruit = 30; g.slow_fruit = 45; }),
                [](Q& q){ q.fruits = {Fruit::GOLDEN}; q.most_fruits = 5; q.runs = 1; },
                "golden retry support:Merlin party3 skip battle 4+5+1", true, "All runs are done. (1 run, 1 fruit)"
            },
            Option{
                "a tap on the party that is lost", with([](G& g){ g.lost_parties = 1; }), [](Q& q){ q.party = 7; q.runs = 1; },
                "support:Merlin party7 skip battle 4+5+1", true, "All runs are done."
            },
            Option{
                "a party that comes late", with([](G& g){ g.slow_party = 14; }), [](Q& q){ q.party = 7; q.runs = 1; },
                "support:Merlin party7 skip battle 4+5+1", true, "All runs are done."
            },
            Option{
                "a story that somebody reads", with([](G& g){ g.story = 400; }), [](Q& q){ q.skip_story = false; q.runs = 1; },
                "support:Merlin party3 battle 4+5+1", true, "All runs are done."
            },
        }){
            MadeUpGame game(one.setup);
            QuestSettings settings;
            one.settings(settings);
            const Ending ending = play(game, settings);
            same(one.what, game.all(), one.should);
            check(ending.good == one.good && ending.why.find(one.why) == 0, std::string(one.what) + ", the end: " + ending.why);
        }
        {
            GameSetup setup;
            setup.lost_quests = 1000;
            MadeUpGame game(setup);
            const Ending ending = play(game, QuestSettings());
            check(
                !ending.good && ending.why.find("The game does not get further than the quests.") == 0 && game.clock < 330 &&
                std::all_of(game.done.begin(), game.done.end(), [](const std::string& what){ return what == "quest"; }),
                "a quest that does not start: " + ending.why
            );
        }

        //  With "Repeat" the battle begins right after the support. The list is still there while the game asks the server,
        //  also behind the window of a lost connection, and nothing of the battle is touched because of that.
        for (const auto& [width, wished] : {std::pair{1280, true}, {1560, true}, {1280, false}}){
            for (const std::pair<double, double>& late : {std::pair{5., 1.}, {0., 10.8}, {0., 32.}}){
                GameSetup setup;
                setup.width = width;
                setup.ap_battles = 9;
                setup.turns = {1};
                setup.lost_support = late.first;
                setup.slow_support = late.second;
                setup.loading = 0.5;
                MadeUpGame game(setup);
                QuestSettings settings;
                if (wished){
                    settings.support.servants = game.pictures().servant("Merlin");
                    settings.support.first_after_all = false;
                }
                settings.runs = 2;
                const Ending ending = play(game, settings);
                const std::string support = late.first > 0 ? "support:Merlin retry " : "support:Merlin ";
                const std::string what = "a slow answer after the support (" + std::to_string(width) + ", " + std::to_string(late.second) + ")";
                same(what, game.all(), support + "party3 skip battle 4+5+1 " + support + "battle 4+5+1");
                check(ending.good && game.clock < 110 + 2 * (late.first + late.second), what + ": " + ending.why + " after " + std::to_string(game.clock) + " seconds");
            }
        }
        {
            MadeUpGame game(GameSetup(), Start::NOTHING);
            const Ending ending = play(game, QuestSettings());
            check(!ending.good && game.done.empty() && game.kept.size() == 2 && game.clock < 330, "a screen that is not known: " + ending.why);
        }

        //  An edge of the first turn that is only dark is taken for a strip of the phone. It is seen that it is none, and
        //  the skills that were used are still known as such.
        {
            GameSetup setup;
            setup.width = 1584;
            setup.edge = 4;
            setup.turns = {2};
            MadeUpGame game(setup, Start::BATTLE);
            QuestSettings settings;
            settings.skills = Use::ALWAYS;
            settings.runs = 1;
            play(game, settings);
            same("a dark edge", game.all(), "a b c d e f g h i 4+5+1 4+5+1");
        }

        //  A phone that keeps a black strip beside its camera: the game is found, also when it starts in a battle, and
        //  it stays where it is when the moves are dark or take long.
        for (int strip : {0, 70}){
            for (int used : {-1, 1}){
                GameSetup setup;
                setup.width = 1584;
                setup.strip = strip;
                setup.turns = {1, 2};
                setup.long_move = 45;
                setup.used = used;
                setup.dark_moves = true;
                MadeUpGame game(setup, used < 0 ? MadeUpGame::Screen::QUESTS : MadeUpGame::Screen::BATTLE);
                QuestSettings settings;
                settings.command = command_of("a,#,e,h");
                settings.runs = 1;
                const Ending ending = play(game, settings);
                same(
                    "beside a black strip of " + std::to_string(strip), game.all(),
                    std::string(used < 0 ? "support:Merlin party3 skip battle " : "") + "a 4+5+1 e 4+5+1 h 4+5+1"
                );
                check(ending.good, "the end beside a black strip: " + ending.why);
            }
        }
        return check.result();
    }
};


//  The settings that came later than the first ones: the cards of each turn, the end after a run or in a battle, and Command Spells.
class Test_Battle : public UnitTest{
public:
    Test_Battle()
        : UnitTest("AIPlaysAll::FateGrandOrder - the cards of each turn, a stop when it is asked for, and Command Spells for the HP")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const std::string START = "support:Merlin party3 skip battle ";
        const auto priority = [](const std::string& text){
            CardPriority ret;
            std::string error;
            if (!CardPriority::parse(text, ret, error)){
                throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, error);
            }
            return ret;
        };
        using Start = MadeUpGame::Screen;
        play_cases(check, {
            //  The cards are A, Q, B that is resisted, A that is effective and B.
            QuestCase{
                "an order for each turn", [](G& g){ g.turns = {3, 2}; },
                [&](Q& q){ q.runs = 1; q.priority = priority("WB, WA, WQ, B, A, Q, RB, RA, RQ; Q, B, A, WB, WA, WQ, RB, RA, RQ\nRB, A, Q, B, WB, WA, WQ, RA, RQ"); },
                START + "4+5+1 2+5+1 2+5+1 3+1+2 3+1+2", true, "All runs are done."
            },
            QuestCase{
                "a stop at the second wave", [](G& g){ g.turns = {2, 2}; },
                [](Q& q){ q.pause_wave = 2; q.command = command_of("a,b,#,c"); },
                START + "a 4+5+1 b 4+5+1", true, "Wave 2, turn 1: the program stops here, as you asked, and the battle is open on the phone. (0 runs"
            },
            QuestCase{
                "a stop at the second turn", [](G& g){ g.turns = {2, 2}; },
                [](Q& q){ q.pause_wave = 1; q.pause_turn = 2; q.command = command_of("a,b,#,c"); },
                START + "a 4+5+1", true, "Wave 1, turn 2: "
            },
            QuestCase{
                "a stop at a turn that does not come", [](G& g){ g.turns = {1, 1}; },
                [](Q& q){ q.pause_wave = 1; q.pause_turn = 2; q.runs = 1; },
                START + "4+5+1 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "a stop at the first turn, started in a battle", [](G&){}, [](Q& q){ q.pause_wave = 1; q.command = command_of("a"); },
                "", true, "Wave 1, turn 1: ", Start::BATTLE
            },
            QuestCase{
                "a higher bond", [](G& g){ g.bond_up = true; }, [](Q& q){ q.stop_at_bond = true; },
                START + "4+5+1", true, "The bond level of a Servant went up. (1 run"
            },
            QuestCase{
                "past a higher bond", [](G& g){ g.bond_up = true; }, [](Q& q){ q.runs = 1; },
                START + "4+5+1", true, "All runs are done."
            },
            QuestCase{
                "a bond that does not go up", [](G&){}, [](Q& q){ q.stop_at_bond = true; q.runs = 2; },
                START + "4+5+1 support:Merlin battle 4+5+1", true, "All runs are done."
            },
        });

        //  A raid: one wave that takes more turns, with clouds that pass behind its number.
        for (const QSize& phone : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            play_cases(check, {
                QuestCase{
                    "one wave with four turns, and clouds", [](G& g){ g.turns = {4}; g.clouds = true; },
                    [](Q& q){ q.runs = 1; q.command = command_of("a,b,c,d"); },
                    START + "a 4+5+1 b 4+5+1 c 4+5+1 d 4+5+1", true, "All runs are done."
                },
                QuestCase{
                    "two waves, and clouds", [](G& g){ g.turns = {2, 3}; g.clouds = true; },
                    [](Q& q){ q.runs = 1; q.command = command_of("a,b,#,c,d,e"); },
                    START + "a 4+5+1 b 4+5+1 c 4+5+1 d 4+5+1 e 4+5+1", true, "All runs are done."
                },
            }, phone);
        }
        //  A command that waits for a wave that does not come: the program says so, once.
        for (const auto& [command, turns, said] : {
            std::tuple<std::string, std::vector<int>, bool>{"a,#,b", {3}, true},
            {"a,#,b", {1, 3}, false},
            {"a,b", {3}, false},
            {"", {3}, false},
        }){
            GameSetup setup;
            setup.ap_battles = 9;
            setup.turns = turns;
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.runs = 2;
            settings.command = command_of(command);
            const Ending ending = QuestBot(game, game.pictures(), settings, nullptr).run();
            const std::string hint = "has nothing for turn 2 of wave 1";
            const size_t at = game.logged.find(hint);
            check(
                ending.good && (at != std::string::npos) == said && (!said || game.logged.find(hint, at + 1) == std::string::npos),
                "what waits for the next wave, \"" + command + "\" with " + std::to_string(turns.size()) + " waves: " + ending.why
            );
        }

        //  The button "Stop after this run", at any moment.
        for (const auto& [seconds, should, why] : {
            std::tuple<double, std::string, const char*>{0, "", "Stopped after the run, as you asked. (0 runs"},
            {5, START + "4+5+1", "Stopped after the run, as you asked. (1 run"},
            {30, START + "4+5+1", "Stopped after the run, as you asked. (1 run"},
        }){
            for (bool repeat : {true, false}){
                GameSetup setup;
                setup.ap_battles = 9;
                setup.turns = {1};
                setup.repeat = repeat;
                MadeUpGame game(setup);
                QuestSettings settings;
                settings.stop_asked = [&, after = seconds]{ return game.clock >= after; };
                const Ending ending = QuestBot(game, game.pictures(), settings, nullptr).run();
                check(ending.good && ending.why.find(why) == 0 && game.all() == should, "stop after " + std::to_string(seconds) + " seconds: " + ending.why + " " + game.all());
            }
        }
        for (double seconds : {1., 20.}){
            GameSetup setup;
            setup.ap_battles = 0;
            setup.fruits = {{Fruit::GOLDEN, 9}};
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.wait_for_ap = true;
            settings.fruits = {Fruit::GOLDEN};
            settings.most_fruits = seconds < 2 ? 9 : 0;
            settings.stop_asked = [&]{ return game.clock >= seconds; };
            const Ending ending = QuestBot(game, game.pictures(), settings, nullptr).run();
            check(ending.good && game.clock < seconds + 6 && !game.did("golden"), "stop before the AP are restored: " + ending.why + " " + game.all() + " after " + std::to_string(game.clock));
        }

        //  Command Spells for the HP, on phones of three shapes.
        for (const QSize& phone : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            play_cases(check, {
                QuestCase{
                    "the HP of the second Servant", [](G& g){ g.spells = 3; g.health = {1, 0.2, 0.6}; g.turns = {1, 1}; },
                    [](Q& q){ q.heals = 3; q.command = command_of("a,#,b"); q.runs = 1; },
                    START + "heal2 a 4+5+1 b 4+5+1", true, "All runs are done."
                },
            }, phone);
        }
        const auto low = [](G& g){ g.spells = 3; g.health = {0.25, 0.1, 1}; g.turns = {1, 1, 1}; };
        play_cases(check, {
            QuestCase{
                "the weakest one first", low, [](Q& q){ q.heals = 3; q.runs = 1; },
                START + "heal2 4+5+1 heal1 4+5+1 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "not more than so many", low, [](Q& q){ q.heals = 1; q.runs = 1; },
                START + "heal2 4+5+1 4+5+1 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "not more than so many in all runs together", [](G& g){ g.spells = 3; g.health = {0.1, 1, 1}; }, [](Q& q){ q.heals = 2; q.runs = 3; },
                START + "heal1 4+5+1 support:Merlin battle heal1 4+5+1 support:Merlin battle 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "none when they are not asked for", low, [](Q& q){ q.runs = 1; },
                START + "4+5+1 4+5+1 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "HP that are high enough", low, [](Q& q){ q.heals = 3; q.heal_below = 8; q.runs = 1; },
                START + "4+5+1 4+5+1 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "no Command Spell left", [&](G& g){ low(g); g.spells = 1; }, [](Q& q){ q.heals = 3; q.runs = 1; },
                START + "heal2 4+5+1 4+5+1 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "with two Servants", [](G& g){ g.spells = 1; g.health = {1, 0.1, 1}; g.servants = 2; }, [](Q& q){ q.heals = 1; q.runs = 1; },
                START + "heal8 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "the lines in another order", [&](G& g){ low(g); g.spell_lines = {{"NP", 700}, {"HP", 950}}; }, [](Q& q){ q.heals = 1; q.runs = 1; },
                START + "heal2 4+5+1 4+5+1 4+5+1", true, "All runs are done."
            },
            //  A window that is not what it should be: nothing is used, and the battle is left as it is.
            QuestCase{
                "a window without HP", [&](G& g){ low(g); g.spell_lines = {{"Fill a Servant's NP", 700}}; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (no line speaks of HP)"
            },
            QuestCase{
                "a window without words", [&](G& g){ low(g); g.spell_lines = {}; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (no line speaks of HP)"
            },
            QuestCase{
                "a line with both", [&](G& g){ low(g); g.spell_lines = {{"HP and NP of all", 480}}; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (no line speaks of HP)"
            },
            QuestCase{
                "two lines with HP", [&](G& g){ low(g); g.spell_lines = {{"HP", 400}, {"HP of all", 900}}; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (more than one line speaks of HP)"
            },
            QuestCase{
                "HP beside NP", [&](G& g){ low(g); g.spell_lines = {{"HP", 650}, {"NP", 700}}; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (the lines with HP and NP are too close together)"
            },
            QuestCase{
                "a question about NP", [&](G& g){ low(g); g.spell_question = "Fill the NP?"; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (the question does not speak of HP)"
            },
            QuestCase{
                "a question that cannot be read", [&](G& g){ low(g); g.spell_question = "???"; }, [](Q& q){ q.heals = 1; },
                START.substr(0, START.size() - 1), false, "The window of the Command Spells is not as the program expects it (the question does not speak of HP)"
            },
            //  A lost battle: the window that offers to go on for Command Spells or Saint Quartz is only left.
            QuestCase{
                "a lost battle, with Command Spells", [](G& g){ g.spells = 3; g.losses = 1; g.repeat = false; }, [](Q& q){ q.heals = 3; q.withdraw = true; q.runs = 1; },
                START + "4+5+1 withdrawn " + START + "4+5+1", true, "All runs are done."
            },
        });

        //  Stop, at any moment of a run with all of it: the program ends at once, and never in another way.
        for (int second = 1; second < 60; second += 2){
            GameSetup setup;
            low(setup);
            setup.supports = {"Waver@1:123:2", "Merlin@5:123:1", "Merlin@5:123:12", "Merlin@5:123:12"};
            setup.friends = {3};
            setup.cancel_at = second;
            MadeUpGame game(setup);
            QuestSettings settings;
            settings.heals = 3;
            settings.support.filter = SupportClass::CASTER;
            settings.support.next_filters = {SupportClass::EXTRA};
            settings.support.phantasm_level = 5;
            settings.support.skills = {0, 1, 2};
            settings.support.appends = {1};
            settings.support.friends_only = true;
            bool stopped = false;
            std::string end = "it went on";
            try{
                end = QuestBot(game, game.pictures(), settings, nullptr).run().why;
            }catch (const OperationCancelledException&){
                stopped = true;
            }
            check(stopped && game.clock < second + 2, "stopped after " + std::to_string(second) + " seconds: " + end + " at " + std::to_string(game.clock));
        }
        return check.result();
    }
};


class Test_Supports : public UnitTest{
public:
    Test_Supports()
        : UnitTest("AIPlaysAll::FateGrandOrder - the classes and the levels of the supports")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const std::string BATTLE = " party3 skip battle 4+5+1";
        //  A list is looked through to its end: ten swipes.
        const auto to_the_end = [](const std::string& each_page){
            std::string ret = each_page;
            for (int c = 0; c < 10; c++){
                ret += (ret.empty() ? "scroll" : " scroll") + (each_page.empty() ? std::string() : " " + each_page);
            }
            return ret;
        };
        const auto merlin = [](Q& q){ q.support.servants = english_pictures().servant("Merlin"); q.runs = 1; };
        const auto best = [&](Q& q){
            merlin(q);
            q.support.phantasm_level = 5;
            q.support.skills = {0, 2};
            q.support.appends = {1, 4};
        };
        for (const QSize& phone : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            play_cases(check, {
                QuestCase{
                    "all the levels",
                    [](G& g){ g.supports = {"Merlin@4:123:12345", "Merlin@5:12:12345", "Merlin@5:123:1234", "Waver@5:123:12345", "Merlin@5:13:25"}; },
                    best, "view1 view2 view0 scroll view1 view2 view0 support:Merlin@5:13:25" + BATTLE, true, "All runs are done."
                },
            }, phone);
        }
        play_cases(check, {
            QuestCase{
                "the second of two who could fit", [](G& g){ g.supports = {"Merlin@5:123:", "Merlin@5:123:12345"}; }, best,
                "view1 view2 view0 support:Merlin@5:123:12345" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "only the Noble Phantasm, of anybody", [](G& g){ g.supports = {"Merlin@1::", "Mash", "Waver@3::", "Skadi@5::"}; }, [](Q& q){ q.support.phantasm_level = 3; q.runs = 1; },
                "support:Waver@3::" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "a list that shows the append skills at first", [](G& g){ g.view = 1; g.supports = {"Merlin@1:1:123", "Merlin@1:123:"}; },
                [&](Q& q){ merlin(q); q.support.skills = {0, 1, 2}; },
                "view2 view0 support:Merlin@1:123:" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "a list that shows both at first", [](G& g){ g.view = 2; g.supports = {"Merlin@1:1:123", "Merlin@1:123:"}; },
                [&](Q& q){ merlin(q); q.support.skills = {0, 1, 2}; },
                "view0 support:Merlin@1:123:" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "a button that does nothing", [](G& g){ g.one_view = true; g.supports = {"Merlin@5:123:12345"}; },
                [&](Q& q){ merlin(q); q.support.appends = {0}; q.support.refreshes = 0; q.support.first_after_all = false; },
                to_the_end("view0 view0 view0"), false, "The support that was wished for is not in the list."
            },
            QuestCase{
                "levels that cannot be seen", [](G& g){ g.supports = {"Merlin"}; },
                [&](Q& q){ merlin(q); q.support.skills = {0}; q.support.refreshes = 0; },
                to_the_end("view1 view2 view0") + " support:Merlin" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "a level that cannot be read", [](G& g){ g.supports = {"Merlin"}; },
                [&](Q& q){ merlin(q); q.support.phantasm_level = 2; q.support.refreshes = 0; q.support.first_after_all = false; },
                to_the_end(""), false, "The support that was wished for is not in the list."
            },

            QuestCase{
                "a second and a third class", [](G& g){ g.classes = {{SupportClass::CASTER, {"Waver"}}, {SupportClass::EXTRA, {"Mash", "Waver"}}, {SupportClass::MIX, {"Waver", "Merlin"}}}; },
                [&](Q& q){ merlin(q); q.support.filter = SupportClass::CASTER; q.support.next_filters = {SupportClass::EXTRA, SupportClass::MIX}; },
                "casters " + to_the_end("") + " extras " + to_the_end("") + " mix support:Merlin" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "in no class, also after an update of the list", [](G& g){ g.classes = {{SupportClass::CASTER, {"Waver"}}, {SupportClass::EXTRA, {"Mash"}}}; },
                [&](Q& q){ merlin(q); q.support.refreshes = 1; q.support.filter = SupportClass::CASTER; q.support.next_filters = {SupportClass::AS_IT_IS, SupportClass::EXTRA}; },
                "casters " + to_the_end("") + " extras " + to_the_end("") + " refresh casters " + to_the_end("") + " extras " + to_the_end("") +
                " casters support:Waver" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "in no class, and then the end", [](G& g){ g.classes = {{SupportClass::CASTER, {"Waver"}}, {SupportClass::EXTRA, {}}}; },
                [&](Q& q){ merlin(q); q.support.refreshes = 0; q.support.first_after_all = false; q.support.filter = SupportClass::CASTER; q.support.next_filters = {SupportClass::EXTRA}; },
                "casters " + to_the_end("") + " extras " + to_the_end(""), false, "The support that was wished for is not in the list."
            },
            QuestCase{
                "the same class twice", [](G& g){ g.classes = {{SupportClass::CASTER, {"Waver"}}}; },
                [&](Q& q){ merlin(q); q.support.refreshes = 0; q.support.filter = SupportClass::CASTER; q.support.next_filters = {SupportClass::CASTER, SupportClass::CASTER}; },
                "casters " + to_the_end("") + " support:Waver" + BATTLE, true, "All runs are done."
            },
            QuestCase{
                "a class without anybody, and no wish", [](G& g){ g.classes = {{SupportClass::CASTER, {}}, {SupportClass::EXTRA, {"Waver"}}}; },
                [](Q& q){ q.runs = 1; q.support.filter = SupportClass::CASTER; q.support.next_filters = {SupportClass::EXTRA}; },
                "casters extras support:Waver" + BATTLE, true, "All runs are done."
            },
        });

        //  A game with eleven classes instead of ten: they are at other places, and the list is known as fast.
        for (const QSize& phone : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            double seconds[2]{};
            for (int eleven = 0; eleven < 2; eleven++){
                GameSetup setup;
                setup.width = phone.width();
                setup.height = phone.height();
                setup.turns = {1};
                setup.eleven = eleven == 1;
                setup.classes = {{SupportClass::CASTER, {}}, {SupportClass::EXTRA, {}}, {SupportClass::MIX, {"Waver"}}};
                MadeUpGame game(setup);
                QuestSettings settings;
                settings.runs = 1;
                settings.support.filter = SupportClass::CASTER;
                settings.support.next_filters = {SupportClass::EXTRA, SupportClass::MIX};
                const Ending ending = QuestBot(game, game.pictures(), settings, nullptr).run();
                seconds[eleven] = game.clock;
                check(
                    ending.good && game.all() == "casters extras mix support:Waver" + BATTLE,
                    std::string(eleven == 1 ? "eleven" : "ten") + " classes (" + std::to_string(phone.width()) + " x " + std::to_string(phone.height()) + "): " + ending.why + " " + game.all()
                );
            }
            check(seconds[1] < seconds[0] + 5, "eleven classes take " + std::to_string(seconds[1]) + " seconds, and ten " + std::to_string(seconds[0]));
        }
        return check.result();
    }
};


class Test_Tower : public UnitTest{
public:
    Test_Tower()
        : UnitTest("AIPlaysAll::FateGrandOrder - the floors of a tower, and quests without a battle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        using Start = MadeUpGame::Screen;
        const std::string FIGHT = " skip battle 4+5+1 ";
        const char* const TOP = "The quest at the top of the list is still the one that was just done: there is no new one. (";
        const auto tower = [](G& g){ g.floors = {"Floor 1", "Floor 2", "Floor 3"}; g.repeat = false; };
        const auto next = [](Q& q){ q.play = Play::NEXT; };
        const auto stories = [](Q& q){ q.play = Play::STORIES; };
        for (const QSize& phone : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            play_cases(check, {
                QuestCase{
                    "three floors, with two parties", [&](G& g){ tower(g); g.reward = true; g.slow_floor = 5; }, [&](Q& q){ next(q); q.party = 4; q.parties = 2; },
                    "[Floor 1] support:Merlin party4" + FIGHT + "reward [Floor 2] support:Merlin party5" + FIGHT + "reward [Floor 3] support:Merlin party4" + FIGHT + "reward",
                    true, "The quest at the top of the list is still the one that was just done: there is no new one. (3 runs"
                },
                QuestCase{
                    "quests that are only a story", [](G& g){ g.floors = {"story: One", "story: Two"}; }, stories,
                    "[story: One] skip [story: Two] skip", true, "The quest at the top of the list is still the one that was just done: there is no new one. (2 runs"
                },
            }, phone);
        }
        play_cases(check, {
            QuestCase{
                "the question to repeat a floor", [&](G& g){ tower(g); g.repeat = true; }, [&](Q& q){ next(q); q.runs = 2; },
                "[Floor 1] support:Merlin party3" + FIGHT + "close [Floor 2] support:Merlin party3" + FIGHT + "close", true, "All runs are done. (2 runs"
            },
            QuestCase{
                "a list that comes out of the dark", [&](G& g){ tower(g); g.fade = 4; g.half_name = 5; }, next,
                "[Floor 1] support:Merlin party3" + FIGHT + "[Floor 2] support:Merlin party3" + FIGHT + "[Floor 3] support:Merlin party3 skip battle 4+5+1", true, TOP
            },
            QuestCase{
                "the same quest with parties that take turns", [](G& g){ g.repeat = true; }, [](Q& q){ q.party = 4; q.parties = 2; q.runs = 3; },
                "support:Merlin party4" + FIGHT + "close support:Merlin party5" + FIGHT + "close support:Merlin party4" + FIGHT + "close", true, "All runs are done. (3 runs"
            },
            QuestCase{
                "a tower without supports", [&](G& g){ tower(g); g.alone = true; }, [&](Q& q){ next(q); q.runs = 2; },
                "[Floor 1] party3" + FIGHT + "[Floor 2] party3 skip battle 4+5+1", true, "All runs are done."
            },
            QuestCase{
                "a floor that is only a story", [&](G& g){ tower(g); g.floors[1] = "story: Floor 2"; g.reward = true; }, next,
                "[Floor 1] support:Merlin party3" + FIGHT + "reward [story: Floor 2] skip reward [Floor 3] support:Merlin party3" + FIGHT + "reward", true, TOP
            },
            QuestCase{
                "a floor that is lost first", [&](G& g){ tower(g); g.losses = 1; }, [&](Q& q){ next(q); q.withdraw = true; q.party = 6; q.parties = 3; q.runs = 2; },
                "[Floor 1] support:Merlin party6" + FIGHT + "withdrawn [Floor 1] support:Merlin party6" + FIGHT + "[Floor 2] support:Merlin party7 skip battle 4+5+1",
                true, "All runs are done. (2 runs"
            },
            QuestCase{
                "a party that is tired", [&](G& g){ tower(g); g.tired = {5}; }, [&](Q& q){ next(q); q.party = 4; q.parties = 2; },
                "[Floor 1] support:Merlin party4" + FIGHT + "[Floor 2] support:Merlin tired5", false, "The battle does not begin with this party."
            },
            QuestCase{
                "a stop when it is asked for", tower, [&](Q& q){ next(q); q.stop_asked = []{ return true; }; },
                "", true, "Stopped after the run, as you asked. (0 runs"
            },
            //  Whatever the game asks before a quest could cost something, and is not answered.
            QuestCase{"a question before a floor", [&](G& g){ tower(g); g.question = true; }, next, "[Floor 1]", false, "The game asks something before the quest begins"},
            QuestCase{"a question before a story", [](G& g){ g.floors = {"story: One"}; g.question = true; }, stories, "[story: One]", false, "The game asks something before the quest begins"},
            QuestCase{"a message before a floor", [&](G& g){ tower(g); g.message = true; }, next, "[Floor 1]", false, "The quest does not begin: the game shows a message."},

            QuestCase{
                "a story, and then a quest with a battle", [](G& g){ g.floors = {"story: One", "Floor 2"}; }, stories,
                "[story: One] skip [Floor 2]", true, "The quest at the top of the list has a battle: the program stops before it begins. (1 run"
            },
            QuestCase{
                "a story, and then a quest with a party", [](G& g){ g.floors = {"story: One", "Floor 2"}; g.alone = true; }, stories,
                "[story: One] skip [Floor 2]", true, "The quest at the top of the list has a battle: the program stops before it begins. (1 run"
            },
            QuestCase{"a battle in place of a story", [](G&){}, stories, "", false, "A battle began, and this is for quests without one", Start::BATTLE},
            QuestCase{
                "a story that somebody reads", [](G& g){ g.floors = {"story: One", "story: Two"}; g.story = 40; }, [&](Q& q){ stories(q); q.skip_story = false; },
                "[story: One] [story: Two]", true, TOP
            },
            QuestCase{
                "stories with a reward", [](G& g){ g.floors = {"story: One", "story: Two"}; g.reward = true; }, stories,
                "[story: One] skip reward [story: Two] skip reward", true, TOP
            },
            QuestCase{
                "no AP for a story", [](G& g){ g.floors = {"story: One"}; g.ap_battles = 0; g.fruits = {{Fruit::GOLDEN, 1}}; },
                [&](Q& q){ stories(q); q.fruits = {Fruit::GOLDEN}; q.most_fruits = 5; }, "[story: One]", true, "The AP are used up. For quests without a battle the program takes no fruit. (0 runs"
            },
        });
        return check.result();
    }
};


class Test_Page : public UnitTest{
public:
    Test_Page()
        : UnitTest("AIPlaysAll::FateGrandOrder - the settings of Farm a Quest, also those of an older build")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        //  As the build of 26 December 2026 wrote them.
        const char* const OLD = R"json({
            "SERVER": "jp", "RUNS": 12, "COMMAND": "abc1d4,#,f5,#,g3hi6", "PHANTASMS": "always", "SKILLS": "danger", "SKILL_TARGET": "3", "AIM": false,
            "PRIORITY": "WB, WA, WQ, B, A, Q, RB, RA, RQ\nQ, WB, WA, WQ, B, A, RB, RA, RQ", "PARTY": 7, "WITHDRAW": true, "SUPPORT_CLASS": "caster",
            "SERVANT": "Merlin", "OWN_SERVANT": "servant_1", "ESSENCE": "Kaleidoscope", "OWN_ESSENCE": "ce_1", "LIMIT_BROKEN": true, "FRIENDS_ONLY": true,
            "REFRESHES": 8, "FIRST_AFTER_ALL": false, "BRONZE": true, "COBALT": true, "SILVER": false, "GOLDEN": true, "MOST_FRUITS": 20, "WAIT_FOR_AP": true,
            "SKIP_STORY": false, "STOP_AT_ESSENCE": true, "STOP_AT_REWARD": true
        })json";
        const auto now = [](const ComputerProgramInstance& page){ return page.to_json(); };
        const JsonValue old = parse_json(OLD);
        const std::unique_ptr<ComputerProgramInstance> page = make_farm_quest();
        page->load_json(old);
        check(page->check_validity().empty(), "settings of an older build: " + page->check_validity());
        const JsonValue kept = now(*page);
        const JsonObject* settings = kept.to_object();
        check(settings != nullptr, "the settings are written");
        if (settings == nullptr){
            return check.result();
        }
        for (const auto& [key, value] : *old.to_object()){
            const JsonValue* is = settings->get_value(key);
            check(is != nullptr && is->dump() == value.dump(), "the setting " + key + " of an older build is " + (is == nullptr ? std::string("gone") : is->dump()));
        }
        for (const auto& [key, value] : {
            std::pair<const char*, const char*>{"PLAY", "\"same\""}, {"HEALS", "0"}, {"PAUSE_WAVE", "0"}, {"PAUSE_TURN", "1"}, {"PARTIES", "1"},
            {"SUPPORT_CLASS_2", "\"none\""}, {"SUPPORT_CLASS_3", "\"none\""}, {"PHANTASM_LEVEL", "1"}, {"SKILL_LEVELS", "\"\""}, {"APPEND_LEVELS", "\"\""}, {"STOP_AT_BOND", "false"},
        }){
            const JsonValue* is = settings->get_value(key);
            check(is != nullptr && is->dump() == value, std::string("the new setting ") + key + " changes nothing: " + (is == nullptr ? std::string("gone") : is->dump()));
        }
        const JsonValue* button = settings->get_value("STOP_AFTER_RUN");
        check(button == nullptr || button->is_null(), "a button is no setting");

        //  What is wrong is said before anything is started.
        for (const auto& [wrong, why] : {
            std::pair<const char*, const char*>{R"({"COMMAND": "z"})", "Skill command: "},
            {R"({"PRIORITY": "WB, WA, WQ, B, A, Q, RB, RA, RQ; B"})", "Card priority: wave 1, turn 2: "},
            {R"({"SKILL_LEVELS": "4"})", "Skills at level 10: "},
            {R"({"APPEND_LEVELS": "1, 6"})", "Append skills at level 10: "},
            {R"({"PARTIES": 2})", "Parties that take turns: give the number"},
            {R"({"PARTIES": 3, "PARTY": 14})", "Parties that take turns: there is no party"},
            {R"({"SUPPORT_CLASS_3": "extra"})", "Second class: "},
        }){
            const std::unique_ptr<ComputerProgramInstance> other = make_farm_quest();
            other->load_json(parse_json(wrong));
            const std::string said = other->check_validity();
            check(said.find(why) == 0, std::string(wrong) + ": " + said);
        }
        for (const char* right : {
            R"({"PARTIES": 3, "PARTY": 13})", R"({"SUPPORT_CLASS": "caster", "SUPPORT_CLASS_3": "extra"})", R"({"SKILL_LEVELS": "123", "APPEND_LEVELS": "5, 2"})",
        }){
            const std::unique_ptr<ComputerProgramInstance> other = make_farm_quest();
            other->load_json(parse_json(right));
            check(other->check_validity().empty(), std::string(right) + ": " + other->check_validity());
        }
        return check.result();
    }
};


//  Where the game shows what was summoned.
Area summon_result(const Layout& layout){
    return layout.middle(Area{-1100, 300, 2200, 800});
}

//  A phone with a few screens after each other, for the summons and the lottery.
class Slides : public PhoneGame::Host{
public:
    struct Slide{
        std::vector<std::pair<Pic, Area>> marks;
        Place button;                   //  a tap here goes on to the next one
        int taps = 1;
    };
    //  pace: how many seconds a picture of the phone takes.
    explicit Slides(std::vector<Slide> slides, bool changes = true, bool upright = false, double pace = 0.3)
        : pictures(english_pictures())
        , m_ground(empty_screen(layout(), 1280, 720))
        , m_changes(changes)
        , m_upright(upright)
        , m_pace(pace)
        , m_slides(slides.begin(), slides.end())
    {}
    static Layout layout(){ return Layout(1280, 720); }
    static Places places(){ return Places(layout(), Server::EN); }

    const Pictures& pictures;
    double clock = 0;
    int taps = 0;

    virtual double now() override{ return clock; }
    virtual void wait(int msec) override{
        clock += msec / 1000.;
        if (clock > 5000){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The bot goes on forever.");
        }
    }
    virtual void log(const QString&, Color) override{}
    virtual QImage picture() override{
        clock += m_pace;
        const Layout phone = layout();
        Drawing drawing(phone, m_ground);
        //  What was won: something else each time, or always the same.
        drawing.mark(made_up("won " + std::to_string(m_changes ? taps : 0), 100, 60), summon_result(phone));
        if (!m_slides.empty()){
            for (const auto& [pic, area] : m_slides.front().marks){
                drawing.mark(pictures.get(pic), area);
            }
        }
        return m_upright ? drawing.picture().transformed(QTransform().rotate(90)) : drawing.picture();
    }
    virtual std::vector<PhoneGame::TextLine> read(const QImage&) override{ return {}; }
    using Host::tap;
    virtual void tap(int x, int y, int) override{
        taps++;
        if (m_slides.size() > 1){
            const QPoint at = layout().pixel(m_slides.front().button);
            if (std::abs(x - at.x()) <= 30 && std::abs(y - at.y()) <= 30 && --m_slides.front().taps <= 0){
                m_slides.pop_front();
            }
        }
    }
    virtual void swipe(int, int, int, int, int) override{}
    virtual void back() override{}
    virtual void start_app(const QString&) override{}
    virtual void stop_app(const QString&) override{}
    virtual void keep_picture(const QImage&, const QString&) override{}

private:
    const QImage m_ground;
    const bool m_changes;
    const bool m_upright;
    const double m_pace;
    std::deque<Slide> m_slides;
};


struct SummonSetup{
    int points = 1000;                  //  how many summons they are enough for
    int room = 1000;                    //  how many fit
    bool free_one = false;              //  the first page has the free summon of the day
    int strip = 0;
    double window = 0.5;                //  seconds until the window with OK is there
    double answer = 1;                  //  and until the summon begins after it
    int lost_taps = 0;                  //  the first ones do not come through
    int retry_after = -1;               //  after so many summons the connection is lost
    int quartz_after = -1;              //  after so many, somebody opens the result of another summon
    bool same = false;                  //  each result looks the same
    bool moves = false;                 //  and what is behind it is never still
};

//  The page of the Friend Point summon.
class MadeUpSummons : public PhoneGame::Host{
public:
    enum class Screen{ FIRST, WINDOW, MOVES, RESULT, FULL, RETRY };

    explicit MadeUpSummons(SummonSetup setup)
        : pictures(english_pictures())
        , m_setup(setup)
        , m_layout(1584, 720, setup.strip, 0)
        , m_places(m_layout, Server::EN)
        , m_ground(empty_screen(m_layout, 1584, 720))
        , m_dark(empty_screen(m_layout, 1584, 720, 30))
    {}

    const Pictures& pictures;
    double clock = 0;
    int summons = 0;
    int quartz = 0;
    int menu = 0;
    int retries = 0;

    virtual double now() override{ return clock; }
    virtual void wait(int msec) override{
        clock += msec / 1000.;
        if (clock > 5000){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The bot goes on forever.");
        }
    }
    virtual void log(const QString&, Color) override{}
    virtual std::vector<PhoneGame::TextLine> read(const QImage&) override{ return {}; }
    virtual void swipe(int, int, int, int, int) override{}
    virtual void back() override{}
    virtual void start_app(const QString&) override{}
    virtual void stop_app(const QString&) override{}
    virtual void keep_picture(const QImage&, const QString&) override{}

    virtual QImage picture() override{
        clock += 0.3;
        animate();
        const bool over = m_screen == Screen::WINDOW || m_screen == Screen::FULL || m_screen == Screen::RETRY;
        Drawing drawing(m_layout, over ? m_dark : m_ground);
        const auto mark = [&](Pic pic, const Area& area){ drawing.mark(pictures.get(pic), area); };
        if (m_screen == Screen::MOVES){
            return drawing.picture();
        }
        drawing.fill(m_places.summon_points(), over ? (m_other ? 28 : 52) : (m_other ? 60 : 156));
        drawing.fill(m_places.summon_quartz(), over ? (m_other ? 52 : 28) : (m_other ? 156 : 60));
        if (m_page == Screen::RESULT){
            if (m_setup.moves){
                drawing.mark(made_up("behind it " + std::to_string((int)clock), 550, 200), summon_result(m_layout));
            }
            drawing.mark(made_up("won " + std::to_string(m_setup.same ? 0 : summons), 400, 160), summon_result(m_layout));
            mark(Pic::SUMMON_AGAIN, m_places.summon_again());
        }else{
            mark(Pic::MENU, m_places.menu());
            if (!over){
                mark(Pic::FRIEND_SUMMON, m_setup.free_one ? m_places.summon_free() : m_places.summon_ten());
            }
        }
        if (m_screen == Screen::FULL){
            mark(Pic::INVENTORY_FULL, m_places.inventory_full());
        }else if (m_screen == Screen::RETRY){
            mark(Pic::RETRY, m_places.retry());
        }
        return drawing.picture();
    }

    using Host::tap;
    virtual void tap(int x, int y, int) override{
        clock += 0.1;
        animate();
        const auto on = [&](const Place& place){
            const QPoint at = m_layout.pixel(place);
            return std::abs(x - at.x()) <= 25 && std::abs(y - at.y()) <= 25;
        };
        if (m_next != m_screen){
            return;             //  something moves
        }
        switch (m_screen){
        case Screen::FIRST:
        case Screen::RESULT:
            if (on(m_places.summon_skip()) && m_screen == Screen::FIRST){
                menu++;
            }else if (on(m_page == Screen::RESULT ? m_places.summon_again_button() : m_setup.free_one ? m_places.summon_free_button() : m_places.summon_ten_button())){
                if (m_setup.lost_taps > 0){
                    m_setup.lost_taps--;
                }else if (m_other){
                    quartz++;
                }else if (summons >= m_setup.room){
                    then(Screen::FULL, m_setup.window);
                }else if (summons < m_setup.points){
                    then(Screen::WINDOW, m_setup.window);
                }
            }
            return;
        case Screen::WINDOW:
            if (on(m_page == Screen::FIRST && m_setup.free_one ? m_places.summon_free_ok() : m_places.summon_ok())){
                if (summons == m_setup.retry_after){
                    m_setup.retry_after = -1;
                    then(Screen::RETRY, 2);
                }else{
                    m_screen = m_page;          //  the window closes, and then it takes a while
                    then(Screen::MOVES, m_setup.answer);
                }
            }
            return;
        case Screen::RETRY:
            if (on(m_places.retry().middle())){
                retries++;
                m_screen = m_page;
                then(Screen::MOVES, m_setup.answer);
            }
            return;
        case Screen::MOVES:
        case Screen::FULL:
            return;
        }
    }

private:
    void then(Screen screen, double seconds){
        m_next = screen;
        m_next_at = clock + seconds;
    }
    void animate(){
        if (m_next == m_screen || clock < m_next_at){
            return;
        }
        m_screen = m_next;
        if (m_screen == Screen::MOVES){
            then(Screen::RESULT, 4);
        }else if (m_screen == Screen::RESULT){
            m_page = Screen::RESULT;
            summons++;
            m_other = m_setup.quartz_after == summons;
        }
    }

    SummonSetup m_setup;
    const Layout m_layout;
    const Places m_places;
    const QImage m_ground;
    const QImage m_dark;
    Screen m_screen = Screen::FIRST;
    Screen m_next = Screen::FIRST;
    Screen m_page = Screen::FIRST;
    double m_next_at = 0;
    bool m_other = false;
};

class Test_Summons : public UnitTest{
public:
    Test_Summons()
        : UnitTest("AIPlaysAll::FateGrandOrder - Friend Point summons and the lottery of an event")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const Places places = Slides::places();
        const auto summon = [&](auto& phone, int most, int& count){
            return SummonBot(phone, phone.pictures, most, [&](Event event){ count += event == Event::SUMMON ? 1 : 0; }).run();
        };
        struct Case{
            const char* what;
            int most;
            SummonSetup setup;
            int summons;
            bool good;
            const char* why;
        };
        const auto with = [](const auto& change){
            SummonSetup ret;
            change(ret);
            return ret;
        };
        using S = SummonSetup;
        for (const Case& one : {
            Case{"four summons", 4, S(), 4, true, "All summons are done. (4 summons)"},
            Case{"the free one", 1, with([](S& s){ s.free_one = true; }), 1, true, "All summons are done. (1 summon)"},
            Case{"beside a black strip", 3, with([](S& s){ s.strip = 70; }), 3, true, "All summons are done. (3 summons)"},
            Case{"until it is full", 0, with([](S& s){ s.room = 3; }), 3, true, "The inventory is full: sell, burn or use something first. (3 summons)"},
            Case{"until the points are used up", 0, with([](S& s){ s.points = 3; }), 3, true, "The game does not summon any more: the Friend Points are probably used up. (3 summons)"},
            Case{"no points at all", 0, with([](S& s){ s.points = 0; }), 0, false, "The summon does not begin. Are there Friend Points left? Look at the phone. (0 summons)"},
            Case{"lost taps", 3, with([](S& s){ s.lost_taps = 2; }), 3, true, "All summons are done. (3 summons)"},
            Case{"a slow phone", 4, with([](S& s){ s.window = 2.5; s.answer = 20; }), 4, true, "All summons are done. (4 summons)"},
            Case{"the same result each time", 4, with([](S& s){ s.same = true; }), 4, true, "All summons are done. (4 summons)"},
            Case{"a page that is never still", 6, with([](S& s){ s.moves = true; s.answer = 3; }), 6, true, "All summons are done. (6 summons)"},
            Case{"a page that is never still, without points", 0, with([](S& s){ s.moves = true; s.points = 3; }), 3, true, "The game does not summon any more: the Friend Points are probably used up. (3 summons)"},
            Case{"a lost connection at the start", 3, with([](S& s){ s.retry_after = 0; }), 3, true, "All summons are done. (3 summons)"},
            Case{"a lost connection", 3, with([](S& s){ s.retry_after = 2; }), 3, true, "All summons are done. (3 summons)"},
            Case{"another summon on the screen", 0, with([](S& s){ s.quartz_after = 3; }), 3, false, "This page is not lit as the one of the Friend Points"},
        }){
            MadeUpSummons phone(one.setup);
            int count = 0;
            const Ending ending = summon(phone, one.most, count);
            const std::string what = std::string(one.what) + ": ";
            check(ending.good == one.good && ending.why.find(one.why) == 0, what + ending.why);
            check(phone.summons == one.summons, what + std::to_string(phone.summons) + " in the game");
            check(count == one.summons - (one.setup.quartz_after > 0 ? 1 : 0), what + std::to_string(count) + " counted");
            check(phone.quartz == 0 && phone.menu == 0, what + "Saint Quartz or MENU was touched");
            check((phone.retries > 0) == (one.setup.retry_after >= 0), what + "Retry");
        }
        {
            //  "Summon again" without the page of the Friend Points before it: it could cost Saint Quartz.
            Slides phone({{{{Pic::SUMMON_AGAIN, places.summon_again()}}, places.summon_ok(), 1000}});
            int count = 0;
            const Ending ending = summon(phone, 0, count);
            check(!ending.good && count == 0 && phone.taps == 0, "nothing is touched on another page: " + ending.why);
        }

        const Slides::Slide spin{{}, places.lottery_spin(), 25};
        const Slides::Slide change{{{Pic::LOTTERY_CHANGE, places.lottery_change()}}, places.lottery_change().middle()};
        const Slides::Slide done{{{Pic::LOTTERY_DONE, places.lottery_done()}}, places.lottery_spin(), 5};
        const Slides::Slide out{{{Pic::LOTTERY_DONE, places.lottery_done()}}, places.lottery_spin(), 1000};
        const Slides::Slide presents{{{Pic::PRESENTS_FULL, places.presents_full()}}, places.lottery_spin(), 1000};
        {
            Slides phone({spin, change, spin, done, spin, out});
            const Ending ending = LotteryBot(phone, phone.pictures).run();
            check(ending.good && ending.why.find("used up") != std::string::npos && phone.taps >= 80, "two boxes, until the items are gone: " + ending.why);
        }
        {
            Slides phone({spin, presents});
            const Ending ending = LotteryBot(phone, phone.pictures).run();
            check(ending.good && ending.why.find("Present Box") != std::string::npos, "until the Present Box is full: " + ending.why);
        }
        {
            Slides phone({{{}, Place{0, 0}}}, false);
            const Ending ending = LotteryBot(phone, phone.pictures).run();
            check(!ending.good && phone.taps <= 250, "not forever on a screen where nothing moves: " + ending.why);
        }
        {
            Slides phone({{{}, Place{0, 0}}}, true, false, 10);
            const Ending ending = LotteryBot(phone, phone.pictures).run();
            check(!ending.good && phone.clock < 1830, "not forever on another screen that moves: " + ending.why);
        }
        {
            //  Nothing to know the lottery by for 10 minutes at first, and for more than 30 minutes later on.
            const auto boxes = [&](int taps){ return Slides::Slide{{}, places.lottery_spin(), taps}; };
            Slides phone({boxes(500), done, boxes(1700), out}, true, false, 10);
            const Ending ending = LotteryBot(phone, phone.pictures).run();
            check(ending.good && ending.why.find("used up") != std::string::npos && phone.clock > 2400, "boxes that take long: " + ending.why);
        }
        {
            Slides phone({{{}, Place{0, 0}}}, true, true);
            const Ending ending = LotteryBot(phone, phone.pictures).run();
            check(!ending.good && phone.taps == 0 && phone.clock < 40, "nothing is touched on a phone that is upright: " + ending.why);
        }
        return check.result();
    }
};


class Test_Describe : public UnitTest{
public:
    Test_Describe()
        : UnitTest("AIPlaysAll::FateGrandOrder - what the program sees, and pictures of supports")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        const auto has = [](const std::vector<std::string>& lines, const std::string& words){
            return std::any_of(lines.begin(), lines.end(), [&](const std::string& line){ return line.find(words) != std::string::npos; });
        };
        MadeUpGame game(GameSetup{});
        const std::vector<std::string> quests = describe(game.picture(), game.pictures());
        check(has(quests, "Seen: the quests") && !has(quests, "No screen"), "the quests");
        const Layout layout(1280, 720);
        check(has(describe(empty_screen(layout, 1280, 720), game.pictures()), "No screen"), "an empty screen");

        //  The pictures of a support are found again on the screen that they were cut from.
        const Places places(layout, Server::EN);
        Drawing drawing(layout, empty_screen(layout, 1280, 720));
        drawing.mark(game.pictures().get(Pic::SUPPORT_SCREEN), places.support_mark());
        for (int row = 0; row < 3; row++){
            const int y = 400 + 420 * row;
            const std::string name = std::to_string(row);
            drawing.at(game.pictures().get(Pic::SUPPORT_SETUP), Place{places.support_setup().x + 60, y});
            drawing.at(made_up("servant " + name, 60, 20), Place{places.support_setup().x + 60 - 2070, y + 70});
            drawing.at(made_up("essence " + name, 60, 10), Place{places.support_setup().x + 60 - 2070, y + 230});
        }
        const std::vector<SupportPictures> supports = support_pictures(drawing.picture(), game.pictures());
        check(supports.size() == 2, "two supports are wholly on the screen, not " + std::to_string(supports.size()));
        const Sight sight(drawing.picture(), layout);
        for (size_t c = 0; c < supports.size(); c++){
            const std::optional<Seen> servant = sight.find(gray_of(supports[c].servant), places.support_pictures(), 0.95);
            check(supports[c].essences.size() == 1, "one Craft Essence of support " + std::to_string(c + 1));
            const std::optional<Seen> essence = sight.find(gray_of(supports[c].essences.at(0)), places.support_pictures(), 0.95);
            check(servant && std::abs(servant->area.y - (466 + 420 * (int)c)) <= 4, "the Servant of support " + std::to_string(c + 1));
            check(essence && std::abs(essence->area.y - (626 + 420 * (int)c)) <= 4, "the Craft Essence of support " + std::to_string(c + 1));
        }

        //  Beside a black strip, with a Grand Servant.
        const Layout strip(1584, 720, 70, 0);
        const Places beside(strip, Server::EN);
        Drawing grand(strip, empty_screen(strip, 1584, 720));
        grand.mark(game.pictures().get(Pic::SUPPORT_SCREEN), beside.support_mark());
        grand.at(game.pictures().get(Pic::SUPPORT_SETUP), Place{beside.support_setup().x + 60, 500});
        grand.mark(game.pictures().get(Pic::GRAND_CE), beside.support_grand_mark(500));
        const std::vector<SupportPictures> one = support_pictures(grand.picture(), game.pictures());
        check(one.size() == 1 && one[0].essences.size() == 2, "the two Craft Essences of a Grand Servant");
        const std::vector<std::string> lines = describe(grand.picture(), game.pictures());
        check(has(lines, "Seen: the list of supports") && has(lines, "70 pixels at the left and 0 at the right, and the game is in between"), "what is seen beside a strip");

        //  The HP of the Servants, and the levels of the supports.
        for (const QSize& phone : {QSize(1280, 720), QSize(1584, 720), QSize(2400, 1080)}){
            GameSetup setup;
            setup.width = phone.width();
            setup.height = phone.height();
            setup.health = {1, 0.25, 0.5};
            MadeUpGame battle(setup, MadeUpGame::Screen::BATTLE);
            const std::vector<std::string> seen = describe(battle.picture(), battle.pictures());
            check(has(seen, "Servants on the field: 3.") && has(seen, "Their HP, about: 100%, 25%, 50%."), "the HP on a phone of " + std::to_string(phone.width()) + " x " + std::to_string(phone.height()));
        }
        for (int view : {0, 1, 2}){
            GameSetup setup;
            setup.view = view;
            setup.supports = {"Merlin@5:13:", "Waver@2:123:45"};
            MadeUpGame supports_shown(setup, MadeUpGame::Screen::SUPPORTS);
            const std::vector<std::string> seen = describe(supports_shown.picture(), supports_shown.pictures(), [&](const QImage& part){ return supports_shown.read(part); });
            check(
                view == 0 ? has(seen, "Support 1: skills at level 10: 1, 3, Noble Phantasm: level 5.") && has(seen, "Support 2: skills at level 10: 1, 2, 3, Noble Phantasm: level 2.") :
                view == 1 ? has(seen, "Support 1: append skills at level 10: none, ") && has(seen, "Support 2: append skills at level 10: 4, 5, ") :
                has(seen, "Support 1: its skills are not seen, Noble Phantasm: level 5."),
                "the levels of the supports, view " + std::to_string(view)
            );
            //  The yellow of level 5 is seen, also when nothing can be read.
            const std::vector<std::string> unread = describe(supports_shown.picture(), supports_shown.pictures(), [](const QImage&){ return std::vector<PhoneGame::TextLine>(); });
            check(has(unread, ", Noble Phantasm: level 5.") && has(unread, ", Noble Phantasm: its level is not read."), "level 5 by its color, view " + std::to_string(view));
        }
        return check.result();
    }
};


}


void add_tests_FateGrandOrder(UnitTestDatabase& database){
    database.add<Test_Command>();
    database.add<Test_Vision>();
    database.add<Test_Quest>();
    database.add<Test_Battle>();
    database.add<Test_Supports>();
    database.add<Test_Tower>();
    database.add<Test_Page>();
    database.add<Test_Summons>();
    database.add<Test_Describe>();
}


}
}
}
