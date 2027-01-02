/*  AIPlaysAll Save Backup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Copies of your saves, so that you can always go back to an older one: in
 *  SaveBackups/, the newest few of each game and one of each day before.
 *
 *    - Of the game in the built-in mGBA, every so many hours, in
 *      SaveBackups/<game>/, with the list of the runs (AIPlaysAll_RunStats.h).
 *      put_back_emulator_save() puts one back.
 *    - Of a modded Switch, when a game is closed (AIPlaysAll_SwitchSaves.h).
 *
 *  An ordinary console gives no save away, so there is nothing to copy there.
 *
 *  The save of the built-in mGBA comes from the emulator itself, never from the
 *  .sav file while the game or a save state writes it, and only when it stood
 *  still for ten seconds. While a program plays a run of its own beside the
 *  player's game (MgbaBuiltIn::set_aside()), it is still the player's save that
 *  is copied.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SaveBackup_H
#define PokemonAutomation_AIPlaysAll_SaveBackup_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include <QDir>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PoolThread.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StringOption.h"

namespace PokemonAutomation{

class Logger;
class UnitTestDatabase;

namespace AIPlaysAll{

class MgbaBuiltIn;


//  An option that holds nothing: its widget is the button that opens the list
//  of the copies (AIPlaysAll_SaveBackupPanel.h).
class SaveCopiesOption : public UiState<SaveCopiesOption, ConfigOption>{
public:
    SaveCopiesOption();
};


//  On the settings page.
class SaveBackupOption : public GroupOption{
public:
    SaveBackupOption();
    virtual void load_json(const JsonValue& json) override;

    SaveCopiesOption COPIES;
    SimpleIntegerOption<uint16_t> HOURS;    //  0: no copies
    SimpleIntegerOption<uint16_t> KEEP;

    //  The modded Switch (AIPlaysAll_SwitchSaves.h).
    BooleanCheckBoxOption SWITCH_ON;
    StringOption SWITCH_HOST;               //  empty: the one of the setup
    SimpleIntegerOption<uint16_t> SWITCH_PORT;
    StringOption SWITCH_USER;
    StringOption SWITCH_PASSWORD;
};


//  Where all copies are: ".../SaveBackups/".
std::string save_copies_folder();

//  The copies in this folder, the oldest first: files with a name of our own
//  ("20261227-140510123456.sav"), so that nothing else is ever removed.
//  "ending": ".sav".
QStringList save_copies_in(const QDir& folder, const QString& ending);

//  Which of these copies (the oldest first) go: all but the newest "keep", and
//  of the days before those the last one of each, for 30 such days.
QStringList save_copies_to_remove(const QStringList& copies, size_t keep);

//  When a copy was made, in words of the user's own computer.
QString save_copy_time_text(const QString& file_name);


//  The copies of one game.
class SaveBackups{
public:
    //  "folder": where the copies go, with a slash at the end. "runs": the file
    //  that is copied next to each save, empty for none.
    SaveBackups(Logger& logger, std::string folder, std::string runs);

    //  A look at the save. Makes a copy when the save is the same as at the
    //  look before (nothing is being written), is not the one that was copied
    //  last, and that one is at least "every_ms" old. Then only the newest
    //  "keep" copies stay. Returns the new file, or an empty string.
    std::string look(int64_t now_ms, const std::vector<uint8_t>& save, int64_t every_ms, size_t keep);

    //  Makes a copy of this save now, whenever the last one was, unless the
    //  newest copy is the same. False: it could not be written.
    bool copy_now(const std::vector<uint8_t>& save, size_t keep);

private:
    std::string copy(const std::vector<uint8_t>& save);
    void remove_old(size_t keep);

    Logger& m_logger;
    std::string m_folder;
    std::string m_runs;
    std::vector<uint8_t> m_seen;
    std::vector<uint8_t> m_copied;
    int64_t m_copied_at = 0;        //  0: never
};


//  Looks at the save of this emulator every ten seconds until it is destroyed.
class SaveBackupWatch{
public:
    explicit SaveBackupWatch(std::weak_ptr<MgbaBuiltIn> emulator);
    ~SaveBackupWatch();
    SaveBackupWatch(const SaveBackupWatch&) = delete;
    void operator=(const SaveBackupWatch&) = delete;

private:
    void run();

    std::weak_ptr<MgbaBuiltIn> m_emulator;
    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;
    PoolThread m_thread;
};


//  For the list of the copies. "game" is the name of the folder (that of the
//  game's file without its extension). Both return an empty string, or why not,
//  for the user (translated).
QString copy_emulator_save_now(Logger& logger, const QString& game);
//  The game has to be open in the built-in mGBA. What is in it now is copied
//  first; then it starts anew with the save in "file".
QString put_back_emulator_save(Logger& logger, const QString& game, const QString& file);
//  The game in the built-in mGBA, empty if none is open.
QString open_emulator_game();


void add_tests_SaveBackup(UnitTestDatabase& database);


}
}
#endif
