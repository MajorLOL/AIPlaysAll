/*  AIPlaysAll Legends: Arceus Seed Finder (by hand, or read from a modded Switch)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The search is a port of Pokemon Automation's PLA-SeedFinder (BSD 3-Clause,
 *  Copyright (c) 2022, Pokemon Automation; the whole notice is in
 *  AIPlaysAll_LASeedFinder.h). What is in which part: see the header.
 *
 */

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iterator>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>
#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_LASeedFinder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{



//  ---------------------------------------------------------------------
//  The generator and the search
//  ---------------------------------------------------------------------

bool is_shiny(uint32_t pid, uint32_t id32){
    return ((pid >> 16) ^ (pid & 0xffff) ^ (id32 >> 16) ^ (id32 & 0xffff)) < 16;
}

Stats generate(uint64_t seed, size_t rolls, int guaranteed_ivs){
    Pokemon::Xoroshiro128Plus rng(seed, XOROSHIRO_S1);
    Stats stats;
    stats.ec = (uint32_t)rng.next();
    stats.made_up_id = (uint32_t)rng.next();
    for (size_t roll = 0; roll < rolls; roll++){
        stats.pid = (uint32_t)rng.next();
    }
    for (int count = 0; count < guaranteed_ivs;){
        const size_t index = (size_t)rng.nextInt(6);
        if (stats.ivs[index] == -1){
            stats.ivs[index] = 31;
            count++;
        }
    }
    for (int& iv : stats.ivs){
        if (iv == -1){
            iv = (int)rng.nextInt(32);
        }
    }
    return stats;
}


namespace{

inline uint64_t rotl(uint64_t x, int k){
    return (x << k) | (x >> (64 - k));
}
inline void step(uint64_t& s0, uint64_t& s1){
    s1 ^= s0;
    s0 = rotl(s0, 24) ^ s1 ^ (s1 << 16);
    s1 = rotl(s1, 37);
}

//  Eight seeds at a time, side by side (so that the compiler can keep
//  them in registers): true if any of them gives "pid" within the rolls.
//  Only then are they looked at one by one.
constexpr size_t LANES = 8;

//  "mask": the bits of the PID to look at.
bool any_pid(uint64_t low, uint64_t upper, uint32_t pid, uint32_t mask, uint8_t max_rolls){
    uint64_t s0[LANES];
    uint64_t s1[LANES];
    for (size_t k = 0; k < LANES; k++){
        s0[k] = low | ((upper + k) << 32);
        s1[k] = XOROSHIRO_S1;
        step(s0[k], s1[k]);                 //  past the EC
    }
    uint32_t hit = 0;
    for (uint8_t roll = 0; roll < max_rolls; roll++){
        for (size_t k = 0; k < LANES; k++){
            step(s0[k], s1[k]);
            hit |= (uint32_t)((((uint32_t)(s0[k] + s1[k]) ^ pid) & mask) == 0);
        }
    }
    return hit != 0;
}

void report_pids(
    uint64_t low, uint64_t upper, size_t lanes, uint32_t pid, bool shiny, uint8_t max_rolls,
    std::vector<std::pair<uint64_t, uint8_t>>& hits
){
    for (size_t k = 0; k < lanes; k++){
        const uint64_t seed = low | ((upper + k) << 32);
        uint64_t s0 = seed;
        uint64_t s1 = XOROSHIRO_S1;
        step(s0, s1);
        const uint32_t made_up_id = (uint32_t)(s0 + s1);
        for (uint8_t roll = 1; roll <= max_rolls; roll++){
            step(s0, s1);
            const uint32_t rolled = (uint32_t)(s0 + s1);
            if (shiny){
                //  The game stops rolling at the first shiny one.
                if (is_shiny(rolled, made_up_id)){
                    if (((rolled ^ pid) & 0xffff) == 0){
                        hits.emplace_back(seed, roll);
                    }
                    break;
                }
            }else if (rolled == pid){
                hits.emplace_back(seed, roll);
            }
        }
    }
}

bool fits(const Stats& wanted, const Stats& made){
    if (wanted.ec != made.ec || ((wanted.pid ^ made.pid) & (wanted.shiny ? 0xffff : 0xffffffff)) != 0){
        return false;
    }
    if (wanted.shiny && !is_shiny(made.pid, made.made_up_id)){
        return false;
    }
    for (size_t c = 0; c < 6; c++){
        if (wanted.ivs[c] >= 0 && wanted.ivs[c] != made.ivs[c]){
            return false;
        }
    }
    return true;
}

}


