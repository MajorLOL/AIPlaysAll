/*  FRLG Story Generator: the event scripts of pokeemerald and pokeruby
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  For the replay check (EmeraldWorld.h), which plays the generated story in a
 *  small version of the game. It reads the scripts the way the game's own build
 *  does: data/event_scripts.s and all it includes go through a small assembler
 *  that knows the macros of asm/macros/ (event.inc, movement.inc, map.inc), and
 *  what comes out is the same row of bytes the game has. The commands are then
 *  run from those bytes (src/script.c, src/scrcmd.c), so a macro never has to be
 *  known here by name.
 *
 *  pret/pokeruby is both Ruby and Sapphire: which one is said when the scripts
 *  are read (.ifdef SAPPHIRE). The commands of the two decompilations have the
 *  same numbers and operands; where pokeruby has another name for one, this
 *  gives it pokeemerald's (RUBY_COMMANDS in EmeraldScript.cpp).
 *
 *  Nothing here is shared with the story engine (Engine.cpp, Story*.cpp).
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_EmeraldScript_H
#define PokemonAutomation_FRLGStoryGen_EmeraldScript_H

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  Where a symbol of the C code (a function, a RAM address) is said to be, and
//  where the scripts are.
constexpr uint32_t SCRIPT_EXTERNAL_BASE = 0x03000000;
constexpr uint32_t SCRIPT_MEMORY_BASE = 0x08000000;


enum class HoennGame{ EMERALD, RUBY, SAPPHIRE };


class EmeraldScript{
public:
    explicit EmeraldScript(std::string root, HoennGame game = HoennGame::EMERALD);

    HoennGame game() const{ return m_game; }
    //  pret/pokeruby: Ruby or Sapphire.
    bool ruby() const{ return m_game != HoennGame::EMERALD; }

    //  --- Constants (include/constants/*.h, the generated ones included)
    bool has_constant(const std::string& name) const;
    int64_t constant(const std::string& name) const;    //  throws when there is none
    //  The name of a value with this prefix ("FLAG_", 0x74 -> "FLAG_..."), or
    //  the prefix and the number.
    std::string name_of(const std::string& prefix, int64_t value) const;

    //  --- Scripts
    //  0 for "0x0", "NULL" and "", throws for a label there is none of.
    uint32_t address(const std::string& label) const;
    //  "Route104_EventScript_Boy1", or "...+0x12" for a place inside it.
    std::string label_at(uint32_t address) const;
    //  A symbol of the C code ("gText_PutItemInPocket"), or "".
    std::string external_name(uint32_t address) const;
    static bool is_external(uint32_t address){
        return address >= SCRIPT_EXTERNAL_BASE && address < SCRIPT_MEMORY_BASE;
    }
    bool is_script_memory(uint32_t address) const{
        return address >= SCRIPT_MEMORY_BASE && address - SCRIPT_MEMORY_BASE < m_memory.size();
    }
    uint8_t read8(uint32_t address) const;
    uint16_t read16(uint32_t address) const;
    uint32_t read32(uint32_t address) const;
    //  A text as in the source, with its \n, \l, \p and {PLAYER}, without the $.
    std::string text(uint32_t address) const;

    //  Opcode -> "GOTO_IF" (data/script_cmd_table.inc), special -> its C name
    //  (data/specials.inc).
    const std::vector<std::string>& commands() const{ return m_commands; }
    const std::vector<std::string>& specials() const{ return m_specials; }
    size_t memory_size() const{ return m_memory.size(); }
    const std::string& root() const{ return m_root; }

    //  Walks all script code that can be reached from the map scripts, the
    //  events of the maps, the standard scripts and the labels named here.
    //  Returns what is wrong: a command that is not there, a jump into nothing,
    //  code that runs into something else. `visited` counts the commands.
    std::vector<std::string> check(const std::vector<uint32_t>& entries, size_t& visited, std::set<int>* specials = nullptr) const;
    //  The operands of a command: b, h, w (1, 2, 4 bytes), T = trainerbattle.
    static const char* operands(const std::string& command);
    //  The pointers of a trainerbattle of this type, and whether the last one
    //  is a script to go on with after a won battle.
    int trainer_battle_pointers(int type) const;
    bool trainer_battle_has_script(int type) const;

private:
    struct Macro{
        std::string name;
        struct Parameter{
            std::string name;
            std::string fallback;
            bool required = false;
        };
        std::vector<Parameter> parameters;
        std::vector<std::string> body;
    };
    struct Source{
        std::string file;
        int line = 0;
    };
    struct Fixup{
        uint32_t offset;
        int bytes;
        std::string expression;
        Source where;
    };

    void read_constants();
    void read_header(const std::string& text);
    void add_constant(const std::string& name, int64_t value);
    void add_expression(const std::string& name, std::string expression);
    void read_generated();
    void read_ruby_names();
    std::string load(const std::string& path) const;    //  comments and #if done
    void assemble_file(const std::string& path);
    void assemble(const std::vector<std::string>& lines, const std::string& file, int depth);
    void statement(std::string_view line, const Source& where, int depth);
    void expand(const Macro& macro, std::string_view arguments, const Source& where, int depth);
    void emit(int64_t value, int bytes);
    void data(std::string_view list, int bytes, const Source& where);
    //  false when it holds a symbol there is none of (yet).
    bool evaluate(std::string_view expression, int64_t& out) const;
    bool symbol(const std::string& name, int64_t& out) const;
    [[noreturn]] void fail(const Source& where, const std::string& what) const;

    std::string m_root;
    HoennGame m_game;
    mutable std::unordered_map<std::string, int64_t> m_constants;
    mutable std::unordered_map<std::string, std::string> m_expressions;
    mutable std::unordered_map<std::string, std::map<int64_t, std::string>> m_names;
    std::unordered_map<std::string, int64_t> m_symbols;     //  .set, .equiv
    std::unordered_map<std::string, uint32_t> m_labels;
    std::vector<std::pair<uint32_t, std::string>> m_label_list;
    std::unordered_map<std::string, uint32_t> m_externals;
    std::vector<std::string> m_external_names;
    std::unordered_map<std::string, Macro> m_macros;
    std::vector<uint8_t> m_memory;
    std::vector<Fixup> m_fixups;
    std::vector<std::string> m_commands;
    std::vector<std::string> m_specials;
};



}
}
#endif
