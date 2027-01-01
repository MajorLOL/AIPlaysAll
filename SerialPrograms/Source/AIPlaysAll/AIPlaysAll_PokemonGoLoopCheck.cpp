/*  AIPlaysAll Pokemon GO Loop Check (the fight loop played on the fights of the Python one)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_loop_golden.py holds fights of the fight loop of gamebot.py as lists of events: what the
 *  loop was given (the pictures, what the text reader read, the answer of the check for the map) and what it did (taps,
 *  swipes, calls of the tapper and of the looker, lines of the log, sleeps, what it saved, what it returned).  The host
 *  here gives the port the same, one after the other, and says where the port does something else: the first event that
 *  differs ends that fight.
 *
 */

#include <chrono>
#include <cmath>
#include <map>
#include <thread>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoLoop.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoRocketFight.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Loop{

namespace{


//  Thrown when the port went another way: ends the fight (not a std::exception: the loop must not take it for an error of the phone).
struct Abort{};

class Replay;

double mean_of(const cv::Mat& img){
    const cv::Scalar sum = cv::sum(img);
    double total = 0;
    for (int c = 0; c < img.channels(); c++){
        total += sum[c];
    }
    return total / ((double)img.rows * img.cols * img.channels());
}

QString describe(const QJsonArray& event){
    QString text = QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact));
    if (text.size() > 300){
        text = text.left(300) + "...";
    }
    return text;
}

class ReplayStream : public Stream{
public:
    ReplayStream(Replay& replay) : m_replay(replay){}
    bool healthy() override{ return true; }
    bool starting() override{ return false; }
    bool wait_new(long long seq, double timeout, double not_before, long long& seq_out, double& t, cv::Mat& small) override;
    QString describe() override{ return "fake phone"; }
    void close() override{}
private:
    Replay& m_replay;
};

//  The thread of the tapper, without the thread: poll() is what it would have done in the time that went by (a swipe of the
//  little game when its planner has one, else a fast tap while it is on) - the Python recording does the same.
class ReplayTapper : public Tapper{
public:
    ReplayTapper(Replay& replay, Point xy, int ms) : m_replay(replay), m_xy(xy), m_ms(ms){}
    void go() override;
    void pause() override;
    void aim(const std::optional<Point>& xy) override;
    void sweep(const Planner& planner) override;
    void tap(int x, int y, int ms = 120) override;
    void touch(int how, int x, int y) override;
    int taps() const override{ return m_taps; }
    int swipes() const override{ return m_swipes; }
    void close() override{
        m_sweep = Planner();
        m_on = false;
    }
    void poll();

private:
    Replay& m_replay;
    Point m_xy;
    int m_ms;
    bool m_on = false;
    Planner m_sweep;
    std::optional<Point> m_aim;
    int m_taps = 0;
    int m_swipes = 0;
};

class Replay : public Host{
public:
    Replay(const QJsonObject& test_case, const QJsonObject& root, const QString& fixtures)
        : m_fixtures(fixtures)
        , m_spec(test_case.value("spec").toObject())
        , m_events(test_case.value("events").toArray())
        , m_t(root.value("start").toDouble())
    {}

    //  ---- the events
    bool failed = false;
    QString message;
    qsizetype index = 0;

    void fail(const QString& text){
        if (!failed){
            failed = true;
            message = QString("event %1: ").arg(index) + text;
        }
        throw Abort();
    }

    //  The next event, which has to be of this kind (and at this time).
    QJsonArray next(const char* kind, const QString& doing){
        if (failed){
            throw Abort();
        }
        if (index >= m_events.size()){
            fail("the port went on after the last event of the Python loop: " + doing);
        }
        const QJsonArray event = m_events.at(index).toArray();
        if (event.at(0).toString() != kind){
            fail("the Python loop did " + describe(event) + ", the port: " + doing);
        }
        if (std::abs(event.at(1).toDouble() - m_t) > 1e-6){
            fail(QString("the Python loop did %1 at the time %2, the port: %3 at %4").arg(describe(event), QString::number(event.at(1).toDouble(), 'f', 6), doing, QString::number(m_t, 'f', 6)));
        }
        index++;
        return event;
    }
    //  An event that the loop does (nothing to give back): after a failure it is left alone.
    QJsonArray out(const char* kind, const QString& doing){
        if (failed){
            throw Abort();
        }
        return next(kind, doing);
    }
    //  An event that moves the clock: the loop is given the time that it was given.
    QJsonArray input(const char* kind, const QString& doing){
        if (failed){
            throw Abort();
        }
        if (index >= m_events.size()){
            fail("the port went on after the last event of the Python loop: " + doing);
        }
        const QJsonArray event = m_events.at(index).toArray();
        if (event.at(0).toString() != kind){
            fail("the Python loop did " + describe(event) + ", the port: " + doing);
        }
        m_t = event.at(1).toDouble();
        index++;
        return event;
    }

    //  ---- the numbers of the event compared
    void same(const QJsonArray& event, int at, double value, const QString& what){
        if (std::abs(event.at(at).toDouble() - value) > 1e-6){
            fail(QString("%1 differs: the Python loop did %2, the port: %3").arg(what, describe(event), QString::number(value, 'f', 6)));
        }
    }

    cv::Mat picture(const QString& name, int w, int h){
        const QString key = QString("%1 %2x%3").arg(name).arg(w).arg(h);
        const auto found = m_pictures.find(key);
        if (found != m_pictures.end()){
            return found->second;
        }
        QString file = name;
        const bool exit = file.endsWith("+exit");     //  (the question 'Exit the Trainer Battle?', drawn over the picture)
        if (exit){
            file.chop(5);
        }
        const bool no_hud = file.endsWith("+nohud");  //  (the name boxes at the top painted black: the little game of a charged attack without the HUD)
        if (no_hud){
            file.chop(6);
        }
        const cv::Mat raw = cv::imread((m_fixtures + "/" + file + ".jpg").toStdString());
        if (raw.empty()){
            fail("the picture is not there: " + file);
        }
        cv::Mat img;
        cv::resize(raw, img, cv::Size(w, h), 0, 0, cv::INTER_AREA);
        if (exit){
            cv::rectangle(img, cv::Point((int)(0.08 * w), (int)(0.30 * h)), cv::Point((int)(0.92 * w), (int)(0.72 * h)), cv::Scalar(255, 255, 255), cv::FILLED);
            cv::rectangle(img, cv::Point((int)(0.27 * w), (int)(0.49 * h)), cv::Point((int)(0.73 * w), (int)(0.55 * h)), cv::Scalar(110, 205, 120), cv::FILLED);
        }
        if (no_hud){
            img(cv::Rect(0, 0, w, (int)(0.2 * h))) = cv::Scalar(0, 0, 0);
        }
        m_pictures[key] = img;
        return img;
    }