std::vector<SeedMatch> find_seeds_in(
    const Stats& wanted, uint8_t max_rolls,
    uint64_t first_upper, uint64_t count, size_t threads,
    const std::function<void(double)>& progress,
    const std::atomic<bool>* stop
){
    max_rolls = std::clamp<uint8_t>(max_rolls, (uint8_t)1, (uint8_t)32);
    if (threads == 0){
        threads = std::max<size_t>(1, std::thread::hardware_concurrency());
    }
    const uint64_t low = (uint32_t)((wanted.ec - XOROSHIRO_S1) & 0xFFFFFFFF);
    //  Small enough that every thread gets many, large enough to cost
    //  nothing to hand out; a multiple of LANES.
    const uint64_t CHUNK = std::clamp<uint64_t>(count / (threads * 64), 1024, (uint64_t)1 << 20) / LANES * LANES;
    const uint64_t chunks = (count + CHUNK - 1) / CHUNK;

    std::atomic<uint64_t> next_chunk(0);
    std::mutex lock;
    uint64_t done = 0;
    std::vector<std::pair<uint64_t, uint8_t>> hits;

    auto work = [&](){
        std::vector<std::pair<uint64_t, uint8_t>> mine;
        while (true){
            if (stop != nullptr && stop->load(std::memory_order_relaxed)){
                break;
            }
            const uint64_t chunk = next_chunk.fetch_add(1);
            if (chunk >= chunks){
                break;
            }
            const uint64_t start = first_upper + chunk * CHUNK;
            const uint64_t end = first_upper + std::min(count, (chunk + 1) * CHUNK);
            uint64_t upper = start;
            for (; upper + LANES <= end; upper += LANES){
                if (any_pid(low, upper, wanted.pid, wanted.shiny ? 0xffff : 0xffffffff, max_rolls)){
                    report_pids(low, upper, LANES, wanted.pid, wanted.shiny, max_rolls, mine);
                }
            }
            if (upper < end){
                report_pids(low, upper, (size_t)(end - upper), wanted.pid, wanted.shiny, max_rolls, mine);
            }
            std::lock_guard<std::mutex> lg(lock);
            done++;
            if (progress){
                progress((double)done / (double)chunks);
            }
        }
        std::lock_guard<std::mutex> lg(lock);
        hits.insert(hits.end(), mine.begin(), mine.end());
    };

    if (threads == 1 || chunks <= 1){
        work();
    }else{
        std::vector<PoolThread> pool;
        for (size_t c = 0; c < std::min<uint64_t>(threads, chunks); c++){
            pool.emplace_back(work);
        }
        for (PoolThread& thread : pool){
            thread.join();
        }
    }

    //  The IVs: with 0 to 5 IVs of 31 (one seed can fit more than one).
    std::set<std::tuple<uint64_t, uint8_t, uint8_t>> found;
    for (const auto& hit : hits){
        for (int guaranteed = 0; guaranteed <= 5; guaranteed++){
            if (fits(wanted, generate(hit.first, hit.second, guaranteed))){
                found.emplace(hit.first, hit.second, (uint8_t)guaranteed);
            }
        }
    }
    std::vector<SeedMatch> ret;
    for (const auto& item : found){
        ret.push_back(SeedMatch{std::get<0>(item), std::get<1>(item), std::get<2>(item)});
    }
    return ret;
}

std::vector<SeedMatch> find_seeds(
    const Stats& wanted, uint8_t max_rolls, size_t threads,
    const std::function<void(double)>& progress,
    const std::atomic<bool>* stop
){
    return find_seeds_in(wanted, max_rolls, 0, (uint64_t)1 << 32, threads, progress, stop);
}



//  ---------------------------------------------------------------------
//  PA8
//  ---------------------------------------------------------------------

namespace{

constexpr size_t PA8_BLOCK = 0x58;

//  The order of the four blocks for each of the 24 shuffles: for shuffle
//  "sv", block i of the plain data is stored at place ORDER[sv][i] (the
//  same table as in every game since Generation 4).
const uint8_t ORDER[24][4] = {
    {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 3, 1, 2}, {0, 2, 3, 1}, {0, 3, 2, 1},
    {1, 0, 2, 3}, {1, 0, 3, 2}, {2, 0, 1, 3}, {3, 0, 1, 2}, {2, 0, 3, 1}, {3, 0, 2, 1},
    {1, 2, 0, 3}, {1, 3, 0, 2}, {2, 1, 0, 3}, {3, 1, 0, 2}, {2, 3, 0, 1}, {3, 2, 0, 1},
    {1, 2, 3, 0}, {1, 3, 2, 0}, {2, 1, 3, 0}, {3, 1, 2, 0}, {2, 3, 1, 0}, {3, 2, 1, 0},
};

uint16_t get16(const std::vector<uint8_t>& data, size_t at){
    return (uint16_t)(data[at] | (data[at + 1] << 8));
}
uint32_t get32(const std::vector<uint8_t>& data, size_t at){
    return (uint32_t)data[at] | ((uint32_t)data[at + 1] << 8) | ((uint32_t)data[at + 2] << 16) | ((uint32_t)data[at + 3] << 24);
}

//  XOR with the numbers of the LCG, seeded with the EC.
void crypt(std::vector<uint8_t>& data, uint32_t seed){
    for (size_t at = 8; at + 1 < PA8_STORED_SIZE; at += 2){
        seed = 0x41C64E6D * seed + 0x00006073;
        const uint16_t x = (uint16_t)(seed >> 16);
        data[at] ^= (uint8_t)(x & 0xff);
        data[at + 1] ^= (uint8_t)(x >> 8);
    }
}

uint16_t checksum(const std::vector<uint8_t>& data){
    uint16_t sum = 0;
    for (size_t at = 8; at + 1 < PA8_STORED_SIZE; at += 2){
        sum = (uint16_t)(sum + get16(data, at));
    }
    return sum;
}

}

