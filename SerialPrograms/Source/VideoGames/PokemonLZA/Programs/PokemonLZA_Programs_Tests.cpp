/*  PokemonLZA - Programs Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The decisions of the programs, played on made-up games.
 *
 */

#include <algorithm>
#include <chrono>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Farming/PokemonLZA_FlavorPowerMatching.h"
#include "NonShinyHunting/PokemonLZA_SameRatings.h"
#include "PokemonLZA_CatchFight.h"
#include "PokemonLZA_PartySelection.h"
#include "PokemonLZA_Programs_Tests.h"
#include "PokemonLZA_RouteRunner.h"
#include "ShinyHunting/PokemonLZA_ShinyHunt_OwnRoute.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_DonutBerriesOption.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_RouteTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

class ProgramTest : public UnitTest{
public:
    using Check = UnitTestResult (*)();
    ProgramTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::Programs - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return m_check();
    }
private:
    Check m_check;
};

template <typename Type>
Type take(std::deque<Type>& queue, Type otherwise){
    if (queue.empty()){
        return otherwise;
    }
    Type ret = queue.front();
    queue.pop_front();
    return ret;
}


//
//  Routes
//

struct RouteGame{
    std::string log;
    std::vector<Milliseconds> moves;

    //  What comes next; when there is none left, all goes well.
    std::deque<bool> flights;
    std::deque<bool> flights_in_place;
    std::deque<RouteMove> cut_short;
    std::deque<bool> buttons_A;
    std::deque<bool> enters;
    bool bench_throws = false;

    RouteHooks hooks(){
        return RouteHooks{
            .fly_to = [&](Location location){
                log += "fly:" + get_location_item_from_enum(location).slug + " ";
                return take(flights, true);
            },
            .fly_in_place = [&]{
                log += "fly ";
                return take(flights_in_place, true);
            },
            .move = [&](const RouteStep&, Milliseconds duration){
                log += "move ";
                moves.emplace_back(duration);
                return take(cut_short, RouteMove{duration, std::nullopt});
            },
            .find_button_A = [&](const RouteStep&){
                log += "find ";
                return take(buttons_A, true);
            },
            .enter = [&]{
                log += "enter ";
                return take(enters, true);
            },
            .sit_on_bench = [&]{
                log += "bench ";
                if (bench_throws){
                    throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, "No bench here.");
                }
            },
            .center_camera = [&]{ log += "camera "; },
            .press = [&](RouteButton button){ log += "press:" + RouteButton_Database().find(button)->slug + " "; },
            .wait = [&](Milliseconds duration){ log += "wait:" + std::to_string(duration.count()) + " "; },
        };
    }
};

UnitTestResult route_in_order(){
    RouteGame game;
    const std::optional<RouteFailure> failure = run_route({
        {.action = RouteAction::FLY_TO, .location = Location::WILD_ZONE_11},
        {.action = RouteAction::ENTER, .y = 1, .duration = 5s},
        {.action = RouteAction::ENTER},
        {.action = RouteAction::RUN, .y = 1, .duration = 3s},
        {.action = RouteAction::WALK, .x = 1, .duration = 2s},
        {.action = RouteAction::ROLL, .x = -1, .duration = 1s},
        {.action = RouteAction::CENTER_CAMERA},
        {.action = RouteAction::PRESS_BUTTON, .button = RouteButton::ZL},
        {.action = RouteAction::WAIT, .duration = 1500ms},
        {.action = RouteAction::SIT_ON_BENCH},
        {.action = RouteAction::FLY_IN_PLACE},
    }, game.hooks());
    if (failure){
        return "Step " + std::to_string(failure->step) + " failed: " + failure->reason;
    }
    const std::string expected = "fly:" + get_location_item_from_enum(Location::WILD_ZONE_11).slug
        + " find enter enter move move move camera press:" + RouteButton_Database().find(RouteButton::ZL)->slug
        + " wait:1500 bench fly ";
    if (game.log != expected){
        return "Played " + game.log;
    }
    return game.moves == std::vector<Milliseconds>{3s, 2s, 1s};
}

