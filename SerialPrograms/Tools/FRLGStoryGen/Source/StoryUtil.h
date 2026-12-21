/*  FRLG Story Generator: small helpers of the story builder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_StoryUtil_H
#define PokemonAutomation_FRLGStoryGen_StoryUtil_H

#include <string>
#include <vector>
#include "Json.h"
#include "Story.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace StoryUtil{


inline bool has(const Json& j, const char* key){
    return j.get(key) != nullptr;
}
//  j.get(key) is truthy (Python: if j.get(key)).
inline bool truthy(const Json& j, const char* key){
    const Json* v = j.get(key);
    return v != nullptr && v->truthy();
}
inline const Json& at(const Json& j, const char* key){
    const Json* v = j.get(key);
    if (v == nullptr){
        throw StoryError(std::string("missing \"") + key + "\" in " + j.dump_ordered());
    }
    return *v;
}
inline std::string str_or(const Json& j, const char* key, const std::string& fallback){
    const Json* v = j.get(key);
    return v == nullptr ? fallback : v->as_string();
}
inline int64_t int_or(const Json& j, const char* key, int64_t fallback){
    const Json* v = j.get(key);
    return v == nullptr ? fallback : v->as_int();
}
inline std::string label_or(const Json& step, const std::string& fallback){
    return str_or(step, "label", fallback);
}
inline const std::string& type_of(const Json& step){
    return step.get("type")->as_string();
}
inline Json dir_json(int d){
    return d == NO_DIR ? Json(nullptr) : Json(dir_name(d));
}
inline int dir_of(const Json& j){
    return j.is_null() ? NO_DIR : dir_from_name(j.as_string());
}
inline Json pos_json(const Pos& p){
    return {Json(p.map), Json(p.x), Json(p.y), dir_json(p.f)};
}
inline Json int_list(const std::vector<int>& v){
    Json out = Json::array();
    for (int x : v){
        out.push_back(x);
    }
    return out;
}
//  [x]: a list of one (Json{x} would be a copy of x).
inline Json list1(Json x){
    Json out = Json::array();
    out.push_back(std::move(x));
    return out;
}
inline XY xy_of(const Json& j){
    return XY((int)j.items()[0].as_int(), (int)j.items()[1].as_int());
}

inline bool is_word(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
inline bool is_space(char c){
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
inline std::string strip(const std::string& s){
    size_t b = 0;
    size_t e = s.size();
    while (b < e && is_space(s[b])){
        b++;
    }
    while (e > b && is_space(s[e - 1])){
        e--;
    }
    return s.substr(b, e - b);
}
inline bool starts_with(const std::string& s, const std::string& start){
    return s.size() >= start.size() && s.compare(0, start.size(), start) == 0;
}
inline bool ends_with(const std::string& s, const std::string& end){
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}
//  Lines as Python's "for line in open(p)" gives them (with the newline).
inline std::vector<std::string> lines_keep(const std::string& text){
    std::vector<std::string> out;
    size_t p = 0;
    while (p < text.size()){
        size_t n = text.find('\n', p);
        if (n == std::string::npos){
            out.push_back(text.substr(p));
            break;
        }
        out.push_back(text.substr(p, n + 1 - p));
        p = n + 1;
    }
    return out;
}
inline std::string join(const std::vector<std::string>& parts, const std::string& sep){
    std::string out;
    for (size_t i = 0; i < parts.size(); i++){
        if (i){
            out += sep;
        }
        out += parts[i];
    }
    return out;
}
inline std::vector<std::string> split(const std::string& s, const std::string& sep){
    std::vector<std::string> out;
    size_t p = 0;
    while (true){
        size_t n = s.find(sep, p);
        if (n == std::string::npos){
            out.push_back(s.substr(p));
            return out;
        }
        out.push_back(s.substr(p, n - p));
        p = n + sep.size();
    }
}
//  The steps of a sub-list that are walks: their legs.
inline std::vector<int> walk_legs(const Steps& sub){
    std::vector<int> out;
    for (const Json& s : sub){
        if (type_of(s) == "WALK"){
            out.push_back((int)s.get("leg")->as_int());
        }
    }
    return out;
}
//  The routes of a GRIND step: its walks, and GRIND_LEG_SURF for a Surf
//  start between them (the TALK_YES "Surf" and WAIT "Surf start" that
//  Builder::walk_along() writes). The program's StoryScript::LEG_SURF.
constexpr int GRIND_LEG_SURF = -2;
inline bool grind_legs(const Steps& sub, std::vector<int>& out){
    out.clear();
    for (size_t i = 0; i < sub.size(); i++){
        const Json& s = sub[i];
        if (type_of(s) == "WALK"){
            out.push_back((int)s.get("leg")->as_int());
            continue;
        }
        if (type_of(s) == "TALK_YES" && s.get("label")->as_string() == "Surf" && i + 1 < sub.size() &&
            type_of(sub[i + 1]) == "WAIT" && sub[i + 1].get("label")->as_string() == "Surf start"
        ){
            out.push_back(GRIND_LEG_SURF);
            i++;
            continue;
        }
        return false;
    }
    return true;
}
inline bool all_walks(const Steps& sub){
    for (const Json& s : sub){
        if (type_of(s) != "WALK"){
            return false;
        }
    }
    return true;
}
inline size_t count_type(const Steps& sub, const char* type){
    size_t n = 0;
    for (const Json& s : sub){
        if (type_of(s) == type){
            n++;
        }
    }
    return n;
}
inline bool any_type(const Steps& sub, std::initializer_list<const char*> types){
    for (const Json& s : sub){
        for (const char* t : types){
            if (type_of(s) == t){
                return true;
            }
        }
    }
    return false;
}
inline void extend(Steps& out, const Steps& sub){
    out.insert(out.end(), sub.begin(), sub.end());
}
inline std::string point_str(const Point& p){
    return "('" + std::get<0>(p) + "', " + std::to_string(std::get<1>(p)) + ", " + std::to_string(std::get<2>(p)) + ")";
}



}
}
}
#endif
