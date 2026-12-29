/*  AIPlaysAll Pokemon GO Map Check (a step on the map of the Pokémon GO bot, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_map_golden.py holds three things: the numbers of the map, pictures with what the four readers of
 *  pixels (ring_spun(), bag_full(), box_full_ball() and looks_spun()) made of them, and stories: lists of calls (do_map(),
 *  do_pokestop(), the looks of the Brain and fire_rotation()) with the events that they made.  What the code was given: screenshots,
 *  what the map detector found in a part of a picture, the random numbers that were drawn, the counts of the day.  What it did: taps,
 *  swipes, log lines, sleeps, pictures that were kept, the calls of the parts that are not ported yet, what it returned and what it
 *  remembered afterwards.  The host here gives the port the same, one after the other, and says where the port does something else: the
 *  first event that differs ends that story.
 *
 *  A picture is not in the file: the file says how it is made (white, or white with rectangles of colour), and what the detector found
 *  in it is in the events.
 *
 *  What only the C++ bot does (the sight filters and the vote over pictures) is not in those stories: check_places() plays it on a pretend
 *  game (AIPlaysAll_PokemonGoPretend.h), with what the detector said on the runs of December 2026 as numbers.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoSight.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Map{

namespace{

const int REF_W = Loop::REF_W;
const int REF_H = Loop::REF_H;


//  Thrown when the port went another way: ends the story (not a std::exception: the code must not take it for an error of the phone).
struct Abort{};

QString describe(const QJsonValue& value){
    QString text;
    if (value.isArray()){
        text = QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    }else if (value.isObject()){
        text = QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    }else{
        text = value.toVariant().toString();
    }
    if (text.size() > 300){
        text = text.left(300) + "...";
    }
    return text;
}

//  How make_start_golden.make_picture() makes a picture (the pictures are kept: the stories use few).
cv::Mat make_picture(const QJsonArray& spec){
    static std::map<QString, cv::Mat> kept;
    const QString key = QString::fromUtf8(QJsonDocument(spec).toJson(QJsonDocument::Compact));
    const auto at = kept.find(key);
    if (at != kept.end()){
        return at->second;
    }
    cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(255, 255, 255));
    if (spec.at(0).toString() == "rect"){
        for (const QJsonValue& v : spec.at(1).toArray()){
            const QJsonArray r = v.toArray();
            const QJsonArray c = r.at(4).toArray();
            const int y0 = (int)(r.at(0).toDouble() * REF_H);
            const int y1 = std::min((int)(r.at(1).toDouble() * REF_H), REF_H);
            const int x0 = (int)(r.at(2).toDouble() * REF_W);
            const int x1 = std::min((int)(r.at(3).toDouble() * REF_W), REF_W);
            if (y0 < y1 && x0 < x1){
                img(cv::Range(y0, y1), cv::Range(x0, x1)) = cv::Scalar(c.at(0).toDouble(), c.at(1).toDouble(), c.at(2).toDouble());
            }
        }
    }
    kept[key] = img;
    return img;
}

//  The first place where two JSON values are not the same (numbers: to a millionth, as the golden file is rounded), or nothing.
QString difference(const QJsonValue& want, const QJsonValue& got, const QString& path){
    if (want.isDouble() && got.isDouble()){
        if (std::abs(want.toDouble() - got.toDouble()) > 1.5e-6){
            return QString("%1: %2 is not %3").arg(path, describe(want), describe(got));
        }
        return QString();
    }
    if (want.isArray() && got.isArray()){
        const QJsonArray a = want.toArray();
        const QJsonArray b = got.toArray();
        if (a.size() != b.size()){
            return QString("%1: %2 is not %3").arg(path, describe(want), describe(got));
        }
        for (qsizetype i = 0; i < a.size(); i++){
            const QString one = difference(a.at(i), b.at(i), QString("%1[%2]").arg(path).arg(i));
            if (!one.isEmpty()){
                return one;
            }
        }
        return QString();
    }
    if (want.isObject() && got.isObject()){
        const QJsonObject a = want.toObject();
        const QJsonObject b = got.toObject();
        for (auto it = a.begin(); it != a.end(); ++it){
            if (!b.contains(it.key())){
                return QString("%1: '%2' is missing").arg(path, it.key());
            }
            const QString one = difference(it.value(), b.value(it.key()), path + "." + it.key());
            if (!one.isEmpty()){
                return one;
            }
        }
        for (auto it = b.begin(); it != b.end(); ++it){
            if (!a.contains(it.key())){
                return QString("%1: '%2' is there but should not be").arg(path, it.key());
            }
        }
        return QString();
    }
    if (want == got){
        return QString();
    }
    return QString("%1: %2 is not %3").arg(path, describe(want), describe(got));
}


//  ---- what the port remembers, as the Python code's snapshot() tells it

QJsonValue point_json(const std::optional<Point>& p){
    return p.has_value() ? QJsonValue(QJsonArray{p->x, p->y}) : QJsonValue(QJsonValue::Null);
}
QJsonArray swipe_json(const Swipe& s){
    return QJsonArray{s.x1, s.y1, s.x2, s.y2, s.ms};
}

QJsonObject state_json(const State& st){
    QJsonObject out;
    QJsonObject bag{{"full", st.bag_is_full}};
    if (st.bag_cleaned.has_value()){
        bag["cleaned"] = *st.bag_cleaned;
    }
    if (st.bag_start.has_value()){
        bag["start"] = *st.bag_start;
    }
    out["bag_state"] = bag;
    out["catch"] = st.catching;
    QJsonArray cooldown;
    for (const Cool& c : st.cooldown){
        cooldown.append(QJsonArray{c.x, c.y, c.until});
    }
    out["cooldown"] = cooldown;
    out["enc"] = QJsonObject{
        {"ball_set", st.enc.ball_set}, {"berry", st.enc.berry}, {"caught", st.enc.caught}, {"start", st.enc.start},
        {"t_result", st.enc.t_result}, {"t_tap", st.enc.t_tap}, {"t_throw", st.enc.t_throw}, {"throws", st.enc.throws},
    };
    out["gift_timer"] = QJsonObject{{"last", st.gift_last}};
    QJsonValue alt = QJsonValue(QJsonValue::Null);
    if (st.last_tap.alt.has_value()){
        QJsonArray list;
        for (const Point& p : *st.last_tap.alt){
            list.append(QJsonArray{p.x, p.y});
        }
        alt = list;
    }
    out["last_tap"] = QJsonObject{
        {"alt", alt}, {"kind", st.last_tap.kind.has_value() ? QJsonValue(*st.last_tap.kind) : QJsonValue(QJsonValue::Null)},
        {"near", st.last_tap.near}, {"xy", point_json(st.last_tap.xy)},
    };
    out["menu_check"] = QJsonObject{{"last", st.menu_check_last}};
    out["near_state"] = QJsonObject{{"until", st.near_until}};
    QJsonObject perf{{"detect", st.perf.detect}, {"looks", st.perf.looks}, {"shot", st.perf.shot}, {"total", st.perf.total}, {"wait", st.perf.wait}};
    if (st.perf.t_step.has_value()){
        perf["t_step"] = *st.perf.t_step;
    }
    out["perf"] = perf;
    const Rotation& r = st.rotation;
    QJsonValue fired = QJsonValue(QJsonValue::Null);
    if (r.fired.has_value()){
        fired = QJsonObject{{"swipe", swipe_json(r.fired->swipe)}, {"t", r.fired->t}};
    }
    out["rotation"] = QJsonObject{
        {"armed", r.armed.has_value() ? QJsonValue(QJsonArray{swipe_json(*r.armed), 0}) : QJsonValue(QJsonValue::Null)},
        {"armed_at", r.armed_at}, {"dir", r.dir}, {"fired", fired}, {"goal", r.goal}, {"steps", r.steps}, {"turned", r.turned},
    };
    out["spin"] = st.spin;
    out["storage_state"] = QJsonObject{{"full", st.storage_full}};
    out["throw_info"] = QJsonObject{{"hit", st.throw_hit.has_value() ? QJsonValue(*st.throw_hit) : QJsonValue(QJsonValue::Null)}};
    return out;
}

std::optional<Point> point_of(const QJsonValue& v){
    if (!v.isArray()){
        return std::nullopt;
    }
    return Point{v.toArray().at(0).toInt(), v.toArray().at(1).toInt()};
}
Swipe swipe_of(const QJsonArray& a){
    Swipe s;
    s.x1 = a.at(0).toInt();
    s.y1 = a.at(1).toInt();
    s.x2 = a.at(2).toInt();
    s.y2 = a.at(3).toInt();
    s.ms = a.at(4).toInt();
    return s;
}

//  The state a story starts with: what restore() of the Python code makes of its "init" (what it does not say stays as it is).
State state_of(const QJsonObject& init){
    State st;
    for (auto it = init.begin(); it != init.end(); ++it){
        const QString key = it.key();
        const QJsonObject o = it.value().toObject();
        if (key == "enc"){
            Encounter& e = st.enc;
            e.start = o.value("start").toDouble(e.start);
            e.throws = o.value("throws").toInt(e.throws);
            e.berry = o.value("berry").toBool(e.berry);
            e.ball_set = o.value("ball_set").toBool(e.ball_set);
            e.caught = o.value("caught").toBool(e.caught);
            e.t_throw = o.value("t_throw").toDouble(e.t_throw);
            e.t_result = o.value("t_result").toDouble(e.t_result);
            e.t_tap = o.value("t_tap").toDouble(e.t_tap);
        }else if (key == "throw_info"){
            if (o.value("hit").isBool()){
                st.throw_hit = o.value("hit").toBool();
            }
        }else if (key == "last_tap"){
            if (o.value("kind").isString()){
                st.last_tap.kind = o.value("kind").toString();
            }
            if (o.contains("xy")){
                st.last_tap.xy = point_of(o.value("xy"));
            }
            st.last_tap.near = o.value("near").toBool(st.last_tap.near);
        }else if (key == "near_state"){
            st.near_until = o.value("until").toDouble(st.near_until);
        }else if (key == "rotation"){
            Rotation& r = st.rotation;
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
                    Fired f;
                    f.t = o.value("fired").toObject().value("t").toDouble();
                    f.swipe = swipe_of(o.value("fired").toObject().value("swipe").toArray());
                    r.fired = f;
                }else{
                    r.fired.reset();
                }
            }
        }else if (key == "perf"){
            Perf& p = st.perf;
            p.looks = o.value("looks").toInt(p.looks);
            p.shot = o.value("shot").toDouble(p.shot);
            p.detect = o.value("detect").toDouble(p.detect);
            p.total = o.value("total").toDouble(p.total);
            p.wait = o.value("wait").toDouble(p.wait);
            if (o.contains("t_step")){
                p.t_step = o.value("t_step").toDouble();
            }
        }else if (key == "storage_state"){
            st.storage_full = o.value("full").toBool(st.storage_full);
        }else if (key == "bag_state"){
            st.bag_is_full = o.value("full").toBool(st.bag_is_full);
            if (o.contains("cleaned")){
                st.bag_cleaned = o.value("cleaned").toDouble();
            }
            if (o.contains("start")){
                st.bag_start = o.value("start").toDouble();
            }
        }else if (key == "menu_check"){
            st.menu_check_last = o.value("last").toDouble(st.menu_check_last);
        }else if (key == "gift_timer"){
            st.gift_last = o.value("last").toDouble(st.gift_last);
        }else if (key == "cooldown"){
            for (const QJsonValue& c : it.value().toArray()){
                st.cooldown.push_back(Cool{c.toArray().at(0).toInt(), c.toArray().at(1).toInt(), c.toArray().at(2).toDouble()});
            }
        }else if (key == "spin"){
            st.spin = it.value().toBool();
        }else if (key == "catch"){
            st.catching = it.value().toBool();
        }
    }
    return st;
}


class Replay : public Host, public Brain::Detector{
public:
    Replay(const QJsonObject& test_case, double start)
        : m_spec(test_case.value("spec").toObject())
        , m_events(test_case.value("events").toArray())
        , m_frames(m_spec.value("frames").toArray())
        , m_t(start)
    {
        m_settings = m_spec.value("settings").toObject();
        m_wanted = QJsonObject{
            {"gifts_open", false}, {"gifts_send", false}, {"daily_cycle", false}, {"close_when_full", false}, {"spin_only_when_full", false},
            {"bag_first", false},
        };
        const QJsonObject wanted = m_spec.value("wanted").toObject();
        for (auto it = wanted.begin(); it != wanted.end(); ++it){
            m_wanted[it.key()] = it.value();
        }
    }

    //  ---- the events
    bool failed = false;
    QString message;
    qsizetype index = 0;

    [[noreturn]] void fail(const QString& text){
        if (!failed){
            failed = true;
            message = QString("event %1: ").arg(index) + text;
        }
        throw Abort();
    }

    QJsonArray peek(const QString& doing){
        if (failed){
            throw Abort();
        }
        if (index >= m_events.size()){
            fail("the port went on after the last event of the Python code: " + doing);
        }
        return m_events.at(index).toArray();
    }
    //  The next event, which has to be of this kind (and at this time).
    QJsonArray out(const char* kind, const QString& doing){
        const QJsonArray event = peek(doing);
        if (event.at(0).toString() != kind){
            fail("the Python code did " + describe(event) + ", the port: " + doing);
        }
        if (std::abs(event.at(1).toDouble() - m_t) > 1e-6){
            fail(QString("the Python code did %1 at the time %2, the port: %3 at %4")
                .arg(describe(event), QString::number(event.at(1).toDouble(), 'f', 6), doing, QString::number(m_t, 'f', 6)));
        }
        index++;
        return event;
    }
    //  An event that moves the clock: the code is given the time that it was given.
    QJsonArray input(const char* kind, const QString& doing){
        const QJsonArray event = peek(doing);
        if (event.at(0).toString() != kind){
            fail("the Python code did " + describe(event) + ", the port: " + doing);
        }
        m_t = event.at(1).toDouble();
        index++;
        return event;
    }
    bool done() const{ return index >= m_events.size(); }

    //  ---- the story
    void use(const QJsonObject& call){
        if (call.contains("settings")){
            const QJsonObject o = call.value("settings").toObject();
            for (auto it = o.begin(); it != o.end(); ++it){
                m_settings[it.key()] = it.value();
            }
        }
        if (call.contains("wanted")){
            const QJsonObject o = call.value("wanted").toObject();
            for (auto it = o.begin(); it != o.end(); ++it){
                m_wanted[it.key()] = it.value();
            }
        }
    }
    //  The picture of a frame of the story: a new one every time (the code tells pictures apart by their identity), or the one that
    //  the call before was given.
    cv::Mat frame(int index_of, bool same){
        if (same && !m_last.empty()){
            return m_last;
        }
        m_last = make_picture(m_frames.at(index_of).toObject().value("pic").toArray()).clone();
        return m_last;
    }
    const QJsonObject& spec() const{ return m_spec; }

    //  ---- Loop::Host
    double monotonic() override{ return m_t; }
    void sleep(double seconds) override{
        const QJsonArray event = out("sleep", QString("sleep(%1)").arg(seconds));
        if (std::abs(event.at(2).toDouble() - seconds) > 1e-6){
            fail(QString("the sleep differs: the Python code did %1, the port: %2").arg(describe(event)).arg(seconds));
        }
        m_t += seconds;
    }
    void log(const QString& text) override{
        const QJsonArray event = out("log", "the log line: " + text);
        if (event.at(2).toString() != text){
            fail("the log line differs: the Python code wrote '" + event.at(2).toString() + "', the port: '" + text + "'");
        }
    }
    cv::Mat screenshot() override{ return shot("real"); }
    Loop::Stream* stream() override{ return nullptr; }
    std::unique_ptr<Loop::Tapper> make_tapper(Point, int) override{
        fail("the map made a tapper of the fast taps");
    }
    bool on_map(const cv::Mat& canvas) override{
        return Loop::map_visible(canvas);
    }
    Nav::Lines ocr_lines(const cv::Mat&, int, std::optional<int>, double) override{
        fail("the map read lines of text");
    }
    QString ocr_line(const cv::Mat&, int) override{
        fail("the map read a line of text");
    }
    bool give_up_enabled() override{ return false; }
    bool aim_enabled() override{ return false; }
    void aim_disabled() override{}
    QString league() override{ return QString(); }
    Fight::Known load_seen() override{ return Fight::Known(); }
    void save_seen(const Fight::Known&) override{ fail("the map saved what was seen in a fight"); }
    std::map<QString, Minigame::Learned> load_minigames() override{ return std::map<QString, Minigame::Learned>(); }
    void save_minigames(const std::map<QString, Minigame::Learned>&) override{ fail("the map saved what was learned of a little game"); }
    void save_picture(const QString& name, const cv::Mat&) override{
        const QJsonArray event = out("save", "the picture " + name);
        if (event.at(2).toString() != name){
            fail("the picture that is kept differs: the Python code kept " + describe(event) + ", the port: " + name);
        }
    }
    void beat() override{ fail("the map made a beat"); }
    bool stop() override{ fail("the map asked whether the person stopped"); }
    bool threads() override{ return false; }

    //  ---- Flow::Host
    double wall() override{ return m_t; }
    void tap(int x, int y) override{
        const QString doing = QString("a tap at (%1, %2)").arg(x).arg(y);
        const QJsonArray event = out("tap", doing);
        if (event.at(2).toInt() != x || event.at(3).toInt() != y){
            fail("the tap differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }
    void swipe(int x1, int y1, int x2, int y2, int ms) override{ stroke("swipe", x1, y1, x2, y2, ms); }
    void back() override{ out("back", "BACK"); }
    std::pair<QString, double> screen_class(const cv::Mat&) override{ fail("the map asked for the screen classifier"); }
    void restart_game() override{ fail("the map restarted the game through the host of the walk"); }

    //  ---- Start::Host
    void stop_game() override{ fail("the map closed the game"); }
    void start_game() override{ fail("the map started the game"); }
    Start::Launch start_state() override{ fail("the map asked about the start of the game"); }
    void start_end() override{ fail("the map ended the start of the game"); }

    //  ---- Map::Host
    cv::Mat quick_screenshot() override{ return shot("quick"); }
    void swipe_async(int x1, int y1, int x2, int y2, int ms) override{ stroke("swipe_async", x1, y1, x2, y2, ms); }
    double uniform(double lo, double hi) override{
        const QJsonArray event = input("random", QString("a random number between %1 and %2").arg(lo).arg(hi));
        if (event.at(2).toString() != "uniform" || std::abs(event.at(3).toDouble() - lo) > 1e-9 || std::abs(event.at(4).toDouble() - hi) > 1e-9){
            fail(QString("the random number differs: the Python code drew %1, the port: uniform(%2, %3)").arg(describe(event)).arg(lo).arg(hi));
        }
        return event.at(5).toDouble();
    }
    double unit() override{
        const QJsonArray event = input("random", "a random number between 0 and 1");
        if (event.at(2).toString() != "random"){
            fail("the random number differs: the Python code drew " + describe(event) + ", the port: random()");
        }
        return event.at(5).toDouble();
    }
    bool setting(const QString& key, bool fallback) override{
        const QJsonValue v = m_settings.value(key);
        if (v.isUndefined()){
            return fallback;
        }
        return v.isBool() ? v.toBool() : (v.isDouble() && v.toDouble() != 0);
    }
    bool wanted(const QString& key) override{
        const QJsonValue v = m_wanted.value(key);
        return v.isUndefined() ? true : v.toBool();
    }
    QString count(const QString& key) override{
        const QJsonArray event = input("day_count", "the count of the day (" + key + ")");
        if (event.at(2).toString() != key){
            fail("the count differs: the Python code counted " + describe(event) + ", the port: " + key);
        }
        return event.at(3).toString();
    }
    bool gifts_round() override{
        out("gifts_round", "the gifts");
        return true;
    }
    void check_menu_full() override{ out("check_menu_full", "the check of the full bag in the menu"); }
    void check_all_full() override{ out("check_all_full", "the check of everything that can be full"); }
    int clean_bag() override{
        const QJsonArray event = out("clean_bag", "the clean-up of the bag");
        if (event.at(3).isString()){
            throw std::runtime_error(event.at(3).toString().toStdString());
        }
        return event.at(2).toInt();
    }
    void bag_to_map() override{ out("bag_to_map", "back to the map from the bag"); }
    void resume_spin_later() override{
        const QJsonArray event = out("later", "switching the spinning on again later");
        if (event.at(2).toString() != "spin" || std::abs(event.at(3).toDouble() - BAG_WAIT) > 1e-6){
            fail("the wait differs: the Python code did " + describe(event) + ", the port: spin after " + QString::number(BAG_WAIT));
        }
    }

    //  ---- Brain::Detector
    std::vector<Brain::Detection> map(const cv::Mat&, const cv::Rect& box, double threshold, int top) override{
        const QString doing = QString("a look of the map detector at (%1, %2, %3, %4)").arg(box.x).arg(box.y).arg(box.x + box.width).arg(box.y + box.height);
        const QJsonArray event = input("ssd", doing);
        const QJsonArray want = event.at(2).toArray();
        if (want.at(0).toInt() != box.x || want.at(1).toInt() != box.y || want.at(2).toInt() != box.x + box.width
            || want.at(3).toInt() != box.y + box.height || std::abs(event.at(3).toDouble() - threshold) > 1e-9 || event.at(4).toInt() != top){
            fail(QString("the look differs: the Python code did %1, the port: %2 with %3 and %4").arg(describe(event), doing).arg(threshold).arg(top));
        }
        std::vector<Brain::Detection> found;
        for (const QJsonValue& v : event.at(5).toArray()){
            const QJsonArray d = v.toArray();
            Brain::Detection o;
            o.label = d.at(0).toString().toStdString();
            o.score = d.at(1).toDouble();
            o.cx = d.at(2).toInt();
            o.cy = d.at(3).toInt();
            o.w = d.at(4).toInt();
            o.h = d.at(5).toInt();
            found.push_back(o);
        }
        return found;
    }

    //  ---- the end of a call
    void finish(const QJsonValue& got){
        const QJsonArray event = out("result", "the end of the call");
        const QString one = difference(event.at(2), got, "result");
        if (!one.isEmpty()){
            fail("the call ended differently: " + one + " (the Python code returned " + describe(event.at(2)) + ")");
        }
    }
    void finish_state(const State& state){
        const QJsonArray event = out("state", "what is remembered");
        const QString one = difference(event.at(2), state_json(state), "state");
        if (!one.isEmpty()){
            fail("what is remembered differs: " + one);
        }
    }

private:
    cv::Mat shot(const char* kind){
        const QJsonArray event = input("shot", QString("a %1 screenshot").arg(kind));
        if (event.at(3).toString() != kind){
            fail(QString("the screenshot differs: the Python code took a %1 one, the port: %2").arg(event.at(3).toString(), QString(kind)));
        }
        return make_picture(m_frames.at(event.at(2).toInt()).toObject().value("pic").toArray()).clone();
    }
    void stroke(const char* kind, int x1, int y1, int x2, int y2, int ms){
        const QString doing = QString("a %1 from (%2, %3) to (%4, %5) in %6 ms").arg(QString(kind)).arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out(kind, doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail(QString("the %1 differs: the Python code did %2, the port: %3").arg(QString(kind), describe(event), doing));
        }
    }

    static constexpr double BAG_WAIT = 1800;

    const QJsonObject m_spec;
    const QJsonArray m_events;
    const QJsonArray m_frames;
    QJsonObject m_settings;
    QJsonObject m_wanted;
    cv::Mat m_last;
    double m_t;
};


//  One story; returns an empty text when the port did the same, or what went another way.
QString play(const QJsonObject& test_case, double start){
    Replay host(test_case, start);
    State state = state_of(host.spec().value("init").toObject());
    Brain::Eyes eyes(host);
    try{
        for (const QJsonValue& v : host.spec().value("calls").toArray()){
            const QJsonObject call = v.toObject();
            host.use(call);
            const QString fn = call.value("fn").toString();
            const QJsonArray event = host.input("call", "the start of a call (" + fn + ")");
            if (event.at(2).toString() != fn){
                host.fail("the call differs: the Python code did " + describe(event) + ", the port: " + fn);
            }
            const bool same = call.value("same").toBool();
            const int img_at = call.value("img").toInt();
            if (fn == "do_map"){
                const cv::Mat img = host.frame(img_at, same);
                host.finish(do_map(host, state, eyes, img));
            }else if (fn == "do_pokestop"){
                const cv::Mat img = host.frame(img_at, same);
                host.finish(do_pokestop(host, state, img));
            }else if (fn == "map_objects"){
                const cv::Mat img = host.frame(img_at, same);
                const std::vector<Brain::Detection> objs = eyes.map_objects(img, call.value("tiles").toBool());
                QJsonArray list;
                for (const Brain::Detection& o : objs){
                    list.append(QJsonArray{QString::fromStdString(o.label), o.score, o.cx, o.cy, o.w, o.h});
                }
                host.finish(QJsonArray{list, eyes.hint});
            }else if (fn == "second_look"){
                const cv::Mat img = host.frame(img_at, same);
                const std::optional<Brain::Seen> seen = eyes.second_look(img, call.value("x").toInt(), call.value("y").toInt());
                QJsonValue found = QJsonValue(QJsonValue::Null);
                if (seen.has_value()){
                    found = QJsonArray{seen->score, seen->x, seen->y, seen->w, seen->h};
                }
                host.finish(QJsonArray{found, eyes.second_best});
            }else if (fn == "fire_rotation"){
                fire_rotation(host, state);
                host.finish(QJsonValue(QJsonValue::Null));
            }else{
                host.fail("a call that the check does not know: " + fn);
            }
            host.finish_state(state);
        }
        if (!host.done()){
            host.fail("the Python code went on: " + describe(host.peek("the end")));
        }
    }catch (const Abort&){
    }catch (const std::exception& e){
        if (!host.failed){
            host.failed = true;
            host.message = QString("event %1: the port threw an error: %2").arg(host.index).arg(QString::fromUtf8(e.what()));
        }
    }
    return host.failed ? host.message : QString();
}


//  ---- which "Pokémon" is tapped, with the sight filters and the vote on

//  What one kind of look ('w' the whole screen, 'z' the enlarged middle, 't' a part of the thorough scan) sees, in pixels of the whole screen.
struct Shown{
    enum When{ ALWAYS, FIRST, LATER, NEXT };    //  in every picture, only in the first, only in the ones after it, only from the third on (the
                                                //  look after a vote that ended at its first new picture)
    char look;
    When when;
    Brain::Detection what;
};

struct Place{
    const char* name;
    std::vector<Shown> shown;
    std::optional<Point> tap;                   //  where the tap goes (about); none: no tap, the camera is turned
    const char* noted = nullptr;                //  what the sight diary says of the look: why the "Pokémon" was left alone
    bool full = false;                          //  the Poké Ball at the bottom is gold: the Pokémon storage is full
};

//  A map without anything on it, and a detector that says what it is told to.  The number of a picture is its colour.
class Field : public Pretend::Game, public Brain::Detector{
public:
    Field(const std::vector<Shown>& all, bool full, Sight::Diary* diary) : m_shown(all), m_full(full), m_diary(diary){}

    std::optional<Point> tapped;
    bool turned = false;

    cv::Mat picture() override{
        cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(m_pictures++, 0, 0));
        if (m_full){
            cv::circle(img, cv::Point(880, 1985), 40, cv::Scalar(40, 190, 250), cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{ return Nav::Lines(); }
    void touch(int x, int y) override{
        if (!tapped.has_value()){
            tapped = Point{x, y};
        }
    }
    void drag(int, int, int, int) override{ turned = true; }
    void go_back() override{}
    Sight::Diary* sight() override{ return m_diary; }
    bool setting(const QString& key, bool fallback) override{ return key == "sight_filters" || key == "sight_vote" || fallback; }

    std::vector<Brain::Detection> map(const cv::Mat& img, const cv::Rect& box, double threshold, int) override{
        const int number = img.at<cv::Vec3b>(0, 0)[0];
        const char look = box.width == REF_W ? 'w' : box.width == Brain::TILE ? 't' : 'z';
        std::vector<Brain::Detection> out;
        for (const Shown& s : m_shown){
            const bool there = s.when == Shown::ALWAYS || (s.when == Shown::FIRST ? number == 0 : s.when == Shown::LATER ? number > 0 : number > 1);
            if (s.look != look || !there || s.what.score < threshold || !box.contains(cv::Point(s.what.cx, s.what.cy))){
                continue;
            }
            out.push_back(s.what);
            out.back().cx -= box.x;
            out.back().cy -= box.y;
        }
        return out;
    }

private:
    std::vector<Shown> m_shown;
    bool m_full;
    Sight::Diary* m_diary;
    int m_pictures = 0;
};

Shown seen(char look, Shown::When when, const char* label, double score, int cx, int cy, int w, int h){
    Brain::Detection what;
    what.label = label;
    what.score = score;
    what.cx = cx;
    what.cy = cy;
    what.w = w;
    what.h = h;
    return Shown{look, when, what};
}

int check_places(QStringList& report){
    const Shown::When ALWAYS = Shown::ALWAYS;
    const std::vector<Place> places = {
        //  the run of 24 December 2026, 11:24: the stop stands behind the trainer
        {"the foot of a PokéStop behind the trainer", {
            seen('w', ALWAYS, "pokestop", 0.94, 973, 1220, 208, 375),
            seen('z', ALWAYS, "pokemon", 0.60, 1002, 1395, 126, 71),
        }, std::nullopt, "stop_foot"},
        //  the same run, 11:35: the disc is seen from the side, and only the thorough scan sees the stop
        {"the foot of a PokéStop that only an enlarged look saw", {
            seen('w', ALWAYS, "pokemon", 0.27, 1180, 1491, 130, 95),
            seen('t', Shown::FIRST, "unable_pokestop", 0.51, 1178, 1362, 119, 203),
        }, std::nullopt},
        //  23 December 2026: the stop is only seen in the new picture
        {"the foot of a PokéStop that only the second look saw", {
            seen('w', ALWAYS, "pokemon", 0.63, 617, 1803, 158, 122),
            seen('w', Shown::LATER, "unable_pokestop", 0.80, 592, 1576, 293, 402),
        }, std::nullopt},
        {"the foot of a PokéStop that only the pictures of the vote saw", {
            seen('w', ALWAYS, "pokemon", 0.30, 617, 1803, 158, 122),
            seen('w', Shown::LATER, "unable_pokestop", 0.80, 592, 1576, 293, 402),
        }, std::nullopt},
        //  where taps hardly ever open anything: 23 December 2026, and the run of 24 December at 11:18 (that one opened when the camera had turned)
        {"a Pokémon that is too far away", {
            seen('w', ALWAYS, "pokemon", 0.82, 479, 863, 120, 110),
        }, std::nullopt, "too_far"},
        {"a weak Pokémon that is too far away", {
            seen('w', ALWAYS, "pokemon", 0.30, 479, 863, 120, 110),
        }, std::nullopt, "too_far"},
        {"a Pokémon too low in front of the trainer", {
            seen('w', ALWAYS, "pokemon", 0.70, 1011, 1797, 229, 190),
        }, std::nullopt},
        {"a weak Pokémon too low in front of the trainer", {
            seen('w', ALWAYS, "pokemon", 0.38, 1011, 1797, 229, 190),
        }, std::nullopt},
        //  the run of 24 December, 11:34: the first look saw something next to the trainer, the looks after it the trainer
        {"a weak hit next to the trainer that is the trainer himself on the new pictures", {
            seen('t', ALWAYS, "pokemon", 0.34, 1006, 1404, 69, 60),
            seen('z', Shown::LATER, "pokemon", 0.30, 906, 1509, 154, 262),
        }, std::nullopt},
        {"a hit next to the trainer that is the trainer himself at the second look", {
            seen('w', Shown::FIRST, "pokemon", 0.58, 1003, 1390, 150, 200),
            seen('w', Shown::LATER, "pokemon", 0.58, 909, 1357, 150, 200),
        }, std::nullopt},
        //  and the ones that did open a Pokémon on these days
        {"a Pokémon with nothing near it", {
            seen('w', ALWAYS, "pokemon", 0.66, 382, 1287, 229, 171),
        }, Point{382, 1250}},
        {"a Pokémon that is higher up on the new picture than on the first", {
            seen('w', Shown::FIRST, "pokemon", 0.60, 990, 1800, 200, 180),
            seen('w', Shown::LATER, "pokemon", 0.60, 993, 1777, 200, 180),
        }, Point{993, 1738}},
        {"a weak Pokémon at the side of the trainer", {
            seen('t', ALWAYS, "pokemon", 0.34, 1039, 1390, 100, 100),
            seen('w', Shown::LATER, "pokemon", 0.34, 962, 1345, 100, 100),
        }, Point{974, 1350}},
        {"a Pokémon as low, but not in front of the trainer", {
            seen('w', ALWAYS, "pokemon", 0.60, 600, 1810, 150, 140),
        }, Point{600, 1780}},
        {"a Pokémon that one enlarged look takes for a small PokéStop", {
            seen('w', ALWAYS, "pokemon", 0.66, 600, 1290, 170, 160),
            seen('z', ALWAYS, "unable_pokestop", 0.45, 605, 1275, 150, 150),
        }, Point{600, 1255}},
        {"a Pokémon under a PokéStop, but lower than its foot", {
            seen('w', ALWAYS, "pokemon", 0.26, 667, 1769, 150, 130),
            seen('w', ALWAYS, "unable_pokestop", 0.98, 535, 1334, 209, 398),
        }, Point{667, 1741}},
        {"a Pokémon next to the foot of a PokéStop", {
            seen('w', ALWAYS, "pokemon", 0.85, 1044, 1578, 144, 78),
            seen('w', ALWAYS, "unable_pokestop", 0.72, 975, 1222, 193, 377),
        }, Point{1061, 1581}},
        //  the run of 24 December, 11:20: a Sizzlipede was a weak hit when a stop stood half in front of it, and the vote said no; 21 seconds later
        //  all of it was in view, and it was not tapped (it was at 11:23, and opened)
        {"a Pokémon that is sure enough, where a vote on a weak hit just said no", {
            seen('w', Shown::FIRST, "pokemon", 0.34, 756, 1653, 118, 42),
            seen('w', Shown::NEXT, "pokemon", 0.92, 859, 1675, 197, 110),
        }, Point{836, 1680}},
        {"a weak hit where a vote on a weak hit just said no", {
            seen('w', Shown::FIRST, "pokemon", 0.34, 756, 1653, 118, 42),
            seen('w', Shown::NEXT, "pokemon", 0.36, 859, 1675, 197, 110),
        }, std::nullopt},
        //  the run of 24 December, 11:21: the look at the whole screen and the enlarged one have the same stop, and only in the taller box of the
        //  enlarged one the Sizzlipede in front of it stands at its foot
        {"a Pokémon in front of a PokéStop that an enlarged look makes taller than it is", {
            seen('w', ALWAYS, "unable_pokestop", 0.82, 1132, 1278, 306, 407),
            seen('z', ALWAYS, "unable_pokestop", 0.67, 1117, 1296, 293, 427),
            seen('t', ALWAYS, "pokemon", 0.62, 1043, 1636, 217, 75),
            seen('t', ALWAYS, "pokemon", 0.52, 985, 1611, 183, 127),
        }, Point{1069, 1639}},
        //  the same run, 11:55: an enlarged look took the trainer for a PokéStop, but it was not sure at all
        {"a Pokémon in front of the trainer, who looks a little like a PokéStop", {
            seen('w', ALWAYS, "pokemon", 0.90, 960, 1700, 200, 160),
            seen('z', ALWAYS, "unable_pokestop", 0.215, 930, 1500, 180, 340),
        }, Point{984, 1708}},
        {"the foot of a PokéStop that only an enlarged look saw, and is surer of", {
            seen('w', ALWAYS, "pokemon", 0.30, 1180, 1491, 130, 95),
            seen('t', ALWAYS, "unable_pokestop", 0.64, 1178, 1362, 119, 203),
        }, std::nullopt, "stop_foot"},
        //  Team GO Rocket: the stop is opened with a full storage too, for its spin (what comes after it: AIPlaysAll_PokemonGoStepCheck.cpp)
        {"a PokéStop with Team GO Rocket, and the storage is full", {
            seen('w', ALWAYS, "rocket_pokestop", 0.78, 1583, 1452, 240, 420),
        }, Point{1583, 1452}, nullptr, true},
    };
    int failed = 0;
    for (const Place& place : places){
        QTemporaryDir folder;
        std::optional<Sight::Diary> diary;
        if (place.noted != nullptr){
            diary.emplace(folder.path(), [](const QString&){});
        }
        Field game(place.shown, place.full, diary.has_value() ? &*diary : nullptr);
        Brain::Eyes eyes(game);
        State state;
        state.bag_start = 0;                            //  (the bag and the gifts of this run are done)
        state.gift_last = 1;
        //  (one that comes only at the next look: the camera turns before it)
        const bool next = std::any_of(place.shown.begin(), place.shown.end(), [](const Shown& s){ return s.when == Shown::NEXT; });
        for (int step = 0; step < 3 && !game.tapped.has_value() && (next || !game.turned); step++){
            game.sleep(do_map(game, state, eyes, game.screenshot()));
        }
        QString wrong;
        if (game.tapped.has_value() != place.tap.has_value()){
            wrong = game.tapped.has_value() ? QString("tapped at (%1, %2)").arg(game.tapped->x).arg(game.tapped->y) : QString("not tapped");
        }else if (place.tap.has_value() && (std::abs(game.tapped->x - place.tap->x) > 3 || std::abs(game.tapped->y - place.tap->y) > 3)){
            wrong = QString("tapped at (%1, %2), not at (%3, %4)").arg(game.tapped->x).arg(game.tapped->y).arg(place.tap->x).arg(place.tap->y);
        }else if (!place.tap.has_value() && !game.turned){
            wrong = "the camera was not turned";
        }else if (diary.has_value()){
            diary.reset();                              //  (the last look is written now)
            QString written;
            for (const QString& name : QDir(folder.path() + "/sight").entryList(QStringList{"*.jsonl"})){
                QFile file(folder.path() + "/sight/" + name);
                written += file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
            }
            if (!written.contains(QString("[\"%1\",").arg(place.noted))){
                wrong = QString("the sight diary does not say '%1': ").arg(place.noted) + written;
            }
        }
        if (!wrong.isEmpty()){
            report << QString("FAILED: %1: %2 (%3)").arg(QString::fromUtf8(place.name), wrong, game.told.join(" / "));
            failed++;
        }
    }
    report << QString("map: %1 places with a \"Pokémon\" or a PokéStop looked at, %2 went another way").arg(places.size()).arg(failed);
    return failed;
}

//  29 December 2026: ten taps on streets and houses that only the enlarged looks took for a Pokémon, and what came to stand at those places of the screen after
//  the camera had turned was left alone for 5 to 30 minutes: Pokémon of 0.51 to 0.97.
int check_left_alone(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto check = [&](const char* name, const std::vector<Shown>& shown, bool unclear, bool tap, bool clear, const cv::Point& place = {1080, 1328}){
        Field game(shown, false, nullptr);
        Brain::Eyes eyes(game);
        State state;
        state.bag_start = 0;
        state.gift_last = 1;
        state.cooldown.push_back(Cool{place.x, place.y, game.wall() + 1800, false, unclear});
        for (int step = 0; step < 3 && !game.tapped.has_value() && !game.turned; step++){
            game.sleep(do_map(game, state, eyes, game.screenshot()));
        }
        played++;
        const bool said = !tap || (state.last_tap.clear == clear && state.cooldown.back().only_unclear == !clear);
        if (game.tapped.has_value() != tap || !said){
            failed++;
            report << QString("FAILED: %1: %2 (%3)").arg(QString::fromUtf8(name), game.tapped.has_value() != tap ? (tap ? "not tapped" : "tapped") : "not kept how clear it was", game.told.join(" / "));
        }
    };
    const Shown::When ALWAYS = Shown::ALWAYS;
    const std::vector<Shown> clear{seen('w', ALWAYS, "pokemon", 0.55, 1144, 1267, 103, 111)};
    const std::vector<Shown> both{seen('t', ALWAYS, "pokemon", 0.96, 1180, 1262, 168, 113), seen('w', ALWAYS, "pokemon", 0.92, 1180, 1266, 168, 113)};
    const std::vector<Shown> enlarged{seen('z', ALWAYS, "pokemon", 0.93, 1144, 1267, 103, 111)};
    const std::vector<Shown> weak{seen('w', ALWAYS, "pokemon", 0.45, 1144, 1267, 103, 111), seen('z', ALWAYS, "pokemon", 0.80, 1144, 1267, 103, 111)};
    const std::vector<Shown> beside{seen('z', ALWAYS, "pokemon", 0.93, 1144, 1267, 103, 111), seen('w', ALWAYS, "pokemon", 0.93, 1450, 1267, 103, 111)};
    check("a clear Pokémon where an unclear one opened nothing", clear, true, true, true);
    check("the same, and the enlarged looks see it too", both, true, true, true);
    check("a clear Pokémon where a clear one opened nothing", clear, false, false, false);
    check("one that only an enlarged look sees, where an unclear one opened nothing", enlarged, true, false, false);
    check("one that the look at the whole screen is not sure of, where an unclear one opened nothing", weak, true, false, false);
    const std::vector<Shown> far{seen('z', ALWAYS, "pokemon", 0.93, 460, 1500, 103, 111)};
    check("one that only an enlarged look sees, at another place", far, true, true, false);
    check("one that only an enlarged look sees, with a clear one at another place (under the buttons on the right)", beside, true, false, false);
    //  A weak hit next to a clear one that is not tapped itself (it is in the column of the trainer), and a sure one of an enlarged look beside both: the vote
    //  taps that one, and its place counts for the weak hit too, else the same place is tapped at every look.
    const std::vector<Shown> trainer{seen('w', ALWAYS, "pokemon", 0.55, 985, 1560, 103, 111), seen('z', ALWAYS, "pokemon", 0.30, 1000, 1560, 103, 111),
        seen('z', ALWAYS, "pokemon", 0.80, 1060, 1560, 103, 111)};
    check("a weak one next to a clear one that is not tapped, where nothing was tapped before", trainer, true, true, false);
    check("the same, where an unclear one opened nothing", trainer, true, false, false, {1060, 1560});
    report << QString("map: %1 Pokémon looked at where a tap opened nothing, %2 went another way").arg(played).arg(failed);
    return failed;
}


//  ---- the stop: was it spun, and is the bag full? (27 December 2026)

//  The screen of a PokéStop: the ring around the photo, of which `before` is purple when it opens and `after` once it was swiped (the rest is blue).  From
//  swipe `pink_at` on the pink message is there (0: never); what it is about says the main menu.  The storage and the bag are cleaned up by the real code.
class Stop : public Pretend::Game{
public:
    double before = 0;
    double after = 0;
    int pink_at = 0;
    bool menu_full = false;                     //  what the main menu says of the bag
    bool menu_read = true;                      //  the main menu can be read
    bool grunt = false;                         //  a Grunt of Team GO Rocket comes up when the stop closes
    int gives = 0;                              //  what a clean-up throws away
    State state;

    int swipes = 0;
    int spun = 0;
    int looks = 0;                              //  at the main menu
    int cleaned = 0;
    bool closed = false;                        //  the app is closed for this run

    cv::Mat picture() override{
        cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(240, 225, 200));
        const cv::Point middle(883, 1066);
        cv::circle(img, middle, 420, cv::Scalar(220, 130, 40), 52);
        const double purple = swipes > 0 ? after : before;
        if (purple > 0){
            cv::ellipse(img, middle, cv::Size(420, 420), 0, -90, -90 + 360 * purple, cv::Scalar(200, 70, 135), 52);
        }
        cv::circle(img, middle, 390, cv::Scalar(120, 125, 120), cv::FILLED);
        if (pink_at > 0 && swipes >= pink_at){
            cv::rectangle(img, cv::Rect(610, 1050, 550, 110), cv::Scalar(152, 106, 200), cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{
        Nav::Line line;
        line.text = menu_full ? "YOUR ITEM BAG IS FULL." : "TRY AGAIN LATER.";
        line.x = 884;
        line.y = 1105;
        line.words.push_back(Nav::Word{line.text, line.x, line.y});
        return pink_at > 0 && swipes >= pink_at ? Nav::Lines{line} : Nav::Lines();
    }
    void touch(int, int) override{}
    void drag(int, int, int, int) override{ swipes++; }
    void go_back() override{
        map = !grunt;
        grunt = false;
    }
    bool setting(const QString& key, bool fallback) override{ return key == "sight_filters" || fallback; }
    QString count(const QString& key) override{
        spun += key == "stops" ? 1 : 0;
        return "(counted)";
    }
    void check_menu_full() override{
        looks++;
        if (map && menu_read){                  //  (else 'menu check: main menu not recognised')
            state.bag_is_full = menu_full;
        }
    }
    void check_all_full() override{ Bag::check_all_full(*this, state); }
    int clean_bag() override{
        cleaned++;
        return gives;
    }
    void run_done() override{ closed = true; }
};

int check_stops(QStringList& report){
    int failed = 0;
    int played = 0;
    const auto check = [&](const char* name, const Stop& game, bool ok){
        played++;
        if (!ok){
            failed++;
            report << QString("FAILED: %1: %2 spun, %3 failed, %4 looks at the menu, %5 clean-ups, %6 (%7)").arg(QString::fromUtf8(name)).arg(game.spun)
                .arg(game.state.spin_fails).arg(game.looks).arg(game.cleaned).arg(QString(game.closed ? "closed" : "not closed"), game.told.join(" / "));
        }
    };
    const auto play_stop = [](Stop& game){
        game.t = 100000;
        (void)do_pokestop(game, game.state, game.screenshot());
    };
    {
        //  24 December 2026, 14:28 (g_spin_failed.png): 0.378 of the ring purple, the other half blue
        Stop game;
        game.after = 0.378;
        play_stop(game);
        check("a stop of which only a part of the ring turned purple was spun", game, game.spun == 1 && game.state.spin_fails == 0 && game.swipes == 1 && game.map);
    }
    {
        Stop game;
        game.before = 0.02;
        game.after = 0.05;
        play_stop(game);
        check("a stop with a blue ring took no spin", game, game.spun == 0 && game.state.spin_fails == 1 && game.swipes == 4 && game.map
              && game.kept.contains("g_spin_failed.png") && game.told.join("\n").contains("% of the ring is purple, "));
    }
    {
        Stop game;
        game.before = 0.3;
        game.after = 0.3;
        play_stop(game);
        check("a ring that was partly purple before the swipe says nothing", game, game.spun == 0 && game.state.spin_fails == 1);
    }
    {
        //  26 December, 13:50: 1583 of 1625 items, and the bot closed the app for a full bag
        Stop game;
        game.after = 0.3;
        game.pink_at = 1;
        game.gives = 10;
        game.state.storage_full = true;
        game.state.bag_cleaned = 100000 - 600;
        play_stop(game);
        check("a pink message at a stop that was spun, and there is room in the bag", game, game.spun == 1 && game.state.spin_fails == 0 && game.looks == 1
              && game.cleaned == 0 && !game.closed && game.state.spin);
    }
    {
        Stop game;
        game.pink_at = 1;
        play_stop(game);
        check("a pink message at a stop that was not spun, and there is room in the bag", game, game.spun == 0 && game.state.spin_fails == 1 && game.looks == 1
              && game.cleaned == 0 && game.state.spin && game.told.join("\n").contains("spin refused (the game says 'TRY AGAIN LATER.', and the bag is not full)"));
    }
    {
        Stop game;
        game.pink_at = 1;
        game.menu_full = true;
        game.gives = 10;
        play_stop(game);
        check("the bag is full: it is cleaned up at once, and the stops go on", game, game.spun == 0 && game.state.spin_fails == 0 && game.cleaned == 1
              && game.state.spin && !game.state.bag_is_full && game.state.stops_rest_until == 0);
    }
    {
        //  6 December, 22:00: 'GRUNT: IF YOU GET IN OUR WAY ...' was on the screen after it, with 1627 of 1625 items in the bag
        Stop game;
        game.pink_at = 1;
        game.menu_full = true;
        game.grunt = true;
        game.gives = 3;
        play_stop(game);
        check("the bag is full at a stop with Team GO Rocket: first away from the Grunt, then the main menu", game, game.looks == 1 && game.cleaned == 1
              && game.state.spin_fails == 0 && game.map);
    }
    for (const bool part : {false, true}){
        Stop game;
        game.after = part ? 0.3 : 0;
        game.pink_at = 1;
        game.menu_read = false;
        game.gives = 3;
        play_stop(game);
        check(part ? "the main menu is not read, and a part of the ring turned purple: spun" : "the main menu is not read: the pink message is believed", game,
              game.spun == (part ? 1 : 0) && game.cleaned == (part ? 0 : 1) && game.state.spin_fails == 0);
    }
    //  The storage and the bag are full, and the bag was cleaned up ten minutes ago (27 December, 11:34: only 8 items could go then).
    for (const bool gave : {true, false}){
        Stop game;
        game.map = true;
        game.t = 100000;
        game.gives = 3;
        game.state.storage_full = true;
        game.state.bag_is_full = true;
        game.state.bag_cleaned = 100000 - 600;
        game.state.bag_gave = gave;
        game.check_all_full();
        check(gave ? "the last clean-up threw something away: the bag is cleaned up once more, the app plays on"
                   : "nothing in the bag could go the last time: the app is closed", game,
              game.cleaned == (gave ? 1 : 0) && game.closed == !gave && game.state.bag_is_full == !gave);
    }
    {
        Stop game;
        game.map = true;
        game.t = 100000;
        game.state.storage_full = true;
        game.state.bag_is_full = true;
        game.state.bag_cleaned = 100000 - 600;
        game.state.bag_gave = true;
        game.check_all_full();
        check("the bag is cleaned up once more, and now nothing can go: the app is closed", game, game.cleaned == 1 && game.closed && !game.state.bag_gave);
    }
    report << QString("map: %1 stops and full bags played, %2 went another way").arg(played).arg(failed);
    return failed;
}

}


int run_map_checks(const QString& golden, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of the map are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const QJsonArray readers = root.value("readers").toArray();
    const QJsonObject constants = root.value("constants").toObject();
    const double start = root.value("start").toDouble();
    int failed = check_places(report) + check_left_alone(report) + check_stops(report);

    //  the numbers
    const auto mine = map_constants();
    for (const auto& one : mine){
        const QJsonArray want = constants.value(one.first).toArray();
        bool same = (size_t)want.size() == one.second.size();
        for (size_t i = 0; same && i < one.second.size(); i++){
            same = std::abs(want.at((qsizetype)i).toDouble() - one.second[i]) < 1e-12;
        }
        if (!same){
            report << QString("FAILED: the number %1 of the map is not that of the Python code (%2)").arg(one.first, describe(want));
            failed++;
        }
    }
    if ((size_t)constants.size() != mine.size()){
        report << QString("FAILED: the Python code has %1 numbers of the map, the port %2").arg(constants.size()).arg(mine.size());
        failed++;
    }

    //  the readers of pixels
    for (const QJsonValue& v : readers){
        const QJsonObject c = v.toObject();
        const cv::Mat img = make_picture(c.value("pic").toArray());
        QStringList wrong;
        if (ring_spun(img) != c.value("ring").toBool()){
            wrong << "ring_spun";
        }
        if (bag_full(img) != c.value("bag").toBool()){
            wrong << "bag_full";
        }
        if (box_full_ball(img) != c.value("full").toBool()){
            wrong << "box_full_ball";
        }
        for (const QJsonValue& s : c.value("spun").toArray()){
            const QJsonArray box = s.toObject().value("box").toArray();
            Brain::Detection stop;
            stop.label = "pokestop";
            stop.score = 0.9;
            stop.cx = box.at(0).toInt();
            stop.cy = box.at(1).toInt();
            stop.w = box.at(2).toInt();
            stop.h = box.at(3).toInt();
            if (looks_spun(img, stop) != s.toObject().value("value").toBool()){
                wrong << QString("looks_spun(%1)").arg(describe(box));
            }
        }
        if (!wrong.isEmpty()){
            report << QString("FAILED: on the picture '%1' the port reads another way than the Python code: %2").arg(c.value("id").toString(), wrong.join(", "));
            failed++;
        }
    }

    //  the stories
    for (const QJsonValue& v : cases){
        const QJsonObject c = v.toObject();
        const QString what = play(c, start);
        if (!what.isEmpty()){
            report << QString("FAILED: the story '%1' went another way: %2").arg(c.value("id").toString(), what);
            failed++;
        }
    }
    report << QString("map: %1 pictures of the readers and %2 stories played, %3 went another way").arg(readers.size()).arg(cases.size()).arg(failed);
    return failed;
}


}
}
}
}
