/*  Pokemon FRLG AI Trials
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <bit>
#include <map>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonFRLG_AiTrials.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace Memory = AIPlaysAll::FrlgMemory;


namespace{

//  SaveBlock1 (pret/pokefirered include/global.h).
const uint32_t SB1_POSITION = 0x000;    //  x and y, then the map's group and number.
const uint32_t SB1_VARS = 0x1000;
const uint32_t SB1_GAME_STATS = 0x1200;
const uint32_t SB1_BYTES = SB1_GAME_STATS + 4 * 64;

const uint32_t LAB_SCENE_VAR = 0x4055 - 0x4000;
const uint32_t FLAG_SYS_SAFARI_MODE = 0x800;
const uint32_t FLAG_SYS_POKEDEX_GET = 0x829;
const uint32_t STAT_CAPTURES = 11;
const uint32_t STAT_USED_POKECENTER = 15;
//  The game counts no further.
const uint32_t STAT_MOST = 0xFFFFFF;

//  SaveBlock2: hours (2 bytes), minutes, seconds and frames.
const uint32_t SB2_PLAY_TIME = 0x00E;

//  Maps (map_groups.h).
const GameMoment::Map PALLET_TOWN{3, 0};
const GameMoment::Map VIRIDIAN_CITY{3, 1};
const GameMoment::Map PEWTER_CITY{3, 2};

uint32_t number_at(const std::vector<uint8_t>& bytes, size_t at, size_t size){
    uint32_t value = 0;
    for (size_t c = 0; c < size && at + c < bytes.size(); c++){
        value |= (uint32_t)bytes[at + c] << (8 * c);
    }
    return value;
}

struct SaveBlocks{
    uint32_t first = 0;
    uint32_t second = 0;
    bool operator==(const SaveBlocks& other) const = default;
};
std::optional<SaveBlocks> save_blocks(const Memory::ReadMemory& read, uint32_t pointers){
    const std::vector<uint8_t> bytes = read(pointers, 8);
    SaveBlocks blocks{number_at(bytes, 0, 4), number_at(bytes, 4, 4)};
    //  In the console's 256 KB of working memory.
    const auto inside = [](uint32_t address, uint32_t size){
        return address >= 0x02000000 && address + size <= 0x02040000;
    };
    if (bytes.size() != 8 || !inside(blocks.first, SB1_BYTES) || !inside(blocks.second, Memory::SB2_ENCRYPTION_KEY + 4)){
        return std::nullopt;
    }
    return blocks;
}

std::optional<GameMoment> read_moment(const Memory::ReadMemory& read, uint32_t pointers){
    const std::optional<SaveBlocks> blocks = save_blocks(read, pointers);
    if (!blocks){
        return std::nullopt;
    }
    //  TRUE in FireRed and LeafGreen once a game has begun.
    const std::vector<uint8_t> flag = read(blocks->second + Memory::SB2_GAME_FLAG, 2);
    if (number_at(flag, 0, 2) != 1){
        return std::nullopt;
    }
    const uint32_t key = number_at(read(blocks->second + Memory::SB2_ENCRYPTION_KEY, 4), 0, 4);
    const auto first = [&](uint32_t at, size_t bytes){
        return number_at(read(blocks->first + at, bytes), 0, bytes);
    };
    GameMoment moment;
    const std::vector<uint8_t> position = read(blocks->first + SB1_POSITION, 6);
    if (position.size() != 6){
        return std::nullopt;
    }
    moment.x = (int16_t)number_at(position, 0, 2);
    moment.y = (int16_t)number_at(position, 2, 2);
    moment.map = GameMoment::Map{position[4], position[5]};
    moment.badges = (uint8_t)std::popcount(first(Memory::SB1_FLAGS + Memory::BADGE_FLAG_BYTE, 1));
    const auto flag_set = [&](uint32_t which) -> bool{
        return (first(Memory::SB1_FLAGS + which / 8, 1) >> (which % 8)) & 1;
    };
    moment.has_dex = flag_set(FLAG_SYS_POKEDEX_GET);
    moment.safari = flag_set(FLAG_SYS_SAFARI_MODE);
    moment.lab_scene = (uint16_t)first(SB1_VARS + 2 * LAB_SCENE_VAR, 2);
    moment.caught = first(SB1_GAME_STATS + 4 * STAT_CAPTURES, 4) ^ key;
    moment.healed = first(SB1_GAME_STATS + 4 * STAT_USED_POKECENTER, 4) ^ key;
    if (moment.caught > STAT_MOST || moment.healed > STAT_MOST){
        //  Half moved.
        return std::nullopt;
    }
    const std::vector<uint8_t> time = read(blocks->second + SB2_PLAY_TIME, 5);
    if (time.size() != 5){
        return std::nullopt;
    }
    moment.played = (((uint64_t)number_at(time, 0, 2) * 60 + time[2]) * 60 + time[3]) * 60 + time[4];

    //  The team itself, not the copy that the game makes of it when it saves.
    const Memory::Snapshot snapshot = Memory::read_snapshot(read);
    moment.party = snapshot.team.size();
    moment.lead_level = snapshot.team.empty() ? 0 : snapshot.team.front().level;

    //  The game puts its save blocks somewhere else at every door: what was
    //  read meanwhile can be from two places.
    if (save_blocks(read, pointers) != blocks){
        return std::nullopt;
    }
    return moment;
}

}   //  namespace


std::string GameMoment::words() const{
    return
        "map " + std::to_string(map.group) + "." + std::to_string(map.number) +
        " (" + std::to_string(x) + ", " + std::to_string(y) + "), " +
        std::to_string(party) + " Pokemon" + (party > 0 ? ", the first level " + std::to_string(lead_level) : std::string()) +
        ", " + std::to_string(badges) + " badges, " + (has_dex ? "with" : "without") + " the Pokedex, " +
        std::to_string(caught) + " caught, healed " + std::to_string(healed) + " times, lab scene " + std::to_string(lab_scene) +
        (safari ? ", in the Safari Zone" : "");
}
bool game_goes_on(const GameMoment& before, const GameMoment& after){
    return after.played > before.played || after.played >= GameMoment::MOST_PLAYED;
}

std::optional<GameMoment> read_game_moment(const Memory::ReadMemory& read){
    for (uint32_t pointers : {
        Memory::SAVE_BLOCK_POINTERS_ENGLISH, Memory::SAVE_BLOCK_POINTERS_EUROPEAN, Memory::SAVE_BLOCK_POINTERS_JAPANESE
    }){
        const std::optional<GameMoment> moment = read_moment(read, pointers);
        if (moment){
            return moment;
        }
    }
    return std::nullopt;
}



const char* const NEW_GAME_TRIALS_VERSION = "1";

const std::vector<AiTrial>& new_game_trials(){
    using Check = std::function<TrialCheck(const GameMoment&, const GameMoment&)>;
    const auto when = [](std::function<bool(const GameMoment& now)> solved) -> Check{
        return [solved = std::move(solved)](const GameMoment&, const GameMoment& now){
            return solved(now) ? TrialCheck::SOLVED : TrialCheck::NOT_YET;
        };
    };
    static const std::vector<AiTrial> TRIALS{
        AiTrial{
            "leave-house",
            "Leave the house",
            "The game has just begun: the player stands in the bedroom on the upper floor of the house in Pallet Town. "
            "Go down the stairs and leave the house through the front door. Done when the player stands outside, in "
            "Pallet Town.",
            40,
            when([](const GameMoment& now){ return now.map == PALLET_TOWN; }),
        },
        AiTrial{
            "first-pokemon",
            "Get the first Pokémon",
            "The player stands outside in Pallet Town and has no Pokemon yet. Walk to the tall grass at the north side of "
            "the town: Professor Oak comes and takes the player to his lab. Choose one of the three Pokemon on the "
            "table there. Done when the player has a Pokemon, and the rival has taken his.",
            60,
            when([](const GameMoment& now){ return now.party > 0 && now.lab_scene >= 3; }),
        },
        AiTrial{
            "beat-rival",
            "Beat the rival",
            "The player is in Professor Oak's lab in Pallet Town and has just got the first Pokemon. Walk down to the exit of "
            "the lab: the rival challenges the player. Win that battle.",
            40,
            //  The story goes on after a lost battle as well. The experience of
            //  this battle is just enough for level 6.
            [](const GameMoment&, const GameMoment& now){
                return now.lab_scene < 4 ? TrialCheck::NOT_YET :
                    now.lead_level >= 6 ? TrialCheck::SOLVED : TrialCheck::LOST;
            },
        },
        AiTrial{
            "reach-viridian",
            "Reach Viridian City",
            "The player is in Professor Oak's lab in Pallet Town, after the battle with the rival. Leave the lab and walk north "
            "over Route 1 to Viridian City. Done when the player is in Viridian City.",
            60,
            when([](const GameMoment& now){ return now.map == VIRIDIAN_CITY; }),
        },
        AiTrial{
            "heal-viridian",
            "Heal in the Pokémon Center",
            "The player is at the south side of Viridian City. Find the Pokemon Center (the building with the red roof), go in, "
            "and have the nurse at the counter heal the Pokemon. Done when she has healed them.",
            50,
            heal_trial().check,
        },
        AiTrial{
            "oaks-parcel",
            "Deliver Oak's Parcel",
            "The player is in the Pokemon Center of Viridian City. Go to the Poke Mart of the city (the blue roof): the man at the "
            "counter gives the player a parcel for Professor Oak. Walk back over Route 1 to Pallet Town and give it "
            "to Professor Oak in his lab. Done when he has given the player the Pokedex and the talk there is over.",
            140,
            //  (The Pokedex comes first, then five Poke Balls, and then the
            //  scene is over.)
            when([](const GameMoment& now){ return now.has_dex && now.lab_scene >= 6; }),
        },
        AiTrial{
            "catch-pokemon",
            "Catch a Pokémon",
            "The player is in Professor Oak's lab in Pallet Town and has just got the Pokedex and five Poke Balls. Go to the tall "
            "grass of Route 1, north of the town, and catch a wild Pokemon: any will do. (A wild Pokemon that is "
            "weakened is easier to catch, one that faints is gone.) Done when it is caught.",
            80,
            catch_trial().check,
        },
        AiTrial{
            "reach-pewter",
            "Reach Pewter City",
            "The player is on Route 1 or in Pallet Town. Walk north: through Viridian City, over Route 2, through "
            "Viridian Forest, to Pewter City. Heal at a Pokemon Center when the team gets weak. Done when the player "
            "is in Pewter City.",
            200,
            when([](const GameMoment& now){ return now.map == PEWTER_CITY; }),
        },
    };
    return TRIALS;
}

AiTrial heal_trial(){
    return AiTrial{
        "heal",
        "Heal at a Pokémon Center",
        "Go to the nearest Pokemon Center and have the nurse at the counter heal the Pokemon. Done when she has healed "
        "them.",
        100,
        [](const GameMoment& start, const GameMoment& now){
            return now.healed > start.healed ? TrialCheck::SOLVED : TrialCheck::NOT_YET;
        },
    };
}
AiTrial catch_trial(){
    return AiTrial{
        "catch",
        "Catch a Pokémon",
        "Find a wild Pokemon near here and catch it: any will do. Done when it is caught.",
        100,
        [](const GameMoment& start, const GameMoment& now){
            //  (A gift makes the team larger as well.)
            const bool caught = now.caught > start.caught || (now.safari && now.party > start.party);
            return caught ? TrialCheck::SOLVED : TrialCheck::NOT_YET;
        },
    };
}
AiTrial badge_trial(){
    return AiTrial{
        "badge",
        "Win a badge",
        "Go to the Gym that comes next and beat its Leader. Done when the player has the badge.",
        300,
        [](const GameMoment& start, const GameMoment& now){
            return now.badges > start.badges ? TrialCheck::SOLVED : TrialCheck::NOT_YET;
        },
    };
}
AiTrial own_trial(const std::string& goal){
    return AiTrial{"own", "Your own goal", goal, 100, nullptr};
}


Language frlg_language_of(const std::string& game_code){
    if (game_code.size() != 4 || (game_code.compare(0, 3, "BPR") != 0 && game_code.compare(0, 3, "BPG") != 0)){
        return Language::None;
    }
    switch (game_code[3]){
    case 'E':   return Language::English;
    case 'S':   return Language::Spanish;
    case 'F':   return Language::French;
    case 'D':   return Language::German;
    case 'I':   return Language::Italian;
    case 'J':   return Language::Japanese;
    }
    return Language::None;
}



namespace{

//  A made-up game in memory: its save blocks where the English one has them.
class TestMemory{
public:
    static constexpr uint32_t FIRST = 0x02025000;
    static constexpr uint32_t SECOND = 0x02024588;
    static constexpr uint32_t KEY = 0xA5C31234;

    explicit TestMemory(uint32_t pointers = Memory::SAVE_BLOCK_POINTERS_ENGLISH){
        put(pointers, FIRST, 4);
        put(pointers + 4, SECOND, 4);
        put(SECOND + Memory::SB2_GAME_FLAG, 1, 1);
        put(SECOND + Memory::SB2_ENCRYPTION_KEY, KEY, 4);
        stat(STAT_CAPTURES, 0);
        stat(STAT_USED_POKECENTER, 0);
    }
    void put(uint32_t address, uint32_t value, size_t bytes){
        for (size_t c = 0; c < bytes; c++){
            m_bytes[address + (uint32_t)c] = (uint8_t)(value >> (8 * c));
        }
    }
    void stat(uint32_t index, uint32_t value){
        put(FIRST + SB1_GAME_STATS + 4 * index, value ^ KEY, 4);
    }
    void at(GameMoment::Map map, int x, int y){
        put(FIRST, (uint16_t)x, 2);
        put(FIRST + 2, (uint16_t)y, 2);
        put(FIRST + 4, map.group, 1);
        put(FIRST + 5, map.number, 1);
    }
    std::vector<uint8_t> read(uint32_t address, size_t bytes) const{
        std::vector<uint8_t> out(bytes, 0);
        for (size_t c = 0; c < bytes; c++){
            const auto found = m_bytes.find(address + (uint32_t)c);
            out[c] = found == m_bytes.end() ? 0 : found->second;
        }
        return out;
    }
    std::optional<GameMoment> moment() const{
        return read_game_moment([this](uint32_t address, size_t bytes){ return read(address, bytes); });
    }

private:
    std::map<uint32_t, uint8_t> m_bytes;
};

class Test_AiTrials : public UnitTest{
public:
    Test_AiTrials()
        : UnitTest("PokemonFRLG::AiTrials - what the game's memory says about the tasks of the AI comparison")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        for (uint32_t pointers : {
            Memory::SAVE_BLOCK_POINTERS_ENGLISH, Memory::SAVE_BLOCK_POINTERS_EUROPEAN, Memory::SAVE_BLOCK_POINTERS_JAPANESE
        }){
            TestMemory memory(pointers);
            memory.at({3, 19}, 12, -2);
            memory.put(TestMemory::FIRST + Memory::SB1_FLAGS + Memory::BADGE_FLAG_BYTE, 0x05, 1);
            memory.put(TestMemory::FIRST + Memory::SB1_FLAGS + 0x105, 0x02, 1);
            memory.put(TestMemory::FIRST + 0x10AA, 6, 2);
            memory.stat(11, 7);
            memory.stat(15, 3);
            memory.put(TestMemory::SECOND + 0x0E, 2, 2);
            memory.put(TestMemory::SECOND + 0x10, 3, 1);
            memory.put(TestMemory::SECOND + 0x11, 4, 1);
            memory.put(TestMemory::SECOND + 0x12, 5, 1);
            const std::optional<GameMoment> moment = memory.moment();
            check(moment.has_value(), "a game is found");
            check(
                moment && moment->map == GameMoment::Map{3, 19} && moment->x == 12 && moment->y == -2 &&
                moment->badges == 2 && moment->has_dex && moment->lab_scene == 6 && moment->caught == 7 && moment->healed == 3 &&
                moment->party == 0 && !moment->safari && moment->played == ((2 * 60 + 3) * 60 + 4) * 60 + 5,
                "what it says: " + (moment ? moment->words() : std::string("-"))
            );
            memory.put(TestMemory::FIRST + Memory::SB1_FLAGS + 0x100, 0x01, 1);
            const std::optional<GameMoment> later = memory.moment();
            check(later && later->safari, "in the Safari Zone");
            check(moment && later && !game_goes_on(*moment, *later), "the title screen: the time stands still");
            memory.put(TestMemory::SECOND + 0x12, 6, 1);
            const std::optional<GameMoment> last = memory.moment();
            check(moment && last && game_goes_on(*moment, *last), "the time runs");
            memory.put(TestMemory::SECOND + 0x0E, 999, 2);
            const std::optional<GameMoment> full = memory.moment();
            check(full && game_goes_on(*full, *full), "a full clock");
            memory.stat(11, 0x01000000);
            check(!memory.moment(), "more than the game can count");
        }
        {
            //  The title screen: no game has begun.
            TestMemory memory;
            memory.put(TestMemory::SECOND + Memory::SB2_GAME_FLAG, 0, 2);
            check(!memory.moment(), "no game yet");
            check(!read_game_moment([](uint32_t, size_t bytes){ return std::vector<uint8_t>(bytes, 0); }), "nothing at all");
            //  The game moves its data while it is read.
            TestMemory moving;
            size_t reads = 0;
            check(!read_game_moment([&](uint32_t address, size_t bytes){
                if (address == Memory::SAVE_BLOCK_POINTERS_ENGLISH && ++reads % 2 == 0){
                    moving.put(address, TestMemory::FIRST + 4 * (uint32_t)reads, 4);
                }
                return moving.read(address, bytes);
            }), "a door");
        }

        //  Each task: not done where it begins, done where the next one begins.
        const auto trial = [&](const char* id) -> const AiTrial&{
            for (const AiTrial& each : new_game_trials()){
                if (each.id == id){
                    return each;
                }
            }
            check(false, std::string("no task ") + id);
            return new_game_trials().front();
        };
        const auto expect = [&](const char* id, const GameMoment& start, const GameMoment& now, TrialCheck wanted, const char* what){
            check(trial(id).check(start, now) == wanted, std::string(id) + ": " + what);
        };
        GameMoment start;
        start.map = {4, 1};
        GameMoment now = start;
        expect("leave-house", start, now, TrialCheck::NOT_YET, "in the bedroom");
        now.map = {4, 0};
        expect("leave-house", start, now, TrialCheck::NOT_YET, "downstairs");
        now.map = PALLET_TOWN;
        expect("leave-house", start, now, TrialCheck::SOLVED, "outside");
        start = now;
        now.map = {4, 3};
        now.lab_scene = 2;
        now.party = 1;
        now.lead_level = 5;
        expect("first-pokemon", start, now, TrialCheck::NOT_YET, "the rival has none yet");
        now.lab_scene = 3;
        expect("first-pokemon", start, now, TrialCheck::SOLVED, "both have one");
        start = now;
        expect("beat-rival", start, now, TrialCheck::NOT_YET, "before the battle");
        now.lab_scene = 4;
        expect("beat-rival", start, now, TrialCheck::LOST, "lost: still level 5");
        now.lead_level = 6;
        expect("beat-rival", start, now, TrialCheck::SOLVED, "won: level 6");
        start = now;
        now.map = {3, 19};
        expect("reach-viridian", start, now, TrialCheck::NOT_YET, "Route 1");
        now.map = VIRIDIAN_CITY;
        expect("reach-viridian", start, now, TrialCheck::SOLVED, "in the city");
        start = now;
        now.map = {5, 4};
        expect("heal-viridian", start, now, TrialCheck::NOT_YET, "in the Pokemon Center");
        now.healed++;
        expect("heal-viridian", start, now, TrialCheck::SOLVED, "healed");
        start = now;
        expect("oaks-parcel", start, now, TrialCheck::NOT_YET, "no Pokedex");
        now.has_dex = true;
        expect("oaks-parcel", start, now, TrialCheck::NOT_YET, "still talking");
        now.lab_scene = 6;
        expect("oaks-parcel", start, now, TrialCheck::SOLVED, "the Pokedex");
        start = now;
        expect("catch-pokemon", start, now, TrialCheck::NOT_YET, "nothing caught");
        now.party++;
        expect("catch-pokemon", start, now, TrialCheck::NOT_YET, "a gift");
        now.safari = true;
        expect("catch-pokemon", start, now, TrialCheck::SOLVED, "caught in the Safari Zone");
        now = start;
        now.caught++;
        expect("catch-pokemon", start, now, TrialCheck::SOLVED, "caught");
        expect("reach-pewter", now, now, TrialCheck::NOT_YET, "not there");
        now.map = PEWTER_CITY;
        expect("reach-pewter", now, now, TrialCheck::SOLVED, "there");
        start = now;
        check(badge_trial().check(start, now) == TrialCheck::NOT_YET, "no new badge");
        now.badges++;
        check(badge_trial().check(start, now) == TrialCheck::SOLVED, "a new badge");
        check(!own_trial("Dance.").check && own_trial("Dance.").goal == "Dance.", "a goal of the user's own");

        for (size_t index = 0; index < new_game_trials().size(); index++){
            const AiTrial& each = new_game_trials()[index];
            check(
                !each.name.empty() && !each.goal.empty() && each.check && each.max_actions >= 20,
                "the task " + each.id + " is complete"
            );
            for (size_t other = 0; other < index; other++){
                check(new_game_trials()[other].id != each.id, "two tasks " + each.id);
            }
        }

        check(
            frlg_language_of("BPRE") == Language::English && frlg_language_of("BPGS") == Language::Spanish &&
            frlg_language_of("BPRJ") == Language::Japanese && frlg_language_of("BPEE") == Language::None &&
            frlg_language_of("????") == Language::None && frlg_language_of("") == Language::None,
            "the language of a cartridge"
        );
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}   //  namespace

void add_tests_AiTrials(UnitTestDatabase& database){
    database.add<Test_AiTrials>();
}



}
}
}
