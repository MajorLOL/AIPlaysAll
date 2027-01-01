/*  AIPlaysAll Disk Clean-up: what the program leaves on the disk, and what goes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <cstdio>
#include <mutex>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QObject>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QThreadPool>
#include <QTimer>
#include "Common/Cpp/Color.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_DiskCleanup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{



namespace{

constexpr int64_t DAY_MSEC = 24ll * 60 * 60 * 1000;

//  What the last clean-up of this installation did, for the report.
std::mutex& last_lock(){
    static std::mutex lock;
    return lock;
}
QString& last_summary(){
    static QString text;
    return text;
}

QString with_slash(QString path){
    path = QDir::fromNativeSeparators(path);
    if (!path.isEmpty() && !path.endsWith('/')){
        path += '/';
    }
    return path;
}

bool older_than(const QFileInfo& info, int64_t cutoff){
    return info.lastModified().toMSecsSinceEpoch() < cutoff;
}

void remove_file(const QFileInfo& info, DiskCleanupKind& kind, DiskCleanupResult& result){
    const int64_t size = info.size();
    if (QFile::remove(info.absoluteFilePath())){
        kind.files++;
        kind.bytes += size;
    }else{
        result.failed++;
    }
}

//  The files right in the folder of `kind` (not deeper) whose name matches.
void clean_files(
    const QString& base, DiskCleanupKind& kind, const QRegularExpression& name, int64_t cutoff,
    DiskCleanupResult& result
){
    const QDir dir(base + kind.folder);
    if (!dir.exists()){
        return;
    }
    for (const QFileInfo& info : dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot)){
        if (name.match(info.fileName()).hasMatch() && older_than(info, cutoff)){
            remove_file(info, kind, result);
        }
    }
}

//  The folders right in the folder of `kind` whose name matches: whole, and
//  only when nothing in them is newer than the cutoff.
void clean_folders(
    const QString& base, DiskCleanupKind& kind, const QRegularExpression& name, int64_t cutoff,
    DiskCleanupResult& result
){
    const QDir dir(base + kind.folder);
    if (!dir.exists()){
        return;
    }
    for (const QFileInfo& folder : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)){
        if (!name.match(folder.fileName()).hasMatch() || folder.isSymLink()){
            continue;
        }
        bool fresh = false;
        int files = 0;
        int64_t bytes = 0;
        QDirIterator it(folder.absoluteFilePath(), QDir::Files | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
        while (it.hasNext()){
            it.next();
            const QFileInfo info = it.fileInfo();
            if (!older_than(info, cutoff)){
                fresh = true;
                break;
            }
            files++;
            bytes += info.size();
        }
        //  An empty folder: by its own time.
        if (fresh || (files == 0 && !older_than(folder, cutoff))){
            continue;
        }
        if (QDir(folder.absoluteFilePath()).removeRecursively()){
            kind.files += files;
            kind.bytes += bytes;
        }else{
            result.failed++;
        }
    }
}

QRegularExpression exact(const QString& pattern){
    return QRegularExpression("^(?:" + pattern + ")$", QRegularExpression::CaseInsensitiveOption);
}

//  The folders the report lists, with what is in them.
struct Place{
    const char* folder;
    const char* name;
};
const Place PLACES[] = {
    {"PokemonGo/sight/",                "Pokemon GO sight diary (pictures)"},
    {"PokemonGo/pictures/",             "Pokemon GO bot pictures"},
    {"ErrorDumps/",                     "error pictures"},
    {"DebugDumps/",                     "debug pictures"},
    {"ErrorReportsLocal/",              "error reports (with a video each)"},
    {"Screenshots/",                    "screenshots, Auto Story pictures, shiny clips"},
    {"Debug/",                          "crash reports and test log zips"},
    {"Updates/",                        "downloaded updates"},
};

void folder_size(const QString& path, int& files, int64_t& bytes){
    QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
    while (it.hasNext()){
        it.next();
        files++;
        bytes += it.fileInfo().size();
    }
}

std::atomic<bool>& cleaning(){
    static std::atomic<bool> busy{false};
    return busy;
}

void clean_now(){
    if (cleaning().exchange(true)){
        return;
    }
    const QString base = with_slash(QString::fromStdString(RUNTIME_BASE_PATH()));
    const DiskCleanupResult result = clean_old_files(base, QDateTime::currentMSecsSinceEpoch());
    const QString when = QDateTime::currentDateTime().toString("d MMM yyyy HH:mm");
    {
        std::lock_guard<std::mutex> lg(last_lock());
        last_summary() = when + ": " + result.summary();
    }
    global_logger_tagged().log(
        "Disk clean-up: " + result.summary().toStdString(),
        result.failed > 0 ? COLOR_ORANGE : COLOR_BLUE
    );
    cleaning().store(false);
}

}



QString disk_size_text(int64_t bytes){
    char text[32];
    if (bytes >= 1024ll * 1024 * 1024){
        std::snprintf(text, sizeof(text), "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    }else if (bytes >= 1024ll * 1024){
        std::snprintf(text, sizeof(text), "%.0f MB", (double)bytes / (1024.0 * 1024.0));
    }else{
        std::snprintf(text, sizeof(text), "%lld KB", (long long)((bytes + 1023) / 1024));
    }
    return text;
}

QString DiskCleanupResult::summary(int days) const{
    QString text;
    if (files == 0){
        text = "nothing older than " + QString::number(days) + " days to remove";
    }else{
        text = "removed " + QString::number(files) + (files == 1 ? " file (" : " files (") + disk_size_text(bytes) +
            ") older than " + QString::number(days) + " days:";
        bool first = true;
        for (const DiskCleanupKind& kind : kinds){
            if (kind.files == 0){
                continue;
            }
            text += (first ? " " : ", ") + QString::number(kind.files) + " " + kind.name + " (" + disk_size_text(kind.bytes) + ")";
            first = false;
        }
    }
    if (failed > 0){
        text += "; " + QString::number(failed) + " could not be removed (in use or read-only)";
    }
    return text;
}


DiskCleanupResult clean_old_files(const QString& base_folder, int64_t now_msec, int days){
    DiskCleanupResult result;
    const QString base = with_slash(base_folder);
    if (base.isEmpty() || !QDir(base).exists() || days < 1){
        return result;
    }
    const int64_t cutoff = now_msec - (int64_t)days * DAY_MSEC;
    const QRegularExpression any(".*");
    const QRegularExpression picture(".*\\.(png|jpg|jpeg|bmp)", QRegularExpression::CaseInsensitiveOption);

    auto kind = [&](const char* name, const char* folder) -> DiskCleanupKind&{
        result.kinds.push_back(DiskCleanupKind{name, folder});
        return result.kinds.back();
    };
    result.kinds.reserve(12);

    //  The sight diary of Pokemon GO: a folder of pictures for each day
    //  (yyyyMMdd/). Its yyyyMMdd.jsonl (small, the numbers) stays.
    clean_folders(base, kind("sight pictures", "PokemonGo/sight/"), exact("\\d{8}"), cutoff, result);
    //  The pictures the GO bot keeps (g_stuck.png ...). Its JSON files, the
    //  models and pvpoke/ are one folder up or in their own: they stay.
    clean_files(base, kind("GO bot pictures", "PokemonGo/pictures/"), picture, cutoff, result);
    clean_files(base, kind("error pictures", "ErrorDumps/"), any, cutoff, result);
    clean_files(base, kind("debug pictures", "DebugDumps/"), any, cutoff, result);
    //  Pokemon Automation's error reports that were not sent: a folder each.
    clean_folders(base, kind("error reports", "ErrorReportsLocal/"), any, cutoff, result);
    //  Only the failures: saves/ holds the picture of each save of the story.
    clean_files(base, kind("pictures of failed Auto Story steps", "Screenshots/AutoStory/failures/"), picture, cutoff, result);
    //  The pictures of every reset of a shiny hunt: a folder a run, with a page
    //  that shows them (AIPlaysAll_ResetPictures.h).
    clean_folders(base, kind("reset pictures", "Screenshots/ResetPictures/"), any, cutoff, result);
    clean_folders(base, kind("crash reports", "Debug/"), exact("Crash-.*"), cutoff, result);
    clean_files(base, kind("test log zips", "Debug/"), exact("AIPlaysAll-testlog-.*\\.zip"), cutoff, result);
    //  The logs that were rotated at 50 MB: <name>-yyyyMMdd-<time>.log. The
    //  log in use (<name>.log) has no date in its name.
    clean_files(base, kind("old logs", ""), exact(".+-\\d{8}-\\d{6,}\\.log"), cutoff, result);

    for (const DiskCleanupKind& k : result.kinds){
        result.files += k.files;
        result.bytes += k.bytes;
    }
    return result;
}


std::vector<DiskFolderSize> disk_folder_sizes(const QString& base_folder){
    std::vector<DiskFolderSize> out;
    const QString base = with_slash(base_folder);
    if (base.isEmpty() || !QDir(base).exists()){
        return out;
    }
    for (const Place& place : PLACES){
        const QString path = base + place.folder;
        if (!QDir(path).exists()){
            continue;
        }
        DiskFolderSize size{place.folder, place.name};
        folder_size(path, size.files, size.bytes);
        out.push_back(size);
    }
    //  The logs next to the program.
    DiskFolderSize logs{"", "logs (*.log)"};
    for (const QFileInfo& info : QDir(base).entryInfoList({"*.log"}, QDir::Files)){
        logs.files++;
        logs.bytes += info.size();
    }
    out.push_back(logs);
    return out;
}


QStringList disk_report_lines(){
    QStringList out;
    const QString base = with_slash(QString::fromStdString(RUNTIME_BASE_PATH()));
    out << "## Disk";
    const QStorageInfo storage(base);
    if (storage.isValid() && storage.isReady()){
        out << "Free on the disk of the program (" + QDir::toNativeSeparators(storage.rootPath()) + "): " +
            disk_size_text(storage.bytesAvailable()) + " of " + disk_size_text(storage.bytesTotal()) + ".";
    }
    int64_t total = 0;
    QStringList lines;
    for (const DiskFolderSize& size : disk_folder_sizes(base)){
        if (size.files == 0){
            continue;
        }
        total += size.bytes;
        lines << "- " + (size.folder.isEmpty() ? QString("(next to the program)") : size.folder) + ": " +
            disk_size_text(size.bytes) + " in " + QLocale::c().toString(size.files) + " files, " + size.name;
    }
    out << "What this installation keeps: " + disk_size_text(total) + " (pictures, reports and old logs older than " +
        QString::number(DISK_CLEANUP_DAYS) + " days go at the start and once a day):";
    out << lines;
    QString last;
    {
        std::lock_guard<std::mutex> lg(last_lock());
        last = last_summary();
    }
    out << "Last clean-up: " + (last.isEmpty() ? QString("none yet since the start (it runs a few minutes after it).") : last);
    return out;
}


void start_disk_cleanup_at_start(QObject* owner){
    if (owner == nullptr || is_test_run()){
        return;
    }
    auto run = []{
        QThreadPool::globalInstance()->start([]{
            clean_now();
        });
    };
    //  Not while the program starts up: a few minutes later.
    QTimer::singleShot(3 * 60 * 1000, owner, run);
    QTimer* daily = new QTimer(owner);
    daily->setInterval(24 * 60 * 60 * 1000);
    QObject::connect(daily, &QTimer::timeout, owner, run);
    daily->start();
}



//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

namespace{

bool write_aged(const QString& path, const QByteArray& bytes, int64_t time_msec){
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        return false;
    }
    if (file.write(bytes) != bytes.size()){
        return false;
    }
    //  Written out first: a write at the close would give it the time of now.
    if (!file.flush()){
        return false;
    }
    return file.setFileTime(QDateTime::fromMSecsSinceEpoch(time_msec), QFileDevice::FileModificationTime);
}

}

int check_disk_cleanup(const QString& out, Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Disk clean-up test: FAILED: ") + what, COLOR_RED);
        }
    };

    const QString T = with_slash(QDir(out).absoluteFilePath("disk-cleanup"));
    QDir(T).removeRecursively();
    const int64_t now = QDateTime::currentMSecsSinceEpoch();
    const int64_t old = now - 20 * DAY_MSEC;
    const int64_t recent = now - 1 * DAY_MSEC;
    const QByteArray data(1000, 'x');

    //  What goes (old).
    const QStringList gone{
        "PokemonGo/sight/20261101/010000_000_1.jpg",
        "PokemonGo/sight/20261101/010001_000_2.jpg",
        "PokemonGo/pictures/g_stuck.png",
        "ErrorDumps/20261101-010000-AIPlaysAll-PlayerDoesNotMove.png",
        "DebugDumps/dump.png",
        "ErrorReportsLocal/20261101-010000/Video.mp4",
        "ErrorReportsLocal/20261101-010000/Report.json",
        "Screenshots/AutoStory/failures/20261101-010000_C2_02_MT_MOON.jpg",
        "Screenshots/ResetPictures/FRLG-GiftReset-20261101-010000/000001.jpg",
        "Debug/Crash-20261101-010000/Crash.md",
        "Debug/AIPlaysAll-testlog-20261101-010000.zip",
        "AIPlaysAll-20261101-010000123456.log",
    };
    //  What stays although it is old: not the program's leftovers.
    const QStringList kept_old{
        "UserSettings/AIPlaysAll-Settings.json",
        "UserSettings/PokemonFRLG-AutoStory-Save.txt",
        "Screenshots/AutoStory/saves/C2_02_MT_MOON.jpg",
        "Screenshots/my-own-picture.png",
        "Screenshots/ShinyClips/shiny.mp4",
        "PokemonGo/gamebot_daily.json",
        "PokemonGo/models/model.onnx",
        "PokemonGo/sight/20261101.jsonl",
        "PokemonGo/sight/bars.json",
        "PokemonGo/pictures/notes.json",
        "Debug/notes.txt",
        "Resources/PokemonFRLG/picture.png",
        "AIPlaysAll.log",
        "AIPlaysAll-Installations.log",
    };
    //  What stays because it is new, or shares its folder with something new.
    const QStringList kept_new{
        "PokemonGo/sight/20261211/010000_000_1.jpg",
        "PokemonGo/pictures/g_ring_1.png",
        "ErrorDumps/20261211-010000-AIPlaysAll-PlayerDoesNotMove.png",
        "ErrorReportsLocal/20261211-010000/Video.mp4",
        "Screenshots/ResetPictures/FRLG-GiftReset-20261211-010000/000001.jpg",
        "Debug/Crash-20261211-010000/Crash.md",
        "AIPlaysAll-20261211-010000123456.log",
    };
    bool written = true;
    for (const QString& file : gone){
        written = write_aged(T + file, data, old) && written;
    }
    for (const QString& file : kept_old){
        written = write_aged(T + file, data, old) && written;
    }
    for (const QString& file : kept_new){
        written = write_aged(T + file, data, recent) && written;
    }
    //  A folder of a report with one old and one new file stays whole.
    written = write_aged(T + "ErrorReportsLocal/20261210-010000/Video.mp4", data, old) && written;
    written = write_aged(T + "ErrorReportsLocal/20261210-010000/Report.json", data, recent) && written;
    check(written, "the files of the test are written with their times");

    const std::vector<DiskFolderSize> before = disk_folder_sizes(T);
    bool sight_listed = false;
    for (const DiskFolderSize& size : before){
        sight_listed = sight_listed || (size.folder == "PokemonGo/sight/" && size.files == 5 && size.bytes == 5000);
    }
    check(sight_listed, "the report counts the folder of the sight diary");

    const DiskCleanupResult result = clean_old_files(T, now);
    bool all_gone = true;
    for (const QString& file : gone){
        if (QFileInfo::exists(T + file)){
            all_gone = false;
            logger.log("Disk clean-up test: still there: " + file.toStdString(), COLOR_RED);
        }
    }
    check(all_gone, "every old leftover of the program is removed");
    check(!QFileInfo::exists(T + "PokemonGo/sight/20261101") && !QFileInfo::exists(T + "ErrorReportsLocal/20261101-010000") &&
          !QFileInfo::exists(T + "Debug/Crash-20261101-010000"), "with their folders");
    bool all_kept = true;
    for (const QString& file : kept_old + kept_new){
        if (!QFileInfo::exists(T + file)){
            all_kept = false;
            logger.log("Disk clean-up test: removed but should stay: " + file.toStdString(), COLOR_RED);
        }
    }
    check(all_kept, "settings, saves, models, the GO bot's files, own screenshots, the log in use and everything new stay");
    check(QFileInfo::exists(T + "ErrorReportsLocal/20261210-010000/Video.mp4"), "a report with a new file in it stays whole");
    check(result.files == (int)gone.size() && result.bytes == (int64_t)gone.size() * 1000 && result.failed == 0,
          "the result counts what was removed");
    check(result.summary().startsWith("removed 12 files (12 KB) older than 14 days: 2 sight pictures"),
          "the log line says what was removed");

    const DiskCleanupResult again = clean_old_files(T, now);
    check(again.files == 0 && again.summary() == "nothing older than 14 days to remove", "a second time there is nothing to remove");
    check(clean_old_files(T + "not-there/", now).files == 0, "a folder that is not there is no problem");

    check(disk_size_text(5000) == "5 KB" && disk_size_text(340ll * 1024 * 1024) == "340 MB" &&
          disk_size_text(1288490189ll) == "1.2 GB", "sizes are written as KB, MB and GB");
    check(disk_report_lines().value(0) == "## Disk", "the report has its block");

    QDir(T).removeRecursively();
    logger.log(
        "Disk clean-up test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}



}
}
