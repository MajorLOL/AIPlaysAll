/*  Max Lair AI Select Move
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Matchup.h"
#include "VideoGames/PokemonSwSh/Resources/PokemonSwSh_MaxLairDatabase.h"
#include "PokemonSwSh_MaxLair_AI.h"
#include "PokemonSwSh_MaxLair_AI_MaxMoveEffect.h"
#include "PokemonSwSh_MaxLair_AI_Tools.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{



std::pair<uint8_t, bool> select_move_ai(
    Logger& logger,
    const GlobalState& state,
    size_t player_index
){
    using namespace papkmnlib;

    //  Build PkmnLib classes.
    Pokemon boss = get_pokemon(*state.opponent.begin());
    if (state.opponent_hp >= 0){
        boss.set_hp_ratio(state.opponent_hp);
    }

    std::unique_ptr<Pokemon> self;
    std::vector<std::unique_ptr<Pokemon>> teammates;
    std::vector<std::unique_ptr<Pokemon>> next_turn;    //  AIPlaysAll: Who is still standing.

    for (size_t c = 0; c < 4; c++){
        const PlayerState& player = state.players[c];
        if (player.pokemon.empty()){
            continue;
        }

        std::unique_ptr<Pokemon> pokemon = convert_player_to_pkmnlib(player);
        pokemon->transform_from_ditto(boss);

        if (player.health.value.dead != 1){
            next_turn.emplace_back(new Pokemon(*pokemon));
            next_turn.back()->set_is_dynamax(
                //  If you do a Max Move now, you can do another one after it.
                c == player_index ? player.dmax_turns_left != 1 : player.dmax_turns_left > 1
            );
        }

        if (c == player_index){
            self = std::move(pokemon);
        }else{
            teammates.emplace_back(std::move(pokemon));
        }
    }

    //  AIPlaysAll: What the field must be, from what is known.
    const Field field = state.field.field(boss.name());

    std::vector<const Pokemon*> teammates_v;
    for (const std::unique_ptr<Pokemon>& item : teammates){
        teammates_v.emplace_back(item.get());
    }
    std::vector<const Pokemon*> next_turn_v;
    for (const std::unique_ptr<Pokemon>& item : next_turn){
        next_turn_v.emplace_back(item.get());
    }

    std::multimap<double, std::pair<uint8_t, bool>, std::greater<double>> rank;

    //  No dmax.
    if (state.players[player_index].dmax_turns_left <= 0){
        for (size_t c = 0; c < self->num_moves(); c++){
            if (self->pp(c) <= 0){
                continue;
            }
            if (state.players[player_index].move_blocked[c]){
                continue;
            }
            double score = calc_move_score(*self, boss, teammates_v, c, field);
            rank.emplace(
                score,
                std::pair<uint8_t, bool>{(uint8_t)c, false}
            );
        }
    }

    //  Dmax
    self->set_is_dynamax(true);
    if (state.players[player_index].dmax_turns_left > 0 || state.players[player_index].can_dmax){
        for (size_t c = 0; c < self->num_moves(); c++){
            if (self->pp(c) <= 0){
                continue;
            }
            if (state.players[player_index].move_blocked[c]){
                continue;
            }
            //  AIPlaysAll: Count the extra effect of the Max Move too.
            Type type = max_move_type(*self, c, field);
            double effect = max_move_effect_value(boss, next_turn_v, type, field);
            double score = calc_move_score(*self, boss, teammates_v, c, field, effect);
            rank.emplace(
                score,
                std::pair<uint8_t, bool>{(uint8_t)c, true}
            );
        }
    }

    //  Print options and scores.
    std::string move_dump = "Move Score:\n";
    for (const auto& move : rank){
        uint8_t slot = move.second.first;
        move_dump += std::to_string(move.first) + " : ";
        move_dump += move.second.second
            ? self->max_move(slot).name()
            : self->move(slot).name();
        move_dump += "\n";
    }
    logger.log(move_dump);

    if (rank.empty()){
        logger.log("Unable to calculate moves. Picking a random move...", COLOR_RED);
        return {(uint8_t)random(0, 3), false};
    }
    if (rank.begin()->first < 0){
        logger.log("No viable moves found. Picking a random move...", COLOR_RED);
        return {(uint8_t)random(0, 3), false};
    }

    return rank.begin()->second;
}





//  Return 0 - 3 for move position. 2nd parameter is dmax.
std::pair<uint8_t, bool> select_move(
    Logger& logger,
    const GlobalState& state,
    size_t player_index
){
    logger.log(
        "Player " + std::to_string(player_index) +
        ": Selecting a move... State =>\n" + state.dump(),
        COLOR_PURPLE
    );

    if (state.opponent.empty()){
        logger.log("Don't know who the opponent is. Picking a random move...", COLOR_RED);
        return {(uint8_t)random(0, 3), false};
    }

    const PlayerState& player = state.players[player_index];
    const MaxLairMon* self = get_maxlair_mon_nothrow(player.pokemon);
    if (self == nullptr){
        logger.log("Don't know what you are. Picking a random move...", COLOR_RED);
        return {(uint8_t)random(0, 3), false};
    }

    std::pair<uint8_t, bool> result = select_move_ai(logger, state, player_index);
    if (player.move_blocked[result.first]){
        logger.log("AI picked an unusable move. Picking random move to avoid hanging...", COLOR_RED);
        return {(uint8_t)random(0, 3), false};
    }

    return result;
}


papkmnlib::Type get_max_move_type(
    const GlobalState& state,
    size_t player_index, uint8_t move_slot
){
    using namespace papkmnlib;

    const Pokemon* boss = state.opponent.empty() ? nullptr : get_pokemon_nothrow(*state.opponent.begin());
    const Pokemon* self = get_pokemon_nothrow(state.players[player_index].pokemon);
    if (boss == nullptr || self == nullptr){
        return Type::none;
    }
    Pokemon pokemon = *self;
    pokemon.transform_from_ditto(*boss);
    if (move_slot >= pokemon.num_moves()){
        return Type::none;
    }
    return max_move_type(pokemon, move_slot, state.field.field(boss->name()));
}



}
}
}
}
