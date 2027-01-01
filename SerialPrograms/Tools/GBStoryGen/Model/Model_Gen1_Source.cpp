/*  Game Boy Story Generator: the data of pret/pokered and pret/pokeyellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  As much of the language of RGBDS as the constants, the macros and the tables
 *  of these two checkouts use. A line of the program itself is passed over; the
 *  names it mentions are remembered (names_after()).
 *
 */

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
#include "Model_Gen1_Source.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

bool letter_of_name(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '@' || c == '#' || c == '$';
}
bool begins_name(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '.';
}
std::string trimmed(const std::string& text){
    size_t first = 0;
    size_t last = text.size();
    while (first < last && (text[first] == ' ' || text[first] == '\t' || text[first] == '\r')){
        first++;
    }
    while (last > first && (text[last - 1] == ' ' || text[last - 1] == '\t' || text[last - 1] == '\r')){
        last--;
    }
    return text.substr(first, last - first);
}
std::string in_capitals(std::string text){
    for (char& c : text){
        if (c >= 'a' && c <= 'z'){
            c = (char)(c - 'a' + 'A');
        }
    }
    return text;
}
//  The line without its remark.
std::string without_remark(const std::string& line){
    char quote = 0;
    for (size_t c = 0; c < line.size(); c++){
        const char letter = line[c];
        if (quote != 0){
            if (letter == '\\'){
                c++;
            }else if (letter == quote){
                quote = 0;
            }
        }else if (letter == '"'){
            quote = letter;
        }else if (letter == '\'' && c + 2 < line.size() && line.find('\'', c + 1) != std::string::npos && line.find('\'', c + 1) - c <= 7){
            c = line.find('\'', c + 1);
        }else if (letter == ';'){
            return line.substr(0, c);
        }
    }
    return line;
}
std::string first_word(const std::string& line, std::string& rest){
    size_t end = 0;
    while (end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != '"' && line[end] != ','){
        end++;
    }
    rest = trimmed(line.substr(end));
    return line.substr(0, end);
}

//  Lines of the program: nothing of them is taken but the names in them.
const std::unordered_set<std::string>& program_words(){
    static const std::unordered_set<std::string> words = {
        "ld", "ldh", "call", "jp", "jr", "ret", "reti", "push", "pop", "inc", "dec", "add", "adc", "sub", "sbc", "and", "or",
        "xor", "cp", "bit", "set", "res", "swap", "sla", "sra", "srl", "rl", "rr", "rlc", "rrc", "rla", "rra", "rlca", "rrca",
        "cpl", "daa", "scf", "ccf", "nop", "halt", "stop", "di", "ei", "rst", "ldi", "ldd",
        "lb", "ldpal", "dict", "dict2", "ld_hli_a_string", "farcall", "callfar", "farjp", "jpfar", "homecall", "homecall_sf",
        "homejp", "homejp_sf", "calladb_ModifyPikachuHappiness", "callabd_ModifyPikachuHappiness", "predef_id", "predef", "predef_jump",
        "tx_pre_id", "tx_pre", "tx_pre_jump", "hlcoord", "bccoord", "decoord", "coord", "hlbgcoord", "bcbgcoord", "debgcoord",
        "bgcoord", "hlowcoord", "bcowcoord", "deowcoord", "owcoord", "ldcoord_a", "lda_coord", "validate_coords",
        "vc_hook", "vc_patch", "vc_patch_end", "vc_hook_red", "vc_hook_blue", "vc_assert", "print_digit",
        "ldpikacry", "ldpikaemotion",
    };
    return words;
}
bool is_program(const std::string& word){
    if (program_words().count(word) != 0){
        return true;
    }
    for (const char* const part : {"CheckEvent", "SetEvent", "ResetEvent", "CheckAnd", "CheckBoth", "CheckEither", "EventFlag", "AdjustEvent"}){
        if (word.compare(0, std::string(part).size(), part) == 0){
            return true;
        }
    }
    return false;
}

}


std::vector<std::string> split_arguments(const std::string& text){
    std::vector<std::string> ret;
    std::string now;
    char quote = 0;
    int deep = 0;
    for (size_t c = 0; c < text.size(); c++){
        const char letter = text[c];
        if (quote != 0){
            now += letter;
            if (letter == '\\' && c + 1 < text.size()){
                now += text[++c];
            }else if (letter == quote){
                quote = 0;
            }
            continue;
        }
        if (letter == '"'){
            quote = letter;
        }else if (letter == '\''){
            const size_t end = text.find('\'', c + 1);
            if (end != std::string::npos && end - c <= 7){
                now += text.substr(c, end - c + 1);
                c = end;
                continue;
            }
        }else if (letter == '(' || letter == '['){
            deep++;
        }else if (letter == ')' || letter == ']'){
            deep--;
        }else if (letter == ',' && deep == 0){
            ret.push_back(trimmed(now));
            now.clear();
            continue;
        }
        now += letter;
    }
    if (!trimmed(now).empty() || !ret.empty()){
        ret.push_back(trimmed(now));
    }
    return ret;
}


