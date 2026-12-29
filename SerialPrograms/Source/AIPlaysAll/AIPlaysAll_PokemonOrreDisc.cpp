/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: the rooms of the player's own disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What is known of these files comes from people who took both games apart:
 *  OrrePort and orre-engine-docs (snatcherLeo), the decompilation and the PC port
 *  of Pokemon XD (imyourhuckleberryponcho, DonovanMontoya), Pokemon XD: Game in
 *  Darkness (PeanutPablo) and the Pokemon Orre Randomizer (KadenHD): CREDITS.md.
 *
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <set>
#include <utility>
#include "Common/Cpp/Filesystem/FileIO.h"
#include "AIPlaysAll_PokemonOrreDisc.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{


//  Something in the image is not as it has to be. Only thrown and caught in this
//  file: OrreDisc gives it back as a "problem".
struct Broken{
    std::string why;
};

//  The whole memory of the console is 24 MB: nothing that it loads is bigger.
constexpr uint32_t MAX_FILE = 24u << 20;
constexpr uint32_t MAX_DISC_FILES = 50000;
constexpr uint32_t MAX_DISC_PATH = 512;
constexpr uint32_t MAX_ARCHIVE_ENTRIES = 4096;
constexpr uint32_t MAX_PARTS = 1024;
//  (The biggest rooms have some thousands.)
constexpr size_t MAX_TRIANGLES = 120000;
//  Every module has a few.
constexpr size_t MAX_BANKS = 256;
constexpr uint32_t MAX_PEOPLE = 512;
constexpr uint32_t MAX_ENTRIES = 1024;
constexpr uint32_t MAX_CAMERAS = 1024;
//  Further than this from the middle is no place in a room.
constexpr float MAX_COORDINATE = 1000000;

constexpr float DEGREES = 57.29577951f;     //  Of one radian.


//
//  Bytes, and numbers in them: the most significant byte first, as the console
//  has them.
//

class Data{
public:
    Data() = default;
    explicit Data(std::vector<uint8_t> bytes)
        : m_bytes(std::move(bytes))
    {}

    size_t size() const{ return m_bytes.size(); }
    const std::vector<uint8_t>& bytes() const{ return m_bytes; }
    bool has(uint64_t at, uint64_t length) const{
        return at <= m_bytes.size() && length <= m_bytes.size() - at;
    }

    uint8_t u8(uint64_t at) const{
        return *get(at, 1);
    }
    uint16_t u16(uint64_t at) const{
        const uint8_t* p = get(at, 2);
        return static_cast<uint16_t>((p[0] << 8) | p[1]);
    }
    int16_t s16(uint64_t at) const{
        return static_cast<int16_t>(u16(at));
    }
    uint32_t u32(uint64_t at) const{
        const uint8_t* p = get(at, 4);
        return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16)
            | (static_cast<uint32_t>(p[2]) << 8) | p[3];
    }
    float f32(uint64_t at) const{
        return std::bit_cast<float>(u32(at));
    }
    //  A text that ends with a 0. nullopt: it does not end within "max".
    std::optional<std::string> text(uint64_t at, size_t max) const{
        std::string ret;
        for (; has(at, 1) && ret.size() <= max; at++){
            const uint8_t ch = m_bytes[static_cast<size_t>(at)];
            if (ch == 0){
                return ret;
            }
            ret += static_cast<char>(ch);
        }
        return std::nullopt;
    }

private:
    const uint8_t* get(uint64_t at, uint64_t length) const{
        if (!has(at, length)){
            throw Broken{"something in it points past its end"};
        }
        return m_bytes.data() + static_cast<size_t>(at);
    }

    std::vector<uint8_t> m_bytes;
};

//  A number that can be a place, a length or an angle.
float finite(const Data& data, uint64_t at){
    const float value = data.f32(at);
    if (!std::isfinite(value) || std::abs(value) > MAX_COORDINATE){
        throw Broken{"a place in the room is not a number"};
    }
    return value;
}
OrrePoint point(const Data& data, uint64_t at){
    return OrrePoint{finite(data, at), finite(data, at + 4), finite(data, at + 8)};
}

bool same_letters(const std::string& x, const std::string& y){
    auto lower = [](char ch){ return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch; };
    return x.size() == y.size() && std::equal(
        x.begin(), x.end(), y.begin(),
        [&](char a, char b){ return lower(a) == lower(b); }
    );
}


//
//  The image
//

class FileBytes : public OrreDiscBytes{
public:
    explicit FileBytes(const Filesystem::Path& path)
        : m_file(path, FileMode::READ | FileMode::BINARY)
    {
        if (m_file.is_open() && m_file.seek(0, SEEK_END)){
            const int64_t end = m_file.tell();
            m_size = end > 0 ? static_cast<uint64_t>(end) : 0;
        }
    }
    bool is_open() const{ return m_file.is_open(); }

    virtual uint64_t size() const override{ return m_size; }
    virtual bool read(uint64_t offset, uint8_t* to, size_t length) const override{
        if (offset > m_size || length > m_size - offset){
            return false;
        }
        LockGuard<Mutex> lg(m_lock);
        return m_file.seek(static_cast<int64_t>(offset), SEEK_SET) && m_file.read(to, length) == length;
    }

private:
    mutable Mutex m_lock;
    mutable FileIO m_file;
    uint64_t m_size = 0;
};

//  The disc in it. A .ciso leaves out the blocks that are empty.
class Image{
public:
    explicit Image(std::shared_ptr<const OrreDiscBytes> bytes)
        : m_bytes(std::move(bytes))
    {
        std::array<uint8_t, 8> head{};
        if (m_bytes->size() < 0x440 || !m_bytes->read(0, head.data(), head.size())){
            throw Broken{"it is too short"};
        }
        if (std::memcmp(head.data(), "CISO", 4) == 0){
            open_ciso(head);
        }
    }

    Data read(uint64_t offset, uint32_t size) const{
        if (size > MAX_FILE){
            throw Broken{"a file in it is bigger than the console could load"};
        }
        //  Not before it is known that they are there: a wrong size costs nothing.
        if (!m_block_size && (offset > m_bytes->size() || size > m_bytes->size() - offset)){
            throw Broken{"the disc image is cut off: it is shorter than the disc says"};
        }
        std::vector<uint8_t> ret(size);
        if (!m_block_size){
            if (!m_bytes->read(offset, ret.data(), ret.size())){
                throw Broken{"the disc image could not be read"};
            }
            return Data(std::move(ret));
        }
        for (size_t done = 0; done < ret.size();){
            const uint64_t at = offset + done;
            const uint64_t block = at / m_block_size;
            const uint64_t inside = at % m_block_size;
            const size_t part = static_cast<size_t>(std::min<uint64_t>(ret.size() - done, m_block_size - inside));
            if (block >= m_blocks.size()){
                throw Broken{"the disc image is cut off: it is shorter than the disc says"};
            }
            if (m_blocks[static_cast<size_t>(block)] != 0){
                if (!m_bytes->read(m_blocks[static_cast<size_t>(block)] + inside, ret.data() + done, part)){
                    throw Broken{"the disc image is cut off: it is shorter than the disc says"};
                }
            }
            done += part;
        }
        return Data(std::move(ret));
    }

private:
    static constexpr size_t CISO_HEAD = 0x8000;

    void open_ciso(const std::array<uint8_t, 8>& head){
        //  The least significant byte first, this one.
        const uint32_t block = head[4] | (static_cast<uint32_t>(head[5]) << 8)
            | (static_cast<uint32_t>(head[6]) << 16) | (static_cast<uint32_t>(head[7]) << 24);
        std::vector<uint8_t> map(CISO_HEAD - 8);
        if (block < 0x800 || block > 0x10000000 || !m_bytes->read(8, map.data(), map.size())){
            throw Broken{"its list of blocks can not be read"};
        }
        m_block_size = block;
        uint64_t place = CISO_HEAD;
        m_blocks.reserve(map.size());
        for (uint8_t present : map){
            m_blocks.emplace_back(present != 0 ? place : 0);
            place += present != 0 ? block : 0;
        }
    }

    std::shared_ptr<const OrreDiscBytes> m_bytes;
    uint32_t m_block_size = 0;              //  0: a plain image.
    std::vector<uint64_t> m_blocks;         //  Where each is. 0: it is empty.
};

