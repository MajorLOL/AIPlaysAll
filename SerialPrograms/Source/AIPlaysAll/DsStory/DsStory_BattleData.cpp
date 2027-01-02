/*  AIPlaysAll Auto Story of the DS games: the facts of battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <vector>
#include "DsStory_BattleData.h"
#include "DsStory_BattleData_Tables.h"
#include "DsStory_BattleData_Diamond.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  Of which game
//

namespace{

thread_local BattleGame current_game = BattleGame::PLATINUM;

bool is_diamond(){
    return current_game == BattleGame::DIAMOND_PEARL;
}

}

BattleGame battle_game(const std::string& name){
    return name == "diamond" || name == "pearl" ? BattleGame::DIAMOND_PEARL : BattleGame::PLATINUM;
}

BattleRules::BattleRules(BattleGame game)
    : m_before(current_game)
{
    current_game = game;
}
BattleRules::~BattleRules(){
    current_game = m_before;
}



//
//  Types
//

const char* type_name(uint8_t type){
    static const char* const NAMES[TYPES] = {
        "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel",
        "???", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark",
    };
    return type < TYPES ? NAMES[type] : "???";
}

int type_chart(uint8_t attack, uint8_t defense){
    //  A row for each attacking type, a letter for each defending one, in the
    //  order of the game: 2 double, . normal, h half, 0 nothing.
    static const char* const CHART[TYPES] = {
        //NoFiFlPoGrRoBuGhSt?FiWaGrElPsIcDrDa
        ".....h.0h.........",      //  Normal
        "2.hh.2h02.....h2.2",      //  Fighting
        ".2...h2.h...2h....",      //  Flying
        "...hhh.h0...2.....",      //  Poison
        "..02.2h.2.2.h2....",      //  Ground
        ".h2.h.2.h.2....2..",      //  Rock
        ".hhh...hh.h.2.2..2",      //  Bug
        "0......2h.....2..h",      //  Ghost
        ".....2..h.hh.h.2..",      //  Steel
        "..................",      //  ???
        ".....h2.2.hh2..2h.",      //  Fire
        "....22....2hh...h.",      //  Water
        "..hh22h.h.h2h...h.",      //  Grass
        "..2.0......2hh..h.",      //  Electric
        ".2.2....h.....h..0",      //  Psychic
        "..2.2...h.hh2..h2.",      //  Ice
        "........h.......2.",      //  Dragon
        ".h.....2h.....2..h",      //  Dark
    };
    if (attack >= TYPES || defense >= TYPES){
        return 10;
    }
    switch (CHART[attack][defense]){
    case '2':
        return 20;
    case 'h':
        return 5;
    case '0':
        return 0;
    default:
        return 10;
    }
}



//
//  Moves
//

const MoveFacts& move_facts(uint16_t move){
    if (is_diamond()){
        for (const Tables::Diamond::ChangedMove& changed : Tables::Diamond::MOVES){
            if (changed.move == move){
                return changed.facts;
            }
        }
    }
    return Tables::MOVES[move < std::size(Tables::MOVES) ? move : 0];
}
const char* move_name(uint16_t move){
    return move_facts(move).name;
}

namespace{

template <size_t Count>
bool is_one_of(uint16_t number, const uint16_t (&list)[Count]){
    return std::find(std::begin(list), std::end(list), number) != std::end(list);
}

}

bool is_hidden_machine_move(uint16_t move){
    static constexpr uint16_t LIST[] = {
        Move::CUT, Move::FLY, Move::SURF, Move::STRENGTH, Move::ROCK_SMASH,
        Move::WATERFALL, Move::ROCK_CLIMB, Move::DEFOG, Move::WHIRLPOOL,
    };
    return is_one_of(move, LIST);
}
bool takes_two_turns(const MoveFacts& facts){
    static constexpr uint16_t LIST[] = {
        (uint16_t)MoveEffect::BIDE, (uint16_t)MoveEffect::RAZOR_WIND, (uint16_t)MoveEffect::SKY_ATTACK,
        (uint16_t)MoveEffect::SKULL_BASH, (uint16_t)MoveEffect::SOLAR_BEAM, (uint16_t)MoveEffect::FLY,
        (uint16_t)MoveEffect::DIVE, (uint16_t)MoveEffect::DIG, (uint16_t)MoveEffect::BOUNCE, (uint16_t)MoveEffect::SHADOW_FORCE,
    };
    return is_one_of(facts.effect, LIST);
}
bool is_punch(uint16_t move){
    static constexpr uint16_t LIST[] = {4, 5, 7, 8, 9, 146, 183, 223, 264, 309, 325, 327, 359, 409, 418};
    return is_one_of(move, LIST);
}
bool is_sound(uint16_t move){
    static constexpr uint16_t LIST[] = {45, 46, 47, 48, 103, 173, 253, 304, 319, 320, 405, 448};
    return is_one_of(move, LIST);
}
bool needs_air(uint16_t move){
    static constexpr uint16_t LIST[] = {Move::FLY, 26, 136, 150, 340, 393};
    return is_one_of(move, LIST);
}



//
//  Pokemon
//

const SpeciesFacts& species_facts(uint16_t species){
    return Tables::SPECIES[species < std::size(Tables::SPECIES) ? species : 0];
}
const char* species_name(uint16_t species){
    return species_facts(species).name;
}

namespace{

const FormFacts* form_facts(uint16_t species, uint8_t form){
    if (form == 0){
        return nullptr;
    }
    for (const FormFacts& facts : Tables::FORMS){
        if (facts.species == species && facts.form == form){
            return &facts;
        }
    }
    return nullptr;
}

}

SixStats base_stats(uint16_t species, uint8_t form){
    const FormFacts* facts = form_facts(species, form);
    return facts != nullptr ? facts->base : species_facts(species).base;
}
std::array<uint8_t, 2> base_types(uint16_t species, uint8_t form){
    const FormFacts* facts = form_facts(species, form);
    return facts != nullptr ? facts->types : species_facts(species).types;
}
uint16_t evolves_from(uint16_t species){
    if (species == 0){
        return 0;
    }
    for (size_t c = 0; c < std::size(Tables::SPECIES); c++){
        if (Tables::SPECIES[c].evolves_into == species){
            return (uint16_t)c;
        }
    }
    return 0;
}
bool same_line(uint16_t species, uint16_t other){
    if (species == 0 || other == 0){
        return false;
    }
    auto first_of = [](uint16_t one){
        //  Three stages at most.
        for (int c = 0; c < 3; c++){
            const uint16_t before = evolves_from(one);
            if (before == 0){
                break;
            }
            one = before;
        }
        return one;
    };
    return first_of(species) == first_of(other);
}

namespace{

template <size_t Count>
std::vector<LevelMove> level_moves_at(const uint16_t (&table)[Count], size_t first){
    std::vector<LevelMove> ret;
    for (size_t c = first; c < Count && table[c] != 0; c++){
        ret.emplace_back(LevelMove{(uint8_t)(table[c] / 512), (uint16_t)(table[c] % 512)});
    }
    return ret;
}

}

std::vector<LevelMove> level_moves(uint16_t species){
    if (is_diamond()){
        for (const Tables::Diamond::ChangedLevelMoves& changed : Tables::Diamond::SPECIES){
            if (changed.species == species){
                return level_moves_at(Tables::Diamond::LEVEL_MOVES, changed.first_move);
            }
        }
    }
    return level_moves_at(Tables::LEVEL_MOVES, species_facts(species).first_move);
}

uint32_t experience_for(GrowthRate rate, int level){
    const int n = std::clamp(level, 1, 100);
    if (n == 1){
        return 0;
    }
    const int cube = n * n * n;
    switch (rate){
    case GrowthRate::MEDIUM_FAST:
        return (uint32_t)cube;
    case GrowthRate::ERRATIC:
        if (n <= 50){
            return (uint32_t)(cube * (100 - n) / 50);
        }
        if (n <= 68){
            return (uint32_t)(cube * (150 - n) / 100);
        }
        if (n < 98){
            return (uint32_t)(cube * ((1911 - 10 * n) / 3) / 500);
        }
        return (uint32_t)(cube * (160 - n) / 100);
    case GrowthRate::FLUCTUATING:
        if (n <= 15){
            return (uint32_t)(cube * ((n + 1) / 3 + 24) / 50);
        }
        if (n <= 35){
            return (uint32_t)(cube * (n + 14) / 50);
        }
        return (uint32_t)(cube * (n / 2 + 32) / 50);
    case GrowthRate::MEDIUM_SLOW:
        return (uint32_t)(6 * cube / 5 - 15 * n * n + 100 * n - 140);
    case GrowthRate::FAST:
        return (uint32_t)(4 * cube / 5);
    case GrowthRate::SLOW:
        return (uint32_t)(5 * cube / 4);
    }
    return (uint32_t)cube;
}
int level_of(GrowthRate rate, uint32_t experience){
    int level = 1;
    while (level < 100 && experience_for(rate, level + 1) <= experience){
        level++;
    }
    return level;
}

std::array<uint16_t, 6> stats_of(const SixStats& base, int level, const std::array<uint8_t, 6>& ivs, uint8_t nature, const std::array<uint8_t, 6>& evs){
    std::array<uint16_t, 6> ret{};
    //  The natures are a table of five by five: what they raise and what they
    //  lower, in the order Attack, Defense, Speed, Sp. Attack, Sp. Defense.
    const size_t up = nature / 5u % 5u + 1;
    const size_t down = nature % 5u + 1;
    for (size_t c = 0; c < 6; c++){
        int stat = (2 * base[c] + ivs[c] + evs[c] / 4) * level / 100;
        if (c == 0){
            //  Shedinja has 1 at every level.
            stat = base[0] == 1 ? 1 : stat + level + 10;
        }else{
            stat += 5;
            if (up != down){
                stat = c == up ? stat * 110 / 100 : c == down ? stat * 90 / 100 : stat;
            }
        }
        ret[c] = (uint16_t)stat;
    }
    return ret;
}



//
//  Abilities and items
//

const char* ability_name(uint8_t ability){
    return ability < std::size(Tables::ABILITIES) ? Tables::ABILITIES[ability] : "-";
}

const ItemFacts& item_facts(uint16_t item){
    if (is_diamond() && is_one_of(item, Tables::Diamond::MISSING_ITEMS)){
        item = 0;
    }
    return Tables::ITEMS[item < std::size(Tables::ITEMS) ? item : 0];
}
const char* item_name(uint16_t item){
    return item_facts(item).name;
}
int healed_hp(const ItemFacts& facts, int max_hp){
    switch (facts.hp){
    case -1:
        return max_hp;
    case -2:
        return std::max(1, max_hp / 2);
    case -3:
        return std::max(1, max_hp / 4);
    default:
        return facts.hp;
    }
}
uint16_t machine_move(uint16_t item){
    if (item < Tables::FIRST_MACHINE || item >= Tables::FIRST_MACHINE + std::size(Tables::MACHINES)){
        return 0;
    }
    return Tables::MACHINES[item - Tables::FIRST_MACHINE];
}
uint16_t machine_of(uint16_t move){
    for (size_t c = 0; move != 0 && c < std::size(Tables::MACHINES); c++){
        if (Tables::MACHINES[c] == move){
            return (uint16_t)(Tables::FIRST_MACHINE + c);
        }
    }
    return 0;
}
uint8_t strengthened_type(uint8_t hold){
    static constexpr struct{
        uint8_t hold;
        uint8_t type;
    } LIST[] = {
        {57, TYPE_BUG}, {68, TYPE_STEEL}, {72, TYPE_GROUND}, {73, TYPE_ROCK}, {74, TYPE_GRASS}, {75, TYPE_DARK},
        {76, TYPE_FIGHTING}, {77, TYPE_ELECTRIC}, {78, TYPE_WATER}, {79, TYPE_FLYING}, {80, TYPE_POISON},
        {81, TYPE_ICE}, {82, TYPE_GHOST}, {83, TYPE_PSYCHIC}, {84, TYPE_FIRE}, {85, TYPE_DRAGON}, {86, TYPE_NORMAL},
        //  The plates.
        {126, TYPE_FIRE}, {127, TYPE_WATER}, {128, TYPE_ELECTRIC}, {129, TYPE_GRASS}, {130, TYPE_ICE}, {131, TYPE_FIGHTING},
        {132, TYPE_POISON}, {133, TYPE_GROUND}, {134, TYPE_FLYING}, {135, TYPE_PSYCHIC}, {136, TYPE_BUG}, {137, TYPE_ROCK},
        {138, TYPE_GHOST}, {139, TYPE_DRAGON}, {140, TYPE_DARK}, {141, TYPE_STEEL},
    };
    for (const auto& entry : LIST){
        if (entry.hold == hold){
            return entry.type;
        }
    }
    return TYPES;
}


}
}
}
