/*  PokemonLZA AutoStory - Files of your own: Tests
 *
 *  AIPlaysAll: the files are made up here; the story is the built-in one.
 *
 */

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "Pokemon/AutoStory/Testing/Pokemon_StoryFakeBackend.h"
#include "PokemonLZA_AutoStoryFiles.h"
#include "PokemonLZA_AutoStoryGame.h"
#include "PokemonLZA_AutoStoryPlan.h"
#include "PokemonLZA_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

constexpr std::string_view WAIT_STEP = R"({"id": "wait", "action": "walk", "args": {"legs": [[0, 500]]}})";

std::string plan_text(std::string_view id, std::string_view steps){
    return std::format(
        R"({{"format": "pokesim-authored-checkpoint/1", "game": "plza", "checkpoint": {{"id": "{}", "title": "Mine", "events": [{}]}}, "execution": {{}}}})",
        id, steps
    );
}

//  "" or what is wrong with it.
std::string load_problem(const StoryPlanTexts& own, StoryData& story){
    try{
        PlzaConsoleHooks no_hooks;
        story = load_plza_story(no_hooks, own);
        return "";
    }catch (const ParseException& error){
        return error.message();
    }
}


struct OwnPlansCase{
    std::string name;
    StoryPlanTexts own;
    //  The problem starts with this; empty: none.
    std::string problem = {};
    //  Where the checkpoint "Mine" is, and between which.
    size_t count = 0;
    std::string before = {};
    std::string id = {};
    std::string after = {};
};

const std::vector<OwnPlansCase>& OWN_PLANS_CASES(){
    static const std::vector<OwnPlansCase> cases{
        {
            .name = "a new part goes after the last one",
            .own = {{"next.json", plan_text("04.01", WAIT_STEP)}},
            .count = 28, .before = "03.11", .id = "04.01",
        },
        {
            .name = "a new part goes in by its id, not by its file name",
            .own = {{"zzz.json", plan_text("01.04", WAIT_STEP)}},
            .count = 28, .before = "01.03", .id = "01.04", .after = "02.01",
        },
        {
            .name = "a file with the id of a built-in part takes its place",
            .own = {{"03.10.json", plan_text("03.10", WAIT_STEP)}},
            .count = 27, .before = "03.09", .id = "03.10", .after = "03.11",
        },
        {
            .name = "a file that is no JSON is named",
            .own = {{"broken.json", "{\"format\": "}},
            .problem = "broken.json: this is no valid JSON",
        },
        {
            .name = "an action that does not exist is named with its file and step",
            .own = {{"mine.json", plan_text("04.01", R"({"id": "jump", "action": "jump_up"})")}},
            .problem = "mine.json: step jump: unknown action \"jump_up\"",
        },
        {
            .name = "a button that does not exist is named",
            .own = {{"mine.json", plan_text("04.01", R"({"id": "menu", "action": "press", "args": {"button": "HOME"}})")}},
            .problem = "mine.json: step menu: \"button\" is \"HOME\"; it must be one of A, B, X, ",
        },
        {
            .name = "a place that does not exist is named",
            .own = {{"mine.json", plan_text("04.01", R"({"id": "go", "action": "fast_travel", "args": {"to": "lumiose-city"}})")}},
            .problem = "mine.json: step go: \"to\" is \"lumiose-city\", which is no fast travel place",
        },
        {
            .name = "two files with one id are refused",
            .own = {{"a.json", plan_text("04.01", WAIT_STEP)}, {"b.json", plan_text("04.01", WAIT_STEP)}},
            .problem = "b.json: another file has checkpoint 04.01 already",
        },
    };
    return cases;
}

class OwnPlansTest : public UnitTest{
public:
    OwnPlansTest(const OwnPlansCase& test_case)
        : UnitTest("PokemonLZA::AutoStoryFiles own files - " + test_case.name)
        , m_case(test_case)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        StoryData story;
        const std::string problem = load_problem(m_case.own, story);
        if (!m_case.problem.empty()){
            return problem.starts_with(m_case.problem)
                ? UnitTestResult(true)
                : UnitTestResult(std::format("expected \"{}...\", got \"{}\"", m_case.problem, problem));
        }
        if (!problem.empty()){
            return problem;
        }
        const std::vector<Pokemon::StoryCheckpoint>& rows = story.checkpoints;
        const auto mine = std::find_if(rows.begin(), rows.end(), [](const Pokemon::StoryCheckpoint& row){ return row.title == "Mine"; });
        if (rows.size() != m_case.count || mine == rows.end()){
            return std::format("expected {} checkpoints with one of the test's, got {}", m_case.count, rows.size());
        }
        const std::string before = mine == rows.begin() ? "" : (mine - 1)->id;
        const std::string after = mine + 1 == rows.end() ? "" : (mine + 1)->id;
        if (before != m_case.before || mine->id != m_case.id || after != m_case.after){
            return std::format("expected {} < {} < {}, got {} < {} < {}", m_case.before, m_case.id, m_case.after, before, mine->id, after);
        }
        return true;
    }

