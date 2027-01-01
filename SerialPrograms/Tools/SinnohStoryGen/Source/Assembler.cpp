/*  Sinnoh Story Generator: a small assembler for Platinum's scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Assembler.h"
#include "Decomp.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace PokemonAutomation{
namespace SinnohStoryGen{


static bool is_name_char(char ch){
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_' || ch == '.' || ch == '$';
}
static std::string trimmed(const std::string& text){
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos){
        return "";
    }
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

//  The assembler and the lists have comments of their own, at the end of a line.
static std::string clean_line(const std::string& line){
    const std::string ret = trimmed(line);
    return trimmed(ret.substr(0, std::min(ret.find(" #"), ret.find('@'))));
}

std::string without_comments(const std::string& text){
    std::string ret;
    ret.reserve(text.size());
    for (size_t i = 0; i < text.size(); i++){
        if (text[i] == '"'){
            size_t end = i + 1;
            while (end < text.size() && text[end] != '"' && text[end] != '\n'){
                end += text[end] == '\\' ? size_t{2} : size_t{1};
            }
            ret += text.substr(i, end - i + 1);
            i = end;
            continue;
        }
        if (text.compare(i, 2, "//") == 0){
            size_t end = text.find('\n', i);
            if (end == std::string::npos){
                break;
            }
            i = end - 1;
            continue;
        }
        if (text.compare(i, 2, "/*") == 0){
            size_t end = text.find("*/", i + 2);
            if (end == std::string::npos){
                break;
            }
            for (size_t c = i; c < end; c++){
                if (text[c] == '\n'){
                    ret += '\n';
                }
            }
            ret += ' ';
            i = end + 1;
            continue;
        }
        ret += text[i];
    }
    return ret;
}


//  A parser for expressions, from the weakest operator to the strongest.
class Expression{
public:
    Expression(const std::string& text, const NameFinder& names)
        : m_text(text)
        , m_names(names)
    {}

    int64_t run(){
        int64_t ret = binary(0);
        space();
        if (m_at != m_text.size()){
            fail();
        }
        return ret;
    }

private:
    struct Operator{
        const char* text;
        int level;
    };

    [[noreturn]] void fail() const{
        throw DecompError("cannot work out \"" + m_text + "\"");
    }
    void space(){
        while (m_at < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_at])) != 0){
            m_at++;
        }
    }

    const Operator* next_operator(){
        //  The longer ones first.
        static const Operator OPERATORS[] = {
            {"||", 1}, {"&&", 2}, {"==", 6}, {"!=", 6}, {"<<", 8}, {">>", 8}, {"<=", 7}, {">=", 7},
            {"|", 3}, {"^", 4}, {"&", 5}, {"<", 7}, {">", 7}, {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10}, {"%", 10},
        };
        space();
        for (const Operator& item : OPERATORS){
            const std::string text = item.text;
            if (m_text.compare(m_at, text.size(), text) == 0){
                return &item;
            }
        }
        return nullptr;
    }

    int64_t binary(int level){
        int64_t left = unary();
        while (true){
            const Operator* found = next_operator();
            if (found == nullptr || found->level <= level){
                return left;
            }
            const std::string text = found->text;
            m_at += text.size();
            int64_t right = binary(found->level);
            if (text == "||"){
                left = left != 0 || right != 0 ? 1 : 0;
            }else if (text == "&&"){
                left = left != 0 && right != 0 ? 1 : 0;
            }else if (text == "=="){
                left = left == right ? 1 : 0;
            }else if (text == "!="){
                left = left != right ? 1 : 0;
            }else if (text == "<<"){
                left = left * (int64_t(1) << (right & 63));
            }else if (text == ">>"){
                left = left >> (right & 63);
            }else if (text == "<="){
                left = left <= right ? 1 : 0;
            }else if (text == ">="){
                left = left >= right ? 1 : 0;
            }else if (text == "|"){
                left = left | right;
            }else if (text == "^"){
                left = left ^ right;
            }else if (text == "&"){
                left = left & right;
            }else if (text == "<"){
                left = left < right ? 1 : 0;
            }else if (text == ">"){
                left = left > right ? 1 : 0;
            }else if (text == "+"){
                left += right;
            }else if (text == "-"){
                left -= right;
            }else if (text == "*"){
                left *= right;
            }else if (right == 0){
                fail();
            }else if (text == "/"){
                left /= right;
            }else{
                left %= right;
            }
        }
    }

    int64_t unary(){
        space();
        if (m_at >= m_text.size()){
            fail();
        }
        const char ch = m_text[m_at];
        if (ch == '-' || ch == '+' || ch == '~' || ch == '!'){
            m_at++;
            int64_t value = unary();
            return ch == '-' ? -value : ch == '~' ? ~value : ch == '!' ? (value == 0 ? 1 : 0) : value;
        }
        if (ch == '('){
            m_at++;
            int64_t value = binary(0);
            space();
            if (m_at >= m_text.size() || m_text[m_at] != ')'){
                fail();
            }
            m_at++;
            return value;
        }
        size_t end = m_at;
        while (end < m_text.size() && is_name_char(m_text[end])){
            end++;
        }
        const std::string word = m_text.substr(m_at, end - m_at);
        if (word.empty()){
            fail();
        }
        m_at = end;
        if (std::isdigit(static_cast<unsigned char>(word[0])) != 0){
            size_t digits = word.find_last_not_of("uUlL");
            char* stop = nullptr;
            const std::string number = word.substr(0, digits + 1);
            const int64_t value = std::strtoll(number.c_str(), &stop, 0);
            if (*stop != '\0'){
                fail();
            }
            return value;
        }
        if (word == "RGB"){
            //  The one macro with arguments that the constants use: 5 bits each.
            space();
            int64_t color = 0;
            for (int i = 0; i < 3; i++){
                if (m_at >= m_text.size() || m_text[m_at] != (i == 0 ? '(' : ',')){
                    fail();
                }
                m_at++;
                color |= (binary(0) & 31) << (i * 5);
                space();
            }
            if (m_at >= m_text.size() || m_text[m_at] != ')'){
                fail();
            }
            m_at++;
            return color;
        }
        int64_t value;
        if (!m_names.find(word, value)){
            throw DecompError("no value for " + word + " in \"" + m_text + "\"");
        }
        return value;
    }