UnitTestResult route_day_and_night(){
    const std::vector<RouteStep> run{{.action = RouteAction::RUN, .y = 1, .duration = 10s}};
    {
        RouteGame game;
        game.cut_short = {{4s, 13s}};
        if (run_route(run, game.hooks()) || game.moves != std::vector<Milliseconds>{10s, 6s}){
            return "The rest of the way was not finished after nightfall.";
        }
    }
    {
        RouteGame game;
        game.cut_short = {{4s, 1500ms}};
        if (run_route(run, game.hooks()) || game.moves.size() != 1){
            return "Went on after a door.";
        }
    }
    {
        //  Read wrong over and over.
        RouteGame game;
        game.cut_short = std::deque<RouteMove>(100, {0s, 13s});
        if (run_route(run, game.hooks()) || game.moves.size() != 3){
            return "A move did not end.";
        }
    }
    {
        //  At the very end of the way, and longer than it was asked for.
        RouteGame game;
        game.cut_short = {{11s, 13s}};
        if (run_route(run, game.hooks()) || game.moves.size() != 1){
            return "Went too far.";
        }
    }
    return !is_day_night_change(2s) && is_day_night_change(13s);
}

UnitTestResult route_doors(){
    const std::vector<RouteStep> stand{{.action = RouteAction::ENTER}};
    const std::vector<RouteStep> run{{.action = RouteAction::ENTER, .y = 1, .duration = 5s}};
    {
        RouteGame game;
        game.enters = {false, false, true};
        if (run_route(stand, game.hooks()) || game.log != "enter enter enter "){
            return "Lost presses: " + game.log;
        }
    }
    {
        RouteGame game;
        game.enters = std::deque<bool>(100, false);
        if (!run_route(stand, game.hooks()) || game.log != "enter enter enter "){
            return "A door that stays closed: " + game.log;
        }
    }
    {
        RouteGame game;
        game.buttons_A = {false};
        if (!run_route(run, game.hooks()) || game.log != "find "){
            return "No A button: " + game.log;
        }
    }
    return true;
}

UnitTestResult route_failures(){
    const std::vector<RouteStep> steps{
        {.action = RouteAction::WAIT, .duration = 1ms},
        {.action = RouteAction::SIT_ON_BENCH},
        {.action = RouteAction::FLY_IN_PLACE},
    };
    {
        RouteGame game;
        game.bench_throws = true;
        const std::optional<RouteFailure> failure = run_route(steps, game.hooks());
        if (!failure || failure->step != 2 || failure->reason != "No bench here." || game.log != "wait:1 bench "){
            return "An exception is not the failure of its step.";
        }
    }
    {
        RouteGame game;
        game.flights_in_place = {false};
        const std::optional<RouteFailure> failure = run_route(steps, game.hooks());
        if (!failure || failure->step != 3 || failure->reason.empty()){
            return "A flight that failed was not noticed.";
        }
    }
    return true;
}

UnitTestResult route_hunt(){
    const std::vector<RouteStep> start{{.action = RouteAction::FLY_TO, .location = Location::CENTRICO_PLAZA}};
    const std::vector<RouteStep> round{
        {.action = RouteAction::WAIT, .duration = 1ms},
        {.action = RouteAction::FLY_IN_PLACE},
    };
    const std::string to_spot = "fly:" + get_location_item_from_enum(Location::CENTRICO_PLAZA).slug + " ";

    //  The second round goes wrong: to the spot again, and on.
    RouteGame game;
    game.flights_in_place = {true, false};
    size_t rounds = 0;
    std::vector<size_t> failed_steps;
    std::optional<RouteFailure> end = run_route_hunt(start, round, game.hooks(), RouteHuntCallbacks{
        .keep_going = [&]{ return rounds < 3; },
        .round_done = [&]{ rounds++; },
        .failed = [&](const RouteFailure& failure){ failed_steps.emplace_back(failure.step); },
    });
    if (end || failed_steps != std::vector<size_t>{3}){
        return "One failure did not stay one, or has the wrong number.";
    }
    if (game.log != to_spot + "wait:1 fly wait:1 fly " + to_spot + "wait:1 fly wait:1 fly "){
        return "Played " + game.log;
    }

    //  The spot cannot be reached.
    RouteGame closed;
    closed.flights = std::deque<bool>(100, false);
    size_t failures = 0;
    end = run_route_hunt(start, round, closed.hooks(), RouteHuntCallbacks{
        .keep_going = []{ return true; },
        .round_done = []{},
        .failed = [&](const RouteFailure&){ failures++; },
    });
    if (!end || end->step != 1 || failures != MOST_ROUTE_FAILURES){
        return "Did not stop after " + std::to_string(MOST_ROUTE_FAILURES) + " failures in a row.";
    }

    //  Every other round goes wrong: not five in a row.
    RouteGame unsteady;
    for (size_t c = 0; c < 20; c++){
        unsteady.flights_in_place.emplace_back(c % 2 == 0);
    }
    rounds = 0;
    end = run_route_hunt(start, round, unsteady.hooks(), RouteHuntCallbacks{
        .keep_going = [&]{ return rounds < 10; },
        .round_done = [&]{ rounds++; },
        .failed = [](const RouteFailure&){},
    });
    if (end){
        return "Stopped on failures that were not in a row.";
    }
    return true;
}