    //  ---- the Host
    double monotonic() override{ return m_t; }
    void sleep(double seconds) override{
        const QJsonArray event = out("sleep", QString("sleep(%1)").arg(seconds));
        same(event, 2, seconds, "the sleep");
        m_t += seconds;
    }
    void log(const QString& text) override{
        const QJsonArray event = out("log", "the log line: " + text);
        if (event.at(2).toString() != text){
            fail("the log line differs: the Python loop wrote '" + event.at(2).toString() + "', the port: '" + text + "'");
        }
    }
    cv::Mat screenshot() override{
        const QJsonArray event = input("screenshot", "a screenshot");
        const cv::Mat img = picture(event.at(2).toString(), REF_W, REF_H);
        if (m_tapper != nullptr){
            m_tapper->poll();
        }
        return img;
    }
    Stream* stream() override{
        if (!m_spec.value("video").toBool()){
            return nullptr;
        }
        return &m_stream;
    }
    std::unique_ptr<Tapper> make_tapper(Point fast, int ms) override{
        std::unique_ptr<ReplayTapper> tapper = std::make_unique<ReplayTapper>(*this, fast, ms);
        m_tapper = tapper.get();
        return tapper;
    }
    bool on_map(const cv::Mat&) override{
        const QJsonArray event = out("on_map", "the check for the map");
        return event.at(2).toBool();
    }
    Vision::Seen features(const cv::Mat& small) override{
        Vision::Seen s = Vision::features(small);
        if (m_spec.value("patch").toString() == "no_hud"){      //  (the story in which the name boxes are never recognised)
            s.hud = false;
            s.ready = {false, false};
            s.done = Vision::done_button(small);
            s.get_ready = false;
            s.balls.reset();
        }
        return s;
    }
    std::optional<std::pair<bool, QString>> hopeless(Fight::Fight& fight, int foes) override{
        if (m_spec.value("patch").toString() != "one_vs_two"){
            return std::nullopt;
        }
        //  (the story of the test that tells the fight it is lost when its last Pokémon is against two)
        return std::make_pair(fight.alive().size() == 1 && foes == 2, QString("Lanturn is our last Pokémon and loses (told by the test)"));
    }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{
        const QJsonArray event = out("ocr", QString("a reading of lines (%1 x %2, from %3)").arg(img.cols).arg(img.rows).arg(y0));
        if (event.at(2).toInt() != img.rows || event.at(3).toInt() != img.cols || event.at(4).toInt() != y0
            || event.at(5).isNull() != !y1.has_value() || (y1.has_value() && event.at(5).toInt() != *y1)
            || std::abs(event.at(6).toDouble() - scale) > 1e-9){
            fail(QString("the reading differs: the Python loop read %1, the port: %2 x %3 rows %4 to %5 scale %6")
                .arg(describe(event)).arg(img.cols).arg(img.rows).arg(y0).arg(y1.has_value() ? QString::number(*y1) : QString("end")).arg(scale));
        }
        if (std::abs(event.at(7).toDouble() - mean_of(img)) > 0.6){
            fail(QString("the picture that was read differs: its mean is %1 and the Python loop read one of %2 (%3)")
                .arg(mean_of(img), 0, 'f', 2).arg(event.at(7).toDouble(), 0, 'f', 2).arg(describe(event)));
        }
        Nav::Lines lines;
        for (const QJsonValue& v : event.at(8).toArray()){
            const QJsonArray line = v.toArray();
            Nav::Line out_line;
            out_line.text = line.at(0).toString();
            out_line.x = line.at(1).toInt();
            out_line.y = line.at(2).toInt();
            for (const QJsonValue& w : line.at(3).toArray()){
                const QJsonArray word = w.toArray();
                out_line.words.push_back(Nav::Word{word.at(0).toString(), word.at(1).toInt(), word.at(2).toInt()});
            }
            lines.push_back(out_line);
        }
        return lines;
    }
    QString ocr_line(const cv::Mat& img, int lines) override{
        const QJsonArray event = out("ocr_line", QString("a reading of one line (%1 x %2)").arg(img.cols).arg(img.rows));
        if (event.at(2).toInt() != img.rows || event.at(3).toInt() != img.cols || event.at(4).toInt() != lines){
            fail(QString("the reading differs: the Python loop read %1, the port: %2 x %3, %4 line(s)").arg(describe(event)).arg(img.cols).arg(img.rows).arg(lines));
        }
        if (std::abs(event.at(5).toDouble() - mean_of(img)) > 0.6){
            fail(QString("the picture that was read differs: its mean is %1 and the Python loop read one of %2 (%3)")
                .arg(mean_of(img), 0, 'f', 2).arg(event.at(5).toDouble(), 0, 'f', 2).arg(describe(event)));
        }
        return event.at(6).toString();
    }
    bool give_up_enabled() override{ return m_spec.value("give_up").toBool(); }
    bool aim_enabled() override{ return m_spec.value("aim").toBool(); }
    void aim_disabled() override{}
    QString league() override{ return m_spec.value("league").toString(); }
    Fight::Known load_seen() override{
        Fight::Known known;
        for (const QJsonValue& v : m_spec.value("seen").toArray()){
            const QJsonArray entry = v.toArray();
            Fight::Counts counts;
            for (const QJsonValue& c : entry.at(1).toArray()){
                counts.push_back({c.toArray().at(0).toString(), c.toArray().at(1).toInt()});
            }
            known.push_back({entry.at(0).toString(), counts});
        }
        return known;
    }
    void save_seen(const Fight::Known& known) override{
        const QJsonArray event = out("save_seen", "what was seen in this fight is saved");
        const QJsonObject want = event.at(2).toObject();
        if ((size_t)want.size() != known.size()){
            fail(QString("what was seen differs: the Python loop saved %1, the port saved %2 species").arg(describe(event)).arg(known.size()));
        }
        for (const auto& species : known){
            const QJsonObject moves = want.value(species.first).toObject();
            if ((size_t)moves.size() != species.second.size()){
                fail("what was seen of " + species.first + " differs: " + describe(event));
            }
            for (const auto& move : species.second){
                if (moves.value(move.first).toInt(-1) != move.second){
                    fail("what was seen of " + species.first + " differs: " + describe(event));
                }
            }
        }
    }
    std::map<QString, Minigame::Learned> load_minigames() override{
        std::map<QString, Minigame::Learned> learned;
        const QJsonObject all = m_spec.value("minigames").toObject();
        for (auto it = all.begin(); it != all.end(); ++it){
            Minigame::Learned l;
            auto lines = [](const QJsonValue& value){
                std::vector<Minigame::Line> out_lines;
                for (const QJsonValue& v : value.toArray()){
                    const QJsonArray a = v.toArray();
                    out_lines.push_back(Minigame::Line{a.at(0).toDouble(), a.at(1).toDouble(), a.at(2).toDouble(), a.at(3).toDouble()});
                }
                return out_lines;
            };
            l.rows = lines(it.value().toObject().value("rows"));
            l.gates = lines(it.value().toObject().value("gates"));
            learned[it.key()] = l;
        }
        return learned;
    }
    void save_minigames(const std::map<QString, Minigame::Learned>& learned) override{
        const QJsonArray event = out("save_minigames", "what was learned of the little games is saved");
        const QJsonObject want = event.at(2).toObject();
        if ((size_t)want.size() != learned.size()){
            fail("what was learned differs: " + describe(event));
        }
        for (const auto& one : learned){
            if (!want.contains(one.first)){
                fail("what was learned differs: " + describe(event));
            }
        }
    }
    void save_picture(const QString& name, const cv::Mat&) override{
        const QJsonArray event = out("save", "the picture " + name + " is saved");
        if (event.at(2).toString() != name){
            fail("the picture that is saved differs: the Python loop saved " + event.at(2).toString() + ", the port: " + name);
        }
    }
    bool threads() override{ return false; }
    //  The fights against Team GO Rocket tell that no screen check is wanted while the fight goes on (the fights of the league do not).
    void busy(double seconds) override{
        if (m_spec.value("fn").toString() != "rocket_fight"){
            return;
        }
        const QJsonArray event = out("busy", QString("busy(%1)").arg(seconds));
        same(event, 2, seconds, "the busy time");
    }
    //  The person who stops the bot: asked only in a story that has such a person.
    bool stop() override{
        if (!m_spec.contains("stop_at")){
            return false;
        }
        const QJsonArray event = out("stop", "the question whether the person stopped the bot");
        return event.at(2).toBool();
    }
    std::function<void(const char*)> looker_trace() override{
        return [this](const char* kind){ out(kind, QString("the looker starts to read (%1)").arg(kind)); };
    }

