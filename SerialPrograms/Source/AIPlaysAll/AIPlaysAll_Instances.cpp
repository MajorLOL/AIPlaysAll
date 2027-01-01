/*  AIPlaysAll Installations
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <utility>
#include <QApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QPainter>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QSysInfo>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/VideoPipeline/Backends/CameraImplementations.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "Controllers/SerialPort/SerialPortPollerQt.h"
#include "Integrations/DiscordWebhook.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_Host.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_FastJpeg.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_SharedSettings.h"
#include "AIPlaysAll_SteadyFile.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <signal.h>
#include <unistd.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const INSTANCE_OPTION = "--installation";
const char* const INSTANCES_OPTION = "--installations";
const char* const INSTANCE_TEST_OPTION = "--installation-test";
const char* const INSTANCES_HUB_TEST_OPTION = "--installations-hub-test";
const char* const CLOSING_TEST_CHILD_OPTION = "--closing-test-child";
const char* const NO_DEVICES_OPTION = "--no-devices";


namespace{

bool g_overview = false;
bool g_test_run = false;
std::atomic<bool> g_keep_off_devices(false);
//  In the environment, so that a child process has it too.
const char NO_DEVICES_VARIABLE[] = "AIPLAYSALL_NO_DEVICES";

const char WINDOW_PROPERTY[] = "aiplaysall-instance-window";

std::string with_slash(std::string path){
    return path_with_slash(std::move(path));
}

QString to_qt(const std::string& text){
    return QString::fromStdString(text);
}

//  A whole small file, read in one go and closed (so that a writer can replace
//  it in the next moment: on Windows a file that is open cannot be replaced).
QByteArray read_all(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return QByteArray();
    }
    return file.readAll();
}

QJsonObject read_object(const QString& path, bool* found = nullptr){
    return read_steady_json(path, found);
}

bool write_object(const QString& path, const QJsonObject& object){
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
    return file.commit();
}

//  Numbers by value, then the rest by name.
bool id_before(const QString& a, const QString& b){
    bool a_number = false;
    bool b_number = false;
    const qulonglong x = a.toULongLong(&a_number);
    const qulonglong y = b.toULongLong(&b_number);
    if (a_number && b_number && x != y){
        return x < y;
    }
    if (a_number != b_number){
        return a_number;
    }
    return a < b;
}

}


//  ---------------------------------------------------------------------
//  Which installation this is
//  ---------------------------------------------------------------------

bool valid_instance_id(const QString& id){
    if (id.isEmpty() || id.size() > 32){
        return false;
    }
    for (const QChar c : id){
        const ushort u = c.unicode();
        const bool fine =
            (u >= '0' && u <= '9') ||
            (u >= 'a' && u <= 'z') ||
            (u >= 'A' && u <= 'Z') ||
            u == '-' || u == '_';
        if (!fine){
            return false;
        }
    }
    return true;
}

bool parse_instance_options(int argc, char* argv[], std::string& id, bool& overview, QString* error){
    id.clear();
    overview = false;
    for (int c = 1; c < argc; c++){
        if (std::string(argv[c]) == INSTANCES_OPTION || std::string(argv[c]) == INSTANCES_HUB_TEST_OPTION || std::string(argv[c]) == HOST_TEST_OPTION){
            overview = true;
        }else if (std::string(argv[c]) == INSTANCE_OPTION){
            const QString value = c + 1 < argc ? QString::fromUtf8(argv[c + 1]) : QString();
            if (!valid_instance_id(value)){
                if (error != nullptr){
                    *error = QString(INSTANCE_OPTION) +
                        " needs the number or name of an installation: letters, digits, - and _, at most 32.";
                }
                id.clear();
                overview = false;
                return false;
            }
            id = value.toStdString();
            c++;
        }
    }
    return true;
}

bool read_instance_options(int argc, char* argv[], QString* error){
    //  The folders are made from the id: it cannot change once they were asked for.
    if (instance_paths_fixed()){
        if (error != nullptr){
            *error = "The installation was asked for after its folders were.";
        }
        return false;
    }
    std::string id;
    bool overview = false;
    if (!parse_instance_options(argc, argv, id, overview, error)){
        return false;
    }
    if (!id.empty()){
        set_current_instance(id);
    }
    //  The main window (AIPlaysAll_Host.h) is the overview with the installations in it.
    g_overview = overview || is_host();
    return true;
}

bool is_overview_process(){
    return g_overview;
}

void set_test_run(bool test_run){
    g_test_run = test_run;
    if (test_run){
        set_keep_off_devices();
    }
}
bool is_test_run(){
    return g_test_run;
}

void set_keep_off_devices(){
    g_keep_off_devices = true;
    qputenv(NO_DEVICES_VARIABLE, "1");
}
bool keep_off_devices(){
    static const bool inherited = qEnvironmentVariableIsSet(NO_DEVICES_VARIABLE);
    return inherited || g_keep_off_devices;
}
bool keep_off_address(const QString& host){
    if (!keep_off_devices()){
        return false;
    }
    const QString name = host.trimmed();
    return name.compare("localhost", Qt::CaseInsensitive) != 0 && !QHostAddress(name).isLoopback();
}
void log_kept_off(const std::string& device){
    static std::mutex lock;
    static std::set<std::string> said;
    {
        std::lock_guard<std::mutex> lg(lock);
        if (!said.insert(device).second){
            return;
        }
    }
    global_logger_tagged().log("Devices: a test, or a start with --no-devices, leaves " + device + " alone.", COLOR_BLUE);
}


//  ---------------------------------------------------------------------
//  Where the data is: AIPlaysAll_InstancePaths.cpp
//  ---------------------------------------------------------------------

QString instance_setting_key_for(const QString& key, const std::string& id){
    if (id == MAIN_INSTANCE){
        return key;
    }
    return key + "-" + to_qt(id);
}
QString instance_setting_key(const QString& key){
    return instance_setting_key_for(key, current_instance());
}


//  ---------------------------------------------------------------------
//  The list of installations
//  ---------------------------------------------------------------------

InstanceRegistry::InstanceRegistry(const std::string& scratch)
    : m_scratch(to_qt(with_slash(scratch)))
{}

QString InstanceRegistry::root() const{
    return m_scratch + "Installations/";
}
QString InstanceRegistry::folder(const QString& id) const{
    return root() + id + "/";
}

//  The console that an installation was set up for ("switch", "mobile", ...),
//  from its own settings: one that is not open does not tell it. The file is
//  only read again when it has changed.
static QString console_of_settings(const QString& path){
    struct Known{
        QDateTime changed;
        qint64 size = -1;
        QString console;
    };
    static std::mutex lock;
    static std::map<QString, Known> known;
    const QFileInfo file(path);
    if (!file.exists()){
        return QString();
    }
    std::lock_guard<std::mutex> lg(lock);
    Known& entry = known[path];
    if (entry.size != file.size() || entry.changed != file.lastModified()){
        entry.size = file.size();
        entry.changed = file.lastModified();
        QByteArray content = read_all(path);
        if (content.startsWith("\xef\xbb\xbf")){
            content.remove(0, 3);
        }
        entry.console = QJsonDocument::fromJson(content).object().value("20-GlobalSettings").toObject().value("GAME_CONSOLE").toString();
    }
    return entry.console;
}

InstanceInfo InstanceRegistry::read(const QString& id, qint64 now, bool with_picture) const{
    InstanceInfo info;
    info.id = id;
    info.main = id == MAIN_INSTANCE;
    const QString where = folder(id);

    const QJsonObject made = read_object(where + "installation.json");
    info.name = made.value("name").toString();
    info.at_start = info.main ? !made.value("off").toBool() : made.value("start").toBool();
    const qint64 created = (qint64)made.value("created").toDouble();

    bool has_status = false;
    const QJsonObject status = read_object(where + "status.json", &has_status);
    if (has_status){
        const qint64 updated = (qint64)status.value("updated").toDouble();
        if (std::llabs(now - updated) <= INSTANCE_ALIVE_MSEC){
            info.running = true;
            info.pid = (qint64)status.value("pid").toDouble();
            info.state = status.value("state").toString();
            info.title = status.value("title").toString();
            info.board_port = status.value("board_port").toString();
            info.board_open = !info.board_port.isEmpty();
            info.phone_open = status.value("phone").toBool();
            info.play = status.value("play").toObject();
        }
    }
    if (info.running){
        bool has_usage = false;
        const QJsonObject usage = read_object(where + "usage.json", &has_usage);
        if (has_usage){
            read_instance_usage(info, usage, now);
        }
    }
    if (!info.board_open && !g_test_run){
        //  Not open now: the board it used last (remember_board_port()).
        info.board_port = QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
            .value(instance_setting_key_for("board_port", id.toStdString())).toString().trimmed();
    }
    if (info.play.value("console").toString().isEmpty()){
        const QString console = console_of_settings((info.main ? m_scratch : where) + "UserSettings/AIPlaysAll-Settings.json");
        if (!console.isEmpty()){
            info.play["console"] = console;
        }
    }
    if (!info.running && !g_test_run){
        //  And the capture card it had.
        const QString card = QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
            .value(instance_setting_key_for("capture_device", id.toStdString())).toString().trimmed();
        if (!card.isEmpty()){
            info.play["card_last"] = card;
        }
    }
    if (!g_test_run){
        info.phone_used = QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
            .value(instance_setting_key_for("phone_used", id.toStdString())).toLongLong();
    }
    info.starting = !info.running && !has_status && created > 0 && now - created >= 0 && now - created < INSTANCE_STARTING_MSEC;

    if (with_picture){
        const QByteArray bytes = read_all(where + "miniature.jpg");
        if (!bytes.isEmpty()){
            info.picture = QImage::fromData(bytes);
        }
    }
    return info;
}

void read_instance_usage(InstanceInfo& info, const QJsonObject& usage, qint64 now){
    const qint64 updated = (qint64)usage.value("updated").toDouble();
    if (updated <= 0 || std::llabs(now - updated) > INSTANCE_USAGE_MSEC){
        return;
    }
    const auto number = [&](const char* key){
        const QJsonValue value = usage.value(key);
        return value.isDouble() && value.toDouble() >= 0 ? value.toDouble() : -1.0;
    };
    //  The last 10 s; a build that wrote only the last minute: that.
    info.cpu = number("cpu_now");
    if (info.cpu < 0){
        info.cpu = number("program");
    }
    info.memory = number("memory");
    info.pc_cpu = number("pc_cpu");
    info.pc_memory_used = number("pc_used");
    info.pc_memory_total = number("pc_total");
    info.usage_updated = updated;
}

InstanceUsageTotal instance_usage_total(const std::vector<InstanceInfo>& infos){
    InstanceUsageTotal total;
    qint64 newest = 0;
    for (const InstanceInfo& info : infos){
        if (!info.running || (info.cpu < 0 && info.memory < 0)){
            continue;
        }
        total.counted++;
        total.cpu += std::max(0.0, info.cpu);
        total.memory += std::max(0.0, info.memory);
        //  The whole PC is the same for all of them: the newest numbers.
        if (info.usage_updated >= newest){
            newest = info.usage_updated;
            if (info.pc_cpu >= 0){
                total.pc_cpu = info.pc_cpu;
            }
            if (info.pc_memory_total > 0){
                total.pc_memory_used = info.pc_memory_used;
                total.pc_memory_total = info.pc_memory_total;
            }
        }
    }
    total.cpu = std::min(total.cpu, 100.0);
    return total;
}

std::vector<InstanceInfo> InstanceRegistry::list(qint64 now, bool with_pictures) const{
    QStringList ids;
    ids << MAIN_INSTANCE;
    const QStringList found = QDir(root()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& name : found){
        if (valid_instance_id(name) && name != MAIN_INSTANCE){
            ids << name;
        }
    }
    std::sort(ids.begin() + 1, ids.end(), id_before);

    std::vector<InstanceInfo> result;
    for (const QString& id : ids){
        result.emplace_back(read(id, now, with_pictures));
    }
    return result;
}

QString InstanceRegistry::create(qint64 now) const{
    QDir().mkpath(root());
    //  The next number after the ones that are there.
    qulonglong highest = 1;
    const QStringList found = QDir(root()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& name : found){
        bool number = false;
        const qulonglong value = name.toULongLong(&number);
        if (number && valid_instance_id(name)){
            highest = std::max(highest, value);
        }
    }
    for (int attempt = 0; attempt < 50; attempt++){
        const QString id = QString::number(highest + 1 + (qulonglong)attempt);
        //  mkdir() does not make a folder that is there already.
        if (!QDir(root()).mkdir(id)){
            continue;
        }
        QJsonObject made;
        made["created"] = (double)now;
        if (!write_object(folder(id) + "installation.json", made)){
            QDir(folder(id)).removeRecursively();
            return QString();
        }
        //  A new console speaks the language that was chosen already, and
        //  looks the same: its setup begins with the console.
        QFile settings(m_scratch + "UserSettings/AIPlaysAll-Settings.json");
        if (settings.open(QIODevice::ReadOnly)){
            QByteArray content = settings.readAll();
            if (content.startsWith("\xef\xbb\xbf")){
                content.remove(0, 3);
            }
            const QJsonObject known = QJsonDocument::fromJson(content).object().value("20-GlobalSettings").toObject();
            QJsonObject taken;
            for (const char* name : {"LANGUAGE", "THEME", "KEYBOARD_CONTROLS_LAYOUT"}){
                if (known.contains(name)){
                    taken[name] = known.value(name);
                }
            }
            if (taken.contains("LANGUAGE") && QDir().mkpath(folder(id) + "UserSettings")){
                taken["ASK_LANGUAGE"] = false;
                taken["PLAY_INTRO"] = false;
                QJsonObject all;
                all["20-GlobalSettings"] = taken;
                write_object(folder(id) + "UserSettings/AIPlaysAll-Settings.json", all);
            }
        }
        return id;
    }
    return QString();
}

QString clean_instance_name(const QString& name){
    QString clean;
    for (const QChar c : name){
        //  A control (a tab, a new line ...) is a space; spaces are made one.
        clean += c.category() == QChar::Other_Control ? QChar(' ') : c;
    }
    clean = clean.simplified();
    if (clean.size() > INSTANCE_NAME_LENGTH){
        clean = clean.left(INSTANCE_NAME_LENGTH).trimmed();
    }
    return clean;
}

bool InstanceRegistry::rename(const QString& id, const QString& name) const{
    if (!valid_instance_id(id)){
        return false;
    }
    QDir().mkpath(folder(id));
    QJsonObject made = read_object(folder(id) + "installation.json");
    const QString clean = clean_instance_name(name);
    if (clean.isEmpty()){
        made.remove("name");
    }else{
        made["name"] = clean;
    }
    return write_object(folder(id) + "installation.json", made);
}

QStringList others_to_open(
    const std::vector<InstanceInfo>& list, const QString& first,
    const std::function<bool(const QString& id)>& resume
){
    QStringList out;
    for (const InstanceInfo& info : list){
        if (info.id != first && !info.running && (info.at_start || resume(info.id))){
            out << info.id;
        }
    }
    return out;
}

bool InstanceRegistry::set_at_start(const QString& id, bool at_start) const{
    if (!valid_instance_id(id)){
        return false;
    }
    QDir().mkpath(folder(id));
    QJsonObject made = read_object(folder(id) + "installation.json");
    //  The first one opens at start unless it is "off" (as #533 wrote it);
    //  another one only when it is "start".
    made.remove("off");
    made.remove("start");
    if (id == MAIN_INSTANCE && !at_start){
        made["off"] = true;
    }else if (id != MAIN_INSTANCE && at_start){
        made["start"] = true;
    }
    return write_object(folder(id) + "installation.json", made);
}

//  The folder of a removed installation is first given a name that is no
//  installation (a "." is not in an id), then deleted. What is left of it
//  (a file that was in use) goes the next time.
static const char* const REMOVED_PREFIX = ".removed-";

void InstanceRegistry::sweep_removed() const{
    const QStringList found = QDir(root()).entryList(QStringList() << (QString(REMOVED_PREFIX) + "*"), QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const QString& name : found){
        QDir(root() + name).removeRecursively();
    }
}

bool InstanceRegistry::remove(const QString& id, qint64 now) const{
    if (!valid_instance_id(id) || id == MAIN_INSTANCE){
        return false;
    }
    if (read(id, now, false).running){
        return false;
    }
    const QString where = root() + id;
    if (!QDir(where).exists()){
        return false;
    }
    sweep_removed();
    //  Out of the list in one step. Windows does not rename a folder while a
    //  file in it is open (the installation has not ended yet, or something
    //  reads its log): then nothing of it is deleted, and it can be tried again.
    //  (Deleting file by file left half an installation, and said nothing.)
    const QString aside = root() + REMOVED_PREFIX + id + "-" + QString::number(now);
    if (!QDir().rename(where, aside)){
        global_logger_tagged().log(
            "Installations: installation " + id.toStdString() + " could not be removed: a file in its folder is in use (" + where.toStdString() + ").",
            COLOR_RED
        );
        return false;
    }
    if (!QDir(aside).removeRecursively()){
        global_logger_tagged().log(
            "Installations: installation " + id.toStdString() + " is removed; a part of its folder is deleted later (" + aside.toStdString() + ").",
            COLOR_ORANGE
        );
    }
    return true;
}


//  ---------------------------------------------------------------------
//  What an installation tells about itself
//  ---------------------------------------------------------------------

namespace{

QJsonObject instance_status(qint64 pid, qint64 now, const QString& state, const QString& title){
    QJsonObject status;
    status["pid"] = (double)(pid != 0 ? pid : QCoreApplication::applicationPid());
    status["updated"] = (double)(now != 0 ? now : QDateTime::currentMSecsSinceEpoch());
    status["state"] = state;
    status["title"] = title;
    //  The boards that it has open, for the tile on the overview.
    status["board_port"] = CardClaim::held_board_ports().join(", ");
    //  And whether it uses the phone (the list of ports in the setup).
    status["phone"] = PhoneUsb::in_use();
    return status;
}

//  This installation's own: kept open and written over, every second. (Not
//  destroyed at the end: Windows closes them.)
SteadyFile& own_status(){
    static SteadyFile& file = *new SteadyFile();
    return file;
}
SteadyFile& own_miniature(){
    static SteadyFile& file = *new SteadyFile((char)0);
    return file;
}

}

bool write_instance_report_to(
    const QString& folder, qint64 pid, qint64 now,
    const QString& state, const QString& title, const QImage& picture
){
    if (!QDir().mkpath(folder)){
        return false;
    }
    bool fine = write_object(folder + "status.json", instance_status(pid, now, state, title));
    if (!picture.isNull()){
        QSaveFile file(folder + "miniature.jpg");
        if (file.open(QIODevice::WriteOnly)){
            file.write(jpeg_of(picture, 80));
            fine = file.commit() && fine;
        }else{
            fine = false;
        }
    }
    return fine;
}

namespace{
QJsonObject& own_play(){
    static QJsonObject play;
    return play;
}
}
void set_instance_play(const QJsonObject& play){
    own_play() = play;
}

void write_instance_report(const QString& state, const QString& title, const QImage& picture, qint64 now){
    if (g_test_run){
        return;
    }
    //  Kept for when it does not run ("Used last by"): each time that it
    //  begins to use the phone.
    static bool phone = false;
    const bool phone_now = PhoneUsb::in_use();
    if (phone_now && !phone){
        QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
            .setValue(instance_setting_key("phone_used"), QDateTime::currentMSecsSinceEpoch());
    }
    phone = phone_now;
    const QString folder = to_qt(instance_meta_path(shared_base_path(), current_instance()));
    QJsonObject status = instance_status(0, now, state, title);
    if (!own_play().isEmpty()){
        status["play"] = own_play();
    }
    own_status().write(folder + "status.json", QJsonDocument(status).toJson(QJsonDocument::Compact));
    if (!picture.isNull()){
        own_miniature().write(folder + "miniature.jpg", jpeg_of(picture, 80));
    }
}

void clear_instance_report(){
    if (g_test_run){
        return;
    }
    //  (Windows does not delete a file that is open.)
    own_status().close();
    own_miniature().close();
    QFile::remove(to_qt(instance_meta_path(shared_base_path(), current_instance())) + "status.json");
}

QImage fit_miniature(const QImage& picture){
    if (picture.isNull() || picture.width() <= 0 || picture.height() <= 0){
        return QImage();
    }
    QImage result(MINIATURE_WIDTH, MINIATURE_HEIGHT, QImage::Format_RGB32);
    result.fill(Qt::black);
    //  A large picture (1080p, 4K) first quickly to twice the size, then
    //  smoothly: smooth all the way from 1080p took far longer, for a
    //  miniature that looks the same.
    QImage source = picture;
    if (source.width() > 2 * MINIATURE_WIDTH && source.height() > 2 * MINIATURE_HEIGHT){
        source = source.scaled(2 * MINIATURE_WIDTH, 2 * MINIATURE_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation);
    }
    const QImage scaled = source.scaled(
        MINIATURE_WIDTH, MINIATURE_HEIGHT, Qt::KeepAspectRatio, Qt::SmoothTransformation
    );
    QPainter painter(&result);
    painter.drawImage(
        (MINIATURE_WIDTH - scaled.width()) / 2,
        (MINIATURE_HEIGHT - scaled.height()) / 2,
        scaled
    );
    return result;
}

namespace{

//  A window drawn at the size of a miniature, not at its own size (a window
//  on a large screen is large).
QImage render_miniature(QWidget* window){
    const QSize size = window->size();
    if (size.width() <= 0 || size.height() <= 0){
        return QImage();
    }
    QImage result(MINIATURE_WIDTH, MINIATURE_HEIGHT, QImage::Format_RGB32);
    result.fill(Qt::black);
    const double scale = std::min(
        (double)MINIATURE_WIDTH / size.width(),
        (double)MINIATURE_HEIGHT / size.height()
    );
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.translate(
        (MINIATURE_WIDTH - size.width() * scale) / 2.0,
        (MINIATURE_HEIGHT - size.height() * scale) / 2.0
    );
    painter.scale(scale, scale);
    window->render(&painter);
    painter.end();
    return result;
}

}

namespace{
struct PhonePicture{
    std::mutex lock;
    QImage picture;
    std::chrono::steady_clock::time_point when;
};
PhonePicture& phone_picture(){
    static PhonePicture picture;
    return picture;
}
}
void set_instance_phone_picture(const QImage& picture){
    PhonePicture& phone = phone_picture();
    std::lock_guard<std::mutex> lg(phone.lock);
    phone.picture = picture;
    phone.when = std::chrono::steady_clock::now();
}

QImage instance_picture(QWidget* window){
    //  The picture of a capture card that runs: what the Switch shows.
    const VideoSnapshot snapshot = latest_video_snapshot(std::chrono::seconds(3));
    if (snapshot){
        //  No copy of the whole frame (8 MB at 1080p): the snapshot keeps the
        //  frame while it is made smaller.
        return fit_miniature(to_QImage_ref(*snapshot.frame));
    }
    //  The phone's picture, when one came in the last three seconds.
    {
        QImage picture;
        {
            PhonePicture& phone = phone_picture();
            std::lock_guard<std::mutex> lg(phone.lock);
            if (!phone.picture.isNull() && std::chrono::steady_clock::now() - phone.when < std::chrono::seconds(3)){
                picture = phone.picture;
            }
        }
        if (!picture.isNull()){
            return fit_miniature(picture);
        }
    }
    //  Else the window, when it is there to be drawn.
    if (window == nullptr || !window->isVisible() || window->isMinimized()){
        return QImage();
    }
    return render_miniature(window);
}


//  ---------------------------------------------------------------------
//  One installation runs once
//  ---------------------------------------------------------------------

InstanceGuard::InstanceGuard(const QString& folder, const QString& file_name){
    QDir().mkpath(folder);
    m_lock = std::make_unique<QLockFile>(folder + file_name);
    //  Only a process that is gone makes a lock stale, not the time.
    m_lock->setStaleLockTime(0);
    if (!m_lock->tryLock(0)){
        m_lock.reset();
    }
}
InstanceGuard::~InstanceGuard() = default;
bool InstanceGuard::acquired() const{
    return m_lock != nullptr;
}


//  ---------------------------------------------------------------------
//  The windows talk
//  ---------------------------------------------------------------------

QString instance_link_name(const std::string& scratch, const QString& what){
    //  The same for every process that was started in the same folder.
    const QByteArray hash = QCryptographicHash::hash(
        to_qt(with_slash(scratch)).toLower().toUtf8(), QCryptographicHash::Sha1
    ).toHex().left(12);
    return "AIPlaysAll-" + QString::fromLatin1(hash) + "-" + what;
}

InstanceLink::InstanceLink(const QString& name, std::function<void(const QString& command)> handler)
    : m_refuses(std::make_shared<bool>(false))
{
    m_server = std::make_unique<QLocalServer>();
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer* server = m_server.get();
    const std::shared_ptr<const bool> refuses = m_refuses;
    QObject::connect(server, &QLocalServer::newConnection, server, [server, handler, refuses]{
        while (QLocalSocket* socket = server->nextPendingConnection()){
            QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QLocalSocket::readyRead, socket, [socket, handler, refuses]{
                //  One line is one command.
                while (socket->canReadLine()){
                    const QString command = QString::fromUtf8(socket->readLine()).trimmed();
                    const bool refused = *refuses;
                    if (handler && !refused){
                        handler(command);
                    }
                    socket->write(refused ? "closing\n" : "ok\n");
                    socket->flush();
                    socket->disconnectFromServer();
                }
            });
        }
    });
    if (!server->listen(name)){
        //  A name that nobody listens on can still be there from a process that
        //  did not end well (a file, on Linux and macOS). It goes, and again.
        QLocalSocket probe;
        probe.connectToServer(name);
        const bool taken = probe.state() != QLocalSocket::UnconnectedState || probe.waitForConnected(100);
        probe.abort();
        if (!taken){
            QLocalServer::removeServer(name);
            server->listen(name);
        }
    }
}
InstanceLink::~InstanceLink() = default;
bool InstanceLink::listening() const{
    return m_server != nullptr && m_server->isListening();
}
void InstanceLink::refuse(){
    *m_refuses = true;
}

bool send_instance_command(const QString& name, const QString& command, int timeout_msec){
#ifdef _WIN32
    //  The window that is asked to come forward may do so: the user pressed a
    //  button here, a moment ago.
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    QLocalSocket socket;
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool answered = false;
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(&socket, &QLocalSocket::errorOccurred, &loop, &QEventLoop::quit);
    QObject::connect(&socket, &QLocalSocket::connected, &socket, [&]{
        socket.write((command + "\n").toUtf8());
        socket.flush();
    });
    QObject::connect(&socket, &QLocalSocket::readyRead, &loop, [&]{
        if (socket.readAll().startsWith("ok")){
            answered = true;
        }
        loop.quit();
    });
    timer.start(timeout_msec);
    socket.connectToServer(name);
    if (socket.state() == QLocalSocket::UnconnectedState){
        //  Nobody is there: it was told already.
        return false;
    }
    //  The events of the window itself go on (the answer of a process in this
    //  thread, in the test), the keys and the mouse wait.
    loop.exec(QEventLoop::ExcludeUserInputEvents);
    socket.abort();
    return answered;
}

namespace{
void wait_with_events(int msec){
    QEventLoop loop;
    QTimer::singleShot(msec, &loop, &QEventLoop::quit);
    loop.exec();
}
}

std::unique_ptr<InstanceGuard> take_guard_or_send(
    const QString& folder, const QString& file_name,
    const QString& link_name, const QString& command, int wait_msec
){
    QElapsedTimer time;
    time.start();
    bool waits = false;
    while (true){
        std::unique_ptr<InstanceGuard> guard = std::make_unique<InstanceGuard>(folder, file_name);
        if (guard->acquired()){
            if (waits){
                global_logger_tagged().log(
                    "Installations: the program that was closing has ended, after " +
                    std::to_string(time.elapsed() / 1000) + " s.", COLOR_BLUE
                );
            }
            return guard;
        }
        if (send_instance_command(link_name, command)){
            return nullptr;
        }
        if (time.elapsed() >= wait_msec){
            global_logger_tagged().log("Installations: the program still runs and does not answer: this start of it ends.", COLOR_RED);
            return nullptr;
        }
        if (!waits){
            waits = true;
            global_logger_tagged().log("Installations: the program is still closing (or does not answer): waiting for it.", COLOR_BLUE);
        }
        wait_with_events(200);
    }
}

namespace{

//  The process that has the lock "file". 0: none has it (the file that a crash
//  left behind is no lock), or it is one of another computer.
qint64 lock_holder(const QString& file){
    if (!QFile::exists(file)){
        return 0;
    }
    QLockFile lock(file);
    lock.setStaleLockTime(0);
    if (lock.tryLock(0) || lock.error() != QLockFile::LockFailedError){
        return 0;
    }
    //  The name of this computer, as QLockFile writes it.
#ifdef _WIN32
    const QString this_computer = qEnvironmentVariable("COMPUTERNAME");
#else
    const QString this_computer = QSysInfo::machineHostName();
#endif
    qint64 pid = 0;
    QString computer;
    QString program;
    if (!lock.getLockInfo(&pid, &computer, &program) || computer != this_computer){
        return 0;
    }
    return pid;
}

}

InstanceProcess::InstanceProcess(qint64 pid)
    : m_pid(pid)
{
#ifdef _WIN32
    HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, (DWORD)pid);
    if (process != nullptr){
        m_process = std::shared_ptr<void>(process, [](void* handle){ CloseHandle(handle); });
    }
#endif
}
bool InstanceProcess::running() const{
#ifdef _WIN32
    //  (One that cannot be opened has ended, or is not ours to end.)
    return m_process != nullptr && WaitForSingleObject(m_process.get(), 0) == WAIT_TIMEOUT;
#else
    return kill((pid_t)m_pid, 0) == 0;
#endif
}
void InstanceProcess::end(){
#ifdef _WIN32
    if (m_process != nullptr){
        TerminateProcess(m_process.get(), 1);
    }
#else
    kill((pid_t)m_pid, SIGKILL);
#endif
}

std::vector<InstanceProcess> instance_processes(const std::string& scratch){
    const QString root = to_qt(instances_root_path(scratch));
    QStringList locks{root + "hub.lock"};
    const QStringList installations = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& id : installations){
        locks << root + id + "/running.lock";
    }
    std::vector<InstanceProcess> processes;
    for (const QString& lock : locks){
        const qint64 pid = lock_holder(lock);
        if (pid > 0 && pid != QCoreApplication::applicationPid()){
            processes.emplace_back(pid);
        }
    }
    return processes;
}

size_t wait_for_or_end(std::vector<InstanceProcess> processes, std::chrono::milliseconds limit){
    //  For the processes, not for their locks: an installation gives its lock
    //  back when its window has closed, and can hang after that.
    auto wait = [&](qint64 msec){
        QElapsedTimer time;
        time.start();
        while (true){
            std::erase_if(processes, [](const InstanceProcess& process){
                return !process.running();
            });
            if (processes.empty() || time.elapsed() >= msec){
                return;
            }
            wait_with_events(100);
        }
    };
    wait(limit.count());
    const size_t ended = processes.size();
    for (InstanceProcess& process : processes){
        process.end();
    }
    wait(5000);
    return ended;
}

void mark_instance_window(QWidget* window){
    if (window != nullptr){
        window->setProperty(WINDOW_PROPERTY, true);
    }
}

void bring_instance_forward(){
    for (QWidget* window : QApplication::topLevelWidgets()){
        if (!window->property(WINDOW_PROPERTY).toBool()){
            continue;
        }
        if (!window->isVisible() && !window->isMinimized()){
            continue;
        }
        //  Back from the taskbar to what it was (full screen stays full screen).
        window->setWindowState((window->windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
        window->show();
        window->raise();
        window->activateWindow();
    }
}

void close_instance_windows(){
    for (QWidget* window : QApplication::topLevelWidgets()){
        if (!window->property(WINDOW_PROPERTY).toBool()){
            continue;
        }
        //  Later, not inside the answer to the command: closing a window may
        //  end the process, and the overview waits for that answer.
        QMetaObject::invokeMethod(window, "close", Qt::QueuedConnection);
    }
    //  And the process ends: closing the windows alone did not end it (9
    //  December 2026: an installation closed when a program started in the
    //  other, its window went, its process stayed for an hour with the capture
    //  card open, and the main window showed a black place for it, since it
    //  still reported itself). A window that did not close (it asked
    //  something) keeps the process.
    QTimer::singleShot(2500, qApp, []{
        for (QWidget* window : QApplication::topLevelWidgets()){
            if (window->property(WINDOW_PROPERTY).toBool() && window->isVisible()){
                return;
            }
        }
        global_logger_tagged().log("Installations: the windows are closed: the process ends.", COLOR_BLUE);
        QCoreApplication::quit();
    });
}

void end_process_after(std::chrono::milliseconds limit, int exit_code){
    std::thread([limit, exit_code]{
        std::this_thread::sleep_for(limit);
#ifdef _WIN32
        //  (There until the end on Windows: the program ends with quick_exit().)
        global_logger_tagged().log(
            "Installations: the process did not end in " + std::to_string(limit.count() / 1000) + " s: it is ended.",
            COLOR_RED
        );
        //  The log is written by another thread.
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        TerminateProcess(GetCurrentProcess(), (UINT)exit_code);
#else
        _exit(exit_code);
#endif
    }).detach();
}


//  ---------------------------------------------------------------------
//  Starting installations and the overview
//  ---------------------------------------------------------------------

QStringList instance_arguments(const QString& id){
    return QStringList{INSTANCE_OPTION, id};
}
QStringList overview_arguments(){
    return QStringList{INSTANCES_OPTION};
}

namespace{

//  A process of its own, in the folder that this one was started in (the data of
//  installation 1 is there, and so is everything that is looked up by it).
bool start_detached(const QStringList& arguments){
    return QProcess::startDetached(
        QCoreApplication::applicationFilePath(),
        arguments,
        to_qt(shared_base_path())
    );
}

}

bool start_instance_process(const QString& id){
    //  No process is started by a test.
    if (!valid_instance_id(id) || g_test_run){
        return false;
    }
    return start_detached(instance_arguments(id));
}

bool open_instance(const QString& id){
    if (!valid_instance_id(id) || g_test_run){
        return false;
    }
    if (send_instance_command(instance_link_name(shared_base_path(), "i" + id), "show")){
        return true;
    }
    return start_instance_process(id);
}

bool close_instance(const QString& id){
    if (!valid_instance_id(id) || g_test_run){
        return false;
    }
    return send_instance_command(instance_link_name(shared_base_path(), "i" + id), "close");
}

const char* const CLOSE_IF_IDLE_COMMAND = "close-if-idle";

bool close_instance_if_idle(const QString& id){
    if (!valid_instance_id(id) || g_test_run){
        return false;
    }
    return send_instance_command(instance_link_name(shared_base_path(), "i" + id), CLOSE_IF_IDLE_COMMAND, 500);
}

const char* const STOP_PROGRAM_COMMAND = "stop-program";

bool stop_instance_program(const QString& id){
    if (!valid_instance_id(id) || g_test_run){
        return false;
    }
    return send_instance_command(instance_link_name(shared_base_path(), "i" + id), STOP_PROGRAM_COMMAND);
}

namespace{
std::function<QString()>& idle_check(){
    static std::function<QString()> check;
    return check;
}
}

void set_idle_check(std::function<QString()> check){
    idle_check() = std::move(check);
}

QString instance_not_idle_reason(){
    if (g_test_run){
        return "a run of the tests";
    }
    const std::function<QString()>& check = idle_check();
    if (!check){
        return "no main window yet (the intro or the setup)";
    }
    return check();
}

void handle_close_if_idle(){
    const QString reason = instance_not_idle_reason();
    if (!reason.isEmpty()){
        global_logger_tagged().log(
            "Installations: a program started in another installation; this one stays open: " + reason.toStdString() + ".",
            COLOR_BLUE
        );
        return;
    }
    global_logger_tagged().log(
        "Installations: a program started in another installation and nothing runs here: this one closes "
        "(its options are saved; open it again from the overview).",
        COLOR_BLUE
    );
    close_instance_windows();
}

bool start_overview_process(){
    if (g_test_run){
        return false;
    }
#ifdef _WIN32
    //  The overview is the main window, with the installations in it
    //  (AIPlaysAll_Host.h): a window of its own for it (--installations) was a
    //  second window, that opened each installation as a window of its own too.
    return start_detached(QStringList{HOST_OPTION});
#else
    return start_detached(overview_arguments());
#endif
}

bool show_instances_overview(){
    if (g_test_run){
        return false;
    }
    if (send_instance_command(instance_link_name(shared_base_path(), "hub"), "show")){
        return true;
    }
    return start_overview_process();
}

bool close_instances_overview(){
    if (g_test_run){
        return false;
    }
    return send_instance_command(instance_link_name(shared_base_path(), "hub"), "close");
}


//  ---------------------------------------------------------------------
//  The overview as a process
//  ---------------------------------------------------------------------

int run_instances_hub(QApplication& application, const QString& test_folder){
    //  The program itself: the overview with the installations in it.
    if (is_host() && test_folder.isEmpty()){
        return run_host(application);
    }
    const std::string scratch = shared_base_path();
    const auto registry = std::make_shared<InstanceRegistry>(scratch);

    SetupRequest request;
    request.overview = true;
    request.instance_list = [registry]{
        return registry->list(QDateTime::currentMSecsSinceEpoch(), true);
    };
    request.instance_open = [](const QString& id){
        if (!open_instance(id)){
            global_logger_tagged().log("Installations: installation " + id.toStdString() + " could not be opened.", COLOR_RED);
        }
    };
    request.instance_create = [registry]() -> QString{
        const QString id = registry->create(QDateTime::currentMSecsSinceEpoch());
        if (id.isEmpty()){
            global_logger_tagged().log("Installations: a new installation could not be made.", COLOR_RED);
            return QString();
        }
        if (!start_instance_process(id)){
            global_logger_tagged().log("Installations: installation " + id.toStdString() + " could not be started.", COLOR_RED);
        }
        return id;
    };
    request.instance_remove = [registry](const QString& id){
        return registry->remove(id, QDateTime::currentMSecsSinceEpoch());
    };
    request.instance_close = [](const QString& id){
        if (!close_instance(id)){
            global_logger_tagged().log("Installations: installation " + id.toStdString() + " did not answer a request to close.", COLOR_RED);
        }
    };
    request.instance_rename = [registry](const QString& id, const QString& name){
        return registry->rename(id, name);
    };
    request.instance_set_at_start = [registry](const QString& id, bool at_start){
        return registry->set_at_start(id, at_start);
    };

    //  There is one overview: a second one asks the first to come forward. (The
    //  lock decides which one is first: on Windows two servers can listen on the
    //  same name of a pipe.)
    const QString link_name = instance_link_name(scratch, "hub");
    std::unique_ptr<InstanceGuard> guard;
    if (test_folder.isEmpty()){
        guard = std::make_unique<InstanceGuard>(to_qt(instances_root_path(scratch)), "hub.lock");
        if (!guard->acquired()){
            send_instance_command(link_name, "show");
            return 0;
        }
    }
    InstanceLink link(link_name, [](const QString& command){
        if (command == "show"){
            bring_overview_forward();
        }else if (command == "close"){
            //  Later, not inside the answer to the command.
            QTimer::singleShot(0, qApp, []{
                QCoreApplication::quit();
            });
        }
    });
    return run_instances_overview(request, test_folder);
}


//  ---------------------------------------------------------------------
//  The tests
//  ---------------------------------------------------------------------

namespace{

QImage test_picture(int width, int height, const QColor& left, const QColor& right){
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(left);
    QPainter painter(&image);
    painter.fillRect(QRect(width / 2, 0, width - width / 2, height), right);
    return image;
}

bool close_to(const QColor& a, const QColor& b, int tolerance){
    return std::abs(a.red() - b.red()) <= tolerance &&
        std::abs(a.green() - b.green()) <= tolerance &&
        std::abs(a.blue() - b.blue()) <= tolerance;
}

}

int run_instances_checks(Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Installations test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  Who may be an installation: a folder name that is safe.
    check(valid_instance_id("1") && valid_instance_id("12") && valid_instance_id("ci-test") && valid_instance_id("a_B-9"), "numbers and names are fine");
    check(!valid_instance_id("") && !valid_instance_id("../x") && !valid_instance_id("a b") && !valid_instance_id("x/y") && !valid_instance_id("x\\y"), "no empty name, no way out of the folder, no space");
    check(!valid_instance_id(QString(33, 'a')) && valid_instance_id(QString(32, 'a')), "at most 32 characters");
    check(!valid_instance_id(QString::fromUtf8("\xc3\xa9")) && !valid_instance_id("a.b") && !valid_instance_id(".."), "no letters outside ASCII, no dots");

    //  The command line.
    {
        auto parse = [](std::vector<std::string> words, std::string& id, bool& overview, QString* error){
            std::vector<char*> argv;
            for (std::string& word : words){
                argv.push_back(word.data());
            }
            return parse_instance_options((int)argv.size(), argv.data(), id, overview, error);
        };
        std::string id = "x";
        bool overview = true;
        QString error;
        check(parse({"p"}, id, overview, &error) && id.empty() && !overview, "no option: installation 1, no overview");
        check(parse({"p", "--installation", "2"}, id, overview, &error) && id == "2" && !overview, "--installation 2");
        check(parse({"p", "--no-intro", "--installation", "ci-test", "x"}, id, overview, &error) && id == "ci-test", "--installation among other options");
        check(parse({"p", "--installations"}, id, overview, &error) && id.empty() && overview, "--installations");
        error.clear();
        check(!parse({"p", "--installation"}, id, overview, &error) && !error.isEmpty() && id.empty(), "--installation with no id is refused");
        check(!parse({"p", "--installation", "../x"}, id, overview, nullptr), "--installation ../x is refused");
        check(!parse({"p", "--installation", "a b"}, id, overview, nullptr), "--installation with a space is refused");
    }

    //  Where things are, in a folder with a letter outside ASCII in its name.
    check(instances_root_path("/s") == "/s/Installations/", "the folder of the installations");
    check(instance_data_path("/s/", "1") == "/s/", "installation 1 keeps its data where it was");
    check(instance_data_path("/s/", "2") == "/s/Installations/2/", "installation 2 has a folder of its own");
    check(instance_meta_path("/s/", "1") == "/s/Installations/1/", "installation 1's status has a folder in Installations");
    check(instance_data_path("C:\\s", "ci-test") == "C:/s/Installations/ci-test/", "a Windows path is made as every path of the program is");
    check(instance_setting_key_for("capture_device", "1") == "capture_device", "installation 1 keeps its key in the user's settings");
    check(instance_setting_key_for("capture_device", "2") == "capture_device-2", "the others have a key of their own");
    check(instance_link_name("/s/", "hub") == instance_link_name("/s", "hub") && instance_link_name("/s/", "hub") != instance_link_name("/t/", "hub"), "the connection's name is that of the folder");
    check(instance_link_name("/s/", "i1") != instance_link_name("/s/", "i2"), "each installation has its own connection");

    //  What the installations use, for the overview.
    {
        const qint64 now = 1000000;
        QJsonObject usage;
        usage["updated"] = (double)(now - 5000);
        usage["program"] = 9.0;
        usage["cpu_now"] = 12.5;
        usage["memory"] = 600.0 * 1024 * 1024;
        usage["pc_cpu"] = 40.0;
        usage["pc_used"] = 8.0 * 1024 * 1024 * 1024;
        usage["pc_total"] = 16.0 * 1024 * 1024 * 1024;
        InstanceInfo a;
        a.running = true;
        read_instance_usage(a, usage, now);
        check(a.cpu == 12.5 && a.memory == 600.0 * 1024 * 1024 && a.pc_cpu == 40.0, "usage.json gives the numbers of the last 10 s");
        InstanceInfo old;
        old.running = true;
        read_instance_usage(old, usage, now + INSTANCE_USAGE_MSEC + 5000);
        check(old.cpu < 0 && old.memory < 0, "numbers that are too old are not shown");
        QJsonObject earlier;
        earlier["updated"] = (double)(now - 2000);
        earlier["program"] = 7.0;
        InstanceInfo b;
        b.running = true;
        read_instance_usage(b, earlier, now);
        check(b.cpu == 7.0 && b.memory < 0, "a build that wrote only the minute: that");
        InstanceInfo stopped = a;
        stopped.running = false;
        const InstanceUsageTotal total = instance_usage_total({a, b, stopped, InstanceInfo()});
        check(total.counted == 2 && std::abs(total.cpu - 19.5) < 1e-9 && total.memory == 600.0 * 1024 * 1024, "the total adds up the ones that run");
        check(total.pc_cpu == 40.0 && total.pc_memory_total == 16.0 * 1024 * 1024 * 1024, "the whole PC from the newest numbers that have it");
        check(instance_usage_total({}).counted == 0, "no installation, no total");
    }

    QTemporaryDir temp;
    if (!temp.isValid()){
        logger.log("Installations test: FAILED: no temporary folder to test in", COLOR_RED);
        return wrong + 1;
    }
    QDir(temp.path()).mkdir(QString::fromUtf8("D\xc3\xa9nnis"));
    const std::string scratch = (QDir(temp.path()).filePath(QString::fromUtf8("D\xc3\xa9nnis")) + "/").toStdString();
    const InstanceRegistry registry(scratch);
    constexpr qint64 NOW = 1800000000000;

    //  The list.
    {
        std::vector<InstanceInfo> list = registry.list(NOW);
        check(list.size() == 1 && list[0].id == "1" && list[0].main && !list[0].running, "with nothing made, installation 1 is the only one, and it does not run");

        const QString second = registry.create(NOW);
        const QString third = registry.create(NOW);
        check(second == "2" && third == "3", "the new installations are 2 and 3");
        QDir(registry.root()).mkdir("9");
        QDir(registry.root()).mkdir("ci-test");
        QDir(registry.root()).mkdir("not a name");
        const QString after = registry.create(NOW);
        check(after == "10", "the next one comes after the highest number (9), not in a gap");

        list = registry.list(NOW);
        QStringList ids;
        for (const InstanceInfo& info : list){
            ids << info.id;
        }
        check(ids == QStringList({"1", "2", "3", "9", "10", "ci-test"}), "the list is 1 first, the numbers by value, then the names (a folder that is no name is left out)");
        check(list[1].starting && !list[1].running, "a new installation without a status is starting");
        check(!registry.read("2", NOW + INSTANCE_STARTING_MSEC + 1000, false).starting, "and is not starting for ever");
        check(!registry.read("9", NOW, false).starting, "a folder that nobody made through the program is not starting");

        //  A name of its own.
        check(registry.read("2", NOW, false).name.isEmpty(), "an installation has no name of its own at first");
        check(registry.rename("2", "  Shiny\thunter \n  Switch 2  "), "an installation is given a name");
        check(registry.read("2", NOW, false).name == "Shiny hunter Switch 2", "the name is one line, with single spaces");
        check(registry.read("2", NOW, false).starting, "and what else is in its file is kept");
        check(registry.rename("1", "Main"), "the first installation can be given a name too");
        check(registry.read("1", NOW, false).name == "Main", "(it has one)");
        check(clean_instance_name(QString(100, QChar('x'))).size() == INSTANCE_NAME_LENGTH, "a name is no longer than 40 characters");
        check(clean_instance_name("   \t ").isEmpty(), "a name of spaces is none");
        {
            //  One that is not open: its console is in its own settings (written with the mark of UTF-8 in front).
            const QString settings = registry.folder("2") + "UserSettings/";
            QDir().mkpath(settings);
            QFile file(settings + "AIPlaysAll-Settings.json");
            const bool written = file.open(QIODevice::WriteOnly) && file.write("\xef\xbb\xbf{\"20-GlobalSettings\": {\"GAME_CONSOLE\": \"mobile\"}}") > 0;
            file.close();
            check(written && registry.read("2", NOW, false).play.value("console").toString() == "mobile", "an installation that is not open tells its console from its settings");
            check(registry.read("3", NOW, false).play.value("console").toString().isEmpty(), "and one that was never set up has none");
            QDir(settings).removeRecursively();
        }
        check(registry.rename("2", "   "), "an empty name is written");
        check(registry.read("2", NOW, false).name.isEmpty() && registry.read("2", NOW, false).starting, "and takes the name away (the rest stays)");
        check(!registry.rename("not a name", "X") && !registry.rename("../3", "X"), "only an installation is named, nothing else");
        registry.rename("1", QString());

        //  Open at start: the first one is, the others are not, until asked.
        check(registry.read("1", NOW, false).at_start && !registry.read("2", NOW, false).at_start, "only the first installation opens at start at first");
        check(registry.set_at_start("1", false) && !registry.read("1", NOW, false).at_start, "the first can be kept from opening at start");
        check(registry.rename("1", "Main") && !registry.read("1", NOW, false).at_start, "a name given after that keeps it so");
        check(registry.set_at_start("1", true) && registry.read("1", NOW, false).at_start && registry.read("1", NOW, false).name == "Main", "and it opens at start again (its name stays)");
        check(registry.set_at_start("2", true) && registry.read("2", NOW, false).at_start, "another one can open at start too");
        check(registry.set_at_start("2", false) && !registry.read("2", NOW, false).at_start, "and not again");
        check(!registry.set_at_start("../3", true), "only an installation is set, nothing else");

        //  Which ones open next to the first, when the main window starts.
        auto next_to = [&](const QString& first){
            return others_to_open(registry.list(NOW, false), first, [](const QString&){ return false; });
        };
        check(next_to("1").isEmpty(), "the main window starts with installation 1, and with no other that was not asked for");
        check(next_to("2") == QStringList({"1"}), "after an update in installation 2, installation 1 opens again too");
        registry.set_at_start("3", true);
        check(next_to("1") == QStringList({"3"}) && next_to("2") == QStringList({"1", "3"}) && next_to("3") == QStringList({"1"}), "one that is set to open at start opens too, whichever comes first");
        registry.set_at_start("1", false);
        check(next_to("2") == QStringList({"3"}), "installation 1 does not when it is kept from opening at start");
        check(others_to_open(registry.list(NOW, false), "2", [](const QString& id){ return id == "1"; }) == QStringList({"1", "3"}), "unless its program is to start again");
        registry.set_at_start("1", true);
        registry.set_at_start("3", false);
        registry.rename("1", QString());
    }

    //  The look, the language and "Start with Windows": the same in every one.
    {
        using Role = SharedSettings::Role;
        const auto has = [](const char* look, const char* language) -> QJsonObject{
            QJsonObject out;
            out["look"] = look;
            out["language"] = language;
            return out;
        };
        QTemporaryDir place;
        const QString file = place.path() + "/UserSettings/AIPlaysAll-Shared.json";
        SharedSettings first(file, Role::FIRST);
        SharedSettings other(file, Role::OTHER);
        SharedSettings window(file, Role::FOLLOWS);
        check(other.step(has("day", "nl")).isEmpty() && window.step(has("day", "nl")).isEmpty() && !QFileInfo::exists(file), "nothing is shared before installation 1 was there");
        check(first.step(has("night", "en")).isEmpty() && first.read() == has("night", "en"), "what installation 1 has is shared first");
        check(other.step(has("day", "nl")) == has("night", "en") && window.step(has("day", "nl")) == has("night", "en"), "the other installations and the main window take it");
        check(other.step(has("night", "en")).isEmpty() && window.step(has("night", "en")).isEmpty() && first.step(has("night", "en")).isEmpty(), "and then nothing changes");
        QJsonObject day;
        day["look"] = "day";
        check(other.step(has("day", "en")).isEmpty() && first.step(has("night", "en")) == day && window.step(has("night", "en")) == day, "a look that is picked in another installation is that of all");
        QJsonObject french;
        french["language"] = "fr";
        check(first.step(has("day", "fr")).isEmpty() && other.step(has("day", "en")) == french, "and so is a language");
        check(window.step(has("classic", "fr")) == day && first.read() == has("day", "fr"), "the main window gives none");
        SharedSettings later(file, Role::FIRST);
        check(later.step(has("night", "en")) == has("day", "fr"), "at the next start what is shared goes before the installation's own");
        QJsonObject more = has("day", "fr");
        more["start_with_windows"] = "on";
        check(later.step(more).isEmpty() && later.read() == more, "a setting that is new in the file does not change the others");
        SharedSettings alone(place.path() + "/alone.json", Role::OTHER);
        check(alone.step(has("night", "en")).isEmpty() && alone.step(has("day", "en")).isEmpty() && alone.read() == day, "what is picked before installation 1 was there is shared too");

        const auto settings = [&](const char* name, const char* content) -> QString{
            const QString path = place.path() + "/" + name;
            QFile out(path);
            if (out.open(QIODevice::WriteOnly)){
                out.write(content);
            }
            return path;
        };
        const QString off = settings("off.json", "{\"20-GlobalSettings\": {\"START_WITH_WINDOWS\": false, \"KEEP_SCREEN_ON\": true}}");
        const QString on = settings("on.json", "{\"20-GlobalSettings\": {\"START_WITH_WINDOWS\": true}}");
        const QString broken = settings("broken.json", "{");
        const QString windows = "START_WITH_WINDOWS";
        check(!any_has_on({off, broken, place.path() + "/none.json"}, windows) && any_has_on({off, broken, on}, windows), "Windows starts the program when one of the installations says so");
        check(any_has_on({on, off}, "KEEP_SCREEN_ON") && !any_has_on({on, off}, "RESUME_AFTER_RESTART"), "and each switch is looked at by itself");
    }

    //  The status and the miniature.
    {
        const QImage picture = test_picture(640, 360, QColor(220, 30, 30), QColor(30, 30, 220));
        const QImage mini = fit_miniature(picture);
        check(mini.width() == MINIATURE_WIDTH && mini.height() == MINIATURE_HEIGHT, "a miniature is 480 x 270");
        check(close_to(mini.pixelColor(60, 135), QColor(220, 30, 30), 8) && close_to(mini.pixelColor(420, 135), QColor(30, 30, 220), 8), "a 16:9 picture fills it");
        const QImage narrow = fit_miniature(test_picture(400, 300, Qt::white, Qt::white));
        check(close_to(narrow.pixelColor(5, 135), Qt::black, 4) && close_to(narrow.pixelColor(240, 135), Qt::white, 8), "a 4:3 picture has black bars at its sides");
        check(fit_miniature(QImage()).isNull(), "no picture gives none");

        const QString folder = registry.folder("2");
        check(write_instance_report_to(folder, 4242, NOW, "games", "Games", mini), "the status and the miniature are written");
        InstanceInfo info = registry.read("2", NOW + 1000, true);
        check(info.running && info.pid == 4242 && info.state == "games" && info.title == "Games", "an installation that reported a second ago runs");
        check(!info.starting && !info.picture.isNull() && info.picture.width() == MINIATURE_WIDTH, "it has its miniature");
        check(close_to(info.picture.pixelColor(60, 135), QColor(220, 30, 30), 40), "the miniature is the picture (as a JPEG)");
        check(registry.read("2", NOW + INSTANCE_ALIVE_MSEC - 500, false).running, "a few seconds later it runs");
        check(!others_to_open(registry.list(NOW + 1000, false), "1", [](const QString& id){ return id == "2"; }).contains("2"), "and it is not opened a second time");
        info = registry.read("2", NOW + INSTANCE_ALIVE_MSEC + 1000, true);
        check(!info.running && info.state.isEmpty() && info.pid == 0, "after that it does not run");
        check(!info.picture.isNull(), "and its last miniature stays");
        check(write_instance_report_to(folder, 4242, NOW + 20000, "running", "Auto Story", QImage()), "a status without a picture is written");
        info = registry.read("2", NOW + 20500, true);
        check(info.running && info.state == "running" && info.title == "Auto Story" && !info.picture.isNull(), "the miniature is kept when a status has none");
        check(!registry.read("3", NOW + 20500, true).running && registry.read("3", NOW + 20500, true).picture.isNull(), "an installation that told nothing has nothing");
        check(info.board_port.isEmpty() && !info.board_open, "no board open, no port on its tile");
        {
            //  A status that says which board it has open (the tile shows it).
            QJsonObject status = read_object(folder + "status.json");
            status["board_port"] = "COM8";
            status["phone"] = true;
            write_object(folder + "status.json", status);
            const InstanceInfo with_board = registry.read("2", NOW + 20500, false);
            check(with_board.board_open && with_board.board_port == "COM8", "the board that it has open is on its tile");
            check(with_board.phone_open, "and that it uses the phone is known");
            check(!registry.read("2", NOW + 20000 + INSTANCE_ALIVE_MSEC + 1000, false).board_open, "not when it does not run");
        }

        //  A status that is not a status.
        QFile bad(folder + "status.json");
        if (bad.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            bad.write("this is not json");
        }
        bad.close();
        check(!registry.read("2", NOW + 20500, false).running, "a status that is no JSON means it does not run");
    }

    //  Removing.
    {
        check(!registry.remove("1", NOW), "installation 1 is not removed");
        check(!registry.remove("../2", NOW) && !registry.remove("", NOW), "nor a name that is not one");
        write_instance_report_to(registry.folder("3"), 4243, NOW, "games", "Games", QImage());
        check(!registry.remove("3", NOW + 1000) && QDir(registry.folder("3")).exists(), "an installation that runs is not removed");
        check(registry.remove("3", NOW + 60000) && !QDir(registry.folder("3")).exists(), "one that does not run is, with its folder");
        check(!registry.remove("3", NOW + 60000), "and once");
        check(QDir(registry.folder("2")).exists(), "the others stay");

        //  What is left of a removed one is not an installation, and goes later.
        check(QDir().mkpath(registry.root() + ".removed-8-1/UserSettings"), "a folder that was removed is made");
        bool listed = false;
        for (const InstanceInfo& info : registry.list(NOW + 60000, false)){
            listed = listed || info.id.startsWith(".");
        }
        check(!listed, "what is left of a removed installation is not in the list");
        const QString made = registry.create(NOW + 60000);
        check(!made.isEmpty() && made != "8" && valid_instance_id(made), "a new one is made next to it");
        check(registry.remove(made, NOW + 120000) && !QDir(registry.folder(made)).exists(), "and removed");
        check(!QDir(registry.root() + ".removed-8-1").exists(), "what was left is gone then too");
#ifdef _WIN32
        //  A file that is in use: nothing of the installation is lost.
        {
            const QString busy = registry.create(NOW + 130000);
            check(!busy.isEmpty() && QDir().mkpath(registry.folder(busy) + "Logs"), "an installation with a log is made");
            QFile log(registry.folder(busy) + "Logs/AIPlaysAll.log");
            check(log.open(QIODevice::WriteOnly), "its log is open");
            log.write("log");
            log.flush();
            check(!registry.remove(busy, NOW + 200000), "an installation whose log is open is not removed");
            check(QFile::exists(registry.folder(busy) + "installation.json") && QFile::exists(registry.folder(busy) + "Logs/AIPlaysAll.log"),
                "and nothing of it is deleted");
            log.close();
            check(registry.remove(busy, NOW + 200000) && !QDir(registry.folder(busy)).exists(), "when the log is closed it is removed");
        }
#endif
    }

    //  One installation runs once.
    {
        const QString folder = registry.folder("ci-test");
        auto first = std::make_unique<InstanceGuard>(folder);
        check(first->acquired(), "the first start takes the lock");
        InstanceGuard second(folder);
        check(!second.acquired(), "the second start of the same installation does not");
        InstanceGuard other(registry.folder("9"));
        check(other.acquired(), "another installation does");
        //  The overview has a lock of its own, in the folder of all of them.
        InstanceGuard hub(to_qt(instances_root_path(scratch)), "hub.lock");
        InstanceGuard hub_twice(to_qt(instances_root_path(scratch)), "hub.lock");
        check(hub.acquired() && !hub_twice.acquired(), "the overview is one, with a lock of its own");
        first.reset();
        InstanceGuard third(folder);
        check(third.acquired(), "when the first has ended the lock is free");
    }

    //  The connection.
    {
        const QString name = instance_link_name(scratch, "test");
        QStringList received;
        {
            InstanceLink link(name, [&](const QString& command){
                received << command;
            });
            check(link.listening(), "an installation listens on its connection");
            check(send_instance_command(name, "show") && received == QStringList({"show"}), "'show' comes through and is answered");
            check(send_instance_command(name, "show") && received.size() == 2, "and again");
        }
        QElapsedTimer timer;
        timer.start();
        check(!send_instance_command(name, "show", 1500), "nobody listens: no answer");
        check(timer.elapsed() < 1000, "and it does not wait for it");
        InstanceLink again(name, nullptr);
        check(again.listening(), "the name is free again when the first has ended");
    }

    //  A second start of a program that runs once.
    {
        const QString name = instance_link_name(scratch, "once");
        const QString folder = registry.folder("ci-test");
        const QString file = "once.lock";
        QStringList received;
        auto first = take_guard_or_send(folder, file, name, "show", 0);
        check(first != nullptr && first->acquired(), "once: the first start takes the lock");
        InstanceLink link(name, [&](const QString& command){
            received << command;
        });
        QElapsedTimer timer;
        timer.start();
        check(!take_guard_or_send(folder, file, name, "open 2", 20000) && received == QStringList({"open 2"}), "once: the second start tells the first what to open");
        check(timer.elapsed() < 5000, "once: and does not wait");
        //  The first closes, and has ended a second later.
        link.refuse();
        QTimer::singleShot(1000, qApp, [&first]{ first.reset(); });
        timer.start();
        auto third = take_guard_or_send(folder, file, name, "open 2", 20000);
        check(third != nullptr && timer.elapsed() >= 900 && timer.elapsed() < 15000, "once: a start while the first closes waits until it has ended");
        check(received.size() == 1, "once: and the one that closes opens nothing any more");
        //  One that does not end.
        timer.start();
        check(!take_guard_or_send(folder, file, name, "show", 600) && timer.elapsed() < 10000, "once: it does not wait for ever");
    }

    //  An installation that does nothing closes when another one starts a
    //  program: only when its main window says nothing is lost, never in a
    //  run of the tests, never without a main window (the intro, the setup).
    {
        const bool was_test_run = g_test_run;
        std::function<QString()> before = idle_check();
        g_test_run = false;
        set_idle_check(nullptr);
        check(!instance_not_idle_reason().isEmpty(), "idle: no main window, it stays open");
        set_idle_check([]{ return QString("a program runs"); });
        check(instance_not_idle_reason() == "a program runs", "idle: the main window says why it stays open");
        set_idle_check([]{ return QString(); });
        check(instance_not_idle_reason().isEmpty(), "idle: the main window says nothing is lost, it may close");
        g_test_run = true;
        check(!instance_not_idle_reason().isEmpty(), "idle: never in a run of the tests");
        g_test_run = was_test_run;
        set_idle_check(std::move(before));
    }

    logger.log(
        "Installations test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}

namespace{

const char CLOSING_MESSAGE[] = "The program stopped (test of closing)";

//  A request that has come in, to its last byte.
bool is_whole_request(const QByteArray& request){
    const qsizetype head = request.indexOf("\r\n\r\n");
    if (head < 0){
        return false;
    }
    qsizetype length = 0;
    for (const QByteArray& line : request.left(head).split('\n')){
        if (line.toLower().startsWith("content-length:")){
            length = (qsizetype)line.mid(15).trimmed().toLongLong();
        }
    }
    return length > 0 && request.size() - head - 4 >= length;
}

//  This program, started once more with --closing-test-child.
struct ClosingRun{
    bool message = false;   //  The message came, whole.
    bool ended = false;
    int exit_code = -1;
    qint64 msec = 0;        //  From the message (or the start) until the end.
};
//  Its message is answered after "answer_msec" (less than 0: never).
ClosingRun run_closing_process(bool hangs, int answer_msec){
    ClosingRun run;
    QElapsedTimer time;
    time.start();

    QByteArray request;
    QTcpServer server;
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&]{
        while (QTcpSocket* socket = server.nextPendingConnection()){
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket]{
                request += socket->readAll();
                if (run.message || !is_whole_request(request)){
                    return;
                }
                run.message = request.contains(CLOSING_MESSAGE);
                time.start();
                if (answer_msec >= 0){
                    QTimer::singleShot(answer_msec, socket, [socket]{
                        socket->write("HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n");
                    });
                }
            });
        }
    });
    if (!server.listen(QHostAddress::LocalHost)){
        return run;
    }

    QProcess process;
    process.setProgram(QCoreApplication::applicationFilePath());
    process.setArguments(QStringList{
        INSTANCE_OPTION, "ci-closing",
        CLOSING_TEST_CHILD_OPTION, hangs ? QString("hang") : QString::number(server.serverPort()),
    });
    process.setWorkingDirectory(to_qt(shared_base_path()));
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start();
    //  (A minute for its start, on a build machine that is busy.)
    while (process.state() != QProcess::NotRunning && time.elapsed() < (run.message ? 20000 : 60000)){
        wait_with_events(50);
    }
    run.msec = time.elapsed();
    run.ended = process.state() == QProcess::NotRunning;
    if (!run.ended){
        process.kill();
        process.waitForFinished(5000);
    }
    run.exit_code = process.exitCode();
    return run;
}

}

bool is_closing_test_child(int argc, char* argv[]){
    for (int c = 1; c + 1 < argc; c++){
        if (std::strcmp(argv[c], CLOSING_TEST_CHILD_OPTION) == 0){
            return true;
        }
    }
    return false;
}
int run_closing_test_child(int argc, char* argv[]){
    QString what;
    for (int c = 1; c + 1 < argc; c++){
        if (std::strcmp(argv[c], CLOSING_TEST_CHILD_OPTION) == 0){
            what = QString::fromLocal8Bit(argv[c + 1]);
        }
    }
    if (what == "hang"){
        end_process_after(std::chrono::seconds(1), 7);
        std::this_thread::sleep_for(std::chrono::seconds(60));
        return 1;
    }
    if (what.startsWith("hold:")){
        auto guard = std::make_unique<InstanceGuard>(to_qt(instance_meta_path(shared_base_path(), current_instance())));
        if (!guard->acquired()){
            return 4;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(what.section(':', 1, 1).toInt()));
        guard.reset();
        std::this_thread::sleep_for(std::chrono::milliseconds(what.section(':', 2, 2).toInt()));
        return 3;
    }
    const int port = what.toInt();
    if (port <= 0 || port > 65535){
        return 2;
    }
    //  As the program at its start. Its end waits for these, and made here for
    //  the first time they take seconds: the message was answered by then.
    SerialPortPoller::instance().ports();
    get_all_cameras();

    JsonObject embed;
    embed["title"] = CLOSING_MESSAGE;
    JsonArray embeds;
    embeds.push_back(std::move(embed));
    JsonObject message;
    message["embeds"] = std::move(embeds);
    //  (With "/webhooks/" in it, it is sent the way a message to Discord is.)
    Integration::DiscordWebhook::DiscordWebhookSender::instance().send(
        global_logger_tagged(),
        QUrl("http://127.0.0.1:" + QString::number(port) + "/api/webhooks/1/closing"), std::chrono::milliseconds(0),
        message, std::shared_ptr<PendingFileSend>()
    );
    return 0;
}

int run_instance_test(QApplication& application){
    (void)application;
    Logger& logger = global_logger_tagged();
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool fine, const char* what){
        checks++;
        if (!fine){
            wrong++;
            logger.log(std::string("Installation test: FAILED: ") + what, COLOR_RED);
        }
    };

    const std::string base = shared_base_path();
    const std::string mine = base + "Installations/" + current_instance() + "/";
    check(!is_main_instance() && !current_instance().empty(), "this is an installation that is not number 1");

    //  A test leaves the boards, the cards and the phone of this PC alone.
    check(keep_off_devices(), "a test keeps off the devices of this PC");
    check(keep_off_address("192.168.1.90") && !keep_off_address("127.0.0.1") && !keep_off_address("localhost"),
        "and off those on the network, not off a server of its own");
    for (const PortInfo& port : find_ports()){
        std::string why;
        const bool claimed = claim_board_port(port.name.toStdString(), why);
        if (claimed){
            release_board_port(port.name.toStdString());
        }
        check(!claimed && !why.empty(), "it cannot take a board that is connected");
    }
    check(RUNTIME_BASE_PATH() == mine, "its data is in its folder of Installations");
    check(SETTINGS_PATH() == mine + "UserSettings/", "its settings are there too");
    check(USER_FILE_PATH() == mine, "and its log");
    check(SCREENSHOTS_PATH() == mine + "Screenshots/", "and its pictures");

    //  It writes its settings where they are its own.
    try{
        Filesystem::create_directories(Filesystem::Path(SETTINGS_PATH()));
        PERSISTENT_SETTINGS().write();
    }catch (const std::exception& error){
        logger.log(std::string("Installation test: settings: ") + error.what(), COLOR_RED);
    }
    check(
        PROGRAM_SETTING_JSON_PATH().compare(0, mine.size(), mine) == 0 &&
        Filesystem::exists(Filesystem::Path(PROGRAM_SETTING_JSON_PATH())),
        "its settings file is written in its folder"
    );

    //  Its lock, its status and its miniature.
    const QString meta = to_qt(instance_meta_path(base, current_instance()));
    {
        InstanceGuard guard(meta);
        check(guard.acquired(), "it takes its lock");
        InstanceGuard twice(meta);
        check(!twice.acquired(), "a second start of it would not");
    }
    QImage picture(MINIATURE_WIDTH, MINIATURE_HEIGHT, QImage::Format_RGB32);
    {
        QPainter painter(&picture);
        painter.fillRect(picture.rect(), QColor(24, 24, 28));
        painter.fillRect(QRect(0, 0, MINIATURE_WIDTH, 90), QColor(217, 119, 87));
        painter.setPen(Qt::white);
        QFont font = painter.font();
        font.setPixelSize(40);
        painter.setFont(font);
        painter.drawText(QRect(0, 0, MINIATURE_WIDTH, 90), Qt::AlignCenter, "Installation " + to_qt(current_instance()));
        painter.setPen(QColor(240, 240, 240));
        font.setPixelSize(26);
        painter.setFont(font);
        painter.drawText(QRect(0, 110, MINIATURE_WIDTH, 60), Qt::AlignCenter, "its own capture card");
        painter.drawText(QRect(0, 160, MINIATURE_WIDTH, 60), Qt::AlignCenter, "its own microcontroller");
    }
    check(write_instance_report_to(meta, 0, 0, "games", "Games", picture), "it reports itself");
    const InstanceRegistry registry(base);
    const InstanceInfo info = registry.read(to_qt(current_instance()), QDateTime::currentMSecsSinceEpoch(), true);
    check(info.running && info.pid == QCoreApplication::applicationPid() && info.state == "games", "the overview sees it running, with its process");
    check(!info.picture.isNull() && info.picture.width() == MINIATURE_WIDTH, "and its miniature");
    check(registry.read("1", QDateTime::currentMSecsSinceEpoch(), false).pid != QCoreApplication::applicationPid(), "installation 1 is not this process");

    //  Its connection.
    {
        bool shown = false;
        InstanceLink link(instance_link_name(base, to_qt("i" + current_instance())), [&](const QString& command){
            if (command == "show"){
                shown = true;
            }
        });
        check(link.listening(), "it listens on its connection");
        check(send_instance_command(instance_link_name(base, to_qt("i" + current_instance())), "show") && shown, "the overview's 'show' reaches it");
    }

    //  A process of this program ends, also when it has just said on Discord that
    //  its program stopped: the message is sent first, and one that nobody
    //  answers does not hold it up. (On 23 December 2026 such a process stayed
    //  in the background, with one core busy, and the next build did not start.)
    {
        const ClosingRun answered = run_closing_process(false, 1000);
        check(answered.message, "closing: the last message is sent, whole");
        check(answered.ended && answered.exit_code == 0, "closing: the process ends when it was answered");
        const ClosingRun silence = run_closing_process(false, -1);
        check(silence.message, "closing: a message that nobody answers is sent too");
        check(silence.ended && silence.exit_code == 0, "closing: and the process ends without the answer");
        const ClosingRun hangs = run_closing_process(true, -1);
        check(hangs.ended && hangs.exit_code == 7, "closing: a process that hangs is ended");
        logger.log(
            "Installation test: closing took " + std::to_string(answered.msec) + " ms with an answer after 1000 ms, " +
            std::to_string(silence.msec) + " ms without an answer."
        );
    }

    //  An update waits for what is left of the build before it, and ends what
    //  hangs. Only the process that is started here: more of them can run in
    //  this folder.
    {
        auto update = [&](const QString& holds, std::chrono::milliseconds limit, size_t& ended, int& exit_code, qint64& msec){
            QProcess process;
            process.setProgram(QCoreApplication::applicationFilePath());
            process.setArguments(QStringList{INSTANCE_OPTION, "ci-closing", CLOSING_TEST_CHILD_OPTION, holds});
            process.setWorkingDirectory(to_qt(base));
            process.setStandardOutputFile(QProcess::nullDevice());
            process.setStandardErrorFile(QProcess::nullDevice());
            process.start();
            std::vector<InstanceProcess> found;
            QElapsedTimer time;
            time.start();
            while (found.empty() && time.elapsed() < 60000 && process.state() != QProcess::NotRunning){
                wait_with_events(50);
                found = instance_processes(base);
                std::erase_if(found, [&](const InstanceProcess& other){ return other.pid() != process.processId(); });
            }
            const bool one = found.size() == 1;
            time.start();
            ended = wait_for_or_end(found, limit);
            msec = time.elapsed();
            process.waitForFinished(10000);
            const bool over = process.state() == QProcess::NotRunning;
            exit_code = process.exitCode();
            process.kill();
            process.waitForFinished(5000);
            return one && over;
        };
        size_t ended = 0;
        int exit_code = 0;
        qint64 msec = 0;
        check(update("hold:1500:500", std::chrono::seconds(20), ended, exit_code, msec), "update: an installation that closes is found, and has ended");
        check(ended == 0 && exit_code == 3 && msec < 10000, "update: it was waited for, and not longer");
        check(update("hold:1500:60000", std::chrono::seconds(3), ended, exit_code, msec), "update: one that hangs is found, and has ended");
        check(ended == 1 && exit_code != 3 && msec >= 2900, "update: it was ended, after the limit");
    }

    //  It ends: it is not running any more, and what it showed stays.
    QFile::remove(meta + "status.json");
    check(!registry.read(to_qt(current_instance()), QDateTime::currentMSecsSinceEpoch(), false).running, "when it ends it does not run");

    logger.log(
        "Installation test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong == 0 ? 0 : 1;
}


}
}
