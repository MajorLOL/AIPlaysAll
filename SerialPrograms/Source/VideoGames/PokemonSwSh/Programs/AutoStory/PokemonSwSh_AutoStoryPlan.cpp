/*  PokemonSwSh AutoStory: the checkpoints of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h"
#include "PokemonSwSh_AutoStoryBike.h"
#include "PokemonSwSh_AutoStoryBoxes.h"
#include "PokemonSwSh_AutoStoryExplore.h"
#include "PokemonSwSh_AutoStoryGyms.h"
#include "PokemonSwSh_AutoStoryJourney.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStoryTraining.h"
#include "PokemonSwSh_AutoStoryTravel.h"
#include "PokemonSwSh_AutoStoryWild.h"
#include "PokemonSwSh_AutoStoryWooloo.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{

const char* const NEW_GAME_ACTION = "new_game";
//  From this checkpoint on the player's own strong Pokemon leads, with moves
//  that nobody knows here.
const char* const FIRST_WITH_OWN_LEAD = "02.01";
//  Up to this one the battles are known to be won by pressing one move.
const char* const LAST_WON_BY_PRESSING = "08.04";

using Play = std::function<StoryResult(SwShStoryBackend& backend)>;

Pokemon::StoryStepRun bound(const SwShStoryHooks& hooks, Play play){
    return [&hooks, play = std::move(play)](Pokemon::StoryBackend&, Pokemon::RunState&) -> StoryResult{
        if (hooks.backend == nullptr){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The story was only loaded to list it.");
        }
        return play(*hooks.backend);
    };
}

//  A step without args.
Pokemon::StoryActionParser plain(const SwShStoryHooks& hooks, Play play){
    return [&hooks, play = std::move(play)](const JsonObject& args){
        Pokemon::reject_unknown_keys(args, {});
        return bound(hooks, play);
    };
}

//  A step with args: "read" turns them into the step.
Pokemon::StoryActionParser with_args(const SwShStoryHooks& hooks, std::function<Play(const JsonObject& args)> read){
    return [&hooks, read = std::move(read)](const JsonObject& args){
        return bound(hooks, read(args));
    };
}


//
//  Args
//

bool has(const JsonObject& args, const char* key){
    return args.get_value(key) != nullptr;
}

int64_t read_integer(const JsonValue& value, const char* what, int64_t min, int64_t max){
    const int64_t ret = value.to_integer_throw();
    if (ret < min || ret > max){
        throw ParseException(std::format("{} goes from {} to {}, not {}", what, min, max, ret));
    }
    return ret;
}
size_t read_size(const JsonObject& args, const char* key, int64_t min, int64_t max){
    return (size_t)read_integer(args.get_value_throw(key), key, min, max);
}

constexpr int64_t MAX_MS = 60 * 60 * 1000;

Milliseconds read_ms(const JsonObject& args, const char* key, Milliseconds missing){
    return has(args, key) ? Milliseconds(read_integer(args.get_value_throw(key), key, 0, MAX_MS)) : missing;
}
bool read_flag(const JsonObject& args, const char* key, bool missing){
    return has(args, key) ? args.get_boolean_throw(key) : missing;
}

double read_heading(const JsonValue& value){
    const double ret = value.to_double_throw();
    if (!(ret >= 0 && ret < 360)){
        throw ParseException("a direction goes from 0 to 359 degrees");
    }
    return ret;
}
std::vector<double> read_headings(const JsonObject& args, const char* key){
    std::vector<double> ret;
    for (const JsonValue& value : args.get_array_throw(key)){
        ret.emplace_back(read_heading(value));
    }
    if (ret.empty()){
        throw ParseException(std::format("\"{}\" needs a direction", key));
    }
    return ret;
}

//  "": the step has no way around its failures.
std::string read_or_skip_to(const JsonObject& args){
    return has(args, "or_skip_to") ? args.get_string_throw("or_skip_to") : std::string();
}

StoryWalkLeg read_leg(const JsonValue& value){
    const JsonArray& leg = value.to_array_throw();
    if (leg.size() != 2){
        throw ParseException("a leg is [degrees, milliseconds]");
    }
    return StoryWalkLeg{
        .degrees = read_heading(leg[0]),
        .duration = Milliseconds(read_integer(leg[1], "the time of a leg", 1, MAX_MS)),
    };
}

//  "first" in the first try. After a lost battle a Dynamax at once, and then the
//  other style.
void start_with_style(StoryBattlePlan& plan, StoryBattleStyle first){
    const size_t way = plan.lost % 3;
    const bool choose = way == 1 || (first == StoryBattleStyle::CHOOSE) == (way == 0);
    plan.style = choose ? StoryBattleStyle::CHOOSE : StoryBattleStyle::PRESS;
    plan.dynamax_at_once = way == 1;
}

StoryMash read_mash(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"b_after_a", "may_lose", "timeout_ms"});
    StoryMash ret;
    ret.with_b = read_flag(args, "b_after_a", ret.with_b);
    ret.may_lose = read_flag(args, "may_lose", ret.may_lose);
    ret.timeout = read_ms(args, "timeout_ms", ret.timeout);
    return ret;
}

StoryWalkEnd read_walk_end(const std::string& name){
    if (name == "done"){
        return StoryWalkEnd::DONE;
    }
    if (name == "wall"){
        return StoryWalkEnd::WALL;
    }
    if (name == "dialog"){
        return StoryWalkEnd::DIALOG;
    }
    if (name == "fade_black"){
        return StoryWalkEnd::FADE_BLACK;
    }
    if (name == "fade_white"){
        return StoryWalkEnd::FADE_WHITE;
    }
    if (name == "area"){
        return StoryWalkEnd::AREA;
    }
    throw ParseException(std::format("unknown end of a walk: \"{}\"", name));
}

StoryTaxiStop read_taxi_stop(const JsonObject& args, const char* key){
    const std::string& name = args.get_string_throw(key);
    const std::optional<StoryTaxiStop> ret = story_taxi_stop(name);
    if (!ret){
        throw ParseException(std::format("the taxi does not know \"{}\"", name));
    }
    return *ret;
}

StoryGrass read_grass(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"enter", "sweep", "battles", "max_legs", "catch"});
    StoryGrass ret;
    ret.enter = read_leg(args.get_value_throw("enter"));
    if (has(args, "sweep")){
        ret.sweep = read_headings(args, "sweep");
    }
    ret.battles = read_size(args, "battles", 1, 100);
    ret.max_legs = read_size(args, "max_legs", 1, 1000);
    ret.catch_them = read_flag(args, "catch", false);
    return ret;
}

StoryDeposit read_deposit(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"party_rows", "first_column"});
    StoryDeposit ret;
    for (const JsonValue& value : args.get_array_throw("party_rows")){
        const size_t row = (size_t)read_integer(value, "a row of the party", 0, 4);
        if (!ret.party_rows.empty() && row <= ret.party_rows.back()){
            throw ParseException("the rows of the party go from the top to the bottom");
        }
        ret.party_rows.emplace_back(row);
    }
    if (has(args, "first_column")){
        ret.first_column = read_size(args, "first_column", 0, 5);
    }
    if (ret.party_rows.empty() || ret.party_rows.size() > 5 || ret.first_column + ret.party_rows.size() > 6){
        throw ParseException("this party does not fit in the columns of the box");
    }
    return ret;
}

StoryWithdrawal read_withdrawal(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"box_slots", "party_size"});
    StoryWithdrawal ret;
    for (const JsonValue& value : args.get_array_throw("box_slots")){
        const JsonArray& slot = value.to_array_throw();
        if (slot.size() != 2){
            throw ParseException("a slot of the box is [column, row]");
        }
        ret.slots.emplace_back(StoryBoxSlot{
            .column = (size_t)read_integer(slot[0], "a column of the box", 0, 5),
            .row = (size_t)read_integer(slot[1], "a row of the box", 0, 4),
        });
    }
    ret.party_size = read_size(args, "party_size", 1, 5);
    if (ret.slots.empty() || ret.party_size + ret.slots.size() > 6){
        throw ParseException("the party does not have room for these");
    }
    return ret;
}

StorySwitch read_switch(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"heading", "step_ms", "tries"});
    return StorySwitch{
        .heading = read_heading(args.get_value_throw("heading")),
        .step = Milliseconds(read_size(args, "step_ms", 1, 2000)),
        .tries = read_size(args, "tries", 1, 20),
    };
}

bool read_clockwise(const std::string& name){
    if (name != "clockwise" && name != "anticlockwise"){
        throw ParseException(std::format("a cup turns clockwise or anticlockwise, not \"{}\"", name));
    }
    return name == "clockwise";
}
StorySpin read_spin(const JsonValue& value){
    const JsonArray& spin = value.to_array_throw();
    if (spin.size() != 2){
        throw ParseException("a spin is [\"clockwise\" or \"anticlockwise\", rounds]");
    }
    return StorySpin{
        .clockwise = read_clockwise(spin[0].to_string_throw()),
        .rounds = (size_t)read_integer(spin[1], "the rounds of a cup", 1, 100),
    };
}
StoryCupRide read_ride(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"pattern", "right_lane", "settle_ms", "timeout_ms"});
    StoryCupRide ret;
    for (const JsonValue& value : args.get_array_throw("pattern")){
        ret.pattern.emplace_back(read_spin(value));
    }
    if (ret.pattern.empty()){
        throw ParseException("a ride needs a spin");
    }
    if (has(args, "right_lane")){
        ret.right_lane = read_spin(args.get_value_throw("right_lane"));
    }
    ret.settle = read_ms(args, "settle_ms", ret.settle);
    ret.timeout = read_ms(args, "timeout_ms", ret.timeout);
    return ret;
}


//
//  Steps
//

void add_walks(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    for (const bool clear_battles : {false, true}){
        actions[clear_battles ? "walk_clearing_battles" : "walk"] = with_args(hooks, [=](const JsonObject& args) -> Play{
            return [walk = read_story_walk(args, clear_battles)](SwShStoryBackend& backend){
                return walk_story(backend, walk);
            };
        });
    }
    actions["turn_camera"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"degrees"});
        const double degrees = args.get_double_throw("degrees");
        if (degrees == 0 || !(std::abs(degrees) <= 180)){
            throw ParseException("the camera turns by at most 180 degrees, to the right or (less than 0) to the left");
        }
        return [=](SwShStoryBackend& backend){ return turn_story_camera(backend, degrees); };
    });
    actions["toggle_bike"] = plain(hooks, toggle_story_bike);
    actions["get_on_bike"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"toward"});
        const double toward = read_heading(args.get_value_throw("toward"));
        return [=](SwShStoryBackend& backend){ return get_on_story_bike(backend, toward); };
    });
}

void add_talks(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    actions["talk"] = plain(hooks, [](SwShStoryBackend& backend){ return talk_story(backend, StoryTalk{}); });
    actions["talk_until_battle"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"faces"});
        StoryTalk talk{.mash = {.until_battle = true}};
        if (has(args, "faces")){
            talk.faces = read_headings(args, "faces");
        }
        return [=](SwShStoryBackend& backend){ return talk_story(backend, talk); };
    });
    actions["await_battle"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"start_timeout_ms"});
        StoryTalk talk{.wait_for_them = true, .mash = {.until_battle = true}};
        talk.start_timeout = read_ms(args, "start_timeout_ms", talk.start_timeout);
        return [=](SwShStoryBackend& backend){ return talk_story(backend, talk); };
    });
    actions["mash_until_overworld"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [mash = read_mash(args)](SwShStoryBackend& backend){ return mash_story(backend, mash); };
    });
    actions["note_goal"] = plain(hooks, [](SwShStoryBackend& backend) -> StoryResult{
        backend.noted_goal = look_at_story_goal(backend);
        return std::nullopt;
    });
    actions["expect_new_goal"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"what"});
        return [what = args.get_string_throw("what")](SwShStoryBackend& backend){
            return expect_new_story_goal(backend, backend.noted_goal, what);
        };
    });
    //  For a scene that goes on into a battle or not. If it did, the steps before
    //  the next one with this action are left out: they only lead to the battle.
    actions["skip_if_battled"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"to"});
        return [to = args.get_string_throw("to")](SwShStoryBackend& backend) -> StoryResult{
            if (backend.battle_end == StoryBattleEnd::NO_BATTLE){
                return std::nullopt;
            }
            if (backend.battle_end != StoryBattleEnd::WON){
                //  The goal that the steps after this one look at can have changed before
                //  the battle already.
                return Pokemon::StoryFailure{
                    .code = "battle_not_won", .detail = "nothing on the screen said that the battle was won"
                };
            }
            return Pokemon::StoryFailure{
                .code = "already_battled",
                .detail = "the scene went on into the battle by itself",
                .resume_at_action = to,
            };
        };
    });
    actions["battle_style"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"style"});
        const std::string& style = args.get_string_throw("style");
        if (style != "press" && style != "choose"){
            throw ParseException(std::format("a battle is fought with \"press\" or \"choose\", not \"{}\"", style));
        }
        return [choose = style == "choose"](SwShStoryBackend& backend) -> StoryResult{
            StoryBattlePlan& plan = backend.battle_plan;
            if (choose){
                start_with_style(plan, StoryBattleStyle::CHOOSE);
                return std::nullopt;
            }
            //  It stays with pressing, such as for a double battle: after a lost one it
            //  starts with another move.
            plan.style = StoryBattleStyle::PRESS;
            plan.dynamax_at_once = false;
            if (plan.change_move){
                plan.move = plan.lost % BATTLE_MOVES;
            }
            return std::nullopt;
        };
    });
    actions["choose_move"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"move"});
        const size_t move = read_size(args, "move", 1, 4) - 1;
        return [=](SwShStoryBackend& backend) -> StoryResult{
            backend.battle_plan = StoryBattlePlan{.move = move, .change_move = false};
            return std::nullopt;
        };
    });
}

//  For the places that nobody has a route for.
void add_places(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    actions["explore"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [explore = read_story_explore(args)](SwShStoryBackend& backend){ return explore_story(backend, explore); };
    });
    actions["expect_place"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"place"});
        const std::string place = args.get_string_throw("place");
        if (!is_story_place(place)){
            throw ParseException(std::format("the game has no place \"{}\"", place));
        }
        return [place](SwShStoryBackend& backend){
            return expect_story_place(backend, place);
        };
    });
    actions["heal_at_center"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"or_skip_to"});
        return [to = read_or_skip_to(args)](SwShStoryBackend& backend){
            return or_skip_story(heal_at_story_center(backend), to);
        };
    });
    actions["fly_to"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"place", "stop", "or_skip_to"});
        const size_t stop = has(args, "stop") ? read_size(args, "stop", 1, 4) : 1;
        const std::string place = args.get_string_throw("place");
        if (!story_taxi_goes_to(place, stop)){
            throw ParseException(std::format("no taxi place {} of \"{}\" is known", stop, place));
        }
        return [place, stop, to = read_or_skip_to(args)](SwShStoryBackend& backend){
            return or_skip_story(fly_story_taxi_to(backend, place, stop), to);
        };
    });
    actions["watch_credits"] = plain(hooks, watch_story_credits);
    actions["max_lair_catch"] = with_args(hooks, [&hooks](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"want", "max_adventures", "before"});
        StoryLairCatch lair;
        lair.want = read_size(args, "want", 1, 4);
        lair.max_adventures = read_size(args, "max_adventures", 1, 100);
        lair.before = has(args, "before") ? read_size(args, "before", 0, 5) : 0;
        return [&hooks, lair](SwShStoryBackend& backend) -> StoryResult{
            if (!hooks.max_lair){
                throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No way to play Dynamax Adventures.");
            }
            return hooks.max_lair(backend, lair);
        };
    });
    actions["order_party"] = plain(hooks, order_story_lair_party);
    actions["leave_max_lair"] = plain(hooks, leave_max_lair);
}

//  Ways with scenes that nobody counted.
void add_journeys(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    actions["go_on"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [way = read_story_go_on(args)](SwShStoryBackend& backend){
            return go_on_story(backend, way, story_guide(backend));
        };
    });
    actions["explore_to_place"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [search = read_story_place_search(args)](SwShStoryBackend& backend){
            return search_story_place(backend, search, story_guide(backend));
        };
    });
    for (const bool there : {true, false}){
        actions[there ? "skip_if_in" : "skip_unless_in"] = with_args(hooks, [there](const JsonObject& args) -> Play{
            Pokemon::reject_unknown_keys(args, {"place", "to"});
            return [there, place = args.get_string_throw("place"), to = args.get_string_throw("to")](SwShStoryBackend& backend){
                return skip_by_story_place(place, there, to, story_guide(backend));
            };
        });
    }
}

void add_wild(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    actions["catch_wild"] = plain(hooks, catch_story_pokemon);
    actions["grass_battles"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [grass = read_grass(args)](SwShStoryBackend& backend){ return battle_in_grass(backend, grass); };
    });
    actions["train_in_grass"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"level", "enter", "sweep", "max_battles", "or_skip_to"});
        StoryTraining training;
        training.level = read_size(args, "level", 2, 100);
        training.max_battles = read_size(args, "max_battles", 1, 200);
        training.grass.enter = read_leg(args.get_value_throw("enter"));
        if (has(args, "sweep")){
            training.grass.sweep = read_headings(args, "sweep");
        }
        return [training, to = read_or_skip_to(args)](SwShStoryBackend& backend){
            return or_skip_story(train_in_story_grass(backend, training), to);
        };
    });
    actions["skip_if_level"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"level", "to"});
        const size_t level = read_size(args, "level", 2, 100);
        return [level, to = args.get_string_throw("to")](SwShStoryBackend& backend){
            return skip_if_story_level(backend, level, to);
        };
    });
    actions["skip_if_hp_full"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"to"});
        return [to = args.get_string_throw("to")](SwShStoryBackend& backend){
            return skip_if_story_hp_full(backend, to);
        };
    });
    actions["walk_at_onix"] = plain(hooks, [](SwShStoryBackend& backend){
        return walk_at_onix(backend, [&]{ return backend.look(find_story_onix); });
    });
    actions["deposit_party"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [deposit = read_deposit(args)](SwShStoryBackend& backend){ return deposit_story_party(backend, deposit); };
    });
    actions["withdraw_party"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [withdrawal = read_withdrawal(args)](SwShStoryBackend& backend){
            return withdraw_story_party(backend, withdrawal);
        };
    });
}

void add_travel(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    actions["board_crown_tundra"] = plain(hooks, [](SwShStoryBackend& backend){
        return board_crown_tundra_train(backend, [&]{ return backend.look(read_station_menu); });
    });
    actions["board_wild_area"] = plain(hooks, [](SwShStoryBackend& backend){
        return board_wild_area_train(backend, [&]{ return backend.look(read_station_menu); });
    });
    actions["hear_max_lair_explanation"] = plain(hooks, [](SwShStoryBackend& backend){
        return hear_max_lair_explanation(backend, [&]{ return backend.look(story_yes_highlighted); });
    });
    actions["aim_camera_at_station"] = plain(hooks, [](SwShStoryBackend& backend){
        return aim_camera_at_station(backend, [&]{ return backend.look(find_station_clock); });
    });
    actions["enter_uniform_number"] = plain(hooks, [](SwShStoryBackend& backend){
        return enter_uniform_number(backend, [&]{ return backend.look(uniform_number_can_be_confirmed); });
    });
    actions["fly_taxi"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"from", "to"});
        return [from = read_taxi_stop(args, "from"), to = read_taxi_stop(args, "to")](SwShStoryBackend& backend){
            return fly_story_taxi(backend, from, to);
        };
    });
}

void add_gyms(Pokemon::StoryActions& actions, const SwShStoryHooks& hooks){
    actions["herd_wooloo"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"east_side"});
        return [east_side = read_flag(args, "east_side", false)](SwShStoryBackend& backend){
            const StoryHerdEyes eyes{
                .pen = [&]{ return backend.look(read_story_pen); },
                .board = [&]{ return backend.look(read_wooloo_board); },
            };
            return herd_story_wooloo(backend, eyes, east_side);
        };
    });
    actions["press_switch"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [target = read_switch(args)](SwShStoryBackend& backend){ return press_story_switch(backend, target); };
    });
    actions["open_door"] = plain(hooks, open_story_door);
    actions["spin_cup"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"direction", "rounds", "settle_ms"});
        const StorySpin spin{
            .clockwise = read_clockwise(args.get_string_throw("direction")),
            .rounds = read_size(args, "rounds", 1, 100),
        };
        return [spin, settle = read_ms(args, "settle_ms", 2500ms)](SwShStoryBackend& backend){
            return spin_story_cup(backend, spin, settle);
        };
    });
    actions["ride_cup"] = with_args(hooks, [](const JsonObject& args) -> Play{
        return [ride = read_ride(args)](SwShStoryBackend& backend){
            return ride_story_cup(backend, ride, [&]{ return backend.look(cup_in_right_lane); });
        };
    });
    actions["gym_leader_battle"] = with_args(hooks, [](const JsonObject& args) -> Play{
        Pokemon::reject_unknown_keys(args, {"timeout_ms"});
        return [timeout = read_ms(args, "timeout_ms", 15min)](SwShStoryBackend& backend){
            return beat_gym_leader(backend, timeout);
        };
    });
}

//  A battle that does not end is no better than a lost one. A scene that does not
//  end says nothing about how to fight.
bool is_lost_battle(const StoryResult& result, StoryBattleEnd last){
    return result && (
        result->code == "battle_lost" || result->code == "battle_not_won" ||
        (result->code == "mash_timeout" && last != StoryBattleEnd::NO_BATTLE)
    );
}

//  A battle that the story may lose only shows afterwards: in the goal, or in where
//  the player is.
bool is_lost_battle_before(const StoryResult& result, bool maybe_lost){
    return maybe_lost && result && (result->code == "same_goal" || result->code == "wrong_place");
}

//  What a step says when the door before it was not the right one.
bool is_wrong_door(const StoryResult& result, const SwShStoryBackend& backend){
    if (!result || backend.battle_end == StoryBattleEnd::LOST){
        return false;
    }
    if (result->code == "same_goal"){
        //  The goal says nothing about which door it was: the last one can be the way
        //  out after a scene that was missed. Nor is a house wrong that had a battle.
        return backend.unsure_doors == 1 && backend.battle_end == StoryBattleEnd::NO_BATTLE;
    }
    //  No leader comes behind a fall that was taken for the end of a field.
    return result->code == "wrong_place" || result->code == "no_nurse" || result->code == "talk_no_text" ||
        result->code == "not_healed" || result->code == "battle_not_started";
}

//  Each checkpoint can be the first one of a run, so none counts on the battles
//  of the one before it. What it lost itself does count: the same battle again in
//  the same way can only be lost again.
void start_with_battle_plan(Pokemon::StoryCheckpoint& checkpoint, const SwShStoryHooks& hooks){
    for (size_t c = 0; c < checkpoint.steps.size(); c++){
        Pokemon::StoryStep& step = checkpoint.steps[c];
        step.run = [&hooks, id = checkpoint.id, first = c == 0, run = std::move(step.run)](
            Pokemon::StoryBackend& backend, Pokemon::RunState& state
        ) mutable -> StoryResult{
            if (hooks.backend == nullptr){
                return run(backend, state);
            }
            SwShStoryBackend& game = *hooks.backend;
            if (first){
                game.battle_plan = story_battle_plan(id, game.battles_lost[id]);
                game.battle_end = StoryBattleEnd::NO_BATTLE;
                game.maybe_lost = false;
                game.unread_battles = 0;
                game.last_door = {};
                game.unsure_doors = 0;
                if (game.last_checkpoint != id){
                    game.last_checkpoint = id;
                    if (!game.last_taxi_bad){
                        game.last_taxi.clear();
                    }
                }
            }
            const std::string door_before = game.last_door.id;
            StoryResult result = run(backend, state);
            if (game.last_door.id.empty()){
                game.unsure_doors = 0;
            }else if (game.last_door.id != door_before){
                game.unsure_doors++;
            }
            if (is_lost_battle(result, game.battle_end) || is_lost_battle_before(result, game.maybe_lost)){
                game.battles_lost[id]++;
            }
            if (is_wrong_door(result, game) && remember_wrong_story_door(game)){
                result->learned = true;
            }
            return result;
        };
    }
}

}   //  namespace


StoryBattlePlan story_battle_plan(const std::string& checkpoint_id, size_t lost){
    StoryBattlePlan ret;
    ret.lost = lost;
    if (checkpoint_id >= FIRST_WITH_OWN_LEAD){
        ret.move = 0;
        ret.change_move = true;
    }
    start_with_style(ret, checkpoint_id <= LAST_WON_BY_PRESSING ? StoryBattleStyle::PRESS : StoryBattleStyle::CHOOSE);
    return ret;
}


StoryWalk read_story_walk(const JsonObject& args, bool clear_battles){
    Pokemon::reject_unknown_keys(args, {
        "legs", "end", "stall_check", "free_camera", "by_clock", "wait_first_ms", "earliest_end_ms", "area"
    });
    StoryWalk ret;
    ret.clear_battles = clear_battles;
    ret.end = read_walk_end(args.get_string_throw("end"));
    ret.stall_check = read_flag(args, "stall_check", ret.stall_check);
    ret.free_camera = read_flag(args, "free_camera", ret.free_camera);
    ret.by_clock = read_flag(args, "by_clock", ret.by_clock);
    ret.wait_first = read_ms(args, "wait_first_ms", ret.wait_first);
    ret.earliest_end = read_ms(args, "earliest_end_ms", ret.earliest_end);
    if (has(args, "area")){
        ret.area = args.get_string_throw("area");
        if (!banner_of_area(ret.area)){
            throw ParseException(std::format("the banner of \"{}\" is not known", ret.area));
        }
    }
    if (ret.end == StoryWalkEnd::WALL && !ret.stall_check){
        throw ParseException("a walk to a wall needs the stall check");
    }
    if (ret.end == StoryWalkEnd::AREA && ret.area.empty()){
        throw ParseException("a walk into an area needs its name");
    }
    for (const JsonValue& value : args.get_array_throw("legs")){
        ret.legs.push_back(read_leg(value));
    }
    if (ret.legs.empty()){
        throw ParseException("a walk needs a leg");
    }
    if (ret.earliest_end >= ret.legs.back().duration){
        throw ParseException("the earliest end of a walk is in its last leg");
    }
    return ret;
}

Pokemon::StoryActions swsh_story_actions(const SwShStoryHooks& hooks){
    Pokemon::StoryActions actions;
    actions[NEW_GAME_ACTION] = plain(hooks, [&hooks](SwShStoryBackend& backend) -> StoryResult{
        if (!hooks.new_game){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "No way to make a new game.");
        }
        return hooks.new_game(backend);
    });
    actions["set_options"] = plain(hooks, set_story_options);
    actions["use_potion"] = plain(hooks, use_story_potion);
    add_walks(actions, hooks);
    add_talks(actions, hooks);
    add_wild(actions, hooks);
    add_travel(actions, hooks);
    add_places(actions, hooks);
    add_journeys(actions, hooks);
    add_gyms(actions, hooks);
    return actions;
}

std::vector<Pokemon::StoryCheckpoint> load_swsh_story(const SwShStoryHooks& hooks){
    Pokemon::StoryActions actions = swsh_story_actions(hooks);
    std::vector<Pokemon::StoryCheckpoint> ret;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        Pokemon::StoryCheckpoint checkpoint = Pokemon::read_story_checkpoint(parse_json(text), "swsh", name, actions);
        start_with_battle_plan(checkpoint, hooks);
        ret.push_back(std::move(checkpoint));
    }
    return ret;
}

const char* const LAST_BEFORE_MAX_LAIR = "01.25";
const char* const FIRST_AFTER_MAX_LAIR = "02.01";

bool played_by_story(const std::string& checkpoint_id, StoryStrongThree three){
    return three == StoryStrongThree::PROGRAM ||
        checkpoint_id <= LAST_BEFORE_MAX_LAIR || checkpoint_id >= FIRST_AFTER_MAX_LAIR;
}
std::vector<size_t> keep_story_played(std::vector<Pokemon::StoryCheckpoint>& checkpoints, StoryStrongThree three){
    std::vector<size_t> ret;
    for (size_t c = 0; c < checkpoints.size(); c++){
        if (played_by_story(checkpoints[c].id, three)){
            ret.emplace_back(c);
        }
    }
    std::erase_if(checkpoints, [=](const Pokemon::StoryCheckpoint& checkpoint){
        return !played_by_story(checkpoint.id, three);
    });
    return ret;
}

std::string own_part_after(const std::string& checkpoint_id, StoryStrongThree three){
    if (checkpoint_id == LAST_BEFORE_MAX_LAIR && three == StoryStrongThree::PLAYER){
        return
            "Now play Dynamax Adventures in the Max Lair until you have three strong Pokemon (level 65) of your own. "
            "They have to be the first, third and fifth of the party, with Slowpoke second and Sobble fourth: when they "
            "came in behind Sobble and Slowpoke, swap the first and the fourth. Take no sixth one along: these five have to "
            "be the whole party. Keep Box 1 empty. "
            "Then walk out of the Max Lair and save right there, with the cave behind you.";
    }
    return "";
}

//  The checkpoints that win the badges.
const char* const GYM_LEADERS[] = {"04.11", "05.14", "06.14", "07.17", "08.04", "10.06", "11.12", "12.08"};

const std::vector<std::string>& swsh_story_badges(){
    //  Bea and Gordie are in Sword, Allister and Melony in Shield.
    static const std::vector<std::string> badges{
        "Grass", "Water", "Fire", "Fighting or Ghost", "Fairy", "Rock or Ice", "Dark", "Dragon"
    };
    return badges;
}
size_t badges_before(const std::string& checkpoint_id){
    return (size_t)std::count_if(std::begin(GYM_LEADERS), std::end(GYM_LEADERS), [&](const char* leader){
        return leader < checkpoint_id;
    });
}
std::string badge_of(const std::string& checkpoint_id){
    return std::find(std::begin(GYM_LEADERS), std::end(GYM_LEADERS), checkpoint_id) == std::end(GYM_LEADERS)
        ? std::string()
        : swsh_story_badges()[badges_before(checkpoint_id)];
}

std::string story_start_by_place(const std::string& checkpoint_id, const std::function<std::string()>& place){
    if (checkpoint_id == FIRST_AFTER_MAX_LAIR){
        return match_story_place(place(), "Max Lair") == StoryPlaceMatch::SAME ? "01.26" : checkpoint_id;
    }
    if (checkpoint_id == "07.10"){
        const std::string read = place();
        if (match_story_place(read, "Wild Area") == StoryPlaceMatch::SAME){
            return "07.09a";
        }
        return is_story_place(read) && read != "Stow-on-Side" ? "" : checkpoint_id;
    }
    return checkpoint_id;
}

bool starts_new_game(const Pokemon::StoryCheckpoint& checkpoint){
    return !checkpoint.steps.empty() && checkpoint.steps.front().action == NEW_GAME_ACTION;
}



}
}
}
