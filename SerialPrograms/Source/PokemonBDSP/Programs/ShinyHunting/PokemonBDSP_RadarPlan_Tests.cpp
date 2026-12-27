/*  Radar Plan Tests
 *
 *  From: AIPlaysAll
 *
 */

#include <cmath>
#include <cstdlib>
#include <optional>
#include <random>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonBDSP_RadarPlan.h"
#include "PokemonBDSP_RadarPlan_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

const GrassArea FIELD{10, 10, 10, 10};

//  A reading in which everything stands still, except for "patches".
RadarReading make_reading(const std::vector<RadarPatch>& patches){
    RadarReading ret;
    ret.motion.fill(0.1);
    auto motion = [&](TileOffset tile) -> double&{
        return ret.motion[(size_t)((tile.dy + RADAR_REACH) * RADAR_SIDE + tile.dx + RADAR_REACH)];
    };
    for (TileOffset hidden : {TileOffset{0, 0}, TileOffset{0, -1}, TileOffset{0, -2}}){
        motion(hidden) = -1;
    }
    for (const RadarPatch& patch : patches){
        motion(patch.tile) = 5 * patch.strength;
    }
    ret.patches = patches;
    ret.settled = true;
    return ret;
}
RadarPatch make_patch(int dx, int dy, double strength = 0.6, bool sparkle = false){
    RadarPatch ret;
    ret.tile = {dx, dy};
    ret.strength = strength;
    ret.sparkle = sparkle;
    return ret;
}

//  Collects what went wrong.
class Checks{
public:
    template <typename Type>
    void equal(const Type& result, const Type& wanted, const char* what){
        if (!(result == wanted)){
            m_errors += m_errors.empty() ? "Wrong: " : ", ";
            m_errors += what;
        }
    }
    const std::string& errors() const{ return m_errors; }

private:
    std::string m_errors;
};

//  Empty if the route is fine.
std::string check_route(
    const RadarReading& reading, const GrassArea& grass,
    TileOffset from, TileOffset to, const WalkRoute& route
){
    TileOffset place = from;
    for (const TileOffset& leg : route){
        if ((leg.dx == 0) == (leg.dy == 0)){
            return "not a straight line";
        }
        const TileOffset step{(leg.dx > 0) - (leg.dx < 0), (leg.dy > 0) - (leg.dy < 0)};
        for (int c = 0; c < std::abs(leg.dx + leg.dy); c++){
            place = {place.dx + step.dx, place.dy + step.dy};
            if (!grass.contains(place.dx, place.dy)){
                return "leaves the grass at " + place.to_string();
            }
            for (const RadarPatch& patch : reading.patches){
                if (patch.tile == place && !(place == to)){
                    return "walks into the patch at " + place.to_string();
                }
            }
        }
    }
    return place == to ? "" : "ends at " + place.to_string();
}


class Test_Choose : public UnitTest{
public:
    Test_Choose()
        : UnitTest("PokemonBDSP::RadarPlan - Choose")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const RadarPatch ring2 = make_patch(-2, 1);
        const RadarPatch ring3 = make_patch(3, -1);
        const RadarPatch ring4 = make_patch(4, 2);

        PatchChoice choice = choose_patch(make_reading({ring2, ring3, ring4}), FIELD, 4, 0);
        checks.equal(choice.found, true, "far patch found");
        checks.equal(choice.patch.tile.ring(), 4, "far patch");

        //  Too close, unless the option allows it.
        checks.equal(choose_patch(make_reading({ring2, ring3}), FIELD, 4, 0).found, false, "too close");
        choice = choose_patch(make_reading({ring2, ring3}), FIELD, 3, 0);
        checks.equal(choice.found && choice.patch.tile.ring() == 3, true, "ring 3 allowed");

        //  A sparkling patch goes first, however close it is.
        choice = choose_patch(make_reading({make_patch(1, 0, 2.5, true), ring4}), FIELD, 4, 0.6);
        checks.equal(choice.found && choice.patch.sparkle, true, "sparkling patch first");

        //  It shakes much harder than the patches of this chain.
        choice = choose_patch(make_reading({make_patch(4, 0, 2.0)}), FIELD, 4, 0.6);
        checks.equal(choice.found, false, "another way of shaking");
        choice = choose_patch(make_reading({make_patch(4, 0, 0.8)}), FIELD, 4, 0.6);
        checks.equal(choice.found, true, "the same way of shaking");

        //  At the edge of a big field. In a field that is too narrow for anything else, it is fine.
        choice = choose_patch(make_reading({make_patch(4, 0)}), GrassArea{10, 4, 10, 10}, 4, 0);
        checks.equal(choice.found, false, "edge of a big field");
        choice = choose_patch(make_reading({make_patch(4, 0)}), GrassArea(), 4, 0);
        checks.equal(choice.found, true, "edge of a narrow field");

        checks.equal(choose_patch(RadarReading(), FIELD, 1, 0).found, false, "nothing seen");
        return checks.errors().empty() ? UnitTestResult(true) : UnitTestResult(checks.errors());
    }
};


