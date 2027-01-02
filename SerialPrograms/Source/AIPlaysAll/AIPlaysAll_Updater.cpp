/*  AIPlaysAll Updater
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <string.h>
#include <algorithm>
#include <chrono>
#include <vector>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QThread>
#include <QTimer>
#include "miniz-3.1.2/miniz.h"
#include "AIPlaysAll_FileHolders.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_Updater.h"
#include "AIPlaysAll_UpdateSignature.h"
#include "AIPlaysAll_Rollback.h"
#include "Assistant/Assistant_Settings.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <signal.h>
#include <errno.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace Assistant;


const char* const APPLY_UPDATE_OPTION = "--apply-update";
const char* const UNPACK_UPDATE_OPTION = "--unpack-update";
#if defined(_WIN32)
const char* const PROGRAM_FILE_NAME = "AIPlaysAll.exe";
#elif defined(__linux__)
const char* const PROGRAM_FILE_NAME = "AIPlaysAll.AppImage";
#else
//  macOS: the program inside the .app (its executable keeps Pokemon
//  Automation's name). The .app is put in place as one piece (APP_FOLDER).
const char* const PROGRAM_FILE_NAME = "AIPlaysAll.app/Contents/MacOS/SerialPrograms";
#endif

namespace{

const char OUTCOME_FILE[] = "last-update.json";
const char LOG_FILE[] = "update.log";

QString with_slash(QString path){
    path.replace('\\', '/');
    if (!path.isEmpty() && !path.endsWith('/')){
        path += '/';
    }
    return path;
}

void pause_ms(int milliseconds){
    QThread::msleep((unsigned long)milliseconds);
}

//  A file moved, also from one drive to another.
bool move_file(const QString& from, const QString& to){
    if (QFileInfo::exists(to) && !QFile::remove(to)){
        return false;
    }
    if (QFile::rename(from, to)){
        return true;
    }
    if (!QFile::copy(from, to)){
        return false;
    }
    if (!QFile::remove(from)){
        QFile::remove(to);
        return false;
    }
    return true;
}

//  "failed": called after the first attempt that fails, and after the last one.
bool with_attempts(int attempts, const std::function<bool()>& step, const std::function<void()>& failed = nullptr){
    attempts = std::max(1, attempts);
    for (int c = 0; c < attempts; c++){
        if (c > 0){
            pause_ms(500);
        }
        if (step()){
            return true;
        }
        if (failed && (c == 0 || c + 1 == attempts)){
            failed();
        }
    }
    return false;
}

//  Why a file could not be written: who has it in use, or "otherwise" when
//  nobody is found.
QString in_use_or(const QString& file, const QString& otherwise){
    const QString text = in_use_text(file, programs_using({file}));
    return text.isEmpty() ? otherwise : text;
}

#if defined(__APPLE__)
//  The .app of the package: a folder with links in it (the frameworks of Qt)
//  and a signature over all of it, so it is unpacked, copied and moved whole
//  by macOS's own ditto, which keeps links, rights and the signature.
const char APP_FOLDER[] = "AIPlaysAll.app";

bool run_ditto(const QStringList& arguments, QString& output){
    QProcess process;
    process.start("/usr/bin/ditto", arguments);
    if (!process.waitForStarted(30000)){
        output = "ditto could not be started.";
        return false;
    }
    if (!process.waitForFinished(600000)){
        process.kill();
        process.waitForFinished(5000);
        output = "ditto did not finish.";
        return false;
    }
    output = QString::fromUtf8(process.readAllStandardError()).trimmed();
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

//  A folder moved, also from one disk to another.
bool move_folder(const QString& from, const QString& to){
    if (QFileInfo::exists(to) && !QDir(to).removeRecursively()){
        return false;
    }
    if (QDir().rename(from, to)){
        return true;
    }
    QString why;
    if (!run_ditto({from, to}, why)){
        QDir(to).removeRecursively();
        return false;
    }
    return QDir(from).removeRecursively();
}
#endif

//  A name in a zip that stays inside the folder it is unpacked in.
bool safe_zip_name(const QString& name){
    if (name.isEmpty() || name.startsWith('/') || name.startsWith('\\') || name.contains(':')){
        return false;
    }
    for (const QString& part : QString(name).replace('\\', '/').split('/')){
        if (part == ".."){
            return false;
        }
    }
    return true;
}

size_t write_to_file(void* opaque, mz_uint64, const void* data, size_t size){
    QFile* file = static_cast<QFile*>(opaque);
    return file->write(static_cast<const char*>(data), (qint64)size) == (qint64)size ? size : 0;
}

}



QString updates_folder(const QString& data){
    return with_slash(data) + "Updates/";
}


bool keep_users_file(const QString& relative_path){
    const QStringList parts = QString(relative_path).replace('\\', '/').split('/', Qt::SkipEmptyParts);
    if (parts.isEmpty()){
        return true;
    }
    if (parts.size() == 1){
        const QString name = parts[0].toLower();
        return name.endsWith(".json") || name.endsWith(".log") || name.endsWith(".ini");
    }
    static const char* const USERS_FOLDERS[] = {
        "usersettings", "installations", "languages", "screenshots",
        "debugdumps", "errordumps", "tempfiles", "updates",
    };
    const QString top = parts[0].toLower();
    for (const char* folder : USERS_FOLDERS){
        if (top == QLatin1String(folder)){
            return true;
        }
    }
    return false;
}


bool unpack_zip(const QString& zip, const QString& folder, QString& error, const std::atomic<bool>* cancel){
    //  Read through Qt, so that a folder with any name works (miniz opens
    //  files with the narrow names of the C library).
    QFile input(zip);
    if (!input.open(QIODevice::ReadOnly)){
        error = tr_ui("The package could not be opened: %1").arg(input.errorString());
        return false;
    }
    const qint64 size = input.size();
    uchar* bytes = input.map(0, size);
    if (bytes == nullptr){
        error = tr_ui("The package could not be read: %1").arg(input.errorString());
        return false;
    }

    mz_zip_archive archive;
    memset(&archive, 0, sizeof(archive));
    if (!mz_zip_reader_init_mem(&archive, bytes, (size_t)size, 0)){
        error = tr_ui("The package is not a zip that can be read.");
        return false;
    }
    struct Close{
        mz_zip_archive& archive;
        ~Close(){ mz_zip_reader_end(&archive); }
    } close{archive};

    const QString base = with_slash(folder);
    if (!QDir().mkpath(base)){
        error = tr_ui("The folder %1 could not be made.").arg(QDir::toNativeSeparators(folder));
        return false;
    }
    const mz_uint count = mz_zip_reader_get_num_files(&archive);
#if defined(__APPLE__)
    //  macOS: the names are checked here, and ditto unpacks it (the .app has
    //  links in it, which must stay links).
    for (mz_uint c = 0; c < count; c++){
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&archive, c, &stat)){
            error = tr_ui("The package is not a zip that can be read.");
            return false;
        }
        const QString name = QString::fromUtf8(stat.m_filename).replace('\\', '/');
        if (!safe_zip_name(name)){
            error = tr_ui("The package has a file that would land outside its folder (%1). It is not used.").arg(name);
            return false;
        }
    }
    if (cancel != nullptr && cancel->load()){
        error = tr_ui("Stopped.");
        return false;
    }
    QString why;
    if (!run_ditto({"-x", "-k", zip, base}, why)){
        error = tr_ui("The package is not a zip that can be read.") + (why.isEmpty() ? QString() : " (" + why + ")");
        return false;
    }
    //  The program can always be started.
    const QString root = package_root(base);
    if (!root.isEmpty()){
        QFile program(root + PROGRAM_FILE_NAME);
        program.setPermissions(program.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser | QFileDevice::ExeGroup | QFileDevice::ExeOther);
    }
    return true;
#else
    for (mz_uint c = 0; c < count; c++){
        if (cancel != nullptr && cancel->load()){
            error = tr_ui("Stopped.");
            return false;
        }
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&archive, c, &stat)){
            error = tr_ui("The package is not a zip that can be read.");
            return false;
        }
        const QString name = QString::fromUtf8(stat.m_filename).replace('\\', '/');
        if (!safe_zip_name(name)){
            error = tr_ui("The package has a file that would land outside its folder (%1). It is not used.").arg(name);
            return false;
        }
        if (mz_zip_reader_is_file_a_directory(&archive, c)){
            QDir().mkpath(base + name);
            continue;
        }
        const QString path = base + name;
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile output(path);
        if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            error = in_use_or(path, tr_ui("%1 could not be written: %2").arg(QDir::toNativeSeparators(path), output.errorString()));
            return false;
        }
        if (!mz_zip_reader_extract_to_callback(&archive, c, write_to_file, &output, 0)){
            output.close();
            output.remove();
            error = tr_ui("%1 could not be unpacked from the package.").arg(name);
            return false;
        }
        output.close();
#ifndef _WIN32
        //  The rights the file had where the zip was made (Unix keeps them in
        //  the upper half of the external attributes); the program can always
        //  be started.
        const mz_uint32 mode = (stat.m_external_attr >> 16) & 0777;
        QFileDevice::Permissions rights = output.permissions();
        if (mode & 0100){
            rights |= QFileDevice::ExeOwner | QFileDevice::ExeUser;
        }
        if (mode & 0010){
            rights |= QFileDevice::ExeGroup;
        }
        if (mode & 0001){
            rights |= QFileDevice::ExeOther;
        }
        if (QFileInfo(path).fileName() == PROGRAM_FILE_NAME){
            rights |= QFileDevice::ExeOwner | QFileDevice::ExeUser | QFileDevice::ExeGroup | QFileDevice::ExeOther;
        }
        output.setPermissions(rights);
#endif
    }
    return true;
#endif
}


namespace{

//  The program in the folder "base" (ends with "/"); empty when it is not there.
QString program_in(const QString& base){
    return QFileInfo(base + PROGRAM_FILE_NAME).isFile() ? base + PROGRAM_FILE_NAME : QString();
}

}

QString package_root(const QString& unpacked){
    const QString base = with_slash(unpacked);
    if (!program_in(base).isEmpty()){
        return base;
    }
    const QStringList folders = QDir(base).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& folder : folders){
        if (!program_in(base + folder + "/").isEmpty()){
            return base + folder + "/";
        }
    }
    return QString();
}


QString side_by_side_folder(const QString& program, int build){
    const QDir parent(QFileInfo(QDir::cleanPath(program)).absolutePath());
    const QString name = "AIPlaysAll " + version_text(build);
    QString path = parent.absoluteFilePath(name);
    for (int c = 2; QFileInfo::exists(path) && c < 100; c++){
        path = parent.absoluteFilePath(name + QString(" (%1)").arg(c));
    }
    return with_slash(path);
}


bool copy_package(const QString& package, const QString& target, const QString& backup, CopyReport& report, int attempts){
    report = CopyReport();
    const QString from_base = with_slash(package);
    const QString to_base = with_slash(target);
    const QString backup_base = with_slash(backup);

    //  The program itself last: until then the old one is whole.
    QStringList files;
    QDirIterator it(from_base, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()){
        const QString file = QDir(from_base).relativeFilePath(it.next());
#if defined(__APPLE__)
        //  The .app goes as one piece, at the end.
        if (file.startsWith(QString(APP_FOLDER) + "/")){
            continue;
        }
#endif
        files.push_back(file);
    }
    files.sort(Qt::CaseInsensitive);
    if (files.removeAll(PROGRAM_FILE_NAME) > 0){
        files.push_back(PROGRAM_FILE_NAME);
    }
    if (files.isEmpty()){
        report.error = tr_ui("The package is empty.");
        return false;
    }

    struct Step{
        QString file;
        bool had_old;
    };
    std::vector<Step> done;
    auto undo = [&]{
        for (auto step = done.rbegin(); step != done.rend(); ++step){
            const QString to = to_base + step->file;
            with_attempts(attempts, [&]{ return !QFileInfo::exists(to) || QFile::remove(to); });
            if (step->had_old){
                with_attempts(attempts, [&]{ return move_file(backup_base + step->file, to); });
            }
        }
    };
    auto fail = [&](const QString& why){
        report.error = why;
        undo();
        report.replaced = report.added = 0;
        return false;
    };
    //  A file that is in use: by whom. Asked at once and again at the end, as
    //  who had it first may be gone by then, and another one there.
    std::vector<FileHolder> holders;
    auto ask_who = [&](const QStringList& which){
        return [&holders, which]{
            std::vector<FileHolder> now = programs_using(which);
            if (!now.empty()){
                holders = std::move(now);
            }
        };
    };
    auto fail_in_use = [&](const QString& file, const QString& otherwise){
        report.holders = holder_log_text(holders);
        return fail(holders.empty() ? otherwise : in_use_text(file, holders));
    };

    for (const QString& file : files){
        const QString from = from_base + file;
        const QString to = to_base + file;
        const QFileInfo existing(to);
        const bool exists = existing.exists();
        holders.clear();
        if (exists && keep_users_file(file)){
            report.kept++;
            continue;
        }
        if (exists && existing.isDir()){
            return fail(tr_ui("%1 is a folder in the program, and a file in the new build.").arg(QDir::toNativeSeparators(to)));
        }
        if (!QDir().mkpath(QFileInfo(to).absolutePath())){
            return fail(tr_ui("The folder %1 could not be made.").arg(QDir::toNativeSeparators(QFileInfo(to).absolutePath())));
        }
        if (exists){
            QDir().mkpath(QFileInfo(backup_base + file).absolutePath());
            if (!with_attempts(attempts, [&]{ return move_file(to, backup_base + file); }, ask_who({to}))){
                return fail_in_use(to, tr_ui("%1 is in use or may not be changed.").arg(QDir::toNativeSeparators(to)));
            }
        }
        done.push_back({file, exists});
        holders.clear();
        if (!with_attempts(attempts, [&]{ return QFile::copy(from, to); }, ask_who({from, to}))){
            //  (A file of the package itself, just unpacked: a virus scanner.)
            return fail_in_use(QFileInfo::exists(to) ? to : from, tr_ui("%1 could not be written.").arg(QDir::toNativeSeparators(to)));
        }
        if (exists){
            report.replaced++;
        }else{
            report.added++;
        }
    }
#if defined(__APPLE__)
    //  The .app last: the old one is moved to the backup whole, the new one
    //  copied in whole; when that fails, the old one goes back.
    const QString app_from = from_base + APP_FOLDER;
    if (QFileInfo(app_from).isDir()){
        const QString app_to = to_base + APP_FOLDER;
        const QString app_backup = backup_base + APP_FOLDER;
        const bool had_app = QFileInfo::exists(app_to);
        if (had_app){
            QDir().mkpath(backup_base);
            if (!with_attempts(attempts, [&]{ return move_folder(app_to, app_backup); })){
                return fail(tr_ui("%1 is in use or may not be changed.").arg(QDir::toNativeSeparators(app_to)));
            }
        }
        QString why;
        if (!run_ditto({app_from, app_to}, why)){
            QDir(app_to).removeRecursively();
            if (had_app){
                move_folder(app_backup, app_to);
            }
            return fail(tr_ui("%1 could not be written.").arg(QDir::toNativeSeparators(app_to)) + (why.isEmpty() ? QString() : " (" + why + ")"));
        }
        if (had_app){
            report.replaced++;
        }else{
            report.added++;
        }
    }
#endif
    return true;
}


bool copy_folder(const QString& from, const QString& to){
#if defined(__APPLE__)
    //  (ditto keeps the links and the signature of the .app.)
    QString why;
    return run_ditto({QDir::cleanPath(from), QDir::cleanPath(to)}, why);
#else
    const QString from_base = with_slash(from);
    const QString to_base = with_slash(to);
    if (!QDir().mkpath(to_base)){
        return false;
    }
    bool fine = true;
    QDirIterator it(from_base, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()){
        const QString file = QDir(from_base).relativeFilePath(it.next());
        QDir().mkpath(QFileInfo(to_base + file).absolutePath());
        QFile::remove(to_base + file);
        fine = QFile::copy(from_base + file, to_base + file) && fine;
    }
    return fine;
#endif
}


//  The files of "from" that "to" does not have. Best effort: a file that is
//  not copied is downloaded again by the new copy.
static void copy_missing_files(const QString& from, const QString& to){
    const QString from_base = with_slash(from);
    const QString to_base = with_slash(to);
    if (!QFileInfo(from_base).isDir()){
        return;
    }
    QDirIterator it(from_base, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()){
        const QString file = QDir(from_base).relativeFilePath(it.next());
        if (QFileInfo::exists(to_base + file)){
            continue;
        }
        QDir().mkpath(QFileInfo(to_base + file).absolutePath());
        (void)QFile::copy(from_base + file, to_base + file);
    }
}


bool install_side_by_side(
    const QString& package, const QString& folder, const QString& data, QString& error,
    const QString& program, bool* sign_in_again
){
    const QString source = QDir::cleanPath(package);
    const QString destination = QDir::cleanPath(folder);
    if (QFileInfo::exists(destination)){
        error = tr_ui("The folder %1 is there already.").arg(QDir::toNativeSeparators(destination));
        return false;
    }
    //  The package is not needed any more: moved when it is on the same drive.
    if (!QDir().rename(source, destination)){
        if (!copy_folder(source, destination)){
            error = tr_ui("The new build could not be copied to %1.").arg(QDir::toNativeSeparators(destination));
            QDir(destination).removeRecursively();
            return false;
        }
    }
    //  The settings go along, so that the new copy starts as this one is now.
    const QString base = with_slash(data);
    for (const char* name : {"UserSettings", "Languages"}){
        const QString from = base + name;
        if (QFileInfo(from).isDir() && !copy_folder(from, destination + "/" + name)){
            error = tr_ui("The new build is in %1, but the settings could not all be copied along.").arg(QDir::toNativeSeparators(destination));
            return false;
        }
    }
    QString not_taken_out;
    if (Assistant::forget_copied_sign_in(destination + "/UserSettings", not_taken_out) && sign_in_again != nullptr){
        *sign_in_again = true;
    }
    //  What this copy downloaded: Pokemon Automation's files (126 MB, a
    //  minute) and the resources of the programs (the OCR's model, half a
    //  minute at the first start of a program). Build 0.2.0.137, next to
    //  136: both were downloaded again. The new build's own files stay:
    //  only what it does not have is copied, and the check at the start
    //  still compares every file with the list of the new build.
    if (!program.isEmpty()){
        const QString old_base = with_slash(QDir::cleanPath(program));
        if (QDir::cleanPath(old_base) != destination){
            for (const char* name : {"Resources", "DownloadedResources"}){
                copy_missing_files(old_base + name, destination + "/" + name);
            }
        }
    }
    return true;
}


//  ---------------------------------------------------------------------
//  After the program has closed
//  ---------------------------------------------------------------------

bool start_apply_update(
    const QString& package, const QString& target, const QString& data,
    int build, const QStringList& restart_arguments, QString& error
){
    const QString program = program_in(with_slash(package));
    if (program.isEmpty()){
        error = tr_ui("The new build has no %1.").arg(PROGRAM_FILE_NAME);
        return false;
    }
    QStringList arguments{
        APPLY_UPDATE_OPTION,
        "--target", QDir::toNativeSeparators(QDir::cleanPath(target)),
        "--data", QDir::toNativeSeparators(QDir::cleanPath(data)),
        "--wait-pid", QString::number(QCoreApplication::applicationPid()),
        "--build", version_text(build),
        "--language", current_language_code(),
        "--restart",
    };
    arguments += restart_arguments;
    if (!QProcess::startDetached(program, arguments, package)){
        error = tr_ui("The new build could not be started to put itself in place.");
        return false;
    }
    return true;
}


bool is_apply_update(int argc, char* argv[]){
    return argc > 1 && (
        strcmp(argv[1], APPLY_UPDATE_OPTION) == 0 ||
        strcmp(argv[1], UNPACK_UPDATE_OPTION) == 0 ||
        is_check_update_signature(argc, argv)
    );
}


namespace{

//  Waits until the process "pid" has ended, at most "timeout_ms". True: it has.
bool wait_for_process(qint64 pid, int timeout_ms){
    if (pid <= 0){
        return true;
    }
#ifdef _WIN32
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
    if (process == nullptr){
        return true;    //  Gone already.
    }
    const DWORD result = WaitForSingleObject(process, (DWORD)timeout_ms);
    CloseHandle(process);
    return result == WAIT_OBJECT_0;
#else
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < end){
        if (kill((pid_t)pid, 0) != 0 && errno == ESRCH){
            return true;
        }
        pause_ms(200);
    }
    return false;
#endif
}

//  Did the process "pid" start after this one? The program that started the
//  update cannot have: it ended, and Windows gave its number to a new process.
bool started_after_this(qint64 pid){
#ifdef _WIN32
    HANDLE process = pid > 0 ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid) : nullptr;
    if (process == nullptr){
        return false;
    }
    FILETIME started, own, ended, kernel, user;
    const bool known =
        GetProcessTimes(process, &started, &ended, &kernel, &user) != 0 &&
        GetProcessTimes(GetCurrentProcess(), &own, &ended, &kernel, &user) != 0;
    CloseHandle(process);
    return known && CompareFileTime(&started, &own) > 0;
#else
    (void)pid;
    return false;
#endif
}

//  Is the process "pid" this program, by the name of its file? Nothing else is
//  ended.
bool is_this_program(qint64 pid){
#ifdef _WIN32
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (process == nullptr){
        return false;
    }
    std::vector<wchar_t> path(32768);
    DWORD length = (DWORD)path.size();
    const bool known = QueryFullProcessImageNameW(process, 0, path.data(), &length) != 0;
    CloseHandle(process);
    return known && QFileInfo(QString::fromWCharArray(path.data(), (qsizetype)length)).fileName().compare(
        QString(PROGRAM_FILE_NAME), Qt::CaseInsensitive
    ) == 0;
#else
    return pid > 0;
#endif
}

class ApplyLog{
public:
    explicit ApplyLog(const QString& path)
        : m_file(path)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        //  Without a log the update goes on all the same.
        if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)){
            return;
        }
    }
    void line(const QString& text){
        if (m_file.isOpen()){
            m_file.write((QDateTime::currentDateTime().toString(Qt::ISODate) + "  " + text + "\n").toUtf8());
            m_file.flush();
        }
    }
private:
    QFile m_file;
};

}


bool write_update_outcome(const QString& data, bool ok, const QString& build, const QString& message){
    const QString folder = updates_folder(data);
    QDir().mkpath(folder);
    QJsonObject note;
    note.insert("ok", ok);
    note.insert("build", build);
    note.insert("message", message);
    QSaveFile file(folder + OUTCOME_FILE);
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(QJsonDocument(note).toJson());
    return file.commit();
}

bool take_update_outcome(const QString& data, bool& ok, QString& build, QString& message){
    const QString path = updates_folder(data) + OUTCOME_FILE;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return false;
    }
    const QJsonObject note = QJsonDocument::fromJson(file.read(64 * 1024)).object();
    file.close();
    QFile::remove(path);
    if (note.isEmpty()){
        return false;
    }
    ok = note.value("ok").toBool();
    build = note.value("build").toString();
    message = note.value("message").toString();
    return true;
}


int run_apply_update(int argc, char* argv[]){
    if (is_check_update_signature(argc, argv)){
        return run_check_update_signature(argc, argv);
    }
    QCoreApplication application(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.value(1) == UNPACK_UPDATE_OPTION){
        //  The workflow's test: a package unpacked as a download is.
        if (arguments.size() < 4){
            return 2;
        }
        QString error;
        if (!unpack_zip(arguments[2], arguments[3], error)){
            ApplyLog(updates_folder(arguments[3]) + LOG_FILE).line("Unpacking failed: " + error);
            return 1;
        }
        return package_root(arguments[3]).isEmpty() ? 1 : 0;
    }
    QString target;
    QString data;
    QString build;
    qint64 pid = 0;
    QStringList restart;
    bool no_restart = false;
    for (qsizetype c = 2; c < arguments.size(); c++){
        const QString& argument = arguments[c];
        const bool has_value = c + 1 < arguments.size();
        if (argument == "--restart"){
            restart = arguments.mid(c + 1);
            break;
        }else if (argument == "--no-restart"){
            no_restart = true;
        }else if (argument == "--target" && has_value){
            target = arguments[++c];
        }else if (argument == "--data" && has_value){
            data = arguments[++c];
        }else if (argument == "--build" && has_value){
            build = arguments[++c];
        }else if (argument == "--wait-pid" && has_value){
            pid = arguments[++c].toLongLong();
        }else if (argument == "--language" && has_value){
            //  What is said of a failure is read in the program, later.
            use_language_words(arguments[++c]);
        }
    }
    if (target.isEmpty() || data.isEmpty()){
        return 2;
    }
    target = with_slash(QDir::fromNativeSeparators(target));
    data = with_slash(QDir::fromNativeSeparators(data));
    const QString package = this_program_folder();
    ApplyLog log(updates_folder(data) + LOG_FILE);
    log.line("Update to build " + build + ": from " + package + " to " + target);
    //  The main window and the other installations: they were asked to close too.
    const std::vector<InstanceProcess> others = instance_processes(data.toStdString());

    //  The program that started this closed its windows and wrote its settings
    //  first. One that is still there after that hangs, and is ended as the
    //  others below: a build before 24 December 2026 (the beta v0.3.11.13 is one)
    //  can wait for ever for the answer to its last message on Discord. Nothing
    //  was changed then, and nothing was started again. (A main window that
    //  closes well takes a minute at most.)
    bool closed = started_after_this(pid) || wait_for_process(pid, 75000);
    if (!closed && is_this_program(pid)){
        log.line("The program (process " + QString::number(pid) + ") did not close within 75 seconds: it is ended.");
        InstanceProcess(pid).end();
        closed = wait_for_process(pid, 10000);
    }
    if (!closed){
        log.line("The program (process " + QString::number(pid) + ") did not close: nothing was changed.");
        write_update_outcome(data, false, build, tr_ui("AIPlaysAll did not close in time, so the update was not installed. Nothing was changed."));
        return 1;
    }
    //  One that hangs is ended. It had its files in use, and an old main window
    //  that is still there makes the new one end at its start: on 23 December
    //  2026 an update was in place, and nothing started. (The main window gives
    //  its installations 20 seconds.)
    const size_t ended = wait_for_or_end(others, std::chrono::seconds(30));
    if (ended > 0){
        log.line(QString::number(ended) + " more process(es) of the program did not close within 30 seconds: ended.");
    }
    //  Windows can take a moment to let go of the files of a process that ended.
    pause_ms(500);

    const QString backup = with_slash(QDir::cleanPath(package + "../..")) + "backup/";
    CopyReport report;
    const bool ok = QDir::cleanPath(package) != QDir::cleanPath(target) &&
        copy_package(package, target, backup, report, 40);
    if (ok){
        log.line(QString("Done: %1 files replaced, %2 added, %3 of the user's kept.").arg(report.replaced).arg(report.added).arg(report.kept));
        write_update_outcome(data, true, build, QString());
        //  The files that were replaced are the build that ran before: kept,
        //  so that About can go back to it (AIPlaysAll_Rollback.h).
        log.line(keep_previous_build(data, backup, package));
    }else{
        log.line("Failed, everything was put back: " + report.error);
        if (!report.holders.isEmpty()){
            log.line("In use by: " + report.holders);
        }
        write_update_outcome(data, false, build, tr_ui("The update could not be installed, so the build you had was put back. %1").arg(report.error));
    }

    const QString program = target + PROGRAM_FILE_NAME;
    if (no_restart){
        log.line("Not started again (--no-restart).");
    }else if (!QProcess::startDetached(program, restart, data)){
        log.line("The program could not be started again: " + program);
    }
    return ok ? 0 : 1;
}


void clean_old_updates(const QString& data, qint64 min_age_seconds){
    const QString folder = updates_folder(data);
    const QString running = with_slash(QDir::cleanPath(QCoreApplication::applicationDirPath()));
    const QDateTime now = QDateTime::currentDateTime();
    const QStringList entries = QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& entry : entries){
        const QString path = with_slash(QDir::cleanPath(folder + entry));
        //  The build before the last update, to go back to (AIPlaysAll_Rollback.h).
        if (entry == PREVIOUS_BUILD_FOLDER){
            continue;
        }
        //  The program itself runs from here (an --apply-update that has not
        //  ended yet): its files are in use.
        if (running.startsWith(path, Qt::CaseInsensitive)){
            continue;
        }
        //  Just made: a download or an update that is still going on.
        if (min_age_seconds > 0 && QFileInfo(path).lastModified().secsTo(now) < min_age_seconds){
            continue;
        }
        QDir(path).removeRecursively();
    }
}


//  ---------------------------------------------------------------------
//  The download
//  ---------------------------------------------------------------------

UpdateDownload::UpdateDownload(HttpTransport& transport)
    : m_transport(transport)
{}

UpdateDownload::~UpdateDownload(){
    if (m_call){
        m_call->abort();
        m_call.reset();
    }
    m_cancel.store(true);
    if (m_worker.joinable()){
        m_worker.join();
    }
    if (m_file){
        m_file->remove();
    }
}

void UpdateDownload::finish(bool ok, const QString& error, const QString& package){
    m_running = false;
    if (m_progress){
        m_progress(ok ? Stage::DONE : Stage::FAILED, m_received, m_size);
    }
    Done done = std::move(m_done);
    m_progress = nullptr;
    if (done){
        done(ok, error, package);
    }
}

void UpdateDownload::start(
    const QString& url, const QString& sha256, qint64 size, const QString& folder,
    Progress progress, Done done
){
    if (m_running){
        return;
    }
    m_running = true;
    m_cancel.store(false);
    m_sha256 = sha256.toLower();
    m_url = url;
    m_folder = with_slash(folder);
    m_size = size;
    m_received = 0;
    m_progress = std::move(progress);
    m_done = std::move(done);
    if (m_worker.joinable()){
        m_worker.join();
    }

    auto fail_later = [this](const QString& error){
        QTimer::singleShot(0, &m_context, [this, error]{
            finish(false, error, QString());
        });
    };
    if (m_sha256.size() != 64){
        fail_later(tr_ui("The release does not say the SHA-256 of its package, so it is not installed."));
        return;
    }
    //  What an earlier attempt left behind.
    QDir(m_folder).removeRecursively();
    if (!QDir().mkpath(m_folder)){
        fail_later(tr_ui("The folder %1 could not be made.").arg(QDir::toNativeSeparators(m_folder)));
        return;
    }
    m_file = std::make_unique<QFile>(m_folder + PACKAGE_FILE_NAME + ".part");
    if (!m_file->open(QIODevice::WriteOnly | QIODevice::Truncate)){
        const QString error = in_use_or(
            m_file->fileName(),
            tr_ui("%1 could not be written: %2").arg(QDir::toNativeSeparators(m_file->fileName()), m_file->errorString())
        );
        m_file.reset();
        fail_later(error);
        return;
    }
    m_hash = std::make_unique<QCryptographicHash>(QCryptographicHash::Sha256);

    HttpRequest request;
    request.method = "GET";
    request.url = QUrl(url);
    request.headers.push_back({"user-agent", "AIPlaysAll"});
    request.headers.push_back({"accept", "application/octet-stream"});
    request.idle_timeout_ms = 60000;
    //  The file of a release is served from another host, by a redirect. The
    //  request carries nothing that must not go along.
    request.follow_redirects = true;

    if (m_progress){
        m_progress(Stage::DOWNLOADING, 0, m_size);
    }
    m_call = m_transport.send(
        request,
        [this](const QByteArray& piece){
            if (!m_file){
                return;
            }
            if (m_file->write(piece) != piece.size()){
                m_file->close();
            }
            m_hash->addData(piece);
            m_received += piece.size();
            if (m_progress){
                m_progress(Stage::DOWNLOADING, m_received, m_size);
            }
        },
        [this](const HttpResponse& response){
            std::shared_ptr<HttpCall> call = std::move(m_call);
            downloaded(response);
        }
    );
    if (!m_call){
        m_file->remove();
        m_file.reset();
        fail_later(tr_ui("There is no connection to use."));
    }
}

void UpdateDownload::downloaded(const HttpResponse& response){
    //  A connection that hands the whole body at the end (the tests).
    if (m_file && response.ok() && !response.body.isEmpty()){
        m_file->write(response.body);
        m_hash->addData(response.body);
        m_received += response.body.size();
    }
    QString error;
    if (!response.error.isEmpty()){
        error = tr_ui("The download broke off: %1").arg(response.error);
    }else if (!response.ok()){
        error = tr_ui("GitHub answered with the status %1.").arg(response.status);
    }else if (!m_file || !m_file->isOpen()){
        error = tr_ui("The package could not be written to the disk. Is it full?");
    }
    if (!error.isEmpty()){
        if (m_file){
            m_file->remove();
            m_file.reset();
        }
        finish(false, error, QString());
        return;
    }

    if (m_progress){
        m_progress(Stage::CHECKING, m_received, m_size);
    }
    m_file->close();
    const QString actual = QString::fromLatin1(m_hash->result().toHex());
    if (actual != m_sha256){
        m_file->remove();
        m_file.reset();
        finish(false, tr_ui(
            "The package that came in is not the one the release lists (its SHA-256 is different). "
            "It was deleted and nothing was installed."
        ), QString());
        return;
    }
    const QString zip = m_folder + PACKAGE_FILE_NAME;
    QFile::remove(zip);
    if (!m_file->rename(zip)){
        //  The disk had room for it: most often a virus scanner looks at it.
        const QString why = in_use_or(
            QFile::exists(zip) ? zip : m_file->fileName(),
            tr_ui("The package could not be written to the disk. Is it full?")
        );
        m_file->remove();
        m_file.reset();
        finish(false, why, QString());
        return;
    }
    m_file.reset();

    if (update_signature_required()){
        check_signature(zip);
    }else{
        unpack(zip);
    }
}

void UpdateDownload::check_signature(const QString& zip){
    //  The release and the file are taken from the address, which the program
    //  made itself from the number of the build (AIPlaysAll_Update.h).
    QString release;
    QString file;
    if (!release_and_file_of_url(m_url, release, file)){
        QFile::remove(zip);
        finish(false, tr_ui("The address of the package is not one of a release, so its signature cannot be checked. Nothing was installed."), QString());
        return;
    }
    HttpRequest request;
    request.method = "GET";
    request.url = QUrl(m_url + SIGNATURE_SUFFIX);
    request.headers.push_back({"user-agent", "AIPlaysAll"});
    request.headers.push_back({"accept", "application/octet-stream"});
    request.idle_timeout_ms = 60000;
    request.follow_redirects = true;
    m_call = m_transport.send(
        request,
        nullptr,
        [this, zip, release, file](const HttpResponse& response){
            std::shared_ptr<HttpCall> call = std::move(m_call);
            QString error;
            if (response.status == 404){
                error = tr_ui(
                    "This build is not signed (the release has no %1). "
                    "This program installs only builds that are signed by AIPlaysAll's own release workflow, so nothing was installed. "
                    "The page of the release has the build to download by hand."
                ).arg(file + SIGNATURE_SUFFIX);
            }else if (!response.error.isEmpty()){
                error = tr_ui("The signature of the package could not be downloaded: %1").arg(response.error);
            }else if (!response.ok()){
                error = tr_ui("GitHub answered with the status %1.").arg(response.status);
            }else{
                const SignatureCheck check = check_update_signature(
                    response.body.left(4096), update_public_key(), release, file, m_sha256
                );
                if (check == SignatureCheck::UNREADABLE){
                    error = tr_ui("The signature of the package cannot be read. It was deleted and nothing was installed.");
                }else if (check == SignatureCheck::WRONG){
                    error = tr_ui(
                        "The signature of the package is not right: it was not made by AIPlaysAll's own release workflow. "
                        "It was deleted and nothing was installed."
                    );
                }
            }
            if (!error.isEmpty()){
                QFile::remove(zip);
                finish(false, error, QString());
                return;
            }
            unpack(zip);
        }
    );
    if (!m_call){
        QFile::remove(zip);
        finish(false, tr_ui("There is no connection to use."), QString());
    }
}

void UpdateDownload::unpack(const QString& zip){
    //  Unpacking takes a while: not on the thread of the window.
    if (m_progress){
        m_progress(Stage::UNPACKING, m_received, m_size);
    }
    const QString folder = m_folder + "package/";
    m_worker = PoolThread([this, zip, folder]{
        QString unpack_error;
        const bool unpacked = unpack_zip(zip, folder, unpack_error, &m_cancel);
        QMetaObject::invokeMethod(&m_context, [this, unpacked, unpack_error, zip, folder]{
            if (m_worker.joinable()){
                m_worker.join();
            }
            //  The zip is not needed once it is unpacked.
            QFile::remove(zip);
            if (!unpacked){
                QDir(folder).removeRecursively();
                finish(false, unpack_error, QString());
                return;
            }
            const QString root = package_root(folder);
            if (root.isEmpty()){
                finish(false, tr_ui("The package has no %1 in it.").arg(PROGRAM_FILE_NAME), QString());
                return;
            }
            finish(true, QString(), root);
        }, Qt::QueuedConnection);
    });
}



}
}
