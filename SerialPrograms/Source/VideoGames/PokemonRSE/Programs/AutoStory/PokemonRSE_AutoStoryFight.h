/*  Pokemon RSE Autostory Fight
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the lead of the RSE story does in a battle: which move it uses
 *  and which moves it learns. Plain C++ without the program around it: the
 *  AutoStory (PokemonRSE_AutoStory*.cpp) plays by it, and the generator's
 *  battle simulation (SerialPrograms/Tools/FRLGStoryGen, "rse-sim") plays the
 *  whole story's battles with the same functions, to find the levels the story
 *  trains to.
 *
 *  The starters, their moves and what they can learn are the same in Ruby,
 *  Sapphire and Emerald; "ruby_sapphire" in pick_move() is what differs.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_AutoStoryFight_H
#define PokemonAutomation_PokemonRSE_AutoStoryFight_H

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{
namespace StoryFight{

namespace Dex = PokemonFRLG::AutoStoryDex;


//  A Pokemon in the battle, as far as the program can know it.
struct Fighter{
    const Dex::SpeciesInfo* species = nullptr;      //  nullptr: not known
    int level = 0;
    double hp = 1;                                  //  its HP bar, 0 to 1
    //  How many times the lead used BULK UP in this battle. -1: not counted,
    //  then pick_move() never picks it.
    int attack_up = -1;
};

//  By the name the game shows ("GEODUDE", "DOUBLE KICK"), nullptr / -1 if
//  there is no such one.
inline const Dex::SpeciesInfo* find_species(const std::string& name){
    for (const Dex::SpeciesInfo& info : Dex::species()){
        if (name == info.name){
            return &info;
        }
    }
    return nullptr;
}
inline int find_move(const std::string& name){
    const std::vector<Dex::MoveInfo>& all = Dex::moves();
    for (size_t i = 0; i < all.size(); i++){
        if (name == all[i].name){
            return (int)i;
        }
    }
    return -1;
}


//  ----------------------------------------------------------------- damage
//  Stats at a level (IVs 15, no EVs).
inline int stat_at(int base, int level){
    return (2 * base + 15) * level / 100 + 5;
}
inline int hp_at(int base, int level){
    return (2 * base + 15) * level / 100 + level + 10;
}
inline bool is_physical(Dex::Type type){
    return type < Dex::Type::MYSTERY;
}
inline double effect_on(Dex::Type attack, const Dex::SpeciesInfo& foe){
    double effect = Dex::type_multiplier_x10(attack, foe.type1) / 10.0;
    if (foe.type2 != foe.type1){
        effect *= Dex::type_multiplier_x10(attack, foe.type2) / 10.0;
    }
    return effect;
}

//  What one hit of the move takes off the foe's full HP (0 to 1 and more),
//  on average and if it hits. 0: no damage.
inline double hit_share(const Dex::MoveInfo& move, const Fighter& me, const Fighter& foe){
    if (me.species == nullptr || foe.species == nullptr || me.level <= 0 || foe.level <= 0){
        return 0;
    }
    const double effect = effect_on(move.type, *foe.species);
    const int hp = hp_at(foe.species->hp, foe.level);
    if (effect == 0 || hp <= 0){
        return 0;
    }
    double times = 1;
    switch (move.move_class){
    case Dex::MoveClass::STATUS:
    case Dex::MoveClass::AVOID:
        return 0;
    case Dex::MoveClass::FIXED_20:
        return 20.0 / hp;
    case Dex::MoveClass::FIXED_40:
        return 40.0 / hp;
    case Dex::MoveClass::LEVEL_DAMAGE:
        return (double)me.level / hp;
    case Dex::MoveClass::WEAK:
    case Dex::MoveClass::HALF:      //  every other turn
        times = 0.5;
        break;
    case Dex::MoveClass::TIMES_2:
        times = 2;
        break;
    case Dex::MoveClass::TIMES_3:   //  two to five hits
        times = 3;
        break;
    default:
        break;
    }
    const bool physical = is_physical(move.type);
    const double attack = stat_at(physical ? me.species->attack : me.species->sp_attack, me.level);
    const double defense = stat_at(physical ? foe.species->defense : foe.species->sp_defense, foe.level);
    //  Rounded down where the game does: it counts for weak hits.
    double damage = std::floor(std::floor((2 * me.level / 5 + 2) * move.power * attack / defense) / 50) + 2;
    if (move.type == me.species->type1 || move.type == me.species->type2){
        damage = std::floor(damage * 1.5);
    }
    damage = std::floor(damage * effect);
    //  The game's random factor: 85% to 100%.
    return std::max(1.0, damage * 0.925) * times / hp;
}

//  The two of the Emerald story's trainers' Pokemon that use COUNTER. In Ruby
//  and Sapphire nobody on the way does (NORMAN's SLAKING have others).
inline bool knows_counter(const Dex::SpeciesInfo& foe){
    const std::string name = foe.name;
    return name == "SLAKING" || name == "SLAKOTH";
}

//  How many turns the move takes for the rest of the foe's HP, on average, with
//  its misses.
inline double turns_for(double left, double share, int accuracy){
    double hits = std::ceil(left / share - 1e-9);
    if (hits <= 2){
        //  The hit is 85% to 100% of the most it can do: how often one is enough.
        const double most = share / 0.925;
        const double often = std::min(1.0, std::max(0.0, (1 - left / most) / 0.15));
        hits = 2 - often;
    }
    return hits * 100 / accuracy;
}

//  The slot (0-3) of the move that brings the foe down in the fewest turns, as
//  far as can be told; between equals the one that does more a turn, and
//  between moves that both finish it the one with more PP. "moves": indexes into Dex::moves(), -1 for an empty or
//  unread slot; "blocked": bit per slot, not to be used (no PP, no effect);
//  "ruby_sapphire": the game is not Emerald.
//  -1: no move does any damage.
inline int pick_move(const int moves[4], uint8_t blocked, const Fighter& me, const Fighter& foe, bool ruby_sapphire){
    //  BULK UP lasts for the whole battle (the lead is never changed): first
    //  up to four times, while the lead has the HP for it.
    if (me.attack_up >= 0 && me.attack_up < 4 && me.hp > 0.6){
        for (int i = 0; i < 4; i++){
            if (!(blocked & (1 << i)) && moves[i] >= 0 && std::string(Dex::moves()[(size_t)moves[i]].name) == "BULK UP"){
                return i;
            }
        }
    }
    int best = -1;
    double best_turns = 0;
    double best_a_turn = 0;
    int best_pp = 0;
    for (int i = 0; i < 4; i++){
        if ((blocked & (1 << i)) || moves[i] < 0){
            continue;
        }
        const Dex::MoveInfo& move = Dex::moves()[(size_t)moves[i]];
        double share = hit_share(move, me, foe);
        if (foe.species == nullptr || me.species == nullptr){
            //  Not known: by power and the lead's own types.
            const bool damage = move.move_class != Dex::MoveClass::STATUS && move.move_class != Dex::MoveClass::AVOID;
            share = damage ? (move.power > 1 ? move.power : 40) / 200.0 : 0;
            if (me.species != nullptr && (move.type == me.species->type1 || move.type == me.species->type2)){
                share *= 1.5;
            }
        }
        if (share <= 0){
            continue;
        }
        const int accuracy = move.accuracy == 0 ? 100 : move.accuracy;
        const double left = foe.hp > 0 && foe.hp <= 1 ? foe.hp : 1;
        double turns = turns_for(left, share, accuracy);
        //  NORMAN's SLAKING and his trainer's SLAKOTH answer a physical hit
        //  that does not finish them with COUNTER, for twice the damage.
        if (!ruby_sapphire && is_physical(move.type) && share * 0.9 < left && foe.species != nullptr && knows_counter(*foe.species)){
            turns += 3;
        }
        const double a_turn = turns <= 1 ? 1 : share * accuracy / 100;
        const bool better =
            best < 0 || turns < best_turns - 1e-9 ||
            (turns < best_turns + 1e-9 && (a_turn > best_a_turn + 1e-9 || (a_turn > best_a_turn - 1e-9 && move.pp > best_pp)));
        if (better){
            best = i;
            best_turns = turns;
            best_a_turn = a_turn;
            best_pp = move.pp;
        }
    }
    return best;
}


//  ----------------------------------------------------------------- learning
//  A move the lead is offered (by its level, or a TM or HM of the story) and
//  what it forgets for it: the first of "forget" ("GROWL|SCRATCH") that it
//  knows. A move that is not in the list is not learned. ROCK SMASH and SURF
//  are needed on the way: their lists end with moves the lead always has one
//  of, whatever level it got them at ("Extra levels"; rse-sim --extra-levels).
struct Learn{
    const char* starter;        //  "TORCHIC"
    const char* move;
    const char* forget;
};
inline const std::vector<Learn>& learns(){
    static const std::vector<Learn> data{
        {"TREECKO", "BULLET SEED",  "LEER|POUND"},
        {"TREECKO", "ROCK TOMB",    "POUND|QUICK ATTACK"},
        {"TREECKO", "PURSUIT",      "LEER"},
        {"TREECKO", "LEAF BLADE",   "BULLET SEED|ABSORB"},
        {"TREECKO", "ROCK SMASH",   "LEER|POUND|QUICK ATTACK|PURSUIT|ROCK TOMB|ABSORB"},
        {"TREECKO", "SECRET POWER", "PURSUIT|QUICK ATTACK|ABSORB|POUND"},
        {"TORCHIC", "ROCK TOMB",    "SCRATCH|FOCUS ENERGY|GROWL"},
        {"TORCHIC", "DOUBLE KICK",  "GROWL|FOCUS ENERGY"},
        {"TORCHIC", "ROCK SMASH",   "SCRATCH|FOCUS ENERGY|GROWL|PECK|ROCK TOMB|SAND-ATTACK"},
        {"TORCHIC", "SECRET POWER", "ROCK TOMB|SAND-ATTACK|SCRATCH"},
        {"TORCHIC", "BLAZE KICK",   "EMBER"},
        {"MUDKIP",  "ROCK TOMB",    "GROWL|MUD-SLAP|TACKLE"},
        {"MUDKIP",  "MUD SHOT",     "MUD-SLAP|GROWL"},
        {"MUDKIP",  "TAKE DOWN",    "TACKLE|GROWL"},
        {"MUDKIP",  "ROCK SMASH",   "GROWL|MUD-SLAP|TACKLE|ROCK TOMB|TAKE DOWN"},
        {"MUDKIP",  "DIG",          "ROCK TOMB|GROWL|MUD-SLAP|TACKLE|TAKE DOWN"},
        {"MUDKIP",  "MUDDY WATER",  "WATER GUN"},
        {"MUDKIP",  "SURF",         "WATER GUN|MUDDY WATER"},
    };
    return data;
}

//  The slot (0-3) of the move to forget for "new_move", -1: do not learn it.
//  "moves": the names it knows now, "" for a free slot (then that one).
inline int forget_slot(const std::string& starter, const std::string moves[4], const std::string& new_move){
    for (const Learn& learn : learns()){
        if (starter != learn.starter || new_move != learn.move){
            continue;
        }
        for (int i = 0; i < 4; i++){
            if (moves[i].empty()){
                return i;
            }
        }
        const std::string list = std::string(learn.forget) + "|";
        size_t at = 0;
        for (size_t end = list.find('|'); end != std::string::npos; end = list.find('|', at)){
            const std::string old = list.substr(at, end - at);
            at = end + 1;
            for (int i = 0; i < 4; i++){
                if (moves[i] == old){
                    return i;
                }
            }
        }
        return -1;
    }
    return -1;
}


//  The lead's species at a level (the starters evolve at 16 and 36).
inline const char* lead_species_name(const std::string& starter, int level){
    const int stage = level >= 36 ? 2 : level >= 16 ? 1 : 0;
    if (starter == "TREECKO"){
        return stage == 0 ? "TREECKO" : stage == 1 ? "GROVYLE" : "SCEPTILE";
    }
    if (starter == "TORCHIC"){
        return stage == 0 ? "TORCHIC" : stage == 1 ? "COMBUSKEN" : "BLAZIKEN";
    }
    return stage == 0 ? "MUDKIP" : stage == 1 ? "MARSHTOMP" : "SWAMPERT";
}


}
}
}
}
#endif