private:
    const std::string& m_text;
    const NameFinder& m_names;
    size_t m_at = 0;
};

int64_t evaluate(const std::string& text, const NameFinder& names){
    return Expression(text, names).run();
}


namespace{
class ConstantFinder : public NameFinder{
public:
    explicit ConstantFinder(const Constants& constants) : m_constants(constants) {}
    bool find(const std::string& name, int64_t& value) const override{ return m_constants.get(name, value); }
private:
    const Constants& m_constants;
};
}

void Constants::set(const std::string& name, int64_t value){
    m_numbers[name] = value;
    m_expressions.erase(name);
}
void Constants::set_expression(const std::string& name, const std::string& text){
    m_expressions[name] = text;
    m_numbers.erase(name);
}
bool Constants::has(const std::string& name) const{
    return m_numbers.count(name) != 0 || m_expressions.count(name) != 0;
}
bool Constants::get(const std::string& name, int64_t& value) const{
    auto number = m_numbers.find(name);
    if (number != m_numbers.end()){
        value = number->second;
        return true;
    }
    auto expression = m_expressions.find(name);
    if (expression == m_expressions.end()){
        return false;
    }
    if (!m_busy.insert(name).second){
        throw DecompError(name + " is made of itself");
    }
    try{
        value = evaluate(expression->second, ConstantFinder(*this));
    }catch (...){
        m_busy.erase(name);
        throw;
    }
    m_busy.erase(name);
    m_numbers[name] = value;
    return true;
}
int64_t Constants::at(const std::string& name) const{
    int64_t ret;
    if (!get(name, ret)){
        throw DecompError("no value for " + name);
    }
    return ret;
}