//  What this file is, when it is not a plain image. Empty: no idea.
std::string other_format(const OrreDiscBytes& bytes){
    std::array<uint8_t, 8> head{};
    if (bytes.size() < head.size() || !bytes.read(0, head.data(), head.size())){
        return "";
    }
    auto begins = [&](std::initializer_list<int> with){
        return std::equal(with.begin(), with.end(), head.begin(), [](int x, uint8_t y){ return x == y; });
    };
    const char* dolphin = nullptr;
    if (begins({'R', 'V', 'Z', 1})) dolphin = "RVZ";
    if (begins({'W', 'I', 'A', 1})) dolphin = "WIA";
    if (begins({0x01, 0xc0, 0x0b, 0xb1})) dolphin = "GCZ";
    if (begins({'W', 'B', 'F', 'S'})) dolphin = "WBFS";
    if (begins({0xae, 0x0f, 0x38, 0xa2})) dolphin = "TGC";
    if (dolphin != nullptr){
        return std::string("This disc image is compressed (") + dolphin + "), and that can not be read here. "
            "The Dolphin emulator can make an .iso of it: right click the game in its list, "
            "\"Convert File...\", format ISO. Then choose that .iso.";
    }
    if (begins({'P', 'K', 3, 4}) || begins({'7', 'z', 0xbc, 0xaf}) || begins({'R', 'a', 'r', '!'}) || begins({0x1f, 0x8b})){
        return "This is a packed file (like a .zip). Unpack it first, and choose the .iso that comes out.";
    }
    return "";
}


struct DiscFile{
    uint32_t offset = 0;
    uint32_t size = 0;
};

//  The files of the disc, by their path in small letters.
std::map<std::string, DiscFile> read_file_table(const Image& image, const Data& header){
    const uint32_t offset = header.u32(0x424);
    const uint32_t size = header.u32(0x428);
    if (size < 12){
        throw Broken{"the list of its files is empty"};
    }
    const Data table = image.read(offset, size);
    const uint32_t count = table.u32(8);
    if (count == 0 || count > MAX_DISC_FILES || !table.has(0, 12 * static_cast<uint64_t>(count))){
        throw Broken{"the list of its files is damaged"};
    }

    std::map<std::string, DiscFile> ret;
    //  The folders around this one: where each ends, and its path.
    std::vector<std::pair<uint32_t, std::string>> folders{{count, ""}};
    for (uint32_t c = 1; c < count; c++){
        while (folders.size() > 1 && c >= folders.back().first){
            folders.pop_back();
        }
        const uint32_t word = table.u32(12 * static_cast<uint64_t>(c));
        const std::optional<std::string> name = table.text(
            12 * static_cast<uint64_t>(count) + (word & 0xffffff), MAX_DISC_PATH
        );
        if (!name){
            throw Broken{"the list of its files is damaged"};
        }
        std::string path = folders.back().second + *name;
        for (char& ch : path){
            ch = ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
        }
        const uint32_t first = table.u32(12 * static_cast<uint64_t>(c) + 4);
        const uint32_t second = table.u32(12 * static_cast<uint64_t>(c) + 8);
        if ((word >> 24) == 0){
            ret.emplace(std::move(path), DiscFile{first, second});
            continue;
        }
        if (second <= c || second > folders.back().first || path.size() > MAX_DISC_PATH){
            throw Broken{"the list of its files is damaged"};
        }
        folders.emplace_back(second, path + "/");
    }
    return ret;
}


//
//  An archive (.fsys)
//

//  "LZSS", the size of what comes out, 8 more bytes, and then it begins.
Data unpack(const Data& packed){
    constexpr size_t WINDOW = 0x1000;
    if (packed.size() < 16 || packed.u32(0) != 0x4c5a5353){
        throw Broken{"a packed file in it does not begin as it has to"};
    }
    const uint32_t total = packed.u32(4);
    //  Two bytes never become more than 18.
    if (total > MAX_FILE || total > packed.size() * 9){
        throw Broken{"a packed file in it has a wrong size"};
    }
    const std::vector<uint8_t>& in = packed.bytes();
    std::vector<uint8_t> out;
    out.reserve(total);
    std::array<uint8_t, WINDOW> window{};
    size_t place = 0xfee;
    size_t at = 16;
    uint32_t flags = 0;
    auto next = [&]() -> uint8_t{
        if (at >= in.size()){
            throw Broken{"a packed file in it ends too early"};
        }
        return in[at++];
    };
    auto put = [&](uint8_t byte){
        out.emplace_back(byte);
        window[place] = byte;
        place = (place + 1) % WINDOW;
    };
    while (out.size() < total){
        flags >>= 1;
        if ((flags & 0x100) == 0){
            flags = next() | 0xff00u;
        }
        if ((flags & 1) != 0){
            put(next());
            continue;
        }
        const uint8_t low = next();
        const uint8_t high = next();
        const size_t from = low | (static_cast<size_t>(high & 0xf0) << 4);
        const size_t length = (high & 0x0f) + size_t(3);
        for (size_t c = 0; c < length && out.size() < total; c++){
            put(window[(from + c) % WINDOW]);
        }
    }
    return Data(std::move(out));
}

struct ArchiveEntry{
    std::string name;
    uint32_t type = 0;
    uint32_t offset = 0;
    uint32_t unpacked = 0;
    uint32_t stored = 0;
    bool packed = false;
};

//  Some have an ending, like a file.
bool is_called(const ArchiveEntry& entry, const std::string& name){
    return same_letters(entry.name.substr(0, entry.name.find('.')), name);
}

class Archive{
public:
    static constexpr uint32_t WALLS = 3;
    static constexpr uint32_t SCRIPT = 7;
    static constexpr uint32_t MODULE = 14;

    Archive(const Image& image, const DiscFile& file)
        : m_image(image)
        , m_file(file)
    {
        const Data head = read(0, 0x40);
        if (head.u32(0) != 0x46535953){     //  "FSYS"
            throw Broken{"an archive in it does not begin as it has to"};
        }
        const uint32_t count = head.u32(0x0c);
        if (count > MAX_ARCHIVE_ENTRIES){
            throw Broken{"an archive in it is damaged"};
        }
        const Data places = read(read(head.u32(0x18), 4).u32(0), 4 * count);
        for (uint32_t c = 0; c < count; c++){
            const Data entry = read(places.u32(4 * static_cast<uint64_t>(c)), 0x28);
            ArchiveEntry add;
            add.offset = entry.u32(0x04);
            add.unpacked = entry.u32(0x08);
            add.packed = (entry.u32(0x0c) & 0x80000000) != 0;
            add.stored = entry.u32(0x14);
            add.type = entry.u32(0x20);
            const uint32_t name = entry.u32(0x24);
            if (name < m_file.size){
                add.name = read(name, std::min<uint32_t>(64, m_file.size - name)).text(0, 64).value_or("");
            }
            m_entries.emplace_back(std::move(add));
        }
    }

    const std::vector<ArchiveEntry>& entries() const{ return m_entries; }

    Data load(const ArchiveEntry& entry) const{
        if (entry.packed){
            return unpack(read(entry.offset, entry.stored));
        }
        return read(entry.offset, entry.stored != 0 ? entry.stored : entry.unpacked);
    }

    //  All of this type, the one that is called like the archive first.
    std::vector<const ArchiveEntry*> of_type(uint32_t type, const std::string& name) const{
        std::vector<const ArchiveEntry*> ret;
        for (const ArchiveEntry& entry : m_entries){
            if (entry.type == type){
                ret.emplace_back(&entry);
            }
        }
        std::stable_partition(ret.begin(), ret.end(), [&](const ArchiveEntry* entry){
            return is_called(*entry, name);
        });
        return ret;
    }

private:
    Data read(uint32_t offset, uint32_t size) const{
        if (offset > m_file.size || size > m_file.size - offset){
            throw Broken{"an archive in it is damaged"};
        }
        return m_image.read(static_cast<uint64_t>(m_file.offset) + offset, size);
    }

    const Image& m_image;
    DiscFile m_file;
    std::vector<ArchiveEntry> m_entries;
};


//
//  A module (REL): a piece of the program that is loaded later
//

//  A place in one of its sections.
struct Place{
    uint32_t section = 0;
    uint32_t offset = 0;
    friend bool operator<(const Place& x, const Place& y){
        return std::pair(x.section, x.offset) < std::pair(y.section, y.offset);
    }
    friend bool operator==(const Place& x, const Place& y){
        return x.section == y.section && x.offset == y.offset;
    }
};

class Module{
public:
    explicit Module(Data data)
        : m_data(std::move(data))
    {
        read_sections();
        read_links();
        read_code();
    }

    const Data& data() const{ return m_data; }

