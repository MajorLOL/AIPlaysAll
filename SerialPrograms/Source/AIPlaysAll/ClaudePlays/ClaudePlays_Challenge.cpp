/*  AIPlaysAll AI Plays: challenge rules (Nuzlocke, a solo run and more)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <utility>
#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QSaveFile>
#include <QString>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ClaudePlays_Challenge.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace Challenge{


namespace{

struct RuleRow{
    Rule rule;
    bool Rules::* flag;
    const char* name;
    //  For the AI.
    const char* words;
};
const RuleRow RULES[] = {
    {Rule::FAINTED_IS_GONE, &Rules::fainted_is_gone, "a Pokemon that fainted may not be used again",
        "A Pokemon that fainted is gone for good. It may not fight again and not be revived. Put it in the PC the next "
        "time you are in a Pokemon Center, before the nurse heals the party (she would bring it back)."},
    {Rule::FIRST_OF_AREA, &Rules::first_of_area, "only the first wild Pokemon of each area may be caught",
        "Only the first wild Pokemon of each area may be caught (a route, a cave with all its floors, a town's water). If "
        "it faints or gets away, there is none from that area. Areas count from your first ball on. Pokemon that people "
        "give you are allowed."},
    {Rule::NICKNAMES, &Rules::nicknames, "every Pokemon gets a nickname",
        "Every Pokemon gets a nickname: say YES when the game asks, and write one (A types the letter under the cursor, "
        "START goes to OK)."},
    {Rule::SOLO, &Rules::solo, "only the starter fights",
        "Only the starter fights. Others may come along for the HM moves, but do not take part in battles."},
    {Rule::NO_BATTLE_ITEMS, &Rules::no_battle_items, "no items in battle",
        "No items from the bag in battle, except for a ball to catch a Pokemon with. (What a Pokemon holds is allowed.)"},
    {Rule::NO_BOUGHT_HEALING, &Rules::no_bought_healing, "no healing items from a shop",
        "Buy no healing items: nothing that gives HP back, cures a condition or revives. What you find may be used."},
    {Rule::LEVEL_LIMIT, &Rules::level_limit, "nobody above the highest level of the next gym leader",
        "No Pokemon may fight that is above the highest level of the next gym leader. The limit rises with each badge."},
    {Rule::SET_MODE, &Rules::set_mode, "no free switch between a trainer's Pokemon",
        "When a trainer is about to send in the next Pokemon and the game asks whether you will change yours, the answer is "
        "always NO."},
    {Rule::END_OF_RUN, &Rules::end_of_run, "the run is over when all have fainted",
        "When all your Pokemon have fainted, the run is over, and so is this session."},
};

const char* const GONE = " (challenge rule: a Pokemon that fainted may not be used again)";
const char* const SOLO = " (challenge rule: only the starter fights)";

std::string joined(const std::vector<std::string>& parts, const char* between){
    std::string text;
    for (const std::string& part : parts){
        text += (text.empty() ? "" : between) + part;
    }
    return text;
}

void add_sentence(std::string& text, const std::string& sentence){
    if (!sentence.empty()){
        text += (text.empty() ? "" : " ") + sentence;
    }
}

}


bool Rules::any() const{
    return !rules_that_are_on(*this).empty();
}
bool Rules::has(Rule rule) const{
    for (const RuleRow& row : RULES){
        if (row.rule == rule){
            return this->*row.flag;
        }
    }
    return false;
}
const char* rule_name(Rule rule){
    for (const RuleRow& row : RULES){
        if (row.rule == rule){
            return row.name;
        }
    }
    return "";
}
std::vector<Rule> rules_that_are_on(const Rules& rules){
    std::vector<Rule> list;
    for (const RuleRow& row : RULES){
        if (rules.*row.flag){
            list.push_back(row.rule);
        }
    }
    return list;
}


std::string Monster::name() const{
    const std::string kind =
        !species_name.empty() ? species_name :
        species > 0 ? "Pokemon #" + std::to_string(species) :
        std::string("a Pokemon");
    return nickname.empty() ? kind : nickname + " (" + kind + ")";
}


//  The families of more than one, by their numbers in the National Pokedex, each ended by a 0. The first of each stands for the family.
int family_of(int species){
    static const std::uint16_t FAMILIES[] = {
        1, 2, 3, 0, 4, 5, 6, 0, 7, 8, 9, 0, 10, 11, 12, 0, 13, 14, 15, 0, 16, 17, 18, 0,
        19, 20, 0, 21, 22, 0, 23, 24, 0, 25, 26, 172, 0, 27, 28, 0, 29, 30, 31, 0, 32, 33, 34, 0,
        35, 36, 173, 0, 37, 38, 0, 39, 40, 174, 0, 41, 42, 169, 0, 43, 44, 45, 182, 0, 46, 47, 0, 48, 49, 0,
        50, 51, 0, 52, 53, 0, 54, 55, 0, 56, 57, 0, 58, 59, 0, 60, 61, 62, 186, 0, 63, 64, 65, 0,
        66, 67, 68, 0, 69, 70, 71, 0, 72, 73, 0, 74, 75, 76, 0, 77, 78, 0, 79, 80, 199, 0, 81, 82, 0,
        84, 85, 0, 86, 87, 0, 88, 89, 0, 90, 91, 0, 92, 93, 94, 0, 95, 208, 0, 96, 97, 0, 98, 99, 0,
        100, 101, 0, 102, 103, 0, 104, 105, 0, 106, 107, 236, 237, 0, 109, 110, 0, 111, 112, 0, 113, 242, 0,
        116, 117, 230, 0, 118, 119, 0, 120, 121, 0, 123, 212, 0, 124, 238, 0, 125, 239, 0, 126, 240, 0,
        129, 130, 0, 133, 134, 135, 136, 196, 197, 0, 137, 233, 0, 138, 139, 0, 140, 141, 0, 147, 148, 149, 0,
        152, 153, 154, 0, 155, 156, 157, 0, 158, 159, 160, 0, 161, 162, 0, 163, 164, 0, 165, 166, 0, 167, 168, 0,
        170, 171, 0, 175, 176, 0, 177, 178, 0, 179, 180, 181, 0, 183, 184, 298, 0, 187, 188, 189, 0, 191, 192, 0,
        194, 195, 0, 202, 360, 0, 204, 205, 0, 209, 210, 0, 216, 217, 0, 218, 219, 0, 220, 221, 0, 223, 224, 0,
        228, 229, 0, 231, 232, 0, 246, 247, 248, 0,
        252, 253, 254, 0, 255, 256, 257, 0, 258, 259, 260, 0, 261, 262, 0, 263, 264, 0, 265, 266, 267, 268, 269, 0,
        270, 271, 272, 0, 273, 274, 275, 0, 276, 277, 0, 278, 279, 0, 280, 281, 282, 0, 283, 284, 0, 285, 286, 0,
        287, 288, 289, 0, 290, 291, 292, 0, 293, 294, 295, 0, 296, 297, 0, 300, 301, 0, 304, 305, 306, 0,
        307, 308, 0, 309, 310, 0, 316, 317, 0, 318, 319, 0, 320, 321, 0, 322, 323, 0, 325, 326, 0,
        328, 329, 330, 0, 331, 332, 0, 333, 334, 0, 339, 340, 0, 341, 342, 0, 343, 344, 0, 345, 346, 0, 347, 348, 0,
        349, 350, 0, 353, 354, 0, 355, 356, 0, 361, 362, 0, 363, 364, 365, 0, 366, 367, 368, 0,
        371, 372, 373, 0, 374, 375, 376, 0,
    };
    int first = 0;
    for (const std::uint16_t number : FAMILIES){
        if (number == 0){
            first = 0;
            continue;
        }
        if (first == 0){
            first = number;
        }
        if (number == species){
            return first;
        }
    }
    return species;
}



bool State::operator==(const State& other) const{
    const auto same_fallen = [](const auto& x, const auto& y){
        return x.first == y.first && x.second.name == y.second.name &&
            x.second.level == y.second.level && x.second.area == y.second.area;
    };
    const auto same_area = [](const auto& x, const auto& y){
        return x.first == y.first && x.second.id == y.second.id &&
            x.second.name == y.second.name && x.second.outcome == y.second.outcome;
    };
    return
        fallen.size() == other.fallen.size() && areas.size() == other.areas.size() &&
        std::equal(fallen.begin(), fallen.end(), other.fallen.begin(), same_fallen) &&
        std::equal(areas.begin(), areas.end(), other.areas.begin(), same_area) &&
        families == other.families && starter == other.starter && starter_name == other.starter_name &&
        had_balls == other.had_balls && over == other.over;
}

JsonValue to_json(const State& state){
    JsonObject json;
    JsonObject fallen;
    for (const auto& item : state.fallen){
        JsonObject one;
        one["Name"] = item.second.name;
        one["Level"] = item.second.level;
        one["Area"] = item.second.area;
        fallen[item.first] = std::move(one);
    }
    json["Fainted"] = std::move(fallen);
    JsonObject areas;
    for (const auto& item : state.areas){
        JsonObject one;
        one["Id"] = item.second.id;
        one["First"] = item.second.name;
        one["Outcome"] = item.second.outcome;
        areas[item.first] = std::move(one);
    }
    json["Areas"] = std::move(areas);
    JsonArray families;
    for (const int family : state.families){
        families.push_back(family);
    }
    json["Families"] = std::move(families);
    json["Starter"] = state.starter;
    json["StarterName"] = state.starter_name;
    json["HadBalls"] = state.had_balls;
    json["Over"] = state.over;
    return json;
}

State from_json(const JsonValue& value){
    State state;
    const JsonObject* const json = value.to_object();
    if (json == nullptr){
        return state;
    }
    if (const JsonObject* const fallen = json->get_object("Fainted")){
        for (const auto& item : *fallen){
            if (const JsonObject* const one = item.second.to_object()){
                State::Fallen& monster = state.fallen[item.first];
                monster.name = one->get_string_default("Name");
                monster.level = (int)std::clamp<int64_t>(one->get_integer_default("Level"), 0, 100);
                monster.area = one->get_string_default("Area");
            }
        }
    }
    if (const JsonObject* const areas = json->get_object("Areas")){
        for (const auto& item : *areas){
            if (const JsonObject* const one = item.second.to_object()){
                State::Area& area = state.areas[item.first];
                area.id = one->get_string_default("Id");
                area.name = one->get_string_default("First");
                area.outcome = one->get_string_default("Outcome");
            }
        }
    }
    if (const JsonArray* const families = json->get_array("Families")){
        for (const JsonValue& family : *families){
            const int64_t number = family.to_integer_default(0);
            if (number > 0 && number < 10000){
                state.families.insert((int)number);
            }
        }
    }
    state.starter = json->get_string_default("Starter");
    state.starter_name = json->get_string_default("StarterName");
    state.had_balls = json->get_boolean_default("HadBalls", false);
    state.over = json->get_string_default("Over");
    return state;
}


namespace{

//  The file with every trainer. False: it is there and cannot be read.
bool read_file(const std::string& path, JsonObject& json, std::string& problem){
    const QString name = QString::fromStdString(path);
    if (!QFileInfo::exists(name)){
        return true;
    }
    QFile file(name);
    if (!file.open(QIODevice::ReadOnly)){
        problem = "The file of the challenges cannot be opened: " + path;
        return false;
    }
    try{
        JsonValue value = parse_json(file.readAll().toStdString());
        if (JsonObject* const object = value.to_object()){
            json = std::move(*object);
            return true;
        }
    }catch (Exception&){
    }catch (std::exception&){}
    problem = "The file of the challenges cannot be read: " + path;
    return false;
}

}

State load_state(const std::string& path, const std::string& trainer, std::string& problem){
    problem.clear();
    JsonObject json;
    if (!read_file(path, json, problem)){
        return State();
    }
    const JsonObject* const trainers = json.get_object("Trainers");
    const JsonValue* const state = trainers == nullptr ? nullptr : trainers->get_value(trainer);
    return state == nullptr ? State() : from_json(*state);
}

void save_state(const std::string& path, const std::string& trainer, const State& state, std::string& problem){
    problem.clear();
    JsonObject json;
    if (!read_file(path, json, problem)){
        //  What is in it is kept beside it, for the player.
        const QString name = QString::fromStdString(path);
        QFile::remove(name + ".unreadable");
        if (!QFile::rename(name, name + ".unreadable")){
            return;
        }
        json = JsonObject();
    }
    if (json.get_object("Trainers") == nullptr){
        json["Trainers"] = JsonObject();
    }
    json["Version"] = 1;
    (*json.get_object("Trainers"))[trainer] = to_json(state);
    //  All of it or nothing: the power can fail.
    QSaveFile file(QString::fromStdString(path));
    const std::string text = json.dump();
    if (!file.open(QIODevice::WriteOnly) || file.write(text.data(), (qint64)text.size()) != (qint64)text.size() || !file.commit()){
        problem = "The file of the challenges cannot be written: " + path;
    }
}



Run::Run(const Rules& rules, State state)
    : m_rules(rules)
    , m_state(std::move(state))
{}

bool Run::has_family(const Monster& monster) const{
    return monster.species > 0 && m_state.families.count(family_of(monster.species)) != 0;
}
bool Run::is_gone(const Monster& monster) const{
    return !monster.id.empty() && m_state.fallen.count(monster.id) != 0;
}
bool Run::everybody_is_gone(const std::vector<Monster>& party) const{
    bool somebody = false;
    for (const Monster& monster : party){
        if (monster.egg || (m_rules.solo && !m_state.starter.empty() && monster.id != m_state.starter)){
            continue;
        }
        somebody = true;
        if (monster.hp > 0 && !(m_rules.fainted_is_gone && is_gone(monster))){
            return false;
        }
    }
    return somebody;
}

std::string Run::saw_party(const std::vector<Monster>& party, const std::string& area){
    std::string news;
    if (m_rules.solo && m_state.starter.empty()){
        const Monster* starter = nullptr;
        for (const Monster& monster : party){
            if (monster.egg || monster.id.empty()){
                continue;
            }
            if (m_starters.count(family_of(monster.species)) != 0){
                starter = &monster;
                break;
            }
            starter = starter == nullptr ? &monster : starter;
        }
        if (starter != nullptr){
            m_state.starter = starter->id;
            m_state.starter_name = starter->name();
            add_sentence(news, starter->name() + " is taken for the starter: only it fights.");
        }
    }
    std::vector<std::string> nameless;
    for (const Monster& monster : party){
        if (monster.egg || monster.id.empty()){
            continue;
        }
        if (monster.species > 0){
            m_state.families.insert(family_of(monster.species));
        }
        if (monster.hp == 0 && monster.max_hp > 0 && !is_gone(monster)){
            //  (Written down without the rule too: it may be turned on later, and the
            //  report counts them.)
            State::Fallen& fallen = m_state.fallen[monster.id];
            fallen.name = monster.name();
            fallen.level = monster.level;
            fallen.area = area;
            if (m_rules.fainted_is_gone){
                add_sentence(
                    news, monster.name() + " fainted and is gone for good: put it in the PC at the next Pokemon Center, "
                    "before the nurse heals the party."
                );
            }
        }
        if (m_rules.nicknames && monster.nickname.empty() && m_nameless.insert(monster.id).second){
            nameless.push_back(monster.name());
        }
    }
    if (!nameless.empty()){
        add_sentence(
            news, "No nickname yet: " + joined(nameless, ", ") + ". Every Pokemon gets one: somebody in the game "
            "changes the names of your own Pokemon (the Name Rater)."
        );
    }
    if (m_state.over.empty() && everybody_is_gone(party)){
        const std::string why = m_rules.solo ? "The starter fainted." : "All Pokemon of the party fainted.";
        if (m_rules.end_of_run){
            m_state.over = why;
            add_sentence(news, why + " The run is over.");
        }else if (m_rules.solo){
            for (const Monster& monster : party){
                if (monster.id == m_state.starter && m_nameless.insert("fainted " + monster.id).second){
                    add_sentence(news, why);
                }
            }
        }
    }
    return news;
}

std::string Run::wild_battle(const std::string& area, const Monster& foe){
    if (!m_rules.first_of_area || area.empty()){
        return std::string();
    }
    if (m_rules.shiny_exception && foe.shiny){
        return foe.name() + " is shiny: you may catch it, also when the area is used up.";
    }
    if (!m_state.had_balls){
        return std::string();
    }
    const auto found = m_state.areas.find(area);
    if (found != m_state.areas.end()){
        const State::Area& first = found->second;
        if (!foe.id.empty() && first.id == foe.id){
            return std::string();
        }
        return "Not the first wild Pokemon of " + area + " (that was " + first.name +
            (first.outcome.empty() ? "" : ", " + first.outcome) + "): it may not be caught.";
    }
    if (m_rules.species_clause && has_family(foe)){
        return foe.name() + " is of a family that you have already: it does not count as the first of " + area +
            ", and may not be caught.";
    }
    State::Area& first = m_state.areas[area];
    first.id = foe.id;
    first.name = foe.name();
    return foe.name() + " is the first wild Pokemon of " + area + ": you may catch it, and no other one of this area "
        "after it.";
}

std::string Run::wild_battle_over(const std::string& area, const Monster& foe, const std::string& outcome){
    if (outcome == "caught" && foe.species > 0){
        m_state.families.insert(family_of(foe.species));
    }
    const auto found = m_state.areas.find(area);
    if (found == m_state.areas.end() || foe.id.empty() || found->second.id != foe.id || !found->second.outcome.empty()){
        return std::string();
    }
    found->second.outcome = outcome;
    return m_rules.first_of_area
        ? foe.name() + ", the first of " + area + ", " + (outcome == "caught" ? "is caught" : outcome) +
          ": nothing more may be caught in this area."
        : std::string();
}

std::string Run::all_fainted(const std::vector<Monster>& party, const std::string& area){
    std::string news;
    for (const Monster& monster : party){
        if (!monster.egg && !monster.id.empty() && !is_gone(monster)){
            State::Fallen& fallen = m_state.fallen[monster.id];
            fallen.name = monster.name();
            fallen.level = monster.level;
            fallen.area = area;
        }
    }
    if (m_rules.end_of_run && m_state.over.empty()){
        m_state.over = "All Pokemon of the party fainted.";
        return "All Pokemon of the party fainted. The run is over.";
    }
    if (m_rules.fainted_is_gone){
        add_sentence(news, "All Pokemon of the party fainted and are gone for good, also after the game healed them.");
    }
    return news;
}


std::string Run::why_not_fight(const Monster& monster, int limit) const{
    if (m_rules.fainted_is_gone && is_gone(monster)){
        const std::string& area = m_state.fallen.at(monster.id).area;
        return monster.name() + " fainted" + (area.empty() ? "" : " (" + area + ")") + " and is gone for good" + GONE;
    }
    if (m_rules.solo && !m_state.starter.empty() && !monster.id.empty() && monster.id != m_state.starter){
        return monster.name() + " is not the starter, " + m_state.starter_name + SOLO;
    }
    if (m_rules.level_limit && limit > 0 && monster.level > limit){
        return monster.name() + " is level " + std::to_string(monster.level) + ", above the limit of " +
            std::to_string(limit) + " (challenge rule: nobody above the next gym leader's highest level)";
    }
    return std::string();
}

bool Run::somebody_may_fight(const std::vector<Monster>& party, int limit) const{
    return std::any_of(party.begin(), party.end(), [&](const Monster& monster){
        return !monster.egg && monster.hp > 0 && why_not_fight(monster, limit).empty();
    });
}

std::string Run::why_not_send(
    const Monster& monster, const std::vector<Monster>& party, bool forced, int limit
) const{
    const std::string why = why_not_fight(monster, limit);
    return !why.empty() && forced && !somebody_may_fight(party, limit) ? std::string() : why;
}

std::string Run::why_not_catch(const std::string& area, const Monster& foe) const{
    if (!m_rules.first_of_area || (m_rules.shiny_exception && foe.shiny)){
        return std::string();
    }
    static const std::string RULE = " (challenge rule: only the first wild Pokemon of each area may be caught)";
    const auto found = m_state.areas.find(area);
    if (found != m_state.areas.end()){
        const State::Area& first = found->second;
        if (!foe.id.empty() && first.id == foe.id){
            return std::string();
        }
        return foe.name() + " is not the first wild Pokemon of " + area + ", that was " + first.name + RULE;
    }
    if (m_rules.species_clause && has_family(foe)){
        return foe.name() + " is of a family that the player has already" + RULE;
    }
    return std::string();
}

std::string Run::why_not_use(Item item, bool in_battle) const{
    if (m_rules.fainted_is_gone && item == Item::REVIVING){
        return std::string("nobody is revived") + GONE;
    }
    if (m_rules.no_battle_items && in_battle && item != Item::BALL){
        return "no item may be used in battle, except for a ball (challenge rule: no items in battle)";
    }
    return std::string();
}

std::string Run::why_not_use_on(Item item, const Monster& monster, int limit) const{
    return m_rules.level_limit && item == Item::LEVEL_UP && limit > 0 && monster.level >= limit
        ? monster.name() + " is level " + std::to_string(monster.level) + ", and the limit is " + std::to_string(limit) +
          " (challenge rule: nobody above the next gym leader's highest level)"
        : std::string();
}

std::string Run::why_not_buy(Item item) const{
    return m_rules.no_bought_healing && (item == Item::HEALING || item == Item::REVIVING)
        ? "that is a healing item (challenge rule: no healing items from a shop)"
        : std::string();
}

std::string Run::why_not_heal(const std::vector<Monster>& party) const{
    if (!m_rules.fainted_is_gone){
        return std::string();
    }
    std::vector<std::string> gone;
    for (const Monster& monster : party){
        if (!monster.egg && is_gone(monster)){
            gone.push_back(monster.name());
        }
    }
    return gone.empty()
        ? std::string()
        : "that would bring back " + joined(gone, " and ") + ": put " + (gone.size() == 1 ? "it" : "them") +
          " in the PC first" + GONE;
}

std::string Run::why_no_free_switch() const{
    return m_rules.set_mode
        ? "there is no free switch between a trainer's Pokemon (challenge rule), the answer is NO"
        : std::string();
}
std::string Run::why_no_nameless() const{
    return m_rules.nicknames
        ? "every Pokemon gets a nickname (challenge rule), so the answer is YES"
        : std::string();
}

bool Run::area_is_free(const std::string& area) const{
    return m_rules.first_of_area && m_state.had_balls && !area.empty() && m_state.areas.count(area) == 0;
}


std::string Run::rules_words(const std::set<Rule>& kept) const{
    std::string text =
        "Challenge rules\n"
        "- The player chose to play with the rules below. They go before the goal: better not reach it than break one.\n";
    for (const RuleRow& row : RULES){
        if (!(m_rules.*row.flag)){
            continue;
        }
        text += std::string("- ") + row.words;
        if (row.rule == Rule::FIRST_OF_AREA && m_rules.species_clause){
            text += " One of a family that you have already (Pidgey, when you have a Pidgeotto) does not count: then the next "
                "one is the first.";
        }
        if (row.rule == Rule::FIRST_OF_AREA && m_rules.shiny_exception){
            text += " A shiny Pokemon may always be caught.";
        }
        text += kept.count(row.rule) != 0
            ? " [The program keeps this rule too: it does not make a press that breaks it.]\n"
            : " [The program cannot see this here. It is up to you: keep the book in your notes.]\n";
    }
    return text;
}

std::string Run::state_words(const std::string& area, int limit) const{
    std::string text;
    if (!m_state.over.empty()){
        return "The challenge: the run is over. " + m_state.over;
    }
    if (m_rules.solo && !m_state.starter_name.empty()){
        add_sentence(text, "The starter is " + m_state.starter_name + ".");
    }
    if (m_rules.level_limit && limit > 0){
        add_sentence(text, "The highest level allowed now is " + std::to_string(limit) + ".");
    }
    if (m_rules.fainted_is_gone && !m_state.fallen.empty()){
        std::vector<std::string> names;
        for (const auto& item : m_state.fallen){
            names.push_back(item.second.name);
        }
        add_sentence(text, "Gone for good: " + joined(names, ", ") + ".");
    }
    if (m_rules.first_of_area){
        std::vector<std::string> names;
        for (const auto& item : m_state.areas){
            names.push_back(item.first + " (" + item.second.name + (item.second.outcome.empty() ? "" : ", " + item.second.outcome) + ")");
        }
        if (!names.empty()){
            add_sentence(text, "Areas that are used up: " + joined(names, ", ") + ".");
        }
        if (area_is_free(area)){
            add_sentence(text, area + " is still free: its first wild Pokemon may be caught.");
        }
    }
    return text.empty() ? text : "The challenge: " + text;
}

std::string Run::report() const{
    std::vector<std::string> names;
    for (const auto& item : m_state.fallen){
        names.push_back(
            item.second.name + " (level " + std::to_string(item.second.level) +
            (item.second.area.empty() ? "" : ", " + item.second.area) + ")"
        );
    }
    size_t caught = 0;
    for (const auto& item : m_state.areas){
        caught += item.second.outcome == "caught" ? 1 : 0;
    }
    return std::string(m_state.over.empty() ? "The run goes on" : "The run is over: " + m_state.over) +
        (m_state.over.empty() ? "." : "") +
        " Fainted so far: " + std::to_string(names.size()) + (names.empty() ? "" : " (" + joined(names, ", ") + ")") + "." +
        (m_rules.first_of_area
            ? " Areas used: " + std::to_string(m_state.areas.size()) + ", first Pokemon caught in " + std::to_string(caught) + "."
            : std::string());
}


//  ---- Tests
namespace{


class Test_Challenge : public UnitTest{
public:
    Test_Challenge()
        : UnitTest("AIPlaysAll::ClaudePlays::Challenge - the rules of a Nuzlocke and the like")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const auto has = [](const std::string& text, const char* words){
            return text.find(words) != std::string::npos;
        };
        const auto monster = [](const char* id, int species, const char* kind, const char* nickname, int level, int hp){
            Monster made;
            made.id = id;
            made.species = species;
            made.species_name = kind;
            made.nickname = nickname;
            made.level = level;
            made.hp = hp;
            made.max_hp = 40;
            return made;
        };
        const Monster charmander = monster("a", 4, "Charmander", "EMBER", 12, 30);
        const Monster pidgey = monster("b", 16, "Pidgey", "", 5, 18);
        const Monster pidgeotto = monster("c", 17, "Pidgeotto", "", 18, 40);
        const Monster rattata = monster("d", 19, "Rattata", "", 3, 14);
        const Monster geodude = monster("e", 74, "Geodude", "ROCKY", 15, 30);

        {
            check(family_of(1) == 1 && family_of(3) == 1 && family_of(172) == 25 && family_of(197) == 133 &&
                family_of(376) == 374 && family_of(128) == 128 && family_of(0) == 0 && family_of(360) == 202, "the families");
            std::set<int> firsts;
            for (int species = 1; species <= 386; species++){
                const int first = family_of(species);
                check(family_of(first) == first, "the first of a family is its own: " + std::to_string(species));
                firsts.insert(first);
            }
            //  386 species, of which 202 are the first or the only one of a family.
            check(firsts.size() == 202, "the number of families: " + std::to_string(firsts.size()));
        }
        {
            //  No rule: nothing is refused.
            Run run{Rules()};
            check(!run.rules().any() && rules_that_are_on(run.rules()).empty(), "no rule is on");
            run.saw_balls();
            Monster down = pidgey;
            down.hp = 0;
            check(run.saw_party({charmander, down}, "Route 1").empty(), "nothing is said without a rule");
            check(run.wild_battle("Route 1", rattata).empty() && run.why_not_fight(pidgey, 5).empty() &&
                run.why_not_catch("Route 1", rattata).empty() && run.why_not_use(Item::HEALING, true).empty() &&
                run.why_not_use(Item::REVIVING, false).empty() && run.why_not_buy(Item::HEALING).empty() &&
                run.why_not_heal({down}).empty() && run.why_no_free_switch().empty() && run.why_no_nameless().empty() &&
                run.why_not_use_on(Item::LEVEL_UP, pidgeotto, 14).empty(), "nothing is refused without a rule");
            check(!run.over() && run.state().fallen.size() == 1, "who fainted is written down all the same");
        }
        {
            //  A fainted Pokemon.
            Rules rules;
            rules.fainted_is_gone = true;
            rules.end_of_run = true;
            Run run(rules);
            check(run.saw_party({charmander, pidgey}, "Route 1").empty(), "all are well");
            Monster down = pidgey;
            down.hp = 0;
            const std::string news = run.saw_party({charmander, down}, "Viridian Forest");
            check(has(news, "Pidgey fainted and is gone for good"), "it fainted: " + news);
            check(run.saw_party({charmander, down}, "Viridian Forest").empty(), "said once");
            //  Healed, renamed and grown: the same one.
            Monster back = pidgey;
            back.nickname = "BIRD";
            back.level = 9;
            check(run.is_gone(back) && !run.is_gone(charmander), "it stays gone");
            const std::string why = run.why_not_fight(back, 0);
            check(has(why, "BIRD (Pidgey) fainted (Viridian Forest) and is gone for good") && has(why, "challenge rule"), "why: " + why);
            check(run.why_not_fight(charmander, 0).empty(), "the other one may");
            check(has(run.why_not_heal({charmander, back}), "put it in the PC first") && run.why_not_heal({charmander}).empty(), "the nurse");
            check(!run.why_not_use(Item::REVIVING, false).empty() && run.why_not_use(Item::HEALING, true).empty(), "REVIVE");
            check(!run.why_not_send(back, {charmander, back}, true, 0).empty(), "not while there is another one");
            Monster gone = charmander;
            gone.hp = 0;
            check(run.why_not_send(back, {gone, back}, true, 0).empty() && !run.why_not_send(back, {gone, back}, false, 0).empty(),
                "the game wants somebody");
            check(!run.over(), "not over yet");
            check(has(run.saw_party({gone, back}, "Route 2"), "The run is over.") && run.over(), "all are gone");
            check(has(run.state_words("Route 2", 0), "the run is over") && has(run.report(), "The run is over"), "it says so");
        }
        {
            Rules rules;
            rules.fainted_is_gone = true;
            rules.end_of_run = true;
            Run run(rules);
            check(has(run.all_fainted({charmander, pidgey}, "Route 3"), "The run is over") && run.over() &&
                run.is_gone(charmander) && run.is_gone(pidgey), "whited out, and healed since");
            rules.end_of_run = false;
            Run on(rules);
            check(has(on.all_fainted({charmander}, ""), "gone for good") && !on.over() && !on.somebody_may_fight({charmander}, 0),
                "without the end of the run");
            Monster egg = pidgey;
            egg.egg = true;
            egg.hp = 0;
            Run eggs(rules);
            (void)eggs.saw_party({charmander, egg}, "");
            check(eggs.state().fallen.empty() && eggs.state().families.count(16) == 0, "an egg does not faint");
        }
        {
            //  The first of an area.
            Rules rules;
            rules.first_of_area = true;
            Run run(rules);
            check(run.wild_battle("Route 1", rattata).empty() && run.state().areas.empty() && !run.area_is_free("Route 1"),
                "no ball yet");
            run.saw_balls();
            check(run.area_is_free("Route 1") && !run.area_is_free(""), "free");
            check(has(run.wild_battle("Route 1", rattata), "Rattata is the first wild Pokemon of Route 1") &&
                !run.area_is_free("Route 1"), "the first");
            check(run.wild_battle("Route 1", rattata).empty() && run.why_not_catch("Route 1", rattata).empty(), "still the first");
            check(has(run.wild_battle_over("Route 1", rattata, "fainted"), "nothing more may be caught"), "it fainted");
            check(run.wild_battle_over("Route 1", rattata, "caught").empty() &&
                run.state().areas.at("Route 1").outcome == "fainted", "told once");
            const std::string second = run.wild_battle("Route 1", pidgey);
            check(has(second, "Not the first wild Pokemon of Route 1 (that was Rattata, fainted)"), "the second: " + second);
            const std::string why = run.why_not_catch("Route 1", pidgey);
            check(has(why, "Pidgey is not the first wild Pokemon of Route 1") && has(why, "challenge rule"), "why: " + why);
            check(run.why_not_catch("Route 2", pidgey).empty(), "another area");
            Monster shiny = pidgey;
            shiny.shiny = true;
            check(!run.why_not_catch("Route 1", shiny).empty(), "no exception for a shiny");
            rules.shiny_exception = true;
            Run kind(rules, run.state());
            check(kind.why_not_catch("Route 1", shiny).empty() && !kind.why_not_catch("Route 1", pidgey).empty() &&
                has(kind.wild_battle("Route 1", shiny), "is shiny"), "the exception for a shiny");
            check(kind.wild_battle("Route 5", shiny).size() > 0 && kind.area_is_free("Route 5"), "it does not use up the area");
        }
        {
            //  The species clause.
            Rules rules;
            rules.first_of_area = true;
            Run without(rules);
            (void)without.saw_party({charmander, pidgeotto}, "");
            without.saw_balls();
            check(has(without.wild_battle("Route 2", pidgey), "is the first"), "no clause");
            rules.species_clause = true;
            Run run(rules);
            (void)run.saw_party({charmander, pidgeotto}, "");
            run.saw_balls();
            check(has(run.wild_battle("Route 2", pidgey), "family that you have already") && run.area_is_free("Route 2"),
                "a Pidgey with a Pidgeotto does not count");
            check(!run.why_not_catch("Route 2", pidgey).empty(), "and may not be caught");
            check(has(run.wild_battle("Route 2", rattata), "is the first") && run.why_not_catch("Route 2", rattata).empty(), "the next one is");
            check(has(run.wild_battle_over("Route 2", rattata, "caught"), "is caught") && run.state().families.count(19) == 1,
                "caught: a family more");
        }
        {
            //  A solo run.
            Rules rules;
            rules.solo = true;
            rules.end_of_run = true;
            Run run(rules);
            run.set_starters({1, 4, 7});
            check(has(run.saw_party({pidgey, charmander}, ""), "EMBER (Charmander) is taken for the starter"), "the starter");
            Monster grown = charmander;
            grown.species = 5;
            grown.species_name = "Charmeleon";
            check(run.why_not_fight(grown, 0).empty() && has(run.why_not_fight(pidgey, 0), "not the starter, EMBER"), "only the starter");
            grown.hp = 0;
            check(run.why_not_send(pidgey, {pidgey, grown}, true, 0).empty(), "the game wants another one");
            check(!run.over() && run.saw_party({pidgey}, "").empty() && !run.over(), "the starter in the PC: not over");
            check(has(run.saw_party({pidgey, grown}, ""), "The starter fainted. The run is over."), "over");
            Run other(rules);
            (void)other.saw_party({rattata, pidgey}, "");
            check(other.state().starter == "d", "no starter known: the first");
        }
        {
            //  Items, levels, names, the switch.
            Rules rules;
            rules.no_battle_items = true;
            rules.no_bought_healing = true;
            rules.level_limit = true;
            rules.nicknames = true;
            rules.set_mode = true;
            Run run(rules);
            check(!run.why_not_use(Item::HEALING, true).empty() && !run.why_not_use(Item::BATTLE_ONLY, true).empty() &&
                run.why_not_use(Item::BALL, true).empty() && run.why_not_use(Item::HEALING, false).empty(), "items in battle");
            check(!run.why_not_buy(Item::HEALING).empty() && !run.why_not_buy(Item::REVIVING).empty() &&
                run.why_not_buy(Item::BALL).empty() && run.why_not_buy(Item::OTHER).empty(), "the shop");
            check(has(run.why_not_fight(geodude, 14), "level 15, above the limit of 14") && run.why_not_fight(geodude, 15).empty() &&
                run.why_not_fight(geodude, 0).empty(), "the level");
            check(!run.why_not_use_on(Item::LEVEL_UP, geodude, 15).empty() && run.why_not_use_on(Item::LEVEL_UP, geodude, 16).empty() &&
                run.why_not_use_on(Item::HEALING, geodude, 15).empty(), "RARE CANDY");
            check(!run.why_no_free_switch().empty() && !run.why_no_nameless().empty(), "the switch and the name");
            check(has(run.saw_party({charmander, pidgey}, ""), "No nickname yet: Pidgey.") && run.saw_party({charmander, pidgey}, "").empty(),
                "a name is missing");
            const std::string words = run.rules_words({Rule::NO_BATTLE_ITEMS});
            check(has(words, "No items from the bag in battle, except for a ball to catch a Pokemon with. (What a Pokemon holds is "
                "allowed.) [The program keeps this rule too") && has(words, "rises with each badge. [The program cannot see this here."),
                "the words: " + words);
            check(!has(words, "Nuzlocke") && !has(words, "first wild"), "only the rules that are on: " + words);
        }
        {
            //  The file.
            Rules rules;
            rules.first_of_area = true;
            rules.fainted_is_gone = true;
            rules.solo = true;
            Run run(rules);
            run.saw_balls();
            (void)run.saw_party({charmander}, "Pallet Town");
            (void)run.wild_battle("Route 1", rattata);
            (void)run.wild_battle_over("Route 1", rattata, "got away");
            (void)run.all_fainted({charmander}, "Route \"2\"");
            check(from_json(to_json(run.state())) == run.state() && run.state().areas.size() == 1 && run.state().fallen.size() == 1,
                "there and back again");
            check(from_json(parse_json("{\"Fainted\":[1],\"Areas\":{\"x\":3},\"Families\":[\"a\",-2,7],\"Over\":5}")).families == std::set<int>{7},
                "what cannot be read is left out");
            check(from_json(JsonValue()) == State(), "nothing");

            QTemporaryDir folder;
            const std::string path = folder.path().toStdString() + "/challenge.json";
            std::string problem;
            check(load_state(path, "RED-1", problem) == State() && problem.empty(), "no file yet: " + problem);
            save_state(path, "RED-1", run.state(), problem);
            check(problem.empty(), "saved: " + problem);
            State blue;
            blue.over = "x";
            save_state(path, "BLUE-2", blue, problem);
            check(load_state(path, "RED-1", problem) == run.state() && load_state(path, "BLUE-2", problem) == blue &&
                load_state(path, "RED-2", problem) == State() && problem.empty(), "each trainer has a run");
            QFile file(QString::fromStdString(path));
            check(file.open(QIODevice::WriteOnly) && file.write("{oops") == 5, "a file that is broken");
            file.close();
            check(load_state(path, "RED-1", problem) == State() && !problem.empty(), "is not read, and it says so");
            save_state(path, "RED-1", blue, problem);
            check(load_state(path, "RED-1", problem) == blue && problem.empty() &&
                QFile::exists(QString::fromStdString(path) + ".unreadable"), "it is kept beside the new one: " + problem);
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


}
}

void add_tests_Challenge(UnitTestDatabase& database){
    database.add<Challenge::Test_Challenge>();
}

}
}
}
