/*  PokemonLZA - The plan of the story
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstdint>
#include <format>
#include <iterator>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "PokemonLZA_StoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

using Kind = PlanStep::Kind;

constexpr std::pair<const char*, Kind> STEP_NAMES[] = {
    {"walk", Kind::WALK},
    {"line", Kind::LINE},
    {"roof", Kind::ROOF},
    {"climb", Kind::CLIMB},
    {"lift", Kind::LIFT},
    {"drop", Kind::DROP},
    {"glide", Kind::GLIDE},
    {"hit", Kind::HIT},
    {"press", Kind::PRESS},
};

PlanStep read_step(const JsonValue& value){
    const JsonArray& step = value.to_array_throw();
    if (step.size() < 3){
        throw ParseException("A step of the Legends: Z-A story is a name and a place.");
    }
    const std::string& name = step[0].to_string_throw();
    const auto found = std::find_if(std::begin(STEP_NAMES), std::end(STEP_NAMES), [&](const auto& known){
        return name == known.first;
    });
    if (found == std::end(STEP_NAMES)){
        throw ParseException(std::format("The Legends: Z-A story has a step \"{}\".", name));
    }
    if (found->second == Kind::CLIMB && step.size() < 4){
        throw ParseException("A ladder of the Legends: Z-A story has no direction.");
    }
    return PlanStep{
        .kind = found->second,
        .place = {step[1].to_double_throw(), step[2].to_double_throw()},
        .degrees = step.size() > 3 ? step[3].to_double_throw() : 0,
    };
}

constexpr std::pair<const char*, PlanPart::Kind> PART_NAMES[] = {
    {"points", PlanPart::Kind::POINTS},
    {"catch", PlanPart::Kind::CATCH},
    {"beat", PlanPart::Kind::BEAT},
    {"donuts", PlanPart::Kind::DONUTS},
    {"survey", PlanPart::Kind::SURVEY},
    {"arena", PlanPart::Kind::ARENA},
};

PlanPart read_part(const JsonObject& json, int mission){
    PlanPart part;
    part.mission = mission;
    part.name = json.get_string_throw("name");
    const std::string kind = json.get_string_default("kind", "talk");
    for (const auto& known : PART_NAMES){
        if (kind == known.first){
            part.kind = known.second;
        }
    }
    if (const JsonArray* at = json.get_array("at")){
        if (at->size() != 2){
            throw ParseException("A place of the Legends: Z-A story is two numbers.");
        }
        part.place = CityPoint{(*at)[0].to_double_throw(), (*at)[1].to_double_throw()};
    }else if (part.kind != PlanPart::Kind::POINTS && part.kind != PlanPart::Kind::SURVEY){
        throw ParseException(std::format("The Legends: Z-A story does not say where \"{}\" is.", part.name));
    }
    part.marker = json.get_boolean_default("marker", true);
    part.side = json.get_boolean_default("side", false);
    part.wild = json.get_boolean_default("wild", false);
    part.by_hand = json.get_string_default("by_hand", "");
    part.points = (int)json.get_integer_default("points", 0);
    if (const JsonObject* donuts = json.get_object("donuts")){
        part.donuts = PlanDonuts{
            .count = (int)donuts->get_integer_throw("count"),
            .stars = (int)donuts->get_integer_default("stars", 0),
            .berries = (int)donuts->get_integer_throw("berries"),
            .special = donuts->get_string_default("special", ""),
        };
    }else if (part.kind == PlanPart::Kind::DONUTS || part.kind == PlanPart::Kind::SURVEY || part.kind == PlanPart::Kind::ARENA){
        throw ParseException(std::format("The Legends: Z-A story does not say which donuts \"{}\" needs.", part.name));
    }
    if (const JsonArray* missions = json.get_array("after")){
        for (const JsonValue& number : *missions){
            part.after.push_back((int)number.to_integer_throw());
        }
    }
    if (const JsonArray* ways = json.get_array("ways")){
        for (const JsonValue& steps : *ways){
            PlanWay way;
            for (const JsonValue& step : steps.to_array_throw()){
                way.push_back(read_step(step));
            }
            part.ways.push_back(std::move(way));
        }
    }
    if (const JsonArray* rows = json.get_array("rows")){
        for (const JsonValue& row : *rows){
            if (const JsonArray* in_menu = row.to_array()){
                if (in_menu->size() != 2){
                    throw ParseException("A menu of the Legends: Z-A story is how many rows it has and the row to take.");
                }
                part.rows.push_back(PlanRow{(int)(*in_menu)[1].to_integer_throw() - 1, (int)(*in_menu)[0].to_integer_throw()});
            }else{
                part.rows.push_back(PlanRow{(int)row.to_integer_throw() - 1});
            }
        }
    }
    return part;
}

} // namespace


StoryPlan::StoryPlan(const std::string& json){
    const JsonValue parsed = parse_json(json);
    for (const JsonValue& value : parsed.to_object_throw().get_array_throw("missions")){
        const JsonObject& mission = value.to_object_throw();
        PlanMission read;
        read.number = (int)mission.get_integer_throw("mission");
        const std::string* const name = mission.get_string("name");
        read.name = name ? *name : std::format("Main Mission {}", read.number);
        read.title = mission.get_string_throw("title");
        read.level = (int)mission.get_integer_default("level", 0);
        read.begin = m_parts.size();
        for (const JsonValue& part : mission.get_array_throw("parts")){
            m_parts.push_back(read_part(part.to_object_throw(), read.number));
        }
        read.end = m_parts.size();
        m_missions.push_back(std::move(read));
    }
    find_order();
}

void StoryPlan::find_order(){
    //  Per mission: its next part.
    std::vector<size_t> next;
    for (const PlanMission& mission : m_missions){
        next.push_back(mission.begin);
    }
    const auto complete = [&](int number){
        for (size_t c = 0; c < m_missions.size(); c++){
            if (m_missions[c].number == number){
                return next[c] == m_missions[c].end;
            }
        }
        return true;    //  Not of this plan.
    };
    //  Always the first mission that can go on.
    for (size_t c = 0; c < m_missions.size();){
        if (next[c] == m_missions[c].end){
            c++;
            continue;
        }
        const std::vector<int>& after = m_parts[next[c]].after;
        if (!std::all_of(after.begin(), after.end(), complete)){
            c++;
            continue;
        }
        m_order.push_back(next[c]++);
        c = 0;
    }
    if (m_order.size() != m_parts.size()){
        throw ParseException("The missions of the Legends: Z-A story wait for each other.");
    }
    m_turns.resize(m_parts.size());
    for (size_t turn = 0; turn < m_order.size(); turn++){
        m_turns[m_order[turn]] = turn;
    }
}

namespace{

const std::string& file_named(const std::string& name){
    const std::vector<std::pair<std::string, std::string>>& files = lza_story_plan_json();
    const auto found = std::find_if(files.begin(), files.end(), [&](const auto& file){
        return file.first == name;
    });
    if (found == files.end()){
        throw ParseException(std::format("The program has no {}.json.", name));
    }
    return found->second;
}

} // namespace

const StoryPlan& StoryPlan::instance(){
    static const StoryPlan plan(file_named("main-story"));
    return plan;
}
const StoryPlan& StoryPlan::mega_dimension(){
    static const StoryPlan plan(file_named("mega-dimension"));
    return plan;
}

const PlanMission* StoryPlan::mission(int number) const{
    const auto found = std::find_if(m_missions.begin(), m_missions.end(), [&](const PlanMission& mission){
        return mission.number == number;
    });
    return found == m_missions.end() ? nullptr : &*found;
}

std::vector<int> StoryPlan::others_of(int number) const{
    for (size_t c = 0; c < m_parts.size(); c++){
        std::vector<int> others = m_parts[c].after;
        const auto here = std::find(others.begin(), others.end(), number);
        const bool halfway = m_parts[c].mission == number && mission(number)->begin != c && !others.empty();
        if (halfway){
            return others;
        }
        if (here != others.end()){
            others.erase(here);
            return others;
        }
    }
    return {};
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
