/*  AIPlaysAll Legends: Arceus: the memory of a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "AIPlaysAll_SysBot.h"
#include "AIPlaysAll_LAMemory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{

namespace{

//  The version all of these are for.
const char* const GAME_VERSION = "1.1.1";

//  [[[[main+42BA6B0]+2B0]+58]+18]+20
const std::vector<uint64_t> OUTBREAKS = {0x42BA6B0, 0x2B0, 0x58, 0x18, 0x20};
//  [[main+42A6EE0]+330]
const std::vector<uint64_t> SPOTS = {0x42A6EE0, 0x330, 0};
//  [[[[[[main+42F18E8]+88]+90]+1F0]+18]+80]+90
const std::vector<uint64_t> PLAYER = {0x42F18E8, 0x88, 0x90, 0x1F0, 0x18, 0x80, 0x90};
//  [[[main+42A7000]+D0]+58]+88
const std::vector<uint64_t> PARTY_COUNT = {0x42A7000, 0xD0, 0x58, 0x88};
//  [[[[main+42A6F00]+B0]+E0]+D0]
const std::vector<uint64_t> BATTLE = {0x42A6F00, 0xB0, 0xE0, 0xD0};

constexpr uint64_t SPOTS_SIZE = 0x18;       //  uint32: how much memory they take
constexpr uint64_t FIRST_SPOT = 0x70;
constexpr uint64_t SPOT_STRIDE = 0x440;
constexpr size_t SPOT_READ = 0x28;          //  place (3 floats) and, at 0x20, the seed of the first slot
constexpr size_t MAX_SPOTS = 4000;


uint64_t get_u64(const std::vector<uint8_t>& data, size_t at){
    uint64_t value = 0;
    for (size_t c = 0; c < 8; c++){
        value |= (uint64_t)data[at + c] << (8 * c);
    }
    return value;
}
float get_f32(const std::vector<uint8_t>& data, size_t at){
    float value;
    uint32_t bits = 0;
    for (size_t c = 0; c < 4; c++){
        bits |= (uint32_t)data[at + c] << (8 * c);
    }
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
bool is_place(float x, float z){
    return std::isfinite(x) && std::isfinite(z) && 1 <= x && x <= 1024 && 1 <= z && z <= 1024;
}

[[noreturn]] void throw_unreadable(const std::string& what){
    throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, what);
}


class SwitchMemory : public GameMemory{
public:
    SwitchMemory(Logger& logger, CancellableScope& scope)
        : m_bot(logger, scope)
    {}
    virtual uint64_t follow(const std::vector<uint64_t>& chain) override{
        return m_bot.follow(chain);
    }
    virtual std::vector<uint8_t> read(uint64_t address, size_t bytes) override{
        //  In parts: a long answer is one line.
        constexpr size_t PART = 0x1000;
        std::vector<uint8_t> data;
        while (data.size() < bytes){
            const std::vector<uint8_t> part = m_bot.peek_absolute(
                address + data.size(), std::min(PART, bytes - data.size())
            );
            data.insert(data.end(), part.begin(), part.end());
        }
        return data;
    }

    SysBot::Connection m_bot;
};

}


std::unique_ptr<GameMemory> connect_to_game(
    Logger& logger, CancellableScope& scope,
    const std::string& typed, const std::string& field
){
    std::string host;
    uint16_t port = 6000;
    SysBot::resolve_address(logger, typed, field, host, port);
    std::unique_ptr<SwitchMemory> memory = std::make_unique<SwitchMemory>(logger, scope);
    SysBot::Connection& bot = memory->m_bot;
    logger.log("Connecting to sys-botbase at " + host + ":" + std::to_string(port) + "...");
    bot.connect(host, port);
    logger.log("sys-botbase " + bot.ask("getVersion") + ".");

    const std::string title = bot.title_id();
    if (title.empty()){
        throw UserSetupError(logger, "No game is running on the Switch: start Legends: Arceus first.");
    }
    if (title != TITLE_ID){
        throw UserSetupError(
            logger, "The game on the Switch is " + title + ", not Legends: Arceus (" + TITLE_ID + ")."
        );
    }
    const std::string version = bot.game_version();
    if (version != GAME_VERSION){
        throw UserSetupError(
            logger,
            "This only knows version " + std::string(GAME_VERSION) + " of Legends: Arceus, and the one on the Switch is " +
            version + ". Update the game, or type the seed in by hand."
        );
    }
    logger.log("Legends: Arceus " + version + ".");
    return memory;
}



//  ---------------------------------------------------------------------
//  The outbreaks
//  ---------------------------------------------------------------------

OutbreakBlocks read_outbreak_blocks(GameMemory& memory){
    const std::vector<uint8_t> data = memory.read(
        memory.follow(OUTBREAKS), OUTBREAK_BLOCK_SIZE + MASSIVE_OUTBREAK_BLOCK_SIZE
    );
    OutbreakBlocks blocks;
    const auto middle = data.begin() + (ptrdiff_t)OUTBREAK_BLOCK_SIZE;
    blocks.outbreaks.assign(data.begin(), middle);
    blocks.massive_outbreaks.assign(middle, data.end());
    std::string error;
    if (
        !read_outbreaks(blocks.outbreaks, blocks.spawners, error) ||
        !read_massive_outbreaks(blocks.massive_outbreaks, blocks.spawners, error)
    ){
        throw_unreadable(
            "The memory of the Switch does not have the outbreaks where they should be: " + error +
            ". Is the game past its title screen, with the player in Jubilife Village?"
        );
    }
    return blocks;
}



//  ---------------------------------------------------------------------
//  The spots
//  ---------------------------------------------------------------------

std::vector<MemorySpot> read_nearest_spots(
    GameMemory& memory, size_t limit,
    const std::function<void(double)>& progress
){
    const std::vector<uint8_t> player = memory.read(memory.follow(PLAYER), 12);
    const float player_x = get_f32(player, 0);
    const float player_z = get_f32(player, 8);
    if (!is_place(player_x, player_z)){
        throw_unreadable("The place of the player was not found in memory. Is the player out in a region (not in Jubilife Village)?");
    }

    const uint64_t base = memory.follow(SPOTS);
    const std::vector<uint8_t> size = memory.read(base + SPOTS_SIZE, 8);
    const uint64_t bytes = (uint32_t)get_u64(size, 0);
    const size_t count = (size_t)std::min<uint64_t>(bytes / SPOT_STRIDE, MAX_SPOTS);

    std::vector<MemorySpot> spots;
    for (size_t group = 0; group < count; group++){
        const std::vector<uint8_t> data = memory.read(base + FIRST_SPOT + group * SPOT_STRIDE, SPOT_READ);
        if (progress && (group + 1) % 100 == 0){
            progress((double)(group + 1) / (double)count);
        }
        MemorySpot spot;
        spot.group = group;
        spot.x = get_f32(data, 0);
        spot.y = get_f32(data, 4);
        spot.z = get_f32(data, 8);
        const uint64_t slot_seed = get_u64(data, 0x20);
        if (slot_seed == 0 || !is_place(spot.x, spot.z)){
            continue;           //  nothing is there now
        }
        spot.distance = std::hypot((double)spot.x - (double)player_x, (double)spot.z - (double)player_z);
        //  The first number of the generator is the sum of its two words.
        spot.group_seed = slot_seed - XOROSHIRO_S1;
        spots.emplace_back(spot);
    }
    if (spots.empty()){
        throw_unreadable("No spot with a wild Pokemon was found in memory. Is the player out in a region?");
    }
    std::stable_sort(spots.begin(), spots.end(), [](const MemorySpot& a, const MemorySpot& b){
        return a.distance < b.distance;
    });
    if (spots.size() > limit){
        spots.resize(limit);
    }
    return spots;
}



//  ---------------------------------------------------------------------
//  The battle
//  ---------------------------------------------------------------------

std::vector<BoxPokemon> read_battle(GameMemory& memory){
    const uint8_t party = memory.read(memory.follow(PARTY_COUNT), 1)[0];
    std::vector<uint64_t> count_at = BATTLE;
    count_at.push_back(0x1A0);
    const uint8_t everyone = memory.read(memory.follow(count_at), 1)[0];
    if (party < 1 || party > 6 || everyone <= party || everyone - party > 30){
        throw_unreadable("No battle was found in memory.");
    }
    std::vector<BoxPokemon> wild;
    std::string error;
    for (uint8_t c = party; c < everyone; c++){
        std::vector<uint64_t> chain = BATTLE;
        chain.insert(chain.end(), {0xB0 + 8 * (uint64_t)c, 0x70, 0x60, 0x98, 0x10});
        std::vector<uint8_t> data = memory.read(memory.follow(chain), PA8_STORED_SIZE);
        if (!decrypt_pa8(data, error)){
            continue;
        }
        const BoxPokemon pokemon = read_pa8(data);
        if (!pokemon.empty){
            wild.emplace_back(pokemon);
        }
    }
    if (wild.empty()){
        throw_unreadable("The wild Pokemon of the battle could not be read: " + (error.empty() ? "it is empty" : error) + ".");
    }
    return wild;
}


std::string find_seed_of_battle(
    Logger& logger, CancellableScope& scope,
    const std::string& typed_address, const std::string& field,
    uint16_t species, const std::string& name
){
    std::string message;
    try{
        const std::unique_ptr<GameMemory> memory = connect_to_game(logger, scope, typed_address, field);
        LastFind find;
        find.name = name;
        bool there = false;
        for (const BoxPokemon& pokemon : read_battle(*memory)){
            if (pokemon.species != species){
                continue;
            }
            //  With more than one of them in the battle: the special one.
            if (!there || pokemon.shiny || pokemon.alpha){
                find.stats = stats_of(pokemon);
                there = true;
            }
        }
        if (!there){
            throw_unreadable("There is no " + name + " in the battle in memory.");
        }
        logger.log(name + ": " + stats_text(find.stats) + ".", COLOR_BLUE);
        std::string error;
        if (save_last_find(last_find_file(), find, error)){
            logger.log("Kept for the Seed Finder (\"The last find of a hunt\").");
        }else{
            logger.log(error, COLOR_RED);
        }

        logger.log("Looking for its seed. This takes about a minute...");
        std::atomic<bool> stop(false);
        const size_t cores = std::thread::hardware_concurrency();
        const std::vector<SeedMatch> matches = find_seeds(
            find.stats, 32, cores > 2 ? cores - 1 : 1,
            [&](double){
                if (scope.cancelled()){
                    stop.store(true);
                }
            },
            &stop
        );
        scope.throw_if_cancelled();
        if (matches.empty()){
            message = "No seed fits this " + name + ".";
        }
        for (const SeedMatch& match : matches){
            message += std::string(message.empty() ? "" : "; ") + "seed 0x" + SysBot::hex(match.seed, 16) + ", " +
                std::to_string(match.rolls) + (match.rolls == 1 ? " roll" : " rolls");
        }
    }catch (OperationFailedException& e){
        message = "The seed was not found: " + e.message();
    }catch (UserSetupError& e){
        message = "The seed was not found: " + e.message();
    }
    logger.log(message, COLOR_BLUE);
    return message;
}



}
}
}
