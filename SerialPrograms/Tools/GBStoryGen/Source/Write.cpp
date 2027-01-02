/*  Game Boy Story Generator: the tables of the program and the guides
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>
#include "Asm.h"
#include "Check.h"
#include "Write.h"

namespace GBStoryGen{


std::string nice_name(const std::string& constant){
    static const std::map<std::string, std::string> WORDS = {
        {"POKECENTER", "Pokemon Center"}, {"MART", "Poke Mart"}, {"MT", "Mt."}, {"MR", "Mr."}, {"SS", "S.S."}, {"CO", "Co."},
        {"TM", "TM"}, {"HM", "HM"}, {"POKE", "Poke"}, {"HP", "HP"}, {"PP", "PP"}, {"S", "S."}, {"OF", "of"}, {"THE", "the"},
        {"POKEMONS", "Pokemon's"}, {"REDS", "Red's"}, {"BLUES", "Blue's"}, {"OAKS", "Oak's"}, {"ELMS", "Elm's"}, {"PLAYERS", "Player's"},
        {"FUJIS", "Fuji's"}, {"CAPTAINS", "Captain's"}, {"DIGLETTS", "Diglett's"}, {"DRAGONS", "Dragon's"}, {"BILLS", "Bill's"},
        {"LANCES", "Lance's"}, {"KARENS", "Karen's"}, {"WILLS", "Will's"}, {"KOGAS", "Koga's"}, {"BRUNOS", "Bruno's"},
        {"LORELEIS", "Lorelei's"}, {"AGATHAS", "Agatha's"}, {"CHAMPIONS", "Champion's"}, {"WARDENS", "Warden's"}, {"KURTS", "Kurt's"},
    };
    std::string ret;
    const std::vector<std::string> words = split(constant, '_');
    for (size_t c = 0; c < words.size(); c++){
        std::string word = words[c];
        if (word.empty()){
            continue;
        }
        const std::map<std::string, std::string>::const_iterator found = WORDS.find(word);
        //  "1F", "B2F" stay as they are.
        const bool floor = word.back() == 'F' && word.size() <= 4 && word.find_first_of("0123456789") != std::string::npos;
        if (found != WORDS.end()){
            word = found->second;
        }else if (!floor){
            for (size_t n = 1; n < word.size(); n++){
                if (word[n] >= 'A' && word[n] <= 'Z'){
                    word[n] = (char)(word[n] - 'A' + 'a');
                }
            }
        }
        ret += (ret.empty() ? "" : " ") + word;
    }
    return ret;
}

namespace{

//  "ODDISH|BELLSPROUT" -> "Oddish or Bellsprout"
std::string nice_list(const std::string& list){
    std::string ret;
    const std::vector<std::string> words = words_of(list);
    for (size_t c = 0; c < words.size(); c++){
        ret += (c == 0 ? "" : c + 1 == words.size() ? " or " : ", ") + (words[c] == "LEAD" ? "the first one" : nice_name(words[c]));
    }
    return ret;
}

//  "on Route 2", "in Viridian Forest"
std::string place(const std::string& map){
    return (map.compare(0, 6, "ROUTE_") == 0 ? "on " : "in ") + nice_name(map);
}

std::string label_of(const Step& step){
    switch (step.type){
    case StepType::HEAL:    return "Heal the team";
    case StepType::BUY:     return "Buy " + nice_name(step.item) + (step.b > 1 ? ", up to " + std::to_string(step.b) : "");
    case StepType::SELL:    return "Sell " + nice_name(step.item);
    case StepType::TEACH:   return "Teach " + nice_name(step.item.substr(std::min(step.item.size(), step.item.find('_') + 1)));
    case StepType::USE:     return "Use " + nice_name(step.item) + (step.map.empty() ? " on " + nice_list(step.text) : "");
    case StepType::CATCH:   return "Catch " + nice_list(step.text) + " " + place(step.map);
    case StepType::TRAIN:   return "Train to level " + std::to_string(step.a) + " " + place(step.map);
    case StepType::FIELD:
        if (step.text == "FLY"){
            return "Fly to " + nice_name(step.map);
        }
        return step.text == "STRENGTH" ? "Push the boulder" : nice_name(step.text);
    case StepType::ELEVATOR: return "Elevator to " + step.text;
    case StepType::LEAD:    return "To the front: " + nice_list(step.text);
    case StepType::SAVE:    return "Save";
    case StepType::WALK:    return step.x < 0 ? "Go to " + nice_name(step.map) : "";
    default:                return "";
    }
}

}

void finish_story(Story& story){
    for (Segment& segment : story.segments){
        segment.chapter = std::max(0, chapter_of(segment.id));
        for (Step& step : segment.steps){
            if (step.say.empty()){
                step.say = label_of(step);
            }
        }
    }
}

std::string for_whom(const Story& story, const Step& step){
    std::string ret;
    const auto add = [&](const std::vector<std::string>& some, const std::vector<std::string>& all, bool nice){
        if (some.empty() || some.size() >= all.size()){
            return;
        }
        ret += ret.empty() ? "" : "; ";
        for (size_t c = 0; c < some.size(); c++){
            ret += (c == 0 ? "" : c + 1 == some.size() ? " and " : ", ") + (nice ? nice_name(some[c]) : some[c]);
        }
    };
    add(step.starters, story.starters, true);
    add(step.editions, story.editions, false);
    return ret;
}


namespace{

std::string quoted(const std::string& text){
    std::string ret = "\"";
    for (const char c : text){
        if (c == '"' || c == '\\'){
            ret += '\\';
        }
        if ((unsigned char)c < 0x20 || (unsigned char)c >= 0x7f){
            throw std::runtime_error("only plain letters go into the tables: " + text);
        }
        ret += c;
    }
    return ret + "\"";
}
std::string number(int value, int lowest, int highest, const std::string& what){
    if (value < lowest || value > highest){
        throw std::runtime_error(what + " does not fit: " + std::to_string(value));
    }
    return std::to_string(value);
}
const char* what_name(What what){
    switch (what){
    case What::EVENT:   return "EVENT";
    case What::GONE:    return "GONE";
    case What::ITEM:    return "ITEM";
    case What::BADGE:   return "BADGE";
    case What::MAP:     return "MAP";
    case What::SPECIES: return "SPECIES";
    case What::MOVE:    return "MOVE";
    case What::LEVEL:   return "LEVEL";
    case What::TOWN:    return "TOWN";
    case What::MONEY:   return "MONEY";
    case What::HALL:    return "HALL";
    case What::TEAM:    return "TEAM";
    }
    throw std::runtime_error("an unknown kind of condition");
}
const char* type_name(StepType type){
    switch (type){
    case StepType::WALK:        return "WALK";
    case StepType::TALK:        return "TALK";
    case StepType::HEAL:        return "HEAL";
    case StepType::BUY:         return "BUY";
    case StepType::SELL:        return "SELL";
    case StepType::TEACH:       return "TEACH";
    case StepType::USE:         return "USE";
    case StepType::CATCH:       return "CATCH";
    case StepType::TRAIN:       return "TRAIN";
    case StepType::FIELD:       return "FIELD";
    case StepType::ELEVATOR:    return "ELEVATOR";
    case StepType::LEAD:        return "LEAD";
    case StepType::CHOOSE:      return "CHOOSE";
    case StepType::SAVE:        return "SAVE";
    case StepType::PUZZLE:      return "PUZZLE";
    }
    throw std::runtime_error("an unknown kind of step");
}

int mask(const std::vector<std::string>& some, const std::vector<std::string>& all){
    int ret = 0;
    for (size_t c = 0; c < all.size(); c++){
        if (some.empty() || std::find(some.begin(), some.end(), all[c]) != some.end()){
            ret |= 1 << c;
        }
    }
    return ret;
}

//  One story: its arrays, and the StoryScript that points to them.
class Table{
public:
    Table(const Game& game, const Story& story) : m_game(game), m_story(story){}
    std::string text();

private:
    const Game& m_game;
    const Story& m_story;
    std::vector<std::string> m_conditions;
    //  Equal lists of conditions are there once.
    std::map<std::string, size_t> m_lists;

    //  "12, 3": the first one and how many
    std::string conditions(const Done& done);
    std::string step(const Step& step);
    std::string words(const std::string& name, const std::vector<std::string>& list) const;
};

std::string Table::conditions(const Done& done){
    std::vector<std::string> list;
    std::string key;
    for (size_t group = 0; group < done.groups.size(); group++){
        for (const Cond& condition : done.groups[group]){
            const Numbers numbers = condition_numbers(m_game, condition);
            list.push_back(
                std::string("{What::") + what_name(condition.what) + ", " + (condition.is_not ? "true" : "false") + ", " +
                number((int)group, 0, 255, "a group") + ", " + number(numbers.a, 0, 0xffff, condition.name) + ", " +
                number(numbers.b, 0, 0xffff, condition.name) + "},"
            );
            key += list.back();
            list.back() += "  //  " + condition_words(Done(condition));
        }
    }
    if (list.empty()){
        return "0, 0";
    }
    const std::map<std::string, size_t>::const_iterator found = m_lists.find(key);
    size_t first = m_conditions.size();
    if (found != m_lists.end()){
        first = found->second;
    }else{
        m_lists[key] = first;
        m_conditions.insert(m_conditions.end(), list.begin(), list.end());
    }
    return std::to_string(first) + ", " + std::to_string(list.size());
}

std::string Table::step(const Step& step){
    const bool flies = step.type == StepType::FIELD && step.text == "FLY";
    const Object* person = step.person.empty() ? nullptr : &m_game.object(step.map, step.person);
    const bool boulder = step.type == StepType::FIELD && step.text == "STRENGTH" && person != nullptr;
    const int item = step.item.empty() ? 0 : m_game.item(step.item);
    const int map = step.map.empty() ? 0xffff : m_game.map(step.map).number;

    int a = step.a;
    switch (step.type){
    case StepType::BUY:
    case StepType::SELL:
    case StepType::TEACH:
    case StepType::USE:
        a = item;
        break;
    default:
        a = flies ? map : a;
        break;
    }
    const std::string flags = number(step.flags, 0, 255, "flags");
    std::string ret = std::string("{StepType::") + type_name(step.type);
    ret += ", " + std::to_string(mask(step.starters, m_story.starters));
    ret += ", " + std::to_string(mask(step.editions, m_story.editions));
    ret += ", " + flags;
    ret += ", " + (flies || map == 0xffff ? std::string("NO_MAP") : std::to_string(map));
    ret += ", " + number(boulder ? person->x : step.x, -1, 1000, "x");
    ret += ", " + number(boulder ? person->y : step.y, -1, 1000, "y");
    ret += ", " + number(person != nullptr ? person->number : step.person_number, 0, 255, "a person");
    ret += ", " + number(a, 0, 0xffff, "a") + ", " + number(step.b, 0, 0xffff, "b") + ", " + number(step.c, 0, 0xffff, "c");
    ret += ", " + quoted(step.text) + ", " + quoted(step.say);
    return ret + ", " + conditions(step.condition) + "},";
}

std::string Table::words(const std::string& name, const std::vector<std::string>& list) const{
    std::string ret = "inline constexpr const char* " + name + "[] = {";
    for (size_t c = 0; c < list.size(); c++){
        ret += (c == 0 ? "" : ", ") + quoted(list[c]);
    }
    return ret + "};\n";
}

std::string Table::text(){
    const std::string& name = m_story.name;
    std::string steps;
    std::string segments;
    size_t count = 0;
    for (const Segment& segment : m_story.segments){
        const std::string done = conditions(segment.condition);
        const Map& map = m_game.map(segment.train_map);
        segments += "    {" + quoted(segment.id) + ", " + quoted(segment.title) + ", " + number(segment.chapter, 0, 255, "a chapter") +
            ", " + std::to_string(count) + ", " + std::to_string(segment.steps.size()) + ", " + done +
            ", " + std::to_string(map.number) + ", " + std::to_string(segment.train_x) + ", " + std::to_string(segment.train_y) + "},\n";
        steps += "    //  " + segment.id + "\n";
        for (const Step& one : segment.steps){
            steps += "    " + step(one) + "\n";
        }
        count += segment.steps.size();
    }

    std::string ret = "//  " + m_story.game + ", from " + m_game.source() + "\n\n";
    ret += words(name + "_STARTERS", m_story.starters);
    ret += words(name + "_EDITIONS", m_story.editions);
    ret += words(name + "_BADGES", m_story.badges);
    ret += "inline constexpr const char* " + name + "_CHAPTERS[] = {\n";
    for (const std::string& chapter : m_story.chapters){
        ret += "    " + quoted(chapter) + ",\n";
    }
    ret += "};\n";
    ret += "//  what, is_not, group, a, b\n";
    ret += "inline constexpr Condition " + name + "_CONDITIONS[] = {\n";
    for (const std::string& condition : m_conditions){
        ret += "    " + condition + "\n";
    }
    ret += "};\n";
    ret += "//  type, starters, editions, flags, map, x, y, person, a, b, c, text, label, first condition, conditions\n";
    ret += "inline constexpr Step " + name + "_STEPS[] = {\n" + steps + "};\n";
    ret += "//  id, title, chapter, first step, steps, first condition, conditions, where to train\n";
    ret += "inline constexpr Segment " + name + "_SEGMENTS[] = {\n" + segments + "};\n\n";

    const auto array = [&](const std::string& part, size_t size){
        return "    " + name + "_" + part + ", " + std::to_string(size) + ",\n";
    };
    ret += "inline constexpr StoryScript " + name + "_STORY = {\n";
    ret += "    " + quoted(m_story.game) + ",\n    " + quoted(m_game.source()) + ",\n";
    ret += array("STARTERS", m_story.starters.size()) + array("EDITIONS", m_story.editions.size());
    ret += array("CHAPTERS", m_story.chapters.size()) + array("BADGES", m_story.badges.size());
    ret += array("SEGMENTS", m_story.segments.size()) + array("STEPS", count) + array("CONDITIONS", m_conditions.size());
    return ret + "};\n";
}

}


std::string data_header(const std::string& file_name, const std::vector<Told>& stories){
    std::string guard = "PokemonAutomation_AIPlaysAll_";
    for (const char c : file_name.substr(0, file_name.find('.'))){
        guard += c;
    }
    guard += "_H";
    std::string ret =
        "/*  AIPlaysAll: the stories of the Game Boy Pokemon games, as data\n"
        " *\n"
        " *  Part of AIPlaysAll, which is based on Pokemon Automation\n"
        " *  (https://github.com/PokemonAutomation/).\n"
        " *\n"
        " *  Generated by gb_storygen (SerialPrograms/Tools/GBStoryGen/). Do not edit:\n"
        " *  change the story in its Source/Spec_*.cpp and write this file again.\n"
        " *\n"
        " */\n"
        "\n";
    ret += "#ifndef " + guard + "\n#define " + guard + "\n\n";
    ret += "#include \"GameBoyStory_Script.h\"\n\n";
    ret += "namespace PokemonAutomation{\nnamespace AIPlaysAll{\nnamespace GameBoyStory{\n\n\n";
    for (const Told& one : stories){
        ret += Table(*one.game, *one.story).text() + "\n\n";
    }
    return ret + "}\n}\n}\n#endif\n";
}