    //  Where this is in data(), when at least "size" bytes of the section are left.
    std::optional<size_t> find(const Place& place, uint64_t size) const{
        if (place.section >= m_sections.size()){
            return std::nullopt;
        }
        const Section& section = m_sections[place.section];
        if (section.start == 0 || place.offset > section.size || size > section.size - place.offset){
            return std::nullopt;
        }
        return static_cast<size_t>(section.start) + place.offset;
    }
    //  How much of its section comes after this.
    size_t left(const Place& place) const{
        return find(place, 0) ? static_cast<size_t>(m_sections[place.section].size - place.offset) : 0;
    }

    //  The pointer that stands here, to a place in the module itself.
    std::optional<Place> pointer(const Place& at) const{
        const Link* link = find_link(at);
        return link != nullptr && !link->outside ? std::optional<Place>(link->to) : std::nullopt;
    }
    //  The one that stands here, to an address of the main program. 0: none.
    uint32_t address(const Place& at) const{
        const Link* link = find_link(at);
        return link != nullptr && link->outside ? link->to.offset : 0;
    }

    //  What the start-up code writes: into a variable of the main program (by its
    //  address) the place of a table.
    const std::map<uint32_t, Place>& stores() const{ return m_stores; }
    //  Every place in the module that something in it points to.
    std::set<Place> targets() const{
        std::set<Place> ret;
        for (const Link& link : m_links){
            if (!link.outside){
                ret.insert(link.to);
            }
        }
        return ret;
    }

private:
    struct Section{
        uint32_t start = 0;
        uint32_t size = 0;
        bool code = false;
    };
    //  An address that is filled in when the module is loaded.
    struct Link{
        Place at;
        uint8_t type = 0;
        bool outside = false;       //  Of the main program: "offset" is the address.
        Place to;
    };
    static constexpr uint8_t WHOLE_ADDRESS = 1;
    static constexpr uint8_t LOW_HALF = 4;
    static constexpr uint8_t HIGH_HALF = 5;
    static constexpr uint8_t HIGH_HALF_ADJUSTED = 6;
    static constexpr uint8_t SKIP = 201;
    static constexpr uint8_t NEXT_SECTION = 202;
    static constexpr uint8_t END = 203;

    void read_sections(){
        const uint32_t count = m_data.u32(0x0c);
        const uint64_t table = m_data.u32(0x10);
        if (count > 64){
            throw Broken{"a module in it is damaged"};
        }
        for (uint32_t c = 0; c < count; c++){
            const uint32_t start = m_data.u32(table + 8 * static_cast<uint64_t>(c));
            Section section;
            section.start = start & ~3u;
            section.code = (start & 1) != 0;
            section.size = m_data.u32(table + 8 * static_cast<uint64_t>(c) + 4);
            //  (Without a start: memory that begins empty. It is not in the file.)
            if (section.start != 0 && !m_data.has(section.start, section.size)){
                throw Broken{"a module in it is damaged"};
            }
            m_sections.emplace_back(section);
        }
    }

    void read_links(){
        const uint32_t self = m_data.u32(0);
        const uint64_t table = m_data.u32(0x28);
        const uint32_t size = m_data.u32(0x2c);
        //  A list of links can not be longer than the file, all of them together
        //  neither.
        size_t budget = m_data.size() / 8 + 1;
        for (uint32_t c = 0; c + 8 <= size; c += 8){
            const uint32_t module = m_data.u32(table + c);
            uint64_t at = m_data.u32(table + c + 4);
            Place place;
            for (;; at += 8){
                if (budget-- == 0){
                    throw Broken{"a module in it is damaged"};
                }
                const uint8_t type = m_data.u8(at + 2);
                if (type == END){
                    break;
                }
                if (type == NEXT_SECTION){
                    place = Place{m_data.u8(at + 3), 0};
                    continue;
                }
                place.offset += m_data.u16(at);
                if (type == SKIP || (module != 0 && module != self)){
                    continue;
                }
                m_links.emplace_back(Link{
                    place, type, module == 0,
                    Place{module == 0 ? 0u : m_data.u8(at + 3), m_data.u32(at + 4)}
                });
            }
        }
        std::stable_sort(m_links.begin(), m_links.end(), [](const Link& x, const Link& y){ return x.at < y.at; });
    }

    const Link* find_link(const Place& at) const{
        auto iter = std::lower_bound(
            m_links.begin(), m_links.end(), at,
            [](const Link& x, const Place& y){ return x.at < y; }
        );
        return iter != m_links.end() && iter->at == at && iter->type == WHOLE_ADDRESS ? &*iter : nullptr;
    }

    //  The code builds the address of a table in two halves, the address of the
    //  variable as well, and stores the one into the other. The compiler mixes
    //  these with others, so this follows what is in each register.
    void read_code(){
        for (uint32_t section = 0; section < m_sections.size(); section++){
            if (m_sections[section].code && m_sections[section].start != 0){
                read_code(section);
            }
        }
    }
    void read_code(uint32_t section){
        struct Register{
            bool half = false;
            bool whole = false;
            bool outside = false;
            Place to;
        };
        std::array<Register, 32> registers;

        auto link = std::lower_bound(
            m_links.begin(), m_links.end(), Place{section, 0},
            [](const Link& x, const Place& y){ return x.at < y; }
        );
        const uint32_t end = m_sections[section].size & ~3u;
        for (uint32_t at = 0; at < end; at += 4){
            //  Of the half that an instruction ends with, or of the whole of it.
            const Link* here = nullptr;
            for (; link != m_links.end() && link->at.section == section && link->at.offset < at + 4; ++link){
                here = &*link;
            }
            const uint32_t code = m_data.u32(static_cast<uint64_t>(m_sections[section].start) + at);
            const uint32_t operation = code >> 26;
            Register& d = registers[(code >> 21) & 31];
            Register& a = registers[(code >> 16) & 31];
            const uint32_t shift = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(code & 0xffff)));

            switch (operation){
            case 15:    //  lis
                if (((code >> 16) & 31) == 0 && here != nullptr
                    && (here->type == HIGH_HALF_ADJUSTED || here->type == HIGH_HALF)
                ){
                    d = Register{true, false, here->outside, here->to};
                }else{
                    d = Register();
                }
                break;
            case 14:    //  addi
                if (((code >> 16) & 31) != 0 && here != nullptr && here->type == LOW_HALF
                    && a.half && a.outside == here->outside && a.to == here->to
                ){
                    d = Register{false, true, here->outside, here->to};
                }else if (((code >> 16) & 31) != 0 && here == nullptr && a.whole){
                    Register sum = a;
                    sum.to.offset += shift;
                    d = sum;
                }else{
                    d = Register();
                }
                break;
            case 36:    //  stw
                if (!d.whole || d.outside){
                    break;
                }
                if (here != nullptr){
                    if (here->type == LOW_HALF && here->outside){
                        m_stores.emplace(here->to.offset, d.to);
                    }
                }else if (a.whole && a.outside){
                    m_stores.emplace(a.to.offset + shift, d.to);
                }
                break;
            case 37: case 39: case 45: case 53: case 55:
                a = Register();     //  Stores that also change where they point.
                break;
            case 33: case 35: case 41: case 43:
                a = Register();     //  And such loads.
                d = Register();
                break;
            case 38: case 44: case 47: case 52: case 54:                //  Other stores
            case 48: case 49: case 50: case 51: case 59: case 63:       //  Not these registers
            case 10: case 11: case 16: case 17: case 19:                //  Comparing, jumping
                break;
            case 46:    //  lmw: this one and all after it.
                for (size_t c = (code >> 21) & 31; c < registers.size(); c++){
                    registers[c] = Register();
                }
                break;
            case 18:    //  b, bl: a function can use these for itself.
                if ((code & 1) != 0){
                    registers[0] = Register();
                    for (size_t c = 3; c <= 12; c++){
                        registers[c] = Register();
                    }
                }
                break;
            case 31:
                if (((code >> 1) & 0x3ff) == 444 && ((code >> 21) & 31) == ((code >> 11) & 31)){    //  mr
                    a = Register(d);
                    break;
                }
                a = Register();
                d = Register();
                break;
            case 20: case 21: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
                a = Register();     //  These have it there.
                break;
            default:
                d = Register();
                break;
            }
        }
    }

    Data m_data;
    std::vector<Section> m_sections;
    std::vector<Link> m_links;
    std::map<uint32_t, Place> m_stores;
};


//
//  The texts in a module
//

