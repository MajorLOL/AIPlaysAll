/*  Pokemon FRLG AI Plays: the best move, from the game's memory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file.
 *
 */

#include <stdint.h>
#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonFRLG_ClaudeBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

namespace BattleBrain = AIPlaysAll::ClaudePlays::BattleBrain;
namespace FrlgMemory = AIPlaysAll::FrlgMemory;

using BattleBrain::Battler;
using BattleBrain::Choice;
using BattleBrain::Generation;
using BattleBrain::Move;
using BattleBrain::Situation;
using BattleBrain::Status;
using BattleBrain::Type;

namespace{


const Generation RULES = Generation::RUBY_TO_EMERALD;

//  How far before the player's party: the flags that say what battle it is, and
//  the block with the ones that fight.
constexpr uint32_t FLAGS_BEFORE_PARTY = 0x1738;
constexpr uint32_t BLOCK_BEFORE_PARTY = 0x06B8;
constexpr size_t BLOCK_BYTES = 0x0354;

//  Inside that block.
constexpr size_t BATTLERS = 0x000;          //  1 byte: 2, or 4 in a double battle
constexpr size_t PARTY_SLOTS = 0x002;       //  2 bytes for each battler
constexpr size_t BATTLE_MONS = 0x018;
constexpr size_t BATTLE_MON_BYTES = 0x58;
constexpr size_t SIDES = 0x212;             //  2 bytes for each side
constexpr size_t MORE_STATUS = 0x230;       //  4 bytes for each battler
constexpr size_t LIMITS = 0x240;            //  Disable, Encore, Taunt
constexpr size_t LIMITS_BYTES = 0x1C;
constexpr size_t OUTCOME = 0x2BE;           //  1 byte: 0 as long as it goes on
constexpr size_t WEATHER = 0x350;           //  2 bytes

enum BattleFlag : uint32_t{
    DOUBLE_BATTLE = 1u << 0,
    LINK_BATTLE = 1u << 1,
    TRAINER_BATTLE = 1u << 3,
    SAFARI_ZONE = 1u << 7,
    CATCHING_LESSON = 1u << 9,
    GHOST_UNVEILED = 1u << 13,
    GHOST_BATTLE = 1u << 15,
    TEACHY_TV = 1u << 16,
};
constexpr uint32_t WRAPPED = 7u << 13;
constexpr uint32_t CANNOT_ESCAPE = 1u << 26;
constexpr uint32_t SEEDED = 1u << 2;
constexpr uint32_t ROOTED = 1u << 10;
constexpr uint16_t RAIN = 0x07;
constexpr uint16_t SUN = 0x60;

enum MoveNumber{
    RETURN = 216,
    FRUSTRATION = 218,
    HIDDEN_POWER = 237,
};

//  The game's numbers of the abilities, from 1.
const char* const ABILITIES[] = {
    "Stench", "Drizzle", "Speed Boost", "Battle Armor", "Sturdy", "Damp", "Limber",
    "Sand Veil", "Static", "Volt Absorb", "Water Absorb", "Oblivious", "Cloud Nine",
    "Compound Eyes", "Insomnia", "Color Change", "Immunity", "Flash Fire", "Shield Dust",
    "Own Tempo", "Suction Cups", "Intimidate", "Shadow Tag", "Rough Skin", "Wonder Guard",
    "Levitate", "Effect Spore", "Synchronize", "Clear Body", "Natural Cure", "Lightning Rod",
    "Serene Grace", "Swift Swim", "Chlorophyll", "Illuminate", "Trace", "Huge Power",
    "Poison Point", "Inner Focus", "Magma Armor", "Water Veil", "Magnet Pull", "Soundproof",
    "Rain Dish", "Sand Stream", "Pressure", "Thick Fat", "Early Bird", "Flame Body",
    "Run Away", "Keen Eye", "Hyper Cutter", "Pickup", "Truant", "Hustle", "Cute Charm",
    "Plus", "Minus", "Forecast", "Sticky Hold", "Shed Skin", "Guts", "Marvel Scale",
    "Liquid Ooze", "Overgrow", "Blaze", "Torrent", "Swarm", "Rock Head", "Drought",
    "Arena Trap", "Vital Spirit", "White Smoke", "Pure Power", "Shell Armor", "Cacophony",
    "Air Lock",
};

uint16_t u16_at(const uint8_t* data){
    return (uint16_t)(data[0] | (data[1] << 8));
}
uint32_t u32_at(const uint8_t* data){
    return (uint32_t)u16_at(data) | ((uint32_t)u16_at(data + 2) << 16);
}

//  The game's number of a type; the ninth is the "???" of Curse.
Type type_of(uint8_t number){
    return
        number < 9 ? (Type)number :
        number > 9 && number < 18 ? (Type)(number - 1) :
        Type::NONE;
}

Status status_of(uint32_t status){
    return
        (status & 0x07) != 0 ? Status::ASLEEP :
        (status & 0x88) != 0 ? Status::POISONED :
        (status & 0x10) != 0 ? Status::BURNED :
        (status & 0x20) != 0 ? Status::FROZEN :
        (status & 0x40) != 0 ? Status::PARALYZED :
        Status::NONE;
}

//  The nickname, as it is on the screen. In letters that the program does not
//  know: the name of the species.
std::string name_of(const std::string& nickname, const Battler& battler){
    return nickname.empty() || nickname.find('?') != std::string::npos ? battler.name : nickname;
}

//  A move of a Pokemon with these IVs (5 bits each: HP, attack, defense, speed,
//  special attack and defense) that likes its trainer this much (0 to 255).
Move move_of(uint16_t number, int pp, uint32_t ivs, int friendship){
    Move move = BattleBrain::move_by_number(RULES, number);
    move.pp = pp;
    switch (number){
    case RETURN:
        move.power = std::max(1, friendship * 10 / 25);
        break;
    case FRUSTRATION:
        move.power = std::max(1, (255 - friendship) * 10 / 25);
        break;
    case HIDDEN_POWER:{
        uint32_t type = 0;
        uint32_t power = 0;
        for (int iv = 0; iv < 6; iv++){
            type |= ((ivs >> (5 * iv)) & 1) << iv;
            power |= ((ivs >> (5 * iv + 1)) & 1) << iv;
        }
        //  Never Normal, and not the "???".
        const uint32_t kind = type * 15 / 63 + 1;
        move.type = type_of((uint8_t)(kind >= 9 ? kind + 1 : kind));
        move.power = (int)(power * 40 / 63 + 30);
        break;
    }
    default:;
    }
    return move;
}

//  Everything of the one that fights, except its side and its limits.
std::optional<Battler> read_battler(const uint8_t* data){
    const uint16_t national = FrlgMemory::national_dex(u16_at(data));
    const int level = data[0x2A];
    if (national == 0 || level < 1 || level > 100){
        return std::nullopt;
    }
    Battler battler = BattleBrain::make_battler(RULES, national, level);
    battler.name = name_of(FrlgMemory::decode_text(data + 0x30, 10), battler);
    battler.attack = u16_at(data + 0x02);
    battler.defense = u16_at(data + 0x04);
    battler.speed = u16_at(data + 0x06);
    battler.sp_attack = u16_at(data + 0x08);
    battler.sp_defense = u16_at(data + 0x0A);
    battler.hp = u16_at(data + 0x28);
    battler.max_hp = u16_at(data + 0x2C);
    battler.first = type_of(data[0x21]);
    battler.second = type_of(data[0x22]);
    if (battler.max_hp == 0 || battler.hp > battler.max_hp){
        return std::nullopt;
    }
    int* const stages[] = {
        &battler.attack_stage, &battler.defense_stage, &battler.speed_stage,
        &battler.sp_attack_stage, &battler.sp_defense_stage,
        &battler.accuracy_stage, &battler.evasion_stage,
    };
    for (size_t index = 0; index < std::size(stages); index++){
        const int stage = (int)data[0x19 + index] - 6;
        if (stage < -6 || stage > 6){
            return std::nullopt;
        }
        *stages[index] = stage;
    }
    const uint8_t ability = data[0x20];
    if (ability >= 1 && ability <= std::size(ABILITIES)){
        battler.ability = ABILITIES[ability - 1];
    }
    battler.status = status_of(u32_at(data + 0x4C));
    battler.confused = (u32_at(data + 0x50) & 7) != 0;
    for (size_t slot = 0; slot < 4; slot++){
        const uint16_t move = u16_at(data + 0x0C + 2 * slot);
        if (move >= 1 && move <= BattleBrain::moves_in(RULES)){
            battler.moves.push_back(move_of(move, data[0x24 + slot], u32_at(data + 0x14), data[0x2B]));
        }
    }
    return battler;
}

//  The moves that Disable, Encore and Taunt leave.
void apply_limits(Battler& battler, const uint8_t* limits){
    const uint16_t disabled = u16_at(limits + 0x04);
    const uint16_t encored = u16_at(limits + 0x06);
    const bool taunted = (limits[0x13] & 0x0F) != 0;
    for (Move& move : battler.moves){
        move.disabled =
            (disabled != 0 && move.number == disabled) ||
            (encored != 0 && move.number != encored) ||
            (taunted && move.power == 0);
    }
}

//  Rain and sun change the damage of water and fire.
void apply_weather(Battler& battler, uint16_t weather){
    for (Move& move : battler.moves){
        const Type better = (weather & RAIN) != 0 ? Type::WATER : Type::FIRE;
        const Type worse = (weather & RAIN) != 0 ? Type::FIRE : Type::WATER;
        if ((weather & (RAIN | SUN)) == 0 || move.power <= 1){
            continue;
        }
        if (move.type == better){
            move.power = move.power * 3 / 2;
        }else if (move.type == worse){
            move.power = move.power / 2;
        }
    }
}

//  The badges make the player's Pokemon a tenth better.
void apply_badges(Battler& battler, uint8_t badges){
    const auto raise = [&](int badge, int& stat){
        if ((badges >> badge) & 1){
            stat = stat * 110 / 100;
        }
    };
    raise(0, battler.attack);
    raise(2, battler.speed);
    raise(4, battler.defense);
    raise(6, battler.sp_attack);
    raise(6, battler.sp_defense);
}

//  One of the party that does not fight now. Nothing for one that cannot.
std::optional<Battler> read_bench(const uint8_t* data){
    const std::optional<FrlgMemory::PartyMon> mon = FrlgMemory::decode_party_mon(data);
    if (!mon || mon->is_egg() || mon->hp == 0 || mon->national == 0 || mon->level == 0){
        return std::nullopt;
    }
    Battler battler = BattleBrain::make_battler(RULES, mon->national, mon->level);
    battler.name = name_of(mon->nickname, battler);
    battler.hp = mon->hp;
    battler.max_hp = mon->max_hp;
    battler.attack = u16_at(data + 0x5A);
    battler.defense = u16_at(data + 0x5C);
    battler.speed = u16_at(data + 0x5E);
    battler.sp_attack = u16_at(data + 0x60);
    battler.sp_defense = u16_at(data + 0x62);
    battler.status = status_of(mon->status);
    for (const uint16_t move : mon->moves){
        if (move >= 1 && move <= BattleBrain::moves_in(RULES)){
            //  (Its PP are not known here, nor how much it likes its trainer.)
            Move known = BattleBrain::move_by_number(RULES, move);
            if (move == HIDDEN_POWER){
                known = move_of(move, -1, mon->ivs_egg_ability, 0);
            }
            battler.moves.push_back(std::move(known));
        }
    }
    return battler;
}

bool may_leave(const Battler& mine, const Battler& foe, uint32_t status, uint32_t more_status){
    const auto is = [&](Type type){
        return mine.first == type || mine.second == type;
    };
    return
        (status & (WRAPPED | CANNOT_ESCAPE)) == 0 && (more_status & ROOTED) == 0 &&
        foe.ability != "Shadow Tag" &&
        (foe.ability != "Arena Trap" || is(Type::FLYING) || mine.ability == "Levitate") &&
        (foe.ability != "Magnet Pull" || !is(Type::STEEL));
}


}  // namespace