void Constants::read_header(const std::string& text){
    std::string clean = without_comments(text);
    //  Lines that go on.
    for (size_t at = 0; (at = clean.find("\\\n", at)) != std::string::npos;){
        clean.replace(at, 2, " ");
    }
    std::string rest;
    std::istringstream stream(clean);
    std::string line;
    while (std::getline(stream, line)){
        const std::string part = trimmed(line);
        if (part.empty() || part[0] != '#'){
            rest += line + "\n";
            continue;
        }
        std::istringstream words(part);
        std::string word, name;
        words >> word >> name;
        if (word != "#define" || name.empty() || name.find('(') != std::string::npos){
            continue;
        }
        std::string value;
        std::getline(words, value);
        value = trimmed(value);
        if (!value.empty()){
            set_expression(name, value);
        }
    }
    size_t at = 0;
    while ((at = rest.find("enum", at)) != std::string::npos){
        size_t open = rest.find_first_of("{;(", at);
        at += 4;
        if (open == std::string::npos || rest[open] != '{'){
            continue;
        }
        size_t close = rest.find('}', open);
        if (close == std::string::npos){
            break;
        }
        std::string before;
        std::istringstream items(rest.substr(open + 1, close - open - 1));
        std::string item;
        while (std::getline(items, item, ',')){
            item = trimmed(item);
            if (item.empty()){
                continue;
            }
            size_t equals = item.find('=');
            const std::string name = trimmed(item.substr(0, equals));
            if (equals != std::string::npos){
                set_expression(name, trimmed(item.substr(equals + 1)));
            }else if (before.empty()){
                set(name, 0);
            }else{
                set_expression(name, before + "+1");
            }
            before = name;
        }
        at = close;
    }
}

void Constants::read_list(const std::string& text, bool bits){
    int64_t next = bits ? 1 : 0;
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)){
        line = clean_line(line);
        if (line.empty()){
            continue;
        }
        size_t equals = line.find('=');
        const std::string name = trimmed(line.substr(0, equals));
        if (equals != std::string::npos){
            next = evaluate(trimmed(line.substr(equals + 1)), ConstantFinder(*this));
        }
        set(name, next);
        next = bits ? next * 2 : next + 1;
    }
}


//  Without spaces that do not part two words, as the GNU assembler does it.
static std::string squeezed(const std::string& text){
    std::string ret;
    for (size_t i = 0; i < text.size(); i++){
        if (text[i] != ' ' && text[i] != '\t'){
            ret += text[i];
            continue;
        }
        size_t next = text.find_first_not_of(" \t", i);
        if (next == std::string::npos){
            break;
        }
        auto word = [](char ch){ return is_name_char(ch) || ch == '\\'; };
        if (!ret.empty() && word(ret.back()) && (word(text[next]) || text[next] == '"')){
            ret += ' ';
        }
        i = next - 1;
    }
    return ret;
}

//  Macro arguments: parted by commas or by spaces.
static std::vector<std::string> split_arguments(const std::string& text){
    std::vector<std::string> ret;
    const std::string clean = squeezed(text);
    if (clean.empty()){
        return ret;
    }
    std::string part;
    int depth = 0;
    bool quoted = false;
    for (char ch : clean){
        if (ch == '"'){
            quoted = !quoted;
        }else if (ch == '('){
            depth++;
        }else if (ch == ')'){
            depth--;
        }
        if (!quoted && depth == 0 && (ch == ',' || ch == ' ')){
            ret.emplace_back(part);
            part.clear();
        }else{
            part += ch;
        }
    }
    ret.emplace_back(part);
    return ret;
}

static void split_word(const std::string& line, std::string& word, std::string& rest){
    size_t end = 0;
    while (end < line.size() && is_name_char(line[end])){
        end++;
    }
    word = line.substr(0, end);
    rest = trimmed(line.substr(end));
}


void Assembler::read_macros(const std::string& text, const std::string& name){
    std::istringstream stream(without_comments(text));
    std::string line;
    std::string macro;
    while (std::getline(stream, line)){
        line = clean_line(line);
        if (line.empty() || line[0] == '#'){
            continue;
        }
        std::string word, rest;
        split_word(line, word, rest);
        if (!macro.empty()){
            if (word == ".endm"){
                macro.clear();
            }else{
                m_macros[macro].lines.emplace_back(line);
            }
            continue;
        }
        if (word == ".macro"){
            std::string parameters;
            split_word(rest, macro, parameters);
            Macro& add = m_macros[macro];
            add = Macro();
            for (const std::string& item : split_arguments(parameters)){
                size_t equals = item.find('=');
                Macro::Parameter parameter;
                parameter.name = item.substr(0, equals);
                if (parameter.name.find(':') != std::string::npos){
                    throw DecompError(name + ": a macro parameter of another kind: " + line);
                }
                if (equals != std::string::npos){
                    parameter.fallback = item.substr(equals + 1);
                }
                add.parameters.emplace_back(std::move(parameter));
            }
        }else if (word == ".set"){
            std::vector<std::string> args = split_arguments(rest);
            if (args.size() != 2){
                throw DecompError(name + ": " + line);
            }
            m_sets.emplace_back(args[0], args[1]);
        }else if (word == ".text" || word == ".globl" || line == "_start:"){
            continue;
        }else{
            throw DecompError(name + ": not known outside a macro: " + line);
        }
    }
}


