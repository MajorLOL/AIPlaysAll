/*  AIPlaysAll Trade Collection
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Between the programs that trade between two consoles and the collection
 *  (AIPlaysAll_Collection.h): which save each of the two consoles plays, what
 *  that save has, and what a trade changes in it.
 *
 *  A program for two consoles runs in one installation, and its second console
 *  is mostly the one of another installation: that is the installation that
 *  used the same board last. Is there none, then the second console is not in
 *  the collection, and nothing is written for it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TradeCollection_H
#define PokemonAutomation_AIPlaysAll_TradeCollection_H

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_TradeGuide.h"
#include "AIPlaysAll_Collection.h"

namespace PokemonAutomation{
class Logger;
class UnitTestDatabase;
namespace GameConsole{
    class ConsoleHandle;
}
namespace AIPlaysAll{
namespace TradeCollection{


//  The board of an installation: the port that it used last, "COM4".
struct InstallationBoard{
    std::string installation;
    std::string port;
};
//  Of all installations on this computer.
std::vector<InstallationBoard> installation_boards();

//  The installations of the two consoles of a program in installation "own".
//  The first console is the one of "own". Empty: not known.
std::array<std::string, 2> installations_of(
    const std::string& own,
    const std::array<std::string, 2>& ports,
    const std::vector<InstallationBoard>& boards
);

//  The port of the first controller's board. Empty: it has no such board.
std::string board_port(GameConsole::ConsoleHandle& console);


//  The save of a game on an installation, out of all that are kept: the version
//  that the player chose for it, or the only one there is.
std::optional<Collection::Save> find_save(
    const std::vector<Collection::Save>& saves,
    const std::string& installation, const std::string& game, const std::string& version
);

//  As the planner wants it. Nothing known: an empty one.
Pokemon::TradeGuide::Save guide_save(
    const std::vector<Collection::Save>& saves,
    const std::string& installation, const std::string& game, const std::string& version
);


//  The two saves of the player that trade with each other in a game, and what
//  each can only get from the other.
struct GameList{
    const Pokemon::TradeGuide::Game* game = nullptr;
    std::array<std::string, 2> installations;       //  Empty: nothing is known of this one.
    std::array<Pokemon::TradeGuide::Save, 2> saves;
    std::vector<Pokemon::TradeGuide::Wish> wishes;  //  First what can be traded now.

    bool known() const{ return !installations[0].empty() || !installations[1].empty(); }
};
//  The save with the most species, and the one of the other version with the most.
GameList game_list(const std::vector<Collection::Save>& saves, const Pokemon::TradeGuide::Game& game);


class TwoSaves{
public:
    //  "game": "PokemonFRLG". Says in the log whose collections it uses.
    TwoSaves(Logger& logger, std::string game, const std::array<std::string, 2>& installations);

    std::array<Pokemon::TradeGuide::Save, 2> read() const;

    //  "slug" stood on "side" for a moment or longer: it is in its Pokedex.
    void registered(size_t side, const std::string& slug);
    //  One of "side" is another species now.
    void evolved(size_t side, const std::string& from, const std::string& to);
    //  It stays on the other side.
    void moved(size_t from_side, const std::string& slug);

private:
    Logger& m_logger;
    const std::string m_game;
    const std::array<std::string, 2> m_installations;
};


void add_tests(UnitTestDatabase& database);


}
}
}
#endif