bool decrypt_pa8(std::vector<uint8_t>& data, std::string& error){
    if (data.size() < PA8_STORED_SIZE){
        error = "the Pokemon is " + std::to_string(data.size()) + " bytes, not " + std::to_string(PA8_STORED_SIZE);
        return false;
    }
    data.resize(PA8_STORED_SIZE);
    const uint32_t ec = get32(data, 0);
    const size_t sv = ((ec >> 13) & 31) % 24;
    crypt(data, ec);
    const std::vector<uint8_t> stored(data);
    for (size_t block = 0; block < 4; block++){
        std::memcpy(
            data.data() + 8 + block * PA8_BLOCK,
            stored.data() + 8 + ORDER[sv][block] * PA8_BLOCK,
            PA8_BLOCK
        );
    }
    if (checksum(data) != get16(data, 6)){
        error = "the checksum does not fit (not a Pokemon of Legends: Arceus, or the place in memory is wrong)";
        return false;
    }
    return true;
}

void encrypt_pa8(std::vector<uint8_t>& data){
    data.resize(PA8_STORED_SIZE);
    const uint32_t ec = get32(data, 0);
    const size_t sv = ((ec >> 13) & 31) % 24;
    const std::vector<uint8_t> plain(data);
    for (size_t block = 0; block < 4; block++){
        std::memcpy(
            data.data() + 8 + ORDER[sv][block] * PA8_BLOCK,
            plain.data() + 8 + block * PA8_BLOCK,
            PA8_BLOCK
        );
    }
    crypt(data, ec);
}

BoxPokemon read_pa8(const std::vector<uint8_t>& data){
    BoxPokemon mon;
    if (data.size() < PA8_STORED_SIZE){
        return mon;
    }
    mon.species = get16(data, 0x08);
    mon.ec = get32(data, 0x00);
    mon.pid = get32(data, 0x1C);
    mon.id32 = get32(data, 0x0C);
    mon.empty = mon.species == 0;
    mon.alpha = (data[0x16] & 0x20) != 0;
    //  Stored as HP, Atk, Def, Spe, SpA, SpD; given in the game's order.
    const uint32_t iv32 = get32(data, 0x94);
    mon.ivs[0] = (int)((iv32 >> 0) & 31);
    mon.ivs[1] = (int)((iv32 >> 5) & 31);
    mon.ivs[2] = (int)((iv32 >> 10) & 31);
    mon.ivs[5] = (int)((iv32 >> 15) & 31);
    mon.ivs[3] = (int)((iv32 >> 20) & 31);
    mon.ivs[4] = (int)((iv32 >> 25) & 31);
    mon.shiny = is_shiny(mon.pid, mon.id32);
    return mon;
}



//  ---------------------------------------------------------------------
//  sys-botbase
//  ---------------------------------------------------------------------

uint64_t box_pointer_for_version(const std::string& version){
    //  [[main+X]+1F0]+68 is box 1, slot 1 (PKHeX-Plugins, LiveHeX).
    if (version == "1.0.0") return 0x4275470;
    if (version == "1.0.1") return 0x427B470;
    if (version == "1.0.2") return 0x427C470;
    if (version == "1.1.1") return 0x42BA6B0;
    return 0;
}

bool split_address(const std::string& text, std::string& host, uint16_t& port){
    return SysBot::split_address(text, host, port);
}

bool parse_hex_reply(const std::string& line, std::vector<uint8_t>& bytes){
    return SysBot::parse_hex_reply(line, bytes);
}



namespace{

std::string hex(uint64_t value, int digits){
    return QString("%1").arg((qulonglong)value, digits, 16, QChar('0')).toUpper().toStdString();
}


const char* const STAT_NAMES[6] = {"HP", "Atk", "Def", "SpA", "SpD", "Spe"};

std::string ivs_text(const int ivs[6]){
    std::string text;
    for (size_t c = 0; c < 6; c++){
        text += (c == 0 ? "" : " ") + std::string(STAT_NAMES[c]) + " " + (ivs[c] < 0 ? std::string("?") : std::to_string(ivs[c]));
    }
    return text;
}

}



//  ---------------------------------------------------------------------
//  The last find of a hunt
//  ---------------------------------------------------------------------

Stats stats_of(const BoxPokemon& pokemon){
    Stats stats;
    stats.ec = pokemon.ec;
    stats.pid = pokemon.pid;
    stats.shiny = pokemon.shiny;
    std::copy(std::begin(pokemon.ivs), std::end(pokemon.ivs), std::begin(stats.ivs));
    return stats;
}
std::string stats_text(const Stats& stats){
    return "EC " + hex(stats.ec, 8) + ", PID " + hex(stats.pid, 8) + ", IVs " + ivs_text(stats.ivs) +
        (stats.shiny ? ", shiny" : "");
}

std::string last_find_file(){
    return SETTINGS_PATH() + "AIPlaysAll-LegendsArceus-LastFind.json";
}