//
//  Sums
//

class Reckoner{
public:
    Reckoner(const Source& source, const std::string& text) : m_source(source), m_text(text){}

    Source::Value all(){
        Source::Value ret = level(0);
        return ret;
    }

private:
    const Source& m_source;
    const std::string& m_text;
    size_t m_at = 0;

    void space(){
        while (m_at < m_text.size() && (m_text[m_at] == ' ' || m_text[m_at] == '\t')){
            m_at++;
        }
    }
    bool take(const char* sign){
        space();
        const std::string wanted = sign;
        if (m_text.compare(m_at, wanted.size(), wanted) == 0){
            m_at += wanted.size();
            return true;
        }
        return false;
    }
    static Source::Value of(long long number, bool known = true){
        Source::Value ret;
        ret.number = number;
        ret.known = known;
        return ret;
    }
    static Source::Value of(const std::string& text){
        Source::Value ret;
        ret.is_text = true;
        ret.text = text;
        return ret;
    }
    long long number_of(const Source::Value& value) const{
        if (!value.is_text){
            return value.number;
        }
        const std::vector<uint8_t> letters = m_source.letters(value.text);
        long long ret = 0;
        for (const uint8_t letter : letters){
            ret = ret * 256 + letter;
        }
        return ret;
    }

    //  From the weakest to the strongest.
    Source::Value level(int which){
        static const std::vector<std::vector<const char*>> LEVELS = {
            {"||"}, {"&&"}, {"===", "!==", "==", "!=", "<=", ">=", "<", ">"}, {"&", "^", "|"}, {"<<", ">>>", ">>"},
            {"++", "+", "-"}, {"*", "/", "%"},
        };
        if (which >= (int)LEVELS.size()){
            return single();
        }
        Source::Value left = level(which + 1);
        while (true){
            space();
            const char* found = nullptr;
            for (const char* const sign : LEVELS[(size_t)which]){
                const std::string wanted = sign;
                if (m_text.compare(m_at, wanted.size(), wanted) != 0){
                    continue;
                }
                const char next = m_at + wanted.size() < m_text.size() ? m_text[m_at + wanted.size()] : ' ';
                if ((wanted == "&" && next == '&') || (wanted == "|" && next == '|') || (wanted == "<" && next == '<') || (wanted == ">" && next == '>')){
                    continue;
                }
                found = sign;
                m_at += wanted.size();
                break;
            }
            if (found == nullptr){
                return left;
            }
            const Source::Value right = level(which + 1);
            const std::string sign = found;
            if (sign == "++"){
                left = of(left.text + right.text);
                continue;
            }
            if (sign == "==="){
                left = of(left.text == right.text ? 1 : 0);
                continue;
            }
            if (sign == "!=="){
                left = of(left.text != right.text ? 1 : 0);
                continue;
            }
            const bool known = left.known && right.known;
            const long long a = number_of(left);
            const long long b = number_of(right);
            long long ret = 0;
            if (sign == "||") ret = a != 0 || b != 0 ? 1 : 0;
            else if (sign == "&&") ret = a != 0 && b != 0 ? 1 : 0;
            else if (sign == "==") ret = a == b ? 1 : 0;
            else if (sign == "!=") ret = a != b ? 1 : 0;
            else if (sign == "<=") ret = a <= b ? 1 : 0;
            else if (sign == ">=") ret = a >= b ? 1 : 0;
            else if (sign == "<") ret = a < b ? 1 : 0;
            else if (sign == ">") ret = a > b ? 1 : 0;
            else if (sign == "&") ret = a & b;
            else if (sign == "^") ret = a ^ b;
            else if (sign == "|") ret = a | b;
            else if (sign == "<<") ret = (long long)((unsigned long long)a << (b & 63));
            else if (sign == ">>" || sign == ">>>") ret = a >> (b & 63);
            else if (sign == "+") ret = a + b;
            else if (sign == "-") ret = a - b;
            else if (sign == "*") ret = a * b;
            else if (sign == "/" || sign == "%"){
                if (b == 0){
                    ret = 0;
                }else{
                    //  (They round down.)
                    long long quotient = a / b;
                    if (a % b != 0 && (a < 0) != (b < 0)){
                        quotient--;
                    }
                    ret = sign == "/" ? quotient : a - quotient * b;
                }
            }
            left = of(ret, known);
        }
    }