class Texts{
public:
    explicit Texts(const Module& module){
        const Data& data = module.data();
        //  Nothing says which of its tables are texts, so this looks at everything
        //  that something points to: numbers that go up, each with a place behind
        //  them.
        size_t budget = 4000000;
        for (const Place& place : module.targets()){
            const std::optional<size_t> at = module.find(place, 0x10);
            if (!at){
                continue;
            }
            Bank bank;
            bank.start = *at;
            bank.size = module.left(place);
            bank.count = data.u16(bank.start + 4);
            const uint64_t texts = 0x10 + 8 * static_cast<uint64_t>(bank.count);
            if (bank.count < 2 || texts > bank.size){
                continue;
            }
            const uint8_t first = data.u8(bank.start + 6);
            const uint8_t second = data.u8(bank.start + 7);
            const bool japanese = first == 0 && second == 0;
            if (!japanese && (first < 'A' || first > 'Z' || second < 'A' || second > 'Z')){
                continue;
            }
            bool good = true;
            for (uint64_t c = 0; good && c < bank.count; c++){
                if (budget-- == 0){
                    return;
                }
                const uint32_t offset = data.u32(bank.start + 0x14 + 8 * c);
                good = offset >= texts && offset < bank.size
                    && (c == 0 || data.u32(bank.start + 8 + 8 * c) < data.u32(bank.start + 0x10 + 8 * c));
            }
            if (!good){
                continue;
            }
            if (m_banks.size() >= MAX_BANKS){
                return;
            }
            //  The European discs have every text in five languages.
            const bool english = (first == 'U' && second == 'S') || (first == 'U' && second == 'K');
            m_banks.insert(english ? m_banks.begin() + static_cast<std::ptrdiff_t>(m_english++) : m_banks.end(), bank);
        }
    }

    bool has(const Data& data, uint32_t id) const{
        return find(data, id).has_value();
    }
    //  In UTF-8, without the colours and pauses.
    std::string get(const Data& data, uint32_t id) const{
        const std::optional<std::pair<size_t, size_t>> range = find(data, id);
        if (!range){
            return "";
        }
        std::string ret;
        char32_t high = 0;
        for (size_t at = range->first; at + 2 <= range->second && ret.size() < 64;){
            const uint16_t unit = data.u16(at);
            at += 2;
            if (unit == 0){
                break;
            }
            if (unit == 0xffff){
                if (at >= range->second){
                    break;
                }
                const uint8_t command = data.u8(at);
                at += size_t(1) + arguments(command);
                if (command == 0 && !ret.empty()){
                    ret += ' ';
                }
                continue;
            }
            if (unit >= 0xd800 && unit < 0xdc00){
                high = unit;
                continue;
            }
            char32_t letter = unit;
            if (unit >= 0xdc00 && unit < 0xe000){
                if (high == 0){
                    continue;
                }
                letter = 0x10000 + ((high - 0xd800) << 10) + (letter - 0xdc00);
            }
            high = 0;
            add_utf8(ret, letter);
        }
        while (!ret.empty() && ret.back() == ' '){
            ret.pop_back();
        }
        return ret;
    }

private:
    struct Bank{
        size_t start = 0;
        size_t size = 0;
        uint32_t count = 0;
    };

    //  How many bytes belong to a command in a text.
    static size_t arguments(uint8_t command){
        switch (command){
        case 0x08:
            return 4;
        case 0x07: case 0x09: case 0x38: case 0x52: case 0x53: case 0x54: case 0x5b: case 0x5c:
            return 1;
        default:
            return 0;
        }
    }
    static void add_utf8(std::string& to, char32_t letter){
        auto byte = [&](char32_t value){ to += static_cast<char>(static_cast<uint8_t>(value)); };
        if (letter < 0x80){
            byte(letter);
        }else if (letter < 0x800){
            byte(0xc0 | (letter >> 6));
            byte(0x80 | (letter & 0x3f));
        }else if (letter < 0x10000){
            byte(0xe0 | (letter >> 12));
            byte(0x80 | ((letter >> 6) & 0x3f));
            byte(0x80 | (letter & 0x3f));
        }else{
            byte(0xf0 | (letter >> 18));
            byte(0x80 | ((letter >> 12) & 0x3f));
            byte(0x80 | ((letter >> 6) & 0x3f));
            byte(0x80 | (letter & 0x3f));
        }
    }

    //  Where the text begins, and where its section ends.
    std::optional<std::pair<size_t, size_t>> find(const Data& data, uint32_t id) const{
        if (id == 0){
            return std::nullopt;
        }
        for (const Bank& bank : m_banks){
            uint32_t low = 0;
            uint32_t high = bank.count;
            while (low < high){
                const uint32_t middle = (low + high) / 2;
                if (data.u32(bank.start + 0x10 + 8 * static_cast<uint64_t>(middle)) < id){
                    low = middle + 1;
                }else{
                    high = middle;
                }
            }
            if (low < bank.count && data.u32(bank.start + 0x10 + 8 * static_cast<uint64_t>(low)) == id){
                const uint32_t offset = data.u32(bank.start + 0x14 + 8 * static_cast<uint64_t>(low));
                return std::pair(bank.start + offset, bank.start + bank.size);
            }
        }
        return std::nullopt;
    }

    std::vector<Bank> m_banks;
    size_t m_english = 0;
};


//
//  The tables that are about all rooms
//

struct Floor{
    std::string name;
    uint32_t id = 0;
    DiscFile file;
    //  The variables of the main program that its module writes its lists into.
    uint32_t people = 0;
    uint32_t entries = 0;
    uint32_t cameras = 0;
};
struct EventRow{
    OrreEvent::Kind kind = OrreEvent::Kind::PASSAGE;
    uint32_t id = 0;
    uint32_t script = 0;
    std::array<uint32_t, 4> arguments{};
};

//  The variables of the main program in which the module "common_rel" writes where
//  its tables are. How long a table is, is in the variable before it.
struct Variables{
    uint32_t floors;
    uint32_t events;
    uint32_t doors;
    uint32_t items;
    uint32_t names;
    uint32_t looks;
};
//  Of the American games: GC6E01 and GXXE01.
constexpr Variables COLOSSEUM_VARIABLES{0x80478fbc, 0x80478ec4, 0x80478ecc, 0x80478ebc, 0x80478f84, 0x80478e7c};
constexpr Variables XD_VARIABLES{0x804e8a34, 0x804e8904, 0x804e890c, 0x804e88f4, 0x804e89ec, 0x804e88a4};

//  An event starts a function of a script: which script, and which function.
constexpr uint32_t COMMON_SCRIPT = 0x05960000;
constexpr uint32_t ROOM_SCRIPT = 0x01000000;
constexpr uint32_t SCRIPT_MASK = 0xffff0000;
//  The functions of the common script that both games have. (5 is a door.)
constexpr uint32_t WAY_OUT = COMMON_SCRIPT | 4;
constexpr uint32_t LIFT = COMMON_SCRIPT | 6;
//  Colosseum only: out of the lift of the Realgam Tower, always to the same room.
constexpr uint32_t COLOSSEUM_TOWER_LIFT = COMMON_SCRIPT | 12;
constexpr uint32_t COLOSSEUM_TOWER_ROOM = 123;
constexpr uint32_t COLOSSEUM_PC = COMMON_SCRIPT | 13;
//  XD only.
constexpr uint32_t XD_WARP = COMMON_SCRIPT | 13;
constexpr uint32_t XD_PC = COMMON_SCRIPT | 14;


struct Table{
    Place place;
    size_t start = 0;       //  In Module::data()
    uint32_t count = 0;
    uint32_t row = 0;       //  How long each is.

    uint64_t at(uint32_t index) const{ return start + static_cast<uint64_t>(index) * row; }
    Place place_of(uint32_t index, uint32_t offset) const{
        return Place{place.section, place.offset + index * row + offset};
    }
};

//  The table that the module writes into this variable.
std::optional<Table> table_of(const Module& module, uint32_t variable, uint32_t row, uint32_t max_count){
    auto records = module.stores().find(variable);
    auto number = module.stores().find(variable - 4);
    if (records == module.stores().end() || number == module.stores().end()){
        return std::nullopt;
    }
    const std::optional<size_t> count_at = module.find(number->second, 4);
    if (!count_at){
        return std::nullopt;
    }
    Table ret;
    ret.place = records->second;
    ret.count = module.data().u32(*count_at);
    ret.row = row;
    if (ret.count == 0 || ret.count > max_count){
        return std::nullopt;
    }
    const std::optional<size_t> start = module.find(ret.place, static_cast<uint64_t>(ret.count) * row);
    if (!start){
        return std::nullopt;
    }
    ret.start = *start;
    return ret;
}

