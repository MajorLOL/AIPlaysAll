/*  AIPlaysAll Save Backup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Copies of the save of the game in the built-in mGBA, and of the list of the
 *  runs (AIPlaysAll_RunStats.h), every so many hours: in SaveBackups/<game>/,
 *  the newest few. A console gives no save away, so there is nothing to copy
 *  there.
 *
 *  The save comes from the emulator itself, never from the .sav file while the
 *  game or a save state writes it, and only when it stood still for ten
 *  seconds. While a program plays a run of its own beside the player's game
 *  (MgbaBuiltIn::set_aside()), it is still the player's save that is copied.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SaveBackup_H
#define PokemonAutomation_AIPlaysAll_SaveBackup_H

#include <stdint.h>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"

namespace PokemonAutomation{

class Logger;
class UnitTestDatabase;

namespace AIPlaysAll{

class MgbaBuiltIn;


//  On the settings page.
class SaveBackupOption : public GroupOption{
public:
    SaveBackupOption();

    SimpleIntegerOption<uint16_t> HOURS;    //  0: no copies
    SimpleIntegerOption<uint16_t> KEEP;
};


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
    std::thread m_thread;
};


void add_tests_SaveBackup(UnitTestDatabase& database);


}
}
#endif
