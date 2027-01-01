/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: ways that the program knows
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <optional>
#include <system_error>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "AIPlaysAll_PokemonOrreWays.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace std::chrono_literals;


namespace{

//  A longer rest of the player does not help the way.
constexpr uint32_t LONGEST_REST = 1000;
//  Longer ways than this are no ways.
constexpr size_t MOST_STEPS = 20000;
constexpr uint32_t LONGEST_STEP = 120000;
//  A stick that is let go is not exactly in the middle.
constexpr double MIDDLE = 0.08;

bool rests(const OrreWayStep& step){
    return !step.a && std::hypot(step.x, step.y) < MIDDLE;
}

//  Together what belongs together, and no rest at the ends.
OrreWay tidy(const OrreWay& way){
    OrreWay ret;
    for (OrreWayStep step : way){
        if (step.ms == 0){
            if (orre_way_stop(step) && !ret.empty() && !orre_way_stop(ret.back())){
                ret.emplace_back(step);
            }
            continue;
        }
        if (std::hypot(step.x, step.y) < MIDDLE){
            step.x = 0;
            step.y = 0;
        }
        if (!ret.empty() && !orre_way_stop(ret.back()) && ret.back().x == step.x && ret.back().y == step.y && ret.back().a == step.a){
            ret.back().ms += step.ms;
        }else if (!ret.empty() || !rests(step)){
            ret.emplace_back(step);
        }
    }
    while (!ret.empty() && rests(ret.back())){
        ret.pop_back();
    }
    for (OrreWayStep& step : ret){
        if (rests(step)){
            step.ms = std::min(step.ms, LONGEST_REST);
        }
    }
    return ret;
}

}   //  namespace


bool orre_way_stop(const OrreWayStep& step){
    return step.ms == 0 && !step.a && step.x == 0 && step.y == 0;
}
size_t orre_way_part(const OrreWay& way, size_t from){
    size_t ret = from;
    while (ret < way.size() && orre_way_stop(way[ret])){
        ret++;
    }
    while (ret < way.size() && !orre_way_stop(way[ret])){
        //  (A that is held over a turn of the stick is one press.)
        const bool released = way[ret].a && (ret + 1 == way.size() || !way[ret + 1].a);
        ret++;
        if (released){
            break;
        }
    }
    return ret;
}


OrreWayBook::OrreWayBook(std::string path, std::string* problem)
    : m_path(std::move(path))
{
    if (!m_path.empty() && Filesystem::exists(Filesystem::Path(m_path))){
        load(problem);
    }
}

void OrreWayBook::load(std::string* problem){
    try{
        const JsonValue json = load_json_file(m_path);
        const JsonObject& ways = json.to_object_throw(m_path).get_object_throw("ways", m_path);
        for (const auto& [key, value] : ways){
            const JsonObject& from = value.to_object_throw(m_path);
            Entry entry;
            entry.failures = (int)from.get_integer_default("failures", 0);
            entry.no_search = from.get_boolean_default("no_search", false);
            if (const JsonArray* steps = from.get_array("steps")){
                if (steps->size() > MOST_STEPS){
                    throw ParseException("a way is too long");
                }
                for (const JsonValue& item : *steps){
                    const JsonArray& step = item.to_array_throw(m_path);
                    if (step.size() != 4){
                        throw ParseException("a step of a way is wrong");
                    }
                    const double x = step[0].to_double_throw(m_path);
                    const double y = step[1].to_double_throw(m_path);
                    const int64_t ms = step[2].to_integer_throw(m_path);
                    if (!(std::abs(x) <= 1) || !(std::abs(y) <= 1) || ms < 0 || ms > LONGEST_STEP){
                        throw ParseException("a step of a way is wrong");
                    }
                    entry.way.emplace_back(OrreWayStep{x, y, (uint32_t)ms, step[3].to_integer_throw(m_path) != 0});
                }
            }
            m_ways.emplace(key, std::move(entry));
        }
    }catch (Exception& e){
        m_ways.clear();
        std::string aside = m_path;
        if (aside.size() > 5 && aside.ends_with(".json")){
            aside.resize(aside.size() - 5);
        }
        aside += " (damaged).json";
        std::string what = "The file with the ways that the program knows is damaged: " + e.message();
        try{
            Filesystem::rename(Filesystem::Path(m_path), Filesystem::Path(aside));
            what += " It is put aside as " + aside + ".";
        }catch (std::exception&){
            //  Then this one is written over.
        }
        if (problem){
            *problem = what;
        }
    }
}