    Source::Value single(){
        space();
        if (m_at >= m_text.size()){
            return of(0, false);
        }
        const char c = m_text[m_at];
        if (c == '('){
            m_at++;
            Source::Value ret = level(0);
            take(")");
            return ret;
        }
        if (c == '-' || c == '+' || c == '~' || c == '!'){
            m_at++;
            const Source::Value value = single();
            const long long number = number_of(value);
            return of(c == '-' ? -number : c == '~' ? ~number : c == '!' ? (number == 0 ? 1 : 0) : number, value.known);
        }
        if (c == '#' && m_at + 1 < m_text.size() && m_text[m_at + 1] != '"'){
            m_at++;
            const std::string name = word();
            const std::unordered_map<std::string, std::string>::const_iterator found = m_source.m_texts.find(name);
            return of(found == m_source.m_texts.end() ? std::string() : found->second);
        }
        if (c == '"' || c == '#'){
            m_at += c == '#' ? 2 : 1;
            std::string ret;
            while (m_at < m_text.size() && m_text[m_at] != '"'){
                if (m_text[m_at] == '\\' && m_at + 1 < m_text.size()){
                    m_at++;
                }
                ret += m_text[m_at++];
            }
            m_at++;
            return of(ret);
        }
        if (c == '\''){
            const size_t end = m_text.find('\'', m_at + 1);
            const std::string letter = m_text.substr(m_at + 1, end - m_at - 1);
            m_at = end + 1;
            return of(number_of(of(letter)));
        }
        if (c == '$'){
            m_at++;
            return of(digits(16));
        }
        if (c == '%'){
            m_at++;
            return of(digits(2));
        }
        if (c >= '0' && c <= '9'){
            if (c == '0' && m_at + 1 < m_text.size() && (m_text[m_at + 1] == 'x' || m_text[m_at + 1] == 'X')){
                m_at += 2;
                return of(digits(16));
            }
            return of(digits(10));
        }
        if (c == '@'){
            m_at++;
            return of(m_source.m_counter, m_source.m_counter >= 0);
        }
        if (!begins_name(c)){
            m_at = m_text.size();
            return of(0, false);
        }
        const std::string name = word();
        space();
        if (m_at < m_text.size() && m_text[m_at] == '('){
            return function(in_capitals(name));
        }
        return named(name);
    }
    long long digits(int base){
        long long ret = 0;
        for (; m_at < m_text.size(); m_at++){
            const char c = m_text[m_at];
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 99;
            if (c == '_'){
                continue;
            }
            if (digit >= base){
                break;
            }
            ret = ret * base + digit;
        }
        return ret;
    }
    std::string word(){
        const size_t from = m_at;
        while (m_at < m_text.size() && letter_of_name(m_text[m_at]) && m_text[m_at] != '@'){
            m_at++;
        }
        return m_text.substr(from, m_at - from);
    }
    const Label* label(const std::string& name) const{
        const std::string whole = name[0] == '.' ? m_source.m_scope + name : name;
        const std::unordered_map<std::string, Label>::const_iterator found = m_source.m_labels.find(whole);
        return found == m_source.m_labels.end() ? nullptr : &found->second;
    }
    Source::Value named(const std::string& name) const{
        const std::unordered_map<std::string, long long>::const_iterator number = m_source.m_numbers.find(name);
        if (number != m_source.m_numbers.end()){
            return of(number->second);
        }
        if (const Label* const place = label(name)){
            return of(place->address);
        }
        const std::unordered_map<std::string, std::string>::const_iterator text = m_source.m_texts.find(name);
        if (text != m_source.m_texts.end()){
            return m_source.reckon(text->second);
        }
        return of(0, false);
    }
    Source::Value function(const std::string& name){
        take("(");
        if (name == "BANK" || name == "DEF"){
            space();
            const size_t from = m_at;
            while (m_at < m_text.size() && m_text[m_at] != ')'){
                m_at++;
            }
            const std::string what = trimmed(m_text.substr(from, m_at - from));
            take(")");
            if (name == "DEF"){
                return of(m_source.m_numbers.count(what) != 0 || m_source.m_texts.count(what) != 0 ? 1 : 0);
            }
            const Label* const place = what.empty() || what[0] == '"' ? nullptr : label(what);
            return of(place == nullptr ? (what == "@" ? m_source.m_bank : 0) : place->bank, place != nullptr || what == "@");
        }
        std::vector<Source::Value> given;
        space();
        while (m_at < m_text.size() && m_text[m_at] != ')'){
            given.push_back(level(0));
            if (!take(",")){
                break;
            }
        }
        take(")");
        given.resize(std::max<size_t>(given.size(), 3));
        const Source::Value& first = given[0];
        if (name == "HIGH"){
            return of(number_of(first) >> 8 & 0xff, first.known);
        }
        if (name == "LOW"){
            return of(number_of(first) & 0xff, first.known);
        }
        if (name == "STRLEN" || name == "BYTELEN"){
            return of((long long)first.text.size());
        }
        if (name == "CHARLEN"){
            return of((long long)m_source.letters(first.text).size());
        }
        if (name == "STRFIND"){
            const size_t found = first.text.find(given[1].text);
            return of(found == std::string::npos ? -1 : (long long)found);
        }
        if (name == "STRCAT"){
            return of(given[0].text + given[1].text + given[2].text);
        }
        if (name == "STRUPR"){
            return of(in_capitals(first.text));
        }
        return of(0, false);
    }
};


