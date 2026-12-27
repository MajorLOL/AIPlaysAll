/*  Max Lair Field Tracker
 *
 *  AIPlaysAll: what the weather and the terrain of a battle must be, from what is
 *  already known.
 *
 */

#include <functional>
#include <map>
#include "PokemonSwSh_MaxLair_FieldTracker.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{
using namespace papkmnlib;


const int FIELD_TURNS = 5;


const std::map<std::string, Weather>& weather_abilities(){
    static const std::map<std::string, Weather> database{
        {"drizzle",         Weather::RAIN},
        {"drought",         Weather::SUN},
        {"sand-stream",     Weather::SANDSTORM},
        {"snow-warning",    Weather::HAIL},
    };
    return database;
}
const std::map<std::string, Terrain>& terrain_abilities(){
    static const std::map<std::string, Terrain> database{
        {"electric-surge",  Terrain::ELECTRIC},
        {"grassy-surge",    Terrain::GRASSY},
        {"misty-surge",     Terrain::MISTY},
        {"psychic-surge",   Terrain::PSYCHIC},
    };
    return database;
}
Weather max_move_weather(Type type){
    switch (type){
    case Type::fire:        return Weather::SUN;
    case Type::water:       return Weather::RAIN;
    case Type::ice:         return Weather::HAIL;
    case Type::rock:        return Weather::SANDSTORM;
    default:                return Weather::CLEAR;
    }
}
Terrain max_move_terrain(Type type){
    switch (type){
    case Type::electric:    return Terrain::ELECTRIC;
    case Type::grass:       return Terrain::GRASSY;
    case Type::psychic:     return Terrain::PSYCHIC;
    case Type::fairy:       return Terrain::MISTY;
    default:                return Terrain::NONE;
    }
}
bool stops_weather(const Pokemon& pokemon){
    return pokemon.ability() == "cloud-nine" || pokemon.ability() == "air-lock";
}


//  Setting what is already there does nothing. It doesn't get more turns.
void FieldTracker::set_weather(Weather weather){
    if (weather != Weather::CLEAR && m_weather != weather){
        m_weather = weather;
        m_weather_turns = FIELD_TURNS;
    }
}
void FieldTracker::set_terrain(Terrain terrain){
    if (terrain != Terrain::NONE && m_terrain != terrain){
        m_terrain = terrain;
        m_terrain_turns = FIELD_TURNS;
    }
}
void FieldTracker::add_ability(const std::string& ability){
    auto iter0 = weather_abilities().find(ability);
    if (iter0 != weather_abilities().end()){
        set_weather(iter0->second);
    }
    auto iter1 = terrain_abilities().find(ability);
    if (iter1 != terrain_abilities().end()){
        set_terrain(iter1->second);
    }
}


void FieldTracker::start_turn(const std::set<std::string>& opponent, const Player players[4]){
    const Pokemon* boss = opponent.size() == 1 ? get_pokemon_nothrow(*opponent.begin()) : nullptr;
    const Pokemon* pokemon[4];
    for (size_t c = 0; c < 4; c++){
        pokemon[c] = players[c].pokemon.empty() ? nullptr : get_pokemon_nothrow(players[c].pokemon);
    }

    //  The fastest goes first, so the slowest has the last word.
    std::multimap<uint16_t, const Pokemon*, std::greater<uint16_t>> entering;
    if (m_turns == 0){
        if (boss != nullptr){
            entering.emplace(boss->speed(), boss);
        }
        for (size_t c = 0; c < 4; c++){
            if (pokemon[c] != nullptr && !players[c].dead){
                entering.emplace(pokemon[c]->speed(), pokemon[c]);
            }
        }
    }else{
        //  The Max Moves of the turn before. A player that has fainted since then
        //  may not have had its turn.
        std::multimap<uint16_t, Type, std::greater<uint16_t>> max_moves;
        for (size_t c = 0; c < 4; c++){
            if (pokemon[c] != nullptr && !players[c].dead){
                max_moves.emplace(pokemon[c]->speed(), players[c].max_move);
            }
        }
        for (const auto& item : max_moves){
            set_weather(max_move_weather(item.second));
            set_terrain(max_move_terrain(item.second));
        }

        //  The end of that turn.
        if (m_weather_turns > 0 && --m_weather_turns == 0){
            m_weather = Weather::CLEAR;
        }
        if (m_terrain_turns > 0 && --m_terrain_turns == 0){
            m_terrain = Terrain::NONE;
        }

        //  Players that come back.
        for (size_t c = 0; c < 4; c++){
            if (pokemon[c] != nullptr && m_dead[c] && !players[c].dead){
                entering.emplace(pokemon[c]->speed(), pokemon[c]);
            }
        }
    }
    for (const auto& item : entering){
        add_ability(item.second->ability());
    }

    m_no_weather = boss != nullptr && stops_weather(*boss);
    for (size_t c = 0; c < 4; c++){
        m_no_weather |= pokemon[c] != nullptr && !players[c].dead && stops_weather(*pokemon[c]);
        m_dead[c] = players[c].dead;
    }
    m_turns++;
}

Field FieldTracker::field(const std::string& opponent) const{
    Field usual;
    usual.set_default_field(opponent);
    return Field(
        m_no_weather ? Weather::CLEAR : m_weather == Weather::CLEAR ? usual.weather() : m_weather,
        m_terrain == Terrain::NONE ? usual.terrain() : m_terrain
    );
}

std::string FieldTracker::dump() const{
    std::string str;
    switch (m_weather){
    case Weather::CLEAR:        str += "clear"; break;
    case Weather::RAIN:         str += "rain"; break;
    case Weather::SUN:          str += "sun"; break;
    case Weather::SANDSTORM:    str += "sandstorm"; break;
    case Weather::HAIL:         str += "hail"; break;
    }
    if (m_weather_turns > 0){
        str += " (" + std::to_string(m_weather_turns) + ")";
    }
    if (m_no_weather){
        str += " (no effect)";
    }
    str += ", ";
    switch (m_terrain){
    case Terrain::NONE:         str += "no terrain"; break;
    case Terrain::ELECTRIC:     str += "electric terrain"; break;
    case Terrain::GRASSY:       str += "grassy terrain"; break;
    case Terrain::MISTY:        str += "misty terrain"; break;
    case Terrain::PSYCHIC:      str += "psychic terrain"; break;
    }
    if (m_terrain_turns > 0){
        str += " (" + std::to_string(m_terrain_turns) + ")";
    }
    return str;
}



}
}
}
}
