/*  Max Lair Field Tracker
 *
 *  AIPlaysAll: what the weather and the terrain of a battle must be, from what is
 *  already known. Nothing here is read from the screen:
 *
 *      -   The abilities of the opponent and of the players at the start, and of
 *          a player that comes back into the battle.
 *      -   The Max Moves that the Switches of this program choose themselves.
 *
 *  The moves of the opponent and of the other players are not known. So this can
 *  be wrong, and it forgets everything after the 5 turns that they last.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_FieldTracker_H
#define PokemonAutomation_PokemonSwSh_MaxLair_FieldTracker_H

#include <set>
#include <string>
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Field.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Pokemon.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Types.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


//  What a Max Move of this type brings. Weather::CLEAR and Terrain::NONE if nothing.
papkmnlib::Weather max_move_weather(papkmnlib::Type type);
papkmnlib::Terrain max_move_terrain(papkmnlib::Type type);

//  Cloud Nine and Air Lock: the weather does nothing while this one is there.
bool stops_weather(const papkmnlib::Pokemon& pokemon);


class FieldTracker{
public:
    struct Player{
        std::string pokemon;    //  Empty means unknown.
        bool dead = false;
        //  The Max Move of the turn before. Type::none if it wasn't one.
        papkmnlib::Type max_move = papkmnlib::Type::none;
    };

public:
    void clear(){ *this = FieldTracker(); }

    //  Call this at the start of every turn. "opponent" is everything that the
    //  opponent can be.
    void start_turn(const std::set<std::string>& opponent, const Player players[4]);

    //  The field in this turn. What isn't known is what this opponent usually has.
    papkmnlib::Field field(const std::string& opponent) const;

    std::string dump() const;


private:
    using Weather = papkmnlib::Weather;
    using Terrain = papkmnlib::Terrain;

    void set_weather(Weather weather);
    void set_terrain(Terrain terrain);
    void add_ability(const std::string& ability);

private:
    size_t m_turns = 0;
    Weather m_weather = Weather::CLEAR;
    Terrain m_terrain = Terrain::NONE;
    int m_weather_turns = 0;    //  Turns that are left, with this one.
    int m_terrain_turns = 0;
    bool m_no_weather = false;
    bool m_dead[4] = {false, false, false, false};
};



}
}
}
}
#endif
