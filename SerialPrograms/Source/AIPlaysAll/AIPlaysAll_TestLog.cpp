/*  AIPlaysAll Test Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QRect>
#include <QRegularExpression>
#include <QSaveFile>
#include "miniz-3.1.2/miniz.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "AIPlaysAll_ErrorHelp.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_RunHealth.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_DiskCleanup.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_TestLog.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  What goes in at most: a tester sends it in a chat, a forum or a GitHub
//  issue ("Report on GitHub", AIPlaysAll_BugReport.h), where 25 MB is the
//  limit for a file; the pictures are already compressed, and the end of the
//  log (2 MB of text) shrinks to a few hundred KB.
constexpr int MAX_FILES = 60;
constexpr qint64 MAX_FILE_BYTES = 12LL * 1024 * 1024;
constexpr qint64 MAX_TOTAL_BYTES = 22LL * 1024 * 1024;
//  The videos of the error reports get the room that is left. One is up to
//  about 7 MB as Stream History is set at first (30 seconds of 720p, 2
//  pictures a second, and Windows is asked for one bit a pixel); more
//  pictures a second or larger ones take that much more. The newest shows the
//  error the program stopped on: it may fill the zip up to MAX_TOTAL_BYTES.
//  An older one is only taken while the zip stays under what most chats take.
constexpr qint64 MAX_CHAT_BYTES = 10LL * 1024 * 1024;
//  A zip that a person makes with the button has no error that the program
//  stopped on: it stays under what most chats take as a whole. This is kept
//  free in it for the log and the report (the last 2 MB of the log are about
//  250 KB in the zip).
constexpr qint64 TEXT_ROOM_BYTES = 1024LL * 1024;
//  Kept free next to the videos for what is written after them: the head of
//  report.md (the report itself is counted) and the zip's own list of files.
constexpr qint64 HEAD_BYTES = 256LL * 1024;
//  The end of the log file: what led up to the stop, also when the log of
//  the screen has lost its first lines (it keeps 3000).
constexpr qint64 LOG_TAIL_BYTES = 2LL * 1024 * 1024;
//  With no run to go by: the pictures of the last two hours.
constexpr qint64 DEFAULT_WINDOW_MSEC = 2LL * 60 * 60 * 1000;

struct Found{
    QString path;
    QString zip_name;
    qint64 size = 0;
    qint64 msec = 0;
    bool picture = false;
};

bool is_picture(const QString& suffix){
    return suffix == "png" || suffix == "jpg" || suffix == "jpeg" || suffix == "bmp";
}

//  A name in the zip as plain letters: the names come from the program and
//  the time, but an odd one should not make the zip unreadable.
QString zip_safe(const QString& name){
    QString out;
    for (const QChar c : name){
        const ushort u = c.unicode();
        const bool plain = (u >= '0' && u <= '9') || (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') ||
            u == '-' || u == '_' || u == '.' || u == '/';
        out += plain ? c : QChar('_');
    }
    return out;
}

//  The files of "folder" (and below it when "deep") with one of the
//  endings, changed at "since" or later, of at most "max_bytes".
void collect(
    const QString& folder, const QString& prefix, const QStringList& suffixes, bool deep,
    qint64 since, std::vector<Found>& out, qint64 max_bytes = MAX_FILE_BYTES
){
    if (!QFileInfo(folder).isDir()){
        return;
    }
    QDirIterator it(folder, QDir::Files, deep ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    const QDir root(folder);
    while (it.hasNext()){
        const QFileInfo info(it.next());
        const QString suffix = info.suffix().toLower();
        if (!suffixes.contains(suffix)){
            continue;
        }
        const qint64 msec = info.lastModified().toMSecsSinceEpoch();
        if (msec < since || info.size() > max_bytes){
            continue;
        }
        Found found;
        found.path = info.absoluteFilePath();
        found.zip_name = zip_safe(prefix + root.relativeFilePath(info.absoluteFilePath()));
        found.size = info.size();
        found.msec = msec;
        found.picture = is_picture(suffix);
        out.push_back(std::move(found));
    }
}

//  ---- The pictures of the Pokemon GO bot. A tester puts the zip in a public
//  issue or a chat: no name of a player goes with it.

constexpr const char* GO_PICTURES = "pictures/PokemonGo/";

//  Is this a picture of a screen that is there to show names: the friend list,
//  a friend or a gift, the group of the Weekly Challenge, the search for an
//  opponent? It stays on the computer.
bool shows_players(const Found& file){
    if (!file.picture || !file.zip_name.startsWith(GO_PICTURES)){
        return false;
    }
    const QString name = file.zip_name.section('/', -1);
    for (const char* start : {"g_gift", "g_friend", "g_add_friend", "g_postcard", "g_pin_", "g_send_", "g_group_screen", "g_battle_wait"}){
        if (name.startsWith(start)){
            return true;
        }
    }
    return false;
}

//  The map has the name of the account at the bottom left, under the portrait
//  of the trainer. Which of the pictures show the map is not known here, so
//  all of them get a bar over that corner.
QRect account_name_corner(const QSize& size){
    const int height = size.height() * 8 / 100 + 1;
    return QRect(0, size.height() - height, size.width() * 40 / 100 + 1, height);
}

//  Nothing: it cannot be read as a picture, so what it shows is not known.
std::optional<QByteArray> without_account_name(const QByteArray& data, const QString& zip_name){
    QImage image = QImage::fromData(data);
    if (image.isNull()){
        return std::nullopt;
    }
    if (image.format() != QImage::Format_ARGB32){
        image = image.convertToFormat(QImage::Format_RGB32);
    }
    {
        QPainter painter(&image);
        painter.fillRect(account_name_corner(image.size()), QColor(40, 40, 40));
    }
    const QString suffix = zip_name.section('.', -1).toLower();
    const bool jpeg = suffix == "jpg" || suffix == "jpeg";
    QByteArray out;
    QBuffer buffer(&out);
    //  (80 for a PNG: fast rather than small, as OpenCV writes them)
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, jpeg ? "JPG" : suffix == "bmp" ? "BMP" : "PNG", jpeg ? 92 : 80)){
        return std::nullopt;
    }
    return out;
}

QString with_slash(const QString& folder){
    return folder.endsWith('/') || folder.endsWith('\\') ? folder : folder + "/";
}

QString megabytes(qint64 bytes){
    return QString::number((double)bytes / (1024 * 1024), 'f', 1) + " MB";
}

QString own_log_file(){
    //  The same name as the file logger's (Main.cpp, global_file_logger()).
    return QString::fromStdString(USER_FILE_PATH()) +
        QFileInfo(QCoreApplication::applicationFilePath()).completeBaseName() +
        (is_overview_process() ? "-Installations" : "") + ".log";
}

//  The last "bytes" of a file, from the start of a line. Empty: no file, or
//  it cannot be read (the logger may hold it).
QByteArray tail_of(const QString& path, qint64 bytes){
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly)){
        return QByteArray();
    }
    const qint64 size = file.size();
    const qint64 start = std::max<qint64>(0, size - bytes);
    if (start > 0 && !file.seek(start)){
        return QByteArray();
    }
    QByteArray data = file.read(size - start);
    if (start > 0){
        const qsizetype line = data.indexOf('\n');
        data = line < 0 ? QByteArray() : data.mid(line + 1);
    }
    return data;
}

class ZipWriter{
public:
    ZipWriter(){
        memset(&m_zip, 0, sizeof(m_zip));
        m_ok = mz_zip_writer_init_heap(&m_zip, 0, 1024 * 1024) != 0;
    }
    ~ZipWriter(){
        if (m_ok){
            mz_zip_writer_end(&m_zip);
        }
    }
    ZipWriter(const ZipWriter&) = delete;
    void operator=(const ZipWriter&) = delete;

    bool ok() const{
        return m_ok;
    }
    //  How large it is so far.
    qint64 size(){
        return m_ok ? (qint64)mz_zip_get_archive_size(&m_zip) : 0;
    }
    //  Pictures and videos are stored as they are (they are compressed
    //  already); text is compressed.
    bool add(const QString& name, const QByteArray& data, bool compress){
        if (!m_ok){
            return false;
        }
        const QByteArray utf8 = name.toUtf8();
        return mz_zip_writer_add_mem(
            &m_zip, utf8.constData(), data.constData(), (size_t)data.size(),
            compress ? (mz_uint)MZ_DEFAULT_LEVEL : (mz_uint)MZ_NO_COMPRESSION
        ) != 0;
    }
    bool finish(QByteArray& out){
        if (!m_ok){
            return false;
        }
        void* buffer = nullptr;
        size_t size = 0;
        if (!mz_zip_writer_finalize_heap_archive(&m_zip, &buffer, &size)){
            return false;
        }
        out = QByteArray((const char*)buffer, (qsizetype)size);
        mz_free(buffer);
        return true;
    }

private:
    mz_zip_archive m_zip;
    bool m_ok = false;
};

}



QString last_save_line(const QStringList& lines){
    const auto I = QRegularExpression::CaseInsensitiveOption;
    static const std::vector<QRegularExpression> TIERS{
        QRegularExpression("The last save of this run", I),
        QRegularExpression("Saved\\. To go on from this save", I),
        QRegularExpression("checkpoint", I),
        QRegularExpression("\\bsaved\\b", I),
    };
    for (const QRegularExpression& tier : TIERS){
        for (qsizetype c = lines.size(); c-- > 0;){
            if (tier.match(lines[c]).hasMatch()){
                return lines[c].trimmed();
            }
        }
    }
    return QString();
}


bool is_finished_mp4(const QByteArray& data){
    //  An .mp4 is a row of boxes: the size (4 bytes, the highest first), the
    //  name (4 letters), what is in it.
    const auto number = [&](qsizetype at, int bytes){
        uint64_t value = 0;
        for (int c = 0; c < bytes; c++){
            value = (value << 8) | (unsigned char)data[at + c];
        }
        return value;
    };
    qsizetype at = 0;
    while (data.size() - at >= 8){
        uint64_t size = number(at, 4);
        uint64_t head = 8;
        if (size == 1){
            //  Over 4 GB, or written as if: the size is in the next 8 bytes.
            if (data.size() - at < 16){
                return false;
            }
            size = number(at + 8, 8);
            head = 16;
        }
        //  Not all there; or 0: the size of the pictures is filled in when
        //  the video is closed.
        if (size < head || size > (uint64_t)(data.size() - at)){
            return false;
        }
        if (memcmp(data.constData() + at + 4, "moov", 4) == 0){
            return true;
        }
        at += (qsizetype)size;
    }
    return false;
}


TestLogResult make_test_log(const TestLogRequest& request){
    TestLogResult result;
    const bool by_hand = request.error.isEmpty();
    const qint64 most_bytes = by_hand ? MAX_CHAT_BYTES : MAX_TOTAL_BYTES;
    const qint64 most_files_bytes = by_hand ? MAX_CHAT_BYTES - TEXT_ROOM_BYTES : MAX_TOTAL_BYTES;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 since = request.since_msec > 0 ? request.since_msec : now - DEFAULT_WINDOW_MSEC;
    //  A picture is saved just before the log says the program stopped; the
    //  clock of a file may be a little off from the clock of the log.
    const qint64 from = since - 5000;

    //  ---- the pictures and error reports of this run
    const QString base = with_slash(request.base_folder.isEmpty()
        ? QString::fromStdString(RUNTIME_BASE_PATH())
        : request.base_folder);
    const QStringList pictures{"png", "jpg", "jpeg", "bmp"};
    const QStringList dumps{"png", "jpg", "jpeg", "bmp", "txt", "json"};
    const QStringList reports{"png", "jpg", "jpeg", "bmp", "txt", "json", "log"};
    std::vector<Found> found;
    collect(base + "ErrorDumps", "pictures/ErrorDumps/", dumps, false, from, found);
    collect(base + "Screenshots/AutoStory/failures", "pictures/AutoStory-failures/", pictures, false, from, found);
    collect(base + "ErrorReportsLocal", "ErrorReports/", reports, true, from, found);
    //  The Pokemon GO bot of the phone: the pictures it keeps (g_stuck.png
    //  and the others) and what it knows of the day (gamebot_daily.json,
    //  battle_done.json ...), when they changed in this run.
    const QString user = with_slash(!request.user_folder.isEmpty() ? request.user_folder
        : !request.base_folder.isEmpty() ? request.base_folder
        : QString::fromStdString(USER_FILE_PATH()));
    collect(user + "PokemonGo/pictures", "pictures/PokemonGo/", pictures, false, from, found);
    collect(user + "PokemonGo", "PokemonGo/", {"json"}, false, from, found);
    int names_left_out = 0;
    for (auto it = found.begin(); it != found.end();){
        if (shows_players(*it)){
            names_left_out++;
            it = found.erase(it);
        }else{
            ++it;
        }
    }
    //  A crash report of this run (Debug/Crash-<time>/, next to the program).
    const QStringList crash{"md", "txt", "log", "json", "dmp"};
    QStringList debug_folders{QFileInfo(base + "Debug").absoluteFilePath()};
    if (!request.out_folder.isEmpty() && !debug_folders.contains(QFileInfo(request.out_folder).absoluteFilePath())){
        debug_folders << QFileInfo(request.out_folder).absoluteFilePath();
    }
    for (const QString& folder : debug_folders){
        const QDir debug(folder);
        for (const QString& name : debug.entryList({"Crash-*"}, QDir::Dirs | QDir::NoDotAndDotDot)){
            collect(debug.filePath(name), "Crash/" + name + "/", crash, true, from, found);
        }
    }
    for (const QString& folder : request.extra_folders){
        collect(folder, QFileInfo(folder).fileName() + "/", crash + reports, true, 0, found);
    }
    //  The video of the last seconds before an error, next to its report. Of
    //  any size: one that has no room is named in report.md.
    std::vector<Found> videos;
    collect(base + "ErrorReportsLocal", "ErrorReports/", {"mp4"}, true, from, videos, INT64_MAX);
    //  What the console shows now.
    QByteArray screenshot;
    if (!request.screenshot.isNull()){
        QBuffer buffer(&screenshot);
        if (!buffer.open(QIODevice::WriteOnly) || !request.screenshot.save(&buffer, "PNG")){
            screenshot.clear();
        }
    }
    //  The newest first, as many as fit.
    const auto newest_first = [](const Found& a, const Found& b){
        return a.msec > b.msec;
    };
    std::sort(found.begin(), found.end(), newest_first);
    std::sort(videos.begin(), videos.end(), newest_first);
    std::vector<Found> kept;
    qint64 total = screenshot.size();
    int left_out = 0;
    for (Found& file : found){
        if ((int)kept.size() >= MAX_FILES || total + file.size > most_files_bytes){
            left_out++;
            continue;
        }
        total += file.size;
        kept.push_back(std::move(file));
    }
    std::sort(kept.begin(), kept.end(), [](const Found& a, const Found& b){
        return a.zip_name < b.zip_name;
    });

    //  ---- the end of the log file
    const QString log_path = request.log_file == "-" ? QString()
        : request.log_file.isEmpty() ? own_log_file() : request.log_file;
    const QByteArray tail_bytes = tail_of(log_path, LOG_TAIL_BYTES);
    const QString tail = tail_bytes.isEmpty() ? QString() : scrub_private_text(QString::fromUtf8(tail_bytes));

    //  ---- where it last saved
    //  The log file first (older, and it goes further back), then the
    //  lines of the screen: the newest is last.
    QStringList lines = tail.isEmpty() ? QStringList() : tail.split('\n');
    lines << request.log_lines;
    result.last_save = last_save_line(lines);
    result.last_save = scrub_private_text(result.last_save).trimmed();

    //  ---- the zip
    ZipWriter zip;
    if (!zip.ok()){
        result.problem = "The zip could not be started.";
        return result;
    }
    if (!screenshot.isEmpty() && !zip.add("Screenshot.png", screenshot, false)){
        result.problem = "The zip could not be made.";
        return result;
    }
    QStringList contents;
    int others = 0;
    for (const Found& file : kept){
        QFile input(file.path);
        if (!input.open(QIODevice::ReadOnly)){
            continue;
        }
        QByteArray data = input.readAll();
        const bool text = !file.picture;
        if (!text && file.zip_name.startsWith(GO_PICTURES)){
            std::optional<QByteArray> covered = without_account_name(data, file.zip_name);
            if (!covered.has_value()){
                names_left_out++;
                continue;
            }
            if (zip.size() + covered->size() > most_files_bytes){   //  (it can be a little larger than it was)
                left_out++;
                continue;
            }
            data = std::move(*covered);
        }
        //  A text of an error report is cleaned of what is private like the
        //  rest; a picture is what the console showed (that of the phone: see
        //  without_account_name()).
        const QByteArray body = text ? scrub_private_text(QString::fromUtf8(data)).toUtf8() : data;
        if (!zip.add(file.zip_name, body, text)){
            result.problem = "The zip could not be made.";
            return result;
        }
        if (file.picture){
            result.pictures++;
        }else{
            others++;
        }
        contents << "- " + file.zip_name;
    }
    if (!tail.isEmpty() && !zip.add("log-tail.txt", tail.toUtf8(), true)){
        result.problem = "The zip could not be made.";
        return result;
    }
    //  The run health: memory, processor, threads, disk and frames, one row
    //  a minute (AIPlaysAll_RunHealth.h). Nothing private is in it.
    const QString health_csv = run_health_csv();
    if (!health_csv.isEmpty() && !zip.add("run-health.csv", health_csv.toUtf8(), true)){
        result.problem = "The zip could not be made.";
        return result;
    }

    //  The videos, in the room that is left now that the rest is in.
    QStringList video_contents;
    QStringList videos_too_large;
    QStringList videos_unfinished;
    for (const Found& video : videos){
        const QString line = video.zip_name + " (" + megabytes(video.size) + ")";
        const qint64 limit = result.videos == 0 ? most_bytes : MAX_CHAT_BYTES;
        const qint64 room = limit - zip.size() - HEAD_BYTES - request.report.size();
        if (video.size > room){
            videos_too_large << line;
            continue;
        }
        QFile input(video.path);
        const QByteArray data = input.open(QIODevice::ReadOnly) ? input.readAll() : QByteArray();
        if (!is_finished_mp4(data)){
            videos_unfinished << line;
            continue;
        }
        if (!zip.add(video.zip_name, data, false)){
            result.problem = "The zip could not be made.";
            return result;
        }
        result.videos++;
        video_contents << "- " + line + ": the last seconds before the error";
    }

    QStringList head;
    head << "# AIPlaysAll test log";
    head << "";
    head << "Made: " + QDateTime::fromMSecsSinceEpoch(now).toString("yyyy-MM-dd HH:mm:ss");
    head << "Why it stopped: " + (!by_hand ? request.error
        : request.running.isEmpty() ? QString("no error (made with the button Copy for AI)")
        : "it did not: " + request.running + " was running (made with the button Copy for AI)");
    if (!by_hand){
        const ErrorHelp help = error_help_english(request.error);
        head << "What the card said: " + help.title + " (" + help.id + ")";
    }
    head << "Last save or checkpoint: " + (result.last_save.isEmpty() ? QString("none in the log") : result.last_save);
    head << "Files from: " + QDateTime::fromMSecsSinceEpoch(since).toString("yyyy-MM-dd HH:mm:ss") + " on";
    head << "";
    head << "## In this zip";
    head << "- report.md: this, then the debug report (as \"Copy for AI\" gives it)";
    if (!screenshot.isEmpty()){
        head << "- Screenshot.png: what the console showed when this was made (" +
            QString::number(request.screenshot.width()) + "x" + QString::number(request.screenshot.height()) + ")";
    }else if (by_hand && !request.no_screenshot.isEmpty()){
        head << "- (no Screenshot.png: " + request.no_screenshot + ")";
    }
    if (!tail.isEmpty()){
        head << "- log-tail.txt: the last " + QString::number((tail_bytes.size() + 1023) / 1024) + " KB of " + QFileInfo(log_path).fileName();
    }else{
        head << "- (no log file could be read)";
    }
    if (!health_csv.isEmpty()){
        head << "- run-health.csv: memory, processor, threads, handles, disk and frames a second, one row a minute";
    }
    head << QString::number(result.pictures) + " error pictures, " + QString::number(result.videos) + " error videos and " +
        QString::number(others) + " other files (error reports, a crash report):";
    head << video_contents;
    head << contents;
    if (left_out > 0){
        head << "- (" + QString::number(left_out) + " older files left out: the zip has room for " +
            QString::number(MAX_FILES) + " files and " + QString::number(most_bytes / (1024 * 1024)) + " MB)";
    }
    if (names_left_out > 0){
        head << "- (" + QString::number(names_left_out) + (names_left_out == 1 ? " picture" : " pictures") +
            " of Pokemon GO left out, with names of players on the screen; still in the folder PokemonGo/pictures. "
            "On the others a bar covers the name of the account)";
    }
    //  The videos that are not in it: a few by name, they are still on the
    //  computer of the tester.
    const auto left_out_videos = [&](const QStringList& names, const QString& why){
        if (!names.isEmpty()){
            head << "- (" + QString::number(names.size()) + (names.size() == 1 ? " error video" : " error videos") +
                " left out, " + why + ": " + names.mid(0, 3).join(", ") + (names.size() > 3 ? ", ..." : "") +
                "; still in the folder ErrorReportsLocal)";
        }
    };
    left_out_videos(
        videos_too_large,
        "no room (pictures and logs go first; then the newest video while the zip stays under " +
        QString::number(most_bytes / (1024 * 1024)) + " MB, older ones under " + QString::number(MAX_CHAT_BYTES / (1024 * 1024)) + " MB)"
    );
    left_out_videos(videos_unfinished, "not written to the end (it was still being saved, or the program ended first)");
    head << "";
    head << "---";
    head << "";
    QString report = scrub_private_text(head.join("\n")) + "\n" + scrub_private_text(request.report);
    //  A report that does not have the run health yet (the phone's own
    //  report, a report of the classic panel) gets it at the end.
    if (!request.report.contains("## Run health")){
        const QStringList health = run_health_report_lines();
        if (!health.isEmpty()){
            report += "\n\n" + health.join("\n") + "\n";
        }
    }
    //  And where the processor goes (AIPlaysAll_Usage.h).
    if (!request.report.contains("## Where the processor goes")){
        const QStringList usage = usage_report_lines();
        if (!usage.isEmpty()){
            report += "\n\n" + usage.join("\n") + "\n";
        }
    }
    //  And the disk (AIPlaysAll_DiskCleanup.h).
    if (!request.report.contains("## Disk")){
        report += "\n\n" + disk_report_lines().join("\n") + "\n";
    }
    if (!zip.add("report.md", report.toUtf8(), true)){
        result.problem = "The zip could not be made.";
        return result;
    }

    QByteArray bytes;
    if (!zip.finish(bytes)){
        result.problem = "The zip could not be made.";
        return result;
    }
    if (!QDir().mkpath(request.out_folder)){
        result.problem = "The folder " + QDir::toNativeSeparators(request.out_folder) + " could not be made.";
        return result;
    }
    const QString stem = QDir(request.out_folder).filePath(
        "AIPlaysAll-testlog-" + QDateTime::fromMSecsSinceEpoch(now).toString("yyyyMMdd-HHmmss")
    );
    QString path = stem + ".zip";
    for (int c = 2; QFileInfo::exists(path); c++){
        path = stem + "-" + QString::number(c) + ".zip";
    }
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit()){
        result.problem = "The zip could not be written: " + output.errorString();
        return result;
    }
    result.path = path;
    return result;
}


bool read_zip(const QString& path, QStringList& names, const QString& text_name, QString& text){
    names.clear();
    text.clear();
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)){
        return false;
    }
    const QByteArray bytes = input.readAll();
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_mem(&zip, bytes.constData(), (size_t)bytes.size(), 0)){
        return false;
    }
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint c = 0; c < count; c++){
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&zip, c, &stat)){
            mz_zip_reader_end(&zip);
            return false;
        }
        names << QString::fromUtf8(stat.m_filename);
    }
    if (!text_name.isEmpty()){
        size_t size = 0;
        void* data = mz_zip_reader_extract_file_to_heap(&zip, text_name.toUtf8().constData(), &size, 0);
        if (data != nullptr){
            text = QString::fromUtf8((const char*)data, (qsizetype)size);
            mz_free(data);
        }
    }
    mz_zip_reader_end(&zip);
    return true;
}


//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

namespace{

//  A made-up video as the program writes one: what kind of file it is, room
//  for "bytes" of pictures and, when it was closed, the index.
QByteArray test_mp4(int bytes, bool finished){
    const auto box = [](const char* name, const QByteArray& body, bool closed) -> QByteArray{
        const uint32_t size = closed ? (uint32_t)body.size() + 8 : 0;
        QByteArray out;
        for (int shift = 24; shift >= 0; shift -= 8){
            out += (char)(unsigned char)(size >> shift);
        }
        return out + name + body;
    };
    QByteArray out = box("ftyp", "isom", true) + box("mdat", QByteArray(bytes, 'v'), finished);
    if (finished){
        out += box("moov", "index", true);
    }
    return out;
}

bool write_aged(const QString& path, const QByteArray& bytes, qint64 time_msec){
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(bytes) != bytes.size() || !file.flush()){
        return false;
    }
    return file.setFileTime(QDateTime::fromMSecsSinceEpoch(time_msec), QFileDevice::FileModificationTime);
}

}

int check_test_log(const QString& out, Logger& logger){
    int checks = 0;
    int wrong = 0;
    auto check = [&](bool ok, const char* what){
        checks++;
        if (!ok){
            wrong++;
            logger.log(std::string("Test log test: FAILED: ") + what, COLOR_RED);
        }
    };

    //  ---- finished or not
    const QByteArray whole = test_mp4(1000, true);
    check(is_finished_mp4(whole), "a video that was closed is finished");
    check(!is_finished_mp4(test_mp4(1000, false)), "a video that is still being written is not");
    check(!is_finished_mp4(whole.left(whole.size() - 1)) && !is_finished_mp4(whole.left(500)) && !is_finished_mp4(whole.left(10)),
          "nor one that was cut off");
    check(!is_finished_mp4(QByteArray()) && !is_finished_mp4("not a video at all"), "nor a file with something else in it");
    {
        //  The size of the pictures in 8 bytes, as for a video of over 4 GB.
        QByteArray large = QByteArray::fromHex("00000001") + "mdat" + QByteArray::fromHex("0000000000000014") + "abcd";
        check(!is_finished_mp4(large), "large sizes: no index yet");
        large += QByteArray::fromHex("00000008") + "moov";
        check(is_finished_mp4(large), "large sizes: finished");
    }

    //  ---- what goes in
    const QString T = with_slash(QDir(out).absoluteFilePath("test-log"));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    constexpr int MB = 1024 * 1024;
    //  A run of an hour ago with these files in ErrorReportsLocal/: the zip,
    //  the names in it and the text of its report.
    struct Made{
        TestLogResult result;
        QStringList names;
        QString text;
        qint64 bytes = 0;
    };
    const auto make = [&](const std::vector<std::pair<QString, QByteArray>>& files){
        QDir(T).removeRecursively();
        bool written = true;
        qint64 age = 60 * 1000;     //  the first is the newest
        for (const auto& file : files){
            written = write_aged(T + "ErrorReportsLocal/" + file.first, file.second, now - age) && written;
            age += 60 * 1000;
        }
        //  Of a run before this one.
        written = write_aged(T + "ErrorReportsLocal/before/Video.mp4", whole, now - 5 * 60 * 60 * 1000) && written;
        check(written, "the files of the test are written with their times");
        TestLogRequest request;
        request.report = "# AIPlaysAll debug report";
        request.error = "Unable to find the gym.";
        request.since_msec = now - 60 * 60 * 1000;
        request.base_folder = T;
        request.log_file = "-";
        request.out_folder = T + "Debug";
        Made made;
        made.result = make_test_log(request);
        check(read_zip(made.result.path, made.names, "report.md", made.text), "the zip is made and can be read");
        made.bytes = QFileInfo(made.result.path).size();
        return made;
    };

    {
        const QByteArray newest = test_mp4(2 * MB, true);
        const Made made = make({
            {"3/Video.mp4", newest},
            {"3/Screenshot.png", "png"},
            {"3/Report.json", "{}"},
            {"2/Video.mp4", test_mp4(3 * MB, true)},
            {"1/Video.mp4", test_mp4(1 * MB, false)},
        });
        check(made.names.contains("ErrorReports/3/Video.mp4") && made.names.contains("ErrorReports/2/Video.mp4") && made.result.videos == 2,
              "the videos of the errors of the run are in the zip");
        check(made.names.contains("ErrorReports/3/Screenshot.png") && made.names.contains("ErrorReports/3/Report.json"),
              "next to the picture and the report");
        check(!made.names.contains("ErrorReports/before/Video.mp4"), "not the video of a run before it");
        check(!made.names.contains("ErrorReports/1/Video.mp4"), "nor one that is not finished");
        check(made.text.contains("1 error pictures, 2 error videos and 1 other files") &&
              made.text.contains("- ErrorReports/3/Video.mp4 (2.0 MB): the last seconds before the error"),
              "report.md says which videos are in it");
        check(made.text.contains("(1 error video left out, not written to the end") && made.text.contains(": ErrorReports/1/Video.mp4 (1.0 MB);") &&
              !made.text.contains("no room"),
              "and which one is not, and why");
        //  The same bytes come out: it plays.
        mz_zip_archive zip;
        memset(&zip, 0, sizeof(zip));
        QFile input(made.result.path);
        const QByteArray bytes = input.open(QIODevice::ReadOnly) ? input.readAll() : QByteArray();
        size_t size = 0;
        void* data = nullptr;
        if (mz_zip_reader_init_mem(&zip, bytes.constData(), (size_t)bytes.size(), 0)){
            data = mz_zip_reader_extract_file_to_heap(&zip, "ErrorReports/3/Video.mp4", &size, 0);
            mz_zip_reader_end(&zip);
        }
        check(data != nullptr && QByteArray((const char*)data, (qsizetype)size) == newest, "the video comes out of the zip as it went in");
        mz_free(data);
    }
    {
        const Made made = make({
            {"3/Video.mp4", test_mp4(7 * MB, true)},
            {"2/Video.mp4", test_mp4(4 * MB, true)},
            {"1/Video.mp4", test_mp4(1 * MB, true)},
        });
        check(made.result.videos == 2 && made.names.contains("ErrorReports/3/Video.mp4") && made.names.contains("ErrorReports/1/Video.mp4") &&
              made.bytes < MAX_CHAT_BYTES,
              "older videos only as long as the zip can go in a chat");
        check(made.text.contains("(1 error video left out, no room") && made.text.contains(": ErrorReports/2/Video.mp4 (4.0 MB);"),
              "report.md says what had no room");
    }
    {
        const Made made = make({
            {"4/Video.mp4", test_mp4(25 * MB, true)},
            {"3/Video.mp4", test_mp4(15 * MB, true)},
            {"2/Video.mp4", test_mp4(1 * MB, true)},
        });
        check(made.result.videos == 1 && made.names.contains("ErrorReports/3/Video.mp4") && made.bytes <= MAX_TOTAL_BYTES,
              "the newest video that fits may be a large one, but the zip stays within its limit");
        check(made.text.contains("(2 error videos left out, no room") && made.text.contains("ErrorReports/4/Video.mp4 (25.0 MB)"),
              "a video larger than the zip may be is named");
    }
    {
        const Made made = make({
            {"2/Video.mp4", test_mp4(5 * MB, true)},
            {"2/Screenshot.png", QByteArray(9 * MB, 'p')},
            {"1/Screenshot.png", QByteArray(9 * MB, 'p')},
        });
        check(made.result.pictures == 2 && made.result.videos == 0 && !made.names.contains("ErrorReports/2/Video.mp4"),
              "the pictures go first, also when the video is newer");
    }

    //  ---- made with the button: a picture of now, and small enough for a chat
    {
        QDir(T).removeRecursively();
        bool written = write_aged(T + "ErrorReportsLocal/3/Video.mp4", test_mp4(4 * MB, true), now - 60 * 1000);
        written = write_aged(T + "ErrorReportsLocal/3/Screenshot.png", QByteArray(3 * MB, 'p'), now - 60 * 1000) && written;
        written = write_aged(T + "ErrorReportsLocal/2/Video.mp4", test_mp4(7 * MB, true), now - 120 * 1000) && written;
        written = write_aged(T + "ErrorReportsLocal/2/Screenshot.png", QByteArray(3 * MB, 'p'), now - 120 * 1000) && written;
        written = write_aged(T + "ErrorReportsLocal/1/Screenshot.png", QByteArray(4 * MB, 'p'), now - 180 * 1000) && written;
        written = write_aged(T + "AIPlaysAll.log", "Story: walking to the gym\n", now) && written;
        check(written, "the files of a run that goes on are written");
        TestLogRequest request;
        request.report = "# AIPlaysAll debug report";
        request.running = "Auto Story";
        request.screenshot = QImage(320, 180, QImage::Format_RGB32);
        request.screenshot.fill(QColor(20, 120, 220));
        request.since_msec = now - 60 * 60 * 1000;
        request.base_folder = T;
        request.log_file = T + "AIPlaysAll.log";
        request.out_folder = T + "Debug";
        const TestLogResult result = make_test_log(request);
        QStringList names;
        QString text;
        check(read_zip(result.path, names, "report.md", text) && names.contains("log-tail.txt"), "a run that goes on has its zip, with the log");
        check(names.contains("Screenshot.png") && text.contains("- Screenshot.png: what the console showed when this was made (320x180)"),
              "with what the console shows now");
        check(text.contains("Why it stopped: it did not: Auto Story was running"), "and the report says that it runs");
        check(names.contains("ErrorReports/3/Screenshot.png") && names.contains("ErrorReports/2/Screenshot.png") &&
              !names.contains("ErrorReports/1/Screenshot.png") && text.contains("(1 older files left out"),
              "the newest pictures of the run go in");
        check(!names.contains("ErrorReports/2/Video.mp4") && QFileInfo(result.path).size() < MAX_CHAT_BYTES && text.contains("under 10 MB, older"),
              "and the zip is small enough for a chat");
        request.screenshot = QImage();
        request.running.clear();
        request.no_screenshot = "there was no picture";
        const TestLogResult without = make_test_log(request);
        check(read_zip(without.path, names, "report.md", text) && !names.contains("Screenshot.png") &&
              text.contains("- (no Screenshot.png: there was no picture)") && text.contains("Why it stopped: no error"),
              "without a picture the report says why");
    }

    //  ---- the pictures of the Pokemon GO bot: no name of a player
    {
        QDir(T).removeRecursively();
        QImage white(600, 1000, QImage::Format_RGB32);
        white.fill(Qt::white);
        QByteArray png;
        QBuffer buffer(&png);
        bool written = buffer.open(QIODevice::WriteOnly) && white.save(&buffer, "PNG");
        for (const char* name : {"g_map_none", "g_friend_profile", "g_add_friend_none", "g_postcard", "g_pin_failed", "g_gift_opened", "g_gifts_start", "g_send_failed", "g_group_screen", "g_battle_wait"}){
            written = write_aged(T + "PokemonGo/pictures/" + name + ".png", png, now - 60 * 1000) && written;
        }
        written = write_aged(T + "PokemonGo/pictures/g_broken.png", png.left(png.size() / 2), now - 60 * 1000) && written;
        written = write_aged(T + "ErrorDumps/g_gift_opened.png", png, now - 60 * 1000) && written;
        written = write_aged(T + "PokemonGo/gifts_state.json", "{\"sent\":[\"JANE_DOE77\"]}", now - 60 * 1000) && written;
        check(written, "the pictures of the phone are written");
        TestLogRequest request;
        request.since_msec = now - 60 * 60 * 1000;
        request.base_folder = T;
        request.log_file = "-";
        request.out_folder = T + "Debug";
        const TestLogResult result = make_test_log(request);
        QStringList names;
        QString report;
        QString state;
        check(read_zip(result.path, names, "report.md", report) && read_zip(result.path, names, "PokemonGo/gifts_state.json", state), "their zip can be read");
        check(result.pictures == 2 && names.contains("pictures/PokemonGo/g_map_none.png") && names.contains("pictures/ErrorDumps/g_gift_opened.png"),
              "the picture of the map is in it, and one with such a name of a console");
        check(report.contains("(10 pictures of Pokemon GO left out"), "those with names of players are not, nor one that cannot be read: the report says so");
        check(state == "{\"sent\":[\"<player>\"]}", "the names of the friends are out of the memory of the day");

        const std::optional<QByteArray> covered = without_account_name(png, "pictures/PokemonGo/g_map_none.png");
        const QImage after = covered.has_value() ? QImage::fromData(*covered) : QImage();
        const QRect corner = account_name_corner(white.size());
        bool right = after.size() == white.size();
        for (int y = 0; right && y < after.height(); y++){
            for (int x = 0; x < after.width(); x++){
                if ((after.pixelColor(x, y) == QColor(Qt::white)) == corner.contains(x, y)){
                    right = false;
                    break;
                }
            }
        }
        check(right, "a bar covers the name of the account at the bottom left of the map, and nothing else");
        check(corner.contains(10, 970) && corner.contains(200, 990) && !corner.contains(300, 970) && !corner.contains(10, 900), "that corner is where the map has it");
    }

    QDir(T).removeRecursively();
    logger.log(
        "Test log test: " + std::to_string(checks - wrong) + " of " + std::to_string(checks) + " checks passed.",
        wrong == 0 ? COLOR_BLUE : COLOR_RED
    );
    return wrong;
}



}
}
