/*  FRLG Story Generator: nugget_bridge_walk.py
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The Nugget Bridge Farmer's walk, frame by frame, on the game's own map.
 *  The farmer (Programs/Farming/PokemonFRLG_NuggetBridgeFarmer.cpp) walks
 *  from the door of Cerulean City's Pokemon Center to the Rocket on Nugget
 *  Bridge by timings alone. This walks the same presses on the map of the
 *  decomp, with the game's rules for the player's movement, and says how
 *  much each hold may be off before the walk ends somewhere else.
 *
 *  The rules (field_player_avatar.c, event_object_movement.c): the buttons
 *  are read once a frame (1/59.7275 s); a running step takes 8 frames, the
 *  next one starts on the frame the step ends if a direction is held then;
 *  from standing still another direction first turns the player (8
 *  frames), while moving (also while bumping) it does not; a step into a
 *  wall is a bump of 32 frames, cut short at once by another direction.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <tuple>
#include "Decomp.h"
#include "Engine.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace{

const double FRAME = 1000.0 / 59.7275;
constexpr int ROUTE24_HEIGHT = 40;      //  Route 24 lies above Cerulean City, 12 tiles to the right
constexpr int ROUTE24_OFFSET = 12;

using Legs = std::vector<std::pair<std::string, double>>;
const Legs PRESENT = {{"left", 590}, {"up", 510}, {"left", 1550}, {"up", 1175}, {"right", 1950}, {"up", 5300}};
const Legs ALONG_THE_WALLS = {
    {"left", 590}, {"up", 510}, {"left", 1550}, {"up", 1175},
    {"right", 2140}, {"up", 200}, {"left", 900}, {"right", 90}, {"up", 5300},
};

void dir_of(const std::string& d, int& dx, int& dy){
    dx = d == "left" ? -1 : d == "right" ? 1 : 0;
    dy = d == "up" ? -1 : d == "down" ? 1 : 0;
}

class World{
public:
    explicit World(const std::string& root)
        : decomp(root)
        , data(decomp)
        , state(WorldState::initial(data))
        , engine(decomp, data, state)
        , city_map(*decomp.find("MAP_CERULEAN_CITY"))
        , route_map(*decomp.find("MAP_ROUTE24"))
        , city(engine.view(city_map))
        , route(engine.view(route_map))
    {}

    //  In Cerulean City's coordinates (y < 0 is Route 24).
    bool blocked(int x, int y) const{
        if (y >= 0){
            if (!city_map.in_bounds(x, y)) return true;
            return city.tile(x, y).collision != 0 || city.blocked(x, y);
        }
        int rx = x - ROUTE24_OFFSET, ry = y + ROUTE24_HEIGHT;
        if (!route_map.in_bounds(rx, ry)) return true;
        return route.tile(rx, ry).collision != 0 || route.blocked(rx, ry);
    }
    //  The two tiles of Route 24 that start the Rocket's talk.
    static bool trigger(int x, int y){
        return y < 0 && (x - ROUTE24_OFFSET == 10 || x - ROUTE24_OFFSET == 11) && y + ROUTE24_HEIGHT == 15;
    }
    static std::string name(int x, int y){
        if (y >= 0) return fmt("Cerulean City (%d, %d)", x, y);
        return fmt("Route 24 (%d, %d)", x - ROUTE24_OFFSET, y + ROUTE24_HEIGHT);
    }

private:
    Decomp decomp;
    GameData data;
    WorldState state;
    Engine engine;
    const MapData& city_map;
    const MapData& route_map;
    const MapView& city;
    const MapView& route;
};

using End = std::tuple<int, int, bool>;

End walk(const World& world, const Legs& legs, double phase = 0.0,
         std::vector<std::pair<double, int>> pauses = {}){
    struct Edge{ double start, stop; const std::string* dir; };
    std::vector<Edge> edges;
    double end = 0.0;
    for (const auto& l : legs){
        edges.push_back(Edge{end, end + l.second, &l.first});
        end += l.second;
    }
    auto held = [&](double ms) -> const std::string*{
        for (const Edge& e : edges){
            if (e.start <= ms && ms < e.stop) return e.dir;
        }
        return nullptr;
    };
    std::sort(pauses.begin(), pauses.end());
    size_t next_pause = 0;
    int x = 22, y = 20;             //  below the Pokemon Center's door, facing down
    std::string facing = "down";
    bool moving = false;
    bool bump = false;
    long long frame = 0;
    long long busy_until = 0;
    double clock = phase;
    while (clock < end + 2000){
        while (next_pause < pauses.size() && pauses[next_pause].first <= clock){
            clock += FRAME * pauses[next_pause].second;
            next_pause++;
        }
        const std::string* direction = held(clock);
        if (frame >= busy_until || (bump && direction != nullptr && *direction != facing)){
            bump = false;
            if (World::trigger(x, y)) return End(x, y, true);
            if (direction == nullptr){
                moving = false;
                busy_until = frame + 1;
            }else if (*direction != facing && !moving){
                facing = *direction;
                busy_until = frame + 8;
            }else{
                facing = *direction;
                moving = true;
                int dx, dy;
                dir_of(*direction, dx, dy);
                if (world.blocked(x + dx, y + dy)){
                    bump = true;
                    busy_until = frame + 32;
                }else{
                    x += dx;
                    y += dy;
                    busy_until = frame + 8;
                }
            }
        }
        frame++;
        clock += FRAME;
    }
    return End(x, y, false);
}

bool at_rocket(const End& e){
    return std::get<2>(e) && World::name(std::get<0>(e), std::get<1>(e)) == "Route 24 (11, 15)";
}

bool at_the_rocket(const World& world, const Legs& legs){
    for (double phase : {0.0, 4.0, 8.0, 12.0, 16.0}){
        if (!at_rocket(walk(world, legs, phase))) return false;
    }
    return true;
}

std::pair<double, double> room(const World& world, const Legs& legs, size_t index){
    double ms = legs[index].second;
    double low = ms;
    while (low > 10){
        Legs trial = legs;
        trial[index].second = low - 5;
        if (!at_the_rocket(world, trial)) break;
        low -= 5;
    }
    double high = ms;
    while (high < ms + 3000){
        Legs trial = legs;
        trial[index].second = high + 5;
        if (!at_the_rocket(world, trial)) break;
        high += 5;
    }
    return {low, high};
}

std::string ends_text(const std::set<End>& ends, const char* sep, bool rocket_word){
    std::string out;
    for (const End& e : ends){
        if (!out.empty()) out += sep;
        out += World::name(std::get<0>(e), std::get<1>(e));
        if (std::get<2>(e)){
            if (rocket_word) out += " (the Rocket)";
        }else{
            out += " (stuck)";
        }
    }
    return out;
}

//  random.uniform() and random.expovariate().
double uniform(PyRandom& rng, double a, double b){
    return a + (b - a) * rng.random();
}
double expovariate(PyRandom& rng, double lambd){
    return -std::log(1.0 - rng.random()) / lambd;
}

}


int nugget_bridge_walk_main(const std::vector<std::string>& argv){
    std::vector<std::string> rest;
    std::string root;
    for (size_t i = 0; i < argv.size(); i++){
        if (argv[i] != "--laps" && root.empty() && argv[i].rfind("--", 0) != 0){
            root = argv[i];
        }else{
            rest.push_back(argv[i]);
        }
    }
    Args args(rest, {"--laps"}, {});
    if (!args.ok() || root.empty()){
        std::fprintf(stderr, "Usage: frlg_storygen nugget-bridge-walk <pokefirered> [--laps 20000]\n");
        return 2;
    }
    int laps = args.get_int("--laps", 20000);
    World world(root);
    const std::pair<const char*, const Legs*> walks[2] = {{"present", &PRESENT}, {"along the walls", &ALONG_THE_WALLS}};

    std::printf("As written, for every phase of the first press:\n");
    for (const auto& w : walks){
        std::set<End> ends;
        for (int p = 0; p < 17; p++){
            ends.insert(walk(world, *w.second, (double)p));
        }
        std::printf("  %-16s %s\n", (std::string(w.first) + ":").c_str(), ends_text(ends, ", ", true).c_str());
    }

    std::printf("\nEach leg alone: the holds (ms) with which the walk still ends at the Rocket.\n");
    for (const auto& w : walks){
        const Legs& legs = *w.second;
        for (size_t index = 0; index < legs.size(); index++){
            auto r = room(world, legs, index);
            int ms = (int)legs[index].second;
            int low = (int)r.first, high = (int)r.second;
            std::string more = high < ms + 3000 ? fmt("%d more", high - ms) : "over 3000 more";
            std::printf("  %-16s leg %d %-5s %5d ms: %5d to %5d  (%d less, %s)\n",
                w.first, (int)index + 1, legs[index].first.c_str(), ms, low, high, ms - low, more.c_str());
        }
    }

    std::printf("\nWhere the present walk ends when its fifth leg is off:\n");
    std::string last;
    bool any = false;
    for (int ms = 1800; ms < 2101; ms += 5){
        Legs legs = PRESENT;
        legs[4] = {"right", (double)ms};
        std::set<End> ends;
        for (double p : {0.0, 4.0, 8.0, 12.0, 16.0}){
            ends.insert(walk(world, legs, p));
        }
        std::string label = ends_text(ends, " or ", false);
        if (!any || label != last){
            std::printf("  from %d ms: %s\n", ms, label.c_str());
            last = label;
            any = true;
        }
    }

    std::printf("\nAll holds longer or shorter together (a clock that runs fast or slow):\n");
    for (const auto& w : walks){
        auto scaled = [&](int s){
            Legs out;
            for (const auto& l : *w.second){
                out.emplace_back(l.first, (double)((long long)l.second * s) / 1000.0);
            }
            return out;
        };
        int low = 1000;
        for (int s = 1000; s > 700; s -= 2){
            if (!at_the_rocket(world, scaled(s))) break;
            low = s;
        }
        int high = 1000;
        for (int s = 1000; s < 1300; s += 2){
            if (!at_the_rocket(world, scaled(s))) break;
            high = s;
        }
        std::printf("  %-16s %.1f%% to %.1f%%\n", (std::string(w.first) + ":").c_str(), low / 10.0, high / 10.0);
    }

    std::printf("\n%d laps each: every hold off by up to 15 ms, and the game pausing at random moments.\n", laps);
    std::printf("  pauses a minute   frames each   present walk misses   along the walls misses\n");
    PyRandom rng(20261113);
    const std::pair<int, int> rows[] = {{0, 0}, {1, 4}, {1, 8}, {6, 4}, {6, 8}, {20, 8}};
    for (const auto& pm : rows){
        int per_minute = pm.first, most = pm.second;
        std::string row[2];
        for (int k = 0; k < 2; k++){
            const Legs& legs = *walks[k].second;
            double total = 0;
            for (const auto& l : legs) total += l.second;
            int missed = 0;
            for (int lap = 0; lap < laps; lap++){
                Legs trial;
                for (const auto& l : legs){
                    trial.emplace_back(l.first, l.second + uniform(rng, -15, 15));
                }
                std::vector<std::pair<double, int>> pauses;
                if (per_minute){
                    double at = expovariate(rng, per_minute / 60000.0);
                    while (at < total){
                        int frames = rng.randint(1, most);
                        pauses.emplace_back(at, frames);
                        at += expovariate(rng, per_minute / 60000.0);
                    }
                }
                double phase = uniform(rng, 0, FRAME);
                if (!at_rocket(walk(world, trial, phase, pauses))) missed++;
            }
            row[k] = fmt("%6d (%5.2f%%)", missed, 100.0 * missed / laps);
        }
        std::string frames = most ? fmt("1 to %d", most) : "none";
        std::printf("  %8d          %-11s   %s        %s\n", per_minute, frames.c_str(), row[0].c_str(), row[1].c_str());
    }
    return 0;
}


}
}
}