Source::Value Source::reckon(const std::string& expression) const{
    return Reckoner(*this, expression).all();
}
long long Source::number(const std::string& expression) const{
    return reckon(expression).number;
}


//
//  Lines
//

std::vector<uint8_t> Source::letters(const std::string& text) const{
    std::vector<uint8_t> ret;
    for (size_t c = 0; c < text.size();){
        size_t length = std::min(m_longest_letter, text.size() - c);
        for (; length > 0; length--){
            const std::unordered_map<std::string, uint8_t>::const_iterator found = m_letters.find(text.substr(c, length));
            if (found != m_letters.end()){
                ret.push_back(found->second);
                break;
            }
        }
        if (length == 0){
            ret.push_back((uint8_t)text[c]);
            length = 1;
        }
        c += length;
    }
    //  "POKeMON" is written with the letter of its own.
    for (size_t c = 3; c < ret.size(); c++){
        if (ret[c] == 0xa4 && ret[c - 1] == 0x8a && ret[c - 2] == 0x8e && ret[c - 3] == 0x8f){
            ret[c] = 0xba;
        }
    }
    return ret;
}

std::string Source::with_arguments(const std::string& line, const Call& call) const{
    if (line.find('\\') == std::string::npos){
        return line;
    }
    std::string ret;
    for (size_t c = 0; c < line.size(); c++){
        if (line[c] != '\\' || c + 1 >= line.size()){
            ret += line[c];
            continue;
        }
        const char next = line[c + 1];
        if (next >= '1' && next <= '9'){
            const size_t which = call.shift + (size_t)(next - '1');
            ret += which < call.words.size() ? call.words[which] : std::string();
            c++;
        }else if (next == '#'){
            for (size_t word = call.shift; word < call.words.size(); word++){
                ret += (word > call.shift ? ", " : "") + call.words[word];
            }
            c++;
        }else if (next == '@'){
            ret += "_u" + std::to_string(call.number);
            c++;
        }else{
            ret += line[c];
        }
    }
    return ret;
}
//  What stands between { and }.
std::string Source::opened(const std::string& line) const{
    if (line.find('{') == std::string::npos){
        return line;
    }
    std::string ret;
    for (size_t c = 0; c < line.size(); c++){
        if (line[c] != '{'){
            ret += line[c];
            continue;
        }
        size_t end = c + 1;
        for (int deep = 1; end < line.size(); end++){
            deep += line[end] == '{' ? 1 : line[end] == '}' ? -1 : 0;
            if (deep == 0){
                break;
            }
        }
        std::string name = opened(line.substr(c + 1, end - c - 1));
        const size_t colon = name.find(':');
        if (colon != std::string::npos){
            name = name.substr(colon + 1);
        }
        name = trimmed(name);
        const std::unordered_map<std::string, std::string>::const_iterator text = m_texts.find(name);
        if (text != m_texts.end()){
            ret += opened(text->second);
        }else{
            ret += std::to_string(number(name));
        }
        c = end;
    }
    return ret;
}
//  Names that stand for a piece of text (EQUS).
std::string Source::with_names(const std::string& line) const{
    std::string ret;
    char quote = 0;
    for (size_t c = 0; c < line.size();){
        const char letter = line[c];
        if (quote != 0){
            ret += letter;
            if (letter == '\\' && c + 1 < line.size()){
                ret += line[++c];
            }else if (letter == quote){
                quote = 0;
            }
            c++;
            continue;
        }
        if (letter == '"'){
            quote = letter;
        }
        if (letter == '#' || letter == '$' || letter == '%' || (letter >= '0' && letter <= '9')){
            ret += letter;
            for (c++; c < line.size() && letter_of_name(line[c]); c++){
                ret += line[c];
            }
            continue;
        }
        if (!begins_name(letter)){
            ret += letter;
            c++;
            continue;
        }
        size_t end = c;
        while (end < line.size() && letter_of_name(line[end])){
            end++;
        }
        const std::string name = line.substr(c, end - c);
        const std::unordered_map<std::string, std::string>::const_iterator text = m_texts.find(name);
        ret += text == m_texts.end() ? name : with_names(text->second);
        c = end;
    }
    return ret;
}

