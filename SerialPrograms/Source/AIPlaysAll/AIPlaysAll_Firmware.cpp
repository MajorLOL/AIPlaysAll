/*  AIPlaysAll Firmware
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSerialPortInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QDesktopServices>
#include <QUrl>
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_PhoneUsb.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_Firmware.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cfgmgr32.h>
#pragma comment(lib, "cfgmgr32.lib")
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{



//  ---------------------------------------------------------------------
//  The firmware files
//  ---------------------------------------------------------------------

const char* const FIRMWARE_LISTING_URL = "https://api.github.com/repos/PokemonAutomation/Packages/contents/Firmware";

QString firmware_kind(const QString& board){
    if (board == "pico"){
        return "Pico1W";
    }
    if (board == "pico2"){
        return "Pico2W";
    }
    if (board == "esp32"){
        return "ESP32";
    }
    if (board == "esp32s3"){
        return "ESP32-S3";
    }
    return QString();
}

QString firmware_extension(const QString& kind){
    return kind.startsWith("Pico") ? ".uf2" : ".bin";
}

bool parse_firmware_name(const QString& file_name, QString& kind, QString& version){
    static const QRegularExpression PATTERN("^PABotBase2-(Pico1W|Pico2W|ESP32-S3|ESP32|RP2040|RP2350)-(\\d+)\\.(uf2|bin)$");
    const QRegularExpressionMatch match = PATTERN.match(file_name);
    if (!match.hasMatch()){
        return false;
    }
    kind = match.captured(1);
    version = match.captured(2);
    return true;
}

QString firmware_folder(){
    return QDir(this_program_folder()).filePath("Firmware");
}

namespace{

bool newer_first(const FirmwareFile& a, const FirmwareFile& b){
    if (a.version.size() != b.version.size()){
        return a.version.size() > b.version.size();
    }
    return a.version > b.version;
}

}

std::vector<FirmwareFile> local_firmware(const QString& folder, const QString& kind){
    std::vector<FirmwareFile> files;
    const QDir dir(folder);
    const QFileInfoList entries = dir.entryInfoList(QStringList() << "*.uf2" << "*.bin", QDir::Files);
    for (const QFileInfo& entry : entries){
        FirmwareFile file;
        if (!parse_firmware_name(entry.fileName(), file.kind, file.version) || file.kind != kind){
            continue;
        }
        file.file_name = entry.fileName();
        file.path = entry.absoluteFilePath();
        files.push_back(file);
    }
    std::sort(files.begin(), files.end(), newer_first);
    return files;
}

QString firmware_ref(const QString& folder){
    QFile file(QDir(folder).filePath("SOURCE.txt"));
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)){
        const QString text = QString::fromUtf8(file.read(2000));
        static const QRegularExpression COMMIT("\\b[0-9a-f]{40}\\b");
        const QRegularExpressionMatch match = COMMIT.match(text);
        if (match.hasMatch()){
            return match.captured(0);
        }
    }
    return "master";
}

QString firmware_url(const QString& file_name, const QString& ref){
    return "https://github.com/PokemonAutomation/Packages/raw/" + ref + "/Firmware/" + file_name;
}

std::vector<FirmwareFile> parse_firmware_listing(const QByteArray& json, const QString& kind){
    std::vector<FirmwareFile> files;
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isArray()){
        return files;
    }
    const QJsonArray array = document.array();
    for (const QJsonValue& value : array){
        const QJsonObject object = value.toObject();
        if (object.value("type").toString() != "file"){
            continue;
        }
        FirmwareFile file;
        if (!parse_firmware_name(object.value("name").toString(), file.kind, file.version) || file.kind != kind){
            continue;
        }
        file.file_name = object.value("name").toString();
        file.online = true;
        files.push_back(file);
    }
    std::sort(files.begin(), files.end(), newer_first);
    return files;
}

std::vector<FirmwareFile> merge_firmware(const std::vector<FirmwareFile>& local, const std::vector<FirmwareFile>& online){
    std::vector<FirmwareFile> merged = local;
    for (const FirmwareFile& file : online){
        bool known = false;
        for (FirmwareFile& have : merged){
            if (have.file_name == file.file_name){
                have.online = true;
                known = true;
                break;
            }
        }
        if (!known){
            merged.push_back(file);
        }
    }
    std::sort(merged.begin(), merged.end(), newer_first);
    return merged;
}

bool looks_like_firmware(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return false;
    }
    const qint64 size = file.size();
    if (path.endsWith(".uf2", Qt::CaseInsensitive)){
        //  Blocks of 512 bytes, the first starting with "UF2\n".
        const QByteArray head = file.read(4);
        return size >= 512 && size % 512 == 0 && head == QByteArray("UF2\n");
    }
    return size >= 4096;
}

std::map<QString, QString> parse_firmware_checksums(const QByteArray& text){
    std::map<QString, QString> sums;
    static const QRegularExpression LINE("^([0-9a-fA-F]{64})\\s+\\*?(\\S.*?)\\s*$");
    for (const QByteArray& raw : text.split('\n')){
        const QRegularExpressionMatch match = LINE.match(QString::fromUtf8(raw).trimmed());
        if (match.hasMatch()){
            sums[match.captured(2)] = match.captured(1).toLower();
        }
    }
    return sums;
}

std::map<QString, QString> firmware_checksums(const QString& folder){
    QFile file(QDir(folder).filePath("SHA256SUMS.txt"));
    if (!file.open(QIODevice::ReadOnly)){
        return {};
    }
    return parse_firmware_checksums(file.read(1 << 20));
}

QString file_sha256(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return QString();
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)){
        return QString();
    }
    return QString::fromLatin1(hash.result().toHex());
}

bool firmware_matches_checksum(const QString& folder, const QString& path){
    const std::map<QString, QString> sums = firmware_checksums(folder);
    const auto found = sums.find(QFileInfo(path).fileName());
    if (found == sums.end()){
        return true;
    }
    return file_sha256(path) == found->second;
}



//  ---------------------------------------------------------------------
//  Downloading
//  ---------------------------------------------------------------------

Download::Download() = default;

Download::~Download(){
    cancel();
}

double Download::progress() const{
    if (m_done){
        return m_error.isEmpty() ? 1.0 : 0.0;
    }
    if (m_total <= 0){
        return -1;
    }
    return std::min(1.0, (double)m_received / (double)m_total);
}

void Download::cancel(){
    if (m_reply != nullptr){
        QNetworkReply* reply = m_reply;
        m_reply = nullptr;
        reply->disconnect();
        reply->abort();
        reply->deleteLater();
    }
    if (m_file != nullptr){
        const QString partial = m_file->fileName();
        m_file->close();
        m_file.reset();
        QFile::remove(partial);
    }
    m_manager.reset();
    m_running = false;
}

void Download::start(const QString& url, const QString& target){
    cancel();
    m_target = target;
    m_body.clear();
    m_received = 0;
    m_total = -1;
    m_done = false;
    m_error.clear();

    if (!target.isEmpty()){
        QDir().mkpath(QFileInfo(target).absolutePath());
        m_file = std::make_unique<QFile>(target + ".part");
        if (!m_file->open(QIODevice::WriteOnly | QIODevice::Truncate)){
            m_file.reset();
            finish("Cannot write " + target);
            return;
        }
    }

    m_manager = std::make_unique<QNetworkAccessManager>();
    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    //  (Without HTTP/2 Qt tries IPv4 next to IPv6: see FileDownloader.cpp.)
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setRawHeader("User-Agent", "AIPlaysAll-Studio");
    m_reply = m_manager->get(request);
    m_running = true;

    QNetworkReply* reply = m_reply;
    QObject* context = m_manager.get();
    QObject::connect(reply, &QNetworkReply::readyRead, context, [this, reply]{
        const QByteArray data = reply->readAll();
        if (m_file != nullptr){
            m_file->write(data);
        }else{
            m_body += data;
        }
    });
    QObject::connect(reply, &QNetworkReply::downloadProgress, context, [this](qint64 received, qint64 total){
        m_received = received;
        m_total = total;
    });
    QObject::connect(reply, &QNetworkReply::finished, context, [this, reply]{
        const QByteArray rest = reply->readAll();
        if (m_file != nullptr){
            m_file->write(rest);
        }else{
            m_body += rest;
        }
        QString error;
        if (reply->error() != QNetworkReply::NoError){
            error = reply->errorString();
        }
        m_reply = nullptr;
        reply->deleteLater();
        finish(error);
    });
}

void Download::finish(const QString& error){
    QString problem = error;
    if (m_file != nullptr){
        const QString partial = m_file->fileName();
        m_file->close();
        m_file.reset();
        if (problem.isEmpty()){
            QFile::remove(m_target);
            if (!QFile::rename(partial, m_target)){
                problem = "Cannot write " + m_target;
            }
        }
        if (!problem.isEmpty()){
            QFile::remove(partial);
        }
    }
    m_error = problem;
    m_running = false;
    m_done = true;
}



//  ---------------------------------------------------------------------
//  The Pico
//  ---------------------------------------------------------------------

bool inspect_pico_drive(const QString& root, const QString& label, PicoDrive& drive){
    QString board_id;
    QFile info(QDir(root).filePath("INFO_UF2.TXT"));
    if (info.open(QIODevice::ReadOnly | QIODevice::Text)){
        const QString text = QString::fromUtf8(info.read(4000));
        static const QRegularExpression BOARD("^Board-ID:\\s*(\\S+)", QRegularExpression::MultilineOption);
        const QRegularExpressionMatch match = BOARD.match(text);
        if (match.hasMatch()){
            board_id = match.captured(1);
        }
    }
    const bool by_label = label.compare("RPI-RP2", Qt::CaseInsensitive) == 0 || label.compare("RP2350", Qt::CaseInsensitive) == 0;
    if (board_id.isEmpty() && !by_label){
        return false;
    }
    drive.root = root;
    drive.label = label;
    drive.board_id = board_id.isEmpty() ? label : board_id;
    return true;
}

std::vector<PicoDrive> find_pico_drives(){
    std::vector<PicoDrive> drives;
    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo& volume : volumes){
        if (!volume.isValid() || !volume.isReady()){
            continue;
        }
        const QString label = volume.name();
        const QString type = QString::fromLatin1(volume.fileSystemType()).toLower();
        const bool by_label = label.compare("RPI-RP2", Qt::CaseInsensitive) == 0 || label.compare("RP2350", Qt::CaseInsensitive) == 0;
        //  The drive of the boot loader is a small FAT drive; the other drives of
        //  the computer are not opened.
        if (!by_label && !type.contains("fat")){
            continue;
        }
        PicoDrive drive;
        if (inspect_pico_drive(volume.rootPath(), label, drive)){
            drives.push_back(drive);
        }
    }
    return drives;
}

bool pico_drive_fits(const PicoDrive& drive, const QString& board){
    if (board == "pico"){
        return drive.board_id.compare("RPI-RP2", Qt::CaseInsensitive) == 0;
    }
    if (board == "pico2"){
        return drive.board_id.compare("RP2350", Qt::CaseInsensitive) == 0;
    }
    return false;
}

CopyJob::CopyJob(const QString& source, const QString& drive_root)
    : m_source(source)
    , m_root(drive_root)
{
    m_thread = PoolThread([this]{
        run();
    });
}

CopyJob::~CopyJob(){
    if (m_thread.joinable()){
        m_thread.join();
    }
}

void CopyJob::run(){
    auto fail = [this](const QString& error){
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_error = error;
        }
        m_done = true;
    };

    QFile in(m_source);
    if (!in.open(QIODevice::ReadOnly)){
        fail("Cannot read " + m_source);
        return;
    }
    const qint64 size = in.size();
    const QString target = QDir(m_root).filePath(QFileInfo(m_source).fileName());
    QFile out(target);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        fail("Cannot write to " + m_root);
        return;
    }

    qint64 written = 0;
    QByteArray buffer;
    while (written < size){
        buffer = in.read(64 * 1024);
        if (buffer.isEmpty()){
            break;
        }
        if (out.write(buffer) != buffer.size()){
            fail("Cannot write to " + m_root);
            return;
        }
        written += buffer.size();
        m_progress = size <= 0 ? 1.0 : (double)written / (double)size;
    }
    if (written < size){
        fail("Cannot read " + m_source);
        return;
    }
    //  The Pico restarts as soon as it has the last block, so what comes now
    //  (the end of the write) may be answered with an error: the file is on
    //  its way, which the drive disappearing tells.
    (void)out.flush();
    out.close();
    m_progress = 1.0;
    m_done = true;
}



//  ---------------------------------------------------------------------
//  Serial ports
//  ---------------------------------------------------------------------

QString port_chip(int vendor, int product){
    switch (vendor){
    case 0x10C4:
        return "CP210x";
    case 0x1A86:
        //  55D0 to 55DF: the newer chips, which have a driver of their own
        //  (CH343SER, not the CH341SER of the CH340).
        return product == 0x55D4 ? "CH9102" : (product & 0xFFF0) == 0x55D0 ? "CH343" : "CH340";
    case 0x0403:
        return "FTDI";
    case 0x303A:
        return "ESP32-S3";
    case 0x2E8A:
        return "Raspberry Pi";
    case 0x2341:
        return "Arduino";
    default:
        return QString();
    }
}

bool is_board_port(const PortInfo& port){
    return !port.chip.isEmpty() || port.vendor == 0x2E8A;
}

namespace{
//  The chip and the driver of a USB device; empty: no board that needs one.
MissingDriver driver_of_device(const QString& id){
    static const QRegularExpression NUMBERS("VID_([0-9A-F]{4})&PID_([0-9A-F]{4})", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = NUMBERS.match(id);
    if (!match.hasMatch()){
        return MissingDriver();
    }
    const int vendor = match.captured(1).toInt(nullptr, 16);
    const int product = match.captured(2).toInt(nullptr, 16);
    //  Only the serial chips that these drivers are for: the same makers have
    //  other devices (a CH341A programmer is 1A86:5512). An ESP32-S3 or a Pico
    //  on its own USB port is left out: Windows has the driver of that port,
    //  and lists their debug part without one while the board works.
    const bool serial =
        (vendor == 0x10C4 && (product & 0xFFE0) == 0xEA60) ||
        (vendor == 0x1A86 && (product == 0x5523 || product == 0x7522 || product == 0x7523 || (product & 0xFFF0) == 0x55D0));
    if (!serial){
        return MissingDriver();
    }
    const QString chip = port_chip(vendor, product);
    return MissingDriver{chip, chip == "CH9102" ? "CH343" : chip};
}
}

std::vector<MissingDriver> missing_drivers(const std::vector<UsbDevice>& devices){
    std::vector<MissingDriver> missing;
    for (const UsbDevice& device : devices){
        //  28: "The drivers for this device are not installed". Another code is
        //  another problem (1: Windows is still setting the device up, 10: the
        //  driver does not start, 22: the user switched it off).
        if (device.problem != 28 && (device.problem != 0 || !device.service.isEmpty())){
            continue;
        }
        const MissingDriver found = driver_of_device(device.id);
        if (found.driver.isEmpty() || std::any_of(missing.begin(), missing.end(), [&](const MissingDriver& other){
            return other.driver == found.driver;
        })){
            continue;
        }
        missing.push_back(found);
    }
    return missing;
}

QString driver_url(const QString& driver){
#ifdef Q_OS_MACOS
    return driver_url(driver, true);
#else
    return driver_url(driver, false);
#endif
}
QString driver_url(const QString& driver, bool mac){
    if (mac){
        //  One driver of WCH for all of its chips.
        return driver == "CP210x"
            ? "https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers"
            : "https://github.com/WCHSoftGroup/ch34xser_macos";
    }
    if (driver == "CP210x"){
        return "https://www.silabs.com/documents/public/software/CP210x_Windows_Drivers.zip";
    }
    if (driver == "CH340"){
        return "https://www.arduined.eu/ch340-windows-10-driver-download/";
    }
    if (driver == "CH343"){
        return "https://www.wch-ic.com/downloads/CH343SER_ZIP.html";
    }
    return QString();
}

std::vector<UsbDevice> find_usb_boards(){
    std::vector<UsbDevice> devices;
#ifdef _WIN32
    const ULONG flags = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
    ULONG size = 0;
    if (CM_Get_Device_ID_List_SizeW(&size, L"USB", flags) != CR_SUCCESS || size == 0){
        return devices;
    }
    std::vector<wchar_t> ids((size_t)size + 1);
    if (CM_Get_Device_ID_ListW(L"USB", ids.data(), size, flags) != CR_SUCCESS){
        //  A device was plugged in between the two calls: the next look has it.
        return devices;
    }
    //  One after the other, each with a zero at its end; an empty one is the last.
    for (wchar_t* id = ids.data(); *id != 0; id += wcslen(id) + 1){
        UsbDevice device;
        device.id = QString::fromWCharArray(id);
        if (driver_of_device(device.id).driver.isEmpty()){
            continue;
        }
        DEVINST node = 0;
        ULONG status = 0;
        ULONG problem = 0;
        if (CM_Locate_DevNodeW(&node, id, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS ||
            CM_Get_DevNode_Status(&status, &problem, node, 0) != CR_SUCCESS
        ){
            continue;
        }
        device.problem = (status & DN_HAS_PROBLEM) != 0 ? (int)problem : 0;
        wchar_t service[256] = {};
        ULONG bytes = sizeof(service) - sizeof(wchar_t);
        const CONFIGRET answer = CM_Get_DevNode_Registry_PropertyW(node, CM_DRP_SERVICE, nullptr, service, &bytes, 0);
        if (answer != CR_SUCCESS && answer != CR_NO_SUCH_VALUE){
            continue;
        }
        device.service = QString::fromWCharArray(service);
        devices.push_back(device);
    }
#endif
    return devices;
}

namespace{
//  The board this installation used last, read once (the page with the
//  programs asks twice a second).
std::mutex g_kept_board_lock;
bool g_kept_board_read = false;
QString g_kept_board;

QString kept_board_port(){
    std::lock_guard<std::mutex> lg(g_kept_board_lock);
    if (!g_kept_board_read){
        g_kept_board_read = true;
        if (!is_test_run()){
            g_kept_board = QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
                .value(instance_setting_key("board_port")).toString();
        }
    }
    return g_kept_board;
}
QByteArray board_port_key(const QString& port){
    //  "COM4" and "com4" are one port.
    return "board-port:" + port.trimmed().toUpper().toUtf8();
}
}

QString board_port_name(const QString& port){
    const QString trimmed = port.trimmed();
    return trimmed.mid(trimmed.lastIndexOf('/') + 1);
}

QString board_port_holder(const QString& port){
    const CardClaim::Holder holder = CardClaim::other_holder(board_port_key(port));
    return holder.held ? CardClaim::installation_text(holder) : QString();
}

QString pick_board_port(const std::vector<PortInfo>& ports){
    QStringList boards;
    for (const PortInfo& port : ports){
        if (is_board_port(port)){
            //  find_ports() gives the path on Linux and macOS; a controller
            //  keeps the port's name.
            boards << board_port_name(port.name);
        }
    }
    if (boards.isEmpty()){
        return QString();
    }
    const QString kept = kept_board_port();
    if (!kept.isEmpty()){
        for (const QString& board : boards){
            if (board.compare(kept, Qt::CaseInsensitive) == 0 && board_port_holder(board).isEmpty()){
                return board;
            }
        }
    }
    for (const QString& board : boards){
        if (board_port_holder(board).isEmpty()){
            return board;
        }
    }
    //  Every board is open in another installation: the first, and opening it
    //  says where it is.
    return boards.front();
}

void remember_board_port(const std::string& port){
    if (port.empty() || is_test_run()){
        return;
    }
    const QString name = board_port_name(QString::fromStdString(port));
    {
        std::lock_guard<std::mutex> lg(g_kept_board_lock);
        if (g_kept_board_read && g_kept_board == name){
            return;
        }
        g_kept_board_read = true;
        g_kept_board = name;
    }
    QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
        .setValue(instance_setting_key("board_port"), name);
}

bool keep_off_board_port(const std::string& port){
    if (!keep_off_devices()){
        return false;
    }
    const QString name = board_port_name(QString::fromStdString(port));
    if (QSerialPortInfo(name).isNull()){
        return false;
    }
    log_kept_off("the board on " + name.toStdString());
    return true;
}
bool claim_board_port(const std::string& port, std::string& why){
    why.clear();
    const QString name = board_port_name(QString::fromStdString(port));
    if (keep_off_board_port(port)){
        why = "A test of AIPlaysAll does not use the board on " + name.toStdString() + ".";
        return false;
    }
    if (CardClaim::claim(board_port_key(name), true)){
        return true;
    }
    QString where = board_port_holder(name);
    if (where.isEmpty()){
        where = tr_ui("another AIPlaysAll window");
    }
    why = tr_ui(
        "The board on %1 is in use in %2. Windows gives a COM port to one program at a time: "
        "stop the program there, or plug in a second board and choose its port in this installation."
    ).arg(name, where).toStdString();
    return false;
}
void release_board_port(const std::string& port){
    CardClaim::release(board_port_key(board_port_name(QString::fromStdString(port))), true);
}

QString own_board_port(){
    const QStringList open = CardClaim::held_board_ports();
    return open.isEmpty() ? kept_board_port() : open.front();
}

namespace{
QString this_installation_text(const std::vector<InstanceInfo>& installations){
    const QString me = QString::fromStdString(current_instance());
    for (const InstanceInfo& info : installations){
        if (!me.isEmpty() && info.id == me){
            CardClaim::Holder self;
            self.held = true;
            self.installation = info.id;
            self.name = info.name;
            return tr_ui("This installation: %1").arg(CardClaim::installation_text(self));
        }
    }
    return tr_ui("This installation");
}
}

PortUser board_port_user(const QString& port, const std::vector<InstanceInfo>& installations){
    PortUser user;
    const QString name = board_port_name(port);
    if (name.isEmpty()){
        return user;
    }
    const CardClaim::Holder holder = CardClaim::other_holder(board_port_key(name));
    if (holder.held){
        user.open = true;
        user.text = tr_ui("In use in %1").arg(CardClaim::installation_text(holder));
        return user;
    }
    //  This installation by its number and name too (MajorLOL, 21 December
    //  2026: the list did not say which installation that is).
    const QString me = QString::fromStdString(current_instance());
    const QString here = this_installation_text(installations);
    if (CardClaim::held_board_ports().contains(name, Qt::CaseInsensitive)){
        user.open = true;
        user.here = true;
        user.text = here;
        return user;
    }
    if (kept_board_port().compare(name, Qt::CaseInsensitive) == 0){
        user.here = true;
        user.text = here;
        return user;
    }
    for (const InstanceInfo& info : installations){
        if (info.id == me || info.board_port.compare(name, Qt::CaseInsensitive) != 0){
            continue;
        }
        CardClaim::Holder other;
        other.held = true;
        other.installation = info.id;
        other.name = info.name;
        user.open = info.board_open;
        user.text = info.board_open
            ? tr_ui("In use in %1").arg(CardClaim::installation_text(other))
            : tr_ui("Used last by %1").arg(CardClaim::installation_text(other));
        return user;
    }
    return user;
}

bool is_phone_port(const PortInfo& port){
    switch (port.vendor){
    case 0x04E8:    //  Samsung
    case 0x18D1:    //  Google
    case 0x2717:    //  Xiaomi
    case 0x2A70:    //  OnePlus
    case 0x22D9:    //  Oppo, Realme
    case 0x22B8:    //  Motorola
    case 0x0FCE:    //  Sony
        return true;
    default:
        return false;
    }
}
bool phone_plugged_in(){
    if (keep_off_devices()){
        return false;
    }
    const std::vector<PortInfo> ports = find_ports();
    return std::any_of(ports.begin(), ports.end(), is_phone_port);
}
PortUser phone_port_user(const std::vector<InstanceInfo>& installations){
    PortUser user;
    const QString me = QString::fromStdString(current_instance());
    if (PhoneUsb::in_use()){
        user.open = true;
        user.here = true;
        user.text = this_installation_text(installations);
        return user;
    }
    //  Another one that uses it now, else the one that did last.
    const InstanceInfo* found = nullptr;
    for (const InstanceInfo& info : installations){
        if (info.phone_open && info.id != me){
            found = &info;
            user.open = true;
            break;
        }
        if (info.phone_used > (found == nullptr ? 0 : found->phone_used)){
            found = &info;
        }
    }
    if (found == nullptr){
        return user;
    }
    if (found->id == me){
        user.here = true;
        user.text = this_installation_text(installations);
        return user;
    }
    CardClaim::Holder other;
    other.held = true;
    other.installation = found->id;
    other.name = found->name;
    user.text = (user.open ? tr_ui("In use in %1") : tr_ui("Used last by %1")).arg(CardClaim::installation_text(other));
    return user;
}
PortUser port_user(const PortInfo& port, const std::vector<InstanceInfo>& installations){
    return is_phone_port(port) ? phone_port_user(installations) : board_port_user(port.name, installations);
}

QString setup_board_port(){
    if (setup_choices_off() || current_console_code() == "mgba"){
        return QString();
    }
    return pick_board_port(find_ports());
}
std::vector<PortInfo> find_ports(){
    std::vector<PortInfo> ports;
    const QList<QSerialPortInfo> list = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& info : list){
        //  macOS has every port twice: "cu.usbmodem101" to call out, and
        //  "tty.usbmodem101" that waits for a call. The list of the controller
        //  has only the first too.
        if (info.systemLocation().startsWith("/dev/tty.")){
            continue;
        }
        PortInfo port;
#ifdef Q_OS_WIN
        port.name = info.portName();
#else
        port.name = info.systemLocation();
#endif
        port.description = info.description();
        port.vendor = info.hasVendorIdentifier() ? (int)info.vendorIdentifier() : -1;
        port.product = info.hasProductIdentifier() ? (int)info.productIdentifier() : -1;
        port.chip = port.vendor < 0 ? QString() : port_chip(port.vendor, port.product);
        ports.push_back(port);
    }
    //  The ones with a known chip first, then by name.
    std::stable_sort(ports.begin(), ports.end(), [](const PortInfo& a, const PortInfo& b){
        if (a.chip.isEmpty() != b.chip.isEmpty()){
            return !a.chip.isEmpty();
        }
        return a.name < b.name;
    });
    return ports;
}



//  ---------------------------------------------------------------------
//  esptool
//  ---------------------------------------------------------------------

FlashTool find_flash_tool(const QString& app_folder){
    FlashTool tool;
#ifdef Q_OS_WIN
    const QString exe = "esptool.exe";
#else
    const QString exe = "esptool";
#endif
    //  The one that comes with the program (Tools/esptool, or one folder deeper).
    const QDir tools(QDir(app_folder).filePath("Tools"));
    QStringList candidates;
    candidates << tools.filePath("esptool/" + exe) << tools.filePath(exe);
    const QStringList subfolders = QDir(tools.filePath("esptool")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& sub : subfolders){
        candidates << tools.filePath("esptool/" + sub + "/" + exe);
    }
    for (const QString& candidate : candidates){
        if (QFileInfo(candidate).isFile()){
            tool.found = true;
            tool.program = candidate;
            tool.where = "esptool in the Tools folder";
            return tool;
        }
    }

    //  One of this computer.
    for (const char* name : {"esptool", "esptool.py"}){
        const QString path = QStandardPaths::findExecutable(name);
        if (!path.isEmpty()){
            tool.found = true;
            tool.program = path;
            tool.where = "esptool on this computer";
            return tool;
        }
    }
#ifdef Q_OS_MACOS
    //  An app that was opened in the Finder does not have the PATH of Terminal,
    //  so it does not see what Homebrew or pipx installed.
    {
        const QString path = QStandardPaths::findExecutable(
            "esptool", {"/opt/homebrew/bin", "/usr/local/bin", QDir::homePath() + "/.local/bin"}
        );
        if (!path.isEmpty()){
            tool.found = true;
            tool.program = path;
            tool.where = "esptool on this computer";
            return tool;
        }
    }
#endif

    //  Python with esptool installed (pip install esptool).
    for (const char* name : {"python3", "python", "py"}){
        const QString python = QStandardPaths::findExecutable(name);
        if (python.isEmpty()){
            continue;
        }
#ifdef Q_OS_MACOS
        //  The python3 of macOS itself is only a door to Apple's developer
        //  tools: without them, starting it asks to install them.
        if (python.startsWith("/usr/bin/") && !QFileInfo::exists("/Library/Developer/CommandLineTools/usr/bin/python3")){
            continue;
        }
#endif
        QProcess probe;
        probe.setProcessChannelMode(QProcess::MergedChannels);
        probe.start(python, QStringList() << "-m" << "esptool" << "version");
        if (!probe.waitForFinished(8000)){
            probe.kill();
            (void)probe.waitForFinished(1000);
            continue;
        }
        if (probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0){
            tool.found = true;
            tool.program = python;
            tool.prefix = QStringList() << "-m" << "esptool";
            tool.where = "esptool in Python";
            return tool;
        }
    }
    return tool;
}

int parse_flash_progress(const QString& line){
    if (line.contains("Hash of data verified")){
        return 100;
    }
    if (!line.contains("Writing at")){
        return -1;
    }
    static const QRegularExpression PERCENT("(\\d{1,3}(?:\\.\\d+)?)\\s*%");
    const QRegularExpressionMatch match = PERCENT.match(line);
    if (!match.hasMatch()){
        return -1;
    }
    return std::max(0, std::min(100, (int)match.captured(1).toDouble()));
}

QStringList flash_arguments(
    const FlashTool& tool, const QString& chip,
    const QString& port, const QString& file, int baud, bool underscore
){
    QStringList arguments = tool.prefix;
    arguments << "--chip" << chip;
    arguments << "--port" << port << "--baud" << QString::number(baud);
    arguments << (underscore ? "write_flash" : "write-flash") << "0x0" << file;
    return arguments;
}

QString parse_wrong_chip(const QString& log){
    //  esptool 5: "This chip is ESP32-S3, not ESP32. Wrong chip argument?"
    //  esptool 4: "This chip is ESP32-S3 not ESP32. Wrong --chip argument?"
    //  It may break a long line anywhere between two words.
    static const QRegularExpression WRONG("This\\s+chip\\s+is\\s+(ESP[\\w-]+),?\\s+not\\s+ESP");
    const QRegularExpressionMatch match = WRONG.match(log);
    return match.hasMatch() ? match.captured(1) : QString();
}

EspFlashJob::EspFlashJob(const FlashTool& tool, const QString& chip, const QString& port, const QString& file, int baud)
    : m_tool(tool)
    , m_chip(chip)
    , m_port(port)
    , m_file(file)
    , m_baud(baud)
{}

EspFlashJob::~EspFlashJob(){
    if (m_process != nullptr){
        m_process->disconnect();
        if (m_process->state() != QProcess::NotRunning){
            m_process->kill();
            m_process->waitForFinished(2000);
        }
    }
}

void EspFlashJob::start(){
    m_retried = false;
    m_done = false;
    m_ok = false;
    m_progress = 0;
    m_error_kind.clear();
    m_found_chip.clear();
    m_log.clear();
    m_status.clear();
    launch(false);
}

void EspFlashJob::launch(bool underscore){
    if (keep_off_board_port(m_port.toStdString())){
        m_status = "A test of AIPlaysAll does not use this board.";
        m_error_kind = "tool";
        m_running = false;
        m_done = true;
        m_ok = false;
        return;
    }
    if (m_process != nullptr){
        m_process->disconnect();
        m_process.release()->deleteLater();
    }
    m_process = std::make_unique<QProcess>();
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("PYTHONUNBUFFERED", "1");
    environment.insert("PYTHONIOENCODING", "utf-8");
    environment.insert("NO_COLOR", "1");
    m_process->setProcessEnvironment(environment);
    m_pending.clear();

    QProcess* process = m_process.get();
    QObject::connect(process, &QProcess::readyReadStandardOutput, process, [this]{
        read_output();
    });
    QObject::connect(process, &QProcess::finished, process, [this](int code, QProcess::ExitStatus status){
        finished(code, status == QProcess::CrashExit);
    });
    QObject::connect(process, &QProcess::errorOccurred, process, [this](QProcess::ProcessError error){
        if (error == QProcess::FailedToStart){
            m_status = m_process->errorString();
            m_error_kind = "tool";
            m_running = false;
            m_done = true;
            m_ok = false;
        }
    });
    m_running = true;
    m_status = "Connecting";
    process->start(m_tool.program, flash_arguments(m_tool, m_chip, m_port, m_file, m_baud, underscore));
}

void EspFlashJob::cancel(){
    if (m_process != nullptr && m_process->state() != QProcess::NotRunning){
        m_process->disconnect();
        m_process->kill();
        m_process->waitForFinished(2000);
    }
    m_running = false;
    m_done = true;
    m_ok = false;
    m_error_kind = "cancelled";
}

void EspFlashJob::read_output(){
    m_pending += QString::fromUtf8(m_process->readAllStandardOutput());
    //  esptool redraws its progress on one line with \r.
    static const QRegularExpression BREAK("[\\r\\n]");
    const QStringList parts = m_pending.split(BREAK);
    m_pending = parts.last();
    for (int c = 0; c + 1 < parts.size(); c++){
        const QString line = parts[c].trimmed();
        if (line.isEmpty()){
            continue;
        }
        m_log << line;
        while (m_log.size() > 300){
            m_log.removeFirst();
        }
        const int percent = parse_flash_progress(line);
        if (percent >= 0){
            m_progress = std::max(m_progress, percent / 100.0);
        }
        m_status = line.left(120);
    }
}

void EspFlashJob::finished(int code, bool crashed){
    read_output();
    if (!m_pending.trimmed().isEmpty()){
        m_log << m_pending.trimmed();
        m_status = m_pending.trimmed().left(120);
        m_pending.clear();
    }
    const QString all = m_log.join("\n");

    //  An esptool of before the hyphens: the same command with an underscore.
    if (code != 0 && !m_retried && (all.contains("invalid choice") || all.contains("write-flash"))){
        m_retried = true;
        m_log.clear();
        launch(true);
        return;
    }

    m_running = false;
    m_done = true;
    m_ok = code == 0 && !crashed;
    if (m_ok){
        m_progress = 1.0;
        return;
    }
    m_found_chip = parse_wrong_chip(all);
    if (!m_found_chip.isEmpty()){
        m_error_kind = "chip";
    }else if (all.contains("No module named esptool")){
        m_error_kind = "tool";
    }else if (
        all.contains("could not open port", Qt::CaseInsensitive) ||
        all.contains("Access is denied", Qt::CaseInsensitive) ||
        all.contains("PermissionError") ||
        all.contains("FileNotFoundError") ||
        all.contains("Could not configure port", Qt::CaseInsensitive)
    ){
        m_error_kind = "port";
    }else if (
        all.contains("Failed to connect", Qt::CaseInsensitive) ||
        all.contains("No serial data received", Qt::CaseInsensitive) ||
        all.contains("Wrong boot mode", Qt::CaseInsensitive) ||
        all.contains("Timed out waiting for packet", Qt::CaseInsensitive)
    ){
        m_error_kind = "connect";
    }else{
        m_error_kind = "other";
    }
}



//  ---------------------------------------------------------------------
//  Looking at the computer
//  ---------------------------------------------------------------------

namespace{

struct ToolCache{
    std::mutex lock;
    bool wanted = false;
    bool checked = false;
    FlashTool tool;
};

}

HardwareProbe::HardwareProbe(const QString& app_folder, Scan scan, bool drivers)
    : m_app_folder(app_folder)
    , m_scan(std::move(scan))
    , m_shared(std::make_shared<Shared>())
{
    if (!m_scan){
        std::shared_ptr<ToolCache> cache = std::make_shared<ToolCache>();
        const QString folder = app_folder;
        m_scan = [cache, folder, drivers]{
            HardwareState state;
            state.drives = find_pico_drives();
            state.ports = find_ports();
            //  The tool is looked for from the second look on: the drives and the
            //  ports are not kept waiting for Python. So are the boards without a
            //  driver: the page takes the first look itself, on the screen.
            bool first = false;
            bool look = false;
            {
                std::lock_guard<std::mutex> lock(cache->lock);
                if (!cache->wanted){
                    cache->wanted = true;
                    first = true;
                }else if (!cache->checked){
                    look = true;
                }
            }
            if (look){
                const FlashTool tool = find_flash_tool(folder);
                std::lock_guard<std::mutex> lock(cache->lock);
                cache->tool = tool;
                cache->checked = true;
            }
            if (drivers && !first){
                state.no_driver = missing_drivers(find_usb_boards());
            }
            {
                std::lock_guard<std::mutex> lock(cache->lock);
                state.tool = cache->tool;
                state.tool_checked = cache->checked;
            }
            return state;
        };
    }
}

HardwareProbe::~HardwareProbe() = default;

void HardwareProbe::step(double dt, bool synchronous){
    m_since += dt;
    if (m_since < 1.0){
        return;
    }
    if (synchronous){
        m_since = 0;
        HardwareState state = m_scan();
        std::lock_guard<std::mutex> lock(m_shared->lock);
        m_shared->state = std::move(state);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_shared->lock);
        if (m_shared->running){
            return;
        }
        m_shared->running = true;
    }
    m_since = 0;
    std::shared_ptr<Shared> shared = m_shared;
    Scan scan = m_scan;
    PoolThread([shared, scan]{
        HardwareState state = scan();
        std::lock_guard<std::mutex> lock(shared->lock);
        shared->state = std::move(state);
        shared->running = false;
    }).detach();
}

HardwareState HardwareProbe::state() const{
    std::lock_guard<std::mutex> lock(m_shared->lock);
    return m_shared->state;
}

void HardwareProbe::refresh(){
    m_since = 100;
}

bool open_device_manager(){
#ifdef Q_OS_WIN
    //  Not mmc.exe itself: it asks for the rights of an administrator, and a program that is started directly (CreateProcess)
    //  then fails without a word. control.exe starts it the way Explorer does, and Windows asks when it has to.
    if (QProcess::startDetached("control.exe", QStringList() << "/name" << "Microsoft.DeviceManager")){
        return true;
    }
    const QString msc = QDir(qEnvironmentVariable("SystemRoot", "C:\\Windows")).filePath("System32/devmgmt.msc");
    return QDesktopServices::openUrl(QUrl::fromLocalFile(msc));
#else
    return false;
#endif
}



}
}
