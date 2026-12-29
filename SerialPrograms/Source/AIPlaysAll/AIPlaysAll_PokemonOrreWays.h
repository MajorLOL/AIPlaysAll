/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: ways that the program knows
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Where to hold the stick, and when to press A, from where one step of the
 *  story ended to where the next one happens. The Auto Story keeps every way
 *  that worked: one that the player walked (OrreWayRecorder), one that it found
 *  by itself, or one that was worked out from the player's own disc. So it only
 *  has to be shown a way once.
 *
 *  They are in UserSettings/OrreWays/, one file for each game. There is nothing
 *  of the games in them, only what was done with the controller.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreWays_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreWays_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Hold the stick like this for so long (y = +1: away from the player), with A
//  or without it.
struct OrreWayStep{
    double x = 0;
    double y = 0;
    uint32_t ms = 0;
    bool a = false;

    bool operator==(const OrreWayStep&) const = default;
};
using OrreWay = std::vector<OrreWayStep>;

//  A step that takes no time: there was a text or a battle here when the way was
//  shown. Whoever walks it has a look at the screen first.
bool orre_way_stop(const OrreWayStep& step);
//  Up to and with the next press of A, or up to the next stop, or the end: what
//  can be done without a look at the screen. "from" is the first step of it.
size_t orre_way_part(const OrreWay& way, size_t from);


class OrreWayBook{
public:
    //  An empty path: nothing is kept. "problem" says what was wrong with the
    //  file; it is put aside then ("... (damaged).json").
    explicit OrreWayBook(std::string path, std::string* problem = nullptr);

    //  nullptr: nobody showed it yet.
    const OrreWay* find(const std::string& key) const;
    size_t size() const;

    //  Each of these saves the file. What went wrong with that, or nothing.
    std::string learn(const std::string& key, OrreWay way);
    std::string worked(const std::string& key);
    //  It did not get there. After the second time in a row it is forgotten, so
    //  that somebody shows it again: true then.
    bool failed(const std::string& key);

    //  Looking for it by walking around led nowhere: not again.
    std::string searched_in_vain(const std::string& key);
    bool worth_a_search(const std::string& key) const;

private:
    struct Entry{
        OrreWay way;
        int failures = 0;
        bool no_search = false;
    };
    void load(std::string* problem);
    std::string save() const;

    std::string m_path;
    std::map<std::string, Entry> m_ways;
};


//  What the player does with the controller, as a way.
class OrreWayRecorder{
public:
    //  From now on the stick is like this.
    void input(WallClock time, double x, double y, bool a);
    //  In this time there was a text or a battle: what was pressed then is no
    //  part of the way.
    void busy(WallClock from, WallClock to);
    //  All of it up to the end of the last text or battle: the step was done with
    //  that. What came after it already belongs to the next way, which begins
    //  there. Without any text all of it up to now.
    OrreWay take(WallClock now);

private:
    struct Input{
        WallClock time;
        double x = 0;
        double y = 0;
        bool a = false;
    };
    std::vector<Input> m_inputs;
    std::vector<std::pair<WallClock, WallClock>> m_busy;
};


void add_tests_PokemonOrreWays(UnitTestDatabase& database);



}
}
#endif