//  The table where we expect it, and else the one of all tables that has the most
//  good rows. "good_row(table, index)" says if a row can be one of this table;
//  "percent" of them have to be.
struct FoundTable{
    Table table;
    uint32_t variable = 0;
};
template <typename GoodRow>
std::optional<FoundTable> find_table(
    const Module& module, uint32_t expected, uint32_t row, uint32_t max_count, uint32_t percent,
    bool search, GoodRow&& good_row
){
    auto good_rows = [&](const Table& table){
        uint32_t good = 0;
        for (uint32_t c = 0; c < table.count; c++){
            good += good_row(table, c) ? 1u : 0u;
        }
        return static_cast<uint64_t>(good) * 100 >= static_cast<uint64_t>(percent) * table.count ? good : 0;
    };
    if (std::optional<Table> table = table_of(module, expected, row, max_count)){
        if (good_rows(*table) != 0){
            return FoundTable{*table, expected};
        }
    }
    std::optional<FoundTable> best;
    if (!search){
        return best;
    }
    uint32_t most = 1;      //  One good row can be an accident.
    size_t tries = 4096;
    for (const auto& [variable, place] : module.stores()){
        if (tries-- == 0){
            break;
        }
        std::optional<Table> table = table_of(module, variable, row, max_count);
        if (!table){
            continue;
        }
        const uint32_t good = good_rows(*table);
        if (good > most){
            most = good;
            best = FoundTable{*table, variable};
        }
    }
    return best;
}


//  The names of the archives by their number. Colosseum has 8 bytes for each, XD
//  has 16, and the wrong one of these gives only a few names.
std::map<uint32_t, std::string> read_archive_names(const Data& toc, OrreGame game){
    const uint32_t count = toc.u32(8);
    const uint32_t table = toc.u32(0x10);
    auto read = [&](uint32_t row){
        std::map<uint32_t, std::string> ret;
        if (count > MAX_DISC_FILES || !toc.has(table, static_cast<uint64_t>(count) * row)){
            return ret;
        }
        for (uint32_t c = 0; c < count; c++){
            const uint64_t at = table + static_cast<uint64_t>(c) * row;
            const uint32_t name_at = toc.u32(at + 4);
            const std::optional<std::string> name = toc.text(name_at, 64);
            const bool good = name_at >= 0x14 && name && !name->empty() && std::all_of(
                name->begin(), name->end(), [](char ch){ return ch > ' ' && ch < 0x7f; }
            );
            if (good && toc.u32(at) != 0){
                ret.emplace(toc.u32(at), *name);
            }
        }
        return ret;
    };
    std::map<uint32_t, std::string> narrow = read(8);
    std::map<uint32_t, std::string> wide = read(16);
    const bool take_wide = wide.size() == narrow.size() ? game == OrreGame::XD : wide.size() > narrow.size();
    return take_wide ? std::move(wide) : std::move(narrow);
}


//
//  A room
//

OrrePoint turned(OrrePoint p, const OrrePoint& by){
    auto turn = [](float& x, float& y, float angle){
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        const float was = x;
        x = c * was - s * y;
        y = s * was + c * y;
    };
    turn(p.y, p.z, by.x);       //  Around x, then y, then z.
    turn(p.z, p.x, by.y);
    turn(p.x, p.y, by.z);
    return p;
}

//  0 to 360.
float degrees(float angle){
    angle = std::fmod(angle, 360.0f);
    return angle < 0 ? angle + 360 : angle;
}

//  A list of triangles of 0x34 bytes: three corners, which way it looks, and the
//  number of the event. "event_at": where that is. 0: it has none.
std::vector<OrreTriangle> read_triangles(const Data& data, uint32_t group, uint32_t event_at, size_t& budget){
    std::vector<OrreTriangle> ret;
    if (group == 0){
        return ret;
    }
    const uint32_t start = data.u32(group);
    const uint32_t count = data.u32(static_cast<uint64_t>(group) + 4);
    if (count > budget || !data.has(start, static_cast<uint64_t>(count) * 0x34)){
        throw Broken{"its walls are damaged"};
    }
    budget -= count;
    ret.reserve(count);
    for (uint32_t c = 0; c < count; c++){
        const uint64_t at = start + static_cast<uint64_t>(c) * 0x34;
        OrreTriangle add;
        for (size_t corner = 0; corner < 3; corner++){
            add.corners[corner] = point(data, at + 12 * corner);
        }
        add.normal = point(data, at + 0x24);
        add.event = event_at != 0 ? data.u16(at + event_at) : uint16_t(0);
        ret.emplace_back(add);
    }
    return ret;
}

std::vector<OrreRoomPart> read_walls(const Data& data){
    const uint32_t start = data.u32(0);
    const uint32_t count = data.u32(4);
    if (count > MAX_PARTS){
        throw Broken{"its walls are damaged"};
    }
    size_t budget = MAX_TRIANGLES;
    std::vector<OrreRoomPart> ret;
    for (uint32_t c = 0; c < count; c++){
        const uint64_t at = start + static_cast<uint64_t>(c) * 0x40;
        OrreRoomPart part;
        part.floor = read_triangles(data, data.u32(at + 0x24), 0, budget);
        part.walls = read_triangles(data, data.u32(at + 0x28), 0, budget);
        part.passages = read_triangles(data, data.u32(at + 0x2c), 0x32, budget);
        part.things = read_triangles(data, data.u32(at + 0x30), 0x30, budget);

        //  The game stands on a triangle only when its corners go around it the
        //  right way, seen from above: the bottom of a floor is no floor.
        std::erase_if(part.floor, [](const OrreTriangle& t){
            const float ax = t.corners[1].x - t.corners[0].x;
            const float az = t.corners[1].z - t.corners[0].z;
            const float bx = t.corners[2].x - t.corners[0].x;
            const float bz = t.corners[2].z - t.corners[0].z;
            return t.normal.y == 0 || !(az * bx - ax * bz > 0);
        });

        //  Only of the parts that can move does the game use where they are. Of the
        //  others the numbers are there as well, and are not for this.
        part.moves = (data.u16(at + 0x3c) & 1) != 0;
        if (part.moves){
            const OrrePoint move = point(data, at);
            const OrrePoint turn = point(data, at + 0x0c);
            const OrrePoint scale = point(data, at + 0x18);
            for (std::vector<OrreTriangle>* list : {&part.floor, &part.walls, &part.passages, &part.things}){
                for (OrreTriangle& triangle : *list){
                    for (OrrePoint& p : triangle.corners){
                        p = turned(OrrePoint{p.x * scale.x, p.y * scale.y, p.z * scale.z}, turn);
                        p = OrrePoint{p.x + move.x, p.y + move.y, p.z + move.z};
                        if (!(std::abs(p.x) <= MAX_COORDINATE && std::abs(p.y) <= MAX_COORDINATE && std::abs(p.z) <= MAX_COORDINATE)){
                            throw Broken{"its walls are damaged"};
                        }
                    }
                    OrrePoint& n = triangle.normal;
                    n = turned(OrrePoint{
                        scale.x != 0 ? n.x / scale.x : n.x,
                        scale.y != 0 ? n.y / scale.y : n.y,
                        scale.z != 0 ? n.z / scale.z : n.z
                    }, turn);
                    const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                    if (length > 0 && std::isfinite(length)){
                        n = OrrePoint{n.x / length, n.y / length, n.z / length};
                    }else{
                        n = OrrePoint();
                    }
                }
            }
        }
        ret.emplace_back(std::move(part));
    }
    return ret;
}

//  A list that the module of a room gives to the main program: how many, and the
//  records. Without one the room has none of these.
std::optional<Table> list_of(const Module& module, uint32_t variable, uint32_t row, uint32_t max_count){
    auto store = module.stores().find(variable);
    if (variable == 0 || store == module.stores().end()){
        return std::nullopt;
    }
    const Place& place = store->second;
    const std::optional<Place> number = module.pointer(place);
    const std::optional<Place> records = module.pointer(Place{place.section, place.offset + 4});
    const std::optional<size_t> count_at = number ? module.find(*number, 4) : std::nullopt;
    if (!count_at){
        throw Broken{"one of its lists is damaged"};
    }
    Table ret;
    ret.count = module.data().u32(*count_at);
    ret.row = row;
    if (ret.count == 0){
        return std::nullopt;
    }
    const std::optional<size_t> start = records && ret.count <= max_count
        ? module.find(*records, static_cast<uint64_t>(ret.count) * row)
        : std::nullopt;
    if (!start){
        throw Broken{"one of its lists is damaged"};
    }
    ret.place = *records;
    ret.start = *start;
    return ret;
}


//
//  The scripts of Colosseum: a way out that depends on the story is in one
//

