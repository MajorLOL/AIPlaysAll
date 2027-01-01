/*  AIPlaysAll Pokemon GO Phone (what the fight loop of the Pokemon GO bot is connected to, in C++)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <thread>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoRepairs.h"
#include "AIPlaysAll_StuckWatch.h"
#include "AIPlaysAll_TestLog.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Phone{

using Loop::map_visible;
using Loop::REF_H;
using Loop::REF_W;
using Loop::VIEW_H;
using Loop::VIEW_W;

//  spin_stop.py: the live video for looking (in place of a screenshot of 1 to 5 s).
const int LIVE_FPS = 10;            //  the pictures a second of the stream (stream())
const double LIVE_WAIT = 0.3;       //  s: no newer picture in this time after asking = the screen did not change
const double LIVE_REST = 300;       //  s: after the video failed, screenshots for this long before it is tried again
const double LIVE_STALE = 10.0;     //  s: a last picture older than this is not trusted (a screenshot is taken)
const int LIVE_BAR_DARK = 24;        //  a black bar of the video: a line where at most 1 % of the pixels reach this ...
const double LIVE_BAR_MOST = 0.08;  //  ... at the top and the bottom (or left and right) alike, at most this share each


double now_seconds(){
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}


cv::Mat mat_of(const QImage& picture){
    if (picture.isNull()){
        return cv::Mat();
    }
    //  RGB32 (what the pictures of the phone are) is B, G, R, x in memory.
    const QImage rgb = picture.convertToFormat(QImage::Format_RGB32);
    cv::Mat shared(rgb.height(), rgb.width(), CV_8UC4, const_cast<uchar*>(rgb.constBits()), (size_t)rgb.bytesPerLine());
    cv::Mat bgr;
    cv::cvtColor(shared, bgr, cv::COLOR_BGRA2BGR);
    return bgr;
}

cv::Mat canvas_of(const cv::Mat& screen){
    if (screen.empty() || (screen.cols == REF_W && screen.rows == REF_H)){
        return screen;
    }
    cv::Mat out;
    cv::resize(screen, out, cv::Size(REF_W, REF_H), 0, 0,
               (long long)screen.cols * screen.rows >= (long long)REF_W * REF_H ? cv::INTER_AREA : cv::INTER_LINEAR);
    return out;
}


//  ---- the live video

AgentStream::AgentStream(const QString& host, int port, const QString& token, int fps, std::function<bool()> stop)
    : m_video(host, port, token, fps, VIEW_W, true, true)      //  (H.264 from agent 0.6.0: as many pictures as the screen changes)
    , m_stop(std::move(stop))
    , m_started(now_seconds())
{
    m_video.start();
}

AgentStream::~AgentStream(){
    close();
}

bool AgentStream::healthy(){
    if (m_closed){
        return false;
    }
    double when = 0;
    if (m_video.newest(&when) == 0){
        return m_video.error().isEmpty();       //  (starting up: wait_new() has a time-out of its own)
    }
    return now_seconds() - when < 2.5;
}

bool AgentStream::starting(){
    if (m_closed){
        return false;
    }
    double when = 0;
    if (m_video.newest(&when) == 0){
        return now_seconds() - m_started < 4.0;
    }
    //  (the agent starts screenrecord again every three minutes: its pictures are back in a second or two)
    return now_seconds() - when < 4.0;
}

bool AgentStream::wait_new(long long seq, double timeout, double not_before, long long& seq_out, double& t, cv::Mat& small){
    const double end = now_seconds() + timeout;
    quint64 after = seq < 0 ? 0 : (quint64)seq;
    for (;;){
        const double left = end - now_seconds();
        if (m_closed || left <= 0 || (m_stop && m_stop())){
            return false;
        }
        QImage picture;
        quint64 serial = 0;
        double when = 0;
        if (!m_video.wait_newer(picture, after, (int)std::min(200.0, left * 1000.0) + 1, &serial, &when)){
            continue;
        }
        after = serial;
        if (when < not_before){
            continue;                           //  (taken before the moment that is asked for: a newer one is waited for)
        }
        cv::Mat bgr = mat_of(picture);
        if (bgr.empty()){
            continue;
        }
        if (m_fits && !m_fits(bgr)){
            return false;                       //  (the look becomes a screenshot, which says the new size of the screen)
        }
        if (bgr.cols != VIEW_W || bgr.rows != VIEW_H){
            cv::resize(bgr, bgr, cv::Size(VIEW_W, VIEW_H), 0, 0, cv::INTER_AREA);
        }
        m_frames++;
        m_last = when;
        seq_out = (long long)serial;
        t = when;
        small = bgr;
        return true;
    }
}

bool AgentStream::wait_change(long long seq, double timeout, double not_before, long long& seq_out, double& t){
    const double end = now_seconds() + timeout;
    quint64 after = seq < 0 ? 0 : (quint64)seq;
    for (;;){
        const double left = end - now_seconds();
        if (m_closed || left <= 0 || (m_stop && m_stop())){
            return false;
        }
        quint64 serial = 0;
        double when = 0;
        if (!m_video.wait_newer(after, (int)std::min(200.0, left * 1000.0) + 1, &serial, &when)){
            continue;
        }
        after = serial;
        if (when < not_before){
            continue;
        }
        m_frames++;
        m_last = when;
        seq_out = (long long)serial;
        t = when;
        return true;
    }
}

bool AgentStream::wait_picture(long long seq, double timeout, long long& seq_out, double& t, cv::Mat& bgr){
    const double end = now_seconds() + timeout;
    const quint64 after = seq < 0 ? 0 : (quint64)seq;
    for (;;){
        const double left = end - now_seconds();
        if (m_closed || left <= 0 || (m_stop && m_stop())){
            return false;
        }
        QImage picture;
        quint64 serial = 0;
        double when = 0;
        if (!m_video.wait_newer(picture, after, (int)std::min(200.0, left * 1000.0) + 1, &serial, &when)){
            continue;
        }
        bgr = mat_of(picture);
        if (bgr.empty()){
            return false;
        }
        m_frames++;
        m_last = when;
        seq_out = (long long)serial;
        t = when;
        return true;
    }
}

bool AgentStream::latest_picture(long long& seq_out, double& t, cv::Mat& bgr){
    if (m_closed){
        return false;
    }
    QImage picture;
    quint64 serial = 0;
    double when = 0;
    if (!m_video.latest(picture, &serial, &when)){
        return false;
    }
    bgr = mat_of(picture);
    if (bgr.empty()){
        return false;
    }
    seq_out = (long long)serial;
    t = when;
    return true;
}

QString AgentStream::describe(){
    QString text = QString("%1 pictures of the live video of the agent, as %2").arg((qulonglong)m_video.newest()).arg(m_video.source());
    const QString error = m_video.error();
    if (!error.isEmpty()){
        text += ", " + error;
    }
    return text;
}

void AgentStream::close(){
    if (m_closed.exchange(true)){
        return;
    }
    m_video.stop();
}


//  ---- the touches

AgentFingers::AgentFingers(const MobileAgent& agent, int width, int height, std::function<void(const QString&)> log)
    : m_agent(agent)
    , m_width(width)
    , m_height(height)
    , m_log(std::move(log))
{}

Point AgentFingers::to_real(int x, int y) const{
    const int width = m_width;
    const int height = m_height;
    if (width <= 0 || height <= 0){
        return Point{x, y};
    }
    //  int(round(x * w / REF_W)): the numbers are whole until the division; round() of Python goes to the even one at a half.
    return Point{
        (int)std::nearbyint((double)((long long)x * width) / (double)REF_W),
        (int)std::nearbyint((double)((long long)y * height) / (double)REF_H),
    };
}

void AgentFingers::set_screen(int width, int height){
    m_width = width;
    m_height = height;
}

void AgentFingers::failed(const QString& what, const QString& why){
    if (m_log){
        m_log("battle: " + what + " did not reach the phone: " + why);
    }
}

bool AgentFingers::left_out() const{
    if (!m_allowed || m_allowed()){
        return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));     //  (who taps on and on counts on a touch that takes a while)
    return true;
}

void AgentFingers::touch(const QString& kind, int x, int y, int ms){
    if (left_out()){
        return;
    }
    const Point p = to_real(x, y);
    QString error;
    if (!m_agent.touch(kind, p.x, p.y, ms, &error)){
        failed("a " + kind + " at (" + QString::number(p.x) + ", " + QString::number(p.y) + ")", error);
    }
}

void AgentFingers::tap(int x, int y, int ms){
    touch("press", x, y, std::max(ms, 1));
}

void AgentFingers::quick(int x, int y){
    touch("tap", x, y, 1);
}

void AgentFingers::motion(int x, int y){
    touch("motion", x, y, 80);
}

void AgentFingers::swipes(const std::vector<Stroke>& strokes){
    if (left_out()){
        return;
    }
    std::vector<MobileStroke> list;
    for (const Stroke& s : strokes){
        const Point a = to_real(s.x1, s.y1);
        const Point b = to_real(s.x2, s.y2);
        list.push_back(MobileStroke{a.x, a.y, b.x, b.y, std::max(s.ms, 1)});
    }
    //  (the agent takes up to 50 swipes in one command)
    for (size_t at = 0; at < list.size(); at += 50){
        const std::vector<MobileStroke> part(list.begin() + (std::ptrdiff_t)at, list.begin() + (std::ptrdiff_t)std::min(list.size(), at + 50));
        QString error;
        if (!m_agent.swipes(part, &error)){
            failed(QString("%1 swipes").arg(part.size()), error);
            return;
        }
    }
}


//  ---- the files of what the bot learns

namespace{

QJsonObject read_object(const QString& file, bool& ok){
    ok = false;
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly)){
        return QJsonObject();
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(in.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()){
        return QJsonObject();
    }
    ok = true;
    return doc.object();
}

bool write_object(const QString& file, const QJsonObject& object){
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly)){
        return false;
    }
    out.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return out.commit();
}

QJsonArray lines_to_json(const std::vector<Minigame::Line>& lines){
    QJsonArray array;
    for (const Minigame::Line& l : lines){
        array.append(QJsonArray{l.x1, l.y1, l.x2, l.y2});
    }
    return array;
}

std::vector<Minigame::Line> lines_of(const QJsonValue& value){
    std::vector<Minigame::Line> lines;
    for (const QJsonValue& v : value.toArray()){
        const QJsonArray a = v.toArray();
        if (a.size() == 4){
            lines.push_back(Minigame::Line{a.at(0).toDouble(), a.at(1).toDouble(), a.at(2).toDouble(), a.at(3).toDouble()});
        }
    }
    return lines;
}

}

Fight::Known read_seen(const QString& file){
    bool ok = false;
    const QJsonObject all = read_object(file, ok);
    Fight::Known known;
    if (!ok){
        return known;
    }
    //  (as load_seen(): {species: {charged attack: number of battles}}; a file that is not that is no file)
    for (auto it = all.begin(); it != all.end(); ++it){
        if (!it.value().isObject()){
            continue;
        }
        Fight::Counts counts;
        const QJsonObject moves = it.value().toObject();
        for (auto m = moves.begin(); m != moves.end(); ++m){
            if (!m.value().isDouble()){
                return Fight::Known();
            }
            counts.push_back({m.key(), (int)m.value().toDouble()});
        }
        known.push_back({it.key(), counts});
    }
    return known;
}

bool write_seen(const QString& file, const Fight::Known& known){
    QJsonObject all;
    for (const auto& species : known){
        QJsonObject moves;
        for (const auto& move : species.second){
            moves[move.first] = move.second;
        }
        all[species.first] = moves;
    }
    return write_object(file, all);
}

std::map<QString, Minigame::Learned> read_minigames(const QString& file){
    bool ok = false;
    const QJsonObject all = read_object(file, ok);
    std::map<QString, Minigame::Learned> learned;
    for (auto it = all.begin(); it != all.end(); ++it){
        if (!it.value().isObject()){
            continue;
        }
        Minigame::Learned one;
        one.rows = lines_of(it.value().toObject().value("rows"));
        one.gates = lines_of(it.value().toObject().value("gates"));
        learned[it.key()] = one;
    }
    return learned;
}

bool write_minigames(const QString& file, const std::map<QString, Minigame::Learned>& learned){
    QJsonObject all;
    for (const auto& one : learned){
        QJsonObject object;
        object["gates"] = lines_to_json(one.second.gates);
        object["rows"] = lines_to_json(one.second.rows);
        all[one.first] = object;
    }
    return write_object(file, all);
}


//  ---- the host

AgentHost::AgentHost(const QString& address, int port, const QString& token, const Options& options,
                     std::function<void(const QString&)> log, std::function<bool()> stop)
    : m_address(address)
    , m_port(port)
    , m_token(token)
    , m_options(options)
    , m_log(std::move(log))
    , m_stop(std::move(stop))
    , m_agent(address, port, token, 20000)
    , m_reader(options.tesseract)
    , m_aim(options.aim)
{
    m_agent.watch(m_contact);                           //  (before the fingers: they have a copy of it)
    MobileInfo info;
    QString error;
    if (m_agent.info(info, &error)){
        m_width = info.width;
        m_height = info.height;
        m_reads_heat = info.features.contains("heat");
        m_reads_power = info.features.contains("power");
        m_reads_display = info.features.contains("display");
    }else{
        this->log("battle: the phone did not say how big its screen is (" + error + "): the touches are made as if it were the canvas");
    }
    m_fingers = std::make_unique<AgentFingers>(m_agent, m_width, m_height, m_log);
    m_fingers->set_allowed([this]{ return !m_front_busy || std::this_thread::get_id() == m_front_thread; });
}

AgentHost::~AgentHost(){
    if (m_stream){
        m_stream->close();
    }
}

namespace{
//  Adds the time from its making to its end to a counter of AgentHost::take_timing().
class SpentClock{
public:
    explicit SpentClock(AgentHost::Spent& spent)
        : m_spent(spent)
        , m_start(std::chrono::steady_clock::now())
    {}
    SpentClock(const SpentClock&) = delete;
    SpentClock& operator=(const SpentClock&) = delete;
    ~SpentClock(){
        m_spent.us += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - m_start).count();
        m_spent.count++;
    }
private:
    AgentHost::Spent& m_spent;
    std::chrono::steady_clock::time_point m_start;
};
}

QString AgentHost::take_timing(){
    QStringList parts;
    auto take = [&](Spent& spent, const char* name){
        const long long us = spent.us.exchange(0);
        const int count = spent.count.exchange(0);
        if (count > 0){
            parts << QString("%1 %2x %3 s").arg(name).arg(count).arg(us / 1e6, 0, 'f', 1);
        }
    };
    take(m_spent_screen, "screenshots");
    take(m_spent_text, "text");
    take(m_spent_models, "models");
    take(m_spent_touch, "touches");
    take(m_spent_wait, "waits");
    take(m_spent_live, "live pictures");
    const long long saved = m_saved_us.exchange(0);
    if (saved >= 100000){
        parts << QString("%1 s not waited thanks to the live video").arg(saved / 1e6, 0, 'f', 1);
    }
    return parts.join(", ");
}

double AgentHost::monotonic(){
    return now_seconds();
}

//  A stopped program ends at the next wait: the steps of the bot (like gamebot.py, which the service ends with a
//  signal) do not ask whether they should stop, so without this a step went on for half a minute after Stop.
void AgentHost::sleep(double seconds){
    SpentClock clock(m_spent_wait);
    const double end = now_seconds() + seconds;
    for (;;){
        if (stop()){
            throw Flow::Interrupted();
        }
        const double left = end - now_seconds();
        if (left <= 0){
            return;
        }
        std::this_thread::sleep_for(std::chrono::duration<double>(std::min(left, 0.05)));
    }
}

void AgentHost::settle(double seconds){
    const double start = now_seconds();
    const double touch = m_last_touch;
    //  Only a wait that follows a touch, long enough to be worth it, with the live video on.
    if (!m_options.video || seconds < 0.8 || touch <= 0 || start - touch > 2.0){
        sleep(seconds);
        return;
    }
    //  Only a video that is already open (stream() would open one: a connection that the bot may not want).
    if (!m_stream || m_stream->closed() || m_stream->age() < 4.0){
        sleep(seconds);
        return;
    }
    SpentClock clock(m_spent_wait);
    const double end = start + seconds;
    long long seq = -1;
    bool changed = false;
    double last_picture = start;
    for (;;){
        if (stop()){
            throw Flow::Interrupted();
        }
        const double now = now_seconds();
        if (now >= end){
            return;
        }
        //  The agent sends a new picture only when the screen changed: a picture after the touch is a change, and no new
        //  picture for a moment is a screen that stands still.  (Only that it came: a third of a run is waits like this, and
        //  every picture of them was made, 20 a second, for nobody to look at.)
        long long next = 0;
        double when = 0;
        if (m_stream->wait_change(seq, std::min(0.1, end - now), touch, next, when)){
            seq = next;
            changed = true;
            last_picture = now_seconds();
            continue;
        }
        const double after = now_seconds();
        if (changed && after - last_picture >= 0.45 && after - start >= 0.6){
            m_saved_us += (long long)((end - after) * 1e6);
            return;
        }
    }
}

void AgentHost::log(const QString& text){
    if (m_log){
        m_log(text);
    }
    if (m_on_line){
        m_on_line(text);
    }
}

void AgentHost::set_front_watch(std::function<void(bool)> watch, bool game_up, double every, double sometimes){
    m_front_thread = std::this_thread::get_id();
    m_front_every = every;
    m_front_sometimes = sometimes;
    m_front_at = 0;
    m_front_seen = 0;
    m_game_up = game_up;
    m_front_watch = std::move(watch);
}

void AgentHost::ask_front(bool unknown){
    //  (the pictures of a throw are made by threads of their own; and what the watch does itself takes screenshots too)
    if (std::this_thread::get_id() != m_front_thread || !m_front_watch || m_front_busy || !m_game_up){
        return;
    }
    //  (A map does not put off the question about the unknown screen after it: that is where another app shows up first.)
    const double last = unknown ? m_front_at : std::max(m_front_at, m_front_seen);
    if (last > 0 && now_seconds() - last < (unknown ? m_front_every : m_front_sometimes)){
        return;
    }
    struct Busy{
        AgentHost& host;
        explicit Busy(AgentHost& owner) : host(owner){ host.m_front_busy = true; }
        Busy(const Busy&) = delete;
        Busy& operator=(const Busy&) = delete;
        ~Busy(){ host.m_front_busy = false; host.m_front_at = now_seconds(); }
    } busy(*this);
    m_front_watch(unknown);
}

cv::Mat AgentHost::screenshot(){
    ask_front(false);
    //  A screenshot that fails once is mostly a hiccup of the phone or the agent (debug report 10 Dec 2026: 36 of about 400
    //  in a night, "could not be read" and "did not answer in time", each one ending a whole step such as the bag
    //  clean-up). So it is asked again: 3 times in all, a time-out (15 s each) only twice.
    QImage picture;
    for (int attempt = 1;; attempt++){
        QString error;
        bool done;
        {
            SpentClock clock(m_spent_screen);
            done = m_agent.screen(picture, &error);
        }
        if (done){
            if (attempt > 1){
                log(QString("screenshot worked at try %1").arg(attempt));
            }
            if (m_gone_told.exchange(false)){
                log("the phone answers again: the run goes on");
            }
            break;
        }
        const int tries = error.contains("in time") ? 2 : 3;
        if (attempt >= tries || stop()){
            const double give_up = m_give_up_after;
            if (give_up > 0 && m_contact->gone_for().has_value() && !m_gone_told.exchange(true)){
                log(QString("the phone does not answer (%1): is its USB cable in, and is it on? The run waits for it, and ends when it stays away for %2 min")
                    .arg(m_contact->why()).arg(give_up / 60, 0, 'f', 0));
            }
            throw std::runtime_error("the screenshot of the phone failed: " + error.toStdString()
                + (attempt > 1 ? " (" + std::to_string(attempt) + " tries)" : std::string()));
        }
        log(QString("screenshot try %1 failed (%2) - trying again").arg(attempt).arg(error));
        sleep(attempt == 1 ? 0.5 : 1.5);
    }
    SpentClock clock(m_spent_screen);
    const cv::Mat screen = mat_of(picture);
    if (screen.cols != m_width || screen.rows != m_height){
        //  (as spin_stop._normalize: the real size is what the screenshot has)
        m_width = screen.cols;
        m_height = screen.rows;
        m_sizes++;
        m_fingers->set_screen(m_width, m_height);
        if (!m_watch_size){
            log(QString("screen size is %1x%2").arg(m_width.load()).arg(m_height.load()));
        }
    }
    m_size_changed = false;                             //  (after the new size is known: another thread may look at the live video)
    const cv::Mat canvas = canvas_of(screen);
    keep_seen(canvas);
    return canvas;
}

Stream* AgentHost::stream(){
    if (!m_options.video){
        return nullptr;
    }
    if (!m_stream || m_stream->closed()){
        m_stream = std::make_unique<AgentStream>(m_address, m_port, m_token, LIVE_FPS, [this]{ return stop(); });
        m_stream->set_fits([this](const cv::Mat& frame){ return fits_screen(frame); });
    }
    return m_stream.get();
}

AgentStream* AgentHost::live_stream(){
    if (!m_options.video || now_seconds() < m_live_off_until || m_width <= 0 || m_height <= 0){
        return nullptr;
    }
    if (m_stream && !m_stream->closed() && !m_stream->healthy() && !m_stream->starting() && !m_stream->follows_screen()){
        const QString why = m_stream->describe();
        m_stream->close();
        m_live_off_until = now_seconds() + LIVE_REST;
        log(QString("live video for looking stopped (%1) - screenshots for %2 min").arg(why).arg((int)(LIVE_REST / 60)));
        return nullptr;
    }
    const bool fresh = !m_stream || m_stream->closed();
    Stream* opened = stream();
    if (opened == nullptr){
        return nullptr;
    }
    if (fresh || !m_live_told){
        m_live_told = true;
        m_live_seq = -1;
        log(QString("live video for looking started (%1 pictures a second)").arg(LIVE_FPS));
    }
    return m_stream.get();
}

namespace{
//  A picture of the video (smaller than the screen) brought to the size of the screen, then onto the canvas as a screenshot is.
//  spin_stop.without_bars(): how many lines from one side are black (at most 1 % of their pixels reach LIVE_BAR_DARK), 0 when that reaches `most`.
int bar_lines(const cv::Mat& lit, bool rows, bool from_end, int most){
    const int count = rows ? lit.rows : lit.cols;
    const int length = rows ? lit.cols : lit.rows;
    int n = 0;
    while (n < most && n < count){
        const int i = from_end ? count - 1 - n : n;
        const int on = cv::countNonZero(rows ? lit.row(i) : lit.col(i));
        if ((double)on / length > 0.01){
            break;
        }
        n++;
    }
    return n < most ? n : 0;                            //  (a black screen has no bars)
}

//  The picture of the video without the black bars that the encoder of some phones adds (Galaxy Z Fold3: ~11 lines at the top and the bottom of
//  704x904): stretched to the screen they moved and squeezed everything (the ring, the ball).  Only bars on both sides of about the same size go.
cv::Mat without_bars(const cv::Mat& frame){
    cv::Mat most_channel;
    cv::Mat channels[3];
    cv::split(frame, channels);
    cv::max(channels[0], channels[1], most_channel);
    cv::max(most_channel, channels[2], most_channel);
    const cv::Mat lit = most_channel >= LIVE_BAR_DARK;
    const int h = frame.rows;
    const int w = frame.cols;
    int top = bar_lines(lit, true, false, (int)(LIVE_BAR_MOST * h));
    int bottom = bar_lines(lit, true, true, (int)(LIVE_BAR_MOST * h));
    int left = bar_lines(lit, false, false, (int)(LIVE_BAR_MOST * w));
    int right = bar_lines(lit, false, true, (int)(LIVE_BAR_MOST * w));
    if (!(top > 0 && bottom > 0 && std::abs(top - bottom) <= 2)){
        top = bottom = 0;
    }
    if (!(left > 0 && right > 0 && std::abs(left - right) <= 2)){
        left = right = 0;
    }
    if (top == 0 && left == 0){
        return frame;
    }
    return frame(cv::Range(top, h - bottom), cv::Range(left, w - right));
}

cv::Mat live_on_canvas(const cv::Mat& frame, int width, int height){
    cv::Mat screen;
    cv::resize(frame.channels() == 3 ? without_bars(frame) : frame, screen, cv::Size(width, height), 0, 0, cv::INTER_LINEAR);
    return canvas_of(screen);
}
}

bool same_shape(int width_a, int height_a, int width_b, int height_b){
    if (width_a <= 0 || height_a <= 0 || width_b <= 0 || height_b <= 0){
        return false;
    }
    const double a = (double)width_a / height_a;
    const double b = (double)width_b / height_b;
    return std::max(a, b) / std::min(a, b) <= 1.06;
}

//  The live video follows a phone that is folded or unfolded, but the size of the screen, by which the touches are made, came from the last
//  screenshot: a picture of the other screen was stretched to the old size, and every tap landed beside its button until some step took a
//  screenshot. A picture of another shape is not used, and none after it, until a screenshot came through: that says the new size. A video that
//  has another shape all the same (the screenshot said the same size again) is used as it was before.
bool AgentHost::fits_screen(const cv::Mat& frame){
    if (m_size_changed){
        return false;
    }
    const cv::Size video(frame.cols, frame.rows);
    const cv::Size screen(m_width, m_height);
    if (screen.width <= 0 || screen.height <= 0){
        return true;                                    //  (no screenshot yet, and an agent that did not say the size)
    }
    std::lock_guard<std::mutex> lock(m_odd_lock);
    const cv::Mat inside = same_shape(video.width, video.height, screen.width, screen.height) || frame.channels() != 3 ? frame : without_bars(frame);
    if (same_shape(inside.cols, inside.rows, screen.width, screen.height)){
        m_odd_video = cv::Size();
        return true;
    }
    if (video == m_odd_video && m_sizes == m_odd_sizes){
        return true;
    }
    m_odd_video = video;
    m_odd_sizes = m_sizes;
    m_size_changed = true;                              //  (the next screenshot takes it away)
    log(QString("the live video is %1x%2, another shape than the screen of %3x%4 (folded or unfolded?): looking at the real screen")
        .arg(video.width).arg(video.height).arg(screen.width).arg(screen.height));
    return false;
}

std::optional<std::pair<cv::Mat, double>> AgentHost::live_picture(){
    if (m_size_changed){
        return std::nullopt;
    }
    AgentStream* st = live_stream();
    if (st == nullptr){
        return std::nullopt;
    }
    SpentClock clock(m_spent_live);
    long long seq = -1;
    double when = 0;
    cv::Mat frame;
    bool got = st->wait_picture(m_live_seq, LIVE_WAIT, seq, when, frame);     //  a picture that comes after the question ...
    if (!got){
        if (!st->follows_screen() && (st->starting() || st->frames() == 0)){
            got = st->wait_picture(m_live_seq, 2.5, seq, when, frame);     //  (the video (re)started: the first picture is on its way)
        }else{
            got = st->latest_picture(seq, when, frame);                     //  ... or none came: the screen stood still, the last is now
            if (got && now_seconds() - when > LIVE_STALE){
                got = false;
            }
        }
    }
    if (!got){
        return std::nullopt;
    }
    m_live_seq = seq;
    if (!fits_screen(frame)){
        return std::nullopt;
    }
    const cv::Mat canvas = live_on_canvas(frame, m_width, m_height);
    keep_seen(canvas);
    return std::make_pair(canvas, when);
}

std::vector<std::pair<double, cv::Mat>> AgentHost::live_frames(double seconds, double every){
    std::vector<std::pair<double, cv::Mat>> out;
    AgentStream* st = live_stream();
    if (st == nullptr){
        return out;
    }
    SpentClock clock(m_spent_live);
    long long seq = m_live_seq;
    const double end = now_seconds() + seconds;
    double last = 0;
    while (now_seconds() < end){
        long long next = -1;
        double when = 0;
        cv::Mat frame;
        if (!st->wait_picture(seq, std::max(end - now_seconds(), 0.01), next, when, frame)){
            break;
        }
        seq = next;
        if (!fits_screen(frame)){
            break;
        }
        if (when - last >= every){
            out.emplace_back(when, live_on_canvas(frame, m_width, m_height));
            last = when;
        }
    }
    m_live_seq = seq;
    return out;
}

std::unique_ptr<Tapper> AgentHost::make_tapper(Point fast, int ms){
    return std::make_unique<ThreadedTapper>(*m_fingers, fast, ms);
}

bool AgentHost::on_map(const cv::Mat& canvas){
    if (m_options.repairs){
        Recognition::Look look(canvas, {});             //  (a repair of a screen goes by its colours alone)
        if (const std::optional<QString> is = m_options.repairs->repairs().screen(look)){
            return *is == "mapScreen";
        }
    }
    return map_visible(canvas);
}

Nav::Lines AgentHost::ocr_lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale){
    SpentClock clock(m_spent_text);
    Nav::Lines lines = m_reader.lines(img, y0, y1, scale);
    if (m_options.repairs && m_as_it_says == 0){
        (void)Repair::say(m_options.repairs->repairs(), lines, img.cols, img.rows);
    }
    return lines;
}

QString AgentHost::ocr_line(const cv::Mat& img, int lines){
    SpentClock clock(m_spent_text);
    const QString line = m_reader.line(img, lines);
    return m_options.repairs && m_as_it_says == 0 ? Repair::say(m_options.repairs->repairs(), line) : line;
}

QString AgentHost::tess_line(const cv::Mat& img, const QString& chars){
    SpentClock clock(m_spent_text);
    return m_reader.chars_line(img, chars);
}

QString AgentHost::digits_line(const cv::Mat& img){
    SpentClock clock(m_spent_text);
    return m_reader.number(img);
}

Fight::Known AgentHost::load_seen(){
    return read_seen(m_options.folder + "/battle_seen.json");
}

void AgentHost::save_seen(const Fight::Known& known){
    write_seen(m_options.folder + "/battle_seen.json", known);
}

//  battle_mine.json: {"species|cp": [move ids, left to right]} - the buttons of our Pokémon as earlier fights read them.  An entry with an attack that
//  the species cannot have is that of another Pokémon and is left out (27 December 2026: a Raichu with Ice Beam, a Stunfisk with Power-Up Punch and a
//  Lapras with Hurricane, from fights with three others): its buttons are read again.
std::map<QString, QStringList> AgentHost::load_mine(){
    bool ok = false;
    const QJsonObject all = read_object(m_options.folder + "/battle_mine.json", ok);
    std::map<QString, QStringList> mine;
    for (auto it = all.begin(); it != all.end() && ok; ++it){
        const QString species = it.key().section('|', 0, 0);
        QStringList ids;
        bool possible = !species.isEmpty();
        for (const QJsonValue& v : it.value().toArray()){
            if (v.isString() && !v.toString().isEmpty()){
                ids << v.toString();
                possible = possible && Battle::can_have(species, v.toString());
            }
        }
        if (possible && !ids.isEmpty() && ids.size() <= 2){
            mine[it.key()] = ids;
        }
    }
    return mine;
}

void AgentHost::save_mine(const std::map<QString, QStringList>& mine){
    if (m_options.folder.isEmpty()){
        return;
    }
    bool ok = false;
    QJsonObject all = read_object(m_options.folder + "/battle_mine.json", ok);
    for (const auto& item : mine){
        all[item.first] = QJsonArray::fromStringList(item.second);
    }
    if (!write_object(m_options.folder + "/battle_mine.json", all)){
        log("battle: the moves of our Pokémon could not be kept (battle_mine.json)");
    }
}

std::map<QString, Minigame::Learned> AgentHost::load_minigames(){
    return read_minigames(m_options.folder + "/battle_minigame.json");
}

void AgentHost::save_minigames(const std::map<QString, Minigame::Learned>& learned){
    write_minigames(m_options.folder + "/battle_minigame.json", learned);
}

void AgentHost::save_picture(const QString& name, const cv::Mat& img){
    if (m_options.folder.isEmpty() || img.empty()){
        return;
    }
    const QString folder = m_options.folder + "/pictures";
    try{
        QDir().mkpath(folder);
        if (name == "g_start_unknown.png"){
            Start::keep_older(folder, name, 4);
        }
        cv::imwrite((folder + "/" + name).toStdString(), img);
    }catch (const cv::Exception&){
        log("battle: the picture " + name + " could not be saved");
    }
}

bool AgentHost::stop(){
    return (m_stop && m_stop()) || phone_gone() || touches_refused();
}

bool AgentHost::touches_refused() const{
    return m_give_up_after >= 0 && m_contact->refusals() >= 3;
}

void AgentHost::needed(bool on){
    if (on && !m_needed){
        m_contact->start_anew();
    }
    m_needed = on;
}

bool AgentHost::phone_gone() const{
    const double give_up = m_give_up_after;
    if (give_up < 0 || !m_needed){
        return false;
    }
    const std::optional<double> gone = m_contact->gone_for();
    return gone.has_value() && *gone >= give_up;
}

std::optional<QString> AgentHost::gone(){
    if (m_stop && m_stop()){
        return std::nullopt;
    }
    if (touches_refused()){
        return m_contact->refused_why();
    }
    if (!phone_gone()){
        return std::nullopt;
    }
    const QString why = m_contact->why();
    return QString(why.contains("cannot reach the agent") ? "the agent has not answered for %1 min (%2)" : "the phone on USB has not answered for %1 min (%2)")
        .arg(m_contact->gone_for().value_or(0) / 60, 0, 'f', 0).arg(why);
}

void AgentHost::beat(){
    if (m_hooks.beat){
        m_hooks.beat();
    }
}


//  ---- the walk and the start of the game

double AgentHost::wall(){
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

void AgentHost::tap(int x, int y){
    const std::optional<Point> at = repaired_place(x, y);
    if (!at.has_value()){
        return;
    }
    SpentClock clock(m_spent_touch);
    touched();
    m_fingers->tap(at->x, at->y, 120);
}

void AgentHost::swipe(int x1, int y1, int x2, int y2, int ms){
    SpentClock clock(m_spent_touch);
    touched();
    m_fingers->swipes({Stroke{x1, y1, x2, y2, ms}});
}

void AgentHost::press(int x, int y, int ms){
    SpentClock clock(m_spent_touch);
    touched();
    m_fingers->tap(x, y, ms);
}

void AgentHost::swipes(const std::vector<Stroke>& strokes){
    SpentClock clock(m_spent_touch);
    touched();
    m_fingers->swipes(strokes);
}

void AgentHost::back(){
    m_seen_old = true;
    QString error;
    if (!m_agent.key("BACK", &error)){
        throw std::runtime_error("BACK did not reach the phone: " + error.toStdString());
    }
}

Models::Models* AgentHost::models_locked(){
    if (!m_models && !m_models_failed){
        try{
            if (m_options.models.isEmpty()){
                throw std::runtime_error("there is no folder of models");
            }
            m_models = std::make_unique<Models::Models>(m_options.models);
        }catch (const std::exception& e){
            m_models_failed = true;
            log(QString("the screen classifier cannot be used here (%1)").arg(QString::fromUtf8(e.what())));
        }
    }
    return m_models.get();
}

void AgentHost::models_broke(const std::exception& e){
    m_models_failed = true;
    m_models.reset();
    log(QString("the screen classifier cannot be used here (%1)").arg(QString::fromUtf8(e.what())));
}

bool AgentHost::has_models(){
    std::lock_guard<std::mutex> lock(m_models_lock);
    return models_locked() != nullptr;
}

std::pair<QString, double> AgentHost::screen_class(const cv::Mat& img){
    const std::pair<QString, double> seen = guess_screen(img);
    if (seen.second < Catch::TH_CLASS || (seen.first != "mapScreen" && seen.first != "encounterScreen")){
        ask_front(true);
    }else if (std::this_thread::get_id() == m_front_thread){
        m_front_seen = now_seconds();
        if (seen.first == "encounterScreen"){
            m_front_at = m_front_seen;                  //  (no question in the middle of a throw)
        }
    }
    return seen;
}

std::pair<QString, double> AgentHost::guess_screen(const cv::Mat& img){
    std::pair<QString, double> said;
    std::pair<QString, double> seen;
    {
        SpentClock clock(m_spent_models);
        std::lock_guard<std::mutex> lock(m_models_lock);
        Models::Models* models = models_locked();
        if (models == nullptr){
            return {QString("onbekend"), 0.0};
        }
        try{
            const Models::ScreenGuess guess = models->screen(img);
            said = {QString::fromStdString(guess.name), guess.score};
            seen = Catch::believed(said, img);
        }catch (const std::exception& e){
            models_broke(e);
            return {QString("onbekend"), 0.0};
        }
    }
    if (!m_options.repairs){
        return seen;
    }
    try{                                                //  (what goes wrong here says nothing about the models)
        Recognition::Look look = look_at(img);
        return Repair::screen(m_options.repairs->repairs(), look, said);
    }catch (const std::exception& e){
        log(QString("recognition: the repairs could not be held to this screen (%1)").arg(QString::fromUtf8(e.what())));
        return seen;
    }
}

std::vector<Models::Detection> AgentHost::map_objects(const cv::Mat& img, double threshold, int top){
    SpentClock clock(m_spent_models);
    std::lock_guard<std::mutex> lock(m_models_lock);
    Models::Models* models = models_locked();
    if (models == nullptr){
        return {};
    }
    try{
        return models->map_objects(img, threshold, top);
    }catch (const std::exception& e){
        models_broke(e);
        return {};
    }
}

std::vector<std::vector<Models::Detection>> AgentHost::map_looks(const std::vector<cv::Mat>& parts, double threshold, int top){
    SpentClock clock(m_spent_models);
    std::lock_guard<std::mutex> lock(m_models_lock);
    Models::Models* models = models_locked();
    if (models != nullptr){
        try{
            return models->map_looks(parts, threshold, top);
        }catch (const std::exception& e){
            models_broke(e);
        }
    }
    return std::vector<std::vector<Models::Detection>>(parts.size());
}

std::vector<Models::Detection> AgentHost::buttons(const cv::Mat& img){
    SpentClock clock(m_spent_models);
    std::lock_guard<std::mutex> lock(m_models_lock);
    Models::Models* models = models_locked();
    if (models == nullptr){
        return {};
    }
    try{
        return models->buttons(img);
    }catch (const std::exception& e){
        models_broke(e);
        return {};
    }
}

std::vector<Models::Detection> AgentHost::encounter_objects(const cv::Mat& img){
    SpentClock clock(m_spent_models);
    std::lock_guard<std::mutex> lock(m_models_lock);
    Models::Models* models = models_locked();
    if (models == nullptr){
        return {};
    }
    try{
        return models->encounter_objects(img);
    }catch (const std::exception& e){
        models_broke(e);
        return {};
    }
}

std::optional<std::pair<double, double>> AgentHost::throw_params(double cx, double cy, double w, double h){
    std::lock_guard<std::mutex> lock(m_models_lock);
    Models::Models* models = models_locked();
    if (models == nullptr){
        return std::nullopt;
    }
    try{
        const Models::ThrowParams p = models->throw_params(cx, cy, w, h);
        return std::make_pair(p.dy_px, p.duration_ms);
    }catch (const std::exception& e){
        models_broke(e);
        return std::nullopt;
    }
}

void AgentHost::wake(){
    QString error;
    if (!m_agent.wake(&error)){
        log("the screen of the phone could not be woken: " + error);
    }
}

bool restarted_too_often(std::vector<double>& times, double now){
    times.push_back(now);
    times.erase(std::remove_if(times.begin(), times.end(), [&](double t){ return t < now - 30 * 60; }), times.end());
    return times.size() >= 3;
}

void AgentHost::test_log_when_stuck(){
    if (m_options.test_logs.isEmpty() || m_test_log_made || !restarted_too_often(m_restarts, now_seconds())){
        return;
    }
    m_test_log_made = true;
    const QString why = "Pokemon GO had to be started again 3 times in 30 minutes: the bot got stuck";
    TestLogRequest request;
    request.report = "# Pokemon GO on the phone\n\n" + why + ". The pictures the bot kept (pictures/PokemonGo/) show where; "
        "the end of the log says what it saw before each start.\n";
    request.error = why;
    request.since_msec = QDateTime::currentMSecsSinceEpoch() - 35 * 60 * 1000;
    request.out_folder = m_options.test_logs;
    const TestLogResult result = make_test_log(request);
    if (result.path.isEmpty()){
        log("the test log zip could not be made: " + result.problem);
    }else{
        log(why + ". A test log zip for the testers: " + QDir::toNativeSeparators(result.path));
    }
}

bool AgentHost::keep_stuck_picture(){
    //  (one try: a phone that does not answer must not hold up the start of the game)
    QImage picture;
    QString error;
    if (!m_agent.screen(picture, &error)){
        log("no picture of what the game showed (" + error + ")");
        return false;
    }
    save_picture("g_stuck.png", canvas_of(mat_of(picture)));
    return true;
}


//  ---- the repairs of new screens (AIPlaysAll_PokemonGoRepairs.h)

namespace{
Point on_canvas(const Recognition::Spot& at){
    return Point{
        std::clamp((int)std::lround(at.x * Loop::REF_W), 0, Loop::REF_W - 1),
        std::clamp((int)std::lround(at.y * Loop::REF_H), 0, Loop::REF_H - 1),
    };
}
}

void AgentHost::keep_seen(const cv::Mat& canvas){
    const bool keep = m_options.repairs && m_options.repairs->repairs().moves_any();
    std::lock_guard<std::mutex> lock(m_seen_lock);
    m_seen = keep ? canvas : cv::Mat();
    m_seen_old = false;
}

//  The screen as it is now: some walks tap twice without a look in between.
cv::Mat AgentHost::seen_now(){
    if (!m_seen_old){
        std::lock_guard<std::mutex> lock(m_seen_lock);
        if (!m_seen.empty()){
            return m_seen;
        }
    }
    return screenshot();
}

Recognition::Look AgentHost::look_at(const cv::Mat& img){
    //  (what the game says itself: the repairs of words are for the bot)
    return Recognition::Look(img, [this, img]{
        SpentClock clock(m_spent_text);
        return Repair::read(img, Repair::Reading{
            [this](const cv::Mat& page){ return m_reader.lines_or_throw(page, 0, std::nullopt, 0.6); },
            [this](const cv::Mat& line){ return m_reader.line(line, 1); },
        });
    });
}

std::optional<Point> AgentHost::repaired_place(int x, int y){
    const Point asked{x, y};
    const Recognition::Spot spot{(double)x / Loop::REF_W, (double)y / Loop::REF_H};
    if (!m_options.repairs || !m_options.repairs->repairs().moves(spot)){
        return asked;
    }
    try{
        Recognition::Look look = look_at(seen_now());
        const std::optional<Recognition::Spot> to = m_options.repairs->repairs().place(look, spot);
        if (!to.has_value()){
            return std::nullopt;
        }
        return to->x == spot.x && to->y == spot.y ? asked : on_canvas(*to);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("recognition: the place of a tap could not be looked up (%1)").arg(QString::fromUtf8(e.what())));
        return asked;
    }
}

bool AgentHost::repaired(const cv::Mat& img, const QString& screen){
    if (!m_options.repairs || img.empty()){
        return false;
    }
    //  (the touches of a repair go where it says: not through the repairs of places)
    class Touches : public Recognition::Hands{
    public:
        explicit Touches(AgentHost& host) : m_host(host){}
        void repair_tap(const Recognition::Spot& at) override{
            const Point to = on_canvas(at);
            m_host.press(to.x, to.y, 120);
        }
        void repair_back() override{ m_host.back(); }
        std::optional<Recognition::Spot> repair_button(const cv::Mat& picture, const QString& kind) override{
            return Repair::find_button(picture, kind);
        }
    private:
        AgentHost& m_host;
    } touches(*this);
    try{
        Recognition::Look look = look_at(img);
        return Repair::card(m_options.repairs->repairs(), look, screen, touches);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("recognition: the repairs could not be held to this screen (%1)").arg(QString::fromUtf8(e.what())));
        return false;
    }
}

Brain::Thresholds AgentHost::repaired_thresholds(const Brain::Thresholds& usual) const{
    return m_options.repairs ? Repair::thresholds(m_options.repairs->repairs(), usual) : usual;
}

void AgentHost::restart_game(){
    //  The first start of an app (the start of the run, the daily run going to the next app) is planned, not a sign of being stuck: only a
    //  start again of the same app counts (build 174: the starts of both apps and one real one made a "stuck" test log).
    if (m_options.package == m_started_package){
        (void)keep_stuck_picture();                     //  (first: the test log takes the pictures along)
        test_log_when_stuck();
        //  For the warning in Discord when a run keeps going back (AIPlaysAll_StuckWatch.h).
        note_run_recovery("Pokemon GO had to be started again");
        //  Perhaps the game changed a screen, and there is a repair for it by now.
        if (m_options.repairs){
            m_options.repairs->keeper().ask_now();
        }
    }
    m_started_package = m_options.package;
    m_game_up = false;                                  //  (stop_game() says so too; from here on until it is up another screen is no surprise)
    struct Up{
        std::atomic<bool>& up;
        ~Up(){ up = true; }
    } up{m_game_up};
    Start::restart_game(*this);
}

QString today_text(){
    return QDate::currentDate().toString("yyyy-MM-dd");
}

void AgentHost::mark_battles_done(){
    //  Per app (each one is another account with battles of its own): {package: day}.
    bool ok = false;
    QJsonObject object = read_object(m_options.folder + "/battle_done.json", ok);
    object.remove("day");                               //  (the file of an older version: one day for all the apps)
    object[m_options.package] = today_text();
    if (!write_object(m_options.folder + "/battle_done.json", object)){
        log("battle: could not write down that the battles of today are done");
    }
}

bool AgentHost::battles_done_today() const{
    bool ok = false;
    const QJsonObject object = read_object(m_options.folder + "/battle_done.json", ok);
    return ok && object.value(m_options.package).toString() == today_text();
}

std::vector<Battle::Mon> AgentHost::load_team() const{
    return Battle::load_team(m_options.folder + "/battle_team.json");
}

QString AgentHost::day_count(const QString& key){
    return m_hooks.day_count ? m_hooks.day_count(key) : QString();
}

QStringList AgentHost::team_names(){
    return m_hooks.team_names ? m_hooks.team_names() : QStringList();
}

std::vector<std::pair<QString, int>> AgentHost::fighters(const Nav::Lines& party_screen){
    return m_hooks.fighters ? m_hooks.fighters(party_screen) : std::vector<std::pair<QString, int>>();
}

bool AgentHost::type_in(const QString& text, int erase){
    //  (the keys that PhoneBot::shell() gives for the search field of the storage: the end, so many times delete, the text, ENTER)
    static const QRegularExpression not_taken("[^A-Za-z0-9 ._@:,/+&-]");
    QString error;
    bool sent = erase <= 0 || m_agent.keycode(123, &error);
    for (int i = 0; sent && i < erase; i++){
        sent = m_agent.keycode(67, &error);
    }
    if (sent && erase > 0){
        sleep(0.4);
    }
    sent = sent && m_agent.text(QString(text).remove(not_taken).left(200), &error);
    if (sent){
        sleep(0.6);
        sent = m_agent.keycode(66, &error);
    }
    if (!sent){
        log(QString("the text '%1' did not reach the phone: %2").arg(text, error));
    }
    return sent;
}

bool AgentHost::no_more(){
    return m_hooks.no_more && m_hooks.no_more();
}

void AgentHost::stop_game(){
    m_game_up = false;
    QString error;
    if (!m_agent.app_stop(m_options.package, &error)){
        throw std::runtime_error("closing the game failed: " + error.toStdString());
    }
}

void AgentHost::start_game(){
    m_launch_failed.reset();
    QString error;
    if (!m_agent.app_start(m_options.package, &error)){
        Start::Launch failed;
        failed.running = false;
        failed.code = 1;
        failed.error = error;
        m_launch_failed = failed;
    }
}

Start::Launch AgentHost::start_state(){
    if (m_launch_failed.has_value()){
        return *m_launch_failed;
    }
    MobileLaunch state;
    QString error;
    Start::Launch launch;
    if (!m_agent.app_state(m_options.package, state, &error)){
        launch.running = false;
        launch.code = 1;
        launch.error = error;
        return launch;
    }
    launch.running = state.running;
    launch.code = state.code;
    launch.error = state.error;
    return launch;
}

void AgentHost::start_end(){
    if (!m_launch_failed.has_value()){
        m_agent.app_end(m_options.package);
    }
}


//  ---- the check

int run_phone_checks(QStringList& report){
    int wrong = 0;
    int tried = 0;
    auto check = [&](bool ok, const QString& what){
        tried++;
        if (!ok){
            wrong++;
            report << "FAILED: " + what;
        }
    };

    //  A test log zip when the game had to be started again 3 times in 30 minutes.
    {
        std::vector<double> times;
        check(!restarted_too_often(times, 1000) && !restarted_too_often(times, 1600), "two starts again are not too often");
        check(restarted_too_often(times, 2700), "a third within 30 minutes is");
        std::vector<double> spread;
        (void)restarted_too_often(spread, 0);
        (void)restarted_too_often(spread, 1000);
        check(!restarted_too_often(spread, 1801) && spread.size() == 2, "one of more than 30 minutes ago does not count");
    }
    //  The shape of the live video says whether a foldable phone was folded or unfolded.
    check(same_shape(704, 904, 1768, 2208) && same_shape(540, 1168, 1080, 2340) && same_shape(48, 96, 1000, 2000), "a video of the screen has its shape");
    check(!same_shape(704, 904, 832, 2268) && !same_shape(416, 1136, 1768, 2208) && !same_shape(904, 704, 1768, 2208) && !same_shape(1, 1, 0, 0),
          "the other screen of a foldable phone, or one on its side, has not");

    //  How long the phone does not answer: from the first request that failed to the last one.
    {
        MobileContact contact;
        check(!contact.gone_for().has_value(), "a phone that was not asked yet is not gone");
        contact.failed(100, "adb: error: no devices/emulators found");
        check(contact.gone_for() == 0.0 && contact.why().contains("no devices"), "one failure is no time yet, and says why");
        contact.failed(160, "adb: error: device offline");
        contact.failed(250, "adb: error: device offline");
        check(contact.gone_for() == 150.0, "the time runs from the first failure to the last");
        contact.answered(251);
        check(!contact.gone_for().has_value() && contact.why().isEmpty(), "one answer and the phone is there");
        contact.failed(300, "a");
        contact.failed(300 + 8 * 3600, "b");
        check(contact.gone_for() == 0.0, "a night in which nothing was asked does not count");
        contact.refused("no");
        contact.refused("not allowed");
        check(contact.refusals() == 2 && contact.refused_why() == "not allowed", "touches that are refused in a row are counted");
        contact.touched();
        check(contact.refusals() == 0, "one that is taken ends that");
    }
    //  The picture of the agent as a picture of OpenCV: BGR.
    {
        QImage two(2, 1, QImage::Format_RGB888);
        two.setPixelColor(0, 0, QColor(255, 10, 20));
        two.setPixelColor(1, 0, QColor(0, 200, 40));
        const cv::Mat bgr = mat_of(two);
        check(bgr.cols == 2 && bgr.rows == 1 && bgr.type() == CV_8UC3, "the picture of the agent is a 2 x 1 picture of OpenCV");
        check(bgr.at<cv::Vec3b>(0, 0) == cv::Vec3b(20, 10, 255) && bgr.at<cv::Vec3b>(0, 1) == cv::Vec3b(40, 200, 0), "its colours are blue, green, red");
        QImage grey_alpha(2, 1, QImage::Format_ARGB32);
        grey_alpha.fill(QColor(9, 8, 7, 128));
        check(mat_of(grey_alpha).at<cv::Vec3b>(0, 0) == cv::Vec3b(7, 8, 9), "a picture with a channel for see-through gives its colours");
        check(mat_of(QImage()).empty(), "no picture is no picture");
    }
    //  The screenshot on the canvas.
    {
        const cv::Mat big(4416, 3536, CV_8UC3, cv::Scalar(10, 20, 30));
        const cv::Mat small(1104, 884, CV_8UC3, cv::Scalar(10, 20, 30));
        const cv::Mat same(REF_H, REF_W, CV_8UC3, cv::Scalar(10, 20, 30));
        check(canvas_of(big).cols == REF_W && canvas_of(big).rows == REF_H, "a screenshot that is twice as big is brought to the canvas");
        check(canvas_of(small).cols == REF_W && canvas_of(small).rows == REF_H, "a screenshot that is half as big is brought to the canvas");
        check(canvas_of(same).data == same.data, "a screenshot of the size of the canvas is left as it is");
        check(canvas_of(big).at<cv::Vec3b>(5, 5) == cv::Vec3b(10, 20, 30), "and keeps its colours");
        check(canvas_of(cv::Mat()).empty(), "no screenshot stays none");
    }
    //  The canvas to the real screen: int(round(x * w / REF_W)), the even one at a half.
    {
        AgentFingers fingers(MobileAgent("127.0.0.1", 1, ""), 1000, 2200, nullptr);
        const Point middle = fingers.to_real(884, 1104);
        check(middle.x == 500 && middle.y == 1100, "the middle of the canvas is the middle of the screen");
        const Point corner = fingers.to_real(1768, 2208);
        check(corner.x == 1000 && corner.y == 2200, "the corner of the canvas is the corner of the screen");
        AgentFingers halves(MobileAgent("127.0.0.1", 1, ""), 884, 1104, nullptr);
        //  (x * 884 / 1768 is x / 2: 0.5, 1.5, 2.5 and 3.5 come out as 0, 2, 2 and 4 in Python)
        check(halves.to_real(1, 1).x == 0 && halves.to_real(3, 3).x == 2 && halves.to_real(5, 5).x == 2 && halves.to_real(7, 7).x == 4,
              "a half goes to the even one, as round() of Python does");
        check(halves.to_real(1, 1).y == 0 && halves.to_real(3, 3).y == 2 && halves.to_real(5, 5).y == 2, "also for the height");
        AgentFingers unknown(MobileAgent("127.0.0.1", 1, ""), 0, 0, nullptr);
        check(unknown.to_real(12, 34).x == 12 && unknown.to_real(12, 34).y == 34, "a screen of unknown size is taken for the canvas");
        halves.set_screen(1768, 2208);
        check(halves.to_real(5, 7).x == 5 && halves.to_real(5, 7).y == 7, "and a screenshot that says the size changes it");
    }
    //  What is seen of the foes and what the little games learned: written, read back, and the files of gamebot.py read.
    {
        QTemporaryDir folder;
        check(folder.isValid(), "a folder for the files is made");
        const QString seen_file = folder.path() + "/sub/battle_seen.json";
        const Fight::Known seen = {
            {"Dragalge", {{"Gunk Shot", 3}, {"Outrage", 1}, {"first:Gunk Shot", 2}}},
            {"Lanturn", {{"Surf", 5}}},
        };
        check(read_seen(seen_file).empty(), "no file is nothing seen");
        check(write_seen(seen_file, seen), "what is seen is written (in a folder that was not there)");
        check(read_seen(seen_file) == seen, "and is read back as it was");
        //  A file as gamebot.py writes it: json.dump(d, f, indent=1, sort_keys=True).
        {
            QFile out(seen_file);
            check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the test file can be written");
            out.write("{\n \"Dragalge\": {\n  \"Gunk Shot\": 3,\n  \"Outrage\": 1,\n  \"first:Gunk Shot\": 2\n },\n \"Lanturn\": {\n  \"Surf\": 5\n }\n}");
        }
        check(read_seen(seen_file) == seen, "the file of gamebot.py is read");
        {
            QFile out(seen_file);
            check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the test file can be written");
            out.write("{\"Dragalge\": {\"Outrage\": \"many\"}}");
        }
        check(read_seen(seen_file).empty(), "a file with something else in it is no file");
        {
            QFile out(seen_file);
            check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the test file can be written");
            out.write("{not json");
        }
        check(read_seen(seen_file).empty(), "a file that is not JSON is no file");

        const QString game_file = folder.path() + "/battle_minigame.json";
        std::map<QString, Minigame::Learned> learned;
        learned["Ghost"].rows = {{0.25, 0.5, 0.75, 0.5}, {0.1, 0.2, 0.3, 0.4}};
        learned["Ghost"].gates = {{0.29, 0.79, 0.5, 0.79}};
        learned["Flying"].gates = {{0.1, 0.6, 0.9, 0.6}};
        check(write_minigames(game_file, learned), "what the little games learned is written");
        const std::map<QString, Minigame::Learned> back = read_minigames(game_file);
        check(back.size() == 2 && back.at("Ghost").rows == learned["Ghost"].rows && back.at("Ghost").gates == learned["Ghost"].gates
              && back.at("Flying").gates == learned["Flying"].gates && back.at("Flying").rows.empty(), "and is read back as it was");
        {
            QFile out(game_file);
            check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the test file can be written");
            out.write("{\n \"Ghost\": {\n  \"gates\": [\n   [\n    0.29,\n    0.79,\n    0.5,\n    0.79\n   ]\n  ],\n  \"rows\": []\n }\n}");
        }
        const std::map<QString, Minigame::Learned> python = read_minigames(game_file);
        check(python.size() == 1 && python.at("Ghost").gates.size() == 1 && python.at("Ghost").gates[0] == Minigame::Line{0.29, 0.79, 0.5, 0.79}
              && python.at("Ghost").rows.empty(), "the file of gamebot.py is read");
        check(read_minigames(folder.path() + "/not-there.json").empty(), "no file is nothing learned");
    }
    report << QString("%1 checks of the pictures, the touches and the files of the phone side, %2 of them failed").arg(tried).arg(wrong);
    return wrong;
}


}
}
}
}
