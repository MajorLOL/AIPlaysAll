/*  AIPlaysAll Phone USB: the phone on this computer's own USB
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include "miniz-3.1.2/miniz.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneH264.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_PreciseWait.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneUsb{


const char* const USB_HOST = "usb";

bool is_usb(const QString& host){
    return host.trimmed().compare(USB_HOST, Qt::CaseInsensitive) == 0;
}


namespace{

//  For in_use(): the requests being answered now, and when the last one ended.
//  Not under g_lock: that is held while adb is downloaded.
std::atomic<int> g_requests(0);
std::atomic<qint64> g_request_ended(0);
constexpr qint64 IN_USE_MSEC = 30000;

//  What the agent of this computer says of itself (GET /v1/ping): the version of the agent whose protocol it speaks.
//  (0.7.0 added TLS on the network; on this computer's own 127.0.0.1 there is nothing to encrypt, so it has no "tls".)
const char* const VERSION = "0.7.0";
const char* const SCRCPY_VERSION = "5.2";
const char* const SCRCPY_SHA256 = "24c077cb675b72adfa759e9d46a561585201a999fba172e196de85c71aae7e56";
const char* const SCRCPY_DEVICE_PATH = "/data/local/tmp/aiplaysall-scrcpy-server.jar";
constexpr int SCRCPY_CONNECT_MSEC = 10000;
constexpr int ADB_TIMEOUT_MSEC = 30000;
constexpr int CONTROL_IDLE_SECONDS = 300;
constexpr int CONTROL_RETRY_SECONDS = 30;
constexpr int TOUCHES_LOG_SECONDS = 600;
constexpr qint64 MAX_BODY = 64 * 1024;
constexpr int MAX_COORDINATE = 20000;
constexpr int MAX_MS = 10000;
constexpr int SWIPE_STEP_MS = 8;
constexpr int PRESS_GAP_MS = 100;

void log(const QString& text){
    global_logger_tagged().log(("Phone (USB): " + text).toStdString());
}

QString folder_of_tools(){
    return QString::fromStdString(SETTINGS_PATH()) + "PhoneUsb";
}


//  ---- what the agent of this computer is doing while it gets ready (the setup shows it)

std::mutex g_status_lock;
QString g_status;                   //  what it does now ("downloading adb: 3.1 of 7.0 MB"), empty: nothing
QString g_last_error;               //  why the last start failed
qint64 g_failed_msec = 0;           //  when it failed (ms since the epoch), 0: not since the last good start
std::atomic<bool> g_preparing(false);

void set_status(const QString& text){
    std::lock_guard<std::mutex> lock(g_status_lock);
    g_status = text;
}

QString megabytes(qint64 bytes){
    return QString::number((double)bytes / (1024.0 * 1024.0), 'f', 1) + " MB";
}

//  `dumpsys window` of Android 10 to 14 starts for two hours with the state of the moment that an app did not answer: windows that are not there any more.
QString without_last_anr(const QString& text){
    const qsizetype start = text.indexOf("WINDOW MANAGER LAST ANR");
    const qsizetype end = start < 0 ? -1 : text.indexOf("WINDOW MANAGER POLICY STATE", start);
    return end < 0 ? text : text.left(start) + text.mid(end);
}

bool good_sha256(const QByteArray& data, const char* sha256){
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() == QByteArray(sha256);
}


//  ---- downloads (adb, scrcpy's server)

//  A download stops when nothing comes for this long, or when it takes longer than the second.
//  (Build 0.3.8.1, 12 December 2026: Qt's own transfer timeout of 60 s ended the download of the
//  platform-tools with "Operation timed out" and nothing in the log of how far it got.)
constexpr int DOWNLOAD_IDLE_MSEC = 30000;
constexpr int DOWNLOAD_MAX_MSEC = 15 * 60 * 1000;

//  One try. "retry": whether a second try can help (not after a 404).
bool download_once(const QString& url, const QString& what, QByteArray& data, QString& error, bool& retry, bool show = true){
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    //  HTTP/1.1: some proxies and virus scanners hold HTTP/2 back.
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    //  GitHub's API answers nothing without one.
    request.setRawHeader("User-Agent", "AIPlaysAll");
    //  Not Qt's transfer timeout: the two timers below, which say how far it got.
    request.setTransferTimeout(0);
    QElapsedTimer clock;
    clock.start();
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop;
    QTimer idle;
    idle.setSingleShot(true);
    QTimer whole;
    whole.setSingleShot(true);
    qint64 got = 0;
    qint64 told_msec = 0;
    QString stopped;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::downloadProgress, &loop, [&](qint64 received, qint64 size){
        if (received > got){
            idle.start(DOWNLOAD_IDLE_MSEC);
        }
        got = received;
        const QString sofar = size > 0 ? megabytes(received) + " of " + megabytes(size) : megabytes(received);
        if (show){
            set_status("downloading " + what + ": " + sofar);
        }
        const qint64 now = clock.elapsed();
        if (now - told_msec >= 10000){
            told_msec = now;
            log("the download of " + what + ": " + sofar + " after " + QString::number(now / 1000) + " s.");
        }
    });
    QObject::connect(&idle, &QTimer::timeout, &loop, [&]{
        stopped = got > 0
            ? QString("nothing more came for %1 s, after %2").arg(DOWNLOAD_IDLE_MSEC / 1000).arg(megabytes(got))
            : QString("nothing came in %1 s (a firewall, proxy or virus scanner may hold it back)").arg(DOWNLOAD_IDLE_MSEC / 1000);
        reply->abort();
    });
    QObject::connect(&whole, &QTimer::timeout, &loop, [&]{
        stopped = QString("it took longer than %1 minutes (%2 came)").arg(DOWNLOAD_MAX_MSEC / 60000).arg(megabytes(got));
        reply->abort();
    });
    if (show){
        set_status("downloading " + what);
    }
    idle.start(DOWNLOAD_IDLE_MSEC);
    whole.start(DOWNLOAD_MAX_MSEC);
    loop.exec();
    idle.stop();
    whole.stop();
    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool ok = stopped.isEmpty() && reply->error() == QNetworkReply::NoError;
    if (ok){
        data = reply->readAll();
        log(QString("downloaded %1: %2 in %3 s.").arg(what, megabytes(data.size())).arg((double)clock.elapsed() / 1000.0, 0, 'f', 1));
    }else{
        error = "the download of " + url + " failed: " + (stopped.isEmpty() ? reply->errorString() : stopped);
        retry = code < 400 || code >= 500;
    }
    reply->deleteLater();
    return ok;
}

//  The download, a second time when the first did not work and it can help.
//  "show": what it does goes in status() (adb and scrcpy's server, which the setup's page of the phone waits for).
bool download(const QString& url, const QString& what, QByteArray& data, QString& error, bool show = true){
    for (int attempt = 1; ; attempt++){
        bool retry = false;
        if (download_once(url, what, data, error, retry, show)){
            return true;
        }
        if (!retry || attempt >= 2){
            return false;
        }
        log(error + "; once more.");
        QThread::msleep(2000);
    }
}

//  The files of a zip into "target" (folders as they are in it).
bool unzip(const QByteArray& zip, const QString& target, QString& error){
    mz_zip_archive archive;
    std::memset(&archive, 0, sizeof(archive));
    if (!mz_zip_reader_init_mem(&archive, zip.constData(), (size_t)zip.size(), 0)){
        error = "the download is not a zip";
        return false;
    }
    bool ok = true;
    const mz_uint count = mz_zip_reader_get_num_files(&archive);
    for (mz_uint i = 0; i < count && ok; i++){
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&archive, i, &stat)){
            ok = false;
            break;
        }
        const QString name = QString::fromUtf8(stat.m_filename);
        if (name.contains("..") || name.startsWith('/') || name.contains(':')){
            continue;
        }
        const QString path = target + "/" + name;
        if (mz_zip_reader_is_file_a_directory(&archive, i)){
            QDir().mkpath(path);
            continue;
        }
        QDir().mkpath(QFileInfo(path).absolutePath());
        size_t size = 0;
        void* bytes = mz_zip_reader_extract_to_heap(&archive, i, &size, 0);
        if (bytes == nullptr){
            ok = false;
            break;
        }
        QFile file(path);
        ok = file.open(QIODevice::WriteOnly) && file.write((const char*)bytes, (qint64)size) == (qint64)size;
        file.close();
        mz_free(bytes);
        //  (adb has to be a program on Linux and macOS)
        file.setPermissions(file.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    }
    mz_zip_reader_end(&archive);
    if (!ok){
        error = "the zip could not be unpacked into " + target;
    }
    return ok;
}

QString adb_name(){
#if defined(_WIN32)
    return "adb.exe";
#else
    return "adb";
#endif
}

bool is_adb(const QString& path){
    const QFileInfo info(path);
    return !path.isEmpty() && info.exists() && info.isFile();
}

//  Android's platform-tools of Google for this system (also what the setup tells to download by hand).
QString google_url(){
#if defined(_WIN32)
    return "https://dl.google.com/android/repository/platform-tools-latest-windows.zip";
#elif defined(__APPLE__)
    return "https://dl.google.com/android/repository/platform-tools-latest-darwin.zip";
#else
    return "https://dl.google.com/android/repository/platform-tools-latest-linux.zip";
#endif
}

#if defined(_WIN32)
//  scrcpy for Windows (GitHub, checked by its SHA-256): adb.exe with its two DLLs, and scrcpy's server.
const char* const SCRCPY_WIN64_SHA256 = "f5f70ed1f7fa09577f1b6d79743623bfd52f325c5e4d3c37eec6771d8234e0fa";
QString scrcpy_win64_url(){
    return QString("https://github.com/Genymobile/scrcpy/releases/download/v%1/scrcpy-win64-v%1.zip").arg(SCRCPY_VERSION);
}
#endif

//  The adb chosen by hand in the setup ("Choose adb or its zip"), kept in PhoneUsb/adb.txt.
QString chosen_file(){
    return folder_of_tools() + "/adb.txt";
}
QString chosen_adb(){
    QFile file(chosen_file());
    if (!file.open(QIODevice::ReadOnly)){
        return QString();
    }
    const QString path = QString::fromUtf8(file.readAll()).trimmed();
    return is_adb(path) ? path : QString();
}

//  adb in a folder that a zip was unpacked into: platform-tools/adb, scrcpy-win64-v<version>/adb.exe or adb itself.
QString adb_unpacked_in(const QString& folder){
    const QDir dir(folder);
    if (is_adb(dir.filePath("platform-tools/" + adb_name()))){
        return dir.filePath("platform-tools/" + adb_name());
    }
    for (const QString& one : dir.entryList(QStringList{"scrcpy-win64*", "platform-tools*"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)){
        for (const QString& inner : {one + "/" + adb_name(), one + "/platform-tools/" + adb_name()}){
            if (is_adb(dir.filePath(inner))){
                return dir.filePath(inner);
            }
        }
    }
    if (is_adb(dir.filePath(adb_name()))){
        return dir.filePath(adb_name());
    }
    return QString();
}

//  Where adb already is when Android Studio, scrcpy (its zip, winget, Scoop, Chocolatey), Homebrew
//  or a download by hand (in Downloads) put it there.
QStringList known_adb_places(){
    QStringList places;
    const QString home = QDir::homePath();
    for (const char* variable : {"ANDROID_HOME", "ANDROID_SDK_ROOT"}){
        const QString sdk = qEnvironmentVariable(variable);
        if (!sdk.isEmpty()){
            places << sdk + "/platform-tools/" + adb_name();
        }
    }
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
#if defined(_WIN32)
    const QString local = qEnvironmentVariable("LOCALAPPDATA");
    if (!local.isEmpty()){
        places << local + "/Android/Sdk/platform-tools/adb.exe";
        //  winget: Packages/Genymobile.scrcpy_<source>/scrcpy-win64-v<version>/adb.exe
        const QDir packages(local + "/Microsoft/WinGet/Packages");
        for (const QString& one : packages.entryList(QStringList{"Genymobile.scrcpy*"}, QDir::Dirs | QDir::NoDotAndDotDot)){
            const QDir package(packages.filePath(one));
            for (const QString& inner : package.entryList(QStringList{"scrcpy-win64*"}, QDir::Dirs | QDir::NoDotAndDotDot)){
                places << package.filePath(inner + "/adb.exe");
            }
        }
        places << local + "/Microsoft/WinGet/Links/adb.exe";
    }
    places << home + "/scoop/apps/scrcpy/current/adb.exe"
           << home + "/scoop/apps/adb/current/platform-tools/adb.exe"
           << "C:/ProgramData/chocolatey/bin/adb.exe"
           << "C:/platform-tools/adb.exe"
           << "C:/adb/adb.exe"
           << home + "/platform-tools/adb.exe";
#elif defined(__APPLE__)
    places << home + "/Library/Android/sdk/platform-tools/adb" << "/opt/homebrew/bin/adb" << "/usr/local/bin/adb";
#else
    places << home + "/Android/Sdk/platform-tools/adb" << "/usr/bin/adb";
#endif
    if (!downloads.isEmpty()){
        const QString unpacked = adb_unpacked_in(downloads);
        if (!unpacked.isEmpty()){
            places << unpacked;
        }
    }
    return places;
}

//  A zip of the platform-tools or of scrcpy for Windows downloaded by hand (in the browser): in PhoneUsb or in Downloads, newest first.
QStringList zips_by_hand(){
    QStringList zips;
    const QStringList patterns{"platform-tools*.zip", "scrcpy-win64*.zip"};
    for (const QString& folder : {folder_of_tools(), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)}){
        if (folder.isEmpty()){
            continue;
        }
        for (const QFileInfo& one : QDir(folder).entryInfoList(patterns, QDir::Files, QDir::Time)){
            zips << one.absoluteFilePath();
        }
    }
    return zips;
}

//  A zip unpacked into PhoneUsb: its adb, or empty and "error".
QString adb_from_zip(const QByteArray& zip, QString& error){
    QDir().mkpath(folder_of_tools());
    if (!unzip(zip, folder_of_tools(), error)){
        return QString();
    }
    const QString adb = adb_unpacked_in(folder_of_tools());
    if (adb.isEmpty()){
        error = "the zip has no " + adb_name();
    }
    return adb;
}

//  adb of Android's platform-tools: one that is already there, or downloaded.
QString find_adb(QString& error){
    auto found = [](const QString& path, const QString& where){
        log("adb: " + path + " (" + where + ").");
        return path;
    };
    const QString variable = qEnvironmentVariable("AIPLAYSALL_ADB");
    if (!variable.isEmpty()){
        return found(variable, "the variable AIPLAYSALL_ADB");
    }
    const QString chosen = chosen_adb();
    if (!chosen.isEmpty()){
        return found(chosen, "chosen in the setup");
    }
    const QString mine = adb_unpacked_in(folder_of_tools());
    if (!mine.isEmpty()){
        return found(mine, "downloaded before");
    }
    const QString path = QStandardPaths::findExecutable("adb");
    if (!path.isEmpty()){
        return found(path, "on the PATH");
    }
    for (const QString& place : known_adb_places()){
        if (is_adb(place)){
            return found(place, "already on this computer");
        }
    }
    for (const QString& zip : zips_by_hand()){
        QFile file(zip);
        QString why;
        if (file.open(QIODevice::ReadOnly)){
            const QString adb = adb_from_zip(file.readAll(), why);
            if (!adb.isEmpty()){
                return found(adb, "unpacked from " + zip);
            }
        }
        log("the zip " + zip + " gives no adb: " + why);
    }

    QStringList errors;
#if defined(_WIN32)
    {
        //  First from GitHub (where the updates of AIPlaysAll come from too): one zip of 12 MB, checked by its SHA-256.
        const QString url = scrcpy_win64_url();
        log("adb is not on this computer: it comes with scrcpy for Windows, downloaded from GitHub (" + url + ").");
        QByteArray zip;
        QString why;
        if (download(url, "adb (scrcpy for Windows)", zip, why)){
            if (!good_sha256(zip, SCRCPY_WIN64_SHA256)){
                why = "the download of scrcpy for Windows is not the file it should be (SHA-256)";
            }else{
                const QString adb = adb_from_zip(zip, why);
                if (!adb.isEmpty()){
                    return found(adb, "downloaded from GitHub");
                }
            }
        }
        log("adb from GitHub: " + why);
        errors << why;
    }
#endif
    {
        const QString url = google_url();
        log("adb is downloaded from Google: Android's platform-tools (" + url + ").");
        QByteArray zip;
        QString why;
        if (download(url, "adb (Android's platform-tools)", zip, why)){
            const QString adb = adb_from_zip(zip, why);
            if (!adb.isEmpty()){
                return found(adb, "downloaded from Google");
            }
        }
        log("adb from Google: " + why);
        errors << why;
    }
    error = errors.join("; and ");
    return QString();
}

//  scrcpy's server (the same file and version as Mobile/agent uses), checked by its SHA-256: kept, from the zip of scrcpy
//  for Windows (next to "adb" or in PhoneUsb), or downloaded.
QString find_server(const QString& adb, QString& error){
    const QString file = folder_of_tools() + "/scrcpy-server-v" + SCRCPY_VERSION;
    {
        QFile kept(file);
        if (kept.open(QIODevice::ReadOnly) && good_sha256(kept.readAll(), SCRCPY_SHA256)){
            return file;
        }
    }
    QByteArray data;
    QStringList near;
    if (!adb.isEmpty()){
        near << QFileInfo(adb).absolutePath() + "/scrcpy-server";
    }
    const QDir tools(folder_of_tools());
    for (const QString& one : tools.entryList(QStringList{"scrcpy-win64*"}, QDir::Dirs | QDir::NoDotAndDotDot)){
        near << tools.filePath(one + "/scrcpy-server");
    }
    for (const QString& one : near){
        QFile candidate(one);
        if (candidate.open(QIODevice::ReadOnly)){
            QByteArray bytes = candidate.readAll();
            if (good_sha256(bytes, SCRCPY_SHA256)){
                data = std::move(bytes);
                log("scrcpy's server: " + one + ".");
                break;
            }
        }
    }
    if (data.isEmpty()){
        const QString url = QString("https://github.com/Genymobile/scrcpy/releases/download/v%1/scrcpy-server-v%1").arg(SCRCPY_VERSION);
        log("scrcpy's server is downloaded (" + url + ").");
        if (!download(url, "scrcpy's server", data, error)){
            return QString();
        }
        if (!good_sha256(data, SCRCPY_SHA256)){
            error = "the download of scrcpy's server is not the file it should be (SHA-256)";
            return QString();
        }
    }
    QDir().mkpath(folder_of_tools());
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size()){
        error = "scrcpy's server cannot be written to " + file;
        return QString();
    }
    return file;
}


//  ---- adb

class Adb{
public:
    explicit Adb(const Tools& tools) : m_tools(tools) {}

    QStringList line(const QStringList& args) const{
        QStringList all = m_tools.adb_args;
        if (!m_tools.serial.isEmpty()){
            all << "-s" << m_tools.serial;
        }
        return all + args;
    }
    const QString& program() const{ return m_tools.adb; }

    //  What adb wrote; false and "error" (plain words) when it failed.
    bool run(const QStringList& args, QByteArray& out, QString& error, int timeout_msec = ADB_TIMEOUT_MSEC) const{
        QProcess process;
        process.start(m_tools.adb, line(args));
        if (!process.waitForStarted(10000)){
            error = "adb cannot be started (" + m_tools.adb + "): " + process.errorString();
            return false;
        }
        process.closeWriteChannel();
        if (!process.waitForFinished(timeout_msec)){
            process.kill();
            process.waitForFinished(2000);
            error = "adb did not answer in time";
            return false;
        }
        out = process.readAllStandardOutput();
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0){
            QString why = QString::fromUtf8(process.readAllStandardError()).trimmed();
            if (why.isEmpty()){
                why = QString::fromUtf8(out).trimmed();
            }
            error = "adb: " + (why.isEmpty() ? QString("failed") : why);
            return false;
        }
        return true;
    }
    bool shell(const QStringList& args, QString& out, QString& error) const{
        QByteArray bytes;
        if (!run(QStringList{"shell"} + args, bytes, error)){
            return false;
        }
        out = QString::fromUtf8(bytes);
        return true;
    }

private:
    Tools m_tools;
};


//  ---- scrcpy's server

int free_port(){
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0)){
        return 0;
    }
    const int port = probe.serverPort();
    probe.close();
    return port;
}

QStringList server_head(const QString& version, quint32 scid){
    return QStringList{
        QString("CLASSPATH=") + SCRCPY_DEVICE_PATH, "app_process", "/", "com.genymobile.scrcpy.Server", version,
        QString("scid=%1").arg(scid, 8, 16, QChar('0')), "log_level=warn", "tunnel_forward=true", "cleanup=false",
        "send_dummy_byte=true",
    };
}

//  A server on the phone and the connection to it, in the thread that made them.
struct ScrcpyLink{
    const Adb* adb = nullptr;
    std::unique_ptr<QProcess> server;
    std::unique_ptr<QTcpSocket> socket;
    int port = 0;

    ScrcpyLink() = default;
    ScrcpyLink(const ScrcpyLink&) = delete;
    ScrcpyLink& operator=(const ScrcpyLink&) = delete;
    ~ScrcpyLink(){
        close();
    }
    bool open(const Adb& with, const Tools& tools, const QStringList& options, QString& error){
        close();
        adb = &with;
        const quint32 scid = QRandomGenerator::global()->bounded(1u, 0x7FFFFFFFu);
        port = free_port();
        QByteArray out;
        if (port == 0){
            error = "no free port on this computer";
            return false;
        }
        if (!with.run({"push", tools.server, SCRCPY_DEVICE_PATH}, out, error)){
            return false;
        }
        if (!with.run({"forward", QString("tcp:%1").arg(port), QString("localabstract:scrcpy_%1").arg(scid, 8, 16, QChar('0'))}, out, error)){
            return false;
        }
        server = std::make_unique<QProcess>();
        server->start(with.program(), with.line(QStringList{"shell"} + server_head(tools.version, scid) + options));
        if (!server->waitForStarted(10000)){
            error = "adb cannot be started: " + server->errorString();
            return false;
        }
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < SCRCPY_CONNECT_MSEC){
            if (server->state() == QProcess::NotRunning){
                const QString why = QString::fromUtf8(server->readAllStandardError()).trimmed().right(300);
                error = "scrcpy's server did not start on the phone" + (why.isEmpty() ? QString() : ": " + why);
                return false;
            }
            auto attempt = std::make_unique<QTcpSocket>();
            attempt->connectToHost(QHostAddress::LocalHost, (quint16)port);
            if (attempt->waitForConnected(2000) && (attempt->bytesAvailable() > 0 || attempt->waitForReadyRead(2000))){
                char dummy = 1;
                if (attempt->read(&dummy, 1) == 1 && dummy == 0){
                    attempt->setSocketOption(QAbstractSocket::LowDelayOption, 1);
                    socket = std::move(attempt);
                    return true;
                }
            }
            attempt->abort();
            QThread::msleep(100);
        }
        error = "scrcpy's server did not answer on the phone";
        return false;
    }
    void close(){
        if (socket){
            socket->abort();
            socket.reset();
        }
        if (server){
            server->kill();
            server->waitForFinished(2000);
            server.reset();
        }
        if (adb != nullptr && port != 0){
            QByteArray out;
            QString error;
            adb->run({"forward", "--remove", QString("tcp:%1").arg(port)}, out, error, 5000);
        }
        port = 0;
    }
};


//  ---- the messages of scrcpy's control socket (as the agent's touch_message, key_message, text_message)

void put8(QByteArray& b, int v){ b.append((char)(v & 0xff)); }
void put16(QByteArray& b, int v){ put8(b, v >> 8); put8(b, v); }
void put32(QByteArray& b, qint64 v){ put16(b, (int)((v >> 16) & 0xffff)); put16(b, (int)(v & 0xffff)); }
void put64(QByteArray& b, qint64 v){ put32(b, (v >> 32) & 0xffffffff); put32(b, v & 0xffffffff); }

enum{ DOWN = 0, UP = 1, MOVE = 2 };

QByteArray touch_message(int action, double x, double y, bool pressed){
    QByteArray b;
    put8(b, 2);                 //  INJECT_TOUCH_EVENT
    put8(b, action);
    put64(b, -2);               //  POINTER_ID_GENERIC_FINGER
    put32(b, (qint64)std::lround(x));
    put32(b, (qint64)std::lround(y));
    put16(b, 0);                //  the size of the screen it was made for: 0 x 0, the pixels of the screen
    put16(b, 0);
    put16(b, pressed ? 0xffff : 0);
    put32(b, 0);
    put32(b, 0);
    return b;
}
QByteArray key_message(int action, int keycode){
    QByteArray b;
    put8(b, 0);                 //  INJECT_KEYCODE
    put8(b, action);
    put32(b, keycode);
    put32(b, 0);
    put32(b, 0);
    return b;
}
QByteArray text_message(const QString& text){
    const QByteArray data = text.toUtf8();
    QByteArray b;
    put8(b, 1);                 //  INJECT_TEXT
    put32(b, data.size());
    return b + data;
}

using Plan = std::vector<std::pair<double, QByteArray>>;     //  (s to wait first, message)

Plan swipe_plan(int x1, int y1, int x2, int y2, int ms){
    Plan plan{{0.0, touch_message(DOWN, x1, y1, true)}};
    const int steps = std::max(1, ms / SWIPE_STEP_MS);
    for (int k = 1; k <= steps; k++){
        plan.emplace_back(ms / 1000.0 / steps, touch_message(MOVE, x1 + (x2 - x1) * (double)k / steps, y1 + (y2 - y1) * (double)k / steps, true));
    }
    plan.emplace_back(0.0, touch_message(UP, x2, y2, false));
    return plan;
}

struct Stroke{
    int x1, y1, x2, y2, ms;
};
//  Several strokes in one command. A press (a stroke that stays in its place)
//  comes a moment after the one before it: a finger that is up and down again
//  at the same time is one long press for a game. (Pokemon GO's bag, 9 to 22
//  December 2026: 40 presses on + counted for 3, and more than 30 items were
//  never discarded. `input swipe`, a program of its own for each press, left
//  a tenth of a second by itself.) Swipes go on without a pause.
Plan strokes_plan(const std::vector<Stroke>& strokes){
    Plan plan;
    for (const Stroke& stroke : strokes){
        Plan one = swipe_plan(stroke.x1, stroke.y1, stroke.x2, stroke.y2, stroke.ms);
        if (!plan.empty() && stroke.x1 == stroke.x2 && stroke.y1 == stroke.y2){
            one.front().first = PRESS_GAP_MS / 1000.0;
        }
        plan.insert(plan.end(), one.begin(), one.end());
    }
    return plan;
}

//  Sends the events of a plan, each at its own time. A finger goes down when
//  the time that it waits first is over; its moves and its going up are
//  counted from the moment that this was sent, and a move that is late is left
//  out when the next move is due as well: a touch lasts as long as it was
//  meant to. False when "send" could not send.
//  (Until 23 December 2026 every event waited by itself, 25 times 8 ms for a
//  press of 200 ms. On Windows a wait ends at a tick of the system's clock,
//  and those are 15.6 ms apart once the window of the program is minimized:
//  the press lasted 390 ms, too long for Pokemon GO to take it for a touch on
//  a gift, and the touches of two hours took up to 20 minutes more.)
bool play_plan(const Plan& plan, PreciseWait& timer, const std::function<bool(const QByteArray&)>& send){
    using Clock = PreciseWait::Clock;
    const auto duration = [](double seconds){
        return std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
    };
    const auto is_touch = [](const QByteArray& message, int action){
        return message.size() > 1 && message[0] == 2 && message[1] == action;
    };
    Mutex mutex;
    std::unique_lock<Mutex> lock(mutex);
    Clock::time_point due = Clock::now();
    for (size_t k = 0; k < plan.size(); k++){
        const QByteArray& message = plan[k].second;
        const bool move = is_touch(message, MOVE);
        const bool begins = !move && !is_touch(message, UP);
        if (begins){
            due = Clock::now();
        }
        due += duration(plan[k].first);
        if (move && k + 1 < plan.size() && is_touch(plan[k + 1].second, MOVE) && Clock::now() >= due + duration(plan[k + 1].first)){
            continue;
        }
        while (Clock::now() < due){
            timer.wait_until(lock, due);
        }
        if (!send(message)){
            return false;
        }
        if (begins){
            due = Clock::now();
        }
    }
    return true;
}


//  The touches through scrcpy's server, in a thread of its own that owns the connection.
class Control{
public:
    enum class Result{ DONE, NOT_READY, BROKE_HALFWAY };

    Control(const Adb& adb, const Tools& tools) : m_adb(adb), m_tools(tools) {
        m_thread = PoolThread([this]{ run(); });
    }
    ~Control(){
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_stop = true;
        }
        m_cv.notify_all();
        m_thread.join();
    }

    Result play(const Plan& plan){
        std::shared_ptr<Job> job = std::make_shared<Job>();
        job->plan = plan;
        std::future<Result> done = job->done.get_future();
        {
            std::lock_guard<std::mutex> lock(m_lock);
            if (!m_ready){
                const auto now = std::chrono::steady_clock::now();
                if (!m_start && now >= m_retry_after){
                    m_start = true;
                    m_cv.notify_all();
                }
                return Result::NOT_READY;
            }
            m_jobs.push_back(job);
        }
        m_cv.notify_all();
        return done.get();
    }
    QString source(){
        std::lock_guard<std::mutex> lock(m_lock);
        return m_ready ? "scrcpy" : "input";
    }
    //  Android refused a touch of `input`: scrcpy's server has the same rights and does not say so in its connection, so touches
    //  through it would only seem to arrive. It is let go of, and `input` is asked until it is tried again.
    void refused(){
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_refused = true;
            m_retry_after = std::chrono::steady_clock::now() + std::chrono::seconds(CONTROL_RETRY_SECONDS);
        }
        m_cv.notify_all();
    }

private:
    struct Job{
        Plan plan;
        std::promise<Result> done;
    };

    //  How much longer the touches took than they were meant to: a line in the
    //  log every ten minutes that there are touches.
    struct Times{
        std::chrono::steady_clock::time_point since;
        size_t touches = 0;
        double late = 0;
        double worst = 0;

        void add(const Plan& plan, std::chrono::steady_clock::time_point begin, std::chrono::steady_clock::time_point end){
            double meant = 0;
            for (const auto& step : plan){
                meant += step.first;
            }
            const double more = std::chrono::duration<double>(end - begin).count() - meant;
            if (touches == 0){
                since = begin;
            }
            touches++;
            late += more;
            worst = std::max(worst, more);
            if (end - since < std::chrono::seconds(TOUCHES_LOG_SECONDS)){
                return;
            }
            log(QString("%1 touches took %2 ms longer than asked for on average (the worst %3 ms).")
                .arg(touches).arg(late * 1000 / (double)touches, 0, 'f', 1).arg(worst * 1000, 0, 'f', 1));
            *this = Times();
        }
    };

    void run(){
        ScrcpyLink link;
        PreciseWait timer;
        Times times;
        auto used = std::chrono::steady_clock::now();
        std::unique_lock<std::mutex> lock(m_lock);
        while (!m_stop){
            m_cv.wait_for(lock, std::chrono::seconds(5), [&]{ return m_stop || m_start || m_refused || !m_jobs.empty(); });
            if (m_stop){
                break;
            }
            if (m_refused){
                m_refused = false;
                m_start = false;
                m_ready = false;
                for (const std::shared_ptr<Job>& waiting : m_jobs){
                    waiting->done.set_value(Result::NOT_READY);
                }
                m_jobs.clear();
                lock.unlock();
                link.close();
                lock.lock();
                continue;
            }
            if (m_start){
                lock.unlock();
                QString error;
                const bool ok = link.open(m_adb, m_tools, {"video=false", "audio=false", "control=true", "send_device_meta=false",
                                                          "clipboard_autosync=false", "power_on=false"}, error);
                lock.lock();
                m_start = false;
                m_ready = ok && !m_refused;
                used = std::chrono::steady_clock::now();
                if (!ok){
                    m_retry_after = std::chrono::steady_clock::now() + std::chrono::seconds(CONTROL_RETRY_SECONDS);
                    lock.unlock();
                    log("the touches go through `input`: " + error);
                    lock.lock();
                }
                continue;
            }
            if (!m_jobs.empty()){
                std::shared_ptr<Job> job = m_jobs.front();
                m_jobs.pop_front();
                lock.unlock();
                bool started = false;
                const auto begin = std::chrono::steady_clock::now();
                const bool ok = play_plan(job->plan, timer, [&](const QByteArray& message){
                    (void)link.socket->readAll();     //  (it sends nothing that is asked for; read away what comes)
                    if (link.socket->state() != QAbstractSocket::ConnectedState ||
                        link.socket->write(message) != message.size() || !link.socket->waitForBytesWritten(2000)
                    ){
                        return false;
                    }
                    started = true;
                    return true;
                });
                used = std::chrono::steady_clock::now();
                if (ok){
                    times.add(job->plan, begin, used);
                }
                lock.lock();
                if (!ok){
                    m_ready = false;
                    m_retry_after = std::chrono::steady_clock::now() + std::chrono::seconds(CONTROL_RETRY_SECONDS);
                    //  (the jobs that wait: `input` does them)
                    for (const std::shared_ptr<Job>& waiting : m_jobs){
                        waiting->done.set_value(Result::NOT_READY);
                    }
                    m_jobs.clear();
                    lock.unlock();
                    link.close();
                    lock.lock();
                }
                job->done.set_value(ok ? Result::DONE : started ? Result::BROKE_HALFWAY : Result::NOT_READY);
                continue;
            }
            if (m_ready && std::chrono::steady_clock::now() - used > std::chrono::seconds(CONTROL_IDLE_SECONDS)){
                m_ready = false;
                lock.unlock();
                link.close();
                lock.lock();
            }
        }
        for (const std::shared_ptr<Job>& waiting : m_jobs){
            waiting->done.set_value(Result::NOT_READY);
        }
        m_jobs.clear();
        lock.unlock();
        link.close();
    }

    const Adb& m_adb;
    Tools m_tools;
    std::mutex m_lock;
    std::condition_variable m_cv;
    std::deque<std::shared_ptr<Job>> m_jobs;
    bool m_stop = false;
    bool m_start = false;
    bool m_ready = false;
    bool m_refused = false;
    std::chrono::steady_clock::time_point m_retry_after{};
    PoolThread m_thread;
};


//  ---- the agent

struct HttpError{
    int status;
    QString message;
};

//  Keys by name, as the agent's KEYS.
const std::map<QString, int>& keys(){
    static const std::map<QString, int> keys{
        {"HOME", 3}, {"BACK", 4}, {"DPAD_UP", 19}, {"DPAD_DOWN", 20}, {"DPAD_LEFT", 21}, {"DPAD_RIGHT", 22}, {"DPAD_CENTER", 23},
        {"VOLUME_UP", 24}, {"VOLUME_DOWN", 25}, {"POWER", 26}, {"TAB", 61}, {"SPACE", 62}, {"ENTER", 66}, {"DEL", 67},
        {"MENU", 82}, {"ESCAPE", 111}, {"APP_SWITCH", 187}, {"WAKEUP", 224},
    };
    return keys;
}

const QRegularExpression& app_package(){
    static const QRegularExpression re("^com\\.nianticlabs\\.pokemongo[A-Za-z0-9._]{0,60}\\z");
    return re;
}
//  The other games that AIPlaysAll has programs for: Arknights and Azur Lane (the English ones, whose words the programs read),
//  Arknights: Endfield and Fate/Grand Order (each region is an app of its own). The same list is in Mobile/agent (OTHER_GAMES).
bool app_allowed(const QString& package){
    static const QRegularExpression others(
        "^com\\.(YoStarEN\\.(Arknights|AzurLane)|gryphline\\.endfield\\.gp"
        "|(aniplex\\.fategrandorder|bilibili\\.fatego|komoe\\.fgomycard|netmarble\\.fgok)[A-Za-z0-9._]{0,40})\\z"
    );
    return app_package().match(package).hasMatch() || others.match(package).hasMatch();
}
const QRegularExpression& text_allowed(){
    static const QRegularExpression re("^[A-Za-z0-9 ._@:,/+&-]*$");
    return re;
}

int whole(const QJsonObject& body, const char* name, int low, int high, std::optional<int> fallback = std::nullopt){
    const QJsonValue value = body.value(name);
    if (value.isUndefined() && fallback){
        return *fallback;
    }
    const double v = value.toDouble(-1e18);
    if (!value.isDouble() || v != std::floor(v)){
        throw HttpError{400, QString("%1 must be a whole number").arg(name)};
    }
    if (v < low || v > high){
        throw HttpError{400, QString("%1 must be from %2 to %3").arg(name).arg(low).arg(high)};
    }
    return (int)v;
}

//  The game's start (`monkey`), which does not come back while the game starts: in a thread of its own.
struct Launch{
    std::atomic<bool> running{true};
    std::atomic<bool> end{false};
    int code = 0;
    QString error;
    PoolThread thread;
};

class Agent{
public:
    explicit Agent(const Tools& tools) : m_tools(tools), m_adb(tools), m_control(m_adb, tools) {}
    ~Agent(){
        m_stop = true;
        if (m_thread.joinable()){
            m_thread.join();
        }
        end_launch();
        std::unique_lock<std::mutex> lock(m_handlers_lock);
        m_handlers_done.wait_for(lock, std::chrono::seconds(5), [&]{ return m_handlers == 0; });
    }

    int start(QString& error){
        std::promise<int> listening;
        std::future<int> port = listening.get_future();
        m_thread = PoolThread([this, &listening]{ serve(listening); });
        const int got = port.get();
        if (got <= 0){
            error = "the agent of this computer cannot listen on 127.0.0.1";
        }
        return got;
    }

private:
    class Listener : public QTcpServer{
    public:
        std::vector<qintptr> waiting;
    protected:
        virtual void incomingConnection(qintptr descriptor) override{
            waiting.push_back(descriptor);
        }
    };

    void serve(std::promise<int>& listening){
        Listener listener;
        if (!listener.listen(QHostAddress::LocalHost, 0)){
            listening.set_value(0);
            return;
        }
        listening.set_value(listener.serverPort());
        while (!m_stop){
            listener.waitForNewConnection(250);
            for (qintptr descriptor : listener.waiting){
                {
                    std::lock_guard<std::mutex> lock(m_handlers_lock);
                    m_handlers++;
                }
                PoolThread([this, descriptor]{
                    g_requests++;
                    handle(descriptor);
                    g_request_ended = QDateTime::currentMSecsSinceEpoch();
                    g_requests--;
                    std::lock_guard<std::mutex> lock(m_handlers_lock);
                    m_handlers--;
                    m_handlers_done.notify_all();
                }).detach();
            }
            listener.waiting.clear();
        }
    }

    //  ---- HTTP

    struct Request{
        QByteArray method;
        QString path;
        std::map<QString, QString> query;
        QByteArray authorization;
        QJsonObject body;
    };

    static void send(QTcpSocket& socket, int status, const QByteArray& body, const QByteArray& type = "application/json",
                     const std::vector<std::pair<QByteArray, QByteArray>>& headers = {}){
        QByteArray head = "HTTP/1.0 " + QByteArray::number(status) + " " + (status == 200 ? "OK" : "Error") + "\r\n";
        head += "Content-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nCache-Control: no-store\r\n";
        for (const auto& header : headers){
            head += header.first + ": " + header.second + "\r\n";
        }
        socket.write(head + "\r\n" + body);
        socket.waitForBytesWritten(10000);
    }
    static void send_json(QTcpSocket& socket, int status, const QJsonObject& object){
        send(socket, status, QJsonDocument(object).toJson(QJsonDocument::Compact));
    }
    static void stream_head(QTcpSocket& socket, const QByteArray& type, const std::vector<std::pair<QByteArray, QByteArray>>& headers = {}){
        QByteArray head = "HTTP/1.0 200 OK\r\nContent-Type: " + type + "\r\nCache-Control: no-store\r\n";
        for (const auto& header : headers){
            head += header.first + ": " + header.second + "\r\n";
        }
        socket.write(head + "\r\n");
        socket.waitForBytesWritten(5000);
    }

    bool read_request(QTcpSocket& socket, Request& request){
        QByteArray data;
        QElapsedTimer clock;
        clock.start();
        qsizetype split = -1;
        while ((split = data.indexOf("\r\n\r\n")) < 0){
            if (clock.elapsed() > 10000 || data.size() > 16384 || (!socket.waitForReadyRead(1000) && socket.state() != QAbstractSocket::ConnectedState)){
                return false;
            }
            data += socket.readAll();
        }
        const QList<QByteArray> lines = data.left(split).split('\n');
        const QList<QByteArray> first = lines.front().trimmed().split(' ');
        if (first.size() < 2){
            return false;
        }
        request.method = first[0];
        const QByteArray target = first[1];
        const qsizetype question = target.indexOf('?');
        request.path = QString::fromUtf8(question < 0 ? target : target.left(question));
        if (question >= 0){
            for (const QByteArray& part : target.mid(question + 1).split('&')){
                const qsizetype equal = part.indexOf('=');
                if (equal > 0){
                    request.query[QString::fromUtf8(part.left(equal))] = QString::fromUtf8(part.mid(equal + 1));
                }
            }
        }
        qint64 length = 0;
        for (qsizetype i = 1; i < lines.size(); i++){
            const QByteArray line = lines[i].trimmed();
            const qsizetype colon = line.indexOf(':');
            if (colon < 0){
                continue;
            }
            const QByteArray name = line.left(colon).trimmed().toLower();
            const QByteArray value = line.mid(colon + 1).trimmed();
            if (name == "authorization"){
                request.authorization = value;
            }else if (name == "content-length"){
                length = value.toLongLong();
            }
        }
        if (length < 0 || length > MAX_BODY){
            return false;
        }
        QByteArray body = data.mid(split + 4);
        while (body.size() < length){
            if (clock.elapsed() > 10000 || (!socket.waitForReadyRead(1000) && socket.state() != QAbstractSocket::ConnectedState)){
                return false;
            }
            body += socket.readAll();
        }
        if (length > 0){
            const QJsonDocument json = QJsonDocument::fromJson(body.left(length));
            if (!json.isObject()){
                throw HttpError{400, "the body must be a JSON object"};
            }
            request.body = json.object();
        }
        return true;
    }

    void handle(qintptr descriptor){
        QTcpSocket socket;
        if (!socket.setSocketDescriptor(descriptor)){
            return;
        }
        socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
        Request request;
        try{
            if (!read_request(socket, request)){
                socket.abort();
                return;
            }
            route(socket, request);
        }catch (const HttpError& error){
            send_json(socket, error.status, QJsonObject{{"error", error.message}});
        }
        socket.disconnectFromHost();
        if (socket.state() != QAbstractSocket::UnconnectedState){
            socket.waitForDisconnected(2000);
        }
    }

    QString token() const{
        return m_tools.token.isEmpty() ? agent_token() : m_tools.token;
    }

    QString adb_shell(const QStringList& args){
        QString out;
        QString error;
        if (!m_adb.shell(args, out, error)){
            throw HttpError{502, error};
        }
        return out;
    }

    //  A phone can be there and still take no touches of a computer: Android then says that INJECT_EVENTS is not allowed (Xiaomi,
    //  Redmi and POCO without 'USB debugging (Security settings)', OPPO and OnePlus without 'Disable permission monitoring'). A status of its own,
    //  so that nobody takes it for a phone that is gone.
    void throw_if_refused(const QString& text){
        for (const QString& line : text.split('\n')){
            if (line.contains("INJECT_EVENTS")){
                m_control.refused();
                throw HttpError{403, "the phone refuses touches from this computer (" + line.trimmed().left(200) + ")"};
            }
        }
    }
    void adb_input(const QStringList& args){
        QString out;
        QString error;
        const bool ok = m_adb.shell(args, out, error);
        throw_if_refused(ok ? out : error);
        if (!ok){
            throw HttpError{502, error};
        }
    }

    void route(QTcpSocket& socket, const Request& request){
        const QByteArray& method = request.method;
        const QString& path = request.path;
        if (method == "GET" && path == "/v1/ping"){
            send_json(socket, 200, QJsonObject{{"ok", true}, {"agent", "aiplaysall-usb"}, {"version", VERSION}, {"features", features()}});
            return;
        }
        const QByteArray expected = "Bearer " + token().toUtf8();
        if (request.authorization != expected){
            throw HttpError{401, "the token is missing or wrong"};
        }
        if (method == "GET" && path == "/v1/info"){
            send_json(socket, 200, info());
            return;
        }
        if (method == "GET" && path == "/v1/heat"){
            const QRegularExpressionMatch found = QRegularExpression("^\\s*temperature:\\s*(-?\\d+)", QRegularExpression::MultilineOption)
                .match(adb_shell({"dumpsys", "battery"}));
            send_json(socket, 200, QJsonObject{
                {"phone", found.hasMatch() ? QJsonValue(found.captured(1).toInt() / 10.0) : QJsonValue()},
            });
            return;
        }
        if (method == "GET" && path == "/v1/power"){
            const QString only = request.query.count("only") ? request.query.at("only") : QString();
            QJsonObject answer;
            if (only.isEmpty() || only == "awake"){
                answer["awake"] = adb_shell({"dumpsys", "power"}).contains("mWakefulness=Awake");
            }
            if (only.isEmpty() || only == "locked"){
                const QString window = without_last_anr(adb_shell({"dumpsys", "window"}));
                bool locked = false;
                for (const char* word : {"mKeyguardShowing=true", "isKeyguardShowing=true", "mShowingLockscreen=true", "KeyguardShowing=true", "isStatusBarKeyguard=true"}){
                    locked = locked || window.contains(word);
                }
                answer["locked"] = locked;
            }
            if (only == "front"){
                //  The windows that have the focus and the apps in front (one of each per display; "null" is left out).
                const QString window = without_last_anr(adb_shell({"dumpsys", "window"}));
                const auto all = [&](const QRegularExpression& re){
                    QStringList found;
                    QRegularExpressionMatchIterator it = re.globalMatch(window);
                    while (it.hasNext()){
                        found.append(it.next().captured(1).trimmed());
                    }
                    found.removeDuplicates();
                    return QJsonArray::fromStringList(found);
                };
                static const QRegularExpression focus_re("mCurrentFocus=Window\\{\\S+ (?:u\\d+ )?([^}\\r\\n]+)\\}");
                static const QRegularExpression app_re("mFocusedApp=[^\\r\\n]*?ActivityRecord\\{\\S+ (?:u\\d+ )?([^} \\r\\n]+)");
                answer["focus"] = all(focus_re);
                answer["app"] = all(app_re);
            }
            send_json(socket, 200, answer);
            return;
        }
        if (method == "GET" && path == "/v1/display"){
            send_json(socket, 200, display_state(request.query.count("only") ? request.query.at("only") : QString()));
            return;
        }
        if (method == "POST" && path == "/v1/display"){
            display_change(request.body);
            send_json(socket, 200, QJsonObject{{"ok", true}});
            return;
        }
        if (method == "POST" && path == "/v1/unlock"){
            adb_shell({"wm", "dismiss-keyguard"});
            send_json(socket, 200, QJsonObject{{"ok", true}});
            return;
        }
        if (method == "GET" && path == "/v1/screen"){
            screen(socket, request.query.count("format") && request.query.at("format") == "jpeg");
            return;
        }
        if (method == "GET" && path == "/v1/video.h264"){
            video_h264(socket, request);
            return;
        }
        if (method == "GET" && path == "/v1/video"){
            video_jpeg(socket, request);
            return;
        }
        if (method == "GET" && path == "/v1/audio"){
            audio(socket);
            return;
        }
        if (method == "POST" && path == "/v1/tap"){
            tap(request.body);
        }else if (method == "POST" && path == "/v1/swipe"){
            const int x1 = whole(request.body, "x1", 0, MAX_COORDINATE), y1 = whole(request.body, "y1", 0, MAX_COORDINATE);
            const int x2 = whole(request.body, "x2", 0, MAX_COORDINATE), y2 = whole(request.body, "y2", 0, MAX_COORDINATE);
            const int ms = whole(request.body, "ms", 1, MAX_MS, 300);
            touch_or_input(swipe_plan(x1, y1, x2, y2, ms), {"input", "swipe", QString::number(x1), QString::number(y1),
                                                            QString::number(x2), QString::number(y2), QString::number(ms)});
        }else if (method == "POST" && path == "/v1/swipes"){
            swipes(request.body);
        }else if (method == "POST" && path == "/v1/key"){
            key(request.body);
        }else if (method == "POST" && path == "/v1/text"){
            text(request.body);
        }else if (method == "POST" && path == "/v1/wake"){
            adb_input({"input", "keyevent", "224"});
        }else if (method == "POST" && path == "/v1/touch"){
            send_json(socket, 200, QJsonObject{{"ok", true}, {"out", touch(request.body)}});
            return;
        }else if (method == "POST" && path == "/v1/app"){
            QJsonObject answer = app(request.body);
            answer["ok"] = true;
            send_json(socket, 200, answer);
            return;
        }else if (path == "/v1/finger"){
            throw HttpError{501, "the real finger is not made on this computer"};
        }else{
            throw HttpError{method == "GET" || method == "POST" ? 404 : 405, "no such endpoint"};
        }
        send_json(socket, 200, QJsonObject{{"ok", true}});
    }

    //  What it can do, said in /v1/ping and /v1/info as Mobile/agent says it: Auto play reads it from /v1/info,
    //  and without it there the program stopped at once with "the agent is too old (0.1.0)" (build 0.3.8.1).
    static QJsonArray features(){
        QJsonArray list;
        for (const char* feature : {"tap_kind", "app", "touch", "app_list", "heat", "power", "display",
                                     "audio", "screen_jpeg", "video_h264", "scrcpy_touch", "usb", "app_games"}){
            list.append(feature);
        }
        return list;
    }

    //  ---- the phone

    QJsonObject info(){
        const QString model = adb_shell({"getprop", "ro.product.model"}).trimmed();
        const QString android = adb_shell({"getprop", "ro.build.version.release"}).trimmed();
        const QString size = adb_shell({"wm", "size"});
        int width = 0, height = 0;
        QRegularExpressionMatchIterator it = QRegularExpression("(Physical|Override) size:\\s*(\\d+)x(\\d+)").globalMatch(size);
        while (it.hasNext()){
            const QRegularExpressionMatch m = it.next();
            width = m.captured(2).toInt();
            height = m.captured(3).toInt();
            if (m.captured(1) == "Override"){
                break;
            }
        }
        return QJsonObject{
            {"model", model}, {"android", android}, {"width", width}, {"height", height}, {"display", QJsonValue()},
            {"video_source", "scrcpy"}, {"audio", true}, {"finger", false}, {"video_h264", true},
            {"touch_source", m_control.source()}, {"usb", true},
            {"agent", "aiplaysall-usb"}, {"version", VERSION}, {"features", features()},
        };
    }

    QString record_file() const{
        const QString folder = m_tools.folder.isEmpty() ? folder_of_tools() : m_tools.folder;
        QDir().mkpath(folder);
        return folder + "/display_record.json";
    }
    QJsonObject display_state(const QString& only){
        QJsonObject answer;
        if (only.isEmpty() || only == "wm"){
            answer["wm"] = adb_shell({"wm", "size"}).replace("\r\n", "\n");
        }
        if (only.isEmpty() || only == "files"){
            QFile file(record_file());
            answer["record"] = file.open(QIODevice::ReadOnly) ? QJsonValue(QString::fromUtf8(file.read(65536))) : QJsonValue();
            answer["allow"] = false;
            answer["no_adapt"] = false;
            answer["paths"] = QJsonObject{{"record", record_file()}};
        }
        return answer;
    }
    void display_change(const QJsonObject& body){
        static const QRegularExpression size_re("^[1-9][0-9]{2,4}x[1-9][0-9]{2,4}$");
        const QString action = body.value("action").toString();
        if (action == "record"){
            const QString set = body.value("set").toString();
            if (!size_re.match(set).hasMatch()){
                throw HttpError{400, "set must be a size like 1080x1348"};
            }
            QFile file(record_file());
            if (!file.open(QIODevice::WriteOnly)){
                throw HttpError{500, "the record cannot be written"};
            }
            file.write(QJsonDocument(QJsonObject{{"set", set}, {"time", body.value("time")}, {"model", body.value("model")},
                                                 {"was", body.value("was")}}).toJson(QJsonDocument::Compact));
        }else if (action == "forget"){
            QFile::remove(record_file());
        }else if (action == "size"){
            const QString size = body.value("size").toString();
            if (!size_re.match(size).hasMatch()){
                throw HttpError{400, "size must be like 1080x1348"};
            }
            QFile file(record_file());
            const QJsonObject record = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
            if (record.value("set").toString() != size){
                throw HttpError{409, "write down what is going to be changed first (action record with set " + size + ")"};
            }
            adb_shell({"wm", "size", size});
        }else if (action == "reset"){
            adb_shell({"wm", "size", "reset"});
        }else{
            throw HttpError{400, "action must be record, size, reset or forget"};
        }
    }

    void screen(QTcpSocket& socket, bool jpeg){
        QByteArray raw;
        QString error;
        if (jpeg && m_adb.run({"exec-out", "screencap"}, raw, error)){
            //  width, height, format (and since Android 12 the colour space): 12 or 16 bytes, then the pixels.
            for (qsizetype start = 0; start < std::min<qsizetype>(raw.size(), 64); start++){
                if (raw.size() < start + 12){
                    break;
                }
                quint32 v[3];
                std::memcpy(v, raw.constData() + start, 12);
                const int width = (int)v[0], height = (int)v[1], format = (int)v[2];
                const QImage::Format formats[6] = {QImage::Format_Invalid, QImage::Format_RGBA8888, QImage::Format_RGBX8888,
                                                    QImage::Format_Invalid, QImage::Format_Invalid, QImage::Format_ARGB32};
                if (format < 1 || format > 5 || formats[format] == QImage::Format_Invalid || width <= 0 || height <= 0 || width > 10000 || height > 10000){
                    continue;
                }
                for (int header : {16, 12}){
                    if (raw.size() - start - header == (qint64)width * height * 4){
                        const QImage image((const uchar*)raw.constData() + start + header, width, height, width * 4, formats[format]);
                        const QByteArray out = jpeg_of(image.convertToFormat(QImage::Format_RGB32), 95);
                        send(socket, 200, out, "image/jpeg", {{"X-Screen-Width", QByteArray::number(width)}, {"X-Screen-Height", QByteArray::number(height)}});
                        return;
                    }
                }
            }
        }
        if (!m_adb.run({"exec-out", "screencap", "-p"}, raw, error)){
            throw HttpError{502, error};
        }
        const qsizetype start = raw.indexOf("\x89PNG");
        if (start < 0){
            throw HttpError{502, "the phone gave no picture (is the screen on and unlocked?)"};
        }
        const QByteArray png = raw.mid(start);
        int width = 0, height = 0;
        if (png.size() >= 24){
            width = (int)((uchar)png[16] << 24 | (uchar)png[17] << 16 | (uchar)png[18] << 8 | (uchar)png[19]);
            height = (int)((uchar)png[20] << 24 | (uchar)png[21] << 16 | (uchar)png[22] << 8 | (uchar)png[23]);
        }
        send(socket, 200, png, "image/png", {{"X-Screen-Width", QByteArray::number(width)}, {"X-Screen-Height", QByteArray::number(height)}});
    }

    static int query_number(const Request& request, const char* name, int low, int high, int fallback){
        if (!request.query.count(name)){
            return fallback;
        }
        bool ok = false;
        const int value = request.query.at(name).toInt(&ok);
        if (!ok){
            throw HttpError{400, QString("%1 must be a whole number").arg(name)};
        }
        if (value < low || value > high){
            throw HttpError{400, QString("%1 must be from %2 to %3").arg(name).arg(low).arg(high)};
        }
        return value;
    }

    //  The bits a second for a video of this size (its longest side). Unpacking takes time for every bit, and 8 Mbit/s for the
    //  704 x 880 of the GO bot is far more than its picture needs: it is asked for 4.6. A phone that is long and narrow, or a
    //  picture for the stream, stays at 8.
    static int video_bit_rate(int size){
        return std::clamp(size * size * 6, 3000000, 8000000);
    }
    QStringList video_options(int fps, int size) const{
        //  (The phone's video chip has real-time priority and gives each picture as soon as it has it: scrcpy asks that itself
        //  since 4.0, SurfaceEncoder.createFormat().)
        return {"audio=false", "control=false", "send_device_meta=false", "send_stream_meta=true", "send_frame_meta=true",
                "video_codec=h264", QString("video_bit_rate=%1").arg(video_bit_rate(size)), QString("max_size=%1").arg(size), QString("max_fps=%1").arg(fps)};
    }

    //  Waits for the first bytes of the server's stream; false: none came (the error is sent).
    static bool first_bytes(QTcpSocket& socket, ScrcpyLink& link, QByteArray& first){
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 12000){
            if (link.socket->bytesAvailable() > 0 || link.socket->waitForReadyRead(200)){
                first = link.socket->readAll();
                if (!first.isEmpty()){
                    return true;
                }
            }
            if (link.socket->state() != QAbstractSocket::ConnectedState){
                break;
            }
        }
        send_json(socket, 502, QJsonObject{{"error", "the phone gave nothing (is the screen on?)"}});
        return false;
    }

    //  The bytes of the server to the viewer, until either goes away.
    void pass_on(QTcpSocket& socket, ScrcpyLink& link, QByteArray data){
        while (!m_stop){
            if (!data.isEmpty()){
                if (socket.write(data) != data.size() || !socket.waitForBytesWritten(10000)){
                    return;
                }
            }
            if (socket.state() != QAbstractSocket::ConnectedState){
                return;
            }
            if (!(link.socket->bytesAvailable() > 0 || link.socket->waitForReadyRead(200))){
                if (link.socket->state() != QAbstractSocket::ConnectedState){
                    return;
                }
                //  (a viewer that closed is seen here)
                (void)socket.waitForReadyRead(0);
                data.clear();
                continue;
            }
            data = link.socket->readAll();
        }
    }

    void video_h264(QTcpSocket& socket, const Request& request){
        const int fps = query_number(request, "fps", 1, 60, 60);
        const int size = query_number(request, "size", 200, 2400, 1360);
        ScrcpyLink link;
        QString error;
        if (!link.open(m_adb, m_tools, video_options(fps, size), error)){
            throw HttpError{502, error};
        }
        QByteArray first;
        if (!first_bytes(socket, link, first)){
            return;
        }
        stream_head(socket, "application/octet-stream", {{"X-Video-Format", "scrcpy;codec=h264;meta=codec,session,frame"}});
        pass_on(socket, link, first);
    }

    //  JPEG pictures (multipart) as the agent's /v1/video, made here from the H.264 of the server (for OBS, and a MobileVideo without H.264).
    void video_jpeg(QTcpSocket& socket, const Request& request){
        const int fps = query_number(request, "fps", 1, 30, 10);
        const int width = query_number(request, "width", 100, 2000, 540);
        ScrcpyH264Decoder decoder;
        QString error;
        if (!decoder.open(error)){
            throw HttpError{502, "the JPEG picture is made from the H.264 of the phone: " + error};
        }
        ScrcpyLink link;
        if (!link.open(m_adb, m_tools, video_options(std::max(fps, 10), (int)std::ceil(width * 2.5 / 8.0) * 8), error)){
            throw HttpError{502, error};
        }
        QByteArray data;
        if (!first_bytes(socket, link, data)){
            return;
        }
        stream_head(socket, "multipart/x-mixed-replace; boundary=frame");
        QElapsedTimer since;
        since.start();
        qint64 sent_at = -100000;
        std::shared_ptr<const PhoneFrame> newest;
        bool fresh = false;
        while (!m_stop){
            if (!data.isEmpty() && !decoder.feed(data.constData(), data.size(), [&](const std::shared_ptr<const PhoneFrame>& picture, double){
                newest = picture;
                fresh = true;
            }, error)){
                return;
            }
            data.clear();
            const qint64 now = since.elapsed();
            if (newest && ((fresh && now - sent_at >= 1000 / fps) || now - sent_at >= 1000)){
                const QByteArray jpeg = jpeg_of(newest->picture(width), 80);
                if (jpeg.isEmpty()){
                    return;
                }
                const QByteArray part = "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: " + QByteArray::number(jpeg.size()) + "\r\n\r\n" + jpeg + "\r\n";
                if (socket.write(part) != part.size() || !socket.waitForBytesWritten(10000)){
                    return;
                }
                sent_at = now;
                fresh = false;
            }
            //  (a viewer that closed is seen here)
            (void)socket.waitForReadyRead(0);
            if (socket.state() != QAbstractSocket::ConnectedState){
                return;
            }
            if (link.socket->bytesAvailable() > 0 || link.socket->waitForReadyRead(50)){
                data = link.socket->readAll();
            }else if (link.socket->state() != QAbstractSocket::ConnectedState){
                return;
            }
        }
    }

    void audio(QTcpSocket& socket){
        ScrcpyLink link;
        QString error;
        if (!link.open(m_adb, m_tools, {"video=false", "audio=true", "control=false", "raw_stream=true", "audio_codec=raw"}, error)){
            throw HttpError{502, error};
        }
        QByteArray first;
        if (!first_bytes(socket, link, first)){
            return;
        }
        stream_head(socket, "application/octet-stream", {{"X-Audio-Format", "s16le;rate=48000;channels=2"}});
        pass_on(socket, link, first);
    }

    void touch_or_input(const Plan& plan, const QStringList& input){
        switch (m_control.play(plan)){
        case Control::Result::DONE:
            return;
        case Control::Result::BROKE_HALFWAY:
            throw HttpError{502, "the touch broke off halfway (scrcpy's server ended)"};
        case Control::Result::NOT_READY:
            break;
        }
        adb_input(input);
    }

    void tap(const QJsonObject& body){
        const int x = whole(body, "x", 0, MAX_COORDINATE);
        const int y = whole(body, "y", 0, MAX_COORDINATE);
        const int ms = whole(body, "ms", 1, MAX_MS, 120);
        const QString kind = body.contains("kind") ? body.value("kind").toString() : QString("press");
        const QString sx = QString::number(x), sy = QString::number(y);
        if (kind == "tap"){
            touch_or_input({{0.0, touch_message(DOWN, x, y, true)}, {0.0, touch_message(UP, x, y, false)}}, {"input", "tap", sx, sy});
        }else if (kind == "motion"){
            touch_or_input({{0.0, touch_message(DOWN, x, y, true)}, {ms / 1000.0, touch_message(UP, x, y, false)}},
                           {QString("input motionevent DOWN %1 %2; sleep %3; input motionevent UP %1 %2").arg(sx, sy).arg(ms / 1000.0, 0, 'f', 2)});
        }else if (kind == "press"){
            touch_or_input(swipe_plan(x, y, x, y, ms), {"input", "swipe", sx, sy, sx, sy, QString::number(ms)});
        }else{
            throw HttpError{400, "kind is \"press\", \"tap\" or \"motion\""};
        }
    }

    void swipes(const QJsonObject& body){
        const QJsonArray strokes = body.value("strokes").toArray();
        if (strokes.isEmpty() || strokes.size() > 50){
            throw HttpError{400, "strokes must be a list of 1 to 50 swipes"};
        }
        std::vector<Stroke> list;
        QStringList parts;
        for (const QJsonValue& value : strokes){
            const QJsonArray stroke = value.toArray();
            if (stroke.size() != 5){
                throw HttpError{400, "a stroke is [x1, y1, x2, y2, ms]"};
            }
            const QJsonObject named{{"x1", stroke[0]}, {"y1", stroke[1]}, {"x2", stroke[2]}, {"y2", stroke[3]}, {"ms", stroke[4]}};
            const int x1 = whole(named, "x1", 0, MAX_COORDINATE), y1 = whole(named, "y1", 0, MAX_COORDINATE);
            const int x2 = whole(named, "x2", 0, MAX_COORDINATE), y2 = whole(named, "y2", 0, MAX_COORDINATE);
            const int ms = whole(named, "ms", 1, MAX_MS);
            list.push_back(Stroke{x1, y1, x2, y2, ms});
            parts << QString("input swipe %1 %2 %3 %4 %5").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        }
        touch_or_input(strokes_plan(list), {parts.join("; ")});
    }

    void key(const QJsonObject& body){
        int code = 0;
        if (body.contains("keycode")){
            code = whole(body, "keycode", 0, 300);
        }else{
            const QString name = body.value("key").toString().toUpper();
            const auto it = keys().find(name);
            if (it == keys().end()){
                throw HttpError{400, "key must be one of the agent's keys (BACK, HOME, ENTER, ...)"};
            }
            code = it->second;
        }
        if (code == 0){
            //  A key that means nothing: the question whether the phone takes touches at all. Only `input` answers that.
            adb_input({"input", "keyevent", "0"});
            return;
        }
        touch_or_input({{0.0, key_message(DOWN, code)}, {0.0, key_message(UP, code)}}, {"input", "keyevent", QString::number(code)});
    }

    void text(const QJsonObject& body){
        const QString typed = body.value("text").toString();
        if (!body.value("text").isString() || typed.size() > 200 || !text_allowed().match(typed).hasMatch()){
            throw HttpError{400, "text: up to 200 letters, digits, spaces and . , _ @ : / + - &"};
        }
        if (typed.isEmpty()){
            return;
        }
        touch_or_input({{0.0, text_message(typed)}}, {"input", "text", "'" + QString(typed).replace(" ", "%s") + "'"});
    }

    QString touch(const QJsonObject& body){
        const QJsonArray events = body.value("events").toArray();
        if (events.isEmpty() || events.size() > 64){
            throw HttpError{400, "events must be a list of 1 to 64 touch events"};
        }
        QStringList parts;
        for (const QJsonValue& value : events){
            const QJsonArray event = value.toArray();
            const QString action = event.size() == 3 ? event[0].toString() : QString();
            if (action != "DOWN" && action != "MOVE" && action != "UP"){
                throw HttpError{400, "a touch event is [action, x, y] with action DOWN, MOVE or UP"};
            }
            const QJsonObject named{{"x", event[1]}, {"y", event[2]}};
            parts << QString("input motionevent %1 %2 %3").arg(action).arg(whole(named, "x", 0, MAX_COORDINATE)).arg(whole(named, "y", 0, MAX_COORDINATE));
        }
        QByteArray out;
        QString error;
        const bool ok = m_adb.run({"shell", "{ " + parts.join("; ") + "; } 2>&1"}, out, error);
        const QString said = ok ? QString::fromUtf8(out) : error;
        throw_if_refused(said);
        return said;
    }

    void end_launch(){
        std::shared_ptr<Launch> launch;
        {
            std::lock_guard<std::mutex> lock(m_launch_lock);
            launch = std::move(m_launch);
        }
        if (launch){
            launch->end = true;
            if (launch->thread.joinable()){
                launch->thread.join();
            }
        }
    }

    QJsonObject app(const QJsonObject& body){
        const QString action = body.value("action").toString();
        const QString package = body.value("package").toString();
        //  "list": the Pokemon GO apps. "games": every app that may be closed and started.
        const bool games = action == "games";
        if (games || action == "list"){
            const QString out = adb_shell(games ? QStringList{"pm", "list", "packages"} : QStringList{"pm", "list", "packages", "pokemongo"});
            QJsonArray found;
            QStringList names;
            for (const QString& line : out.split('\n')){
                const QString name = line.trimmed().startsWith("package:") ? line.trimmed().mid(8) : QString();
                if (!name.isEmpty() && (games ? app_allowed(name) : app_package().match(name).hasMatch()) && !names.contains(name)){
                    names << name;
                }
            }
            std::sort(names.begin(), names.end(), [](const QString& a, const QString& b){
                const bool main_a = a == "com.nianticlabs.pokemongo", main_b = b == "com.nianticlabs.pokemongo";
                return main_a != main_b ? main_a : a < b;
            });
            for (const QString& name : names){
                found.append(name);
            }
            return QJsonObject{{"packages", found}};
        }
        if (action != "stop" && action != "start" && action != "state" && action != "end"){
            throw HttpError{400, "action is \"stop\", \"start\", \"state\", \"end\", \"list\" or \"games\""};
        }
        if (!app_allowed(package)){
            throw HttpError{400, "package is the name of a Pokemon GO app (com.nianticlabs.pokemongo...) or of another game that has a program"};
        }
        if (action == "stop"){
            adb_shell({"am", "force-stop", package});
            return QJsonObject();
        }
        if (action == "start"){
            end_launch();
            std::shared_ptr<Launch> launch = std::make_shared<Launch>();
            const QString program = m_adb.program();
            const QStringList args = m_adb.line({"shell", "monkey", "-p", package, "-c", "android.intent.category.LAUNCHER", "1"});
            Launch* raw = launch.get();
            launch->thread = PoolThread([raw, program, args]{
                QProcess process;
                process.start(program, args);
                if (!process.waitForStarted(10000)){
                    raw->code = -1;
                    raw->error = process.errorString();
                    raw->running = false;
                    return;
                }
                QElapsedTimer clock;
                clock.start();
                while (!process.waitForFinished(200)){
                    if (raw->end || clock.elapsed() > 60000){
                        process.kill();
                        process.waitForFinished(2000);
                        break;
                    }
                }
                raw->code = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
                raw->error = QString::fromUtf8(process.readAllStandardError()).trimmed();
                raw->running = false;
            });
            std::lock_guard<std::mutex> lock(m_launch_lock);
            m_launch = launch;
            return QJsonObject();
        }
        if (action == "end"){
            end_launch();
            return QJsonObject();
        }
        std::lock_guard<std::mutex> lock(m_launch_lock);
        if (!m_launch){
            throw HttpError{409, "the game was not started"};
        }
        QJsonObject answer{{"running", m_launch->running.load()}};
        if (!m_launch->running){
            answer["code"] = m_launch->code;
            answer["error"] = m_launch->error;
        }
        return answer;
    }

    Tools m_tools;
    Adb m_adb;
    Control m_control;
    std::atomic<bool> m_stop{false};
    PoolThread m_thread;
    std::mutex m_handlers_lock;
    std::condition_variable m_handlers_done;
    int m_handlers = 0;
    std::mutex m_launch_lock;
    std::shared_ptr<Launch> m_launch;
};


std::mutex g_lock;
std::unique_ptr<Agent> g_agent;
std::atomic<int> g_port(0);
Tools g_ready;                      //  the tools of the agent that runs

//  The agent stops while Qt is still there (its threads use sockets and QImage).
void stop_agent(){
    std::lock_guard<std::mutex> lock(g_lock);
    g_agent.reset();
    g_port = 0;
}

//  A start that failed is not made again by itself for this long (the video asks every few seconds).
constexpr qint64 RETRY_AFTER_MSEC = 2 * 60 * 1000;

//  Asks adb which phones it sees: this starts adb's server, and a phone that has not allowed this computer
//  yet then asks "Allow USB debugging?" at once (not only when the test or the program first asks for it).
void look_for_phone(){
    Tools tools;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (!g_agent){
            return;
        }
        tools = g_ready;
    }
    set_status("asking adb for the phone");
    const Adb adb(tools);
    QByteArray out;
    QString error;
    if (!adb.run(QStringList{"devices"}, out, error, 20000)){
        log("adb devices: " + error);
        set_status(QString());
        return;
    }
    QStringList phones;
    bool unauthorized = false;
    for (const QString& line : QString::fromUtf8(out).split('\n')){
        const QStringList parts = line.trimmed().split('\t');
        if (parts.size() == 2){
            phones << parts[0].left(4) + "... " + parts[1];
            if (parts[1] == "unauthorized"){
                unauthorized = true;
            }
        }
    }
    log("adb sees " + (phones.isEmpty() ? QString("no phone yet") : phones.join(", ")) + ".");
    set_status(unauthorized ? QString("the phone asks to allow USB debugging: allow it on the phone") : QString());
}

}


int start(const Tools& tools, QString& error){
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_agent && g_port > 0){
        return g_port;
    }
    Tools ready = tools;
    if (ready.adb.isEmpty() || ready.server.isEmpty()){
        g_preparing = true;
        set_status("getting adb ready");
    }
    struct Done{
        ~Done(){
            if (g_preparing.exchange(false)){
                set_status(QString());
            }
        }
    } done;
    if (ready.adb.isEmpty()){
        ready.adb = find_adb(error);
        if (ready.adb.isEmpty()){
            return 0;
        }
    }
    if (ready.server.isEmpty()){
        set_status("getting scrcpy's server ready");
        ready.server = find_server(ready.adb, error);
        ready.version = SCRCPY_VERSION;
        if (ready.server.isEmpty()){
            return 0;
        }
    }
    if (ready.version.isEmpty()){
        ready.version = SCRCPY_VERSION;
    }
    static std::once_flag stop_at_exit;
    std::call_once(stop_at_exit, []{ qAddPostRoutine(stop_agent); });
    g_agent = std::make_unique<Agent>(ready);
    const int port = g_agent->start(error);
    if (port <= 0){
        g_agent.reset();
        return 0;
    }
    g_ready = ready;
    g_port = port;
    log(QString("the agent of this computer listens on 127.0.0.1:%1 (adb %2, scrcpy's server %3).").arg(port).arg(ready.adb, ready.version));
    return port;
}

QString agent_token(){
    const QString kept = mobile_token().trimmed();
    if (!kept.isEmpty()){
        return kept;
    }
    //  Never an empty token: any page in a browser on this computer can reach 127.0.0.1.
    static const QString made = []{
        QByteArray bytes;
        for (int c = 0; c < 4; c++){
            bytes += QByteArray::number(QRandomGenerator::system()->generate64(), 16);
        }
        return QString::fromLatin1(bytes);
    }();
    return made;
}

int local_port(QString* error, bool now){
    const int running = g_port.load();
    if (running > 0){
        return running;
    }
    auto give = [error](const QString& why){
        if (error != nullptr){
            *error = why;
        }
        return 0;
    };
    if (keep_off_devices()){
        log_kept_off("the phone on the USB cable");
        return give("a test does not use the phone");
    }
    const qint64 asked = QDateTime::currentMSecsSinceEpoch();
    const bool busy = g_preparing.load();
    if (!now){
        //  Not again while it gets ready, nor right after it failed: the video and the bot ask every few seconds.
        if (busy){
            const QString doing = status();
            return give("AIPlaysAll is still getting the connection to the phone ready" + (doing.isEmpty() ? QString() : " (" + doing + ")"));
        }
        std::lock_guard<std::mutex> lock(g_status_lock);
        if (g_failed_msec > 0 && asked - g_failed_msec < RETRY_AFTER_MSEC){
            return give(g_last_error);
        }
    }else if (busy){
        //  Someone else is getting it ready: wait for that, and do not do it all again when it just failed.
        {
            std::lock_guard<std::mutex> wait(g_lock);
        }
        if (g_port.load() > 0){
            return g_port.load();
        }
        std::lock_guard<std::mutex> lock(g_status_lock);
        if (g_failed_msec >= asked){
            return give(g_last_error);
        }
    }
    QString why;
    const int port = start(Tools(), why);
    if (port > 0){
        std::lock_guard<std::mutex> lock(g_status_lock);
        g_failed_msec = 0;
        g_last_error.clear();
        return port;
    }
    if (why.isEmpty()){
        why = "unknown";
    }
    {
        std::lock_guard<std::mutex> lock(g_status_lock);
        g_failed_msec = QDateTime::currentMSecsSinceEpoch();
        g_last_error = why;
    }
    static std::atomic<int> told(0);
    if (told++ < 5){
        log("the agent of this computer did not start: " + why + ". It is not tried again by itself for "
            + QString::number(RETRY_AFTER_MSEC / 60000) + " minutes; Test the connection in the setup tries at once.");
    }
    return give(why);
}

QString status(){
    std::lock_guard<std::mutex> lock(g_status_lock);
    return g_status;
}

bool in_use(){
    return g_requests > 0 || QDateTime::currentMSecsSinceEpoch() - g_request_ended < IN_USE_MSEC;
}

void prepare(){
    if (g_port.load() > 0 || g_preparing.load()){
        return;
    }
    PoolThread([]{
        if (local_port(nullptr, true) > 0){
            look_for_phone();
        }
    }).detach();
}

bool download_file(const QString& url, const QString& what, QByteArray& data, QString& error){
    return download(url, what, data, error, false);
}

QString check_strokes(){
    //  How long the finger is off the screen between two strokes, in ms.
    const auto gaps = [](const Plan& plan){
        std::vector<int> out;
        double clock = 0;
        double up = -1;
        for (const auto& step : plan){
            clock += step.first;
            const int action = (int)step.second[1];
            if (action == DOWN && up >= 0){
                out.push_back((int)std::lround((clock - up) * 1000));
            }else if (action == UP){
                up = clock;
            }
        }
        return out;
    };
    const Stroke press{500, 900, 500, 900, 70};
    const std::vector<int> presses = gaps(strokes_plan(std::vector<Stroke>(40, press)));
    if (presses != std::vector<int>(39, PRESS_GAP_MS)){
        return "40 presses in a row are not 40 presses with a pause between them";
    }
    if (gaps(strokes_plan({Stroke{1, 2, 3, 4, 100}, Stroke{5, 6, 7, 8, 100}, press})) != std::vector<int>{0, PRESS_GAP_MS}){
        return "two swipes and a press are not sent as they should be";
    }
    if (strokes_plan({press}).front().first != 0){
        return "a press on its own waits";
    }
    return QString();
}

QString check_touch_time(){
    using Clock = PreciseWait::Clock;
    PreciseWait timer;
    int sent = 0;
    QByteArray last_move;
    //  Something else holds the program up for 150 ms, this long after the
    //  finger went down. (Not at the n-th message: a computer whose waits are
    //  long leaves out more of them, and is at that one near the end.)
    std::optional<std::chrono::milliseconds> stall_after;
    //  How long the finger is on the screen, in ms.
    const auto play = [&](const Plan& plan){
        Clock::time_point down;
        Clock::time_point up;
        sent = 0;
        bool stalled = false;
        play_plan(plan, timer, [&](const QByteArray& message){
            if (stall_after && !stalled && sent > 0 && Clock::now() - down >= *stall_after){
                stalled = true;
                std::this_thread::sleep_for(std::chrono::milliseconds(150));
            }
            sent++;
            switch ((int)message[1]){
            case DOWN: down = Clock::now(); break;
            case MOVE: last_move = message; break;
            default: up = Clock::now();
            }
            return true;
        });
        return std::chrono::duration<double, std::milli>(up - down).count();
    };
    //  The best of some tries, and with some room: this computer can be busy, and
    //  a wait on GitHub's Macs ends up to 35 ms late.
    constexpr double ROOM = 60;
    const auto shortest = [&](const Plan& plan, double meant){
        double took = play(plan);
        for (int k = 0; k < 9 && took > meant + 20; k++){
            took = std::min(took, play(plan));
        }
        return took;
    };
    const double press = shortest(swipe_plan(340, 900, 340, 900, 200), 200);
    if (press < 180 || press > 200 + ROOM){
        return QString("a press of 200 ms lasted %1 ms").arg(press, 0, 'f', 1);
    }
    stall_after = std::chrono::milliseconds(100);
    const double swipe = shortest(swipe_plan(884, 1800, 884, 900, 400), 400);
    if (swipe < 380 || swipe > 400 + ROOM || sent > 45){
        return QString("a swipe of 400 ms with a pause in it lasted %1 ms (%2 events)").arg(swipe, 0, 'f', 1).arg(sent);
    }
    if (last_move != touch_message(MOVE, 884, 900, true)){
        return "a swipe with a pause in it did not end at its place";
    }
    return QString();
}

QString download_url(){
#if defined(_WIN32)
    return scrcpy_win64_url();
#else
    return google_url();
#endif
}

bool choose_adb(const QString& path, QString& error){
    QString adb = path.trimmed();
    if (adb.endsWith(".zip", Qt::CaseInsensitive)){
        QFile file(adb);
        if (!file.open(QIODevice::ReadOnly)){
            error = "cannot read " + adb;
            return false;
        }
        adb = adb_from_zip(file.readAll(), error);
        if (adb.isEmpty()){
            return false;
        }
    }
    if (!is_adb(adb) || QFileInfo(adb).fileName().compare(adb_name(), Qt::CaseInsensitive) != 0){
        error = "this is not " + adb_name() + " (nor a zip with it)";
        return false;
    }
    QProcess process;
    process.start(adb, QStringList{"version"});
    if (!process.waitForStarted(10000) || !process.waitForFinished(15000)){
        process.kill();
        error = adb + " does not run";
        return false;
    }
    if (!QString::fromUtf8(process.readAllStandardOutput()).contains("Android Debug Bridge")){
        error = adb + " is not Android's adb";
        return false;
    }
    QDir().mkpath(folder_of_tools());
    QFile kept(chosen_file());
    if (!kept.open(QIODevice::WriteOnly) || kept.write(QDir::toNativeSeparators(adb).toUtf8()) <= 0){
        error = "cannot write " + chosen_file();
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(g_status_lock);
        g_failed_msec = 0;
        g_last_error.clear();
    }
    log("adb chosen in the setup: " + adb + ".");
    return true;
}


}
}
}
