/*  AIPlaysAll Save Backup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <exception>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTemporaryDir>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll_RunStats.h"
#include "AIPlaysAll_SaveBackup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


SaveBackupOption::SaveBackupOption()
    : GroupOption("Copies of the Save (built-in mGBA)", LockMode::UNLOCK_WHILE_RUNNING)
    , HOURS(
        "<b>Copy the save every so many hours:</b><br>"
        "Only of a game in the built-in mGBA, and only when the save changed; the list of your runs is copied with it. "
        "The copies are in the folder SaveBackups. 0: no copies.",
        LockMode::UNLOCK_WHILE_RUNNING,
        6, 0, 720
    )
    , KEEP(
        "<b>Copies to keep of each game:</b><br>The oldest go first.",
        LockMode::UNLOCK_WHILE_RUNNING,
        20, 1, 1000
    )
{
    PA_ADD_OPTION(HOURS);
    PA_ADD_OPTION(KEEP);
}


namespace{

const char* const RUNS_END = "-Runs.jsonl";

//  The copies in this folder, the oldest first. Only files with a name of our
//  own ("20261227-140510123456.sav"), so nothing else is ever removed.
QStringList copies_in(const QDir& folder){
    QStringList ret;
    for (const QString& name : folder.entryList({"*.sav"}, QDir::Files, QDir::Name)){
        const QString stamp = name.chopped(4);
        const bool ours = stamp.size() >= 15 && stamp[8] == '-' &&
            std::all_of(stamp.begin(), stamp.end(), [](QChar c){ return c == '-' || (c >= '0' && c <= '9'); });
        if (ours){
            ret += name;
        }
    }
    return ret;
}

//  A cartridge that was never saved on is all ones.
bool has_save(const std::vector<uint8_t>& save){
    return std::any_of(save.begin(), save.end(), [](uint8_t byte){ return byte != 0xFF; });
}

}


SaveBackups::SaveBackups(Logger& logger, std::string folder, std::string runs)
    : m_logger(logger)
    , m_folder(std::move(folder))
    , m_runs(std::move(runs))
{
    //  Goes on from the copies of the last time.
    const QDir dir(QString::fromStdString(m_folder));
    const QStringList copies = copies_in(dir);
    if (copies.isEmpty()){
        return;
    }
    QFile file(dir.filePath(copies.back()));
    if (file.open(QIODevice::ReadOnly)){
        const QByteArray bytes = file.readAll();
        m_copied.assign(bytes.begin(), bytes.end());
        m_copied_at = QFileInfo(file).lastModified().toMSecsSinceEpoch();
    }
}

std::string SaveBackups::look(int64_t now_ms, const std::vector<uint8_t>& save, int64_t every_ms, size_t keep){
    const bool still = save == m_seen;
    m_seen = save;
    if (!still || save == m_copied || !has_save(save)){
        return "";
    }
    //  A clock that was set back does not stop the copies.
    if (m_copied_at != 0 && now_ms >= m_copied_at && now_ms - m_copied_at < every_ms){
        return "";
    }
    //  Also when it goes wrong: the next try is as many hours later.
    m_copied_at = now_ms;
    const std::string file = copy(save);
    if (!file.empty()){
        m_copied = save;
        remove_old(keep);
    }
    return file;
}

std::string SaveBackups::copy(const std::vector<uint8_t>& save){
    const std::string stamp = now_to_filestring();
    const QString file = QString::fromStdString(m_folder + stamp + ".sav");
    QDir().mkpath(QString::fromStdString(m_folder));

    QSaveFile out(file);
    const bool saved = out.open(QIODevice::WriteOnly) &&
        out.write((const char*)save.data(), (qint64)save.size()) == (qint64)save.size() &&
        out.commit();
    if (!saved){
        m_logger.log(
            "The copy of the save could not be written in " + m_folder + ": " + out.errorString().toStdString(),
            COLOR_ORANGE
        );
        return "";
    }
    const QString runs = QString::fromStdString(m_runs);
    if (!runs.isEmpty() && QFile::exists(runs)){
        if (!QFile::copy(runs, QString::fromStdString(m_folder + stamp + RUNS_END))){
            m_logger.log("The list of the runs could not be copied to " + m_folder, COLOR_ORANGE);
        }
    }
    m_logger.log("A copy of the save: " + file.toStdString(), COLOR_BLUE);
    return file.toStdString();
}

void SaveBackups::remove_old(size_t keep){
    QDir dir(QString::fromStdString(m_folder));
    QStringList copies = copies_in(dir);
    while ((size_t)copies.size() > keep){
        const QString oldest = copies.takeFirst();
        dir.remove(oldest);
        dir.remove(oldest.chopped(4) + RUNS_END);
    }
}



SaveBackupWatch::SaveBackupWatch(std::weak_ptr<MgbaBuiltIn> emulator)
    : m_emulator(std::move(emulator))
    , m_thread([this]{ run(); })
{}
SaveBackupWatch::~SaveBackupWatch(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    m_thread.join();
}

void SaveBackupWatch::run(){
    std::string game;
    if (const std::shared_ptr<MgbaBuiltIn> emulator = m_emulator.lock()){
        game = QFileInfo(QString::fromStdString(emulator->rom_path())).completeBaseName().toStdString();
    }
    if (game.empty()){
        return;
    }
    Logger& logger = global_logger_tagged();
    try{
        SaveBackups backups(logger, shared_base_path() + "SaveBackups/" + game + "/", RunStats::runs_path().toStdString());
        const SaveBackupOption& option = *GlobalSettings::instance().SAVE_BACKUPS;
        while (true){
            {
                std::unique_lock<Mutex> lg(m_lock);
                if (m_cv.wait_for(lg, std::chrono::seconds(10), [this]{ return m_stopping; })){
                    return;
                }
            }
            const int64_t hours = option.HOURS;
            const std::shared_ptr<MgbaBuiltIn> emulator = m_emulator.lock();
            if (!emulator){
                return;
            }
            if (hours > 0){
                backups.look(
                    QDateTime::currentMSecsSinceEpoch(), emulator->players_save_data(),
                    hours * 3600 * 1000, option.KEEP
                );
            }
        }
    }catch (const std::exception& e){
        logger.log(std::string("No copies of the save are made: ") + e.what(), COLOR_RED);
    }
}



namespace{

class Test_SaveBackup : public UnitTest{
public:
    Test_SaveBackup()
        : UnitTest("AIPlaysAll::SaveBackup")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        QTemporaryDir temp;
        if (!temp.isValid()){
            return "There is no temporary folder.";
        }
        const QString root = temp.path() + "/";
        const std::string folder = root.toStdString() + "SaveBackups/Game/";
        {
            QFile runs(root + "Runs.jsonl");
            if (!runs.open(QIODevice::WriteOnly) || runs.write("{}\n") != 3){
                return "The temporary folder cannot be written.";
            }
        }
        const std::string runs = (root + "Runs.jsonl").toStdString();
        const int64_t HOUR = 3600 * 1000;
        const int64_t start = QDateTime::currentMSecsSinceEpoch();
        const std::vector<uint8_t> empty(1024, 0xFF);
        auto save = [](uint8_t number){
            std::vector<uint8_t> ret(1024, 0xFF);
            ret[10] = number;
            return ret;
        };
        auto files = [&]{
            return QDir(QString::fromStdString(folder)).entryList(QDir::Files).size();
        };

        std::string failures;
        auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += (failures.empty() ? "" : ", ") + std::string(what);
            }
        };
        std::string second;
        {
            SaveBackups backups(logger, folder, runs);
            check(backups.look(start, empty, HOUR, 2).empty() && backups.look(start, empty, HOUR, 2).empty(), "an empty cartridge");
            check(backups.look(start, save(1), HOUR, 2).empty(), "a save that just changed");
            check(!backups.look(start + 1, save(1), HOUR, 2).empty(), "the first copy");
            check(files() == 2, "with the runs");
            check(backups.look(start + 2 * HOUR, save(1), HOUR, 2).empty(), "the same save twice");
            backups.look(start + 2, save(2), HOUR, 2);
            check(backups.look(start + 3, save(2), HOUR, 2).empty(), "a copy too soon");
            second = backups.look(start + HOUR + 3, save(2), HOUR, 2);
            check(!second.empty(), "the second copy");
        }
        {
            //  The next time that the program starts.
            SaveBackups backups(logger, folder, runs);
            backups.look(start, save(2), HOUR, 2);
            check(backups.look(start + 9 * HOUR, save(2), HOUR, 2).empty(), "it knows the last copy");
            QFile other(QString::fromStdString(folder + "mine.sav"));
            check(other.open(QIODevice::WriteOnly), "a file of the player");
            other.close();
            backups.look(start + 9 * HOUR, save(3), HOUR, 2);
            const std::string third = backups.look(start + 9 * HOUR, save(3), HOUR, 2);
            check(!third.empty() && QFile::exists(QString::fromStdString(second)), "the third copy");
            check(files() == 5, "two copies stay, and the file of the player");
            QFile file(QString::fromStdString(third));
            check(file.open(QIODevice::ReadOnly) && (uint8_t)file.readAll()[10] == 3, "the copy is the save");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SaveBackup(UnitTestDatabase& database){
    database.add<Test_SaveBackup>();
}


}
}
