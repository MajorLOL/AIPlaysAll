/*  Game Boy Story Generator: reading the assembler text of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the .asm files of a checkout of pret/pokegold or pret/pokecrystal as
 *  lines with labels, the numbers of its constants, and the addresses of its
 *  symbol file. Nothing is assembled: the model looks up lines by their label
 *  and does itself what they say.
 *
 */

#ifndef GBStoryGen_Model_Gen2_Asm_H
#define GBStoryGen_Model_Gen2_Asm_H

#include <stdint.h>
#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace GBStoryGen{
namespace Gen2{


struct Line{
    std::string_view word;      //  "checkevent", "db"; empty for a label alone
    std::string_view rest;      //  What follows it, without the comment
    int scope = 0;              //  Which global label it stands under
    int file = 0;
    int number = 0;
};

struct Symbol{
    int bank = 0;
    uint16_t address = 0;
};

class Asm{
public:
    //  "edition": "Gold", "Silver", "Crystal".
    Asm(const std::string& checkout, const std::string& edition);

    const std::string& folder() const{ return m_folder; }
    bool crystal() const{ return m_crystal; }

    //  The number of a constant, or of an expression with them. "scope": for
    //  local labels, the number of the line that it stands in.
    int64_t value(std::string_view expression) const;
    bool knows(const std::string& constant) const;
    //  The names of constants that share a beginning, with their numbers.
    std::string name_of(const std::string& beginning, int64_t number) const;

    //  Places in the text: the number of the line after a label; -1: unknown.
    int find(const std::string& label) const;
    //  The label as a line writes it: ".Loop" belongs to the label above it.
    std::string whole_label(int line, std::string_view label) const;
    int find_from(int line, std::string_view label) const;
    //  The label right at this line, or the nearest one above it.
    std::string place(int line) const;

    const Line& line(int number) const{ return m_lines[(size_t)number]; }
    int size() const{ return (int)m_lines.size(); }
    std::vector<std::string> arguments(int number) const;
    std::string file_name(int file) const{ return m_names[(size_t)file]; }

    //  The numbers of the "db" and "dw" lines from here to the next label (or to
    //  the first line of another kind).
    std::vector<int64_t> numbers(int from) const;

    //  The symbol file.
    const Symbol* symbol(const std::string& name) const;
    uint16_t address(const std::string& name) const;    //  0: none
    const std::unordered_map<std::string, Symbol>& symbols() const{ return m_symbols; }

    static std::vector<std::string> split(std::string_view text);
    static std::string unquote(std::string_view text);
    static bool load_file(const std::string& path, std::string& text);

private:
    void read_file(const std::string& path);
    void read_symbols(const std::string& path);
    void constant_line(std::string_view word, std::string_view rest);
    bool condition(std::string_view text) const;
    std::string filled_in(std::string_view text) const;
    int64_t sum(std::string_view& text, int level) const;
    int64_t atom(std::string_view& text) const;

private:
    std::string m_folder;
    bool m_crystal;
    std::vector<std::string> m_defined;
    std::deque<std::string> m_texts;
    std::vector<std::string> m_names;
    std::vector<Line> m_lines;
    std::vector<std::string> m_scopes;
    std::unordered_map<std::string, int> m_labels;
    std::vector<std::pair<int, std::string>> m_label_places;
    std::unordered_map<std::string, int64_t> m_constants;
    std::unordered_map<std::string, std::string> m_words;
    std::unordered_map<std::string, Symbol> m_symbols;
};


}
}
#endif