class Test_Routes : public UnitTest{
public:
    Test_Routes()
        : UnitTest("PokemonBDSP::RadarPlan - Routes")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        //  A straight line if nothing is in the way.
        const std::optional<WalkRoute> straight = find_route(
            make_reading({make_patch(4, 0)}), FIELD, {0, 0}, {4, 0}
        );
        checks.equal(straight && straight->size() == 1, true, "one straight line");

        //  Straight up, the player hides two tiles. A patch can be there, so walk around.
        const std::optional<WalkRoute> around = find_route(
            make_reading({make_patch(0, -4)}), FIELD, {0, 0}, {0, -4}
        );
        checks.equal(around && around->size() == 3, true, "around the hidden tiles");

        //  There is nothing to walk to behind these patches.
        checks.equal(
            find_route(
                make_reading({make_patch(1, 0), make_patch(4, 0)}), GrassArea{0, 4, 0, 0}, {0, 0}, {4, 0}
            ).has_value(), false, "no way"
        );

        std::mt19937 random(1);
        auto dice = [&](int from, int to){
            return from + (int)(random() % (uint32_t)(to - from + 1));
        };
        int found = 0;
        const int CASES = 500;
        for (int c = 0; c < CASES; c++){
            const GrassArea grass{dice(0, 6), dice(0, 6), dice(0, 6), dice(0, 6)};
            std::vector<RadarPatch> patches;
            for (int ring = 1; ring <= RADAR_REACH; ring++){
                TileOffset tile;
                do{
                    tile = {dice(-ring, ring), dice(-ring, ring)};
                }while (tile.ring() != ring);
                if (grass.contains(tile.dx, tile.dy)){
                    patches.emplace_back(make_patch(tile.dx, tile.dy, 0.4 + 0.1 * dice(0, 5)));
                }
            }
            const RadarReading reading = make_reading(patches);
            for (const RadarPatch& patch : patches){
                const std::optional<WalkRoute> route = find_route(reading, grass, {0, 0}, patch.tile);
                if (!route){
                    continue;
                }
                found++;
                const std::string error = check_route(reading, grass, {0, 0}, patch.tile, *route);
                if (!error.empty()){
                    return "To " + patch.to_string() + ": " + route_to_string(*route) + " " + error;
                }
            }
            const std::optional<Shuffle> shuffle = choose_shuffle(reading, grass, 50);
            if (shuffle){
                const WalkRoute route = shuffle->route();
                const TileOffset end = route_end(route);
                const std::string error = check_route(reading, grass, {0, 0}, end, route);
                int steps = 0;
                for (const TileOffset& leg : route){
                    steps += std::abs(leg.dx + leg.dy);
                }
                if (!error.empty() || steps < 50 || steps > 58){
                    return "Back and forth to " + shuffle->side.to_string() + ", "
                        + std::to_string(steps) + " steps: " + error;
                }
            }
        }
        if (!checks.errors().empty()){
            return checks.errors();
        }
        return found >= CASES ? UnitTestResult(true) : UnitTestResult("Only " + std::to_string(found) + " routes found.");
    }
};


class Test_WalkedShare : public UnitTest{
public:
    Test_WalkedShare()
        : UnitTest("PokemonBDSP::RadarPlan - WalkedShare")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        WalkedShare share = walked_share({{4, 0}, {0, -2}}, {3, -2});
        checks.equal(share.across, 0.75, "one step too few to the side");
        checks.equal(share.up_down, 1., "right number of steps up");
        share = walked_share({{-4, 0}, {4, 0}, {-4, 0}}, {-5, 0});
        checks.equal(share.across, 1.25, "one step too many after going back and forth");
        checks.equal(share.up_down, 0., "no steps up or down");
        checks.equal(walked_share({{4, 0}, {-4, 0}}, {0, 0}).across, 0., "ends where it began");
        checks.equal(walked_share({{1, 0}, {0, 4}, {3, 0}}, {3, 4}).across, 0., "lines of different lengths");
        return checks.errors().empty() ? UnitTestResult(true) : UnitTestResult(checks.errors());
    }
};


class Test_Shuffle : public UnitTest{
public:
    Test_Shuffle()
        : UnitTest("PokemonBDSP::RadarPlan - Shuffle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        //  At the right edge of the grass: end closer to the middle.
        std::optional<Shuffle> shuffle = choose_shuffle(make_reading({}), GrassArea{12, 0, 4, 4}, 50);
        checks.equal(shuffle.has_value(), true, "room to walk");
        checks.equal(shuffle && route_end(shuffle->route()).dx == -4, true, "ends closer to the middle");

        //  Nothing is known yet: any way through the grass will do.
        checks.equal(choose_shuffle(RadarReading(), GrassArea(), 50).has_value(), true, "nothing known");
        //  Nowhere to go.
        checks.equal(
            choose_shuffle(RadarReading(), GrassArea{0, 0, 0, 0}, 50).has_value(), false, "nowhere to go"
        );
        return checks.errors().empty() ? UnitTestResult(true) : UnitTestResult(checks.errors());
    }
};


}


void add_tests_RadarPlan(UnitTestDatabase& database){
    database.add<Test_Choose>();
    database.add<Test_Routes>();
    database.add<Test_WalkedShare>();
    database.add<Test_Shuffle>();
}


}
}
}
