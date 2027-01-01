/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the rooms of the player's own disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Auto Story works out its ways from the maps of the game, and those are not
 *  in AIPlaysAll: OrreDisc reads them from a disc image (.iso, .gcm or .ciso)
 *  that the player made of his own disc.
 *
 *  Only the tables are read when it is opened, and a room when it is asked for:
 *  never the whole image. Every place and every number in the image is checked
 *  before it is used. A broken one gives a "problem", in plain English for the
 *  player, and never a room that is half right.
 *
 *  Where what is, in the image:
 *      GSfsys.toc      The names of all archives, by number.
 *      common.fsys     In it the module "common_rel": the list of the rooms, what
 *                      every door and sign does, the boxes and the names of people.
 *      <room>.fsys     The walls and the floor (type 3), a module with the people,
 *                      the entries and the cameras (type 14), the script (type 7).
 *  A module does not say what its tables are. Its start-up code writes the address
 *  of each into a variable of the program, and those are known of the American
 *  games. Of the others the variables are elsewhere, so OrreDisc finds a table by
 *  what is in it.
 *
 *  It has no video and no controller, so a test can build a small disc and read it
 *  back (add_tests_PokemonOrreDisc()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreDisc_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreDisc_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "AIPlaysAll_PokemonOrreScreen.h"
#include "AIPlaysAll_PokemonOrreWorld.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{


//  Where the image comes from: a file, or the memory of a test.
class OrreDiscBytes{
public:
    virtual ~OrreDiscBytes() = default;
    virtual uint64_t size() const = 0;
    //  False when not all of it could be read. Several threads can call this.
    virtual bool read(uint64_t offset, uint8_t* to, size_t length) const = 0;
};


//  An item that lies in a room is one of its "people". Its index is this and its
//  place among the items of the room, so that it is never the index of a person.
inline constexpr int ORRE_FIRST_ITEM_INDEX = 1000;


class OrreDisc{
public:
    //  nullptr: "problem" says why, and what the player can do about it.
    static std::unique_ptr<OrreDisc> open(const Filesystem::Path& path, std::string& problem);
    static std::unique_ptr<OrreDisc> open(std::shared_ptr<const OrreDiscBytes> bytes, std::string& problem);
    ~OrreDisc();

    OrreGame game() const{ return m_game; }
    //  "GC6E01", "GXXE01"
    const std::string& game_code() const{ return m_game_code; }

    //  All rooms that have an archive on the disc, in the order of the game. Also
    //  the menus and the battlefields: those have no floor, and room() says so.
    //  When two rooms have the same name, the one that no way leads to has its
    //  number behind it: "M1_pc_1F#181".
    std::vector<std::string> room_names() const;
    //  The name of the room with this number. Empty: there is none.
    std::string room_name(uint32_t id) const;

    //  nullptr: "problem" says why. Kept, so asking again costs nothing. Several
    //  threads can call this.
    std::shared_ptr<const OrreRoom> room(const std::string& name, std::string& problem) const;

private:
    struct Tables;

    OrreDisc();

    OrreGame m_game = OrreGame::COLOSSEUM;
    std::string m_game_code;
    std::unique_ptr<const Tables> m_tables;

    mutable Mutex m_lock;
    mutable std::map<std::string, std::shared_ptr<const OrreRoom>> m_rooms;
};


void add_tests_PokemonOrreDisc(UnitTestDatabase& database);



}
}
#endif
