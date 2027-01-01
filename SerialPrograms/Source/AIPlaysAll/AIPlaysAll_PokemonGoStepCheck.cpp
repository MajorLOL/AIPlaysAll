/*  AIPlaysAll Pokemon GO Step Check (one step of the bot, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_step_golden.py holds little stories of step() of gamebot.py (and of heat_wait(), leave_group_screen(),
 *  is_rocket_text(), storage_full() and pause_catching()), played on a pretend phone with a pretend clock (see AIPlaysAll_PokemonGoStory.h):
 *  for every call the events in the order in which they happened.  What the code was GIVEN: the screenshots, the answers of the screen
 *  classifier, of the detector of buttons and of the text readers, the temperatures, what Android says of the power state, and what the parts
 *  that are not in this part answered and how long they took (the layout check, the lock screen, the quests, the Team Rocket battle, the map,
 *  the stop and the catch screen).  What it DID: the taps and BACK, the waits, the log lines, the pictures that are kept, the calls of those
 *  parts, and at the end of every call what it returned (or raised) and what it remembers.  The first event that differs ends that story.
 *
 *  What only the C++ bot does at a PokéStop with Team GO Rocket while the storage is full is not in those stories: check_full_storage() plays it
 *  on a pretend game (AIPlaysAll_PokemonGoPretend.h).  check_lost_fight() does so with the page after a lost fight that the battle did not get away from,
 *  and check_revives_left() with the list of a Revive that was still open.
 *
 */

#include <cmath>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoStep.h"
#include "AIPlaysAll_PokemonGoStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Step{

namespace{

using Story::Abort;
using Story::describe;
using Story::num;
using Story::optional_num;
using Story::same;
using Catch::Detection;


class Replay : public Story::Host, public Step::Host{
public:
    Replay(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache)
        : Story::Host(test_case, start, cache)
    {
    }

    //  The state of the layout check and of the screen: the host's own (the story's parts change them).
    bool m_screen_ok = true;
    QString m_layout = "confirmed";

    //  ---- Loop::Host (the check for the map is the real one: the pictures decide)
    bool on_map(const cv::Mat& img) override{ return Loop::map_visible(img); }