private:
    const OwnPlansCase& m_case;
};


//  A part of one's own with the two actions made for them.
class OwnPlanRunTest : public UnitTest{
public:
    OwnPlanRunTest()
        : UnitTest("PokemonLZA::AutoStoryFiles run - press and fast_travel")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::vector<Location> flown;
        PlzaConsoleHooks hooks;
        hooks.fast_travel = [&flown](PlzaBackend&, Location to) -> std::optional<Pokemon::StoryFailure>{
            flown.push_back(to);
            return std::nullopt;
        };
        StoryData story = load_plza_story(hooks, {{"mine.json", plan_text("04.01",
            R"({"id": "go", "action": "fast_travel", "args": {"to": "vert-pokemon-center"}},)"
            R"({"id": "menu", "action": "press", "args": {"button": "X"}},)"
            R"({"id": "down", "action": "press", "args": {"button": "DOWN", "times": 2, "release_ms": 300}})"
        )}});
        ScreenObservation in_control;
        in_control.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
        Pokemon::FakeStoryBackend backend({.looks = {in_control}}, scope);
        Pokemon::RunState state;
        for (Pokemon::StoryStep& step : story.checkpoints.back().steps){
            if (const std::optional<Pokemon::StoryFailure> failure = step.run(backend, state)){
                return std::format("{} failed: {}", step.name, *failure);
            }
        }
        if (flown != std::vector<Location>{Location::VERT_POKEMON_CENTER}){
            return "expected one fast travel, to Vert Pokemon Center";
        }
        std::string presses;
        for (const std::string& input : backend.inputs()){
            if (input.starts_with("press")){
                presses += (presses.empty() ? "" : ", ") + input;
            }
        }
        if (presses != "press X, press Down, press Down"){
            return std::format("got the presses \"{}\"", presses);
        }
        return true;
    }
};


class OwnFolderTest : public UnitTest{
public:
    OwnFolderTest()
        : UnitTest("PokemonLZA::AutoStoryFiles folder - the good files are used, the others are told")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string folder = USER_FILE_PATH() + "LegendsZA-Story-Test/";
        const Filesystem::Path path(folder);
        Filesystem::remove_all(path);
        if (!read_own_story_files(folder).plans.empty()){
            return "files from a folder that is not there";
        }
        Filesystem::create_directories(path);
        string_to_file(folder + "04.01.json", "\xef\xbb\xbf" + plan_text("04.01", WAIT_STEP));
        string_to_file(folder + "04.02.json", plan_text("04.02", R"({"id": "x", "action": "fly"})"));
        string_to_file(folder + "04.03.json", plan_text("04.03", WAIT_STEP));
        //  03.04 loads the save that 03.03c ends on: this one has none.
        string_to_file(folder + "03.03c.json", plan_text("03.03c", WAIT_STEP));
        string_to_file(folder + "notes.txt", "not a part of the story");
        const OwnStoryFiles files = read_own_story_files(folder);
        Filesystem::remove_all(path);
        if (files.plans.size() != 2 || files.plans[0].first != "04.01.json" || files.plans[1].first != "04.03.json"){
            return std::format("expected 04.01.json and 04.03.json, got {} files", files.plans.size());
        }
        if (files.problems.size() != 2 ||
            !files.problems[0].starts_with("03.03c.json: the built-in story does not fit after it: ") ||
            !files.problems[1].starts_with("04.02.json: step x: unknown action")
        ){
            return std::format("expected a problem of 03.03c.json and of 04.02.json, got {}: {}", files.problems.size(), files.problems.empty() ? "" : files.problems[0]);
        }
        return true;
    }
};

} // namespace


void add_tests_AutoStoryFiles(UnitTestDatabase& database){
    for (const OwnPlansCase& test : OWN_PLANS_CASES()){
        database.add<OwnPlansTest>(test);
    }
    database.add<OwnPlanRunTest>();
    database.add<OwnFolderTest>();
}


} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
