/*  Legends: Z-A Story Generator: the story
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <utility>
#include "../../FRLGStoryGen/Source/Json.h"
#include "Story.h"

namespace PokemonAutomation{
namespace LZAStoryGen{

using FRLGStoryGen::Json;


void Mistakes::add(const std::string& file, int mission, const std::string& part, const std::string& what){
    std::string line = file;
    if (mission > 0){
        line += ", mission " + std::to_string(mission);
    }
    if (!part.empty()){
        line += ", \"" + part + "\"";
    }
    m_lines.push_back(line + ": " + what);
}
void Mistakes::add(const Mission& mission, const Part& part, const std::string& what){
    add(mission.file, mission.number, part.name, what);
}


namespace{


//  A "climb" that the map knows nothing of.
constexpr const char* LADDER = "ladder";

//  The plan has the first name of each.
constexpr std::pair<const char*, Step::Kind> STEPS[] = {
    {"walk", Step::Kind::WALK},
    {"line", Step::Kind::LINE},
    {"roof", Step::Kind::ROOF},
    {"climb", Step::Kind::CLIMB},
    {"lift", Step::Kind::LIFT},
    {"drop", Step::Kind::DROP},
    {"glide", Step::Kind::GLIDE},
    {"hit", Step::Kind::HIT},
    {"press", Step::Kind::PRESS},
    {LADDER, Step::Kind::CLIMB},
};

constexpr std::pair<const char*, Part::Kind> KINDS[] = {
    {"talk", Part::Kind::TALK},
    {"points", Part::Kind::POINTS},
    {"catch", Part::Kind::CATCH},
    {"beat", Part::Kind::BEAT},
    {"donuts", Part::Kind::DONUTS},
    {"survey", Part::Kind::SURVEY},
    {"arena", Part::Kind::ARENA},
};

//  As the program knows them.
constexpr const char* SPECIAL_DONUTS[] = {"bad-dreams", "omega", "alpha", "delta"};

std::string main_mission(int number){
    return "Main Mission " + std::to_string(number);
}

constexpr const char* DIRECTIONS[] = {
    "north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west",
};


//  ---- reading ----

//  One object of a story file. What is wrong in it goes to the mistakes, and
//  the reading goes on with what it is when left out.
class Reader{
public:
    Reader(const std::string& file, int mission, const std::string& part, Mistakes& mistakes)
        : m_file(file), m_mission(mission), m_part(part), m_mistakes(mistakes)
    {}

    void mistake(const std::string& what) const{
        m_mistakes.add(m_file, m_mission, m_part, what);
    }

    bool is_object(const Json& json, const std::string& what, std::initializer_list<const char*> known) const{
        if (!json.is_object()){
            mistake(what + " has to be in { }");
            return false;
        }
        std::vector<std::string> keys;
        for (const auto& member : json.members()){
            const std::string& key = member.first;
            if (std::find(known.begin(), known.end(), key) == known.end()){
                mistake("unknown key \"" + key + "\" in " + what);
            }else if (std::find(keys.begin(), keys.end(), key) != keys.end()){
                mistake("\"" + key + "\" is there twice in " + what);
            }
            keys.push_back(key);
        }
        return true;
    }

    //  Left out: "".
    std::string text_of(const Json& json, const char* key) const{
        const Json* const found = json.get(key);
        if (found == nullptr){
            return "";
        }
        return as_text(*found, std::string("\"") + key + "\"");
    }
    std::string needed_text(const Json& json, const char* key) const{
        if (json.get(key) == nullptr){
            mistake(std::string("\"") + key + "\" is missing");
        }
        return text_of(json, key);
    }
    std::string as_text(const Json& json, const std::string& what) const{
        if (!json.is_string() || json.as_string().find_first_not_of(' ') == std::string::npos){
            mistake(what + " has to be a text");
            return "";
        }
        const std::string& text = json.as_string();
        if (std::any_of(text.begin(), text.end(), [](char letter){ return (unsigned char)letter < ' '; })){
            mistake(what + " has to be one line");
        }
        return text;
    }

    bool yes_or_no(const Json& json, const char* key, bool left_out) const{
        const Json* const found = json.get(key);
        if (found == nullptr){
            return left_out;
        }
        if (!found->is_bool()){
            mistake(std::string("\"") + key + "\" has to be true or false");
            return left_out;
        }
        return found->as_bool();
    }

    //  Left out, or not a number: 0.
    int number(const Json* json, const std::string& what, int most) const{
        if (json == nullptr){
            return 0;
        }
        if (!json->is_int() || json->as_int() < 1 || json->as_int() > most){
            mistake(what + " has to be a whole number from 1 to " + std::to_string(most));
            return 0;
        }
        return (int)json->as_int();
    }

    //  Its items; none when it is left out.
    const std::vector<Json>& list(const Json& json, const char* key) const{
        static const std::vector<Json> NONE;
        const Json* const found = json.get(key);
        if (found == nullptr){
            return NONE;
        }
        if (!found->is_array() || found->size() == 0){
            mistake(std::string("\"") + key + "\" has to be a list in [ ] with something in it");
            return NONE;
        }
        return found->items();
    }

private:
    const std::string& m_file;
    int m_mission;
    const std::string& m_part;
    Mistakes& m_mistakes;
};

constexpr int MOST_MISSIONS = 999;

bool is_number(const Json& json){
    return json.is_int() || json.is_float();
}

std::optional<double> read_direction(const Json& json){
    if (is_number(json) && json.as_double() >= 0 && json.as_double() <= 360){
        return json.as_double() < 360 ? json.as_double() : 0;
    }
    if (json.is_string()){
        const auto found = std::find(std::begin(DIRECTIONS), std::end(DIRECTIONS), json.as_string());
        if (found != std::end(DIRECTIONS)){
            return (double)(found - std::begin(DIRECTIONS)) * 360 / (double)std::size(DIRECTIONS);
        }
    }
    return std::nullopt;
}

Step read_step(const Json& json, const std::string& what, const Reader& reader){
    Step step;
    step.whole = false;
    if (!json.is_array() || json.size() == 0 || !json.items()[0].is_string()){
        reader.mistake(what + " has to be a list that begins with the name of the step");
        return step;
    }
    const std::vector<Json>& items = json.items();
    const std::string& name = items[0].as_string();
    const auto found = std::find_if(std::begin(STEPS), std::end(STEPS), [&](const auto& known){
        return name == known.first;
    });
    if (found == std::end(STEPS)){
        reader.mistake(what + ": unknown step \"" + name + "\"");
        return step;
    }
    step.kind = found->second;
    const bool climb = step.kind == Step::Kind::CLIMB;
    step.mapped = name != LADDER;
    const std::string who = what + " (" + name + ")";
    if (items.size() < (step.mapped ? 3u : 4u) || items.size() > (climb ? 4u : 3u) || !is_number(items[1]) || !is_number(items[2])){
        reader.mistake(who + " has to be [\"" + name + "\", east, south" + (!climb ? "]" : step.mapped ? "] or with a direction after it" : ", a direction]"));
        return step;
    }
    step.place = {items[1].as_double(), items[2].as_double()};
    if (items.size() == 4){
        step.degrees = read_direction(items[3]);
        if (!step.degrees){
            reader.mistake(who + ": the direction has to be north, north-east ... or 0 to 360 degrees");
            return step;
        }
    }
    step.whole = true;
    return step;
}

std::optional<Donuts> read_donuts(const Json& json, const Reader& reader){
    const Json* const found = json.get("donuts");
    if (found == nullptr || !reader.is_object(*found, "\"donuts\"", {"count", "stars", "berries", "special"})){
        return std::nullopt;
    }
    constexpr int MOST_DONUTS = 20;
    constexpr int MOST_STARS = 5;
    constexpr int LEAST_BERRIES = 3;
    constexpr int MOST_BERRIES = 8;
    Donuts donuts;
    donuts.count = reader.number(found->get("count"), "\"count\" of the donuts", MOST_DONUTS);
    donuts.stars = reader.number(found->get("stars"), "\"stars\" of the donuts", MOST_STARS);
    donuts.berries = reader.number(found->get("berries"), "\"berries\" of the donuts", MOST_BERRIES);
    donuts.special = reader.text_of(*found, "special");
    if (donuts.berries < LEAST_BERRIES){
        reader.mistake("\"berries\" of the donuts has to be 3 to 8");
    }
    if (donuts.special.empty()){
        if (donuts.count == 0){
            reader.mistake("\"count\" of the donuts is missing");
        }
    }else{
        donuts.count = 1;
        if (std::find(std::begin(SPECIAL_DONUTS), std::end(SPECIAL_DONUTS), donuts.special) == std::end(SPECIAL_DONUTS)){
            reader.mistake("unknown \"special\" donut \"" + donuts.special + "\"");
        }
    }
    return donuts;
}

Part read_part(const Json& json, const std::string& file, int mission, const std::string& which, Mistakes& mistakes){
    Part part;
    const Json* const name = json.get("name");
    part.name = name != nullptr && name->is_string() && !name->as_string().empty() ? name->as_string() : which;
    const Reader reader(file, mission, part.name, mistakes);
    if (!reader.is_object(json, "the part", {
        "name", "at", "kind", "marker", "side", "wild", "after", "ways", "rows", "donuts", "points", "by_hand", "guide", "sure"
    })){
        return part;
    }
    static_cast<void>(reader.needed_text(json, "name"));

    if (const std::string kind = reader.text_of(json, "kind"); !kind.empty()){
        const auto found = std::find_if(std::begin(KINDS), std::end(KINDS), [&](const auto& known){
            return kind == known.first;
        });
        if (found != std::end(KINDS)){
            part.kind = found->second;
        }else{
            reader.mistake("unknown kind \"" + kind + "\": it is talk, points, catch, beat, donuts, survey or arena");
        }
    }
    const bool survey = part.kind == Part::Kind::SURVEY;
    part.donuts = read_donuts(json, reader);
    const bool needs_donuts = survey || part.kind == Part::Kind::DONUTS || part.kind == Part::Kind::ARENA;
    if (needs_donuts != part.donuts.has_value()){
        reader.mistake(needs_donuts ? "\"donuts\" is missing" : "\"donuts\" is only for donuts, a survey and an arena");
    }
    part.points = reader.number(json.get("points"), "\"points\"", 1000000);
    if (survey != (part.points > 0)){
        reader.mistake(survey ? "\"points\" is missing" : "\"points\" is only for a survey");
    }

    const Json* const at = json.get("at");
    if (at == nullptr){
        if (part.kind != Part::Kind::POINTS && !survey){
            reader.mistake("\"at\" is missing");
        }else if (json.get("ways") != nullptr){
            reader.mistake("a part with ways needs \"at\" too");
        }
    }else if (!at->is_array() || at->size() != 2 || !is_number(at->items()[0]) || !is_number(at->items()[1])){
        reader.mistake("\"at\" has to be [east, south]");
    }else{
        part.at = Place{at->items()[0].as_double(), at->items()[1].as_double()};
        if (survey){
            reader.mistake("a survey is at no place of its own: \"at\" has to go");
        }
    }

    part.marker = reader.yes_or_no(json, "marker", true);
    if (survey && part.marker){
        reader.mistake("no marker leads to a survey: \"marker\" has to be false");
    }
    part.side = reader.yes_or_no(json, "side", false);
    part.wild = reader.yes_or_no(json, "wild", false);
    if (part.wild && part.kind != Part::Kind::CATCH){
        reader.mistake("\"wild\" is only for a Pokemon to catch");
    }
    if (part.kind == Part::Kind::CATCH && !part.marker && !part.wild){
        reader.mistake("a Pokemon to catch without a marker is a wild one: \"wild\" is missing");
    }
    for (const Json& number : reader.list(json, "after")){
        part.after.push_back(reader.number(&number, "a mission of \"after\"", MOST_MISSIONS));
    }

    for (const Json& steps : reader.list(json, "ways")){
        const std::string which_way = "way " + std::to_string(part.ways.size() + 1);
        Way way;
        if (!steps.is_array() || steps.size() == 0){
            reader.mistake(which_way + " has to be a list of steps");
        }else{
            for (const Json& step : steps.items()){
                way.push_back(read_step(step, which_way + ", step " + std::to_string(way.size() + 1), reader));
            }
        }
        part.ways.push_back(std::move(way));
    }
    for (const Json& row : reader.list(json, "rows")){
        constexpr int MOST_ROWS = 50;
        if (row.is_array() && row.size() == 2){
            part.rows.push_back({
                reader.number(&row.items()[1], "a row of a menu", MOST_ROWS), reader.number(&row.items()[0], "how many rows a menu has", MOST_ROWS)
            });
            if (part.rows.back().row > part.rows.back().of){
                reader.mistake("a menu of " + std::to_string(part.rows.back().of) + " rows has no row " + std::to_string(part.rows.back().row));
            }
        }else{
            part.rows.push_back({reader.number(&row, "a row of a menu", MOST_ROWS)});
        }
    }
    part.by_hand = reader.text_of(json, "by_hand");
    part.guide = reader.text_of(json, "guide");
    if (const std::string sure = reader.text_of(json, "sure"); sure == "low"){
        part.not_sure = true;
    }else if (!sure.empty() && sure != "medium" && sure != "high"){
        reader.mistake("unknown \"sure\": \"" + sure + "\": it is high, medium or low");
    }
    return part;
}

Mission read_mission(const Json& json, const std::string& file, Mistakes& mistakes){
    Mission mission;
    mission.file = file;
    const std::string no_part;
    const Json* const number = json.get("mission");
    mission.number = Reader(file, 0, no_part, mistakes).number(number, "\"mission\"", MOST_MISSIONS);
    const Reader reader(file, mission.number, no_part, mistakes);
    if (!reader.is_object(json, "the mission", {"mission", "name", "title", "level", "before", "parts"})){
        return mission;
    }
    mission.name = reader.text_of(json, "name");
    if (mission.name.empty()){
        mission.name = main_mission(mission.number);
    }
    mission.title = reader.needed_text(json, "title");
    if (number == nullptr){
        reader.mistake("the mission \"" + mission.title + "\" has no \"mission\", its number");
    }
    mission.level = reader.number(json.get("level"), "\"level\"", 300);
    for (const Json& line : reader.list(json, "before")){
        mission.before.push_back(reader.as_text(line, "a line of \"before\""));
    }
    if (json.get("parts") == nullptr){
        reader.mistake("\"parts\" is missing");
    }
    for (const Json& part : reader.list(json, "parts")){
        mission.parts.push_back(read_part(part, file, mission.number, "part " + std::to_string(mission.parts.size() + 1), mistakes));
    }
    return mission;
}

//  "JSON: expected a key at offset 812" says less than the line it is in.
std::string with_line(const std::string& what, const std::string& text){
    const std::string AT = " at offset ";
    const size_t begin = what.rfind(AT);
    if (begin == std::string::npos){
        return what;
    }
    const size_t offset = std::min((size_t)std::strtoull(what.c_str() + begin + AT.size(), nullptr, 10), text.size());
    return what.substr(0, begin) + " in line " + std::to_string(std::count(text.begin(), text.begin() + (std::ptrdiff_t)offset, '\n') + 1);
}


} // namespace


const char* name_of(Step::Kind kind){
    for (const auto& step : STEPS){
        if (step.second == kind){
            return step.first;
        }
    }
    return "";
}


std::vector<Mission> read_story(const std::string& folder, const std::string& prefix, Mistakes& mistakes){
    std::vector<std::filesystem::path> files;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder)){
        const std::string name = entry.path().filename().string();
        if (name.starts_with(prefix + "-") && name.ends_with(".json")){
            files.push_back(entry.path());
        }
    }
    //  The order in which a folder lists its files is not the same everywhere.
    std::sort(files.begin(), files.end());

    std::vector<Mission> missions;
    for (const std::filesystem::path& path : files){
        const std::string file = path.filename().string();
        const std::string text = FRLGStoryGen::read_file(path.string());
        Json json;
        try{
            json = Json::parse(text);
        }catch (const FRLGStoryGen::JsonError& e){
            mistakes.add(file, 0, "", with_line(e.what(), text));
            continue;
        }
        const std::string no_part;
        const Reader reader(file, 0, no_part, mistakes);
        if (!reader.is_object(json, "the file", {"missions"})){
            continue;
        }
        if (json.get("missions") == nullptr){
            reader.mistake("\"missions\" is missing");
        }
        for (const Json& mission : reader.list(json, "missions")){
            missions.push_back(read_mission(mission, file, mistakes));
        }
    }
    if (files.empty()){
        mistakes.add(folder, 0, "", "has no file " + prefix + "-*.json");
    }

    std::stable_sort(missions.begin(), missions.end(), [](const Mission& a, const Mission& b){
        return a.number < b.number;
    });
    for (size_t c = 1; c < missions.size(); c++){
        if (missions[c].number > 0 && missions[c].number == missions[c - 1].number){
            mistakes.add(missions[c].file, missions[c].number, "", "this mission is in " + missions[c - 1].file + " too");
        }
    }
    return missions;
}


void check_order(const std::vector<Mission>& missions, Mistakes& mistakes){
    //  As the program does it: always the first mission that can go on.
    std::vector<size_t> done(missions.size(), 0);
    const auto complete = [&](int number){
        for (size_t c = 0; c < missions.size(); c++){
            if (missions[c].number == number){
                return done[c] == missions[c].parts.size();
            }
        }
        return false;
    };
    for (size_t c = 0; c < missions.size();){
        const std::vector<Part>& parts = missions[c].parts;
        if (done[c] < parts.size() && std::all_of(parts[done[c]].after.begin(), parts[done[c]].after.end(), complete)){
            done[c]++;
            c = 0;
        }else{
            c++;
        }
    }
    for (size_t c = 0; c < missions.size(); c++){
        if (done[c] < missions[c].parts.size()){
            mistakes.add(missions[c], missions[c].parts[done[c]], "waits in \"after\" for a mission that is not in the story, or that waits for this one");
        }
    }
    std::vector<int> waited_for;
    for (const Mission& mission : missions){
        for (const Part& part : mission.parts){
            for (const int number : part.after){
                if (std::find(waited_for.begin(), waited_for.end(), number) != waited_for.end()){
                    mistakes.add(mission, part, "mission " + std::to_string(number) + " is in the \"after\" of two parts");
                }
                waited_for.push_back(number);
            }
        }
    }
}


//  ---- the plan ----

namespace{

const char* name_of(Part::Kind kind){
    for (const auto& known : KINDS){
        if (known.second == kind){
            return known.first;
        }
    }
    return "";
}

Json place_json(const Place& place){
    return Json{rounded(place.east), rounded(place.south)};
}

Json step_json(const Step& step){
    //  A ladder is walked to on the side that the player comes from.
    constexpr double IN_FRONT = 1.5;
    const Place place = step.kind == Step::Kind::CLIMB ? moved(step.place, *step.degrees, -IN_FRONT) : step.place;
    Json json{name_of(step.kind), rounded(place.east), rounded(place.south)};
    if (step.kind == Step::Kind::CLIMB){
        json.push_back(rounded(*step.degrees));
    }
    return json;
}

//  Without what is left out in the program too.
Json part_json(const Part& part){
    Json json = Json::object();
    json["name"] = part.name;
    if (part.at){
        json["at"] = place_json(*part.at);
    }
    if (part.kind != Part::Kind::TALK){
        json["kind"] = name_of(part.kind);
    }
    if (part.points > 0){
        json["points"] = part.points;
    }
    if (part.donuts){
        Json donuts = FRLGStoryGen::obj({{"count", part.donuts->count}, {"berries", part.donuts->berries}});
        if (part.donuts->stars > 0){
            donuts["stars"] = part.donuts->stars;
        }
        if (!part.donuts->special.empty()){
            donuts["special"] = part.donuts->special;
        }
        json["donuts"] = donuts;
    }
    if (!part.marker){
        json["marker"] = false;
    }
    if (part.side){
        json["side"] = true;
    }
    if (part.wild){
        json["wild"] = true;
    }
    if (!part.after.empty()){
        Json after = Json::array();
        for (const int number : part.after){
            after.push_back(number);
        }
        json["after"] = after;
    }
    if (!part.rows.empty()){
        Json rows = Json::array();
        for (const Row& row : part.rows){
            rows.push_back(row.of == 0 ? Json(row.row) : Json{row.of, row.row});
        }
        json["rows"] = rows;
    }
    if (!part.by_hand.empty()){
        json["by_hand"] = part.by_hand;
    }
    if (!part.ways.empty()){
        Json ways = Json::array();
        for (const Way& way : part.ways){
            Json steps = Json::array();
            for (const Step& step : way){
                steps.push_back(step_json(step));
            }
            ways.push_back(steps);
        }
        json["ways"] = ways;
    }
    return json;
}

} // namespace


std::string plan_text(const std::vector<Mission>& missions, const std::string& prefix){
    const std::string story = prefix == "main" ? "The main story" : "The story of Story/" + prefix + "-*.json";
    const Json about(
        story + " of Legends: Z-A: where each part of it happens, and the ways there that the minimap does not show."
        " Written by SerialPrograms/Tools/LZAStoryGen; do not edit."
    );
    //  A line per part, so that a change of the story reads as the parts that
    //  changed.
    std::string text = "{\n \"about\": " + about.dump_ordered() + ",\n \"missions\": [\n";
    for (size_t c = 0; c < missions.size(); c++){
        const Mission& mission = missions[c];
        Json head = FRLGStoryGen::obj({{"mission", mission.number}});
        if (mission.name != main_mission(mission.number)){
            head["name"] = mission.name;
        }
        head["title"] = mission.title;
        if (mission.level > 0){
            head["level"] = mission.level;
        }
        std::string line = head.dump_ordered();
        line.pop_back();    //  Its }.
        text += "  " + line + ",\"parts\":[\n";
        for (size_t i = 0; i < mission.parts.size(); i++){
            text += "   " + part_json(mission.parts[i]).dump_ordered() + (i + 1 < mission.parts.size() ? ",\n" : "\n");
        }
        text += c + 1 < missions.size() ? "  ]},\n" : "  ]}\n";
    }
    return text + " ]\n}\n";
}


//  ---- the guide ----

namespace{

constexpr const char* BEGIN_MARK = "<!-- lza-storygen:begin -->";
constexpr const char* END_MARK = "<!-- lza-storygen:end -->";

//  A | would end the cell of a table.
std::string in_cell(const std::string& text){
    std::string out;
    for (const char letter : text){
        if (letter == '|'){
            out += '\\';
        }
        out += letter;
    }
    return out;
}

std::string as_sentence(std::string text){
    if (text.empty()){
        return text;
    }
    if (text[0] >= 'a' && text[0] <= 'z'){
        text[0] = (char)(text[0] - 'a' + 'A');
    }
    if (std::string(".!?").find(text.back()) == std::string::npos){
        text += '.';
    }
    return text;
}

std::string with_commas(int number){
    std::string text = std::to_string(number);
    for (size_t place = text.size(); place > 3;){
        place -= 3;
        text.insert(place, ",");
    }
    return text;
}

//  "2 donuts of 3 stars or more, with at most 6 berries each"
std::string in_words(const Donuts& donuts){
    if (!donuts.special.empty()){
        return "the special donut";
    }
    std::string text = donuts.count == 1 ? "a donut" : std::to_string(donuts.count) + " donuts";
    if (donuts.stars > 0){
        text += " of " + std::to_string(donuts.stars) + (donuts.stars == 1 ? " star or more" : " stars or more");
    }
    return text + ", with at most " + std::to_string(donuts.berries) + " berries" + (donuts.count == 1 ? "" : " each");
}

//  "Main Missions 4, 5 and 6"
std::string in_words(const std::vector<std::string>& missions){
    //  They are all of one kind, and end with their numbers.
    const auto space = [](const std::string& name){
        return std::min(name.rfind(' '), name.size());
    };
    std::string text = missions[0].substr(0, space(missions[0])) + (missions.size() > 1 ? "s" : "");
    for (size_t c = 0; c < missions.size(); c++){
        text += c == 0 ? "" : c + 1 < missions.size() ? "," : " and";
        text += missions[c].substr(space(missions[c]));
    }
    return text;
}

std::string what_happens(const Part& part, const std::vector<Mission>& missions){
    std::string text = "**" + as_sentence(part.name) + "**";
    if (!part.guide.empty()){
        text += " " + as_sentence(part.guide);
    }
    if (part.kind == Part::Kind::CATCH){
        text += " *A Pokémon to catch.*";
    }else if (part.kind == Part::Kind::BEAT){
        text += " *A wild Pokémon to beat.*";
    }else if (part.kind == Part::Kind::ARENA){
        text += " *A Rogue Mega Pokémon to beat and catch.*";
    }
    if (!part.after.empty()){
        std::vector<std::string> names;
        for (const int number : part.after){
            names.push_back(std::find_if(missions.begin(), missions.end(), [&](const Mission& mission){
                return mission.number == number;
            })->name);
        }
        text += " *After " + in_words(names);
        text += part.after.size() > 1 ? ", in any order.*" : ".*";
    }
    if (part.side){
        text += " *Part of a side mission.*";
    }
    return text;
}

//  "over the roofs: ladder, glide"
std::string how_it_goes(const Way& way){
    bool high = false;
    std::vector<std::string> names;
    for (const Step& step : way){
        const char* name = nullptr;
        switch (step.kind){
        case Step::Kind::WALK:                                          break;
        case Step::Kind::LINE:                  name = "passage";       break;
        case Step::Kind::ROOF:  high = true;                            break;
        case Step::Kind::CLIMB: high = true;    name = "ladder";        break;
        case Step::Kind::LIFT:  high = true;    name = "Holovator";     break;
        case Step::Kind::DROP:                  name = "drop";          break;
        case Step::Kind::GLIDE: high = true;    name = "glide";         break;
        case Step::Kind::HIT:                   name = "something to break"; break;
        case Step::Kind::PRESS:                                         break;
        }
        if (name != nullptr && (names.empty() || names.back() != name)){
            names.push_back(name);
        }
    }
    std::string text = high ? "over the roofs" : "through the streets";
    for (size_t c = 0; c < names.size(); c++){
        text += (c == 0 ? ": " : ", ") + names[c];
    }
    return text;
}

std::string how_it_gets_there(const Part& part){
    std::string text;
    if (part.kind == Part::Kind::POINTS){
        text = "battles in the Z-A Royale at night until the story goes on";
    }else if (part.kind == Part::Kind::SURVEY){
        text = "makes " + in_words(*part.donuts) + ", goes to the distortions that the map shows, and does the tasks in Hyperspace until the survey has " +
            with_commas(part.points) + " points";
    }else if (part.kind == Part::Kind::DONUTS){
        text = "flies to Hotel Z and has Ansha make " + in_words(*part.donuts);
    }else if (part.ways.empty()){
        text = "through the streets";
    }else{
        text = how_it_goes(part.ways[0]);
        if (part.ways.size() > 1){
            text += part.ways.size() == 2 ? " (and another way)" : " (and " + std::to_string(part.ways.size() - 1) + " other ways)";
        }
    }
    if (!part.marker){
        text += "; by itself, without a marker";
    }
    text = as_sentence(text);
    if (!part.by_hand.empty()){
        text += " By hand, when the program does not get past it: " + as_sentence(part.by_hand);
    }
    return text;
}

std::vector<std::string> chapters(const std::vector<Mission>& missions){
    std::vector<std::string> lines;
    for (const Mission& mission : missions){
        lines.push_back("");
        lines.push_back("### " + mission.name + ": " + mission.title);
        lines.push_back("");
        if (!mission.before.empty()){
            lines.push_back("Before it:");
            lines.push_back("");
            for (const std::string& line : mission.before){
                lines.push_back("- " + as_sentence(line));
            }
            lines.push_back("");
        }
        lines.push_back("| # | What happens | How the program gets there | How sure |");
        lines.push_back("|---|---|---|---|");
        for (size_t c = 0; c < mission.parts.size(); c++){
            const Part& part = mission.parts[c];
            lines.push_back(
                "| " + std::to_string(c + 1) + " | " + in_cell(what_happens(part, missions)) + " | " + in_cell(how_it_gets_there(part)) +
                (part.not_sure ? " | not sure |" : " | |")
            );
        }
    }
    lines.push_back("");
    return lines;
}

//  Where the line with `mark` begins.
size_t line_with(const std::string& text, const std::string& mark){
    std::optional<size_t> found;
    for (size_t begin = 0; begin < text.size();){
        const size_t end = std::min(text.find('\n', begin), text.size());
        const size_t last = text.find_last_not_of(" \r\n", end);
        if (last != std::string::npos && last >= begin && text.compare(begin, last + 1 - begin, mark) == 0){
            if (found){
                throw std::runtime_error("The guide has the line " + mark + " twice.");
            }
            found = begin;
        }
        begin = end + 1;
    }
    if (!found){
        throw std::runtime_error("The guide has no line " + mark);
    }
    return *found;
}

} // namespace


std::string with_chapters(const std::string& guide, const std::vector<Mission>& missions){
    const size_t begin = line_with(guide, BEGIN_MARK);
    const size_t end = line_with(guide, END_MARK);
    if (end < begin){
        throw std::runtime_error(std::string("The guide has ") + END_MARK + " before " + BEGIN_MARK);
    }
    const size_t after_begin = guide.find('\n', begin) + 1;
    const std::string line_end = guide[after_begin - 2] == '\r' ? "\r\n" : "\n";
    std::string text = guide.substr(0, after_begin);
    for (const std::string& line : chapters(missions)){
        text += line + line_end;
    }
    return text + guide.substr(end);
}



}
}