    //  ---- what the tapper did
    void tap_event(const char* kind, int x, int y, int ms, const char* who){
        const QString doing = QString("%1 at (%2, %3) for %4 ms (%5)").arg(kind).arg(x).arg(y).arg(ms).arg(who);
        const QJsonArray event = out(kind, doing);
        const bool plain = QString(kind) == "tap";
        if (event.at(2).toInt() != x || event.at(3).toInt() != y || (plain && (event.at(4).toInt() != ms || event.at(5).toString() != who))
            || (!plain && QString(kind) == "tap_motion" && event.at(4).toInt() != ms)){
            fail("the touch differs: the Python loop did " + describe(event) + ", the port: " + doing);
        }
    }
    void swipe_event(const std::vector<Stroke>& strokes){
        const QJsonArray event = out("swipe", QString("a swipe of %1 strokes").arg(strokes.size()));
        const QJsonArray want = event.at(2).toArray();
        bool same_strokes = (size_t)want.size() == strokes.size();
        for (size_t i = 0; same_strokes && i < strokes.size(); i++){
            const QJsonArray s = want.at((qsizetype)i).toArray();
            same_strokes = s.at(0).toInt() == strokes[i].x1 && s.at(1).toInt() == strokes[i].y1 && s.at(2).toInt() == strokes[i].x2
                && s.at(3).toInt() == strokes[i].y2 && s.at(4).toInt() == strokes[i].ms;
        }
        if (!same_strokes){
            QString mine;
            for (const Stroke& s : strokes){
                mine += QString("[%1, %2, %3, %4, %5] ").arg(s.x1).arg(s.y1).arg(s.x2).arg(s.y2).arg(s.ms);
            }
            fail("the swipes differ: the Python loop did " + describe(event) + ", the port: " + mine);
        }
    }

    ReplayTapper* m_tapper = nullptr;
    ReplayStream m_stream{*this};
    const QString m_fixtures;
    const QJsonObject m_spec;
    const QJsonArray m_events;
    double m_t;
    std::map<QString, cv::Mat> m_pictures;

    QJsonObject result_event(){
        const QJsonArray event = out("result", "the end of the loop");
        return event.at(2).toObject();
    }
};

bool ReplayStream::wait_new(long long seq, double, double, long long& seq_out, double& t, cv::Mat& small){
    const QJsonArray event = m_replay.input("wait_new", "a picture of the live video");
    small = m_replay.picture(event.at(2).toString(), VIEW_W, VIEW_H);
    seq_out = seq + 1;
    t = m_replay.monotonic();
    m_replay.m_tapper->poll();
    return true;
}

void ReplayTapper::go(){
    m_on = true;
    m_replay.out("go", "the fast taps go on");
}
void ReplayTapper::pause(){
    m_on = false;
    m_replay.out("pause", "the fast taps stop");
}
void ReplayTapper::aim(const std::optional<Point>& xy){
    m_aim = xy;
    const QJsonArray event = m_replay.out("aim", xy.has_value() ? QString("aim at (%1, %2)").arg(xy->x).arg(xy->y) : QString("aim at the usual place"));
    const bool same = xy.has_value() ? (event.at(2).isArray() && event.at(2).toArray().at(0).toInt() == xy->x && event.at(2).toArray().at(1).toInt() == xy->y)
                                     : event.at(2).isNull();
    if (!same){
        m_replay.fail("the aim differs: the Python loop did " + describe(event));
    }
}
void ReplayTapper::sweep(const Planner& planner){
    m_sweep = planner;
    const QJsonArray event = m_replay.out("sweep", planner ? "a little game is swiped" : "no little game any more");
    if (event.at(2).toInt() != (planner ? 1 : 0)){
        m_replay.fail("the little game differs: the Python loop did " + describe(event));
    }
}
void ReplayTapper::tap(int x, int y, int ms){
    m_replay.tap_event("tap", x, y, ms, "main");
}
void ReplayTapper::touch(int how, int x, int y){
    switch (how){
    case 0: m_replay.tap_event("tap_quick", x, y, 1, "main"); break;
    case 1: m_replay.tap_event("tap_motion", x, y, 80, "main"); break;
    case 2: m_replay.tap_event("tap", x, y, 60, "main"); break;
    default: m_replay.tap_event("tap", x, y, 220, "main"); break;
    }
}
void ReplayTapper::poll(){
    if (m_sweep){
        std::vector<Stroke> strokes;
        try{
            strokes = m_sweep();
        }catch (const std::exception&){
        }
        if (!strokes.empty()){
            m_replay.swipe_event(strokes);
            m_swipes += (int)strokes.size();
            return;
        }
    }
    if (m_on){
        const Point xy = m_aim.has_value() ? *m_aim : m_xy;
        m_replay.tap_event("tap", xy.x, xy.y, m_ms, "fast");
        m_taps++;
    }
}


std::optional<Battle::TeamEntry> team_entry(const QJsonObject& e){
    Battle::TeamEntry entry;
    entry.species = e.value("species").toString();
    entry.shadow = e.value("shadow").toBool();
    if (e.contains("cp")){
        entry.cp = e.value("cp").toInt();
    }
    if (e.contains("hp")){
        entry.hp = e.value("hp").toInt();
    }
    if (e.contains("fast")){
        entry.fast = e.value("fast").toString();
    }
    if (e.contains("charged")){
        QStringList charged;
        for (const QJsonValue& v : e.value("charged").toArray()){
            charged << v.toString();
        }
        entry.charged = charged;
    }
    return entry;
}


//  ---- the map or the fight (24 December 2026): drawn, with the colours and places that were measured on the pictures of that run