UnitTestResult route_table(){
    const std::vector<RouteStep> steps{
        {.action = RouteAction::FLY_TO, .location = Location::WILD_ZONE_6},
        {.action = RouteAction::FLY_IN_PLACE},
        {.action = RouteAction::RUN, .x = -0.5, .y = 1, .duration = 3s},
        {.action = RouteAction::WALK, .x = 1, .duration = 2500ms},
        {.action = RouteAction::ROLL, .y = -1, .duration = 1s},
        {.action = RouteAction::ENTER},
        {.action = RouteAction::ENTER, .y = 1, .duration = 10s},
        {.action = RouteAction::SIT_ON_BENCH},
        {.action = RouteAction::CENTER_CAMERA},
        {.action = RouteAction::PRESS_BUTTON, .button = RouteButton::DPAD_LEFT},
        {.action = RouteAction::WAIT, .duration = 1234ms},
    };
    RouteTable table("");
    table.set_steps(steps);
    if (table.snapshot() != steps){
        return "The table does not give the steps that were put in it.";
    }
    RouteTable copy("");
    copy.set_steps({{.action = RouteAction::WAIT}});
    copy.load_json(table.to_json());
    if (copy.snapshot() != steps){
        return "The steps changed in a save and a load.";
    }
    table.set_steps({});
    return table.snapshot().empty();
}

UnitTestResult built_in_routes(){
    if (!built_in_route(HuntSpot::OWN_ROUTE).round.empty()){
        return "The own route is not empty.";
    }
    for (HuntSpot spot : {
        HuntSpot::CENTRICO_PLAZA, HuntSpot::WILD_ZONE_20, HuntSpot::ALPHA_CLAWITZER, HuntSpot::ALPHA_PIKACHU,
        HuntSpot::STAIRS_OR_WARP_PAD, HuntSpot::OUT_OF_VIEW,
    }){
        const std::string name = "Spot " + std::to_string((int)spot);
        const HuntRoute route = built_in_route(spot);
        if (route.round.empty()){
            return name + " has no round.";
        }

        //  What the tables make of it is the same route.
        RouteTable table("");
        table.set_steps(route.round);
        if (table.snapshot() != route.round){
            return name + " does not fit in the table.";
        }

        //  A place to fly to has to be one that the table can show.
        for (const RouteStep& step : route.start){
            if (step.action == RouteAction::FLY_TO && RouteLocation_Database().find(step.location) == nullptr){
                return name + " flies to a place that is not in the list.";
            }
        }

        RouteGame game;
        size_t rounds = 0;
        const std::optional<RouteFailure> end = run_route_hunt(route.start, route.round, game.hooks(), RouteHuntCallbacks{
            .keep_going = [&]{ return rounds < 5; },
            .round_done = [&]{ rounds++; },
            .failed = [](const RouteFailure&){},
        });
        if (end){
            return name + " failed.";
        }
    }
    return true;
}


//
//  Fights
//

//  A wild Pokemon that goes down after some hits, and gets up again after a ball
//  that failed.
struct FightGame{
    bool begins = true;
    size_t hits_to_down = 3;
    size_t hits_after_ball = 1;
    size_t balls_to_catch = 1;

    //  Attacks that find nothing to lock on to while it still stands.
    std::deque<bool> locks;
    std::deque<FightScreen> looks;
    size_t patience = 1000;
    //  With this many that can fight and nobody out, they have to be sent out.
    std::optional<size_t> team;
    //  Each has this many attacks before it is down.
    size_t attacks_each = 2;
    //  So often it gets up again after a ball that the battle seemed to end with.
    size_t more_phases = 0;
    bool over = false;