std::optional<MemoryBattle> read_battle(
    const FrlgMemory::ReadMemory& read,
    const FrlgMemory::Snapshot& snapshot,
    const BattleLimits& limits
){
    if (!snapshot.party_address || snapshot.team.empty() || snapshot.opponents.empty()){
        return std::nullopt;
    }
    const uint32_t party = *snapshot.party_address;
    const std::vector<uint8_t> flag_bytes = read(party - FLAGS_BEFORE_PARTY, 4);
    if (flag_bytes.size() != 4){
        return std::nullopt;
    }
    const uint32_t flags = u32_at(flag_bytes.data());
    if (flags & (DOUBLE_BATTLE | LINK_BATTLE | SAFARI_ZONE | CATCHING_LESSON | TEACHY_TV)){
        return std::nullopt;
    }
    const std::vector<uint8_t> block = read(party - BLOCK_BEFORE_PARTY, BLOCK_BYTES);
    if (block.size() != BLOCK_BYTES || block[BATTLERS] != 2 || block[OUTCOME] != 0){
        return std::nullopt;
    }

    //  Both must be the ones of the two parties: otherwise it is an old battle,
    //  or another version of the game.
    const uint8_t* const mons[2] = {
        block.data() + BATTLE_MONS, block.data() + BATTLE_MONS + BATTLE_MON_BYTES,
    };
    const std::vector<FrlgMemory::PartyMon>* const parties[2] = {&snapshot.team, &snapshot.opponents};
    const size_t slots[2] = {
        u16_at(block.data() + PARTY_SLOTS), u16_at(block.data() + PARTY_SLOTS + 2),
    };
    std::optional<Battler> battlers[2];
    for (size_t side = 0; side < 2; side++){
        if (slots[side] >= parties[side]->size()){
            return std::nullopt;
        }
        const FrlgMemory::PartyMon& mon = (*parties[side])[slots[side]];
        if (u32_at(mons[side] + 0x48) != mon.pid || u32_at(mons[side] + 0x54) != mon.ot_id){
            return std::nullopt;
        }
        battlers[side] = read_battler(mons[side]);
        if (!battlers[side]){
            return std::nullopt;
        }
        Battler& battler = *battlers[side];
        const uint16_t screens = u16_at(block.data() + SIDES + 2 * side);
        battler.reflect = (screens & 1) != 0;
        battler.light_screen = (screens & 2) != 0;
        battler.seeded = (u32_at(block.data() + MORE_STATUS + 4 * side) & SEEDED) != 0;
        apply_limits(battler, block.data() + LIMITS + LIMITS_BYTES * side);
    }

    MemoryBattle battle;
    battle.wild = (flags & TRAINER_BATTLE) == 0;
    battle.ghost = (flags & GHOST_BATTLE) != 0 && (flags & GHOST_UNVEILED) == 0;
    Situation& situation = battle.situation;
    situation.generation = RULES;
    situation.mine = std::move(*battlers[0]);
    situation.foe = std::move(*battlers[1]);
    situation.may_switch = may_leave(
        situation.mine, situation.foe,
        u32_at(mons[0] + 0x50), u32_at(block.data() + MORE_STATUS)
    );
    const std::vector<uint8_t> team = read(party, FrlgMemory::PARTY_BYTES);
    for (size_t slot = 0; slot < snapshot.team.size() && (slot + 1) * FrlgMemory::PARTY_MON_BYTES <= team.size(); slot++){
        if (slot == slots[0] || (limits.may_not_fight && !limits.may_not_fight(snapshot.team[slot]).empty())){
            continue;
        }
        if (std::optional<Battler> member = read_bench(team.data() + slot * FrlgMemory::PARTY_MON_BYTES)){
            situation.bench.push_back(std::move(*member));
        }
    }

    const uint16_t weather = u16_at(block.data() + WEATHER);
    const uint8_t badges = snapshot.progress ? snapshot.progress->badges : (uint8_t)0;
    apply_weather(situation.mine, weather);
    apply_weather(situation.foe, weather);
    apply_badges(situation.mine, badges);
    for (Battler& member : situation.bench){
        apply_weather(member, weather);
        apply_badges(member, badges);
    }
    return battle;
}


