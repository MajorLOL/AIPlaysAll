/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: tests of the disc reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  There is no disc of the games here, and there can not be one. So this makes
 *  small discs of its own, with a made-up town in them, in the form that the discs
 *  of the games have: the list of files, the archives, the modules with their
 *  start-up code, and the tables. Then OrreDisc has to find the town in them. After
 *  that it gets broken ones, a few hundred, and may never do more than complain.
 *
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_PokemonOrreDisc.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{


//
//  Writing the files of a disc
//

//  Numbers with the most significant byte first.
struct Writer{
    std::vector<uint8_t> bytes;

    uint32_t size() const{ return static_cast<uint32_t>(bytes.size()); }
    Writer& u8(uint32_t value){
        bytes.emplace_back(static_cast<uint8_t>(value & 0xff));
        return *this;
    }
    Writer& u16(uint32_t value){
        return u8(value >> 8).u8(value);
    }
    Writer& u32(uint32_t value){
        return u16(value >> 16).u16(value);
    }
    Writer& f32(float value){
        return u32(std::bit_cast<uint32_t>(value));
    }
    Writer& xyz(float x, float y, float z){
        return f32(x).f32(y).f32(z);
    }
    Writer& text(const std::string& value){
        for (char ch : value){
            u8(static_cast<uint8_t>(ch));
        }
        return u8(0);
    }
    Writer& add(const std::vector<uint8_t>& more){
        bytes.insert(bytes.end(), more.begin(), more.end());
        return *this;
    }
    Writer& until(uint32_t length){
        bytes.resize(std::max<size_t>(bytes.size(), length));
        return *this;
    }
    Writer& align(uint32_t to){
        return until((size() + to - 1) / to * to);
    }
    void set(uint32_t at, uint32_t value){
        for (uint32_t c = 0; c < 4; c++){
            bytes[at + c] = static_cast<uint8_t>((value >> (24 - 8 * c)) & 0xff);
        }
    }
};

//  As the game's own archives are packed.
std::vector<uint8_t> pack(const std::vector<uint8_t>& in){
    Writer out;
    std::map<uint32_t, size_t> last;        //  Where these three bytes were before.
    size_t at = 0;
    while (at < in.size()){
        const size_t flags_at = out.bytes.size();
        out.u8(0);
        for (uint32_t bit = 0; bit < 8 && at < in.size(); bit++){
            auto three = [&](size_t x){
                return (static_cast<uint32_t>(in[x]) << 16) | (static_cast<uint32_t>(in[x + 1]) << 8) | in[x + 2];
            };
            size_t length = 0;
            size_t from = 0;
            if (at + 3 <= in.size()){
                auto iter = last.find(three(at));
                if (iter != last.end() && at - iter->second <= 4000){
                    from = iter->second;
                    while (length < 18 && at + length < in.size() && in[from + length] == in[at + length]){
                        length++;
                    }
                }
            }
            const size_t step = length >= 3 ? length : 1;
            if (length >= 3){
                const uint32_t place = static_cast<uint32_t>((0xfee + from) % 0x1000);
                out.u8(place).u8(((place >> 4) & 0xf0) | static_cast<uint32_t>(length - 3));
            }else{
                out.bytes[flags_at] = static_cast<uint8_t>(out.bytes[flags_at] | (1u << bit));
                out.u8(in[at]);
            }
            for (size_t c = 0; c < step; c++, at++){
                if (at + 3 <= in.size()){
                    last[three(at)] = at;
                }
            }
        }
    }
    Writer ret;
    ret.u32(0x4c5a5353).u32(static_cast<uint32_t>(in.size())).u32(out.size() + 16).u32(0).add(out.bytes);
    return std::move(ret.bytes);
}

struct FileInArchive{
    std::string name;
    uint32_t type = 0;
    std::vector<uint8_t> data;
};
std::vector<uint8_t> archive(uint32_t id, const std::vector<FileInArchive>& files, bool packed){
    const uint32_t count = static_cast<uint32_t>(files.size());
    const uint32_t places = 0x60;
    const uint32_t entries = (places + 4 * count + 15) / 16 * 16;
    Writer names;
    std::vector<uint32_t> name_at;
    for (const FileInArchive& file : files){
        name_at.emplace_back(entries + 0x50 * count + names.size());
        names.text(file.name);
    }
    names.align(16);
    Writer data;
    Writer list;
    for (size_t c = 0; c < files.size(); c++){
        const std::vector<uint8_t> stored = packed ? pack(files[c].data) : files[c].data;
        const uint32_t start = list.size();
        list.u32(0x1000 + static_cast<uint32_t>(c)).u32(entries + 0x50 * count + names.size() + data.size());
        list.u32(static_cast<uint32_t>(files[c].data.size())).u32(packed ? 0x80000000 : 0).u32(0);
        list.u32(static_cast<uint32_t>(stored.size())).u32(0).u32(0).u32(files[c].type).u32(name_at[c]);
        list.until(start + 0x50);
        data.add(stored).align(16);
    }
    Writer ret;
    ret.u32(0x46535953).u32(0x201).u32(id).u32(count).u32(0x80000000).u32(3).u32(0x40).u32(0);
    ret.until(0x40).u32(places).u32(entries + 0x50 * count).u32(entries + 0x50 * count + names.size());
    ret.until(places);
    for (uint32_t c = 0; c < count; c++){
        ret.u32(entries + 0x50 * c);
    }
    ret.until(entries).add(list.bytes).add(names.bytes).add(data.bytes);
    ret.set(0x20, ret.size());
    return std::move(ret.bytes);
}

//  A module: code that writes addresses into variables of the main program, and
//  data. The addresses are left open, with a list of what belongs there.
class ModuleWriter{
public:
    Writer data;

    //  A pointer in the data, to something else in the data.
    void pointer(uint32_t at, uint32_t to){
        m_links.emplace_back(Link{2, at, 1, false, 2, to});
    }
    //  And to a variable of the main program.
    void outside_pointer(uint32_t at, uint32_t address){
        m_links.emplace_back(Link{2, at, 1, true, 0, address});
    }
    //  "variable = &data[to]"
    void store(uint32_t variable, uint32_t to){
        begin();
        const uint32_t at = m_code.size();
        m_code.u32(0x3c600000);         //  lis r3, to@ha
        m_code.u32(0x3c800000);         //  lis r4, variable@ha
        m_code.u32(0x38030000);         //  addi r0, r3, to@l
        m_code.u32(0x90040000);         //  stw r0, variable@l(r4)
        inside(at, 6, to);
        outside(at + 4, 6, variable);
        inside(at + 8, 4, to);
        outside(at + 12, 4, variable);
    }
    //  The same for two variables behind each other, the way a compiler does it when
    //  it has the time to think.
    void store_two(uint32_t variable, uint32_t first, uint32_t second){
        begin();
        const uint32_t at = m_code.size();
        m_code.u32(0x3fe00000);         //  lis r31, variable@ha
        m_code.u32(0x3c600000);         //  lis r3, first@ha
        m_code.u32(0x3bff0000);         //  addi r31, r31, variable@l
        m_code.u32(0x38a30000);         //  addi r5, r3, first@l
        m_code.u32(0x7ca62b78);         //  mr r6, r5
        m_code.u32(0x3c600000);         //  lis r3, second@ha
        m_code.u32(0x90df0000);         //  stw r6, 0(r31)
        m_code.u32(0x38630000);         //  addi r3, r3, second@l
        m_code.u32(0x907f0004);         //  stw r3, 4(r31)
        outside(at, 6, variable);
        inside(at + 4, 6, first);
        outside(at + 8, 4, variable);
        inside(at + 12, 4, first);
        inside(at + 20, 6, second);
        inside(at + 28, 4, second);
    }

    std::vector<uint8_t> finish(uint32_t id){
        begin();
        m_code.u32(0x4e800020);         //  blr
        data.align(8);
        const uint32_t sections = 0x4c;
        const uint32_t code_at = 0x70;
        const uint32_t data_at = (code_at + m_code.size() + 7) / 8 * 8;
        const uint32_t imports = data_at + data.size();
        Writer outside_list;
        Writer inside_list;
        write_links(outside_list, true);
        write_links(inside_list, false);

        Writer ret;
        ret.u32(id).u32(0).u32(0).u32(4).u32(sections).u32(0).u32(0).u32(3).u32(0x40);
        ret.u32(imports + 16).u32(imports).u32(16).u8(1).u8(1).u8(1).u8(0);
        ret.until(sections);
        ret.u32(0).u32(0).u32(code_at | 1).u32(m_code.size()).u32(data_at).u32(data.size()).u32(0).u32(0x40);
        ret.until(code_at).add(m_code.bytes).until(data_at).add(data.bytes);
        ret.u32(0).u32(imports + 16).u32(id).u32(imports + 16 + outside_list.size());
        ret.add(outside_list.bytes).add(inside_list.bytes);
        return std::move(ret.bytes);
    }

private:
    struct Link{
        uint32_t section;
        uint32_t at;
        uint32_t type;
        bool outside;
        uint32_t to_section;
        uint32_t to;
    };
    void begin(){
        if (m_code.bytes.empty()){
            m_code.u32(0x9421fff0);     //  stwu r1, -16(r1)
            m_code.u32(0x7c0802a6);     //  mflr r0
        }
        m_code.u32(0x48000001);         //  bl
    }
    //  Those of an instruction are of its last two bytes.
    void inside(uint32_t at, uint32_t type, uint32_t to){
        m_links.emplace_back(Link{1, at + 2, type, false, 2, to});
    }
    void outside(uint32_t at, uint32_t type, uint32_t to){
        m_links.emplace_back(Link{1, at + 2, type, true, 0, to});
    }
    void write_links(Writer& to, bool outside_ones){
        std::stable_sort(m_links.begin(), m_links.end(), [](const Link& x, const Link& y){
            return std::pair(x.section, x.at) < std::pair(y.section, y.at);
        });
        uint32_t section = 0;
        uint32_t at = 0;
        for (const Link& link : m_links){
            if (link.outside != outside_ones){
                continue;
            }
            if (link.section != section){
                section = link.section;
                at = 0;
                to.u16(0).u8(202).u8(section).u32(0);
            }
            //  A distance has only two bytes. (The game never needs as small a
            //  limit as this one, but then it is used here as well.)
            while (link.at - at > 0x400){
                to.u16(0x400).u8(201).u8(0).u32(0);
                at += 0x400;
            }
            to.u16(link.at - at).u8(link.type).u8(link.to_section).u32(link.to);
            at = link.at;
        }
        to.u16(0).u8(203).u8(0).u32(0);
    }

    Writer m_code;
    std::vector<Link> m_links;
};

//  Letters of two bytes. '|' is a command to the text box with four more bytes.
void add_texts(ModuleWriter& module, const char* language, const std::vector<std::pair<uint32_t, std::u16string>>& texts){
    module.data.align(4);
    const uint32_t pointer_at = module.data.size();
    module.data.u32(0);
    const uint32_t start = module.data.size();
    module.pointer(pointer_at, start);
    module.data.u16(7).u16(0).u16(static_cast<uint32_t>(texts.size())).add({
        static_cast<uint8_t>(language[0]), static_cast<uint8_t>(language[1])
    }).u32(0).u32(0);
    Writer letters;
    for (const auto& [id, text] : texts){
        module.data.u32(id).u32(0x10 + 8 * static_cast<uint32_t>(texts.size()) + letters.size());
        for (char16_t ch : text){
            if (ch == '|'){
                letters.u16(0xffff).u8(8).u32(0x11223344);
            }else{
                letters.u16(ch);
            }
        }
        letters.u16(0);
    }
    module.data.add(letters.bytes);
}

struct FileOnDisc{
    std::string name;
    std::vector<uint8_t> data;
};
std::vector<uint8_t> disc_image(const std::string& code, const std::vector<uint8_t>& program, const std::vector<FileOnDisc>& files){
    //  With a folder and a file in it before those of the game, as a disc has them.
    Writer names;
    Writer list;
    const uint32_t count = static_cast<uint32_t>(files.size()) + 3;
    const uint32_t program_at = 0x440;
    const uint32_t table_at = (program_at + static_cast<uint32_t>(program.size()) + 31) / 32 * 32;
    uint32_t names_size = 0;
    for (const FileOnDisc& file : files){
        names_size += static_cast<uint32_t>(file.name.size()) + 1;
    }
    const uint32_t table_size = 12 * count + names_size + 16;
    uint32_t data_at = (table_at + table_size + 31) / 32 * 32;
    list.u32(0x01000000).u32(0).u32(count);
    list.u32(0x01000000).u32(0).u32(3);
    names.text("movie");
    list.u32(names.size()).u32(data_at).u32(4);
    names.text("a.thp");
    Writer data;
    for (const FileOnDisc& file : files){
        list.u32(names.size()).u32(data_at + data.size()).u32(static_cast<uint32_t>(file.data.size()));
        names.text(file.name);
        data.add(file.data).align(32);
    }

    Writer ret;
    ret.text(code).until(0x1c).u32(0xc2339f3d).text("A MADE-UP TOWN").until(0x420);
    ret.u32(program_at).u32(table_at).u32(table_size).u32(table_size);
    ret.until(program_at).add(program).until(table_at).add(list.bytes).add(names.bytes).until(data_at).add(data.bytes);
    return std::move(ret.bytes);
}

//  A .ciso of it, without the blocks that have only zeros.
std::vector<uint8_t> without_empty_blocks(const std::vector<uint8_t>& image){
    constexpr size_t BLOCK = 0x800;
    std::vector<uint8_t> ret{'C', 'I', 'S', 'O', 0x00, 0x08, 0x00, 0x00};
    ret.resize(0x8000);
    for (size_t c = 0; c * BLOCK < image.size(); c++){
        std::vector<uint8_t> block(
            image.begin() + static_cast<std::ptrdiff_t>(c * BLOCK),
            image.begin() + static_cast<std::ptrdiff_t>(std::min(image.size(), (c + 1) * BLOCK))
        );
        block.resize(BLOCK);
        if (std::any_of(block.begin(), block.end(), [](uint8_t x){ return x != 0; })){
            ret[8 + c] = 1;
            ret.insert(ret.end(), block.begin(), block.end());
        }
    }
    return ret;
}


//
//  The made-up town: a street, a house, a place with a PC, and a menu
//

constexpr uint32_t STREET = 11;
constexpr uint32_t HOUSE = 12;
constexpr uint32_t PC_ROOM = 13;
constexpr uint32_t MENU = 14;
constexpr uint32_t NOT_ON_THE_DISC = 15;
constexpr uint32_t OLD_PC_ROOM = 99;        //  With the archive of the other.

struct Town{
    std::string code;
    bool xd = false;
    bool packed = false;
    //  The variables of the main program are not where the American game has them:
    //  all a bit further, or all over the place.
    uint32_t shift = 0;
    bool scattered = false;
};

struct PartOfRoom{
    std::vector<OrreTriangle> floor, walls, passages, things;
    OrrePoint move, turn, scale;
    bool moves = false;
};
std::vector<uint8_t> walls_file(const std::vector<PartOfRoom>& parts){
    Writer ret;
    ret.u32(8).u32(static_cast<uint32_t>(parts.size()));
    ret.until(8 + 0x40 * static_cast<uint32_t>(parts.size()));
    for (uint32_t c = 0; c < parts.size(); c++){
        const PartOfRoom& part = parts[c];
        Writer head;
        for (const OrrePoint& p : {part.move, part.turn, part.scale}){
            head.xyz(p.x, p.y, p.z);
        }
        for (const std::vector<OrreTriangle>* list : {&part.floor, &part.walls, &part.passages, &part.things}){
            if (list->empty()){
                head.u32(0);
                continue;
            }
            head.u32(ret.size());
            ret.u32(ret.size() + 0x20).u32(static_cast<uint32_t>(list->size()));
            ret.align(4).add(std::vector<uint8_t>(0x18));
            for (const OrreTriangle& t : *list){
                for (const OrrePoint& p : t.corners){
                    ret.xyz(p.x, p.y, p.z);
                }
                ret.xyz(t.normal.x, t.normal.y, t.normal.z);
                //  The number of the event is not at the same place in both kinds.
                ret.u16(list == &part.things ? t.event : 0).u16(list == &part.passages ? t.event : 0);
            }
        }
        head.u32(0).u32(0).u16(part.moves ? 1 : 0).u16(0);
        std::copy(head.bytes.begin(), head.bytes.end(), ret.bytes.begin() + 8 + 0x40 * static_cast<std::ptrdiff_t>(c));
    }
    return std::move(ret.bytes);
}

OrreTriangle triangle(OrrePoint a, OrrePoint b, OrrePoint c, OrrePoint normal, uint16_t event = 0){
    return OrreTriangle{{a, b, c}, normal, event};
}
//  A wall at this x, that looks to the east.
OrreTriangle wall_at(float x, uint16_t event = 0){
    return triangle({x, 0, 0}, {x, 20, 0}, {x, 0, -10}, {1, 0, 0}, event);
}
std::vector<OrreTriangle> square_floor(float size){
    return {
        triangle({0, 0, 0}, {0, 0, size}, {size, 0, 0}, {0, 1, 0}),
        triangle({size, 0, 0}, {0, 0, size}, {size, 0, size}, {0, 1, 0}),
        //  Its underside: no floor.
        triangle({0, 0, 0}, {size, 0, 0}, {0, 0, size}, {0, -1, 0}),
    };
}

struct SomeoneInRoom{
    uint32_t bits;
    uint32_t more_bits;
    int facing;
    uint32_t look;
    uint32_t name;
    uint32_t talk;
    OrrePoint at;
};
struct RoomLists{
    std::vector<SomeoneInRoom> people;
    std::vector<OrreEntry> entries;
    std::vector<OrreCamera> cameras;        //  "turn" is in radians here.
};
uint32_t variables_of_room(uint32_t id){
    return 0x80450000 + 0x40 * (id == OLD_PC_ROOM ? PC_ROOM : id);
}
std::vector<uint8_t> room_module(const Town& town, uint32_t id, const RoomLists& lists){
    ModuleWriter module;
    module.data.u32(0xdeadbeef);
    auto add_list = [&](uint32_t variable, uint32_t count, const Writer& records){
        if (count == 0){
            return;
        }
        const uint32_t count_at = module.data.size();
        module.data.u32(count);
        const uint32_t records_at = module.data.size();
        module.data.add(records.bytes).align(4);
        const uint32_t both = module.data.size();
        module.data.u32(0).u32(0);
        module.pointer(both, count_at);
        module.pointer(both + 4, records_at);
        module.store(variable, both);
    };
    Writer people;
    for (const SomeoneInRoom& x : lists.people){
        people.u8(x.bits).u8(x.more_bits).u16(0).u16(static_cast<uint32_t>(x.facing)).u16(x.look).u16(x.name).u16(0);
        people.u32(0).u32(0).u32(x.talk).xyz(x.at.x, x.at.y, x.at.z);
    }
    Writer entries;
    for (const OrreEntry& x : lists.entries){
        entries.u16(static_cast<uint32_t>(static_cast<int>(x.facing))).u16(0).xyz(x.at.x, x.at.y, x.at.z);
    }
    Writer cameras;
    for (const OrreCamera& x : lists.cameras){
        if (town.xd){
            cameras.u32(0x01000000);
        }
        cameras.xyz(x.at.x, x.at.y, x.at.z).f32(x.distance).f32(x.height).f32(x.turn);
        if (town.xd){
            cameras.add(std::vector<uint8_t>(0x34 - 0x1c));
        }
    }
    add_list(variables_of_room(id) + 0x10, static_cast<uint32_t>(lists.people.size()), people);
    add_list(variables_of_room(id) + 0x20, static_cast<uint32_t>(lists.entries.size()), entries);
    add_list(variables_of_room(id) + 0x30, static_cast<uint32_t>(lists.cameras.size()), cameras);
    return module.finish(200 + id);
}

//  The module with the tables about all rooms.
std::vector<uint8_t> common_module(const Town& town){
    struct Variables{ uint32_t floors, events, doors, items, names, looks; };
    Variables at = town.xd
        ? Variables{0x804e8a34, 0x804e8904, 0x804e890c, 0x804e88f4, 0x804e89ec, 0x804e88a4}
        : Variables{0x80478fbc, 0x80478ec4, 0x80478ecc, 0x80478ebc, 0x80478f84, 0x80478e7c};
    for (uint32_t* x : {&at.floors, &at.events, &at.doors, &at.items, &at.names, &at.looks}){
        *x += town.shift;
    }
    if (town.scattered){
        at = Variables{0x804a1010, 0x804a1f20, 0x804a1008, 0x804a3000, 0x804a0104, 0x804a7770};
    }

    ModuleWriter module;
    module.data.text("made up").align(4);
    bool two = false;
    auto add_table = [&](uint32_t variable, uint32_t count, const Writer& rows){
        module.data.align(4);
        const uint32_t count_at = module.data.size();
        module.data.u32(count);
        const uint32_t rows_at = module.data.size();
        module.data.add(rows.bytes);
        two = !two;
        if (two){
            module.store_two(variable - 4, count_at, rows_at);
        }else{
            module.store(variable - 4, count_at);
            module.store(variable, rows_at);
        }
        return rows_at;
    };

    //  A table that is none of those that are looked for.
    Writer other;
    for (uint32_t c = 0; c < 40; c++){
        other.u32(c * 77777).f32(static_cast<float>(c) * 1.5f).u32(0xffffffff).u32(c);
    }
    add_table(0x80400010, 40, other);

    //  The rooms.
    const std::array<uint32_t, 6> ids{OLD_PC_ROOM, STREET, HOUSE, PC_ROOM, MENU, NOT_ON_THE_DISC};
    const uint32_t row = town.xd ? 0x40 : 0x4c;
    Writer floors;
    for (uint32_t c = 0; c < ids.size(); c++){
        const uint32_t archive_id = 0x500 + (ids[c] == OLD_PC_ROOM ? PC_ROOM : ids[c]);
        if (town.xd){
            floors.u8(1).u8(2).u16(ids[c]).until(row * c + 0x2c).u32(archive_id);
        }else{
            floors.u8(1).u8(2).u16(0).u32(archive_id).u32(0).u32(ids[c]);
        }
        floors.until(row * (c + 1));
    }
    const uint32_t floors_at = add_table(at.floors, static_cast<uint32_t>(ids.size()), floors);
    for (uint32_t c = 0; c < ids.size(); c++){
        const uint32_t first = floors_at + row * c + (town.xd ? 0x08 : 0x10);
        for (uint32_t k = 0; k < 4; k++){
            module.outside_pointer(first + 4 * k, variables_of_room(ids[c]) + 0x10 * k);
        }
    }

    //  What the events do.
    const uint32_t common = 0x05960000;
    const uint32_t own = 0x01000000;
    Writer events;
    uint32_t event_count = 0;
    auto add_event = [&](uint32_t type, uint32_t room, uint32_t id, uint32_t script, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0){
        events.u8(type).u8(0).u16(room).u32(id).u32(script).u32(a).u32(b).u32(c).u32(0);
        event_count++;
    };
    add_event(1, STREET, 1, 0);                                 //  Nothing.
    add_event(2, STREET, 1, common | 5, 3);                     //  A door that opens,
    add_event(1, STREET, 1, own | 0);                           //  something of its own,
    add_event(1, STREET, 1, common | 4, HOUSE, 1, 900);         //  and the way in.
    add_event(3, STREET, 3, common | (town.xd ? 12 : 11), 5);   //  A sign.
    if (town.xd){
        add_event(1, STREET, 4, common | 13, PC_ROOM, 0);
    }else{
        add_event(1, STREET, 4, own | 1);                       //  In the script.
    }
    add_event(1, STREET, 5, common | 6, 21, HOUSE, 22);         //  A lift.
    add_event(1, STREET, 6, own | 2);                           //  Not always the same.
    add_event(1, HOUSE, 1, common | 4, STREET, 1, 900);
    add_event(1, HOUSE, 2, common | 6, 22, STREET, 21);
    add_event(3, HOUSE, 3, common | (town.xd ? 14 : 13));       //  The PC.
    add_event(1, HOUSE, 4, own | 9, 31, PC_ROOM, 32);           //  A lift of its own.
    add_event(1, HOUSE, 5, common | 4, 4000, 1);                //  To nowhere.
    add_event(1, PC_ROOM, 1, common | 4, STREET, 0, 900);
    add_event(1, PC_ROOM, 2, own | 9, 32, HOUSE, 31);
    add_event(1, PC_ROOM, 3, common | 4, HOUSE, 0, 900);
    add_event(1, HOUSE, 6, common | 4, PC_ROOM, 0, 900);
    add_table(at.events, event_count, events);

    //  The parts of the walls that are a door.
    Writer doors;
    for (uint32_t c = 0; c < 3; c++){
        const uint32_t room = c == 0 ? STREET : HOUSE;
        doors.u32(0).u8(0).u8(0).u8(0).u8(1).u16(c).u16(c == 0 ? 2 : 0xffff).u16(room).u16(0).u16(0).u16(0).u32(0x700 + c);
    }
    add_table(at.doors, 3, doors);

    //  Two boxes.
    Writer items;
    items.u8(1 << 5).u8(1).u16(180).u16(STREET).u16(40).u16(0).u16(0).u32(13).xyz(30, 0, 40);
    items.u8(2 << 5).u8(1).u16(0).u16(HOUSE).u16(41).u16(0).u16(0).u32(14).xyz(1, 2, 3);
    add_table(at.items, 2, items);

    Writer names;
    for (uint32_t id : {0u, 5001u, 5002u, 5003u}){
        names.u16(0).u16(0).u32(id);
    }
    add_table(at.names, 4, names);

    Writer looks;
    for (float radius : {4.0f, 2.5f, 7.0f}){
        const uint32_t start = looks.size();
        looks.until(start + (town.xd ? 0x10 : 0x18)).f32(radius).until(start + (town.xd ? 0x34 : 0x2c));
    }
    add_table(at.looks, 3, looks);

    //  The European discs have more than one language. English has to win.
    add_texts(module, "GE", {{5001, u"GERDA"}, {5002, u"RENATE"}, {5003, u"KIND"}});
    add_texts(module, town.code[3] == 'E' ? "US" : "UK", {{5001, u"|ANNA"}, {5002, u"REN\u00c9"}, {5003, u"KID"}});
    return module.finish(1);
}

//  The way out to the PC in the script, and one to two different rooms.
std::vector<uint8_t> street_script(){
    Writer code;
    auto number = [&](uint32_t value){ code.u8(8).u8(2).u32(value); };
    auto go = [&](uint32_t function, uint32_t room, uint32_t entry, bool sound){
        number(function);
        number(room);
        number(entry);
        if (sound){
            number(900);
        }
        code.u8(37).u16(0).u16(sound ? 4 : 3);
        code.u8(3).u8(0).u16(1);
    };
    const uint32_t start = 0x18 + 4 * 3;
    std::array<uint32_t, 3> functions{};
    functions[0] = start + code.size();
    code.u8(5);
    functions[1] = start + code.size();
    code.u8(2).u8(7).u32(0x60);
    go(58, PC_ROOM, 0, true);
    go(57, PC_ROOM, 0, false);
    code.u8(5);
    functions[2] = start + code.size();
    go(57, PC_ROOM, 0, false);
    go(57, HOUSE, 0, false);
    code.u8(5);
    Writer ret;
    ret.u16(0x100).u16(0).u16(3).u16(0).u32(0).u32(start).u32(0).u32(0);
    for (uint32_t x : functions){
        ret.u32(x);
    }
    return std::move(ret.add(code.bytes).bytes);
}

//  The main program: only the table with the functions that a script can use.
std::vector<uint8_t> main_program(){
    Writer ret;
    ret.u32(0x100).u32(0x120).until(0x48).u32(0x80003100).u32(0x802e1ce0).until(0x90).u32(0x20).u32(0x10 + 247 * 12);
    ret.until(0x130);
    for (uint32_t c = 0; c < 247; c++){
        ret.u32(c == 57 ? 0x80113828 : c == 58 ? 0x8011388c : 0x80100000 + 16 * c).u32(2).u32(0);
    }
    return std::move(ret.bytes);
}

std::vector<uint8_t> make_disc(const Town& town){
    const float quarter = 1.570796327f;
    const uint32_t WALLS = 3;
    const uint32_t SCRIPT = 7;
    const uint32_t MODULE = 14;

    PartOfRoom ground;
    ground.floor = square_floor(80);
    ground.walls = {wall_at(0)};
    ground.passages = {wall_at(10, 1), wall_at(20, 4), wall_at(30, 5), wall_at(40, 6)};
    ground.things = {wall_at(50, 3)};
    ground.move = {500, 500, 500};      //  It does not move, so this is not for it.
    PartOfRoom lift;
    lift.floor = square_floor(10);
    lift.move = {100, 5, -20};
    lift.turn = {0, quarter, 0};
    lift.scale = {2, 1, 2};
    lift.moves = true;
    PartOfRoom door;
    door.walls = {wall_at(12)};
    PartOfRoom inside;
    inside.floor = square_floor(40);
    inside.passages = {wall_at(5, 1)};
    PartOfRoom no_floor;
    no_floor.walls = {wall_at(1)};

    RoomLists street;
    street.people = {
        {0xc0, 0, 90, 1, 1, 0x05960010, {10, 0, 20}},
        town.xd ? SomeoneInRoom{0xc8, 2 << 5, -90, 9, 2, 0, {-5, 0, 6}} : SomeoneInRoom{0xd2, 0, -90, 9, 2, 0, {-5, 0, 6}},
        {0xc0, town.xd ? 3u << 3 : 3u << 6, 0, 0, 70, 0x05960010, {0, 0, 0}},
    };
    street.entries = {{{40, 0, 40}, 0}, {{40, 0, 10}, 180}};
    street.cameras = {{{0, 0, 0}, 100, 60, 0}, {{70, 0, 0}, 90, 50, quarter}};
    RoomLists house;
    house.entries = {{{20, 0, 35}, 180}};

    std::vector<FileInArchive> street_files{
        {"other", WALLS, walls_file({no_floor})},
        {"X9_out", WALLS, walls_file({ground, lift, door, PartOfRoom()})},
        {"X9_out", MODULE, room_module(town, STREET, street)},
    };
    if (!town.xd){
        street_files.emplace_back(FileInArchive{"X9_out", SCRIPT, street_script()});
    }

    Writer toc;
    const std::array<std::pair<uint32_t, const char*>, 6> archives{{
        {1, "common"}, {0x500 + STREET, "X9_out"}, {0x500 + HOUSE, "X9_house_1F"},
        {0x500 + PC_ROOM, "X9_pc_1F"}, {0x500 + MENU, "X9_menu"}, {0x500 + NOT_ON_THE_DISC, "X9_gone"},
    }};
    Writer toc_rows;
    Writer toc_names;
    for (const auto& [id, name] : archives){
        toc_rows.u32(id).u32(0x20 + toc_names.size());
        if (town.xd){
            toc_rows.u32(0x1234).u32(0);
        }
        toc_names.text(name);
    }
    toc_names.align(4);
    toc.u32(0x474c4c41).u32(1).u32(static_cast<uint32_t>(archives.size())).u32(0).u32(0x20 + toc_names.size());
    toc.until(0x20).add(toc_names.bytes).add(toc_rows.bytes);

    return disc_image(town.code, main_program(), {
        {"GSfsys.toc", toc.bytes},
        {"common.fsys", archive(1, {
            {"something", MODULE, ModuleWriter().finish(5)},
            {"common_rel", MODULE, common_module(town)},
        }, town.packed)},
        {"X9_out.fsys", archive(0x500 + STREET, street_files, town.packed)},
        {"X9_house_1F.fsys", archive(0x500 + HOUSE, {
            {"X9_house_1F", WALLS, walls_file({inside})},
            {"X9_house_1F", MODULE, room_module(town, HOUSE, house)},
        }, town.packed)},
        {"X9_pc_1F.fsys", archive(0x500 + PC_ROOM, {
            {"X9_pc_1F", WALLS, walls_file({inside})},
            {"X9_pc_1F", MODULE, room_module(town, PC_ROOM, house)},
        }, false)},
        {"X9_menu.fsys", archive(0x500 + MENU, {{"X9_menu", WALLS, walls_file({no_floor})}}, false)},
    });
}


class MemoryBytes : public OrreDiscBytes{
public:
    explicit MemoryBytes(std::vector<uint8_t> bytes)
        : m_bytes(std::move(bytes))
    {}
    virtual uint64_t size() const override{ return m_bytes.size(); }
    virtual bool read(uint64_t offset, uint8_t* to, size_t length) const override{
        if (offset > m_bytes.size() || length > m_bytes.size() - offset){
            return false;
        }
        if (length != 0){
            std::memcpy(to, m_bytes.data() + static_cast<size_t>(offset), length);
        }
        return true;
    }
private:
    std::vector<uint8_t> m_bytes;
};
std::unique_ptr<OrreDisc> open_memory(std::vector<uint8_t> image, std::string& problem){
    return OrreDisc::open(std::make_shared<const MemoryBytes>(std::move(image)), problem);
}


//
//  Reading them back
//

bool same(float x, float y){
    return std::abs(x - y) < 0.001f;
}
bool same(const OrrePoint& p, float x, float y, float z){
    return same(p.x, x) && same(p.y, y) && same(p.z, z);
}

//  Empty: everything is as it was put in.
std::string check_town(const Town& town, const std::vector<uint8_t>& image){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += town.code + ": " + what + ". ";
        }
    };
    std::string problem = "not touched";
    const std::unique_ptr<OrreDisc> disc = open_memory(image, problem);
    if (disc == nullptr){
        return town.code + ": " + problem + " ";
    }
    check(problem.empty(), "a problem with a good disc");
    check(disc->game() == (town.xd ? OrreGame::XD : OrreGame::COLOSSEUM), "the game");
    check(disc->game_code() == town.code, "the code of the game");
    //  The PC that the ways go to has the plain name, although it is not the first.
    check(
        disc->room_names() == std::vector<std::string>{"X9_pc_1F#99", "X9_out", "X9_house_1F", "X9_pc_1F", "X9_menu"},
        "the names of the rooms"
    );
    check(disc->room_name(HOUSE) == "X9_house_1F" && disc->room_name(4000).empty(), "the name of a number");

    check(disc->room("X9_menu", problem) == nullptr && problem.find("no floor") != std::string::npos, "a menu is no room");
    check(disc->room("X9_gone", problem) == nullptr && !problem.empty(), "a room that is not there");

    const std::shared_ptr<const OrreRoom> street = disc->room("X9_out", problem);
    const std::shared_ptr<const OrreRoom> house = disc->room("X9_house_1F", problem);
    const std::shared_ptr<const OrreRoom> old_pc = disc->room("X9_pc_1F#99", problem);
    if (street == nullptr || house == nullptr || old_pc == nullptr){
        return failures + town.code + ": " + problem + " ";
    }
    check(problem.empty(), "a problem with a good room");
    check(disc->room("X9_out", problem) == street, "a room is kept");
    check(street->name == "X9_out" && street->id == STREET, "the street");
    check(old_pc->id == OLD_PC_ROOM && old_pc->entries.size() == 1, "the other PC");

    //  Walls and floors
    check(street->parts.size() == 3, "the parts of the street");
    if (street->parts.size() == 3){
        const OrreRoomPart& ground = street->parts[0];
        const OrreRoomPart& lift = street->parts[1];
        const OrreRoomPart& door = street->parts[2];
        check(!ground.moves && lift.moves && door.moves, "which parts move");
        check(ground.floor.size() == 2 && ground.walls.size() == 1 && ground.passages.size() == 4
            && ground.things.size() == 1, "the triangles of the street");
        check(same(ground.floor[0].corners[1], 0, 0, 80) && same(ground.floor[0].normal, 0, 1, 0), "the ground");
        check(ground.passages[1].event == 4 && ground.things[0].event == 3, "the events of the triangles");
        //  A quarter turn takes +z to +x and +x to -z.
        check(lift.floor.size() == 2 && same(lift.floor[0].corners[0], 100, 5, -20)
            && same(lift.floor[0].corners[1], 120, 5, -20) && same(lift.floor[0].corners[2], 100, 5, -40)
            && same(lift.floor[0].normal, 0, 1, 0), "the part that moves");
        check(door.walls.size() == 1 && same(door.walls[0].corners[1], 12, 20, 0), "the door");
    }

    //  Entries and cameras
    check(street->entries.size() == 2 && same(street->entries[1].at, 40, 0, 10)
        && same(street->entries[1].facing, 180), "the entries");
    check(street->cameras.size() == 2 && same(street->cameras[1].at, 70, 0, 0) && same(street->cameras[1].turn, 90)
        && same(street->cameras[1].distance, 90) && same(street->cameras[1].height, 50), "the cameras");
    check(house->entries.size() == 1 && house->cameras.empty(), "the lists of the house");

    //  People
    check(street->people.size() == 4, "the people");
    if (street->people.size() == 4){
        const OrrePerson& anna = street->people[0];
        const OrrePerson& rene = street->people[1];
        const OrrePerson& nobody = street->people[2];
        const OrrePerson& box = street->people[3];
        check(anna.index == 0 && anna.name == "ANNA" && same(anna.at, 10, 0, 20) && same(anna.facing, 90), "Anna");
        //  Where the sizes are can not be seen from the table itself.
        check(same(anna.radius, town.scattered ? 4.0f : 2.5f), "how thick Anna is");
        check(!anna.wanders && !anna.over_a_counter && !anna.is_item && !anna.silent, "what Anna does");
        check(rene.index == 1 && rene.name == "REN\xc3\x89" && same(rene.facing, 270) && same(rene.radius, 4), "Rene");
        check(rene.wanders && rene.over_a_counter && rene.silent && !rene.is_item, "what Rene does");
        check(nobody.name.empty() && nobody.silent && !nobody.wanders, "someone without a name");
        check(box.index == ORRE_FIRST_ITEM_INDEX && box.is_item && same(box.at, 30, 0, 40) && same(box.facing, 180), "the box");
    }
    check(house->people.size() == 1 && house->people[0].is_item, "the box in the house");

    //  Events
    auto event = [&](const OrreRoom& room, OrreEvent::Kind kind, uint16_t id, const std::string& to, int entry, bool pc){
        size_t found = 0;
        bool good = true;
        for (const OrreEvent& x : room.events){
            if (x.kind == kind && x.id == id){
                found++;
                good = good && x.to == to && x.entry == entry && x.pc == pc;
            }
        }
        check(found == 1 && good, "event " + std::to_string(id) + " of " + room.name);
    };
    using Kind = OrreEvent::Kind;
    check(street->events.size() == 6 && house->events.size() == 6, "the number of events");
    event(*street, Kind::PASSAGE, 1, "X9_house_1F", 1, false);
    event(*street, Kind::DOOR, 1, "", -1, false);
    event(*street, Kind::THING, 3, "", -1, false);
    //  In the script of the room, and the numbers for that are of the American disc.
    const bool script_known = town.xd || town.code == "GC6E01";
    event(*street, Kind::PASSAGE, 4, script_known ? "X9_pc_1F" : "", script_known ? 0 : -1, false);
    event(*street, Kind::PASSAGE, 5, "X9_house_1F", -1, false);
    event(*street, Kind::PASSAGE, 6, "", -1, false);
    event(*house, Kind::PASSAGE, 1, "X9_out", 1, false);
    event(*house, Kind::PASSAGE, 2, "X9_out", -1, false);
    event(*house, Kind::THING, 3, "", -1, true);
    event(*house, Kind::PASSAGE, 4, "X9_pc_1F", -1, false);
    event(*house, Kind::PASSAGE, 5, "", -1, false);
    return failures;
}