bool save_last_find(const std::string& path, const LastFind& find, std::string& error){
    QJsonArray ivs;
    for (int iv : find.stats.ivs){
        ivs.append(iv);
    }
    QJsonObject object;
    object["name"] = QString::fromStdString(find.name);
    object["ec"] = QString::fromStdString(hex(find.stats.ec, 8));
    object["pid"] = QString::fromStdString(hex(find.stats.pid, 8));
    object["ivs"] = ivs;
    object["shiny"] = find.stats.shiny;
    QSaveFile file(QString::fromStdString(path));
    const QByteArray data = QJsonDocument(object).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()){
        error = "Could not write " + path + ": " + file.errorString().toStdString();
        return false;
    }
    return true;
}

bool load_last_find(const std::string& path, LastFind& find, std::string& error){
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)){
        error = "There is no last find yet. The Burmy Hunter keeps one when it can read the memory of a modded Switch.";
        return false;
    }
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonArray ivs = object["ivs"].toArray();
    LastFind ret;
    ret.name = object["name"].toString().toStdString();
    ret.stats.shiny = object["shiny"].toBool();
    bool ok_ec = false;
    bool ok_pid = false;
    ret.stats.ec = object["ec"].toString().toUInt(&ok_ec, 16);
    ret.stats.pid = object["pid"].toString().toUInt(&ok_pid, 16);
    bool ok = ok_ec && ok_pid && ivs.size() == 6;
    for (int c = 0; ok && c < 6; c++){
        ret.stats.ivs[c] = ivs[c].toInt(-2);
        ok = -1 <= ret.stats.ivs[c] && ret.stats.ivs[c] <= 31;
    }
    if (!ok){
        error = "The file with the last find is broken: " + path;
        return false;
    }
    find = std::move(ret);
    return true;
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

