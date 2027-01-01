/*  AIPlaysAll Pokemon GO Pretend (a pretend game for the checks of the Pokémon GO bot)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  For the checks only.  Where the stories of the golden files (AIPlaysAll_PokemonGoStory.h) hold the bot to what the Python code did, a pretend game
 *  is a small game of its own: it draws the screen that is shown now, says what the text reader gives of it, and changes with every touch.  The code of
 *  the bot plays it, and the check looks at where the game ended up.  Used by the checks of the battle parties (AIPlaysAll_PokemonGoPartyCheck.cpp) and
 *  of the quests (AIPlaysAll_PokemonGoQuestsCheck.cpp).  No screenshot of the game is used: everything is drawn here.
 *
 *  lost_fight(): the page after a lost fight with Team GO Rocket, for the checks of the walk and of the step after it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoPretend_H
#define PokemonAutomation_AIPlaysAll_PokemonGoPretend_H

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoLoop.h"
#include "AIPlaysAll_PokemonGoTeams.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Pretend{


//  The taps of a fight go to the pretend game too.
class Finger : public Loop::Tapper{
public:
    explicit Finger(Flow::Host& host) : m_host(host){}
    void go() override{}
    void pause() override{}
    void aim(const std::optional<Loop::Point>&) override{}
    void sweep(const Loop::Planner&) override{}
    void tap(int x, int y, int) override{ m_host.tap(x, y); }
    void touch(int, int x, int y) override{ m_host.tap(x, y); }
    int taps() const override{ return 0; }
    int swipes() const override{ return 0; }
    void close() override{}

private:
    Flow::Host& m_host;
};

//  What every one of them has: a clock, a picture and the text of the screen that is shown now; and what the bot is not to ask for here.
class Game : public Teams::Host{
public:
    double t = 1000;
    bool map = false;
    bool dim = false;                           //  the game has dimmed itself: it takes no taps until its lock is dragged up
    QStringList told;
    QStringList kept;

    virtual cv::Mat picture() = 0;
    virtual cv::Mat map_picture(){ return cv::Mat(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(255, 220, 160)); }
    //  What the text reader gives of the screen; and what it gives of a picture of one colour (Quests::darkest(): the white letters on a button too).
    virtual Nav::Lines lines() = 0;
    virtual Nav::Lines white_lines(){ return lines(); }
    virtual void touch(int x, int y) = 0;
    virtual void drag(int x1, int y1, int x2, int y2) = 0;
    virtual void go_back() = 0;

    double monotonic() override{ return t; }
    double wall() override{ return t; }
    void sleep(double seconds) override{ t += seconds; }
    void log(const QString& line) override{ told << line; }
    cv::Mat screenshot() override{
        t += 0.3;
        cv::Mat img = map ? map_picture() : picture();
        if (dim){
            img.convertTo(img, -1, 0.2);
        }
        return img;
    }
    Loop::Stream* stream() override{ return nullptr; }
    std::unique_ptr<Loop::Tapper> make_tapper(Loop::Point, int) override{ return std::make_unique<Finger>(*this); }
    bool on_map(const cv::Mat&) override{ return map; }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double) override{
        Nav::Lines out;
        for (const Nav::Line& line : map ? Nav::Lines() : img.channels() == 1 ? white_lines() : lines()){
            if (line.y >= y0 && (!y1.has_value() || line.y < *y1)){
                out.push_back(line);
            }
        }
        return out;
    }
    QString ocr_line(const cv::Mat&, int) override{ return QString(); }
    QString button_label(const cv::Mat&, const Vision::Button&) override{ return QString(); }
    bool give_up_enabled() override{ return false; }
    bool aim_enabled() override{ return false; }
    void aim_disabled() override{}
    QString league() override{ return m_league; }
    Fight::Known load_seen() override{ return Fight::Known(); }
    void save_seen(const Fight::Known&) override{}
    std::map<QString, Minigame::Learned> load_minigames() override{ return {}; }
    void save_minigames(const std::map<QString, Minigame::Learned>&) override{}
    void save_picture(const QString& name, const cv::Mat&) override{ kept << name; }

    void tap(int x, int y) override{
        if (!dim){
            touch(x, y);
        }
    }
    void swipe(int x1, int y1, int x2, int y2, int) override{
        if (dim){
            dim = !(y2 < y1 - 500);
            return;
        }
        drag(x1, y1, x2, y2);
    }
    void back() override{
        if (!dim){
            go_back();
        }
    }
    std::pair<QString, double> screen_class(const cv::Mat&) override{ return {"onbekend", 0.0}; }
    void restart_game() override{ told << "RESTARTED"; }
    void stop_game() override{}
    void start_game() override{}
    Start::Launch start_state() override{ return {}; }
    void start_end() override{}

    cv::Mat quick_screenshot() override{ return screenshot(); }
    void swipe_async(int x1, int y1, int x2, int y2, int ms) override{ swipe(x1, y1, x2, y2, ms); }
    double uniform(double lo, double hi) override{ return (lo + hi) / 2; }
    double unit() override{ return 0.5; }
    bool setting(const QString&, bool fallback) override{ return fallback; }
    bool wanted(const QString&) override{ return true; }
    QString count(const QString&) override{ return QString(); }
    bool gifts_round() override{ return true; }
    void check_menu_full() override{}
    void check_all_full() override{}
    int clean_bag() override{ return 0; }
    void bag_to_map() override{ map = true; }
    void resume_spin_later() override{}
    void swipes(const std::vector<Loop::Stroke>&) override{}
    QString shell(const QStringList&) override{ return QString(); }
    QString package() override{ return "game"; }
    QJsonValue bag_keep_saved() override{ return QJsonValue(QJsonValue::Null); }
    void run_done() override{}

    QJsonObject collection;
    QString tess_line(const cv::Mat&, const QString&) override{ return QString(); }
    QJsonObject load_collection() override{ return collection; }
    void save_collection(const QJsonObject& now) override{ collection = now; }
    QJsonObject load_teams() override{ return QJsonObject(); }
    void make_teams(const QJsonObject&) override{}
    const Collection::Table& table() override{ return m_table; }
    QJsonArray formats() override{ return QJsonArray(); }
    QString game() override{ return "game"; }
    QString now_text() override{ return "2026-12-23 13:55"; }
    bool write_battle_team(const QJsonObject&) override{ return false; }

private:
    Collection::Table m_table;

protected:
    QString m_league;                           //  (any)
};


//  The page after a lost fight with Team GO Rocket, from the numbers of a real phone (28 December 2026): the green REMATCH, and DONE under it, white letters
//  without a button (`done`: they are there).
inline const cv::Rect REMATCH_AT(419, 1411, 929, 233);
inline const cv::Rect DONE_AT(775, 1823, 219, 46);
inline cv::Mat lost_fight(bool done = true){
    cv::Mat img(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(48, 25, 17));
    static const double at[5] = {500, 700, 884, 1100, 1300};
    static const double red[5] = {150, 124, 99, 69, 43};
    static const double green[5] = {218, 214, 212, 207, 203};
    static const double blue[5] = {148, 152, 160, 164, 168};
    const double radius = REMATCH_AT.height / 2.0;
    for (int x = REMATCH_AT.x; x < REMATCH_AT.x + REMATCH_AT.width; x++){
        int i = 0;
        while (i < 3 && x > at[i + 1]){
            i++;
        }
        const double part = std::min(std::max((x - at[i]) / (at[i + 1] - at[i]), 0.0), 1.0);
        const auto mix = [&](const double* one){ return one[i] + part * (one[i + 1] - one[i]); };
        const double end = std::min(x - REMATCH_AT.x, REMATCH_AT.x + REMATCH_AT.width - 1 - x);      //  (its ends are round)
        const double half = end >= radius ? radius : std::sqrt(radius * radius - (radius - end) * (radius - end));
        cv::line(img, cv::Point(x, (int)(REMATCH_AT.y + radius - half)), cv::Point(x, (int)(REMATCH_AT.y + radius + half) - 1), cv::Scalar(mix(blue), mix(green), mix(red)));
    }
    const auto word = [&](const std::string& text, int x0, int x1, int bottom){
        for (size_t i = 0; i < text.size(); i++){
            cv::putText(img, text.substr(i, 1), cv::Point(x0 + (int)((x1 - x0) * (double)i / (double)text.size()), bottom), cv::FONT_HERSHEY_SIMPLEX, 2.1,
                cv::Scalar(255, 255, 255), 8, cv::LINE_AA);
        }
    };
    word("REMATCH", 692, 1073, 1553);
    if (done){
        word("DONE", DONE_AT.x, DONE_AT.x + DONE_AT.width, DONE_AT.y + DONE_AT.height);
    }
    return img;
}


//  The list of a Revive, from the numbers of a real phone (29 December 2026), without its Pokémon: its edges, the bar with the name of the item, the search
//  field, the round X, the button with which the list is sorted, and (`all`: a Pokémon in it has no HP) the green REVIVE ALL.
inline const cv::Rect REVIVE_TITLE_AT(884, 300, 405, 48);
inline const cv::Rect REVIVE_ALL_AT(417, 1566, 933, 237);
inline const cv::Point REVIVE_X_AT(884, 1977);
inline const cv::Scalar REVIVE_PAGE(239, 254, 244);
inline void draw_revive_list(cv::Mat& img, bool all){
    cv::rectangle(img, cv::Rect(0, 0, 36, img.rows), cv::Scalar(165, 228, 158), cv::FILLED);                //  (a green edge on both sides, from top to bottom)
    cv::rectangle(img, cv::Rect(img.cols - 36, 0, 36, img.rows), cv::Scalar(172, 192, 81), cv::FILLED);
    for (int x = 0; x < img.cols; x++){
        const double k = (double)x / img.cols;
        cv::line(img, cv::Point(x, 209), cv::Point(x, 435), cv::Scalar(144, 207 - 43 * k, 144 - 63 * k));
    }
    cv::rectangle(img, cv::Rect(74, 467, 1619, 203), cv::Scalar(220, 241, 229), cv::FILLED);
    for (int x = 0; x < REVIVE_ALL_AT.width && all; x++){
        const double k = (double)x / REVIVE_ALL_AT.width;
        cv::line(img, cv::Point(REVIVE_ALL_AT.x + x, REVIVE_ALL_AT.y), cv::Point(REVIVE_ALL_AT.x + x, REVIVE_ALL_AT.y + REVIVE_ALL_AT.height - 1),
            cv::Scalar(155 + 9 * k, 216 - 10 * k, 142 - 85 * k));
    }
    cv::circle(img, REVIVE_X_AT, 101, cv::Scalar(148, 133, 28), cv::FILLED);
    cv::rectangle(img, cv::Rect(1379, 1831, 329, 292), cv::Scalar(148, 133, 28), cv::FILLED);
}


}
}
}
}

#endif