struct Assembler::Run : NameFinder{
    const Assembler& assembler;
    const std::string& name;
    const std::vector<const Constants*>& constants;
    Constants defines;
    std::map<std::string, int64_t> variables;
    Result result;
    size_t dot = 0;
    int depth = 0;

    //  Numbers that are worked out at the end, when all labels are known.
    struct Later{
        size_t at;
        size_t bytes;
        size_t dot;
        std::string text;
        std::string line;
    };
    std::vector<Later> later;

    //  .if within .if: 0 = this part counts, 1 = not yet, 2 = done or not at all.
    std::vector<int> conditions;

    Run(const Assembler& a, const std::string& n, const std::vector<const Constants*>& c)
        : assembler(a), name(n), constants(c)
    {}

    bool find(const std::string& word, int64_t& value) const override{
        if (word == "."){
            value = static_cast<int64_t>(dot);
            return true;
        }
        auto variable = variables.find(word);
        if (variable != variables.end()){
            value = variable->second;
            return true;
        }
        if (find_define(word, value)){
            return true;
        }
        //  Before the constants: a common script is a place in its own file, and
        //  a number everywhere else.
        auto label = result.labels.find(word);
        if (label != result.labels.end()){
            value = static_cast<int64_t>(label->second);
            return true;
        }
        for (const Constants* item : constants){
            if (item->get(word, value)){
                return true;
            }
        }
        return false;
    }
    //  A #define of the file itself, which may name the constants of others.
    bool find_define(const std::string& word, int64_t& value) const{
        auto define = texts.find(word);
        if (define == texts.end()){
            return false;
        }
        value = evaluate(define->second, *this);
        return true;
    }
    std::map<std::string, std::string> texts;

    [[noreturn]] void fail(const std::string& line, const std::string& why) const{
        throw DecompError(name + ": " + why + ": " + line);
    }

    bool counts() const{
        for (int state : conditions){
            if (state != 0){
                return false;
            }
        }
        return true;
    }

    void put(size_t bytes, const std::string& text, const std::string& line){
        Later add;
        add.at = result.data.size();
        add.bytes = bytes;
        add.dot = result.data.size();
        add.text = text;
        add.line = line;
        later.emplace_back(std::move(add));
        result.data.append(bytes, '\0');
    }

    void finish(){
        for (const Later& item : later){
            dot = item.dot;
            int64_t value;
            try{
                value = evaluate(item.text, *this);
            }catch (const DecompError& e){
                fail(item.line, e.what());
            }
            const int64_t limit = int64_t(1) << (item.bytes * 8);
            if (value >= limit || value < -limit / 2){
                fail(item.line, "the number " + std::to_string(value) + " does not fit");
            }
            for (size_t i = 0; i < item.bytes; i++){
                result.data[item.at + i] = static_cast<char>((value >> (i * 8)) & 0xff);
            }
        }
    }

    void run_line(const std::string& full);
    void run_macro(const Macro& macro, const std::string& arguments, const std::string& line);
};

static std::string substitute(const std::string& line, const std::map<std::string, std::string>& values){
    std::string ret;
    for (size_t i = 0; i < line.size(); i++){
        if (line[i] != '\\'){
            ret += line[i];
            continue;
        }
        size_t end = i + 1;
        while (end < line.size() && (std::isalnum(static_cast<unsigned char>(line[end])) != 0 || line[end] == '_')){
            end++;
        }
        auto found = values.find(line.substr(i + 1, end - i - 1));
        if (found == values.end()){
            ret += line[i];
            continue;
        }
        ret += found->second;
        i = end - 1;
    }
    return ret;
}