//  The map: the Poké Ball button at the bottom, its middle moved by (dx, dy), drawn `size` times as big and `wide` times as wide.
cv::Mat drawn_map(double dx = 0, double dy = 0, double size = 1.0, double wide = 1.0){
    cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(150, 220, 160));
    const cv::Point at((int)std::lround(883 + dx), (int)std::lround(1991 + dy));
    const auto big = [&](double r){ return (int)std::lround(r * size); };
    const auto egg = [&](double r){ return cv::Size(big(r * wide), big(r)); };
    cv::ellipse(img, at, egg(85), 0, 0, 360, cv::Scalar(253, 253, 253), cv::FILLED);
    cv::ellipse(img, at, egg(85), 0, 180, 360, cv::Scalar(68, 55, 253), cv::FILLED);
    cv::ellipse(img, at, egg(35), 0, 0, 360, cv::Scalar(253, 253, 253), cv::FILLED);
    cv::ellipse(img, at, egg(25), 0, 0, 360, cv::Scalar(166, 167, 147), cv::FILLED);
    return img;
}

//  A fight with a single charged attack: its round button in the middle, filled from below, with its name under it.  `behind`: the colour of
//  something big behind the button (a Pokémon that jumps there).
cv::Mat drawn_fight(const std::optional<cv::Scalar>& behind = {}){
    cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(120, 170, 90));
    if (behind.has_value()){
        cv::ellipse(img, cv::Point(883, 1900), cv::Size(420, 260), 0, 0, 360, *behind, cv::FILLED);
    }
    cv::circle(img, cv::Point(883, 1826), 140, cv::Scalar(110, 90, 240), cv::FILLED);
    cv::ellipse(img, cv::Point(883, 1826), cv::Size(140, 140), 0, 40, 140, cv::Scalar(4, 1, 208), cv::FILLED);
    for (int x = 700; x < 1070; x += 26){                   //  (the letters of the name: strokes with the arena between them)
        img(cv::Rect(x, 2018, 9, 32)) = cv::Scalar(196, 196, 200);
    }
    return img;
}

//  As the live video gives it: 704 x 880, squeezed, and made big again.
cv::Mat from_video(const cv::Mat& img){
    cv::Mat small, out;
    cv::resize(img, small, cv::Size(704, 880), 0, 0, cv::INTER_AREA);
    cv::GaussianBlur(small, small, cv::Size(5, 5), 0);
    cv::resize(small, out, cv::Size(REF_W, REF_H), 0, 0, cv::INTER_LINEAR);
    return out;
}

int check_map_or_fight(QStringList& report){
    int wrong = 0;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            wrong++;
            report << "FAILED: " + what;
        }
    };
    const auto dimmed = [](const cv::Mat& img, double light){
        cv::Mat out;
        img.convertTo(out, -1, light);
        return out;
    };
    const cv::Mat map = drawn_map();
    check(map_visible(map), "the drawn map is not seen as the map");
    check(map_visible(from_video(map)), "the drawn map is not seen on the live video");
    for (const double light : {0.5, 0.25, 0.16}){
        check(map_visible(dimmed(map, light)), QString("the drawn map is not seen when the game is dimmed to %1").arg(light));
        check(map_visible(dimmed(from_video(map), light)), QString("the drawn map is not seen on the live video when the game is dimmed to %1").arg(light));
    }
    for (const auto& [dx, dy] : {std::pair<int, int>(-45, 0), std::pair<int, int>(45, 0), std::pair<int, int>(-12, -15), std::pair<int, int>(12, 12)}){
        check(map_visible(drawn_map(dx, dy)), QString("the drawn map is not seen with its button moved by (%1, %2)").arg(dx).arg(dy));
    }
    for (const double size : {0.9, 1.1}){
        check(map_visible(drawn_map(0, 0, size)), QString("the drawn map is not seen with its button %1 times as big").arg(size));
    }
    for (const double wide : {0.9, 1.5, 1.8, 2.2}){             //  (a tall phone, stretched to the canvas)
        for (const int dy : {0, -15}){
            check(map_visible(drawn_map(0, dy, 1.0, wide)), QString("the drawn map is not seen with its button %1 times as wide, moved by %2").arg(wide).arg(dy));
        }
    }
    cv::Mat covered = map.clone();
    cv::circle(covered, cv::Point(940, 1950), 22, cv::Scalar(60, 170, 255), cv::FILLED);
    check(map_visible(covered), "the drawn map is not seen with something small over a side of its button");

    const std::vector<std::pair<QString, std::optional<cv::Scalar>>> fights = {
        {"the arena", {}}, {"a white Pokémon", cv::Scalar(250, 250, 250)}, {"a red Pokémon", cv::Scalar(30, 30, 200)}, {"a grey Pokémon", cv::Scalar(160, 160, 160)}
    };
    for (const auto& [name, behind] : fights){
        const cv::Mat fight = drawn_fight(behind);
        //  (the trap of that day: these two were all that the map was known by)
        const cv::Vec3b red = fight.at<cv::Vec3b>(1930, 883);
        const cv::Vec3b white = fight.at<cv::Vec3b>(2030, 883);
        check(red[2] > 2.5 * std::max(red[0], red[1]) && std::abs(white[2] - white[0]) < 20 && white[2] > 0.8 * red[2],
              "the drawn fight has no red and white in the middle of the menu button any more");
        check(!map_visible(fight), "a filled charged attack button in front of " + name + " is taken for the map");
        check(!map_visible(dimmed(fight, 0.5)), "a filled charged attack button in front of " + name + " is taken for the map when it is dark");
    }
    return wrong;
}

//  A fight that never ends by itself: the loop is stopped after `seconds`.
class Endless : public Pretend::Game{
public:
    Endless(const cv::Mat& shown, double seconds) : m_shown(shown), m_end(t + seconds){}
    bool taken = false;                         //  the check for the map says that this is the map
    std::function<Vision::Seen(double)> seen;   //  what the picture shows after so many seconds (nothing: what is on it)

    cv::Mat picture() override{ return m_shown; }
    Nav::Lines lines() override{ return {}; }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{
        return names.empty() ? Pretend::Game::ocr_lines(img, y0, y1, scale) : names;
    }
    Nav::Lines names;                           //  what is read in every place (empty: what the picture says)
    void touch(int, int) override{}
    void drag(int, int, int, int) override{}
    void go_back() override{}
    bool on_map(const cv::Mat&) override{ return taken; }
    bool threads() override{ return false; }
    bool stop() override{ return t > m_end; }
    Vision::Seen features(const cv::Mat& small) override{ return seen ? seen(t - 1000) : Pretend::Game::features(small); }

private:
    const cv::Mat m_shown;
    const double m_end;
};

int check_not_let_go(const QString& fixtures, const std::vector<Battle::Mon>& team, QStringList& report){
    int wrong = 0;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            wrong++;
            report << "FAILED: " + what;
        }
    };
    const cv::Mat raw = cv::imread((fixtures + "/fight/fight_ready.jpg").toStdString());
    if (raw.empty()){
        report << "FAILED: the picture of a fight is not there: fight/fight_ready.jpg";
        return 1;
    }
    cv::Mat fighting;
    cv::resize(raw, fighting, cv::Size(REF_W, REF_H), 0, 0, cv::INTER_CUBIC);
    {
        Endless game(fighting, 30);
        game.taken = true;
        const Result end = fight_battle(game, team);
        check(end.why == "stopped", "a fight with its name boxes on the screen was let go of: " + end.why);
    }
    {
        Endless game(drawn_map(), 30);
        game.taken = true;
        const Result end = fight_battle(game, team);
        check(end.why == "back on the map", "the loop did not end on the map: " + end.why);
    }
    //  A fight that is taken up again just before a shield question: the game shows both HP bars without the name boxes while the attack hits our
    //  shield.  That is not a fight whose name boxes cannot be read.  Without a question before it, it is.
    for (const bool question : {true, false}){
        Endless game(cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(120, 170, 90)), 9);
        game.seen = [question](double after){
            Vision::Seen out;
            if (question && after < 2){
                out.ring = true;
                out.count = "8";
                out.hex = true;
            }else if (after < 7){
                out.hp.me = 0.45;               //  (as they were read on the picture of that moment)
                out.hp.foe = 0.75;
            }
            return out;
        };
        (void)fight_battle(game, team);
        const bool said = game.kept.contains("g_battle_bars.png");
        check(said == !question, question ? "the pictures after a shield question are taken for a fight whose name boxes are not recognised"
                                          : "two HP bars without name boxes are not taken for a fight");
    }
    return wrong;
}

