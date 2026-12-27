/*  AIPlaysAll AI Plays: the way over a map of tiles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <queue>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ClaudePlays_TilePath.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

const Step ALL_STEPS[4] = {Step::UP, Step::DOWN, Step::LEFT, Step::RIGHT};

//  Each tile four times over: once for each way the player can have come onto
//  it, so that of two ways that cost the same the one with fewer turns wins (a
//  straight line is one long press). Once more for where the way begins.
const size_t STATES = 5;
const size_t NO_STEP = 4;

struct Place{
    double cost = 0;
    int turns = 0;
    size_t state = 0;

    //  For the queue: the cheapest one on top; the lower number of two that
    //  are the same, so that the same map always gives the same way.
    bool operator<(const Place& other) const{
        if (cost != other.cost){
            return cost > other.cost;
        }
        if (turns != other.turns){
            return turns > other.turns;
        }
        return state > other.state;
    }
};

struct Best{
    bool known = false;
    bool done = false;
    double cost = 0;
    int turns = 0;
    size_t before = SIZE_MAX;
};

bool on_map(const TileMap& map, Tile tile){
    return tile.x >= 0 && tile.y >= 0 && tile.x < map.width() && tile.y < map.height();
}
size_t tile_index(const TileMap& map, Tile tile){
    return (size_t)tile.y * (size_t)map.width() + (size_t)tile.x;
}
Tile tile_at(const TileMap& map, size_t index){
    Tile tile;
    tile.x = (int)(index % (size_t)map.width());
    tile.y = (int)(index / (size_t)map.width());
    return tile;
}
int distance(Tile first, Tile second){
    return std::abs(first.x - second.x) + std::abs(first.y - second.y);
}

}



const char* step_button(Step step){
    switch (step){
    case Step::UP:      return "UP";
    case Step::DOWN:    return "DOWN";
    case Step::LEFT:    return "LEFT";
    case Step::RIGHT:   return "RIGHT";
    }
    return "UP";
}
Tile next_tile(Tile from, Step step){
    switch (step){
    case Step::UP:      from.y--; break;
    case Step::DOWN:    from.y++; break;
    case Step::LEFT:    from.x--; break;
    case Step::RIGHT:   from.x++; break;
    }
    return from;
}


TileWay find_way(const TileMap& map, Tile from, Tile to, bool next_to){
    TileWay way;
    way.end = from;
    if (from == to || (next_to && distance(from, to) == 1)){
        way.found = true;
        return way;
    }
    if (!on_map(map, from)){
        return way;
    }

    std::vector<Best> best((size_t)map.width() * (size_t)map.height() * STATES);
    std::priority_queue<Place> queue;
    {
        Place start;
        start.state = tile_index(map, from) * STATES + NO_STEP;
        best[start.state].known = true;
        queue.push(start);
    }

    //  The places come from the queue in the order of what they cost: the first
    //  one that is good is the best, and so is the first of those that are as
    //  close as it gets.
    size_t closest = queue.top().state;
    int closest_distance = distance(from, to);
    while (!queue.empty()){
        const Place place = queue.top();
        queue.pop();
        if (best[place.state].done){
            continue;
        }
        best[place.state].done = true;
        const Tile here = tile_at(map, place.state / STATES);
        const size_t came = place.state % STATES;
        const int left = distance(here, to);
        if (left < closest_distance){
            closest = place.state;
            closest_distance = left;
        }
        if (left == 0 || (next_to && left == 1)){
            way.found = true;
            closest = place.state;
            break;
        }
        for (Step step : ALL_STEPS){
            Tile end = here;
            if (!map.can_step(here, step, end) || !on_map(map, end) || end == here){
                continue;
            }
            const size_t direction = (size_t)step;
            Place next;
            next.cost = place.cost + std::max(1.0, map.cost(end));
            next.turns = place.turns + (came != NO_STEP && came != direction ? 1 : 0);
            next.state = tile_index(map, end) * STATES + direction;
            Best& known = best[next.state];
            if (known.done || (known.known && (known.cost < next.cost || (known.cost == next.cost && known.turns <= next.turns)))){
                continue;
            }
            known.known = true;
            known.cost = next.cost;
            known.turns = next.turns;
            known.before = place.state;
            queue.push(next);
        }
    }

    way.end = tile_at(map, closest / STATES);
    for (size_t state = closest; best[state].before != SIZE_MAX; state = best[state].before){
        way.steps.emplace_back(ALL_STEPS[state % STATES]);
    }
    std::reverse(way.steps.begin(), way.steps.end());
    return way;
}

std::vector<bool> reachable(const TileMap& map, Tile from){
    std::vector<bool> seen((size_t)std::max(0, map.width()) * (size_t)std::max(0, map.height()), false);
    if (!on_map(map, from)){
        return seen;
    }
    std::vector<Tile> open = {from};
    seen[tile_index(map, from)] = true;
    while (!open.empty()){
        const Tile here = open.back();
        open.pop_back();
        for (Step step : ALL_STEPS){
            Tile end = here;
            if (!map.can_step(here, step, end) || !on_map(map, end) || seen[tile_index(map, end)]){
                continue;
            }
            seen[tile_index(map, end)] = true;
            open.emplace_back(end);
        }
    }
    return seen;
}

std::string way_in_words(const std::vector<Step>& steps){
    if (steps.empty()){
        return "no steps";
    }
    std::string words;
    for (size_t index = 0; index < steps.size();){
        size_t end = index;
        while (end < steps.size() && steps[end] == steps[index]){
            end++;
        }
        std::string name = step_button(steps[index]);
        for (char& letter : name){
            letter = (char)(letter - 'A' + 'a');
        }
        words += (words.empty() ? "" : ", ") + std::to_string(end - index) + " " + name;
        index = end;
    }
    return words;
}



namespace{

//  A map drawn in letters: "#" is a wall, "w" tall grass (which costs 5), "v"
//  a ledge that is jumped down over.
class DrawnMap : public TileMap{
public:
    DrawnMap(std::vector<std::string> rows)
        : m_rows(std::move(rows))
    {}
    virtual int width() const override{
        return m_rows.empty() ? 0 : (int)m_rows[0].size();
    }
    virtual int height() const override{
        return (int)m_rows.size();
    }
    virtual bool can_step(Tile from, Step step, Tile& to) const override{
        const Tile next = next_tile(from, step);
        const char letter = at(next);
        if (letter == 'v'){
            to = next_tile(next, step);
            return step == Step::DOWN && at(to) != '#' && at(to) != 'v';
        }
        to = next;
        return letter != '#';
    }
    virtual double cost(Tile to) const override{
        return at(to) == 'w' ? 5 : 1;
    }

private:
    char at(Tile tile) const{
        return on_map(*this, tile) ? m_rows[(size_t)tile.y][(size_t)tile.x] : '#';
    }
    std::vector<std::string> m_rows;
};

class Test_TilePath : public UnitTest{
public:
    Test_TilePath()
        : UnitTest("ClaudePlays::TilePath - the way over tiles")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](const DrawnMap& map, Tile from, Tile to, bool next_to, bool found, Tile end, const std::string& words, const char* what){
            const TileWay way = find_way(map, from, to, next_to);
            const std::string is = way_in_words(way.steps);
            if (way.found == found && way.end == end && is == words){
                return;
            }
            failures += std::string(what) + ": " + (way.found ? "found" : "not found") + ", ends on " +
                std::to_string(way.end.x) + "," + std::to_string(way.end.y) + ", \"" + is + "\"; ";
        };

        const DrawnMap open({
            ".....",
            ".....",
            ".....",
        });
        check(open, {0, 0}, {4, 2}, false, true, {4, 2}, "4 right, 2 down", "an open field, one turn");
        check(open, {0, 0}, {0, 0}, false, true, {0, 0}, "no steps", "there already");
        check(open, {0, 0}, {4, 0}, true, true, {3, 0}, "3 right", "next to it");
        check(open, {3, 0}, {4, 0}, true, true, {3, 0}, "no steps", "next to it already");
        check(open, {9, 9}, {0, 0}, false, false, {9, 9}, "no steps", "not on the map");

        const DrawnMap wall({
            "..#..",
            "..#..",
            ".....",
        });
        check(wall, {0, 0}, {4, 0}, false, true, {4, 0}, "2 down, 4 right, 2 up", "around a wall");
        check(wall, {1, 0}, {2, 0}, true, true, {1, 0}, "no steps", "a wall to stand before");
        check(wall, {0, 2}, {2, 1}, true, true, {2, 2}, "2 right", "a sign from below");

        const DrawnMap grass({
            ".wwww.",
            ".wwww.",
            "......",
        });
        check(grass, {0, 0}, {5, 0}, false, true, {5, 0}, "2 down, 5 right, 2 up", "around the grass");
        const DrawnMap wide_grass({
            ".w.",
            ".w.",
            ".w.",
        });
        check(wide_grass, {0, 0}, {2, 0}, false, true, {2, 0}, "2 right", "through the grass where it has to be");

        const DrawnMap ledge({
            "...#",
            "vvv#",
            "...#",
            "...#",
        });
        check(ledge, {1, 0}, {1, 3}, false, true, {1, 3}, "2 down", "down a ledge");
        check(ledge, {1, 3}, {1, 0}, false, false, {1, 2}, "1 up", "never up a ledge");
        const DrawnMap closed({
            ".....#.",
            ".....#.",
        });
        check(closed, {0, 1}, {6, 1}, false, false, {4, 1}, "4 right", "the closest it gets");
        check(closed, {0, 1}, {5, 1}, true, true, {4, 1}, "4 right", "the wall itself, from beside it");

        const std::vector<bool> there = reachable(ledge, {0, 2});
        if (there.size() != 16 || there[0] || there[4] || !there[8] || !there[14] || there[11]){
            failures += "reachable() is wrong below the ledge; ";
        }
        const std::vector<bool> all = reachable(ledge, {0, 0});
        if ((size_t)std::count(all.begin(), all.end(), true) != 9){
            failures += "reachable() is wrong above the ledge; ";
        }
        if (reachable(ledge, {-1, 0}) != std::vector<bool>(16, false)){
            failures += "reachable() from beside the map; ";
        }
        if (std::string(step_button(Step::LEFT)) != "LEFT" || !(next_tile({3, 3}, Step::UP) == Tile{3, 2})){
            failures += "the steps by name; ";
        }

        //  A large map: a comb that has to be walked up and down.
        std::vector<std::string> rows(100, std::string(100, '.'));
        for (size_t x = 1; x < 100; x += 2){
            for (size_t y = 0; y < 100; y++){
                rows[y][x] = '#';
            }
            rows[x % 4 == 1 ? 99 : 0][x] = '.';
        }
        const TileWay comb = find_way(DrawnMap(rows), {0, 0}, {98, 0}, false);
        if (!comb.found || comb.steps.size() != 98 + 50 * 99){
            failures += "the comb: " + std::to_string(comb.steps.size()) + " steps; ";
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}

void add_tests_TilePath(UnitTestDatabase& database){
    database.add<Test_TilePath>();
}


}
}
}
