/*  AIPlaysAll Pokemon GO Rocket Check (the way through a fight of Team GO Rocket, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_rocket_golden.py holds little stories of what gamebot.py does between the first speech bubble of Team GO Rocket and the map
 *  (or the Shadow Pokémon to catch): the speech bubbles, BATTLE, the radar question, the party and its empty slots, the list of Pokémon, the summary.  They are
 *  played on a pretend phone that changes its screen with every touch (see Mobile/tools/make_rocket_golden.py).  What the code was GIVEN: the screenshots,
 *  the lines of the text reader, what the screen classifier and the fight reader said, and (in some stories) whether the person stopped the bot.  What it DID:
 *  the taps, waits, log lines and pictures that are kept, that the fight was played (the fight itself is a story of its own), and at the end of every call
 *  what it returned.  The first event that differs ends that story.
 *
 *  What the Python code did not know (USE THIS PARTY and DONE seen by their green buttons, the way out by the door) is played on a pretend game: the team
 *  page and its list, drawn here with the places and the colours of a real phone, and with the words that the text reader gave there.
 *
 */

#include <array>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <vector>
#include <opencv2/imgproc.hpp>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoRocket.h"
#include "AIPlaysAll_PokemonGoStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Rocket{

namespace{

using Story::Abort;
using Story::describe;


class Replay : public Story::Host, public Rocket::Host{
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
    //  The person who stops the bot: asked only in a story that has such a person.
    bool stop() override{
        if (!spec().contains("stop_at")){
            return false;
        }
        const QJsonArray event = out("stop", "the question whether the person stopped the bot");
        return event.at(2).toBool();
    }

    //  ---- Flow::Host
    std::pair<QString, double> screen_class(const cv::Mat&) override{
        const QJsonArray event = out("class", "the screen classifier");
        return {event.at(2).toString(), event.at(3).toDouble()};
    }

    //  ---- Rocket::Host
    QString screen_state(const cv::Mat& small) override{
        const QJsonArray event = out("fight_state", "the fight reader");
        if (event.at(3).toInt() != small.rows || event.at(4).toInt() != small.cols){
            fail(QString("the small picture of the fight reader differs: the Python code gave one of %1 x %2 (rows x columns), the port: %3 x %4")
                .arg(event.at(3).toInt()).arg(event.at(4).toInt()).arg(small.rows).arg(small.cols));
        }
        if (std::abs(event.at(5).toDouble() - Story::mean_of(small)) > Story::MEAN_TOLERANCE){
            fail(QString("the small picture of the fight reader differs: its mean is %1 and the Python code gave one of %2")
                .arg(Story::mean_of(small), 0, 'f', 2).arg(event.at(5).toDouble(), 0, 'f', 2));
        }
        return event.at(2).toString();
    }
    void rocket_fight() override{
        out("fight", "the fight is played");
    }
};


//  One call of a story; returns what it returned, as the stories hold it.
QJsonValue run_call(Replay& host, const QJsonObject& call){
    const QString fn = call.value("fn").toString();
    if (fn == "rocket_battle"){
        return rocket_battle(host);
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
            QJsonValue result;
            QString what;
            bool threw = false;
            try{
                result = run_call(host, call);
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
        }
        host.finish_story();
    }catch (const Abort&){
    }
    return host.failed ? host.message : QString();
}


//  ---- the pretend game: the team page, the list that a tap on a Pokémon opens, and the fight that USE THIS PARTY starts

cv::Rect box(double y0, double y1, double x0, double x1){
    const int left = (int)std::lround(x0 * CANVAS_W);
    const int top = (int)std::lround(y0 * CANVAS_H);
    return cv::Rect(left, top, (int)std::lround(x1 * CANVAS_W) - left, (int)std::lround(y1 * CANVAS_H) - top);
}

const cv::Rect USE = box(0.826, 0.902, 0.326, 0.679);
const cv::Rect DONE = box(0.826, 0.931, 0.543, 0.919);
const cv::Rect CANCEL = box(0.850, 0.910, 0.170, 0.390);
const cv::Rect FIRST = box(0.640, 0.760, 0.090, 0.280);         //  the first Pokémon of the list
const cv::Rect DOOR = box(0.062, 0.128, 0.062, 0.146);
const std::array<double, 3> TILES = {0.312, 0.499, 0.687};      //  the Pokémon of the party ...
const std::array<double, 3> NUMBERS = {0.331, 0.517, 0.705};    //  ... and where their CP is read

//  A green button of the game: pale at the left, darker at the right, with a label in white.
void green_pill(cv::Mat& img, const cv::Rect& at, const std::string& label){
    for (int x = 0; x < at.width; x++){
        const double far = (double)x / at.width;
        const cv::Scalar colour(151 + 18 * far, 219 - 14 * far, 150 - 102 * far);
        cv::line(img, cv::Point(at.x + x, at.y), cv::Point(at.x + x, at.y + at.height - 1), colour);
    }
    cv::putText(img, label, cv::Point(at.x + at.width / 4, at.y + at.height * 6 / 10), cv::FONT_HERSHEY_SIMPLEX, 1.6, cv::Scalar(255, 255, 255), 4, cv::LINE_AA);
}

//  Words of the text reader on one line: each with the middle of its place.
struct Said{
    const char* word;
    double x;
};
Nav::Line line_of(double y, const std::vector<Said>& words){
    Nav::Line line;
    QStringList all;
    for (const Said& said : words){
        line.words.push_back(Nav::Word{QString::fromUtf8(said.word), (int)std::lround(said.x * CANVAS_W), (int)std::lround(y * CANVAS_H)});
        all << line.words.back().text;
    }
    line.text = all.join(' ');
    line.x = line.words.front().x;
    line.y = line.words.front().y;
    return line;
}

class PartyGame : public Pretend::Game, public Rocket::Host{
public:
    enum class Page{TEAM, LIST, FIGHT};
    Page page = Page::TEAM;
    std::array<bool, 3> filled = {true, true, true};    //  the slots that have a Pokémon
    std::array<bool, 3> read = {true, true, true};      //  ... and those whose CP the reader sees
    bool own_party = false;                             //  not the party that the game made: no RECOMMENDED
    bool more_green = false;                            //  another green button, lower on the screen
    bool starts = true;                                 //  USE THIS PARTY starts the fight (when no slot is empty)
    bool closes = true;                                 //  DONE closes the list
    bool loses = false;                                 //  after the fight the team page is there again
    int late = 0;                                       //  so many pictures without the button: the page still slides in
    int used = 0;                                       //  what was tapped
    int lists = 0;
    int changed = 0;
    int fights = 0;

