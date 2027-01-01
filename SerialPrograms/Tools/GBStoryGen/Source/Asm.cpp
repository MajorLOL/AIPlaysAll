/*  Game Boy Story Generator: reading the text of a disassembly
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <system_error>
#include <utility>
#include "Asm.h"

namespace GBStoryGen{


namespace{

bool is_name_letter(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
std::string lower(std::string text){
    for (char& c : text){
        if (c >= 'A' && c <= 'Z'){
            c = (char)(c - 'A' + 'a');
        }
    }
    return text;
}

//  Without the remark at its end.
std::string without_remark(const std::string& line){
    bool quoted = false;
    for (size_t c = 0; c < line.size(); c++){
        if (line[c] == '"' && (c == 0 || line[c - 1] != '\\')){
            quoted = !quoted;
        }else if (line[c] == ';' && !quoted){
            return line.substr(0, c);
        }
    }
    return line;
}

std::vector<std::string> arguments(const std::string& text){
    std::vector<std::string> ret;
    std::string now;
    bool quoted = false;
    int depth = 0;
    for (size_t c = 0; c < text.size(); c++){
        const char letter = text[c];
        if (letter == '"' && (c == 0 || text[c - 1] != '\\')){
            quoted = !quoted;
        }
        if (!quoted && (letter == '(' || letter == '[')){
            depth++;
        }
        if (!quoted && (letter == ')' || letter == ']')){
            depth--;
        }
        if (letter == ',' && !quoted && depth <= 0){
            ret.push_back(strip(now));
            now.clear();
            continue;
        }
        now += letter;
    }
    if (!strip(now).empty()){
        ret.push_back(strip(now));
    }
    return ret;
}

//  Whether what follows is for this edition. What is not about editions (checks
//  of the disassembly itself) counts as true.
bool holds(const std::string& condition, const std::set<std::string>& defines){
    bool ret = true;
    for (const std::string& all : split(condition, '&')){
        const std::string part = strip(all);
        const size_t at = part.find("DEF(");
        if (at == std::string::npos){
            continue;
        }
        const size_t end = part.find(')', at);
        const std::string name = strip(part.substr(at + 4, end - at - 4));
        if (name.empty() || name[0] != '_'){
            continue;
        }
        const bool is_not = at > 0 && part.find('!') < at;
        ret = ret && (defines.find(name) != defines.end()) != is_not;
    }
    return ret;
}

}


std::string read_file(const std::string& path){
    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file){
        throw std::runtime_error("cannot read " + path);
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}
std::vector<unsigned char> read_bytes(const std::string& path){
    const std::string text = read_file(path);
    return std::vector<unsigned char>(text.begin(), text.end());
}
bool file_exists(const std::string& path){
    std::error_code error;
    return std::filesystem::is_regular_file(std::filesystem::path(path), error);
}
std::vector<std::string> asm_files(const std::string& folder){
    std::vector<std::string> ret;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(std::filesystem::path(folder))){
        if (entry.is_regular_file() && entry.path().extension() == ".asm"){
            ret.push_back(entry.path().generic_string());
        }
    }
    std::sort(ret.begin(), ret.end());
    return ret;
}

std::vector<std::string> split(const std::string& text, char at){
    std::vector<std::string> ret;
    std::string now;
    for (const char c : text){
        if (c == at){
            ret.push_back(now);
            now.clear();
        }else{
            now += c;
        }
    }
    ret.push_back(now);
    return ret;
}
std::string strip(const std::string& text){
    size_t from = 0;
    size_t to = text.size();
    const auto empty = [](char c){ return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (from < to && empty(text[from])){
        from++;
    }
    while (to > from && empty(text[to - 1])){
        to--;
    }
    return text.substr(from, to - from);
}
bool begins_with(const std::string& text, const std::string& start){
    return text.size() >= start.size() && text.compare(0, start.size(), start) == 0;
}
bool ends_with(const std::string& text, const std::string& end){
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}
bool read_number(const std::string& text, int& number){
    int base = 10;
    size_t at = 0;
    bool minus = false;
    if (at < text.size() && text[at] == '-'){
        minus = true;
        at++;
    }
    if (at < text.size() && (text[at] == '$' || text[at] == '%')){
        base = text[at] == '$' ? 16 : 2;
        at++;
    }
    if (at >= text.size()){
        return false;
    }
    int ret = 0;
    for (; at < text.size(); at++){
        const char c = text[at];
        const int digit =
            c >= '0' && c <= '9' ? c - '0' :
            c >= 'a' && c <= 'f' ? c - 'a' + 10 :
            c >= 'A' && c <= 'F' ? c - 'A' + 10 : 99;
        if (digit >= base){
            return false;
        }
        ret = ret * base + digit;
    }
    number = minus ? -ret : ret;
    return true;
}
std::vector<std::string> names_in(const std::string& text){
    std::vector<std::string> ret;
    std::string now;
    bool quoted = false;
    for (size_t c = 0; c <= text.size(); c++){
        const char letter = c < text.size() ? text[c] : ' ';
        if (letter == '"'){
            quoted = !quoted;
        }
        if (!quoted && is_name_letter(letter)){
            now += letter;
            continue;
        }
        if (!now.empty() && !(now[0] >= '0' && now[0] <= '9')){
            ret.push_back(now);
        }
        now.clear();
    }
    return ret;
}


std::vector<Line> read_asm(const std::string& path, const std::set<std::string>& defines){
    std::vector<Line> ret;
    std::string text;
    int number = 0;
    int first = 0;
    int macro = 0;
    //  For each "IF" around: whether this part counts, and whether one did.
    struct If{ bool now; bool had; };
    std::vector<If> ifs;

    for (const std::string& raw : split(read_file(path), '\n')){
        number++;
        const std::string part = without_remark(raw);
        if (text.empty()){
            first = number;
        }
        const std::string bare = strip(part);
        if (!bare.empty() && bare.back() == '\\'){
            text += (text.empty() ? part.substr(0, part.find_last_of('\\')) : " " + bare.substr(0, bare.size() - 1));
            continue;
        }
        const std::string whole = text.empty() ? part : text + " " + bare;
        text.clear();

        const std::string line = strip(whole);
        if (line.empty()){
            continue;
        }
        const size_t space = line.find_first_of(" \t(");
        const std::string word = lower(line.substr(0, space));
        const std::string rest = space == std::string::npos ? "" : strip(line.substr(space));
        if (word == "macro" || word == "macro?"){
            macro++;
            continue;
        }
        if (word == "endm"){
            macro = std::max(0, macro - 1);
            continue;
        }
        if (macro > 0){
            continue;
        }
        if (word == "if"){
            const bool is_so = holds(rest, defines);
            ifs.push_back(If{is_so, is_so});
            continue;
        }
        if (word == "elif" && !ifs.empty()){
            const bool is_so = !ifs.back().had && holds(rest, defines);
            ifs.back() = If{is_so, ifs.back().had || is_so};
            continue;
        }
        if (word == "else" && !ifs.empty()){
            ifs.back() = If{!ifs.back().had, true};
            continue;
        }
        if (word == "endc" && !ifs.empty()){
            ifs.pop_back();
            continue;
        }
        if (std::any_of(ifs.begin(), ifs.end(), [](const If& one){ return !one.now; })){
            continue;
        }

        Line one;
        one.number = first;
        std::string body = line;
        size_t end = 0;
        while (end < body.size() && (is_name_letter(body[end]) || body[end] == '.' || body[end] == '@')){
            end++;
        }
        if (end > 0 && end < body.size() && body[end] == ':'){
            one.label = body.substr(0, end);
            while (end < body.size() && body[end] == ':'){
                end++;
            }
            body = strip(body.substr(end));
        }else if (body[0] == '.' && !(whole[0] == ' ' || whole[0] == '\t')){
            one.label = body.substr(0, end);
            body = strip(body.substr(end));
        }
        const size_t gap = body.find_first_of(" \t");
        one.op = body.substr(0, gap);
        if (gap != std::string::npos){
            one.args = arguments(body.substr(gap));
        }
        ret.push_back(one);
    }
    return ret;
}


void Constants::add(const std::string& name, int value){
    m_values[name] = value;
    m_order.emplace_back(name, value);
}
int Constants::get(const std::string& name, const std::string& what) const{
    const std::map<std::string, int>::const_iterator found = m_values.find(name);
    if (found == m_values.end()){
        throw std::runtime_error("no such " + what + ": " + name);
    }
    return found->second;
}
int Constants::value(const std::string& text) const{
    int number = 0;
    if (read_number(text, number)){
        return number;
    }
    return get(text, "constant");
}
void Constants::read(const std::string& path, const std::set<std::string>& defines){
    int next = 0;
    int step = 1;
    for (const Line& line : read_asm(path, defines)){
        const std::string op = lower(line.op);
        const auto number = [&](size_t index, int without){
            if (index >= line.args.size() || strip(line.args[index]).empty()){
                return without;
            }
            //  "$550 - 1", "NUM_BADGES + 2"
            int ret = 0;
            int sign = 1;
            for (const std::string& part : split(line.args[index], ' ')){
                const std::string word = strip(part);
                if (word == "+" || word == "-"){
                    sign = word == "+" ? 1 : -1;
                }else if (!word.empty()){
                    ret += sign * value(word);
                    sign = 1;
                }
            }
            return ret;
        };
        if (op == "const_def"){
            next = number(0, 0);
            step = number(1, 1);
        }else if (op == "object_const_def"){
            next = 1;
            step = 1;
        }else if ((op == "const" || op == "const_export" || op == "map_const") && !line.args.empty()){
            add(line.args[0], next);
            next += step;
        }else if ((op == "add_tm" || op == "add_hm") && !line.args.empty()){
            add((op == "add_tm" ? "TM_" : "HM_") + line.args[0], next);
            next += step;
        }else if (op == "const_skip"){
            next += step * number(0, 1);
        }else if (op == "const_next"){
            next = number(0, next);
        }else if (op == "def" && line.args.size() == 1){
            //  DEF NAME EQU 12
            std::vector<std::string> words;
            for (const std::string& word : split(line.args[0], ' ')){
                if (!strip(word).empty()){
                    words.push_back(strip(word));
                }
            }
            int one = 0;
            if (words.size() == 3 && (words[1] == "EQU" || words[1] == "equ") && read_number(words[2], one)){
                add(words[0], one);
            }
        }
    }
}


void Scripts::read(const std::string& root, const std::string& file, const std::set<std::string>& defines){
    if (has_file(file)){
        return;
    }
    std::vector<std::unique_ptr<Block>>& blocks = m_files[file];
    for (const Line& line : read_asm(root + "/" + file, defines)){
        const bool begins = !line.label.empty() && line.label[0] != '.' && line.label.find('.') == std::string::npos;
        if (begins || blocks.empty()){
            blocks.push_back(std::make_unique<Block>());
            blocks.back()->file = file;
            blocks.back()->label = begins ? line.label : "";
        }
        blocks.back()->lines.push_back(line);
        if (begins){
            m_labels[line.label] = blocks.back().get();
        }
    }
    //  What does not run on into the next one.
    const std::set<std::string> ends = {
        "ret", "jp", "jr", "jpfar", "farjp", "reti", "db", "dw", "dba", "dbw", "text_end", "done", "script_mart", "end", "endall",
        "endcallback", "sjump", "jumpstd", "farsjump", "step_end", "step_resume", "trainer", "itemball", "hiddenitem", "INCBIN",
        "INCLUDE", "text_jump", "text_far", "assert_table_length", "SECTION", "ds", "prompt",
    };
    for (size_t c = 0; c + 1 < blocks.size(); c++){
        std::string last;
        for (const Line& line : blocks[c]->lines){
            last = line.op.empty() ? last : line.op;
        }
        if (ends.find(last) == ends.end()){
            blocks[c]->next = blocks[c + 1].get();
        }
    }
}
const Block* Scripts::find(const std::string& label) const{
    const std::map<std::string, const Block*>::const_iterator found = m_labels.find(label);
    return found == m_labels.end() ? nullptr : found->second;
}
std::vector<const Block*> Scripts::reached(
    const std::vector<std::string>& files, const std::vector<std::string>& labels, const std::string& closed
) const{
    std::vector<const Block*> ret;
    std::set<const Block*> seen;
    const auto add = [&](const Block* block){
        if (block != nullptr && seen.insert(block).second){
            ret.push_back(block);
        }
    };
    for (const std::string& file : files){
        const auto found = m_files.find(file);
        if (found == m_files.end()){
            continue;
        }
        for (const std::unique_ptr<Block>& block : found->second){
            add(block.get());
        }
    }
    for (const std::string& label : labels){
        add(find(label));
    }
    for (size_t c = 0; c < ret.size(); c++){
        const Block* const block = ret[c];
        add(block->next);
        for (const Line& line : block->lines){
            for (const std::string& arg : line.args){
                for (const std::string& name : names_in(arg)){
                    const Block* const other = find(name);
                    if (other == nullptr || other->file == block->file){
                        add(other);
                    }else if (!begins_with(other->file, closed)){
                        add(other);
                    }else if (begins_with(block->file, closed)){
                        //  "CeruleanCity_2.asm" goes with "CeruleanCity.asm".
                        const std::string stem = block->file.substr(0, block->file.find_last_of('.'));
                        if (begins_with(other->file, stem + "_")){
                            add(other);
                        }
                        //  A text of another map: the switches of the mansion.
                        if (line.op == "dw_const" && line.args.size() >= 2 && begins_with(line.args[1], "TEXT_")){
                            add(other);
                        }
                    }
                }
            }
        }
    }
    return ret;
}


}
