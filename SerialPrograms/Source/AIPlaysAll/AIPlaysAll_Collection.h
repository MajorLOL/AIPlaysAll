/*  AIPlaysAll Collection
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which Pokemon the player has, in every game that AIPlaysAll plays and on
 *  every console: UserSettings/AIPlaysAll-Collection.json in the folder of
 *  installation 1, one file for all installations together. The page
 *  "Collection" shows it (CollectionRoom in AIPlaysAll_NewRooms.h), and
 *  trading between two consoles looks in it for what the other one misses.
 *
 *  A "save" is one game on one console: FireRed on installation 1, say. What
 *  is known of it comes from:
 *
 *    - programs that read the boxes (set_boxes());
 *    - programs that catch, hatch or trade a Pokemon (caught(), gave_away());
 *    - the player, who ticks it on the page (mark()).
 *
 *  Nothing here reads the game itself: a Pokemon that the player caught by
 *  hand is not in it until the boxes are read or it is ticked.
 *
 *  Every function can be called from any thread and any installation: each
 *  change takes the lock file next to it, reads the file, changes it and
 *  writes it back.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Collection_H
#define PokemonAutomation_AIPlaysAll_Collection_H

#include <stdint.h>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include <QByteArray>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace Collection{


//  One game on one console.
struct SaveId{
    std::string installation;   //  "1"; empty: this installation
    std::string game;           //  the start of its programs' identifiers: "PokemonFRLG"
    std::string version;        //  "firered"; empty: not known (see set_version())

    auto operator<=>(const SaveId&) const = default;
};

//  One species of a save.
struct Species{
    int boxes = 0;              //  how many it has now, as far as is known
    int shiny = 0;              //  how many of those are shiny
    bool caught = false;        //  registered: it was had once
    int64_t last = 0;           //  ms since 1970: the last that was heard of it

    //  In the Pokedex of this save, also when it was traded away since.
    bool have() const{
        return caught || boxes > 0;
    }
    bool operator==(const Species&) const = default;
};

struct Save{
    SaveId id;
    std::map<std::string, Species> species;     //  by slug
    int64_t boxes_read = 0;     //  ms since 1970: the last time all boxes were read

    //  The species that it has() now or had.
    std::set<std::string> owned() const;
    //  The species that it holds more than "leave" of: what it can give away.
    std::set<std::string> spare(int leave = 1) const;
};

//  How many of a species were seen in the boxes.
struct Count{
    int all = 0;
    int shiny = 0;
};


//  ---- to read

//  All of them, in the order of installation, game and version.
std::vector<Save> saves();

//  The version of a game that the player has on an installation ("firered"),
//  as chosen on the page. Empty: not chosen.
std::string version(const std::string& installation, const std::string& game);


//  ---- to change (false: the file could not be written; that is in the log)

//  A version left empty in "id" is the one of version().

//  One more of it: caught, hatched, evolved into or got in a trade.
bool caught(const SaveId& id, const std::string& slug, bool shiny = false);
//  One less: traded away or evolved. It stays registered.
bool gave_away(const SaveId& id, const std::string& slug, bool shiny = false);
//  It is registered in the game's Pokedex: nothing is counted.
bool registered(const SaveId& id, const std::set<std::string>& slugs);

//  The boxes were read. "all": every box was, so what is not in "counts" is no
//  longer there (it stays registered). Otherwise only what was seen counts.
bool set_boxes(const SaveId& id, const std::map<std::string, Count>& counts, bool all);

//  The player says so: it has it (registered), or it does not (forgotten).
bool mark(const SaveId& id, const std::string& slug, bool have);

//  The player chose the version of a game on an installation. What was kept of
//  that game without a version goes to it.
bool set_version(const std::string& installation, const std::string& game, const std::string& version);

//  Forgets all of a save.
bool forget(const SaveId& id);


//  ---- the file itself (the functions above use the one of this program)

class Store{
public:
    //  "path" empty: only in memory (the tests).
    explicit Store(std::string path);

    static Store& instance();

    struct Data{
        std::map<SaveId, Save> saves;
        std::map<std::pair<std::string, std::string>, std::string> versions;    //  (installation, game)

        Save& save(SaveId id);      //  made when it is not there yet
    };

    Data read() const;
    //  Reads, changes and writes, with the lock. "change" returns whether it
    //  changed anything.
    bool change(const std::function<bool(Data& data)>& change);

    //  Goes up with every change that this process made or saw.
    uint64_t number() const;

    static QByteArray to_bytes(const Data& data);
    static bool from_bytes(Data& data, const QByteArray& bytes);

private:
    Data read_locked() const;

    const std::string m_path;
    mutable std::mutex m_lock;
    Data m_memory;              //  when there is no path
    uint64_t m_number = 0;
};


void add_tests(UnitTestDatabase& database);


}
}
}
#endif