//  Which numbers the two functions of the program have that go to another room.
//  They are in a table of the American game. 0: not known.
struct ScriptLinks{
    uint32_t plain = 0;
    uint32_t with_sound = 0;
};
ScriptLinks read_script_links(const Image& image, uint32_t program){
    constexpr uint32_t TABLE = 0x802e1cf0;
    constexpr uint32_t COUNT = 247;
    constexpr uint32_t ROW = 12;
    constexpr uint32_t PLAIN = 0x80113828;
    constexpr uint32_t WITH_SOUND = 0x8011388c;

    ScriptLinks ret;
    const Data head = image.read(program, 0xd8);
    for (uint64_t c = 0; c < 18; c++){
        const uint32_t offset = head.u32(4 * c);
        const uint32_t address = head.u32(0x48 + 4 * c);
        const uint32_t size = head.u32(0x90 + 4 * c);
        if (TABLE < address || TABLE - address > size || size - (TABLE - address) < COUNT * ROW){
            continue;
        }
        const Data table = image.read(static_cast<uint64_t>(program) + offset + (TABLE - address), COUNT * ROW);
        for (uint32_t row = 0; row < COUNT; row++){
            const uint32_t function = table.u32(static_cast<uint64_t>(row) * ROW);
            ret.plain = function == PLAIN ? row : ret.plain;
            ret.with_sound = function == WITH_SOUND ? row : ret.with_sound;
        }
        break;
    }
    return ret;
}

//  Where a function of a script goes to, when it always goes to the same place.
std::optional<std::pair<uint32_t, uint32_t>> script_way_out(
    const Data& script, uint32_t function, const ScriptLinks& links
){
    const uint32_t count = script.u16(4);
    if (function >= count){
        return std::nullopt;
    }
    uint64_t at = script.u32(0x18 + 4 * static_cast<uint64_t>(function));
    if (at == 0){
        return std::nullopt;
    }
    uint64_t end = script.size();
    for (uint64_t c = 0; c < count; c++){
        const uint32_t other = script.u32(0x18 + 4 * c);
        if (other > at && other < end){
            end = other;
        }
    }
    //  None is as long as this. (And a broken one could keep us busy for hours.)
    if (at > end || end - at > 0x10000){
        return std::nullopt;
    }

    //  How many bytes follow an instruction.
    constexpr std::array<uint8_t, 38> OPERANDS{
        0, 0, 0, 3, 8, 0, 4, 4, 5, 0, 0, 0, 0, 2, 2, 1, 3, 1, 1, 1,
        2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 2, 2, 4, 4, 4
    };
    std::optional<std::pair<uint32_t, uint32_t>> ret;
    std::vector<uint32_t> numbers;      //  That were put down just before this.
    while (at < end){
        const uint8_t code = script.u8(at++);
        if (code >= OPERANDS.size() || (code >= 9 && code <= 12) || at + OPERANDS[code] > end){
            return std::nullopt;
        }
        std::optional<std::pair<uint32_t, uint32_t>> way;
        if (code == 8){
            numbers.emplace_back(script.u32(at + 1));
        }else if (code == 2){
            numbers.emplace_back(0xffffffff);
        }else{
            const size_t size = numbers.size();
            if (code == 37){
                const size_t given = script.u16(at + 2);
                if (given <= size && given >= 3){
                    const uint32_t called = numbers[size - given];
                    if (called != 0 && ((called == links.plain && given == 3) || (called == links.with_sound && given == 4))){
                        way = std::pair(numbers[size - given + 1], numbers[size - given + 2]);
                    }
                }
            }else if (code == 4 && script.u32(at) == WAY_OUT && size >= 3){
                way = std::pair(numbers[size - 3], numbers[size - 2]);
            }
            numbers.clear();
        }
        at += OPERANDS[code];
        if (way){
            if (ret && *ret != *way){
                return std::nullopt;
            }
            ret = way;
        }
    }
    return ret;
}


std::string printable(const std::string& text){
    std::string ret;
    for (char ch : text){
        ret += ch > ' ' && ch < 0x7f ? ch : '?';
    }
    return ret;
}


}


struct OrreDisc::Tables{
    Tables(std::shared_ptr<const OrreDiscBytes> bytes)
        : image(std::move(bytes))
    {}

    Image image;
    std::vector<Floor> floors;
    std::map<uint32_t, size_t> floor_by_id;
    //  By the number of the room.
    std::map<uint32_t, std::vector<EventRow>> events;
    std::map<uint32_t, std::vector<OrrePerson>> items;
    //  The parts of its walls that are a door.
    std::map<uint32_t, std::set<uint32_t>> doors;
    //  By the numbers that a person has for these.
    std::vector<std::string> names;
    std::vector<float> radii;
    ScriptLinks links;

    void read(OrreGame game, const std::string& code, const Data& header);
    void read_floors(const Module& module, const Table& table, OrreGame game,
        const std::map<uint32_t, std::string>& archives, const std::map<std::string, DiscFile>& files);
    void give_names();

    std::string name(uint32_t id) const{
        auto iter = floor_by_id.find(id);
        return iter != floor_by_id.end() ? floors[iter->second].name : "";
    }
    bool is_lift(uint32_t room, const EventRow& row, bool needs_other_side) const;
    std::vector<OrreEvent> read_events(OrreGame game, const Floor& floor, const Archive& archive) const;
    std::shared_ptr<const OrreRoom> read_room(OrreGame game, const Floor& floor) const;
};


void OrreDisc::Tables::read_floors(
    const Module& module, const Table& table, OrreGame game,
    const std::map<uint32_t, std::string>& archives, const std::map<std::string, DiscFile>& files
){
    const bool xd = game == OrreGame::XD;
    for (uint32_t c = 0; c < table.count; c++){
        const uint64_t at = table.at(c);
        Floor add;
        add.id = xd ? module.data().u16(at + 2) : module.data().u32(at + 0x0c);
        if (add.id == 0 || add.id > 0xffff || floor_by_id.contains(add.id)){
            continue;
        }
        //  XD has one for each language of the disc, and most are the same.
        for (uint32_t offset = xd ? 0x2c : 4; offset < (xd ? 0x40u : 8u); offset += 4){
            auto archive = archives.find(module.data().u32(at + offset));
            if (archive == archives.end()){
                continue;
            }
            std::string path = archive->second + ".fsys";
            for (char& ch : path){
                ch = ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
            }
            auto file = files.find(path);
            if (file != files.end()){
                add.name = archive->second;
                add.file = file->second;
                break;
            }
        }
        if (add.name.empty()){
            continue;
        }
        add.people = module.address(table.place_of(c, xd ? 0x0c : 0x14));
        add.entries = module.address(table.place_of(c, xd ? 0x10 : 0x18));
        add.cameras = module.address(table.place_of(c, xd ? 0x14 : 0x1c));
        floor_by_id.emplace(add.id, floors.size());
        floors.emplace_back(std::move(add));
    }
}

//  A few rooms have the same archive. The one that the ways of other rooms go to
//  is the one that the player knows: the others get their number behind it.
void OrreDisc::Tables::give_names(){
    std::map<uint32_t, size_t> ways;
    for (const auto& [room, rows] : events){
        for (const EventRow& row : rows){
            if (row.script == WAY_OUT && row.arguments[0] != room){
                ways[row.arguments[0]]++;
            }
        }
    }
    std::map<std::string, size_t> owner;
    for (size_t c = 0; c < floors.size(); c++){
        auto [iter, is_new] = owner.emplace(floors[c].name, c);
        if (!is_new && ways[floors[c].id] > ways[floors[iter->second].id]){
            iter->second = c;
        }
    }
    for (size_t c = 0; c < floors.size(); c++){
        if (owner.at(floors[c].name) != c){
            floors[c].name += "#" + std::to_string(floors[c].id);
        }
    }
}

