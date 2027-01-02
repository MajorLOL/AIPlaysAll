/*  AIPlaysAll: copies of the saves of a modded Switch (experimental)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Only for a Switch with custom firmware that runs ftpsrv in the background
 *  (https://github.com/ITotalJustice/ftpsrv, a separate project, MIT): an FTP
 *  server that shows the saves as folders, and each save of a game as one zip.
 *  An ordinary Switch gives its saves to nobody.
 *
 *  While a game is open the Switch gives its save to nobody else, and a save
 *  that is being read cannot be opened by its game. So a save is only copied
 *  while no game is open:
 *
 *    - when you close a game yourself, and no program runs here,
 *    - when a program closes the game to start it again (not more often than
 *      every so many hours): close_game_from_home() waits for the copy,
 *    - of every game at once, when you ask for it.
 *
 *  The copies are in SaveBackups/Modded Switch/<game>/<user>/, as ordinary zips.
 *  ftpsrv cannot write a save. To put one back, the copy is sent to the folder
 *  of the save manager JKSV on the SD card, and JKSV puts it back.
 *
 *  Settings: SaveBackupOption (AIPlaysAll_SaveBackup.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchSaves_H
#define PokemonAutomation_AIPlaysAll_SwitchSaves_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include <QString>

namespace PokemonAutomation{

class CancellableScope;
class Logger;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace SwitchSaves{


//  What is in the zip of a save: of each file ("main", "backup/main") its size
//  and its checksum. Two saves with the same contents are the same save; the
//  zips of ftpsrv never are, since they have the time of now in them.
using Contents = std::map<std::string, std::pair<uint64_t, uint32_t>>;
//  Empty: it is no (whole) zip.
Contents contents_of(const std::vector<uint8_t>& zip);

//  The zip of ftpsrv made anew: every file in it is read and checked, and
//  compressed (ftpsrv does not). Empty, and why in "error", if something is
//  missing or broken.
std::vector<uint8_t> repack(const std::vector<uint8_t>& zip, std::string& error);

//  "Pokemon Violet [01008F6008C5E000].zip" -> the number between the last
//  brackets, in capitals, when it has so many hex digits; "name" is what is in
//  front of it. Empty if there is none.
std::string id_in(const std::string& text, size_t digits, std::string* name = nullptr);

//  A name as a folder on every system: without signs that Windows refuses, and
//  not long.
QString folder_name(const std::string& name);

//  Which of the folders of JKSV is the one of this game: JKSV leaves signs out
//  of the names, and which ones depends on its version. Empty: none.
std::string jksv_folder(const std::vector<std::string>& folders, const std::string& game, const std::string& title_id);

//  What is asked of the Switch. Throws an FtpError when it gives no answer.
class Console{
public:
    virtual ~Console() = default;
    //  The title id of the game that is open (also behind the HOME menu), and
    //  its name. Empty: none.
    virtual std::string open_game(std::string& name) = 0;
    //  The folders of the users, and "device" for the saves of no user.
    virtual std::vector<std::string> owners() = 0;
    //  The games with a save there: title id -> name.
    virtual std::map<std::string, std::string> games(const std::string& owner) = 0;
    //  The save as a zip. Empty: this owner has none of this game.
    virtual std::vector<uint8_t> save(const std::string& owner, const std::string& title_id) = 0;
};


//  The save of one user of one game, as it came from the Switch.
struct Fetched{
    std::string owner;
    std::vector<uint8_t> zip;
};
//  The saves of one game, of these owners. Only while no game is open.
std::vector<Fetched> fetch(Console& console, const std::string& title_id, const std::vector<std::string>& owners);


struct Stored{
    size_t copied = 0;      //  new copies
    size_t same = 0;        //  saves that did not change since the last one
    size_t failed = 0;
    std::string error;      //  of the last one that failed
};
//  Makes the copies in "folder" (".../Modded Switch/"), each game and each user
//  in a folder of its own. The newest "keep" of each stay, and some older ones
//  (save_copies_to_remove()), but not more than about a gigabyte.
void store(
    Logger& logger, const QString& folder,
    const std::vector<Fetched>& saves, const std::string& title_id, const std::string& name,
    size_t keep, Stored& result
);
//  ".../SaveBackups/Modded Switch/".
QString copies_folder();


//  Which game was closed. It has to be closed at two looks in a row: between two
//  games, and while one starts, there is none for a moment.
class ClosedGame{
public:
    void look(const std::string& open_title_id, const std::string& name);
    //  The game to copy, empty for none (yet).
    const std::string& title_id() const{ return m_closed; }
    const std::string& name() const{ return m_name; }
    //  The last game that was open, also while it is open.
    const std::string& last_title_id() const{ return m_last; }
    //  Closed at the last look, and not at the one before that.
    bool just_closed() const{ return m_was_open && m_looks == 1; }
    void done(){
        m_closed.clear();
    }

private:
    std::string m_last;
    std::string m_name;
    std::string m_closed;
    bool m_was_open = false;
    int m_looks = 0;
};



//  ---------------------------------------------------------------------
//  The thread that does all of it, for the whole program
//  ---------------------------------------------------------------------

//  Starts looking, when it is on in the settings. Once, when the window is up.
void start();
void stop();

//  A program closed the game and is about to start it again: waits until the
//  save is copied, if it is time for a copy of it. At most a minute; it never
//  stops a program. Nothing happens without a modded Switch.
void game_was_closed(Logger& logger, CancellableScope& scope);

//  For the list of the copies.
enum class State{
    OFF,                //  not on in the settings
    WITHOUT_ADDRESS,
    CONNECTING,
    NO_CONNECTION,      //  "text": why
    READY,              //  connected, no game open
    PLAYING,            //  connected; "text": the game that is open
    COPYING,            //  "text": the game; "at" of "of" when it is all games
};
struct Status{
    State state = State::OFF;
    QString text;
    size_t at = 0;
    size_t of = 0;
};
Status status();

//  What one request led to, for the user (translated). "ok": it worked.
struct Answer{
    bool ok = false;
    QString text;
};
//  These take a while: "done" is called on the thread that does the work.
void copy_all(std::function<void(const Answer&)> done);
//  A copy (a file of ours) to the folder of JKSV on the SD card.
void send_to_jksv(
    const QString& file, const std::string& game, const std::string& title_id, const QString& owner,
    std::function<void(const Answer&)> done
);

//  The config.ini of ftpsrv that fits these settings.
std::string ftpsrv_config(const std::string& user, const std::string& password, uint16_t port);
std::string make_password();


void add_tests(UnitTestDatabase& database);


}
}
}
#endif
