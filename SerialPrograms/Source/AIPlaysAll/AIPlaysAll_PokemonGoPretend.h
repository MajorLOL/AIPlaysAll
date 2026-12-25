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
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoPretend_H
#define PokemonAutomation_AIPlaysAll_PokemonGoPretend_H

#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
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


}
}
}
}

#endif
