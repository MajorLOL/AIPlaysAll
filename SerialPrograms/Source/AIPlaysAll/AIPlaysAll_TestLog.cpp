/*  AIPlaysAll Test Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string.h>
#include <algorithm>
#include <vector>
#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include "miniz-3.1.1/miniz.h"
#include "CommonFramework/GlobalAutoPaths.h"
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
//  endings, changed at "since" or later.
void collect(
    const QString& folder, const QString& prefix, const QStringList& suffixes, bool deep,
    qint64 since, std::vector<Found>& out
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
        if (msec < since || info.size() > MAX_FILE_BYTES){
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

QString with_slash(const QString& folder){
    return folder.endsWith('/') || folder.endsWith('\\') ? folder : folder + "/";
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
    //  Pictures are stored as they are (they are compressed already); text
    //  is compressed.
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


TestLogResult make_test_log(const TestLogRequest& request){
    TestLogResult result;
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
    //  The newest first, as many as fit.
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b){
        return a.msec > b.msec;
    });
    std::vector<Found> kept;
    qint64 total = 0;
    int left_out = 0;
    for (Found& file : found){
        if ((int)kept.size() >= MAX_FILES || total + file.size > MAX_TOTAL_BYTES){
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
    QStringList contents;
    int others = 0;
    for (const Found& file : kept){
        QFile input(file.path);
        if (!input.open(QIODevice::ReadOnly)){
            continue;
        }
        const QByteArray data = input.readAll();
        const bool text = !file.picture;
        //  A text of an error report is cleaned of what is private like the
        //  rest; a picture is what the console showed.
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

    QStringList head;
    head << "# AIPlaysAll test log";
    head << "";
    head << "Made: " + QDateTime::fromMSecsSinceEpoch(now).toString("yyyy-MM-dd HH:mm:ss");
    head << "Why it stopped: " + (request.error.isEmpty() ? QString("no error (saved by hand)") : request.error);
    head << "Last save or checkpoint: " + (result.last_save.isEmpty() ? QString("none in the log") : result.last_save);
    head << "Files from: " + QDateTime::fromMSecsSinceEpoch(since).toString("yyyy-MM-dd HH:mm:ss") + " on";
    head << "";
    head << "## In this zip";
    head << "- report.md: this, then the debug report (as \"Copy for Claude\" gives it)";
    if (!tail.isEmpty()){
        head << "- log-tail.txt: the last " + QString::number((tail_bytes.size() + 1023) / 1024) + " KB of " + QFileInfo(log_path).fileName();
    }else{
        head << "- (no log file could be read)";
    }
    if (!health_csv.isEmpty()){
        head << "- run-health.csv: memory, processor, threads, handles, disk and frames a second, one row a minute";
    }
    head << QString::number(result.pictures) + " error pictures and " + QString::number(others) + " other files (error reports, a crash report):";
    head << contents;
    if (left_out > 0){
        head << "- (" + QString::number(left_out) + " older files left out: the zip has room for " +
            QString::number(MAX_FILES) + " files and " + QString::number(MAX_TOTAL_BYTES / (1024 * 1024)) + " MB)";
    }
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



}
}