void Source::put(int byte){
    if (m_counter < 0){
        return;
    }
    const size_t place = (size_t)m_bank * 0x4000 + (size_t)(m_counter & 0x3fff);
    if (place < m_image.size() && m_counter < 0x8000){
        m_image[place] = (uint8_t)byte;
    }
    m_counter++;
}
void Source::data(const std::string& arguments, int bytes){
    for (const std::string& one : split_arguments(arguments)){
        const Value value = reckon(one);
        if (value.is_text){
            for (const uint8_t letter : letters(value.text)){
                put(letter);
            }
            continue;
        }
        if (!value.known && m_counter >= 0){
            m_patches.push_back(Patch{(size_t)m_bank * 0x4000 + (size_t)(m_counter & 0x3fff), bytes, one, m_scope, m_counter});
        }
        put((int)(value.number & 0xff));
        if (bytes == 2){
            put((int)(value.number >> 8 & 0xff));
        }
    }
}

void Source::set_label(const std::string& name){
    std::string whole = name;
    if (name[0] == '.'){
        whole = m_scope + name;
    }else if (name.find('.') == std::string::npos){
        m_scope = name;
    }
    m_last = whole;
    const std::unordered_map<std::string, Label>::const_iterator found = m_labels.find(whole);
    if (found == m_labels.end()){
        //  (One that a macro makes for itself.)
        if (m_counter >= 0){
            m_labels[whole] = Label{m_bank, m_counter};
        }
        return;
    }
    if (found->second.address < 0x8000){
        m_bank = found->second.bank;
        m_counter = found->second.address;
    }else{
        m_counter = -1;
    }
}

