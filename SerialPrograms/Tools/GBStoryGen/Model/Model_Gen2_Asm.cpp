/*  Game Boy Story Generator: reading the assembler text of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include "Model_Gen2_Asm.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

bool name_letter(char c){
    return std::isalnum((unsigned char)c) != 0 || c == '_' || c == '.' || c == '#' || c == '@';
}
std::string_view trimmed(std::string_view text){
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')){
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')){
        text.remove_suffix(1);
    }
    return text;
}
//  Without the comment; a ; between quotes is none.
std::string_view without_comment(std::string_view text){
    bool quoted = false;
    for (size_t c = 0; c < text.size(); c++){
        if (text[c] == '"'){
            quoted = !quoted;
        }else if (text[c] == ';' && !quoted){
            return text.substr(0, c);
        }
    }
    return text;
}
bool same_word(std::string_view one, const char* other){
    size_t c = 0;
    for (; c < one.size() && other[c] != 0; c++){
        if (std::toupper((unsigned char)one[c]) != other[c]){
            return false;
        }
    }
    return c == one.size() && other[c] == 0;
}
std::string_view take_word(std::string_view& text){
    size_t c = 0;
    while (c < text.size() && text[c] != ' ' && text[c] != '\t' && text[c] != '(' && text[c] != '"'){
        c++;
    }
    const std::string_view word = text.substr(0, c);
    text = trimmed(text.substr(c));
    return word;
}

}


bool Asm::load_file(const std::string& path, std::string& text){
    std::ifstream file(path, std::ios::binary);
    if (!file){
        return false;
    }
    std::ostringstream all;
    all << file.rdbuf();
    text = all.str();
    return true;
}

Asm::Asm(const std::string& checkout, const std::string& edition)
    : m_folder(checkout)
    , m_crystal(edition == "Crystal")
{
    m_defined = {edition == "Gold" ? "_GOLD" : edition == "Silver" ? "_SILVER" : "_CRYSTAL"};
    m_scopes.push_back("");
    read_symbols(checkout + (edition == "Gold" ? "/pokegold.sym" : edition == "Silver" ? "/pokesilver.sym" : "/pokecrystal.sym"));

    const auto read_folder = [&](const std::string& name){
        std::vector<std::string> files;
        std::error_code error;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(checkout + "/" + name, error)){
            if (entry.path().extension() == ".asm"){
                files.push_back(entry.path().generic_string());
            }
        }
        if (files.empty()){
            throw std::runtime_error("No .asm files in " + checkout + "/" + name + ".");
        }
        std::sort(files.begin(), files.end());
        for (const std::string& file : files){
            read_file(file);
        }
    };
    m_constants["TRUE"] = 1;
    m_constants["FALSE"] = 0;
    //  (From hardware.inc.)
    m_constants["TILE_WIDTH"] = 8;
    m_constants["SCREEN_WIDTH"] = 20;
    m_constants["SCREEN_HEIGHT"] = 18;
    //  Some of them use numbers of others: twice.
    read_folder("constants");
    m_lines.clear();
    m_labels.clear();
    m_label_places.clear();
    read_folder("constants");
    read_folder("data");
    read_folder("engine");
    read_folder("home");
    read_folder("maps");
}

void Asm::read_symbols(const std::string& path){
    std::string text;
    if (!load_file(path, text)){
        throw std::runtime_error("There is no " + path + ".");
    }
    size_t begin = 0;
    while (begin < text.size()){
        size_t end = text.find('\n', begin);
        end = end == std::string::npos ? text.size() : end;
        //  "05:4a1c Name"
        if (end - begin > 8 && text[begin] != ';' && text[begin + 2] == ':'){
            const std::string line = text.substr(begin, end - begin);
            Symbol symbol;
            symbol.bank = std::stoi(line.substr(0, 2), nullptr, 16);
            symbol.address = (uint16_t)std::stoi(line.substr(3, 4), nullptr, 16);
            std::string name(trimmed(std::string_view(line).substr(8)));
            m_symbols.emplace(std::move(name), symbol);
        }
        begin = end + 1;
    }
}

//  The doors under Goldenrod are written with loops and two macros of their own:
//  "ugdoor_def X, Y, CLOSED, OPEN, ..." for each door, and for all of them
//  "for n, 1, ugdoor_n + 1 ... changeugdoor n, OPEN ... endr".
static std::string without_loops(const std::string& text){
    std::vector<std::vector<std::string>> doors;
    std::vector<std::string> loop;
    std::string ret;
    bool in_macro = false;
    bool in_loop = false;
    size_t begin = 0;
    const auto one_line = [&](const std::string& line, int number){
        std::string filled = line;
        for (size_t at = filled.find("{d:n}"); number > 0 && at != std::string::npos; at = filled.find("{d:n}")){
            filled.replace(at, 5, std::to_string(number));
        }
        const size_t change = filled.find("changeugdoor n,");
        if (change == std::string::npos || number <= 0){
            ret += filled + "\n";
            return;
        }
        const std::vector<std::string>& door = doors[(size_t)number - 1];
        const size_t which = filled.find("OPEN", change) != std::string::npos ? 3 : 2;
        for (size_t c = 0; c + 3 < door.size(); c += 4){
            ret += "\tchangeblock " + door[c] + ", " + door[c + 1] + ", " + door[c + which] + "\n";
        }
    };
    while (begin < text.size()){
        size_t end = text.find('\n', begin);
        end = end == std::string::npos ? text.size() : end;
        const std::string line = text.substr(begin, end - begin);
        begin = end + 1;
        std::string_view rest = trimmed(without_comment(line));
        const std::string_view word = take_word(rest);
        if (in_macro || same_word(word, "MACRO")){
            in_macro = !same_word(word, "ENDM");
            ret += line + "\n";
        }else if (same_word(word, "UGDOOR_DEF")){
            doors.push_back(Asm::split(rest));
        }else if (same_word(word, "FOR")){
            in_loop = true;
        }else if (same_word(word, "ENDR")){
            for (size_t c = 0; c < doors.size(); c++){
                for (const std::string& of_loop : loop){
                    one_line(of_loop, (int)c + 1);
                }
            }
            loop.clear();
            in_loop = false;
        }else if (in_loop){
            loop.push_back(line);
        }else{
            ret += line + "\n";
        }
    }
    return ret;
}

void Asm::read_file(const std::string& path){
    m_texts.emplace_back();
    if (!load_file(path, m_texts.back())){
        return;
    }
    if (m_texts.back().find("ugdoor_def") != std::string::npos){
        m_texts.back() = without_loops(m_texts.back());
    }
    const std::string& text = m_texts.back();
    const int file = (int)m_names.size();
    m_names.push_back(path.size() > m_folder.size() ? path.substr(m_folder.size() + 1) : path);
    const bool constants = (m_names.back().rfind("constants/", 0) == 0 || m_names.back().rfind("maps/", 0) == 0);

    //  For every open IF: does it hold now, and has a part of it held already.
    std::vector<std::pair<bool, bool>> conditions;
    bool in_macro = false;
    int number = 0;
    size_t begin = 0;
    while (begin <= text.size()){
        size_t end = text.find('\n', begin);
        end = end == std::string::npos ? text.size() : end;
        std::string_view line = std::string_view(text).substr(begin, end - begin);
        begin = end + 1;
        number++;
        const bool indented = !line.empty() && (line[0] == ' ' || line[0] == '\t');
        line = trimmed(without_comment(line));
        if (line.empty()){
            continue;
        }
        std::string_view rest = line;
        std::string_view word = take_word(rest);

        if (in_macro){
            in_macro = !same_word(word, "ENDM");
            continue;
        }
        if (same_word(word, "MACRO") || same_word(word, "MACRO?")){
            in_macro = true;
            continue;
        }
        if (same_word(word, "IF")){
            const bool outside = conditions.empty() || conditions.back().first;
            const bool holds = outside && condition(rest);
            conditions.emplace_back(holds, holds || !outside);
            continue;
        }
        if (same_word(word, "ELIF") && !conditions.empty()){
            const bool holds = !conditions.back().second && condition(rest);
            conditions.back() = {holds, conditions.back().second || holds};
            continue;
        }
        if (same_word(word, "ELSE") && !conditions.empty()){
            conditions.back() = {!conditions.back().second, true};
            continue;
        }
        if (same_word(word, "ENDC") && !conditions.empty()){
            conditions.pop_back();
            continue;
        }
        if (!conditions.empty() && !conditions.back().first){
            continue;
        }

        //  A label: at the beginning of the line, or with a point in front.
        if (!indented || word[0] == '.'){
            const size_t colon = line.find(':');
            const bool local = word[0] == '.';
            if (colon != std::string_view::npos && line.substr(0, colon).find_first_of(" \t\"(") == std::string_view::npos){
                const std::string name(line.substr(0, colon));
                if (!local && name.find('.') == std::string::npos){
                    m_scopes.push_back(name);
                }
                const std::string whole = local ? m_scopes.back() + name : name;
                m_labels.emplace(whole, (int)m_lines.size());
                m_label_places.emplace_back((int)m_lines.size(), whole);
                size_t after = colon + 1;
                while (after < line.size() && line[after] == ':'){
                    after++;
                }
                rest = trimmed(line.substr(after));
                if (rest.empty()){
                    continue;
                }
                word = take_word(rest);
            }else if (local && rest.empty()){
                const std::string whole = m_scopes.back() + std::string(word);
                m_labels.emplace(whole, (int)m_lines.size());
                m_label_places.emplace_back((int)m_lines.size(), whole);
                continue;
            }
        }
        if (same_word(word, "DEF") || same_word(word, "REDEF") || constants){
            constant_line(word, rest);
        }
        m_lines.push_back(Line{word, rest, (int)m_scopes.size() - 1, file, number});
    }
    //  Nothing falls through from one file into the next.
    m_lines.push_back(Line{std::string_view("end_of_file"), std::string_view(), (int)m_scopes.size() - 1, file, number});
}

//  "TM{02d:NUMBER}_MOVE", "{NAME}"
std::string Asm::filled_in(std::string_view text) const{
    std::string ret;
    size_t c = 0;
    while (c < text.size()){
        const size_t close = text[c] == '{' ? text.find('}', c) : std::string_view::npos;
        if (close == std::string_view::npos){
            ret += text[c++];
            continue;
        }
        std::string inside(text.substr(c + 1, close - c - 1));
        bool two = false;
        const size_t colon = inside.find(':');
        if (colon != std::string::npos){
            two = inside.find("02") != std::string::npos;
            inside = inside.substr(colon + 1);
        }
        const auto word = m_words.find(inside);
        if (word != m_words.end()){
            ret += word->second;
        }else{
            std::string digits = std::to_string(value(inside));
            ret += (two && digits.size() < 2 ? "0" : "") + digits;
        }
        c = close + 1;
    }
    return ret;
}

void Asm::constant_line(std::string_view word, std::string_view rest){
    const std::vector<std::string> given = split(rest);
    const auto next = [&](const std::string& name){
        m_constants[name] = m_constants["const_value"];
        m_constants["const_value"] += m_constants["const_inc"];
    };
    const auto machine = [&](const std::string& move){
        m_constants[move + "_TMNUM"] = m_constants["__tmhm_value__"];
        m_constants["__tmhm_value__"]++;
    };
    if (word == "def_scene_scripts"){
        m_constants["const_value"] = 0;
        m_constants["const_inc"] = 1;
    }else if (word == "scene_script" || word == "scene_const"){
        const size_t place = word == "scene_script" ? 1 : 0;
        next(given.size() > place ? given[place] : "SCENE_WITHOUT_A_NAME");
    }else if (word == "const_def" || word == "object_const_def"){
        m_constants["const_value"] = word == "object_const_def" ? 2 : given.empty() ? 0 : value(given[0]);
        m_constants["const_inc"] = given.size() > 1 ? value(given[1]) : 1;
    }else if (word == "const" && !given.empty()){
        next(given[0]);
    }else if (word == "shift_const" && !given.empty()){
        m_constants[given[0]] = (int64_t)1 << m_constants["const_value"];
        next(given[0] + "_F");
    }else if (word == "const_skip"){
        m_constants["const_value"] += m_constants["const_inc"] * (given.empty() ? 1 : value(given[0]));
    }else if (word == "const_next" && !given.empty()){
        m_constants["const_value"] = value(given[0]);
    }else if (word == "newgroup" && !given.empty()){
        m_constants["const_value"] += m_constants["const_inc"];
        m_constants["MAPGROUP_" + given[0]] = m_constants["const_value"];
        m_constants["__map_value__"] = 1;
        m_words["CURRENT_NUM_MAPGROUP_MAPS"] = "NUM_" + given[0] + "_MAPS";
    }else if (word == "map_const" && given.size() >= 3){
        m_constants["GROUP_" + given[0]] = m_constants["const_value"];
        m_constants["MAP_" + given[0]] = m_constants["__map_value__"]++;
        m_constants[given[0] + "_WIDTH"] = value(given[1]);
        m_constants[given[0] + "_HEIGHT"] = value(given[2]);
    }else if (word == "endgroup"){
        m_constants[m_words["CURRENT_NUM_MAPGROUP_MAPS"]] = m_constants["__map_value__"] - 1;
    }else if (word == "trainerclass" && !given.empty()){
        m_constants[given[0]] = m_constants["__trainer_class__"]++;
        m_constants["const_value"] = 1;
        m_constants["const_inc"] = 1;
    }else if (word == "add_tm" && !given.empty()){
        next("TM_" + given[0]);
        m_constants[filled_in("TM{02d:__tmhm_value__}_MOVE")] = value(given[0]);
        machine(given[0]);
    }else if (word == "add_hm" && !given.empty()){
        next("HM_" + given[0]);
        m_constants["HM_VALUE"] = m_constants["__tmhm_value__"] - m_constants["NUM_TMS"];
        m_constants[filled_in("HM{02d:HM_VALUE}_MOVE")] = value(given[0]);
        machine(given[0]);
    }else if (word == "add_mt" && !given.empty()){
        machine(given[0]);
    }else if (word == "rsreset"){
        m_constants["_RS"] = 0;
    }else if (word == "rsset" && !given.empty()){
        m_constants["_RS"] = value(given[0]);
    }else if (word == "rb_skip"){
        m_constants["_RS"] += given.empty() ? 1 : value(given[0]);
    }else if (same_word(word, "DEF") || same_word(word, "REDEF")){
        std::string_view text = rest;
        std::string name(take_word(text));
        //  "DEF NAME = 1", "DEF NAME EQU 1", "DEF NAME EQUS ...", "DEF NAME rb 2"
        name = filled_in(name);
        std::string_view kind = take_word(text);
        if (same_word(kind, "EQU") || kind == "="){
            m_constants[name] = value(text);
        }else if (kind == "+="){
            m_constants[name] += value(text);
        }else if (kind == "-="){
            m_constants[name] -= value(text);
        }else if (same_word(kind, "EQUS")){
            m_words[name] = unquote(text);
        }else if (same_word(kind, "RB") || same_word(kind, "RW")){
            m_constants[name] = m_constants["_RS"];
            m_constants["_RS"] += (text.empty() ? 1 : value(text)) * (same_word(kind, "RW") ? 2 : 1);
        }
    }
}

bool Asm::condition(std::string_view text) const{
    return value(text) != 0;
}

bool Asm::knows(const std::string& constant) const{
    return m_constants.count(constant) != 0;
}
std::string Asm::name_of(const std::string& beginning, int64_t number) const{
    std::string best;
    for (const auto& one : m_constants){
        if (one.second == number && one.first.rfind(beginning, 0) == 0 && (best.empty() || one.first < best)){
            best = one.first;
        }
    }
    return best;
}

int64_t Asm::value(std::string_view expression) const{
    std::string_view text = trimmed(expression);
    return sum(text, 0);
}

//  Binary operators by how tight they bind.
int64_t Asm::sum(std::string_view& text, int level) const{
    static const std::vector<std::vector<std::string>> LEVELS = {
        {"||"}, {"&&"}, {"==", "!=", "<=", ">=", "<", ">"}, {"+", "-"}, {"&", "|", "^"}, {"<<", ">>"}, {"*", "/", "%"},
    };
    if (level == (int)LEVELS.size()){
        return atom(text);
    }
    int64_t left = sum(text, level + 1);
    while (true){
        text = trimmed(text);
        std::string found;
        for (const std::string& one : LEVELS[(size_t)level]){
            if (text.substr(0, one.size()) == one){
                found = one;
                break;
            }
        }
        const char after = text.size() > 1 ? text[1] : ' ';
        if (found.empty() || ((found == "<" || found == ">") && after == found[0]) || ((found == "&" || found == "|") && after == found[0])){
            return left;
        }
        text.remove_prefix(found.size());
        const int64_t right = sum(text, level + 1);
        if (found == "||"){
            left = left != 0 || right != 0 ? 1 : 0;
        }else if (found == "&&"){
            left = left != 0 && right != 0 ? 1 : 0;
        }else if (found == "=="){
            left = left == right ? 1 : 0;
        }else if (found == "!="){
            left = left != right ? 1 : 0;
        }else if (found == "<="){
            left = left <= right ? 1 : 0;
        }else if (found == ">="){
            left = left >= right ? 1 : 0;
        }else if (found == "<"){
            left = left < right ? 1 : 0;
        }else if (found == ">"){
            left = left > right ? 1 : 0;
        }else if (found == "+"){
            left += right;
        }else if (found == "-"){
            left -= right;
        }else if (found == "&"){
            left &= right;
        }else if (found == "|"){
            left |= right;
        }else if (found == "^"){
            left ^= right;
        }else if (found == "<<"){
            left <<= right;
        }else if (found == ">>"){
            left >>= right;
        }else if (found == "*"){
            left *= right;
        }else if (right != 0){
            left = found == "/" ? left / right : left % right;
        }
    }
}

int64_t Asm::atom(std::string_view& text) const{
    text = trimmed(text);
    if (text.empty()){
        return 0;
    }
    const char first = text[0];
    if (first == '-' || first == '~' || first == '!' || first == '+'){
        text.remove_prefix(1);
        const int64_t number = atom(text);
        return first == '-' ? -number : first == '~' ? ~number : first == '!' ? (number == 0 ? 1 : 0) : number;
    }
    if (first == '('){
        text.remove_prefix(1);
        const int64_t number = sum(text, 0);
        text = trimmed(text);
        if (!text.empty() && text[0] == ')'){
            text.remove_prefix(1);
        }
        return number;
    }
    int base = first == '$' ? 16 : first == '%' ? 2 : std::isdigit((unsigned char)first) != 0 ? 10 : 0;
    if (base != 0){
        size_t c = base == 10 ? 0 : 1;
        int64_t number = 0;
        for (; c < text.size(); c++){
            const char one = (char)std::tolower((unsigned char)text[c]);
            const int digit = one >= '0' && one <= '9' ? one - '0' : one >= 'a' && one <= 'f' ? one - 'a' + 10 : 99;
            if (one == '_'){
                continue;
            }
            if (digit >= base){
                break;
            }
            number = number * base + digit;
        }
        text.remove_prefix(c);
        text = trimmed(text);
        //  "2 percent": of 255.
        if (text.substr(0, 7) == "percent"){
            text.remove_prefix(7);
            number = number * 255 / 100;
        }else if (text.substr(0, 6) == "out_of"){
            text.remove_prefix(6);
            const int64_t of = atom(text);
            number = of == 0 ? 0 : number * 256 / of;
        }
        return number;
    }
    if (first == '"'){
        const size_t close = text.find('"', 1);
        text.remove_prefix(close == std::string_view::npos ? text.size() : close + 1);
        return 0;
    }
    size_t c = 0;
    while (c < text.size() && name_letter(text[c])){
        c++;
    }
    if (c == 0){
        text.remove_prefix(1);
        return 0;
    }
    const std::string name(text.substr(0, c));
    text = trimmed(text.substr(c));
    if (!text.empty() && text[0] == '('){
        //  A function: what is between its brackets.
        int depth = 0;
        size_t close = 0;
        for (; close < text.size(); close++){
            depth += text[close] == '(' ? 1 : text[close] == ')' ? -1 : 0;
            if (depth == 0){
                break;
            }
        }
        const std::string_view inside = trimmed(text.substr(1, close > 0 ? close - 1 : 0));
        text.remove_prefix(std::min(text.size(), close + 1));
        if (same_word(name, "DEF")){
            const std::string what(inside);
            return std::find(m_defined.begin(), m_defined.end(), what) != m_defined.end() || m_constants.count(what) != 0 ? 1 : 0;
        }
        if (same_word(name, "BANK")){
            const Symbol* const found = symbol(std::string(inside));
            return found == nullptr ? 0 : found->bank;
        }
        if (same_word(name, "LOW")){
            return value(inside) & 0xff;
        }
        if (same_word(name, "HIGH")){
            return value(inside) >> 8 & 0xff;
        }
        return value(inside);
    }
    const auto constant = m_constants.find(name);
    if (constant != m_constants.end()){
        return constant->second;
    }
    const auto word = m_words.find(name);
    if (word != m_words.end() && word->second != name){
        return value(word->second);
    }
    const Symbol* const found = symbol(name);
    return found == nullptr ? 0 : found->address;
}


int Asm::find(const std::string& label) const{
    const auto found = m_labels.find(label);
    return found == m_labels.end() ? -1 : found->second;
}
std::string Asm::whole_label(int number, std::string_view label) const{
    return !label.empty() && label[0] == '.' ? m_scopes[(size_t)line(number).scope] + std::string(label) : std::string(label);
}
int Asm::find_from(int number, std::string_view label) const{
    return find(whole_label(number, label));
}
std::string Asm::place(int number) const{
    const auto after = std::upper_bound(
        m_label_places.begin(), m_label_places.end(), number,
        [](int one, const std::pair<int, std::string>& other){ return one < other.first; }
    );
    return after == m_label_places.begin() ? "" : std::prev(after)->second;
}
std::vector<std::string> Asm::arguments(int number) const{
    return split(line(number).rest);
}

std::vector<int64_t> Asm::numbers(int from) const{
    std::vector<int64_t> ret;
    if (from >= 0 && from < size() && line(from).word == "INCLUDE" && !arguments(from).empty()){
        //  The table is in a file of its own, without a label.
        const std::string wanted = unquote(arguments(from)[0]);
        for (int c = 0; c < size(); c++){
            const std::string& name = m_names[(size_t)line(c).file];
            if (name.size() >= wanted.size() && name.compare(name.size() - wanted.size(), wanted.size(), wanted) == 0){
                from = c;
                break;
            }
        }
    }
    for (int c = from; c >= 0 && c < size(); c++){
        if (ret.empty() && (line(c).word == "table_width" || line(c).word == "list_start")){
            continue;
        }
        if (line(c).word != "db" && line(c).word != "dw"){
            break;
        }
        for (const std::string& one : arguments(c)){
            ret.push_back(value(one));
        }
        if (c + 1 < size() && place(c + 1) != place(c)){
            break;
        }
    }
    return ret;
}

const Symbol* Asm::symbol(const std::string& name) const{
    const auto found = m_symbols.find(name);
    return found == m_symbols.end() ? nullptr : &found->second;
}
uint16_t Asm::address(const std::string& name) const{
    const Symbol* const found = symbol(name);
    return found == nullptr ? (uint16_t)0 : found->address;
}

std::vector<std::string> Asm::split(std::string_view text){
    std::vector<std::string> ret;
    text = trimmed(text);
    if (text.empty()){
        return ret;
    }
    size_t begin = 0;
    int depth = 0;
    bool quoted = false;
    for (size_t c = 0; c <= text.size(); c++){
        if (c == text.size() || (text[c] == ',' && depth == 0 && !quoted)){
            ret.emplace_back(trimmed(text.substr(begin, c - begin)));
            begin = c + 1;
        }else if (text[c] == '"'){
            quoted = !quoted;
        }else if (!quoted && text[c] == '('){
            depth++;
        }else if (!quoted && text[c] == ')'){
            depth--;
        }
    }
    return ret;
}
std::string Asm::unquote(std::string_view text){
    text = trimmed(text);
    if (text.size() >= 2 && text.front() == '"'){
        const size_t close = text.rfind('"');
        return std::string(text.substr(1, close - 1));
    }
    return std::string(text);
}


}
}