std::string OrreWayBook::save() const{
    if (m_path.empty()){
        return "";
    }
    JsonObject ways;
    for (const auto& [key, entry] : m_ways){
        JsonObject to;
        JsonArray steps;
        for (const OrreWayStep& step : entry.way){
            JsonArray item;
            //  (Three digits are more than a stick has.)
            item.push_back(std::round(step.x * 1000) / 1000);
            item.push_back(std::round(step.y * 1000) / 1000);
            item.push_back((int64_t)step.ms);
            item.push_back((int64_t)(step.a ? 1 : 0));
            steps.push_back(std::move(item));
        }
        to["steps"] = std::move(steps);
        if (entry.failures > 0){
            to["failures"] = (int64_t)entry.failures;
        }
        if (entry.no_search){
            to["no_search"] = true;
        }
        ways[key] = std::move(to);
    }
    JsonObject all;
    all["what"] = "Ways of the Auto Story: the stick (x, y), how long in ms, and A (1) or not (0).";
    all["ways"] = std::move(ways);
    try{
        Filesystem::create_directories(Filesystem::Path(m_path).parent_path());
        //  Never half a file, when the power goes.
        const std::string temporary = m_path + ".new";
        all.dump(temporary, -1);
        Filesystem::rename(Filesystem::Path(temporary), Filesystem::Path(m_path));
    }catch (Exception& e){
        return e.message();
    }catch (std::exception& e){
        return e.what();
    }
    return "";
}

const OrreWay* OrreWayBook::find(const std::string& key) const{
    const auto iter = m_ways.find(key);
    return iter == m_ways.end() || iter->second.way.empty() ? nullptr : &iter->second.way;
}
size_t OrreWayBook::size() const{
    return (size_t)std::count_if(m_ways.begin(), m_ways.end(), [](const auto& item){ return !item.second.way.empty(); });
}
std::string OrreWayBook::learn(const std::string& key, OrreWay way){
    way = tidy(way);
    if (way.empty() || way.size() > MOST_STEPS){
        return "";
    }
    Entry& entry = m_ways[key];
    entry.way = std::move(way);
    entry.failures = 0;
    return save();
}
std::string OrreWayBook::worked(const std::string& key){
    const auto iter = m_ways.find(key);
    if (iter == m_ways.end() || iter->second.failures == 0){
        return "";
    }
    iter->second.failures = 0;
    return save();
}
bool OrreWayBook::failed(const std::string& key){
    const auto iter = m_ways.find(key);
    if (iter == m_ways.end() || iter->second.way.empty()){
        return false;
    }
    const bool forget = ++iter->second.failures >= 2;
    if (forget){
        iter->second.way.clear();
        iter->second.failures = 0;
        iter->second.no_search = true;
    }
    save();
    return forget;
}
std::string OrreWayBook::searched_in_vain(const std::string& key){
    m_ways[key].no_search = true;
    return save();
}
bool OrreWayBook::worth_a_search(const std::string& key) const{
    const auto iter = m_ways.find(key);
    return iter == m_ways.end() || !iter->second.no_search;
}


void OrreWayRecorder::input(WallClock time, double x, double y, bool a){
    m_inputs.emplace_back(Input{time, x, y, a});
}
void OrreWayRecorder::busy(WallClock from, WallClock to){
    if (!m_busy.empty() && from <= m_busy.back().second){
        m_busy.back().second = std::max(m_busy.back().second, to);
    }else{
        m_busy.emplace_back(from, to);
    }
}
OrreWay OrreWayRecorder::take(WallClock now){
    OrreWay ret;
    const WallClock last = m_busy.empty() ? now : std::min(now, m_busy.back().second);
    //  Cut at every end of a busy time, what is in one is left out.
    size_t stops = 0;
    std::optional<Input> now_held;
    std::vector<Input> after;
    for (size_t c = 0; c < m_inputs.size(); c++){
        const Input& input = m_inputs[c];
        if (input.time > last){
            after.emplace_back(input);
            continue;
        }
        now_held = input;
        const WallClock end = std::min(last, c + 1 < m_inputs.size() ? m_inputs[c + 1].time : now);
        WallClock at = input.time;
        auto add = [&](WallClock to){
            const auto ms = std::chrono::round<std::chrono::milliseconds>(to - at).count();
            if (ms > 0){
                for (; stops < m_busy.size() && m_busy[stops].second <= at; stops++){
                    ret.emplace_back(OrreWayStep{});
                }
                ret.emplace_back(OrreWayStep{
                    std::clamp(input.x, -1.0, 1.0), std::clamp(input.y, -1.0, 1.0),
                    (uint32_t)std::min<int64_t>(ms, LONGEST_STEP), input.a
                });
            }
        };
        for (const auto& [from, to] : m_busy){
            if (to <= at){
                continue;
            }
            if (from >= end){
                break;
            }
            add(from);
            at = std::max(at, to);
        }
        add(end);
    }
    m_inputs = std::move(after);
    m_busy.clear();
    if (now_held){
        //  (He can hold the stick already.)
        now_held->time = last;
        m_inputs.insert(m_inputs.begin(), *now_held);
    }
    return tidy(ret);
}



//
//  Tests
//