std::string battle_advice(
    const FrlgMemory::ReadMemory& read,
    const FrlgMemory::Snapshot& snapshot,
    const BattleLimits& limits
){
    const std::optional<MemoryBattle> battle = read_battle(read, snapshot, limits);
    if (!battle || battle->situation.mine.hp == 0 || battle->situation.foe.hp == 0){
        return std::string();
    }
    if (battle->ghost){
        return "Nothing can hit this ghost without the SILPH SCOPE: RUN.";
    }
    const std::vector<Choice> choices = BattleBrain::choices(battle->situation);
    std::string text = "Worked out from the game's memory for this turn (the choice is yours):\n" +
        BattleBrain::in_words(battle->situation, choices);
    const Choice& best = choices.front();
    if (best.kind == Choice::Kind::MOVE && best.index >= 0 && best.index < 4){
        //  So that the AI need not look for it.
        static const char* const PLACES[] = {"top left", "top right", "bottom left", "bottom right"};
        text += "\nIn the menu behind FIGHT, " + battle->situation.mine.moves[(size_t)best.index].name +
            " is at the " + PLACES[best.index] + ".";
    }
    if (battle->wild && !limits.may_not_catch.empty()){
        text += "\nIt may not be caught: " + limits.may_not_catch + ".";
    }else if (battle->wild){
        Situation catching = battle->situation;
        catching.to_catch = true;
        const std::vector<Choice> gentle = BattleBrain::choices(catching);
        text += "\nTo catch it instead: " + (
            BattleBrain::time_for_a_ball(gentle)
                ? std::string("throw a ball now")
                : gentle.front().why + ". Then throw a ball"
        ) + ".";
    }
    return text;
}