//  24 December 2026, 16:34: Payback of Dubwool was ready for ten seconds, held back for the fast attacks, and Dubwool fainted with it.  The log
//  says why it is held back, and it is thrown when the HP bar says that we go down.
int check_ready_attack(QStringList& report){
    std::optional<std::vector<Battle::Mon>> party = Battle::team_from_party({{"Dubwool", 1389}, {"Snorlax", 1461}, {"Zeraora", 1424}}, {});
    Battle::Move payback;
    if (!party.has_value() || party->size() != 3 || !Battle::move_by_id("PAYBACK", payback)){
        report << "FAILED: the party Dubwool, Snorlax, Zeraora is not made from the data";
        return 1;
    }
    (*party)[0].charged = {payback};
    Endless game(cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(120, 170, 90)), 25);
    Nav::Line line;
    line.text = "CP 1463 Toxtricity";
    line.words = {Nav::Word{"CP", 60, 40}, Nav::Word{"1463", 120, 40}, Nav::Word{"Toxtricity", 300, 40}};
    game.names = {line};
    game.seen = [](double after){
        Vision::Seen out;
        out.hud = true;
        out.one = after > 4;
        out.ready = {after > 4, false};
        out.hp.me = after < 15 ? 0.8 : 0.15;
        out.hp.foe = 0.64;
        return out;
    };
    (void)fight_battle(game, *party);
    int held = 0;
    int thrown = -1;
    for (int i = 0; i < game.told.size(); i++){
        if (game.told[i].contains("a charged attack of Dubwool is ready for 3") && game.told[i].contains("held back - farming down")){
            held++;
        }
        if (thrown < 0 && game.told[i].contains("throwing Payback") && game.told[i].contains("before we go down")){
            thrown = i;
        }
    }
    if (held != 1 || thrown < 0){
        report << QString("FAILED: Payback was ready all the time: the log said %1 time(s) why it is held back (1 is right), and it was %2 when we went down: %3")
            .arg(held).arg(thrown < 0 ? "not thrown" : "thrown", game.told.join(" | "));
        return 1;
    }
    return 0;
}

//  battle_mine.json (24 December 2026): the buttons of a Kecleon, a Zangoose and a Zeraora were kept as those of a Raichu, a Stunfisk and a Lapras.  What a
//  species cannot have is left out when the file is read; what it can have stays, and so does a species that the data does not know.
int check_kept_moves(QStringList& report){
    QTemporaryDir folder;
    QFile file(folder.path() + "/battle_mine.json");
    if (!folder.isValid() || !file.open(QIODevice::WriteOnly)){
        report << "FAILED: no file of the moves of ours can be made here";
        return 1;
    }
    file.write(R"({"raichu|1484": ["ICE_BEAM"], "raichu|1490": ["THUNDER_PUNCH", "ICE_BEAM"], "stunfisk|1471": ["POWER_UP_PUNCH"], "lapras|1489": ["HURRICANE"],
        "|1468": ["GYRO_BALL"], "raichu|1500": ["THUNDER_PUNCH", "WILD_CHARGE"], "dubwool|1389": ["PAYBACK"], "lapras|1400": ["SURF", "FRUSTRATION"],
        "a new one|1000": ["DIG"]})");
    file.close();
    Phone::Options options;
    options.folder = folder.path();
    options.video = false;
    Phone::AgentHost phone("127.0.0.1", 1, "", options, [](const QString&){});
    const std::map<QString, QStringList> kept = phone.load_mine();
    QStringList keys;
    for (const auto& item : kept){
        keys << item.first;
    }
    int wrong = 0;
    if (keys != QStringList({"a new one|1000", "dubwool|1389", "lapras|1400", "raichu|1500"})){
        wrong++;
        report << "FAILED: of the moves of ours that were kept these are believed: " + keys.join(", ");
    }
    phone.save_mine({{"raichu|1484", {"WILD_CHARGE"}}});
    if (phone.load_mine()["raichu|1484"] != QStringList{"WILD_CHARGE"} || phone.load_mine().size() != 5){
        wrong++;
        report << "FAILED: the moves of a Raichu that were read again are not kept";
    }
    //  The last parties are those of the app that is played.
    phone.parties = {{Battle::stand_in(0, 1468)}};
    phone.set_package(phone.package());
    const size_t same_app = phone.parties.size();
    phone.set_package(phone.package() + ".ares");
    if (same_app != 1 || !phone.parties.empty()){
        wrong++;
        report << "FAILED: the parties of one app are taken for those of the other";
    }
    return wrong;
}

//  One line of text as the text reader gives it: the words and where they start.
Nav::Line line_of(const std::vector<std::pair<QString, int>>& parts){
    Nav::Line line;
    QStringList text;
    for (const std::pair<QString, int>& part : parts){
        line.words.push_back(Nav::Word{part.first, part.second, 40});
        text << part.first;
    }
    line.text = text.join(' ');
    line.x = parts[0].second;
    line.y = 40;
    return line;
}
//  What stands in a name box ("CP 1497 Doublade"), word by word.
Nav::Lines box_of(const QString& box){
    std::vector<std::pair<QString, int>> parts;
    for (const QString& word : box.split(' ', Qt::SkipEmptyParts)){
        parts.emplace_back(word, 60 + 120 * (int)parts.size());
    }
    return parts.empty() ? Nav::Lines() : Nav::Lines{line_of(parts)};
}

//  A whole fight with a lead that is not known (27 December 2026): its buttons are read and thrown for what they say, its little game is swiped for that
//  type, and what is learned is kept only when the name box says who it is.
class Unknown : public Endless{
public:
    explicit Unknown(const QString& box) : Endless(cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(120, 170, 90)), 40){
        m_mine = box;
        seen = [](double after){
            Vision::Seen out;
            out.hud = true;
            out.ready = {false, after > 6};
            out.hp.me = 0.8;
            out.hp.foe = 0.9;
            return out;
        };
    }
    std::map<QString, QStringList> saved;
    void save_mine(const std::map<QString, QStringList>& mine) override{ saved = mine; }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int>, double) override{
        if (img.rows == REF_H){                 //  (the names under the buttons)
            return y0 > 1900 ? Nav::Lines{line_of({{"FELL", 400}, {"STINGER", 520}, {"WILD", 1150}, {"CHARGE", 1290}})} : Nav::Lines();
        }
        const bool mine = img.cols < 685;       //  (the name boxes: ours is the smaller one, 636 pixels and its border)
        return box_of(mine ? m_mine : QString("CP 1463 Azumarill"));
    }