    size_t hits = 0;
    size_t attacks = 0;
    size_t balls = 0;
    size_t waits = 0;

    FightEnd play(size_t misses_before_ball){
        size_t left = hits_to_down;
        size_t stands = 0;
        CatchFightHooks hooks{
            .wait_for_battle = [&]{ return begins; },
            .look = [&]{ return over ? FightScreen::OVERWORLD : take(looks, FightScreen::BATTLE); },
            .attack = [&]{
                attacks++;
                if (left == 0 || (team && stands == 0) || !take(locks, true)){
                    return false;
                }
                stands -= team.has_value();
                left--;
                hits++;
                return true;
            },
            .throw_ball = [&]{ balls++; },
            .look_after_ball = [&]{
                if (left == 0 && more_phases > 0){
                    more_phases--;
                    left = hits_to_down;
                    return FightScreen::OVERWORLD;
                }
                if ((left == 0 && balls >= balls_to_catch) || is_lost(stands)){
                    over = true;
                    return FightScreen::OVERWORLD;
                }
                if (left == 0){
                    left = hits_after_ball;
                }
                return FightScreen::BATTLE;
            },
            .wait_a_moment = [&]{ waits++; },
            .time_is_up = [&]{ return patience-- == 0; },
        };
        if (team){
            hooks.send_next = [&]{
                if (stands == 0 && *team > 0){
                    --*team;
                    stands = attacks_each;
                }
            };
            hooks.lost = [&](bool){ return is_lost(stands); };
        }
        return fight_and_catch(hooks, misses_before_ball);
    }

    bool is_lost(size_t stands) const{
        return team && *team == 0 && stands == 0;
    }
};

UnitTestResult fight_first_ball(){
    FightGame game;
    const FightEnd end = game.play(1);
    return end == FightEnd::AFTER_BALL && game.hits == 3 && game.balls == 1;
}
UnitTestResult fight_third_ball(){
    FightGame game;
    game.balls_to_catch = 3;
    const FightEnd end = game.play(1);
    return end == FightEnd::AFTER_BALL && game.balls == 3 && game.hits == 5;
}
UnitTestResult fight_misses(){
    //  Out of sight twice, once for two attacks in a row.
    FightGame game;
    game.locks = {true, false, true, false, false, true};
    if (game.play(3) != FightEnd::AFTER_BALL || game.balls != 1){
        return "Threw " + std::to_string(game.balls) + " balls with three misses before each.";
    }
    FightGame hasty;
    hasty.locks = {true, false, true, false, false, true};
    if (hasty.play(1) != FightEnd::AFTER_BALL || hasty.balls != 4){
        return "Threw " + std::to_string(hasty.balls) + " balls with one miss before each.";
    }
    return true;
}
UnitTestResult fight_between_phases(){
    //  Gone once and back: another phase. Gone twice in a row: over.
    FightGame game;
    game.looks = {FightScreen::BATTLE, FightScreen::OVERWORLD, FightScreen::BATTLE, FightScreen::OVERWORLD};
    if (game.play(1) != FightEnd::AFTER_BALL || game.waits != 2){
        return "Took a pause between two phases for the end.";
    }
    FightGame lost;
    lost.looks = {FightScreen::BATTLE, FightScreen::OVERWORLD, FightScreen::OVERWORLD};
    return lost.play(1) == FightEnd::LOST && lost.balls == 0 && lost.hits == 1;
}
UnitTestResult fight_whole_team(){
    FightGame game;
    game.team = 3;
    game.hits_to_down = 5;
    if (const FightEnd end = game.play(2); end != FightEnd::AFTER_BALL || game.hits != 5){
        return std::string("With three that fight: ") + to_string(end) + ", hits " + std::to_string(game.hits);
    }
    //  Too few of them: the battle ends after a ball all the same.
    FightGame lost;
    lost.team = 2;
    lost.hits_to_down = 5;
    if (const FightEnd end = lost.play(2); end != FightEnd::LOST){
        return std::string("With two that fight: ") + to_string(end);
    }
    //  A ball while it only changes its form.
    FightGame phases;
    phases.team = 6;
    phases.more_phases = 2;
    if (const FightEnd end = phases.play(2); end != FightEnd::AFTER_BALL || phases.hits != 9){
        return std::string("With three phases: ") + to_string(end) + ", hits " + std::to_string(phases.hits);
    }
    FightGame gone;
    gone.team = 3;
    gone.looks = {FightScreen::BATTLE, FightScreen::BATTLE, FightScreen::OVERWORLD, FightScreen::OVERWORLD};
    return gone.play(2) == FightEnd::GONE;
}
UnitTestResult fight_other_ends(){
    FightGame nobody;
    nobody.begins = false;
    if (nobody.play(1) != FightEnd::NEVER_BEGAN || nobody.attacks != 0){
        return "Fought without a battle.";
    }
    FightGame stuck;
    stuck.looks = {FightScreen::BATTLE, FightScreen::NOTHING};
    if (stuck.play(1) != FightEnd::STUCK){
        return "Did not notice an unknown screen.";
    }
    FightGame tough;
    tough.hits_to_down = 1000000;
    tough.patience = 50;
    return tough.play(1) == FightEnd::TIME_UP && tough.attacks == 50;
}