namespace{

//  As it is written in a guide, with the accent.
std::string accented(std::string text){
    const std::pair<const char*, const char*> words[] = {{"Pokemon", "Pok\xc3\xa9mon"}, {"Poke ", "Pok\xc3\xa9 "}, {"Pokedex", "Pok\xc3\xa9" "dex"}};
    for (const std::pair<const char*, const char*>& word : words){
        const std::string from = word.first;
        const std::string to = word.second;
        for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())){
            text.replace(at, from.size(), to);
        }
    }
    return text;
}
std::string lower(std::string text){
    for (char& c : text){
        c = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
    }
    return text;
}

//  What happens in a segment: the labels of its steps, each thing once.
std::string happens(const Story& story, const Segment& segment){
    std::string ret;
    std::vector<std::string> said;
    for (const Step& step : segment.steps){
        const std::string who = for_whom(story, step);
        const std::string one = step.say + (who.empty() ? "" : " *(" + who + ")*") + ((step.flags & 1) != 0 ? " (if it can)" : "");
        if (step.type == StepType::HEAL || std::find(said.begin(), said.end(), one) != said.end()){
            continue;
        }
        said.push_back(one);
        ret += (ret.empty() ? "" : "; ") + one;
    }
    return ret;
}

}

std::string guide(const std::string& title, const std::vector<Told>& stories){
    std::string ret = "# Pokemon " + title + " Auto Story: the chapters\n\n";
    ret +=
        "<!-- Made by gb_storygen write (SerialPrograms/Tools/GBStoryGen) from the stories in its Source/Spec_*.cpp. "
        "Do not edit by hand: change the story or the tool and run it again. -->\n\n";
    ret +=
        "What the Auto Story does in each part of the story, from a new game to the Hall of Fame. It plays in the built-in mGBA "
        "emulator, with your own game file.\n\n"
        "Each part is a **segment**: 10 to 40 minutes of play. The program reads the memory of the game, so it knows by itself what is "
        "done and what comes next: it can go on from any save. At the end of each segment it saves the game. After a battle that was "
        "lost it trains the first Pokemon of the team at the place in the last column, and tries again. Steps marked with a starter or a "
        "version are only done with that one.\n\n"
        "**Experimental, and not tried with a real game yet.** Every place, person and condition of the stories is checked against the "
        "public disassemblies of the games, and the program has played each story from a new game to the Hall of Fame, with every "
        "starter, on a model of the game that is written after those disassemblies. A real game can still do something that the model "
        "does not.\n\n"
        "## Before you start\n\n"
        "1. Your own English game, as a `.gb` or `.gbc` file. AIPlaysAll does not include or download one.\n"
        "2. Under **Games**, open the game, choose *Auto Story* and press **Everything on one page**. Under *Video Input*, pick "
        "*Built-in mGBA (experimental)* and choose that file. As the controller: *TCP: mGBA Link* with its default address. "
        "([More about it](../mGBA/README.md).)\n"
        "3. Press Start. Without a save it begins a new game; with one it goes on from there. "
        "*Start a new game* replaces the save on the cartridge: keep a copy of the `.sav` file next to your game if it matters to you.\n\n"
        "## The chapters\n\n";
    if (stories.size() > 1){
        for (const Told& one : stories){
            ret += "- [" + one.story->game + "](#" + lower(one.story->name) + ")\n";
        }
        ret += "\n";
    }
    for (const Told& told : stories){
        const Story& story = *told.story;
        const std::string mark = lower(story.name);
        ret += "<a id=\"" + mark + "\"></a>\n\n## " + story.game + "\n\n";
        for (const std::string& paragraph : story.about){
            ret += paragraph + "\n\n";
        }
        for (size_t c = 0; c < story.chapters.size(); c++){
            size_t count = 0;
            std::string first;
            for (const Segment& segment : story.segments){
                if (segment.chapter == (int)c){
                    first = count++ == 0 ? segment.id : first;
                }
            }
            ret += "- [Chapter " + std::to_string(c) + ": " + story.chapters[c] + "](#" + mark + "-chapter-" + std::to_string(c) + ") (" +
                std::to_string(count) + (count == 1 ? " segment" : " segments") + ", from `" + first + "`)\n";
        }
        ret += "\n";
        for (size_t c = 0; c < story.chapters.size(); c++){
            ret += "<a id=\"" + mark + "-chapter-" + std::to_string(c) + "\"></a>\n\n### Chapter " + std::to_string(c) + ": " +
                story.chapters[c] + "\n\n| Segment | What it does | Trains after a lost battle |\n|---|---|---|\n";
            for (const Segment& segment : story.segments){
                if (segment.chapter != (int)c){
                    continue;
                }
                ret += "| `" + segment.id + "`: " + segment.title + " | " + (segment.note.empty() ? "" : segment.note + "<br>") +
                    happens(story, segment) + " | " + nice_name(segment.train_map) + " |\n";
            }
            ret += "\n";
        }
    }
    while (ends_with(ret, "\n\n")){
        ret.pop_back();
    }
    return accented(ret);
}


}
