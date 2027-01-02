/*  AIPlaysAll Collection Data
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which Pokemon every game and every version of it has, and how to get each:
 *  Resources/collection/collection.json, written by Tools/CollectionGen from
 *  PokeAPI's tables and Serebii's lists of what only one version has.
 *
 *  All species are slugs, as in the resources of the programs ("mr-mime").
 *  The keys of the games are the start of their programs' identifiers
 *  ("PokemonFRLG"), those of the versions are "firered", "lets-go-eevee", ...
 *
 *  Pokemon HOME is here as well, as a game of which every Pokemon comes from
 *  another one.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CollectionData_H
#define PokemonAutomation_AIPlaysAll_CollectionData_H

#include <map>
#include <set>
#include <string>
#include <vector>
#include <QByteArray>
#include <QString>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace Collection{


//  One way to get a species in a version.
struct Record{
    enum class Kind{
        AT,         //  it is in a place
        EVOLVE,     //  out of another one
        BREED,      //  the egg of another one
        VERSION,    //  only the other version has it
    };
    Kind kind = Kind::AT;

    //  AT: "wild", "water", "fish", "tree", "rock", "gift", "static", "raid",
    //  "snag", "npc" (a trade with someone in the game), "adventure" (Max
    //  Lair), "roams", "event" (only from an event) or "here" (it is in the
    //  game; where is not known).
    //  EVOLVE: "level", "item", "hold" (an item), "trade", "trade-item",
    //  "friendship" or "special".
    std::string how;
    std::string from;       //  EVOLVE, BREED: the other species. VERSION: the other version.
    std::string place;      //  AT: in English, as the game calls it; may be empty
    std::string note;       //  AT: "swarm", "radar", "radio", "morning", "day", "night" or empty
    std::string item;       //  EVOLVE: in English
    int chance = 0;         //  AT: in percent; 0: not known
    int level = 0;          //  EVOLVE
};

struct DexList{
    std::string name;       //  "Kanto"
    std::vector<std::string> slugs;
};

struct VersionInfo{
    std::string id;         //  "firered"
    std::string name;       //  "FireRed"
    std::vector<DexList> lists;
    std::map<std::string, std::vector<Record>> get;     //  the easiest way first
    std::vector<std::vector<std::string>> one_of;       //  a save gets only one of each group

    //  Of all lists.
    std::vector<std::string> slugs() const;
    bool has(const std::string& slug) const;
    //  Empty: it comes from another game only.
    const std::vector<Record>& records(const std::string& slug) const;
    //  Without another game or version, and without an event of the past.
    bool obtainable(const std::string& slug) const;
};

struct GameInfo{
    std::string key;        //  "PokemonFRLG"
    std::string name;       //  "FireRed / LeafGreen"
    std::vector<VersionInfo> versions;

    //  nullptr: it has none of that name.
    const VersionInfo* version(const std::string& id) const;
};

class CollectionData{
public:
    //  Throws nothing: a file that cannot be read gives no games.
    explicit CollectionData(const QByteArray& json);

    //  The one in the program.
    static const CollectionData& instance();

    const std::vector<GameInfo>& games() const{ return m_games; }
    const GameInfo* game(const std::string& key) const;

    //  By the number of the National Pokedex, 1 first.
    const std::vector<std::string>& national() const{ return m_national; }
    //  0: there is no such species.
    int number(const std::string& slug) const;
    //  Empty: out of an egg, or as it is.
    const std::string& evolves_from(const std::string& slug) const;
    //  It and all it can become.
    std::set<std::string> line_of(const std::string& slug) const;

private:
    std::vector<std::string> m_national;
    std::map<std::string, int> m_number;
    std::map<std::string, std::string> m_from;
    std::vector<GameInfo> m_games;
};

inline constexpr const char* HOME_KEY = "PokemonHome";

//  "Mr. Mime". As the resources have it; without those, made from the slug.
QString species_name(const std::string& slug);

//  "FireRed"; the game's name when the version is not known.
QString version_name(const GameInfo& game, const std::string& version);


void add_tests_CollectionData(UnitTestDatabase& database);


}
}
}
#endif