void Source::one_line(const std::string& given, Call* call){
    std::string line = trimmed(given);
    if (line.empty()){
        return;
    }
    std::string rest;

    //  A label, and maybe something after it.
    {
        size_t end = 0;
        while (end < line.size() && letter_of_name(line[end])){
            end++;
        }
        if (line[0] == '{'){
            line = opened(line);
            end = line.find(':');
            end = end == std::string::npos ? 0 : end;
        }
        if (end > 0 && begins_name(line[0])){
            const bool colon = end < line.size() && line[end] == ':';
            const bool local = line[0] == '.' && (end == line.size() || line[end] == ' ' || line[end] == '\t');
            if (colon || local){
                set_label(line.substr(0, end));
                while (end < line.size() && line[end] == ':'){
                    end++;
                }
                line = trimmed(line.substr(end));
                if (line.empty()){
                    return;
                }
            }
        }
    }

    std::string word = first_word(line, rest);
    if (is_program(word)){
        m_counter = -1;
        //  "ld hl, .Text": the name.
        size_t from = rest.rfind(',');
        from = from == std::string::npos ? 0 : from + 1;
        const std::string name = trimmed(rest.substr(from));
        if (!name.empty() && begins_name(name[0]) && name.size() > 3 && !m_last.empty()){
            const std::string whole = name[0] == '.' ? m_scope + name : name;
            if (m_labels.count(whole) != 0){
                m_after[m_last].push_back(whole);
            }
        }
        return;
    }

    const std::string large = in_capitals(word);
    if (large == "DEF" || large == "REDEF"){
        rest = opened(rest);
        std::string value;
        size_t end = 0;
        while (end < rest.size() && letter_of_name(rest[end])){
            end++;
        }
        const std::string name = rest.substr(0, end);
        value = trimmed(rest.substr(end));
        std::string right;
        std::string sign = first_word(value, right);
        const std::string kind = in_capitals(sign);
        if (kind == "EQUS"){
            m_texts[name] = reckon(with_names(right)).text;
            m_numbers.erase(name);
            return;
        }
        if (kind == "RB" || kind == "RW" || kind == "RL"){
            m_numbers[name] = m_rs;
            m_rs += (right.empty() ? 1 : number(with_names(right))) * (kind == "RB" ? 1 : kind == "RW" ? 2 : 4);
            return;
        }
        if (kind != "EQU"){
            //  =, +=, |= and so on
            size_t equals = value.find('=');
            sign = value.substr(0, equals);
            right = equals == std::string::npos ? "0" : trimmed(value.substr(equals + 1));
        }else{
            sign.clear();
        }
        const std::unordered_map<std::string, long long>::iterator before = m_numbers.find(name);
        const long long old = before == m_numbers.end() ? 0 : before->second;
        const Value now = reckon(with_names(right));
        long long result = now.number;
        if (now.is_text){
            result = 0;
            for (const uint8_t letter : letters(now.text)){
                result = result * 256 + letter;
            }
        }
        if (sign == "+") result = old + result;
        else if (sign == "-") result = old - result;
        else if (sign == "*") result = old * result;
        else if (sign == "|") result = old | result;
        else if (sign == "&") result = old & result;
        else if (sign == "/") result = result == 0 ? 0 : old / result;
        else if (sign == "<<") result = old << result;
        else if (sign == ">>") result = old >> result;
        m_numbers[name] = result;
        m_texts.erase(name);
        return;
    }
    if (large == "PURGE"){
        for (const std::string& name : split_arguments(opened(rest))){
            m_texts.erase(name);
            m_numbers.erase(name);
        }
        return;
    }
    if (large == "SHIFT"){
        if (call != nullptr){
            call->shift += rest.empty() ? 1u : (size_t)number(with_names(opened(rest)));
            m_numbers["_NARG"] = (long long)call->words.size() - (long long)call->shift;
        }
        return;
    }
    if (large == "INCLUDE"){
        include(reckon(rest).text);
        return;
    }
    if (large == "INCBIN"){
        const std::vector<std::string> parts = split_arguments(rest);
        std::ifstream file(std::filesystem::path(m_folder) / reckon(parts[0]).text, std::ios::binary);
        if (!file){
            //  (A picture, made by a tool.) With its length what comes after it
            //  still has its place.
            if (parts.size() < 3){
                m_counter = -1;
                return;
            }
            for (long long c = number(parts[2]); c > 0; c--){
                put(0);
            }
            return;
        }
        const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        const size_t from = parts.size() > 1 ? (size_t)number(parts[1]) : 0;
        const size_t length = parts.size() > 2 ? (size_t)number(parts[2]) : bytes.size();
        for (size_t c = from; c < bytes.size() && c < from + length; c++){
            put((uint8_t)bytes[c]);
        }
        return;
    }
    if (large == "CHARMAP"){
        const std::vector<std::string> parts = split_arguments(rest);
        const std::string letter = reckon(parts[0]).text;
        m_letters[letter] = (uint8_t)number(parts[1]);
        m_longest_letter = std::max(m_longest_letter, letter.size());
        return;
    }
    if (large == "RSRESET"){
        m_rs = 0;
        return;
    }
    if (large == "RSSET"){
        m_rs = number(with_names(opened(rest)));
        return;
    }
    if (large == "SECTION" || large == "UNION" || large == "NEXTU" || large == "ENDU" || large == "LOAD" || large == "ENDL"){
        m_counter = -1;
        return;
    }
    if (
        large == "ASSERT" || large == "EXPORT" || large == "FAIL" || large == "WARN" || large == "PRINTLN" || large == "OPT" ||
        large == "PUSHS" || large == "POPS" || large == "PUSHC" || large == "POPC" || large == "STATIC_ASSERT" ||
        word == "_redef_current_label" || word == "assert_table_length" || word == "assert_max_table_length" || word == "assert_list_length" ||
        word == "end_grass_wildmons" || word == "end_water_wildmons"
    ){
        return;
    }

    if (large == "DB" || large == "DW" || large == "DS" || large == "DL"){
        if (m_counter < 0){
            return;
        }
        rest = with_names(opened(rest));
        if (large == "DS"){
            const std::vector<std::string> parts = split_arguments(rest);
            const long long count = parts.empty() ? 0 : number(parts[0]);
            const Value fill = parts.size() > 1 ? reckon(parts[1]) : Value();
            const int byte = fill.is_text ? letters(fill.text).at(0) : (int)fill.number;
            for (long long c = 0; c < count; c++){
                put(byte);
            }
            return;
        }
        data(rest, large == "DB" ? 1 : 2);
        return;
    }

    std::unordered_map<std::string, Macro>::const_iterator macro = m_macros.find(word);
    if (macro == m_macros.end()){
        const std::string expanded = with_names(opened(line));
        if (expanded != line && m_depth < 60){
            m_depth++;
            one_line(expanded, call);
            m_depth--;
            return;
        }
        m_counter = -1;
        return;
    }
    if (m_depth > 60){
        return;
    }
    Call next;
    next.words = split_arguments(opened(rest));
    next.number = ++m_calls;
    const std::vector<std::string> lines = macro->second.lines;
    const long long arguments = m_numbers.count("_NARG") != 0 ? m_numbers["_NARG"] : 0;
    m_numbers["_NARG"] = (long long)next.words.size();
    m_depth++;
    run(lines, &next);
    m_depth--;
    m_numbers["_NARG"] = arguments;
}

