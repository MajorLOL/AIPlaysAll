/*  FRLG Story Generator: a small JSON value
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


Json Json::boolean(bool x){
    Json j;
    j.m_type = Type::BOOL;
    j.m_bool = x;
    return j;
}
Json Json::integer(int64_t x){
    Json j;
    j.m_type = Type::INT;
    j.m_int = x;
    return j;
}
Json Json::number(double x){
    Json j;
    j.m_type = Type::FLOAT;
    j.m_float = x;
    return j;
}
Json Json::string(std::string x){
    Json j;
    j.m_type = Type::STRING;
    j.m_string = std::move(x);
    return j;
}
Json Json::array(){
    Json j;
    j.m_type = Type::ARRAY;
    return j;
}
Json Json::object(){
    Json j;
    j.m_type = Type::OBJECT;
    return j;
}

bool Json::as_bool() const{
    if (m_type != Type::BOOL){
        throw JsonError("JSON: not a bool");
    }
    return m_bool;
}
int64_t Json::as_int() const{
    if (m_type == Type::INT){
        return m_int;
    }
    if (m_type == Type::BOOL){
        return m_bool ? 1 : 0;
    }
    throw JsonError("JSON: not an integer");
}
double Json::as_double() const{
    if (m_type == Type::FLOAT){
        return m_float;
    }
    return (double)as_int();
}
const std::string& Json::as_string() const{
    if (m_type != Type::STRING){
        throw JsonError("JSON: not a string");
    }
    return m_string;
}
const std::vector<Json>& Json::items() const{
    if (m_type != Type::ARRAY){
        throw JsonError("JSON: not an array");
    }
    return m_array;
}
std::vector<Json>& Json::items(){
    if (m_type != Type::ARRAY){
        throw JsonError("JSON: not an array");
    }
    return m_array;
}
const std::vector<std::pair<std::string, Json>>& Json::members() const{
    if (m_type != Type::OBJECT){
        throw JsonError("JSON: not an object");
    }
    return m_object;
}
std::vector<std::pair<std::string, Json>>& Json::members(){
    if (m_type != Type::OBJECT){
        throw JsonError("JSON: not an object");
    }
    return m_object;
}
bool Json::truthy() const{
    switch (m_type){
    case Type::NUL:     return false;
    case Type::BOOL:    return m_bool;
    case Type::INT:     return m_int != 0;
    case Type::FLOAT:   return m_float != 0;
    case Type::STRING:  return !m_string.empty();
    case Type::ARRAY:   return !m_array.empty();
    case Type::OBJECT:
    default:            return !m_object.empty();
    }
}
const Json* Json::get(const std::string& key) const{
    if (m_type != Type::OBJECT){
        return nullptr;
    }
    for (const auto& kv : m_object){
        if (kv.first == key){
            return &kv.second;
        }
    }
    return nullptr;
}
Json& Json::operator[](const std::string& key){
    if (m_type == Type::NUL){
        m_type = Type::OBJECT;
    }
    if (m_type != Type::OBJECT){
        throw JsonError("JSON: not an object");
    }
    for (auto& kv : m_object){
        if (kv.first == key){
            return kv.second;
        }
    }
    m_object.emplace_back(key, Json());
    return m_object.back().second;
}
void Json::push_back(Json x){
    if (m_type == Type::NUL){
        m_type = Type::ARRAY;
    }
    items().push_back(std::move(x));
}
size_t Json::size() const{
    if (m_type == Type::ARRAY){
        return m_array.size();
    }
    if (m_type == Type::OBJECT){
        return m_object.size();
    }
    return 0;
}


//  ------------------------------------------------------------------ parse
namespace{

class Parser{
public:
    explicit Parser(const std::string& text) : s(text) {}

    Json run(){
        Json v = value();
        ws();
        if (p != s.size()){
            fail("trailing characters");
        }
        return v;
    }

private:
    [[noreturn]] void fail(const char* what){
        throw JsonError(std::string("JSON: ") + what + " at offset " + std::to_string(p));
    }
    void ws(){
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')){
            p++;
        }
    }
    bool literal(const char* word){
        size_t n = std::strlen(word);
        if (s.compare(p, n, word) == 0){
            p += n;
            return true;
        }
        return false;
    }
    Json value(){
        ws();
        if (p >= s.size()){
            fail("unexpected end");
        }
        char c = s[p];
        if (c == '{'){
            p++;
            Json obj = Json::object();
            ws();
            if (p < s.size() && s[p] == '}'){
                p++;
                return obj;
            }
            while (true){
                ws();
                if (p >= s.size() || s[p] != '"'){
                    fail("expected a key");
                }
                std::string key = string();
                ws();
                if (p >= s.size() || s[p] != ':'){
                    fail("expected ':'");
                }
                p++;
                obj.members().emplace_back(std::move(key), value());
                ws();
                if (p < s.size() && s[p] == ','){
                    p++;
                    continue;
                }
                if (p < s.size() && s[p] == '}'){
                    p++;
                    return obj;
                }
                fail("expected ',' or '}'");
            }
        }
        if (c == '['){
            p++;
            Json arr = Json::array();
            ws();
            if (p < s.size() && s[p] == ']'){
                p++;
                return arr;
            }
            while (true){
                arr.items().push_back(value());
                ws();
                if (p < s.size() && s[p] == ','){
                    p++;
                    continue;
                }
                if (p < s.size() && s[p] == ']'){
                    p++;
                    return arr;
                }
                fail("expected ',' or ']'");
            }
        }
        if (c == '"'){
            return Json::string(string());
        }
        if (literal("true")){
            return Json::boolean(true);
        }
        if (literal("false")){
            return Json::boolean(false);
        }
        if (literal("null")){
            return Json();
        }
        return number();
    }
    static void utf8(std::string& out, uint32_t cp){
        if (cp < 0x80){
            out += (char)cp;
        }else if (cp < 0x800){
            out += (char)(0xC0 | (cp >> 6));
            out += (char)(0x80 | (cp & 0x3F));
        }else if (cp < 0x10000){
            out += (char)(0xE0 | (cp >> 12));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        }else{
            out += (char)(0xF0 | (cp >> 18));
            out += (char)(0x80 | ((cp >> 12) & 0x3F));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        }
    }
    uint32_t hex4(){
        if (p + 4 > s.size()){
            fail("short \\u escape");
        }
        uint32_t v = 0;
        for (int i = 0; i < 4; i++){
            char c = s[p++];
            v <<= 4;
            if (c >= '0' && c <= '9'){
                v |= (uint32_t)(c - '0');
            }else if (c >= 'a' && c <= 'f'){
                v |= (uint32_t)(c - 'a' + 10);
            }else if (c >= 'A' && c <= 'F'){
                v |= (uint32_t)(c - 'A' + 10);
            }else{
                fail("bad \\u escape");
            }
        }
        return v;
    }
    std::string string(){
        p++;    //  "
        std::string out;
        while (true){
            if (p >= s.size()){
                fail("unterminated string");
            }
            char c = s[p++];
            if (c == '"'){
                return out;
            }
            if (c != '\\'){
                out += c;
                continue;
            }
            if (p >= s.size()){
                fail("unterminated escape");
            }
            char e = s[p++];
            switch (e){
            case '"':  out += '"'; break;
            case '\\': out += '\\'; break;
            case '/':  out += '/'; break;
            case 'b':  out += '\b'; break;
            case 'f':  out += '\f'; break;
            case 'n':  out += '\n'; break;
            case 'r':  out += '\r'; break;
            case 't':  out += '\t'; break;
            case 'u':{
                uint32_t cp = hex4();
                if (cp >= 0xD800 && cp < 0xDC00 && p + 6 <= s.size() && s[p] == '\\' && s[p + 1] == 'u'){
                    p += 2;
                    uint32_t lo = hex4();
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                utf8(out, cp);
                break;
            }
            default:
                fail("bad escape");
            }
        }
    }
    Json number(){
        size_t start = p;
        bool is_float = false;
        if (p < s.size() && s[p] == '-'){
            p++;
        }
        while (p < s.size()){
            char c = s[p];
            if (c >= '0' && c <= '9'){
                p++;
            }else if (c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-'){
                is_float = true;
                p++;
            }else{
                break;
            }
        }
        if (p == start){
            fail("unexpected character");
        }
        const char* b = s.data() + start;
        const char* e = s.data() + p;
        if (!is_float){
            int64_t v = 0;
            auto r = std::from_chars(b, e, v);
            if (r.ec == std::errc() && r.ptr == e){
                return Json::integer(v);
            }
        }
        //  strtod, not std::from_chars: the libc++ of macOS 15 has no
        //  from_chars for double. The text is a JSON number (checked above)
        //  and the program does not set a locale, so "." is the point.
        std::string text(b, e);
        char* end = nullptr;
        double d = std::strtod(text.c_str(), &end);
        if (end != text.c_str() + text.size()){
            fail("bad number");
        }
        return Json::number(d);
    }

    const std::string& s;
    size_t p = 0;
};

}

Json Json::parse(const std::string& text){
    return Parser(text).run();
}


//  ------------------------------------------------------------------ dump
std::string python_float_repr(double x){
    if (std::isnan(x)){
        return "NaN";
    }
    if (std::isinf(x)){
        return x > 0 ? "Infinity" : "-Infinity";
    }
    if (x == 0){
        return std::signbit(x) ? "-0.0" : "0.0";
    }
    //  The shortest digits that read back the same, and their exponent.
    char buf[64];
    auto r = std::to_chars(buf, buf + sizeof(buf), x, std::chars_format::scientific);
    std::string sci(buf, r.ptr);
    bool negative = sci[0] == '-';
    if (negative){
        sci.erase(0, 1);
    }
    size_t epos = sci.find('e');
    std::string digits;
    for (size_t i = 0; i < epos; i++){
        if (sci[i] != '.'){
            digits += sci[i];
        }
    }
    int exp10 = std::stoi(sci.substr(epos + 1));
    std::string out = negative ? "-" : "";
    if (exp10 < -4 || exp10 >= 16){
        out += digits[0];
        if (digits.size() > 1){
            out += '.';
            out += digits.substr(1);
        }
        char e[16];
        std::snprintf(e, sizeof(e), "e%c%02d", exp10 < 0 ? '-' : '+', exp10 < 0 ? -exp10 : exp10);
        out += e;
        return out;
    }
    if (exp10 < 0){
        out += "0.";
        out += std::string((size_t)(-exp10 - 1), '0');
        out += digits;
        return out;
    }
    size_t whole = (size_t)exp10 + 1;
    if (digits.size() <= whole){
        out += digits;
        out += std::string(whole - digits.size(), '0');
        out += ".0";
    }else{
        out += digits.substr(0, whole);
        out += '.';
        out += digits.substr(whole);
    }
    return out;
}

void python_json_string(std::string& out, const std::string& s){
    static const char HEX[] = "0123456789abcdef";
    out += '"';
    for (size_t i = 0; i < s.size(); i++){
        unsigned char c = (unsigned char)s[i];
        switch (c){
        case '"':  out += "\\\""; continue;
        case '\\': out += "\\\\"; continue;
        case '\n': out += "\\n"; continue;
        case '\r': out += "\\r"; continue;
        case '\t': out += "\\t"; continue;
        case '\b': out += "\\b"; continue;
        case '\f': out += "\\f"; continue;
        default: break;
        }
        if (c >= 0x20 && c < 0x80){
            out += (char)c;
            continue;
        }
        uint32_t cp = c;
        if (c >= 0x80){
            int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            cp = c & (0x3F >> more);
            for (int k = 0; k < more && i + 1 < s.size(); k++){
                cp = (cp << 6) | ((unsigned char)s[++i] & 0x3F);
            }
        }
        auto u = [&](uint32_t v){
            out += "\\u";
            out += HEX[(v >> 12) & 0xF];
            out += HEX[(v >> 8) & 0xF];
            out += HEX[(v >> 4) & 0xF];
            out += HEX[v & 0xF];
        };
        if (cp >= 0x10000){
            cp -= 0x10000;
            u(0xD800 + (cp >> 10));
            u(0xDC00 + (cp & 0x3FF));
        }else{
            u(cp);
        }
    }
    out += '"';
}

Json obj(std::initializer_list<std::pair<std::string, Json>> members){
    Json j = Json::object();
    for (const auto& kv : members){
        j[kv.first] = kv.second;
    }
    return j;
}
Json arr(){
    return Json::array();
}
Json operator+(const Json& a, const Json& b){
    Json out = a;
    out += b;
    return out;
}
Json& operator+=(Json& a, const Json& b){
    if (!a.is_array() || !b.is_array()){
        //  What the two sides were, to find the step that made them.
        std::string left, right;
        a.dump_ordered(left);
        b.dump_ordered(right);
        throw JsonError("JSON: + of something that is not a list: " + left.substr(0, 300) + "  +  " + right.substr(0, 300));
    }
    for (const Json& x : b.items()){
        a.items().push_back(x);
    }
    return a;
}

bool Json::operator==(const Json& x) const{
    if (m_type != x.m_type){
        //  Python: 1 == True == 1.0
        bool num_a = m_type == Type::INT || m_type == Type::BOOL || m_type == Type::FLOAT;
        bool num_b = x.m_type == Type::INT || x.m_type == Type::BOOL || x.m_type == Type::FLOAT;
        return num_a && num_b && as_double() == x.as_double();
    }
    switch (m_type){
    case Type::NUL:     return true;
    case Type::BOOL:    return m_bool == x.m_bool;
    case Type::INT:     return m_int == x.m_int;
    case Type::FLOAT:   return m_float == x.m_float;
    case Type::STRING:  return m_string == x.m_string;
    case Type::ARRAY:   return m_array == x.m_array;
    case Type::OBJECT:
    default:{
        //  Python dicts: the same keys and values, in any order.
        if (m_object.size() != x.m_object.size()){
            return false;
        }
        for (const auto& kv : m_object){
            const Json* v = x.get(kv.first);
            if (v == nullptr || !(*v == kv.second)){
                return false;
            }
        }
        return true;
    }
    }
}

std::string Json::dump_ordered() const{
    std::string out;
    dump_ordered(out);
    return out;
}
void Json::dump_ordered(std::string& out) const{
    if (m_type == Type::ARRAY){
        out += '[';
        bool first = true;
        for (const Json& x : m_array){
            if (!first){
                out += ',';
            }
            first = false;
            x.dump_ordered(out);
        }
        out += ']';
        return;
    }
    if (m_type == Type::OBJECT){
        out += '{';
        bool first = true;
        for (const auto& kv : m_object){
            if (!first){
                out += ',';
            }
            first = false;
            python_json_string(out, kv.first);
            out += ':';
            kv.second.dump_ordered(out);
        }
        out += '}';
        return;
    }
    dump(out);
}

void Json::dump_indented(std::string& out, int indent, int level) const{
    auto newline = [&](int l){
        out += '\n';
        out.append((size_t)(indent * l), ' ');
    };
    if (m_type == Type::ARRAY && !m_array.empty()){
        out += '[';
        for (size_t i = 0; i < m_array.size(); i++){
            if (i){
                out += ',';
            }
            newline(level + 1);
            m_array[i].dump_indented(out, indent, level + 1);
        }
        newline(level);
        out += ']';
        return;
    }
    if (m_type == Type::OBJECT && !m_object.empty()){
        out += '{';
        for (size_t i = 0; i < m_object.size(); i++){
            if (i){
                out += ',';
            }
            newline(level + 1);
            python_json_string(out, m_object[i].first);
            out += ": ";
            m_object[i].second.dump_indented(out, indent, level + 1);
        }
        newline(level);
        out += '}';
        return;
    }
    dump_ordered(out);
}

void Json::dump(std::string& out) const{
    switch (m_type){
    case Type::NUL:
        out += "null";
        return;
    case Type::BOOL:
        out += m_bool ? "true" : "false";
        return;
    case Type::INT:
        out += std::to_string(m_int);
        return;
    case Type::FLOAT:
        out += python_float_repr(m_float);
        return;
    case Type::STRING:
        python_json_string(out, m_string);
        return;
    case Type::ARRAY:{
        out += '[';
        bool first = true;
        for (const Json& x : m_array){
            if (!first){
                out += ',';
            }
            first = false;
            x.dump(out);
        }
        out += ']';
        return;
    }
    case Type::OBJECT:{
        std::vector<const std::pair<std::string, Json>*> sorted;
        for (const auto& kv : m_object){
            sorted.push_back(&kv);
        }
        std::sort(sorted.begin(), sorted.end(), [](auto* a, auto* b){ return a->first < b->first; });
        out += '{';
        bool first = true;
        for (auto* kv : sorted){
            if (!first){
                out += ',';
            }
            first = false;
            python_json_string(out, kv->first);
            out += ':';
            kv->second.dump(out);
        }
        out += '}';
        return;
    }
    }
}
std::string Json::dump() const{
    std::string out;
    dump(out);
    return out;
}


bool python_int0(const std::string& text, int64_t& out){
    size_t b = 0;
    size_t e = text.size();
    while (b < e && std::isspace((unsigned char)text[b])){
        b++;
    }
    while (e > b && std::isspace((unsigned char)text[e - 1])){
        e--;
    }
    std::string s;
    for (size_t i = b; i < e; i++){
        s += text[i];
    }
    bool negative = false;
    size_t i = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')){
        negative = s[i] == '-';
        i++;
    }
    int base = 10;
    if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')){
        base = 16;
        i += 2;
    }else if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'o' || s[i + 1] == 'O')){
        base = 8;
        i += 2;
    }else if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'b' || s[i + 1] == 'B')){
        base = 2;
        i += 2;
    }
    if (i >= s.size()){
        return false;
    }
    //  Base 0: a decimal with a leading zero is only allowed as all zeros.
    if (base == 10 && s[i] == '0'){
        for (size_t k = i; k < s.size(); k++){
            if (s[k] != '0' && s[k] != '_'){
                return false;
            }
        }
    }
    int64_t v = 0;
    bool last_underscore = true;
    for (; i < s.size(); i++){
        char c = s[i];
        if (c == '_'){
            if (last_underscore){
                return false;
            }
            last_underscore = true;
            continue;
        }
        int d;
        if (c >= '0' && c <= '9'){
            d = c - '0';
        }else if (c >= 'a' && c <= 'f'){
            d = c - 'a' + 10;
        }else if (c >= 'A' && c <= 'F'){
            d = c - 'A' + 10;
        }else{
            return false;
        }
        if (d >= base){
            return false;
        }
        v = v * base + d;
        last_underscore = false;
    }
    if (last_underscore){
        return false;
    }
    out = negative ? -v : v;
    return true;
}

std::string read_file(const std::string& path){
    std::ifstream f(path, std::ios::binary);
    if (!f){
        throw std::runtime_error("Cannot open " + path);
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}



}
}
