/*  AIPlaysAll Brownout
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <mutex>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QMetaObject>
#include <QPointer>
#include <QRegularExpression>
#include <QWidget>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/LastLogTracker.h"
#include "Common/Cpp/Logging/MultiOutputLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Brownout.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char BROWNOUT_TEXT[] =
    "The board restarted because it gets too little power from its USB port (the log says ESP_RST_BROWNOUT).";
const char BROWNOUT_FIX[] =
    "Plug the board into another USB port, best one at the back of the PC and not in a hub, or use another, short USB cable that carries data.";


namespace{

std::string lower(const std::string& text){
    std::string out(text);
    for (char& c : out){
        c = (char)std::tolower((unsigned char)c);
    }
    return out;
}

//  "2026-12-04 17:57:24" at the start of a line of the log file.
QDateTime time_of_line(const QString& line){
    static const QRegularExpression stamp("^(\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2})");
    const QRegularExpressionMatch match = stamp.match(line);
    if (!match.hasMatch()){
        return QDateTime();
    }
    return QDateTime::fromString(match.captured(1), "yyyy-MM-dd HH:mm:ss");
}

}


bool line_shows_brownout(const std::string& line){
    const std::string text = lower(line);
    if (text.find("esp_rst_brownout") != std::string::npos ||
        text.find("brownout_rst") != std::string::npos ||
        text.find("brownout detector was triggered") != std::string::npos
    ){
        return true;
    }
    //  The reason as a number (a LOG_U32 of the firmware): 9 is
    //  ESP_RST_BROWNOUT in ESP-IDF's esp_reset_reason_t.
    static const QRegularExpression number("reset reason\\s*:\\s*9\\b");
    const size_t at = text.find("reset reason");
    return at != std::string::npos && number.match(QString::fromStdString(text.substr(at))).hasMatch();
}
bool line_shows_board_connected(const std::string& line){
    return line.find("[MLC]: Device Name:") != std::string::npos;
}


BrownoutState brownout_in_lines(const QStringList& lines, const QDateTime& now, qint64 max_age_s){
    BrownoutState state;
    for (const QString& line : lines){
        const std::string text = line.toStdString();
        const bool brownout = line_shows_brownout(text);
        const bool connected = !brownout && line_shows_board_connected(text);
        if (!brownout && !connected){
            continue;
        }
        QDateTime when = time_of_line(line);
        if (!when.isValid()){
            when = now;
        }
        if (when.secsTo(now) > max_age_s){
            continue;
        }
        if (brownout){
            state.brownout = when;
            state.line = line.trimmed();
        }else{
            state.connected = when;
        }
    }
    return state;
}


namespace{

//  Listens to every line of the log of this program.
class BrownoutWatch : public Logger{
public:
    static BrownoutWatch& instance(){
        static BrownoutWatch watch;
        return watch;
    }

    void start(){
        std::call_once(m_started, [this]{
            //  The lines that were there before it listened (the board may be
            //  asked before the window is up).
            for (const LogLine& line : global_last_log_history().get_recent(400)){
                note(line.text);
            }
            global_multi_logger().add_listener(*this);
        });
    }

    uint64_t count() const{
        return m_count.load(std::memory_order_acquire);
    }
    BrownoutState state() const{
        std::lock_guard<std::mutex> guard(m_lock);
        return m_state;
    }
    void set_window(QWidget* window){
        std::lock_guard<std::mutex> guard(m_lock);
        m_window = window;
    }

    using Logger::log;
    virtual void log(const std::string& msg, Color = Color(), LogLevel = LogLevel::Info) override{
        //  Called for every line, from any thread, while the logger holds its
        //  listeners: nothing is logged from here.
        if (note(msg)){
            QMetaObject::invokeMethod(qApp, [this]{ show_message(); }, Qt::QueuedConnection);
        }
    }

private:
    bool note(const std::string& msg){
        const bool brownout = line_shows_brownout(msg);
        if (!brownout && !line_shows_board_connected(msg)){
            return false;
        }
        std::lock_guard<std::mutex> guard(m_lock);
        if (brownout){
            m_state.brownout = QDateTime::currentDateTime();
            m_state.line = QString::fromStdString(msg).trimmed();
            m_count.fetch_add(1, std::memory_order_acq_rel);
        }else{
            m_state.connected = QDateTime::currentDateTime();
        }
        return brownout;
    }

    //  In the thread of the interface.
    void show_message(){
        QPointer<QWidget> window;
        {
            std::lock_guard<std::mutex> guard(m_lock);
            window = m_window;
        }
        if (window == nullptr){
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (m_shown && now - m_last_shown < std::chrono::minutes(10)){
            return;
        }
        m_shown = true;
        m_last_shown = now;
        QMessageBox* box = new QMessageBox(
            QMessageBox::Warning, tr_ui("Controller board"),
            tr_ui(BROWNOUT_TEXT) + "\n\n" + tr_ui(BROWNOUT_FIX),
            QMessageBox::Close, window
        );
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    }

    std::once_flag m_started;
    mutable std::mutex m_lock;
    BrownoutState m_state;
    std::atomic<uint64_t> m_count{0};
    QPointer<QWidget> m_window;
    bool m_shown = false;
    std::chrono::steady_clock::time_point m_last_shown;
};

//  The end of the log file of this program ("AIPlaysAll.log" in the user
//  folder; the overview of the installations has another one).
QStringList log_file_tail(){
    const QString name = QFileInfo(QCoreApplication::applicationFilePath()).completeBaseName();
    QFile file(QString::fromStdString(USER_FILE_PATH()) + name + ".log");
    if (name.isEmpty() || !file.open(QIODevice::ReadOnly)){
        return QStringList();
    }
    const qint64 tail = 4 * 1024 * 1024;
    if (file.size() > tail){
        file.seek(file.size() - tail);
        file.readLine();    //  The rest of a line that was cut.
    }
    return QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
}

}


void watch_for_brownout(){
    BrownoutWatch::instance().start();
}
uint64_t brownouts_seen(){
    return BrownoutWatch::instance().count();
}
BrownoutState current_brownout_state(){
    const QDateTime now = QDateTime::currentDateTime();
    BrownoutState state = brownout_in_lines(log_file_tail(), now);
    const BrownoutState live = BrownoutWatch::instance().state();
    if (live.brownout.isValid() && (!state.brownout.isValid() || live.brownout > state.brownout)){
        state.brownout = live.brownout;
        state.line = live.line;
    }
    if (live.connected.isValid() && (!state.connected.isValid() || live.connected > state.connected)){
        state.connected = live.connected;
    }
    return state;
}

void show_brownout_messages_in(QWidget* window){
    BrownoutWatch& watch = BrownoutWatch::instance();
    watch.set_window(window);
    watch.start();
}


int brownout_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: " + what;
        }
    };

    check(line_shows_brownout("[MLC]: Receive: LOG_STR: Reset Reason: ESP_RST_BROWNOUT"), "the reason as the firmware says it");
    check(line_shows_brownout("rst:0xf (BROWNOUT_RST),boot:0x8 (SPI_FAST_FLASH_BOOT)"), "the reason as the ROM of the chip says it");
    check(line_shows_brownout("Brownout detector was triggered"), "ESP-IDF's own line");
    check(line_shows_brownout("[RSC]: Receive: (0x27) LOG_U32: Reset Reason: 9"), "the reason as a number");
    check(!line_shows_brownout("[RSC]: Receive: (0x27) LOG_U32: Reset Reason: 1"), "a power-on is not a brownout");
    check(!line_shows_brownout("[RSC]: Receive: (0x27) LOG_U32: Reset Reason: 90"), "nor another number that starts with 9");
    check(!line_shows_brownout("[RSC]: Receive: (0x27) LOG_U32: WARNING: Late State Change: 9"), "nor another line with a 9");
    check(line_shows_board_connected("[MLC]: Device Name: PABotBase2-ESP32-S3"), "a board that connected");

    const QDateTime now = QDateTime::fromString("2026-12-04 18:00:00", "yyyy-MM-dd HH:mm:ss");
    {
        const BrownoutState state = brownout_in_lines({
            "2026-12-04 17:00:00.000001 - [Console 0]: [MLC]: Device Name: PABotBase2-ESP32-S3",
            "2026-12-04 17:30:00.000001 - [Console 0]: [MLC]: Receive: LOG_STR: Reset Reason: ESP_RST_BROWNOUT",
        }, now);
        check(state.seen() && state.not_connected_since(), "a brownout after the last connection: it still does not work");
        check(state.brownout.time().minute() == 30, "with the time of its line");
    }
    {
        const BrownoutState state = brownout_in_lines({
            "2026-12-04 17:30:00.000001 - [MLC]: Receive: LOG_STR: Reset Reason: ESP_RST_BROWNOUT",
            "2026-12-04 17:40:00.000001 - [MLC]: Device Name: PABotBase2-ESP32-S3",
        }, now);
        check(state.seen() && !state.not_connected_since(), "connected again after it: seen, but it works");
    }
    {
        const BrownoutState state = brownout_in_lines({
            "2026-12-02 17:30:00.000001 - [MLC]: Receive: LOG_STR: Reset Reason: ESP_RST_BROWNOUT",
        }, now);
        check(!state.seen(), "a brownout of two days ago does not count");
    }
    {
        const BrownoutState state = brownout_in_lines({"Reset Reason: ESP_RST_BROWNOUT"}, now);
        check(state.seen() && state.brownout == now, "a line without a time: now");
    }
    return failures;
}


}
}
