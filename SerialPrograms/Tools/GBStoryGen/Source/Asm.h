/*  Game Boy Story Generator: reading the text of a disassembly
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  As much of the assembler's language as the tables and scripts of pret/pokered
 *  and the others need: lines with a label, an instruction and its arguments,
 *  the parts for one edition ("IF DEF(_RED)"), constants that are counted
 *  ("const"), and which script calls which.
 *
 */

#ifndef GBStoryGen_Asm_H
#define GBStoryGen_Asm_H

#include <stddef.h>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace GBStoryGen{


struct Line{
    int number = 0;                 //  In the file
    std::string label;              //  "PewterGym_Script" or ".local"; most lines have none.
    std::string op;                 //  "SetEvent"; empty: only a label
    std::vector<std::string> args;
};

//  Bytes of a file; a file that is not there throws.
std::string read_file(const std::string& path);
std::vector<unsigned char> read_bytes(const std::string& path);
bool file_exists(const std::string& path);
//  All *.asm in the folder and those below it, by name.
std::vector<std::string> asm_files(const std::string& folder);

//  Without the definitions of macros and without what is for another edition:
//  "defines" has "_RED" for "IF DEF(_RED)".
std::vector<Line> read_asm(const std::string& path, const std::set<std::string>& defines);

std::vector<std::string> split(const std::string& text, char at);
std::string strip(const std::string& text);
bool begins_with(const std::string& text, const std::string& start);
bool ends_with(const std::string& text, const std::string& end);
//  "12", "$1f", "%101"; false: something else.
bool read_number(const std::string& text, int& number);
//  The names in an argument: "wFlags + EVENT_A / 8" -> wFlags, EVENT_A
std::vector<std::string> names_in(const std::string& text);


//  Constants that are counted.
class Constants{
public:
    void read(const std::string& path, const std::set<std::string>& defines);
    bool has(const std::string& name) const{ return m_values.find(name) != m_values.end(); }
    //  Not there: throws, "what" says what it should have been.
    int get(const std::string& name, const std::string& what) const;
    //  A number, or a constant.
    int value(const std::string& text) const;
    //  In the order of the file.
    const std::vector<std::pair<std::string, int>>& all() const{ return m_order; }

private:
    std::map<std::string, int> m_values;
    std::vector<std::pair<std::string, int>> m_order;
    void add(const std::string& name, int value);
};


//  The scripts of a game: what stands under each label, and where one goes on
//  to another.
struct Block{
    std::string file;
    std::string label;
    std::vector<Line> lines;
    //  The block after it in the file, when this one runs on into it.
    const Block* next = nullptr;
};
class Scripts{
public:
    //  "whole": its blocks belong together (the script of one map).
    void read(const std::string& root, const std::string& file, const std::set<std::string>& defines);

    bool has_file(const std::string& file) const{ return m_files.find(file) != m_files.end(); }
    //  nullptr: no such label.
    const Block* find(const std::string& label) const;
    //  Everything that is run from the blocks of these files and from these
    //  labels on. What is in the folder "closed" is only entered from there itself
    //  or from the start ("scripts/": the script of a map is not another map's).
    std::vector<const Block*> reached(
        const std::vector<std::string>& files, const std::vector<std::string>& labels, const std::string& closed
    ) const;

private:
    std::map<std::string, std::vector<std::unique_ptr<Block>>> m_files;
    std::map<std::string, const Block*> m_labels;
};


}
#endif
