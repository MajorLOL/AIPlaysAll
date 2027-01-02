/*  PokemonSwSh AutoStory: tests: the checkpoints from Circhester to the Champion
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//  Chapters 11 to 16: up to the Champion.
bool on_this_way(const std::string& id){
    return "11.00" < id;
}
//  Their trainers can fight with two Pokemon at once, or a raid comes.
constexpr std::string_view DOUBLE_BATTLES = " 11.11 12.05 12.06 12.07 12.08 13.06 13.07 14.08 16.02 ";

bool has_battle_in(const std::string& action, const JsonObject& args){
    constexpr std::array BATTLES{"gym_leader_battle", "talk_until_battle", "train_in_grass"};
    if (action == "go_on"){
        return args.get_string_throw("until") == "battle";
    }
    if (action == "explore" || action == "explore_to_place"){
        const JsonObject& search = action == "explore" ? args : args.get_object_throw("explore");
        return search.get_string_throw("end") == "battle";
    }
    return std::find(BATTLES.begin(), BATTLES.end(), action) != BATTLES.end();
}


//  Each one says how its battles are fought and ends in something that shows
//  that it went well, and nothing goes far back to where a gym mission is given
//  up.
UnitTestResult check_the_way_to_wyndon(CancellableScope&){
    constexpr std::array CHECKS{"expect_new_goal", "expect_place", "gym_leader_battle", "talk_until_battle"};
    size_t checkpoints = 0;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        const JsonValue file = parse_json(text);
        const JsonObject& checkpoint = file.to_object_throw().get_object_throw("checkpoint");
        const std::string& id = checkpoint.get_string_throw("id");
        if (!on_this_way(id)){
            continue;
        }
        checkpoints++;
        if (checkpoint.get_object_throw("metadata").get_string_throw("source") != "public walkthroughs; not played"){
            return id + " does not say where it comes from";
        }
        bool has_check = false;
        bool checked_last = false;
        bool has_battle = false;
        std::string style;
        for (const JsonValue& value : checkpoint.get_array_throw("events")){
            const JsonObject& step = value.to_object_throw();
            const std::string& action = step.get_string_throw("action");
            const bool check = std::find(CHECKS.begin(), CHECKS.end(), action) != CHECKS.end();
            has_check |= check;
            checked_last = check || (checked_last && action == "mash_until_overworld");
            const JsonObject* const all_args = step.get_object("args");
            const bool battle = all_args != nullptr && has_battle_in(action, *all_args);
            if (action == "battle_style"){
                style = step.get_object_throw("args").get_string_throw("style");
            }
            if (action == "explore"){
                const JsonObject& args = step.get_object_throw("args");
                if (args.get_string_throw("id").starts_with("spikemuth_grunt")){
                    for (const JsonValue& hint : args.get_array_throw("hints")){
                        const JsonObject& way = hint.to_object_throw();
                        if (way.get_double_throw("toward") == 270 && way.get_value("ms") == nullptr){
                            return id + " walks back out of the gym mission";
                        }
                    }
                }
            }
            if (battle && style.empty()){
                return id + " does not say how its battle is fought";
            }
            has_battle |= battle;
        }
        const bool doubles = DOUBLE_BATTLES.find(" " + id + " ") != std::string_view::npos;
        if (!style.empty() && (style == "press") != doubles){
            return id + " fights its battles the wrong way";
        }
        if (doubles && !has_battle && id != "13.07"){
            return id + " has no double battle";
        }
        if (!has_check){
            return id + " does not look whether it went well";
        }
        if (id > "12.00" && !checked_last){
            return id + " goes on after it looked whether it went well";
        }
    }
    return checkpoints == 60 ? UnitTestResult(true) : UnitTestResult(std::format("{} checkpoints", checkpoints));
}


//  Raihan's vault: a trainer to the north, whose battle starts after some words.
class Vault : public MadeUpGame{
public:
    Vault(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        goal = "Beat the trainers";
        walls = {{-9000, 400, 9000, 600}};
        end_boxes = 3;
        talk = [this]{
            //  Someone else, or the trainer again.
            m_battle_comes = std::cos(facing * std::numbers::pi / 180) > 0.5 && !m_beaten;
            start_text(2);
        };
        battle_over = [this](bool lost){
            m_beaten = !lost;
            if (!lost){
                goal = "Beat the leader";
            }
        };
    }
    bool beaten() const{
        return m_beaten;
    }

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        MadeUpGame::press(button, hold, release);
        if (m_battle_comes && showing == Showing::WORLD){
            m_battle_comes = false;
            start_battle(3);
        }
    }

private:
    bool m_battle_comes = false;
    bool m_beaten = false;
};

//  Out of the stadium: Raihan in the lobby, the door, and Sonia outside of it.
class Stadium : public MadeUpGame{
public:
    Stadium(CancellableScope& scope, bool scene_waits)
        : MadeUpGame(scope)
    {
        goal = "Look around";
        const double sonia = scene_waits ? -5000 : -4050;
        triggers = {
            {-9000, -1600, 9000, -1500, Showing::TEXT, 4},
            {-9000, -4040, 9000, -4000, Showing::FADE},
            {-9000, sonia - 100, 9000, sonia, Showing::TEXT, 9},
        };
    }
    virtual StoryGoal read_goal() override{
        if (triggers.back().used){
            goal = "Take the train";
        }
        return MadeUpGame::read_goal();
    }
};

//  One try, as the engine makes it. "from": the step to start at, or the first.
StoryResult play(MadeUpGame& game, const std::string& id, const std::string& from = ""){
    const SwShStoryHooks hooks{.backend = &game};
    for (Pokemon::StoryCheckpoint& checkpoint : load_swsh_story(hooks)){
        if (checkpoint.id != id){
            continue;
        }
        std::vector<Pokemon::StoryStep>& steps = checkpoint.steps;
        while (!from.empty() && !steps.empty() && steps.front().name != from){
            steps.erase(steps.begin());
        }
        if (steps.empty()){
            break;
        }
        Pokemon::StoryGame one_try;
        Pokemon::RunState state;
        std::optional<Pokemon::CheckpointFailure> failed = Pokemon::run_checkpoints(
            game, std::span<Pokemon::StoryCheckpoint>(&checkpoint, 1), one_try, state
        );
        if (!failed){
            return std::nullopt;
        }
        failed->failure.detail += " (" + steps[failed->event_index.value_or(0)].name + ")";
        return std::move(failed->failure);
    }
    return Pokemon::StoryFailure{.code = "no_checkpoint", .detail = "there is no " + id + " " + from};
}

//  The checkpoints without a search, in a made-up Hammerlocke Stadium.
UnitTestResult check_raihans_gym(CancellableScope& scope){
    for (const char* id : {"12.05", "12.06", "12.07"}){
        Vault won(scope);
        if (const StoryResult result = play(won, id); result || !won.beaten() || won.showing != Showing::WORLD){
            return std::format("{}: {}", id, text_of(result));
        }
        Vault lost(scope);
        lost.loses = true;
        lost.shows_texts = true;
        if (const StoryResult result = play(lost, id); code_of(result) != "battle_lost"){
            return std::format("{} after a loss: {}", id, text_of(result));
        }
    }
    for (const bool scene_waits : {false, true}){
        Stadium stadium(scope, scene_waits);
        const StoryResult result = play(stadium, "12.09");
        const bool all_seen = std::all_of(stadium.triggers.begin(), stadium.triggers.end(), [](const Trigger& trigger){
            return trigger.used;
        });
        if (result || !all_seen || stadium.showing != Showing::WORLD){
            return std::format("12.09: {}, at {:.0f}", text_of(result), stadium.y);
        }
    }
    return true;
}


//  Doors and scenes that bring the player to another place.
class Journey : public MadeUpGame{
public:
    struct Way{
        Trigger trigger;
        //  Empty: the same place.
        std::string leads_to = {};
        bool new_goal = false;
        //  A text that starts by itself behind a door.
        size_t boxes_behind = 0;
    };

    Journey(CancellableScope& scope, const std::string& start, std::vector<Way> ways)
        : MadeUpGame(scope)
        , m_ways(std::move(ways))
    {
        place = start;
        goal = "Go there";
        for (const Way& way : m_ways){
            triggers.push_back(way.trigger);
        }
    }

    //  The last text is the nurse's question.
    bool asks = false;

    virtual BattleView read_battle() override{
        BattleView ret = MadeUpGame::read_battle();
        if (asks && showing == Showing::TEXT && boxes == 1){
            ret.scene = BattleScene::QUESTION;
        }
        return ret;
    }

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        for (size_t c = 0; c < m_ways.size(); c++){
            Way& way = m_ways[c];
            if (!triggers[c].used || showing != Showing::WORLD){
                continue;
            }
            if (!way.leads_to.empty()){
                place = std::exchange(way.leads_to, "");
            }
            if (std::exchange(way.new_goal, false)){
                goal = "Go somewhere else";
            }
            if (way.boxes_behind > 0){
                start_text(std::exchange(way.boxes_behind, 0));
            }
        }
    }

private:
    std::vector<Way> m_ways;
};

//  What the last steps of a checkpoint say to where it ended.
UnitTestResult check_places_at_the_end(CancellableScope& scope){
    struct Case{
        const char* id;
        const char* from;
        const char* place;
        const char* result;
    };
    for (const Case& test : {
        Case{"14.03", "right_place", "Wyndon", "done"},
        Case{"14.03", "right_place", "Locker Room", "wrong_place"},
        Case{"14.06", "after_chase", "Wyndon", "done"},
        Case{"14.06", "after_chase", "Wyndon Station", "done"},
        Case{"14.06", "after_chase", "Rose Tower", "done"},
        Case{"14.06", "after_chase", "Route 10", "wrong_place"},
        Case{"15.05", "at_the_weald", "Slumbering Weald", "done"},
        Case{"15.05", "at_the_weald", "Postwick", "wrong_place"},
        Case{"15.07", "in_hammerlocke", "Hammerlocke", "done"},
        Case{"15.07", "in_hammerlocke", "Hammerlocke Stadium", "done"},
        Case{"15.07", "in_hammerlocke", "Slumbering Weald", "wrong_place"},
        Case{"16.02", "right_place", "Wyndon", "done"},
        Case{"16.02", "right_place", "Hammerlocke", "wrong_place"},
    }){
        Journey game(scope, test.place, {});
        if (const StoryResult result = play(game, test.id, test.from); code_of(result) != test.result){
            return std::format("{} in {}: {}", test.id, test.place, text_of(result));
        }
    }
    return true;
}

//  Out of Hammerlocke's Pokemon Center and into the train, with Hop and Raihan in
//  the north-east. And with nobody there: then the taxi is next, and where none comes
//  the search beside the landing place.
UnitTestResult check_hammerlocke_station(CancellableScope& scope){
    const Journey::Way out{.trigger = {-9000, -1100, 9000, -1000, Showing::FADE}};
    const Journey::Way train{
        .trigger = {7000, -200, 9500, -100, Showing::TEXT, 8}, .leads_to = "White Hill Station", .new_goal = true
    };
    Journey found(scope, "Hammerlocke", {out, train});
    found.walls = {{-90000, 200, 90000, 400}};
    if (const StoryResult result = play(found, "13.01"); result || found.place != "White Hill Station"){
        return std::format("13.01: {}, in {}", text_of(result), found.place);
    }
    Journey missed(scope, "Hammerlocke", {out});
    missed.walls = {
        {-9000, 200, 20000, 400}, {12000, -4000, 12200, 400}, {-3200, -4000, -3000, 400}, {-9000, -4200, 20000, -4000}
    };
    if (const StoryResult result = play(missed, "13.01");
        !result || !result->learned || !result->detail.ends_with("(station_beside_taxi)")
    ){
        return std::format("13.01 without a scene: {}", text_of(result));
    }
    return true;
}

//  The training is optional: without the camp or its grass the next step is the way
//  back. No taxi comes in this game, so that one fails.
UnitTestResult check_training_is_optional(CancellableScope& scope){
    for (const char* from : {"taxi_to_camp", "train"}){
        Journey game(scope, "Wyndon", {});
        const StoryResult result = play(game, "13.50", from);
        if (!result || !result->detail.ends_with("(taxi_back)")){
            return std::format("13.50 from {}: {}", from, text_of(result));
        }
    }
    return true;
}

//  Nobody knows whether Hop talks in front of White Hill Station.
UnitTestResult check_white_hill_station(CancellableScope& scope){
    for (const bool hop : {false, true}){
        const Journey::Way door{
            .trigger = {2500, -1600, 3500, -1500, Showing::FADE}, .leads_to = "Route 10", .boxes_behind = hop ? 5u : 0u
        };
        Journey game(scope, "White Hill Station", {door});
        game.walls = {{3600, -1400, 3800, 2000}, {-9000, -1400, 2400, -1200}};
        if (const StoryResult result = play(game, "13.02"); result || game.place != "Route 10" || game.showing != Showing::WORLD){
            return std::format("13.02 {} Hop: {}, in {}", hop ? "with" : "without", text_of(result), game.place);
        }
    }
    return true;
}

//  After the match against Hop the player can walk in the hotel, or in the stadium
//  already. Nothing leads out of the hotel, nor out of a place that cannot be read.
UnitTestResult check_after_the_semifinals(CancellableScope& scope){
    for (const char* after : {"Wyndon", "Wyndon Stadium", "Pokemon League HQ", "Locker Room", ""}){
        Journey game(scope, "Locker Room", {
            Journey::Way{.trigger = {-9000, 1000, 9000, 1100, Showing::BATTLE, 1, 3}},
            Journey::Way{.trigger = {-9000, -1700, 9000, -1600, Showing::FADE}, .leads_to = "Wyndon"},
        });
        game.battle_over = [&](bool){
            game.place = after;
            game.goal = "Look for Leon";
        };
        const StoryResult result = play(game, "14.03");
        const bool went_out = game.triggers[1].used;
        const bool in_stadium = std::string_view(after) != "Wyndon" && after[0] != '\0';
        if (result || went_out != in_stadium){
            return std::format("14.03, then in \"{}\": {}, {}", after, text_of(result), went_out ? "went out" : "stayed");
        }
    }
    return true;
}

//  Hop can talk at the entrance of the forest. The end is his scene at the bridge.
UnitTestResult check_the_weald(CancellableScope& scope){
    for (const double entrance : {-400., -3000.}){
        Journey game(scope, "Slumbering Weald", {
            Journey::Way{.trigger = {entrance - 100, -9000, entrance, 9000, Showing::TEXT, 4}},
            Journey::Way{.trigger = {-90000, 40000, 90000, 40100, Showing::TEXT, 6}},
        });
        game.walls = {{-9200, -9000, -9000, 1000}, {-90000, -1200, 90000, -1000}, {-90000, 41000, 90000, 41200}};
        if (const StoryResult result = play(game, "15.06"); result || !game.triggers[0].used || !game.triggers[1].used){
            return std::format("15.06 with a scene at {:.0f}: {}, at {:.0f} {:.0f}", entrance, text_of(result), game.x, game.y);
        }
    }
    return true;
}

//  A team that is hurt goes to Hammerlocke's Pokemon Center first. Whatever goes wrong
//  there, the player gets into the stadium.
UnitTestResult check_heal_before_eternatus(CancellableScope& scope){
    struct Case{ const char* name; double hp; const char* from; bool door; bool nurse; bool heals; };
    for (const Case& test : {
        Case{"healthy", 1, "", true, true, false},
        Case{"hurt, and no taxi comes", 0.3, "", true, true, false},
        Case{"hurt", 0.3, "into_center", true, true, true},
        Case{"hurt, and a house", 0.3, "into_center", true, false, false},
        Case{"hurt, and the Center is shut", 0.3, "into_center", false, false, false},
    }){
        std::vector<Journey::Way> ways{
            {.trigger = {2000, 3000, 3000, 3100, Showing::FADE}, .leads_to = "Hammerlocke Stadium", .boxes_behind = 4},
            {.trigger = {6000, 3200, 6100, 9000, Showing::FADE}, .leads_to = "Energy Plant"},
        };
        std::vector<Wall> walls{
            {-9000, 2000, 1900, 2200}, {3100, 2000, 5900, 3200}, {1700, 2200, 1900, 9000}, {6200, 3000, 6400, 9000},
            {1900, 8000, 6300, 8200}, {-9000, -3000, 9000, -2800}, {-3000, -3000, -2800, 2200}, {5800, -3000, 6000, 2000},
        };
        if (test.door){
            ways.push_back({.trigger = {-600, 500, 600, 600, Showing::FADE}});
            ways.push_back({.trigger = {-600, -1000, 600, -900, Showing::FADE}});
        }else{
            walls.push_back({-600, 500, 600, 2000});
        }
        Journey game(scope, "Hammerlocke", ways);
        game.walls = walls;
        game.lead_hp = test.hp;
        game.lead_level = 78;
        game.asks = true;
        bool healed = false;
        game.talk = [&]{
            if (test.nurse && game.y > 1500 && game.y < 2500 && game.x < 1000 && game.triggers[2].used){
                game.start_text(3);
                game.lead_hp = 1;
                healed = true;
            }
        };
        const StoryResult result = play(game, "16.01", test.from);
        if (result || game.place != "Energy Plant" || healed != test.heals){
            return std::format("{}: {}, in {}, {}", test.name, text_of(result), game.place, healed ? "healed" : "not healed");
        }
    }
    return true;
}

//  Doors that look like the right one.
UnitTestResult check_wrong_doors_at_the_end(CancellableScope& scope){
    //  The stadium's reception talks at a counter too.
    for (const bool stadium : {false, true}){
        Journey game(scope, "Wyndon", {
            Journey::Way{.trigger = {-9000, 900, 9000, 1000, Showing::FADE}, .leads_to = stadium ? "Wyndon Stadium" : ""},
        });
        game.walls = {{-9000, 3000, 9000, 9000}};
        game.asks = true;
        game.talk = [&]{
            if (game.y > 2800){
                game.start_text(3);
            }
        };
        if (const StoryResult result = play(game, "16.03", "into_center"); code_of(result) != (stadium ? "wrong_place" : "done")){
            return std::format("16.03 in {}: {}", game.place, text_of(result));
        }
    }
    //  Oleana's scene in the lobby can start with a fade.
    Journey lobby(scope, "Hammerlocke Stadium", {
        Journey::Way{.trigger = {-9000, 500, 9000, 600, Showing::FADE}, .boxes_behind = 4},
        Journey::Way{.trigger = {4800, -9000, 5000, 9000, Showing::FADE}, .leads_to = "Energy Plant"},
    });
    lobby.walls = {{5100, -9000, 5300, 9000}, {-9000, 2000, 9000, 2200}};
    if (const StoryResult result = play(lobby, "16.01", "down_the_lift"); !result && lobby.place != "Energy Plant"){
        return std::format("16.01 passed in {}", lobby.place);
    }
    return true;
}


}   //  namespace


void add_tests_AutoStoryToWyndon(UnitTestDatabase& database){
    database.add<Test>("the way to Wyndon", check_the_way_to_wyndon);
    database.add<Test>("Raihan's gym", check_raihans_gym);
    database.add<Test>("the place at the end of a checkpoint", check_places_at_the_end);
    database.add<Test>("Hammerlocke Station", check_hammerlocke_station);
    database.add<Test>("the training is optional", check_training_is_optional);
    database.add<Test>("White Hill Station", check_white_hill_station);
    database.add<Test>("after the semifinals", check_after_the_semifinals);
    database.add<Test>("the forest to the bridge", check_the_weald);
    database.add<Test>("the team is healed before Eternatus", check_heal_before_eternatus);
    database.add<Test>("wrong doors at the end of the story", check_wrong_doors_at_the_end);
}



}
}
}