void Assembler::Run::run_macro(const Macro& macro, const std::string& arguments, const std::string& line){
    if (++depth > 200){
        fail(line, "macros without an end");
    }
    std::map<std::string, std::string> values;
    for (const Macro::Parameter& parameter : macro.parameters){
        values[parameter.name] = parameter.fallback;
    }
    size_t index = 0;
    for (const std::string& argument : split_arguments(arguments)){
        size_t equals = argument.find('=');
        if (equals != std::string::npos && argument.compare(equals, 2, "==") != 0 && values.count(argument.substr(0, equals)) != 0){
            values[argument.substr(0, equals)] = argument.substr(equals + 1);
            continue;
        }
        if (index >= macro.parameters.size()){
            fail(line, "too many arguments");
        }
        if (!argument.empty()){
            values[macro.parameters[index].name] = argument;
        }
        index++;
    }
    for (const std::string& item : macro.lines){
        run_line(substitute(item, values));
    }
    depth--;
}

void Assembler::Run::run_line(const std::string& full){
    std::string line = trimmed(full);
    if (line.empty()){
        return;
    }
    std::string word, rest;
    split_word(line, word, rest);
    if (!rest.empty() && rest[0] == ':' && !word.empty()){
        if (counts() && !result.labels.emplace(word, result.data.size()).second){
            fail(line, "a label twice");
        }
        run_line(rest.substr(1));
        return;
    }
    if (word == ".if" || word == ".ifnb" || word == ".ifb"){
        if (!counts()){
            conditions.emplace_back(2);
            return;
        }
        dot = result.data.size();
        bool yes = word == ".if" ? evaluate(rest, *this) != 0 : rest.empty() == (word == ".ifb");
        conditions.emplace_back(yes ? 0 : 1);
        return;
    }
    if (word == ".else"){
        if (conditions.empty()){
            fail(line, "no .if before it");
        }
        conditions.back() = conditions.back() == 1 ? 0 : 2;
        return;
    }
    if (word == ".endif"){
        if (conditions.empty()){
            fail(line, "no .if before it");
        }
        conditions.pop_back();
        return;
    }
    if (!counts()){
        return;
    }
    if (word == ".byte" || word == ".short" || word == ".long"){
        const size_t bytes = word == ".byte" ? 1 : word == ".short" ? 2 : 4;
        for (const std::string& item : split_arguments(rest)){
            if (item.empty()){
                fail(line, "an argument is missing");
            }
            if (bytes == 2 && depth > 0 && (item.compare(0, 7, "SCRCMD_") == 0 || item.compare(0, 7, "ScrCmd_") == 0)){
                result.commands.insert(result.data.size());
            }
            put(bytes, item, line);
        }
        return;
    }
    if (word == ".set"){
        std::vector<std::string> args = split_arguments(rest);
        if (args.size() != 2){
            fail(line, "not known");
        }
        dot = result.data.size();
        variables[args[0]] = evaluate(args[1], *this);
        return;
    }
    if (word == ".balign"){
        std::vector<std::string> args = split_arguments(rest);
        const size_t size = static_cast<size_t>(evaluate(args.at(0), *this));
        while (size != 0 && result.data.size() % size != 0){
            result.data += '\0';
        }
        return;
    }
    if (word == ".error"){
        fail(line, "the macro says no");
    }
    auto macro = assembler.m_macros.find(word);
    if (macro == assembler.m_macros.end()){
        fail(line, "not known");
    }
    run_macro(macro->second, rest, line);
}

Assembler::Result Assembler::assemble(
    const std::string& text, const std::string& name, const std::vector<const Constants*>& constants
) const{
    Run run(*this, name, constants);
    for (const auto& item : m_sets){
        run.variables[item.first] = evaluate(item.second, run);
    }
    std::istringstream stream(without_comments(text));
    std::string line;
    while (std::getline(stream, line)){
        line = clean_line(line);
        if (line.compare(0, 7, "#define") == 0){
            std::istringstream words(line);
            std::string word, define, value;
            words >> word >> define;
            std::getline(words, value);
            run.texts[define] = trimmed(value);
            continue;
        }
        if (!line.empty() && line[0] == '#'){
            throw DecompError(name + ": not known: " + line);
        }
        run.run_line(line);
    }
    if (!run.conditions.empty()){
        throw DecompError(name + ": an .if without its end");
    }
    run.finish();
    return std::move(run.result);
}


}
}