void Source::run(const std::vector<std::string>& lines, Call* call){
    const auto word_of = [&](size_t which, std::string& rest){
        std::string line = trimmed(lines[which]);
        std::string word = in_capitals(first_word(line, rest));
        if (word == "MACRO?"){
            word = "MACRO";
        }
        return word;
    };
    const auto condition = [&](std::string text){
        if (call != nullptr){
            text = with_arguments(text, *call);
        }
        return number(with_names(opened(text))) != 0;
    };
    //  The end of what begins at a line, or its next part.
    const auto skip = [&](size_t from, bool to_part){
        int deep = 0;
        std::string rest;
        for (size_t c = from; c < lines.size(); c++){
            const std::string word = word_of(c, rest);
            if (word == "IF"){
                deep++;
            }else if (word == "ENDC"){
                if (deep == 0){
                    return c;
                }
                deep--;
            }else if (to_part && deep == 0 && (word == "ELIF" || word == "ELSE")){
                return c;
            }
        }
        return lines.size();
    };

    for (size_t c = 0; c < lines.size(); c++){
        std::string rest;
        const std::string word = word_of(c, rest);
        if (word == "IF"){
            bool taken = condition(rest);
            while (!taken){
                c = skip(c + 1, true);
                if (c >= lines.size()){
                    return;
                }
                const std::string part = word_of(c, rest);
                taken = part == "ENDC" || part == "ELSE" || condition(rest);
            }
            continue;
        }
        if (word == "ELIF" || word == "ELSE"){
            c = skip(c + 1, false);
            continue;
        }
        if (word == "ENDC"){
            continue;
        }
        if (word == "MACRO"){
            Macro macro;
            const std::string name = split_arguments(rest)[0];
            std::string unused;
            for (c++; c < lines.size() && word_of(c, unused) != "ENDM"; c++){
                macro.lines.push_back(lines[c]);
            }
            m_macros[name] = std::move(macro);
            continue;
        }
        if (word == "REPT" || word == "FOR"){
            std::vector<std::string> body;
            int deep = 0;
            const size_t from = c;
            std::string unused;
            for (c++; c < lines.size(); c++){
                const std::string inner = word_of(c, unused);
                deep += inner == "REPT" || inner == "FOR" ? 1 : 0;
                if (inner == "ENDR"){
                    if (deep == 0){
                        break;
                    }
                    deep--;
                }
                body.push_back(lines[c]);
            }
            word_of(from, rest);
            if (call != nullptr){
                rest = with_arguments(rest, *call);
            }
            rest = opened(rest);
            if (word == "REPT"){
                const long long count = number(with_names(rest));
                for (long long n = 0; n < count; n++){
                    run(body, call);
                }
                continue;
            }
            const std::vector<std::string> parts = split_arguments(rest);
            const long long first = parts.size() > 2 ? number(with_names(parts[1])) : 0;
            const long long last = number(with_names(parts[parts.size() > 2 ? 2 : 1]));
            const long long step = parts.size() > 3 ? number(with_names(parts[3])) : 1;
            for (long long n = first; step > 0 ? n < last : n > last; n += step){
                m_numbers[parts[0]] = n;
                run(body, call);
            }
            m_numbers[parts[0]] = last;
            continue;
        }
        one_line(call != nullptr ? with_arguments(lines[c], *call) : lines[c], call);
    }
}

void Source::include(const std::string& name){
    std::ifstream file(std::filesystem::path(m_folder) / name, std::ios::binary);
    if (!file){
        throw std::runtime_error("There is no " + name + " in " + m_folder + ".");
    }
    std::vector<std::string> lines;
    std::string line;
    std::string whole;
    while (std::getline(file, line)){
        line = without_remark(line);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')){
            line.pop_back();
        }
        if (!line.empty() && line.back() == '\\'){
            line.pop_back();
            whole += line;
            continue;
        }
        whole += line;
        lines.push_back(whole);
        whole.clear();
    }
    run(lines, nullptr);
}
void Source::include_folder(const std::string& folder){
    std::vector<std::string> names;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(std::filesystem::path(m_folder) / folder)){
        if (entry.path().extension() == ".asm"){
            names.push_back(folder + "/" + entry.path().filename().string());
        }
    }
    std::sort(names.begin(), names.end());
    for (const std::string& name : names){
        m_counter = -1;
        include(name);
    }
}

void Source::read_symbols(const std::string& name){
    std::ifstream file(std::filesystem::path(m_folder) / name);
    if (!file){
        throw std::runtime_error("There is no " + name + " in " + m_folder + ".");
    }
    std::string line;
    while (std::getline(file, line)){
        //  "01:4b2c Name"
        if (line.size() < 9 || line[0] == ';' || line[2] != ':'){
            continue;
        }
        Label label;
        label.bank = std::stoi(line.substr(0, 2), nullptr, 16);
        label.address = std::stoi(line.substr(3, 4), nullptr, 16);
        const std::string symbol = trimmed(line.substr(8));
        m_labels[symbol] = label;
        m_names.emplace((uint32_t)label.bank * 0x10000 + (uint32_t)label.address, symbol);
    }
}

