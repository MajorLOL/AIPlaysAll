/*  AIPlaysAll: go back to the build that ran before the last update
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QTimer>
#include "CommonFramework/Globals.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_UpdateDialog.h"
#include "AIPlaysAll_Updater.h"
#include "AIPlaysAll_Rollback.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const PREVIOUS_BUILD_FOLDER = "previous";

namespace{

const char* const BUILD_FILE = "build.txt";             //  in Updates/previous/
const char* const RUNNING_FILE = "running-build.txt";   //  in Updates/: the build that ran last
const char* const STARTS_FILE = "starts.json";          //  in Updates/

QString with_slash(QString path){
    path = QDir::fromNativeSeparators(path);
    if (!path.isEmpty() && !path.endsWith('/')){
        path += '/';
    }
    return path;
}

QString data_folder(){
    return with_slash(QString::fromStdString(shared_base_path()));
}

void log_line(const std::string& text, Color color = COLOR_BLUE){
    global_logger_tagged().log("Previous build: " + text, color);
}

QString read_text(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return QString();
    }
    return QString::fromUtf8(file.read(256)).trimmed();
}

bool write_text(const QString& path, const QByteArray& text){
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    file.write(text);
    return file.commit();
}

//  Counting the starts: only in installation 1's own process.
bool g_counting = false;
QString g_starts_file;

}


QString keep_previous_build(const QString& data, const QString& backup, const QString& running_from){
    const QString updates = updates_folder(with_slash(data));
    const QString previous = updates + PREVIOUS_BUILD_FOLDER + "/";
    //  Going back with a build that knows this: it runs from that folder.
    if (QDir::cleanPath(running_from).startsWith(QDir::cleanPath(previous), Qt::CaseInsensitive)){
        return "The build before is not kept: this update ran from it.";
    }
    if (package_root(backup).isEmpty()){
        return "The build before is not kept: the backup has no " + QString(PROGRAM_FILE_NAME) + ".";
    }
    //  The build that ran before (it wrote its number at its start).
    const QString build = read_text(updates + RUNNING_FILE);
    QDir(previous).removeRecursively();
    QDir().mkpath(previous);
    if (!QDir().rename(QDir::cleanPath(backup), previous + "files")){
        QDir(previous).removeRecursively();
        return "The build before could not be kept: its files could not be moved.";
    }
    write_text(previous + BUILD_FILE, build.toUtf8());
    return "The build before (" + (build.isEmpty() ? QString("its number is not known") : build) +
        ") is kept in " + previous + "files to go back to.";
}

PreviousBuild previous_build(const QString& data){
    PreviousBuild out;
    const QString previous = updates_folder(with_slash(data)) + PREVIOUS_BUILD_FOLDER + "/";
    out.files = package_root(previous + "files/");
    out.available = !out.files.isEmpty();
    out.build = read_text(previous + BUILD_FILE);
    return out;
}

PreviousBuild previous_build(){
    return previous_build(data_folder());
}


namespace{

//  The old AIPlaysAll.exe, to put itself back once this program has closed.
bool start_old_build(const PreviousBuild& previous, QString& error){
    const QString program = previous.files + PROGRAM_FILE_NAME;
    const UpdateTarget target = this_program();
    QStringList arguments{
        APPLY_UPDATE_OPTION,
        "--target", QDir::toNativeSeparators(QDir::cleanPath(target.program)),
        "--data", QDir::toNativeSeparators(QDir::cleanPath(target.data)),
        "--wait-pid", QString::number(QCoreApplication::applicationPid()),
        "--build", previous.build.isEmpty() ? QString("previous") : previous.build,
        "--restart",
    };
    arguments += target.restart;
    if (!QProcess::startDetached(program, arguments, previous.files)){
        error = tr_ui("The build before could not be started to put itself back.");
        return false;
    }
    return true;
}

}

bool go_back_to_previous_build(QString& error){
    const PreviousBuild previous = previous_build();
    if (!previous.available){
        error = tr_ui("There is no build to go back to: it is kept after an update by the program itself, until the next one.");
        return false;
    }
    if (!start_old_build(previous, error)){
        log_line(error.toStdString(), COLOR_RED);
        return false;
    }
    //  The build it goes back from is not offered again at the start (a later one is).
    const QString from = QString::fromStdString(PROGRAM_BUILD);
    if (build_of_this_program(from) > 0){
        set_skipped_update(from);
    }
    log_line("going back from build " + from.toStdString() + " to " +
        (previous.build.isEmpty() ? std::string("the build before") : "build " + previous.build.toStdString()) +
        ": the program closes.");
    //  The other installations and the main window use the same files: they close too.
    InstanceRegistry registry(shared_base_path());
    for (const InstanceInfo& info : registry.list(QDateTime::currentMSecsSinceEpoch(), false)){
        if (info.running && info.id.toStdString() != current_instance()){
            close_instance(info.id);
        }
    }
    close_instances_overview();
    QTimer::singleShot(800, qApp, []{
        close_instance_windows();
    });
    return true;
}


int note_start(const QString& data, const QString& build){
    if (is_test_run() || !is_main_instance() || is_overview_process()){
        return 0;
    }
    const QString updates = updates_folder(with_slash(data));
    //  For the next update: the build that ran before it.
    write_text(updates + RUNNING_FILE, build.toUtf8());
    g_counting = true;
    g_starts_file = updates + STARTS_FILE;
    int before = 0;
    {
        QFile file(g_starts_file);
        if (file.open(QIODevice::ReadOnly)){
            const QJsonObject json = QJsonDocument::fromJson(file.read(4096)).object();
            if (json.value("build").toString() == build){
                before = json.value("unfinished").toInt();
            }
        }
    }
    QJsonObject json;
    json.insert("build", build);
    json.insert("unfinished", before + 1);
    json.insert("time", QDateTime::currentDateTime().toString(Qt::ISODate));
    write_text(g_starts_file, QJsonDocument(json).toJson());
    if (before > 0){
        log_line("the last " + std::to_string(before) + " start(s) of build " + build.toStdString() +
            " ended before the window was up for a minute.", before >= FAILED_STARTS_TO_OFFER ? COLOR_RED : COLOR_ORANGE);
    }
    return before;
}

void start_went_well(){
    if (!g_counting){
        return;
    }
    g_counting = false;
    QFile::remove(g_starts_file);
}


bool offer_rollback_at_start(const QString& build){
    const int failed = note_start(data_folder(), build);
    if (failed < FAILED_STARTS_TO_OFFER){
        return false;
    }
    const PreviousBuild previous = previous_build();
    if (!previous.available || previous.build == build){
        return false;
    }
    const QString before = previous.build.isEmpty() ? tr_ui("the build before") : tr_ui("build %1").arg(previous.build);
    //  A window of its own: there is no main window yet (the start is what fails).
    QMessageBox box;
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle("AIPlaysAll");
    box.setText(tr_ui("AIPlaysAll did not start properly the last %1 times.").arg(failed));
    box.setInformativeText(
        tr_ui("This is build %1. Go back to %2, the build you had before the last update? "
            "Your settings stay. You can update again later in About.").arg(build, before)
    );
    QPushButton* back = box.addButton(tr_ui("Go back to %1").arg(before), QMessageBox::AcceptRole);
    QPushButton* anyway = box.addButton(tr_ui("Start anyway"), QMessageBox::RejectRole);
    box.setDefaultButton(back);
    box.setEscapeButton(anyway);
    box.setWindowFlag(Qt::WindowStaysOnTopHint, true);
    box.exec();
    if (box.clickedButton() != back){
        log_line("started anyway after " + std::to_string(failed) + " starts that did not go well.");
        return false;
    }
    QString error;
    if (!start_old_build(previous, error)){
        log_line(error.toStdString(), COLOR_RED);
        QMessageBox::warning(nullptr, "AIPlaysAll", error);
        return false;
    }
    if (build_of_this_program(build) > 0){
        set_skipped_update(build);
    }
    //  Not a start that failed: what comes next is the old build.
    start_went_well();
    //  The main window (and its other installations) use the same files: they close too.
    close_instances_overview();
    log_line("going back from build " + build.toStdString() + " to " + before.toStdString() + " at the start.");
    return true;
}


}
}