private:
    QString m_mine;
};

int check_unknown_lead(QStringList& report){
    int wrong = 0;
    for (const char* box : {"", "Togedemaru CP 1468"}){
        QStringList notes;
        const std::vector<Battle::Mon> party = Battle::party_on_screen({{"NYY", 1468}, {"TOXTRICITY", 1498}, {"", 0}}, {}, {}, notes);
        Unknown game(QString::fromLatin1(box));
        const Result end = fight_battle(game, party);
        const QString told = game.told.join(" | ");
        const bool named = *box != 0;
        const std::map<QString, QStringList> want = named ? std::map<QString, QStringList>{{"togedemaru|1468", {"FELL_STINGER", "WILD_CHARGE"}}}
                                                          : std::map<QString, QStringList>();
        //  (only the right button is ever lit: of one that is not known that attack is thrown, of Togedemaru the cheaper one, which is ready too)
        if (end.why != "stopped" || !told.contains(named ? "throwing Fell Stinger" : "throwing Wild Charge")
            || !told.contains(named ? "little game of Fell Stinger (bug)" : "little game of Wild Charge (electric)") || game.saved != want
            || told.contains("our name box says Togedemaru (CP 1468)") != named){
            wrong++;
            report << QString("FAILED: a fight with a lead that is not known (name box '%1') ended with '%2', %3 kept: %4").arg(QString::fromLatin1(box), end.why)
                .arg(game.saved.size()).arg(told);
        }
    }
    return wrong;
}

//  A fight in which ours loses at the start and loses again later (29 December 2026): Toxtricity, Doublade and Aerodactyl, one CP apart each, as in the fight
//  in which the tap for Doublade fell in the countdown and nobody noticed.  The pretend game keeps the tiles shut while it counts down and for 45 seconds
//  after a switch, and what a tap does is up to it.
struct SwitchRules{
    int lost = 0;                               //  this many taps on an open tile do nothing
    bool in_place = false;                      //  the one that leaves gets the tile of the one that came in (else the tiles stand in party order)
    bool digits = true;                         //  the CP on a tile can be read
    bool names = true;                          //  the names in our name box can be read (else only the CP)
    bool tiles = true;                          //  the tiles are recognised
    const char* foes[2] = {"Seismitoad", "Azumarill"};      //  the lead of the foe, and the one that comes in later
    bool question = false;                      //  the foe attacks just after the first tap: a shield question
    bool misread = false;                       //  the CP in our name box is that of another one of ours (its name is right)
    double late = 0;                            //  seconds until our name box is read as that of the new one
    double hp = 0.8;                            //  the HP of the one that is there at the start (the others: 80%)
    double hit = 0;                             //  ... and after the first tap (0: the same)
    bool blank = false;                         //  our name box is never read
    double next_foe = 30.0;
    double open = 3.5;                          //  the tiles are shut until then
    int red = 3;                                //  the red Poké Balls of ours
};
class Switching : public Endless{
public:
    static constexpr double COUNTDOWN = 3.5;    //  seconds with the name boxes and the HP bars on the picture
    static constexpr double TIMER = 45.0;

    Switching(const std::vector<Battle::Mon>& party, const SwitchRules& rules)
        : Endless(cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(120, 170, 90)), 75)
        , m_party(party)
        , m_rules(rules)
        , m_digits(Vision::side_tile_cp(cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(120, 170, 90)), 0).size())
        , m_open(rules.open)
    {
        seen = [this](double after){
            Vision::Seen out;
            if (m_question.has_value() && after > *m_question && after < *m_question + 4){
                out.ring = true;
                out.count = "8";
                out.hex = true;
                return out;
            }
            out.hud = true;
            out.hp.me = on != 0 ? 0.8 : m_rules.hit > 0 && taps > 0 ? m_rules.hit : m_rules.hp;
            out.hp.foe = 0.9;
            out.balls = Vision::BallSlots();
            out.balls->me = {m_rules.red, 3 - m_rules.red};
            out.balls->foe = {3, 0};
            for (int i = 0; i < 2; i++){
                out.tiles.shown[i] = m_rules.tiles;
                out.tiles.shut[i] = m_rules.tiles && after < m_open;
            }
            return out;
        };
    }
    int on = 0;                                 //  who is on the field
    int early = 0;                              //  taps on a tile that was shut
    int taps = 0;                               //  ... and on one that was open
    double first = 0;                           //  when that was, for the first time
    std::vector<double> came;                   //  when somebody came in

    bool lead_switch_enabled() override{ return true; }
    void touch(int x, int y) override{
        for (int i = 0; i < 2; i++){
            if (std::abs(x - Vision::SIDE_TILE_X * REF_W) > 3 || std::abs(y - Vision::SIDE_TILE_Y[i] * REF_H) > 3){
                continue;
            }
            const double after = t - 1000;
            if (after < m_open){
                early++;
                return;
            }
            first = taps == 0 ? after : first;
            taps++;
            if (m_rules.question && !m_question.has_value()){
                m_question = after + 0.2;
            }
            if (m_rules.lost > 0){
                m_rules.lost--;
                return;
            }
            const int in = m_tiles[i];
            m_before = on;
            m_tiles[i] = on;
            on = in;
            if (!m_rules.in_place && m_tiles[0] > m_tiles[1]){
                std::swap(m_tiles[0], m_tiles[1]);
            }
            m_open = after + TIMER;
            came.push_back(after);
        }
    }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int>, double) override{
        const int there = !came.empty() && t - 1000 < came.back() + m_rules.late ? m_before : on;
        const Battle::Mon& mine = m_party[(size_t)there];
        if (img.rows == REF_H){                 //  (the names under the buttons)
            std::vector<std::pair<QString, int>> under;
            for (size_t i = 0; y0 > 1900 && i < mine.charged.size(); i++){
                int x = i == 0 ? 400 : 1150;
                for (const QString& word : mine.charged[i].name.toUpper().split(' ')){
                    under.emplace_back(word, x);
                    x += 130;
                }
            }
            return under.empty() ? Nav::Lines() : Nav::Lines{line_of(under)};
        }
        if (img.cols >= 685){                   //  (the name boxes: ours is the smaller one)
            return box_of("CP 1492 " + QString::fromLatin1(m_rules.foes[t - 1000 < m_rules.next_foe ? 0 : 1]));
        }
        if (m_rules.blank){
            return Nav::Lines();
        }
        return box_of(QString("CP %1").arg(m_rules.misread ? m_party[(size_t)(there + 1) % 3].cp : mine.cp) + (m_rules.names ? " " + mine.name : QString()));
    }
    QString ocr_line(const cv::Mat& img, int) override{
        if (img.size() != m_digits || !m_rules.digits){
            return QString();
        }
        m_read = 1 - m_read;                    //  (the upper tile is read first, then the lower one)
        return QString::number(m_party[(size_t)m_tiles[m_read]].cp);
    }

