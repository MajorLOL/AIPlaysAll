/*  Sinnoh Story Generator: a small assembler for Platinum's scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A checkout of pret/pokeplatinum holds the scripts as assembly text, made of
 *  macros. The engine reads compiled scripts, as Diamond's checkout has them.
 *  This reads the macros of the checkout itself and gives the same bytes: just
 *  enough of the GNU assembler for that (.macro, .if, .set, .byte, .short,
 *  .long, .balign, labels). Anything else throws.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Assembler_H
#define PokemonAutomation_SinnohStoryGen_Assembler_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  Names with a number, or with an expression of other names.
class Constants{
public:
    void set(const std::string& name, int64_t value);
    void set_expression(const std::string& name, const std::string& text);
    bool has(const std::string& name) const;
    //  False when there is no such name. An expression that cannot be worked out throws.
    bool get(const std::string& name, int64_t& value) const;
    //  Throws when there is no such name.
    int64_t at(const std::string& name) const;

    //  "#define NAME value" and enums of a C header; the rest is passed over.
    void read_header(const std::string& text);
    //  A list of names, one per line, "= value" where it jumps.
    //  bits: each name is the next bit, not the next number.
    void read_list(const std::string& text, bool bits = false);

    const std::map<std::string, int64_t>& numbers() const{ return m_numbers; }

private:
    mutable std::map<std::string, int64_t> m_numbers;
    std::map<std::string, std::string> m_expressions;
    mutable std::set<std::string> m_busy;
};


class Assembler{
public:
    struct Macro{
        struct Parameter{
            std::string name;
            std::string fallback;
        };
        std::vector<Parameter> parameters;
        std::vector<std::string> lines;
    };
    struct Result{
        std::string data;
        std::map<std::string, size_t> labels;
        //  Where each command of a script starts: a check for who reads them.
        std::set<size_t> commands;
    };

    //  Macros and .set of a file of macros.
    void read_macros(const std::string& text, const std::string& name);
    //  `lines`: without its #include lines.
    Result assemble(const std::string& text, const std::string& name, const std::vector<const Constants*>& constants) const;

private:
    struct Run;
    std::map<std::string, Macro> m_macros;
    std::vector<std::pair<std::string, std::string>> m_sets;
};


//  Integer expressions of C and of the assembler. `find` gives the value of a name.
class NameFinder{
public:
    virtual ~NameFinder() = default;
    virtual bool find(const std::string& name, int64_t& value) const = 0;
};
int64_t evaluate(const std::string& text, const NameFinder& names);

//  Without comments of C and of the assembler.
std::string without_comments(const std::string& text);


}
}
#endif