Source::Source(const std::string& folder, const std::string& edition)
    : m_folder(folder)
    , m_yellow(edition == "Yellow")
    , m_image(0x40 * 0x4000, 0)
{
    if (edition != "Red" && edition != "Blue" && edition != "Yellow"){
        throw std::runtime_error("There is no edition \"" + edition + "\" of these games.");
    }
    read_symbols(m_yellow ? "pokeyellow.sym" : edition == "Red" ? "pokered.sym" : "pokeblue.sym");
    m_numbers[m_yellow ? "_YELLOW" : edition == "Red" ? "_RED" : "_BLUE"] = 1;
    m_texts["__SCOPE__"] = "";

    include("includes.asm");
    for (const char* const name : {
        "data/maps/map_header_pointers.asm", "data/maps/map_header_banks.asm", "data/maps/toggleable_objects.asm",
        "data/maps/special_warps.asm", "data/maps/force_bike_surf.asm", "data/maps/dungeon_maps.asm", "data/maps/names.asm",
        "data/maps/town_map_entries.asm", "data/maps/town_map_order.asm",
        "gfx/tilesets.asm", "data/events/hidden_item_coords.asm", "data/events/hidden_coins.asm",
        "data/events/card_key_coords.asm", "data/events/card_key_maps.asm", "data/events/guard_drink_items.asm",
        "data/pokemon/base_stats.asm", "data/pokemon/evos_moves.asm", "data/pokemon/names.asm", "data/pokemon/dex_order.asm",
        "data/growth_rates.asm", "data/pokemon/mew.asm", "data/maps/rest_house_maps.asm", "data/maps/badge_maps.asm", "maps.asm", "text.asm",
        //  (These for the lists in them.)
        "engine/items/item_effects.asm", "engine/overworld/field_move_messages.asm",
        "engine/events/pikachu_happiness.asm", "home/overworld_text.asm",
    }){
        if (std::filesystem::exists(std::filesystem::path(folder) / name)){
            m_counter = -1;
            include(name);
        }
    }
    for (const char* const name : {"data/tilesets", "data/items", "data/moves", "data/trainers", "data/types", "data/wild", "data/battle", "data/player", "data/text"}){
        include_folder(name);
    }
    //  Engine files that have only a table in them.
    m_counter = -1;
    include("data/events/hidden_events.asm");

    //  What was not known yet when it was written down.
    for (const Patch& patch : m_patches){
        m_scope = patch.scope;
        m_counter = (int)patch.pc;
        const Value value = reckon(with_names(patch.expression));
        m_image[patch.place] = (uint8_t)(value.number & 0xff);
        if (patch.bytes == 2){
            m_image[patch.place + 1] = (uint8_t)(value.number >> 8 & 0xff);
        }
    }
    m_counter = -1;
}


Label Source::label(const std::string& name) const{
    const std::unordered_map<std::string, Label>::const_iterator found = m_labels.find(name);
    if (found == m_labels.end()){
        throw std::runtime_error("The checkout has no label " + name + ".");
    }
    return found->second;
}
int Source::find_constant(const std::string& name) const{
    const std::unordered_map<std::string, long long>::const_iterator found = m_numbers.find(name);
    return found == m_numbers.end() ? -1 : (int)found->second;
}
int Source::constant(const std::string& name) const{
    const std::unordered_map<std::string, long long>::const_iterator found = m_numbers.find(name);
    if (found == m_numbers.end()){
        throw std::runtime_error("The checkout has no constant " + name + ".");
    }
    return (int)found->second;
}
const std::string& Source::name_at(int bank, int address) const{
    static const std::string none;
    const std::unordered_map<uint32_t, std::string>::const_iterator found = m_names.find((uint32_t)bank * 0x10000 + (uint32_t)address);
    return found == m_names.end() ? none : found->second;
}
const std::vector<std::string>& Source::names_after(const std::string& name) const{
    const std::unordered_map<std::string, std::vector<std::string>>::const_iterator found = m_after.find(name);
    return found == m_after.end() ? m_nothing : found->second;
}
std::string Source::constant_name(const std::string& prefix, int value) const{
    std::string ret;
    for (const std::pair<const std::string, long long>& one : m_numbers){
        if (one.second == value && one.first.compare(0, prefix.size(), prefix) == 0 && (ret.empty() || one.first < ret)){
            ret = one.first;
        }
    }
    return ret;
}


}
}