private:
    const std::vector<Battle::Mon> m_party;
    SwitchRules m_rules;
    const cv::Size m_digits;
    int m_tiles[2] = {1, 2};
    int m_read = 1;
    int m_before = 0;                           //  who was on the field before the last switch
    double m_open;
    std::optional<double> m_question;
};

int check_switches(QStringList& report){
    const std::optional<std::vector<Battle::Mon>> party = Battle::team_from_party({{"Toxtricity", 1498}, {"Doublade", 1497}, {"Aerodactyl", 1496}}, {});
    if (!party.has_value() || party->size() != 3){
        report << "FAILED: the party Toxtricity, Doublade, Aerodactyl is not made from the data";
        return 1;
    }
    int wrong = 0;
    //  Against Seismitoad Toxtricity loses and Aerodactyl does best; against Azumarill Aerodactyl loses and Toxtricity does best.
    const auto play = [&](const char* what, const SwitchRules& rules, const std::function<QString(const Switching&, const QString&)>& judge){
        Switching game(*party, rules);
        const Result end = fight_battle(game, *party);
        const QString told = game.told.join(" | ");
        const QString why = end.why != "stopped" ? "it ended with '" + end.why + "'" : judge(game, told);
        if (!why.isEmpty()){
            wrong++;
            report << QString("FAILED: switching in a fight, %1: %2 (%3 on the field, %4 taps, %5 early): %6").arg(QString::fromLatin1(what), why)
                .arg((*party)[(size_t)game.on].name).arg(game.taps).arg(game.early).arg(told);
        }
    };
    //  Twice, each with one tap: after the countdown, and as soon as the game allows it again.
    const auto twice = [](const Switching& game, const QString& told) -> QString{
        if (game.early != 0){
            return "a tile that is shut was tapped";
        }
        if (game.came.size() != 2 || game.on != 0 || game.taps != 2){
            return "Aerodactyl was to come in first and Toxtricity later, with one tap each";
        }
        if (game.came[0] > Switching::COUNTDOWN + 2 || game.came[1] > game.came[0] + Switching::TIMER + 3){
            return QString("it took too long: at %1 s and at %2 s").arg(game.came[0]).arg(game.came[1]);
        }
        if (told.count("s after the tap") != 2 || !told.contains("switching at the start - ") || !told.contains("switching in the middle of the fight - ")
            || told.contains("tapping again") || told.contains("fainted")){
            return "the log says something else";
        }
        return QString();
    };
    play("the tiles in party order", {}, twice);
    SwitchRules rules;
    rules.in_place = true;
    play("the one that leaves on the tile of the other", rules, twice);
    rules = {};
    rules.names = false;
    play("only the CP in the name box", rules, twice);
    rules = {};
    rules.misread = true;
    play("the CP in the name box is that of another one", rules, twice);
    //  Toxtricity does best against the second foe, but not with the HP that it left with.
    rules = {};
    rules.hp = 0.3;
    rules.late = 1.0;
    play("one with little HP leaves", rules, [](const Switching& game, const QString&) -> QString{
        return game.early == 0 && game.came.size() == 1 && game.on == 2 ? QString() : QString("it was to stay out: it has 30% HP");
    });
    rules = {};
    rules.question = true;
    play("a shield question right after the tap", rules, [](const Switching& game, const QString& told) -> QString{
        return game.early == 0 && game.taps == (int)game.came.size() && !game.came.empty() && told.contains("shield question - ")
            && told.count("s after the tap") == game.taps && !told.contains("did not count")
            ? QString() : QString("Aerodactyl came in before the question, and that was to be seen after it");
    });

    rules = {};
    rules.lost = 1;
    play("the first tap is lost", rules, [](const Switching& game, const QString& told) -> QString{
        return game.early == 0 && game.came.size() == 2 && game.taps == 3 && game.came[0] < Switching::COUNTDOWN + 6
            && told.count("tapping again") == 1 && told.count("s after the tap") == 2 ? QString() : QString("it was to be tapped again, once");
    });
    rules.blank = true;                         //  (then the tiles tell it: they are still open)
    play("the first tap is lost and our name box is not read", rules, [](const Switching& game, const QString&) -> QString{
        return !game.came.empty() && game.came[0] < game.first + 2.5 ? QString() : QString("the tiles were still open: it was to be tapped again soon");
    });
    rules.blank = false;
    rules.hit = 0.3;
    rules.late = 1.0;
    play("the first tap is lost and one with little HP leaves", rules, [](const Switching& game, const QString&) -> QString{
        return game.early == 0 && game.came.size() == 1 && game.on == 2 ? QString() : QString("it was to stay out: it had 30% HP at the second tap");
    });
    rules = {};
    rules.lost = 1;
    rules.next_foe = Switching::COUNTDOWN + 1;
    play("the first tap is lost and the foe switches", rules, [](const Switching& game, const QString& told) -> QString{
        return game.early == 0 && game.taps == 1 && game.came.empty() && told.contains("the name of the foe changed")
            ? QString() : QString("Toxtricity does best against the new one: no other tap");
    });
    rules = {};
    rules.lost = 1000;
    rules.foes[0] = rules.foes[1] = "Nidoqueen";
    play("no tap counts", rules, [](const Switching& game, const QString& told) -> QString{
        return game.early == 0 && game.came.empty() && game.taps == 9 && told.count("did not come in after 3 taps") == 3
            && !told.contains("s after the tap") ? QString() : QString("three times three taps, and then no more");
    });
    //  The other one comes in: the name box says so, and the fight goes on with that one.
    rules = {};
    rules.in_place = true;
    rules.digits = false;
    play("the wrong tile", rules, [](const Switching& game, const QString& told) -> QString{
        return game.came.size() == 2 && game.on == 1 && told.contains("battle: Doublade is on the field") && !told.contains("fainted")
            ? QString() : QString("Doublade came in, and that was not seen");
    });
    //  The tiles are not recognised: once at the start, when the countdown is surely over, and not in the middle of the fight.
    rules = {};
    rules.tiles = false;
    play("the tiles are not recognised", rules, [](const Switching& game, const QString&) -> QString{
        return game.early == 0 && game.taps == 1 && game.on == 2 ? QString() : QString("one switch, at the start");
    });
    //  A fight that is taken up again in the middle: the tiles are shut since a switch before that, or one of ours has fainted already.
    rules = {};
    rules.open = 40;
    rules.next_foe = 1000;
    play("the tiles are shut for long", rules, [](const Switching& game, const QString&) -> QString{
        return game.early == 0 && !game.came.empty() && game.came[0] > 40 ? QString() : QString("a tile that is shut was tapped, or none when it was open");
    });
    rules = {};
    rules.red = 2;
    play("one has fainted before", rules, [](const Switching& game, const QString&) -> QString{
        return game.early == 0 && game.taps == 0 ? QString() : QString("a tile was tapped, and it is not known who has fainted");
    });
    return wrong;
}