namespace{

bool parse_hex32(const std::string& text, uint32_t& value){
    QString s = QString::fromStdString(text).trimmed();
    if (s.startsWith("0x", Qt::CaseInsensitive)){
        s = s.mid(2);
    }
    bool ok = false;
    const qulonglong v = s.toULongLong(&ok, 16);
    if (!ok || s.isEmpty() || s.size() > 8){
        return false;
    }
    value = (uint32_t)v;
    return true;
}

bool parse_ivs(const std::string& text, int ivs[6]){
    const QStringList parts = QString::fromStdString(text).split(QRegularExpression("[\\s,/]+"), Qt::SkipEmptyParts);
    if (parts.size() != 6){
        return false;
    }
    for (int c = 0; c < 6; c++){
        bool ok = false;
        const int value = parts[c].toInt(&ok);
        if (!ok || value < -1 || value > 31){
            return false;
        }
        ivs[c] = value;
    }
    return true;
}


enum class Source{
    BY_HAND,
    SWITCH,
    LAST_FIND,
};


class SeedFinder_Descriptor : public ComputerProgramDescriptor{
public:
    SeedFinder_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:LASeedFinder",
            Pokemon::STRING_POKEMON + " LA", "Seed Finder",
            "",
            "Finds the seed and the shiny rolls of a wild " + Pokemon::STRING_POKEMON + " from its EC, PID and "
            "IVs: typed in, or read from a box of a modded Switch (sys-botbase). No controller needed.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};


class SeedFinder : public ComputerProgramInstance{
public:
    SeedFinder()
        : SETUP_TEXT(
            "<b>Experimental:</b> the search is checked against " + Pokemon::STRING_POKEMON + " made by the same "
            "generator; reading from a Switch is not tried on one yet. Tell us how it goes.<br>"
            "<b>What it does:</b> a wild " + Pokemon::STRING_POKEMON + " of Legends: Arceus is made from one "
            "64-bit seed. From its EC, PID and IVs this finds that seed, how many shiny rolls it had, and how many "
            "IVs were set to 31. It tries 4 billion seeds on every core of this computer: about a minute, less "
            "with fewer rolls. A port of Pokemon Automation's PLA-SeedFinder (BSD 3-Clause).<br>"
            "<b>A shiny:</b> the game changes half of its PID. Tick the box below for one that you type in; its six IVs "
            "are then needed.<br>"
            "<b>The numbers:</b> the EC, PID and IVs are not shown in the game. Type them in from PKHeX, or let "
            "the program read them from a box of a modded Switch with "
            "<a href=\"https://github.com/PokemonAutomation/sys-botbase-cpp\">sys-botbase 3</a> "
            "(a separate project, GPL-3.0): the Switch and this computer on the same network, the game running, and the " + Pokemon::STRING_POKEMON +
            " in the box and slot below. Versions 1.0.0, 1.0.1, 1.0.2 and 1.1.1 of the game. Only memory is "
            "read; nothing is written or pressed."
        )
        , SOURCE(
            "<b>Where the numbers come from:</b>",
            {
                {Source::BY_HAND, "hand",   "Typed in below"},
                {Source::SWITCH,  "switch", "Read from a box of a modded Switch (sys-botbase)"},
                {Source::LAST_FIND, "last-find", "The last find of a hunt (Burmy Hunter with a modded Switch)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Source::BY_HAND
        )
        , EC(
            false,
            "<b>EC (Encryption Constant), hex:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            "", "0123abCD"
        )
        , PID(
            false,
            "<b>PID, hex:</b>",
            LockMode::LOCK_WHILE_RUNNING,
            "", "0123abCD"
        )
        , IVS(
            false,
            "<b>IVs:</b><br>HP, Atk, Def, SpA, SpD, Spe, with spaces between. -1 for one you do not know.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "31 31 -1 31 15 6"
        )
        , IS_SHINY(
            "<b>It is shiny:</b><br>For a " + Pokemon::STRING_POKEMON + " that you type in.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , ADDRESS(
            false,
            "<b>Address of sys-botbase (optional):</b><br>The Switch's IP address, with the port if it is not "
            "6000 (System Settings, Internet, shows the IP address). Empty: the address of the modded Switch that the "
            "setup asks for (Settings, \"Open the setup\").",
            LockMode::LOCK_WHILE_RUNNING,
            "", "192.168.1.90:6000"
        )
        , BOX(
            "<b>Box (1 to 32):</b>",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 32
        )
        , BOX_SLOT(
            "<b>Slot (1 to 30):</b><br>Counted left to right, then top to bottom: the first of the second row is 7.",
            LockMode::LOCK_WHILE_RUNNING,
            1, 1, 30
        )
        , MAX_ROLLS(
            "<b>Most shiny rolls (1 to 32):</b><br>32 covers every case (a mass outbreak with the Shiny Charm and a "
            "perfect Pokedex page is 32 at most). Lower is quicker.",
            LockMode::LOCK_WHILE_RUNNING,
            32, 1, 32
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(SOURCE);
        PA_ADD_OPTION(EC);
        PA_ADD_OPTION(PID);
        PA_ADD_OPTION(IVS);
        PA_ADD_OPTION(IS_SHINY);
        PA_ADD_OPTION(ADDRESS);
        PA_ADD_OPTION(BOX);
        PA_ADD_OPTION(BOX_SLOT);
        PA_ADD_OPTION(MAX_ROLLS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Legends: Arceus: Seed Finder, experimental)", COLOR_BLUE);

        Stats wanted;
        if ((Source)SOURCE == Source::SWITCH){
            wanted = read_from_switch(env, scope);
        }else if ((Source)SOURCE == Source::LAST_FIND){
            LastFind find;
            std::string error;
            if (!load_last_find(last_find_file(), find, error)){
                throw UserSetupError(env.logger(), error);
            }
            env.log("The last find: " + find.name + ".", COLOR_BLUE);
            wanted = find.stats;
        }else{
            if (!parse_hex32(EC, wanted.ec)){
                throw UserSetupError(env.logger(), "The EC must be 8 hex digits, like 0123abCD.");
            }
            if (!parse_hex32(PID, wanted.pid)){
                throw UserSetupError(env.logger(), "The PID must be 8 hex digits, like 0123abCD.");
            }
            if (!parse_ivs(IVS, wanted.ivs)){
                throw UserSetupError(env.logger(), "The IVs must be six numbers from 0 to 31 (or -1), like 31 31 -1 31 15 6.");
            }
            wanted.shiny = IS_SHINY;
            if (wanted.shiny && std::any_of(std::begin(wanted.ivs), std::end(wanted.ivs), [](int iv){ return iv < 0; })){
                throw UserSetupError(env.logger(), "For a shiny, all six IVs are needed.");
            }
        }

        const uint8_t max_rolls = (uint8_t)(uint32_t)MAX_ROLLS;
        const size_t threads = std::max<size_t>(1, std::thread::hardware_concurrency());
        env.log(
            "Searching: " + stats_text(wanted) +
            ", 1 to " + std::to_string(max_rolls) + " rolls, " + std::to_string(threads) + " threads.",
            COLOR_BLUE
        );

        std::atomic<bool> stop(false);
        int last_tenth = 0;
        QElapsedTimer timer;
        timer.start();
        const std::vector<SeedMatch> matches = find_seeds(
            wanted, max_rolls, threads,
            [&](double part){
                if (scope.cancelled()){
                    stop.store(true);
                }
                const int tenth = (int)(part * 10);
                if (tenth > last_tenth){
                    last_tenth = tenth;
                    env.log(std::to_string(tenth * 10) + "% searched...");
                }
            },
            &stop
        );
        scope.throw_if_cancelled();
        const double seconds = (double)timer.elapsed() / 1000.;

        if (matches.empty()){
            env.log(
                "No seed found (" + QString::number(seconds, 'f', 1).toStdString() + " s). Check the numbers; "
                "a Pokemon that was not wild (a gift, a trade, an egg) or more rolls than allowed cannot be found.",
                COLOR_RED
            );
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "No seed found.");
        }
        env.log(
            std::to_string(matches.size()) + (matches.size() == 1 ? " seed" : " seeds") + " found in " +
            QString::number(seconds, 'f', 1).toStdString() + " s:",
            COLOR_GREEN
        );
        for (const SeedMatch& match : matches){
            const Stats made = generate(match.seed, match.rolls, match.guaranteed_ivs);
            env.log(
                "Seed 0x" + hex(match.seed, 16) + ": " + std::to_string(match.rolls) +
                (match.rolls == 1 ? " roll" : " rolls") + ", " + std::to_string(match.guaranteed_ivs) +
                " IVs of 31 (EC " + hex(made.ec, 8) + ", PID " + hex(made.pid, 8) + ", IVs " + ivs_text(made.ivs) + ")",
                COLOR_GREEN
            );
        }
    }

private:
    Stats read_from_switch(ProgramEnvironment& env, CancellableScope& scope){
        std::string host;
        uint16_t port = 6000;
        SysBot::resolve_address(env.logger(), ADDRESS, "Address of sys-botbase", host, port);
        SysBot::Connection bot(env.logger(), scope);
        env.log("Connecting to sys-botbase at " + host + ":" + std::to_string(port) + "...");
        bot.connect(host, port);
        const std::string version_of_botbase = bot.ask("getVersion");
        env.log("sys-botbase " + version_of_botbase + ".");

        const std::string title = bot.title_id();
        if (title.empty()){
            throw UserSetupError(env.logger(), "No game is running on the Switch: start Legends: Arceus first.");
        }
        if (title != TITLE_ID){
            throw UserSetupError(
                env.logger(),
                "The game on the Switch is " + title + ", not Legends: Arceus (" + TITLE_ID + ")."
            );
        }
        const std::string version = bot.game_version();
        const uint64_t jump = box_pointer_for_version(version);
        if (jump == 0){
            throw UserSetupError(
                env.logger(),
                "Version " + version + " of Legends: Arceus is not known here (1.0.0, 1.0.1, 1.0.2 and 1.1.1 are). "
                "Type the numbers in by hand instead."
            );
        }
        env.log("Legends: Arceus " + version + ".");

        const uint64_t first = bot.peek_main_u64(jump);
        const uint64_t second = bot.peek_absolute_u64(first + 0x1F0);
        const uint64_t box = (uint32_t)BOX - 1;
        const uint64_t slot = (uint32_t)BOX_SLOT - 1;
        const uint64_t address = second + 0x68 + (box * 30 + slot) * PA8_STORED_SIZE;
        std::vector<uint8_t> data = bot.peek_absolute(address, PA8_STORED_SIZE);
        if (std::all_of(data.begin(), data.end(), [](uint8_t b){ return b == 0; })){
            throw UserSetupError(
                env.logger(),
                "Box " + std::to_string(box + 1) + ", slot " + std::to_string(slot + 1) + " is empty."
            );
        }
        std::string error;
        if (!decrypt_pa8(data, error)){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "What was read is no Pokemon: " + error + ".");
        }
        const BoxPokemon mon = read_pa8(data);
        if (mon.empty){
            throw UserSetupError(
                env.logger(),
                "Box " + std::to_string(box + 1) + ", slot " + std::to_string(slot + 1) + " is empty."
            );
        }
        env.log(
            "Box " + std::to_string(box + 1) + ", slot " + std::to_string(slot + 1) + ": Pokedex #" +
            std::to_string(mon.species) + (mon.alpha ? " (alpha)" : "") + ", " + stats_text(stats_of(mon)) + ".",
            COLOR_BLUE
        );
        return stats_of(mon);
    }

private:
    StaticTextOption SETUP_TEXT;
    EnumDropdownOption<Source> SOURCE;
    StringOption EC;
    StringOption PID;
    StringOption IVS;
    BooleanCheckBoxOption IS_SHINY;
    StringOption ADDRESS;
    SimpleIntegerOption<uint32_t> BOX;
    SimpleIntegerOption<uint32_t> BOX_SLOT;
    SimpleIntegerOption<uint32_t> MAX_ROLLS;
};

std::unique_ptr<ComputerProgramInstance> SeedFinder_Descriptor::make_instance() const{
    return std::make_unique<SeedFinder>();
}

}


std::unique_ptr<PanelDescriptor> make_SeedFinder(){
    return std::make_unique<SeedFinder_Descriptor>();
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_LASeedFinder : public UnitTest{
public:
    Test_LASeedFinder()
        : UnitTest("AIPlaysAll::LegendsArceus - seed finder, PA8 and sys-botbase replies")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The generator: the first number is the EC.
        {
            const uint64_t seed = 0x123456789ABCDEF0;
            const Stats made = generate(seed, 1, 0);
            check(made.ec == ((seed + XOROSHIRO_S1) & 0xFFFFFFFF), "the EC is the first number");
            const Stats three = generate(seed, 3, 3);
            int perfect = 0;
            for (int iv : three.ivs){
                check(0 <= iv && iv <= 31, "IVs from 0 to 31");
                if (iv == 31){
                    perfect++;
                }
            }
            check(perfect >= 3, "three IVs of 31");
        }

        //  The search finds seeds that the generator made, in a part of the
        //  upper half around them (the whole search takes about a minute).
        struct Case{
            uint64_t seed;
            uint8_t rolls;
            int guaranteed;
        };
        const Case CASES[] = {
            {0x0000123400005678ull, 1, 0},
            {0x00ABCDEF01234567ull, 7, 3},
            {0xFEDCBA9876543210ull, 32, 5},
            {0x00000000FFFFFFFFull, 26, 1},
        };
        for (const Case& item : CASES){
            const Stats made = generate(item.seed, item.rolls, item.guaranteed);
            const uint64_t upper = item.seed >> 32;
            const uint64_t first = upper >= 1000 ? upper - 1000 : 0;
            for (size_t threads : {(size_t)1, (size_t)4}){
                const std::vector<SeedMatch> found = find_seeds_in(made, 32, first, 40000, threads, {}, nullptr);
                bool there = false;
                for (const SeedMatch& match : found){
                    if (match.seed == item.seed && match.rolls == item.rolls && match.guaranteed_ivs == item.guaranteed){
                        there = true;
                    }
                    const Stats again = generate(match.seed, match.rolls, match.guaranteed_ivs);
                    check(again.ec == made.ec && again.pid == made.pid, "a match makes the EC and the PID");
                }
                check(there, "seed " + hex(item.seed, 16) + " found with " + std::to_string(threads) + " threads");
            }
            //  Too few rolls: not found.
            if (item.rolls > 1){
                const std::vector<SeedMatch> found = find_seeds_in(made, (uint8_t)(item.rolls - 1), first, 40000, 2, {}, nullptr);
                bool there = false;
                for (const SeedMatch& match : found){
                    if (match.seed == item.seed){
                        there = true;
                    }
                }
                check(!there, "seed " + hex(item.seed, 16) + " not found with fewer rolls");
            }
            //  An unknown IV is not checked; a wrong one is.
            Stats unknown = made;
            unknown.ivs[2] = -1;
            check(!find_seeds_in(unknown, 32, first, 40000, 2, {}, nullptr).empty(), "an unknown IV");
            Stats wrong = made;
            wrong.ivs[0] = (made.ivs[0] + 1) % 32;
            bool wrong_found = false;
            for (const SeedMatch& match : find_seeds_in(wrong, 32, first, 40000, 2, {}, nullptr)){
                if (match.seed == item.seed){
                    wrong_found = true;
                }
            }
            check(!wrong_found, "a wrong IV");
        }

        //  A shiny: the search does not know the upper half of its PID.
        {
            //  Seeds whose third roll or an earlier one is shiny.
            size_t tried = 0;
            for (uint64_t c = 1; tried < 3 && c < 100000; c++){
                const uint64_t seed = 0x5A5A000012345678ull + (c << 32);
                uint8_t rolls = 0;
                Stats made;
                for (uint8_t roll = 1; roll <= 3 && rolls == 0; roll++){
                    made = generate(seed, roll, 3);
                    if (is_shiny(made.pid, made.made_up_id)){
                        rolls = roll;
                    }
                }
                if (rolls == 0){
                    continue;
                }
                tried++;
                Stats seen = made;
                seen.shiny = true;
                seen.made_up_id = 0;
                seen.pid = (made.pid & 0xffff) | 0xBEEF0000;
                const std::vector<SeedMatch> found = find_seeds_in(seen, 32, (seed >> 32) - 1000, 40000, 2, {}, nullptr);
                check(
                    found.size() == 1 && found[0].seed == seed && found[0].rolls == rolls && found[0].guaranteed_ivs == 3,
                    "shiny seed " + hex(seed, 16) + " found, " + std::to_string(found.size()) + " matches"
                );
                Stats other = seen;
                other.pid ^= 1;
                check(find_seeds_in(other, 32, (seed >> 32) - 1000, 40000, 2, {}, nullptr).empty(), "another shiny");
                seen.shiny = false;
                check(find_seeds_in(seen, 32, (seed >> 32) - 1000, 40000, 2, {}, nullptr).empty(), "shiny, not said");
            }
            check(tried == 3, "shiny seeds to try");
        }

        //  The last find of a hunt, written and read back.
        {
            QTemporaryDir folder;
            const std::string path = folder.path().toStdString() + "/find.json";
            LastFind find;
            std::string error;
            check(!load_last_find(path, find, error) && !error.empty(), "no last find yet");
            find.name = "Burmy";
            find.stats.ec = 0x0123ABCD;
            find.stats.pid = 0xFEDCBA98;
            find.stats.shiny = true;
            for (int c = 0; c < 6; c++){
                find.stats.ivs[c] = c * 6;
            }
            check(save_last_find(path, find, error), "last find saved: " + error);
            LastFind back;
            check(load_last_find(path, back, error), "last find read: " + error);
            check(
                back.name == "Burmy" && back.stats.ec == 0x0123ABCD && back.stats.pid == 0xFEDCBA98 &&
                back.stats.shiny && std::equal(std::begin(back.stats.ivs), std::end(back.stats.ivs), std::begin(find.stats.ivs)),
                "last find is the same: " + stats_text(back.stats)
            );
            QFile file(QString::fromStdString(path));
            check(file.open(QIODevice::WriteOnly) && file.write("{\"ec\": 5}") > 0, "broken file written");
            file.close();
            check(!load_last_find(path, back, error), "a broken file is refused");
        }

        //  Stop ends it.
        {
            std::atomic<bool> stop(true);
            const Stats made = generate(0x0000000500000001ull, 1, 0);
            check(find_seeds_in(made, 1, 0, (uint64_t)1 << 24, 2, {}, &stop).empty(), "stop ends the search");
        }

        //  PA8: encrypted and back, with the checksum.
        {
            std::vector<uint8_t> plain(PA8_STORED_SIZE);
            for (size_t c = 8; c < PA8_STORED_SIZE; c++){
                plain[c] = (uint8_t)(c * 7 + 3);
            }
            const uint32_t ecs[] = {0x00000000, 0x12345678, 0xFFFFFFFF, 0x0003E000, 0x8765A000};
            for (uint32_t ec : ecs){
                std::vector<uint8_t> data(plain);
                data[0] = (uint8_t)ec; data[1] = (uint8_t)(ec >> 8); data[2] = (uint8_t)(ec >> 16); data[3] = (uint8_t)(ec >> 24);
                data[0x08] = 25; data[0x09] = 0;                  //  Pikachu
                data[0x1C] = 0x44; data[0x1D] = 0x33; data[0x1E] = 0x22; data[0x1F] = 0x11;
                const uint32_t iv32 = 1u | (2u << 5) | (3u << 10) | (6u << 15) | (4u << 20) | (5u << 25);
                data[0x94] = (uint8_t)(iv32 & 0xff); data[0x95] = (uint8_t)((iv32 >> 8) & 0xff); data[0x96] = (uint8_t)((iv32 >> 16) & 0xff); data[0x97] = (uint8_t)((iv32 >> 24) & 0xff);
                const uint16_t sum = checksum(data);
                data[6] = (uint8_t)sum; data[7] = (uint8_t)(sum >> 8);
                const std::vector<uint8_t> original(data);
                encrypt_pa8(data);
                check(data != original || ec == 0, "encrypted differs");
                std::string error;
                check(decrypt_pa8(data, error), "decrypts, EC " + hex(ec, 8) + ": " + error);
                check(data == original, "back as it was, EC " + hex(ec, 8));
                const BoxPokemon mon = read_pa8(data);
                check(!mon.empty && mon.species == 25 && mon.ec == ec && mon.pid == 0x11223344, "read the Pokemon");
                check(
                    mon.ivs[0] == 1 && mon.ivs[1] == 2 && mon.ivs[2] == 3 && mon.ivs[3] == 4 && mon.ivs[4] == 5 && mon.ivs[5] == 6,
                    "IVs in the game's order: " + ivs_text(mon.ivs)
                );
                std::vector<uint8_t> broken(original);
                encrypt_pa8(broken);
                broken[0x40] ^= 1;
                check(!decrypt_pa8(broken, error), "a broken one is refused");
            }
        }

        //  Shiny.
        {
            std::vector<uint8_t> data(PA8_STORED_SIZE);
            data[0x08] = 1;
            data[0x0C] = 0x34; data[0x0D] = 0x12; data[0x0E] = 0x78; data[0x0F] = 0x56;     //  TID 0x1234, SID 0x5678
            data[0x1C] = 0x34; data[0x1D] = 0x12; data[0x1E] = 0x78; data[0x1F] = 0x56;     //  the same: shiny
            check(read_pa8(data).shiny, "a shiny");
            data[0x1F] = 0x99;
            check(!read_pa8(data).shiny, "not a shiny");
        }

        //  sys-botbase replies and addresses.
        {
            std::vector<uint8_t> bytes;
            check(parse_hex_reply("0A1bFF00", bytes) && bytes == std::vector<uint8_t>{0x0A, 0x1B, 0xFF, 0x00}, "hex");
            check(!parse_hex_reply("0A1", bytes), "odd length");
            check(!parse_hex_reply("0G", bytes), "not hex");
            check(parse_hex_reply("", bytes) && bytes.empty(), "empty");
            std::string host;
            uint16_t port = 0;
            check(split_address("192.168.1.90", host, port) && host == "192.168.1.90" && port == 6000, "no port");
            check(split_address(" 10.0.0.5:6001 ", host, port) && host == "10.0.0.5" && port == 6001, "with a port");
            check(!split_address("", host, port), "empty address");
            check(!split_address("10.0.0.5:x", host, port), "bad port");
            check(box_pointer_for_version("1.1.1") == 0x42BA6B0, "1.1.1");
            check(box_pointer_for_version("1.0.0") == 0x4275470, "1.0.0");
            check(box_pointer_for_version("2.0.0") == 0, "unknown version");
        }

        //  The by-hand fields.
        {
            uint32_t value = 0;
            check(parse_hex32("0123abCD", value) && value == 0x0123ABCD, "hex32");
            check(parse_hex32("0x1", value) && value == 1, "0x");
            check(!parse_hex32("123456789", value), "too long");
            check(!parse_hex32("xyz", value), "not hex32");
            int ivs[6];
            check(parse_ivs("31 31 -1 31 15 6", ivs) && ivs[2] == -1 && ivs[5] == 6, "IVs");
            check(parse_ivs("31/31/31/31/31/31", ivs), "IVs with slashes");
            check(!parse_ivs("31 31 31", ivs), "too few IVs");
            check(!parse_ivs("31 31 31 31 31 32", ivs), "IV too high");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_LASeedFinder(UnitTestDatabase& database){
    database.add<Test_LASeedFinder>();
}



}
}
}
