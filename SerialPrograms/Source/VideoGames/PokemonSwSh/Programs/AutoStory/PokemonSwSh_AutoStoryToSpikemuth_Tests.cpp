/*  PokemonSwSh AutoStory: tests: the checkpoints from Hammerlocke to the seventh badge
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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


bool on_this_way(const std::string& id){
    return id.starts_with("07.09") ? id > "07.09" : "09.00" < id && id < "12.00";
}

//  What the end of a step shows.
enum class Proof{
    //  Nothing new: a scene or a fade that comes after it.
    SAME,
    YES,
    NO,
};
Proof proof_of(const JsonObject& step){
    constexpr std::array PROOFS{"expect_new_goal", "expect_place", "gym_leader_battle", "heal_at_center"};
    const std::string& action = step.get_string_throw("action");
    if (action == "mash_until_overworld"){
        return Proof::SAME;
    }
    if (std::find(PROOFS.begin(), PROOFS.end(), action) != PROOFS.end()){
        return Proof::YES;
    }
    if (action != "explore"){
        return Proof::NO;
    }
    const std::string& end = step.get_object_throw("args").get_string_throw("end");
    return end == "battle" || end == "area" ? Proof::YES : Proof::NO;
}

//  The game is saved after each of them, over the last good save. So each one ends in
//  something that shows that the player is where the next one starts.
UnitTestResult check_the_way_to_spikemuth(CancellableScope&){
    //  A fall brings the player back to solid ground anyway.
    constexpr std::string_view WITHOUT = "10.05";
    size_t checkpoints = 0;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        const JsonValue file = parse_json(text);
        const JsonObject& checkpoint = file.to_object_throw().get_object_throw("checkpoint");
        const std::string& id = checkpoint.get_string_throw("id");
        if (!on_this_way(id)){
            continue;
        }
        checkpoints++;
        bool proven = false;
        for (const JsonValue& value : checkpoint.get_array_throw("events")){
            const Proof proof = proof_of(value.to_object_throw());
            proven = proof == Proof::SAME ? proven : proof == Proof::YES;
        }
        if (proven == (id == WITHOUT)){
            return std::format("{}: its end is {}", id, proven ? "proven" : "not proven");
        }
    }
    return checkpoints == 39 ? UnitTestResult(true) : UnitTestResult(std::format("{} checkpoints", checkpoints));
}


//  One try, as the engine makes it.
StoryResult play(MadeUpGame& game, const std::string& id){
    const SwShStoryHooks hooks{.backend = &game};
    for (Pokemon::StoryCheckpoint& checkpoint : load_swsh_story(hooks)){
        if (checkpoint.id != id){
            continue;
        }
        Pokemon::StoryGame one_try;
        Pokemon::RunState state;
        std::optional<Pokemon::CheckpointFailure> failed = Pokemon::run_checkpoints(
            game, std::span<Pokemon::StoryCheckpoint>(&checkpoint, 1), one_try, state
        );
        if (!failed){
            return std::nullopt;
        }
        failed->failure.detail += " (" + checkpoint.steps[failed->event_index.value_or(0)].name + ")";
        return std::move(failed->failure);
    }
    return Pokemon::StoryFailure{.code = "no_checkpoint", .detail = "there is no " + id};
}

constexpr double FAR = 100000;
//  Across the way, that far to the north of the start.
Trigger across(double y, Showing what, size_t boxes = 1){
    return {-FAR, y - 40, FAR, y + 40, what, boxes};
}
//  And that far to the east.
Trigger upright(double x, Showing what, size_t boxes = 1){
    return {x - 40, -FAR, x + 40, FAR, what, boxes};
}
//  Someone who talks, and then battles.
Trigger trainer(Trigger place){
    place.what = Showing::TEXT;
    place.turns = 2;
    return place;
}
class TrainerGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (showing == Showing::TEXT && turns > 0){
            m_battle_comes = true;
        }else if (showing == Showing::WORLD && std::exchange(m_battle_comes, false)){
            start_battle(turns);
        }
    }

private:
    bool m_battle_comes = false;
};


//  Out of a stadium, where someone waits in front of its door, or some steps further on.
class WayOut : public MadeUpGame{
public:
    WayOut(CancellableScope& scope, std::optional<double> waits_at, const char* from, const char* to)
        : MadeUpGame(scope)
        , m_at_once(!waits_at)
        , m_to(to)
    {
        triggers = {
            across(-4000, Showing::FADE),
            across(waits_at.value_or(FAR), Showing::TEXT, 9),
        };
        place = from;
    }
    virtual bool is_english() const override{
        return english;
    }
    bool english = true;
    //  Steps after the scene.
    size_t steps = 0;

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (showing != Showing::WORLD || !triggers.front().used){
            return;
        }
        if (std::exchange(m_at_once, false)){
            triggers.back().used = true;
            start_text(9);
        }else if (triggers.back().used && !on_step){
            place = m_to;
            on_step = [this]{ steps++; };
        }
    }

private:
    bool m_at_once;
    const char* m_to;
};
UnitTestResult check_opal(CancellableScope& scope){
    for (const bool english : {true, false}){
        const char* const language = english ? "" : " in another language";
        WayOut at_once(scope, std::nullopt, "Ballonlea", "Hammerlocke");
        at_once.english = english;
        if (const StoryResult result = play(at_once, "09.01"); result || (english && at_once.steps > 0)){
            return std::format("Opal at the door{}: {}, {} steps behind her", language, text_of(result), at_once.steps);
        }
        WayOut further_on(scope, -5500, "Ballonlea", "Hammerlocke");
        further_on.english = english;
        if (const StoryResult result = play(further_on, "09.01"); result || !further_on.triggers.back().used){
            return std::format("Opal further on{}: {}", language, text_of(result));
        }
    }
    WayOut nobody(scope, -FAR, "Ballonlea", "Hammerlocke");
    const StoryResult result = play(nobody, "09.01");
    return code_of(result) == "wrong_place" ? UnitTestResult(true) : UnitTestResult("nobody: " + text_of(result));
}


//  Circhester Stadium: the desk in the north of the lobby, and the first field of the
//  Gym mission, far away from it.
class Lobby : public TrainerGame{
public:
    Lobby(CancellableScope& scope, std::optional<double> hop)
        : TrainerGame(scope)
    {
        walls = {{-FAR, DESK, FAR, DESK + 200}};
        if (hop){
            triggers.emplace_back(across(*hop, Showing::TEXT, 6));
        }
        triggers.emplace_back(trainer(across(FIELD + 2000, Showing::TEXT)));
        talk = [this]{
            if (y > DESK - 300 && y < DESK && facing == 0){
                start_text(8);
                y = FIELD;
            }
        };
    }

private:
    static constexpr double DESK = 4000;
    static constexpr double FIELD = 50000;
};
UnitTestResult check_lobby(CancellableScope& scope){
    for (const std::optional<double> hop : {std::optional<double>(), std::optional<double>(1500), std::optional<double>(3800)}){
        Lobby game(scope, hop);
        const StoryResult result = play(game, "10.02");
        if (result || !game.triggers.back().used){
            return std::format("Hop at {:.0f}: {}", hop.value_or(0), text_of(result));
        }
    }
    Lobby no_desk(scope, std::nullopt);
    no_desk.talk = nullptr;
    const StoryResult result = play(no_desk, "10.02");
    return code_of(result) == "talk_no_text" ? UnitTestResult(true) : UnitTestResult("no desk: " + text_of(result));
}


//  The restaurant in the south-west, and a battle in the east or behind the restaurant.
class Restaurant : public TrainerGame{
public:
    Restaurant(CancellableScope& scope, bool taken_along, bool hop)
        : TrainerGame(scope)
    {
        goal = "To the restaurant";
        place = "Circhester";
        walls = {{-FAR, -7000, FAR, -6900}};
        triggers = {upright(-7000, Showing::FADE)};
        if (!taken_along){
            triggers.push_back(trainer(upright(-1000, Showing::TEXT)));
            triggers.back().used = true;
        }
        battle_over = [=, this](bool lost){
            if (hop && !lost){
                goal = "To Spikemuth";
            }
        };
        m_taken_along = taken_along;
    }

protected:
    virtual void pass(Milliseconds duration) override{
        TrainerGame::pass(duration);
        if (!triggers.front().used || showing != Showing::WORLD || m_scenes > 1){
            return;
        }
        m_scenes++;
        if (m_scenes == 1){
            start_text(9);
            return;
        }
        goal = "To the bath";
        if (m_taken_along){
            start_battle(2);
        }else{
            triggers.back().used = false;
        }
    }

private:
    bool m_taken_along;
    size_t m_scenes = 0;
};
UnitTestResult check_restaurant(CancellableScope& scope){
    struct Case{
        const char* name;
        bool taken_along;
        bool hop;
        bool loses;
        const char* result;
    };
    for (const Case& test : {
        Case{"to the bath", false, true, false, "done"},
        Case{"taken to the bath", true, true, false, "done"},
        Case{"a battle against someone else", false, false, false, "same_goal"},
        Case{"a loss that was not seen", false, true, true, "same_goal"},
        Case{"a loss that was not seen, right after the restaurant", true, true, true, "battle_not_won"},
    }){
        Restaurant game(scope, test.taken_along, test.hop);
        game.loses = test.loses;
        game.shows_bars = !test.loses;
        const StoryResult result = play(game, "10.08");
        if (code_of(result) != test.result || (game.battles_lost["10.08"] > 0) != test.loses){
            return std::format("{}: {}, {} counted", test.name, text_of(result), game.battles_lost["10.08"]);
        }
    }
    return true;
}


//  The coast of Circhester Bay, and the water that only the better bicycle rides on.
class Bay : public TrainerGame{
public:
    Bay(CancellableScope& scope, bool team_yell)
        : TrainerGame(scope)
    {
        bike_speed = 2;
        place = "Circhester Bay";
        walls = {{-FAR, -FAR, -6000, FAR}, {6000, -FAR, FAR, FAR}, WATER};
        areas = {{-FAR, -FAR, FAR, -30000, "Outer Spikemuth"}};
        if (team_yell){
            triggers = {trainer(across(-5000, Showing::TEXT))};
        }
        battle_over = [this](bool lost){ m_better_bike = !lost; };
        m_better_bike = !team_yell;
    }

protected:
    virtual void pass(Milliseconds duration) override{
        TrainerGame::pass(duration);
        walls.resize(2);
        if (!on_bike || !m_better_bike){
            walls.emplace_back(WATER);
        }
        if (y < -30000){
            place = "Outer Spikemuth";
        }
    }

private:
    static constexpr Wall WATER{-FAR, -28000, FAR, -8000};
    bool m_better_bike = false;
};
UnitTestResult check_bay(CancellableScope& scope){
    for (const bool team_yell : {true, false}){
        Bay game(scope, team_yell);
        const StoryResult result = play(game, "11.04");
        if (result || game.place != "Outer Spikemuth"){
            return std::format("{}: {}", team_yell ? "Team Yell" : "Team Yell was beaten before", text_of(result));
        }
    }
    return true;
}


//  The street of Spikemuth to the east: so many Grunts, and then Piers.
class Street : public TrainerGame{
public:
    Street(CancellableScope& scope, size_t grunts, bool stays)
        : TrainerGame(scope)
    {
        goal = "To Piers";
        place = "Spikemuth";
        walls = {{-FAR, 1500, FAR, 1600}, {-FAR, -1600, FAR, -1500}, {-3000, -FAR, -2900, FAR}, {16000, -FAR, 16100, FAR}};
        for (size_t c = 0; c <= grunts; c++){
            triggers.push_back(trainer(upright(2500 * (double)(c + 1), Showing::TEXT)));
        }
        battle_over = [=, this](bool){
            if (++battles > grunts){
                goal = "To Hammerlocke";
                place = stays ? "Spikemuth" : "Outer Spikemuth";
            }
        };
    }
    size_t battles = 0;
};
UnitTestResult check_piers(CancellableScope& scope){
    struct Case{
        size_t grunts;
        bool stays;
        const char* result;
        Milliseconds most;
    };
    for (const Case& test : {
        Case{0, false, "done", 3min},
        Case{1, false, "done", 5min},
        Case{2, false, "done", 7min},
        Case{3, false, "same_goal", 10min},
        //  The end is only a guess.
        Case{0, true, "done", 12min},
    }){
        Street game(scope, test.grunts, test.stays);
        const WallClock start = game.now();
        const StoryResult result = play(game, "11.12");
        const auto took = std::chrono::duration_cast<std::chrono::seconds>(game.now() - start);
        if (code_of(result) != test.result || took > test.most){
            return std::format("{} Grunts: {} after {} battles and {} s", test.grunts, text_of(result), game.battles, took.count());
        }
    }
    return true;
}


//  Any door and any counter of a town in the north.
class Counter : public MadeUpGame{
public:
    Counter(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        walls = {{-FAR, 8000, FAR, 8100}};
        triggers = {across(5000, Showing::FADE)};
        talk = [this]{ start_text(3); };
    }
    //  The last text of the nurse is her question.
    virtual BattleView read_battle() override{
        BattleView ret = MadeUpGame::read_battle();
        if (showing == Showing::TEXT && boxes == 1){
            ret.scene = BattleScene::QUESTION;
        }
        return ret;
    }
};
UnitTestResult check_counters(CancellableScope& scope){
    struct Case{
        const char* id;
        const char* place;
        const char* result;
    };
    for (const Case& test : {
        Case{"07.09m", "Stow-on-Side", "done"},
        Case{"07.09m", "Stow-on-Side Stadium", "wrong_place"},
        Case{"09.12", "Circhester", "done"},
        Case{"09.12", "Circhester Stadium", "wrong_place"},
    }){
        Counter game(scope);
        game.place = test.place;
        const StoryResult result = play(game, test.id);
        if (code_of(result) != test.result){
            return std::format("{} in {}: {}", test.id, test.place, text_of(result));
        }
    }
    return true;
}

//  The goal in the menu cannot be read in any of these.
UnitTestResult check_places_without_goal(CancellableScope& scope){
    //  The first door of the street is the Pokemon Center, and not the stadium.
    Counter street(scope);
    street.place = "Hammerlocke";
    if (const StoryResult result = play(street, "07.09b"); code_of(result) != "wrong_place"){
        return "07.09b: " + text_of(result);
    }
    //  In front of Circhester Stadium, and back in it.
    for (const char* end : {"Circhester", "Circhester Stadium"}){
        WayOut stadium(scope, -5500, "Circhester", end);
        const StoryResult result = play(stadium, "10.07");
        if (code_of(result) != (stadium.place == "Circhester" ? "done" : "wrong_place")){
            return std::format("10.07 in {}: {}", end, text_of(result));
        }
    }
    return true;
}


}   //  namespace


void add_tests_AutoStoryToSpikemuth(UnitTestDatabase& database){
    database.add<Test>("the way to Spikemuth", check_the_way_to_spikemuth);
    database.add<Test>("Opal takes the player along", check_opal);
    database.add<Test>("the desk of Circhester Stadium", check_lobby);
    database.add<Test>("the restaurant and the bath", check_restaurant);
    database.add<Test>("Team Yell at the bay", check_bay);
    database.add<Test>("a Grunt before Piers", check_piers);
    database.add<Test>("counters of a town", check_counters);
    database.add<Test>("places without a goal", check_places_without_goal);
}



}
}
}