//  A touch that the loop asks for has a pause before it and after it (see OWN_TOUCH_PAUSE_MS), also in the middle of the fast attacks.
int check_touches_apart(QStringList& report){
    typedef std::chrono::steady_clock Clock;
    struct Hand : Fingers{
        struct Press{ int x; Clock::time_point down; Clock::time_point up; };
        std::vector<Press> presses;             //  (only one thread at a time touches; read when the tapper is closed)
        std::atomic<int> made{0};
        void tap(int x, int, int ms) override{
            const Clock::time_point down = Clock::now();
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            presses.push_back({x, down, Clock::now()});
            made++;
        }
        void swipes(const std::vector<Stroke>&) override{}
        void quick(int x, int y) override{ tap(x, y, 1); }
        void motion(int x, int y) override{ tap(x, y, 80); }
    } hand;
    const auto two_more = [&]{                  //  (a busy machine takes its time: a few seconds at the most)
        const int enough = hand.made + 2;
        for (int i = 0; i < 1000 && hand.made < enough; i++){
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    {
        ThreadedTapper tapper(hand, Point{884, 993}, 20);
        tapper.go();
        two_more();
        tapper.tap(885, 1801, 30);
        two_more();
        tapper.touch(0, 886, 1722);
        two_more();
        tapper.close();
    }
    int own = 0;
    int close_by = 0;
    for (size_t i = 0; i < hand.presses.size(); i++){
        if (hand.presses[i].x == 884){
            continue;
        }
        own++;
        const auto apart = [&](size_t a, size_t b){
            return hand.presses[b].down - hand.presses[a].up >= std::chrono::milliseconds(95);
        };
        if (i == 0 || i + 1 >= hand.presses.size() || !apart(i - 1, i) || !apart(i, i + 1)){
            close_by++;
        }
    }
    if (own != 2 || close_by != 0){
        report << QString("FAILED: %1 of %2 touches that the loop asked for followed a fast attack, or were followed by one, without a pause").arg(close_by).arg(own);
        return 1;
    }
    return 0;
}

}


int run_loop_checks(const QString& golden, const QString& fixtures, const QString& data, QStringList& report){
    QString error;
    if (!Battle::data_loaded() && !Battle::load_data(data, error)){
        report << "FAILED: the data of the engine is not there: " + error;
        return 1;
    }
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the fights of the fight loop are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    if (cases.isEmpty()){
        report << "FAILED: the file of fights of the fight loop is empty or not right: " + golden;
        return 1;
    }

    int wrong = 0;
    //  The numbers of the loop (the fights only show one where it crosses its limit).
    {
        const QJsonObject numbers = root.value("constants").toObject();
        QStringList known;
        for (const auto& [name, values] : loop_constants()){
            known << name;
            const QJsonArray want = numbers.value(name).toArray();
            bool same = (size_t)want.size() == values.size();
            for (size_t i = 0; same && i < values.size(); i++){
                same = want[(qsizetype)i].toDouble() == values[i];
            }
            if (!same){
                wrong++;
                report << "FAILED: the number " + name + " of the loop is not the number of gamebot.py";
            }
        }
        for (const QString& name : numbers.keys()){
            if (!known.contains(name)){
                wrong++;
                report << "FAILED: the number " + name + " of gamebot.py is not in the loop";
            }
        }
    }
    //  The check for the map, picture by picture.
    {
        Replay pictures(QJsonObject(), root, fixtures);
        const QJsonObject table = root.value("on_map").toObject();
        int differ = 0;
        for (auto it = table.begin(); it != table.end(); ++it){
            try{
                if (map_visible(pictures.picture(it.key(), REF_W, REF_H)) != it.value().toBool()){
                    differ++;
                    report << "FAILED: the check for the map says something else on " + it.key();
                }
            }catch (const Abort&){
                differ++;
                report << "FAILED: " + pictures.message;
            }
        }
        wrong += differ;
    }

    std::vector<Battle::TeamEntry> entries;
    for (const QJsonValue& v : root.value("team").toArray()){
        entries.push_back(*team_entry(v.toObject()));
    }
    const std::vector<Battle::Mon> team = Battle::build_team(entries);
    wrong += check_map_or_fight(report);
    wrong += check_not_let_go(fixtures, team, report);
    wrong += check_ready_attack(report);
    wrong += check_kept_moves(report);
    wrong += check_unknown_lead(report);
    wrong += check_switches(report);
    wrong += check_touches_apart(report);

    int events = 0;
    for (const QJsonValue& value : cases){
        const QJsonObject one = value.toObject();
        Replay host(one, root, fixtures);
        Result result;
        try{
            result = fight_battle(host, team);
            const QJsonObject want = host.result_event();
            if (want.value("result").toString() != result.result || want.value("why").toString() != result.why
                || want.value("gave_up").toBool() != result.gave_up || want.value("seconds").toInt() != result.seconds){
                host.fail(QString("the fight ended differently: the Python loop returned %1, the port: result '%2', why '%3', gave up %4, %5 s")
                    .arg(QString::fromUtf8(QJsonDocument(want).toJson(QJsonDocument::Compact)), result.result, result.why).arg(result.gave_up).arg(result.seconds));
            }
            if (host.index != one.value("events").toArray().size()){
                host.fail("the port ended before the Python loop did");
            }
        }catch (const Abort&){
        }
        events += (int)host.index;
        if (host.failed){
            wrong++;
            report << "FAILED: " + one.value("id").toString() + ": " + host.message;
        }
    }
    report << QString("%1 fights played, %2 events, %3 of them went another way").arg(cases.size()).arg(events).arg(wrong);
    return wrong;
}

int run_rocket_fight_checks(const QString& golden, const QString& fixtures, const QString& data, QStringList& report, bool stop_at_first){
    QString error;
    if (!Battle::data_loaded() && !Battle::load_data(data, error)){
        report << "FAILED: the data of the engine is not there: " + error;
        return 1;
    }
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the fights against Team GO Rocket are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    if (cases.isEmpty()){
        report << "FAILED: the file of fights against Team GO Rocket is empty or not right: " + golden;
        return 1;
    }
    int wrong = 0;
    int events = 0;
    for (const QJsonValue& value : cases){
        const QJsonObject one = value.toObject();
        Replay host(one, root, fixtures);
        try{
            int seconds = 0;
            QString what;
            bool threw = false;
            try{
                seconds = RocketFight::rocket_fight(host);
            }catch (const Abort&){
                throw;
            }catch (const std::exception& e){
                threw = true;
                what = QString::fromUtf8(e.what());
            }
            if (threw){
                const QJsonArray event = host.out("raised", "the end of the fight (it threw)");
                if (event.at(2).toString() != what){
                    host.fail("the port threw '" + what + "', the Python code '" + event.at(2).toString() + "'");
                }
            }else{
                const QJsonArray event = host.out("result", "the end of the fight");
                if (event.at(2).toInt() != seconds){
                    host.fail(QString("the fight took another time: the Python code %1 s, the port %2 s").arg(event.at(2).toInt()).arg(seconds));
                }
            }
            if (host.index != one.value("events").toArray().size()){
                host.fail("the port ended before the Python code did");
            }
        }catch (const Abort&){
        }
        events += (int)host.index;
        if (host.failed){
            wrong++;
            report << "FAILED: " + one.value("id").toString() + ": " + host.message;
            if (stop_at_first){
                break;
            }
        }
    }
    report << QString("rocket fight: %1 fights played, %2 events, %3 of them went another way").arg(cases.size()).arg(events).arg(wrong);
    return wrong;
}


}
}
}
}