const std::vector<Town>& towns(){
    static const std::vector<Town> ret{
        {"GC6E01", false, true, 0, false},
        {"GXXE01", true, true, 0, false},
        {"GC6P01", false, false, 0, true},
        {"GXXP01", true, true, 0x2340, false},
        {"GXXJ01", true, false, 0, true},
    };
    return ret;
}

//  Reads all there is. Empty: whatever is wrong with the disc, it was either read
//  or there is a problem that can be shown.
std::string read_everything(std::vector<uint8_t> image){
    std::string problem;
    const std::unique_ptr<OrreDisc> disc = open_memory(std::move(image), problem);
    if (disc == nullptr){
        return problem.empty() ? "no disc, and no problem either" : "";
    }
    if (!problem.empty()){
        return "a disc and a problem";
    }
    for (const std::string& name : disc->room_names()){
        const std::shared_ptr<const OrreRoom> room = disc->room(name, problem);
        if ((room == nullptr) == problem.empty()){
            return "a room and a problem, or neither";
        }
        if (room == nullptr){
            continue;
        }
        for (const OrreRoomPart& part : room->parts){
            for (const std::vector<OrreTriangle>* list : {&part.floor, &part.walls, &part.passages, &part.things}){
                for (const OrreTriangle& t : *list){
                    for (const OrrePoint& p : t.corners){
                        if (!(std::abs(p.x) + std::abs(p.y) + std::abs(p.z) <= 3000000)){
                            return "a corner that is nowhere";
                        }
                    }
                }
            }
        }
        for (const OrrePerson& person : room->people){
            if (!(person.radius > 0 && person.radius <= 100 && person.facing >= 0 && person.facing <= 360)){
                return "a person with a size or a direction that can not be";
            }
        }
        for (const OrreEvent& event : room->events){
            if (event.entry < -1 || (event.to.empty() && event.entry != -1)){
                return "an entry of no room";
            }
        }
    }
    return "";
}

