/*  Max Lair AI Max Move Effect
 *
 *  AIPlaysAll: what the extra effect of a Max Move is worth.
 *
 */

#include <algorithm>
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Battle.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_FieldTracker.h"
#include "PokemonSwSh_MaxLair_AI_MaxMoveEffect.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{
using namespace papkmnlib;


//  One stage up or down.
const double STAGE_UP = 3.0 / 2;
const double STAGE_DOWN = 2.0 / 3;

//  Same as in calc_move_score().
const double OPPONENT_MAX_MOVE_PROBABILITY = 0.3;

//  How much damage to the opponent it is worth to keep the health of one player.
//  This is the best one in the simulation (see "MaxLairAI" in the tests).
const double HEALTH_WEIGHT = 3.0;


//  What a damage gets multiplied with.
struct DamageRatios{
    double physical = 1.0;
    double special = 1.0;

    double get(const Move& move) const{
        return move.category() == MoveCategory::PHYSICAL ? physical : special;
    }
};


//  All the damage that the team does in one turn.
double team_damage(
    const Pokemon& opponent,
    const std::vector<const Pokemon*>& team,
    const Field& field, const DamageRatios& ratios
){
    double total = 0;
    for (const Pokemon* player : team){
        double best = 0;
        for (size_t c = 0; c < player->num_moves(); c++){
            if (player->pp(c) > 0){
                best = std::max(best, damage_score(*player, opponent, c, field) * ratios.get(player->move(c)));
            }
        }
        total += best;
    }
    return total;
}

//  The part of its health that a player loses to one move of the opponent.
double health_lost(
    Pokemon& opponent,
    const std::vector<const Pokemon*>& team,
    const Field& field, const DamageRatios& ratios
){
    double total = 0;
    size_t moves = opponent.num_moves();
    for (const Pokemon* player : team){
        for (size_t c = 0; c < moves; c++){
            opponent.set_is_dynamax(false);
            double damage = damage_score(opponent, *player, c, field) * (1 - OPPONENT_MAX_MOVE_PROBABILITY);
            opponent.set_is_dynamax(true);
            damage += damage_score(opponent, *player, c, field) * OPPONENT_MAX_MOVE_PROBABILITY;
            total += damage * ratios.get(opponent.move(c)) / player->max_hp();
        }
    }
    return total / (double)(moves * team.size());
}


double max_move_effect_value(
    const Pokemon& opponent,
    const std::vector<const Pokemon*>& team,
    Type type,
    const Field& field
){
    if (type == Type::none || team.empty() || opponent.num_moves() == 0){
        return 0;
    }

    Weather weather = max_move_weather(type);
    Terrain terrain = max_move_terrain(type);
    bool weather_works = !stops_weather(opponent);
    for (const Pokemon* player : team){
        weather_works &= !stops_weather(*player);
    }
    if (weather == Weather::CLEAR || !weather_works){
        weather = field.weather();
    }
    if (terrain == Terrain::NONE){
        terrain = field.terrain();
    }

    DamageRatios attack;    //  From the team to the opponent.
    DamageRatios defense;   //  From the opponent to the team.
    switch (type){
    case Type::fighting:    attack.physical = STAGE_UP;     break;
    case Type::poison:      attack.special = STAGE_UP;      break;
    case Type::ghost:       attack.physical = STAGE_UP;     break;
    case Type::dark:        attack.special = STAGE_UP;      break;
    case Type::steel:       defense.physical = STAGE_DOWN;  break;
    case Type::ground:      defense.special = STAGE_DOWN;   break;
    case Type::dragon:      defense.physical = STAGE_DOWN;  break;
    case Type::bug:         defense.special = STAGE_DOWN;   break;
    default:;
    }

    //  The speed (normal and flying) isn't worth anything here.
    const Field after(weather, terrain);
    double value = team_damage(opponent, team, after, attack) - team_damage(opponent, team, field, {});

    Pokemon attacker = opponent;
    double saved = health_lost(attacker, team, field, {}) - health_lost(attacker, team, after, defense);
    return value + HEALTH_WEIGHT * opponent.max_hp() * saved;
}


}
}
}
}