void OrreDisc::Tables::read(OrreGame game, const std::string& code, const Data& header){
    const bool xd = game == OrreGame::XD;
    const bool american = code == (xd ? "GXXE01" : "GC6E01");
    const Variables& usual = xd ? XD_VARIABLES : COLOSSEUM_VARIABLES;

    const std::map<std::string, DiscFile> files = read_file_table(image, header);
    auto toc = files.find("gsfsys.toc");
    auto common = files.find("common.fsys");
    if (toc == files.end() || common == files.end()){
        throw Broken{"the files of the game are not in it"};
    }
    const std::map<uint32_t, std::string> archives = read_archive_names(
        image.read(toc->second.offset, toc->second.size), game
    );

    const Archive archive(image, common->second);
    std::vector<const ArchiveEntry*> modules = archive.of_type(Archive::MODULE, "common_rel");
    if (modules.empty()){
        throw Broken{"the tables of the game are not in it"};
    }
    if (!is_called(*modules[0], "common_rel")){
        modules[0] = *std::max_element(modules.begin(), modules.end(), [](const ArchiveEntry* x, const ArchiveEntry* y){
            return x->unpacked < y->unpacked;
        });
    }
    const Module module(archive.load(*modules[0]));
    const Data& data = module.data();

    //  The rooms. What makes this table easy to know: the number of an archive in
    //  each row, and pointers to variables of the main program.
    const std::optional<FoundTable> floor_table = find_table(
        module, usual.floors, xd ? 0x40 : 0x4c, 4096, 50, true,
        [&](const Table& table, uint32_t row){
            const uint64_t at = table.at(row);
            const uint32_t id = xd ? data.u16(at + 2) : data.u32(at + 0x0c);
            const uint32_t first = xd ? 0x0c : 0x14;
            return id != 0 && id <= 0xffff
                && archives.contains(data.u32(at + (xd ? 0x2c : 4)))
                && (module.address(table.place_of(row, first)) != 0
                    || module.address(table.place_of(row, first + 4)) != 0
                    || module.address(table.place_of(row, first + 8)) != 0);
        }
    );
    if (!floor_table){
        throw Broken{"this version of the game (" + code + ") is not known here: the list of its rooms can not be found"};
    }
    read_floors(module, floor_table->table, game, archives, files);

    std::set<uint32_t> rooms;
    for (uint32_t c = 0; c < floor_table->table.count; c++){
        const uint64_t at = floor_table->table.at(c);
        rooms.insert(xd ? data.u16(at + 2) : data.u32(at + 0x0c));
    }
    rooms.erase(0);

    //  On the other discs the variables are elsewhere, but mostly in the same order.
    auto expected = [&](uint32_t variable){ return floor_table->variable + (variable - usual.floors); };

    //  What every event of every room does.
    const std::optional<FoundTable> event_table = find_table(
        module, expected(usual.events), 0x1c, 20000, 80, true,
        [&](const Table& table, uint32_t row){
            const uint64_t at = table.at(row);
            const uint32_t room = data.u16(at + 2);
            const uint32_t script = data.u32(at + 8) & SCRIPT_MASK;
            return data.u8(at) <= 8 && (room == 0 || rooms.contains(room)) && data.u32(at + 4) <= 0xffff
                && (script == 0 || script == COMMON_SCRIPT || script == ROOM_SCRIPT);
        }
    );
    if (!event_table){
        throw Broken{"this version of the game (" + code + ") is not known here: the list of the ways between its rooms can not be found"};
    }
    for (uint32_t c = 0; c < event_table->table.count; c++){
        const uint64_t at = event_table->table.at(c);
        EventRow add;
        add.id = data.u32(at + 4);
        add.script = data.u32(at + 8);
        const uint8_t type = data.u8(at);
        if (type < 1 || type > 3 || add.script == 0 || add.id > 0xffff){
            continue;
        }
        add.kind = type == 1 ? OrreEvent::Kind::PASSAGE : type == 2 ? OrreEvent::Kind::DOOR : OrreEvent::Kind::THING;
        for (size_t k = 0; k < add.arguments.size(); k++){
            add.arguments[k] = data.u32(at + 0x0c + 4 * k);
        }
        events[data.u16(at + 2)].emplace_back(add);
    }
    give_names();

    //  Without the rest a room is still a room, so these may be missing.
    const std::optional<FoundTable> item_table = find_table(
        module, expected(usual.items), 0x1c, 4096, 80, true,
        [&](const Table& table, uint32_t row){
            const uint64_t at = table.at(row);
            const uint32_t look = data.u8(at) >> 5;
            bool good = look >= 1 && look <= 3 && rooms.contains(data.u16(at + 4));
            for (uint32_t k = 0x10; k < 0x1c; k += 4){
                good = good && std::abs(data.f32(at + k)) <= MAX_COORDINATE;
            }
            return good;
        }
    );
    for (uint32_t c = 0; item_table && c < item_table->table.count; c++){
        const uint64_t at = item_table->table.at(c);
        const uint32_t look = data.u8(at) >> 5;
        if (look < 1 || look > 3){
            continue;
        }
        bool somewhere = true;
        for (uint32_t k = 0x10; k < 0x1c; k += 4){
            somewhere = somewhere && std::abs(data.f32(at + k)) <= MAX_COORDINATE;
        }
        if (!somewhere){
            //  One damaged row is no reason to do without the others.
            continue;
        }
        std::vector<OrrePerson>& list = items[data.u16(at + 4)];
        if (list.size() >= MAX_PEOPLE){
            continue;
        }
        OrrePerson add;
        add.index = ORRE_FIRST_ITEM_INDEX + static_cast<int>(list.size());
        add.at = point(data, at + 0x10);
        add.facing = degrees(static_cast<float>(data.s16(at + 2)));
        add.is_item = true;
        list.emplace_back(std::move(add));
    }

    const std::optional<FoundTable> door_table = find_table(
        module, expected(usual.doors), 0x18, 4096, 90, true,
        [&](const Table& table, uint32_t row){
            const uint64_t at = table.at(row);
            const int16_t part = data.s16(at + 0x0a);
            return rooms.contains(data.u16(at + 0x0c)) && part >= -1 && part < static_cast<int32_t>(MAX_PARTS);
        }
    );
    for (uint32_t c = 0; door_table && c < door_table->table.count; c++){
        const uint64_t at = door_table->table.at(c);
        const int16_t part = data.s16(at + 0x0a);
        if (part >= 0){
            doors[data.u16(at + 0x0c)].insert(static_cast<uint32_t>(part));
        }
    }

    const Texts texts(module);
    const std::optional<FoundTable> name_table = find_table(
        module, expected(usual.names), 8, 4096, 60, true,
        [&](const Table& table, uint32_t row){ return texts.has(data, data.u32(table.at(row) + 4)); }
    );
    for (uint32_t c = 0; name_table && c < name_table->table.count; c++){
        names.emplace_back(texts.get(data, data.u32(name_table->table.at(c) + 4)));
    }

    //  How thick everybody is: a table of little else than numbers. Many others
    //  look like it, so this one is only taken from its own place.
    const std::optional<FoundTable> look_table = find_table(
        module, expected(usual.looks), xd ? 0x34 : 0x2c, 4096, 90, false,
        [&](const Table& table, uint32_t row){
            const float radius = data.f32(table.at(row) + (xd ? 0x10 : 0x18));
            return radius >= 0 && radius <= 100;
        }
    );
    for (uint32_t c = 0; look_table && c < look_table->table.count; c++){
        const float radius = data.f32(look_table->table.at(c) + (xd ? 0x10 : 0x18));
        radii.emplace_back(radius >= 0.5f && radius <= 100 ? radius : OrrePerson().radius);
    }

    if (american && !xd){
        links = read_script_links(image, header.u32(0x420));
    }
}


//  A lift: which one it is, the room and the lift that it goes to. That one goes
//  back to this, and by that they are known, also in the script of a room.
bool OrreDisc::Tables::is_lift(uint32_t room, const EventRow& row, bool needs_other_side) const{
    if (row.arguments[1] == room || !floor_by_id.contains(row.arguments[1])){
        return false;
    }
    if (!needs_other_side){
        return true;
    }
    auto other = events.find(row.arguments[1]);
    return row.arguments[0] != 0 && row.arguments[2] != 0 && other != events.end() && std::any_of(
        other->second.begin(), other->second.end(),
        [&](const EventRow& back){
            return back.arguments[0] == row.arguments[2] && back.arguments[1] == room
                && back.arguments[2] == row.arguments[0]
                && (back.script == row.script || (row.script & SCRIPT_MASK) == ROOM_SCRIPT);
        }
    );
}

