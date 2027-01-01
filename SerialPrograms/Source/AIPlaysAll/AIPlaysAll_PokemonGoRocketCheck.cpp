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
 *  what it returned.  The first event that differs ends that story.  Four of the stories were changed by hand on 28 December 2026: the Python code taps YES of
 *  the radar question as long as the question is there, the port closes it after a few taps.
 *
 *  What the Python code did not know (USE THIS PARTY and DONE seen by their green buttons, the way out by the door) is played on a pretend game: the team
 *  page and its list, drawn here with the places and the colours of a real phone, and with the words that the text reader gave there.  So is the battle that
 *  the game refuses because the Pokémon storage is full (25 December 2026): the notice, and the storage behind its button.  And so is the way to a leader
 *  (28 December 2026): the name plate, and the question 'Use your Rocket Radar?' of which the reader sees neither YES nor NO.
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
#include "AIPlaysAll_PokemonGoParts.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoRocket.h"
#include "AIPlaysAll_PokemonGoRocketParty.h"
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
const cv::Rect BATTLE = box(0.846, 0.929, 0.262, 0.747);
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
    int sliding = 0;                                    //  so many pictures of the list while it slides in: no button, and its CANCEL is not read
    int used = 0;                                       //  what was tapped
    int lists = 0;
    int changed = 0;
    int fights = 0;
    int blind = 0;                                      //  taps on another Pokémon of the list than the first one: it takes the place of one of the party

    cv::Mat picture() override{
        cv::Mat img(CANVAS_H, CANVAS_W, CV_8UC3, page == Page::LIST ? cv::Scalar(246, 255, 247) : cv::Scalar(128, 101, 59));
        if (page == Page::FIGHT){
            return img;
        }
        m_slides = page == Page::LIST && sliding > 0;
        sliding -= m_slides ? 1 : 0;
        const bool there = late <= 0 && !m_slides;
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
        if (page == Page::LIST && m_slides){
            return {line_of(0.213, {{"TAGS", 0.269}, {"POKEMON", 0.729}}), line_of(0.544, {{"SEARCH", 0.527}})};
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
            }else if (!FIRST.contains(at) && !DONE.contains(at)){
                blind++;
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
    std::pair<QString, double> screen_class(const cv::Mat&) override{       //  (as measured on real pictures: the list looks like the page of a Pokémon)
        return page == Page::TEAM ? std::pair<QString, double>{"rocketScreen", 0.9} : page == Page::LIST ? std::pair<QString, double>{"summaryScreen", 0.6}
            : std::pair<QString, double>{"onbekend", 0.0};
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
    bool m_slides = false;
};

int run_party_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto walk = [&](const QString& what, const std::function<void(PartyGame&)>& set, const QString& result, const std::function<bool(const PartyGame&)>& good){
        PartyGame game;
        set(game);
        const QString got = rocket_battle(game);
        played++;
        if (got != result || !good(game) || game.blind > 0){
            report << QString("FAILED: Team GO Rocket, %1: the walk ends with '%2' after %3 taps on USE THIS PARTY, %4 lists, %5 changes, %6 blind taps in the "
                              "list and %7 fights, %8 on the map: %9")
                .arg(what, got).arg(game.used).arg(game.lists).arg(game.changed).arg(game.blind).arg(game.fights).arg(game.map ? "" : "not", game.told.join(" | "));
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
    walk("only the list slides in", [](PartyGame& g){ g.late = 1; g.read = {false, true, true}; g.sliding = 3; }, "map", the_same);
    //  A slot that is really empty: the first Pokémon of the list, once.
    const auto one_new = [](const PartyGame& g){ return g.fights == 1 && g.used == USE_TRIES + 1 && g.lists == 1 && g.changed == 1; };
    walk("a slot without a Pokémon", [](PartyGame& g){ g.filled = {true, false, true}; }, "map", one_new);
    walk("a slot without a Pokémon, and the list slides in", [](PartyGame& g){ g.filled = {true, false, true}; g.sliding = 2; }, "map", one_new);
    //  A party that is not taken: off the page by CANCEL and the door, and the last line says why.
    const auto left = [](const PartyGame& g){
        return g.fights == 0 && g.map && g.changed == 0 && g.told.last() == QString("rocket: the party was not taken in %1 looks - leaving").arg(PARTY_LOOKS);
    };
    walk("a lost fight", [](PartyGame& g){ g.loses = true; }, "failed", [](const PartyGame& g){ return g.fights == 1 && g.used == 1 && g.map; });
    walk("USE THIS PARTY does nothing", [](PartyGame& g){ g.starts = false; }, "failed", left);
    walk("DONE does nothing", [](PartyGame& g){ g.page = PartyGame::Page::LIST; g.closes = false; }, "failed", left);
    walk("DONE is never there", [](PartyGame& g){ g.page = PartyGame::Page::LIST; g.late = STEPS; }, "failed", left);
    walk("CANCEL of the list is never read", [](PartyGame& g){ g.late = 1; g.read = {false, true, true}; g.sliding = STEPS; }, "failed", left);
    walk("a walk that starts at the list while it slides in", [](PartyGame& g){ g.page = PartyGame::Page::LIST; g.sliding = 1; }, "failed",
        [](const PartyGame& g){ return g.fights == 0 && g.map && g.changed == 0; });
    report << QString("rocket: %1 walks played on the pretend team page, %2 went wrong").arg(played).arg(failed);
    return failed;
}


//  ---- the pretend game with a full storage: BATTLE brings the notice, its button MANAGE POKÉMON the storage, and a tap there the page of a Pokémon

const cv::Rect MANAGE = box(0.534, 0.643, 0.285, 0.769);
const cv::Rect UPGRADES = box(0.700, 0.745, 0.300, 0.700);
const cv::Rect NOTICE_X = box(0.878, 0.925, 0.458, 0.541);
const cv::Rect POWER_UP = box(0.878, 0.936, 0.204, 0.475);

class FullGame : public Pretend::Game, public Rocket::Host{
public:
    enum class Page{GRUNT, NOTICE, STORAGE, POKEMON, FIGHT, REWARD};
    Page page = Page::GRUNT;
    bool readable = true;                               //  the reader sees the words of the storage and of the page of a Pokémon
    bool sure = true;                                   //  the classifier knows the screens
    int unread = 0;                                     //  so many looks at the notice give no words
    bool full = true;                                   //  the storage is full: no fight
    int battles = 0;                                    //  what was tapped
    int managed = 0;
    int upgrades = 0;
    int closed = 0;
    int blind = 0;                                      //  ... in the storage and on the page of the Pokémon
    int rewards = 0;
    int backs = 0;

    cv::Mat picture() override{
        cv::Mat img(CANVAS_H, CANVAS_W, CV_8UC3, page == Page::STORAGE ? cv::Scalar(246, 255, 247) : cv::Scalar(128, 101, 59));
        if (page == Page::GRUNT){
            green_pill(img, BATTLE, "B      E");
            cv::circle(img, cv::Point(884, 1992), 72, cv::Scalar(140, 130, 30), cv::FILLED);
        }else if (page == Page::NOTICE){
            cv::rectangle(img, box(0.175, 0.820, 0.050, 0.945), cv::Scalar(248, 253, 248), cv::FILLED);
            green_pill(img, MANAGE, "MANAGE");
            cv::circle(img, cv::Point(884, 1990), 72, cv::Scalar(240, 250, 240), cv::FILLED);
        }else if (page == Page::POKEMON){
            cv::rectangle(img, box(0.405, 1.0, 0.020, 0.980), cv::Scalar(255, 255, 255), cv::FILLED);
            green_pill(img, POWER_UP, "POWER UP");
        }
        return img;
    }
    Nav::Lines lines() override{                        //  (as the reader gave them on the phone: no words on the green buttons, and a few mistakes)
        switch (page){
        case Page::GRUNT:
            return {line_of(0.609, {{"GRUNT", 0.175}}), line_of(0.675, {{"TEAM", 0.125}, {"GO", 0.200}, {"ROCKET", 0.280}}),
                line_of(0.727, {{"COILED", 0.131}, {"AND", 0.220}, {"READY", 0.290}, {"TO", 0.360}, {"STRIKE!", 0.430}})};
        case Page::NOTICE:
            if (unread-- > 0){
                return {};
            }
            return {line_of(0.282, {{"YOUR", 0.227}, {"POKÉMON", 0.390}, {"STORAGE", 0.570}, {"IS", 0.690}, {"FULL.", 0.770}}),
                line_of(0.381, {{"YOU", 0.253}, {"CAN", 0.330}, {"TRANSFER", 0.460}, {"POKÉMON", 0.620}, {"TO", 0.720}}),
                line_of(0.721, {{"GO", 0.336}, {"TO", 0.410}, {"UPGRADES", 0.570}})};
        case Page::STORAGE:
            return !readable ? Nav::Lines() : Nav::Lines{line_of(0.099, {{"TAGS", 0.193}, {"POKEMON", 0.499}, {"EGGS", 0.803}}),
                line_of(0.143, {{"375/375", 0.499}, {"12/12", 0.803}}), line_of(0.262, {{"Q", 0.433}, {"SEARCH", 0.520}}),
                line_of(0.568, {{"CRYOGONAL", 0.184}, {"VANILLITE", 0.500}, {"SNOVER", 0.815}})};
        case Page::POKEMON:
            return !readable ? Nav::Lines() : Nav::Lines{line_of(0.516, {{"VANILLITE", 0.499}}), line_of(0.575, {{"82/82HP", 0.499}}),
                line_of(0.664, {{"5,48KG", 0.209}, {"0,39M", 0.790}}), line_of(0.693, {{"WEIG", 0.195}, {"ICE", 0.500}}),
                line_of(0.815, {{"STARDUST", 0.305}, {"VANILLITE", 0.470}, {"CANDY", 0.550}, {"VANILLITE", 0.680}, {"CANDY", 0.760}})};
        default:
            return {};
        }
    }
    std::pair<QString, double> screen_class(const cv::Mat&) override{
        if (page == Page::REWARD){
            return {"summaryScreen", 0.6};              //  (nobody knows what it makes of the rewards: never a reason to leave them)
        }
        if (!sure){
            return {"summaryScreen", 0.4};
        }
        return {page == Page::GRUNT ? "rocketScreen" : page == Page::NOTICE ? "menusScreen" : "summaryScreen", 0.8};
    }
    void touch(int x, int y) override{
        const cv::Point at(x, y);
        if (page == Page::GRUNT){
            if (BATTLE.contains(at)){
                battles++;
                page = full ? Page::NOTICE : Page::FIGHT;
            }
        }else if (page == Page::NOTICE){
            if (MANAGE.contains(at)){
                managed++;
                page = Page::STORAGE;
            }else if (NOTICE_X.contains(at)){
                closed++;
                page = Page::GRUNT;
            }
            upgrades += UPGRADES.contains(at) ? 1 : 0;
        }else if (page == Page::STORAGE || page == Page::POKEMON){
            blind++;
            page = Page::POKEMON;
        }else if (page == Page::REWARD){
            rewards++;
            map = rewards >= 3;
        }
    }
    void drag(int, int, int, int) override{ blind++; }
    void go_back() override{
        backs++;
        map = page == Page::GRUNT;
        page = page == Page::POKEMON ? Page::STORAGE : Page::GRUNT;
    }
    QString screen_state(const cv::Mat&) override{ return page == Page::FIGHT ? "fight" : "other"; }
    void rocket_fight() override{ page = Page::REWARD; }
};

int run_storage_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto walk = [&](const QString& what, const std::function<void(FullGame&)>& set, const QString& result, const std::function<bool(const FullGame&)>& good){
        FullGame game;
        set(game);
        const double start = game.t;
        const QString got = rocket_battle(game);
        played++;
        if (got != result || !good(game) || game.blind > 0 || game.upgrades > 0){
            report << QString("FAILED: Team GO Rocket and the storage, %1: the walk ends with '%2' after %3 s, %4 taps on BATTLE, %5 on MANAGE POKÉMON, %6 on GO TO "
                              "UPGRADES, %7 on the X, %8 in the storage, %9 times BACK: ").arg(what, got).arg(game.t - start).arg(game.battles).arg(game.managed)
                .arg(game.upgrades).arg(game.closed).arg(game.blind).arg(game.backs) + game.told.mid(0, 12).join(" | ");
            failed++;
        }
    };
    using Page = FullGame::Page;
    //  The notice: closed with its X, and the walk ends there.
    const auto refused = [](const FullGame& g){ return g.battles == 1 && g.closed == 1 && g.managed == 0 && g.backs == 0 && g.page == Page::GRUNT && g.t < 1015; };
    walk("the game refuses the battle", [](FullGame&){}, "full", refused);
    walk("the notice is read a look later", [](FullGame& g){ g.unread = 1; }, "full", refused);
    walk("the notice is read two looks later, and the screens are not known", [](FullGame& g){ g.unread = 2; g.sure = false; }, "full", refused);
    //  Its button after all: back out of the storage, and no second BATTLE.
    walk("the notice is never read", [](FullGame& g){ g.unread = STEPS; }, "failed",
        [](const FullGame& g){ return g.battles == 1 && g.managed == 1 && g.page == Page::GRUNT && !g.map; });
    //  The storage and the page of a Pokémon, known by their words or by the classifier.
    for (const Page page : {Page::STORAGE, Page::POKEMON}){
        const QString name = page == Page::STORAGE ? "the storage" : "the page of a Pokémon";
        const auto out = [&](const FullGame& g){ return g.battles == 0 && g.page == Page::GRUNT && !g.map && g.backs == (page == Page::STORAGE ? 1 : 2); };
        walk(name, [&](FullGame& g){ g.page = page; }, "failed", out);
        walk(name + ", by its words", [&](FullGame& g){ g.page = page; g.sure = false; }, "failed", out);
        walk(name + ", without its words", [&](FullGame& g){ g.page = page; g.readable = false; }, "failed", out);
    }
    //  With room in the storage nothing changes: the rewards after the fight are tapped on, whatever the classifier makes of them.
    walk("room in the storage", [](FullGame& g){ g.full = false; }, "map", [](const FullGame& g){ return g.battles == 1 && g.rewards == 3 && g.backs == 0; });
    report << QString("rocket: %1 walks played with a full storage, %2 went wrong").arg(played).arg(failed);
    return failed;
}


//  ---- the pretend game with a lost fight: GOOD EFFORT! over your own trainer, and then the page with REMATCH and DONE
//  (28 December 2026: the places and the colours of that page on a real phone.  DONE is to be tapped, never REMATCH.)

class LostGame : public Pretend::Game, public Rocket::Host{
public:
    enum class Page{FIGHT, EFFORT, LOST, SPEECH, TEAM, OTHER, POKEMON};
    Page page = Page::FIGHT;
    Page after_done = Page::POKEMON;                    //  what DONE brings; POKEMON: the map
    Page after_fight = Page::EFFORT;
    bool read = true;                                   //  the reader gives DONE (REMATCH it never gives)
    const char* word = "DONE";                          //  ... and what it makes of it
    bool won = false;                                   //  the same two places with other buttons: a few taps beside them bring the Shadow Pokémon
    bool closes = true;                                 //  DONE does something
    int late = 0;                                       //  so many pictures of the page without the letters of DONE: they still come
    int fights = 0;                                     //  what happened
    int rematches = 0;
    int dones = 0;
    int others = 0;                                     //  taps on the page beside its two buttons
    int told_lost = 0;                                  //  how often the bot was told that the party has fainted (they get Revives)
    double fought_at = 0;                               //  when the fight was over

    void party_lost() override{ told_lost++; }

    cv::Mat picture() override{
        if (page == Page::EFFORT && t > fought_at + 5){
            page = Page::LOST;
        }
        if (page == Page::LOST){
            return Pretend::lost_fight(late-- <= 0);
        }
        cv::Mat img(CANVAS_H, CANVAS_W, CV_8UC3, cv::Scalar(128, 101, 59));
        if (page == Page::EFFORT){
            cv::putText(img, "GOOD EFFORT!", cv::Point(138, 1183), cv::FONT_HERSHEY_SIMPLEX, 6, cv::Scalar(255, 255, 255), 30, cv::LINE_AA);
        }else if (page == Page::OTHER){                 //  (a page that nobody has seen: a green button at the same place, and no DONE)
            cv::rectangle(img, box(0.300, 0.950, 0.050, 0.945), cv::Scalar(248, 253, 248), cv::FILLED);
            green_pill(img, box(REMATCH_BOX[1], REMATCH_BOX[3], REMATCH_BOX[0], REMATCH_BOX[2]), "");
        }
        return img;
    }
    Nav::Lines lines() override{
        switch (page){
        case Page::EFFORT:
            return {line_of(0.503, {{"EFFORT!", 0.650}})};
        case Page::LOST:
            return read && late < 0 ? Nav::Lines{line_of(0.836, {{word, 0.500}})} : Nav::Lines();
        case Page::TEAM:
            return {line_of(0.526, {{"CHOOSE", 0.413}, {"YOUR", 0.514}, {"PARTY", 0.601}})};
        case Page::SPEECH:                              //  (its words are of this check: with the one that the button has)
            return {line_of(0.727, {{"WE", 0.160}, {"ARE", 0.230}, {"DONE", 0.310}, {"HERE.", 0.400}})};
        default:
            return {};
        }
    }
    void touch(int x, int y) override{
        const cv::Point at(x, y);
        if (page == Page::LOST){
            if (Pretend::REMATCH_AT.contains(at)){
                rematches++;
                page = Page::TEAM;
            }else if (box(0.810, 0.860, 0.400, 0.600).contains(at)){
                dones++;
                page = closes ? after_done : page;
                map = closes && after_done == Page::POKEMON;
            }else{
                others++;
                page = won && others >= 3 ? Page::POKEMON : page;
            }
        }else if (page == Page::SPEECH){
            map = after_fight != Page::SPEECH;
            page = Page::POKEMON;
        }else if (page == Page::TEAM){
            map = DOOR.contains(at);
        }else if (page == Page::OTHER){
            others++;
            page = others >= 3 ? Page::POKEMON : page;
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{}
    std::pair<QString, double> screen_class(const cv::Mat&) override{
        return page == Page::POKEMON ? std::pair<QString, double>{"encounterScreen", 0.9} : std::pair<QString, double>{"onbekend", 0.0};
    }
    QString screen_state(const cv::Mat&) override{ return page == Page::FIGHT ? "fight" : "other"; }
    void rocket_fight() override{
        fights++;
        t += 99;
        fought_at = t;
        page = after_fight;
    }
};

int run_lost_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto walk = [&](const QString& what, const std::function<void(LostGame&)>& set, const QString& result, const QString& why, const std::function<bool(const LostGame&)>& good){
        LostGame game;
        set(game);
        const QString got = rocket_battle(game);
        const Parts::Result part = Parts::rocket_result(got, game.fights > 0, game.told);
        const double took = game.t - game.fought_at;
        played++;
        //  (Whatever is on the way: one fight, no rematch, and it does not take the two and a half minutes of 28 December 2026.  A party that lost is told once.)
        if (got != result || part.why != why.toStdString() || game.fights != 1 || game.rematches > 0 || took > 40 || game.told_lost != (why.isEmpty() ? 0 : 1) || !good(game)){
            report << QString("FAILED: Team GO Rocket, %1: the walk ends with '%2' (%3) %4 s after the fight, %5 on the map, %6 fights, %7 taps on REMATCH, %8 on DONE and "
                              "%9 beside them, told %10 times: ").arg(what, got, QString::fromStdString(part.why)).arg(took, 0, 'f', 0).arg(game.map ? "" : "not").arg(game.fights)
                .arg(game.rematches).arg(game.dones).arg(game.others).arg(game.told_lost) + game.told.mid(0, 12).join(" | ");
            failed++;
        }
    };
    using Page = LostGame::Page;
    const QString lost = "the fight was lost";
    const auto left = [](const LostGame& g){ return g.map && g.dones == 1 && g.others == 0; };
    walk("a lost fight on a real phone", [](LostGame&){}, "failed", lost, left);
    walk("a lost fight, and DONE is not read", [](LostGame& g){ g.read = false; }, "failed", lost, left);
    walk("a lost fight, and DONE is misread", [](LostGame& g){ g.word = "OONE"; }, "failed", lost, left);
    walk("a lost fight, and DONE comes later than REMATCH", [](LostGame& g){ g.late = 2; }, "failed", lost, [](const LostGame& g){ return g.map && g.dones == 1; });
    walk("a lost fight, and DONE comes later and is not read", [](LostGame& g){ g.late = 2; g.read = false; }, "failed", lost, [](const LostGame& g){ return g.map && g.dones == 1; });
    walk("the page of the party is there again after the fight", [](LostGame& g){ g.after_fight = Page::TEAM; }, "failed", "a party is asked for again after the fight - no second fight, leaving",
        [](const LostGame& g){ return g.map && g.dones == 0; });
    walk("a lost fight, and something is said before the map", [](LostGame& g){ g.after_done = Page::SPEECH; }, "failed", lost, left);
    //  Its DONE does nothing.
    const auto stays = [](const LostGame& g){ return !g.map && g.page == Page::LOST && g.dones == DONE_TRIES; };
    walk("a lost fight whose DONE does nothing", [](LostGame& g){ g.closes = false; }, "failed", "the fight was lost, and DONE did not close its page", stays);
    walk("a lost fight whose DONE is not read and does nothing", [](LostGame& g){ g.closes = false; g.read = false; }, "failed",
        "the fight was lost, and DONE did not close its page", stays);
    //  Not lost: what is said can have that word, and a green button at that place without DONE under it is another page (tapped on as before).
    const auto won = [&](const LostGame& g){ return g.dones == 0 && g.told.filter(lost).isEmpty(); };
    walk("a won fight, and what is said has the word DONE", [](LostGame& g){ g.after_fight = Page::SPEECH; }, "catch", "", won);
    walk("a won fight, and a page with a green button", [](LostGame& g){ g.after_fight = Page::OTHER; }, "catch", "", won);
    //  ... and so is one with another word under it: its second button could leave the Shadow Pokémon.
    walk("a won fight, and a page with two other buttons at the same places", [](LostGame& g){ g.after_fight = Page::LOST; g.word = "LATER"; g.won = true; }, "catch", "", won);

    const auto is = [&](const cv::Mat& shot, bool right, const char* what){
        played++;
        if (lost_page(shot) != right){
            report << QString("FAILED: Team GO Rocket, the page after a lost fight by its picture: ") + what;
            failed++;
        }
    };
    is(Pretend::lost_fight(), true, "it is not known");
    cv::Mat half;
    cv::resize(Pretend::lost_fight(), half, cv::Size(), 0.5, 0.5, cv::INTER_AREA);
    is(half, true, "it is not known on a smaller picture");
    is(Pretend::lost_fight(false), false, "it is seen without DONE");
    is(cv::Mat(), false, "it is seen on no picture");
    is(PartyGame().picture(), false, "the team page is taken for it");
    FullGame full;
    for (const FullGame::Page page : {FullGame::Page::GRUNT, FullGame::Page::NOTICE, FullGame::Page::POKEMON}){
        full.page = page;
        is(full.picture(), false, "a page with another green button is taken for it");
    }
    report << QString("rocket: %1 checks of a lost fight, %2 went wrong").arg(played).arg(failed);
    return failed;
}


//  ---- the pretend game where the best three against this Grunt are put in the party: what it says, the team page with the HP of the three, and the list
//  with its search

class PickGame : public Pretend::Game, public Rocket::Host{
public:
    enum class Page{GRUNT, TEAM, LIST, FIGHT};
    struct Pokemon{
        QString name;
        int cp;
        double health = 1.0;
    };
    Page page = Page::GRUNT;
    std::array<Pokemon, 3> party = {{{"METAGROSS", 3536}, {"ZAMAZENTA", 3554}, {"RILLABOOM", 3352}}};
    std::vector<Pokemon> storage = {{"METAGROSS", 3536}, {"ZAMAZENTA", 3554}, {"RILLABOOM", 3352}, {"KYOGRE", 3400}, {"SWAMPERT", 2974}, {"RHYPERIOR", 3100},
        {"GOLEM", 2650}, {"FERALIGATR", 2700}, {"PIDGEY", 505}};
    std::array<std::vector<Pokemon>, 3> best;           //  the ones that are wanted for each slot, the best first; none: this slot is good
    QString said = "DO YOU KNOW HOW HOT POKEMON FIRE BREATH CAN GET?";
    bool picks = true;
    bool opens = true;                                  //  a tap on a Pokémon opens the list
    bool types = true;                                  //  there is a keyboard to type with
    bool finds = true;                                  //  the search does something
    bool closes = true;                                 //  DONE closes the list
    bool bars = true;                                   //  the HP is seen
    bool names = true;                                  //  the names under the three are read
    bool field_seen = true;                             //  the word Search is read in an empty field
    bool numbers = true;                                //  the CP numbers are read with the rest of the screen, else only on their own
    int late = 0;                                       //  so many looks at the team page do not give the numbers
    int sticks = 0;                                     //  so many times the keyboard stays open after ENTER: the next tap only closes it
    int refuses = 0;                                    //  the CP of a Pokémon that the game does not take
    int lists = 0;                                      //  what happened
    int fights = 0;
    int asked = 0;
    QStringList searched;
    std::vector<std::pair<QString, int>> out;           //  left out
    Lineups::Party seen;                                //  the party as it was read last
    QString asked_for;
    bool revives = true;                                //  a party that loses gets Revives: ...
    std::vector<int> fought;                            //  ... the CP of the one that went into the fight, as the bot was told
    int unread = -1;                                    //  the CP of this one of the three is not read on the team page
    bool green = true;                                  //  USE THIS PARTY is green, else only its words are read

    bool revives_party() override{ return revives; }
    void party_fights(const std::array<int, 3>& cps) override{ fought.assign(cps.begin(), cps.end()); }

    bool picks_party() override{ return picks; }
    std::optional<Lineups::Choice> best_party(const QString& who, const Lineups::Party& now) override{
        asked++;
        asked_for = who;
        seen = now;
        Lineups::Choice choice;
        bool other = false;
        for (size_t i = 0; i < 3; i++){
            choice.party[i] = {now[i].name, now[i].cp};
            for (const Pokemon& one : best[i]){
                if (std::find(out.begin(), out.end(), std::pair<QString, int>{one.name, one.cp}) == out.end()){
                    choice.party[i] = {one.name, one.cp};
                    break;
                }
            }
            other = other || choice.party[i].second != now[i].cp;
        }
        return other ? std::optional<Lineups::Choice>(choice) : std::nullopt;
    }
    void leave_out(const QString& name, int cp) override{ out.emplace_back(name, cp); }
    bool type_in(const QString& text, int erase) override{
        if (!types){
            return false;
        }
        t += 0.05 * erase;
        m_keyboard = sticks > 0;
        sticks--;
        if (m_focus){
            m_field.chop(erase);
            m_field += text;
        }
        m_focus = false;
        searched << m_field;
        return true;
    }
    QStringList now_in() const{
        return {party[0].name, party[1].name, party[2].name};
    }

    cv::Mat picture() override{
        cv::Mat img(CANVAS_H, CANVAS_W, CV_8UC3, page == Page::LIST ? cv::Scalar(246, 255, 247) : cv::Scalar(128, 101, 59));
        if (page == Page::GRUNT){
            green_pill(img, BATTLE, "B      E");
        }else if (page == Page::LIST){
            cv::rectangle(img, box(0.790, 1.0, 0.0, 1.0), cv::Scalar(255, 255, 255), cv::FILLED);
            green_pill(img, DONE, "DONE");
        }else if (page == Page::TEAM){
            cv::rectangle(img, box(0.565, 0.944, 0.066, 0.933), cv::Scalar(243, 254, 248), cv::FILLED);
            if (green){
                green_pill(img, USE, "USE THIS PARTY");
            }
            for (size_t i = 0; bars && i < 3; i++){
                const double left = TILES[i] - 0.0448;
                cv::rectangle(img, box(0.7868, 0.7915, left, left + 0.0896), cv::Scalar(214, 222, 214), cv::FILLED);
                if (party[i].health > 0){               //  (green, then yellow and red)
                    cv::rectangle(img, box(0.7868, 0.7915, left, left + 0.0896 * party[i].health),
                        party[i].health >= 0.5 ? cv::Scalar(184, 237, 110) : cv::Scalar(90, 200, 250), cv::FILLED);
                }
            }
        }
        return img;
    }
    Nav::Lines lines() override{
        if (page == Page::GRUNT){
            Nav::Lines out_lines{line_of(0.609, {{"GRUNT", 0.175}}), line_of(0.675, {{"TEAM", 0.125}, {"GO", 0.200}, {"ROCKET", 0.280}})};
            if (!said.isEmpty()){
                Nav::Line quote = line_of(0.727, {{"QUOTE", 0.300}});
                quote.text = said;
                out_lines.push_back(quote);
            }
            return out_lines;
        }
        if (page == Page::FIGHT){
            return {};
        }
        if (page == Page::LIST){
            Nav::Lines shown{line_of(0.100, {{"TAGS", 0.269}, {"POKEMON", 0.729}})};
            if (!m_field.isEmpty()){
                shown.push_back(line_of(FIELD_Y, {{"SOMETHING", 0.527}}));
                shown.back().text = shown.back().words[0].text = m_field;
            }else if (field_seen){
                shown.push_back(line_of(FIELD_Y, {{"SEARCH", 0.527}}));
            }
            const std::vector<Pokemon> tiles = found();
            for (size_t i = 0; numbers && i < std::min<size_t>(tiles.size(), 3); i++){
                Nav::Line number = line_of(ROW_Y, {{"0", TILE_AT[i]}});
                number.text = number.words[0].text = QString::number(tiles[i].cp);
                shown.push_back(number);
            }
            shown.push_back(line_of(0.879, {{"CANCEL", 0.278}}));
            return shown;
        }
        Nav::Lines out_lines{line_of(0.526, {{"CHOOSE", 0.413}, {"YOUR", 0.514}, {"PARTY", 0.601}}),
            line_of(0.597, {{"RECOMMENDED", 0.403}, {"BATTLE", 0.576}, {"PARTY", 0.673}})};
        if (late-- > 0){
            return out_lines;
        }
        Nav::Line cp = line_of(0.674, {{"0", NUMBERS[0]}, {"0", NUMBERS[1]}, {"0", NUMBERS[2]}});
        Nav::Line name = line_of(0.822, {{"0", TILES[0]}, {"0", TILES[1]}, {"0", TILES[2]}});
        for (size_t i = 0; i < 3; i++){
            cp.words[i].text = QString::number(party[i].cp);
            name.words[i].text = party[i].name;
        }
        cp.text = QString("%1 %2 %3").arg(cp.words[0].text, cp.words[1].text, cp.words[2].text);
        if (!numbers){
            cp.words.pop_back();
        }
        if (unread >= 0){
            cp.words.erase(cp.words.begin() + unread);
        }
        if (!green){
            out_lines.push_back(line_of(0.864, {{"USE", 0.430}, {"THIS", 0.500}, {"PARTY", 0.570}}));
        }
        name.text = now_in().join(' ');
        out_lines.push_back(cp);
        if (names){
            out_lines.push_back(name);
        }
        return out_lines;
    }
    //  A piece of the screen on its own: the number that stands there.
    QString ocr_line(const cv::Mat& img, int) override{
        cv::Size whole;
        cv::Point corner;
        img.locateROI(whole, corner);
        const double x = (corner.x + img.cols / 2.0) / CANVAS_W;
        const double y = (corner.y + img.rows / 2.0) / CANVAS_H;
        const std::vector<Pokemon> tiles = found();
        for (size_t i = 0; i < 3; i++){
            if (page == Page::LIST && i < tiles.size() && std::abs(x - TILE_AT[i]) < 0.03 && std::abs(y - ROW_Y) < 0.01){
                return QString("cP %1").arg(tiles[i].cp);
            }
            if (page == Page::TEAM && late <= 0 && std::abs(x - TILES[i]) < 0.03 && std::abs(y - 0.674) < 0.01 && (int)i != unread){
                return QString("cpe%1").arg(party[i].cp);
            }
        }
        return QString();
    }
    void touch(int x, int y) override{
        const cv::Point at(x, y);
        if (page == Page::GRUNT){
            page = BATTLE.contains(at) ? Page::TEAM : page;
        }else if (page == Page::TEAM){
            if (USE.contains(at)){
                page = Page::FIGHT;
                return;
            }
            for (size_t i = 0; opens && i < 3; i++){
                if (box(0.696, 0.800, TILES[i] - 0.065, TILES[i] + 0.065).contains(at)){
                    page = Page::LIST;
                    m_slot = i;
                    m_field.clear();
                    m_chosen.reset();
                    lists++;
                }
            }
            map = map || DOOR.contains(at);
        }else if (page == Page::LIST){
            if (m_keyboard){
                m_keyboard = false;
                return;
            }
            m_focus = box(FIELD_Y - 0.02, FIELD_Y + 0.02, 0.05, 0.95).contains(at);
            const std::vector<Pokemon> tiles = found();
            for (size_t i = 0; i < std::min<size_t>(tiles.size(), 3); i++){
                if (box(ROW_Y + 0.01, ROW_Y + 0.13, TILE_AT[i] - 0.10, TILE_AT[i] + 0.10).contains(at) && tiles[i].cp != refuses){
                    m_chosen = tiles[i];
                }
            }
            if (CANCEL.contains(at)){
                page = Page::TEAM;
            }else if (closes && DONE.contains(at)){
                page = Page::TEAM;
                if (m_chosen.has_value()){
                    party[m_slot] = *m_chosen;
                }
            }
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{
        if (page == Page::LIST && !m_focus){
            page = Page::TEAM;
        }
        m_focus = false;                                //  (BACK closes the keyboard first)
    }
    std::pair<QString, double> screen_class(const cv::Mat&) override{
        return page == Page::LIST ? std::pair<QString, double>{"summaryScreen", 0.6} : std::pair<QString, double>{"rocketScreen", 0.9};
    }
    QString screen_state(const cv::Mat&) override{ return page == Page::FIGHT ? "fight" : "other"; }
    void rocket_fight() override{
        fights++;
        map = true;
    }

private:
    //  The Pokémon that the search shows ("Kyogre&cp3400").
    std::vector<Pokemon> found() const{
        std::vector<Pokemon> shown;
        const QStringList parts = m_field.split('&');
        for (const Pokemon& one : storage){
            if (m_field.isEmpty() || !finds || (parts.size() == 2 && one.name.startsWith(parts[0], Qt::CaseInsensitive) && parts[1] == QString("cp%1").arg(one.cp))){
                shown.push_back(one);
            }
        }
        return shown;
    }
    static constexpr double FIELD_Y = 0.431;
    static constexpr double ROW_Y = 0.603;
    static constexpr std::array<double, 3> TILE_AT = {0.197, 0.500, 0.803};
    size_t m_slot = 0;
    QString m_field;
    bool m_focus = false;
    bool m_keyboard = false;
    std::optional<Pokemon> m_chosen;
};


//  ---- the pretend game with a leader: the name plate, and between BATTLE and the team page the question 'Use your Rocket Radar?'

const cv::Rect CARD(94, 401, 1577, 1402);                       //  the places and the colours of a real phone, 28 December 2026
const cv::Rect YES(388, 1163, 993, 242);
const cv::Rect NO(830, 1555, 111, 52);
const cv::Rect PLATE(156, 1297, 722, 93);                       //  the letters of Leader Sierra
//  The colour of YES (red, green, blue) at these columns.
struct Shade{
    int x;
    cv::Vec3d colour;
};
const std::array<Shade, 8> SHADES = {{{388, {163, 221, 149}}, {500, {161, 220, 150}}, {700, {140, 217, 153}}, {884, {114, 214, 157}}, {1100, {84, 210, 163}},
    {1260, {64, 207, 166}}, {1320, {36, 204, 171}}, {1380, {36, 204, 171}}}};
const int DULL_TO = 512;                                        //  the left end of such a button in other pictures of that phone, up to this column: just not
const cv::Scalar DULL(148, 218, 162);                           //  green any more for Vision::wide_buttons()

class LeaderGame : public PickGame{
public:
    bool asking = false;                                //  the question is on the screen
    QString plate = "LEADER FA";                        //  what the reader makes of the name plate on the whole screen, and on its own
    QString plate_alone = "Leader Sierra";
    bool reads_yes = false;                             //  the reader sees the words
    bool reads_no = false;
    bool green = true;                                  //  YES is a green button, else one of a colour that nobody knows
    bool dull = false;                                  //  ... with a left end that is not green enough
    double slow = 0;                                    //  so many seconds after the tap on YES the team page comes
    int moved = 0;                                      //  the question stands so many pixels lower
    bool yes_works = true;
    bool no_works = true;
    bool back_works = true;
    int yes = 0;                                        //  what was tapped
    int no = 0;
    int backs = 0;
    int beside = 0;                                     //  ... none of these: the empty card or what is behind it

    LeaderGame(){
        said = "I ENVY YOU—YOU GET TO BATTLE ME!";
    }

    cv::Mat picture() override{
        if (asking && m_taken.has_value() && t >= *m_taken){
            asking = false;
            page = Page::TEAM;
        }
        if (asking){
            return question();
        }
        cv::Mat img = PickGame::picture();
        if (page == Page::GRUNT){                       //  (the letters stand over white clothes in the shade)
            cv::rectangle(img, cv::Rect(640, 700, 460, 900), cv::Scalar(205, 214, 214), cv::FILLED);
            cv::putText(img, "Leader Sierra", cv::Point(PLATE.x, PLATE.y + PLATE.height), cv::FONT_HERSHEY_SIMPLEX, 3.4, cv::Scalar(255, 255, 255), 14, cv::LINE_AA);
        }
        return img;
    }
    Nav::Lines lines() override{
        if (asking){
            Nav::Lines out_lines{line_of(0.262, {{"Use", 0.300}, {"your", 0.400}, {"Rocket", 0.520}, {"Radar?", 0.660}}),
                line_of(0.345, {{"You", 0.210}, {"can", 0.280}, {"continue", 0.390}, {"using", 0.510}, {"your", 0.600}, {"Rocket", 0.710}}),
                line_of(0.380, {{"Radar", 0.260}, {"until", 0.360}, {"you", 0.430}, {"win", 0.500}, {"the", 0.570}, {"battle!", 0.670}})};
            if (reads_yes){
                out_lines.push_back(line_of(0.581 + (double)moved / CANVAS_H, {{"YES", 0.500}}));
            }
            if (reads_no){
                out_lines.push_back(line_of(0.716 + (double)moved / CANVAS_H, {{"NO", 0.500}}));
            }
            return out_lines;
        }
        if (page != Page::GRUNT){
            return PickGame::lines();
        }
        Nav::Lines out_lines{line_of(0.609, {{"PLATE", 0.250}}),
            line_of(0.675, {{"TEAM", 0.125}, {"GO", 0.200}, {"ROCKET", 0.280}, {"LEADER", 0.400}}), line_of(0.727, {{"QUOTE", 0.300}})};
        out_lines[0].text = plate;
        out_lines[2].text = said;
        return out_lines;
    }
    //  The name plate on its own: nothing but its letters, black on white, or nobody can read it.
    QString ocr_line(const cv::Mat& img, int line_count) override{
        if (page != Page::GRUNT || asking){
            return PickGame::ocr_line(img, line_count);
        }
        const double black = img.channels() == 1 ? 1 - (double)cv::countNonZero(img) / (double)img.total() : 1.0;
        return black > 0.03 && black < 0.15 ? plate_alone : QString();
    }
    void touch(int x, int y) override{
        const cv::Point at(x, y);
        if (!asking){
            asking = page == Page::GRUNT && BATTLE.contains(at);
            if (!asking && page != Page::GRUNT){
                PickGame::touch(x, y);
            }
            return;
        }
        const cv::Rect around(NO.x - 60, NO.y - 40 + moved, NO.width + 120, NO.height + 80);
        if ((YES + cv::Point(0, moved)).contains(at)){
            yes++;
            if (slow > 0){
                m_taken = m_taken.value_or(t + slow);
                return;
            }
            asking = !yes_works;
            page = yes_works ? Page::TEAM : page;
        }else if (around.contains(at)){
            no++;
            asking = !no_works;
        }else{
            beside++;
        }
    }
    void go_back() override{
        if (asking){
            backs++;
            asking = !back_works;
        }else{
            PickGame::go_back();
        }
    }

private:
    cv::Mat question() const{
        cv::Mat img(CANVAS_H, CANVAS_W, CV_8UC3);
        for (int y = 0; y < img.rows; y++){             //  (what is behind the card: from green to blue)
            const double low = (double)y / img.rows;
            img.row(y).setTo(cv::Scalar(150 + 30 * low, 220 - 90 * low, 160 - 120 * low));
        }
        cv::rectangle(img, CARD, cv::Scalar(250, 252, 251), cv::FILLED);
        const int round = YES.height / 2;
        cv::Mat shape(YES.size(), CV_8UC1, cv::Scalar(0));
        cv::rectangle(shape, cv::Rect(round, 0, YES.width - 2 * round, YES.height), cv::Scalar(255), cv::FILLED);
        cv::circle(shape, cv::Point(round, round), round, cv::Scalar(255), cv::FILLED);
        cv::circle(shape, cv::Point(YES.width - 1 - round, round), round, cv::Scalar(255), cv::FILLED);
        cv::Mat button(YES.size(), CV_8UC3, cv::Scalar(210, 190, 200));
        for (size_t i = 1; green && i < SHADES.size(); i++){
            for (int x = SHADES[i - 1].x; x <= SHADES[i].x; x++){
                const double part = (double)(x - SHADES[i - 1].x) / (SHADES[i].x - SHADES[i - 1].x);
                const cv::Vec3d colour = SHADES[i - 1].colour * (1 - part) + SHADES[i].colour * part;
                button.col(x - YES.x).setTo(dull && x < DULL_TO ? DULL : cv::Scalar(colour[2], colour[1], colour[0]));
            }
        }
        button.copyTo(img(YES + cv::Point(0, moved)), shape);
        cv::putText(img, "YES", cv::Point(817, 1309 + moved), cv::FONT_HERSHEY_SIMPLEX, 2.0, cv::Scalar(255, 255, 255), 8, cv::LINE_AA);
        cv::putText(img, "NO", cv::Point(NO.x, NO.y + NO.height + moved), cv::FONT_HERSHEY_SIMPLEX, 2.0, cv::Scalar(151, 197, 72), 8, cv::LINE_AA);
        return img;
    }

    std::optional<double> m_taken;                      //  the moment that YES is taken
};

int run_leader_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const QStringList chosen{"KYOGRE", "ZAMAZENTA", "SWAMPERT"};
    const QStringList recommended{"METAGROSS", "ZAMAZENTA", "RILLABOOM"};
    const auto walk = [&](const QString& what, const std::function<void(LeaderGame&)>& set, const QString& result, double seconds,
                          const std::function<bool(const LeaderGame&)>& good){
        LeaderGame game;
        game.best[0] = {{"KYOGRE", 3400}};
        game.best[2] = {{"SWAMPERT", 2974}};
        set(game);
        const double start = game.t;
        const QString got = rocket_battle(game);
        played++;
        if (got != result || game.t - start > seconds || !good(game)){
            report << QString("FAILED: a leader of Team GO Rocket, %1: '%2' after %3 s, %4 taps on YES, %5 on NO, %6 beside them, %7 times BACK, %8 fights with %9: ")
                .arg(what, got).arg(game.t - start).arg(game.yes).arg(game.no).arg(game.beside).arg(game.backs).arg(game.fights).arg(game.now_in().join(", "))
                + game.told.mid(0, 14).join(" | ");
            failed++;
        }
    };
    const auto told = [](const LeaderGame& g, const QString& text){ return g.told.join('\n').contains(text); };
    //  The whole way: who it is, YES, the best three against this one, the fight.
    const auto fought = [&](const LeaderGame& g, const QString& who){
        return g.fights == 1 && g.yes == 1 && g.no == 0 && g.backs == 0 && g.asked_for == who && g.now_in() == chosen;
    };
    const auto straight = [&](const LeaderGame& g){ return fought(g, "sierra") && g.beside == 0; };
    walk("the question of a real phone, without its words", [](LeaderGame&){}, "map", 60, [&](const LeaderGame& g){
        return straight(g) && told(g, "this is Sierra") && told(g, "Radar?' - YES, the green button (");
    });
    walk("YES and NO are read", [](LeaderGame& g){ g.reads_yes = g.reads_no = true; }, "map", 60, straight);
    walk("only NO is read", [](LeaderGame& g){ g.reads_no = true; }, "map", 60, straight);
    for (const int moved : {-60, -21, 34}){
        walk(QString("the question stands %1 pixels lower").arg(moved), [&](LeaderGame& g){ g.moved = moved; }, "map", 60, straight);
    }
    walk("the left end of YES is not green enough", [](LeaderGame& g){ g.dull = true; }, "map", 60, [&](const LeaderGame& g){
        return straight(g) && told(g, "Radar?' - YES, the green button (");
    });
    walk("the team page comes 3 seconds after YES", [](LeaderGame& g){ g.slow = 3; }, "map", 60, [](const LeaderGame& g){ return g.fights == 1 && g.no + g.backs + g.beside == 0; });
    //  YES is not seen either: the places where it can be, one after the other.  (One of them can be NO there: then BATTLE is tapped again.)
    for (const int moved : {-350, -110, 0, 110}){
        walk(QString("YES is not green, and %1 pixels lower").arg(moved), [&](LeaderGame& g){ g.green = false; g.moved = moved; }, "map", 60,
            [&](const LeaderGame& g){ return g.fights == 1 && g.yes == 1 && g.now_in() == chosen && g.no + g.beside < RADAR_LOOKS && g.backs == 0; });
    }
    //  The name: by the plate alone, by the line alone, and by neither.
    const auto stranger = [](LeaderGame& g){ g.said = "A LINE THAT NOBODY KNOWS"; };
    walk("the line is not known", stranger, "map", 60, straight);
    walk("the line is not known, and it is Arlo", [&](LeaderGame& g){ stranger(g); g.plate_alone = "Leader.Arlo"; }, "map", 60, [&](const LeaderGame& g){ return fought(g, "arlo"); });
    walk("the name is read with the rest of the screen", [&](LeaderGame& g){ stranger(g); g.plate = "LEADER CLIFF"; }, "map", 60, [&](const LeaderGame& g){ return fought(g, "cliff"); });
    walk("the plate is not read", [](LeaderGame& g){ g.plate_alone.clear(); }, "map", 60, straight);
    walk("nothing says who it is", [&](LeaderGame& g){ stranger(g); g.plate_alone.clear(); }, "map", 60, [&](const LeaderGame& g){
        return g.fights == 1 && g.yes == 1 && g.asked == 0 && g.now_in() == recommended && told(g, "it was not read who this is");
    });
    //  The question stays: closed in seconds, and the last line says why.
    const QString why = "rocket: 'Use your Rocket Radar?' does not take YES - leaving";
    const auto closed = [&](const LeaderGame& g){ return g.fights == 0 && g.yes == RADAR_LOOKS && g.beside == 0 && !g.asking && !g.map && g.told.last() == why; };
    walk("YES does nothing", [](LeaderGame& g){ g.yes_works = false; }, "failed", 15, [&](const LeaderGame& g){ return closed(g) && g.no == 1 && g.backs == 0; });
    walk("YES does nothing, and NO is read", [](LeaderGame& g){ g.yes_works = false; g.reads_no = true; }, "failed", 15,
        [&](const LeaderGame& g){ return closed(g) && g.no == 1 && g.backs == 0; });
    walk("YES and NO do nothing", [](LeaderGame& g){ g.yes_works = g.no_works = false; }, "failed", 20, [&](const LeaderGame& g){ return closed(g) && g.no == 1 && g.backs == 1; });
    walk("nothing closes the question", [](LeaderGame& g){ g.yes_works = g.no_works = g.back_works = false; }, "failed", 25, [&](const LeaderGame& g){
        return g.fights == 0 && g.asking && g.yes == RADAR_LOOKS && g.no + g.backs == LEAVE_LOOKS && g.told.last() == why;
    });
    walk("nothing is seen of YES and it does nothing", [](LeaderGame& g){ g.green = g.yes_works = false; }, "failed", 20, [&](const LeaderGame& g){
        return g.fights == 0 && !g.asking && g.yes + g.beside == RADAR_LOOKS && g.no == 0 && g.backs == 1 && g.told.last() == why;
    });
    //  YES is taken after all, when the question is given up: the walk does not end on the team page, where BACK does nothing.
    for (const double slow : {7.4, 8.5, 10.5}){
        walk(QString("the team page comes %1 seconds after YES").arg(slow), [&](LeaderGame& g){ g.slow = slow; g.no_works = g.back_works = false; }, "failed", 25,
            [&](const LeaderGame& g){ return g.fights == 0 && g.map && g.told.last() == why; });
    }
    report << QString("rocket: %1 walks played to a leader, %2 went wrong").arg(played).arg(failed);
    return failed;
}

}


int run_rocket_party_checks(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto walk = [&](const QString& what, const std::function<void(PickGame&)>& set, const QStringList& party, const std::function<bool(const PickGame&)>& good){
        PickGame game;
        game.best[0] = {{"KYOGRE", 3400}, {"FERALIGATR", 2700}};
        game.best[2] = {{"SWAMPERT", 2974}, {"RHYPERIOR", 3100}, {"GOLEM", 2650}};
        set(game);
        const double start = game.t;
        const QString got = rocket_battle(game);
        played++;
        //  (Whatever happens on the way: the battle is fought, once, and the choice does not take longer than it may.)
        std::vector<int> cps = game.revives ? std::vector<int>{game.party[0].cp, game.party[1].cp, game.party[2].cp} : std::vector<int>();
        if (game.unread >= 0){
            cps[(size_t)game.unread] = 0;               //  (the others get their Revives)
        }
        if (got != "map" || game.fights != 1 || game.now_in() != party || game.t - start > SECONDS + 60 || game.fought != cps || !good(game)){
            report << QString("FAILED: the party against Team GO Rocket, %1: '%2' after %3 s, %4 fights with %5%10, %6 lists, searched for %7, %8 left out: %9")
                .arg(what, got).arg(game.t - start).arg(game.fights).arg(game.now_in().join(", ")).arg(game.lists).arg(game.searched.join(" ")).arg(game.out.size())
                .arg(game.told.join(" | "), game.fought == cps ? "" : " (the bot was told of others)");
            failed++;
        }
    };
    const QStringList recommended{"METAGROSS", "ZAMAZENTA", "RILLABOOM"};
    const QStringList chosen{"KYOGRE", "ZAMAZENTA", "SWAMPERT"};
    const auto told = [](const PickGame& g, const QString& text){ return g.told.join('\n').contains(text); };

    walk("two of the three are changed", [](PickGame&){}, chosen, [&](const PickGame& g){
        return g.lists == 2 && g.out.empty() && g.asked_for == "fire" && g.seen[1].name == "ZAMAZENTA" && g.searched == QStringList{"KYOGRE&cp3400", "SWAMPERT&cp2974"} && told(g, "this is the fire Grunt");
    });
    walk("the party is good as it is", [](PickGame& g){ g.best = {}; }, recommended, [](const PickGame& g){ return g.lists == 0 && g.asked == 1; });
    walk("the choice is off", [](PickGame& g){ g.picks = false; }, recommended, [](const PickGame& g){ return g.lists == 0 && g.asked == 0; });
    walk("the Revives are off: the party is not read for them", [](PickGame& g){ g.picks = false; g.revives = false; }, recommended, [](const PickGame& g){ return g.fought.empty(); });
    walk("only the words of USE THIS PARTY are seen", [](PickGame& g){ g.green = false; }, recommended, [](const PickGame& g){ return g.lists == 0; });
    for (const int slot : {0, 1, 2}){
        walk(QString("the CP in slot %1 is not read").arg(slot + 1), [&](PickGame& g){ g.unread = slot; }, recommended, [](const PickGame& g){ return g.lists == 0; });
    }
    walk("it was not read who it is", [](PickGame& g){ g.said.clear(); }, recommended, [&](const PickGame& g){
        return g.lists == 0 && g.asked == 0 && told(g, "it was not read who this is");
    });
    walk("the names of the party are not read", [](PickGame& g){ g.names = false; }, chosen, [](const PickGame& g){ return g.lists == 2 && g.seen[1].name.isEmpty(); });
    walk("the numbers are only read on their own", [](PickGame& g){ g.numbers = false; }, chosen, [](const PickGame& g){ return g.lists == 2 && g.out.empty(); });
    walk("the numbers come a look later", [](PickGame& g){ g.late = 2; }, chosen, [](const PickGame& g){ return g.lists == 2; });
    //  The HP: the game does not heal after such a battle.
    walk("the best one has lost most of its HP", [](PickGame& g){ g.storage[3].health = 0.3; }, {"FERALIGATR", "ZAMAZENTA", "SWAMPERT"}, [&](const PickGame& g){
        return g.lists == 3 && g.out.size() == 1 && g.out[0].first == "KYOGRE";
    });
    walk("a Pokémon with two thirds of its HP", [](PickGame& g){ g.storage[3].health = 0.66; }, chosen, [](const PickGame& g){
        return g.lists == 2 && std::abs(g.seen[0].health - 0.66) < 0.03 && g.seen[1].health > 0.97;
    });
    walk("the HP is not seen on this phone", [](PickGame& g){ g.bars = false; }, chosen, [](const PickGame& g){ return g.lists == 2 && g.out.empty(); });
    //  The list.
    walk("the best one is not there any more", [](PickGame& g){ g.storage.erase(g.storage.begin() + 3); }, {"FERALIGATR", "ZAMAZENTA", "SWAMPERT"},
        [](const PickGame& g){ return g.lists == 3 && g.out.size() == 1; });
    walk("the keyboard stays open", [](PickGame& g){ g.sticks = 1; }, chosen, [](const PickGame& g){ return g.lists == 3 && g.out.empty(); });
    walk("the game does not take one of them", [](PickGame& g){ g.refuses = 2974; }, {"KYOGRE", "ZAMAZENTA", "RHYPERIOR"}, [](const PickGame& g){ return g.out.size() == 1; });
    //  It does not work out: the recommended party fights.
    walk("the list does not open", [](PickGame& g){ g.opens = false; }, recommended, [&](const PickGame& g){ return told(g, "did not open"); });
    walk("nothing can be typed", [](PickGame& g){ g.types = false; }, recommended, [&](const PickGame& g){ return g.lists == 1 && told(g, "cannot be typed"); });
    walk("the search field is not read", [](PickGame& g){ g.field_seen = false; }, recommended, [&](const PickGame& g){ return g.lists == 1 && told(g, "search field"); });
    walk("the storage is that of another trainer", [](PickGame& g){ g.storage = {{"PIDGEY", 505}, {"RATTATA", 300}}; }, recommended, [&](const PickGame& g){
        return g.lists == 3 && told(g, "3 Pokémon could not be put in the party");
    });
    report << QString("the party against Team GO Rocket: %1 walks played on the pretend team page, %2 went wrong").arg(played).arg(failed);
    return failed;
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
    int failed = run_lost_checks(report);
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
    failed += run_storage_checks(report);
    failed += run_leader_checks(report);
    return failed + run_party_checks(report);
}


}
}
}
}
