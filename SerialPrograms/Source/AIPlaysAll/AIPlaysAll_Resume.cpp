/*  AIPlaysAll: start the program that ran again, after a crash, a power cut
 *  or a restart of the computer (Windows Update)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include "CommonFramework/Globals.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_Resume.h"

#ifdef _WIN32
#include <Windows.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const START_IN_OPTION = "--start-in";

namespace{

const char* const NOTE_FILE = "AIPlaysAll-Running.json";
const char* const RESUMES_FILE = "AIPlaysAll-Resumes.json";
//  In the shared folder, by the main window: Windows is shutting down. The
//  installations in it end then too, and their notes stay.
const char* const SESSION_FILE = "Installations/session-ending";

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

QString with_slash(QString path){
    path = QDir::fromNativeSeparators(path);
    if (!path.isEmpty() && !path.endsWith('/')){
        path += '/';
    }
    return path;
}

QString this_folder(){
    return with_slash(QString::fromStdString(instance_data_path(shared_base_path(), current_instance())));
}

void log_line(const std::string& text, Color color = COLOR_BLUE){
    global_logger_tagged().log("Resume: " + text, color);
}

}


//  ---------------------------------------------------------------------
//  The note, and the rules
//  ---------------------------------------------------------------------

QString run_note_path(const QString& folder){
    return with_slash(folder) + NOTE_FILE;
}

bool write_run_note(const QString& folder, const RunNote& note){
    QJsonObject json;
    json.insert("game", note.game);
    json.insert("program", note.program);
    json.insert("started", (qint64)note.started);
    json.insert("alive", (qint64)note.alive);
    json.insert("resume", note.resume);
    json.insert("resumed", note.resumed);
    json.insert("build", note.build);
    QDir().mkpath(with_slash(folder));
    QSaveFile file(run_note_path(folder));
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(QJsonDocument(json).toJson());
    return file.commit();
}

bool read_run_note(const QString& folder, RunNote& note){
    QFile file(run_note_path(folder));
    if (!file.open(QIODevice::ReadOnly)){
        return false;
    }
    const QJsonObject json = QJsonDocument::fromJson(file.read(64 * 1024)).object();
    if (json.isEmpty()){
        return false;
    }
    note = RunNote();
    note.game = QString::fromStdString(list_name_now(json.value("game").toString().toStdString()));
    note.program = QString::fromStdString(program_name_now(json.value("program").toString().toStdString()));
    note.started = (int64_t)json.value("started").toDouble();
    note.alive = (int64_t)json.value("alive").toDouble();
    note.resume = json.value("resume").toBool();
    note.resumed = json.value("resumed").toBool();
    note.build = json.value("build").toString();
    return !note.game.isEmpty() && !note.program.isEmpty();
}

void remove_run_note(const QString& folder){
    QFile::remove(run_note_path(folder));
}

std::vector<int64_t> read_resumes(const QString& folder){
    std::vector<int64_t> out;
    QFile file(with_slash(folder) + RESUMES_FILE);
    if (!file.open(QIODevice::ReadOnly)){
        return out;
    }
    for (const QJsonValue& value : QJsonDocument::fromJson(file.read(64 * 1024)).array()){
        out.push_back((int64_t)value.toDouble());
    }
    return out;
}

void write_resumes(const QString& folder, const std::vector<int64_t>& times){
    QJsonArray array;
    for (int64_t time : times){
        array.append((qint64)time);
    }
    QDir().mkpath(with_slash(folder));
    QSaveFile file(with_slash(folder) + RESUMES_FILE);
    if (file.open(QIODevice::WriteOnly)){
        file.write(QJsonDocument(array).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

ResumeDecision decide_resume(
    const RunNote& note, bool option_on, int64_t now, const std::vector<int64_t>& resumes
){
    ResumeDecision out;
    if (note.game.isEmpty() || note.program.isEmpty()){
        return out;
    }
    if (!option_on || !note.resume){
        out.why = "\"Start again after a crash or a restart\" is off.";
        return out;
    }
    const int64_t last_seen = std::max(note.started, note.alive);
    if (last_seen <= 0 || now - last_seen > RESUME_MAX_AGE_MS){
        out.why = "It ended more than a day ago.";
        return out;
    }
    if (note.resumed && last_seen - note.started < RESUME_QUICK_END_MS){
        out.why = "It was started again this way and ended again within 3 minutes: starting it again would only repeat that.";
        return out;
    }
    int recent = 0;
    for (int64_t time : resumes){
        if (time > now - 60 * 60 * 1000 && time <= now){
            recent++;
        }
    }
    if (recent >= RESUMES_PER_HOUR){
        out.why = QString("It was started again %1 times in the last hour already (at most %2).")
            .arg(recent).arg(RESUMES_PER_HOUR);
        return out;
    }
    out.resume = true;
    return out;
}


//  ---------------------------------------------------------------------
//  This process
//  ---------------------------------------------------------------------

namespace{

struct State{
    std::mutex lock;
    //  At the start: what is to be started again.
    bool due = false;
    bool taken = false;
    QString game;
    QString program;
    //  The run on the programs page, while it runs.
    bool running = false;
    RunNote note;
    int64_t written = 0;
    //  The run that runs now was started by a resume.
    bool next_is_resume = false;
    bool session_ending = false;
};
State& state(){
    static State s;
    return s;
}

}

bool prepare_resume_at_start(bool option_on){
    const QString folder = this_folder();
    RunNote note;
    if (!read_run_note(folder, note)){
        return false;
    }
    //  Read once: whatever happens next, it is not followed again.
    remove_run_note(folder);
    const int64_t now = now_ms();
    std::vector<int64_t> resumes = read_resumes(folder);
    resumes.erase(
        std::remove_if(resumes.begin(), resumes.end(), [&](int64_t t){ return t <= now - 60 * 60 * 1000 || t > now; }),
        resumes.end()
    );
    const ResumeDecision decision = decide_resume(note, option_on, now, resumes);
    const std::string what = note.program.toStdString() + " (" + note.game.toStdString() + "), started " +
        QDateTime::fromMSecsSinceEpoch(note.started).toString("yyyy-MM-dd HH:mm").toStdString() +
        ", last seen running " + QDateTime::fromMSecsSinceEpoch(std::max(note.started, note.alive)).toString("yyyy-MM-dd HH:mm").toStdString();
    if (!decision.resume){
        log_line(
            "the program was ended while " + what + " ran" +
            (decision.why.isEmpty() ? std::string(".") : ": not started again. " + decision.why.toStdString())
        );
        write_resumes(folder, resumes);
        return false;
    }
    resumes.push_back(now);
    write_resumes(folder, resumes);
    log_line("the program was ended while " + what + " ran: it starts again on its page in " +
        std::to_string(RESUME_WAIT_MS / 1000) + " s (" + std::to_string(resumes.size()) + " of " +
        std::to_string(RESUMES_PER_HOUR) + " in an hour)."
    );
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.due = true;
    s.taken = false;
    s.game = note.game;
    s.program = note.program;
    return true;
}

bool resume_due(QString& game, QString& program){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    if (!s.due || s.taken){
        return false;
    }
    game = s.game;
    program = s.program;
    return true;
}

bool take_resume(const QString& game, const QString& program){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    if (!s.due || s.taken || s.game != game || s.program != program){
        return false;
    }
    s.taken = true;
    return true;
}

void resume_started(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.due = false;
    s.next_is_resume = true;
}

void resume_cancelled(){
    {
        State& s = state();
        std::lock_guard<std::mutex> lg(s.lock);
        if (!s.due){
            return;
        }
        s.due = false;
    }
    //  Not done: it does not count for the limit.
    const QString folder = this_folder();
    std::vector<int64_t> resumes = read_resumes(folder);
    if (!resumes.empty()){
        resumes.pop_back();
        write_resumes(folder, resumes);
    }
    log_line("the card was closed: the program is not started again.");
}

void run_started_here(const QString& game, const QString& program, bool resume_on){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.running = true;
    s.note = RunNote();
    s.note.game = game;
    s.note.program = program;
    s.note.started = now_ms();
    s.note.alive = s.note.started;
    s.note.resume = resume_on;
    s.note.resumed = s.next_is_resume;
    s.note.build = QString::fromStdString(PROGRAM_BUILD);
    s.next_is_resume = false;
    s.written = s.note.started;
    if (is_test_run()){
        return;
    }
    //  Without the option there is nothing to start again: no note.
    if (resume_on){
        write_run_note(this_folder(), s.note);
    }else{
        remove_run_note(this_folder());
    }
}

void run_still_running(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    const int64_t now = now_ms();
    if (!s.running || !s.note.resume || now - s.written < 60 * 1000 || is_test_run()){
        return;
    }
    s.written = now;
    s.note.alive = now;
    write_run_note(this_folder(), s.note);
}

void run_ended_here(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    const bool was = s.running;
    s.running = false;
    if (was && !is_test_run()){
        remove_run_note(this_folder());
    }
}

void note_session_ending(){
    {
        State& s = state();
        std::lock_guard<std::mutex> lg(s.lock);
        if (s.session_ending){
            return;
        }
        s.session_ending = true;
    }
    log_line("the computer is shutting down or restarting: a program that runs is started again at the next start (when the option is on).");
    if (is_overview_process() && !is_test_run()){
        //  For the installations in this window, which may not hear it themselves.
        QFile file(with_slash(QString::fromStdString(shared_base_path())) + SESSION_FILE);
        QDir().mkpath(QFileInfo(file).absolutePath());
        if (file.open(QIODevice::WriteOnly)){
            file.write(QByteArray::number((qlonglong)now_ms()));
        }
    }
}

bool session_ending(){
    {
        State& s = state();
        std::lock_guard<std::mutex> lg(s.lock);
        if (s.session_ending){
            return true;
        }
    }
    //  The main window said so (in the last five minutes).
    const QFileInfo flag(with_slash(QString::fromStdString(shared_base_path())) + SESSION_FILE);
    return flag.exists() && flag.lastModified().msecsTo(QDateTime::currentDateTime()) < 5 * 60 * 1000;
}

void watch_session_end(){
    QGuiApplication* application = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    if (application == nullptr){
        return;
    }
    QObject::connect(application, &QGuiApplication::commitDataRequest, application, [](QSessionManager&){
        note_session_ending();
    }, Qt::DirectConnection);
    //  A new start: what the last session left is old.
    if (is_overview_process() && !is_test_run()){
        QFile::remove(with_slash(QString::fromStdString(shared_base_path())) + SESSION_FILE);
    }
}

void closing_normally(){
    if (is_test_run()){
        return;
    }
    if (session_ending()){
        State& s = state();
        std::lock_guard<std::mutex> lg(s.lock);
        if (s.running){
            log_line("closed by the computer's shutdown while " + s.note.program.toStdString() + " ran: its note stays.");
        }
        return;
    }
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.running = false;
    remove_run_note(this_folder());
}


//  ---------------------------------------------------------------------
//  The main window
//  ---------------------------------------------------------------------

bool resume_pending_in(const QString& folder){
    RunNote note;
    return read_run_note(folder, note) && note.resume;
}

void forget_run_in(const QString& folder){
    if (session_ending() || is_test_run()){
        return;
    }
    remove_run_note(folder);
}


//  ---------------------------------------------------------------------
//  Windows
//  ---------------------------------------------------------------------

void apply_start_in(int argc, char* argv[]){
    for (int c = 1; c + 1 < argc; c++){
        if (std::strcmp(argv[c], START_IN_OPTION) != 0){
            continue;
        }
        const QString folder = QString::fromLocal8Bit(argv[c + 1]);
        std::error_code error;
        std::filesystem::current_path(std::filesystem::path(folder.toStdWString()), error);
        return;
    }
}

QStringList restart_arguments(){
    return QStringList{
        "--host",
        START_IN_OPTION, QDir::toNativeSeparators(QDir::cleanPath(QString::fromStdString(shared_base_path()))),
    };
}

namespace{

#ifdef _WIN32
const char* const RUN_KEY = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const char* const RUN_NAME = "AIPlaysAll";

QString quoted(const QString& text){
    return text.contains(' ') || text.isEmpty() ? "\"" + text + "\"" : text;
}
QString command_line(const QStringList& arguments){
    QStringList parts;
    for (const QString& argument : arguments){
        parts << quoted(argument);
    }
    return parts.join(' ');
}
#endif

}

void set_start_with_windows(bool on){
#ifdef _WIN32
    if (is_test_run() || !is_main_instance()){
        return;
    }
    QSettings run(RUN_KEY, QSettings::NativeFormat);
    if (on){
        const QString value = quoted(QDir::toNativeSeparators(QCoreApplication::applicationFilePath())) + " " + command_line(restart_arguments());
        if (run.value(RUN_NAME).toString() != value){
            run.setValue(RUN_NAME, value);
            log_line("Windows starts AIPlaysAll at sign-in: " + value.toStdString());
        }
    }else if (run.contains(RUN_NAME)){
        //  Only our own: the same program.
        const QString value = run.value(RUN_NAME).toString();
        if (value.contains(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()), Qt::CaseInsensitive)){
            run.remove(RUN_NAME);
            log_line("Windows no longer starts AIPlaysAll at sign-in.");
        }
    }
#else
    (void)on;
#endif
}

bool starts_with_windows(){
#ifdef _WIN32
    QSettings run(RUN_KEY, QSettings::NativeFormat);
    return run.value(RUN_NAME).toString().contains(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()), Qt::CaseInsensitive);
#else
    return false;
#endif
}

void register_restart_with_windows(bool on){
#ifdef _WIN32
    if (is_test_run()){
        return;
    }
    if (!on){
        UnregisterApplicationRestart();
        return;
    }
    //  Not after a crash or a hang (the main window starts installations
    //  again itself), only after a restart for an update.
    const std::wstring line = command_line(restart_arguments()).toStdWString();
    const HRESULT result = RegisterApplicationRestart(line.c_str(), RESTART_NO_CRASH | RESTART_NO_HANG | RESTART_NO_PATCH);
    if (result != S_OK){
        log_line("Windows could not be asked to start the program again after an update restart.", COLOR_ORANGE);
    }
#else
    (void)on;
#endif
}


}
}