std::vector<OrreEvent> OrreDisc::Tables::read_events(OrreGame game, const Floor& floor, const Archive& archive) const{
    std::vector<OrreEvent> ret;
    auto rows = events.find(floor.id);
    if (rows == events.end()){
        return ret;
    }
    const bool xd = game == OrreGame::XD;

    std::optional<Data> script;
    if (!xd){
        const std::vector<const ArchiveEntry*> scripts = archive.of_type(Archive::SCRIPT, floor.name);
        if (!scripts.empty()){
            script = archive.load(*scripts[0]);
        }
    }

    std::map<std::pair<OrreEvent::Kind, uint32_t>, size_t> known;
    for (const EventRow& row : rows->second){
        OrreEvent add;
        add.id = static_cast<uint16_t>(row.id);
        add.kind = row.kind;
        add.pc = row.script == (xd ? XD_PC : COLOSSEUM_PC);

        uint32_t room = 0;
        uint32_t entry = 0xffffffff;
        if (row.script == WAY_OUT || (xd && row.script == XD_WARP)){
            room = row.arguments[0];
            entry = row.arguments[1];
        }else if (!xd && row.script == COLOSSEUM_TOWER_LIFT){
            room = COLOSSEUM_TOWER_ROOM;
        }else if (row.script == LIFT ? is_lift(floor.id, row, !xd)
            : (row.script & SCRIPT_MASK) == ROOM_SCRIPT && is_lift(floor.id, row, true)
        ){
            room = row.arguments[1];
        }else if (script && (row.script & SCRIPT_MASK) == ROOM_SCRIPT){
            //  A script that is not as we think it is says nothing about the room.
            std::optional<std::pair<uint32_t, uint32_t>> way;
            try{
                way = script_way_out(*script, row.script & 0xffff, links);
            }catch (const Broken&){}
            if (way){
                room = way->first;
                entry = way->second;
            }
        }
        add.to = name(room);
        add.entry = !add.to.empty() && entry < MAX_ENTRIES ? static_cast<int>(entry) : -1;

        //  More than one thing can happen: that it is a way out is what counts.
        auto [iter, is_new] = known.emplace(std::pair(row.kind, row.id), ret.size());
        if (is_new){
            ret.emplace_back(std::move(add));
            continue;
        }
        OrreEvent& was = ret[iter->second];
        was.pc = was.pc || add.pc;
        if (was.to.empty()){
            was.to = std::move(add.to);
            was.entry = add.entry;
        }
    }
    return ret;
}

std::shared_ptr<const OrreRoom> OrreDisc::Tables::read_room(OrreGame game, const Floor& floor) const{
    const bool xd = game == OrreGame::XD;
    const Archive archive(image, floor.file);
    const std::string archive_name = floor.name.substr(0, floor.name.find('#'));

    auto room = std::make_shared<OrreRoom>();
    room->name = floor.name;
    room->id = floor.id;

    const std::vector<const ArchiveEntry*> walls = archive.of_type(Archive::WALLS, archive_name);
    if (!walls.empty()){
        room->parts = read_walls(archive.load(*walls[0]));
    }
    if (auto iter = doors.find(floor.id); iter != doors.end()){
        for (uint32_t part : iter->second){
            if (part < room->parts.size() && room->parts[part].floor.empty()){
                room->parts[part].moves = true;
            }
        }
    }
    std::erase_if(room->parts, [](const OrreRoomPart& part){
        return part.floor.empty() && part.walls.empty() && part.passages.empty() && part.things.empty();
    });
    if (std::all_of(room->parts.begin(), room->parts.end(), [](const OrreRoomPart& part){ return part.floor.empty(); })){
        throw Broken{"it has no floor to walk on, so it is a menu or a battlefield"};
    }

    for (const ArchiveEntry* entry : archive.of_type(Archive::MODULE, archive_name)){
        const Module module(archive.load(*entry));
        const Data& data = module.data();
        const auto& stores = module.stores();
        if (!stores.contains(floor.people) && !stores.contains(floor.entries) && !stores.contains(floor.cameras)){
            continue;
        }
        if (const std::optional<Table> table = list_of(module, floor.entries, 0x10, MAX_ENTRIES)){
            for (uint32_t c = 0; c < table->count; c++){
                const uint64_t at = table->at(c);
                room->entries.emplace_back(OrreEntry{
                    point(data, at + 4), degrees(static_cast<float>(data.s16(at)))
                });
            }
        }
        if (const std::optional<Table> table = list_of(module, floor.people, 0x24, MAX_PEOPLE)){
            for (uint32_t c = 0; c < table->count; c++){
                const uint64_t at = table->at(c);
                const uint32_t bits = data.u8(at);
                const uint32_t more = data.u8(at + 1);
                const size_t look = data.u16(at + 6);
                const size_t name_index = data.u16(at + 8);
                OrrePerson add;
                add.index = static_cast<int>(c);
                add.name = name_index < names.size() ? names[name_index] : "";
                add.at = point(data, at + 0x18);
                add.facing = degrees(static_cast<float>(data.s16(at + 4)));
                add.radius = look < radii.size() ? radii[look] : add.radius;
                add.wanders = (xd ? more >> 5 : bits & 7) == 2;
                add.over_a_counter = (bits & (xd ? 0x08 : 0x10)) != 0;
                add.silent = data.u32(at + 0x14) == 0 || (xd ? (more >> 3) & 3 : more >> 6) == 3;
                room->people.emplace_back(std::move(add));
            }
        }
        if (const std::optional<Table> table = list_of(module, floor.cameras, xd ? 0x34 : 0x18, MAX_CAMERAS)){
            for (uint32_t c = 0; c < table->count; c++){
                //  XD has a byte in front that says what kind it is.
                const uint64_t at = table->at(c) + (xd ? 4 : 0);
                room->cameras.emplace_back(OrreCamera{
                    point(data, at), finite(data, at + 0x0c), finite(data, at + 0x10),
                    degrees(finite(data, at + 0x14) * DEGREES)
                });
            }
        }
        break;
    }
    if (auto iter = items.find(floor.id); iter != items.end()){
        room->people.insert(room->people.end(), iter->second.begin(), iter->second.end());
    }
    room->events = read_events(game, floor, archive);
    return room;
}


//
//  OrreDisc
//

OrreDisc::OrreDisc() = default;
OrreDisc::~OrreDisc() = default;

std::unique_ptr<OrreDisc> OrreDisc::open(const Filesystem::Path& path, std::string& problem){
    auto bytes = std::make_shared<FileBytes>(path);
    if (!bytes->is_open()){
        problem = "The disc image could not be opened. Is it still there, and does no other program have it open?";
        return nullptr;
    }
    return open(std::move(bytes), problem);
}

std::unique_ptr<OrreDisc> OrreDisc::open(std::shared_ptr<const OrreDiscBytes> bytes, std::string& problem){
    problem.clear();
    if (bytes == nullptr){
        problem = "There is no disc image.";
        return nullptr;
    }
    problem = other_format(*bytes);
    if (!problem.empty()){
        return nullptr;
    }
    try{
        std::unique_ptr<OrreDisc> ret(new OrreDisc());
        auto tables = std::make_unique<Tables>(std::move(bytes));
        const Data header = tables->image.read(0, 0x440);
        if (header.u32(0x1c) != 0xc2339f3d){
            problem = "This is not the disc image of a GameCube game. Choose the .iso, .gcm or .ciso "
                "that you made of your own Pokemon Colosseum or Pokemon XD.";
            return nullptr;
        }
        for (uint64_t c = 0; c < 6; c++){
            ret->m_game_code += static_cast<char>(header.u8(c));
        }
        ret->m_game_code = printable(ret->m_game_code);
        if (ret->m_game_code.starts_with("GC6")){
            ret->m_game = OrreGame::COLOSSEUM;
        }else if (ret->m_game_code.starts_with("GXX")){
            ret->m_game = OrreGame::XD;
        }else{
            problem = "This is the disc of another game (" + ret->m_game_code
                + "). Choose the one of Pokemon Colosseum or Pokemon XD: Gale of Darkness.";
            return nullptr;
        }
        tables->read(ret->m_game, ret->m_game_code, header);
        if (tables->floors.empty()){
            throw Broken{"none of its rooms are there"};
        }
        ret->m_tables = std::move(tables);
        return ret;
    }catch (const Broken& e){
        problem = "This disc image can not be used: " + e.why + ".";
        return nullptr;
    }
}

std::vector<std::string> OrreDisc::room_names() const{
    std::vector<std::string> ret;
    for (const Floor& floor : m_tables->floors){
        ret.emplace_back(floor.name);
    }
    return ret;
}
std::string OrreDisc::room_name(uint32_t id) const{
    return m_tables->name(id);
}

std::shared_ptr<const OrreRoom> OrreDisc::room(const std::string& name, std::string& problem) const{
    problem.clear();
    {
        LockGuard<Mutex> lg(m_lock);
        auto iter = m_rooms.find(name);
        if (iter != m_rooms.end()){
            return iter->second;
        }
    }
    auto floor = std::find_if(
        m_tables->floors.begin(), m_tables->floors.end(),
        [&](const Floor& x){ return x.name == name; }
    );
    if (floor == m_tables->floors.end()){
        problem = "There is no room \"" + name + "\" on this disc.";
        return nullptr;
    }
    try{
        std::shared_ptr<const OrreRoom> ret = m_tables->read_room(m_game, *floor);
        LockGuard<Mutex> lg(m_lock);
        return m_rooms.emplace(name, std::move(ret)).first->second;
    }catch (const Broken& e){
        problem = "The room \"" + name + "\" can not be used: " + e.why + ".";
        return nullptr;
    }
}



}
}