//  The random numbers of the standard are the same everywhere, how it makes a
//  choice of them is not.
uint32_t any_below(std::mt19937& random, uint32_t end){
    return static_cast<uint32_t>(random() % end);
}
void damage(std::mt19937& random, std::vector<uint8_t>& image){
    if (any_below(random, 8) == 0){
        image.resize(any_below(random, static_cast<uint32_t>(image.size())));
        return;
    }
    const uint32_t size = static_cast<uint32_t>(image.size());
    for (uint32_t left = 1 + any_below(random, 6); left > 0; left--){
        const size_t at = any_below(random, size / 4 - 1) * size_t(4);
        const std::array<uint32_t, 8> values{
            0, 1, 0xffffffff, 0x7fffffff, 0x80000000, size, any_below(random, 0x400), static_cast<uint32_t>(random())
        };
        const uint32_t kind = any_below(random, 10);
        if (kind >= values.size()){
            image[at + any_below(random, 4)] ^= static_cast<uint8_t>(1u << any_below(random, 8));
            continue;
        }
        for (size_t c = 0; c < 4; c++){
            image[at + c] = static_cast<uint8_t>((values[kind] >> (24 - 8 * c)) & 0xff);
        }
    }
}


class Test_PokemonOrre_Disc : public UnitTest{
public:
    Test_PokemonOrre_Disc()
        : UnitTest("AIPlaysAll::PokemonOrre - the rooms of a made-up disc")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        for (const Town& town : towns()){
            const std::vector<uint8_t> image = make_disc(town);
            failures += check_town(town, image);
            failures += check_town(town, without_empty_blocks(image));
        }
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};

