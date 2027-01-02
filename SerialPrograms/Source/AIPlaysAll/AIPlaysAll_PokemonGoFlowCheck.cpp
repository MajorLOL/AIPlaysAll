/*  AIPlaysAll Pokemon GO Flow Check (the walk around a fight played on the stories of the Python one)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_flow_golden.py holds stories of the walk of gamebot.py (battle_open_menu(), _battle_to_map()
 *  and battle_run()) as lists of events: what the walk was given (the screenshots, what the text reader read, the answers of
 *  the check for the map and of the screen classifier, the fights that were fought) and what it did (taps, swipes, BACK, lines
 *  of the log, sleeps, pictures that were saved, what it returned).  The host here gives the port the same, one after the
 *  other, and says where the port does something else: the first event that differs ends that story.
 *
 *  A screenshot is not in the file: the file says how it is made (white, rectangles of colour, the lower part of a screenshot
 *  of the Battle screen, a screenshot of a fight) and the host makes it here from the pictures in tests/fixtures.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoBot.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPretend.h"
#include "AIPlaysAll_PokemonGoTeamsFiles.h"
#include "AIPlaysAll_PokemonGoThrow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Flow{

namespace{

const int REF_W = Loop::REF_W;
const int REF_H = Loop::REF_H;


//  Thrown when the port went another way: ends the story (not a std::exception: the walk must not take it for an error of the phone).
struct Abort{};

double mean_of(const cv::Mat& img){
    const cv::Scalar sum = cv::sum(img);
    double total = 0;
    for (int c = 0; c < img.channels(); c++){
        total += sum[c];
    }
    return total / ((double)img.rows * img.cols * img.channels());
}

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

QJsonArray points(const std::vector<Spot>& spots){
    QJsonArray out;
    for (const Spot& s : spots){
        out.append(QJsonArray{s.first, s.second});
    }
    return out;
}


class Replay : public Host{
public:
    Replay(const QJsonObject& test_case, double start, const QString& fixtures, const QJsonObject& labels)
        : m_fixtures(fixtures)
        , m_labels(labels)
        , m_spec(test_case.value("spec").toObject())
        , m_events(test_case.value("events").toArray())
        , m_t(start)
    {}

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
            fail("the port went on after the last event of the Python walk: " + doing);
        }
        return m_events.at(index).toArray();
    }
    //  The next event, which has to be of this kind (and at this time).
    QJsonArray out(const char* kind, const QString& doing){
        const QJsonArray event = peek(doing);
        if (event.at(0).toString() != kind){
            fail("the Python walk did " + describe(event) + ", the port: " + doing);
        }
        if (std::abs(event.at(1).toDouble() - m_t) > 1e-6){
            fail(QString("the Python walk did %1 at the time %2, the port: %3 at %4")
                .arg(describe(event), QString::number(event.at(1).toDouble(), 'f', 6), doing, QString::number(m_t, 'f', 6)));
        }
        index++;
        return event;
    }
    //  An event that moves the clock: the walk is given the time that it was given.
    QJsonArray input(const char* kind, const QString& doing){
        const QJsonArray event = peek(doing);
        if (event.at(0).toString() != kind){
            fail("the Python walk did " + describe(event) + ", the port: " + doing);
        }
        m_t = event.at(1).toDouble();
        index++;
        return event;
    }

    void same(const QJsonArray& event, int at, double value, const QString& what){
        if (std::abs(event.at(at).toDouble() - value) > 1e-6){
            fail(QString("%1 differs: the Python walk did %2, the port: %3").arg(what, describe(event), QString::number(value, 'f', 6)));
        }
    }

    //  ---- the pictures (how make_flow_golden.make_picture() makes them)
    cv::Mat read(const QString& file){
        const auto found = m_files.find(file);
        if (found != m_files.end()){
            return found->second;
        }
        const cv::Mat raw = cv::imread((m_fixtures + "/" + file).toStdString());
        if (raw.empty()){
            fail("the picture is not there: " + file);
        }
        m_files[file] = raw;
        return raw;
    }
    cv::Mat scaled(const cv::Mat& raw){
        cv::Mat img;
        cv::resize(raw, img, cv::Size(REF_W, REF_H), 0, 0, cv::INTER_CUBIC);
        return img;
    }
    cv::Mat picture(const QJsonArray& spec){
        const QString key = QString::fromUtf8(QJsonDocument(spec).toJson(QJsonDocument::Compact));
        const auto found = m_pictures.find(key);
        if (found != m_pictures.end()){
            return found->second;
        }
        const QString kind = spec.at(0).toString();
        cv::Mat img;
        if (kind == "white"){
            img = cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(255, 255, 255));
        }else if (kind == "rect"){
            img = cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(255, 255, 255));
            for (const QJsonValue& v : spec.at(1).toArray()){
                const QJsonArray r = v.toArray();
                const QJsonArray c = r.at(4).toArray();
                const int y0 = (int)(r.at(0).toDouble() * REF_H);
                const int y1 = std::min((int)(r.at(1).toDouble() * REF_H), REF_H);
                const int x0 = (int)(r.at(2).toDouble() * REF_W);
                const int x1 = std::min((int)(r.at(3).toDouble() * REF_W), REF_W);
                img(cv::Range(y0, y1), cv::Range(x0, x1)) = cv::Scalar(c.at(0).toDouble(), c.at(1).toDouble(), c.at(2).toDouble());
            }
        }else if (kind == "battle"){
            const cv::Mat strip = read("nav/" + spec.at(1).toString() + ".jpg");
            cv::Mat full(strip.rows * 5, strip.cols, CV_8UC3, cv::Scalar(255, 255, 255));
            strip.copyTo(full(cv::Rect(0, full.rows - strip.rows, strip.cols, strip.rows)));
            img = scaled(full);
        }else if (kind == "done"){
            img = scaled(read("nav/home_done.jpg"));
            if (spec.at(1).toBool()){
                img(cv::Range((int)(0.80 * REF_H), (int)(0.92 * REF_H)), cv::Range((int)(0.08 * REF_W), (int)(0.42 * REF_W))) = cv::Scalar(255, 255, 255);
            }
        }else if (kind == "fight"){
            img = scaled(read("fight/" + spec.at(1).toString() + ".jpg"));
        }else{
            fail("a picture that is not known: " + kind);
        }
        m_pictures[key] = img;
        return img;
    }

    //  ---- Loop::Host
    double monotonic() override{ return m_t; }
    void sleep(double seconds) override{
        const QJsonArray event = out("sleep", QString("sleep(%1)").arg(seconds));
        same(event, 2, seconds, "the sleep");
        m_t += seconds;
    }
    void log(const QString& text) override{
        const QJsonArray event = out("log", "the log line: " + text);
        if (event.at(2).toString() != text){
            fail("the log line differs: the Python walk wrote '" + event.at(2).toString() + "', the port: '" + text + "'");
        }
    }
    cv::Mat screenshot() override{
        const QJsonArray event = peek("a screenshot");
        if (event.at(0).toString() == "screenshot_fail"){
            m_t = event.at(1).toDouble();
            index++;
            throw std::runtime_error(event.at(2).toString().toStdString());
        }
        const QJsonArray shot = input("screenshot", "a screenshot");
        return picture(shot.at(2).toArray());
    }
    Loop::Stream* stream() override{ return nullptr; }
    std::unique_ptr<Loop::Tapper> make_tapper(Point, int) override{
        fail("the walk made a tapper of the fast taps (a fight was not played)");
    }
    bool on_map(const cv::Mat&) override{
        return out("on_map", "the check for the map").at(2).toBool();
    }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{
        const QJsonArray event = out("ocr", QString("a reading of lines (%1 x %2, from %3)").arg(img.cols).arg(img.rows).arg(y0));
        if (event.at(2).toInt() != img.rows || event.at(3).toInt() != img.cols || event.at(4).toInt() != y0
            || event.at(5).isNull() != !y1.has_value() || (y1.has_value() && event.at(5).toInt() != *y1)
            || std::abs(event.at(6).toDouble() - scale) > 1e-9){
            fail(QString("the reading differs: the Python walk read %1, the port: %2 x %3 rows %4 to %5 scale %6")
                .arg(describe(event)).arg(img.cols).arg(img.rows).arg(y0).arg(y1.has_value() ? QString::number(*y1) : QString("end")).arg(scale));
        }
        if (std::abs(event.at(7).toDouble() - mean_of(img)) > 0.6){
            fail(QString("the picture that was read differs: its mean is %1 and the Python walk read one of %2 (%3)")
                .arg(mean_of(img), 0, 'f', 2).arg(event.at(7).toDouble(), 0, 'f', 2).arg(describe(event)));
        }
        Nav::Lines lines;
        for (const QJsonValue& v : event.at(8).toArray()){
            const QJsonArray line = v.toArray();
            Nav::Line one;
            one.text = line.at(0).toString();
            one.x = line.at(1).toInt();
            one.y = line.at(2).toInt();
            for (const QJsonValue& w : line.at(3).toArray()){
                const QJsonArray word = w.toArray();
                one.words.push_back(Nav::Word{word.at(0).toString(), word.at(1).toInt(), word.at(2).toInt()});
            }
            lines.push_back(one);
        }
        return lines;
    }
    QString ocr_line(const cv::Mat& img, int lines) override{
        const QJsonArray event = out("ocr_line", QString("a reading of one line (%1 x %2)").arg(img.cols).arg(img.rows));
        if (event.at(2).toInt() != img.rows || event.at(3).toInt() != img.cols || event.at(4).toInt() != lines){
            fail(QString("the reading differs: the Python walk read %1, the port: %2 x %3, %4 line(s)").arg(describe(event)).arg(img.cols).arg(img.rows).arg(lines));
        }
        if (std::abs(event.at(5).toDouble() - mean_of(img)) > 0.6){
            fail(QString("the picture that was read differs: its mean is %1 and the Python walk read one of %2 (%3)")
                .arg(mean_of(img), 0, 'f', 2).arg(event.at(5).toDouble(), 0, 'f', 2).arg(describe(event)));
        }
        //  The picture of the label of a button is held to the picture that gamebot.button_label() gave the reader (the file has it
        //  as PNG under the hash that the event has).  OpenCV does not compute a resize or a top-hat bit for bit the same on every
        //  computer, so a few pixels (at most one in a thousand) may be another colour; a wrong zone or threshold changes thousands.
        if (event.at(7).isString()){
            const cv::Mat flat = img.isContinuous() ? img : img.clone();
            const QByteArray bytes = QByteArray::fromRawData((const char*)flat.data, (qsizetype)(flat.total() * flat.elemSize()));
            const QString digest = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex());
            if (digest != event.at(7).toString()){
                const QByteArray png = QByteArray::fromBase64(m_labels.value(event.at(7).toString()).toString().toLatin1());
                const cv::Mat want = png.isEmpty() ? cv::Mat() : cv::imdecode(cv::Mat(1, (int)png.size(), CV_8UC1, (void*)png.constData()), cv::IMREAD_UNCHANGED);
                if (want.empty()){
                    fail("the picture of the label of the button is not in the file (" + describe(event) + ")");
                }
                if (want.size() != img.size() || want.type() != img.type()){
                    fail("the picture of the label of the button has another size than the one of gamebot.py (" + describe(event) + ")");
                }
                const int differ = cv::countNonZero(want != img);
                if (differ > (int)(img.total() / 1000)){
                    fail(QString("the picture of the label of the button is not the picture of gamebot.py: %1 of its %2 pixels differ (%3)")
                        .arg(differ).arg(img.total()).arg(describe(event)));
                }
            }
        }
        return event.at(6).toString();
    }
    bool give_up_enabled() override{ return false; }
    bool aim_enabled() override{ return false; }
    void aim_disabled() override{}
    QString league() override{ return m_spec.value("league").toString(); }
    Fight::Known load_seen() override{ return Fight::Known(); }
    void save_seen(const Fight::Known&) override{ fail("the walk saved what was seen in a fight"); }
    std::map<QString, Minigame::Learned> load_minigames() override{ return std::map<QString, Minigame::Learned>(); }
    void save_minigames(const std::map<QString, Minigame::Learned>&) override{ fail("the walk saved what was learned of a little game"); }
    void save_picture(const QString& name, const cv::Mat&) override{
        const QJsonArray event = out("save", "the picture " + name + " is saved");
        if (event.at(2).toString() != name){
            fail("the picture that is saved differs: the Python walk saved " + event.at(2).toString() + ", the port: " + name);
        }
    }
    void beat() override{ out("beat", "a beat"); }
    bool stop() override{ return out("stop", "the question whether the person stopped").at(2).toBool(); }
    bool threads() override{ return false; }

    //  ---- Flow::Host
    double wall() override{ return m_t; }
    void tap(int x, int y) override{
        const QString doing = QString("a tap at (%1, %2)").arg(x).arg(y);
        const QJsonArray event = out("tap", doing);
        if (event.at(2).toInt() != x || event.at(3).toInt() != y){
            fail("the tap differs: the Python walk did " + describe(event) + ", the port: " + doing);
        }
    }
    void swipe(int x1, int y1, int x2, int y2, int ms) override{
        const QString doing = QString("a swipe from (%1, %2) to (%3, %4) in %5 ms").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out("swipe", doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail("the swipe differs: the Python walk did " + describe(event) + ", the port: " + doing);
        }
    }
    void back() override{ out("back", "BACK"); }
    std::pair<QString, double> screen_class(const cv::Mat&) override{
        const QJsonArray event = out("class", "the screen classifier");
        return {event.at(2).toString(), event.at(3).toDouble()};
    }
    void restart_game() override{ out("restart", "restarting the game"); }
    void recheck_shot_mode() override{ out("recheck", "the comparison of the screenshots again"); }
    void mark_battles_done() override{ out("mark_done", "the battles of today are written down as done"); }
    QString day_count(const QString& key) override{
        const QJsonArray event = out("day_count", "the count of the day (" + key + ")");
        if (event.at(2).toString() != key){
            fail("the count of the day differs: the Python walk asked for " + describe(event) + ", the port: " + key);
        }
        return event.at(3).toString();
    }
    QStringList team_names() override{
        QStringList names;
        for (const QJsonValue& v : m_spec.value("names").toArray()){
            names << v.toString();
        }
        return names;
    }
    bool no_more() override{ return out("no_more", "the question whether the time of the run is up").at(2).toBool(); }
    Loop::Result fight(const std::vector<Battle::Mon>& team, const std::vector<Point>& use_spots) override{
        const QJsonArray event = out("fight", QString("a fight (%1 places of USE THIS PARTY)").arg(use_spots.size()));
        QJsonArray mons;                    //  (the team it fights with: the Pokémon of the stories have no CP, only a name)
        for (const Battle::Mon& m : team){
            if (!m.species.isEmpty()){
                mons.append(QJsonArray{m.label(), m.cp});
            }
        }
        if (event.at(5).toArray() != mons){
            fail("the team of the fight differs: the Python walk fought with " + describe(event) + ", the port with "
                 + QString::fromUtf8(QJsonDocument(mons).toJson(QJsonDocument::Compact)));
        }
        const QJsonArray want = event.at(2).toArray();
        bool same_spots = (size_t)want.size() == use_spots.size();
        for (size_t i = 0; same_spots && i < use_spots.size(); i++){
            const QJsonArray p = want.at((qsizetype)i).toArray();
            same_spots = p.at(0).toInt() == use_spots[i].x && p.at(1).toInt() == use_spots[i].y;
        }
        if (!same_spots){
            fail("the places of USE THIS PARTY differ: the Python walk gave the fight " + describe(event) + ", the port: " + QString::number(use_spots.size()) + " places");
        }
        const QString raised = event.at(4).toString();
        if (raised == "interrupt"){
            throw Interrupted();
        }
        if (raised == "error"){
            throw std::runtime_error("boom");
        }
        const QJsonObject res = event.at(3).toObject();
        Loop::Result result;
        result.result = res.value("result").toString();
        result.why = res.value("why").toString();
        result.seconds = (int)res.value("seconds").toDouble();
        result.gave_up = res.value("gave_up").toBool();
        m_t += res.value("seconds").toDouble();
        return result;
    }

    //  ---- the end of the story
    //  What the walk returned has to be what the Python walk returned.
    void finish(const QJsonValue& got){
        const QJsonArray event = out("result", "the end of the walk");
        if (event.at(2) != got){
            fail("the walk ended differently: the Python walk returned " + describe(event.at(2)) + ", the port: " + describe(got));
        }
    }
    //  The walk did not return (it was stopped or it failed): the Python walk did not either.
    void finish_raised(const QString& kind, const QString& what){
        const QJsonArray event = out("raised", "the end of the walk (" + kind + ")");
        if (event.at(2).toString() != kind || (kind == "error" && event.at(3).toString() != what)){
            fail("the walk ended differently: the Python walk did " + describe(event) + ", the port: " + kind + " '" + what + "'");
        }
    }

    const QJsonObject& spec() const{ return m_spec; }

private:
    const QString m_fixtures;
    const QJsonObject m_labels;
    const QJsonObject m_spec;
    const QJsonArray m_events;
    double m_t;
    std::map<QString, cv::Mat> m_files;
    std::map<QString, cv::Mat> m_pictures;
};


QJsonObject info_object(const Info& info){
    QJsonObject out;
    out["ok"] = info.ok;
    out["why"] = info.why;
    out["title"] = info.title;
    QJsonArray members;
    for (const QString& m : info.members){
        members.append(m);
    }
    out["members"] = members;
    out["use_spots"] = points(info.use_spots);
    out["chosen"] = info.chosen;
    out["leave"] = info.leave;
    out["catch"] = info.catch_reward;
    out["done_today"] = info.done_today;
    QJsonArray leagues;
    for (const auto& league : info.leagues){
        leagues.append(QJsonArray{league.first, league.second});
    }
    out["leagues"] = leagues;
    return out;
}

QJsonObject run_object(const Run& run){
    QJsonObject out;
    out["fought"] = run.fought;
    out["wins"] = run.wins;
    out["leave"] = run.leave.has_value() ? QJsonValue(*run.leave) : QJsonValue(QJsonValue::Null);
    out["catch"] = run.catch_reward.has_value() ? QJsonValue(*run.catch_reward) : QJsonValue(QJsonValue::Null);
    out["done_today"] = run.done_today;
    return out;
}


//  ---- the list of the leagues

//  A line as it is read: its words from left to right, `x` the middle of the first one.
Nav::Line line_at(const char* text, int x, int y){
    Nav::Line line;
    line.text = QString::fromUtf8(text);
    line.y = y;
    for (const QString& word : line.text.split(' ')){
        line.words.push_back(Nav::Word{word, x, y});
        x += 24 * (int)word.size() + 60;
    }
    line.x = line.words[0].x;
    return line;
}

//  The list of 25 December 2026 (an unfolded phone), with the title as it was read that night.  `pale`: the leagues that come next are read as well.
Nav::Lines league_screen(const std::vector<Nav::Line>& title, bool pale = false){
    Nav::Lines out = title;
    for (const Nav::Line& line : {line_at("MASTER LEAGUE: MEGA", 1090, 937), line_at("EDITION", 1088, 1015), line_at("MAX CP PER POKÉMON: NO LIMIT", 1025, 1104),
                                  line_at("HOLIDAY CUP: GREAT", 1100, 1322), line_at("LEAGUE EDITION", 1090, 1403), line_at("MAX CP PER POKÉMON: 1.500", 1025, 1491),
                                  line_at("LIMITED SELECTION", 1054, 1542), line_at("SEE WHAT’S COMING NEXT ON 29 DECEMBER!", 394, 1797)}){
        out.push_back(line);
    }
    if (pale){
        out.push_back(line_at("GREAT LEAGUE: MEGA", 1060, 1980));
        out.push_back(line_at("EDITION", 1088, 2060));
        out.push_back(line_at("MAX CP PER POKÉMON: 1.500", 1025, 2150));
    }
    return out;
}

int check_leagues(QStringList& report){
    int wrong = 0;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            wrong++;
            report << "FAILED: the list of the leagues: " + what;
        }
    };
    const auto told = [](const Nav::Lines& lines){
        QStringList out;
        for (const Nav::OpenLeague& one : Nav::open_leagues(lines)){
            out << QString("%1 %2 at y %3").arg(one.name).arg(one.cp).arg(one.y);
        }
        return out.join(", ");
    };
    const QString both = "Master League: Mega Edition 10000 at y 937, Holiday Cup: Great League Edition 1500 at y 1322";
    const std::pair<const char*, std::vector<Nav::Line>> titles[] = {
        {"read as it is", {line_at("CHOOSE YOUR LEAGUE", 707, 720)}},
        {"read as ACHOOSE", {line_at("ACHOOSE YOUR LEAGUE", 707, 720)}},
        {"without CHOOSE", {line_at("YOUR LEAGUE", 890, 720)}},
        {"without CHOOSE, with signs of the background", {line_at("» = YOUR LEAGUE", 800, 720), line_at("- #", 1100, 790), line_at("VA", 1240, 1230)}},
        {"not read", {}},
        {"not read, but signs of the background", {line_at("= VA", 1000, 720)}},
        //  (what is read when a part of the title is blurred on the real picture of 25 December: it is no word of the name of the first league)
        {"read as LEAGUE", {line_at("LEAGUE", 1061, 720)}},
        {"read as ACHOOSE LEAGUE", {line_at("ACHOOSE", 707, 720), line_at("LEAGUE", 1061, 720)}},
        {"read as CHOOSE YOUR", {line_at("CHOOSE YOUR", 707, 720)}},
        {"read as OUR LEAGUE", {line_at("‘OUR LEAGUE", 902, 720)}},
        {"read as YOUR LEAGU", {line_at("ACHOOSE YOUR LEAGU®", 707, 720)}},
        {"read as LAGUE", {line_at("LAGUE", 1070, 720), line_at("- ~ Z", 1100, 790)}},
    };
    for (const auto& [name, title] : titles){
        for (const bool pale : {false, true}){
            const Nav::Lines lines = league_screen(title, pale);
            const QString of = QString("with its title %1%2 ").arg(name, pale ? ", the next leagues read as well," : "");
            check(Nav::screen_kind(lines, false, "Great League") == "league", of + "it is not known: " + Nav::screen_kind(lines, false, "Great League"));
            check(told(lines) == both, of + "the open leagues are " + told(lines));
            check(Nav::league_lines(Nav::open_part(lines), "Great League").empty(), of + "a league that comes next is taken for an open one");
        }
    }
    //  A smaller canvas of the same shape: the same leagues.
    Nav::Lines scaled = league_screen({line_at("LEAGUE", 1061, 720)});
    for (Nav::Line& line : scaled){
        line.x = line.x * 1080 / 1768;
        line.y = line.y * 1080 / 1768;
        for (Nav::Word& word : line.words){
            word.x = word.x * 1080 / 1768;
            word.y = word.y * 1080 / 1768;
        }
    }
    const std::vector<std::pair<QString, int>> narrow = Nav::read_leagues(scaled, 1080);
    check(narrow == Nav::read_leagues(league_screen({}), 1768) && narrow.size() == 2, QString("on a smaller screen %1 leagues are read").arg(narrow.size()));
    check(Nav::screen_kind(scaled, false, "Great League", 1080.0 / 1768) == "league", "it is not known on a smaller screen");
    //  A name of which a line is not read, under a part of the title: what is read of it, or no league at all, never a league with the word of the title.
    const auto without = [](std::initializer_list<int> rows){
        Nav::Lines out;
        for (const Nav::Line& line : league_screen({line_at("LEAGUE", 1061, 720)})){
            if (std::find(rows.begin(), rows.end(), line.y) == rows.end()){
                out.push_back(line);
            }
        }
        return out;
    };
    const QString cup_only = "Holiday Cup: Great League Edition 1500 at y 1322";
    check(told(without({1015})) == "Master League: Mega 10000 at y 937, " + cup_only, "without the last line of a name the leagues are " + told(without({1015})));
    check(told(without({937})) == "Edition 10000 at y 1015, " + cup_only, "without the first line of a name the leagues are " + told(without({937})));
    check(told(without({937, 1015})) == cup_only, "without the name of the first league the leagues are " + told(without({937, 1015})));
    //  A limit that is not read: the league under it keeps its own name and place.
    check(told(without({1104})) == cup_only, "without the limit of the first league the leagues are " + told(without({1104})));
    //  One open league: with a part of the title, not without it (the party screen shows one league with its limit too).
    const Nav::Lines one{line_at("ULTRA LEAGUE", 1056, 971), line_at("MAX CP PER POKÉMON: 2.500", 1025, 1058)};
    Nav::Lines titled = one;
    titled.push_back(line_at("YOUR LEAGUE", 890, 720));
    check(Nav::screen_kind(titled, false, "Great League") == "league", "one open league under YOUR LEAGUE is not the list");
    check(Nav::screen_kind(one, false, "Great League") == "other", "one league without the title is taken for the list");
    //  A cup between two leagues: LIMITED SELECTION is its last line, not the name of the next one.
    Nav::Lines cup = one;
    cup.push_back(line_at("LIMITED SELECTION", 1054, 1120));
    cup.push_back(line_at("MASTER LEAGUE", 1056, 1330));
    cup.push_back(line_at("MAX CP PER POKÉMON: NO LIMIT", 1025, 1420));
    check(told(cup) == "Ultra League 2500 at y 971, Master League 10000 at y 1330", "the league under a cup is " + told(cup));
    //  What is not the list: the PARTY tab of the Battle screen (its leagues are in the middle), the party screen with its own words not read, and the
    //  Battle screen.
    check(Nav::screen_kind({line_at("GREAT LEAGUE", 780, 640), line_at("MAX CP PER POKÉMON: 1.500", 700, 710), line_at("ULTRA LEAGUE", 780, 2010),
                            line_at("MAX CP PER POKÉMON: 2.500", 700, 2085)}, false, "Little League") == "other", "the PARTY tab is taken for it");
    check(Nav::screen_kind({line_at("HOLIDAY CUP: GREAT", 640, 460), line_at("LEAGUE EDITION", 700, 541), line_at("MAX CP PER POKÉMON: 1.500", 640, 675),
                            line_at("LIMITED SELECTION - ELIGIBLE", 640, 742), line_at("NEW PARTY", 805, 1322)}, false, "Little League") == "other",
          "the party screen is taken for it");
    check(Nav::screen_kind({line_at("BATTLE PARTY", 525, 150), line_at("GO BATTLE LEAGUE", 705, 1276),
                            line_at("MASTER LEAGUE: MEGA EDITION, HOLIDAY CUP: GREAT LEAGUE EDITION", 376, 1510),
                            line_at("CHOOSE A REWARD TIER TO ENTER THE GO BATTLE LEAGUE", 414, 1596)}, false, "Great League") == "home",
          "the Battle screen is taken for it");
    return wrong;
}


//  ---- a fight that the fight loop lets go of too early (24 December 2026)

//  The party screen of a league, and the fight after it.  Every call of fight() plays the next line of `script`: the result ("" when the loop ended
//  without one) and what is on the screen then.
class LetGo : public Pretend::Game{
public:
    //  ATTACK: the fight during a charged attack, without its name boxes.  BACK there, and on the party screen, brings the question
    //  'Exit the Trainer Battle?' (ASK_FIGHT, ASK_PARTY).  LIST: the leagues, with a word of the title that was not read (16:36 that day: "YOUR
    //  LEAGUE", so a screen that is not known); BACK asks the same there (ASK_LIST).  LEAGUES: the same with the leagues that were read under it (NEXT:
    //  and the ones that come next).  HOME: the Battle screen, its BATTLE button opens LIST.
    enum Screen{ PARTY, FIGHT, ATTACK, MAP, ASK_FIGHT, ASK_PARTY, LIST, ASK_LIST, LEAGUES, LEAGUES_NEXT, HOME };
    struct Part{
        QString result;
        Screen after;
    };
    LetGo(const cv::Mat& fight, Screen first, std::vector<Part> script) : m_fight(fight), m_script(std::move(script)){
        m_league = "Great League";
        show(first);
    }
    int fights = 0;
    int backs = 0;                              //  BACK in the middle of the fight
    int taps = 0;                               //  taps of the menus in the middle of the fight
    int given_up = 0;                           //  YES to 'Exit the Trainer Battle?' in a fight
    int left = 0;                               //  BACK on the list with leagues that can be read
    QStringList teams;                          //  the parties that the fights were fought with
    QStringList certain;                        //  ... and which of the three were certain ("yyn")
    std::vector<std::pair<QString, QString>> parties{{"1498 1499 1497", "TOXTRICITY WEEZING NOCTOWL"}};      //  the CPs and the names on the party
                                                //  screen of each battle, as they are read there ("-": nothing); the last one stays
    QString cup;                                //  the name of a cup in front of the league
    std::pair<QString, QString> changed;        //  the CPs and the names from the moment that one of the party was tapped, to change it for another one
    bool stopped = false;                       //  the person pressed Stop during the fight

    cv::Mat picture() override{ return m_screen == FIGHT ? m_fight : cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(255, 255, 255)); }
    Nav::Lines lines() override{
        Nav::Lines out;
        if (asked()){
            for (const auto& [text, y] : {std::pair<const char*, int>("EXIT THE TRAINER BATTLE?", 950), std::pair<const char*, int>("YES", 1231),
                                          std::pair<const char*, int>("NO", NO_AT)}){
                Nav::Line line;
                line.text = text;
                line.x = 884;
                line.y = y;
                line.words.push_back(Nav::Word{line.text, 884, y});
                out.push_back(line);
            }
        }
        if (m_screen == LEAGUES || m_screen == LEAGUES_NEXT){
            return league_screen({line_at("YOUR LEAGUE", 890, 720)}, m_screen == LEAGUES_NEXT);
        }
        if (m_screen == HOME){
            return {line_at("BATTLE PARTY", 525, 150), line_at("LONGEST STREAK: 10", 874, 590), line_at("BATTLE", 728, 2166)};
        }
        if (m_screen == LIST){
            Nav::Line line;
            line.text = "YOUR LEAGUE";
            line.x = 884;
            line.y = 720;
            line.words.push_back(Nav::Word{line.text, 884, 720});
            out.push_back(line);
        }
        if (m_screen == PARTY){
            const std::pair<QString, QString>& party = parties.at(std::min((size_t)fights, parties.size() - 1));
            for (const auto& [text, y] : {std::pair<QString, int>(cup + "GREAT LEAGUE", 300), std::pair<QString, int>("MAX CP PER POKEMON: 1500", 380),
                                          std::pair<QString, int>("CHOOSE YOUR PARTY", 1100), std::pair<QString, int>(party.first, 1488),
                                          std::pair<QString, int>(party.second, 1815), std::pair<QString, int>("USE THIS PARTY", 1930)}){
                Nav::Line line;
                line.text = text;
                line.x = 553;
                line.y = y;
                int x = 553;
                for (const QString& word : line.text.split(' ')){
                    line.words.push_back(Nav::Word{word, x, y});
                    x += y > 1400 && y < 1900 ? 330 : 120;                  //  (the CPs and the names of the party: a tile further)
                }
                out.push_back(line);
            }
        }
        return out;
    }
    void touch(int, int y) override{
        taps += m_screen == FIGHT ? 1 : 0;
        if (m_screen == MAP && (size_t)fights < m_script.size()){       //  (the menus between the map and the party screen are not played here)
            show(PARTY);
            return;
        }
        if (m_screen == PARTY && y < 1900 && !changed.first.isEmpty()){
            parties = {changed};
        }
        if (m_screen == HOME && y > 2050){
            show(LIST);
            return;
        }
        if ((m_screen == LEAGUES || m_screen == LEAGUES_NEXT) && y > 1246 && y < 1650){     //  (the card of the cup)
            show(PARTY);
            return;
        }
        if (asked()){
            const bool yes = y < NO_AT - 60;
            given_up += yes && m_screen == ASK_FIGHT ? 1 : 0;
            show(yes ? MAP : m_screen == ASK_FIGHT ? FIGHT : m_screen == ASK_LIST ? LIST : PARTY);
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{
        backs += m_screen == FIGHT ? 1 : 0;
        left += m_screen == LEAGUES || m_screen == LEAGUES_NEXT ? 1 : 0;
        show(m_screen == ATTACK ? ASK_FIGHT : m_screen == PARTY ? ASK_PARTY : m_screen == LIST || m_screen == LEAGUES || m_screen == LEAGUES_NEXT ? ASK_LIST : MAP);
    }
    bool stop() override{ return stopped && fights > 0; }
    Loop::Result fight(const std::vector<Battle::Mon>& team, const std::vector<Point>&) override{
        QStringList mons;
        QString sure;
        for (const Battle::Mon& mon : team){
            mons << (mon.species.isEmpty() ? QString("? %1").arg(mon.cp) : mon.species);
            sure += mon.sure ? 'y' : 'n';
        }
        teams << mons.join("/");
        certain << sure;
        const Part& part = m_script.at(std::min((size_t)fights, m_script.size() - 1));
        fights++;
        t += 20;
        show(part.after);
        Loop::Result out;
        const bool over = part.result == "win" || part.result == "loss";
        out.result = over ? part.result : QString();
        out.why = over ? QString() : stopped ? QString("stopped") : !part.result.isEmpty() ? part.result : QString("back on the map");
        return out;
    }

private:
    static constexpr int NO_AT = 1400;
    bool asked() const{ return m_screen == ASK_FIGHT || m_screen == ASK_PARTY || m_screen == ASK_LIST; }
    void show(Screen screen){
        m_screen = screen;
        map = screen == MAP;
    }
    const cv::Mat m_fight;
    const std::vector<Part> m_script;
    Screen m_screen = MAP;
};

//  25 December 2026, 22:12 to 22:23: 'TASEDEMARIT' for Togedemaru, and four battles were fought with a Raichu, a Stunfisk and a Lapras in mind.  What is
//  read of each party, and the party that has to be fought with.
int check_party_names(QStringList& report){
    struct Case{
        const char* name;
        std::vector<std::pair<QString, QString>> read;      //  (the CPs and the names of the party screen, battle after battle)
        QStringList fought;
        QStringList certain;
        const char* told;                                   //  what the log has to say of it ("": nothing)
    };
    const QString cps = "1498 1468 1497";
    const QString whole = "TOXTRICITY TOGEDEMARU ORICORIO";
    const QString all = "toxtricity/togedemaru/oricorio_baile";
    const std::vector<Case> cases = {
        {"a name that is cut off, after it was read whole", {{cps, whole}, {cps, "TOXTRICITY TASEDEMARIT ORICORIO"}}, {all, all}, {"yyy", "yyy"},
            "read as 'TASEDEMARIT', CP 1468) is Togedemaru, as in the last party"},
        {"a name that says nothing, after it was read whole", {{cps, whole}, {cps, "TOXTRICITY NYY ORICORIO"}}, {all, all}, {"yyy", "yyy"}, "as in the last party"},
        {"a name that is cut off, in the first battle", {{cps, "TOXTRICITY TASEDEMARIT ORICORIO"}}, {all}, {"yny"}, "is taken for Togedemaru"},
        {"another name that is cut off", {{"1495 1498 1497", "KECLEON ZANSANSE ZERAORA"}}, {"kecleon/zangoose/zeraora"}, {"yny"}, "is taken for Zangoose"},
        {"a name that says nothing, in the first battle", {{cps, "TOXTRICITY NYY ORICORIO"}}, {"toxtricity/? 1468/oricorio_baile"}, {"yny"}, "is not known"},
        {"a name that says nothing, with another party before it", {{"1498 1469 1497", whole}, {cps, "TOXTRICITY NYY ORICORIO"}},
            {all, "toxtricity/? 1468/oricorio_baile"}, {"yyy", "yny"}, "is not known"},
        {"a name that is not read", {{cps, whole}, {cps, "TOXTRICITY - ORICORIO"}}, {all, all}, {"yyy", "yyy"}, "its name was not read, CP 1468) is Togedemaru"},
        {"a tile that is not read: the others keep their places", {{"1498 - 1497", "TOXTRICITY - ORICORIO"}}, {"toxtricity/? 0/oricorio_baile"}, {"yny"},
            "its CP was not read"},
        {"the first tile not read", {{"- 1468 1497", "- TOGEDEMARU ORICORIO"}}, {"? 0/togedemaru/oricorio_baile"}, {"nyy"}, "its CP was not read"},
        {"no party that is read", {{"- - -", "- - -"}}, {"raichu/stunfisk/lapras"}, {"nnn"}, "was not read - it is taken to be Raichu (CP 1484), Stunfisk"},
        {"no party that is read, after one that was", {{cps, whole}, {"- - -", "- - -"}}, {all, all}, {"yyy", "nnn"}, "was not read - it is taken to be Toxtricity (CP 1498)"},
        {"a name like one that cannot have this CP", {{"1498 1498 1497", "TOXTRICITY PANSAGF ORICORIO"}}, {"toxtricity/? 1498/oricorio_baile"}, {"yny"}, "is not known"},
        {"two with the same CP, and only the name of the second one is read", {{"1497 1497 1498", "- ORICORIO TOXTRICITY"}},
            {"? 1497/oricorio_baile/toxtricity"}, {"nyy"}, "its name was not read, CP 1497) is not known"},
        {"one word of a name of two", {{"1498 1495 1497", "TOXTRICITY TAPU ORICORIO"}}, {"toxtricity/tapu_koko/oricorio_baile"}, {"yny"}, "is taken for Tapu"},
        {"a whole name, and only another form of it can have this CP", {{"1498 4100 1497", "TOXTRICITY GIRATINA ORICORIO"}},
            {"toxtricity/giratina_altered/oricorio_baile"}, {"yyy"}, ""},
        {"one letter wrong, and with the lower part gone it is as much like another name", {{"1498 1208 1497", "TOXTRICITY NIDARINA ORICORIO"}},
            {"toxtricity/nidorina/oricorio_baile"}, {"yny"}, "is taken for Nidorina"},
        {"a party that is the team in mind, with a name that is cut off", {{"1484 1471 1489", "RAICHU STLINFICK LAPRAS"}}, {"raichu/stunfisk/lapras"}, {"yyy"},
            "is Stunfisk, as in the last party"},
    };
    int wrong = 0;
    const std::optional<std::vector<Battle::Mon>> team = Battle::team_from_party({{"Raichu", 1484}, {"Stunfisk", 1471}, {"Lapras", 1489}}, {});
    if (!team.has_value()){
        report << "FAILED: the party Raichu, Stunfisk, Lapras is not made from the data";
        return 1;
    }
    for (const Case& one : cases){
        LetGo game(cv::Mat(), LetGo::PARTY, {{"win", LetGo::PARTY}});
        game.parties = one.read;
        (void)battle_run(game, *team, (int)one.read.size());
        if (game.teams != one.fought || game.certain != one.certain || !game.told.join(" / ").contains(one.told)){
            wrong++;
            report << QString("FAILED: %1: fought with %2 (certain: %3), not with %4 (%5) - %6").arg(one.name, game.teams.join(", "), game.certain.join(", "),
                one.fought.join(", "), one.certain.join(", "), game.told.join(" / "));
        }
    }
    //  A cup, and one of the party is far under its limit: it is changed for another one, whose name is not read.  Nothing stays of the Snover.
    LetGo cup(cv::Mat(), LetGo::PARTY, {{"win", LetGo::PARTY}});
    cup.cup = "HOLIDAY CUP: ";
    cup.parties = {{"1498 507 1497", "TOXTRICITY SNOVER ORICORIO"}};
    cup.changed = {cps, "TOXTRICITY - ORICORIO"};
    (void)battle_run(cup, *team, 1);
    if (cup.teams != QStringList{"toxtricity/? 1468/oricorio_baile"} || cup.certain != QStringList{"yny"}){
        wrong++;
        report << QString("FAILED: one of the party was changed and its name was not read: fought with %1 (certain: %2) - %3")
            .arg(cup.teams.join(", "), cup.certain.join(", "), cup.told.join(" / "));
    }
    return wrong;
}

int check_let_go(const QString& fixtures, QStringList& report){
    const cv::Mat raw = cv::imread((fixtures + "/fight/fight_ready.jpg").toStdString());
    if (raw.empty()){
        report << "FAILED: the picture of a fight is not there: fight/fight_ready.jpg";
        return 1;
    }
    cv::Mat fight;
    cv::resize(raw, fight, cv::Size(REF_W, REF_H), 0, 0, cv::INTER_CUBIC);

    struct Case{
        const char* name;
        LetGo::Screen first;
        std::vector<LetGo::Part> script;
        int count;
        bool stopped;
        int fights;                             //  what has to come out
        int fought;
        int backs;
    };
    const LetGo::Screen PARTY = LetGo::PARTY, FIGHT = LetGo::FIGHT, ATTACK = LetGo::ATTACK, MAP = LetGo::MAP, LIST = LetGo::LIST,
        LEAGUES = LetGo::LEAGUES, LEAGUES_NEXT = LetGo::LEAGUES_NEXT, HOME = LetGo::HOME;
    const std::vector<Case> cases = {
        {"let go of three times", PARTY, {{"", FIGHT}, {"", FIGHT}, {"", FIGHT}, {"win", MAP}}, 1, false, 4, 1, 0},
        {"on the screen when the battles begin", FIGHT, {{"", FIGHT}, {"loss", MAP}}, 1, false, 2, 1, 0},
        {"still on after the second one without a result", PARTY, {{"", PARTY}, {"", FIGHT}, {"loss", MAP}}, 5, false, 3, 1, 0},
        {"let go of during an attack", PARTY, {{"", ATTACK}, {"win", MAP}}, 1, false, 2, 1, 0},
        {"let go of during an attack, with more battles to come", PARTY, {{"", ATTACK}, {"", ATTACK}, {"loss", MAP}}, 2, false, 3, 1, 0},
        {"without a result that ends on its party screen", PARTY, {{"", PARTY}}, 1, false, 1, 0, 0},     //  (YES to the question is right there)
        {"without a result before one that is won", PARTY, {{"", PARTY}, {"win", LIST}}, 2, false, 2, 1, 0},     //  (YES again: that fight is over)
        {"on the screen when the person presses Stop", PARTY, {{"", FIGHT}}, 5, true, 1, 0, 0},
        {"that is over, with the leagues not read before the next one", PARTY, {{"loss", LIST}, {"win", MAP}}, 2, false, 2, 2, 0},     //  (YES, and on)
        {"that is over, with a part of the title of the leagues", PARTY, {{"loss", LEAGUES}, {"win", MAP}}, 2, false, 2, 2, 0},     //  (25 December, 02:37)
        {"that is over, with the leagues that come next", PARTY, {{"loss", LEAGUES_NEXT}, {"win", MAP}}, 2, false, 2, 2, 0},
        {"after a part of the title of the leagues", LEAGUES, {{"win", MAP}}, 1, false, 1, 1, 0},
        {"without a result, then the menus and the leagues not read", PARTY, {{"", HOME}, {"win", MAP}}, 2, false, 2, 1, 0},     //  (25 December, 00:34)
        {"after the menus and the leagues not read", HOME, {{"win", MAP}}, 1, false, 1, 1, 0},
        {"that hangs", PARTY, {{Loop::TOO_LONG, FIGHT}}, 5, false, 1, 0, 1},        //  (eight minutes of it are enough)
        {"let go of often, in two battles", PARTY, {{"", FIGHT}, {"", FIGHT}, {"", FIGHT}, {"", FIGHT}, {"win", PARTY}, {"", FIGHT}, {"", FIGHT}, {"", FIGHT},
            {"", FIGHT}, {"win", MAP}}, 3, false, 10, 2, 0},
        {"that never ends", PARTY, {{"", FIGHT}}, 1, false, 7, 0, 1},       //  (six times again, and then the way back to the map after all)
    };
    int wrong = 0;
    const QString party = "toxtricity/weezing/noctowl";
    for (const Case& one : cases){
        LetGo game(fight, one.first, one.script);
        game.stopped = one.stopped;
        const Run run = battle_run(game, {}, one.count);
        if (game.fights != one.fights || run.fought != one.fought || game.backs != one.backs || game.taps != 0 || game.given_up != 0 || game.left != 0
            || game.told.contains("RESTARTED")){
            wrong++;
            report << QString("FAILED: a fight %1: the loop was started %2 times (not %3), %4 fought (not %5), BACK in the fight %6 times (not %7), "
                              "%8 taps of the menus in it, given up %10 times, BACK on the leagues %11 times - %9").arg(one.name).arg(game.fights).arg(one.fights)
                              .arg(run.fought).arg(one.fought).arg(game.backs).arg(one.backs).arg(game.taps).arg(game.told.join(" / ")).arg(game.given_up).arg(game.left);
        }
        if (one.first == PARTY && game.teams.count(party) != game.fights){          //  (the wrong team in mind chooses the wrong Pokémon and shields)
            wrong++;
            report << QString("FAILED: a fight %1 was not fought on with the party of its party screen: %2").arg(one.name, game.teams.join(", "));
        }
    }
    //  No party screen was seen before it: the team in mind may be another one, so what its buttons say must not be kept for those three (24 December 2026).
    LetGo unseen(fight, FIGHT, {{"loss", MAP}});
    (void)battle_run(unseen, Battle::team_from_party({{"Raichu", 1484}, {"Stunfisk", 1471}, {"Lapras", 1489}}, {}).value_or(std::vector<Battle::Mon>()), 1);
    if (unseen.certain != QStringList{"nnn"} || !unseen.told.join(" / ").contains("its party was not seen")){
        wrong++;
        report << QString("FAILED: a fight that is there before its party was seen is fought as if the team in mind were certain (%1): %2")
            .arg(unseen.certain.join(", "), unseen.told.join(" / "));
    }
    return wrong;
}


//  ---- a reward that does not fit in the full Pokémon storage (27 December 2026, 10:05 and 11:23)

//  The Battle screen with a grey BATTLE button and a reward to COLLECT, and the pop-up of the full storage after it.
class Reward : public Pretend::Game{
public:
    Reward(){ m_league = "Great League"; }
    int collects = 0;
    int closed = 0;
    int wrong = 0;                              //  taps on the pop-up that are not on its X (MANAGE POKÉMON, GO TO UPGRADES)
    cv::Mat picture() override{
        cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(255, 255, 255));
        if (!m_popup){
            cv::rectangle(img, cv::Rect(500, 2090, 768, 118), cv::Scalar(213, 220, 181), cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{
        if (m_popup){
            return {line_at("YOUR POKÉMON STORAGE IS FULL.", 560, 900), line_at("YOU CAN TRANSFER TO PROFESSOR WILLOW, OR UPGRADE", 420, 1000),
                    line_at("MANAGE POKÉMON", 700, 1300), line_at("GO TO UPGRADES", 700, 1450)};
        }
        return {line_at("BATTLE PARTY", 525, 150), line_at("LONGEST STREAK: 10", 874, 590), line_at("COLLECT", 836, 1922), line_at("BATTLE", 728, 2166)};
    }
    void touch(int x, int y) override{
        if (map){                               //  (the main menu is not played here)
            map = false;
        }else if (m_popup){
            const bool x_button = std::abs(x - 884) < 60 && std::abs(y - 2013) < 60;
            closed += x_button ? 1 : 0;
            wrong += x_button ? 0 : 1;
            m_popup = !x_button;
        }else if (y > 1700 && y < 1960){
            collects++;
            m_popup = true;
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{ map = !m_popup; }

private:
    bool m_popup = false;
};

int check_reward(QStringList& report){
    int wrong = 0;
    for (const bool look : {true, false}){      //  the look before the battle parties are made, and the battles themselves
        Reward game;
        bool full = false;
        if (look){
            const Info info = open_menu(game, true);
            full = info.storage_full && !info.ok && !info.leave && !info.done_today;
        }else{
            const Run run = battle_run(game, {}, 5);
            full = run.storage_full && run.fought == 0 && !run.done_today;
        }
        if (!full || game.collects != 1 || game.closed != 1 || game.wrong != 0 || !game.map || game.told.contains("RESTARTED")){
            wrong++;
            report << QString("FAILED: a reward that does not fit in the full storage (%1): %2, COLLECT %3 times, closed %4 times, other taps %5, %6 - %7")
                .arg(look ? "the look" : "the battles", full ? "said" : "not said").arg(game.collects).arg(game.closed).arg(game.wrong)
                .arg(game.map ? "on the map" : "not on the map", game.told.join(" / "));
        }
    }
    return wrong;
}

//  28 and 29 December 2026: the reward is a Pokémon to catch, at night.  Its camera button was taken for the countdown of a question, and the bot fought it.
class RewardCatch : public Reward{
public:
    int touched = 0;                            //  taps on the catch screen, and BACK: it runs away
    int fights = 0;                             //  ... and fights against it
    cv::Mat picture() override{
        if (collects == 0){
            return Reward::picture();
        }
        cv::Mat img(REF_H, REF_W, CV_8UC3, cv::Scalar(66, 50, 8));
        const cv::Scalar white(255, 255, 255);
        cv::rectangle(img, cv::Rect(812, 222, 144, 98), white, 7);                                  //  the camera ...
        cv::line(img, cv::Point(845, 212), cv::Point(925, 212), white, 12);
        cv::circle(img, cv::Point(884, 268), 27, white, 7);
        cv::rectangle(img, cv::Rect(552, 455, 316, 66), white, cv::FILLED);                         //  ... the name ...
        cv::circle(img, cv::Point(884, 1990), 180, cv::Scalar(20, 20, 200), cv::FILLED);             //  ... the ball ...
        for (const Throw::Point& at : {Throw::ENC_BERRY_BTN, Throw::ENC_BALL_BTN}){                 //  ... and the two buttons beside it
            cv::circle(img, cv::Point(at.x, at.y), 122, cv::Scalar(165, 168, 160), cv::FILLED);
        }
        return img;
    }
    Nav::Lines lines() override{ return collects == 0 ? Reward::lines() : Nav::Lines{line_at("SWABLU / CP 457", 884, 488), line_at("155", 1150, 2070)}; }
    Loop::Result fight(const std::vector<Battle::Mon>&, const std::vector<Loop::Point>&) override{
        fights++;
        t += 240;
        return {};
    }
    std::pair<QString, double> screen_class(const cv::Mat& img) override{
        return collects == 0 || map ? Reward::screen_class(img) : std::pair<QString, double>("encounterScreen", 0.9);
    }
    void touch(int x, int y) override{
        if (collects == 0){
            Reward::touch(x, y);
        }else{
            touched++;
        }
    }
    void go_back() override{
        if (collects == 0){
            Reward::go_back();
        }else{
            touched++;
        }
    }
};

int check_reward_catch(QStringList& report){
    RewardCatch game;
    cv::Mat small;
    game.collects = 1;
    cv::resize(game.picture(), small, cv::Size(Loop::VIEW_W, 879), 0, 0, cv::INTER_AREA);
    game.collects = 0;
    const bool like_real = Vision::countdown_ring(small) && !Vision::hud_visible(small);            //  (without that this check says nothing)
    const Run run = battle_run(game, {}, 5);
    if (like_real && run.catch_reward.value_or(false) && run.leave.value_or(false) && game.fights == 0 && game.collects == 1 && game.touched == 0 && !game.map
        && !Loop::fight_on_screen(game)){
        return 0;
    }
    report << QString("FAILED: a Pokémon to catch as a reward: %1, COLLECT %2 times, %3 taps on it, %4 fights - %5")
        .arg(!like_real ? "the picture is not like the real one" : run.catch_reward.value_or(false) ? "left to the bot" : "not seen").arg(game.collects)
        .arg(game.touched).arg(game.fights).arg(game.told.join(" / "));
    return 1;
}

//  The same screens on a phone, for the bot itself: what it remembers of such a reward, and what the person is told of the full storage.
class RewardPhone : public Phone::AgentHost{
public:
    explicit RewardPhone(Pretend::Game& game)
        : Phone::AgentHost("127.0.0.1", 1, "", options(), [&game](const QString& line){ game.told << line; })
        , m_game(game)
    {}
    double monotonic() override{ return m_game.monotonic(); }
    double wall() override{ return m_game.wall(); }
    void sleep(double seconds) override{ m_game.sleep(seconds); }
    cv::Mat screenshot() override{ return m_game.screenshot(); }
    bool on_map(const cv::Mat& img) override{ return m_game.on_map(img); }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) override{ return m_game.ocr_lines(img, y0, y1, scale); }
    QString button_label(const cv::Mat&, const Vision::Button&) override{ return QString(); }
    std::pair<QString, double> screen_class(const cv::Mat& img) override{ return m_game.screen_class(img); }
    void tap(int x, int y) override{ m_game.tap(x, y); }
    void swipe(int x1, int y1, int x2, int y2, int ms) override{ m_game.swipe(x1, y1, x2, y2, ms); }
    void back() override{ m_game.back(); }
    void restart_game() override{ m_game.restart_game(); }
    void save_picture(const QString&, const cv::Mat&) override{}
    bool stop() override{ return false; }
    void beat() override{}

private:
    static Phone::Options options(){
        Phone::Options out;
        out.video = false;
        out.league = "Great League";
        return out;
    }
    Pretend::Game& m_game;
};

//  28 December 2026: the teams on the phone hold a Pokémon that was misread.  The first daily run after the update makes them again from the last scan,
//  also when no battle parties are made (the battles look in them too), and the next look leaves them alone.
int check_teams_bot(QStringList& report){
    int wrong = 0;
    Reward game;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            wrong++;
            report << "FAILED: the teams of the phone: " + what + " - " + game.told.join(" / ");
        }
    };
    QTemporaryDir dir;
    RewardPhone phone(game);
    const QString file = Teams::teams_file(dir.path(), phone.package());
    const QJsonArray leagues{QJsonObject{{"title", "Master League"}, {"cap", 10000}, {"cup", "all"}}};
    const QJsonObject palkia{{"id", "palkia-4654-14-14-14"}, {"species", "palkia"}, {"name", "Palkia"}, {"cp", 4654}, {"hp", 124}, {"level", 50}, {"ivs", QJsonArray{14, 14, 14}},
        {"how", "name, HP does not fit"}};
    const QJsonObject before{{"leagues", leagues}, {"teams", QJsonObject()}, {"made", "2026-12-24 14:31"},
        {"ready", QJsonObject{{"Master League", QJsonObject{{"team", QJsonArray{QJsonObject{{"mon", palkia}}}}}}}}};
    Teams::write_object(Teams::collection_file(dir.path(), phone.package()), QJsonObject{{"leagues", leagues}, {"mons", QJsonArray{palkia}}});
    Teams::write_object(file, before);
    bool there = false;                             //  PvPoke can be reached
    Teams::PvPoke pvpoke([&](const QString& url){
        if (!there){
            throw std::runtime_error("no internet");
        }
        return url.endsWith("gamemaster/pokemon.json")
            ? QByteArray(R"([{"speciesId":"palkia","speciesName":"Palkia","baseStats":{"atk":280,"def":215,"hp":189},"types":["water","dragon"]}])") : QByteArray("[]");
    }, dir.path() + "/pvpoke", {});
    {
        Bot::PhoneBot bot(phone, Bot::Switches{{"battle_parties", false}}, {}, dir.path());
        bot.set_pvpoke(&pvpoke);
        check(!bot.parties_due(phone.package()) && Teams::read_object(file) == before, "they are made of nothing without PvPoke's species");
    }
    there = true;
    Bot::PhoneBot bot(phone, Bot::Switches{{"battle_parties", false}}, {}, dir.path());
    bot.set_pvpoke(&pvpoke);
    check(!bot.parties_due(phone.package()), "a party is due and none is asked for");
    const QJsonObject now = Teams::read_object(file);
    check(now.contains("ready") && now.value("made") != before.value("made") && !QString::fromUtf8(QJsonDocument(now.value("ready").toObject()).toJson()).contains("4654"),
          "the misread one stays in them");
    const qsizetype told = game.told.filter("Palkia CP 4654 in them was not read well").size();
    bot.parties_due(phone.package());
    check(told == 2 && game.told.filter("in them was not read well").size() == told, "they are made again at every look");    //  (one of each bot)
    return wrong;
}

int check_reward_bot(QStringList& report){
    int wrong = 0;
    Reward game;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            wrong++;
            report << "FAILED: a full storage: " + what + QString(" (COLLECT %1 times) - ").arg(game.collects) + game.told.join(" / ");
        }
    };
    const QString first = "com.nianticlabs.pokemongo";
    const QString menu = QString::fromUtf8("menu check: Pokémon storage FULL, bag ok");
    game.map = true;
    game.t = 100000;
    RewardPhone phone(game);
    Bot::PhoneBot bot(phone, Bot::Switches{{"daily_cycle", true}, {"battle", true}}, {});
    QStringList news;
    bot.set_storage_report([&](const QString& package, const Storage::News& one){
        news << (package == first ? "" : "second app: ") + QString(one.full ? "full" : "few") + (one.again ? ", again" : "");
    });
    const auto battles = [&]{ return bot.auto_battle(phone.package(), []{}, []{ return false; }, []{ return false; }); };

    check(!bot.battles_wait() && game.collects == 0, "with room in the storage nothing is looked at before the battle parties");
    bot.log(menu);                                  //  (what the look at the main menu says)
    bot.map_state().storage_full = true;
    check(bot.battles_wait() && game.collects == 1 && game.map, "the reward that does not fit is not seen before the battle parties");
    check(bot.battles_wait() && battles().fought == 0 && game.collects == 1 && game.told.last().contains("waits for room"), "the reward is tried again in the same run");
    bot.log(menu);
    check(news == QStringList{"full"}, "the person is told of a storage that is full from the start: " + news.join("; "));
    //  The other app is an account of its own, with a bag of its own: that one was not cleaned up yet.
    bot.map_state().bag_cleaned = bot.wall();
    check(!Map::may_clean_bag(bot, bot.map_state()), "the bag is cleaned up twice within 20 minutes with nothing that may go");
    phone.set_package(first + ".ares");
    bot.reset_for_game();
    check(Map::may_clean_bag(bot, bot.map_state()), "the bag of the other app waits for the clean-up of this one");
    bot.log(menu);
    bot.map_state().storage_full = true;
    check(bot.battles_wait() && game.collects == 2, "the other app is not looked at by itself");
    //  The first app once more that day: told in the log only, once.
    phone.set_package(first);
    bot.reset_for_game();
    bot.log(menu);
    bot.log(menu);
    bot.map_state().storage_full = true;
    check(news == QStringList({"full", "second app: full", "full, again"}), "the person is told: " + news.join("; "));
    check(bot.battles_wait() && game.collects == 2, "the reward is tried again after the other app was played");
    //  A catch: there was room, so the reward can be collected.
    bot.log(QString::fromUtf8("Pokémon CAUGHT ✔ after 1 ball(s)"));
    check(bot.battles_wait() && game.collects == 3, "after a catch the reward is not looked at again");
    return wrong;
}


//  ---- the shinies and the 100% Pokémon of the last day (1 January 2027)

//  The main menu, and the Pokémon storage with what its search finds.
class FindsGame : public Pretend::Game{
public:
    std::vector<std::pair<const char*, int>> shinies;
    std::vector<std::pair<const char*, int>> perfect;
    QStringList searches;
    bool opens = true;                          //  the storage opens
    cv::Mat picture() override{ return cv::Mat(REF_H, REF_W, CV_8UC3, cv::Scalar(255, 255, 255)); }
    Nav::Lines lines() override{
        if (m_menu){
            return {line_at("POKÉMON", 500, 1500), line_at("ITEMS", 1250, 1500)};
        }
        Nav::Lines out{line_at("POKÉMON", 600, 150), line_at("812/1000", 1100, 150), line_at("SEARCH", 800, 330)};
        int place = 0;
        const auto show = [&](const std::vector<std::pair<const char*, int>>& mons){
            for (const std::pair<const char*, int>& mon : mons){
                const int x = 320 + 560 * (place % 3);
                const int y = 560 + 480 * (place / 3);
                place++;
                out.push_back(line_at(("CP" + std::to_string(mon.second)).c_str(), x, y));
                out.push_back(line_at(mon.first, x, y + 240));
            }
        };
        if (m_search.contains("shiny")){
            show(shinies);
        }
        if (m_search.contains("4*")){
            show(perfect);
        }
        return out;
    }
    void touch(int x, int y) override{
        if (std::abs(x - Bag::MENU_BTN.x) < 60 && std::abs(y - Bag::MENU_BTN.y) < 60){
            m_menu = map;
            map = !map;
        }else if (!map && m_menu && x < 884 && opens){
            m_menu = false;
            m_search.clear();
        }
    }
    void drag(int, int, int, int) override{}
    void go_back() override{ map = true; }
    void search(const QString& text){
        m_search = text;
        searches << text;
    }

private:
    bool m_menu = false;
    QString m_search;
};

//  The bot with the keyboard of that phone.
class FindsBot : public Bot::PhoneBot{
public:
    FindsBot(FindsGame& game, Phone::AgentHost& phone) : Bot::PhoneBot(phone, Bot::Switches{}), m_game(game) {}
    QString shell(const QStringList& args) override{
        const QString line = args.join(' ');
        if (line.startsWith("shell input text '")){
            m_game.search(line.mid(18).chopped(1));
        }
        return QString();
    }

private:
    FindsGame& m_game;
};

int check_finds_bot(QStringList& report){
    int wrong = 0;
    FindsGame game;
    game.map = true;
    game.t = 100000;
    RewardPhone phone(game);
    FindsBot bot(game, phone);
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            wrong++;
            report << "FAILED: the shinies and the 100% Pokémon: " + what + " (searched " + game.searches.join("; ") + ") - " + game.told.join(" / ");
        }
    };
    const auto caught = [&]{ bot.count("caught"); };
    QStringList news;
    using Find = Bot::PhoneBot::Find;
    const QString both = "shiny,4*&age0";
    const QStringList all{both, "shiny&age0", "4*&age0"};
    //  The game is closed: what was searched, and what was told of it.
    const auto close = [&]{
        game.searches.clear();
        news.clear();
        game.map = true;
        bot.close_game_completely();
    };
    caught();
    close();
    check(game.searches.isEmpty(), "they are looked for when nobody is told of them");
    const auto tell = [&](Find find, const QString&, const std::vector<std::pair<QString, int>>& fresh, int found, const QString&){
        QStringList names;
        for (const std::pair<QString, int>& f : fresh){
            names << f.first + " " + QString::number(f.second);
        }
        news << QString(find == Find::SHINY ? "shiny: " : find == Find::PERFECT ? "100%: " : "XXL: ") + names.join(", ") + QString(" of %1").arg(found);
    };
    bot.set_find_report({Find::SHINY, Find::PERFECT}, tell);
    close();
    check(game.searches == QStringList{both} && news.isEmpty(), "without one in the storage: " + news.join("; "));
    close();
    check(game.searches.isEmpty(), "they are looked for again without a catch");
    game.perfect = {{"PIDGEY", 312}};
    caught();
    close();
    check(game.searches == all && news == QStringList{"100%: PIDGEY 312 of 1"}, "a 100% one is told: " + news.join("; "));
    caught();
    close();
    check(game.searches == QStringList{both} && news.isEmpty(), "it is told once: " + news.join("; "));
    game.perfect = {{"MACHOP", 1045}, {"PIDGEY", 312}};
    game.shinies = {{"MACHOP", 1045}, {"SWABLU", 457}};
    caught();
    close();
    check(news == QStringList({"shiny: MACHOP 1045, SWABLU 457 of 2", "100%: MACHOP 1045 of 2"}), "one that is both is told as both: " + news.join("; "));
    //  The storage does not open: looked at after the next catch.
    game.shinies.emplace_back("ABRA", 99);
    game.opens = false;
    caught();
    close();
    check(game.searches.isEmpty() && news.isEmpty(), "a storage that does not open");
    game.opens = true;
    caught();
    close();
    check(news == QStringList{"shiny: ABRA 99 of 3"}, "after a storage that did not open: " + news.join("; "));
    //  Only one kind is asked for: one look.  And all of them.
    game.perfect.emplace_back("EEVEE", 501);
    bot.set_find_report({Find::PERFECT}, tell);
    caught();
    close();
    check(game.searches == QStringList{"4*&age0"} && news == QStringList{"100%: EEVEE 501 of 3"}, "only the 100% ones: " + news.join("; "));
    check(Bot::PhoneBot::find_search({Find::SHINY, Find::PERFECT, Find::XXL, Find::XXS}) == "shiny,4*,xxl,xxs&age0", "the search for all of them");
    return wrong;
}

}


int run_flow_checks(const QString& golden, const QString& fixtures, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of the walk around a fight are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    if (cases.isEmpty()){
        report << "FAILED: the file of stories of the walk around a fight is empty or not right: " + golden;
        return 1;
    }

    int wrong = 0;
    //  The numbers of the walk (the stories only show one where it crosses its limit).
    {
        const QJsonObject numbers = root.value("constants").toObject();
        QStringList known;
        for (const auto& [name, values] : flow_constants()){
            known << name;
            const QJsonArray want = numbers.value(name).toArray();
            bool same = (size_t)want.size() == values.size();
            for (size_t i = 0; same && i < values.size(); i++){
                same = want[(qsizetype)i].toDouble() == values[i];
            }
            if (!same){
                wrong++;
                report << "FAILED: the number " + name + " of the walk is not the number of gamebot.py";
            }
        }
        for (const QString& name : numbers.keys()){
            if (!known.contains(name)){
                wrong++;
                report << "FAILED: the number " + name + " of gamebot.py is not in the walk";
            }
        }
    }

    wrong += check_party_names(report);
    wrong += check_leagues(report);
    wrong += check_let_go(fixtures, report);
    wrong += check_reward(report);
    wrong += check_reward_catch(report);
    wrong += check_reward_bot(report);
    wrong += check_finds_bot(report);
    wrong += check_teams_bot(report);

    const double start = root.value("start").toDouble();
    int events = 0;
    for (const QJsonValue& value : cases){
        const QJsonObject one = value.toObject();
        Replay host(one, start, fixtures, root.value("labels").toObject());
        const QJsonObject spec = host.spec();
        const QJsonObject args = spec.value("args").toObject();
        const QString call = spec.value("call").toString();
        try{
            try{
                if (call == "open_menu"){
                    const Info info = open_menu(host, args.value("restart").toBool(), args.value("stay").toBool(), args.value("leagues_only").toBool());
                    host.finish(info_object(info));
                }else if (call == "to_map"){
                    host.finish(to_map(host, args.value("leaving_setup").toBool()));
                }else if (call == "battle_run"){
                    const Run run = battle_run(host, std::vector<Battle::Mon>(), args.value("count").toInt());
                    host.finish(run_object(run));
                }else{
                    host.fail("a story of a kind that is not known: " + call);
                }
            }catch (const Interrupted&){
                host.finish_raised("interrupt", QString());
            }catch (const Abort&){
                throw;
            }catch (const std::exception& e){
                host.finish_raised("error", QString::fromUtf8(e.what()));
            }
            if (host.index != one.value("events").toArray().size()){
                host.fail("the port ended before the Python walk did");
            }
        }catch (const Abort&){
        }
        events += (int)host.index;
        if (host.failed){
            wrong++;
            report << "FAILED: " + one.value("id").toString() + ": " + host.message;
        }
    }
    report << QString("%1 stories of the walk played, %2 events, %3 of them went another way").arg(cases.size()).arg(events).arg(wrong);
    return wrong;
}


}
}
}
}