    //  ---- Flow::Host / Map::Host: what a step does by itself
    void swipe_async(int x1, int y1, int x2, int y2, int ms) override{
        const QString doing = QString("a swipe without waiting (%1, %2) to (%3, %4) in %5 ms").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out("swipe_async", doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail("the swipe differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }
    void restart_game() override{ out("restart_game", "the game is started again"); }

    //  ---- Catch::Host (the detector of buttons is used by tap_button(); the rest belongs to the catch screen, which is a seam here)
    std::vector<Detection> buttons(const cv::Mat& img) override{
        const int frame = index_of(img);
        const QJsonArray event = input("buttons", QString("a look of the detector of buttons at the picture %1").arg(frame));
        if (event.at(2).toInt() != frame){
            fail("the look differs: the Python code looked at " + describe(event) + ", the port at the picture " + QString::number(frame));
        }
        std::vector<Detection> found;
        for (const QJsonValue& v : event.at(3).toArray()){
            found.push_back(Story::detection_of(v.toArray()));
        }
        return found;
    }
    bool quick_live() override{ return quick_was_live(); }
    double throw_ball(std::optional<bool>&) override{ fail("the code threw a ball"); }
    QString ball() override{ fail("the code asked which ball is wanted"); }
    QStringList berry_order() override{ fail("the code asked which berries are wanted"); }
    std::optional<QString> tray_table(const cv::Mat&) override{ fail("the code read the berry tray"); }
    double step() override{ fail("the code made a step of the bot while finishing a catch"); }

    //  ---- Step::Host
    std::pair<std::optional<double>, std::optional<double>> read_heat() override{
        const QJsonArray event = input("heat", "the temperatures are read");
        const auto value = [&](int i){ return event.at(i).isNull() ? std::optional<double>() : std::optional<double>(event.at(i).toDouble()); };
        return {value(2), value(3)};
    }
    bool screen_ok() override{ return m_screen_ok; }
    QString layout_state() override{ return m_layout; }
    bool layout_adapt(const QString& why) override{
        const QJsonArray event = input("layout_adapt", "the display is adapted: " + why);
        if (event.at(2).toString() != why){
            fail("the reason differs: the Python code said '" + event.at(2).toString() + "', the port: '" + why + "'");
        }
        m_layout = event.at(4).toString();
        m_screen_ok = event.at(5).toBool();
        return event.at(3).toBool();
    }
    void wait_unsupported() override{ out("wait_unsupported", "waiting for a screen that is supported"); }
    void layout_watch() override{
        const QJsonArray event = input("layout_watch", "a look at whether the layout changed");
        m_layout = event.at(2).toString();
        m_screen_ok = event.at(3).toBool();
    }
    void layout_verify(const cv::Mat& img) override{
        const int frame = index_of(img);
        const QJsonArray event = input("layout_verify", QString("a check of the layout on the picture %1").arg(frame));
        if (event.at(2).toInt() != frame){
            fail("the check of the layout differs: the Python code looked at " + describe(event) + ", the port at the picture " + QString::number(frame));
        }
        m_layout = event.at(3).toString();
        m_screen_ok = event.at(4).toBool();
    }
    QString power_state() override{ return input("power", "the power state of the phone is asked").at(2).toString(); }
    void key_wakeup() override{ out("wakeup", "the phone is woken"); }
    void unlock() override{ out("unlock", "the lock screen is taken away"); }
    cv::Mat unlock_game(const cv::Mat& img) override{
        const int frame = index_of(img);
        const QJsonArray event = input("unlock_game", QString("the game is woken (picture %1)").arg(frame));
        if (event.at(2).toInt() != frame){
            fail("the picture differs: the Python code woke " + describe(event) + ", the port the picture " + QString::number(frame));
        }
        return picture(event.at(3).toInt());
    }
    cv::Mat quick_screenshot_grab(const std::function<void()>& on_grab) override{
        const cv::Mat img = shot("quick");
        on_grab();
        return img;
    }
    bool quests_due(const cv::Mat& img) override{
        const int frame = index_of(img);
        const QJsonArray event = input("quests_due", QString("a look at whether the quests are due (picture %1)").arg(frame));
        if (event.at(2).toInt() != frame){
            fail("the look differs: the Python code looked at " + describe(event) + ", the port at the picture " + QString::number(frame));
        }
        return event.at(3).toBool();
    }
    QString claim_quests() override{ return answer("claim_quests", "the quests are claimed"); }
    bool eggs_due(const cv::Mat& img) override{
        index_of(img);                              //  (the port looks for the gold ball on it: a picture of the story, or this fails)
        const QJsonArray event = input("eggs_due", "a look at whether it is time for the eggs");
        return event.at(2).toBool();
    }
    QString incubate_eggs() override{ return answer("incubate_eggs", "an egg is put in an incubator"); }
    QString rocket_battle() override{ return answer("rocket_battle", "the Team GO Rocket battle"); }
    double do_map(const cv::Mat& img) override{ return part("do_map", img); }
    double do_pokestop(const cv::Mat& img) override{ return part("do_pokestop", img); }
    double do_encounter(const cv::Mat& img) override{ return part("do_encounter", img); }
    void resume_catch_later(double seconds) override{
        const QJsonArray event = out("resume_catch_later", "catching is switched on again later");
        if (std::abs(event.at(2).toDouble() - seconds) > 1e-6){
            fail(QString("the time differs: the Python code did %1, the port: %2").arg(describe(event)).arg(seconds));
        }
    }

private:
    QString answer(const char* kind, const QString& doing){
        const QJsonArray event = input(kind, doing);
        if (event.at(3).isString()){
            throw std::runtime_error(event.at(3).toString().toStdString());
        }
        return event.at(2).toString();
    }
    double part(const char* kind, const cv::Mat& img){
        const int frame = index_of(img);
        const QJsonArray event = input(kind, QString("%1 on the picture %2").arg(kind).arg(frame));
        if (event.at(2).toInt() != frame){
            fail(QString("the picture differs: the Python code did %1, the port: %2 on the picture %3").arg(describe(event), kind).arg(frame));
        }
        return event.at(3).toDouble();
    }
};


//  What the code remembers, as the stories hold it.
QJsonValue point_json(const std::optional<Point>& p){
    return p.has_value() ? QJsonValue(QJsonArray{p->x, p->y}) : QJsonValue(QJsonValue::Null);
}
QJsonArray swipe_json(const Map::Swipe& s){
    return QJsonArray{s.x1, s.y1, s.x2, s.y2, s.ms};
}

QJsonObject state_json(Replay& host, const Map::State& map, const State& st){
    QJsonObject out;
    out.insert("away", QJsonObject{{"since", optional_num(st.away_since)}});
    out.insert("catch", map.catching);
    QJsonArray cooldown;
    for (const Map::Cool& c : map.cooldown){
        cooldown.append(QJsonArray{c.x, c.y, num(c.until)});
    }
    out.insert("cooldown", cooldown);
    QJsonArray misses;
    for (const Map::Cool& m : map.misses){
        misses.append(QJsonArray{m.x, m.y, num(m.until)});
    }
    out.insert("misses", misses);
    out.insert("enc", QJsonObject{
        {"ball_set", map.enc.ball_set}, {"berry", map.enc.berry}, {"caught", map.enc.caught}, {"start", num(map.enc.start)},
        {"t_result", num(map.enc.t_result)}, {"t_tap", num(map.enc.t_tap)}, {"t_throw", num(map.enc.t_throw)}, {"throws", map.enc.throws},
    });
    out.insert("handoff", QJsonObject{
        {"img", map.handoff.img.empty() ? QJsonValue(QJsonValue::Null) : QJsonValue(host.index_of(map.handoff.img))},
        {"t", num(map.handoff.t)},
    });
    out.insert("health", QJsonObject{{"ok", st.health.ok}, {"t", num(st.health.t)}});
    out.insert("heat", QJsonObject{
        {"phone", optional_num(st.heat.phone)}, {"pi", optional_num(st.heat.pi)}, {"since", optional_num(st.heat.since)}, {"t", num(st.heat.t)},
    });
    QJsonValue alt = QJsonValue(QJsonValue::Null);
    if (map.last_tap.alt.has_value()){
        QJsonArray list;
        for (const Point& p : *map.last_tap.alt){
            list.append(QJsonArray{p.x, p.y});
        }
        alt = list;
    }
    out.insert("last_tap", QJsonObject{
        {"alt", alt}, {"kind", map.last_tap.kind.has_value() ? QJsonValue(*map.last_tap.kind) : QJsonValue(QJsonValue::Null)},
        {"near", map.last_tap.near}, {"xy", point_json(map.last_tap.xy)},
    });
    out.insert("layout", host.m_layout);
    out.insert("near_state", QJsonObject{{"until", num(map.near_until)}});
    out.insert("perf", QJsonObject{{"shot", num(map.perf.shot)}, {"t_step", optional_num(map.perf.t_step)}, {"total", num(map.perf.total)}});
    const Map::Rotation& r = map.rotation;
    QJsonValue fired = QJsonValue(QJsonValue::Null);
    if (r.fired.has_value()){
        fired = QJsonObject{{"swipe", swipe_json(r.fired->swipe)}, {"t", num(r.fired->t)}};
    }
    out.insert("rotation", QJsonObject{
        {"armed", r.armed.has_value() ? QJsonValue(QJsonArray{swipe_json(*r.armed), 0}) : QJsonValue(QJsonValue::Null)},
        {"armed_at", num(r.armed_at)}, {"dir", r.dir}, {"fired", fired}, {"goal", num(r.goal)}, {"steps", r.steps}, {"turned", num(r.turned)},
    });
    out.insert("same_screen", QJsonObject{
        {"count", st.same_screen.count}, {"name", st.same_screen.name.has_value() ? QJsonValue(*st.same_screen.name) : QJsonValue(QJsonValue::Null)},
    });
    out.insert("screen_ok", host.m_screen_ok);
    return out;
}

std::optional<Point> point_of(const QJsonValue& v){
    if (!v.isArray()){
        return std::nullopt;
    }
    return Point{v.toArray().at(0).toInt(), v.toArray().at(1).toInt()};
}
Map::Swipe swipe_of(const QJsonArray& a){
    Map::Swipe s;
    s.x1 = a.at(0).toInt();
    s.y1 = a.at(1).toInt();
    s.x2 = a.at(2).toInt();
    s.y2 = a.at(3).toInt();
    s.ms = a.at(4).toInt();
    return s;
}

//  What a story (or a call of it) starts with (restore() and apply() of the generator): the things that the code remembers, with some of them
//  changed.  (The phone was looked at a moment ago, unless the story says otherwise.)
void apply_init(Replay& host, Map::State& map, State& st, const QJsonObject& init, bool first){
    QJsonObject all = init;
    if (first && !all.contains("health")){
        all.insert("health", QJsonObject{{"ok", true}, {"t", host.now()}});
    }
    for (auto it = all.begin(); it != all.end(); ++it){
        const QString key = it.key();
        const QJsonValue value = it.value();
        const QJsonObject o = value.toObject();
        if (key == "enc"){
            Map::Encounter& e = map.enc;
            e.start = o.value("start").toDouble(e.start);
            e.throws = o.value("throws").toInt(e.throws);
            e.berry = o.value("berry").toBool(e.berry);
            e.ball_set = o.value("ball_set").toBool(e.ball_set);
            e.caught = o.value("caught").toBool(e.caught);
            e.t_throw = o.value("t_throw").toDouble(e.t_throw);
            e.t_result = o.value("t_result").toDouble(e.t_result);
            e.t_tap = o.value("t_tap").toDouble(e.t_tap);
        }else if (key == "last_tap"){
            if (o.contains("kind")){
                map.last_tap.kind = o.value("kind").isString() ? std::optional<QString>(o.value("kind").toString()) : std::nullopt;
            }
            if (o.contains("xy")){
                map.last_tap.xy = point_of(o.value("xy"));
            }
            if (o.contains("alt")){
                if (o.value("alt").isArray()){
                    std::vector<Point> alt;
                    for (const QJsonValue& p : o.value("alt").toArray()){
                        alt.push_back(*point_of(p));
                    }
                    map.last_tap.alt = alt;
                }else{
                    map.last_tap.alt.reset();
                }
            }
            map.last_tap.near = o.value("near").toBool(map.last_tap.near);
        }else if (key == "near_state"){
            map.near_until = o.value("until").toDouble(map.near_until);
        }else if (key == "rotation"){
            Map::Rotation& r = map.rotation;
            r.steps = o.value("steps").toInt(r.steps);
            r.turned = o.value("turned").toDouble(r.turned);
            r.goal = o.value("goal").toDouble(r.goal);
            r.dir = o.value("dir").toInt(r.dir);
            if (o.contains("armed")){
                if (o.value("armed").isArray()){
                    r.armed = swipe_of(o.value("armed").toArray().at(0).toArray());
                }else{
                    r.armed.reset();
                }
            }
            r.armed_at = o.value("armed_at").toDouble(r.armed_at);
            if (o.contains("fired")){
                if (o.value("fired").isObject()){
                    Map::Fired f;
                    f.t = o.value("fired").toObject().value("t").toDouble();
                    f.swipe = swipe_of(o.value("fired").toObject().value("swipe").toArray());
                    r.fired = f;
                }else{
                    r.fired.reset();
                }
            }
        }else if (key == "away"){
            if (o.contains("since")){
                st.away_since = o.value("since").isNull() ? std::nullopt : std::optional<double>(o.value("since").toDouble());
            }
        }else if (key == "same_screen"){
            if (o.contains("name")){
                st.same_screen.name = o.value("name").isString() ? std::optional<QString>(o.value("name").toString()) : std::nullopt;
            }
            st.same_screen.count = o.value("count").toInt(st.same_screen.count);
        }else if (key == "health"){
            st.health.t = o.value("t").toDouble(st.health.t);
            st.health.ok = o.value("ok").toBool(st.health.ok);
        }else if (key == "heat"){
            st.heat.t = o.value("t").toDouble(st.heat.t);
            if (o.contains("since")){
                st.heat.since = o.value("since").isNull() ? std::nullopt : std::optional<double>(o.value("since").toDouble());
            }
            if (o.contains("phone")){
                st.heat.phone = o.value("phone").isNull() ? std::nullopt : std::optional<double>(o.value("phone").toDouble());
            }
            if (o.contains("pi")){
                st.heat.pi = o.value("pi").isNull() ? std::nullopt : std::optional<double>(o.value("pi").toDouble());
            }
        }else if (key == "perf"){
            map.perf.shot = o.value("shot").toDouble(map.perf.shot);
            map.perf.total = o.value("total").toDouble(map.perf.total);
            if (o.contains("t_step")){
                map.perf.t_step = o.value("t_step").toDouble();
            }
        }else if (key == "cooldown"){
            map.cooldown.clear();
            for (const QJsonValue& c : value.toArray()){
                const QJsonArray a = c.toArray();
                map.cooldown.push_back(Map::Cool{a.at(0).toInt(), a.at(1).toInt(), a.at(2).toDouble()});
            }
        }else if (key == "misses"){
            map.misses.clear();
            for (const QJsonValue& m : value.toArray()){
                const QJsonArray a = m.toArray();
                map.misses.push_back(Map::Cool{a.at(0).toInt(), a.at(1).toInt(), a.at(2).toDouble()});
            }
        }else if (key == "handoff"){
            const int img = o.value("img").isNull() ? -1 : o.value("img").toInt();
            map.handoff.img = img < 0 ? cv::Mat() : host.picture(img);
            map.handoff.t = o.value("t").toDouble();
        }else if (key == "catch"){
            map.catching = value.toBool();
        }else if (key == "layout"){
            host.m_layout = value.toString();
        }else if (key == "screen_ok"){
            host.m_screen_ok = value.toBool();
        }else{
            host.fail("the story starts with something that the check does not know: " + key);
        }
    }
}

//  One call of a story; returns what it returned, as the stories hold it.
QJsonValue run_call(Replay& host, Map::State& map, State& state, const QJsonObject& call){
    const QString fn = call.value("fn").toString();
    const auto picture = [&]{ return host.picture(call.value("img").toInt()); };
    if (fn == "step"){
        return num(step(host, map, state));
    }
    if (fn == "heat_wait"){
        return num(heat_wait(host, state));
    }
    if (fn == "leave_group_screen"){
        return leave_group_screen(host, picture(), call.contains("tries") ? call.value("tries").toInt() : 0);
    }
    if (fn == "is_rocket_text"){
        return is_rocket_text(host, picture());
    }
    if (fn == "storage_full"){
        return storage_full(host, picture());
    }
    if (fn == "pause_catching"){
        pause_catching(host, map);
        return QJsonValue(QJsonValue::Null);
    }
    if (fn == "resume_catching"){
        resume_catching(host, map);
        return QJsonValue(QJsonValue::Null);
    }
    host.fail("the story asks for the call " + fn + ", which the check does not know");
}

//  One story; returns an empty text when the port did the same, or what went another way.
QString play(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache){
    Replay host(test_case, start, cache);
    Map::State map;
    State state;
    try{
        apply_init(host, map, state, host.spec().value("init").toObject(), true);
        for (const QJsonValue& v : host.spec().value("calls").toArray()){
            const QJsonObject call = v.toObject();
            host.begin(call);
            apply_init(host, map, state, call.value("init").toObject(), false);
            QJsonValue result;
            QString what;
            bool threw = false;
            try{
                result = run_call(host, map, state, call);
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
            host.state(state_json(host, map, state));
        }
        host.finish_story();
    }catch (const Abort&){
    }
    return host.failed ? host.message : QString();
}


//  ---- a PokéStop with Team GO Rocket while the storage is full, with the sight filters on

//  What the detector says of that map.
class OneStop : public Brain::Detector{
public:
    const char* label = "rocket_pokestop";
    bool turns = false;                             //  the camera turns: at every look the stop stands somewhere else on the screen

    std::vector<Brain::Detection> map(const cv::Mat&, const cv::Rect& box, double, int) override{
        std::vector<Brain::Detection> out;
        if (box.width == Loop::REF_W){                  //  (only the look at the whole screen)
            Brain::Detection stop;
            stop.label = label;
            stop.score = 0.9;
            stop.cx = turns ? 300 + 320 * (m_looks % 4) : 540;
            stop.cy = turns ? 1000 + 330 * (m_looks / 4 % 3) : 1560;
            m_looks++;
            stop.w = 240;
            stop.h = 420;
            out.push_back(stop);
        }
        return out;
    }

private:
    int m_looks = 0;
};

//  A map with only that stop.  It opens and can be spun every five minutes, and then the grunt comes; or (`notice`) the game says at the tap that the
//  storage is full.  The map is played by the real do_map().  The battle does not work out: it ends with `answer` after `lasts` seconds, on the screen
//  `after` it (`backs` times BACK from there the grunt is there again).
class RocketStop : public Pretend::Game, public Step::Host{
public:
    RocketStop(bool full, bool notice) : m_full(full), m_notice(notice), m_eyes(m_detector){
        map = true;
        m_map.bag_start = 0;                        //  (the bag and the gifts of this run are done)
        m_map.gift_last = 1;
    }

    int taps = 0;
    int spins = 0;
    int battles = 0;
    QString answer = "failed";
    double lasts = 140;                             //  (9 December 2026: screens that are not known, for so long)
    const char* after = "rocketScreen";
    int backs = 0;
    int breaks = 0;                                 //  so many battles end on the team page, where BACK does nothing: the phone gave no answer there

    //  The detector takes the PokéStop for a Pokémon.
    void looks_like_pokemon(){
        m_detector.label = "pokemon";
    }

    void camera_turns(){
        m_detector.turns = true;
    }

    //  Plays this many seconds of the bot.
    void play(double seconds){
        State state;
        for (const double end = t + seconds; t < end;){
            Pretend::Game::sleep(Step::step(*this, m_map, state));
        }
    }

    cv::Mat picture() override{ return cv::Mat(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(120, 120, 120)); }
    cv::Mat map_picture() override{
        cv::Mat img = Pretend::Game::map_picture();
        if (m_full){
            cv::circle(img, cv::Point(880, 1985), 40, cv::Scalar(40, 190, 250), cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{ return Nav::Lines(); }
    QString ocr_line(const cv::Mat& img, int) override{
        return m_screen == "onbekend" && img.rows == 250 ? "Your Pokemon storage is full." : QString();      //  (the rows that storage_full() reads)
    }
    std::pair<QString, double> screen_class(const cv::Mat&) override{ return {map ? "mapScreen" : m_screen, 0.9}; }
    void touch(int, int) override{
        if (map){
            taps++;
            show(m_notice ? "onbekend" : "pokestopScreen");
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{
        if (m_held){
            return;
        }
        if (m_screen == "pokestopScreen"){
            show("rocketScreen");
        }else if (m_backs > 0){                     //  (from the page of a Pokémon to the storage, and from there to the grunt)
            m_backs--;
            show(m_backs > 0 ? after : "rocketScreen");
        }else{
            map = true;
        }
    }
    bool setting(const QString& key, bool fallback) override{ return key == "sight_filters" || fallback; }

    //  ---- Step::Host
    double do_map(const cv::Mat& img) override{ return Map::do_map(*this, m_map, m_eyes, img); }
    double do_pokestop(const cv::Mat&) override{
        if (t - m_spun >= 300){
            m_spun = t;
            spins++;
        }
        go_back();
        return 1.5;
    }
    double do_encounter(const cv::Mat&) override{ return 1; }
    QString rocket_battle() override{
        battles++;
        m_held = breaks > 0;
        if (breaks > 0){
            breaks--;
            show("rocketScreen");
            throw std::runtime_error("the agent did not answer in time");
        }
        t += lasts;
        m_backs = backs;
        show(after);
        map = answer == "map";
        return answer;
    }
    void resume_catch_later(double) override{}
    std::pair<std::optional<double>, std::optional<double>> read_heat() override{ return {}; }
    bool screen_ok() override{ return true; }
    QString layout_state() override{ return "confirmed"; }
    bool layout_adapt(const QString&) override{ return false; }
    void wait_unsupported() override{}
    void layout_watch() override{}
    void layout_verify(const cv::Mat&) override{}
    QString power_state() override{ return "mWakefulness=Awake"; }
    void key_wakeup() override{}
    void unlock() override{}
    cv::Mat unlock_game(const cv::Mat& img) override{ return img; }
    cv::Mat quick_screenshot_grab(const std::function<void()>& on_grab) override{
        const cv::Mat img = quick_screenshot();
        on_grab();
        return img;
    }
    bool quests_due(const cv::Mat&) override{ return false; }
    QString claim_quests() override{ return "nothing"; }
    bool eggs_due(const cv::Mat&) override{ return false; }
    QString incubate_eggs() override{ return "nothing"; }

    //  ---- Catch::Host
    std::vector<Detection> buttons(const cv::Mat&) override{ return {}; }
    bool quick_live() override{ return false; }
    double throw_ball(std::optional<bool>&) override{ return t; }
    QString ball() override{ return "poke"; }
    QStringList berry_order() override{ return QStringList(); }
    std::optional<QString> tray_table(const cv::Mat&) override{ return std::nullopt; }
    double step() override{ return 1; }

protected:
    void show(const char* screen){
        map = false;
        m_screen = screen;
    }

    bool m_full;
    bool m_notice;
    double m_spun = -1e9;
    int m_backs = 0;
    bool m_held = false;
    QString m_screen;
    OneStop m_detector;
    Brain::Eyes m_eyes;
    Map::State m_map;
};

//  25 December 2026, 23:12: the ball caught the Pokémon, and the screen classifier took the "TOTAL 250 XP" screen for a menu (0.62).  BACK does nothing on
//  that screen, its OK does.
class CaughtOne : public RocketStop{
public:
    //  `usual`: the OK has the colours that were measured then; otherwise only the detector of buttons knows it.  `menu`: it is a menu, and BACK closes it.
    CaughtOne(bool usual, bool menu) : RocketStop(false, false), m_usual(usual), m_menu(menu){
        show("menusScreen");
        m_map.enc.start = t - 20;
        m_map.enc.throws = 1;
        m_map.enc.t_throw = t - 7;
    }

    int caught = 0;
    int fled = 0;
    int others = 0;                                 //  touches beside the OK

    //  One look after the other until the map is there.
    double leave(){
        State state;
        const double from = t;
        while (!map && t < from + 200){
            Pretend::Game::sleep(Step::step(*this, m_map, state));
        }
        return t - from;
    }

    cv::Mat picture() override{
        cv::Mat img(Loop::REF_H, Loop::REF_W, CV_8UC3, cv::Scalar(180, 63, 17));
        for (int x = 0; x < 932 && !m_menu; x++){
            const double at = x / 931.0;
            img(cv::Rect(418 + x, 1803, 1, 236)).setTo(
                m_usual ? cv::Scalar(150 + 19 * at, 220 - 16 * at, 159 - 119 * at) : cv::Scalar(40, 150, 250));
        }
        return img;
    }
    std::vector<Detection> buttons(const cv::Mat&) override{
        Detection ok;
        ok.label = "clickable";
        ok.score = 0.63;
        ok.cx = 887;
        ok.cy = 1929;
        ok.w = 902;
        ok.h = 278;
        return m_menu ? std::vector<Detection>() : std::vector<Detection>{ok};
    }
    void touch(int x, int y) override{
        const bool ok = !m_menu && 418 <= x && x < 1350 && 1803 <= y && y < 2039;
        map = map || ok;
        others += ok ? 0 : 1;
    }
    void go_back() override{ map = map || m_menu; }
    void restart_game() override{
        told << "RESTARTED";
        map = true;
    }
    QString count(const QString& key) override{
        caught += key == "caught" ? 1 : 0;
        fled += key == "fled" ? 1 : 0;
        return QString();
    }

private:
    bool m_usual;
    bool m_menu;
};

//  25 December 2026, 22:46: the quests were due on the first look at the map after a catch, and one of them gave a Pokémon (START ENCOUNTER).
class QuestReward : public CaughtOne{
public:
    //  The Pokémon before it was caught, or it fled after its two balls.
    explicit QuestReward(bool caught_before) : CaughtOne(true, false){
        map = true;
        m_map.enc.throws = 2;
        m_map.enc.caught = caught_before;
        m_map.enc.t_result = caught_before ? t - 1 : 0;
    }

    int balls_before = -1;                          //  the balls that were counted when its catch screen opened

    //  The menu with the quests, the catch, and the first look at the map after it.
    void reward(){
        State state;
        const double end = t + 200;
        do{
            Pretend::Game::sleep(Step::step(*this, m_map, state));
        }while (t < end && !(map && balls_before >= 0));
        Map::reset_encounter(*this, m_map);
    }

    bool quests_due(const cv::Mat&) override{ return balls_before < 0; }
    QString claim_quests() override{
        t += 55;
        show("encounterScreen");
        return "catch";
    }
    double do_encounter(const cv::Mat&) override{   //  (one ball, and the "TOTAL XP" screen comes)
        balls_before = m_map.enc.throws;
        m_map.enc.start = m_map.enc.start == 0 ? t : m_map.enc.start;
        m_map.enc.throws++;
        m_map.enc.t_throw = t;
        show("menusScreen");
        return 6;
    }
};

//  The same look at the map, with the eggs due: whatever that round leaves on the screen, it is no result of the ball before it.
class EggsLeft : public CaughtOne{
public:
    EggsLeft() : CaughtOne(true, false){
        map = true;
        m_map.enc.caught = true;
        m_map.enc.t_result = t - 1;
    }

    void one_look(){
        State state;
        Pretend::Game::sleep(Step::step(*this, m_map, state));
    }
    int balls() const{ return m_map.enc.throws; }

    bool eggs_due(const cv::Mat&) override{ return true; }
    QString incubate_eggs() override{
        show("menusScreen");
        return "nothing";
    }
};

//  A tap on a Pokémon that opened nothing: its place is kept with how clear that Pokémon was.
class OpenedNothing : public RocketStop{
public:
    OpenedNothing() : RocketStop(false, false){}

    bool only_unclear(bool clear){
        m_map.last_tap.kind = QString("pokemon");
        m_map.last_tap.xy = Point{460, 1583};
        m_map.last_tap.clear = clear;
        State state;
        (void)Step::step(*this, m_map, state);
        return std::any_of(m_map.cooldown.begin(), m_map.cooldown.end(), [](const Map::Cool& c){ return c.x == 460 && c.y == 1583 && c.only_unclear; });
    }
};

//  28 December 2026, 18:22:54: the battle ended on the page after a lost fight, and the green button of that page was tapped: REMATCH, with three fainted
//  Pokémon.  Here the battle does not get away from that page either.
class LostFight : public RocketStop{
public:
    //  What closes the page: DONE, BACK, both or nothing.
    LostFight(bool done, bool back) : RocketStop(false, false), m_done(done), m_back(back){
        after = "onbekend";
    }

    bool closed = false;                            //  the battle got away from the page itself
    bool light = false;                             //  the page is not as dark as on the phone where it was measured, but its DONE is read
    bool flickers = false;                          //  the classifier says something else of the page with every look
    int rematches = 0;
    int others = 0;
    int told_lost = 0;                              //  how often the bot was told that the party lost (they get Revives)

    void party_lost() override{ told_lost++; }

    cv::Mat picture() override{
        cv::Mat img = m_lost ? Pretend::lost_fight() : RocketStop::picture();
        if (m_lost && light){
            img += cv::Scalar(90, 90, 90);
        }
        return img;
    }
    Nav::Lines lines() override{
        const int x = Pretend::DONE_AT.x + Pretend::DONE_AT.width / 2;
        const int y = Pretend::DONE_AT.y + Pretend::DONE_AT.height / 2;
        return m_lost && light ? Nav::Lines{Nav::Line{"DONE", x, y, {Nav::Word{"DONE", x, y}}}} : Nav::Lines();
    }
    QString ocr_line(const cv::Mat&, int) override{ return QString(); }
    std::pair<QString, double> screen_class(const cv::Mat& img) override{
        m_looks++;
        return flickers && m_lost && !map && m_looks % 2 == 0 ? std::pair<QString, double>{"rewardScreen", 0.9} : RocketStop::screen_class(img);
    }
    //  The run starts on that page: the person stopped the bot in the fight, and started it again.
    void starts_on_it(){
        m_lost = true;
        show(after);
    }
    std::vector<Detection> buttons(const cv::Mat&) override{
        Detection green;
        green.label = "clickable";
        green.score = 0.9;
        green.cx = 884;
        green.cy = 1528;
        green.w = 929;
        green.h = 233;
        return m_lost && !map ? std::vector<Detection>{green} : std::vector<Detection>();
    }
    void touch(int x, int y) override{
        if (map || !m_lost){
            RocketStop::touch(x, y);
        }else if (Pretend::REMATCH_AT.contains(cv::Point(x, y))){
            rematches++;
        }else if (Pretend::DONE_AT.contains(cv::Point(x, y))){
            leave(m_done);
        }else{
            others++;
        }
    }
    void go_back() override{
        if (m_lost){
            leave(m_back);
        }else{
            RocketStop::go_back();
        }
    }
    void restart_game() override{
        told << "RESTARTED";
        leave(true);
    }
    QString rocket_battle() override{
        battles++;
        t += lasts;
        m_lost = !closed;
        show(after);
        map = closed;
        if (breaks > 0){
            breaks--;
            throw std::runtime_error("the agent did not answer in time");
        }
        return "failed";
    }

private:
    void leave(bool can){
        map = map || can;
        m_lost = m_lost && !can;
    }

    bool m_done;
    bool m_back;
    bool m_lost = false;
    int m_looks = 0;
};

//  The bot was stopped in the middle of the Revives after a lost fight, and it starts again with their list on the screen.  The green button of that list is
//  REVIVE ALL.
class RevivesLeft : public RocketStop{
public:
    explicit RevivesLeft(const char* screen) : RocketStop(false, false){ show(screen); }

    bool reads_title = true;                        //  the name of the item is read, or only the words on the button
    int all = 0;                                    //  taps on REVIVE ALL
    int others = 0;
    int looks = 0;

    void leave(){
        State state;
        while (!map && looks++ < 12){
            Pretend::Game::sleep(Step::step(*this, m_map, state));
        }
    }

    cv::Mat picture() override{
        if (!m_open){
            return RocketStop::picture();
        }
        cv::Mat img(Loop::REF_H, Loop::REF_W, CV_8UC3, Pretend::REVIVE_PAGE);
        Pretend::draw_revive_list(img, true);
        return img;
    }
    QString ocr_line(const cv::Mat& img, int) override{
        cv::Size whole;
        cv::Point from;
        img.locateROI(whole, from);
        const cv::Point middle(from.x + img.cols / 2, from.y + img.rows / 2);
        if (!m_open || whole.height != Loop::REF_H){
            return QString();
        }
        return Pretend::REVIVE_TITLE_AT.contains(middle) ? QString(reads_title ? "MAX REVIVE" : "") : Pretend::REVIVE_ALL_AT.contains(middle) ? QString("REVIVE ALL") : QString();
    }
    std::vector<Detection> buttons(const cv::Mat&) override{
        Detection green;
        green.label = "clickable";
        green.score = 0.9;
        green.cx = Pretend::REVIVE_ALL_AT.x + Pretend::REVIVE_ALL_AT.width / 2;
        green.cy = Pretend::REVIVE_ALL_AT.y + Pretend::REVIVE_ALL_AT.height / 2;
        green.w = Pretend::REVIVE_ALL_AT.width;
        green.h = Pretend::REVIVE_ALL_AT.height;
        return m_open ? std::vector<Detection>{green} : std::vector<Detection>();
    }
    void touch(int x, int y) override{
        if (m_open && std::abs(x - Pretend::REVIVE_X_AT.x) < 80 && std::abs(y - Pretend::REVIVE_X_AT.y) < 80){
            m_open = false;                         //  (to the bag)
            show("menusScreen");
        }else if (m_open && Pretend::REVIVE_ALL_AT.contains(cv::Point(x, y))){
            all++;
        }else{
            others++;
        }
    }

private:
    bool m_open = true;
};

int check_revives_left(QStringList& report){
    int failed = 0;
    for (const char* screen : {"onbekend", "rewardScreen", "menusScreen", "rocketScreen", "summaryScreen", "pokestopScreen", "encounterScreen", "areneScreen"}){
        for (const bool title : {true, false}){
            RevivesLeft game(screen);
            game.reads_title = title;
            game.leave();
            if (!game.map || game.all != 0 || game.others != 0 || game.battles != 0 || game.looks > 4){
                report << QString("FAILED: the list of the Revives is still open (%1): %2 taps on REVIVE ALL, %3 others, %4 battles, %5 on the map after %6 looks (%7)")
                    .arg(screen).arg(game.all).arg(game.others).arg(game.battles).arg(game.map ? "" : "not").arg(game.looks).arg(game.told.mid(0, 8).join(" / "));
                failed++;
            }
        }
    }
    return failed;
}

int check_lost_fight(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto check = [&](LostFight& game, bool restarts, const QString& what, int lost = 1){
        game.play(4 * 60);                          //  (the battle takes 140 s; every minute more costs the check a second for each of these games)
        played++;
        if (game.battles != 1 || game.rematches != 0 || game.others != 0 || !game.map || game.told.contains("RESTARTED") != restarts || game.told_lost != lost){
            report << QString("FAILED: the page after a lost fight with Team GO Rocket, %1: %2 battles, %3 taps on REMATCH and %4 beside the buttons, %5 on the map, told %7 times that it was lost (%6)")
                .arg(what).arg(game.battles).arg(game.rematches).arg(game.others).arg(game.map ? "" : "not").arg(game.told.mid(0, 12).join(" / ")).arg(game.told_lost);
            failed++;
        }
    };
    LostFight closed(true, true);
    closed.closed = true;
    check(closed, false, "the battle closed it", 0);        //  (that one told it itself)
    for (const char* screen : {"onbekend", "rewardScreen", "menusScreen", "rocketScreen"}){
        LostFight done(true, false);
        done.after = screen;
        check(done, false, QString("DONE closes it (%1)").arg(screen));
        LostFight back(false, true);
        back.after = screen;
        check(back, false, QString("BACK closes it (%1)").arg(screen));
        LostFight broken(true, false);
        broken.after = screen;
        broken.breaks = 1;
        check(broken, false, QString("the phone gave no answer there (%1)").arg(screen));
    }
    LostFight light(true, false);
    light.light = true;
    check(light, false, "it looks different, and DONE is read");
    LostFight flickers(true, false);
    flickers.flickers = true;
    check(flickers, false, "DONE closes it, and the classifier changes its mind with every look");
    LostFight started(true, false);
    started.starts_on_it();
    check(started, false, "a run starts on it", 2);         //  (and then the battle)
    LostFight stays(false, false);
    check(stays, true, "nothing closes it");
    report << QString("step of the bot: the page after a lost fight with Team GO Rocket played %1 times, %2 went another way").arg(played).arg(failed);
    return failed;
}

int check_caught(QStringList& report){
    int failed = 0;
    for (const bool clear : {true, false}){
        OpenedNothing game;
        if (game.only_unclear(clear) == clear || game.told.filter("no encounter after tapping (460, 1583)").size() != 1){
            report << QString("FAILED: a tap that opened nothing (clear: %1) (%2)").arg(clear).arg(game.told.mid(0, 8).join(" / "));
            failed++;
        }
    }
    {
        EggsLeft game;
        game.one_look();
        const int balls = game.balls();
        game.one_look();
        if (balls != 0 || game.told.filter("catch result screen").size() != 0){
            report << QString("FAILED: the balls of a caught Pokémon still count after the map was seen and the eggs were due: %1 (%2)")
                .arg(balls).arg(game.told.mid(0, 8).join(" / "));
            failed++;
        }
    }
    for (const bool before : {true, false}){
        QuestReward game(before);
        game.reward();
        const int timelines = (int)game.told.filter("catch timeline: ").size();
        if (game.balls_before != 0 || game.caught != 1 || game.fled != (before ? 0 : 1) || timelines != (before ? 2 : 1)){
            report << QString("FAILED: the Pokémon of a quest is counted on in the %1 one before it: %2 balls, %3 caught, %4 fled (%5)")
                .arg(before ? "caught" : "fled").arg(game.balls_before).arg(game.caught).arg(game.fled).arg(game.told.mid(0, 8).join(" / "));
            failed++;
        }
    }
    auto check = [&](CaughtOne& game, int caught, double most, const char* what){
        const double took = game.leave();
        if (game.caught != caught || game.others != 0 || took > most || game.told.contains("RESTARTED")){
            report << QString("FAILED: %1: %2 s, %3 caught, %4 other taps (%5)").arg(QString::fromUtf8(what)).arg(took, 0, 'f', 0).arg(game.caught)
                .arg(game.others).arg(game.told.mid(0, 8).join(" / "));
            failed++;
        }
    };
    CaughtOne usual(true, false);
    check(usual, 1, 5, "a result screen that is taken for a menu gets its OK, and the catch counts");
    CaughtOne strange(false, false);
    check(strange, 1, 15, "the same when only the detector of buttons knows its OK");
    CaughtOne menu(true, true);
    check(menu, 0, 5, "a menu after a throw is closed with BACK");
    return failed;
}

int check_full_storage(QStringList& report){
    int failed = 0;
    auto check = [&](bool ok, const char* what, const RocketStop& game){
        if (!ok){
            report << QString("FAILED: %1: %2 taps on the PokéStop, %3 spins, %4 battles (%5)").arg(QString::fromUtf8(what)).arg(game.taps).arg(game.spins)
                .arg(game.battles).arg(game.told.mid(0, 12).join(" / "));
            failed++;
        }
    };
    RocketStop room(false, false);
    room.play(60);
    check(room.battles == 1, "with room in the storage the grunt at the PokéStop is fought", room);
    room.play(29 * 60);
    check(room.battles == 1, "after a battle that did not work out its PokéStop is left alone for 30 minutes", room);
    room.play(6 * 60);
    check(room.battles == 2, "30 minutes after that battle the PokéStop is tried again", room);
    //  28 December 2026: the PokéStop is left alone by its place on the screen, and the camera turns.
    RocketStop turned(false, false);
    turned.camera_turns();
    turned.lasts = 30;
    turned.play(29 * 60);
    check(turned.battles == ROCKET_FAILS, "battles that do not work out are not started again and again where the camera turns", turned);
    turned.play(60 * 60);
    check(turned.battles <= ROCKET_FAILS + 2, "after those there is one battle in 30 minutes", turned);
    turned.answer = "map";
    turned.lasts = 100;
    turned.play(60 * 60);
    check(turned.battles > 2 * ROCKET_FAILS + 2, "a battle that works out ends that rest", turned);
    //  25 December 2026, 03:01: the battle ended on the page of a Pokémon, two times BACK from the same grunt.
    RocketStop lost(false, false);
    lost.after = "summaryScreen";
    lost.backs = 2;
    lost.play(29 * 60);
    check(lost.battles == 1 && !lost.told.contains("RESTARTED"), "the same grunt is not fought again when the battle ended on another page", lost);
    //  24 December 2026, 14:27: the tap was meant for a 'Pokémon' at (1044, 1410), a PokéStop opened, and its grunt came after the spin.
    RocketStop taken(false, false);
    taken.looks_like_pokemon();
    taken.play(29 * 60);
    check(taken.battles == 1, "a PokéStop that was taken for a Pokémon is left alone for 30 minutes too after a battle that did not work out", taken);
    taken.play(8 * 60);
    check(taken.battles == 2, "30 minutes after that battle it is tried again", taken);
    //  A phone that gave no answer for a moment says nothing about the battle, and only the battle knows the way off the team page.
    RocketStop broken(false, false);
    broken.breaks = 1;
    broken.answer = "map";
    broken.play(3 * 60);
    check(broken.battles == 2 && !broken.told.contains("RESTARTED"), "a battle that the phone broke off is gone on with", broken);
    //  The game refuses the battle, though the ball on the map is not gold: 30 minutes no battle, and the stop is spun as before.
    RocketStop refused(false, false);
    refused.answer = "full";
    refused.lasts = 8;
    refused.play(29 * 60);
    check(refused.battles == 1 && refused.spins >= 5, "after a battle that the game refuses there is none for 30 minutes, and the PokéStop is spun", refused);
    refused.play(8 * 60);
    check(refused.battles == 2, "30 minutes after a battle that the game refused the grunt is tried again", refused);
    RocketStop full(true, false);
    full.play(32 * 60);
    check(full.battles == 0, "with a full storage the grunt at the PokéStop is not fought", full);
    check(full.spins >= 6 && full.taps == full.spins, "with a full storage that PokéStop is spun every five minutes, and not opened in between", full);
    RocketStop notice(true, true);
    notice.play(29 * 60);
    check(notice.taps == 1, "after the notice that the storage is full the PokéStop is left alone for 30 minutes", notice);
    notice.play(3 * 60);
    check(notice.taps == 2, "30 minutes after that notice the PokéStop is tried again", notice);
    report << QString("step of the bot: a PokéStop with Team GO Rocket and a full storage played, %1 went another way").arg(failed);
    return failed;
}

}


int run_step_checks(const QString& golden, QStringList& report, bool stop_at_first){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of the step of the bot are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const double start = root.value("start").toDouble(1000.0);
    int failed = check_full_storage(report) + check_caught(report) + check_lost_fight(report) + check_revives_left(report);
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
        report << "FAILED: the file of the step of the bot has no stories";
        return failed + 1;
    }
    report << QString("step of the bot: %1 stories played, %2 went another way").arg(cases.size()).arg(failed);
    return failed;
}


}
}
}
}