//  ---- Tests: a battle is written the way the game keeps it, then read.
namespace{


void put_u16(uint8_t* data, uint32_t value){
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}
void put_u32(uint8_t* data, uint32_t value){
    put_u16(data, value);
    put_u16(data + 2, value >> 16);
}

struct TestMon{
    uint32_t pid;           //  A multiple of 24: then the parts are in their first order.
    uint16_t species;
    uint8_t level;
    uint16_t hp;
    uint16_t max_hp;
    std::vector<uint16_t> stats;    //  attack, defense, speed, special attack, special defense
    std::vector<uint16_t> moves;
    uint8_t type1;
    uint8_t type2;
    uint8_t ability = 0;
    uint32_t ivs = 0;
    uint32_t status = 0;
};
constexpr uint32_t TEST_TRAINER = 0x00020001;

//  "AAA", "BBB" and so on.
void put_name(uint8_t* data, const TestMon& mon){
    const uint8_t letter = (uint8_t)(0xBB + mon.pid / 24 % 26);
    data[0] = letter;
    data[1] = letter;
    data[2] = letter;
    data[3] = 0xFF;
}

//  The 100 bytes in the party.
std::vector<uint8_t> party_bytes(const TestMon& mon){
    std::vector<uint8_t> data(FrlgMemory::PARTY_MON_BYTES, 0);
    put_u32(data.data(), mon.pid);
    put_u32(data.data() + 0x04, TEST_TRAINER);
    put_name(data.data() + 0x08, mon);
    uint8_t plain[48] = {};
    put_u16(plain, mon.species);
    for (size_t slot = 0; slot < mon.moves.size(); slot++){
        put_u16(plain + 12 + 2 * slot, mon.moves[slot]);
    }
    put_u32(plain + 36 + 4, mon.ivs);
    uint32_t sum = 0;
    for (size_t at = 0; at < 48; at += 2){
        sum += u16_at(plain + at);
    }
    put_u16(data.data() + 0x1C, sum);
    for (size_t at = 0; at < 48; at += 4){
        put_u32(data.data() + 0x20 + at, u32_at(plain + at) ^ mon.pid ^ TEST_TRAINER);
    }
    put_u32(data.data() + 0x50, mon.status);
    data[0x54] = mon.level;
    put_u16(data.data() + 0x56, mon.hp);
    put_u16(data.data() + 0x58, mon.max_hp);
    for (size_t stat = 0; stat < 5; stat++){
        put_u16(data.data() + 0x5A + 2 * stat, mon.stats[stat]);
    }
    return data;
}

//  The 88 bytes of the one that fights.
std::vector<uint8_t> battle_bytes(const TestMon& mon){
    std::vector<uint8_t> data(BATTLE_MON_BYTES, 0);
    put_u16(data.data(), mon.species);
    for (size_t stat = 0; stat < 5; stat++){
        put_u16(data.data() + 0x02 + 2 * stat, mon.stats[stat]);
    }
    for (size_t slot = 0; slot < mon.moves.size(); slot++){
        put_u16(data.data() + 0x0C + 2 * slot, mon.moves[slot]);
        data[0x24 + slot] = 10;
    }
    put_u32(data.data() + 0x14, mon.ivs);
    for (size_t stage = 0; stage < 8; stage++){
        data[0x18 + stage] = 6;
    }
    data[0x20] = mon.ability;
    data[0x21] = mon.type1;
    data[0x22] = mon.type2;
    put_u16(data.data() + 0x28, mon.hp);
    data[0x2A] = mon.level;
    data[0x2B] = 100;
    put_u16(data.data() + 0x2C, mon.max_hp);
    put_name(data.data() + 0x30, mon);
    put_u32(data.data() + 0x48, mon.pid);
    put_u32(data.data() + 0x4C, mon.status);
    put_u32(data.data() + 0x54, TEST_TRAINER);
    return data;
}

//  A made-up memory of a game.
struct TestMemory{
    static constexpr uint32_t START = 0x02000000;
    static constexpr uint32_t PARTY = 0x02024284;
    static constexpr uint32_t BLOCK = 0x02023BCC;
    static constexpr uint32_t MINE = 0x02023BE4;
    static constexpr uint32_t FOE = MINE + 0x58;
    std::vector<uint8_t> ram = std::vector<uint8_t>(0x40000, 0);