class Test_PokemonOrre_WrongDisc : public UnitTest{
public:
    Test_PokemonOrre_WrongDisc()
        : UnitTest("AIPlaysAll::PokemonOrre - files that are not a disc of these games")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](std::vector<uint8_t> image, const std::string& word, const std::string& what){
            std::string problem;
            if (open_memory(std::move(image), problem) != nullptr || problem.find(word) == std::string::npos){
                failures += what + ": " + problem + " ";
            }
        };
        auto beginning = [](std::initializer_list<int> with){
            std::vector<uint8_t> ret;
            for (int x : with){
                ret.emplace_back(static_cast<uint8_t>(x));
            }
            ret.resize(0x10000);
            return ret;
        };
        check(beginning({'R', 'V', 'Z', 1}), "Dolphin", "an .rvz");
        check(beginning({'W', 'I', 'A', 1}), "Dolphin", "a .wia");
        check(beginning({0x01, 0xc0, 0x0b, 0xb1}), "Dolphin", "a .gcz");
        check(beginning({'P', 'K', 3, 4}), "Unpack", "a .zip");
        check(beginning({}), "GameCube", "zeros");
        check({}, "too short", "nothing");

        std::vector<uint8_t> other = make_disc(towns()[0]);
        other[1] = 'Z';
        check(other, "another game", "another game");

        std::string problem;
        if (OrreDisc::open(Filesystem::Path("no such folder/no such disc.iso"), problem) != nullptr || problem.empty()){
            failures += "a file that is not there. ";
        }
        if (OrreDisc::open(std::shared_ptr<const OrreDiscBytes>(), problem) != nullptr || problem.empty()){
            failures += "no image at all. ";
        }
        if (!failures.empty()){
            return failures;
        }
        return true;
    }
};

class Test_PokemonOrre_BrokenDisc : public UnitTest{
public:
    Test_PokemonOrre_BrokenDisc()
        : UnitTest("AIPlaysAll::PokemonOrre - broken discs only give a problem")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::mt19937 random(20261228);
        for (const Town& town : towns()){
            const std::vector<uint8_t> image = make_disc(town);
            for (uint32_t c = 0; c < 300; c++){
                std::vector<uint8_t> copy = image;
                damage(random, copy);
                const std::string failure = read_everything(std::move(copy));
                if (!failure.empty()){
                    return town.code + ", copy " + std::to_string(c) + ": " + failure;
                }
            }
        }
        return true;
    }
};


}


void add_tests_PokemonOrreDisc(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Disc>();
    database.add<Test_PokemonOrre_WrongDisc>();
    database.add<Test_PokemonOrre_BrokenDisc>();
}



}
}
