/*  Game Boy Story Generator: the data of pret/pokered and pret/pokeyellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the constants, the tables and the texts of a checkout (not its
 *  program: lines of code are passed over) and puts them where its .sym file
 *  says they are in the cartridge. That image stays in the memory of the model.
 *
 */

#ifndef GBStoryGen_Model_Gen1_Source_H
#define GBStoryGen_Model_Gen1_Source_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace GBStoryGen{
namespace Gen1{


struct Label{
    int bank = 0;
    int address = 0;
};


class Source{
public:
    //  "edition": "Red", "Blue" or "Yellow". Throws std::runtime_error with what
    //  is missing.
    Source(const std::string& folder, const std::string& edition);

    bool yellow() const{ return m_yellow; }

    bool has(const std::string& label) const{ return m_labels.count(label) != 0; }
    //  These throw when there is no such name.
    Label label(const std::string& name) const;
    uint16_t at(const std::string& name) const{ return (uint16_t)label(name).address; }
    int constant(const std::string& name) const;
    //  -1: there is no such constant.
    int find_constant(const std::string& name) const;

    //  The first name at an address; empty: none.
    const std::string& name_at(int bank, int address) const;

    const std::vector<uint8_t>& image() const{ return m_image; }
    uint8_t rom(int bank, int address) const{
        //  Below 0x4000 the first bank is always in.
        const size_t place = (size_t)(address < 0x4000 ? 0 : bank) * 0x4000 + (size_t)(address & 0x3fff);
        return place < m_image.size() ? m_image[place] : (uint8_t)0xff;
    }
    uint8_t rom(Label from, int more = 0) const{ return rom(from.bank, from.address + more); }
    //  What the model adds itself: the header of the cartridge.
    void put_byte(int bank, int address, int byte){
        m_image[(size_t)bank * 0x4000 + (size_t)(address & 0x3fff)] = (uint8_t)byte;
    }
    int rom16(int bank, int address) const{ return rom(bank, address) + rom(bank, address + 1) * 256; }
    int rom16(Label from, int more = 0) const{ return rom16(from.bank, from.address + more); }

    //  The labels that the code after a label names, in order: what a text that
    //  begins with code may say.
    const std::vector<std::string>& names_after(const std::string& label) const;

    //  A few names of numbers, for what is told: "BULBASAUR", "EVENT_...".
    std::string constant_name(const std::string& prefix, int value) const;

    //  Text in the letters of the game ("<PLAYER>", "@", ...).
    std::vector<uint8_t> letters(const std::string& text) const;

private:
    struct Value{
        bool known = true;
        bool is_text = false;
        long long number = 0;
        std::string text;
    };
    struct Macro{
        std::vector<std::string> lines;
    };
    struct Call{
        std::vector<std::string> words;     //  Its arguments
        size_t shift = 0;
        int number = 0;
    };
    struct Patch{
        size_t place;
        int bytes;
        std::string expression;
        std::string scope;
        long long pc;
    };
    friend class Reckoner;

    std::string m_folder;
    bool m_yellow = false;
    std::unordered_map<std::string, Label> m_labels;
    std::unordered_map<uint32_t, std::string> m_names;
    std::unordered_map<std::string, long long> m_numbers;
    std::unordered_map<std::string, std::string> m_texts;
    std::unordered_map<std::string, Macro> m_macros;
    std::unordered_map<std::string, uint8_t> m_letters;
    size_t m_longest_letter = 1;
    std::vector<uint8_t> m_image;
    std::vector<Patch> m_patches;
    std::unordered_map<std::string, std::vector<std::string>> m_after;
    std::vector<std::string> m_nothing;

    //  Where the next byte goes; -1: not known.
    int m_bank = 0;
    int m_counter = -1;
    std::string m_scope;                    //  The last label without a dot
    std::string m_last;                     //  The last label
    int m_calls = 0;
    int m_depth = 0;
    long long m_rs = 0;

    void read_symbols(const std::string& file);
    void include(const std::string& file);
    void include_folder(const std::string& folder);
    void run(const std::vector<std::string>& lines, Call* call);
    void one_line(const std::string& line, Call* call);
    std::string with_arguments(const std::string& line, const Call& call) const;
    std::string with_names(const std::string& line) const;
    std::string opened(const std::string& line) const;
    Value reckon(const std::string& expression) const;
    long long number(const std::string& expression) const;
    void put(int byte);
    void data(const std::string& arguments, int bytes);
    void set_label(const std::string& name);
};

std::vector<std::string> split_arguments(const std::string& text);


}
}
#endif