    uint8_t* at(uint32_t address){
        return ram.data() + (address - START);
    }
    void place(uint32_t address, const std::vector<uint8_t>& bytes){
        std::copy(bytes.begin(), bytes.end(), at(address));
    }
    //  "flags": what battle it is.
    TestMemory(const std::vector<TestMon>& team, size_t fighter, const TestMon& foe, uint32_t flags){
        for (size_t slot = 0; slot < team.size(); slot++){
            place(PARTY + (uint32_t)(slot * FrlgMemory::PARTY_MON_BYTES), party_bytes(team[slot]));
        }
        place(PARTY - (uint32_t)FrlgMemory::PARTY_BYTES, party_bytes(foe));
        put_u32(at(0x02022B4C), flags);
        *at(BLOCK) = 2;
        put_u16(at(0x02023BCE), (uint32_t)fighter);
        place(MINE, battle_bytes(team[fighter]));
        place(FOE, battle_bytes(foe));
    }

    FrlgMemory::ReadMemory reader() const{
        return [this](uint32_t address, size_t bytes){
            std::vector<uint8_t> out(bytes, 0);
            for (size_t index = 0; index < bytes; index++){
                const uint64_t source = (uint64_t)address + index;
                if (source >= START && source < START + ram.size()){
                    out[index] = ram[(size_t)(source - START)];
                }
            }
            return out;
        };
    }
    std::optional<MemoryBattle> battle(uint8_t badges = 0) const{
        FrlgMemory::Snapshot snapshot = FrlgMemory::read_snapshot(reader());
        if (badges != 0){
            snapshot.progress.emplace();
            snapshot.progress->badges = badges;
        }
        return read_battle(reader(), snapshot);
    }
    std::string advice() const{
        return battle_advice(reader(), FrlgMemory::read_snapshot(reader()));
    }
};


class Test_ClaudeBattle : public UnitTest{
public:
    Test_ClaudeBattle()
        : UnitTest("PokemonFRLG::ClaudeBattle - the best move from the game's memory")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        const uint32_t trainer = 0x0C;      //  (With the flag that is always there.)
        const uint32_t wild = 0x04;
        //  Pikachu: Tail Whip, Thunder Shock, Quick Attack, Thunder Wave.
        const TestMon pikachu{24, 25, 25, 55, 58, {36, 25, 55, 35, 32}, {39, 84, 98, 86}, 13, 13, 9};
        const TestMon egg{48, 1, 5, 19, 20, {10, 10, 10, 10, 10}, {33}, 12, 3, 65, 1u << 30};
        const TestMon fainted{72, 16, 9, 0, 28, {13, 12, 15, 11, 11}, {33}, 0, 2, 51};
        //  Geodude, asleep: Tackle, Rock Throw.
        const TestMon geodude{96, 74, 22, 50, 50, {44, 53, 17, 22, 22}, {33, 88}, 5, 4, 69, 0, 3};
        //  Gyarados: Bite, Dragon Rage.
        const TestMon gyarados{120, 130, 25, 90, 90, {75, 52, 53, 42, 62}, {44, 82}, 11, 2, 22};
        const std::vector<TestMon> team{egg, fainted, pikachu, geodude};

