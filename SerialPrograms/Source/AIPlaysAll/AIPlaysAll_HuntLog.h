/*  AIPlaysAll Hunt Log
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the hunts of this installation remember from one run to the next, in
 *  UserSettings/AIPlaysAll-HuntLog.json:
 *
 *    - per hunting program: how many Pokemon it looked at since the last
 *      shiny and how long that took, and the same of all its runs together
 *      (AIPlaysAll_HuntPace.h shows it);
 *    - per game and species: how often it was met, and how many of those
 *      were shiny (AIPlaysAll_HuntOverview.h shows it);
 *    - per game: the species that the player still wants (the wish list).
 *
 *  Only what a program saw itself is in it, not the save of the game. An
 *  installation is one console, so each one has a file of its own.
 *
 *  The file is written at most twice a minute while a hunt runs, and at once
 *  after a shiny and at the end of the hunt.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_HuntLog_H
#define PokemonAutomation_AIPlaysAll_HuntLog_H

#include <stdint.h>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <QByteArray>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{


//  How often a species was met.
struct SpeciesLog{
    uint64_t seen = 0;
    uint64_t shiny = 0;
    int64_t last = 0;           //  ms since 1970

    bool operator==(const SpeciesLog&) const = default;
};

//  A hunting program: since its last shiny, and in all.
struct HuntPhase{
    uint64_t looked = 0;        //  Pokemon looked at since the last shiny
    int64_t ran_ms = 0;         //  the time that took
    uint64_t all_looked = 0;
    int64_t all_ran_ms = 0;
    uint64_t shinies = 0;
    int64_t last_shiny = 0;     //  ms since 1970; 0: none yet

    bool operator==(const HuntPhase&) const = default;
};


class HuntLog{
public:
    //  The one of this installation. Nothing is written in a run of the tests.
    static HuntLog& instance();

    //  "path" empty: only in memory.
    explicit HuntLog(std::string path);
    ~HuntLog();
    HuntLog(const HuntLog&) = delete;
    void operator=(const HuntLog&) = delete;

    //  "hunt": the identifier of the program ("PokemonFRLG:ShinyHuntRepel").
    HuntPhase phase(const std::string& hunt) const;
    void set_phase(const std::string& hunt, const HuntPhase& phase);

    //  "game": the start of those identifiers ("PokemonFRLG"). "species": a slug.
    void saw(const std::string& game, const std::string& species, bool shiny);
    std::map<std::string, SpeciesLog> species(const std::string& game) const;
    void forget_species(const std::string& game);

    std::set<std::string> wishes(const std::string& game) const;
    void set_wishes(const std::string& game, std::set<std::string> species);

    //  Writes the file if something changed. "now" off: not within half a
    //  minute of the last time.
    void save(bool now);

    //  The content of the file, and back. False: not such a file (then the log
    //  stays as it was).
    QByteArray to_bytes() const;
    bool from_bytes(const QByteArray& bytes);

private:
    struct Game{
        std::map<std::string, SpeciesLog> species;
        std::set<std::string> wishes;
    };
    QByteArray to_bytes_locked() const;

    const std::string m_path;
    mutable std::mutex m_lock;
    std::map<std::string, HuntPhase> m_hunts;
    std::map<std::string, Game> m_games;
    bool m_changed = false;
    std::chrono::steady_clock::time_point m_last_save;
};


void add_tests_HuntLog(UnitTestDatabase& database);


}
}
#endif