//
//  Ratings
//

UnitTestResult same_ratings(){
    IvJudgeReader::Results best;
    if (!nothing_was_read(best)){
        return "Read something in nothing.";
    }
    best.hp = best.attack = best.defense = best.spatk = best.spdef = best.speed = IvJudgeValue::Best;
    IvJudgeReader::Results other = best;
    other.speed = IvJudgeValue::NoGood;
    IvJudgeReader::Results half = best;
    half.hp = IvJudgeValue::UnableToDetect;
    if (nothing_was_read(best) || nothing_was_read(half)){
        return "Read nothing in something.";
    }

    const auto count = [](const std::vector<IvJudgeReader::Results>& catches) -> size_t{
        SameRatings same;
        for (size_t c = 0; c < catches.size(); c++){
            if (same.add(catches[c])){
                return c + 1;
            }
        }
        return 0;
    };
    if (count({best, best, best, best}) != 4){
        return "Four alike were not noticed.";
    }
    if (count({best, best, best, other, best, best, best}) != 0){
        return "Another one in between did not count.";
    }
    if (count({half, half, half, half, half, half}) != 0){
        return "Took ratings that could not be read for the same ones.";
    }
    return count({other, best, best, best, best}) == 5;
}


//
//  Donuts and the party
//

std::vector<std::string> powers_in_game(){
    const JsonValue json = load_json_file(RESOURCE_PATH() + "PokemonLZA/Donuts/flavor_powers.json");
    std::vector<std::string> ret;
    for (const auto& item : json.to_object_throw().get_object_throw("eng")){
        ret.emplace_back(item.first);
    }
    return ret;
}

UnitTestResult donut_options_exist(){
    const std::vector<std::string> powers = powers_in_game();
    for (int c = 0; c <= (int)Flavor_Powers::spdef; c++){
        for (Power_Level level : {
            Power_Level::any, Power_Level::one, Power_Level::two, Power_Level::three,
            Power_Level::one_two, Power_Level::two_three,
        }){
            const std::string wanted = flavor_power_string((Flavor_Powers)c, level);
            if (std::none_of(powers.begin(), powers.end(), [&](const std::string& power){
                return flavor_power_matches(wanted, power, AllTypesRule::ONLY_ITSELF);
            })){
                return "No donut can have " + wanted + ".";
            }
        }
    }

    //  And the other way round: a power with its level is one power of the game.
    for (const Flavor_Powers power : {
        Flavor_Powers::megacharge, Flavor_Powers::megaconserve, Flavor_Powers::sparkling_all,
        Flavor_Powers::catching_all, Flavor_Powers::atk, Flavor_Powers::spatk, Flavor_Powers::def, Flavor_Powers::spdef,
    }){
        const std::string wanted = flavor_power_string(power, Power_Level::three);
        const auto matches = std::count_if(powers.begin(), powers.end(), [&](const std::string& found){
            return flavor_power_matches(wanted, found, AllTypesRule::ONLY_ITSELF);
        });
        if (matches != 1){
            return wanted + " is " + std::to_string(matches) + " powers of the game.";
        }
    }
    return true;
}

