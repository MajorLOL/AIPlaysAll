/*  AIPlaysAll Pokemon Showdown: a team
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The two forms are described in Pokemon Showdown's sim/TEAMS.md; what is read here
 *  is what its sim/teams.ts reads (MIT, see CREDITS.md).
 *
 */

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>
#include "Showdown_Team.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{

namespace{

constexpr size_t MOST_POKEMON = 6;
constexpr size_t MOST_MOVES = 4;

//  HP, Atk, Def, SpA, SpD, Spe
using Spread = std::array<int, 6>;
constexpr std::array<const char*, 6> STATS = {"hp", "atk", "def", "spa", "spd", "spe"};

struct Set{
    std::string name;
    std::string species;
    std::string item;
    std::string ability;
    std::vector<std::string> moves;
    std::string nature;
    std::string gender;
    std::optional<Spread> evs;
    std::optional<Spread> ivs;
    bool shiny = false;
    int level = 100;
    std::optional<int> happiness;
    std::string pokeball;
    std::string hidden_power;
    bool gigantamax = false;
    std::optional<int> dynamax_level;
    std::string tera_type;
};

std::string trimmed(const std::string& text){
    const char* SPACES = " \t\r\n";
    const size_t start = text.find_first_not_of(SPACES);
    return start == std::string::npos ? std::string() : text.substr(start, text.find_last_not_of(SPACES) - start + 1);
}
bool is_letter(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
char lower(char c){
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
std::string lowercase(std::string text){
    std::transform(text.begin(), text.end(), text.begin(), lower);
    return text;
}
//  "Choice Scarf" -> "ChoiceScarf"
std::string short_name(const std::string& text){
    std::string out;
    std::copy_if(text.begin(), text.end(), std::back_inserter(out), [](char c){ return is_letter(c) || (c >= '0' && c <= '9'); });
    return out;
}
//  Without the marks that separate things in a packed team.
std::string free_text(std::string text){
    text.erase(std::remove_if(text.begin(), text.end(), [](char c){
        return c == '|' || c == ']' || c == '[' || static_cast<unsigned char>(c) < ' ';
    }), text.end());
    return trimmed(text);
}
//  What comes after "Ability: ", when the line starts with that.
std::optional<std::string> after(const std::string& line, const std::string& start){
    if (line.size() < start.size() || lowercase(line.substr(0, start.size())) != lowercase(start)){
        return std::nullopt;
    }
    return trimmed(line.substr(start.size()));
}
std::optional<int> number(const std::string& text, int from, int to){
    if (text.empty() || text.size() > 3 || text.find_first_not_of("0123456789") != std::string::npos){
        return std::nullopt;
    }
    const int value = std::stoi(text);
    return value < from || value > to ? std::nullopt : std::optional<int>(value);
}
std::vector<std::string> split(const std::string& text, char at){
    std::vector<std::string> out;
    size_t start = 0;
    while (true){
        const size_t end = text.find(at, start);
        out.emplace_back(text.substr(start, end == std::string::npos ? end : end - start));
        if (end == std::string::npos){
            return out;
        }
        start = end + 1;
    }
}

//  "252 Atk / 4 SpD / 252 Spe"
std::optional<Spread> read_spread(const std::string& text, int rest, int most){
    Spread out;
    out.fill(rest);
    for (const std::string& part : split(text, '/')){
        const std::string words = trimmed(part);
        const size_t space = words.find(' ');
        if (space == std::string::npos){
            return std::nullopt;
        }
        //  (An EV may have the nature's mark in it: "252+ Atk".)
        std::string amount = words.substr(0, space);
        while (!amount.empty() && (amount.back() == '+' || amount.back() == '-')){
            amount.pop_back();
        }
        const std::optional<int> value = number(amount, 0, most);
        const auto stat = std::find(STATS.begin(), STATS.end(), lowercase(trimmed(words.substr(space))));
        if (!value || stat == STATS.end()){
            return std::nullopt;
        }
        out[static_cast<size_t>(stat - STATS.begin())] = *value;
    }
    return out;
}

//  "Sparky (Pikachu) (M) @ Light Ball"
void read_first_line(std::string line, Set& set){
    const size_t at = line.rfind(" @ ");
    if (at != std::string::npos){
        set.item = trimmed(line.substr(at + 3));
        if (lowercase(short_name(set.item)) == "noitem"){
            set.item.clear();
        }
        line = trimmed(line.substr(0, at));
    }
    if (line.size() > 4){
        const std::string end = line.substr(line.size() - 4);
        if (end == " (M)" || end == " (F)" || end == " (N)"){
            set.gender = end[2];
            line = trimmed(line.substr(0, line.size() - 4));
        }
    }
    const size_t bracket = line.rfind('(');
    if (!line.empty() && line.back() == ')' && bracket != std::string::npos){
        set.species = trimmed(line.substr(bracket + 1, line.size() - bracket - 2));
        set.name = free_text(line.substr(0, bracket));
    }else{
        set.species = line;
    }
}

//  Empty: read. Otherwise what is wrong with the line.
std::string read_line(const std::string& line, Set& set){
    if (line.front() == '-' || line.front() == '~'){
        std::string move = trimmed(line.substr(1));
        const std::optional<std::string> type = after(move, "Hidden Power [");
        if (type){
            //  (The IVs that it needs are the server's work.)
            move = "Hidden Power " + short_name(*type);
        }
        if (short_name(move).empty()){
            //  (An empty place in the team builder.)
            return "";
        }
        if (move == "Frustration" && !set.happiness){
            set.happiness = 0;
        }
        set.moves.emplace_back(std::move(move));
        return set.moves.size() > MOST_MOVES ? "a Pokemon has at most four moves" : "";
    }
    if (const auto ability = after(line, "Ability:")){
        set.ability = *ability;
        return "";
    }
    if (const auto ability = after(line, "Trait:")){
        set.ability = *ability;
        return "";
    }
    if (const auto shiny = after(line, "Shiny:")){
        set.shiny = lowercase(*shiny) == "yes";
        return "";
    }
    if (const auto giant = after(line, "Gigantamax:")){
        set.gigantamax = lowercase(*giant) == "yes";
        return "";
    }
    if (const auto level = after(line, "Level:")){
        const std::optional<int> value = number(*level, 1, 100);
        set.level = value.value_or(100);
        return value ? "" : "a level is a number from 1 to 100";
    }
    if (const auto happiness = after(line, "Happiness:")){
        set.happiness = number(*happiness, 0, 255);
        return set.happiness ? "" : "the happiness is a number from 0 to 255";
    }
    if (const auto level = after(line, "Dynamax Level:")){
        set.dynamax_level = number(*level, 0, 10);
        return set.dynamax_level ? "" : "the Dynamax level is a number from 0 to 10";
    }
    if (const auto ball = after(line, "Pokeball:")){
        set.pokeball = *ball;
        return "";
    }
    if (const auto type = after(line, "Hidden Power:")){
        set.hidden_power = *type;
        return "";
    }
    if (const auto type = after(line, "Tera Type:")){
        set.tera_type = *type;
        return "";
    }
    if (const auto evs = after(line, "EVs:")){
        set.evs = read_spread(*evs, 0, 255);
        return set.evs ? "" : "write the EVs like \"EVs: 252 Atk / 4 SpD / 252 Spe\"";
    }
    if (const auto ivs = after(line, "IVs:")){
        set.ivs = read_spread(*ivs, 31, 31);
        return set.ivs ? "" : "write the IVs like \"IVs: 0 Atk / 30 Spe\"";
    }
    const std::string small = lowercase(line);
    const std::string NATURE = " nature";
    if (small.size() > NATURE.size() && small.ends_with(NATURE)){
        const std::string nature = line.substr(0, line.size() - NATURE.size());
        if (std::all_of(nature.begin(), nature.end(), is_letter)){
            set.nature = nature;
            return "";
        }
    }
    return "this is not a line of a team as Pokemon Showdown exports it. (Between two Pokemon there is an empty line.)";
}

std::string spread_text(const std::optional<Spread>& spread, int usual){
    if (!spread || std::all_of(spread->begin(), spread->end(), [&](int x){ return x == usual; })){
        return "";
    }
    std::string out;
    for (size_t c = 0; c < spread->size(); c++){
        out += (c == 0 ? "" : ",") + ((*spread)[c] == usual ? std::string() : std::to_string((*spread)[c]));
    }
    return out;
}
std::string pack_set(const Set& set){
    const std::string species = short_name(set.species);
    const std::string name = set.name.empty() ? free_text(set.species) : set.name;
    std::string out = name;
    out += "|" + (short_name(name) == species ? std::string() : species);
    out += "|" + short_name(set.item);
    out += "|" + short_name(set.ability);
    out += "|";
    for (size_t c = 0; c < set.moves.size(); c++){
        out += (c == 0 ? "" : ",") + short_name(set.moves[c]);
    }
    out += "|" + set.nature;
    out += "|" + spread_text(set.evs, 0);
    out += "|" + set.gender;
    out += "|" + spread_text(set.ivs, 31);
    out += set.shiny ? "|S" : "|";
    out += "|" + (set.level == 100 ? std::string() : std::to_string(set.level));
    out += "|" + (set.happiness.value_or(255) == 255 ? std::string() : std::to_string(*set.happiness));
    const bool usual_dynamax = set.dynamax_level.value_or(10) == 10;
    if (!set.hidden_power.empty() || !set.pokeball.empty() || set.gigantamax || !usual_dynamax || !set.tera_type.empty()){
        out += "," + short_name(set.hidden_power);
        out += "," + short_name(set.pokeball);
        out += set.gigantamax ? ",G" : ",";
        out += "," + (usual_dynamax ? std::string() : std::to_string(*set.dynamax_level));
        out += "," + short_name(set.tera_type);
    }
    return out;
}

PackedTeam wrong(std::string error){
    PackedTeam out;
    out.error = std::move(error);
    return out;
}

}   //  namespace


PackedTeam pack_team(const std::string& text){
    const std::string all = trimmed(text);
    if (all.empty()){
        return wrong("There is no team.");
    }
    if (all.front() == '[' || all.front() == '{'){
        return wrong("This is not a team as Pokemon Showdown exports it. Open the team there, choose Import/Export, and copy the text.");
    }
    PackedTeam out;
    if (all.find('\n') == std::string::npos && std::count(all.begin(), all.end(), '|') >= 10){
        out.packed = all;
        out.pokemon = static_cast<size_t>(std::count(all.begin(), all.end(), ']')) + 1;
        return out;
    }

    std::vector<Set> sets;
    bool in_set = false;
    size_t headers = 0;
    for (const std::string& raw : split(all, '\n')){
        const std::string line = trimmed(raw);
        if (line.empty() || line == "---"){
            in_set = false;
            continue;
        }
        if (line.starts_with("===")){
            //  "=== [gen9ou] My team ==="
            in_set = false;
            headers++;
            if (headers > 1){
                return wrong("There is more than one team here. Paste only the one to play with.");
            }
            continue;
        }
        if (!in_set){
            in_set = true;
            sets.emplace_back();
            read_first_line(line, sets.back());
            if (short_name(sets.back().species).empty()){
                return wrong("Which Pokemon is this: \"" + line + "\"?");
            }
            continue;
        }
        const std::string error = read_line(line, sets.back());
        if (!error.empty()){
            return wrong(sets.back().species + ", \"" + line + "\": " + error);
        }
    }
    if (sets.empty()){
        return wrong("There is no team.");
    }
    if (sets.size() > MOST_POKEMON){
        return wrong("This team has " + std::to_string(sets.size()) + " Pokemon: at most six can be in one.");
    }
    for (const Set& set : sets){
        if (set.moves.empty()){
            return wrong(set.species + " has no moves.");
        }
        out.packed += (out.packed.empty() ? "" : "]") + pack_set(set);
    }
    out.pokemon = sets.size();
    return out;
}


}
}
}