namespace{

class Test_PokemonOrre_Ways : public UnitTest{
public:
    Test_PokemonOrre_Ways()
        : UnitTest("AIPlaysAll::PokemonOrre - a way that is shown is known after that")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        const WallClock start = current_time();
        OrreWayRecorder recorder;
        recorder.input(start, 0, 0, false);
        recorder.input(start + 5s, 0, 1, false);
        recorder.input(start + 7s, 0.02, -0.01, false);
        recorder.input(start + 10s, 1, 0, false);
        //  A battle of ten seconds in the middle of four to the right, with a
        //  press in it.
        recorder.input(start + 14s, 1, 0, true);
        recorder.input(start + 14s + 100ms, 1, 0, false);
        recorder.input(start + 24s, 0, 0, false);
        recorder.input(start + 25s, 0, 0, true);
        recorder.input(start + 25s + 80ms, 0, 0, false);
        //  Somebody talks, and he walks on while the text goes away.
        recorder.input(start + 28s, -1, 0, false);
        recorder.input(start + 33s, 0, 0, false);
        recorder.busy(start + 12s, start + 15s);
        recorder.busy(start + 14s, start + 22s);
        recorder.busy(start + 26s, start + 30s);
        const OrreWay way = recorder.take(start + 40s);
        const OrreWay walked{{0, 1, 2000, false}, {0, 0, 1000, false}, {1, 0, 2000, false}, {}, {1, 0, 2000, false}, {0, 0, 1000, false}, {0, 0, 80, true}};
        check(way == walked, "what was walked is not the way: " + std::to_string(way.size()) + " steps");
        check(orre_way_part(walked, 0) == 3 && orre_way_part(walked, 3) == 7, "the part goes on until the battle, and then until A");
        //  He did not stand still after it.
        recorder.input(start + 42s, 0, -1, false);
        recorder.input(start + 43s, 0, 0, false);
        const OrreWay next = recorder.take(start + 50s);
        check(next == OrreWay{{-1, 0, 3000, false}, {0, 0, 1000, false}, {0, -1, 1000, false}}, "the next way begins where the last one ended: " + std::to_string(next.size()) + " steps");
        check(recorder.take(start + 60s).empty(), "the recorder keeps the old way");

        const OrreWay wanted{{0, 1, 2000, false}, {0, 0, 1000, false}, {1, 0, 4000, false}, {0, 0, 1000, false}, {0, 0, 80, true}};
        check(orre_way_part(wanted, 0) == 5, "the part goes on until A");
        const OrreWay two{{0, 1, 100, false}, {0, 1, 50, true}, {1, 0, 50, true}, {0, 1, 100, false}};
        check(orre_way_part(two, 0) == 3 && orre_way_part(two, 3) == 4 && orre_way_part(two, 4) == 4, "the parts of a way");

        OrreWayBook book("");
        check(!book.find("x") && book.worth_a_search("x"), "an empty book");
        check(book.learn("x", wanted).empty() && book.find("x") && *book.find("x") == wanted, "it learns");
        check(!book.failed("x") && book.find("x"), "one failure is no reason to forget it");
        book.worked("x");
        check(!book.failed("x") && book.find("x"), "it worked in between");
        check(book.failed("x") && !book.find("x") && !book.worth_a_search("x"), "two failures in a row");
        check(book.size() == 0, "nothing is known any more");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

class Test_PokemonOrre_WayFile : public UnitTest{
public:
    Test_PokemonOrre_WayFile()
        : UnitTest("AIPlaysAll::PokemonOrre - the file with the ways")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const std::string folder = "OrreWaysTest/";
        const std::string path = folder + "Test.json";
        std::error_code error;
        Filesystem::remove_all(folder, error);
        const OrreWay way{{0.123, -1, 1234, false}, {}, {0, 1, 500, false}, {0, 0, 100, true}};
        {
            OrreWayBook book(path);
            check(book.learn("C1_01 | GO M1_out", way).empty(), "it cannot be saved");
            book.searched_in_vain("other");
        }
        {
            std::string problem;
            OrreWayBook book(path, &problem);
            check(problem.empty(), problem);
            const OrreWay* found = book.find("C1_01 | GO M1_out");
            check(found && *found == way, "it is not the same after loading");
            check(!book.worth_a_search("other") && !book.find("other"), "what was searched in vain");
        }
        for (const char* damaged : {
            "{", "[]", "{\"ways\": 3}", "{\"ways\": {\"a\": {\"steps\": [[1, 2, 3]]}}}",
            "{\"ways\": {\"a\": {\"steps\": [[1, 5, 3, 0]]}}}", "{\"ways\": {\"a\": {\"steps\": [[1, 0, -3, 0]]}}}",
        }){
            string_to_file(path, damaged);
            std::string problem;
            OrreWayBook book(path, &problem);
            check(!problem.empty() && book.size() == 0, std::string("a damaged file is taken: ") + damaged);
            check(!Filesystem::exists(path), std::string("a damaged file is not put aside: ") + damaged);
            check(book.learn("a", way).empty(), "after a damaged file it cannot be saved");
        }
        Filesystem::remove_all(folder, error);
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreWays(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Ways>();
    database.add<Test_PokemonOrre_WayFile>();
}



}
}