UnitTestResult donut_powers(){
    const std::vector<std::string> donut{
        "sparkling-power-all-types-3", "humungo-power-2", "catching-power-fire-1",
    };
    const auto has = [&](Flavor_Powers power, Power_Level level){
        return donut_has_powers(donut, {flavor_power_string(power, level)});
    };
    if (!has(Flavor_Powers::sparkling_all, Power_Level::three) || !has(Flavor_Powers::sparkling_ghost, Power_Level::three)){
        return "All Types does not count as each type.";
    }
    if (has(Flavor_Powers::sparkling_ghost, Power_Level::two) || has(Flavor_Powers::catching_water, Power_Level::any)){
        return "Took a donut with other powers.";
    }
    if (!has(Flavor_Powers::humungo, Power_Level::one_two) || !has(Flavor_Powers::humungo, Power_Level::two_three)
        || has(Flavor_Powers::humungo, Power_Level::three)
    ){
        return "Read a level wrong.";
    }
    if (!donut_has_powers(donut, {"any-power-any", "humungo-power-any", "catching-power-any-any"})
        || donut_has_powers(donut, {"humungo-power-any", "teensy-power-any"})
    ){
        return "Read a row of the table wrong.";
    }

    //  Not wanted.
    if (find_unwanted_power(donut, {}) != "" || find_unwanted_power({}, {"humungo-power-any"}) != ""){
        return "Refused a donut for nothing.";
    }
    if (find_unwanted_power(donut, {"teensy-power-any", "catching-power-any-any"}) != "catching-power-fire-1"){
        return "Did not find the power that is not wanted.";
    }
    if (find_unwanted_power(donut, {"sparkling-power-ghost-3"}) != ""){
        return "Took All Types for the one type that is not wanted.";
    }
    return find_unwanted_power(donut, {"sparkling-power-all-types-23"}) == "sparkling-power-all-types-3";
}

UnitTestResult first_of_party(){
    struct Party{
        std::optional<uint8_t> at;
        size_t dropped = 0;     //  of the presses, from the first
        size_t presses = 0;

        bool play(){
            return select_first_in_party(PartySelectionHooks{
                .selected = [this]{ return at; },
                .press_left = [this]{
                    presses++;
                    if (presses > dropped && *at > 0){
                        --*at;
                    }
                },
            });
        }
    };
    Party there{.at = 0};
    if (!there.play() || there.presses != 0){
        return "Pressed with the left one up already.";
    }
    Party last{.at = 5};
    if (!last.play() || last.presses != 5){
        return "From the right one: " + std::to_string(last.presses) + " presses.";
    }
    Party dropped{.at = 4, .dropped = 3};
    if (!dropped.play() || dropped.presses != 7){
        return "With dropped presses: " + std::to_string(dropped.presses) + " presses.";
    }
    Party hidden;
    if (hidden.play() || hidden.presses != 0){
        return "Pressed without a party.";
    }
    Party frozen{.at = 2, .dropped = 1000};
    return !frozen.play() && frozen.presses == 10;
}

}  // namespace


void add_tests_Programs(UnitTestDatabase& database){
    database.add<ProgramTest>("route: every kind of step, in order", route_in_order);
    database.add<ProgramTest>("route: nightfall on the way", route_day_and_night);
    database.add<ProgramTest>("route: doors, stairs and warp pads", route_doors);
    database.add<ProgramTest>("route: the step that failed", route_failures);
    database.add<ProgramTest>("route: round and round", route_hunt);
    database.add<ProgramTest>("route: table, save and load", route_table);
    database.add<ProgramTest>("route: the built-in spots", built_in_routes);
    database.add<ProgramTest>("catch: with the first ball", fight_first_ball);
    database.add<ProgramTest>("catch: with the third ball", fight_third_ball);
    database.add<ProgramTest>("catch: out of sight", fight_misses);
    database.add<ProgramTest>("catch: between two phases", fight_between_phases);
    database.add<ProgramTest>("catch: the other ends of a fight", fight_other_ends);
    database.add<ProgramTest>("catch: with the whole team", fight_whole_team);
    database.add<ProgramTest>("stats: the same Pokemon every time", same_ratings);
    database.add<ProgramTest>("donuts: every option is a power of the game", donut_options_exist);
    database.add<ProgramTest>("donuts: wanted and unwanted powers", donut_powers);
    database.add<ProgramTest>("party: the left one first", first_of_party);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
