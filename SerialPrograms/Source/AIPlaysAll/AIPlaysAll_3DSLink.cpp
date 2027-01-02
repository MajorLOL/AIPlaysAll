/*  AIPlaysAll Nintendo 3DS and DS: how the buttons and the picture get there
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
#include <QByteArray>
#include <QColor>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QPainter>
#include <QTcpSocket>
#include <QUdpSocket>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/SerialConnection/SerialConnection.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "AIPlaysAll_BoardFirmware.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_WindowPicture.h"
#include "AIPlaysAll_WindowVideo.h"
#include "AIPlaysAll_3DSChiruno.h"
#include "AIPlaysAll_3DSLive.h"
#include "AIPlaysAll_3DSLink.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


const char* const BOARD_NEEDS =
    "<b>With a control board</b> (for a 3DS without other software on it, and for games of the DS and the GBA): a 3DS or "
    "DS that was opened, with two boards built in. One for the buttons and the touch screen: a \"3DS Controller\" "
    "(3dscontroller.com; for the first DS, the 3DS, the 3DS XL and the New 3DS XL) or a \"Qingpi\" (3DS XL). And one for "
    "the picture, a capture board that <a href=\"https://github.com/Lorenzooone/cc3dsfs\">cc3dsfs</a> shows. Both are "
    "connected to this computer with USB. Have cc3dsfs open with both screens in one window, one above the other, "
    "without a gap between them, not minimized. The boards are sold by small makers in Japan and need soldering, or "
    "a console that has them already.";


//  ---- The control boards

namespace{

//  The bit of a button in the packet of a board, 0 for one that it does not
//  have.
struct ButtonBit{
    const char* name;
    uint16_t controller;
    uint16_t qingpi;
};
const ButtonBit BUTTON_BITS[] = {
    {"A",       0x001, 0x0004},
    {"B",       0x002, 0x0002},
    {"X",       0x004, 0x0008},
    {"Y",       0x008, 0x0001},
    {"L",       0x010, 0x0010},
    {"R",       0x020, 0x0020},
    {"HOME",    0x040, 0x1000},
    {"START",   0x080, 0x0200},
    {"SELECT",  0x100, 0x0100},
    {"ZL",      0,     0x0040},
    {"ZR",      0,     0x0080},
};

bool holds(const PadState& state, const char* name){
    return std::find(state.buttons.begin(), state.buttons.end(), name) != state.buttons.end();
}

//  -1 to 1 as 0 to 255, 128 in the middle.
uint8_t stick_byte(double value){
    return (uint8_t)std::clamp((int)std::lround(128 + std::clamp(value, -1.0, 1.0) * 128), 0, 255);
}

}

uint32_t control_board_baud_rate(ControlBoard board){
    return board == ControlBoard::QINGPI ? 9600 : 115200;
}

BoardPacket control_board_packet(ControlBoard board, const PadState& state){
    const bool qingpi = board == ControlBoard::QINGPI;
    uint16_t buttons = 0;
    for (const ButtonBit& bit : BUTTON_BITS){
        if (holds(state, bit.name)){
            buttons |= qingpi ? bit.qingpi : bit.controller;
        }
    }
    const bool up = holds(state, "UP") && !holds(state, "DOWN");
    const bool down = holds(state, "DOWN") && !holds(state, "UP");
    const bool left = holds(state, "LEFT") && !holds(state, "RIGHT");
    const bool right = holds(state, "RIGHT") && !holds(state, "LEFT");

    //  To the right and down are the larger ones.
    const uint8_t x = stick_byte(state.circle_x);
    const uint8_t y = stick_byte(-state.circle_y);

    //  (0, 0) is "not touched" for both.
    const bool touched = state.touch_x >= 0 && state.touch_y >= 0;
    const uint16_t touch_x = touched ? (uint16_t)std::clamp(state.touch_x, 1, BOTTOM_WIDTH - 1) : 0;
    const uint8_t touch_y = touched ? (uint8_t)std::clamp(state.touch_y, 1, BOTTOM_HEIGHT - 1) : 0;

    if (qingpi){
        //  The d-pad from up, with the clock; 8 for nothing.
        const uint8_t hat =
            up ? (right ? 1 : left ? 7 : 0) :
            down ? (right ? 3 : left ? 5 : 4) :
            right ? 2 : left ? 6 : 8;
        return {
            0xab, (uint8_t)(buttons & 0xff), (uint8_t)(buttons >> 8), hat,
            x, y, 128, 128,
            (uint8_t)(touch_x & 0xff), (uint8_t)(touch_x >> 8), touch_y,
        };
    }

    const uint8_t hat = (uint8_t)((up ? 8 : 0) | (right ? 4 : 0) | (down ? 2 : 0) | (left ? 1 : 0));
    const auto axis = [&](uint8_t value) -> uint8_t{
        if (board == ControlBoard::CONTROLLER){
            return (uint8_t)(255 - value);
        }
        return value >= 128 ? value : (uint8_t)(127 - value);
    };
    return {
        0xa1, (uint8_t)(((buttons & 0xf) << 4) | hat), (uint8_t)((buttons >> 4) & 0x3f),
        0xa2, axis(x), axis(y),
        0xb2, (uint8_t)(touched ? 1 : 0), (uint8_t)(touch_x >> 8), (uint8_t)(touch_x & 0xff), touch_y,
    };
}


//  ---- The picture of a window

bool cut_window(const QImage& canvas, WindowLayout layout, QImage& top, QImage& bottom){
    const int height = canvas.height() / 2 * 2;
    const bool ds = layout == WindowLayout::SCREENS_DS;
    //  400 : 480, or 256 : 384.
    const int width = ds ? height * 2 / 3 : height * 5 / 6;
    if (height < BOTTOM_HEIGHT || width > canvas.width()){
        return false;
    }
    const int left = (canvas.width() - width) / 2;
    const auto part = [&](const QRect& from, int to_width){
        return canvas.copy(from).scaled(to_width, TOP_HEIGHT, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            .convertToFormat(QImage::Format_RGB32);
    };
    if (ds){
        const QImage screen = part(QRect(left, 0, width, height / 2), BOTTOM_WIDTH);
        QImage wide(TOP_WIDTH, TOP_HEIGHT, QImage::Format_RGB32);
        wide.fill(Qt::black);
        QPainter painter(&wide);
        painter.drawImage((TOP_WIDTH - BOTTOM_WIDTH) / 2, 0, screen);
        painter.end();
        top = wide;
        bottom = part(QRect(left, height / 2, width, height / 2), BOTTOM_WIDTH);
        return true;
    }
    const int narrow = width * BOTTOM_WIDTH / TOP_WIDTH;
    top = part(QRect(left, 0, width, height / 2), TOP_WIDTH);
    bottom = part(QRect(left + (width - narrow) / 2, height / 2, narrow, height / 2), BOTTOM_WIDTH);
    return true;
}

int find_screens_window(const QStringList& titles, const QString& wanted){
    const int exact = find_window_title(titles, wanted);
    if (exact >= 0 || wanted.trimmed().isEmpty()){
        return exact;
    }
    int found = -1;
    for (qsizetype c = 0; c < titles.size(); c++){
        if (titles[c].startsWith(wanted.trimmed(), Qt::CaseInsensitive)){
            if (found >= 0){
                //  Two of them: a guess could show the wrong console.
                return -1;
            }
            found = (int)c;
        }
    }
    return found;
}


//  ---- What the programs work with

int64_t clock_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}
int64_t age_of(int64_t when_ms){
    return when_ms < 0 ? -1 : clock_ms() - when_ms;
}


void Pad::hold(CancellableScope& scope, const PadState& state, std::chrono::milliseconds duration){
    const auto end = std::chrono::steady_clock::now() + duration;
    try{
        for (;;){
            send(state);
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now());
            if (left.count() <= 0){
                break;
            }
            scope.wait_for(std::min(left, std::chrono::milliseconds(50)));
        }
    }catch (...){
        release();
        throw;
    }
    release();
}
void Pad::release(){
    const PadState none;
    for (int c = 0; c < 3; c++){
        send(none);
    }
}


namespace{

//  The streams that were started (page_picture()), and what the page had of each.
//  The last one is the one that it shows: that of the program that runs.
struct Shown{
    const Stream* stream = nullptr;
    bool behind = false;
    uint64_t count = 0;
    uint64_t counted_from = 0;
    int64_t counted_from_ms = 0;
    double fps = 0;
};
std::mutex& shown_lock(){
    static std::mutex lock;
    return lock;
}
std::vector<Shown>& shown(){
    static std::vector<Shown> shown;
    return shown;
}

}

Pictures Stream::latest() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_pictures;
}
int64_t Stream::without_ms() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return clock_ms() - std::max({m_started_ms, m_pictures.top_last_ms, m_pictures.bottom_last_ms});
}
int64_t Stream::without_bottom_ms() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return clock_ms() - std::max(m_started_ms, m_pictures.bottom_last_ms);
}
bool Stream::wait_newer(uint64_t count, int msec) const{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < msec){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            if (m_pictures.count > count){
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}
QString Stream::error() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_error;
}
void Stream::begin(bool behind){
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_started_ms = clock_ms();
    }
    std::lock_guard<std::mutex> lg(shown_lock());
    std::vector<Shown>& all = shown();
    //  (One program plays at a time: a new one takes the place of the one before.)
    std::erase_if(all, [&](const Shown& one){ return one.stream == this || (!behind && !one.behind); });
    all.insert(behind ? all.begin() : all.end(), Shown{this, behind, 0, 0, clock_ms(), 0});
}
Stream::~Stream(){
    std::lock_guard<std::mutex> lg(shown_lock());
    std::erase_if(shown(), [&](const Shown& one){ return one.stream == this; });
}

namespace{

//  Which one is shown: that of the program, or the one of the page as long as the
//  program's own has not come. nullptr: there is none.
Shown* shown_now(){
    std::vector<Shown>& all = shown();
    if (all.empty()){
        return nullptr;
    }
    Shown& last = all.back();
    if (!last.behind && all.front().behind && last.stream->latest().count == 0 && all.front().stream->latest().count > 0){
        return &all.front();
    }
    return &last;
}

}

Pictures pictures_now(){
    std::lock_guard<std::mutex> lg(shown_lock());
    const Shown* const shows = shown_now();
    return shows == nullptr ? Pictures() : shows->stream->latest();
}

QImage page_picture(double& fps, int width, QSize& full){
    fps = 0;
    full = QSize();
    Pictures now;
    {
        std::lock_guard<std::mutex> lg(shown_lock());
        Shown* const found = shown_now();
        if (found == nullptr){
            return QImage();
        }
        Shown& shows = *found;
        now = shows.stream->latest();
        if (now.count == 0){
            fps = -1;
            return QImage();
        }
        //  Counted over three seconds and more: an older 3DS sends one or two.
        const int64_t counted_ms = clock_ms() - shows.counted_from_ms;
        if (counted_ms >= 3000 || shows.fps <= 0){
            const int screens = now.top.isNull() || now.bottom.isNull() ? 1 : 2;
            shows.fps = counted_ms <= 0 ? 0 : (double)(now.count - shows.counted_from) * 1000 / (double)counted_ms / screens;
        }
        if (counted_ms >= 3000){
            shows.counted_from = now.count;
            shows.counted_from_ms = clock_ms();
        }
        fps = shows.fps;
        if (now.count == shows.count){
            return QImage();
        }
        shows.count = now.count;
    }
    const QImage both = now.both();
    full = both.size();
    return width > 0 && width < both.width() ? both.scaledToWidth(width, Qt::FastTransformation) : both;
}
void Stream::set_error(const QString& error){
    std::lock_guard<std::mutex> lg(m_lock);
    m_error = error;
}
void Stream::publish(bool top, const QImage& picture){
    publish(top, picture, clock_ms());
}
void Stream::publish(bool top, const QImage& picture, int64_t first_ms){
    std::lock_guard<std::mutex> lg(m_lock);
    (top ? m_pictures.top : m_pictures.bottom) = picture;
    (top ? m_pictures.top_ms : m_pictures.bottom_ms) = first_ms;
    (top ? m_pictures.top_last_ms : m_pictures.bottom_last_ms) = clock_ms();
    m_pictures.count++;
    m_error.clear();
}
void Stream::publish(const QImage& top, const QImage& bottom){
    std::lock_guard<std::mutex> lg(m_lock);
    m_pictures.top = top;
    m_pictures.bottom = bottom;
    m_pictures.top_ms = m_pictures.bottom_ms = m_pictures.top_last_ms = m_pictures.bottom_last_ms = clock_ms();
    m_pictures.count++;
    m_error.clear();
}


std::string no_picture_text(const Stream& stream, const char* what){
    const QString error = stream.error();
    return "No new picture of " + std::string(what) + " came from the console for " + std::to_string(NO_PICTURE_MS / 1000) +
        " seconds" + (error.isEmpty() ? std::string() : " (" + error.toStdString() + ")") + ". " + stream.advice();
}

void wait_for_pictures(CancellableScope& scope, const Stream& stream, int msec){
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < msec){
        const Pictures now = stream.latest();
        if (!now.top.isNull() && !now.bottom.isNull()){
            return;
        }
        scope.wait_for(std::chrono::milliseconds(50));
    }
    const QString error = stream.error();
    throw OperationFailedException(
        ErrorReportMode::NO_ERROR_REPORT,
        "No picture of both screens came in " + std::to_string(msec / 1000) + " seconds" +
        (error.isEmpty() ? std::string() : " (" + error.toStdString() + ")") + ". " + stream.first_advice()
    );
}


namespace{


//  ---- Over Wi-Fi

//  The buttons, over UDP to InputRedirection.
class WifiPad : public Pad{
public:
    explicit WifiPad(const QHostAddress& host)
        : m_host(host)
    {}
    ~WifiPad(){
        release();
    }
    virtual void send(const PadState& state) override{
        const QByteArray data = input_packet(state);
        (void)m_socket.writeDatagram(data, m_host, (quint16)INPUT_PORT);
    }

private:
    QHostAddress m_host;
    QUdpSocket m_socket;
};


//  One connection with ChirunoMod, from its start to its end: gives each picture
//  to "add", until "done" says so, the connection ends or nothing comes any more.
//  False: no picture came.
bool read_chiruno(
    QTcpSocket& socket, int quality,
    const std::function<bool()>& done,
    const std::function<void(bool top, const QImage& picture, int64_t since_ms)>& add
){
    QElapsedTimer open;
    open.start();
    qint64 taken_ms = -1;
    socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
    bool came = false;
    if (!done()){
        (void)socket.write(chiruno_start(quality));
        (void)socket.waitForBytesWritten(2000);
    }

    ChirunoScreens screens;
    QByteArray buffer;
    QElapsedTimer silent;
    silent.start();
    while (!done()){
        if (socket.bytesAvailable() == 0 && !socket.waitForReadyRead(50)){
            //  (The first picture can take a while: the 3DS sends none while
            //  the Rosalina menu is open.)
            if (socket.state() != QAbstractSocket::ConnectedState || silent.elapsed() > (came ? 10000 : 15000)){
                break;
            }
            continue;
        }
        if (taken_ms < 0){
            taken_ms = open.elapsed();
        }
        buffer += socket.readAll();
        (void)silent.restart();
        ChirunoPacket packet;
        ChirunoRead read = ChirunoRead::PACKET;
        while ((read = take_chiruno_packet(buffer, packet)) == ChirunoRead::PACKET){
            bool top = false;
            QImage picture;
            int64_t since_ms = 0;
            if (screens.add(packet, clock_ms(), top, picture, since_ms)){
                came = true;
                add(top, picture, since_ms);
            }
        }
        if (read == ChirunoRead::NONSENSE){
            break;
        }
    }

    //  Not over too soon: that makes ChirunoMod hang.
    while (
        socket.state() == QAbstractSocket::ConnectedState &&
        open.elapsed() < (taken_ms < 0 ? CHIRUNO_STAY_SILENT_MS : taken_ms + CHIRUNO_STAY_MS)
    ){
        if (socket.waitForReadyRead(20)){
            if (taken_ms < 0){
                taken_ms = open.elapsed();
            }
            (void)socket.readAll();
        }
    }
    if (socket.state() == QAbstractSocket::ConnectedState){
        (void)socket.write(chiruno_goodbye());
        (void)socket.waitForBytesWritten(300);
        socket.disconnectFromHost();
        if (socket.state() != QAbstractSocket::UnconnectedState){
            (void)socket.waitForDisconnected(300);
        }
    }
    socket.abort();
    return came;
}


//  Who gets the pictures of a WifiSource.
class WifiListener{
public:
    virtual ~WifiListener() = default;
    virtual void on_picture(bool top, const QImage& picture, int64_t since_ms) = 0;
    virtual void on_error(const QString& error) = 0;
    //  A program, not the page (make_live_stream()).
    virtual bool is_program() const = 0;
};

//  The connection over Wi-Fi with the program for the picture on one 3DS: of
//  ChirunoMod or NTR-HR, whichever runs there, on a thread of its own. What it
//  finds first is used, and after a while without pictures it looks again. There
//  is one for each 3DS, for everybody who looks at it: it begins with the first
//  and ends with the last.
class WifiSource{
public:
    enum class Source{ NONE, NTR, CHIRUNOMOD };

    //  The one of this 3DS. nullptr: nobody looks at it.
    static std::shared_ptr<WifiSource> running(const QString& host){
        std::lock_guard<std::mutex> lg(all_lock());
        const auto found = all().find(host);
        return found == all().end() ? nullptr : found->second.source.lock();
    }
    static std::shared_ptr<WifiSource> of(const QString& host){
        std::lock_guard<std::mutex> lg(all_lock());
        Entry& entry = all()[host];
        std::shared_ptr<WifiSource> source = entry.source.lock();
        if (!source){
            if (!entry.line){
                entry.line = std::make_shared<std::timed_mutex>();
            }
            source = std::make_shared<WifiSource>(host, entry.line);
            entry.source = source;
        }
        return source;
    }

    WifiSource(QString host, std::shared_ptr<std::timed_mutex> line)
        : m_host(std::move(host))
        , m_line(std::move(line))
    {}
    ~WifiSource(){
        m_stop = true;
        if (m_thread.joinable()){
            m_thread.join();
        }
    }
    WifiSource(const WifiSource&) = delete;
    void operator=(const WifiSource&) = delete;

    //  "quality" 0: whatever it has.
    void join(WifiListener& listener, int quality, bool top_first){
        if (quality > 0){
            const bool other = m_quality.exchange(quality) != quality;
            if ((m_top_first.exchange(top_first) != top_first) || other){
                m_ask_again = true;
            }
        }
        std::lock_guard<std::mutex> lg(m_lock);
        m_listeners.push_back(&listener);
        if (!m_thread.joinable()){
            m_thread = PoolThread([this]{ run(); });
        }
    }
    void leave(WifiListener& listener){
        std::lock_guard<std::mutex> lg(m_lock);
        std::erase(m_listeners, &listener);
    }
    ProgramPicture program_picture() const{
        std::lock_guard<std::mutex> lg(m_lock);
        const bool any = std::any_of(m_listeners.begin(), m_listeners.end(), [](const WifiListener* one){ return one->is_program(); });
        return !any ? ProgramPicture::NONE : m_came ? ProgramPicture::COMES : ProgramPicture::LOOKS;
    }

    Source source() const{
        return m_source;
    }
    void rest(int msec){
        if (m_source == Source::NTR){
            return;
        }
        rest_until() = clock_ms() + msec;
        for (int c = 0; c < 300 && m_chiruno_open; c++){
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    //  For all of them, also when nobody looks at the moment.
    static void rest_all(int msec){
        std::vector<std::shared_ptr<WifiSource>> running;
        {
            std::lock_guard<std::mutex> lg(all_lock());
            for (const auto& entry : all()){
                if (std::shared_ptr<WifiSource> source = entry.second.source.lock()){
                    running.push_back(std::move(source));
                }
            }
        }
        if (running.empty()){
            rest_until() = clock_ms() + msec;
        }
        for (const std::shared_ptr<WifiSource>& source : running){
            source->rest(msec);
        }
    }

private:
    struct Entry{
        std::weak_ptr<WifiSource> source;
        //  Held while one of them is connected: the next one of the same 3DS
        //  begins when the connection of the one before is over.
        std::shared_ptr<std::timed_mutex> line;
    };
    static std::mutex& all_lock(){
        static std::mutex lock;
        return lock;
    }
    static std::map<QString, Entry>& all(){
        static std::map<QString, Entry> all;
        return all;
    }

    void publish(bool top, const QImage& picture, int64_t since_ms){
        std::lock_guard<std::mutex> lg(m_lock);
        m_came = true;
        for (WifiListener* listener : m_listeners){
            listener->on_picture(top, picture, since_ms);
        }
    }
    void set_error(const QString& error){
        std::lock_guard<std::mutex> lg(m_lock);
        m_came = false;
        for (WifiListener* listener : m_listeners){
            listener->on_error(error);
        }
    }

    void pause(int64_t msec) const{
        const int64_t end = clock_ms() + msec;
        while (!m_stop && clock_ms() < end){
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
    //  (Of this whole program: who starts to look during a reset waits too.)
    static std::atomic<int64_t>& rest_until(){
        static std::atomic<int64_t> until{0};
        return until;
    }
    static bool resting(){
        return clock_ms() < rest_until();
    }

    void run(){
        std::unique_lock<std::timed_mutex> line(*m_line, std::defer_lock);
        while (!line.try_lock_for(std::chrono::milliseconds(50))){
            if (m_stop){
                return;
            }
        }
        while (!m_stop){
            if (resting()){
                pause(20);
                continue;
            }
            QTcpSocket socket;
            socket.connectToHost(m_host, (quint16)CHIRUNO_PORT);
            if (socket.waitForConnected(2500)){
                run_chiruno(socket);
                //  (It takes one connection at a time, and needs a moment to be
                //  ready for the next one.)
                pause(700);
                continue;
            }
            const QString chiruno_error = socket.errorString();
            socket.abort();
            if (m_stop){
                return;
            }
            QTcpSocket control;
            if (open_control(control, 2500)){
                run_ntr(control);
            }else{
                set_error(
                    "nothing for the picture answers at " + m_host + ": not ChirunoMod (port " + QString::number(CHIRUNO_PORT) + ": " +
                    chiruno_error + "), and not NTR-HR (port " + QString::number(NTR_PORT) + ": " + control.errorString() + ")"
                );
            }
            pause(700);
        }
    }

    //  ChirunoMod, until the connection ends.
    void run_chiruno(QTcpSocket& socket){
        m_chiruno_open = true;
        //  (It takes the quality at the start of a connection only: another one for a
        //  program that wants it otherwise.)
        const int quality = m_quality;
        const auto done = [&]{ return m_stop || resting() || m_quality != quality; };
        const bool came = read_chiruno(
            socket, quality, done,
            [this](bool top, const QImage& picture, int64_t since_ms){
                m_source = Source::CHIRUNOMOD;
                publish(top, picture, since_ms);
            }
        );
        if (!done()){
            set_error(
                came
                    ? "the connection with ChirunoMod on the 3DS ended"
                    : "something answers on port " + QString::number(CHIRUNO_PORT) + " of the 3DS, but it sends no picture: the Rosalina menu "
                      "may still be open (close it with B), ChirunoMod may hang (the light of the 3DS keeps flashing yellow and purple: turn "
                      "the 3DS off and on), or it may be another program than ChirunoMod"
            );
        }
        m_chiruno_open = false;
    }

    //  NTR: sends the command that starts the stream. The TCP connection stays
    //  open, for the heartbeat.
    bool open_control(QTcpSocket& control, int msec){
        control.abort();
        m_ask_again = false;
        control.connectToHost(m_host, (quint16)NTR_PORT);
        if (!control.waitForConnected(msec)){
            return false;
        }
        const QByteArray start = ntr_start_packet(m_top_first, 5, m_quality, 105);
        (void)control.write(start);
        (void)control.waitForBytesWritten(2000);
        return true;
    }

    //  The pictures of NTR, until it does not answer any more.
    void run_ntr(QTcpSocket& control){
        QUdpSocket video;
        if (!video.bind(QHostAddress::AnyIPv4, (quint16)STREAM_PORT)){
            set_error("UDP port " + QString::number(STREAM_PORT) + " of this computer is taken (" + video.errorString() + "): close other 3DS viewers");
            return;
        }
        m_source = Source::NTR;
        FrameAssembler assembler;
        QElapsedTimer since_picture;
        since_picture.start();
        QElapsedTimer since_heartbeat;
        since_heartbeat.start();
        QElapsedTimer since_try;
        since_try.start();
        int tries = 0;
        uint32_t sequence = 1;
        std::vector<char> buffer(2048);
        while (!m_stop){
            if (video.hasPendingDatagrams() || video.waitForReadyRead(100)){
                while (video.hasPendingDatagrams()){
                    const qint64 size = video.readDatagram(buffer.data(), (qint64)buffer.size());
                    bool top = false;
                    QByteArray jpeg;
                    if (size > 0 && assembler.add(buffer.data(), (size_t)size, top, jpeg)){
                        const QImage raw = QImage::fromData(jpeg, "JPEG");
                        if (!raw.isNull()){
                            publish(top, upright(raw), clock_ms());
                            (void)since_picture.restart();
                            tries = 0;
                        }
                    }
                }
            }
            //  When nothing comes, connect again (some versions of NTR start
            //  only then, and one that was started again has to be asked).
            //  (And for a program that wants them otherwise than the page did.)
            if (m_ask_again.exchange(false) || ask_stream_again(since_picture.elapsed(), since_try.elapsed(), tries)){
                tries++;
                if (!open_control(control, 2000)){
                    set_error("NTR does not answer at " + m_host + ":" + QString::number(NTR_PORT) + " (" + control.errorString() + ")");
                    return;
                }
                (void)since_try.restart();
            }
            //  The heartbeat, every two seconds; its answer is NTR's log.
            if (since_heartbeat.elapsed() > 2000 && control.state() == QAbstractSocket::ConnectedState){
                (void)since_heartbeat.restart();
                (void)control.write(ntr_heartbeat_packet(sequence++));
                (void)control.waitForBytesWritten(500);
                (void)control.readAll();
            }
        }
        control.abort();
    }

    const QString m_host;
    const std::shared_ptr<std::timed_mutex> m_line;
    mutable std::mutex m_lock;
    std::vector<WifiListener*> m_listeners;
    bool m_came = false;
    std::atomic<int> m_quality{75};
    std::atomic<bool> m_top_first{true};
    std::atomic<bool> m_ask_again{false};
    std::atomic<Source> m_source{Source::NONE};
    //  (ChirunoMod)
    std::atomic<bool> m_chiruno_open{false};
    std::atomic<bool> m_stop{false};
    PoolThread m_thread;
};


//  The stream over Wi-Fi for one who looks at it.
class WifiStream : public Stream, private WifiListener{
public:
    //  "quality" 0: for the page (make_live_stream()).
    WifiStream(QString host, int quality, bool top_first)
        : m_host(std::move(host))
        , m_quality(quality)
        , m_top_first(top_first)
    {}
    ~WifiStream(){
        WifiStream::stop();
    }

    virtual void start() override{
        stop();
        begin(m_quality <= 0);
        m_source = WifiSource::of(m_host);
        m_source->join(*this, m_quality, m_top_first);
    }
    virtual void stop() override{
        if (m_source){
            m_source->leave(*this);
            m_source.reset();
        }
    }
    virtual void rest(int msec) override{
        if (m_source){
            m_source->rest(msec);
        }
    }

    virtual std::string advice() const override{
        const std::string freeze =
            " (A 3DS freezes when its Wi-Fi drops while InputRedirection is on: hold POWER to turn it off.)";
        if (source() == WifiSource::Source::CHIRUNOMOD){
            return
                "Is the 3DS awake and on the Wi-Fi, and does ChirunoMod still run on it? A 3DS or 2DS that is not a New one "
                "also restarts when a big game opens or closes: then start ChirunoMod and turn on InputRedirection again." + freeze;
        }
        return "Is NTR-HR still running on the 3DS, and is the 3DS awake and on the Wi-Fi?" + freeze;
    }
    virtual std::string first_advice() const override{
        if (source() == WifiSource::Source::NTR){
            return
                "NTR-HR answers, but its pictures do not arrive: does the firewall of this computer let UDP port 8001 in, and is no "
                "other 3DS viewer open?";
        }
        return
            "Does a program for the picture run on the 3DS (ChirunoMod on a 3DS or 2DS that is not a New one, NTR-HR on a New 3DS "
            "or New 2DS), is the 3DS awake and on the same network, and is the address right?";
    }

private:
    WifiSource::Source source() const{
        return m_source ? m_source->source() : WifiSource::Source::NONE;
    }
    virtual void on_picture(bool top, const QImage& picture, int64_t since_ms) override{
        publish(top, picture, since_ms);
    }
    virtual void on_error(const QString& error) override{
        set_error(error);
    }
    virtual bool is_program() const override{
        return m_quality > 0;
    }

    const QString m_host;
    const int m_quality;
    const bool m_top_first;
    std::shared_ptr<WifiSource> m_source;
};

}

ProgramPicture program_picture_now(const QString& host){
    {
        std::lock_guard<std::mutex> lg(shown_lock());
        if (shown().empty() || shown().back().behind){
            return ProgramPicture::NONE;
        }
    }
    const std::shared_ptr<WifiSource> source = WifiSource::running(host);
    const ProgramPicture ret = source ? source->program_picture() : ProgramPicture::NONE;
    return ret == ProgramPicture::NONE ? ProgramPicture::OTHER_WAY : ret;
}

void rest_wifi_picture(int msec){
    WifiSource::rest_all(msec);
}

ChirunoTest test_chiruno(const QString& host, int connect_ms, int picture_ms){
    //  The page shows its picture already: one connection is all it takes.
    if (WifiSource::running(host)){
        WifiStream stream(host, 0, true);
        stream.start();
        for (int ms = 0; ms < connect_ms + picture_ms; ms += 50){
            if (!stream.latest().bottom.isNull()){
                return ChirunoTest::PICTURES;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return stream.latest().top.isNull() && stream.error().contains("nothing for the picture answers")
            ? ChirunoTest::NO_ANSWER : ChirunoTest::NO_PICTURE;
    }
    QTcpSocket socket;
    socket.connectToHost(host, (quint16)CHIRUNO_PORT);
    if (!socket.waitForConnected(connect_ms)){
        return ChirunoTest::NO_ANSWER;
    }
    bool lower = false;
    QElapsedTimer timer;
    timer.start();
    (void)read_chiruno(
        socket, 50,
        [&]{ return lower || timer.elapsed() > picture_ms; },
        [&](bool top, const QImage&, int64_t){ lower |= !top; }
    );
    return lower ? ChirunoTest::PICTURES : ChirunoTest::NO_PICTURE;
}

QString wifi_host(Logger& logger){
    const QString host = QString::fromStdString(std::string(GlobalSettings::instance().N3DS_HOST)).trimmed();
    if (host.isEmpty()){
        throw UserSetupError(
            logger,
            "The address of the 3DS is not set. Open the setup (Settings, \"Open the setup\") and pick the 3DS: it "
            "asks for the address (it is at the top right of the Rosalina menu of Luma3DS while InputRedirection is on)."
        );
    }
    if (QHostAddress(host).isNull()){
        throw UserSetupError(logger, "\"Nintendo 3DS, address\" must be an address like 192.168.1.70, not a name.");
    }
    return host;
}

std::unique_ptr<Pad> open_wifi_pad(Logger& logger){
    return std::make_unique<WifiPad>(QHostAddress(wifi_host(logger)));
}

namespace{


//  ---- With the boards

//  The other installations see that the port is in use.
class PortClaim{
public:
    PortClaim(Logger& logger, const std::string& port)
        : m_port(port)
    {
        std::string why;
        if (!claim_board_port(port, why)){
            throw UserSetupError(logger, why);
        }
    }
    ~PortClaim(){
        release_board_port(m_port);
    }
    PortClaim(const PortClaim&) = delete;
    void operator=(const PortClaim&) = delete;

private:
    std::string m_port;
};

class BoardPad : public Pad{
public:
    BoardPad(Logger& logger, ControlBoard board, const std::string& port)
        : m_board(board)
        , m_claim(logger, port)
        , m_serial(GlobalThreadPools::unlimited_normal(), port, control_board_baud_rate(board))
    {
        //  Some boards listen only while these two are on.
        m_serial.set_control_state(true, true);
    }
    ~BoardPad(){
        release();
        //  The last bytes have to be out before the port is closed.
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        m_serial.stop();
    }
    virtual void send(const PadState& state) override{
        const BoardPacket packet = control_board_packet(m_board, state);
        UnreliableStreamSender& sender = m_serial;
        (void)sender.unreliable_send(packet.data(), packet.size());
    }

private:
    const ControlBoard m_board;
    PortClaim m_claim;
    SerialConnection m_serial;
};


//  The screens in the window of the program that shows the capture board.
class WindowStream : public Stream{
public:
    WindowStream(std::string title, WindowLayout layout)
        : m_title(QString::fromStdString(title).trimmed())
        , m_layout(layout)
        , m_shared(std::make_shared<Shared>())
    {}
    ~WindowStream(){
        WindowStream::stop();
    }

    virtual void start() override{
        m_stop = false;
        begin();
        m_thread = PoolThread([this]{ run(); });
    }
    virtual void stop() override{
        m_stop = true;
        if (m_thread.joinable()){
            m_thread.join();
        }
        //  The source goes in the thread of the interface, which may be waiting
        //  for this program at the moment: so this does not wait for it.
        queue_on_main_thread([shared = m_shared]{
            std::unique_ptr<VideoSource_Window> source;
            {
                std::lock_guard<std::mutex> lg(shared->lock);
                shared->closed = true;
                source = std::move(shared->source);
            }
        });
    }
    virtual std::string advice() const override{
        return
            "Is the window that shows the console (cc3dsfs) still open and not minimized, and does it show both "
            "screens? The title of that window is in the options.";
    }

private:
    struct Shared{
        std::mutex lock;
        std::unique_ptr<VideoSource_Window> source;
        bool closed = false;
        bool looking = false;
        QString problem;
    };

    //  Looks for the window, in the thread of the interface (see the Finder of
    //  AIPlaysAll_WindowVideo.cpp).
    void look_for_window(){
        {
            std::lock_guard<std::mutex> lg(m_shared->lock);
            if (m_shared->looking || m_shared->source){
                return;
            }
            m_shared->looking = true;
        }
        queue_on_main_thread([shared = m_shared, wanted = m_title]{
            const QStringList titles = titles_of_other_windows();
            const int index = find_screens_window(titles, wanted);
            std::unique_ptr<VideoSource_Window> source;
            if (index >= 0){
                source = std::make_unique<VideoSource_Window>(
                    global_logger_tagged(), titles[index].toStdString(), Resolution(1280, 720), false
                );
            }
            std::lock_guard<std::mutex> lg(shared->lock);
            shared->looking = false;
            shared->problem = index >= 0 ? QString() : "no window \"" + wanted + "\" is open, or more than one begins with that: type its whole title";
            if (!shared->closed){
                shared->source = std::move(source);
            }
        });
    }

    void run(){
        WallClock last = WallClock::min();
        QElapsedTimer since_look;
        look_for_window();
        since_look.start();
        while (!m_stop){
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
            VideoSnapshot snapshot;
            {
                std::lock_guard<std::mutex> lg(m_shared->lock);
                if (m_shared->source){
                    snapshot = m_shared->source->snapshot_latest_blocking();
                }else if (!m_shared->problem.isEmpty()){
                    set_error(m_shared->problem);
                }
            }
            if (!snapshot){
                if (since_look.elapsed() > 1000){
                    look_for_window();
                    (void)since_look.restart();
                }
                continue;
            }
            if (snapshot.timestamp == last){
                continue;
            }
            last = snapshot.timestamp;
            QImage top;
            QImage bottom;
            if (cut_window(to_QImage_ref(*snapshot.frame), m_layout, top, bottom)){
                publish(top, bottom);
            }
        }
    }

private:
    const QString m_title;
    const WindowLayout m_layout;
    std::shared_ptr<Shared> m_shared;
    std::atomic<bool> m_stop{false};
    PoolThread m_thread;
};

}   //  namespace


std::unique_ptr<Pad> open_control_board(Logger& logger, ControlBoard board, const std::string& port){
    if (port.empty()){
        throw UserSetupError(
            logger,
            "Type the port of the control board in the options. Boards on this computer: " + boards_on_this_computer() + "."
        );
    }
    return std::make_unique<BoardPad>(logger, board, find_typed_port(logger, port));
}
std::unique_ptr<Stream> make_wifi_stream(QString host, int quality, bool top_first){
    return std::make_unique<WifiStream>(std::move(host), std::max(quality, 1), top_first);
}
std::unique_ptr<Stream> make_live_stream(QString host){
    return std::make_unique<WifiStream>(std::move(host), 0, true);
}
std::unique_ptr<Stream> make_window_stream(std::string title, WindowLayout layout){
    return std::make_unique<WindowStream>(std::move(title), layout);
}


//  ---- The options

LinkOption::~LinkOption(){
    ROUTE.remove_listener(*this);
}
LinkOption::LinkOption(bool ds_only)
    : BatchOption(LockMode::LOCK_WHILE_RUNNING)
    , m_ds_only(ds_only)
    , ROUTE(
        "<b>How the console is connected:</b>",
        {
            {Route::WIFI,   "wifi",     "Over Wi-Fi: a 3DS or 2DS with Luma3DS"},
            {Route::BOARD,  "board",    "With USB: a 3DS or DS with a control board and a capture board built in"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ds_only ? Route::BOARD : Route::WIFI
    )
    , BOARD(
        "<b>Control board:</b>",
        {
            {ControlBoard::CONTROLLER,      "3ds-controller",       "3DS Controller, firmware x.4 or newer"},
            {ControlBoard::CONTROLLER_OLD,  "3ds-controller-old",   "3DS Controller, firmware up to x.3"},
            {ControlBoard::QINGPI,          "qingpi",               "Qingpi"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ControlBoard::CONTROLLER
    )
    , PORT(
        false,
        "<b>Port of the control board:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "COM7"
    )
    , WINDOW(
        false,
        "<b>Window with the picture:</b><br>The title of the window that shows both screens, or how it begins.",
        LockMode::LOCK_WHILE_RUNNING,
        "cc3dsfs",
        "cc3dsfs"
    )
    , LAYOUT(
        "<b>The screens in that window:</b><br>The one above the other, without a gap.",
        {
            {WindowLayout::SCREENS_3DS, "3ds",  "As on a 3DS: the top screen is wider"},
            {WindowLayout::SCREENS_DS,  "ds",   "As on a DS: both are of the same size"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ds_only ? WindowLayout::SCREENS_DS : WindowLayout::SCREENS_3DS
    )
{
    PA_ADD_OPTION(ROUTE);
    PA_ADD_OPTION(BOARD);
    PA_ADD_OPTION(PORT);
    PA_ADD_OPTION(WINDOW);
    PA_ADD_OPTION(LAYOUT);
    ROUTE.add_listener(*this);
    LinkOption::on_config_value_changed(this);
}

LinkOption::Route LinkOption::route() const{
    return m_ds_only ? Route::BOARD : (Route)ROUTE;
}
bool LinkOption::ds_game() const{
    return route() == Route::BOARD && LAYOUT == WindowLayout::SCREENS_DS;
}

void LinkOption::on_config_value_changed(void*){
    const ConfigOptionState board = route() == Route::BOARD ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    if (m_ds_only){
        ROUTE.set_visibility(ConfigOptionState::HIDDEN);
    }
    BOARD.set_visibility(board);
    PORT.set_visibility(board);
    WINDOW.set_visibility(board);
    LAYOUT.set_visibility(board);
}

std::unique_ptr<Pad> LinkOption::open_pad(Logger& logger, CancellableScope& scope) const{
    if (route() == Route::WIFI){
        return open_wifi_pad(logger);
    }
    std::unique_ptr<Pad> pad = open_control_board(logger, BOARD, PORT);
    //  A board can start again when its port is opened.
    scope.wait_for(std::chrono::milliseconds(2000));
    pad->release();
    return pad;
}
std::unique_ptr<Stream> LinkOption::make_stream(Logger& logger, int quality, bool top_first) const{
    if (route() == Route::WIFI){
        return make_wifi_stream(wifi_host(logger), quality, top_first);
    }
    return make_window_stream(WINDOW, LAYOUT);
}


//  ---- Tests

namespace{

class Test_ThreeDSLink_Boards : public UnitTest{
public:
    Test_ThreeDSLink_Boards()
        : UnitTest("AIPlaysAll::ThreeDS - the bytes for the control boards")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const BoardPacket& packet, const BoardPacket& expected, const std::string& what){
            if (packet != expected){
                failures += what + ":";
                for (uint8_t byte : packet){
                    failures += " " + std::to_string(byte);
                }
                failures += "\n";
            }
        };
        const PadState none;
        check(
            control_board_packet(ControlBoard::CONTROLLER, none),
            {0xa1, 0, 0, 0xa2, 127, 127, 0xb2, 0, 0, 0, 0}, "3DS Controller, nothing held"
        );
        check(
            control_board_packet(ControlBoard::CONTROLLER_OLD, none),
            {0xa1, 0, 0, 0xa2, 128, 128, 0xb2, 0, 0, 0, 0}, "older firmware, nothing held"
        );
        check(
            control_board_packet(ControlBoard::QINGPI, none),
            {0xab, 0, 0, 8, 128, 128, 128, 128, 0, 0, 0}, "Qingpi, nothing held"
        );

        PadState reset;
        reset.buttons = {"L", "R", "START", "SELECT"};
        check(
            control_board_packet(ControlBoard::CONTROLLER, reset),
            {0xa1, 0, 0x1b, 0xa2, 127, 127, 0xb2, 0, 0, 0, 0}, "3DS Controller, the soft reset"
        );
        check(
            control_board_packet(ControlBoard::QINGPI, reset),
            {0xab, 0x30, 0x03, 8, 128, 128, 128, 128, 0, 0, 0}, "Qingpi, the soft reset"
        );

        PadState all;
        all.buttons = {"A", "Y", "UP", "ZL", "HOME"};
        all.circle_x = 1;
        all.circle_y = 1;
        all.touch_x = 300;
        all.touch_y = 200;
        check(
            control_board_packet(ControlBoard::CONTROLLER, all),
            {0xa1, 0x98, 0x04, 0xa2, 0, 255, 0xb2, 1, 1, 44, 200}, "3DS Controller, many things at once"
        );
        check(
            control_board_packet(ControlBoard::CONTROLLER_OLD, all),
            {0xa1, 0x98, 0x04, 0xa2, 255, 127, 0xb2, 1, 1, 44, 200}, "older firmware, many things at once"
        );
        check(
            control_board_packet(ControlBoard::QINGPI, all),
            {0xab, 0x45, 0x10, 0, 255, 0, 128, 128, 44, 1, 200}, "Qingpi, many things at once"
        );

        PadState corner;
        corner.touch_x = 0;
        corner.touch_y = 0;
        corner.buttons = {"DOWN", "LEFT"};
        check(
            control_board_packet(ControlBoard::QINGPI, corner),
            {0xab, 0, 0, 5, 128, 128, 128, 128, 1, 0, 1}, "a touch in the corner is still a touch"
        );
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_ThreeDSLink_Window : public UnitTest{
public:
    Test_ThreeDSLink_Window()
        : UnitTest("AIPlaysAll::ThreeDS - the two screens in a window")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto is = [](const QImage& picture, int x, int y, QRgb color){
            const QRgb pixel = picture.pixel(x, y);
            return
                std::abs(qRed(pixel) - qRed(color)) < 12 &&
                std::abs(qGreen(pixel) - qGreen(color)) < 12 &&
                std::abs(qBlue(pixel) - qBlue(color)) < 12;
        };
        const QRgb RED = qRgb(200, 20, 20);
        const QRgb BLUE = qRgb(20, 20, 200);
        const QRgb GREEN = qRgb(20, 200, 20);
        const QRgb BLACK = qRgb(0, 0, 0);

        //  A 3DS: 600 x 720 in the middle of 1280 x 720. On the lower screen, a
        //  mark at (300, 220).
        {
            QImage canvas(1280, 720, QImage::Format_RGB32);
            canvas.fill(Qt::black);
            QPainter painter(&canvas);
            painter.fillRect(340, 0, 600, 360, QColor(RED));
            painter.fillRect(400, 360, 480, 360, QColor(BLUE));
            painter.fillRect(400 + 440, 360 + 320, 20, 20, QColor(GREEN));
            painter.end();
            QImage top;
            QImage bottom;
            check(cut_window(canvas, WindowLayout::SCREENS_3DS, top, bottom), "a 3DS fits");
            check(top.size() == QSize(400, 240) && bottom.size() == QSize(320, 240), "the sizes of the 3DS's screens");
            check(is(top, 2, 2, RED) && is(top, 397, 237, RED), "all of the top screen");
            check(is(bottom, 2, 2, BLUE) && is(bottom, 317, 237, BLUE) && is(bottom, 300, 220, GREEN), "all of the lower screen");
        }
        //  A DS: 480 x 720 in the middle.
        {
            QImage canvas(1280, 720, QImage::Format_RGB32);
            canvas.fill(Qt::black);
            QPainter painter(&canvas);
            painter.fillRect(400, 0, 480, 360, QColor(RED));
            painter.fillRect(400, 360, 480, 360, QColor(BLUE));
            painter.end();
            QImage top;
            QImage bottom;
            check(cut_window(canvas, WindowLayout::SCREENS_DS, top, bottom), "a DS fits");
            check(top.size() == QSize(400, 240) && bottom.size() == QSize(320, 240), "a DS gets the sizes of a 3DS");
            check(is(top, 20, 120, BLACK) && is(top, 380, 120, BLACK), "black on both sides of its top screen");
            check(is(top, 43, 2, RED) && is(top, 356, 237, RED), "its top screen in the middle");
            check(is(bottom, 2, 2, BLUE) && is(bottom, 317, 237, BLUE), "all of its lower screen");
            check(!cut_window(QImage(100, 100, QImage::Format_RGB32), WindowLayout::SCREENS_DS, top, bottom), "too small");
        }

        const QStringList titles{"Mail", "cc3dsfs - 3DS XL A1", "cc3dsfs folder"};
        check(find_screens_window(titles, "cc3dsfs - 3DS XL A1") == 1, "the window by its title");
        check(find_screens_window(titles, "cc3dsfs - ") == 1, "... or by how it begins");
        check(find_screens_window(titles, "cc3dsfs") == -1, "not one of two");
        check(find_screens_window({"Mail", "CC3DSFS - New 3DS"}, "cc3dsfs") == 1, "large or small letters");
        check(find_screens_window(titles, "") == -1 && find_screens_window({}, "cc3dsfs") == -1, "nothing to find");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_ThreeDSLink_Wifi : public UnitTest{
public:
    Test_ThreeDSLink_Wifi()
        : UnitTest("AIPlaysAll::ThreeDS - the stream finds ChirunoMod by itself")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        {
            MadeUpChiruno console;
            if (!console.listening()){
                //  Another program on this computer has the port.
                return true;
            }
            double fps = 0;
            QSize size;
            std::unique_ptr<Stream> stream = make_wifi_stream("127.0.0.1", 75, true);
            stream->start();
            try{
                wait_for_pictures(scope, *stream, 20000);
                //  The page that the program runs on has the same picture.
                const QImage shown = page_picture(fps, 1200, size);
                check(!shown.isNull() && size == stream->latest().both().size() && fps > 0, "the page of the program shows it");
                check(console.connections() == 1, "the first connection was the right one");
            }catch (OperationFailedException& e){
                check(false, e.message());
            }

            //  The page looks at the same picture, over the same connection.
            std::unique_ptr<Stream> live = make_live_stream("127.0.0.1");
            live->start();
            check(live->wait_newer(1, 10000) && console.connections() == 1, "two that look share one connection");
            check(
                program_picture_now("127.0.0.1") == ProgramPicture::COMES && program_picture_now("127.0.0.2") == ProgramPicture::OTHER_WAY,
                "the program has the picture, over Wi-Fi"
            );
            check(test_chiruno("127.0.0.1", 4000, 20000) == ChirunoTest::PICTURES && console.connections() == 1, "the test of the setup shares it too");

            //  The reset of a game: the stream stops first, and comes back by itself.
            stream->rest(1000);
            const uint64_t before = stream->latest().count;
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            check(stream->latest().count == before, "no pictures during a reset");
            check(stream->wait_newer(before, 10000), "the pictures come back after a reset");
            stream->stop();
            stream.reset();
            //  The program is done, and the page goes on with the same connection.
            {
                const int connections = console.connections();
                const uint64_t count = live->latest().count;
                check(live->wait_newer(count, 10000) && console.connections() == connections, "the page goes on after the program");
                check(!page_picture(fps, 1200, size).isNull() && fps > 0, "and shows the picture");
                check(pictures_now().count > 0, "who only looks along has it too");
                check(program_picture_now("127.0.0.1") == ProgramPicture::NONE, "no program has a picture now");

                //  A program without a picture of its own resets the game.
                rest_wifi_picture(1000);
                const uint64_t rests = live->latest().count;
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                check(live->latest().count == rests, "no pictures for the page during that reset");
                check(live->wait_newer(rests, 10000), "they come back for the page");

                //  A program that wants another quality gets it: with the next connection.
                const int before_it = console.connections();
                std::unique_ptr<Stream> other = make_wifi_stream("127.0.0.1", 40, true);
                other->start();
                for (int c = 0; c < 1000 && console.connections() == before_it; c++){
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
                check(other->wait_newer(other->latest().count, 10000), "the pictures in another quality");
                check(console.connections() == before_it + 1 && !console.hangs(), "one more connection for it, and no other");
            }
            live->stop();
            live.reset();
            check(page_picture(fps, 1200, size).isNull() && fps == 0, "and nothing once nobody looks");
            check(pictures_now().count == 0, "nothing to look along with");

            //  Who stops at once leaves a ChirunoMod that still works.
            {
                const std::unique_ptr<Stream> short_one = make_wifi_stream("127.0.0.1", 75, true);
                const int connections = console.connections();
                short_one->start();
                for (int c = 0; c < 500 && console.connections() == connections; c++){
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
                short_one->stop();
            }
            check(test_chiruno("127.0.0.1", 4000, 20000) == ChirunoTest::PICTURES, "a program that stops at once leaves it in order");
            check(!console.hangs(), "no connection was over too soon");
            //  ... and one that only looks whether it answers does not: that is
            //  what this made-up one is for.
            //  (More than once: on a busy computer one can last longer.)
            for (int c = 0; c < 10 && !console.hangs(); c++){
                {
                    QTcpSocket socket;
                    socket.connectToHost("127.0.0.1", (quint16)CHIRUNO_PORT);
                    check(socket.waitForConnected(4000), "it answers");
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
            }
            check(test_chiruno("127.0.0.1", 4000, 1000) == ChirunoTest::NO_PICTURE && console.hangs(), "a connection of a moment makes it hang");
        }
        {
            //  Another program on that port: no picture, and a message that says what to start.
            const MadeUpChiruno console(true);
            const std::unique_ptr<Stream> stream = make_wifi_stream("127.0.0.1", 75, true);
            stream->start();
            try{
                wait_for_pictures(scope, *stream, 3000);
                check(!console.listening(), "a picture came from another program");
            }catch (OperationFailedException& e){
                check(
                    !console.listening() || e.message().find("it may be another program than ChirunoMod") != std::string::npos,
                    "another program: " + e.message()
                );
            }
            stream->stop();
        }
        {
            //  A program that gets no picture: the page shows none, also not
            //  that of a program before it.
            class Silent : public Stream{
            public:
                explicit Silent(bool behind = false) : m_behind(behind) {}
                virtual void start() override{ begin(m_behind); }
                virtual void stop() override{}
                virtual std::string advice() const override{ return std::string(); }
                void send(const QColor& color){
                    QImage screen(400, 240, QImage::Format_RGB32);
                    screen.fill(color);
                    publish(true, screen);
                }
            private:
                const bool m_behind;
            };
            double fps = 0;
            QSize size;
            Silent silent;
            silent.start();
            check(page_picture(fps, 300, size).isNull() && fps < 0, "no picture came yet");
            silent.send(Qt::red);
            const QImage first = page_picture(fps, 200, size);
            check(first.width() == 200 && size == QSize(400, 480) && first.pixelColor(50, 50) == QColor(Qt::red), "a new picture, as wide as it is drawn");
            check(page_picture(fps, 200, size).isNull() && fps >= 0, "the same picture is given once");
            {
                Silent next;
                next.start();
                check(page_picture(fps, 200, size).isNull() && fps < 0, "the next program does not show the picture of the one before");
            }
            check(page_picture(fps, 200, size).isNull() && fps == 0, "no program plays");

            //  The picture of the page itself: behind that of a program.
            Silent page(true);
            page.start();
            page.send(Qt::blue);
            check(page_picture(fps, 200, size).pixelColor(50, 50) == QColor(Qt::blue), "without a program, the page's own");
            {
                Silent program;
                program.start();
                page.send(Qt::blue);
                check(page_picture(fps, 200, size).pixelColor(50, 50) == QColor(Qt::blue), "... until the program's comes");
                program.send(Qt::green);
                page.send(Qt::blue);
                check(page_picture(fps, 200, size).pixelColor(50, 50) == QColor(Qt::green), "then that one");
                check(pictures_now().top.pixelColor(50, 50) == QColor(Qt::green), "also for who looks along");
            }
            check(page_picture(fps, 200, size).pixelColor(50, 50) == QColor(Qt::blue), "and the page's own again after it");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}


void add_tests_ThreeDSLink(UnitTestDatabase& database){
    database.add<Test_ThreeDSLink_Boards>();
    database.add<Test_ThreeDSLink_Window>();
    database.add<Test_ThreeDSLink_Wifi>();
    add_tests_ThreeDSLive(database);
}


}
}
}
