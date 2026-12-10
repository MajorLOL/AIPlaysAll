/*  FRLG Story Generator: a small JSON value
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Enough JSON for the decompilation's files and for the checks against the
 *  Python generator: objects keep their order, and dump() writes the form
 *  Python's json.dumps(value, sort_keys=True, separators=(",", ":")) writes,
 *  floats included (repr), so two answers can be compared as strings.
 *
 *  No Qt: the generator builds on its own (Windows, Linux, macOS).
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Json_H
#define PokemonAutomation_FRLGStoryGen_Json_H

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace FRLGStoryGen{


class JsonError : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


class Json{
public:
    enum class Type{ NUL, BOOL, INT, FLOAT, STRING, ARRAY, OBJECT };

    Json() = default;
    //  Literals, so that data reads close to the Python it came from:
    //  Json(nullptr) is None, {1, 2} a list; objects are made with obj().
    Json(std::nullptr_t){}
    Json(bool x) : m_type(Type::BOOL), m_bool(x) {}
    Json(int x) : m_type(Type::INT), m_int(x) {}
    Json(int64_t x) : m_type(Type::INT), m_int(x) {}
    Json(double x) : m_type(Type::FLOAT), m_float(x) {}
    Json(const char* x) : m_type(Type::STRING), m_string(x) {}
    Json(std::string x) : m_type(Type::STRING), m_string(std::move(x)) {}
    Json(std::initializer_list<Json> items) : m_type(Type::ARRAY), m_array(items) {}
    Json(const Json&) = default;
    Json(Json&&) = default;
    Json& operator=(const Json&) = default;
    Json& operator=(Json&&) = default;

    static Json boolean(bool x);
    static Json integer(int64_t x);
    static Json number(double x);
    static Json string(std::string x);
    static Json array();
    static Json object();

    Type type() const{ return m_type; }
    bool is_null() const{ return m_type == Type::NUL; }
    bool is_bool() const{ return m_type == Type::BOOL; }
    bool is_int() const{ return m_type == Type::INT; }
    bool is_float() const{ return m_type == Type::FLOAT; }
    bool is_string() const{ return m_type == Type::STRING; }
    bool is_array() const{ return m_type == Type::ARRAY; }
    bool is_object() const{ return m_type == Type::OBJECT; }

    bool as_bool() const;
    int64_t as_int() const;         //  int, or a bool (Python: True == 1)
    double as_double() const;
    const std::string& as_string() const;
    const std::vector<Json>& items() const;
    std::vector<Json>& items();
    const std::vector<std::pair<std::string, Json>>& members() const;
    std::vector<std::pair<std::string, Json>>& members();

    //  Python's truth: None, False, 0, 0.0, "", [] and {} are false.
    bool truthy() const;

    //  Objects: nullptr when the key is not there.
    const Json* get(const std::string& key) const;
    //  Objects: the member, added (null) when the key is not there.
    Json& operator[](const std::string& key);
    void push_back(Json x);
    size_t size() const;

    static Json parse(const std::string& text);
    //  json.dumps(value, sort_keys=True, separators=(",", ":"))
    std::string dump() const;
    void dump(std::string& out) const;
    //  json.dumps(value, separators=(",", ":")): objects in their own order.
    std::string dump_ordered() const;
    void dump_ordered(std::string& out) const;
    //  json.dump(value, indent=n): objects in their own order.
    void dump_indented(std::string& out, int indent, int level = 0) const;

    bool operator==(const Json& x) const;
    bool operator!=(const Json& x) const{ return !(*this == x); }

private:
    Type m_type = Type::NUL;
    bool m_bool = false;
    int64_t m_int = 0;
    double m_float = 0;
    std::string m_string;
    std::vector<Json> m_array;
    std::vector<std::pair<std::string, Json>> m_object;
};


//  An object in this order: obj({{"map", "MAP_X"}, {"x", 3}}).
Json obj(std::initializer_list<std::pair<std::string, Json>> members);
//  An empty list.
Json arr();
//  Lists joined, as a + b in Python.
Json operator+(const Json& a, const Json& b);
Json& operator+=(Json& a, const Json& b);


//  Python's repr() of a float: the shortest form that reads back the same,
//  "1.0" for whole numbers, an exponent below 1e-4 and from 1e16.
std::string python_float_repr(double x);
//  A JSON string as Python's json.dumps writes it (ensure_ascii).
void python_json_string(std::string& out, const std::string& s);
//  int(s, 0) of Python for the plain forms the decompilation uses ("12",
//  "0x1F", "-3"). false when Python would raise ValueError.
bool python_int0(const std::string& s, int64_t& out);

std::string read_file(const std::string& path);



}
}
#endif
