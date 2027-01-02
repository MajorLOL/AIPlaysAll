/*  AIPlaysAll Save Backup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <exception>
#include <set>
#include <utility>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSaveFile>
#include <QTemporaryDir>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll_RunStats.h"
#include "AIPlaysAll_SaveBackup.h"
#include "AIPlaysAll_StoryProgress.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


SaveCopiesOption::SaveCopiesOption()
    : UiState<SaveCopiesOption, ConfigOption>(LockMode::UNLOCK_WHILE_RUNNING)
{}


SaveBackupOption::SaveBackupOption()
    : GroupOption("Copies of Your Saves", LockMode::UNLOCK_WHILE_RUNNING)
    , HOURS(
        "<b>Copy a save every so many hours:</b><br>"
        "Only when it changed. Of a game in the built-in mGBA (the list of your runs is copied with it), and of a modded "
        "Switch when that is on below. The copies are in the folder SaveBackups. 0: no copies.",
        LockMode::UNLOCK_WHILE_RUNNING,
        1, 0, 720
    )
    , KEEP(
        "<b>Copies to keep of each game:</b><br>"
        "The newest ones. Of the 30 days before those, the last copy of each day stays too.",
        LockMode::UNLOCK_WHILE_RUNNING,
        20, 1, 1000
    )
    , SWITCH_ON(
        "<b>Modded Switch: copy a save when its game is closed (experimental)</b><br>"
        "Only for a Switch with custom firmware that runs ftpsrv: see \"Set up the modded Switch\" in the list of the copies. "
        "While a game is open the Switch gives its save to nobody else, so a copy is made when you close the game, and when "
        "a program closes it to start it again.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , SWITCH_HOST(
        false,
        "<b>Modded Switch: its address</b><br>Empty: the address of sys-botbase from the setup.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "", "192.168.1.90"
    )
    , SWITCH_PORT(
        "<b>Modded Switch: the port of ftpsrv</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        21, 1, 65535
    )
    , SWITCH_USER(
        false,
        "<b>Modded Switch: the user of ftpsrv</b><br>As in its config.ini.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "aiplaysall", "aiplaysall"
    )
    , SWITCH_PASSWORD(
        true,
        "<b>Modded Switch: the password of ftpsrv</b><br>As in its config.ini.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "", ""
    )
{
    PA_ADD_OPTION(COPIES);
    //  (Until 2 January 2027 this was "HOURS", 6 unless you changed it: see
    //  load_json().)
    add_option(HOURS, "EVERY_HOURS");
    PA_ADD_OPTION(KEEP);
    PA_ADD_OPTION(SWITCH_ON);
    PA_ADD_OPTION(SWITCH_HOST);
    PA_ADD_OPTION(SWITCH_PORT);
    PA_ADD_OPTION(SWITCH_USER);
    PA_ADD_OPTION(SWITCH_PASSWORD);
}
void SaveBackupOption::load_json(const JsonValue& json){
    GroupOption::load_json(json);
    const JsonObject* obj = json.to_object();
    if (obj == nullptr || obj->get_value("EVERY_HOURS") != nullptr){
        return;
    }
    //  A number of your own stays; the 6 of before becomes the 1 of now.
    uint16_t hours = 6;
    if (obj->read_integer(hours, "HOURS", 0, 720) && hours != 6){
        HOURS.set(hours);
    }
}


std::string save_copies_folder(){
    return shared_base_path() + "SaveBackups/";
}

QStringList save_copies_in(const QDir& folder, const QString& ending){
    QStringList ret;
    for (const QString& name : folder.entryList({"*" + ending}, QDir::Files, QDir::Name)){
        const QString stamp = name.chopped(ending.size());
        const bool ours = stamp.size() >= 15 && stamp[8] == '-' &&
            std::all_of(stamp.begin(), stamp.end(), [](QChar c){ return c == '-' || (c >= '0' && c <= '9'); });
        if (ours){
            ret += name;
        }
    }
    return ret;
}

QStringList save_copies_to_remove(const QStringList& copies, size_t keep){
    const size_t DAYS = 30;
    QStringList ret;
    std::set<QString> newest;
    std::set<QString> days;
    for (qsizetype c = copies.size(); c-- > 0;){
        const QString day = copies[c].left(8);
        if ((size_t)(copies.size() - c) <= keep){
            //  (The day of a newest copy has its last one.)
            newest.insert(day);
            continue;
        }
        if (newest.count(day) != 0 || days.count(day) != 0 || days.size() >= DAYS){
            ret.prepend(copies[c]);
        }else{
            days.insert(day);
        }
    }
    return ret;
}

QString save_copy_time_text(const QString& file_name){
    const QDateTime when = QDateTime::fromString(file_name.left(15), "yyyyMMdd-HHmmss");
    return when.isValid() ? QLocale().toString(when, QLocale::ShortFormat) : file_name;
}


namespace{

const char* const RUNS_END = "-Runs.jsonl";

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
    const QStringList copies = save_copies_in(dir, ".sav");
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

bool SaveBackups::copy_now(const std::vector<uint8_t>& save, size_t keep){
    if (save == m_copied || !has_save(save)){
        return true;
    }
    if (copy(save).empty()){
        return false;
    }
    m_copied = save;
    m_copied_at = QDateTime::currentMSecsSinceEpoch();
    remove_old(keep);
    return true;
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
    for (const QString& name : save_copies_to_remove(save_copies_in(dir, ".sav"), keep)){
        dir.remove(name);
        dir.remove(name.chopped(4) + RUNS_END);
    }
}



namespace{
QString game_of(const MgbaBuiltIn& emulator){
    return QFileInfo(QString::fromStdString(emulator.rom_path())).completeBaseName();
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
        game = game_of(*emulator).toStdString();
    }
    if (game.empty()){
        return;
    }
    Logger& logger = global_logger_tagged();
    try{
        SaveBackups backups(logger, save_copies_folder() + game + "/", RunStats::runs_path().toStdString());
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



QString open_emulator_game(){
    const std::shared_ptr<MgbaBuiltIn> emulator = running_builtin_mgba();
    return emulator && emulator->ok() ? game_of(*emulator) : QString();
}

namespace{

//  The copies of this game, from now: what is on the disk.
SaveBackups backups_of(Logger& logger, const QString& game){
    return SaveBackups(
        logger, save_copies_folder() + game.toStdString() + "/", RunStats::runs_path().toStdString()
    );
}

QString open_it_first(const QString& game){
    return tr_ui(
        "%1 is not open. Open one of its programs, choose \"Built-in mGBA\" there as the video input, and come back here."
    ).arg(game);
}

}

QString copy_emulator_save_now(Logger& logger, const QString& game){
    const std::shared_ptr<MgbaBuiltIn> emulator = running_builtin_mgba();
    if (!emulator || !emulator->ok() || game_of(*emulator) != game){
        return open_it_first(game);
    }
    const size_t keep = GlobalSettings::instance().SAVE_BACKUPS->KEEP;
    return backups_of(logger, game).copy_now(emulator->players_save_data(), keep)
        ? QString()
        : tr_ui("The copy could not be written. Is the disk full?");
}

QString put_back_emulator_save(Logger& logger, const QString& game, const QString& file){
    if (program_run().running){
        return tr_ui("A program is running. Stop it first.");
    }
    const std::shared_ptr<MgbaBuiltIn> emulator = running_builtin_mgba();
    if (!emulator || !emulator->ok() || game_of(*emulator) != game){
        return open_it_first(game);
    }
    QFile copy(file);
    if (!copy.open(QIODevice::ReadOnly)){
        return tr_ui("The copy cannot be read: %1").arg(copy.errorString());
    }
    const QByteArray bytes = copy.readAll();
    const std::vector<uint8_t> save(bytes.begin(), bytes.end());
    copy.close();
    if (!has_save(save)){
        return tr_ui("There is no save in this copy.");
    }
    //  First a copy of what is there now, so that this can be undone too.
    //  (Every copy stays this time: the one that is put back may be the oldest.)
    SaveBackups backups = backups_of(logger, game);
    if (!backups.copy_now(emulator->players_save_data(), SIZE_MAX)){
        return tr_ui("The save of now could not be copied first, so nothing was changed. Is the disk full?");
    }
    std::vector<uint8_t> before;
    const std::string error = emulator->put_back_save(save, before);
    if (!error.empty()){
        return tr_ui("The save could not be put back: %1").arg(QString::fromStdString(error));
    }
    //  (The game could have saved in between.)
    (void)backups.copy_now(before, SIZE_MAX);
    return QString();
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
            //  (The first one goes: it is of the same day.)
            check(files() == 5, "two copies stay, and the file of the player");
            QFile file(QString::fromStdString(third));
            check(file.open(QIODevice::ReadOnly) && (uint8_t)file.readAll()[10] == 3, "the copy is the save");

            //  By hand.
            check(backups.copy_now(save(3), 9) && files() == 5, "no second copy of the same save by hand");
            check(backups.copy_now(empty, 9) && files() == 5, "no copy of an empty cartridge by hand");
            check(backups.copy_now(save(4), 9) && files() == 7, "a copy by hand, whenever the last one was");
        }
        {
            //  Two of today, and of 40 days before that two each.
            QStringList copies;
            const QDate today(2027, 1, 2);
            for (int day = 40; day >= 0; day--){
                const QString date = today.addDays(-day).toString("yyyyMMdd");
                copies << date + "-080000000001.sav" << date + "-200000000001.sav";
            }
            const QStringList gone = save_copies_to_remove(copies, 3);
            QStringList stay;
            for (const QString& name : copies){
                if (!gone.contains(name)){
                    stay << name;
                }
            }
            check(stay.size() == 33, "the newest three, and one of each day before");
            check(stay.contains("20270102-080000000001.sav") && stay.contains("20270101-200000000001.sav"), "the newest");
            check(stay.contains("20261231-200000000001.sav") && !stay.contains("20261231-080000000001.sav"), "the last one of a day");
            check(!stay.contains("20261201-200000000001.sav"), "not for ever");
            check(save_copies_to_remove(copies, 100).isEmpty() && save_copies_to_remove({}, 3).isEmpty(), "nothing to remove");
        }
        {
            //  The settings of an older build: its 6 hours become the 1 of now.
            SaveBackupOption option;
            JsonObject old;
            old["HOURS"] = 6;
            old["KEEP"] = 7;
            option.load_json(old.clone());
            check(option.HOURS == 1 && option.KEEP == 7, "the hours of an older build");
            old["HOURS"] = 24;
            option.load_json(old.clone());
            check(option.HOURS == 24, "hours of your own");
            SaveBackupOption again;
            again.load_json(option.to_json());
            check(again.HOURS == 24, "they stay");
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