        {
            TestMemory memory(team, 2, gyarados, trainer);
            put_u32(memory.at(TestMemory::MINE + 0x50), 2);         //  confused
            *memory.at(TestMemory::FOE + 0x19) = 8;                 //  attack raised twice
            *memory.at(TestMemory::MINE + 0x1E) = 5;                //  accuracy lowered once
            put_u16(memory.at(0x02023DDE + 2), 1);                  //  Reflect
            put_u32(memory.at(0x02023DFC), 1u << 2);                //  Leech Seed on mine
            const std::optional<MemoryBattle> battle = memory.battle();
            check(battle.has_value(), "the battle is found");
            if (battle){
                const Battler& mine = battle->situation.mine;
                const Battler& foe = battle->situation.foe;
                check(!battle->wild && !battle->ghost, "a trainer's");
                check(mine.name == "BBB" && mine.species == 25 && mine.level == 25, "mine: who");
                check(mine.hp == 55 && mine.max_hp == 58 && mine.attack == 36 && mine.defense == 25 &&
                    mine.speed == 55 && mine.sp_attack == 35 && mine.sp_defense == 32, "mine: the stats");
                check(mine.first == Type::ELECTRIC && mine.second == Type::ELECTRIC, "mine: the type");
                check(mine.ability == "Static" && mine.confused && mine.seeded && !mine.reflect, "mine: the rest");
                check(mine.accuracy_stage == -1 && mine.evasion_stage == 0 && mine.attack_stage == 0, "mine: the stages");
                check(mine.moves.size() == 4 && mine.moves[1].name == "Thundershock" && mine.moves[1].pp == 10, "mine: the moves");
                check(foe.name == "FFF" && foe.species == 130 && foe.first == Type::WATER && foe.second == Type::FLYING, "the foe: who");
                check(foe.attack_stage == 2 && foe.defense_stage == 0 && foe.reflect && !foe.light_screen, "the foe: its side");
                check(foe.ability == "Intimidate" && foe.moves.size() == 2 && !foe.seeded, "the foe: its moves");
                check(battle->situation.may_switch, "nothing holds it");
                //  Not the egg, not the one that fainted, not itself.
                check(battle->situation.bench.size() == 1, "one on the bench");
                if (battle->situation.bench.size() == 1){
                    const Battler& bench = battle->situation.bench[0];
                    check(bench.name == "EEE" && bench.species == 74 && bench.status == Status::ASLEEP &&
                        bench.attack == 44 && bench.defense == 53 && bench.speed == 17 &&
                        bench.first == Type::ROCK && bench.second == Type::GROUND &&
                        bench.moves.size() == 2 && bench.moves[1].name == "Rock Throw", "the bench");
                }
            }
        }
        {
            const TestMemory memory(team, 2, gyarados, trainer);
            const std::string words = memory.advice();
            check(words.find("Best: Thundershock: 34 to 40 of its 90 HP") != std::string::npos, "Thunder Shock on Gyarados: " + words);
            check(words.find("Thundershock is at the top right.") != std::string::npos, "where it is: " + words);
            check(words.find("EEE (level 22, 50 of 50 HP, asleep)") != std::string::npos, "the one on the bench: " + words);
            check(words.find("To catch it") == std::string::npos, "a trainer's cannot be caught: " + words);
        }
        {
            //  Disable, Encore and Taunt.
            TestMemory memory(team, 2, gyarados, trainer);
            put_u16(memory.at(0x02023E0C + 4), 84);
            std::string words = memory.advice();
            check(words.find("Best: Thundershock") == std::string::npos, "a disabled move is not the best: " + words);
            put_u16(memory.at(0x02023E0C + 4), 0);
            put_u16(memory.at(0x02023E0C + 6), 98);
            words = memory.advice();
            check(words.find("Quick Attack: ") != std::string::npos && words.find("Thundershock: ") == std::string::npos,
                "after Encore only that move: " + words);
            put_u16(memory.at(0x02023E0C + 6), 0);
            *memory.at(0x02023E0C + 0x13) = 2;
            const std::optional<MemoryBattle> battle = memory.battle();
            check(battle && battle->situation.mine.moves[0].disabled && battle->situation.mine.moves[3].disabled &&
                !battle->situation.mine.moves[1].disabled, "Taunt leaves the attacks");
        }
        {
            //  A wild one: how to catch it.
            const TestMemory memory(team, 2, gyarados, wild);
            const std::string words = memory.advice();
            check(words.find("\nTo catch it instead: Thundershock: 34 to 40 of its 90 HP, doubly super effective, leaves about 53. Then throw a ball.") != std::string::npos, "a wild one: " + words);
        }
        {
            //  Held: no switch.
            TestMemory memory(team, 2, gyarados, trainer);
            put_u32(memory.at(TestMemory::MINE + 0x50), 3u << 13);
            std::optional<MemoryBattle> battle = memory.battle();
            check(battle && !battle->situation.may_switch, "wrapped");
            put_u32(memory.at(TestMemory::MINE + 0x50), 0);
            *memory.at(TestMemory::FOE + 0x20) = 71;                //  Arena Trap
            battle = memory.battle();
            check(battle && battle->situation.foe.ability == "Arena Trap" && !battle->situation.may_switch, "Arena Trap");
            *memory.at(TestMemory::MINE + 0x22) = 2;                //  It flies.
            battle = memory.battle();
            check(battle && battle->situation.may_switch, "Arena Trap does not hold what flies");
        }
        {
            //  The badges (Boulder: attack; Thunder: speed; Volcano: both special
            //  stats) and the weather.
            TestMemory memory(team, 2, gyarados, trainer);
            const std::optional<MemoryBattle> plain = memory.battle();
            const std::optional<MemoryBattle> badges = memory.battle(0x45);
            check(badges && badges->situation.mine.attack == 39 && badges->situation.mine.defense == 25 &&
                badges->situation.mine.speed == 60 && badges->situation.mine.sp_attack == 38 &&
                badges->situation.mine.sp_defense == 35 && badges->situation.foe.attack == 75 &&
                badges->situation.bench.size() == 1 && badges->situation.bench[0].attack == 48, "the badges");
            put_u16(memory.at(0x02023F1C), 1);
            const TestMon squirtle{144, 7, 20, 45, 45, {25, 30, 24, 26, 30}, {55, 52}, 11, 11, 67};
            TestMemory rain({squirtle}, 0, gyarados, trainer);
            put_u16(rain.at(0x02023F1C), 1);
            std::optional<MemoryBattle> battle = rain.battle();
            check(battle && battle->situation.mine.moves[0].power == 60 && battle->situation.mine.moves[1].power == 20,
                "rain: Water Gun 60, Ember 20");
            put_u16(rain.at(0x02023F1C), 1u << 5);
            battle = rain.battle();
            check(battle && battle->situation.mine.moves[0].power == 20 && battle->situation.mine.moves[1].power == 60,
                "sun: Water Gun 20, Ember 60");
            check(plain && plain->situation.mine.attack == 36, "no badges");
        }
        {
            //  Moves that differ for each Pokemon. IVs of 31: Dark 70; of 30:
            //  Fighting 70. Return at a friendship of 100: 40; Frustration: 62.
            Move move = move_of(HIDDEN_POWER, 5, 0x3FFFFFFF, 0);
            check(move.type == Type::DARK && move.power == 70 && move.pp == 5, "Hidden Power of 31s");
            move = move_of(HIDDEN_POWER, 5, 0x3DEF7BDE, 0);
            check(move.type == Type::FIGHTING && move.power == 70, "Hidden Power of 30s");
            check(move_of(RETURN, 5, 0, 100).power == 40 && move_of(FRUSTRATION, 5, 0, 100).power == 62, "Return and Frustration");
            check(type_of(8) == Type::STEEL && type_of(9) == Type::NONE && type_of(10) == Type::FIRE &&
                type_of(17) == Type::DARK && type_of(18) == Type::NONE, "the numbers of the types");
            check(std::size(ABILITIES) == 77 && ABILITIES[25] == std::string("Levitate"), "the abilities");
        }
        {
            //  Not a battle that this can help with.
            for (const uint32_t flags : {trainer | 1u, trainer | 2u, wild | (1u << 7), wild | (1u << 9), wild | (1u << 16)}){
                check(TestMemory(team, 2, gyarados, flags).advice().empty(), "flags " + std::to_string(flags));
            }
            TestMemory memory(team, 2, gyarados, trainer);
            *memory.at(0x02023E8A) = 1;
            check(memory.advice().empty(), "the battle is over");
            *memory.at(0x02023E8A) = 0;
            check(!memory.advice().empty(), "and goes on");
            put_u32(memory.at(TestMemory::FOE + 0x48), 999);
            check(memory.advice().empty(), "another Pokemon than in the party");
            memory = TestMemory(team, 2, gyarados, trainer);
            put_u16(memory.at(TestMemory::MINE + 0x28), 0);
            check(memory.advice().empty(), "it fainted");
            memory = TestMemory(team, 2, gyarados, trainer);
            put_u16(memory.at(0x02023BCE), 5);
            check(memory.advice().empty(), "a place that the party does not have");
            memory = TestMemory(team, 2, gyarados, trainer);
            *memory.at(TestMemory::FOE + 0x1A) = 40;
            check(memory.advice().empty(), "a stage that cannot be");
            check(battle_advice(memory.reader(), FrlgMemory::Snapshot()).empty(), "no party");
            const FrlgMemory::Snapshot snapshot = FrlgMemory::read_snapshot(memory.reader());
            check(battle_advice([](uint32_t, size_t){ return std::vector<uint8_t>(); }, snapshot).empty(), "nothing is read");
        }
        {
            //  The rules of a challenge: who may not come in and what may not be
            //  caught is left out.
            const TestMemory memory(team, 2, gyarados, wild);
            BattleLimits limits;
            limits.may_not_fight = [](const FrlgMemory::PartyMon& mon){
                return std::string(mon.species == 74 ? "it is gone" : "");
            };
            limits.may_not_catch = "not the first one here";
            const FrlgMemory::Snapshot snapshot = FrlgMemory::read_snapshot(memory.reader());
            const std::optional<MemoryBattle> battle = read_battle(memory.reader(), snapshot, limits);
            check(battle && battle->situation.bench.empty(), "nobody on the bench may come in");
            const std::string words = battle_advice(memory.reader(), snapshot, limits);
            check(words.find("EEE") == std::string::npos && words.find("To catch it") == std::string::npos &&
                words.find("\nIt may not be caught: not the first one here.") != std::string::npos, "with limits: " + words);
        }
        {
            const TestMon gastly{168, 92, 15, 30, 30, {15, 14, 29, 35, 16}, {122}, 7, 3, 26};
            const std::string words = TestMemory(team, 2, gastly, wild | (1u << 15)).advice();
            check(words == "Nothing can hit this ghost without the SILPH SCOPE: RUN.", "a ghost: " + words);
            check(TestMemory(team, 2, gastly, wild | (1u << 15) | (1u << 13)).advice().find("Best: ") != std::string::npos,
                "a ghost that the SILPH SCOPE shows");
        }

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


}  // namespace

void add_tests_ClaudeBattle(UnitTestDatabase& database){
    database.add<Test_ClaudeBattle>();
}

}
}
}
