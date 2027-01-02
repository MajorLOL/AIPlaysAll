/*  AIPlaysAll Mobile (an Android phone, through the agent of AIPlaysAll_PhoneUsb)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <stdexcept>
#include <mutex>
#include <thread>
#ifndef _WIN32
#include <signal.h>
#endif
#include <opencv2/imgproc.hpp>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSslSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTextStream>
#include <QThread>
#include <QTimeZone>
#include <QUrl>
#include <QtEndian>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Assistant/Assistant_Settings.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_FFmpeg.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_PhoneH264.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_PiTls.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_PokemonGo.h"
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoCards.h"
#include "AIPlaysAll_PokemonGoFight.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoMinigame.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_PokemonGoLayout.h"
#include "AIPlaysAll_PokemonGoLineups.h"
#include "AIPlaysAll_PokemonGoParts.h"
#include "AIPlaysAll_PokemonGoParty.h"
#include "AIPlaysAll_PokemonGoLock.h"
#include "AIPlaysAll_PokemonGoLoop.h"
#include "AIPlaysAll_PokemonGoText.h"
#include "AIPlaysAll_PokemonGoModels.h"
#include "AIPlaysAll_PokemonGoSight.h"
#include "AIPlaysAll_PokemonGoNav.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoStart.h"
#include "AIPlaysAll_PokemonGoThrow.h"
#include "AIPlaysAll_PokemonGoBot.h"
#include "AIPlaysAll_PokemonGoChapter.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoCollection.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoTeamsFiles.h"
#include "AIPlaysAll_PokemonGoStep.h"
#include "AIPlaysAll_PokemonGoStorage.h"
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoGifts.h"
#include "AIPlaysAll_PokemonGoQuests.h"
#include "AIPlaysAll_PokemonGoRepairs.h"
#include "AIPlaysAll_PokemonGoRocket.h"
#include "AIPlaysAll_PokemonGoRocketFight.h"
#include "AIPlaysAll_PokemonGoRevive.h"
#include "AIPlaysAll_PokemonGoRocketParty.h"
#include "AIPlaysAll_PokemonGoDaily.h"
#include "AIPlaysAll_PokemonGoEvents.h"
#include "AIPlaysAll_PokemonGoThrowPlay.h"
#include "AIPlaysAll_PokemonGoVision.h"
#include "AIPlaysAll_PokemonGoVivillon.h"
#include "AIPlaysAll_RunHealth.h"

namespace PokemonAutomation{

//  Globals.cpp: the commit this build was made from ("" for a build by hand).

namespace AIPlaysAll{


const char* const MOBILE_TEST_OPTION = "--mobile-test";


namespace{

//  The address of the agent, looked up once and kept (5 minutes; again after a connection failed). Every request is a
//  connection of its own, and a name like aiplaysall.local was looked up for each one: on Windows that can take seconds
//  (mDNS, and an IPv6 address that the agent does not listen on before the IPv4 one). v0.2.0.86 on a person's computer:
//  a touch took 2.4 s and a screenshot 4 s. An IPv4 address is taken when there is one (the agent listens on 0.0.0.0).
std::mutex g_address_lock;
std::map<QString, std::pair<QHostAddress, qint64>> g_addresses;

QHostAddress agent_address(const QString& host){
    QHostAddress direct;
    if (direct.setAddress(host)){
        return direct;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    {
        std::lock_guard<std::mutex> lock(g_address_lock);
        const auto it = g_addresses.find(host);
        if (it != g_addresses.end() && now - it->second.second < 5 * 60 * 1000){
            return it->second.first;
        }
    }
    QElapsedTimer clock;
    clock.start();
    const QHostInfo info = QHostInfo::fromName(host);
    QHostAddress chosen;
    for (const QHostAddress& address : info.addresses()){
        if (address.protocol() == QAbstractSocket::IPv4Protocol){
            chosen = address;
            break;
        }
    }
    if (chosen.isNull() && !info.addresses().isEmpty()){
        chosen = info.addresses().front();
    }
    const qint64 took = clock.elapsed();
    if (!chosen.isNull()){
        std::lock_guard<std::mutex> lock(g_address_lock);
        g_addresses[host] = {chosen, now};
    }
    static std::atomic<int> told(0);
    if (told < 5){
        told++;
        global_logger_tagged().log(
            QString("Phone: %1 is %2 (looked up in %3 ms).").arg(host, chosen.isNull() ? QString("not found") : chosen.toString()).arg(took).toStdString()
        );
    }
    return chosen;
}

void forget_agent_address(const QString& host){
    std::lock_guard<std::mutex> lock(g_address_lock);
    g_addresses.erase(host);
}

//  Connects to a port of the agent by its kept address, without TLS; false (and the address is looked up again next
//  time) when it cannot.
//  A request that could not be written. A connection that is already gone then was never one: macOS says
//  "connected" to a port where nothing listens and refuses only the first write (CI, 12 December 2026), so
//  that is said as an agent that cannot be reached, as on Windows and Linux (GO Auto play ends on it, PhoneGone).
//  "cannot reach ...": the agent at its address (the program's own test), or (address "usb") the phone on this computer's USB, with why.
QString cannot_reach(const QString& host, int port, const QString& why){
    if (PhoneUsb::is_usb(host)){
        return QString("cannot reach the phone on this computer's USB (%1)").arg(why.isEmpty() ? QString("its connection is not ready") : why);
    }
    return QString("cannot reach the agent at %1:%2 (%3)").arg(host).arg(port).arg(why);
}

QString not_sent(const QAbstractSocket& socket, const QString& host, int port){
    if (socket.state() != QAbstractSocket::ConnectedState){
        return cannot_reach(host, port, socket.errorString());
    }
    return "the request could not be sent to the agent";
}

//  What the H.264 picture did, for the mobile test: how much came in, in how many reads, how many packets and pictures,
//  and how long the pictures took to unpack (macOS in CI, 12 December 2026: 8 pictures a second where Linux has 30).
struct H264Counts{
    std::atomic<uint64_t> reads{0};
    std::atomic<uint64_t> bytes{0};
    std::atomic<uint64_t> packets{0};
    std::atomic<uint64_t> pictures{0};
    std::atomic<uint64_t> unpack_usec{0};
};
H264Counts& h264_counts(){
    static H264Counts counts;
    return counts;
}

bool connect_plain_to_agent(QTcpSocket& socket, const QString& host, int port, int timeout_msec){
    const QHostAddress address = agent_address(host);
    QElapsedTimer clock;
    clock.start();
    if (address.isNull()){
        socket.connectToHost(host, (quint16)port);
    }else{
        socket.connectToHost(address, (quint16)port);
    }
    if (!socket.waitForConnected(timeout_msec)){
        forget_agent_address(host);
        return false;
    }
    static std::atomic<int> told(0);
    if (clock.elapsed() > 300 && told < 5){
        told++;
        global_logger_tagged().log(
            QString("Phone: the connection to %1 (%2) took %3 ms.").arg(host, address.toString()).arg(clock.elapsed()).toStdString()
        );
    }
    return true;
}

//  Connects to the agent: over TLS with its pinned certificate when it has one (agent 0.7.0, AIPlaysAll_PiTls.h),
//  plain otherwise. False: no connection, "why" (when given) says why.
bool connect_to_agent(QSslSocket& socket, const QString& host, int port, const QString& token, int timeout_msec, QString* why = nullptr){
    if (PhoneUsb::is_usb(host)){
        //  The phone on this computer's USB: the agent of this computer (AIPlaysAll_PhoneUsb), on 127.0.0.1.
        //  (Nothing goes over a network: no TLS.)
        QString usb_why;
        const int local = PhoneUsb::local_port(&usb_why);
        if (local <= 0){
            if (why != nullptr){
                *why = usb_why;
            }
            return false;
        }
        socket.connectToHost(QHostAddress(QHostAddress::LocalHost), (quint16)local);
        if (!socket.waitForConnected(timeout_msec)){
            if (why != nullptr){
                *why = "the agent of this computer on 127.0.0.1:" + QString::number(local) + ": " + socket.errorString();
            }
            return false;
        }
        return true;
    }
    if (keep_off_address(host)){
        log_kept_off("the phone on the network");
        if (why != nullptr){
            *why = "a test does not use the phone";
        }
        return false;
    }
    QString error;
    const bool ok = PiTls::connect(socket, host, port, token, timeout_msec,
        [&host](QTcpSocket& plain, int to, int msec){
            return connect_plain_to_agent(plain, host, to, msec);
        },
        error
    );
    if (!ok && why != nullptr){
        *why = error.isEmpty() ? socket.errorString() : error;
    }
    return ok;
}

}

//  ---- the H.264 picture that the MobileVideos of one agent share (agent 0.6.0)

namespace{

//  How long an open connection may be silent before it is made again. The phone
//  sends a picture only when its screen changes, so a connection that hangs
//  looks the same as a screen that stands still. After a busy screen (a game)
//  ten seconds of silence are odd. A screen that stands still is asked less and
//  less often: each time starts scrcpy's server on the phone again. (22 December
//  2026: always ten seconds, 130 times an hour for as long as the phone waited.)
class QuietLimit{
public:
    static constexpr qint64 SHORTEST_MSEC = 10 * 1000;
    static constexpr qint64 LONGEST_MSEC = 5 * 60 * 1000;
    //  A busy screen: this many pictures within this time.
    static constexpr size_t BUSY_PICTURES = 20;
    static constexpr qint64 BUSY_MSEC = 10 * 1000;

    //  For the test: a shortest limit that it does not have to wait for.
    static std::atomic<qint64>& shortest(){
        static std::atomic<qint64> msec{SHORTEST_MSEC};
        return msec;
    }

    qint64 limit() const{ return std::clamp(shortest() * m_times_as_long, shortest().load(), LONGEST_MSEC); }
    //  A picture came at "now" (milliseconds of a clock that only goes up).
    void picture(qint64 now){
        m_pictures.push_back(now);
        if (m_pictures.size() > BUSY_PICTURES){
            m_pictures.pop_front();
        }
        if (m_pictures.size() == BUSY_PICTURES && now - m_pictures.front() <= BUSY_MSEC){
            m_times_as_long = 1;
        }
    }
    //  The limit passed: the connection is made again.
    void passed(){
        if (limit() < LONGEST_MSEC){
            m_times_as_long *= 2;
        }
    }

private:
    qint64 m_times_as_long = 1;
    std::deque<qint64> m_pictures;
};

}

struct MobileH264Shared{
    //  scrcpy's max_fps: a picture whenever the screen changes, at most 30 a
    //  second (11 December 2026: 60 before; each one is unpacked here, about
    //  5% of a 6-core PC at 60, and the bot looks far less often than that).
    static constexpr int FPS = 30;
    static constexpr int STALL_MSEC = 10000;                       //  for the first picture of a connection
    static constexpr qint64 UNSUPPORTED_MSEC = 10 * 60 * 1000;     //  JPEG this long when it cannot be

    QString key;
    QString host;
    int port = 0;
    QString token;

    std::mutex guard;                               //  users, newest, newest_when
    std::vector<MobileVideo*> users;
    //  The newest picture while there is a connection (else null), for a user
    //  that joins: a screen that stands still does not send another one.
    std::shared_ptr<const PhoneFrame> newest;
    double newest_when = 0;
    QuietLimit quiet_limit;                         //  only the thread of run()
    std::atomic<bool> stop{false};
    PoolThread thread;

    static std::mutex& all_lock(){
        static std::mutex lock;
        return lock;
    }
    static std::map<QString, std::shared_ptr<MobileH264Shared>>& all(){
        static std::map<QString, std::shared_ptr<MobileH264Shared>> all;
        return all;
    }
    //  key -> (until when, why): an agent or a program that cannot give H.264.
    static std::map<QString, std::pair<qint64, QString>>& unsupported(){
        static std::map<QString, std::pair<qint64, QString>> unsupported;
        return unsupported;
    }

    static std::shared_ptr<MobileH264Shared> join(MobileVideo* user, QString& why){
        const QString key = user->m_host + ":" + QString::number(user->m_port) + "/" + user->m_token;
        std::shared_ptr<MobileH264Shared> shared;
        bool start = false;
        {
            std::lock_guard<std::mutex> lock(all_lock());
            const auto off = unsupported().find(key);
            if (off != unsupported().end() && QDateTime::currentMSecsSinceEpoch() < off->second.first){
                why = off->second.second;
                return nullptr;
            }
            auto& slot = all()[key];
            if (!slot){
                slot = std::make_shared<MobileH264Shared>();
                slot->key = key;
                slot->host = user->m_host;
                slot->port = user->m_port;
                slot->token = user->m_token;
                start = true;
            }
            shared = slot;
            std::lock_guard<std::mutex> users_lock(shared->guard);
            shared->users.push_back(user);
            //  (One that wants a wider picture gets it from the connection that is made again for it.)
            if (shared->newest && shared->newest->width() >= user->m_width){
                user->h264_picture(shared->newest, shared->newest_when);
            }
        }
        if (start){
            MobileH264Shared* self = shared.get();
            shared->thread = PoolThread([self]{ self->run(); });
        }
        return shared;
    }

    static void leave(const std::shared_ptr<MobileH264Shared>& shared, MobileVideo* user){
        bool last = false;
        {
            std::lock_guard<std::mutex> lock(all_lock());
            std::lock_guard<std::mutex> users_lock(shared->guard);
            shared->users.erase(std::remove(shared->users.begin(), shared->users.end(), user), shared->users.end());
            last = shared->users.empty();
            if (last){
                shared->stop = true;
                const auto it = all().find(shared->key);
                if (it != all().end() && it->second == shared){
                    all().erase(it);
                }
            }
        }
        if (last && shared->thread.joinable()){
            shared->thread.join();
        }
    }

    int widest(){
        std::lock_guard<std::mutex> lock(guard);
        int width = 0;
        for (MobileVideo* user : users){
            width = std::max(width, user->m_width);
        }
        return width;
    }
    //  The longest side of the phone's picture for each pixel of its width:
    //  2.5 until a picture says it (a phone that stands is about twice as
    //  high as wide). Only the thread of run() uses it.
    double longest_per_width = 2.5;
    int size_for(int width) const{
        //  The longest side asked of the phone, so that its picture is as wide
        //  as the widest user wants it. 11 December 2026: always 2.5 times the
        //  width, the Galaxy Z Fold3 (almost square) sent 1408 x 1760 for a
        //  picture of 704 x 880: four times the pixels to unpack, then
        //  scaled down (H.264 about 8% of a 6-core PC at 20 a second).
        const int size = (int)std::ceil(std::max(width, 80) * longest_per_width / 8.0) * 8;
        return std::clamp(size, 200, 2400);
    }

    void tell_error(const QString& error){
        std::lock_guard<std::mutex> lock(guard);
        newest.reset();
        for (MobileVideo* user : users){
            user->h264_error(error);
        }
    }
    void give_up(const QString& why){
        {
            std::lock_guard<std::mutex> lock(all_lock());
            unsupported()[key] = {QDateTime::currentMSecsSinceEpoch() + UNSUPPORTED_MSEC, why};
            const auto it = all().find(key);
            if (it != all().end() && it->second.get() == this){
                all().erase(it);
            }
        }
        global_logger_tagged().log(("Phone: the live picture stays JPEG (" + why + ").").toStdString());
        std::lock_guard<std::mutex> lock(guard);
        for (MobileVideo* user : users){
            {
                std::lock_guard<std::mutex> user_lock(user->m_lock);
                user->m_h264_off = true;
                user->m_h264_why = why;
                user->m_follows = false;
            }
            user->m_changed.notify_all();
        }
    }

    void run(){
        usage_name_thread("Phone picture in, H.264");
        bool tell = true;                           //  the line of a connection's first picture
        while (!stop){
            bool cannot = false;
            bool stood_still = false;
            const QString why = read_once(cannot, tell, stood_still);
            tell = !stood_still;
            if (stop){
                break;
            }
            if (cannot){
                give_up(why);
                return;
            }
            if (!why.isEmpty()){
                tell_error(why);
            }
            for (int c = 0; c < 20 && !stop; c++){
                QThread::msleep(50);
            }
        }
    }

    //  One connection, until it ends: why (empty: to be made again, and the picture that is there stays right until then).
    //  "cannot": the agent or this program cannot give H.264 at all.
    //  "tell": its first picture is told in the log.
    //  "stood_still": it was silent for so long (QuietLimit) that it is made again, to be sure that it still works.
    QString read_once(bool& cannot, bool tell, bool& stood_still){
        const int width = widest();
        const int size = size_for(width);
        QSslSocket socket;
        QString reach_error;
        if (!connect_to_agent(socket, host, port, token, 5000, &reach_error)){
            return cannot_reach(host, port, reach_error);
        }
        QElapsedTimer clock;
        clock.start();
        QByteArray head = "GET /v1/video.h264?fps=" + QByteArray::number(FPS) + "&size=" + QByteArray::number(size) + " HTTP/1.1\r\n";
        head += "Host: " + host.toUtf8() + ":" + QByteArray::number(port) + "\r\n";
        head += "Authorization: Bearer " + token.toUtf8() + "\r\n";
        head += "Connection: close\r\n\r\n";
        socket.write(head);
        if (!socket.waitForBytesWritten(5000)){
            return not_sent(socket, host, port);
        }

        ScrcpyH264Decoder decoder;
        QByteArray buffer;
        bool answered = false;
        QElapsedTimer quiet;
        quiet.start();
        qint64 first_msec = -1;
        //  What is said in the log every few minutes: how many pictures, how long each took to unpack.
        QElapsedTimer period;
        period.start();
        uint64_t period_pictures = 0;
        uint64_t period_bytes = 0;
        double period_msec = 0;
        double slowest = 0;
        //  The phone's picture is of another shape than was asked for: the
        //  connection is made again for the size that fits (once per shape).
        bool other_shape = false;
        while (!stop){
            if (decoder.graphics_lost()){
                //  (the graphics chip's driver was started again, say: the
                //  connection is made again, and the processor unpacks it)
                return QString();
            }
            if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(200)){
                const QByteArray got = socket.readAll();
                buffer += got;
                h264_counts().reads++;
                h264_counts().bytes += (uint64_t)got.size();
                period_bytes += (uint64_t)got.size();
                quiet.restart();
            }else if (socket.state() != QAbstractSocket::ConnectedState){
                buffer += socket.readAll();
                if (!answered && buffer.indexOf("\r\n\r\n") < 0){
                    return "the agent gave no picture (is it the AIPlaysAll agent on that port?)";
                }
                if (answered){
                    return "the stream of the picture ended";
                }
            }else if (first_msec < 0){
                if (quiet.elapsed() > STALL_MSEC){
                    return "no picture for ten seconds";
                }
            }else if (quiet.elapsed() > quiet_limit.limit()){
                quiet_limit.passed();
                stood_still = true;
                return QString();
            }

            if (!answered){
                const qsizetype split = buffer.indexOf("\r\n\r\n");
                if (split < 0){
                    continue;
                }
                const QList<QByteArray> status = buffer.left(buffer.indexOf("\r\n")).split(' ');
                if (status.size() < 2 || !status[0].startsWith("HTTP/")){
                    return "the answer is not HTTP (is it the AIPlaysAll agent on that port?)";
                }
                const int code = status[1].toInt();
                if (code != 200){
                    QByteArray rest = buffer.mid(split + 4);
                    QElapsedTimer wait;
                    wait.start();
                    while (socket.state() == QAbstractSocket::ConnectedState && wait.elapsed() < 3000){
                        socket.waitForReadyRead(200);
                        rest += socket.readAll();
                    }
                    rest += socket.readAll();
                    const QJsonObject object = QJsonDocument::fromJson(rest).object();
                    const QString said = object.contains("error") ? object.value("error").toString() : QString("the agent says %1").arg(code);
                    if (code == 404){
                        cannot = true;
                        return "the agent is older than 0.6.0";
                    }
                    if (code == 501){
                        cannot = true;
                    }
                    return said;
                }
                buffer.remove(0, split + 4);
                answered = true;
                QString error;
                if (!decoder.open(error)){
                    cannot = true;
                    return "this program cannot unpack H.264: " + error;
                }
            }
            if (buffer.isEmpty()){
                continue;
            }
            QString error;
            const QByteArray data = buffer;
            buffer.clear();
            bool ok = false;
            {
                UsageScope usage(UsagePart::PHONE_PICTURES);
                ok = decoder.feed(data.constData(), data.size(), [&](const std::shared_ptr<const PhoneFrame>& picture, double msec){
                    const double when = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
                    const QSize here = picture->size_at(width);     //  for the widest who looks
                    if (first_msec < 0){
                        first_msec = clock.elapsed();
                        if (tell){
                            global_logger_tagged().log(
                                QString("Phone: the live picture comes as H.264 (%1 x %2 from the phone, %3 x %4 here, up to %5 a second); "
                                        "the first picture came %6 ms after the request.")
                                    .arg(decoder.video_width()).arg(decoder.video_height())
                                    .arg(here.width()).arg(here.height()).arg(FPS).arg(first_msec).toStdString()
                            );
                        }
                    }
                    quiet_limit.picture((qint64)(when * 1000));
                    {
                        const double longest = (double)std::max(picture->width(), picture->height()) / picture->width();
                        if (std::abs(longest - longest_per_width) > 0.05 * longest_per_width){
                            const double before = longest_per_width;
                            longest_per_width = longest;
                            const int fits = size_for(width);
                            if (fits < size * 9 / 10 || fits > size){
                                other_shape = true;
                                global_logger_tagged().log(
                                    QString("Phone: the picture is %1 x %2 here (%3 times as long as wide, not %4): "
                                            "the phone is asked for %5 instead of %6 on its longest side.")
                                        .arg(here.width()).arg(here.height())
                                        .arg(longest, 0, 'f', 2).arg(before, 0, 'f', 2).arg(fits).arg(size).toStdString()
                                );
                            }
                        }
                    }
                    period_pictures++;
                    period_msec += msec;
                    h264_counts().pictures++;
                    h264_counts().unpack_usec += (uint64_t)(msec * 1000);
                    slowest = std::max(slowest, msec);
                    {
                        std::lock_guard<std::mutex> lock(guard);
                        newest = picture;
                        newest_when = when;
                        for (MobileVideo* user : users){
                            user->h264_picture(picture, when);
                        }
                    }
                    run_health_phone_frame();
                }, error);
            }
            h264_counts().packets = decoder.packets();
            if (!ok){
                return decoder.graphics_lost() ? QString() : error;
            }
            if (period.elapsed() >= 5 * 60 * 1000 && period_pictures > 0){
                global_logger_tagged().log(
                    QString("Phone: H.264 picture: %1 pictures in %2 s (%3 a second, %4 Mbit/s), unpacked in %5 ms on average (slowest %6 ms)%7.")
                        .arg((qulonglong)period_pictures).arg(period.elapsed() / 1000)
                        .arg(period_pictures * 1000.0 / std::max<qint64>(1, period.elapsed()), 0, 'f', 1)
                        .arg(period_bytes * 8.0 / 1000 / std::max<qint64>(1, period.elapsed()), 0, 'f', 1)
                        .arg(period_msec / period_pictures, 0, 'f', 1).arg(slowest, 0, 'f', 1)
                        .arg(decoder.on_graphics() ? ", on the graphics chip" : "").toStdString()
                );
                period.restart();
                period_pictures = 0;
                period_bytes = 0;
                period_msec = 0;
                slowest = 0;
            }
            //  A wider one came, or the picture has another shape: the phone is
            //  asked for the size that fits.
            if (other_shape || size_for(widest()) > size){
                return QString();
            }
        }
        return QString();
    }
};


MobileVideo::MobileVideo(const QString& host, int port, const QString& token, int fps, int width, bool pictures, bool h264)
    : m_host(host)
    , m_port(port)
    , m_token(token)
    , m_fps(fps)
    , m_width(width)
    , m_pictures(pictures)
    , m_h264(h264 && pictures)
{}

MobileVideo::~MobileVideo(){
    stop();
}

void MobileVideo::start(){
    if (m_thread.joinable()){
        return;
    }
    m_stop = false;
    m_thread = PoolThread([this]{
        run();
    });
}

void MobileVideo::stop(){
    {
        //  Under the lock: run_h264() waits for this without a time limit, and
        //  misses a notice that comes between its look at m_stop and its wait.
        std::lock_guard<std::mutex> lock(m_lock);
        m_stop = true;
    }
    m_changed.notify_all();
    if (m_thread.joinable()){
        m_thread.join();
    }
}

bool MobileVideo::latest(QImage& picture, quint64* serial, double* when) const{
    std::unique_lock<std::mutex> lock(m_lock);
    if (serial != nullptr){
        *serial = m_serial;
    }
    if (m_serial == 0 || !m_pictures){
        return false;
    }
    if (when != nullptr){
        *when = m_time;
    }
    return take_picture(lock, picture);
}

quint64 MobileVideo::newest(double* when) const{
    std::lock_guard<std::mutex> lock(m_lock);
    if (when != nullptr){
        *when = m_time;
    }
    return m_serial;
}

bool MobileVideo::take_picture(std::unique_lock<std::mutex>& lock, QImage& picture) const{
    if (!m_frame){
        picture = m_picture;
        return true;
    }
    //  The next pictures of the phone do not wait for the pixels of this one.
    const std::shared_ptr<const PhoneFrame> frame = m_frame;
    lock.unlock();
    picture = frame->picture(m_width);
    return !picture.isNull();
}

bool MobileVideo::wait_newer(QImage& picture, quint64 after, int msec, quint64* serial, double* when) const{
    std::unique_lock<std::mutex> lock(m_lock);
    const bool came = m_changed.wait_for(lock, std::chrono::milliseconds(msec), [&]{
        return m_serial > after || m_stop.load();
    });
    if (!came || m_serial <= after || !m_pictures){
        return false;
    }
    if (serial != nullptr){
        *serial = m_serial;
    }
    if (when != nullptr){
        *when = m_time;
    }
    return take_picture(lock, picture);
}

bool MobileVideo::wait_newer(quint64 after, int msec, quint64* serial, double* when) const{
    std::unique_lock<std::mutex> lock(m_lock);
    m_changed.wait_for(lock, std::chrono::milliseconds(msec), [&]{
        return m_serial > after || m_stop.load();
    });
    if (m_serial <= after){
        return false;
    }
    if (serial != nullptr){
        *serial = m_serial;
    }
    if (when != nullptr){
        *when = m_time;
    }
    return true;
}

bool MobileVideo::latest_jpeg(QByteArray& jpeg, quint64* serial) const{
    std::lock_guard<std::mutex> lock(m_lock);
    if (serial != nullptr){
        *serial = m_serial;
    }
    if (m_serial == 0){
        return false;
    }
    jpeg = m_jpeg;
    return true;
}

QString MobileVideo::error() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_error;
}

QString MobileVideo::source() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_source;
}

bool MobileVideo::follows_screen() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_follows;
}

bool MobileVideo::live(int msec) const{
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::lock_guard<std::mutex> lock(m_lock);
    return m_follows || (m_serial > 0 && now - m_time < (double)msec / 1000.0);
}

void MobileVideo::h264_picture(const std::shared_ptr<const PhoneFrame>& picture, double when){
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_frame = picture;
        m_serial++;
        m_time = when;
        m_follows = true;
        m_error.clear();
        m_source = "H.264";
    }
    m_changed.notify_all();
}

void MobileVideo::h264_error(const QString& error){
    std::lock_guard<std::mutex> lock(m_lock);
    m_follows = false;
    m_error = error;
}

bool MobileVideo::run_h264(QString& why){
    std::shared_ptr<MobileH264Shared> shared = MobileH264Shared::join(this, why);
    if (!shared){
        return false;
    }
    {
        std::unique_lock<std::mutex> lock(m_lock);
        m_changed.wait(lock, [&]{ return m_stop.load() || m_h264_off; });
        why = m_h264_why;
    }
    MobileH264Shared::leave(shared, this);
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_follows = false;
    }
    return m_stop.load();
}

void MobileVideo::run(){
    if (m_h264){
        QString why;
        if (run_h264(why)){
            return;
        }
        std::lock_guard<std::mutex> lock(m_lock);
        m_error.clear();
    }
    usage_name_thread(m_pictures ? "Phone picture in" : "Phone picture in, for OBS (JPEG only)");
    while (!m_stop){
        const QString why = read_stream();
        if (m_stop){
            break;
        }
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_error = why;
        }
        //  Connect again in a moment (a phone that was unplugged, an agent that was restarted).
        for (int c = 0; c < 20 && !m_stop; c++){
            QThread::msleep(50);
        }
    }
}

QString MobileVideo::read_stream(){
    constexpr int STALL_MSEC = 10000;
    constexpr qsizetype MAX_PICTURE = 8 * 1024 * 1024;

    QSslSocket socket;
    QString reach_error;
    if (!connect_to_agent(socket, m_host, m_port, m_token, 5000, &reach_error)){
        return cannot_reach(m_host, m_port, reach_error);
    }
    QByteArray head = "GET /v1/video?fps=" + QByteArray::number(m_fps) + "&width=" + QByteArray::number(m_width) + " HTTP/1.1\r\n";
    head += "Host: " + m_host.toUtf8() + ":" + QByteArray::number(m_port) + "\r\n";
    head += "Authorization: Bearer " + m_token.toUtf8() + "\r\n";
    head += "Connection: close\r\n\r\n";
    socket.write(head);
    if (!socket.waitForBytesWritten(5000)){
        return not_sent(socket, m_host, m_port);
    }

    QByteArray buffer;
    bool answered = false;
    QElapsedTimer quiet;
    quiet.start();
    while (!m_stop){
        if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(200)){
            buffer += socket.readAll();
            quiet.restart();
        }else if (socket.state() != QAbstractSocket::ConnectedState){
            buffer += socket.readAll();
            if (!answered){
                //  The agent said something and closed: an error (JSON), or nothing.
                const qsizetype split = buffer.indexOf("\r\n\r\n");
                if (split >= 0){
                    const QJsonObject object = QJsonDocument::fromJson(buffer.mid(split + 4)).object();
                    if (object.contains("error")){
                        return object.value("error").toString();
                    }
                }
                return "the agent gave no picture (is it the AIPlaysAll agent on that port?)";
            }
            return "the stream of the picture ended";
        }else if (quiet.elapsed() > STALL_MSEC){
            return "no picture for ten seconds";
        }

        if (!answered){
            const qsizetype split = buffer.indexOf("\r\n\r\n");
            if (split < 0){
                continue;
            }
            const QList<QByteArray> status = buffer.left(buffer.indexOf("\r\n")).split(' ');
            if (status.size() < 2 || !status[0].startsWith("HTTP/")){
                return "the answer is not HTTP (is it the AIPlaysAll agent on that port?)";
            }
            if (status[1].toInt() != 200){
                //  An error: its JSON follows, until the agent closes.
                QByteArray rest = buffer.mid(split + 4);
                QElapsedTimer wait;
                wait.start();
                while (socket.state() == QAbstractSocket::ConnectedState && wait.elapsed() < 3000){
                    socket.waitForReadyRead(200);
                    rest += socket.readAll();
                }
                rest += socket.readAll();
                const QJsonObject object = QJsonDocument::fromJson(rest).object();
                return object.contains("error") ? object.value("error").toString() : QString("the agent says %1").arg(status[1].toInt());
            }
            buffer.remove(0, split + 4);
            answered = true;
            {
                std::lock_guard<std::mutex> lock(m_lock);
                m_error.clear();
            }
        }

        //  The pictures that are complete in what came.
        for (;;){
            const qsizetype boundary = buffer.indexOf("--frame\r\n");
            if (boundary < 0){
                if (buffer.size() > 1024){
                    buffer = buffer.right(16);
                }
                break;
            }
            const qsizetype head_end = buffer.indexOf("\r\n\r\n", boundary);
            if (head_end < 0){
                break;
            }
            qsizetype length = -1;
            for (const QByteArray& line : buffer.mid(boundary, head_end - boundary).split('\n')){
                const QByteArray lower = line.trimmed().toLower();
                if (lower.startsWith("content-length:")){
                    length = lower.mid(QByteArray("content-length:").size()).trimmed().toLongLong();
                }
            }
            if (length <= 0 || length > MAX_PICTURE){
                return "the stream of the picture is not what the agent makes";
            }
            const qsizetype body = head_end + 4;
            if (buffer.size() < body + length){
                break;
            }
            const QByteArray jpeg = buffer.mid(body, length);
            buffer.remove(0, body + length);
            //  Without unpacking: a JPEG starts with FF D8 and ends with FF D9.
            const bool whole = jpeg.size() >= 4 &&
                (unsigned char)jpeg[0] == 0xff && (unsigned char)jpeg[1] == 0xd8 &&
                (unsigned char)jpeg[jpeg.size() - 2] == 0xff && (unsigned char)jpeg[jpeg.size() - 1] == 0xd9;
            QImage picture;
            if (m_pictures){
                UsageScope usage(UsagePart::PHONE_PICTURES);
                picture = QImage::fromData(jpeg, "JPEG");
            }
            if (m_pictures ? !picture.isNull() : whole){
                {
                    std::lock_guard<std::mutex> lock(m_lock);
                    m_frame.reset();
                    m_picture = picture;
                    m_jpeg = jpeg;
                    m_source = "JPEG";
                    m_serial++;
                    m_time = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
                }
                m_changed.notify_all();
                //  The phone's pictures a second of the run health (only a
                //  stream that unpacks them: the one for OBS passes the same on).
                if (m_pictures){
                    run_health_phone_frame();
                }
            }
        }
    }
    return QString();
}



MobileAudio::MobileAudio(const QString& host, int port, const QString& token)
    : m_host(host)
    , m_port(port)
    , m_token(token)
{}

MobileAudio::~MobileAudio(){
    stop();
}

std::shared_ptr<MobileAudio> MobileAudio::shared(const QString& host, int port, const QString& token){
    static std::mutex lock;
    static std::map<QString, std::weak_ptr<MobileAudio>> open;
    const QString key = host.trimmed().toLower() + ":" + QString::number(port) + ":" + token;
    std::lock_guard<std::mutex> guard(lock);
    for (auto it = open.begin(); it != open.end();){
        it = it->second.expired() ? open.erase(it) : std::next(it);
    }
    std::shared_ptr<MobileAudio> audio = open[key].lock();
    if (!audio){
        audio = std::make_shared<MobileAudio>(host, port, token);
        audio->start();
        open[key] = audio;
    }
    return audio;
}

void MobileAudio::start(){
    if (m_thread.joinable()){
        return;
    }
    m_stop = false;
    m_thread = PoolThread([this]{
        run();
    });
}

void MobileAudio::stop(){
    m_stop = true;
    if (m_thread.joinable()){
        m_thread.join();
    }
}

quint64 MobileAudio::total() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_total;
}

QByteArray MobileAudio::read_after(quint64& position) const{
    constexpr quint64 TENTH = (quint64)SAMPLE_RATE * BYTES_PER_FRAME / 10;
    std::lock_guard<std::mutex> lock(m_lock);
    const quint64 kept_from = m_total - (quint64)m_kept.size();
    if (position > m_total || position < kept_from){
        position = m_total >= TENTH ? m_total - TENTH : 0;
        position = std::max(position, kept_from);
        position -= position % BYTES_PER_FRAME;
    }
    QByteArray out = m_kept.mid((qsizetype)(position - kept_from));
    out.truncate(out.size() - out.size() % BYTES_PER_FRAME);
    position += (quint64)out.size();
    return out;
}

QString MobileAudio::error() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_error;
}

void MobileAudio::add(const QByteArray& data){
    constexpr qsizetype KEEP = (qsizetype)SAMPLE_RATE * BYTES_PER_FRAME;      //  one second
    std::lock_guard<std::mutex> lock(m_lock);
    m_kept += data;
    m_total += (quint64)data.size();
    if (m_kept.size() > KEEP){
        m_kept.remove(0, m_kept.size() - KEEP);
    }
}

void MobileAudio::run(){
    while (!m_stop){
        const QString why = read_stream();
        if (m_stop){
            break;
        }
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_error = why;
        }
        //  Again in five seconds (an agent without sound says so at once: not again and again).
        for (int c = 0; c < 100 && !m_stop; c++){
            QThread::msleep(50);
        }
    }
}

QString MobileAudio::read_stream(){
    constexpr int STALL_MSEC = 10000;
    QSslSocket socket;
    QString reach_error;
    if (!connect_to_agent(socket, m_host, m_port, m_token, 5000, &reach_error)){
        return cannot_reach(m_host, m_port, reach_error);
    }
    QByteArray head = "GET /v1/audio HTTP/1.1\r\n";
    head += "Host: " + m_host.toUtf8() + ":" + QByteArray::number(m_port) + "\r\n";
    head += "Authorization: Bearer " + m_token.toUtf8() + "\r\n";
    head += "Connection: close\r\n\r\n";
    socket.write(head);
    if (!socket.waitForBytesWritten(5000)){
        return not_sent(socket, m_host, m_port);
    }
    QByteArray buffer;
    bool answered = false;
    QElapsedTimer quiet;
    quiet.start();
    while (!m_stop){
        if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(200)){
            buffer += socket.readAll();
            quiet.restart();
        }else if (socket.state() != QAbstractSocket::ConnectedState){
            buffer += socket.readAll();
            if (!answered){
                const qsizetype split = buffer.indexOf("\r\n\r\n");
                const QList<QByteArray> status = buffer.left(buffer.indexOf("\r\n")).split(' ');
                if (status.size() >= 2 && status[1].toInt() == 404){
                    return "the agent has no sound (0.4.0 or newer has it)";
                }
                if (split >= 0){
                    const QJsonObject object = QJsonDocument::fromJson(buffer.mid(split + 4)).object();
                    if (object.contains("error")){
                        return object.value("error").toString();
                    }
                }
                return "the agent gave no sound";
            }
            return "the sound of the phone ended";
        }else if (quiet.elapsed() > STALL_MSEC){
            return "no sound for ten seconds";
        }
        if (!answered){
            const qsizetype split = buffer.indexOf("\r\n\r\n");
            if (split < 0){
                continue;
            }
            const QList<QByteArray> status = buffer.left(buffer.indexOf("\r\n")).split(' ');
            if (status.size() < 2 || !status[0].startsWith("HTTP/")){
                return "the answer is not HTTP (is it the AIPlaysAll agent on that port?)";
            }
            if (status[1].toInt() != 200){
                if (status[1].toInt() == 404){
                    return "the agent has no sound (0.4.0 or newer has it)";
                }
                //  An error: its JSON follows, until the agent closes.
                QByteArray rest = buffer.mid(split + 4);
                QElapsedTimer wait;
                wait.start();
                while (socket.state() == QAbstractSocket::ConnectedState && wait.elapsed() < 3000){
                    socket.waitForReadyRead(200);
                    rest += socket.readAll();
                }
                rest += socket.readAll();
                const QJsonObject object = QJsonDocument::fromJson(rest).object();
                return object.contains("error") ? object.value("error").toString() : QString("the agent says %1").arg(status[1].toInt());
            }
            buffer.remove(0, split + 4);
            answered = true;
            std::lock_guard<std::mutex> lock(m_lock);
            m_error.clear();
        }
        if (!buffer.isEmpty()){
            add(buffer);
            buffer.clear();
        }
    }
    return QString();
}

namespace{

const char* const TOKEN_FILE = "AIPlaysAll-Mobile-Token.json";

//  The store of the token: the one file, one key. Made when it is needed, so
//  what another installation saved is read, not what was there at the start.
Assistant::SecretStore make_token_store(){
    return Assistant::SecretStore(QString::fromStdString(SETTINGS_PATH()) + TOKEN_FILE);
}

}

QString mobile_token(){
    return make_token_store().get(Assistant::Secret::MOBILE_TOKEN);
}
bool set_mobile_token(const QString& token, QString& error){
    Assistant::SecretStore store = make_token_store();
    return store.set(Assistant::Secret::MOBILE_TOKEN, token, error);
}

namespace{
//  "error" in small letters. The phone asks "Allow USB debugging?" ("still authorizing": it was asked a moment ago).
bool asks_permission(const QString& error){
    return error.contains("unauthorized") || error.contains("still authorizing");
}
bool no_phone_found(const QString& error){
    return error.contains("no devices") || error.contains("device not found") || (error.contains("not found") && error.contains("device"));
}
}

//  The steps of what to do, one a line: the setup numbers them (the phone is on this computer's USB).
QString mobile_advice(const QString& error, bool plugged_in){
    const QString e = error.toLower();
    if (asks_permission(e)){
        return tr_ui("Unlock the phone and look at its screen.") + "\n"
             + tr_ui("It asks 'Allow USB debugging?': tick 'Always allow from this computer' and tap Allow.") + "\n"
             + tr_ui("No question on the phone? In the Developer options, tap 'Revoke USB debugging authorizations', then unplug the phone and plug it in again.") + "\n"
             + tr_ui("Press Test the connection again.");
    }
    if (e.contains("more than one")){
        return tr_ui("Unplug the other phones and tablets, and close Android emulators.") + "\n"
             + tr_ui("Press Test the connection again.");
    }
    if (no_phone_found(e) && plugged_in){
        //  The cable is fine: the phone keeps adb out.
        return tr_ui("Unlock the phone and look at its screen.") + "\n"
             + tr_ui("It asks 'Allow USB debugging?': tick 'Always allow from this computer' and tap Allow.") + "\n"
             + tr_ui("On the phone, turn on USB debugging in the Developer options.") + "\n"
             + tr_ui("Is USB debugging greyed out on a Samsung? First turn off Auto Blocker in Settings > Security and privacy.") + "\n"
             + tr_ui("Unplug the phone and plug it in again.") + "\n"
             + tr_ui("Press Test the connection again.");
    }
    if (no_phone_found(e)){
        return tr_ui("Plug the phone into this computer with a USB cable that carries data (not a charging-only cable).") + "\n"
             + tr_ui("Plug it straight into a USB port of the computer, not into a charger or the charging port of a dock: those only give power.") + "\n"
             + tr_ui("On the phone, turn on USB debugging in the Developer options.") + "\n"
             + tr_ui("Is USB debugging greyed out on a Samsung? First turn off Auto Blocker in Settings > Security and privacy.") + "\n"
             + tr_ui("Does the phone ask what the USB connection is for? Pick 'Transferring files'.") + "\n"
             + tr_ui("Still not found on Windows? Install the USB driver of the phone's maker (for a Samsung: the Samsung Android USB Driver), then plug the phone in again.") + "\n"
             + tr_ui("Press Test the connection again.");
    }
    if (phone_refuses_touches(error)){
        return tr_ui("On a Xiaomi, Redmi or POCO: turn on 'USB debugging (Security settings)' in the Developer options too.") + "\n"
             + tr_ui("On an OPPO, realme or OnePlus: turn on 'Disable permission monitoring' in the Developer options (on newer phones: 'Disable system optimization').") + "\n"
             + tr_ui("Start the phone again, then press Test the connection again.");
    }
    return tr_ui("Unplug the phone and plug it in again.") + "\n"
         + tr_ui("Unlock its screen, then press Test the connection again.");
}

bool phone_refuses_touches(const QString& error){
    return error.contains("refuses touches from this computer");
}

//  What went wrong, in one line of plain words: adb's own talk ("$ADB_VENDOR_KEYS is not set ...") is left out.
QString mobile_problem(const QString& error, bool plugged_in){
    const QString e = error.toLower();
    if (asks_permission(e) || (no_phone_found(e) && plugged_in)){
        return tr_ui("the phone has not allowed this computer yet");
    }
    if (e.contains("more than one")){
        return tr_ui("more than one phone is plugged into this computer");
    }
    if (no_phone_found(e)){
        return tr_ui("no phone is found on the USB of this computer");
    }
    if (e.contains("offline")){
        return tr_ui("the phone does not answer");
    }
    if (phone_refuses_touches(error)){
        return tr_ui("the phone refuses touches from this computer");
    }
    for (const QString& line : error.split('\n')){
        QString one = line.trimmed();
        if (!one.isEmpty()){
            while (one.endsWith('.')){
                one.chop(1);
            }
            return one;
        }
    }
    return error.trimmed();
}

QString phone_permission_advice(){
    return tr_ui(
        "Unlock the phone and look at its screen. After a restart of this computer it can ask for your permission again: tap Allow, and tick "
        "'Always allow from this computer' if it is there. Does it ask nothing? Unplug the phone, plug it in again, and check that USB debugging is on."
    );
}
QString phone_permission_text(const QString& error, bool plugged_in){
    const QString e = error.toLower();
    if (!asks_permission(e) && !no_phone_found(e) && !e.contains("device offline")){
        return QString();
    }
    QString problem = mobile_problem(error, plugged_in);
    problem[0] = problem[0].toUpper();
    return problem + ".\n\n" + phone_permission_advice();
}
bool phone_waits_for_person(const QString& text){
    return text.contains(phone_permission_advice());
}

//  The test of the setup for the address "usb": the agent of this computer is started (adb and scrcpy's
//  server are downloaded the first time), then it is asked for the phone. No token typed: the one of that agent.
bool check_usb_phone(const QString& token, QString& message){
    QString why;
    if (PhoneUsb::local_port(&why, true) <= 0){
        message = tr_ui("AIPlaysAll could not start its connection to the phone: %1.").arg(why.isEmpty() ? QString("unknown") : why);
        message += "\n" + tr_ui("Check the internet connection: the first time, AIPlaysAll downloads adb (about 12 MB) and scrcpy's server.");
        message += "\n" + tr_ui("Or download adb yourself in the browser: %1").arg(PhoneUsb::download_url());
        message += "\n" + tr_ui("Then press 'Choose adb or its zip' and pick that zip (or leave it in the Downloads folder).");
        message += "\n" + tr_ui("Press Test the connection again.");
        return false;
    }
    const QString used = token.trimmed().isEmpty() ? PhoneUsb::agent_token() : token.trimmed();
    const MobileAgent agent(QString::fromLatin1(PhoneUsb::USB_HOST), 0, used, 15000);
    MobileInfo info;
    QString error;
    if (!agent.info(info, &error)){
        const bool plugged_in = phone_plugged_in();
        message = tr_ui("No phone: %1.").arg(mobile_problem(error, plugged_in));
        message += "\n" + mobile_advice(error, plugged_in);
        return false;
    }
    QString phone = info.model.isEmpty() ? tr_ui("a phone") : info.model;
    if (!info.android.isEmpty()){
        phone += ", Android " + info.android;
    }
    if (info.width > 0 && info.height > 0){
        phone += QString(", %1 x %2").arg(info.width).arg(info.height);
    }
    //  A key that means nothing: does its Android take touches from this computer? (Any other answer says nothing about that.)
    if (!agent.keycode(0, &error) && phone_refuses_touches(error)){
        message = tr_ui("Connected to %1 over USB, but it refuses touches from this computer.").arg(phone);
        message += "\n" + mobile_advice(error);
        return false;
    }
    message = tr_ui("Connected to %1 over USB.").arg(phone);
    return true;
}

bool check_mobile(const QString& host, int port, const QString& token, QString& message, QString* found){
    //  The phone is on this computer's USB (since 12 December 2026, the only way): the agent is AIPlaysAll itself.
    (void)host;
    (void)port;
    (void)found;
    return check_usb_phone(token, message);
}


MobileAgent::MobileAgent(const QString& host, int port, const QString& token, int timeout_msec)
    : m_host(host)
    , m_port(port)
    , m_token(token)
    , m_timeout(timeout_msec)
{}

//  ---- does the phone still answer?

namespace{
//  s: a failure that comes longer after the one before it says nothing about the time between them.
const double CONTACT_GAP = 120;

double contact_now(){
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

//  An answer to this says that the phone is there. The agent answers these without the phone: its version, the record of the display,
//  the start of the game (that goes on by itself) and touch events (what the phone said of them is in the answer).
bool asks_the_phone(const QString& path){
    for (const char* own : {"/v1/ping", "/v1/display", "/v1/app", "/v1/touch"}){
        if (path.startsWith(QLatin1String(own))){
            return false;
        }
    }
    return true;
}
//  Touches, keys and text: what Android can refuse.
bool touches_the_phone(const QString& path){
    for (const char* own : {"/v1/tap", "/v1/swipe", "/v1/key", "/v1/text", "/v1/touch", "/v1/wake"}){
        if (path.startsWith(QLatin1String(own))){
            return true;
        }
    }
    return false;
}
}

void MobileContact::answered(double now){
    std::lock_guard<std::mutex> lock(m_lock);
    m_since.reset();
    m_last = now;
    m_why.clear();
}

void MobileContact::failed(double now, const QString& why){
    std::lock_guard<std::mutex> lock(m_lock);
    if (!m_since.has_value() || now - m_last > CONTACT_GAP){
        m_since = now;
    }
    m_last = now;
    m_why = why;
}

void MobileContact::start_anew(){
    std::lock_guard<std::mutex> lock(m_lock);
    m_since.reset();
    m_why.clear();
}

std::optional<double> MobileContact::gone_for() const{
    std::lock_guard<std::mutex> lock(m_lock);
    if (!m_since.has_value()){
        return std::nullopt;
    }
    return m_last - *m_since;
}

QString MobileContact::why() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_why;
}

void MobileContact::touched(){
    std::lock_guard<std::mutex> lock(m_lock);
    m_refusals = 0;
    m_refused_why.clear();
}

void MobileContact::refused(const QString& why){
    std::lock_guard<std::mutex> lock(m_lock);
    m_refusals++;
    m_refused_why = why;
}

int MobileContact::refusals() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_refusals;
}

QString MobileContact::refused_why() const{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_refused_why;
}

bool MobileAgent::request(const char* method, const QString& path, const QByteArray& body, Reply& reply, QString* error) const{
    QString why;
    const bool ok = ask(method, path, body, reply, why);
    if (m_contact){
        if (ok){
            if (asks_the_phone(path)){
                m_contact->answered(contact_now());
            }
            if (touches_the_phone(path)){
                m_contact->touched();
            }
        }else if (reply.status == 403){
            m_contact->answered(contact_now());
            m_contact->refused(why);
        }else if (reply.status == 0 || reply.status == 502){
            //  (no answer at all, or adb could not do it; any other answer is about the question, not about the phone)
            m_contact->failed(contact_now(), why);
        }
    }
    if (!ok && error != nullptr){
        *error = why;
    }
    return ok;
}

//  One request, one answer, on a connection of its own: the agent closes it
//  when the answer is complete.
bool MobileAgent::ask(const char* method, const QString& path, const QByteArray& body, Reply& reply, QString& error) const{
    auto fail = [&](const QString& why){
        error = why;
        return false;
    };

    QSslSocket socket;
    QString reach_error;
    if (!connect_to_agent(socket, m_host, m_port, m_token, m_timeout, &reach_error)){
        return fail(cannot_reach(m_host, m_port, reach_error));
    }
    QByteArray head;
    head += QByteArray(method) + " " + path.toUtf8() + " HTTP/1.1\r\n";
    head += "Host: " + m_host.toUtf8() + ":" + QByteArray::number(m_port) + "\r\n";
    head += "Authorization: Bearer " + m_token.toUtf8() + "\r\n";
    head += "Content-Type: application/json\r\n";
    head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    head += "Connection: close\r\n\r\n";
    socket.write(head + body);
    if (!socket.waitForBytesWritten(m_timeout)){
        return fail(not_sent(socket, m_host, m_port));
    }

    QByteArray data;
    QElapsedTimer clock;
    clock.start();
    for (;;){
        data += socket.readAll();
        if (socket.state() != QAbstractSocket::ConnectedState){
            data += socket.readAll();
            break;
        }
        const qint64 left = m_timeout - clock.elapsed();
        if (left <= 0 || !socket.waitForReadyRead((int)left)){
            data += socket.readAll();
            if (socket.state() == QAbstractSocket::ConnectedState){
                return fail("the agent did not answer in time");
            }
            break;
        }
    }

    const qsizetype split = data.indexOf("\r\n\r\n");
    if (split < 0){
        return fail("the agent gave no answer (is it the AIPlaysAll agent on that port?)");
    }
    const QList<QByteArray> lines = data.left(split).split('\n');
    const QList<QByteArray> status = lines.isEmpty() ? QList<QByteArray>() : lines.front().trimmed().split(' ');
    if (status.size() < 2 || !status[0].startsWith("HTTP/")){
        return fail("the answer is not HTTP (is it the AIPlaysAll agent on that port?)");
    }
    reply.status = status[1].toInt();
    reply.body = data.mid(split + 4);
    for (const QByteArray& line : lines){
        const QByteArray lower = line.trimmed().toLower();
        if (lower.startsWith("content-length:")){
            const int length = lower.mid(QByteArray("content-length:").size()).trimmed().toInt();
            if (length != reply.body.size()){
                return fail("the answer of the agent was cut short");
            }
        }
    }
    if (reply.status != 200){
        QString why = QString("the agent says %1").arg(reply.status);
        const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
        if (object.contains("error")){
            why = object.value("error").toString();
        }
        return fail(why);
    }
    return true;
}

bool MobileAgent::post(const QString& path, const QByteArray& body, QString* error) const{
    Reply reply;
    return request("POST", path, body, reply, error);
}

bool MobileAgent::ping(QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/ping", QByteArray(), reply, error)){
        return false;
    }
    return QJsonDocument::fromJson(reply.body).object().value("ok").toBool();
}

namespace{
std::mutex& last_seen_lock(){
    static std::mutex lock;
    return lock;
}
MobileSeen& last_seen(){
    static MobileSeen seen;
    return seen;
}
}

bool MobileAgent::info(MobileInfo& result, QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/info", QByteArray(), reply, error)){
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
    result.model = object.value("model").toString();
    result.android = object.value("android").toString();
    result.width = object.value("width").toInt();
    result.height = object.value("height").toInt();
    result.version = object.value("version").toString();
    result.features.clear();
    for (const QJsonValue& value : object.value("features").toArray()){
        result.features << value.toString();
    }
    result.video_source = object.value("video_source").toString();
    {
        std::lock_guard<std::mutex> guard(last_seen_lock());
        MobileSeen& seen = last_seen();
        seen.info = result;
        seen.where = m_host + ":" + QString::number(m_port);
        seen.msec = QDateTime::currentMSecsSinceEpoch();
    }
    return true;
}

bool last_mobile_info(MobileSeen& seen){
    std::lock_guard<std::mutex> guard(last_seen_lock());
    if (last_seen().msec == 0){
        return false;
    }
    seen = last_seen();
    return true;
}

bool MobileAgent::screen(QImage& picture, QString* error) const{
    Reply reply;
    //  A JPEG from agent 0.5.3 on (the phone makes no PNG and a quarter of the bytes go over the network);
    //  an older agent leaves out the question and gives the PNG.
    if (!request("GET", "/v1/screen?format=jpeg", QByteArray(), reply, error)){
        return false;
    }
    const QByteArray& body = reply.body;
    const bool jpeg = body.startsWith("\xff\xd8");
    picture = QImage::fromData(body, jpeg ? "JPG" : "PNG");
    if (picture.isNull()){
        if (error != nullptr){
            //  What came, so that a report says why: the kind, the size, and whether its end is there.
            QString what;
            if (jpeg){
                what = body.endsWith("\xff\xd9") ? "JPEG" : "JPEG without its end";
            }else if (body.startsWith("\x89PNG")){
                what = body.right(12).startsWith(QByteArray("\0\0\0\0IEND", 8)) ? "PNG" : "PNG without its end";
            }else{
                what = "neither JPEG nor PNG";
            }
            *error = QString("the picture of the phone could not be read (%1, %2 bytes)").arg(what).arg(body.size());
        }
        return false;
    }
    return true;
}

bool MobileAgent::tap(int x, int y, int ms, QString* error) const{
    return touch("press", x, y, ms, error);
}

bool MobileAgent::touch(const QString& kind, int x, int y, int ms, QString* error) const{
    QJsonObject body;
    body["x"] = x;
    body["y"] = y;
    body["ms"] = ms;
    if (kind != "press"){
        body["kind"] = kind;                    //  (an agent from before "kind" takes every touch for a press)
    }
    return post("/v1/tap", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::swipe(int x1, int y1, int x2, int y2, int ms, QString* error) const{
    QJsonObject body;
    body["x1"] = x1;
    body["y1"] = y1;
    body["x2"] = x2;
    body["y2"] = y2;
    body["ms"] = ms;
    return post("/v1/swipe", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::swipes(const std::vector<MobileStroke>& strokes, QString* error) const{
    QJsonArray list;
    for (const MobileStroke& stroke : strokes){
        list.append(QJsonArray{stroke.x1, stroke.y1, stroke.x2, stroke.y2, stroke.ms});
    }
    QJsonObject body;
    body["strokes"] = list;
    return post("/v1/swipes", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::key(const QString& name, QString* error) const{
    QJsonObject body;
    body["key"] = name;
    return post("/v1/key", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}
bool MobileAgent::keycode(int code, QString* error) const{
    QJsonObject body;
    body["keycode"] = code;
    return post("/v1/key", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::text(const QString& typed, QString* error) const{
    QJsonObject body;
    body["text"] = typed;
    return post("/v1/text", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::wake(QString* error) const{
    return post("/v1/wake", "{}", error);
}

bool MobileAgent::ping_version(QString& version, QStringList& features, QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/ping", QByteArray(), reply, error)){
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
    if (!object.value("ok").toBool()){
        if (error != nullptr){
            *error = "the answer is not one of the agent of AIPlaysAll";
        }
        return false;
    }
    //  The very first agent (0.1.0) did not say its version.
    version = object.value("version").toString();
    if (version.isEmpty()){
        version = "0.1.0";
    }
    features.clear();
    for (const QJsonValue& value : object.value("features").toArray()){
        features << value.toString();
    }
    return true;
}

bool older_agent(const QString& version, const QString& than){
    const QStringList a = version.split('.');
    const QStringList b = than.split('.');
    for (qsizetype c = 0; c < std::max(a.size(), b.size()); c++){
        const int x = c < a.size() ? a[c].toInt() : 0;
        const int y = c < b.size() ? b[c].toInt() : 0;
        if (x != y){
            return x < y;
        }
    }
    return false;
}

bool MobileAgent::touch(const std::vector<MobileTouch>& events, QString& out, QString* error) const{
    QJsonArray list;
    for (const MobileTouch& event : events){
        list.append(QJsonArray{event.action, event.x, event.y});
    }
    QJsonObject body;
    body["events"] = list;
    Reply reply;
    if (!request("POST", "/v1/touch", QJsonDocument(body).toJson(QJsonDocument::Compact), reply, error)){
        return false;
    }
    out = QJsonDocument::fromJson(reply.body).object().value("out").toString();
    return true;
}

bool MobileAgent::app(const char* action, const QString& package, Reply& reply, QString* error) const{
    QJsonObject body;
    body["action"] = QString::fromLatin1(action);
    body["package"] = package;
    return request("POST", "/v1/app", QJsonDocument(body).toJson(QJsonDocument::Compact), reply, error);
}

bool MobileAgent::app_stop(const QString& package, QString* error) const{
    Reply reply;
    return app("stop", package, reply, error);
}

bool MobileAgent::app_start(const QString& package, QString* error) const{
    Reply reply;
    return app("start", package, reply, error);
}

bool MobileAgent::app_state(const QString& package, MobileLaunch& launch, QString* error) const{
    Reply reply;
    if (!app("state", package, reply, error)){
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
    launch.running = object.value("running").toBool();
    launch.code = object.value("code").toInt();
    launch.error = object.value("error").toString();
    return true;
}

bool MobileAgent::app_end(const QString& package, QString* error) const{
    Reply reply;
    return app("end", package, reply, error);
}

bool MobileAgent::app_list(QStringList& packages, QString* error) const{
    return app_packages("list", packages, error);
}

bool MobileAgent::app_games(QStringList& packages, QString* error) const{
    return app_packages("games", packages, error);
}

bool MobileAgent::app_packages(const char* action, QStringList& packages, QString* error) const{
    QJsonObject body;
    body["action"] = QString::fromLatin1(action);
    Reply reply;
    if (!request("POST", "/v1/app", QJsonDocument(body).toJson(QJsonDocument::Compact), reply, error)){
        return false;
    }
    packages.clear();
    for (const QJsonValue& one : QJsonDocument::fromJson(reply.body).object().value("packages").toArray()){
        packages << one.toString();
    }
    return true;
}

bool MobileAgent::heat(std::optional<double>& phone, QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/heat", QByteArray(), reply, error)){
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
    const auto number = [&](const char* key) -> std::optional<double>{
        const QJsonValue value = object.value(QLatin1String(key));
        return value.isDouble() ? std::optional<double>(value.toDouble()) : std::nullopt;
    };
    phone = number("phone");
    return true;
}

namespace{
//  What /v1/power said under the key: a true or false, or an error when it said something else.
bool power_value(const QByteArray& body, const QString& key, bool& value, QString* error){
    const QJsonValue found = QJsonDocument::fromJson(body).object().value(key);
    if (!found.isBool()){
        if (error != nullptr){
            *error = "the agent did not say whether the phone is " + key;
        }
        return false;
    }
    value = found.toBool();
    return true;
}
}

bool MobileAgent::power_awake(bool& awake, QString* error) const{
    Reply reply;
    return request("GET", "/v1/power?only=awake", QByteArray(), reply, error) && power_value(reply.body, "awake", awake, error);
}

bool MobileAgent::power_locked(bool& locked, QString* error) const{
    Reply reply;
    return request("GET", "/v1/power?only=locked", QByteArray(), reply, error) && power_value(reply.body, "locked", locked, error);
}

bool MobileAgent::power_front(QStringList& focus, QStringList& app, QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/power?only=front", QByteArray(), reply, error)){
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
    if (!object.value("focus").isArray() || !object.value("app").isArray()){
        if (error != nullptr){
            *error = "the agent did not say what is in front";
        }
        return false;
    }
    focus = object.value("focus").toVariant().toStringList();
    app = object.value("app").toVariant().toStringList();
    return true;
}

bool MobileAgent::unlock(QString* error) const{
    return post("/v1/unlock", "{}", error);
}

bool MobileAgent::display_wm(QString& text, QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/display?only=wm", QByteArray(), reply, error)){
        return false;
    }
    const QJsonValue found = QJsonDocument::fromJson(reply.body).object().value("wm");
    if (!found.isString()){
        if (error != nullptr){
            *error = "the agent did not say what the display size is";
        }
        return false;
    }
    text = found.toString();
    return true;
}

bool MobileAgent::display_files(MobileDisplayFiles& files, QString* error) const{
    Reply reply;
    if (!request("GET", "/v1/display?only=files", QByteArray(), reply, error)){
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(reply.body).object();
    const QJsonObject paths = object.value("paths").toObject();
    files = MobileDisplayFiles();
    if (object.value("record").isString()){
        files.record = object.value("record").toString();
    }
    files.allow = object.value("allow").toBool();
    files.no_adapt = object.value("no_adapt").toBool();
    files.record_path = paths.value("record").toString();
    files.allow_path = paths.value("allow").toString();
    files.no_adapt_path = paths.value("no_adapt").toString();
    return true;
}

bool MobileAgent::display_record(const QJsonObject& record, QString* error) const{
    QJsonObject body = record;
    body["action"] = "record";
    return post("/v1/display", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::display_size(const QString& size, QString* error) const{
    QJsonObject body;
    body["action"] = "size";
    body["size"] = size;
    return post("/v1/display", QJsonDocument(body).toJson(QJsonDocument::Compact), error);
}

bool MobileAgent::display_reset(QString* error) const{
    return post("/v1/display", "{\"action\":\"reset\"}", error);
}

bool MobileAgent::display_forget(QString* error) const{
    return post("/v1/display", "{\"action\":\"forget\"}", error);
}

const QStringList& mobile_model_files(){
    static const QStringList files{
        "model_classifier_screen_v5.onnx", "model_detector_map_v2.onnx", "model_detector_clickable_v2.onnx",
        "model_detector_encounter.onnx", "predictor.onnx", "model_detector_map_v2_anchors.f32",
        "model_detector_clickable_v2_anchors.f32", "model_detector_encounter_anchors.f32",
    };
    return files;
}

const char* const MOBILE_MODELS_RELEASE = "https://api.github.com/repos/MajorLOL/AIPlaysAll/releases/tags/go-models-1";

bool download_mobile_models(
    const QString& folder, QString& message, const std::function<bool()>& stop, const QString& release
){
    QStringList missing;
    for (const QString& name : mobile_model_files()){
        if (QFileInfo(folder + "/" + name).size() <= 0){
            missing << name;
        }
    }
    if (missing.isEmpty()){
        message = "The models are in " + folder + ".";
        return true;
    }
    const QString source = release.isEmpty() ? QString(MOBILE_MODELS_RELEASE) : release;
    QByteArray json;
    QString error;
    if (!PhoneUsb::download_file(source, "the list of the models", json, error)){
        message = "The list of the models could not be read from GitHub (" + error + "). Without internet: put the eight files of "
            "https://github.com/MajorLOL/AIPlaysAll/releases/tag/go-models-1 into " + folder + " by hand.";
        return false;
    }
    //  Name -> (where, SHA-256), from the assets of the release.
    static const QRegularExpression digest_pattern("^sha256:([0-9a-fA-F]{64})$");
    std::map<QString, std::pair<QString, QByteArray>> assets;
    for (const QJsonValue& value : QJsonDocument::fromJson(json).object().value("assets").toArray()){
        const QJsonObject asset = value.toObject();
        const QRegularExpressionMatch digest = digest_pattern.match(asset.value("digest").toString());
        if (digest.hasMatch()){
            assets[asset.value("name").toString()] = {asset.value("browser_download_url").toString(), digest.captured(1).toLower().toLatin1()};
        }
    }
    QDir().mkpath(folder);
    qint64 bytes = 0;
    for (const QString& name : missing){
        if (stop && stop()){
            message = "The download of the models was stopped.";
            return false;
        }
        const auto asset = assets.find(name);
        if (asset == assets.end() || asset->second.first.isEmpty()){
            message = "The models on GitHub do not have " + name + " (with its SHA-256): see " + source + ".";
            return false;
        }
        QByteArray data;
        if (!PhoneUsb::download_file(asset->second.first, "the model " + name, data, error)){
            message = "The model " + name + " could not be downloaded: " + error;
            return false;
        }
        const QByteArray sha256 = QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
        if (sha256 != asset->second.second){
            message = "The model " + name + " that was downloaded is not the one GitHub names (SHA-256 " + QString::fromLatin1(sha256) +
                "): it is not used. A proxy or virus scanner may have changed it.";
            return false;
        }
        const QString path = folder + "/" + name;
        QFile file(path + ".part");
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()){
            message = "The model " + name + " could not be written in " + folder + ".";
            return false;
        }
        file.close();
        QFile::remove(path);
        if (!QFile::rename(path + ".part", path)){
            message = "The model " + name + " could not be put in " + folder + ".";
            return false;
        }
        bytes += data.size();
    }
    message = QString("The models (%1, %2 MB) were downloaded from GitHub into %3.")
        .arg(missing.size()).arg((bytes + 512 * 1024) / (1024 * 1024)).arg(folder);
    return true;
}


//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

namespace{

//  Removes a file that the fake adb may be reading.  Windows refuses that as long as somebody has the file open: then once more a moment later.
void take_away(const QString& path){
    for (int c = 0; c < 500 && !QFile::remove(path) && QFile::exists(path); c++){
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

QStringList read_lines(const QString& path){
    QFile file(path);
    QStringList lines;
    if (file.open(QIODevice::ReadOnly)){
        const QString all = QString::fromUtf8(file.readAll());
        for (const QString& line : all.split('\n')){
            if (!line.trimmed().isEmpty()){
                lines << line.trimmed();
            }
        }
    }
    return lines;
}

//  The agent of a phone whose screen stands still: each connection to
//  /v1/video.h264 gets the first pictures of a file (plain H.264 with a
//  delimiter before each picture, see Mobile/agent/fake_h264.py), and then
//  nothing for as long as it stays open.
class StillPhone{
public:
    static constexpr int PICTURES = 3;

    explicit StillPhone(const QByteArray& file)
        : m_stream(as_scrcpy(file))
    {
        std::promise<int> port;
        std::future<int> listening = port.get_future();
        m_thread = PoolThread([this, &port]{ run(port); });
        m_port = listening.get();
    }
    ~StillPhone(){
        unplug();
    }
    //  Its connections end, and nobody answers any more.
    void unplug(){
        m_stop = true;
        if (m_thread.joinable()){
            m_thread.join();
        }
    }
    int port() const{ return m_port; }
    //  How often scrcpy's server would have been started on the phone.
    int connections() const{ return m_connections; }
    //  The first pictures of the file as scrcpy's server sends them.
    static QByteArray as_scrcpy(const QByteArray& file, int most = PICTURES){
        return make_scrcpy(file, most);
    }

private:
    static void add_packet(QByteArray& out, uint64_t flags, const QByteArray& data){
        for (int shift = 56; shift >= 0; shift -= 8){
            out += (char)(flags >> shift);
        }
        for (int shift = 24; shift >= 0; shift -= 8){
            out += (char)((uint32_t)data.size() >> shift);
        }
        out += data;
    }
    static QByteArray make_scrcpy(const QByteArray& file, int most){
        static const QByteArray START("\0\0\0\1", 4);
        //  The codec, and that a video of 432 x 540 starts.
        QByteArray out = QByteArray("h264") + QByteArray("\x80\0\0\0\0\0\1\xb0\0\0\2\x1c", 12);
        QByteArray config;
        QByteArray picture;
        bool key = false;
        int pictures = 0;
        const auto finish = [&]{
            if (!config.isEmpty()){
                add_packet(out, uint64_t(1) << 62, config);
            }
            if (!picture.isEmpty()){
                add_packet(out, (uint64_t)(pictures * 33333) | (key ? uint64_t(1) << 61 : 0), picture);
                pictures++;
            }
            config.clear();
            picture.clear();
            key = false;
        };
        static const QByteArray MARK("\0\0\1", 3);
        for (qsizetype at = file.indexOf(MARK); at >= 0 && pictures < most;){
            const qsizetype next = file.indexOf(MARK, at + 3);
            QByteArray unit = file.mid(at + 3, (next < 0 ? file.size() : next) - at - 3);
            if (next >= 0 && unit.endsWith('\0')){
                unit.chop(1);                       //  (of the start code of the next one)
            }
            at = next;
            const int kind = unit.isEmpty() ? 0 : (unit[0] & 0x1f);
            if (kind == 9){                         //  the delimiter: a new picture
                finish();
            }else if (kind == 7 || kind == 8){
                config += START + unit;
            }else if (!unit.isEmpty()){
                picture += START + unit;
                key = key || kind == 5;
            }
        }
        return out;
    }
    void run(std::promise<int>& port){
        QTcpServer server;
        port.set_value(server.listen(QHostAddress::LocalHost, 0) ? (int)server.serverPort() : 0);
        while (!m_stop){
            server.waitForNewConnection(50);
            while (QTcpSocket* socket = server.nextPendingConnection()){
                QByteArray request;
                while (!request.contains("\r\n\r\n") && socket->waitForReadyRead(2000)){
                    request += socket->readAll();
                }
                if (request.startsWith("GET /v1/video.h264?")){
                    m_connections++;
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n\r\n" + m_stream);
                    socket->waitForBytesWritten(2000);          //  (it stays open, until the server goes)
                }else{
                    //  (An agent without TLS: the certificate is asked first.)
                    socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}");
                    socket->waitForBytesWritten(2000);
                    delete socket;
                }
            }
        }
    }

    const QByteArray m_stream;
    int m_port = 0;
    std::atomic<int> m_connections{0};
    std::atomic<bool> m_stop{false};
    PoolThread m_thread;
};

//  The pixels of a picture are made when someone asks for them, once for each
//  width (22 December 2026: every picture was made twice, 20 times a second,
//  for a bot that looks a few times a second and a page that nobody saw).
void check_pictures_when_asked(const QString& h264_file, const std::function<void(bool fine, const QString& what)>& check){
    ScrcpyH264Decoder decoder;
    QString error;
    if (!decoder.open(error)){
        check(true, "the pictures of the H.264 video are left out: no H.264 on this computer (" + error + ")");
        return;
    }
    QFile file(h264_file);
    if (!file.open(QIODevice::ReadOnly)){
        check(false, "the video of the test cannot be read: " + h264_file);
        return;
    }
    const QByteArray stream = StillPhone::as_scrcpy(file.readAll());
    std::vector<std::shared_ptr<const PhoneFrame>> frames;
    const uint64_t before = PhoneFrame::made();
    //  In pieces, as a connection gives them.
    bool fed = true;
    for (qsizetype at = 0; at < stream.size() && fed; at += 1000){
        const QByteArray piece = stream.mid(at, 1000);
        fed = decoder.feed(piece.constData(), piece.size(), [&](const std::shared_ptr<const PhoneFrame>& frame, double){
            frames.push_back(frame);
        }, error);
    }
    check(fed && frames.size() == (size_t)StillPhone::PICTURES, "the video gives its pictures (" + QString::number(frames.size()) + ") " + error);
    if (frames.empty()){
        return;
    }
    check(PhoneFrame::made() == before, "a picture that nobody asks for is not made");
    const PhoneFrame& frame = *frames.front();
    check(frame.width() == 432 && frame.height() == 540, "it has the size of the video");
    const QImage whole = frame.picture(0);
    const QImage small = frame.picture(270);
    check(whole.size() == QSize(432, 540) && small.size() == QSize(270, 336) && frame.size_at(270) == small.size(), "and is made as wide as is asked");
    check(PhoneFrame::made() == before + 2, "once for each width");
    const QImage again = frame.picture(270);
    const QImage same = frame.picture(432);
    check(PhoneFrame::made() == before + 2 && again.constBits() == small.constBits() && same.constBits() == whole.constBits(), "and who asks again gets the same one");
    const QColor red = whole.pixelColor(80, 16);
    const QColor small_red = small.pixelColor(50, 10);
    check(red.red() > 180 && red.green() < 70 && red.blue() < 70 && small_red.red() > 180 && small_red.green() < 70 && small_red.blue() < 70,
        "with the colors of the test pattern (" + red.name() + ", " + small_red.name() + ")");
}

//  A stand-in for the graphics chip: a decoder on the processor that does as
//  the test says.
class StandInGraphics : public H264Unpacker{
public:
    struct Plan{
        int wrong_at = 0;               //  this picture of it is another one (0: none)
        int stops_at = 0;               //  at this one it gives an error
        int opened = 0;
        int pictures = 0;
        int trusted = 0;
        QStringList given_up;
    };
    explicit StandInGraphics(Plan& plan)
        : m_plan(plan)
    {
        QString error;
        m_inner = processor_h264(error);
        m_plan.opened++;
    }
    virtual int unpack(const QByteArray& packet, bool key, std::vector<AVFramePtr>& pictures) override{
        const int result = m_inner->unpack(packet, key, pictures);
        m_plan.pictures += (int)pictures.size();
        if (m_plan.stops_at > 0 && m_plan.pictures >= m_plan.stops_at){
            pictures.clear();
            return AVERROR_EXTERNAL;
        }
        if (m_plan.pictures == m_plan.wrong_at && !pictures.empty()){
            pictures.back()->data[0][0] ^= 1;
        }
        return result;
    }
    virtual void trusted() override{
        m_plan.trusted++;
    }
    virtual void give_up(const QString& why) override{
        m_plan.given_up << why;
    }

private:
    Plan& m_plan;
    std::unique_ptr<H264Unpacker> m_inner;
};

//  The graphics chip unpacks the video once its first pictures were the
//  processor's, and nobody sees a picture that is not right.
void check_graphics_chip(const QString& h264_file, const std::function<void(bool fine, const QString& what)>& check){
    QString error;
    if (!processor_h264(error)){
        check(true, "the graphics chip is left out: no H.264 on this computer (" + error + ")");
        return;
    }
    QFile file(h264_file);
    if (!file.open(QIODevice::ReadOnly)){
        check(false, "the video of the test cannot be read: " + h264_file);
        return;
    }
    //  Four times the video, a key frame at the start of each. In pieces, as a connection gives them.
    const QByteArray video = file.readAll();
    const QByteArray stream = StillPhone::as_scrcpy(video.repeated(4), 1000);
    const auto play = [&error](ScrcpyH264Decoder& decoder, const QByteArray& bytes, std::vector<QImage>& pictures){
        bool ok = decoder.open(error);
        for (qsizetype at = 0; at < bytes.size() && ok; at += 1000){
            const QByteArray piece = bytes.mid(at, 1000);
            ok = decoder.feed(piece.constData(), piece.size(), [&](const std::shared_ptr<const PhoneFrame>& frame, double){
                pictures.push_back(frame->picture(0));
            }, error);
        }
        return ok;
    };
    std::vector<QImage> right;
    {
        ScrcpyH264Decoder decoder([](QString&){ return std::unique_ptr<H264Unpacker>(); });
        const bool ok = play(decoder, stream, right);
        check(ok && right.size() > 100 && !decoder.on_graphics(),
            "a computer without a graphics chip for it: the processor unpacks the video (" + QString::number(right.size()) + " pictures) " + error);
    }
    const uint64_t most = right.size();
    constexpr uint64_t SAME = ScrcpyH264Decoder::SAME_PICTURES;
    const auto same_as_right = [&right](const std::vector<QImage>& pictures){
        return pictures.size() <= right.size() && std::equal(pictures.begin(), pictures.end(), right.begin());
    };
    const auto from = [](StandInGraphics::Plan& plan){
        return [&plan](QString&){ return std::unique_ptr<H264Unpacker>(new StandInGraphics(plan)); };
    };
    //  The phone is turned: another video on the same connection. (Its SPS and
    //  PPS have a zero behind them, which says nothing.)
    QByteArray turned("\x80\0\0\0\0\0\2\x1c\0\0\1\xb0", 12);        //  540 x 432, it says
    for (qsizetype at = 16; at + 12 <= stream.size();){
        const uint32_t length = qFromBigEndian<uint32_t>(stream.constData() + at + 8);
        QByteArray header = stream.mid(at, 12);
        QByteArray packet = stream.mid(at + 12, length);
        if ((uchar)header[0] & 0x40){
            packet += '\0';
            qToBigEndian<uint32_t>(length + 1, header.data() + 8);
        }
        turned += header + packet;
        at += 12 + length;
    }
    {
        StandInGraphics::Plan plan;
        ScrcpyH264Decoder decoder(from(plan));
        std::vector<QImage> pictures;
        const bool ok = play(decoder, stream, pictures);
        check(ok && decoder.on_graphics() && plan.trusted == 1 && plan.opened == 1 && plan.given_up.isEmpty(),
            "a graphics chip whose first pictures are the processor's goes on alone");
        check(decoder.graphics_pictures() == most - SAME && pictures.size() == most && same_as_right(pictures),
            "and no picture is missing or another one (" + QString::number(decoder.graphics_pictures()) + " of " + QString::number(most) + " are its own)");
        check(decoder.video_width() == 432 && decoder.video_height() == 540, "the size of the video is what the phone says");

        pictures.clear();
        const bool again = play(decoder, turned, pictures);
        check(decoder.video_width() == 540 && decoder.video_height() == 432, "also after the phone was turned");
        check(again && decoder.on_graphics() && plan.trusted == 2 && plan.opened == 2 && plan.given_up.isEmpty() &&
            decoder.graphics_pictures() == 2 * (most - SAME) && pictures.size() == most && same_as_right(pictures),
            "another video on the same connection is compared again (" + QString::number(pictures.size()) + " pictures) " + plan.given_up.join(", "));
    }
    {
        StandInGraphics::Plan plan;
        ScrcpyH264Decoder decoder(from(plan));
        std::vector<QImage> first;
        std::vector<QImage> pictures;
        const bool ok = play(decoder, StillPhone::as_scrcpy(video, 1000), first) && !decoder.on_graphics() && !first.empty() &&
            play(decoder, turned, pictures);
        check(ok && decoder.on_graphics() && plan.trusted == 1 && plan.opened == 2 && plan.given_up.isEmpty() &&
            pictures.size() == most && same_as_right(pictures),
            "also when it comes while the first one is still compared (after " + QString::number(first.size()) + " pictures) " + plan.given_up.join(", "));
    }
    {
        StandInGraphics::Plan plan;
        plan.wrong_at = 10;
        ScrcpyH264Decoder decoder(from(plan));
        std::vector<QImage> pictures;
        const bool ok = play(decoder, stream, pictures);
        check(ok && !decoder.on_graphics() && !decoder.graphics_lost() && plan.given_up.size() == 1 && plan.opened == 1 && plan.pictures == 10,
            "one that gives another picture is not used, and not tried again (" + plan.given_up.join(", ") + ")");
        check(decoder.graphics_pictures() == 0 && pictures.size() == most && same_as_right(pictures), "nobody saw that picture");
    }
    {
        StandInGraphics::Plan plan;
        plan.stops_at = 40;
        ScrcpyH264Decoder decoder(from(plan));
        std::vector<QImage> pictures;
        const bool ok = play(decoder, stream, pictures);
        check(ok && !decoder.on_graphics() && !decoder.graphics_lost() && plan.given_up.size() == 1 && pictures.size() == most && same_as_right(pictures),
            "one that stops while they are compared: the processor goes on, without a gap (" + plan.given_up.join(", ") + ")");
    }
    {
        StandInGraphics::Plan plan;
        plan.stops_at = 100;
        ScrcpyH264Decoder decoder(from(plan));
        std::vector<QImage> pictures;
        const bool ok = play(decoder, stream, pictures);
        check(!ok && decoder.graphics_lost() && !decoder.on_graphics() && plan.given_up.size() == 1 && pictures.size() == 99 && same_as_right(pictures),
            "one that stops later on: the connection is made again (" + error + ")");
    }
    {
        //  This computer's own, if it has one (a runner of GitHub has none).
        ScrcpyH264Decoder decoder;
        std::vector<QImage> pictures;
        const bool ok = play(decoder, stream, pictures);
        QString why;
        const bool has = graphics_h264(why) != nullptr;
        check(ok && pictures.size() == most && same_as_right(pictures) && decoder.on_graphics() == has,
            "on this computer " + (has ? QString("the graphics chip unpacks the video") : "the processor unpacks the video (" + why + ")"));
    }
}

//  A screen that stands still is no phone that is gone (22 December 2026: "No
//  signal" on the page, "no picture" over the stream, and scrcpy's server
//  started again every ten seconds).
void check_still_screen(const QString& h264_file, const std::function<void(bool fine, const QString& what)>& check){
    {
        QuietLimit limit;
        qint64 now = 1000;
        check(limit.limit() == 10000, "the picture of the phone: ten seconds without one are odd at first");
        QStringList limits;
        for (int c = 0; c < 8; c++){
            limits << QString::number(limit.limit() / 1000);
            now += limit.limit();
            limit.passed();
            limit.picture(now);                             //  (a new connection gives its screen again)
            limit.picture(now + 100);
        }
        check(limits.join(" ") == "10 20 40 80 160 300 300 300", "a screen that stands still is asked less and less often (seconds: " + limits.join(" ") + ")");
        for (int c = 0; c < 60; c++){
            now += 60000;                                   //  the clock of the phone: one picture a minute
            limit.picture(now);
        }
        check(limit.limit() == 300000, "one picture a minute (the clock of the phone) is a still screen too");
        for (int c = 0; c < 20; c++){
            now += 400;
            limit.picture(now);
        }
        check(limit.limit() == 10000, "after a busy screen ten seconds are odd again");
    }

    QString error;
    {
        ScrcpyH264Decoder decoder;
        if (!decoder.open(error)){
            check(true, "a phone whose screen stands still is left out: no H.264 on this computer (" + error + ")");
            return;
        }
    }
    QFile file(h264_file);
    if (!file.open(QIODevice::ReadOnly)){
        check(false, "the video of the test cannot be read: " + h264_file);
        return;
    }
    StillPhone phone(file.readAll());
    check(phone.port() > 0, "a phone whose screen stands still");

    QuietLimit::shortest() = 300;
    MobileVideo video("127.0.0.1", phone.port(), "a-token-of-the-test", 10, 432, true, true);
    check(!video.follows_screen() && !video.live(), "no live picture before the first one");
    video.start();
    QImage picture;
    quint64 serial = 0;
    for (int c = 0; c < 100 && serial < (quint64)StillPhone::PICTURES; c++){
        QThread::msleep(50);
        video.latest(picture, &serial);
    }
    check(serial == (quint64)StillPhone::PICTURES && !picture.isNull(), "its pictures come (" + QString::number(serial) + ")");

    //  Four seconds: again after 0.3, 0.6, 1.2 s ... with a second between two connections (it was every 1.3 s).
    int dark = 0;
    int errors = 0;
    for (int c = 0; c < 80; c++){
        QThread::msleep(50);
        dark += video.follows_screen() && video.live(10) ? 0 : 1;
        errors += video.error().isEmpty() ? 0 : 1;
    }
    const int connections = phone.connections();
    check(dark == 0 && errors == 0, "the picture of a screen that stands still stays live, without an error (" + QString::number(dark) + ", " + QString::number(errors) + " of 80 looks)");
    check(connections >= 2 && connections <= 4, "and the connection is made again less and less often (" + QString::number(connections) + " times)");

    //  Someone else who looks: the picture is there at once, the phone sends no other one.
    {
        MobileVideo second("127.0.0.1", phone.port(), "a-token-of-the-test", 10, 432, true, true);
        const int before = phone.connections();
        second.start();
        QImage its;
        const bool came = second.wait_newer(its, 0, 1000);
        check(came && its.size() == picture.size() && second.follows_screen() && phone.connections() <= before + 1,
              "who looks later has the picture of the still screen at once");
    }

    //  The phone goes: that is no still screen.
    phone.unplug();
    bool gone = false;
    for (int c = 0; c < 100 && !gone; c++){
        QThread::msleep(50);
        gone = !video.follows_screen() && !video.error().isEmpty();
    }
    check(gone && !video.live(10), "a phone that is gone is not live any more (" + video.error() + ")");
    video.stop();
    QuietLimit::shortest() = QuietLimit::SHORTEST_MSEC;
}

}

int run_mobile_test(QApplication& application, const QString& agent_folder){
    (void)application;
    Logger& logger = global_logger_tagged();
    int wrong = 0;
    QStringList report;
    QStringList timed;                                  //  the same lines, each with the seconds since the start
    //  The report is written when the test is over; until then every check goes into the file as it is made, with the seconds since the start, so that
    //  a test that is stopped from outside (the time limit of the CI) shows how far it came and where it was slow.
    QElapsedTimer started;
    started.start();
    QFile progress(agent_folder.isEmpty() ? QString() : agent_folder + "/mobile-test.txt");
    const bool progress_open = !agent_folder.isEmpty() && progress.open(QIODevice::WriteOnly | QIODevice::Truncate);
    auto check = [&](bool fine, const QString& what){
        report << (fine ? "ok:     " : "FAILED: ") + what;
        const QString seconds = QString::number((double)started.elapsed() / 1000.0, 'f', 1);
        timed << "[" + seconds + " s] " + (fine ? "ok:     " : "FAILED: ") + what;
        if (progress_open){
            progress.write((timed.back() + "\n").toUtf8());
            progress.flush();
        }
        if (!fine){
            wrong++;
            logger.log("Mobile test: FAILED: " + what.toStdString(), COLOR_RED);
        }
    };
    auto finish = [&]() -> int{
        for (const QString& line : report){
            logger.log("Mobile test: " + line.toStdString());
        }
        if (progress_open){
            progress.close();
        }
        if (!agent_folder.isEmpty()){
            QFile file(agent_folder + "/mobile-test.txt");
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                QTextStream(&file) << timed.join("\n") << "\n" << "the test took " << QString::number((double)started.elapsed() / 1000.0, 'f', 1) << " s\n";
            }
        }
        logger.log(
            wrong == 0
                ? "Mobile test: passed."
                : "Mobile test: " + std::to_string(wrong) + " failed.",
            wrong == 0 ? COLOR_BLUE : COLOR_RED
        );
        return wrong == 0 ? 0 : 1;
    };

    const QString script = agent_folder + "/aiplaysall_agent.py";
    const QString fake = agent_folder + "/fake_adb.py";
    check(QFile::exists(script) && QFile::exists(fake), "the agent and the fake phone are in " + agent_folder);
    QString python = QStandardPaths::findExecutable("python");
    if (python.isEmpty()){
        python = QStandardPaths::findExecutable("python3");
    }
    check(!python.isEmpty(), "Python is there to run the agent");
    //  The screen readers of the bot, ported to C++ (issue #30): held to the answers of the Python ones.
    {
        QStringList nav;
        const int differ = PokemonGo::Nav::run_nav_checks(agent_folder + "/../tests/fixtures/nav_golden.json", nav);
        for (const QString& line : nav){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, nav.isEmpty() ? QString("the screen readers answer as battle_nav.py does") : nav.last());
    }
    //  The brain of the fights, ported to C++ (issue #30): held to the answers of the Python one.
    {
        QStringList engine;
        const int differ = PokemonGo::Battle::run_engine_checks(
            agent_folder + "/../tests/fixtures/engine_golden.json",
            agent_folder + "/../tests/fixtures/battle_data_golden.json",
            engine
        );
        for (const QString& line : engine){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, engine.isEmpty() ? QString("the brain of the fights answers as battle_engine.py does") : engine.last());
    }
    //  The state of a fight, ported to C++ (issue #30): fights played on it as they were played on the Python one.
    {
        QStringList fights;
        const int differ = PokemonGo::Fight::run_fight_checks(
            agent_folder + "/../tests/fixtures/fight_golden.json.qz",
            agent_folder + "/../tests/fixtures/battle_data_golden.json",
            fights
        );
        for (const QString& line : fights){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, fights.isEmpty() ? QString("the state of a fight is kept as battle_fight.py keeps it") : fights.last());
    }
    //  The readers of the picture of a fight, ported to C++ (issue #30): pictures read as battle_vision.py reads them.
    {
        QStringList pictures;
        const int differ = PokemonGo::Vision::run_vision_checks(
            agent_folder + "/../tests/fixtures/vision_golden.json.qz",
            agent_folder + "/../tests/fixtures/fight",
            pictures
        );
        for (const QString& line : pictures){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, pictures.isEmpty() ? QString("the picture of a fight is read as battle_vision.py reads it") : pictures.last());
    }
    //  The little game of a charged attack, ported to C++ (issue #30): icons found and swipes planned as battle_minigame.py does.
    {
        QStringList minigame;
        const int differ = PokemonGo::Minigame::run_minigame_checks(
            agent_folder + "/../tests/fixtures/minigame_golden.json.qz",
            agent_folder + "/../tests/fixtures/minigame",
            minigame
        );
        for (const QString& line : minigame){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, minigame.isEmpty() ? QString("the little game of a charged attack is played as battle_minigame.py plays it") : minigame.last());
    }
    //  The fight loop, ported to C++ (issue #30): fights played on it as gamebot.py played them, picture by picture - every tap,
    //  swipe, line of the log and moment the same.
    {
        QStringList loop;
        const int differ = PokemonGo::Loop::run_loop_checks(
            agent_folder + "/../tests/fixtures/loop_golden.json.qz",
            agent_folder + "/../tests/fixtures",
            agent_folder + "/../tests/fixtures/battle_data_golden.json",
            loop
        );
        for (const QString& line : loop){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, loop.isEmpty() ? QString("the fight loop plays a fight as gamebot.py plays it") : loop.last());
    }
    //  The walk around a fight, ported to C++ (issue #30): the menus to the party screen, the claim of a new rank, pop-ups, the
    //  list of leagues, the way back to the map and a run of battles, played as gamebot.py walks them - every screenshot and reading
    //  given, every tap, swipe, BACK, line of the log, sleep and saved picture of the walk the same, at the same moment.
    {
        QStringList flow;
        const int differ = PokemonGo::Flow::run_flow_checks(
            agent_folder + "/../tests/fixtures/flow_golden.json.qz",
            agent_folder + "/../tests/fixtures",
            flow
        );
        for (const QString& line : flow){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, flow.isEmpty() ? QString("the walk around a fight is walked as gamebot.py walks it") : flow.last());
    }
    //  The cards of the first start of a day (the notice of the start, an invitation, an update, the kilometres of last week): the round X, the
    //  words that say no, and a game that shows those cards one after the other, started and walked through by the code of the bot.
    {
        QStringList cards;
        const int failed = PokemonGo::Cards::run_cards_checks(cards);
        for (const QString& line : cards){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(failed == 0, cards.isEmpty() ? QString("the cards of the first start of a day are tapped away") : cards.last());
    }
    //  The battle parties: a party that a cup does not take (USE THIS PARTY is pale), and the PARTY tab of an unfolded phone, on pictures that are
    //  drawn and on a pretend game that the code of the bot plays.
    {
        QStringList party;
        const int failed = PokemonGo::Party::run_party_checks(party);
        for (const QString& line : party){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(failed == 0, party.isEmpty() ? QString("the battle parties are made and changed") : party.last());
    }
    //  Starting the game and the battles of a run, ported to C++ (issue #30): the two kinds of green button, the notices of the start,
    //  restart_game() and auto_battle(), played on the stories of the Python code.
    {
        QStringList start;
        const int differ = PokemonGo::Start::run_start_checks(agent_folder + "/../tests/fixtures/start_golden.json.qz", start);
        for (const QString& line : start){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, start.isEmpty() ? QString("the start of the game and the battles of a run are done as gamebot.py does them") : start.last());
    }
    //  A step on the map, ported to C++ (issue #31): the looks of the Brain at the map, do_map() (a Pokémon, a PokéStop, turning the
    //  camera, the gifts of the hour, the full storage) and do_pokestop(), with the readers of pixels, played on the stories of the
    //  Python code.
    {
        QStringList map;
        const int differ = PokemonGo::Map::run_map_checks(agent_folder + "/../tests/fixtures/map_golden.json.qz", map);
        for (const QString& line : map){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, map.isEmpty() ? QString("a step on the map is done as gamebot.py does it") : map.last());
    }
    //  What the throw of a ball looks at, ported to C++ (issue #31): the size of the coloured ring (measure_ring), the ball in the air and
    //  where it came down, the buttons of the catch screen and the teal OK of the result screen, the speed of the ring and what the bot
    //  learns from its last throws, and the curveball - on pictures drawn as the Python code's file says, with the same numbers out.
    {
        QStringList throw_report;
        const int differ = PokemonGo::Throw::run_throw_checks(agent_folder + "/../tests/fixtures/throw_golden.json.qz", throw_report);
        for (const QString& line : throw_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, throw_report.isEmpty() ? QString("the readers and the sums of the throw are done as gamebot.py does them") : throw_report.last());
    }
    //  The throw itself, ported to C++ (issue #31): holding the ball, following the ring, timing the release, the pictures of the flight
    //  and what the bot learns from them, the variation of a 'realistic' throw and the simple throw - little stories played on a
    //  pretend phone with a pretend clock, event by event as the Python code did them.
    {
        QStringList play_report;
        const int differ = PokemonGo::Throw::run_throwplay_checks(agent_folder + "/../tests/fixtures/throwplay_golden.json.qz", play_report);
        for (const QString& line : play_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, play_report.isEmpty() ? QString("the throw of a ball is done as gamebot.py does it") : play_report.last());
    }
    //  The catch screen around the throw, ported to C++ (issue #31): the ball that is chosen, the berry that is fed (the berry tray read
    //  by the tesseract program), the throws, waiting for the result, the OK of the result screen and finishing a catch when the time is
    //  up - little stories played on a pretend phone with a pretend clock, event by event as the Python code did them.
    {
        QStringList catch_report;
        const int differ = PokemonGo::Catch::run_catch_checks(agent_folder + "/../tests/fixtures/catch_golden.json.qz", catch_report);
        for (const QString& line : catch_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, catch_report.isEmpty() ? QString("the catch screen is handled as gamebot.py handles it") : catch_report.last());
    }
    //  One step of the bot, ported to C++ (issue #31): step() of gamebot.py - which screen is it and what is done with it (the heat, the shape
    //  of the screen, the phone that is awake, the screenshot that was handed on, away from the map or stuck: start the game again, a tap
    //  on a Pokemon that did nothing, Team GO Rocket, the first looks at the map, and the map, the stop, the catch screen, an egg, the
    //  summary, a news card, a group question, the safety notice, a full storage, the passenger pop-up and the result screen), held to what
    //  the Python code did on the little stories of tests/fixtures/step_golden.json.qz.
    {
        QStringList step_report;
        const int differ = PokemonGo::Step::run_step_checks(agent_folder + "/../tests/fixtures/step_golden.json.qz", step_report);
        for (const QString& line : step_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, step_report.isEmpty() ? QString("a step of the bot is made as gamebot.py makes it") : step_report.last());
    }
    //  The item bag, ported to C++ (issue #31): what the bag keeps of each item, the rows of a page of the bag, the question 'Discard <item>?'
    //  that is read and set to the number wanted, the way to the bag and back to the map, the clean-up of a full bag, the red FULL marks of the
    //  main menu and closing the game when the storage and the bag are both full, held to what the Python code did on the little stories of
    //  tests/fixtures/bag_golden.json.qz.
    {
        QStringList bag_report;
        const int differ = PokemonGo::Bag::run_bag_checks(agent_folder + "/../tests/fixtures/bag_golden.json.qz", bag_report);
        for (const QString& line : bag_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, bag_report.isEmpty() ? QString("the item bag is handled as gamebot.py handles it") : bag_report.last());
    }
    //  Your Pokémon and the teams, ported to C++ (collection.py): the species and level of a scanned Pokémon, what each one is worth in each
    //  league (every form it can evolve into, at the highest level under the cap from its level now, the fit of its IVs, the cost of powering
    //  up), the teams of three with the simulator, the wanted list and the team file of the battles, held to what collection.py answered on
    //  the data and questions of tests/fixtures/collection_golden.json.qz.
    {
        QStringList collection_report;
        const int differ = PokemonGo::Collection::run_collection_checks(agent_folder + "/../tests/fixtures/collection_golden.json.qz", collection_report);
        for (const QString& line : collection_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, collection_report.last());
    }
    //  Your Pokémon on the phone, ported to C++ (gamebot.py): the readers of a Pokémon's page and appraisal, the way to the storage, the scan of
    //  the storage, the tags of the leagues, the tags of the team members and their moves, held to what the Python code did on the little stories
    //  of tests/fixtures/teams_golden.json.qz.
    {
        QStringList teams_report;
        const int differ = PokemonGo::Teams::run_teams_checks(agent_folder + "/../tests/fixtures/teams_golden.json.qz", teams_report);
        for (const QString& line : teams_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, teams_report.last());
        QStringList files_report;
        const int files_failed = PokemonGo::Teams::run_teams_files_checks(files_report);
        for (const QString& line : files_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(files_failed == 0, files_report.last());
    }
    //  The gifts of the friends, ported to C++ (issue #31): the rows of the friend list with the pink bow of a gift that waits and the grey arrow
    //  of one that is on its way, the readers of the gift screens, the memory of the day, a visit to one friend (open the gift, scroll the profile
    //  to SEND GIFT, choose a gift, SEND) and the whole round, held to what the Python code did on the little stories of
    //  tests/fixtures/gifts_golden.json.qz.
    {
        QStringList gifts_report;
        const int differ = PokemonGo::Gifts::run_gifts_checks(agent_folder + "/../tests/fixtures/gifts_golden.json.qz", gifts_report);
        for (const QString& line : gifts_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, gifts_report.isEmpty() ? QString("the gifts are handled as gamebot.py handles them") : gifts_report.last());
    }
    //  Friends for a pattern of Vivillon and their postcards (only in C++), on a pretend game.
    {
        QStringList vivillon_report;
        const int vivillon_failed = PokemonGo::Vivillon::run_vivillon_checks(vivillon_report);
        for (const QString& line : vivillon_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(vivillon_failed == 0, vivillon_report.isEmpty() ? QString("Vivillon friends") : vivillon_report.last());
    }
    //  The quests of the GO Pass, ported to C++ (issue #31): the check whether the quest button on the map is gold, whether it is time to look at it,
    //  and the visit (the tab GO PASS, its pages, VIEW REWARDS, CLAIM ALL, a Pokémon that comes as a reward, the X that closes it), held to what the
    //  Python code did on the little stories of tests/fixtures/quests_golden.json.qz.
    {
        QStringList quests_report;
        const int differ = PokemonGo::Quests::run_quests_checks(agent_folder + "/../tests/fixtures/quests_golden.json.qz", quests_report);
        for (const QString& line : quests_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, quests_report.isEmpty() ? QString("the quests are handled as gamebot.py handles them") : quests_report.last());
    }
    //  Team GO Rocket at a stop, ported to C++ (issue #31): the way from the first speech bubble to the map or the Shadow Pokémon (BATTLE, the radar
    //  question, the party and its empty slots, the list of Pokémon, the summary), held to what the Python code did on the little stories of
    //  tests/fixtures/rocket_golden.json.qz.  (The fight itself is a seam in these stories.)
    {
        QStringList rocket_report;
        const int differ = PokemonGo::Rocket::run_rocket_checks(agent_folder + "/../tests/fixtures/rocket_golden.json.qz", rocket_report);
        for (const QString& line : rocket_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, rocket_report.isEmpty() ? QString("the way through Team GO Rocket is walked as gamebot.py walks it") : rocket_report.last());
    }
    //  The best three of your own Pokémon against Team GO Rocket: the line-ups of LeekDuck, who is on the screen, the choice, and the way through the lists
    //  of the team page on a pretend game (nothing is downloaded).
    {
        QStringList lineup_report;
        int lineups_wrong = PokemonGo::Lineups::run_lineup_checks(lineup_report);        //  (this one loads the data that the other needs too)
        lineups_wrong += PokemonGo::Rocket::run_rocket_party_checks(lineup_report);
        for (const QString& line : lineup_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(lineups_wrong == 0, lineup_report.isEmpty() ? QString("the party against Team GO Rocket is chosen by its line-ups") : lineup_report.join("; "));
    }
    //  The Revives after a lost fight with Team GO Rocket, on a pretend game: a tap on a Pokémon of the list uses one at once, so only the ones that fought
    //  are tapped, and never REVIVE ALL.
    {
        QStringList revive_report;
        const int wrong_revives = PokemonGo::Revive::run_revive_checks(revive_report);
        for (const QString& line : revive_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(wrong_revives == 0, revive_report.isEmpty() ? QString("the Revives after a lost fight") : revive_report.last());
    }
    //  The fight against Team GO Rocket itself, ported to C++ (issue #31): the fast taps, the shield, the charged attacks, the little game of the type
    //  of the attack, until the fight is over, played on the real pictures of fights and little games (tests/fixtures/rocketfight_golden.json.qz).
    {
        QStringList fight_report;
        const int differ = PokemonGo::Loop::run_rocket_fight_checks(agent_folder + "/../tests/fixtures/rocketfight_golden.json.qz",
            agent_folder + "/../tests/fixtures", agent_folder + "/../tests/fixtures/battle_data_golden.json", fight_report);
        for (const QString& line : fight_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, fight_report.isEmpty() ? QString("the fight against Team GO Rocket is fought as gamebot.py fights it") : fight_report.last());
    }
    //  The daily run, ported to C++ (issue #31): the start time of the day, the apps one after the other, the time of the run, the battles and the teams
    //  first, a catch that is finished, the battles that go on after a reward - played on a pretend phone with a pretend clock, held to what the Python
    //  code did on the stories of tests/fixtures/daily_golden.json.qz.
    {
        QStringList daily_report;
        const int differ = PokemonGo::Daily::run_daily_checks(agent_folder + "/../tests/fixtures/daily_golden.json.qz", daily_report);
        for (const QString& line : daily_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, daily_report.isEmpty() ? QString("the daily run is played as gamebot.py plays it") : daily_report.last());
    }
    //  The events of Pokémon GO for the daily run (only in the C++ port): the calendar of ScrapedDuck read, Community Day and Spotlight Hour found, the
    //  file kept and used when the download fails.
    {
        QStringList events_report;
        const int differ = PokemonGo::Events::run_event_checks(events_report);
        for (const QString& line : events_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, events_report.isEmpty() ? QString("the events of Pokémon GO are read") : events_report.last());
    }
    //  The repairs of new screens of the game that come between two builds (docs/RECOGNITION.md): the file, what it does, and where it comes from.
    {
        QStringList repairs_report;
        const int differ = PokemonGo::Repair::run_repair_checks(agent_folder + "/../tests/fixtures/recognition_cases.json", repairs_report);
        for (const QString& line : repairs_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, repairs_report.isEmpty() ? QString("new screens of Pokémon GO can be repaired") : repairs_report.last());
    }
    //  The lock screen of the phone and the game that dims and locks itself, ported to C++ (issue #31): held to what the Python code did on the
    //  stories of tests/fixtures/lock_golden.json.qz.
    {
        QStringList lock_report;
        const int differ = PokemonGo::Lock::run_lock_checks(agent_folder + "/../tests/fixtures/lock_golden.json.qz", lock_report);
        for (const QString& line : lock_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, lock_report.isEmpty() ? QString("the lock screen is taken away as spin_stop.py takes it away") : lock_report.last());
    }
    //  The shape of the screen, the menu button and the change of the display size, ported to C++ (issue #31): held to what the Python code did on the
    //  stories of tests/fixtures/layout_golden.json.qz.
    {
        QStringList layout_report;
        const int differ = PokemonGo::Layout::run_layout_checks(agent_folder + "/../tests/fixtures/layout_golden.json.qz", layout_report);
        for (const QString& line : layout_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, layout_report.isEmpty() ? QString("the layout of the game is checked as gamebot.py checks it") : layout_report.last());
    }
    //  How the parts of the bot went, from what they return and the lines they write (for "What failed", AIPlaysAll_PartCounts.h).
    {
        QString parts_report;
        const int parts_wrong = PokemonGo::Parts::run_self_check(parts_report);
        for (const QString& line : parts_report.split('\n')){
            if (line.startsWith("  FAILED: ")){
                check(false, line.mid(10));
            }
        }
        check(parts_wrong == 0, "the bot tells which of its parts worked and which failed, with why");
    }
    //  Is there room for another Pokemon (told to the person: the bot transfers none).
    {
        QString storage_report;
        const int storage_wrong = PokemonGo::Storage::run_self_check(storage_report);
        for (const QString& line : storage_report.split('\n')){
            if (line.startsWith("  FAILED: ")){
                check(false, line.mid(10));
            }
        }
        check(storage_wrong == 0, "the bot tells when the Pokemon storage is full, or almost");
    }
    //  The text reader, ported to C++ (issue #30): the table that Tesseract writes made into lines of words with their places, as
    //  gamebot.ocr_lines() makes them (354 tables, 36 of them read from frames of real fights), and - where the tesseract program is
    //  found - a picture with words drawn on it read with it.
    {
        QStringList text;
        const int differ = PokemonGo::Text::run_text_checks(agent_folder + "/../tests/fixtures/text_golden.json.qz", text);
        for (const QString& line : text){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, text.isEmpty() ? QString("the text reader reads the table of Tesseract as gamebot.py does") : text.mid(qMax<qsizetype>(0, text.size() - 2)).join("; "));
    }
    //  Several presses in one command: each a press of its own for the game (the agent of a phone on this computer's USB).
    {
        const QString strokes = PhoneUsb::check_strokes();
        check(strokes.isEmpty(), strokes.isEmpty() ? QString("presses in a row have a pause between them, swipes have none") : strokes);
        const QString time = PhoneUsb::check_touch_time();
        check(time.isEmpty(), time.isEmpty() ? QString("a press of 200 ms lasts 200 ms") : time);
    }
    //  The phone side of the fight loop (issue #30), what needs no phone: the pictures of the agent as pictures of OpenCV, the
    //  canvas and the real screen, the files of what the bot learns (in the format of gamebot.py).
    {
        QStringList phone_report;
        const int differ = PokemonGo::Phone::run_phone_checks(phone_report);
        for (const QString& line : phone_report){
            if (line.startsWith("FAILED: ")){
                check(false, line.mid(8));
            }
        }
        check(differ == 0, phone_report.isEmpty() ? QString("the pictures, the coordinates and the files of the phone side are as they should be") : phone_report.last());
    }
    //  The networks of the Pokémon GO bot (RegiBot), run with ONNX Runtime: what the screen classifier, the two detectors and
    //  the throw predictor say is what gamebot.py says with LiteRT (issue #30).  The ONNX copies are not in the repository: the
    //  build makes them (Mobile/tools/convert_models_to_onnx.py) and names their folder in AIPLAYSALL_MODELS.  Without the
    //  variable (a run on a computer that has no models) this part is left out.
    {
        const QString models = qEnvironmentVariable("AIPLAYSALL_MODELS");
        if (!models.isEmpty()){
            QStringList lines;
            const int differ = PokemonGo::Models::run_models_checks(
                agent_folder + "/../tests/fixtures/models_golden.json",
                agent_folder + "/../tests/fixtures",
                models,
                lines
            );
            for (const QString& line : lines){
                if (line.startsWith("FAILED: ")){
                    check(false, line.mid(8));
                }
            }
            check(differ == 0, lines.isEmpty() ? QString("the models are run as gamebot.py runs them") : lines.last());
        }
    }
    check_pictures_when_asked(agent_folder + "/tests/fixtures/phone.h264", check);
    check_graphics_chip(agent_folder + "/tests/fixtures/phone.h264", check);
    check_still_screen(agent_folder + "/tests/fixtures/phone.h264", check);
    if (wrong != 0){
        return finish();
    }

    QTemporaryDir scratch;
    check(scratch.isValid(), "a folder for the test");
    const QString token_file = scratch.path() + "/token";
    const QString adb_log = scratch.path() + "/adb.log";
    const QString off_file = scratch.path() + "/off";
    //  The live picture of the test: this file, again and again (see fake_video.py).
    const QString video_file = scratch.path() + "/picture.jpg";
    const QString fake_video = agent_folder + "/fake_video.py";
    //  The live picture as H.264 (/v1/video.h264): a little video of a test pattern, again and again (see fake_h264.py).
    const QString fake_h264 = agent_folder + "/fake_h264.py";
    const QString h264_file = agent_folder + "/tests/fixtures/phone.h264";
    const QString h264_log = scratch.path() + "/h264.log";
    {
        QImage red(48, 96, QImage::Format_RGB32);
        red.fill(QColor(200, 30, 30));
        check(red.save(video_file, "JPG", 95), "a picture for the live video is made");
        check(QFile::exists(fake_video), "the fake live picture is in " + agent_folder);
        check(QFile::exists(fake_h264) && QFile::exists(h264_file), "the fake H.264 picture is in " + agent_folder);
    }

    QProcess agent;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("FAKE_ADB_LOG", adb_log);
    environment.insert("FAKE_ADB_FAIL_FILE", off_file);
    //  While this file is there, the Android of the fake phone takes no touches from a computer.
    const QString refuse_file = scratch.path() + "/refuse";
    environment.insert("FAKE_INPUT_FAIL_FILE", refuse_file);
    //  What the fake phone says of its power and its lock screen when these files are there (see fake_adb.py).
    const QString power_file = scratch.path() + "/power";
    const QString window_file = scratch.path() + "/window";
    environment.insert("FAKE_POWER_FILE", power_file);
    environment.insert("FAKE_WINDOW_FILE", window_file);
    //  The display size that the fake phone says (see fake_adb.py: `wm size WxH` and `wm size reset` write it; no file: the fixed answer), and the home
    //  folder of the agent, where it keeps the files of the display (the record and the two switch files).
    const QString wm_file = scratch.path() + "/wm";
    const QString home_folder = scratch.path() + "/home";
    check(QDir().mkpath(home_folder), "a home folder for the agent");
    environment.insert("FAKE_WM_FILE", wm_file);
    environment.insert("HOME", home_folder);                                    //  (where Python looks for "~" on Linux and macOS ...)
    environment.insert("USERPROFILE", QDir::toNativeSeparators(home_folder));   //  (... and on Windows)
    environment.insert("FAKE_MONKEY_FILE", scratch.path() + "/monkey");
    environment.insert("FAKE_H264_LOG", h264_log);
    agent.setProcessEnvironment(environment);
    agent.setProcessChannelMode(QProcess::MergedChannels);
    //  -X faulthandler: an agent that does not say its port is stopped with SIGABRT below (not on Windows),
    //  and then writes where each of its threads was (the macOS build of 12 December 2026 waited 20 s in vain).
    agent.start(python, QStringList{
        "-X", "faulthandler", script, "--host", "127.0.0.1", "--port", "0", "--tls-port", "0",
        "--adb", python, "--adb-arg", fake, "--token-file", token_file,
        "--video-cmd", python, "--video-arg", fake_video, "--video-arg", video_file,
        "--h264-cmd", python, "--h264-arg", fake_h264, "--h264-arg", h264_file,
    });
    check(agent.waitForStarted(15000), "the agent starts");
    //  Nothing is written to it: its standard input ends at once, as under a service manager. An open pipe
    //  there let a program the agent starts (such as openssl for its certificate) wait for input.
    agent.closeWriteChannel();

    //  It says on which port it listens.
    int port = 0;
    QByteArray heard;
    QElapsedTimer clock;
    clock.start();
    while (port == 0 && clock.elapsed() < 20000 && agent.state() != QProcess::NotRunning){
        if (agent.waitForReadyRead(500)){
            heard += agent.readAll();
            const qsizetype at = heard.indexOf("listening on port ");
            if (at >= 0){
                port = heard.mid(at + 18).split('\n').front().trimmed().toInt();
            }
        }
    }
    check(port > 0, "the agent says on which port it listens (" + QString::number(port) + ")");
    if (port <= 0){
        //  What it said, and (when it still runs) where it hangs.
        const bool running = agent.state() != QProcess::NotRunning;
#ifndef _WIN32
        if (running && agent.processId() > 0){
            ::kill((pid_t)agent.processId(), SIGABRT);
            agent.waitForFinished(5000);
        }
#endif
        heard += agent.readAll();
        check(false, QString("the agent ") + (running ? "still ran" : "had ended (exit code " + QString::number(agent.exitCode()) + ")") +
            "; it said: " + (heard.trimmed().isEmpty() ? QString("nothing") : QString::fromUtf8(heard.right(3000)).trimmed()));
        agent.kill();
        agent.waitForFinished(3000);
        return finish();
    }

    QString token;
    {
        QFile file(token_file);
        if (file.open(QIODevice::ReadOnly)){
            token = QString::fromUtf8(file.readAll()).trimmed();
        }
    }
    check(token.size() >= 16, "the agent made a token");

    const MobileAgent phone("127.0.0.1", port, token, 20000);
    QString error;

    check(phone.ping(&error), "ping: " + error);

    //  TLS (agent 0.7.0, AIPlaysAll_PiTls.h): the proof of /v1/pin, and, when the agent could make its certificate
    //  (openssl on this machine), every request from here on goes over its TLS port with the pinned certificate.
    {
        QString tls_log;
        const int tls_failed = PiTls::run_self_check(tls_log);
        for (const QString& line : tls_log.split('\n', Qt::SkipEmptyParts)){
            check(line.trimmed().startsWith("OK"), "TLS: " + line.mid(10));
        }
        check(tls_failed == 0, "the checks of TLS");
        PiTls::forget("127.0.0.1");
        agent.waitForReadyRead(1000);
        heard += agent.readAll();
        const bool offered = heard.contains("TLS on port ");
        MobileInfo info;
        error.clear();
        check(phone.info(info, &error), "info, the first request (it pins the certificate): " + error);
        if (offered){
            check(PiTls::pinned("127.0.0.1", port), "the agent offers TLS, and its certificate is pinned");
        }else{
            check(!PiTls::pinned("127.0.0.1", port), "no openssl here: the agent has no TLS, and the requests stay plain");
        }
    }

    //  The token.
    {
        //  (The first request of the TLS check above already went to the phone.)
        const qsizetype adb_before = read_lines(adb_log).size();
        const MobileAgent stranger("127.0.0.1", port, "not-the-token", 20000);
        MobileInfo info;
        error.clear();
        check(!stranger.info(info, &error) && error.contains("token"), "a wrong token is refused (" + error + ")");
        error.clear();
        check(!stranger.tap(1, 1, 120, &error), "and cannot tap");
        check(read_lines(adb_log).size() == adb_before, "and nothing went to the phone");
    }

    //  The phone.
    {
        MobileInfo info;
        error.clear();
        const bool fine = phone.info(info, &error);
        check(fine, "the phone is described: " + error);
        check(info.model == "FakePhone" && info.android == "14", "its model and Android (" + info.model + ", " + info.android + ")");
        check(info.width == 1000 && info.height == 2200, "its size is the size that was set (" + QString::number(info.width) + "x" + QString::number(info.height) + ")");
        check(
            info.features.contains("tap_kind") && info.features.contains("app") && info.features.contains("app_list")
                && info.features.contains("heat") && info.features.contains("power") && info.features.contains("display"),
            "the agent (" + info.version + ") can do what GO Battle League, the daily run, the pause for the heat, the lock screen and the layout of the game need when AIPlaysAll plays: " + info.features.join(", ")
        );
    }
    //  The models downloaded from the release on GitHub, each checked against its SHA-256 (here a release
    //  of files on this computer, with the answer of GitHub's API made up).
    {
        const QString github = scratch.path() + "/github";
        const QString pc_models = scratch.path() + "/pc-models-github";
        check(QDir().mkpath(github), "a folder for the release");
        QJsonArray assets;
        for (const QString& name : mobile_model_files()){
            const QByteArray data = ("model " + name).toUtf8();
            QFile file(github + "/" + name);
            check(file.open(QIODevice::WriteOnly) && file.write(data) == data.size(), "the model " + name + " is on the release");
            //  predictor.onnx with a SHA-256 that is not its own: the download must refuse it.
            const QByteArray sha256 = name == "predictor.onnx"
                ? QByteArray(64, '0')
                : QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
            assets.append(QJsonObject{
                {"name", name},
                {"browser_download_url", QUrl::fromLocalFile(github + "/" + name).toString()},
                {"digest", "sha256:" + QString::fromLatin1(sha256)},
            });
        }
        const auto write_release = [&](const QJsonArray& list){
            QFile file(github + "/release.json");
            return file.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
                file.write(QJsonDocument(QJsonObject{{"tag_name", "go-models-1"}, {"assets", list}}).toJson()) > 0;
        };
        const QString release = QUrl::fromLocalFile(github + "/release.json").toString();
        QString message;
        check(write_release(assets), "the answer of GitHub's API");
        check(!download_mobile_models(pc_models, message, {}, release) && message.contains("predictor.onnx") && message.contains("not the one"),
              "a model that is not the one GitHub names is refused: " + message);
        check(!QFile::exists(pc_models + "/predictor.onnx") && !QFile::exists(pc_models + "/predictor.onnx.part"),
              "and it is not put among the models");
        for (int i = 0; i < assets.size(); i++){
            QJsonObject asset = assets[i].toObject();
            if (asset.value("name").toString() == "predictor.onnx"){
                const QByteArray data = QByteArray("model predictor.onnx");
                asset["digest"] = "sha256:" + QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
                assets[i] = asset;
            }
        }
        check(write_release(assets), "the answer of GitHub's API, now right");
        check(download_mobile_models(pc_models, message, {}, release) && message.contains("from GitHub"), "the models are downloaded: " + message);
        bool same = true;
        for (const QString& name : mobile_model_files()){
            QFile file(pc_models + "/" + name);
            same = same && file.open(QIODevice::ReadOnly) && file.readAll() == ("model " + name).toUtf8();
        }
        check(same, "each model is on this computer as the release has it");
        check(download_mobile_models(pc_models, message, {}, release) && message.startsWith("The models are in"),
              "a second time nothing is downloaded: " + message);
        QFile::remove(pc_models + "/model_detector_map_v2.onnx");
        check(write_release(QJsonArray()), "a release without its files");
        check(!download_mobile_models(pc_models, message, {}, release) && message.contains("model_detector_map_v2.onnx"),
              "a release without a model says which: " + message);
    }
    {
        QImage picture;
        error.clear();
        const bool fine = phone.screen(picture, &error);
        check(fine, "the screen is a picture: " + error);
        check(picture.width() == 48 && picture.height() == 96, "of the size of the screen the phone gave");
        const QColor colour = picture.isNull() ? QColor() : picture.pixelColor(10, 10);
        check(colour.red() == 200 && colour.green() == 30 && colour.blue() == 30, "and the colours are those of the phone");
    }

    //  What it presses.
    const QStringList before = read_lines(adb_log);
    error.clear();
    check(phone.tap(300, 400, 120, &error), "a tap: " + error);
    check(phone.tap(5, 6, 80, &error), "a tap of 80 milliseconds");
    check(phone.swipe(1, 2, 3, 4, 300, &error), "a swipe: " + error);
    check(phone.swipes({{1, 2, 3, 4, 100}, {5, 6, 7, 8, 200}}, &error), "swipes: " + error);
    check(phone.key("BACK", &error), "a key: " + error);
    check(phone.text("a b", &error), "a text: " + error);
    check(phone.wake(&error), "waking: " + error);
    {
        QString out;
        check(phone.touch({{"DOWN", 1, 2}, {"MOVE", 3, 4}, {"UP", 5, 6}}, out, &error), "touch events (agent 0.2.2): " + error);
        QString refused;
        check(!phone.touch({{"PRESS", 1, 2}}, out, &refused) && !refused.isEmpty(), "a touch event that does not exist is refused (" + refused + ")");
    }
    const QStringList pressed = read_lines(adb_log).mid(before.size());
    const QStringList wanted{
        "shell input swipe 300 400 300 400 120",
        "shell input swipe 5 6 5 6 80",
        "shell input swipe 1 2 3 4 300",
        "shell input swipe 1 2 3 4 100; input swipe 5 6 7 8 200",
        "shell input keyevent 4",
        "shell input text 'a%sb'",
        "shell input keyevent 224",
        "shell { input motionevent DOWN 1 2; input motionevent MOVE 3 4; input motionevent UP 5 6; } 2>&1",
    };
    check(pressed == wanted, "the phone was asked just that (" + QString::number(pressed.size()) + " commands)");
    if (pressed != wanted){
        for (const QString& line : pressed){
            report << "         it was asked: " + line;
        }
    }

    //  What is not allowed does not get to the phone.
    {
        const qsizetype count = read_lines(adb_log).size();
        error.clear();
        check(!phone.tap(-1, 5, 120, &error) && !error.isEmpty(), "a tap outside the screen is refused (" + error + ")");
        error.clear();
        check(!phone.key("REBOOT", &error) && !error.isEmpty(), "a key that does not exist is refused (" + error + ")");
        error.clear();
        check(!phone.text("x; reboot", &error) && !error.isEmpty(), "a text that could be a command is refused (" + error + ")");
        check(read_lines(adb_log).size() == count, "none of them reached the phone");
    }

    //  The phone side of the fight loop (issue #30) against this agent and this made-up phone: the touches reach it as the loop asks
    //  for them, the screenshot is the canvas, the live video gives pictures with the time they came in, and a phone that is off is
    //  told in the log.
    {
        using namespace PokemonGo::Phone;
        std::mutex told_lock;
        QStringList told;
        Options options;
        options.folder = scratch.path() + "/loop";
        AgentHost host("127.0.0.1", port, token, options, [&](const QString& line){
            std::lock_guard<std::mutex> lock(told_lock);
            told << line;
        });
        check(host.screen_width() == 1000 && host.screen_height() == 2200, "the host knows the size of the screen (1000 x 2200)");

        {
            const QStringList start = read_lines(adb_log);
            std::unique_ptr<PokemonGo::Loop::Tapper> tapper = host.make_tapper(PokemonGo::Loop::Point{884, 1104}, 70);
            tapper->tap(884, 1104, 120);
            tapper->tap(884, 1104, 0);
            tapper->touch(0, 884, 1104);
            tapper->touch(1, 884, 1104);
            tapper->touch(2, 884, 1104);
            tapper->touch(3, 884, 1104);
            tapper->close();
            const QStringList got = read_lines(adb_log).mid(start.size());
            const QStringList want{
                "shell input swipe 500 1100 500 1100 120",
                "shell input swipe 500 1100 500 1100 1",
                "shell input tap 500 1100",
                "shell input motionevent DOWN 500 1100; sleep 0.08; input motionevent UP 500 1100",
                "shell input swipe 500 1100 500 1100 60",
                "shell input swipe 500 1100 500 1100 220",
            };
            check(got == want, "the touches of the loop reach the phone on the real screen (" + QString::number(got.size()) + " commands)");
            if (got != want){
                for (const QString& line : got){
                    report << "         it was asked: " + line;
                }
            }
        }
        {
            const QStringList start = read_lines(adb_log);
            AgentFingers fingers(phone, 1000, 2200, nullptr);
            fingers.swipes({{884, 1104, 0, 0, 100}, {1768, 2208, 884, 1104, 0}});
            std::vector<PokemonGo::Loop::Stroke> many;
            for (int i = 0; i < 51; i++){
                many.push_back(PokemonGo::Loop::Stroke{0, 0, 884, 1104, 50});
            }
            fingers.swipes(many);
            const QStringList got = read_lines(adb_log).mid(start.size());
            check(got.size() == 3 && got[0] == "shell input swipe 500 1100 0 0 100; input swipe 1000 2200 500 1100 1",
                  "swipes go in one command (a swipe of no time takes a millisecond)");
            check(got.size() == 3 && got[1].count("input swipe") == 50 && got[2].count("input swipe") == 1, "and 51 of them in a command of 50 and one of 1");
        }
        {
            //  A phone that is off: the touch is not lost without a word.
            QFile off(off_file);
            check(off.open(QIODevice::WriteOnly), "the phone is switched off");
            off.close();
            std::unique_ptr<PokemonGo::Loop::Tapper> tapper = host.make_tapper(PokemonGo::Loop::Point{884, 1104}, 70);
            tapper->tap(10, 10, 120);
            tapper->close();
            QFile::remove(off_file);
            std::lock_guard<std::mutex> lock(told_lock);
            check(!told.isEmpty() && told.last().contains("did not reach the phone") && told.last().contains("device offline"),
                  "a touch that did not reach the phone is told in the log (" + (told.isEmpty() ? QString() : told.last()) + ")");
        }
        {
            //  A phone that is there and refuses every touch: a run ends after three of them, and says why.
            QFile refuse(refuse_file);
            check(refuse.open(QIODevice::WriteOnly), "the phone refuses touches");
            refuse.close();
            host.give_up_after(600);
            std::unique_ptr<PokemonGo::Loop::Tapper> tapper = host.make_tapper(PokemonGo::Loop::Point{884, 1104}, 70);
            tapper->tap(10, 10, 120);
            tapper->tap(10, 10, 120);
            tapper->close();
            check(!host.stop() && !host.gone().has_value(), "two touches that are refused do not end the run");
            tapper = host.make_tapper(PokemonGo::Loop::Point{884, 1104}, 70);
            tapper->tap(10, 10, 120);
            tapper->close();
            const QString why = host.gone().value_or(QString());
            check(host.stop() && host.touches_refused() && phone_refuses_touches(why) && why.contains("INJECT_EVENTS"), "three do (" + why + ")");
            {
                //  (the program tells the switch of the phone by the words of this error)
                QString ended = "it went on";
                AgentHost refusing("127.0.0.1", port, token, options, [](const QString&){});
                for (int i = 0; i < 3; i++){
                    (void)refusing.agent().tap(10, 10);
                }
                PokemonGo::Bot::PhoneBot refused(refusing, PokemonGo::Bot::Switches{}, {});
                try{
                    PokemonGo::Bot::run(refused, {}, 600);
                }catch (const PokemonGo::Bot::PhoneGone& e){
                    ended = QString::fromUtf8(e.what());
                }catch (const std::exception& e){
                    ended = "another error: " + QString::fromUtf8(e.what());
                }
                check(phone_refuses_touches(ended), "and the run ends with those words (" + ended + ")");
            }
            QFile::remove(refuse_file);
            tapper = host.make_tapper(PokemonGo::Loop::Point{884, 1104}, 70);
            tapper->tap(10, 10, 120);
            tapper->close();
            check(!host.stop() && !host.touches_refused(), "and a touch that is taken ends that");
            host.give_up_after(-1);
        }
        {
            error.clear();
            cv::Mat canvas;
            try{
                canvas = host.screenshot();
            }catch (const std::exception& e){
                error = e.what();
            }
            check(canvas.cols == 1768 && canvas.rows == 2208 && canvas.type() == CV_8UC3, "the screenshot is on the canvas of the bot: " + error);
            const cv::Vec3b middle = canvas.empty() ? cv::Vec3b() : canvas.at<cv::Vec3b>(1000, 800);
            check(middle[2] == 200 && middle[1] == 30 && middle[0] == 30, "with the colours of the phone (as blue, green, red)");
            //  (the screenshot is 48 x 96: the real screen is what it says, as spin_stop._normalize does)
            check(host.screen_width() == 48 && host.screen_height() == 96, "the size of the real screen is the size of the screenshot");
            const QStringList start = read_lines(adb_log);
            std::unique_ptr<PokemonGo::Loop::Tapper> tapper = host.make_tapper(PokemonGo::Loop::Point{884, 1104}, 70);
            tapper->tap(884, 1104, 120);
            tapper->close();
            const QStringList got = read_lines(adb_log).mid(start.size());
            check(got == QStringList{"shell input swipe 24 48 24 48 120"}, "and the touches go by it from then on");
            const QString stuck = options.folder + "/pictures/g_stuck.png";
            QFile::remove(stuck);
            check(host.keep_stuck_picture() && QImage(stuck).size() == QSize(1768, 2208), "what the game showed is kept before it is started again");
        }
        //  A foldable phone that is unfolded: the live video (432 x 540) has another shape than the screen of the last screenshot. That picture
        //  is not used until a screenshot said how big the screen is; when it says the same as before, the video is used after all.
        //  (Without FFmpeg the video is the JPEG picture of the test, which has the shape of the screen.)
        if (ffmpeg_library().ok){
            std::mutex seen_lock;
            QStringList seen;
            AgentHost looker("127.0.0.1", port, token, options, [&](const QString& line){
                std::lock_guard<std::mutex> lock(seen_lock);
                seen << line;
            });
            (void)looker.screenshot();
            const auto told_shape = [&]{
                std::lock_guard<std::mutex> lock(seen_lock);
                return (int)seen.filter("another shape than the screen of 48x96").size();
            };
            bool used = false;
            for (int i = 0; i < 200 && told_shape() == 0; i++){             //  (the video needs a moment to start)
                used = used || looker.live_picture().has_value();
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            check(told_shape() == 1 && !used, "a live picture of another shape than the screen is not used, and the log says so");
            for (int i = 0; i < 3; i++){
                used = used || looker.live_picture().has_value();
            }
            {
                long long serial = -1;
                double when = 0;
                cv::Mat small;
                PokemonGo::Loop::Stream* fight = looker.stream();
                check(!used && looker.live_frames(0.3, 0.05).empty() && fight != nullptr && !fight->wait_new(-1, 2.0, 0.0, serial, when, small),
                      "nor one after it, also not in a fight, as long as there was no screenshot");
            }
            (void)looker.screenshot();
            std::optional<std::pair<cv::Mat, double>> live;
            for (int i = 0; i < 200 && !live.has_value(); i++){
                live = looker.live_picture();
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            check(live.has_value() && live->first.cols == 1768 && live->first.rows == 2208 && told_shape() == 1,
                  "after a screenshot that says the same size it is");
            looker.screen_changed();
            check(!looker.live_picture().has_value(), "a display that was given another size is looked at with a screenshot first");
            (void)looker.screenshot();
            check(looker.live_picture().has_value(), "and then with the live video again");
        }
        //  The repairs of new screens (docs/RECOGNITION.md) on the phone: a tap that goes to another place, a card that is taken away, the map.
        {
            Options repaired = options;
            repaired.folder = scratch.path() + "/repaired";
            QDir().mkpath(repaired.folder + "/recognition");
            QFile own(repaired.folder + "/recognition/own.json");
            const QByteArray red = R"("if": {"pixels": [{"at": [0.4, 0.4], "color": [200, 30, 30]}, {"at": [0.6, 0.6], "color": [200, 30, 30]}]})";
            const QByteArray repairs = R"({"format": 1, "game": "pokemon-go", "number": 1, "date": "2026-12-26", "repairs": [)"
                R"({"id": "moved", "kind": "place", "why": "Test", "from": [0.4, 0.4, 0.6, 0.6], "to": [0.25, 0.75], )" + red + "},"
                R"({"id": "team-up", "kind": "words", "why": "Test", "read": "TEAM UP", "means": "BATTLE PARTY"},)"
                R"({"id": "in-the-way", "kind": "card", "why": "Test", "on": ["start"], "do": [{"tap": [0.5, 0.25]}], )" + red + "},"
                R"({"id": "red-map", "kind": "screen", "why": "Test", "is": "mapScreen", )" + red + "}]}";
            check(own.open(QIODevice::WriteOnly) && own.write(repairs) == repairs.size(), "a file of repairs of one's own");
            own.close();
            QStringList said;
            repaired.repairs = std::make_shared<PokemonGo::Repair::Kit>(repaired.folder, [&](const QString& line, bool){ said << line; });
            AgentHost fixed("127.0.0.1", port, token, repaired, [&](const QString& line){ said << line; });
            const QStringList start = read_lines(adb_log);
            const cv::Mat canvas = fixed.screenshot();
            fixed.tap(884, 1104);
            fixed.tap(884, 200);
            fixed.press(884, 1104, 120);
            const bool reads = PokemonGo::Text::Reader().available();       //  (without the reader nothing is known of a button: no repair touches it)
            check(!fixed.repaired(canvas, "menusScreen") && fixed.repaired(canvas, PokemonGo::Repair::AT_START) == reads, "a card is only taken away where the repair says so");
            const QStringList got = read_lines(adb_log).mid(start.size()).filter("input");
            const QString place = reads ? "shell input swipe 12 72 12 72 120" : "shell input swipe 24 48 24 48 120";
            QStringList taps{place, "shell input swipe 24 9 24 9 120", "shell input swipe 24 48 24 48 120"};
            if (reads){
                taps << "shell input swipe 24 24 24 24 120";
            }
            check(got == taps, "a repaired place gets the tap, the others stay, and the card is tapped (" + got.join(" | ") + "; " + said.join(" | ") + ")");
            check(fixed.on_map(canvas) && !host.on_map(canvas), "and what the repair calls the map is the map");

            //  The same with a text reader that does not start.
            Options blind = repaired;
            blind.tesseract = scratch.path() + "/no-tesseract";
            QStringList blind_said;
            AgentHost unread("127.0.0.1", port, token, blind, [&](const QString& line){ blind_said << line; });
            const QStringList until_then = read_lines(adb_log);
            unread.tap(884, 1104);
            check(!unread.repaired(canvas, PokemonGo::Repair::AT_START), "without a reading no card is taken away");
            const QStringList touched = read_lines(adb_log).mid(until_then.size()).filter("input");
            check(touched == QStringList{"shell input swipe 24 48 24 48 120"} && !blind_said.filter("could not be").isEmpty(),
                  "and a tap stays where it was (" + touched.join(" | ") + "; " + blind_said.join(" | ") + ")");

            //  What is thrown away goes by what the game says, not by a repair of words.
            if (reads){
                cv::Mat label(120, 700, CV_8UC3, cv::Scalar(255, 255, 255));
                cv::putText(label, "TEAM UP", cv::Point(40, 85), cv::FONT_HERSHEY_SIMPLEX, 2.2, cv::Scalar(0, 0, 0), 6, cv::LINE_AA);
                const QString other = fixed.ocr_line(label, 1);
                QString itself;
                {
                    const AgentHost::AsItSays names(fixed);
                    itself = fixed.ocr_line(label, 1);
                }
                check(other == "BATTLE PARTY" && itself == "TEAM UP", "a repair of words counts, but not in the bag (" + other + ", " + itself + ")");
            }
        }
        //  The walk around a fight and the start of the game (Flow::Host and Start::Host) against the same agent: the real screen is 48 x 96
        //  now, a press of the walk is a press of 120 ms, a swipe is one swipe, BACK is the key, and the game is closed and started by
        //  /v1/app.
        {
            const QString game = "com.nianticlabs.pokemongo";
            const QString monkey_file = scratch.path() + "/monkey";
            const QStringList start = read_lines(adb_log);
            host.tap(884, 1104);
            host.swipe(884, 1500, 884, 700, 300);
            host.back();
            const QStringList got = read_lines(adb_log).mid(start.size());
            check(got == QStringList{"shell input swipe 24 48 24 48 120", "shell input swipe 24 65 24 30 300", "shell input keyevent 4"},
                  "a tap, a swipe and BACK of the walk reach the phone (" + got.join(" | ") + ")");
            const double wall = host.wall();
            check(std::abs(wall - (double)QDateTime::currentSecsSinceEpoch()) < 5.0, "the clock of the walk is the clock of the day");
            check(std::abs(host.monotonic() - now_seconds()) < 1.0, "and the other clock is the steady one");

            //  A phone that is off: BACK that does not arrive is an error (adb raises in gamebot.py), a press is told in the log.
            {
                QFile off(off_file);
                check(off.open(QIODevice::WriteOnly), "the phone is switched off");
                off.close();
                std::string what;
                try{
                    host.back();
                }catch (const std::exception& e){
                    what = e.what();
                }
                check(what.find("BACK did not reach the phone") != std::string::npos && what.find("device offline") != std::string::npos,
                      "BACK that does not reach the phone throws (" + QString::fromStdString(what) + ")");
                std::string closing;
                try{
                    host.stop_game();
                }catch (const std::exception& e){
                    closing = e.what();
                }
                check(closing.find("closing the game failed") != std::string::npos && closing.find("device offline") != std::string::npos,
                      "closing the game when the phone is off throws (" + QString::fromStdString(closing) + ")");
                host.start_game();
                PokemonGo::Start::Launch failed = host.start_state();
                for (int i = 0; failed.running && i < 200; i++){
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    failed = host.start_state();
                }
                check(!failed.running && failed.code != 0 && failed.error.contains("device offline"), "a start that does not get to the phone is a start that failed");
                host.start_end();
                QFile::remove(off_file);
            }

            //  Closing and starting the game.
            const QStringList closing_start = read_lines(adb_log);
            host.stop_game();
            host.start_game();
            PokemonGo::Start::Launch launch = host.start_state();
            for (int i = 0; launch.running && i < 200; i++){
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                launch = host.start_state();
            }
            host.start_end();
            const QStringList closed = read_lines(adb_log).mid(closing_start.size());
            check(closed == QStringList{"shell am force-stop " + game, "shell monkey -p " + game + " -c android.intent.category.LAUNCHER 1"},
                  "the game is closed and started with the commands of the bot (" + closed.join(" | ") + ")");
            check(!launch.running && launch.code == 0 && launch.error.isEmpty(), "and the start ends well");

            //  A start that fails says what monkey said; one that does not come back is let go of.
            {
                QFile out(monkey_file);
                check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the fake monkey is told to fail");
                out.write("fail:** No activities found to run, monkey aborted.");
            }
            host.start_game();
            PokemonGo::Start::Launch failed = host.start_state();
            for (int i = 0; failed.running && i < 200; i++){
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                failed = host.start_state();
            }
            check(!failed.running && failed.code == 1 && failed.error.contains("No activities found"), "a start that fails says what monkey said (" + failed.error + ")");
            {
                QFile out(monkey_file);
                check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the fake monkey is told to hang");
                out.write("hang:30");
            }
            const double began = now_seconds();
            host.start_game();
            check(now_seconds() - began < 5.0, "the start of the game is not waited for");
            const PokemonGo::Start::Launch running = host.start_state();
            check(running.running && running.code == 0 && running.error.isEmpty(), "a start that does not come back is still running");
            host.start_end();
            MobileLaunch gone;
            error.clear();
            check(!phone.app_state(game, gone, &error) && error.contains("was not started"), "and is let go of (" + error + ")");
            QFile::remove(monkey_file);

            //  The apps that are installed: the Play Store one first, an app that could not be started left out.
            {
                QStringList installed;
                error.clear();
                check(phone.app_list(installed, &error), "the installed apps are asked for: " + error);
                check(installed == QStringList({game, game + ".ares"}), "the Play Store one first, the app of another name left out (" + installed.join(", ") + ")");
                check(read_lines(adb_log).last() == "shell pm list packages pokemongo", "from `pm list packages`");
            }

            //  The temperature: the battery of the phone (31.2 degrees in the fake one).
            {
                std::optional<double> battery;
                error.clear();
                check(phone.heat(battery, &error), "the temperature is asked for: " + error);
                check(battery.has_value() && std::abs(*battery - 31.2) < 1e-9, "the battery of the phone is 31.2 degrees (" + QString::number(battery.value_or(-99)) + ")");
                check(read_lines(adb_log).last() == "shell dumpsys battery", "from `dumpsys battery`");
            }

            //  The power of the phone (agent 0.2.5): awake and no lock screen in the fake one, what the files of the fake phone say when they are there.
            {
                const auto say = [&](const QString& file, const QByteArray& text){
                    QFile out(file);
                    check(out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(text) >= 0, "the fake phone is told what to say");
                };
                bool awake = false;
                bool locked = true;
                error.clear();
                check(phone.power_awake(awake, &error) && awake, "the phone is awake: " + error);
                check(read_lines(adb_log).last() == "shell dumpsys power", "from `dumpsys power`");
                check(phone.power_locked(locked, &error) && !locked, "and shows no lock screen: " + error);
                check(read_lines(adb_log).last() == "shell dumpsys window", "from `dumpsys window`");
                say(power_file, "  mWakefulness=Asleep\n");
                check(phone.power_awake(awake, &error) && !awake, "a phone that sleeps is not awake");
                say(power_file, "  mWakefulness=Dozing\n");
                check(phone.power_awake(awake, &error) && !awake, "nor one that dozes");
                say(window_file, "  mCurrentFocus=null\n  isKeyguardShowing=true\n");
                check(phone.power_locked(locked, &error) && locked, "a phone with a lock screen says so");
                error.clear();
                check(phone.unlock(&error), "the lock screen is dismissed: " + error);
                check(read_lines(adb_log).last() == "shell wm dismiss-keyguard", "with `wm dismiss-keyguard`");
                {
                    QFile off(off_file);
                    check(off.open(QIODevice::WriteOnly), "the phone is switched off");
                    off.close();
                    error.clear();
                    awake = true;
                    check(!phone.power_awake(awake, &error) && error.contains("device offline"), "a phone that is off is no answer (" + error + ")");
                    error.clear();
                    locked = false;
                    check(!phone.power_locked(locked, &error) && error.contains("device offline"), "neither is it for the lock screen (" + error + ")");
                    error.clear();
                    check(!phone.unlock(&error) && error.contains("device offline"), "and the lock screen is not dismissed (" + error + ")");
                    QFile::remove(off_file);
                }
                QFile::remove(power_file);
                QFile::remove(window_file);
                check(phone.power_awake(awake, &error) && awake && phone.power_locked(locked, &error) && !locked, "it is awake and unlocked again when the files are gone");
                {
                    QStringList focus;
                    QStringList app;
                    say(window_file, "  mCurrentFocus=null\n  mCurrentFocus=Window{7a u0 com.android.chrome/.Main}\n  mFocusedApp=ActivityRecord{8b u0 com.android.chrome/.Main t9}\n");
                    check(phone.power_front(focus, app, &error) && focus == QStringList{"com.android.chrome/.Main"} && app == focus, "it says what is in front: " + error);
                    say(window_file, "  mCurrentFocus=Window{7a u0 Application Not Responding: com.x}\n  mFocusedApp=null\n");
                    check(phone.power_front(focus, app, &error) && focus == QStringList{"Application Not Responding: com.x"} && app.isEmpty(), "also a window that is no app");
                    QFile::remove(window_file);
                }
            }

            //  The display (agent 0.2.6): what `wm size` says, the files of the agent, and the steps of a change (record, size, reset, forget).
            {
                const auto write_text = [&](const QString& file, const QByteArray& text){
                    QFile out(file);
                    check(out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(text) >= 0, "a file of the fake phone is written");
                };
                QString wm;
                error.clear();
                check(phone.display_wm(wm, &error) && wm == "Physical size: 1080x2340\nOverride size: 1000x2200\n", "the display size is what `wm size` says (" + wm + ") " + error);
                check(read_lines(adb_log).last() == "shell wm size", "asked with `wm size`");
                MobileDisplayFiles files;
                error.clear();
                check(phone.display_files(files, &error) && !files.record.has_value() && !files.allow && !files.no_adapt, "the agent has no record and no switch file yet: " + error);
                check(QDir::fromNativeSeparators(files.record_path) == home_folder + "/gamebot_wm_override.json"
                      && QDir::fromNativeSeparators(files.allow_path) == home_folder + "/gamebot_allow_unsupported"
                      && QDir::fromNativeSeparators(files.no_adapt_path) == home_folder + "/gamebot_no_display_change",
                      "the files are in the home folder of the agent (" + files.record_path + ")");
                const QStringList before_display = read_lines(adb_log);
                error.clear();
                check(!phone.display_size("1080x1348", &error) && error.contains("write down"), "a size is not set before it is written down (" + error + ")");
                check(read_lines(adb_log) == before_display, "and the phone did not hear of it");
                QJsonObject record;
                record["set"] = "1080x1348";
                record["time"] = 1234.5;
                record["model"] = "Fake";
                record["was"] = "1080x2340";
                error.clear();
                check(phone.display_record(record, &error), "what is going to be changed is written down: " + error);
                check(phone.display_files(files, &error) && files.record.has_value()
                      && QJsonDocument::fromJson(files.record->toUtf8()).object() == record, "and the agent has it as it was said");
                QJsonObject command = record;
                command["set"] = "1080x1348; reboot";
                error.clear();
                check(!phone.display_record(command, &error) && !error.isEmpty(), "a size that could be a command is not written down (" + error + ")");
                error.clear();
                check(!phone.display_size("1080x1349", &error) && error.contains("write down"), "a size that the record does not name is not set (" + error + ")");
                write_text(wm_file, "");
                error.clear();
                check(phone.display_size("1080x1348", &error), "the size that the record names is set: " + error);
                check(read_lines(adb_log).last() == "shell wm size 1080x1348", "with `wm size`");
                check(phone.display_wm(wm, &error) && wm == "Physical size: 1080x2340\nOverride size: 1080x1348\n", "and `wm size` says so (" + wm + ")");
                write_text(home_folder + "/gamebot_no_display_change", "");
                error.clear();
                check(phone.display_files(files, &error) && files.no_adapt, "a switch file that is there is seen");
                check(!phone.display_size("1080x1348", &error) && error.contains("is not changed"), "and the size is not set while it is there (" + error + ")");
                QFile::remove(home_folder + "/gamebot_no_display_change");
                error.clear();
                check(phone.display_reset(&error), "the size is put back: " + error);
                check(read_lines(adb_log).last() == "shell wm size reset", "with `wm size reset`");
                check(phone.display_wm(wm, &error) && wm == "Physical size: 1080x2340\n", "and `wm size` says no override any more (" + wm + ")");
                check(phone.display_forget(&error) && phone.display_files(files, &error) && !files.record.has_value(), "the record is forgotten");
                {
                    QFile off(off_file);
                    check(off.open(QIODevice::WriteOnly), "the phone is switched off");
                    off.close();
                    error.clear();
                    check(!phone.display_wm(wm, &error) && error.contains("device offline"), "a phone that is off says no size (" + error + ")");
                    error.clear();
                    check(!phone.display_reset(&error) && error.contains("device offline"), "and does not put it back (" + error + ")");
                    QFile::remove(off_file);
                }
                QFile::remove(wm_file);
            }

            //  What the agent refuses.
            const QStringList count = read_lines(adb_log);
            error.clear();
            check(!phone.app_stop("com.android.settings", &error) && !error.isEmpty(), "an app that is not Pokémon GO is not closed (" + error + ")");
            error.clear();
            check(!phone.app_start("com.nianticlabs.pokemongo; reboot", &error) && !error.isEmpty(), "a package that could be a command is refused (" + error + ")");
            check(read_lines(adb_log).size() == count.size(), "none of them reached the phone");

            //  The day on which the battles were done is kept in the folder of the bot (battle_done.json of gamebot.py).
            check(!host.battles_done_today(), "the battles are not done before the Battle screen says so");
            host.mark_battles_done();
            check(host.battles_done_today(), "the day on which the Battle screen showed a grey BATTLE button is written down");
            QFile done(options.folder + "/battle_done.json");
            check(done.open(QIODevice::ReadOnly), "in battle_done.json");
            const QJsonObject done_object = QJsonDocument::fromJson(done.readAll()).object();
            check(done_object.size() == 1 && done_object.value(host.package()).toString() == PokemonGo::Phone::today_text()
                  && QDate::fromString(done_object.value(host.package()).toString(), "yyyy-MM-dd").isValid(), "as the day of the app, like \"2026-11-22\"");
            done.close();
            {
                //  Each app is another account: the battles of one are done, those of the other are not.
                const QString first = host.package();
                host.set_package(first + ".ares");
                check(!host.battles_done_today(), "the battles of another app are not done with those of this one");
                host.mark_battles_done();
                check(host.battles_done_today(), "until its own BATTLE button is grey");
                host.set_package(first);
                check(host.battles_done_today(), "and those of the first app stay done");
            }
            {
                QFile out(options.folder + "/battle_done.json");
                check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the file of another day can be written");
                out.write(QJsonDocument(QJsonObject{{host.package(), "2001-01-01"}}).toJson());
            }
            check(!host.battles_done_today(), "a day that is gone is not today");
            {
                QFile out(options.folder + "/battle_done.json");
                check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the file can be written");
                out.write("{not json");
            }
            check(!host.battles_done_today(), "a file that is no file is nothing done");
            QFile::remove(options.folder + "/battle_done.json");

            //  What only the program knows.
            check(host.day_count("won").isEmpty() && host.team_names().isEmpty() && host.fighters({}).empty() && !host.no_more(),
                  "without a program nothing is known of the day, the team or the time");
            host.beat();
            int beats = 0;
            PokemonGo::Phone::Hooks hooks;
            hooks.day_count = [](const QString& key){ return "(today: 3 " + key + ")"; };
            hooks.team_names = []{ return QStringList{"Medicham", "Azumarill"}; };
            hooks.fighters = [](const PokemonGo::Nav::Lines&){ return std::vector<std::pair<QString, int>>{{"Medicham", 1490}}; };
            hooks.no_more = []{ return true; };
            hooks.beat = [&]{ beats++; };
            host.set_hooks(hooks);
            check(host.day_count("lost") == "(today: 3 lost)" && host.team_names() == QStringList{"Medicham", "Azumarill"} && host.fighters({}).size() == 1 && host.no_more(),
                  "the program tells the count of the day, the team and the time");
            host.beat();
            check(beats == 1, "and is told that the bot is alive");

            //  The screen classifier: without models every screen is unknown; with them it says one of the nine.
            std::pair<QString, double> guess = host.screen_class(cv::Mat(2208, 1768, CV_8UC3, cv::Scalar(10, 20, 30)));
            check(guess.first == "onbekend" && guess.second == 0.0, "without models the screen is unknown");
            {
                std::lock_guard<std::mutex> lock(told_lock);
                check(!told.isEmpty() && told.last().contains("the screen classifier cannot be used here"), "and that is told once");
            }
            //  AIPlaysAll spins itself (AIPlaysAll_PokemonGoBot): what is not ported yet is switched off, and a catch screen is left with the
            //  run-away button.
            {
                PokemonGo::Bot::Switches asked{{"spin", true}, {"catch", false}, {"rocket_fight", true}, {"quests", true}, {"bag_clean", true},
                                               {"heat_pause", true}, {"fast_look", true}, {"gifts_open", true}, {"daily_cycle", true}, {"teams_weekly", true}};
                //  The picture of the fake phone is 48 x 96: not the shape the bot is written for.  Where that is not what is tested the bot is told to play on
                //  anyway (the file of ~/gamebot_allow_unsupported), as a person with a phone of another shape does.
                const QString allow_file = home_folder + "/gamebot_allow_unsupported";
                {
                    QFile out(allow_file);
                    check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "the bot is told to play on a screen of any shape");
                }
                PokemonGo::Bot::PhoneBot bot(host, asked, {{"throw_target", "great"}, {"berries", "razz, nanab"}});
                check(bot.wanted("spin") && bot.setting("fast_look", false) && !bot.wanted("catch") && bot.setting("rocket_fight", false)
                      && bot.setting("quests", false) && bot.setting("bag_clean", false) && bot.setting("heat_pause", false) && bot.wanted("gifts_open")
                      && bot.wanted("daily_cycle") && bot.wanted("teams_weekly"),
                      "AIPlaysAll plays with what is ported (the gifts, the GO Pass, Team GO Rocket, the clean-up of the bag, the daily run and the weekly round of the teams too)");
                {
                    //  The heat: the pause is played when the agent can tell the temperatures, and not when it cannot.
                    check(PokemonGo::Bot::playable(asked, true).at("heat_pause") && !PokemonGo::Bot::playable(asked).at("heat_pause")
                          && !PokemonGo::Bot::playable(asked, false).at("heat_pause"), "the pause for the heat is played only with an agent that tells the temperatures");
                    check(PokemonGo::Bot::playable(PokemonGo::Bot::Switches{{"heat_pause", false}}, true).at("heat_pause") == false,
                          "and it stays off when the person switched it off");
                    check(host.reads_heat(), "the fake agent tells the temperatures");
                    //  The sight diary (only the numbers here: no folder) and the bars of the map looks from sight-thresholds.json.
                    check(bot.setting("sight_vote", false) && bot.setting("sight_filters", false),
                          "the vote over pictures for weak hits on the map and the sight filters are on");
                    {
                        QStringList lines;
                        PokemonGo::Sight::Diary diary(QString(), [&](const QString& line){ lines.append(line); });
                        const cv::Mat dark(400, 300, CV_8UC3, cv::Scalar(20, 20, 20));
                        const cv::Mat light(400, 300, CV_8UC3, cv::Scalar(200, 200, 200));
                        const PokemonGo::Models::Detection hit{"pokemon", 0.45, 100, 200, 30, 40};
                        diary.look(1.0, light, {PokemonGo::Brain::RawHit{hit, 'w'}}, false);
                        diary.event("tap", 100, 200, 0.45);
                        diary.outcome(2.0, true, "encounterScreen");
                        diary.look(3.0, dark, {}, true);
                        diary.event("vote_yes", 50, 60, 0.3);
                        diary.event("tap", 50, 60, 0.3);
                        diary.outcome(4.0, false, "mapScreen");
                        const QString sum = diary.summary();
                        check(sum.contains("1 of 2 taps") && sum.contains("0.4-0.5: 1/1") && sum.contains("0.25-0.4: 0/1")
                              && sum.contains("day 1/1, night 0/1") && sum.contains("1 of 1 weak hits") && sum.contains("0/1 of those opened"),
                              "the sight diary counts the taps by how sure, by day and night and by the vote: " + sum);
                        check(PokemonGo::Sight::band(0.39) == "0.25-0.4" && PokemonGo::Sight::band(0.7) == "0.7+", "the bands of how sure");
                    }
                    {
                        //  A full diary: the pictures of the oldest day make room for those of now.
                        QTemporaryDir full;
                        const QString sight = full.path() + "/sight";
                        const auto put = [&](const QString& name, int bytes){
                            QFile out(sight + "/" + name);
                            return out.open(QIODevice::WriteOnly) && out.write(QByteArray(bytes, 'x')) == bytes;
                        };
                        check(QDir().mkpath(sight + "/20261209") && QDir().mkpath(sight + "/20261210") && QDir().mkpath(sight + "/mine")
                              && put("20261209/005207_343_1.jpg", 40000) && put("20261209/005307_343_2.jpg", 40000) && put("20261210/010000_000_1.jpg", 40000)
                              && put("mine/a.jpg", 1000) && put("20261209.jsonl", 10), "a full diary is made");
                        QStringList lines;
                        const cv::Mat light(400, 300, CV_8UC3, cv::Scalar(200, 200, 200));
                        const auto look = [&](PokemonGo::Sight::Diary& diary){
                            diary.look(1.0, light, {}, false);
                            diary.event("tap", 100, 200, 0.45);
                            diary.outcome(2.0, true, "encounterScreen");
                        };
                        const QString today = sight + "/" + QDate::currentDate().toString("yyyyMMdd");
                        {
                            PokemonGo::Sight::Diary diary(full.path(), [&](const QString& line){ lines.append(line); }, 100000);
                            look(diary);
                        }
                        check(!QDir(sight + "/20261209").exists() && QFile::exists(sight + "/20261210/010000_000_1.jpg") && QFile::exists(sight + "/20261209.jsonl")
                              && QFile::exists(sight + "/mine/a.jpg") && QDir(today).entryList(QStringList{"*.jpg"}).size() == 1,
                              "the pictures of the oldest day made room for a new one (" + lines.join(" | ") + ")");
                        lines.clear();
                        {
                            PokemonGo::Sight::Diary diary(full.path(), [&](const QString& line){ lines.append(line); }, 10);
                            look(diary);
                        }
                        check(QDir(today).entryList(QStringList{"*.jpg"}).size() == 1 && QFile::exists(sight + "/mine/a.jpg")
                              && lines.join(" ").contains("no more pictures today"), "the pictures of today stay, and no new one comes (" + lines.join(" | ") + ")");
                    }
                    {
                        const QString file = home_folder + "/sight-thresholds.json";
                        QFile out(file);
                        check(out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write("{\"pokemon\": 0.45, \"vote\": 2}") > 0,
                              "a file with other bars is written");
                        out.close();
                        PokemonGo::Brain::Thresholds th = PokemonGo::Brain::default_thresholds();
                        QString said;
                        check(PokemonGo::Sight::load_thresholds(file, th, said) && std::abs(th.pokemon - 0.45) < 1e-9 && std::abs(th.vote - 0.25) < 1e-9
                              && std::abs(th.weak - 0.35) < 1e-9, "sight-thresholds.json sets the bar of a Pokémon and leaves a wrong one alone: " + said);
                        QFile::remove(file);
                        check(!PokemonGo::Sight::load_thresholds(file, th, said), "no file: the usual bars");
                    }
                    const std::pair<std::optional<double>, std::optional<double>> heat = bot.read_heat();
                    check(heat.first.has_value() && std::abs(*heat.first - 31.2) < 1e-9, "the bot reads the battery of the phone (31.2 degrees)");
                }
                {
                    //  The lock screen: the bot asks the agent whether the phone is awake and locked, and takes the lock screen away like by hand.
                    const auto say = [&](const QString& file, const QByteArray& text){
                        QFile out(file);
                        check(out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(text) >= 0, "the fake phone is told what to say");
                    };
                    const auto throws = [&](const std::function<void()>& what){
                        try{
                            what();
                        }catch (const std::runtime_error&){
                            return true;
                        }
                        return false;
                    };
                    check(host.reads_power(), "the fake agent can say whether the phone is awake and locked");
                    check(bot.power_state().contains("mWakefulness=Awake") && !bot.keyguard_showing(), "the bot sees an awake phone without a lock screen");
                    say(power_file, "  mWakefulness=Asleep\n");
                    check(!bot.power_state().contains("mWakefulness=Awake"), "and one that sleeps");
                    say(window_file, "  mShowingLockscreen=true\n");
                    check(bot.keyguard_showing(), "and one with a lock screen");
                    bot.dismiss_keyguard();
                    check(read_lines(adb_log).last() == "shell wm dismiss-keyguard", "which is dismissed with the command of Android");
                    //  The lock screen that stays (a PIN): the bot tries once more with a swipe, says it failed, and goes on.
                    const qsizetype before_unlock = read_lines(adb_log).size();
                    check(!PokemonGo::Lock::unlock(bot), "a lock screen that stays is not taken away");
                    const QStringList after_unlock = read_lines(adb_log).mid(before_unlock);
                    check(after_unlock.size() >= 4 && after_unlock.at(0) == "shell dumpsys window" && after_unlock.at(1) == "shell wm dismiss-keyguard"
                          && after_unlock.at(2) == "shell dumpsys window" && after_unlock.at(3).startsWith("shell input swipe"),
                          "after the dismiss it looks again and swipes (" + after_unlock.join(" | ") + ")");
                    //  In a run it is tried three times; then the person is told once, and the bot waits until the phone is unlocked.
                    bot.set_waits(PokemonGo::Bot::Waits{0, 1000, 0.2, 0.6, 60, 300});
                    int pin_told = 0;
                    bot.set_person_report([&](const QString& title, const QString& what){
                        pin_told += title == "The phone is locked" && what.contains("PIN") ? 1 : 100;
                        QFile::remove(window_file);
                    });
                    const qsizetype before_waiting = read_lines(adb_log).size();
                    bot.unlock();
                    const QStringList waited = read_lines(adb_log).mid(before_waiting);
                    check(pin_told == 1 && !bot.keyguard_showing() && waited.filter("shell input swipe").size() == 3,
                          "a lock screen with a PIN is waited for (" + waited.join(" | ") + ")");
                    //  A phone that says "locked" while the game is in front does not hold up the run.
                    {
                        QFile two_things(window_file);
                        check(two_things.open(QIODevice::WriteOnly | QIODevice::Truncate)
                              && two_things.write("  isKeyguardShowing=true\n  mCurrentFocus=Window{7a u0 com.nianticlabs.pokemongo/.UnityMainActivity}\n") > 0, "the fake phone says two things");
                    }
                    const qsizetype before_nothing = read_lines(adb_log).size();
                    bot.unlock();
                    check(pin_told == 1 && bot.keyguard_showing() && read_lines(adb_log).mid(before_nothing).filter("dumpsys window").size() == read_lines(adb_log).size() - before_nothing,
                          "a lock screen that nobody sees is not waited for and not touched");
                    QFile::remove(window_file);
                    bot.set_person_report({});
                    check(!PokemonGo::Lock::unlock(bot), "and a phone without a lock screen has nothing to take away");
                    //  A phone that sleeps is woken before the game starts, not minutes later.
                    {
                        const qsizetype before_start = read_lines(adb_log).size();
                        bot.wake_for_start();
                        const QStringList start_lines = read_lines(adb_log).mid(before_start);
                        check(start_lines == QStringList{"shell dumpsys power", "shell input keyevent 224", "shell dumpsys window"},
                              "a phone that sleeps is woken before the game starts (" + start_lines.join(" | ") + ")");
                    }
                    {
                        //  One question that fails does not start the game behind a dark screen or a lock screen.
                        QFile off(off_file);
                        check(off.open(QIODevice::WriteOnly), "the phone does not answer for a moment");
                        off.close();
                        const qsizetype before_start = read_lines(adb_log).size();
                        PoolThread answers([&off_file]{
                            std::this_thread::sleep_for(std::chrono::milliseconds(400));
                            take_away(off_file);
                        });
                        bot.wake_for_start();
                        answers.join();
                        const QStringList start_lines = read_lines(adb_log).mid(before_start);
                        check(start_lines.contains("shell input keyevent 224") && !start_lines.isEmpty() && start_lines.last() == "shell dumpsys window",
                              "a phone that did not answer once is asked again before the game starts (" + start_lines.join(" | ") + ")");
                    }
                    {
                        QFile off(off_file);
                        check(off.open(QIODevice::WriteOnly), "the phone is switched off");
                        off.close();
                        check(throws([&]{ bot.power_state(); }) && throws([&]{ bot.keyguard_showing(); }) && throws([&]{ bot.dismiss_keyguard(); }),
                              "a phone that does not answer is an error, not a yes or a no");
                        QFile::remove(off_file);
                    }
                    QFile::remove(power_file);
                }
                {
                    //  Is Pokémon GO in front?  What the windows of Android mean.
                    using PokemonGo::Bot::Front;
                    const QString go = "com.nianticlabs.pokemongo";
                    const QString go_window = go + "/com.nianticproject.holoholo.libholoholo.unity.UnityMainActivity";
                    const auto means = [&](const QStringList& focus, const QStringList& app){ return PokemonGo::Bot::what_is_in_front(focus, app, go); };
                    check(means({go_window}, {go_window}) == Front::GAME && means({go}, {}) == Front::GAME, "the game is in front");
                    check(means({}, {}) == Front::UNKNOWN && means({"PopupWindow:1a"}, {}) == Front::UNKNOWN, "a phone that does not say it is no reason to stop playing");
                    check(means({"PopupWindow:1a"}, {go_window}) == Front::GAME && means({"com.samsung.android.game.gametools/.Bar"}, {go_window}) == Front::GAME,
                          "something small over the game is still the game");
                    check(means({"NotificationShade"}, {go_window}) == Front::SHADE && means({"StatusBar"}, {go_window}) == Front::SHADE, "the notifications hang over the game");
                    check(means({"com.sec.android.app.launcher/.activities.LauncherActivity"}, {}) == Front::HOME && means({"com.miui.home/.launcher.Launcher"}, {}) == Front::HOME,
                          "the home screen is in front");
                    check(means({"Application Not Responding: " + go}, {go_window}) == Front::BROKEN && means({"Application Error: " + go}, {}) == Front::BROKEN, "the game hangs");
                    check(means({"com.samsung.android.incallui/.call.InCallActivity"}, {}) == Front::CALL && means({"com.whatsapp/.voipcalling.VoipActivityV2"}, {}) == Front::CALL
                          && means({"com.google.android.dialer/com.android.incallui.LegacyInCallActivity"}, {}) == Front::CALL, "there is a call");
                    check(means({"com.google.android.dialer/.extensions.GoogleDialtactsActivity"}, {}) == Front::OTHER, "the app of the dialer is not a call");
                    check(means({"com.android.chrome/.Main"}, {"com.android.chrome/.Main"}) == Front::OTHER
                          && means({"com.google.android.permissioncontroller/.GrantPermissionsActivity"}, {}) == Front::OTHER
                          && means({"org.example.game/com.google.androidbrowserhelper.trusted.LauncherActivity"}, {}) == Front::OTHER, "another app is in front");
                }
                {
                    //  And what the bot does then, when it looks at a screen that it does not know (a grey picture).
                    const cv::Mat grey(2340, 1080, CV_8UC3, cv::Scalar(90, 90, 90));
                    const auto say_front = [&](const QByteArray& what){
                        QFile out(window_file);
                        check(out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write("  mCurrentFocus=Window{7a u0 " + what + "}\n") > 0, "the fake phone has " + QString::fromUtf8(what) + " in front");
                    };
                    const auto looks = [&](qsizetype& touches, QStringList& lines){
                        const qsizetype lines_before = read_lines(adb_log).size();
                        QString thrown;
                        try{
                            bot.screen_class(grey);
                        }catch (const std::runtime_error& e){
                            thrown = QString::fromUtf8(e.what());
                        }
                        lines = read_lines(adb_log).mid(lines_before);
                        touches = lines.filter("shell input").size();
                        return thrown;
                    };
                    qsizetype touches = 0;
                    QStringList lines;
                    using PokemonGo::Bot::Waits;
                    //  Takes the other window away as soon as the phone was asked for something `times` times.
                    const auto away_after = [&](const QString& asked_for, qsizetype times){
                        return PoolThread([&adb_log, &window_file, asked_for, times, from = read_lines(adb_log).size()]{
                            for (int c = 0; c < 1500 && read_lines(adb_log).mid(from).filter(asked_for).size() < times; c++){
                                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                            }
                            take_away(window_file);
                        });
                    };
                    const auto watch = [&](const Waits& waits){
                        bot.set_waits(waits);
                        bot.watch_front(true);
                    };
                    check(looks(touches, lines).isEmpty() && lines.isEmpty(), "outside a run nobody asks what is in front (" + lines.join(" | ") + ")");
                    watch(Waits{0, 1000, 0.2, 0.6, 60, 300});
                    check(looks(touches, lines).isEmpty() && lines == QStringList{"shell dumpsys window"}, "a screen that is not known: is the game in front?  Yes (" + lines.join(" | ") + ")");
                    watch(Waits{60, 1000, 0.2, 0.6, 60, 300});
                    looks(touches, lines);
                    check(looks(touches, lines).isEmpty() && lines.isEmpty(), "and it does not ask that at every look (" + lines.join(" | ") + ")");
                    watch(Waits{0, 1000, 0.2, 0.6, 60, 300});
                    say_front("NotificationShade");
                    PoolThread shade = away_after("shell input keyevent 4", 1);
                    QString why = looks(touches, lines);
                    shade.join();
                    check(!why.isEmpty() && lines.contains("shell input keyevent 4") && touches == 1, "the notifications are closed with one BACK (" + why + ": " + lines.join(" | ") + ")");
                    //  Another app: no touch at all; after a while the game is put in front again, and only when that does not help the person is asked.
                    int app_told = 0;
                    bot.set_person_report([&](const QString& title, const QString&){
                        app_told += title == "Another app is in front of Pokémon GO" ? 1 : 100;
                        QFile::remove(window_file);
                    });
                    say_front("com.android.chrome/.Main");
                    why = looks(touches, lines);
                    check(why.contains("com.android.chrome") && app_told == 1 && touches == 0 && lines.filter("com.nianticlabs.pokemongo").size() >= 1 && lines.filter("force-stop").isEmpty(),
                          "another app is not touched (" + why + ": " + lines.join(" | ") + ")");
                    watch(Waits{0, 1000, 1.5, 0.5, 60, 300});
                    say_front("com.android.chrome/.Main");
                    PoolThread in_front = away_after("com.nianticlabs.pokemongo", 1);
                    why = looks(touches, lines);
                    in_front.join();
                    check(!why.isEmpty() && app_told == 1 && touches == 0, "a game that comes in front again is no reason to ask the person (" + why + ": " + lines.join(" | ") + ")");
                    //  An app that comes back every time: the person is not asked again and again, and from some time on the waiting is time of the run (it would
                    //  never end).  And who taps on and on in a fight keeps off that app too.
                    watch(Waits{0, 1000, 0.2, 0.6, 60, 300, 0});
                    say_front("com.android.chrome/.Main");
                    {
                        const double app_from = bot.monotonic();
                        const double app_played = bot.play_clock();
                        const std::unique_ptr<PokemonGo::Loop::Tapper> tapper = bot.phone().make_tapper(PokemonGo::Loop::Point{500, 900}, 60);
                        tapper->go();
                        PoolThread app_closed = away_after("dumpsys window", 8);
                        why = looks(touches, lines);
                        app_closed.join();
                        tapper->close();
                        const double app_s = bot.monotonic() - app_from;
                        const QStringList meanwhile = lines.mid(lines.indexOf("shell dumpsys window"), lines.lastIndexOf("shell dumpsys window") - lines.indexOf("shell dumpsys window"));
                        check(why.contains("com.android.chrome") && app_told == 1 && meanwhile.filter("dumpsys window").size() >= 6, "the person is told of the same app once (" + why + ")");
                        check(meanwhile.filter("shell input").size() <= 1, "the taps of a fight stop while another app is in front (" + meanwhile.join(" | ") + ")");
                        check(bot.play_clock() - app_played > app_s / 2, "and after a while the waiting for an app is time of the run");
                    }
                    //  A call: the bot waits as long as it takes, starts nothing, and that is not time played.
                    watch(Waits{0, 1000, 0.2, 0.6, 60, 300});
                    say_front("com.samsung.android.incallui/.call.InCallActivity");
                    const double call_from = bot.monotonic();
                    const double played_from = bot.play_clock();
                    PoolThread hang_up = away_after("dumpsys window", 8);
                    why = looks(touches, lines);
                    hang_up.join();
                    check(why.contains("incallui") && app_told == 1 && touches == 0 && lines.size() >= 8 && lines.size() == lines.filter("dumpsys window").size(),
                          "a call is waited for (" + why + ": " + lines.join(" | ") + ")");
                    check((bot.play_clock() - played_from) * 2 < bot.monotonic() - call_from, "and is not time played");
                    //  A phone that does not answer for a moment in the middle of it does not end the waiting.
                    say_front("com.samsung.android.incallui/.call.InCallActivity");
                    {
                        const auto back_again = [&]{
                            std::lock_guard<std::mutex> lock(told_lock);
                            return told.filter("Pokémon GO is in front again").size();
                        };
                        const qsizetype back_before = back_again();
                        qsizetype back_meanwhile = -1;
                        PoolThread hiccup([&, from = read_lines(adb_log).size()]{
                            const auto wait_until_asked = [&](qsizetype times){
                                for (int c = 0; c < 1500 && read_lines(adb_log).mid(from).filter("dumpsys window").size() < times; c++){
                                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                                }
                            };
                            wait_until_asked(3);
                            {
                                QFile off(off_file);
                                (void)off.open(QIODevice::WriteOnly);
                            }
                            std::this_thread::sleep_for(std::chrono::milliseconds(700));
                            take_away(off_file);
                            wait_until_asked(8);
                            back_meanwhile = back_again();
                            take_away(window_file);
                        });
                        why = looks(touches, lines);
                        hiccup.join();
                        check(why.contains("incallui") && touches == 0 && lines.filter("dumpsys window").size() >= 8 && back_meanwhile == back_before && back_again() == back_before + 1,
                              "a phone that does not answer for a moment does not end the call (" + why + ": " + lines.join(" | ") + ")");
                    }
                    //  Before a screenshot too (the bag, the gifts and the battles do not ask what screen it is): what is not the game goes away first, and
                    //  the picture is made.  Not when the bot itself closed the game.
                    watch(Waits{1000, 0, 0.2, 0.6, 60, 300});
                    say_front("NotificationShade");
                    shade = away_after("shell input keyevent 4", 1);
                    qsizetype shot_from = read_lines(adb_log).size();
                    const cv::Mat after_shade = bot.phone().screenshot();
                    shade.join();
                    lines = read_lines(adb_log).mid(shot_from);
                    check(!after_shade.empty() && lines.value(0) == "shell dumpsys window" && lines.contains("shell input keyevent 4"), "before a screenshot the notifications are closed (" + lines.join(" | ") + ")");
                    bot.shell({"shell", "am", "force-stop", bot.package()});
                    say_front("com.android.chrome/.Main");
                    shot_from = read_lines(adb_log).size();
                    bot.phone().screenshot();
                    lines = read_lines(adb_log).mid(shot_from);
                    check(lines.filter("dumpsys window").isEmpty(), "a game that the bot closed is not looked for (" + lines.join(" | ") + ")");
                    bot.watch_front(false);
                    bot.set_person_report({});
                    bot.set_waits(Waits());
                    QFile::remove(window_file);
                }
                {
                    //  The layout of the game (agent 0.2.6): the bot looks at the shape of the screen, lets Android draw the game in the right shape when it is
                    //  not, and puts that back.  The fake phone says the display it has in the file `wm`: no override at first (1080 x 2340, tall and narrow).
                    const auto write_text = [&](const QString& file, const QByteArray& text){
                        QFile out(file);
                        check(out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(text) >= 0, "a file of the fake phone is written");
                    };
                    const auto told_lines = [&]{
                        std::lock_guard<std::mutex> lock(told_lock);
                        return told;
                    };
                    const auto said = [&](const QStringList& lines, const QString& part){
                        for (const QString& line : lines){
                            if (line.contains(part)){
                                return true;
                            }
                        }
                        return false;
                    };
                    check(host.reads_display() && bot.layout_active(), "the fake agent can change the display, so the layout is checked");
                    QFile::remove(allow_file);
                    write_text(wm_file, "");
                    const QStringList before_told = told_lines();
                    PokemonGo::Bot::PhoneBot looks(host, PokemonGo::Bot::Switches{}, {});
                    check(looks.screen_ok(), "the shape of the screen is taken as right before it is looked at");
                    looks.layout_start();
                    const QStringList start_told = told_lines().mid(before_told.size());
                    check(!looks.screen_ok(), "a screen of 1080 x 2340 has another shape than the canvas");
                    check(said(start_told, "screen check: ") && said(start_told, "using the display 1080x2340"), "the start says which display it uses (" + start_told.join(" | ") + ")");
                    check(said(start_told, "has a different shape than the 1768x2208"), "and why it cannot be played on as it is");
                    check(looks.layout_state() == "new", "the layout is not settled yet");
                    //  The display is changed: written down first, then set, and the shape is right.
                    const QStringList adb_before = read_lines(adb_log);
                    check(looks.layout_adapt("the menu button is not where it should be"), "the bot lets Android draw the game in the right shape");
                    const QStringList adb_after = read_lines(adb_log).mid(adb_before.size());
                    check(adb_after.contains("shell wm size 1080x1348"), "with `wm size 1080x1348` (" + adb_after.join(" | ") + ")");
                    check(looks.screen_ok() && looks.layout_state() == "adapting", "the shape is right now and the bot checks the game on the map");
                    {
                        MobileDisplayFiles files;
                        QString display_error;
                        check(host.agent().display_files(files, &display_error) && files.record.has_value(), "the change is written down by the agent: " + display_error);
                        const QJsonObject written = QJsonDocument::fromJson(files.record.value_or(QString()).toUtf8()).object();
                        check(written.value("set").toString() == "1080x1348" && written.value("was").toString() == "1080x2340", "with the size it set and the size it was");
                    }
                    check(said(told_lines(), "display size set to 1080x1348"), "and the log says what was done");
                    check(!looks.layout_adapt("again"), "and it does not try again within half an hour");
                    //  The run ends: the size is put back and the record is forgotten.
                    looks.layout_end();
                    {
                        QString wm;
                        QString display_error;
                        MobileDisplayFiles files;
                        check(host.agent().display_wm(wm, &display_error) && !wm.contains("Override"), "the display size is put back when the run ends (" + wm + ")");
                        check(host.agent().display_files(files, &display_error) && !files.record.has_value(), "and the record is forgotten");
                        check(read_lines(adb_log).contains("shell wm size reset"), "with `wm size reset`");
                    }
                    check(said(told_lines(), "display size put back"), "and the log says so");
                    looks.layout_end();                                  //  (nothing to put back the second time)
                    //  A change that an earlier run did not put back is taken over (and put back by this one).
                    {
                        QJsonObject record;
                        record["set"] = "1080x1348";
                        record["time"] = 1.0;
                        record["model"] = "Fake";
                        record["was"] = "1080x2340";
                        QString display_error;
                        check(host.agent().display_record(record, &display_error) && host.agent().display_size("1080x1348", &display_error),
                              "an earlier run changed the display and did not put it back: " + display_error);
                        PokemonGo::Bot::PhoneBot next(host, PokemonGo::Bot::Switches{}, {});
                        const QStringList before_next = told_lines();
                        next.layout_start();
                        const QStringList next_told = told_lines().mid(before_next.size());
                        check(next.screen_ok() && next.layout_state() == "adapting", "a screen that is right in the shape it was left in is checked on the map");
                        check(said(next_told, "set by an earlier run is still active"), "and the log says that the earlier run left it (" + next_told.join(" | ") + ")");
                        next.layout_end();
                        QString wm;
                        check(host.agent().display_wm(wm, &display_error) && !wm.contains("Override"), "and this run puts it back");
                    }
                    //  The run: its start takes over a change that was left, and its end puts the size back, whichever way the run ends (here: at once, as the
                    //  person who stops it does).
                    {
                        QJsonObject record;
                        record["set"] = "1080x1348";
                        record["time"] = 1.0;
                        record["model"] = "Fake";
                        record["was"] = "1080x2340";
                        QString display_error;
                        check(host.agent().display_record(record, &display_error) && host.agent().display_size("1080x1348", &display_error),
                              "a display change is left on the phone: " + display_error);
                        std::mutex run_lock;
                        QStringList run_told;
                        AgentHost stopping("127.0.0.1", port, token, options, [&](const QString& line){
                            std::lock_guard<std::mutex> lock(run_lock);
                            run_told << line;
                        }, []{ return true; });
                        bool interrupted = false;
                        {
                            PokemonGo::Bot::PhoneBot playing(stopping, PokemonGo::Bot::Switches{}, {});
                            try{
                                PokemonGo::Bot::run(playing);
                            }catch (const PokemonGo::Flow::Interrupted&){
                                interrupted = true;
                            }
                        }
                        check(interrupted, "the run ends with the stop of the person");
                        {
                            std::lock_guard<std::mutex> lock(run_lock);
                            check(said(run_told, "screen check: FakePhone; using the display 1080x1348") && said(run_told, "set by an earlier run is still active"),
                                  "the start looks at the screen and takes over what the earlier run left (" + run_told.join(" | ") + ")");
                            check(said(run_told, "display size put back"), "and the end puts it back");
                        }
                        QString wm;
                        MobileDisplayFiles files;
                        check(host.agent().display_wm(wm, &display_error) && !wm.contains("Override") && host.agent().display_files(files, &display_error)
                              && !files.record.has_value(), "the phone is as it was and the record is gone (" + wm + ")");
                    }
                    //  A screen that cannot be played on and may not be changed: the run says so, waits, and does not touch the phone (the normal and the daily run: main() of
                    //  gamebot.py looks before both).
                    for (const bool daily_run : {false, true}){
                        const QString path = daily_run ? "the daily run: " : "the normal run: ";
                        write_text(wm_file, "");
                        write_text(home_folder + "/gamebot_no_display_change", "");
                        std::mutex wait_lock;
                        QStringList wait_told;
                        std::atomic<bool> stop_run{false};
                        AgentHost halting("127.0.0.1", port, token, options, [&](const QString& line){
                            std::lock_guard<std::mutex> lock(wait_lock);
                            wait_told << line;
                        }, [&]{ return stop_run.load(); });
                        const qsizetype adb_start = read_lines(adb_log).size();
                        PoolThread timer([&]{
                            std::this_thread::sleep_for(std::chrono::milliseconds(1500));
                            stop_run = true;
                        });
                        bool interrupted = false;
                        {
                            PokemonGo::Bot::PhoneBot waiting(halting, PokemonGo::Bot::Switches{{"daily_cycle", daily_run}}, {});
                            try{
                                PokemonGo::Bot::run(waiting);
                            }catch (const PokemonGo::Flow::Interrupted&){
                                interrupted = true;
                            }
                        }
                        timer.join();
                        check(interrupted, path + "the run ends with the stop of the person");
                        const QStringList touched = read_lines(adb_log).mid(adb_start);
                        {
                            std::lock_guard<std::mutex> lock(wait_lock);
                            check(said(wait_told, "layout: the screen has another shape than the canvas - trying to let Android draw the game in the right shape")
                                  && said(wait_told, "layout: not possible: not changing the display size") && said(wait_told, "not playing: screen 1080x2340"),
                                  path + "a screen of another shape that may not be changed is said, and the bot waits for another (" + wait_told.join(" | ") + ")");
                        }
                        bool touched_the_game = false;
                        for (const QString& line : touched){
                            touched_the_game = touched_the_game || line.startsWith("shell input") || line.startsWith("exec-out screencap") || line.contains("monkey");
                        }
                        check(!touched_the_game, path + "it did not tap or look at the game (" + touched.join(" | ") + ")");
                        QFile::remove(home_folder + "/gamebot_no_display_change");
                    }
                    //  A phone that is gone (no agent at the address): the run does not go on failing for ever, it ends with PhoneGone and says why
                    //  (testlog 12 Dec 2026: 50 minutes of "the power of the phone could not be asked" until the person closed it).
                    {
                        std::mutex gone_lock;
                        QStringList gone_told;
                        //  A run that does not end within 2 minutes is stopped, so that the test says what it did instead of hanging
                        //  (macOS in CI, 12 December 2026: the test stood still here until the job's time limit).
                        std::atomic<bool> gone_stop{false};
                        std::atomic<bool> gone_done{false};
                        AgentHost nowhere("127.0.0.1", 9, token, options, [&](const QString& line){
                            std::lock_guard<std::mutex> lock(gone_lock);
                            gone_told << line;
                        }, [&]{ return gone_stop.load(); });
                        QString gone_error;
                        {
                            PoolThread watchdog([&]{
                                const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(120);
                                while (!gone_done.load() && std::chrono::steady_clock::now() < until){
                                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                                }
                                gone_stop = !gone_done.load();
                            });
                            PokemonGo::Bot::PhoneBot lost(nowhere, PokemonGo::Bot::Switches{}, {});
                            try{
                                PokemonGo::Bot::run(lost, {}, 0);
                            }catch (const PokemonGo::Bot::PhoneGone& e){
                                gone_error = QString::fromUtf8(e.what());
                            }catch (const std::exception& e){
                                gone_error = "another error: " + QString::fromUtf8(e.what());
                            }
                            gone_done = true;
                            watchdog.join();
                            if (gone_stop.load()){
                                gone_error = "still running after 2 minutes, stopped (" + gone_error + ")";
                            }
                        }
                        std::lock_guard<std::mutex> lock(gone_lock);
                        check(gone_error.startsWith("the agent has not answered for") && gone_error.contains("cannot reach the agent"),
                              "an agent that cannot be reached ends the run with PhoneGone (" + gone_error + " | " + gone_told.mid(std::max<qsizetype>(0, gone_told.size() - 20)).join(" | ") + ")");
                    }
                    //  The cable comes out in the middle of a daily run: the agent is there, adb says that the phone is not. Every part of the
                    //  bot has its own way to go on after an error, and the run ends all the same.
                    {
                        const QString had_allow = home_folder + "/gamebot_allow_unsupported";
                        const bool allowed = QFile::exists(had_allow);
                        write_text(had_allow, "");
                        std::mutex gone_lock;
                        QStringList gone_told;
                        std::atomic<bool> gone_stop{false};
                        std::atomic<bool> gone_done{false};
                        AgentHost unplugged("127.0.0.1", port, token, options, [&](const QString& line){
                            std::lock_guard<std::mutex> lock(gone_lock);
                            gone_told << line;
                            if (line.contains("restarting Pok")){
                                write_text(off_file, "");
                            }
                        }, [&]{ return gone_stop.load(); });
                        QString gone_error;
                        PoolThread watchdog([&]{
                            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(90);
                            while (!gone_done.load() && std::chrono::steady_clock::now() < until){
                                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                            }
                            gone_stop = !gone_done.load();
                        });
                        {
                            const QString gone_folder = scratch.path() + "/gone";
                            QDir().mkpath(gone_folder);
                            PokemonGo::Bot::PhoneBot lost(unplugged, PokemonGo::Bot::Switches{{"daily_cycle", true}}, {}, gone_folder);
                            try{
                                PokemonGo::Bot::run(lost, {}, 3);
                            }catch (const PokemonGo::Bot::PhoneGone& e){
                                gone_error = QString::fromUtf8(e.what());
                            }catch (const std::exception& e){
                                gone_error = "another error: " + QString::fromUtf8(e.what());
                            }
                        }
                        gone_done = true;
                        watchdog.join();
                        QFile::remove(off_file);
                        if (!allowed){
                            QFile::remove(had_allow);
                        }
                        std::lock_guard<std::mutex> lock(gone_lock);
                        check(!gone_stop.load() && gone_error.startsWith("the phone on USB has not answered for") && gone_error.contains("device offline"),
                              "a phone whose cable comes out ends a daily run too (" + gone_error + " | " + gone_told.mid(std::max<qsizetype>(0, gone_told.size() - 20)).join(" | ") + ")");
                    }
                    //  A daily run that is over and waits for tomorrow: a phone that is taken along in the meantime ends nothing.
                    {
                        const QString had_allow = home_folder + "/gamebot_allow_unsupported";
                        const bool allowed = QFile::exists(had_allow);
                        write_text(had_allow, "");
                        const QString night_folder = scratch.path() + "/night";
                        QDir().mkpath(night_folder);
                        const double night_now = (double)QDateTime::currentSecsSinceEpoch();
                        QJsonObject over;
                        over["start"] = night_now;
                        over["slot"] = night_now;
                        over["done"] = QJsonArray{"com.nianticlabs.pokemongo", "com.nianticlabs.pokemongo.ares"};
                        write_text(night_folder + "/gamebot_daily.json", QJsonDocument(over).toJson());
                        std::mutex night_lock;
                        QStringList night_told;
                        std::atomic<bool> night_stop{false};
                        std::atomic<bool> night_done{false};
                        AgentHost sleeping("127.0.0.1", port, token, options, [&](const QString& line){
                            std::lock_guard<std::mutex> lock(night_lock);
                            night_told << line;
                            if (line.contains("next run at")){
                                write_text(off_file, "");
                            }
                        }, [&]{ return night_stop.load(); });
                        QString night_end = "it went on";
                        PoolThread night_timer([&]{
                            //  (once the phone is off: a while in which it is asked and does not answer)
                            for (int i = 0; i < 600 && !night_done.load() && !QFile::exists(off_file); i++){
                                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                            }
                            for (int i = 0; i < 20 && !night_done.load(); i++){
                                MobileInfo nobody;
                                (void)sleeping.agent().info(nobody);
                                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                            }
                            night_stop = true;
                        });
                        {
                            PokemonGo::Bot::PhoneBot waits(sleeping, PokemonGo::Bot::Switches{{"daily_cycle", true}}, {{"daily_force", ""}}, night_folder);
                            try{
                                PokemonGo::Bot::run(waits, {}, 0);
                            }catch (const PokemonGo::Flow::Interrupted&){
                                night_end = "stopped by the person";
                            }catch (const std::exception& e){
                                night_end = QString::fromUtf8(e.what());
                            }
                        }
                        night_done = true;
                        night_timer.join();
                        QFile::remove(off_file);
                        if (!allowed){
                            QFile::remove(had_allow);
                        }
                        std::lock_guard<std::mutex> lock(night_lock);
                        check(night_end == "stopped by the person" && said(night_told, "next run at"),
                              "a phone that is away between two daily runs does not end the program (" + night_end + " | " + night_told.join(" | ") + ")");
                    }
                    //  The parts of the bot on their own (Chapter::run, run_chapter() of gamebot.py): the list, the words of the log, a part that is
                    //  stopped, and parts that find the game on another screen than the one they need (no models here: every screen is 'onbekend').
                    {
                        check(PokemonGo::Chapter::keys() == "screen, video, look, checks, play, rocket, rocket_fight, catch, throw, bag, quests, storage, gifts",
                              "the parts that AIPlaysAll can run on its own are those of chapters.py that are ported (" + PokemonGo::Chapter::keys() + ")");
                        check(PokemonGo::Chapter::find("bag") != nullptr && PokemonGo::Chapter::find("video") != nullptr && PokemonGo::Chapter::find("") == nullptr
                              && PokemonGo::Chapter::find("battle_one") == nullptr, "the live video is among them, the battles (run_battles of the program) are not");
                        std::mutex chapter_lock;
                        QStringList chapter_told;
                        std::atomic<bool> chapter_stop{false};
                        AgentHost chapter_host("127.0.0.1", port, token, options, [&](const QString& line){
                            std::lock_guard<std::mutex> lock(chapter_lock);
                            chapter_told << line;
                        }, [&]{ return chapter_stop.load(); });
                        PokemonGo::Bot::PhoneBot chapter_bot(chapter_host, PokemonGo::Bot::Switches{}, {});
                        const auto chapter_said = [&](const QString& part){
                            std::lock_guard<std::mutex> lock(chapter_lock);
                            return said(chapter_told, part);
                        };
                        const PokemonGo::Chapter::Result missing = PokemonGo::Chapter::run(chapter_bot, "battle_one");
                        check(!missing.ok && chapter_said("TEST battle_one: no such test - there are: screen, video, look, checks, play,"), "a part that is not there is told, with the parts that are");
                        const PokemonGo::Chapter::Result seen = PokemonGo::Chapter::run(chapter_bot, "screen");
                        check(seen.ok && seen.how == "screen onbekend [0.00], 0 things found (g_test.png)"
                              && chapter_said("TEST screen: started - What the bot sees (start screen: Any screen)") && chapter_said("TEST screen: done - screen onbekend [0.00]"),
                              "'what the bot sees' says the screen and what it found, and how it started and ended (" + seen.how + ")");
                        check(QFile::exists(options.folder + "/pictures/g_test.png") && QFile::exists(options.folder + "/pictures/g_test_start.png")
                              && QFile::exists(options.folder + "/pictures/g_test_end.png"), "and keeps the screen of the start, of the end and the marked one");
                        //  The live video for 8 s (stream_test() of gamebot.py), and looking: video against screenshots.
                        const PokemonGo::Chapter::Result streamed = PokemonGo::Chapter::run(chapter_bot, "video");
                        check(streamed.ok && streamed.how == "the live video works" && chapter_said("streamtest: ") && chapter_said(" pictures in 8 s (")
                              && QFile::exists(options.folder + "/pictures/g_stream.png"), "the live video runs for 8 s and keeps its last picture (" + streamed.how + ")");
                        const PokemonGo::Chapter::Result looked = PokemonGo::Chapter::run(chapter_bot, "look");
                        check(looked.how.contains("screenshot ") && chapter_said("TEST look: screenshots ") && chapter_said("finds: nothing")
                              && QFile::exists(options.folder + "/pictures/g_look_shot.png"), "looking times the screenshots and says what it finds (" + looked.how + ")");
                        const PokemonGo::Chapter::Result caught = PokemonGo::Chapter::run(chapter_bot, "catch");
                        check(!caught.ok && caught.how == "no encounter on the screen (onbekend)" && chapter_said("TEST catch: failed - no encounter on the screen (onbekend)"),
                              "catching needs an encounter on the screen (" + caught.how + ")");
                        const PokemonGo::Chapter::Result thrown = PokemonGo::Chapter::run(chapter_bot, "throw");
                        check(!thrown.ok && thrown.how == "no ball ready on an encounter screen (onbekend)", "and so does a throw (" + thrown.how + ")");
                        //  A part that is stopped ends with the stop of the person: nothing is played, and it is told.
                        chapter_stop = true;
                        const PokemonGo::Chapter::Result played = PokemonGo::Chapter::run(chapter_bot, "play");
                        check(played.ok && played.how == "0 steps in 3 minutes" && chapter_said("TEST play: started - Normal play for 3 minutes (start screen: The map)")
                              && chapter_said("TEST play: done - 0 steps in 3 minutes"), "normal play that is stopped at once has made no step (" + played.how + ")");
                        const PokemonGo::Chapter::Result checked = PokemonGo::Chapter::run(chapter_bot, "checks");
                        check(!checked.ok && checked.how.isEmpty() && chapter_said("TEST checks: started - All checks without taps")
                              && chapter_said("TEST checks: failed - "), "the checks that are stopped at once run none of their parts");
                        check(PokemonGo::Chapter::chapter_steps(chapter_bot, 5.0, false) == 0 && PokemonGo::Chapter::chapter_steps(chapter_bot, 5.0, true) == 0,
                              "and the steps of a part are not made after the stop");
                    }
                    //  A switch file: the bot is told not to change the display, and to play on anyway.
                    {
                        PokemonGo::Bot::PhoneBot other(host, PokemonGo::Bot::Switches{}, {});
                        other.layout_start();
                        write_text(home_folder + "/gamebot_no_display_change", "");
                        const QStringList before_other = read_lines(adb_log);
                        const QStringList told_other = told_lines();
                        check(!other.layout_adapt("the menu button is not where it should be"), "the display is not changed when the bot is told not to");
                        check(!read_lines(adb_log).mid(before_other.size()).join(" | ").contains("wm size 1"), "the phone did not hear of a size");
                        check(said(told_lines().mid(told_other.size()), "no_display_change exists") || said(told_lines().mid(told_other.size()), "not changing the display size"),
                              "and the log says why");
                        QFile::remove(home_folder + "/gamebot_no_display_change");
                        write_text(allow_file, "");
                        PokemonGo::Bot::PhoneBot allowed(host, PokemonGo::Bot::Switches{}, {});
                        allowed.layout_start();
                        check(allowed.screen_ok(), "a screen of another shape is played on when the bot is told to");
                    }
                    QFile::remove(wm_file);
                    write_text(allow_file, "");
                }
                {
                    //  The daily run: the bot is its host (the file of the run, the apps of the phone, what is chosen for the battles, the time of the day).
                    const QString main_app = "com.nianticlabs.pokemongo";
                    const QString other_app = "com.nianticlabs.pokemongo.ares";
                    PokemonGo::Bot::Texts texts{{"daily_time", "09:15"}, {"daily_max_min", "90"}, {"daily_force", "start"}, {"battle_app", other_app},
                                                {"battle_league", "Ultra League"}, {"battle_count", "7"}};
                    PokemonGo::Bot::PhoneBot daily(host, PokemonGo::Bot::Switches{{"daily_cycle", true}, {"battle", true}}, texts);
                    check(daily.daily_state().force == "start" && !daily.daily_state().done && !daily.daily_state().battle_resume, "a daily run that is told it was started again carries on");
                    PokemonGo::Bot::PhoneBot by_button(host, PokemonGo::Bot::Switches{{"daily_cycle", true}}, {});
                    check(by_button.daily_state().force == "button", "and one that is started with the button begins a new run");
                    check(daily.setting_value("daily_time").toString() == "09:15" && daily.setting_value("daily_max_min").toString() == "90"
                          && daily.setting_value("daily_start").isUndefined(), "what the person set is handed to the run as text, what was not set is not there");
                    check(daily.game_packages() == QStringList({main_app, other_app}), "the apps are those that the agent lists, the Play Store one first");
                    check(daily.battle_wanted() && daily.battle_app() == other_app, "the battles are wanted in the app that was chosen");
                    check(!by_button.battle_wanted() && by_button.battle_app() == main_app, "and not when they were not asked for (the first app when none was chosen)");
                    host.mark_battles_done();
                    check(daily.battle_wanted(), "an app that is done for today does not change the order, the other app still fights");
                    {
                        daily.map_state().enc.throws = 2;
                        daily.map_state().enc.caught = true;
                        const PokemonGo::Start::AutoBattle none = daily.auto_battle(host.package(), []{}, []{ return false; }, []{ return false; });
                        check(none.fought == 0 && !none.resume.has_value(), "and no battle is started in the app that is done");
                        check(daily.map_state().enc.throws == 0 && !daily.map_state().enc.caught, "the Pokemon that a set of battles gave is forgotten when the battles go on");
                    }
                    QFile::remove(options.folder + "/battle_done.json");
                    {
                        //  Each app fights with the team of its own Pokémon.
                        const QString played = host.package();
                        const auto keep = [&](const QString& path, const QByteArray& text){
                            QFile file(path);
                            check(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(text) == text.size(), "a file of a team is written");
                        };
                        PokemonGo::Bot::PhoneBot fighter(host, PokemonGo::Bot::Switches{{"daily_cycle", true}, {"battle", true}},
                                                         {{"battle_app", other_app}}, options.folder);
                        keep(options.folder + "/battle_team.json", "[{\"species\": \"lanturn\"}]");
                        host.set_package(other_app);
                        const auto chosen = fighter.battle_team();
                        check(chosen.size() == 1 && chosen[0].species == "lanturn", "the app that was chosen fights with battle_team.json when no team was made from its Pokemon");
                        host.set_package(main_app);
                        check(fighter.battle_team().size() == 3, "another app without a team of its own fights with the preset, not with the team of the chosen app");
                        QJsonArray three;
                        for (const char* species : {"medicham", "azumarill", "lanturn"}){
                            three.append(QJsonObject{
                                {"eval", QJsonObject{{"form", species}, {"level", 20}, {"moveset", QJsonArray()}}},
                                {"mon", QJsonObject{{"shadow", false}, {"ivs", QJsonArray{0, 15, 15}}}},
                            });
                        }
                        const QJsonObject made{{"teams", QJsonObject{{"Great League", QJsonObject{{"team", three}}}}}};
                        const QString own_file = PokemonGo::Teams::teams_file(options.folder, main_app);
                        keep(own_file, QJsonDocument(made).toJson());
                        const auto own = fighter.battle_team();
                        check(own.size() == 3 && own[0].species == "medicham" && own[2].species == "lanturn", "and with its own team once that was made");
                        QFile::remove(own_file);
                        host.set_package(played);
                        QFile::remove(options.folder + "/battle_team.json");
                    }
                    check(!daily.teams_due(main_app), "the weekly teams are never due (they are not ported)");
                    //  The file of the run: in the memory of the program, or in the folder of the bot.
                    QJsonObject written;
                    written["start"] = 5;
                    written["done"] = QJsonArray{main_app};
                    check(!daily.read_daily().has_value(), "there is no file of the run before one is written");
                    daily.write_daily(written);
                    check(daily.read_daily() == std::optional<QJsonObject>(written), "the file of the run is read as it was written");
                    PokemonGo::Bot::PhoneBot kept(host, PokemonGo::Bot::Switches{{"daily_cycle", true}}, {}, options.folder);
                    kept.write_daily(written);
                    QFile run_file(options.folder + "/gamebot_daily.json");
                    check(run_file.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(run_file.readAll()).object() == written, "in gamebot_daily.json of the folder of the bot");
                    run_file.close();
                    check(kept.read_daily() == std::optional<QJsonObject>(written), "and read from there");
                    for (const char* content : {"this is not json", "[1, 2]", "", "{\"start\": "}){
                        QFile bad(options.folder + "/gamebot_daily.json");
                        check(bad.open(QIODevice::WriteOnly | QIODevice::Truncate) && bad.write(content) >= 0, "a file that cannot be used is written");
                        bad.close();
                        check(!kept.read_daily().has_value(), QString("is no file of the run (%1)").arg(content));
                    }
                    QFile::remove(options.folder + "/gamebot_daily.json");
                    //  The game is played from the start: the flags of the last one are reset.
                    bot.map_state().rocket_rest_until = 4.0;
                    bot.map_state().spin = false;
                    bot.map_state().catching = false;
                    bot.map_state().storage_full = true;
                    bot.map_state().bag_is_full = true;
                    bot.map_state().menu_check_last = 5.0;
                    bot.map_state().gift_last = 6.0;
                    bot.map_state().gift_fails = 3;
                    bot.map_state().rotation.steps = 7;
                    bot.map_state().cooldown.push_back(PokemonGo::Map::Cool());
                    bot.map_state().enc.throws = 2;
                    bot.map_state().enc.caught = true;
                    bot.run_done();
                    check(bot.daily_state().done, "the run is done with the app when the storage and the bag are full");
                    bot.reset_for_game();
                    check(bot.map_state().spin && bot.map_state().catching && !bot.map_state().storage_full && !bot.map_state().bag_is_full
                          && bot.map_state().menu_check_last == 0.0 && bot.map_state().gift_last == 0.0 && bot.map_state().gift_fails == 0 && bot.map_state().rotation.steps == 0
                          && bot.map_state().cooldown.empty() && !bot.daily_state().done, "a new game starts with spinning and catching on and nothing full");
                    bot.map_state().catching = false;                   //  (back to what this bot was asked for, for the checks below)
                    check(bot.map_state().rocket_rest_until == 0.0, "a new game may battle Team GO Rocket again");
                    check(bot.map_state().enc.throws == 0 && !bot.map_state().enc.caught, "and the balls at the last Pokemon of the other app are forgotten");
                    //  The time of the day, in the local time (hours and minutes that are too big or too small go to the next or the last day).
                    const QDateTime noon(QDate(2026, 11, 22), QTime(12, 0), QTimeZone::systemTimeZone());
                    const double now = (double)noon.toSecsSinceEpoch();
                    const auto local = [](double moment){ return QDateTime::fromSecsSinceEpoch((qint64)moment, QTimeZone::systemTimeZone()); };
                    const auto when = [](int day, int hours, int minutes){ return QDateTime(QDate(2026, 11, day), QTime(hours, minutes), QTimeZone::systemTimeZone()); };
                    check(local(bot.slot_time(now, 8, 30)) == when(22, 8, 30) && local(bot.slot_time(now, 0, 0)) == when(22, 0, 0)
                          && local(bot.slot_time(now, 23, 59)) == when(22, 23, 59), "the start time is on the day of now");
                    check(local(bot.slot_time(now, 25, 70)) == when(23, 2, 10) && local(bot.slot_time(now, 48, 0)) == when(24, 0, 0)
                          && local(bot.slot_time(now, 24, 0)) == when(23, 0, 0), "hours and minutes that are too big go to the next days");
                    check(local(bot.slot_time(now, -1, 0)) == when(21, 23, 0) && local(bot.slot_time(now, 8, -30)) == when(22, 7, 30)
                          && local(bot.slot_time(now, 0, -1)) == when(21, 23, 59) && local(bot.slot_time(now, -24, 0)) == when(21, 0, 0)
                          && local(bot.slot_time(now, 0, -1441)) == when(20, 23, 59), "and those that are too small to the last days");
                    check(bot.local_text(now) == "2026-11-22 12:00" && bot.local_text(bot.slot_time(now, 8, 5)) == "2026-11-22 08:05",
                          "a moment is told as YYYY-MM-DD HH:MM in the local time");
                }
                {
                    //  Team GO Rocket: the bot is the host of its walk and fight, and reads a fight on the screen as the Battle League does.
                    PokemonGo::Rocket::Host& rocket = bot;
                    check(rocket.screen_state(cv::Mat(880, 704, CV_8UC3, cv::Scalar(10, 20, 30))) == "other",
                          "a plain picture is no fight on the screen, for the Team GO Rocket battles as well");
                }
                {
                    //  The quest button is gold: it is time to look (nothing was looked at yet), and when the person switched the quests off it is not.
                    cv::Mat gold(2208, 1768, CV_8UC3, cv::Scalar(255, 255, 255));
                    gold(cv::Rect(1624, 1824, 93, 93)).setTo(cv::Scalar(47, 137, 220));         //  (hue 16, saturation 201, value 220)
                    const cv::Mat white(2208, 1768, CV_8UC3, cv::Scalar(255, 255, 255));
                    check(bot.quests_due(gold) && !bot.quests_due(white), "the quests are due when the quest button is gold");
                    PokemonGo::Bot::PhoneBot without(host, PokemonGo::Bot::Switches{{"quests", false}}, {});
                    check(!without.quests_due(gold), "and not when the person switched them off");
                }
                {
                    //  The Revives after a lost fight with Team GO Rocket: the bot goes into the bag from the map, twice at most.  (Here the
                    //  person has stopped it, so every way ends at its first wait: what it does in the bag is in run_revive_checks().)
                    std::mutex revive_lock;
                    QStringList revive_told;
                    AgentHost reviving("127.0.0.1", port, token, options, [&](const QString& line){
                        std::lock_guard<std::mutex> lock(revive_lock);
                        revive_told << line;
                    }, []{ return true; });
                    const auto walks = [&](PokemonGo::Bot::PhoneBot& one){
                        for (int i = 0; i < 3; i++){
                            try{
                                (void)one.do_map(cv::Mat(2208, 1768, CV_8UC3, cv::Scalar(10, 20, 30)));
                            }catch (const PokemonGo::Flow::Interrupted&){
                            }
                        }
                        std::lock_guard<std::mutex> lock(revive_lock);
                        const QStringList lines = revive_told.filter("revive: ");
                        revive_told.clear();
                        return lines;
                    };
                    PokemonGo::Bot::PhoneBot off(reviving, PokemonGo::Bot::Switches{}, {});
                    off.party_fights({3536, 3289, 3554});
                    off.party_lost();
                    const QStringList none = walks(off);
                    check(!off.revives_party() && none.isEmpty(), "without its switch nobody gets a Revive (" + none.join(" | ") + ")");
                    PokemonGo::Bot::PhoneBot on(reviving, PokemonGo::Bot::Switches{{"rocket_revive", true}}, {});
                    on.party_lost();
                    const QStringList unread = walks(on);
                    check(on.revives_party() && unread.size() == 1 && unread[0].contains("are not known"), "a party that was not read gets none (" + unread.join(" | ") + ")");
                    on.party_fights({3536, 3289, 3554});
                    on.party_lost();
                    const QStringList twice = walks(on);
                    check(twice == QStringList(2, "revive: looking in the bag for a Max Revive for CP 3536, 3289, 3554"),
                          "after a lost fight the bot goes into the bag from the map, twice at most (" + twice.join(" | ") + ")");
                    //  The page after the fight can be seen by the battle and by the step: it is one lost fight.
                    const QString all_three = "revive: looking in the bag for a Max Revive for CP 3536, 3289, 3554";
                    on.party_fights({3536, 3289, 0});
                    on.party_fights({0, 0, 3554});                          //  (a second look at the page of the party, which fades)
                    on.party_lost();
                    on.party_lost();
                    const QStringList merged = walks(on);
                    check(merged == QStringList(2, all_three), "what was read of the party stays (" + merged.join(" | ") + ")");
                    on.party_lost();
                    const QStringList forgotten = walks(on);
                    check(forgotten.size() == 1 && forgotten[0].contains("are not known"), "the map forgets the party of the last fight (" + forgotten.join(" | ") + ")");
                    on.party_fights({3536, 0, 3554});
                    on.party_lost();
                    on.party_lost();
                    const QStringList two = walks(on);
                    check(two.size() == 3 && two[0].contains("not all of the CP") && two[1].endsWith("for CP 3536, 3554") && two[2] == two[1],
                          "one that was not read does not keep the others from their Revives, and it is told once (" + two.join(" | ") + ")");
                    //  Another app is another account.
                    const QString first_app = reviving.package();
                    on.party_fights({3536, 3289, 3554});
                    on.party_lost();
                    reviving.set_package("com.example.another");
                    const QStringList another = walks(on);
                    reviving.set_package(first_app);
                    const QStringList first = walks(on);
                    check(another.isEmpty() && first == QStringList(2, all_three), "they wait in their own app (" + another.join(" | ") + "; " + first.join(" | ") + ")");
                    //  Who got one does not wait any more.
                    on.party_fights({3536, 3289, 3554});
                    on.party_lost();
                    PokemonGo::Revive::Result came;
                    came.given = {3536, 3554};
                    came.left = {3289};
                    on.revived(came);
                    const QStringList rest = walks(on);
                    check(rest == QStringList(2, "revive: looking in the bag for a Max Revive for CP 3289"), "only who has none goes on waiting (" + rest.join(" | ") + ")");
                }
                check(!bot.map_state().catching && bot.map_state().spin && !host.has_models(), "it does not catch when that is off, and there are no models here");
                check(bot.setting_text("throw_target", "realistic") == "great" && bot.setting_text("fast_look", "") == "True"
                      && bot.berry_order() == QStringList{"razz", "nanab"} && bot.ball() == "poke", "the throw, the berries and the ball are as chosen");
                const PokemonGo::Loop::Point real = bot.to_real(884, 1104);
                //  (The screen is the size of the last screenshot of the made-up phone, which need not be 1000 x 2200 any more.)
                const int real_w = host.screen_width();
                const int real_h = host.screen_height();
                check(real_w > 0 && real_h > 0 && real.x == (int)std::nearbyint(884.0 * real_w / PokemonGo::Loop::REF_W)
                      && real.y == (int)std::nearbyint(1104.0 * real_h / PokemonGo::Loop::REF_H),
                      "the throw is sent on the real screen (" + QString::number(real_w) + " x " + QString::number(real_h) + ": "
                      + QString::number(real.x) + ", " + QString::number(real.y) + ")");
                {
                    //  The commands of the throw reach the phone as touch events and swipes (and nothing else is sent).
                    const QStringList throw_start = read_lines(adb_log);
                    const int hold = bot.adb_start({"adb", "shell", "{ input motionevent DOWN 500 1900; input motionevent MOVE 520 1880; } 2>&1"}, true);
                    bot.adb_communicate(hold);
                    bot.adb({"shell", "input", "motionevent", "UP", "520", "1880"});
                    const int aim = bot.adb_start({"adb", "shell", "input", "swipe", "500", "1900", "500", "1900", "1300"}, false);
                    bot.adb_wait(aim);
                    bool refused = false;
                    try{
                        bot.adb({"shell", "reboot"});
                    }catch (const std::runtime_error&){
                        refused = true;
                    }
                    const QStringList throw_got = read_lines(adb_log).mid(throw_start.size());
                    const QStringList throw_want{
                        "shell { input motionevent DOWN 500 1900; input motionevent MOVE 520 1880; } 2>&1",
                        "shell { input motionevent UP 520 1880; } 2>&1",
                        "shell input swipe 500 1900 500 1900 1300",
                    };
                    check(throw_got == throw_want && refused, "the commands of the throw reach the phone through the agent, any other is refused ("
                          + QString::number(throw_got.size()) + " commands)");
                    if (throw_got != throw_want){
                        for (const QString& line : throw_got){
                            report << "         it was asked: " + line;
                        }
                    }
                }
                {
                    //  The shell lines of the bag reach the phone as the agent does them: the game is closed (/v1/app) and a key is a key
                    //  (/v1/key); `pidof` cannot be answered, so the bot stops; anything else is refused.
                    const QStringList bag_start = read_lines(adb_log);
                    bot.shell({"shell", "am", "force-stop", host.package()});
                    bot.shell({"shell", "input", "keyevent", "KEYCODE_APP_SWITCH"});
                    bot.shell({"adb", "shell", "input", "keyevent", "KEYCODE_HOME"});
                    bool other_app = false;
                    bool other_line = false;
                    bool stopped = false;
                    try{
                        bot.shell({"shell", "am", "force-stop", "com.android.settings"});
                    }catch (const std::runtime_error&){
                        other_app = true;
                    }
                    try{
                        bot.shell({"shell", "reboot"});
                    }catch (const std::runtime_error&){
                        other_line = true;
                    }
                    try{
                        bot.shell({"shell", "pidof", host.package()});
                    }catch (const PokemonGo::Flow::Interrupted&){
                        stopped = true;
                    }
                    const QStringList bag_got = read_lines(adb_log).mid(bag_start.size());
                    const QStringList bag_want{"shell am force-stop " + host.package(), "shell input keyevent 187", "shell input keyevent 3"};
                    check(bag_got == bag_want && other_app && other_line && stopped,
                          "the shell lines of the bag reach the phone through the agent, pidof stops the bot, any other is refused ("
                          + QString::number(bag_got.size()) + " commands)");
                    //  The search field of the storage, emptied as the teams and the shiny look do it: many keys, as one word of the command.
                    const QStringList keys_start = read_lines(adb_log);
                    QString keys_error;
                    try{
                        bot.shell({"shell", "input keyevent 123 67 67 67"});
                        bot.shell({"shell", "input", "keyevent", "66"});
                        bot.shell({"shell", "input text 'age0-7%s&shadow'"});
                    }catch (const std::exception& e){
                        keys_error = QString::fromUtf8(e.what());
                    }
                    const QStringList keys_got = read_lines(adb_log).mid(keys_start.size());
                    const QStringList keys_want{"shell input keyevent 123", "shell input keyevent 67", "shell input keyevent 67", "shell input keyevent 67",
                                                "shell input keyevent 66", "shell input text 'age0-7%s&shadow'"};
                    check(keys_error.isEmpty() && keys_got == keys_want, "the search field is emptied, typed in and searched ("
                          + QString::number(keys_got.size()) + " commands" + (keys_error.isEmpty() ? QString() : ", " + keys_error) + ")");
                    if (keys_got != keys_want){
                        for (const QString& phone_line : keys_got){
                            report << "         it was asked: " + phone_line;
                        }
                    }
                    //  The search in the list of a battle party (24 December 2026): the same keys, from the host of the battles.
                    const QStringList typed_start = read_lines(adb_log);
                    const bool typed = host.type_in("Doublade&cp1497", 0) && host.type_in("cp1395-1496,cp1500", 2);
                    const QStringList typed_got = read_lines(adb_log).mid(typed_start.size());
                    const QStringList typed_want{"shell input text 'Doublade&cp1497'", "shell input keyevent 66", "shell input keyevent 123", "shell input keyevent 67",
                                                 "shell input keyevent 67", "shell input text 'cp1395-1496,cp1500'", "shell input keyevent 66"};
                    check(typed && typed_got == typed_want, "the search of a battle party is typed (" + typed_got.join(" / ") + ")");
                    //  A touch that lasts and several swipes in one command (the gifts and the bag).
                    const QStringList touch_start = read_lines(adb_log);
                    bot.tap_press(100, 200, 200);
                    bot.swipes({PokemonGo::Loop::Stroke{1, 2, 3, 4, 100}, PokemonGo::Loop::Stroke{5, 6, 7, 8, 70}});
                    const QStringList touch_got = read_lines(adb_log).mid(touch_start.size());
                    check(touch_got.size() == 2 && touch_got[0].startsWith("shell input swipe ") && touch_got[0].endsWith(" 200")
                          && touch_got[1].count("input swipe") == 2, "a press that lasts is one touch and swipes go in one command");
                    //  What the person chose to keep, the day, and the memory of the gifts (a file in the folder of the bot, in the program without one).
                    check(bot.bag_keep_saved().isNull() && bot.today() == PokemonGo::Phone::today_text(), "nothing is chosen to keep unless the person chose, and the day is the day");
                    PokemonGo::Bot::PhoneBot chosen(host, asked, {{"bag_keep", "{\"Potion\": 5}"}});
                    PokemonGo::Bot::PhoneBot garbled(host, asked, {{"bag_keep", "[1, 2"}});
                    check(chosen.bag_keep_saved().isObject() && chosen.bag_keep_saved().toObject().value("Potion").toInt() == 5 && garbled.bag_keep_saved().isNull(),
                          "what the person chose to keep is a JSON object, anything else is nothing chosen");
                    check(!bot.gift_state_read("gifts_state.json").has_value(), "there is no memory of the gifts before one is written");
                    bot.gift_state_write("gifts_state.json", "{\"day\": \"2026-11-22\"}");
                    const std::optional<QByteArray> again = bot.gift_state_read("gifts_state.json");
                    check(again.has_value() && *again == QByteArray("{\"day\": \"2026-11-22\"}") && !QFile::exists(options.folder + "/gifts_state.json"),
                          "without a folder the memory of the gifts is kept by the program");
                    PokemonGo::Bot::PhoneBot kept(host, asked, {}, options.folder);
                    check(!kept.gift_state_read("gifts_state.json").has_value(), "a folder has its own memory");
                    kept.gift_state_write("gifts_state.json", "{\"day\": \"2026-11-23\"}");
                    const std::optional<QByteArray> in_folder = kept.gift_state_read("gifts_state.json");
                    check(in_folder.has_value() && *in_folder == QByteArray("{\"day\": \"2026-11-23\"}") && QFile::exists(options.folder + "/gifts_state.json"),
                          "and the memory of the gifts is a file there");
                    QFile::remove(options.folder + "/gifts_state.json");
                }
                const qsizetype before_run = read_lines(adb_log).size();
                const double wait = bot.do_encounter(cv::Mat(2208, 1768, CV_8UC3, cv::Scalar(10, 20, 30)));
                check(wait == 3 && read_lines(adb_log).size() == before_run + 1, "a catch screen is left with one tap (run away)");
                check(bot.count("stops") == "(this run: 1 stops, 0 caught, 0 fled)", "the stops of the run are counted");
            }
            const QString models_folder = qEnvironmentVariable("AIPLAYSALL_MODELS");
            if (!models_folder.isEmpty()){
                Options with_models = options;
                with_models.models = models_folder;
                AgentHost classified("127.0.0.1", port, token, with_models, nullptr);
                guess = classified.screen_class(cv::Mat(2208, 1768, CV_8UC3, cv::Scalar(10, 20, 30)));
                check(guess.first != "onbekend" && guess.second > 0.0 && guess.second <= 1.0, "with the models the screen classifier says which screen it is (" + guess.first + ")");
            }
        }
        {
            PokemonGo::Loop::Stream* stream = host.stream();
            check(stream != nullptr, "the host has the live video");
            if (stream != nullptr){
                long long serial = 0;
                double when = 0;
                cv::Mat small;
                const double asked = now_seconds();
                //  (As a fight does it: a video of another shape than the screen is used after a screenshot that says the same size again.)
                bool came = false;
                for (int i = 0; i < 3 && !came; i++){
                    (void)host.screenshot();
                    came = stream->wait_new(0, 10.0, 0.0, serial, when, small);
                }
                check(came, "a picture of the live video comes");
                check(came && small.cols == 704 && small.rows == 880 && serial >= 1, "on the size of the video of gamebot.py");
                check(came && when >= asked && when <= now_seconds(), "stamped with the moment it came in");
                //  As JPEG: the red picture of the test. As H.264 (agent 0.6.0, when this computer has FFmpeg): the test pattern of
                //  phone.h264 (432 x 540, made 704 x 880), black at the top left and red a little to its right.
                const QString source = stream->describe();
                if (source.contains("as H.264")){
                    const cv::Vec3b black = small.empty() ? cv::Vec3b() : small.at<cv::Vec3b>(13, 13);
                    const cv::Vec3b red = small.empty() ? cv::Vec3b() : small.at<cv::Vec3b>(26, 130);
                    check(black[0] < 40 && black[1] < 40 && black[2] < 40 && red[2] > 180 && red[1] < 70 && red[0] < 70,
                        "with the colours of the test pattern, as H.264 (" + source + ")");
                }else{
                    const cv::Vec3b pixel = small.empty() ? cv::Vec3b() : small.at<cv::Vec3b>(400, 300);
                    check(std::abs(pixel[2] - 200) < 14 && std::abs(pixel[1] - 30) < 14 && std::abs(pixel[0] - 30) < 14,
                        "with the colours of the phone (" + source + ")");
                }
                check(stream->healthy() && !stream->describe().isEmpty(), "the video is healthy");
                const double mark = now_seconds();
                long long next = 0;
                double next_when = 0;
                cv::Mat next_small;
                const bool newer = stream->wait_new(serial, 10.0, mark, next, next_when, next_small);
                check(newer && next > serial && next_when >= mark, "a picture that is newer than one, and taken after the moment that is asked for, comes");
                check(!stream->wait_new(serial + 1000000, 0.3, 0.0, next, next_when, next_small), "none comes out of the future");
                //  The waits of the bot after a touch: they look for a change, not at the picture.
                PokemonGo::Phone::AgentStream* waits = dynamic_cast<PokemonGo::Phone::AgentStream*>(stream);
                const uint64_t made = PhoneFrame::made();
                long long changed = 0;
                double changed_when = 0;
                const double touched = now_seconds();
                check(waits != nullptr && waits->wait_change(next, 10.0, touched, changed, changed_when) && changed > next && changed_when >= touched
                      && !waits->wait_change(changed + 1000000, 0.3, 0.0, changed, changed_when) && PhoneFrame::made() == made,
                      "a wait for a change of the screen sees it, and makes no picture");
                stream->close();
                check(!stream->healthy() && !stream->wait_new(0, 0.5, 0.0, next, next_when, next_small), "a video that is closed is none");
                PokemonGo::Loop::Stream* again = host.stream();
                long long third = 0;
                double third_when = 0;
                cv::Mat third_small;
                check(again != nullptr && again->wait_new(0, 10.0, 0.0, third, third_when, third_small), "the next fight has a video of its own");
                again->close();
            }
        }
        {
            PokemonGo::Fight::Known seen = {{"Lanturn", {{"Surf", 2}}}};
            host.save_seen(seen);
            check(host.load_seen() == seen && QFile::exists(options.folder + "/battle_seen.json"), "what is seen of the foes is kept in the folder of the bot");
            cv::Mat picture(10, 10, CV_8UC3, cv::Scalar(1, 2, 3));
            host.save_picture("g_battle_test.png", picture);
            check(QFile::exists(options.folder + "/pictures/g_battle_test.png"), "a picture to look at afterwards is kept");
        }
        {
            //  the data of the battles is in the program itself (build 0.3.0.6 had none: every team was "not in the data")
            QString data_error;
            check(PokemonGo::Battle::load_data(PokemonGo::Battle::BUILT_IN_DATA, data_error), "the data of the battles is in the program: " + data_error);
            //  the team: the preset where the folder has no file, the team of the file where it has one, an error where it has a file that cannot be used
            QFile::remove(options.folder + "/battle_team.json");
            check(host.load_team().size() == 3, "the team is the preset where the folder of the bot has no file");
            QFile team(options.folder + "/battle_team.json");
            check(team.open(QIODevice::WriteOnly) && team.write("[{\"species\": \"lanturn\", \"cp\": 1494, \"hp\": 186}]") > 0, "a team file is written");
            team.close();
            const std::vector<PokemonGo::Battle::Mon> mine = host.load_team();
            check(mine.size() == 1 && mine[0].species == "lanturn", "the team is the one of battle_team.json in the folder of the bot");
            check(team.open(QIODevice::WriteOnly) && team.write("[{\"species\": \"missingno\"}]") > 0, "another team file is written");
            team.close();
            bool refused = false;
            try{
                host.load_team();
            }catch (const std::runtime_error&){
                refused = true;
            }
            check(refused, "a team with a Pokémon that is not in the data is refused");
            QFile::remove(options.folder + "/battle_team.json");
        }
    }

    //  The programs of the game "Pokémon GO": presets of the bot. What each asks for must be what it is called.
    {
        check(PokemonGo::pokemon_go_program_count() == 5, "the game has its five programs (Auto play does what the separate ones did)");
        auto asks = [&](const std::string& program, const std::string& key){
            for (const std::pair<std::string, bool>& option : PokemonGo::pokemon_go_switches(program)){
                if (option.first == key){
                    return option.second;
                }
            }
            return false;
        };
        const std::string battles = "GO Battle League";
        const std::string teams = "Your Pok\xc3\xa9mon and teams";
        const std::string part = "One part of the bot";
        const std::string vivillon = "Vivillon friends";
        const std::string autoplay = "Auto play";
        check(asks(autoplay, "spin") && asks(autoplay, "catch") && asks(autoplay, "gifts_open") && asks(autoplay, "gifts_send")
              && !asks(autoplay, "rocket_fight") && !asks(autoplay, "quests"),
              "Auto play spins, catches and does the gifts until more is chosen");
        check(asks(autoplay, "daily_cycle") && asks(autoplay, "battle_give_up"), "Auto play plays every app of the phone, one after the other, from the start time");
        check(!asks(autoplay, "battle") && !asks(autoplay, "teams_weekly"), "Auto play fights no GO Battle League battles and keeps no teams unless it is told to");
        for (const char* gone : {"Spin Pok\xc3\xa9Stops", "Catch Pok\xc3\xa9mon", "Gifts", "Daily run", "Team GO Rocket battles", "Claim GO Pass rewards"}){
            check(PokemonGo::pokemon_go_switches(gone).empty(), "the separate program " + QString::fromUtf8(gone) + " is gone: Auto play does it");
        }
        check(asks(battles, "battle") && asks(battles, "battle_give_up") && !asks(battles, "spin") && !asks(battles, "catch"), "GO Battle League only fights");
        check(!asks(teams, "spin") && !asks(teams, "battle") && PokemonGo::pokemon_go_switches(teams).size() == 2, "Your Pokemon and teams changes next to nothing of the bot");
        check(!asks(part, "spin") && !asks(part, "daily_cycle"), "One part of the bot leaves what it does to the part");
        check(asks(vivillon, "gifts_open") && !asks(vivillon, "spin") && !asks(vivillon, "battle") && !asks(vivillon, "bag_clean"), "Vivillon friends does the gifts and nothing else of the bot");
        check(PokemonGo::pokemon_go_switches("Not a program").empty(), "a program that is not there asks nothing");
        for (const std::string& program : {autoplay, battles, teams, part, vivillon}){
            const std::vector<std::pair<std::string, bool>> switches = PokemonGo::pokemon_go_switches(program);
            const bool service = program == autoplay;
            check(service ? switches.size() == 18 : !switches.empty(), "each program says what it asks of the bot's switches (" + QString::fromStdString(program) + ")");
        }
    }

    //  The live picture.
    {
        MobileVideo video("127.0.0.1", port, token, 10, 300);
        video.start();
        QImage first;
        quint64 serial = 0;
        check(video.wait_newer(first, 0, 10000, &serial), "the live picture gives a first picture: " + video.error());
        check(first.size() == QSize(48, 96), "it is the picture of the phone (" + QString::number(first.width()) + "x" + QString::number(first.height()) + ")");
        const QColor color = first.isNull() ? QColor() : first.pixelColor(24, 48);
        check(std::abs(color.red() - 200) < 40 && std::abs(color.green() - 30) < 40 && std::abs(color.blue() - 30) < 40,
            "with its colors (" + color.name() + ")");
        QImage next;
        quint64 later = serial;
        check(video.wait_newer(next, serial, 5000, &later) && later > serial, "and more pictures come");
        QImage newest;
        quint64 count = 0;
        check(video.latest(newest, &count) && count >= later, "the newest picture can be asked for at any time");
        check(video.error().isEmpty(), "with nothing wrong");
        QElapsedTimer stopping;
        stopping.start();
        video.stop();
        check(stopping.elapsed() < 3000, "it stops at once");

        //  A wrong token: no pictures, and it says why.
        MobileVideo stranger("127.0.0.1", port, "not-the-token", 10, 300);
        stranger.start();
        QImage none;
        check(!stranger.wait_newer(none, 0, 1500), "a wrong token gets no picture");
        check(stranger.error().contains("token"), "and is told why (" + stranger.error() + ")");
        stranger.stop();
    }

    //  The live picture as H.264 (agent 0.6.0): unpacked here with the FFmpeg of Qt, one connection for all who look.
    {
        const FFmpegLibrary& ff = ffmpeg_library();
        //  (other parts of the test looked at the H.264 picture before: only the connections from here on are counted)
        const auto h264_starts = [&]{
            QFile log(h264_log);
            return log.open(QIODevice::ReadOnly) ? (int)log.readAll().count("start") : 0;
        };
        //  (the earlier ones have closed: the last viewer that leaves ends the connection)
        QThread::msleep(1500);
        const int starts_before = h264_starts();
        MobileVideo wide("127.0.0.1", port, token, 10, 540, true, true);
        wide.start();
        QImage first;
        quint64 serial = 0;
        check(wide.wait_newer(first, 0, 15000, &serial), "the H.264 picture gives a first picture: " + wide.error());
        if (!ff.ok){
            check(wide.source() == "JPEG", "without FFmpeg (" + ff.error + ") the picture stays JPEG (" + wide.source() + ")");
        }else{
            check(wide.source() == "H.264", "it comes as H.264 (" + wide.source() + ")");
            //  The test pattern is 432 x 540: made 540 wide here.
            check(first.width() == 540 && std::abs(first.height() - 675) <= 1,
                "at the width that was asked (" + QString::number(first.width()) + "x" + QString::number(first.height()) + ")");
            const QColor black = first.isNull() ? QColor() : first.pixelColor(10, 10);
            const QColor red = first.isNull() ? QColor() : first.pixelColor(100, 20);
            check(black.red() < 40 && black.green() < 40 && black.blue() < 40 && red.red() > 180 && red.green() < 70 && red.blue() < 70,
                "with the colors of the test pattern (" + black.name() + ", " + red.name() + ")");
            //  A second one at another width: the same connection, the picture made smaller.
            MobileVideo narrow("127.0.0.1", port, token, 10, 270, true, true);
            narrow.start();
            QImage small;
            check(narrow.wait_newer(small, 0, 10000), "a second one gets pictures too: " + narrow.error());
            check(small.width() == 270, "at its own width (" + QString::number(small.width()) + ")");
            //  The connection is made again for the shape of the picture (see
            //  below), and the second one has the newest picture at once, also
            //  in the meantime (on the Mac of the tests that takes 3 seconds).
            //  The pictures are counted on the connection that stays.
            QElapsedTimer again;
            again.start();
            while (h264_starts() - starts_before < 2 && again.elapsed() < 10000){
                QThread::msleep(50);
            }
            quint64 count_before = 0;
            QImage newest;
            wide.latest(newest, &count_before);
            check(wide.wait_newer(newest, count_before, 10000), "and the pictures go on: " + wide.error());
            QThread::msleep(1000);
            const H264Counts& counts = h264_counts();
            const uint64_t reads_before = counts.reads, bytes_before = counts.bytes, packets_before = counts.packets;
            const uint64_t pictures_before = counts.pictures, unpack_before = counts.unpack_usec;
            wide.latest(newest, &count_before);
            QThread::msleep(1000);
            quint64 count_after = 0;
            wide.latest(newest, &count_after);
            const uint64_t pictures_in = counts.pictures - pictures_before;
            //  (where the time went when they are few: the connection, the packets or the unpacking)
            check(count_after - count_before >= 10,
                "many pictures a second come (" + QString::number(count_after - count_before) + " in one second; the test sends 30; "
                + QString("%1 reads, %2 bytes, %3 packets, %4 pictures unpacked in %5 ms on average; TLS: %6, %7)")
                    .arg((qulonglong)(counts.reads - reads_before)).arg((qulonglong)(counts.bytes - bytes_before))
                    .arg((qlonglong)counts.packets - (qlonglong)packets_before).arg((qulonglong)pictures_in)
                    .arg(pictures_in == 0 ? 0.0 : (double)(counts.unpack_usec - unpack_before) / 1000.0 / (double)pictures_in, 0, 'f', 2)
                    .arg(PiTls::pinned("127.0.0.1", port) ? "yes" : "no", QSslSocket::activeBackend()));
            //  Two: the first picture is 1.25 times as high as wide, not the 2.5
            //  that was guessed, so the phone is asked once more for a picture
            //  of that shape (MobileH264Shared::size_for); the second viewer
            //  shares that connection.
            const int starts = h264_starts() - starts_before;
            check(starts == 2, "both share one connection to the agent, asked once more for the shape of the picture (" + QString::number(starts) + " connections)");
            narrow.stop();
            //  Nobody asks for a picture: they come, and none is made.
            {
                const uint64_t made_before = PhoneFrame::made();
                const quint64 from = wide.newest();
                QThread::msleep(700);
                const quint64 to = wide.newest();
                const uint64_t made_after = PhoneFrame::made();
                check(to > from && made_after == made_before,
                    QString("the pictures that nobody asks for are not made (%1 came, %2 made)").arg(to - from).arg((qulonglong)(made_after - made_before)));
            }
        }
        QElapsedTimer stopping;
        stopping.start();
        wide.stop();
        check(stopping.elapsed() < 3000, "it stops at once");

        MobileVideo stranger("127.0.0.1", port, "not-the-token", 10, 300, true, true);
        stranger.start();
        QImage none;
        check(!stranger.wait_newer(none, 0, 1500), "a wrong token gets no H.264 picture");
        check(stranger.error().contains("token"), "and is told why (" + stranger.error() + ")");
        stranger.stop();
    }

    //  The phone on this computer's USB (experimental): AIPlaysAll is its own agent, with adb and scrcpy's server, at the address "usb".
    //  Here the fake adb plays the phone, and its fake scrcpy server keeps the touches and sends the test pattern (see fake_adb.py).
    {
        const QString usb_folder = scratch.path() + "/usb";
        const QString scrcpy_folder = scratch.path() + "/scrcpy";
        check(QDir().mkpath(usb_folder) && QDir().mkpath(scrcpy_folder), "folders for the agent of this computer");
        qputenv("FAKE_SCRCPY_DIR", QDir::toNativeSeparators(scrcpy_folder).toUtf8());
        qputenv("FAKE_SCRCPY_H264", QDir::toNativeSeparators(h264_file).toUtf8());
        PhoneUsb::Tools tools;
        tools.adb = python;
        tools.adb_args = QStringList{fake};
        tools.server = usb_folder + "/scrcpy-server";
        tools.version = "5.2";
        tools.token = "usb-test-token";
        tools.folder = usb_folder;
        {
            QFile server(tools.server);
            check(server.open(QIODevice::WriteOnly) && server.write("not a real server") > 0, "a stand-in for scrcpy's server");
        }
        QString usb_error;
        const int usb_port = PhoneUsb::start(tools, usb_error);
        check(usb_port > 0, "the agent of this computer listens: " + usb_error);
        check(PhoneUsb::is_usb("usb") && PhoneUsb::is_usb(" USB ") && !PhoneUsb::is_usb("aiplaysall.local"), "\"usb\" is the address of the phone on USB");
        if (usb_port > 0){
            const MobileAgent usb_phone(PhoneUsb::USB_HOST, 0, tools.token, 20000);
            usb_error.clear();
            check(usb_phone.ping(&usb_error), "ping on USB: " + usb_error);
            //  Auto play reads the version and what the agent can do from /v1/info (build 0.3.8.1 stopped on "too old (0.1.0)").
            MobileInfo usb_info;
            usb_error.clear();
            check(usb_phone.info(usb_info, &usb_error), "info on USB: " + usb_error);
            check(usb_info.version == "0.7.0", "info on USB says the version of the agent (" + usb_info.version + ")");
            bool usb_can_play = true;
            for (const char* feature : {"tap_kind", "app", "touch", "app_list"}){
                usb_can_play = usb_can_play && usb_info.features.contains(QString::fromLatin1(feature));
            }
            check(usb_can_play, "info on USB says what Auto play needs (" + usb_info.features.join(", ") + ")");
            //  The other games that have programs of their own (Arknights, Azur Lane, Endfield, Fate/Grand Order): listed, closed and
            //  started like Pokemon GO, and no other app.
            {
                qputenv("FAKE_PACKAGES", "package:com.YoStarEN.AzurLane|package:com.android.settings|package:com.nianticlabs.pokemongo|package:com.YoStarEN.Arknights|package:com.gryphline.endfield.gp");
                QStringList games;
                usb_error.clear();
                check(usb_info.features.contains("app_games") && usb_phone.app_games(games, &usb_error), "the installed games are asked for: " + usb_error);
                check(games == QStringList({"com.nianticlabs.pokemongo", "com.YoStarEN.Arknights", "com.YoStarEN.AzurLane", "com.gryphline.endfield.gp"}),
                    "every game that has a program, and nothing else (" + games.join(", ") + ")");
                QStringList go;
                check(usb_phone.app_list(go, &usb_error) && go == QStringList{"com.nianticlabs.pokemongo"}, "and Pokemon GO's own list is only its own (" + go.join(", ") + ")");
                qunsetenv("FAKE_PACKAGES");
                usb_error.clear();
                check(usb_phone.app_start("com.YoStarEN.Arknights", &usb_error), "another game is started: " + usb_error);
                check(usb_phone.app_end("com.YoStarEN.Arknights", &usb_error) && usb_phone.app_stop("com.aniplex.fategrandorder.en", &usb_error),
                    "and closed: " + usb_error);
                check(!usb_phone.app_stop("com.android.settings", &usb_error) && !usb_phone.app_start("com.YoStarEN.AzurLane; reboot", &usb_error)
                        && !usb_phone.app_start("com.YoStarEN.AzurLane2", &usb_error) && !usb_phone.app_start("com.gryphline.endfield.gp.x", &usb_error),
                    "an app without a program and a name that could be a command are refused (" + usb_error + ")");
            }
            usb_error.clear();
            check(usb_phone.tap(100, 200, 120, &usb_error), "the first tap on USB (through input while scrcpy's server starts): " + usb_error);
            //  Then the touches go to scrcpy's server: the fake one writes what it gets.
            QElapsedTimer waited;
            waited.start();
            qint64 touched = 0;
            while (touched == 0 && waited.elapsed() < 15000){
                QThread::msleep(300);
                usb_error.clear();
                check(usb_phone.tap(110, 210, 120, &usb_error), "a tap on USB: " + usb_error);
                touched = QFileInfo(scrcpy_folder + "/touch.bin").size();
            }
            check(touched > 0, "the taps reach scrcpy's server (" + QString::number(touched) + " bytes)");
            //  The cable is out for a moment: what every request says is written down.
            {
                const std::shared_ptr<MobileContact> contact = std::make_shared<MobileContact>();
                MobileAgent watched(PhoneUsb::USB_HOST, 0, tools.token, 20000);
                watched.watch(contact);
                const MobileAgent copy = watched;
                const QString cable = scratch.path() + "/cable";
                qputenv("FAKE_ADB_FAIL_FILE", QDir::toNativeSeparators(cable).toUtf8());
                {
                    QFile out_now(cable);
                    check(out_now.open(QIODevice::WriteOnly), "the cable is taken out for the test");
                }
                bool awake = false;
                usb_error.clear();
                check(!copy.power_awake(awake, &usb_error) && contact->gone_for().has_value() && contact->why().contains("device offline"),
                    "a phone on USB whose cable is out is written down as gone (" + usb_error + " | " + contact->why() + ")");
                check(copy.ping() && contact->gone_for().has_value(), "the agent of this computer still answers, and that does not bring the phone back");
                QFile::remove(cable);
                check(copy.power_awake(awake) && !contact->gone_for().has_value(), "and it is there again when the cable is in");
                qunsetenv("FAKE_ADB_FAIL_FILE");
                //  A phone whose Android takes no touches from a computer (FAKE_INPUT_FAIL_FILE: `input` says so, scrcpy's server does
                //  not): it is told, and no touch counts as done, not even through the server that was open already.
                const QString refusing = scratch.path() + "/refusing";
                qputenv("FAKE_INPUT_FAIL_FILE", QDir::toNativeSeparators(refusing).toUtf8());
                {
                    QFile refuse_now(refusing);
                    check(refuse_now.open(QIODevice::WriteOnly), "the phone refuses touches for the test");
                }
                usb_error.clear();
                check(!copy.wake(&usb_error) && phone_refuses_touches(usb_error) && contact->refusals() == 1 && !contact->gone_for().has_value(),
                    "a phone that refuses touches is told apart from one that is gone (" + usb_error + ")");
                usb_error.clear();
                check(!copy.tap(120, 220, 120, &usb_error) && phone_refuses_touches(usb_error) && contact->refusals() == 2,
                    "and a tap is no success because scrcpy's server took it (" + usb_error + ")");
                usb_error.clear();
                QString out;
                check(!copy.touch({MobileTouch{"DOWN", 1, 1}, MobileTouch{"UP", 1, 1}}, out, &usb_error) && phone_refuses_touches(usb_error),
                    "nor are the touches of a throw (" + usb_error + ")");
                QString setup_says;
                check(!check_mobile("usb", 0, tools.token, setup_says) && setup_says.startsWith(
                          tr_ui("Connected to %1 over USB, but it refuses touches from this computer.").arg("FakePhone, Android 14, 1000 x 2200"))
                      && setup_says.contains("\n" + mobile_advice(usb_error)),
                    "the test of the connection says what to do about it (" + setup_says + ")");
                QFile::remove(refusing);
                usb_error.clear();
                check(copy.tap(120, 220, 120, &usb_error) && contact->refusals() == 0, "a phone that takes touches again is fine: " + usb_error);
                check(check_mobile("usb", 0, tools.token, setup_says), "and so is the test of the connection (" + setup_says + ")");
                qunsetenv("FAKE_INPUT_FAIL_FILE");
            }
            const MobileAgent usb_stranger(PhoneUsb::USB_HOST, 0, "not-the-token", 5000);
            usb_error.clear();
            check(!usb_stranger.tap(1, 1, 120, &usb_error) && usb_error.contains("token"), "a wrong token cannot tap on USB (" + usb_error + ")");
            if (ffmpeg_library().ok){
                MobileVideo usb_video(PhoneUsb::USB_HOST, 0, tools.token, 10, 540, true, true);
                usb_video.start();
                QImage picture;
                check(usb_video.wait_newer(picture, 0, 15000), "the picture on USB: " + usb_video.error());
                check(usb_video.source() == "H.264" && picture.width() == 540,
                    "as H.264 at the width that was asked (" + usb_video.source() + ", " + QString::number(picture.width()) + ")");
                usb_video.stop();
            }
        }
        qunsetenv("FAKE_SCRCPY_DIR");
        qunsetenv("FAKE_SCRCPY_H264");
    }

    //  A phone that is switched off, and that comes back.
    {
        QFile off(off_file);
        check(off.open(QIODevice::WriteOnly), "the phone is switched off for the test");
        off.close();
        QImage picture;
        error.clear();
        check(!phone.screen(picture, &error) && error.contains("device offline"), "a phone that is off is told as it is (" + error + ")");
        QFile::remove(off_file);
        error.clear();
        check(phone.screen(picture, &error), "and the screen is there again when it is on: " + error);
    }

    //  The agent goes: it is told, and not waited for.
    agent.kill();
    agent.waitForFinished(5000);
    {
        QElapsedTimer waited;
        waited.start();
        const MobileAgent gone("127.0.0.1", port, token, 3000);
        error.clear();
        check(!gone.ping(&error) && !error.isEmpty(), "an agent that is gone is told (" + error + ")");
        check(waited.elapsed() < 8000, "without a long wait");
    }

    return finish();
}


}
}