    cv::Mat picture() override{
        cv::Mat img(CANVAS_H, CANVAS_W, CV_8UC3, page == Page::LIST ? cv::Scalar(246, 255, 247) : cv::Scalar(128, 101, 59));
        if (page == Page::FIGHT){
            return img;
        }
        const bool there = late <= 0;
        late--;
        if (page == Page::LIST){
            cv::rectangle(img, box(0.790, 1.0, 0.0, 1.0), cv::Scalar(255, 255, 255), cv::FILLED);
            if (there){
                green_pill(img, DONE, "DONE");
            }
            if (more_green){
                green_pill(img, box(0.945, 0.985, 0.080, 0.420), "");
            }
            return img;
        }
        cv::rectangle(img, box(0.565, 0.944, 0.066, 0.933), cv::Scalar(243, 254, 248), cv::FILLED);
        cv::circle(img, cv::Point((int)(DOOR_X * CANVAS_W), (int)(DOOR_Y * CANVAS_H)), 74, cv::Scalar(237, 243, 234), cv::FILLED);
        if (there){
            green_pill(img, USE, "USE THIS PARTY");
        }
        if (more_green){
            green_pill(img, box(0.950, 0.985, 0.640, 0.960), "");
        }
        return img;
    }
    Nav::Lines lines() override{                        //  (white on green is not read: neither USE THIS PARTY nor DONE)
        if (page == Page::FIGHT){
            return {};
        }
        if (page == Page::LIST){
            return {line_of(0.100, {{"TAGS", 0.269}, {"POKEMON", 0.729}}), line_of(0.431, {{"SEARCH", 0.527}}), line_of(0.603, {{"505", 0.197}}),
                line_of(0.879, {{"CANCEL", 0.278}})};
        }
        Nav::Lines out{line_of(0.526, {{"CHOOSE", 0.413}, {"YOUR", 0.514}, {"PARTY", 0.601}})};
        if (!own_party){
            out.push_back(line_of(0.597, {{"RECOMMENDED", 0.403}, {"BATTLE", 0.576}, {"PARTY", 0.673}}));
        }
        static const std::array<const char*, 3> cp = {"2699", "2626", "2888"};
        std::vector<Said> numbers;
        for (size_t i = 0; i < 3; i++){
            if (filled[i] && read[i]){
                numbers.push_back(Said{cp[i], NUMBERS[i]});
            }
        }
        if (!numbers.empty()){
            out.push_back(line_of(0.674, numbers));
        }
        return out;
    }
    void touch(int x, int y) override{
        const cv::Point at(x, y);
        if (page == Page::LIST){
            m_chosen = m_chosen || FIRST.contains(at);
            if (CANCEL.contains(at)){
                page = Page::TEAM;
            }else if (closes && DONE.contains(at)){
                page = Page::TEAM;
                filled[m_slot] = filled[m_slot] || m_chosen;
                changed += m_chosen ? 1 : 0;
            }
        }else if (page == Page::TEAM){
            if (USE.contains(at)){
                used++;
                if (starts && filled[0] && filled[1] && filled[2]){
                    page = Page::FIGHT;
                }
            }
            for (size_t i = 0; i < 3; i++){
                if (box(0.696, 0.800, TILES[i] - 0.065, TILES[i] + 0.065).contains(at)){
                    page = Page::LIST;
                    m_slot = i;
                    m_chosen = false;
                    lists++;
                }
            }
            map = map || DOOR.contains(at);
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{                            //  (BACK does nothing on the team page)
        if (page == Page::LIST){
            page = Page::TEAM;
        }
    }
    QString screen_state(const cv::Mat&) override{
        return page == Page::FIGHT ? "fight" : "other";
    }
    void rocket_fight() override{
        fights++;
        page = loses ? Page::TEAM : page;
        map = !loses;
    }

private:
    size_t m_slot = 0;
    bool m_chosen = false;
};

int run_party_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto walk = [&](const QString& what, const std::function<void(PartyGame&)>& set, const QString& result, const std::function<bool(const PartyGame&)>& good){
        PartyGame game;
        set(game);
        const QString got = rocket_battle(game);
        played++;
        if (got != result || !good(game)){
            report << QString("FAILED: Team GO Rocket, %1: the walk ends with '%2' after %3 taps on USE THIS PARTY, %4 lists, %5 changes and %6 fights, %7 on the map: %8")
                .arg(what, got).arg(game.used).arg(game.lists).arg(game.changed).arg(game.fights).arg(game.map ? "" : "not", game.told.join(" | "));
            failed++;
        }
    };
    const auto as_it_is = [](const PartyGame& g){ return g.fights == 1 && g.used == 1 && g.lists == 0 && g.changed == 0; };
    walk("the party of a real phone", [](PartyGame&){}, "map", as_it_is);
    walk("only one CP is read", [](PartyGame& g){ g.read = {true, false, false}; }, "map", as_it_is);
    walk("no CP is read", [](PartyGame& g){ g.read = {false, false, false}; }, "map", as_it_is);
    walk("a party of the player's own", [](PartyGame& g){ g.own_party = true; }, "map", as_it_is);
    walk("another green button below it", [](PartyGame& g){ g.more_green = true; }, "map", as_it_is);
    //  The button comes a look later: a Pokémon is tapped, its list is closed again and the party is the same.
    const auto the_same = [](const PartyGame& g){ return g.fights == 1 && g.lists == 1 && g.changed == 0; };
    walk("the page still slides in", [](PartyGame& g){ g.late = 1; }, "map", the_same);
    walk("the page still slides in and a CP is not read", [](PartyGame& g){ g.late = 1; g.read = {true, true, false}; }, "map", the_same);
    walk("the page and its list slide in", [](PartyGame& g){ g.late = 2; g.read = {false, true, true}; g.more_green = true; }, "map", the_same);
    //  A slot that is really empty: the first Pokémon of the list, once.
    walk("a slot without a Pokémon", [](PartyGame& g){ g.filled = {true, false, true}; }, "map",
        [](const PartyGame& g){ return g.fights == 1 && g.used == USE_TRIES + 1 && g.lists == 1 && g.changed == 1; });
    //  A party that is not taken: off the page by CANCEL and the door, and the last line says why.
    const auto left = [](const PartyGame& g){
        return g.fights == 0 && g.map && g.changed == 0 && g.told.last() == QString("rocket: the party was not taken in %1 looks - leaving").arg(PARTY_LOOKS);
    };
    walk("a lost fight", [](PartyGame& g){ g.loses = true; }, "failed", [](const PartyGame& g){ return g.fights == 1 && g.used == 1 && g.map; });
    walk("USE THIS PARTY does nothing", [](PartyGame& g){ g.starts = false; }, "failed", left);
    walk("DONE does nothing", [](PartyGame& g){ g.page = PartyGame::Page::LIST; g.closes = false; }, "failed", left);
    walk("DONE is never there", [](PartyGame& g){ g.page = PartyGame::Page::LIST; g.late = STEPS; }, "failed", left);
    report << QString("rocket: %1 walks played on the pretend team page, %2 went wrong").arg(played).arg(failed);
    return failed;
}

}


int run_rocket_checks(const QString& golden, QStringList& report, bool stop_at_first){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of Team GO Rocket are not there: " + golden;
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
        report << "FAILED: the file of Team GO Rocket has no stories";
        return failed + 1;
    }
    report << QString("rocket: %1 stories played, %2 went another way").arg(cases.size()).arg(failed);
    return failed + run_party_checks(report);
}


}
}
}
}
