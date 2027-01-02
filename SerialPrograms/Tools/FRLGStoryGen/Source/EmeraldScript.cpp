/*  FRLG Story Generator: the event scripts of pokeemerald and pokeruby
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include "EmeraldScript.h"
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

constexpr uint8_t END_OF_STRING = 0xFF;     //  EOS of the game's character set
constexpr int MAX_DEPTH = 40;

bool is_word(char c){
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '.' || c == '$';
}

std::string_view trim(std::string_view s){
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())) != 0){
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())) != 0){
        s.remove_suffix(1);
    }
    return s;
}

std::string_view first_word(std::string_view s){
    size_t n = 0;
    while (n < s.size() && is_word(s[n])){
        n++;
    }
    return s.substr(0, n);
}

std::vector<std::string> split_lines(const std::string& text){
    std::vector<std::string> out;
    size_t at = 0;
    while (at < text.size()){
        size_t end = text.find('\n', at);
        if (end == std::string::npos){
            end = text.size();
        }
        size_t stop = end;
        if (stop > at && text[stop - 1] == '\r'){
            stop--;
        }
        out.emplace_back(text.substr(at, stop - at));
        at = end + 1;
    }
    return out;
}

//  The text without its comments; the lines stay the same lines. `at_sign`:
//  "@" starts a comment too (the assembler's own).
std::string without_comments(const std::string& text, bool at_sign){
    std::string out;
    out.reserve(text.size());
    bool quoted = false;
    for (size_t i = 0; i < text.size(); i++){
        char c = text[i];
        char next = i + 1 < text.size() ? text[i + 1] : '\0';
        if (quoted){
            out += c;
            if (c == '\\' && next != '\0'){
                out += next;
                i++;
            }else if (c == '"' || c == '\n'){
                quoted = false;
            }
            continue;
        }
        if (c == '/' && next == '*'){
            i += 2;
            while (i < text.size() && !(text[i] == '*' && i + 1 < text.size() && text[i + 1] == '/')){
                if (text[i] == '\n'){
                    out += '\n';
                }
                i++;
            }
            i++;
            out += ' ';
            continue;
        }
        if ((c == '/' && next == '/') || (at_sign && c == '@')){
            while (i < text.size() && text[i] != '\n'){
                i++;
            }
            if (i < text.size()){
                out += '\n';
            }
            continue;
        }
        quoted = c == '"';
        out += c;
    }
    return out;
}

//  #if and its friends, for the retail game: BUGFIX, UBFIX and MODERN are not
//  defined (include/config.h). Other directives are kept for the caller.
class Conditions{
public:
    explicit Conditions(HoennGame game) : m_game(game) {}

    //  true when the line is one of these directives.
    bool directive(std::string_view line){
        line = trim(line);
        if (line.empty() || line[0] != '#'){
            return false;
        }
        std::string_view rest = trim(line.substr(1));
        std::string_view word = first_word(rest);
        std::string_view name = trim(rest.substr(word.size()));
        if (word == "ifdef" || word == "if"){
            m_stack.push_back({defined(name), active()});
        }else if (word == "ifndef"){
            m_stack.push_back({!defined(name), active()});
        }else if (word == "else" || word == "elif"){
            if (!m_stack.empty()){
                m_stack.back().first = (word == "else" || (m_game != HoennGame::EMERALD && defined(name))) && !m_stack.back().first;
            }
        }else if (word == "endif"){
            if (!m_stack.empty()){
                m_stack.pop_back();
            }
        }else{
            return false;
        }
        return true;
    }
    bool active() const{
        return m_stack.empty() || (m_stack.back().first && m_stack.back().second);
    }

private:
    //  What the build defines (Makefile of pokeruby: -D RUBY -D ENGLISH).
    bool defined(std::string_view name) const{
        if (name.substr(0, 8) == "defined(" && name.back() == ')'){
            name = name.substr(8, name.size() - 9);
        }
        return name == "ENGLISH" || (m_game == HoennGame::RUBY && name == "RUBY") ||
            (m_game == HoennGame::SAPPHIRE && name == "SAPPHIRE");
    }

    HoennGame m_game;
    std::vector<std::pair<bool, bool>> m_stack;
};

//  Splits "a, b + 1, (c, d)" at its commas.
std::vector<std::string_view> split_commas(std::string_view s){
    std::vector<std::string_view> out;
    s = trim(s);
    if (s.empty()){
        return out;
    }
    int depth = 0;
    bool quoted = false;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); i++){
        char c = s[i];
        if (quoted){
            if (c == '\\'){
                i++;
            }else if (c == '"'){
                quoted = false;
            }
        }else if (c == '"'){
            quoted = true;
        }else if (c == '('){
            depth++;
        }else if (c == ')'){
            depth--;
        }else if (c == ',' && depth == 0){
            out.emplace_back(trim(s.substr(start, i - start)));
            start = i + 1;
        }
    }
    out.emplace_back(trim(s.substr(start)));
    return out;
}

//  The arguments of a macro: commas, and blanks between two operands
//  ("script_cmd_table_entry SCR_OP_NOP ScrCmd_nop").
std::vector<std::string_view> split_arguments(std::string_view s){
    std::vector<std::string_view> out;
    for (std::string_view part : split_commas(s)){
        int depth = 0;
        size_t start = 0;
        for (size_t i = 0; i < part.size(); i++){
            char c = part[i];
            if (c == '"'){
                i = part.size();
                break;
            }
            depth += c == '(' ? 1 : c == ')' ? -1 : 0;
            if (depth != 0 || (c != ' ' && c != '\t') || i == start){
                continue;
            }
            size_t next = i;
            while (next < part.size() && (part[next] == ' ' || part[next] == '\t')){
                next++;
            }
            if (next < part.size() && (is_word(part[i - 1]) || part[i - 1] == ')') && (is_word(part[next]) || part[next] == '(')){
                out.emplace_back(part.substr(start, i - start));
                start = next;
            }
            i = next - 1;
        }
        out.emplace_back(part.substr(start));
    }
    return out;
}


//  The expressions of the assembler and of the headers, with C's precedence.
template <typename Lookup>
class Expression{
public:
    Expression(std::string_view text, const Lookup& lookup) : m_text(text), m_lookup(lookup) {}

    bool run(int64_t& out){
        out = binary(0);
        skip();
        return m_ok && m_at == m_text.size();
    }

private:
    void skip(){
        while (m_at < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_at])) != 0){
            m_at++;
        }
    }
    //  The operator here and its level (1 = ||), or 0.
    int peek(int& length, int& kind) const{
        static const struct{ const char* text; int level; } TABLE[] = {
            {"||", 1}, {"&&", 2}, {"==", 6}, {"!=", 6}, {"<>", 6}, {"<=", 7}, {">=", 7}, {"<<", 8}, {">>", 8},
            {"|", 3}, {"^", 4}, {"&", 5}, {"<", 7}, {">", 7}, {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10}, {"%", 10},
        };
        kind = 0;
        for (const auto& op : TABLE){
            std::string_view text = op.text;
            if (m_text.substr(m_at, text.size()) == text){
                length = static_cast<int>(text.size());
                return op.level;
            }
            kind++;
        }
        return 0;
    }
    int64_t binary(int level){
        int64_t a = unary();
        while (m_ok){
            skip();
            int length = 0, kind = 0;
            int found = peek(length, kind);
            if (found == 0 || found <= level){
                break;
            }
            m_at += static_cast<size_t>(length);
            int64_t b = binary(found);
            switch (kind){
            case 0: a = a != 0 || b != 0; break;
            case 1: a = a != 0 && b != 0; break;
            case 2: a = a == b; break;
            case 3:
            case 4: a = a != b; break;
            case 5: a = a <= b; break;
            case 6: a = a >= b; break;
            case 7: a = b >= 0 && b < 63 ? static_cast<int64_t>(static_cast<uint64_t>(a) << b) : 0; break;
            case 8: a = b >= 0 && b < 63 ? a >> b : 0; break;
            case 9: a = a | b; break;
            case 10: a = a ^ b; break;
            case 11: a = a & b; break;
            case 12: a = a < b; break;
            case 13: a = a > b; break;
            case 14: a = a + b; break;
            case 15: a = a - b; break;
            case 16: a = a * b; break;
            case 17:
            case 18:
                if (b == 0){
                    m_ok = false;
                    return 0;
                }
                a = kind == 17 ? a / b : a % b;
                break;
            default: m_ok = false; break;
            }
        }
        return a;
    }
    int64_t unary(){
        skip();
        if (m_at >= m_text.size()){
            m_ok = false;
            return 0;
        }
        char c = m_text[m_at];
        if (c == '-' || c == '+' || c == '~' || c == '!'){
            m_at++;
            int64_t x = unary();
            return c == '-' ? -x : c == '~' ? ~x : c == '!' ? static_cast<int64_t>(x == 0) : x;
        }
        if (c == '('){
            m_at++;
            int64_t x = binary(0);
            skip();
            if (m_at >= m_text.size() || m_text[m_at] != ')'){
                m_ok = false;
                return 0;
            }
            m_at++;
            return x;
        }
        std::string_view word = first_word(m_text.substr(m_at));
        if (word.empty()){
            m_ok = false;
            return 0;
        }
        m_at += word.size();
        if (std::isdigit(static_cast<unsigned char>(word[0])) != 0){
            std::string text(word);
            while (!text.empty() && (text.back() == 'u' || text.back() == 'U' || text.back() == 'L')){
                text.pop_back();
            }
            char* end = nullptr;
            bool bits = text.size() > 2 && (text[1] == 'b' || text[1] == 'B');
            int64_t x = bits ? std::strtoll(text.c_str() + 2, &end, 2) : std::strtoll(text.c_str(), &end, 0);
            if (end == nullptr || *end != '\0'){
                m_ok = false;
            }
            return x;
        }
        int64_t x = 0;
        if ((word == "MAP_GROUP" || word == "MAP_NUM") && m_at < m_text.size() && m_text[m_at] == '('){
            x = unary();        //  include/constants/maps.h
            return word == "MAP_GROUP" ? x >> 8 : x & 0xFF;
        }
        if (word == "ITEM_TO_BERRY" && m_at < m_text.size() && m_text[m_at] == '('){
            int64_t item = unary();         //  include/constants/items.h
            m_ok = m_ok && m_lookup("FIRST_BERRY_INDEX", x);
            return item - x + 1;
        }
        if (!m_lookup(std::string(word), x)){
            m_ok = false;
        }
        return x;
    }

private:
    std::string_view m_text;
    const Lookup& m_lookup;
    size_t m_at = 0;
    bool m_ok = true;
};

template <typename Lookup>
bool evaluate_with(std::string_view text, const Lookup& lookup, int64_t& out){
    return Expression<Lookup>(text, lookup).run(out);
}


struct Operands{
    const char* command;
    const char* operands;
};

//  What each command of src/scrcmd.c reads after its opcode.
const Operands OPERANDS[] = {
    {"NOP", ""}, {"NOP1", ""}, {"END", ""}, {"RETURN", ""}, {"CALL", "w"}, {"GOTO", "w"}, {"GOTO_IF", "bw"}, {"CALL_IF", "bw"},
    {"GOTO_STD", "b"}, {"CALL_STD", "b"}, {"GOTO_STD_IF", "bb"}, {"CALL_STD_IF", "bb"}, {"RETURNRAM", ""}, {"ENDRAM", ""},
    {"SETMYSTERYEVENTSTATUS", "b"}, {"LOAD_WORD", "bw"}, {"LOAD_BYTE", "bb"}, {"SETPTR", "bw"}, {"LOADBYTEFROMPTR", "bw"},
    {"SETPTRBYTE", "bw"}, {"COPYLOCAL", "bb"}, {"COPYBYTE", "ww"}, {"SETVAR", "hh"}, {"ADDVAR", "hh"}, {"SUBVAR", "hh"},
    {"COPYVAR", "hh"}, {"SETORCOPYVAR", "hh"}, {"COMPARE_LOCAL_TO_LOCAL", "bb"}, {"COMPARE_LOCAL_TO_VALUE", "bb"},
    {"COMPARE_LOCAL_TO_PTR", "bw"}, {"COMPARE_PTR_TO_LOCAL", "wb"}, {"COMPARE_PTR_TO_VALUE", "wb"}, {"COMPARE_PTR_TO_PTR", "ww"},
    {"COMPARE_VAR_TO_VALUE", "hh"}, {"COMPARE_VAR_TO_VAR", "hh"}, {"CALLNATIVE", "w"}, {"GOTONATIVE", "w"}, {"SPECIAL", "h"},
    {"SPECIALVAR", "hh"}, {"WAITSTATE", ""}, {"DELAY", "h"}, {"SETFLAG", "h"}, {"CLEARFLAG", "h"}, {"CHECKFLAG", "h"},
    {"INITCLOCK", "hh"}, {"DOTIMEBASEDEVENTS", ""}, {"GETTIME", ""}, {"PLAYSE", "h"}, {"WAITSE", ""}, {"PLAYFANFARE", "h"},
    {"WAITFANFARE", ""}, {"PLAYBGM", "hb"}, {"SAVEBGM", "h"}, {"FADEDEFAULTBGM", ""}, {"FADENEWBGM", "h"}, {"FADEOUTBGM", "b"},
    {"FADEINBGM", "b"}, {"WARP", "bbbhh"}, {"WARPSILENT", "bbbhh"}, {"WARPDOOR", "bbbhh"}, {"WARPHOLE", "bb"},
    {"WARPTELEPORT", "bbbhh"}, {"SETWARP", "bbbhh"}, {"SETDYNAMICWARP", "bbbhh"}, {"SETDIVEWARP", "bbbhh"}, {"SETHOLEWARP", "bbbhh"},
    {"GETPLAYERXY", "hh"}, {"GETPARTYSIZE", ""}, {"ADDITEM", "hh"}, {"REMOVEITEM", "hh"}, {"CHECKITEMSPACE", "hh"}, {"CHECKITEM", "hh"},
    {"CHECKITEMTYPE", "h"}, {"ADDPCITEM", "hh"}, {"CHECKPCITEM", "hh"}, {"ADDDECORATION", "h"}, {"REMOVEDECORATION", "h"},
    {"CHECKDECOR", "h"}, {"CHECKDECORSPACE", "h"}, {"APPLYMOVEMENT", "hw"}, {"APPLYMOVEMENTAT", "hwbb"}, {"WAITMOVEMENT", "h"},
    {"WAITMOVEMENTAT", "hbb"}, {"REMOVEOBJECT", "h"}, {"REMOVEOBJECTAT", "hbb"}, {"ADDOBJECT", "h"}, {"ADDOBJECTAT", "hbb"},
    {"SETOBJECTXY", "hhh"}, {"SHOWOBJECTAT", "hbb"}, {"HIDEOBJECTAT", "hbb"}, {"FACEPLAYER", ""}, {"TURNOBJECT", "hb"},
    {"TRAINERBATTLE", "T"}, {"DOTRAINERBATTLE", ""}, {"GOTOPOSTBATTLESCRIPT", ""}, {"GOTOBEATENSCRIPT", ""}, {"CHECKTRAINERFLAG", "h"},
    {"SETTRAINERFLAG", "h"}, {"CLEARTRAINERFLAG", "h"}, {"SETOBJECTXYPERM", "hhh"}, {"COPYOBJECTXYTOPERM", "h"},
    {"SETOBJECTMOVEMENTTYPE", "hb"}, {"WAITMESSAGE", ""}, {"MESSAGE", "w"}, {"CLOSEMESSAGE", ""}, {"LOCKALL", ""}, {"LOCK", ""},
    {"RELEASEALL", ""}, {"RELEASE", ""}, {"WAITBUTTONPRESS", ""}, {"YESNOBOX", "bb"}, {"MULTICHOICE", "bbbb"},
    {"MULTICHOICEDEFAULT", "bbbbb"}, {"MULTICHOICEGRID", "bbbbb"}, {"DRAWBOX", "bbbb"}, {"ERASEBOX", "bbbb"}, {"DRAWBOXTEXT", "bbbb"},
    {"SHOWMONPIC", "hbb"}, {"HIDEMONPIC", ""}, {"SHOWCONTESTPAINTING", "b"}, {"BRAILLEMESSAGE", "w"}, {"GIVEMON", "hbhwwb"},
    {"GIVEEGG", "h"}, {"SETMONMOVE", "bbh"}, {"CHECKPARTYMOVE", "h"}, {"BUFFERSPECIESNAME", "bh"}, {"BUFFERLEADMONSPECIESNAME", "b"},
    {"BUFFERPARTYMONNICK", "bh"}, {"BUFFERITEMNAME", "bh"}, {"BUFFERDECORATIONNAME", "bh"}, {"BUFFERMOVENAME", "bh"},
    {"BUFFERNUMBERSTRING", "bh"}, {"BUFFERSTDSTRING", "bh"}, {"BUFFERSTRING", "bw"}, {"POKEMART", "w"}, {"POKEMARTDECORATION", "w"},
    {"POKEMARTDECORATION2", "w"}, {"PLAYSLOTMACHINE", "h"}, {"SETBERRYTREE", "bbb"}, {"CHOOSECONTESTMON", ""}, {"STARTCONTEST", ""},
    {"SHOWCONTESTRESULTS", ""}, {"CONTESTLINKTRANSFER", ""}, {"RANDOM", "h"}, {"ADDMONEY", "wb"}, {"REMOVEMONEY", "wb"},
    {"CHECKMONEY", "wb"}, {"SHOWMONEYBOX", "bbb"}, {"HIDEMONEYBOX", "bb"}, {"UPDATEMONEYBOX", "bbb"}, {"GETPOKENEWSACTIVE", "h"},
    {"FADESCREEN", "b"}, {"FADESCREENSPEED", "bb"}, {"SETFLASHLEVEL", "h"}, {"ANIMATEFLASH", "b"}, {"MESSAGEAUTOSCROLL", "w"},
    {"DOFIELDEFFECT", "h"}, {"SETFIELDEFFECTARGUMENT", "bh"}, {"WAITFIELDEFFECT", "h"}, {"SETRESPAWN", "h"}, {"CHECKPLAYERGENDER", ""},
    {"PLAYMONCRY", "hh"}, {"SETMETATILE", "hhhh"}, {"RESETWEATHER", ""}, {"SETWEATHER", "h"}, {"DOWEATHER", ""},
    {"SETSTEPCALLBACK", "b"}, {"SETMAPLAYOUTINDEX", "h"}, {"SETOBJECTSUBPRIORITY", "hbbb"}, {"RESETOBJECTSUBPRIORITY", "hbb"},
    {"CREATEVOBJECT", "bbhhbb"}, {"TURNVOBJECT", "bb"}, {"OPENDOOR", "hh"}, {"CLOSEDOOR", "hh"}, {"WAITDOORANIM", ""},
    {"SETDOOROPEN", "hh"}, {"SETDOORCLOSED", "hh"}, {"ADDELEVMENUITEM", "bhhh"}, {"SHOWELEVMENU", ""}, {"CHECKCOINS", "h"},
    {"ADDCOINS", "h"}, {"REMOVECOINS", "h"}, {"SETWILDBATTLE", "hbh"}, {"DOWILDBATTLE", ""}, {"SETVADDRESS", "w"}, {"VGOTO", "w"},
    {"VCALL", "w"}, {"VGOTO_IF", "bw"}, {"VCALL_IF", "bw"}, {"VMESSAGE", "w"}, {"VBUFFERMESSAGE", "w"}, {"VBUFFERSTRING", "bw"},
    {"SHOWCOINSBOX", "bb"}, {"HIDECOINSBOX", "bb"}, {"UPDATECOINSBOX", "bb"}, {"INCREMENTGAMESTAT", "b"}, {"SETESCAPEWARP", "bbbhh"},
    {"WAITMONCRY", ""}, {"BUFFERBOXNAME", "bh"}, {"TEXTCOLOR", ""}, {"LOADHELP", ""}, {"UNLOADHELP", ""}, {"SIGNMSG", ""},
    {"NORMALMSG", ""}, {"COMPAREHIDDENVAR", ""}, {"SETMODERNFATEFULENCOUNTER", "h"}, {"CHECKMODERNFATEFULENCOUNTER", "h"},
    {"TRYWONDERCARDSCRIPT", ""}, {"SETWORLDMAPFLAG", ""}, {"WARPSPINENTER", "bbbhh"}, {"SETMONMETLOCATION", "hb"},
    {"MOVEROTATINGTILEOBJECTS", "h"}, {"TURNROTATINGTILEOBJECTS", ""}, {"INITROTATINGTILEPUZZLE", "h"}, {"FREEROTATINGTILEPUZZLE", ""},
    {"WARPMOSSDEEPGYM", "bbbhh"}, {"SELECTAPPROACHINGTRAINER", ""}, {"LOCKFORTRAINER", ""}, {"CLOSEBRAILLEMESSAGE", ""},
    {"MESSAGEINSTANT", "w"}, {"FADESCREENSWAPBUFFERS", "b"}, {"BUFFERTRAINERCLASSNAME", "bh"}, {"BUFFERTRAINERNAME", "bh"},
    {"POKENAVCALL", "w"}, {"WARPWHITEFADE", "bbbhh"}, {"BUFFERCONTESTNAME", "bh"}, {"BUFFERITEMNAMEPLURAL", "bhh"},
};

//  The commands with another name in pokeruby (ScrCmd_*, data/script_cmd_table.inc)
//  that read the same operands and do the same. What the two do not do alike is
//  where the command is played (EmeraldWorld_Script.cpp).
const std::pair<const char*, const char*> RUBY_COMMANDS[] = {
    {"GOTOSTD", "GOTO_STD"}, {"CALLSTD", "CALL_STD"}, {"GOTOSTD_IF", "GOTO_STD_IF"}, {"CALLSTD_IF", "CALL_STD_IF"},
    {"GOTORAM", "RETURNRAM"}, {"KILLSCRIPT", "ENDRAM"}, {"LOADWORD", "LOAD_WORD"}, {"LOADBYTE", "LOAD_BYTE"},
    {"WRITEBYTETOADDR", "SETPTR"}, {"LOADBYTEFROMADDR", "LOADBYTEFROMPTR"}, {"COMPARE_LOCAL_TO_ADDR", "COMPARE_LOCAL_TO_PTR"},
    {"COMPARE_ADDR_TO_LOCAL", "COMPARE_PTR_TO_LOCAL"}, {"COMPARE_ADDR_TO_VALUE", "COMPARE_PTR_TO_VALUE"},
    {"COMPARE_ADDR_TO_ADDR", "COMPARE_PTR_TO_PTR"}, {"APPLYMOVEMENT_AT", "APPLYMOVEMENTAT"}, {"WAITMOVEMENT_AT", "WAITMOVEMENTAT"},
    {"REMOVEOBJECT_AT", "REMOVEOBJECTAT"}, {"ADDOBJECT_AT", "ADDOBJECTAT"}, {"TRAINERBATTLEBEGIN", "DOTRAINERBATTLE"},
    {"MOVEOBJECTOFFSCREEN", "COPYOBJECTXYTOPERM"}, {"SHOWCONTESTWINNER", "SHOWCONTESTPAINTING"},
    {"GETPRICEREDUCTION", "GETPOKENEWSACTIVE"}, {"SETFLASHRADIUS", "SETFLASHLEVEL"}, {"SETOBJECTPRIORITY", "SETOBJECTSUBPRIORITY"},
    {"RESETOBJECTPRIORITY", "RESETOBJECTSUBPRIORITY"}, {"VLOADPTR", "VBUFFERMESSAGE"},
};

}


EmeraldScript::EmeraldScript(std::string root, HoennGame game) : m_root(std::move(root)), m_game(game){
    m_memory.reserve(4 << 20);
    read_constants();
    read_generated();
    if (ruby()){
        //  Its Makefile: --defsym RUBY=1 --defsym REVISION=0 ... (the English
        //  game; what REVISION changes in the scripts is two words of texts).
        m_symbols[m_game == HoennGame::RUBY ? "RUBY" : "SAPPHIRE"] = 1;
        m_symbols["ENGLISH"] = 1;
        for (const char* off : {"REVISION", "DEBUG", "DEBUG_FIX", "MODERN"}){
            m_symbols[off] = 0;
        }
    }
    assemble_file("data/event_scripts.s");
    for (const Fixup& fix : m_fixups){
        int64_t value = 0;
        if (!evaluate(fix.expression, value)){
            std::string_view word = trim(fix.expression);
            if (first_word(word) != word){
                fail(fix.where, "cannot work out \"" + fix.expression + "\"");
            }
            //  A function, text or RAM address of the C code.
            auto [it, added] = m_externals.emplace(std::string(word), static_cast<uint32_t>(m_external_names.size()));
            if (added){
                m_external_names.emplace_back(word);
            }
            value = SCRIPT_EXTERNAL_BASE + it->second * 4;
        }
        for (int i = 0; i < fix.bytes; i++){
            m_memory[fix.offset + static_cast<uint32_t>(i)] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
        }
    }
    m_fixups.clear();
    for (const auto& [name, at] : m_labels){
        m_label_list.emplace_back(at, name);
    }
    std::sort(m_label_list.begin(), m_label_list.end());

    auto numbered = [this](const std::string& prefix, const std::string& without){
        std::vector<std::string> out;
        for (const auto& [name, value] : m_symbols){
            if (name.compare(0, prefix.size(), prefix) != 0 || (!without.empty() && name.compare(0, without.size(), without) == 0)){
                continue;
            }
            size_t index = static_cast<size_t>(value);
            if (out.size() <= index){
                out.resize(index + 1);
            }
            out[index] = name.substr(prefix.size());
        }
        return out;
    };
    m_commands = numbered("SCR_OP_", "");
    m_specials = numbered("SPECIAL_", "SPECIAL_WAITSTATE_");
    if (ruby()){
        read_ruby_names();
    }
    for (const std::string& command : m_commands){
        if (operands(command) == nullptr){
            throw std::runtime_error("The replay check does not know the script command " + command);
        }
    }
}

//  pokeruby has no SCR_OP_* and no list of its own for them: gScriptCmdTable is
//  a row of functions, ScrCmd_nop first.
void EmeraldScript::read_ruby_names(){
    m_commands.clear();
    for (uint32_t at = address("gScriptCmdTable"); at < address("gScriptCmdTableEnd"); at += 4){
        std::string name = external_name(read32(at));
        if (name.compare(0, 7, "ScrCmd_") != 0){
            throw std::runtime_error("gScriptCmdTable of pokeruby holds " + name);
        }
        name = name.substr(7);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c){ return static_cast<char>(std::toupper(c)); });
        for (const auto& [here, emerald] : RUBY_COMMANDS){
            if (name == here){
                name = emerald;
                break;
            }
        }
        m_commands.push_back(std::move(name));
    }
}

void EmeraldScript::fail(const Source& where, const std::string& what) const{
    throw std::runtime_error(where.file + ":" + std::to_string(where.line) + ": " + what);
}


//  Constants

void EmeraldScript::add_constant(const std::string& name, int64_t value){
    m_constants.emplace(name, value);
}
void EmeraldScript::add_expression(const std::string& name, std::string expression){
    m_expressions.emplace(name, std::move(expression));     //  the first one wins
}

void EmeraldScript::read_header(const std::string& text){
    std::vector<std::string> lines = split_lines(without_comments(text, false));
    Conditions conditions(m_game);
    std::string code;
    for (size_t i = 0; i < lines.size(); i++){
        std::string line = lines[i];
        while (!line.empty() && line.back() == '\\' && i + 1 < lines.size()){
            line.pop_back();
            line += lines[++i];
        }
        if (conditions.directive(line) || !conditions.active()){
            continue;
        }
        std::string_view view = trim(line);
        if (view.empty() || view[0] != '#'){
            code += line;
            code += '\n';
            continue;
        }
        view = trim(view.substr(1));
        if (first_word(view) != "define"){
            continue;
        }
        view = trim(view.substr(6));
        std::string_view name = first_word(view);
        std::string_view rest = view.substr(name.size());
        if (!rest.empty() && rest[0] == '('){
            continue;       //  a macro with parameters
        }
        add_expression(std::string(name), std::string(trim(rest)));
    }
    //  enum NAME { A, B = 3, C };
    for (size_t at = code.find("enum"); at != std::string::npos; at = code.find("enum", at + 4)){
        if ((at > 0 && is_word(code[at - 1])) || (at + 4 < code.size() && is_word(code[at + 4]))){
            continue;
        }
        size_t open = code.find_first_of("{;", at);
        if (open == std::string::npos || code[open] != '{'){
            continue;
        }
        size_t close = code.find('}', open);
        if (close == std::string::npos){
            break;
        }
        std::string base = "0";
        int64_t next = 0;
        for (std::string_view part : split_commas(std::string_view(code).substr(open + 1, close - open - 1))){
            if (part.empty()){
                continue;
            }
            std::string_view name = first_word(part);
            std::string_view rest = trim(part.substr(name.size()));
            if (!rest.empty() && rest[0] == '='){
                base = std::string(trim(rest.substr(1)));
                next = 0;
            }
            add_expression(std::string(name), "(" + base + ")+" + std::to_string(next));
            next++;
        }
        at = close;
    }
}

void EmeraldScript::read_constants(){
    std::vector<std::string> paths;
    for (const auto& entry : std::filesystem::directory_iterator(m_root + "/include/constants")){
        if (entry.path().extension() == ".h"){
            paths.emplace_back(entry.path().generic_string());
        }
    }
    std::sort(paths.begin(), paths.end());
    for (const std::string& path : paths){
        read_header(read_file(path));
    }
}

//  What the game's build makes itself from the json files (tools/mapjson,
//  tools/jsonproc): MAP_*, LOCALID_*, LAYOUT_*, HEAL_LOCATION_*.
void EmeraldScript::read_generated(){
    Json groups = Json::parse(read_file(m_root + "/data/maps/map_groups.json"));
    int64_t group = 0;
    for (const Json& key : groups.get("group_order")->items()){
        int64_t num = 0;
        for (const Json& folder : groups.get(key.as_string())->items()){
            Json map = Json::parse(read_file(m_root + "/data/maps/" + folder.as_string() + "/map.json"));
            add_constant(map.get("id")->as_string(), (group << 8) | num);
            num++;
            const Json* objects = map.get("object_events");
            if (objects == nullptr || !objects->is_array()){
                continue;
            }
            int64_t local = 0;
            for (const Json& object : objects->items()){
                local++;
                const Json* id = object.get("local_id");
                if (id != nullptr && id->is_string()){
                    add_constant(id->as_string(), local);
                }
            }
        }
        group++;
    }
    Json layouts = Json::parse(read_file(m_root + "/data/layouts/layouts.json"));
    int64_t index = 0;
    for (const Json& layout : layouts.get("layouts")->items()){
        index++;
        const Json* id = layout.get("id");
        if (id != nullptr && id->is_string()){
            add_constant(id->as_string(), index);
        }
    }
    Json heal = Json::parse(read_file(m_root + "/src/data/heal_locations.json"));
    add_constant("HEAL_LOCATION_NONE", 0);
    index = 0;
    for (const Json& place : heal.get("heal_locations")->items()){
        add_constant(place.get("id")->as_string(), ++index);
    }
    //  constants/tms_hms.inc makes ITEM_TM_FOCUS_PUNCH = ITEM_TM01, ... from
    //  the lists FOREACH_TM(F) and FOREACH_HM(F).
    //  (pokeruby writes them out: ITEM_TM01_FOCUS_PUNCH, ITEM_HM01_CUT.)
    if (ruby()){
        return;
    }
    std::string moves = read_file(m_root + "/include/constants/tms_hms.h");
    for (const std::string kind : {"TM", "HM"}){
        size_t at = moves.find("#define FOREACH_" + kind + "(F)");
        size_t end = moves.find("\n\n", at);
        index = constant("ITEM_" + kind + "01");
        for (at = moves.find(" F(", at); at < end; at = moves.find(" F(", at + 1)){
            size_t close = moves.find(')', at);
            add_constant("ITEM_" + kind + "_" + moves.substr(at + 3, close - at - 3), index++);
        }
    }
}

bool EmeraldScript::symbol(const std::string& name, int64_t& out) const{
    if (name == "."){
        out = SCRIPT_MEMORY_BASE + static_cast<int64_t>(m_memory.size());
        return true;
    }
    auto it = m_symbols.find(name);
    if (it != m_symbols.end()){
        out = it->second;
        return true;
    }
    it = m_constants.find(name);
    if (it != m_constants.end()){
        out = it->second;
        return true;
    }
    auto expression = m_expressions.find(name);
    if (expression != m_expressions.end()){
        //  Taken out while it is worked out, so a loop ends.
        std::string text = std::move(expression->second);
        m_expressions.erase(expression);
        if (evaluate(text, out)){
            m_constants.emplace(name, out);
            return true;
        }
        return false;
    }
    auto label = m_labels.find(name);
    if (label != m_labels.end()){
        out = label->second;
        return true;
    }
    return false;
}

bool EmeraldScript::evaluate(std::string_view expression, int64_t& out) const{
    auto lookup = [this](const std::string& name, int64_t& value){
        return symbol(name, value);
    };
    return evaluate_with(expression, lookup, out);
}

bool EmeraldScript::has_constant(const std::string& name) const{
    int64_t value = 0;
    return symbol(name, value);
}
int64_t EmeraldScript::constant(const std::string& name) const{
    int64_t value = 0;
    if (!symbol(name, value)){
        throw std::runtime_error("The decompilation has no constant " + name);
    }
    return value;
}

std::string EmeraldScript::name_of(const std::string& prefix, int64_t value) const{
    auto it = m_names.find(prefix);
    if (it == m_names.end()){
        std::vector<std::string> names;
        for (const auto& item : m_expressions){
            if (item.first.compare(0, prefix.size(), prefix) == 0){
                names.push_back(item.first);
            }
        }
        for (const auto& item : m_constants){
            if (item.first.compare(0, prefix.size(), prefix) == 0){
                names.push_back(item.first);
            }
        }
        //  (ITEM_EFFECT_* of include/constants/item_effects.h are no items,
        //  nor is ITEM_NAME_LENGTH.)
        //  Nor are the kinds of trainers and battles opponents.
        names.erase(std::remove_if(names.begin(), names.end(), [](const std::string& name){
            for (const char* other : {
                "ITEM_EFFECT_", "TRAINER_BACK_PIC_", "TRAINER_BATTLE_", "TRAINER_CLASS_", "TRAINER_ENCOUNTER_",
                "TRAINER_FLAGS_", "TRAINER_HILL_", "TRAINER_PIC_", "TRAINER_RECORD_", "TRAINER_TYPE_",
            }){
                if (name.rfind(other, 0) == 0){
                    return true;
                }
            }
            return name == "ITEM_NAME_LENGTH" || name == "TRAINER_ID_LENGTH" || name == "TRAINER_NAME_LENGTH";
        }), names.end());
        std::sort(names.begin(), names.end());
        auto borders = [](const std::string& name){
            return name.find("_START") != std::string::npos || name.find("_END") != std::string::npos ||
                name.find("COUNT") != std::string::npos || name.find("UNUSED") != std::string::npos;
        };
        std::map<int64_t, std::string> list;
        for (const std::string& name : names){
            int64_t x = 0;
            if (!symbol(name, x)){
                continue;
            }
            auto [slot, added] = list.emplace(x, name);
            if (!added && borders(slot->second) && !borders(name)){
                slot->second = name;
            }
        }
        it = m_names.emplace(prefix, std::move(list)).first;
    }
    auto found = it->second.find(value);
    return found != it->second.end() ? found->second : prefix + std::to_string(value);
}


//  The assembler

std::string EmeraldScript::load(const std::string& path) const{
    std::string text = without_comments(read_file(m_root + "/" + path), true);
    std::string out;
    out.reserve(text.size());
    Conditions conditions(m_game);
    for (const std::string& line : split_lines(text)){
        if (!conditions.directive(line) && conditions.active() && !(trim(line).substr(0, 1) == "#")){
            out += line;
        }
        out += '\n';
    }
    return out;
}

void EmeraldScript::assemble_file(const std::string& path){
    assemble(split_lines(load(path)), path, 0);
}

void EmeraldScript::assemble(const std::vector<std::string>& lines, const std::string& file, int depth){
    struct Condition{
        bool active;
        bool taken;
        bool outer;
    };
    std::vector<Condition> conditions;
    //  A label that comes later (or NO_MUSIC, which pokeruby defines nowhere)
    //  is not 0 and equals nothing.
    auto later = [this](const std::string& name, int64_t& x){
        if (!symbol(name, x)){
            x = 0x7F000000 + static_cast<int64_t>(name.size());
        }
        return true;
    };
    Source where{file, 0};
    if (depth > MAX_DEPTH){
        fail(where, "macros that never end");
    }
    for (size_t i = 0; i < lines.size(); i++){
        std::string_view line = trim(lines[i]);
        if (line.empty()){
            continue;
        }
        where.line = static_cast<int>(i) + 1;
        std::string_view word = first_word(line);
        bool active = conditions.empty() || conditions.back().active;
        if (word.size() > 2 && word.substr(0, 3) == ".if"){
            bool yes = false;
            if (active){
                std::string_view rest = trim(line.substr(word.size()));
                if (word == ".if"){
                    int64_t value = 0;
                    if (!evaluate_with(rest, later, value)){
                        fail(where, "cannot work out .if " + std::string(rest));
                    }
                    yes = value != 0;
                }else if (word == ".ifb" || word == ".ifnb"){
                    yes = rest.empty() == (word == ".ifb");
                }else if (word == ".ifdef" || word == ".ifndef"){
                    int64_t value = 0;
                    std::string name(first_word(rest));
                    yes = (symbol(name, value) || m_macros.count(name) != 0) == (word == ".ifdef");
                }else{
                    fail(where, "unknown directive " + std::string(word));
                }
            }
            conditions.push_back({yes, yes, active});
            continue;
        }
        if (word == ".elseif" || word == ".else"){
            if (conditions.empty()){
                fail(where, std::string(word) + " without .if");
            }
            Condition& condition = conditions.back();
            bool yes = condition.outer && !condition.taken;
            if (yes && word == ".elseif"){
                int64_t value = 0;
                if (!evaluate_with(line.substr(word.size()), later, value)){
                    fail(where, "cannot work out " + std::string(line));
                }
                yes = value != 0;
            }
            condition.active = yes;
            condition.taken = condition.taken || yes;
            continue;
        }
        if (word == ".endif" || word == ".endc"){
            if (conditions.empty()){
                fail(where, ".endif without .if");
            }
            conditions.pop_back();
            continue;
        }
        if (!active){
            continue;
        }
        if (word != ".macro"){
            statement(line, where, depth);
            continue;
        }
        Macro macro;
        std::string_view rest = trim(line.substr(word.size()));
        macro.name = std::string(first_word(rest));
        for (std::string_view part : split_arguments(rest.substr(macro.name.size()))){
            Macro::Parameter parameter;
            parameter.name = std::string(first_word(part));
            std::string_view tail = trim(part.substr(parameter.name.size()));
            if (tail == ":req"){
                parameter.required = true;
            }else if (!tail.empty() && tail[0] == '='){
                parameter.fallback = std::string(trim(tail.substr(1)));
            }else if (!tail.empty()){
                fail(where, "macro parameter " + std::string(part));
            }
            macro.parameters.push_back(std::move(parameter));
        }
        int level = 1;
        for (i++; i < lines.size(); i++){
            std::string_view inner = first_word(trim(lines[i]));
            level += inner == ".macro" ? 1 : inner == ".endm" ? -1 : 0;
            if (level == 0){
                break;
            }
            macro.body.push_back(lines[i]);
        }
        if (level != 0){
            fail(where, "no .endm for " + macro.name);
        }
        std::string name = macro.name;
        m_macros[name] = std::move(macro);
    }
    if (!conditions.empty()){
        fail(where, "no .endif");
    }
}

void EmeraldScript::statement(std::string_view line, const Source& where, int depth){
    std::string_view word = first_word(line);
    while (!word.empty() && word.size() < line.size() && line[word.size()] == ':'){
        std::string name(word);
        if (!m_labels.emplace(name, SCRIPT_MEMORY_BASE + static_cast<uint32_t>(m_memory.size())).second){
            fail(where, "a second label " + name);
        }
        line = line.substr(word.size());
        while (!line.empty() && line[0] == ':'){
            line.remove_prefix(1);
        }
        line = trim(line);
        word = first_word(line);
    }
    if (line.empty()){
        return;
    }
    if (word.empty()){
        fail(where, "not understood: " + std::string(line));
    }
    std::string_view rest = trim(line.substr(word.size()));
    auto set = [&](std::string_view name, std::string_view expression){
        int64_t value = 0;
        if (evaluate(expression, value)){
            m_symbols[std::string(name)] = value;
        }else{
            m_expressions[std::string(name)] = std::string(trim(expression));   //  what it needs comes later
        }
    };
    if (rest.size() > 1 && rest[0] == '=' && rest[1] != '='){
        set(word, rest.substr(1));
        return;
    }
    if (word[0] != '.'){
        auto it = m_macros.find(std::string(word));
        if (it == m_macros.end()){
            fail(where, "unknown command " + std::string(word));
        }
        expand(it->second, rest, where, depth);
        return;
    }
    if (word == ".byte"){
        data(rest, 1, where);
    }else if (word == ".2byte" || word == ".hword"){
        data(rest, 2, where);
    }else if (word == ".4byte" || word == ".word"){
        data(rest, 4, where);
    }else if (word == ".set" || word == ".equiv" || word == ".equ"){
        size_t comma = rest.find(',');
        if (comma == std::string_view::npos){
            fail(where, "not understood: " + std::string(line));
        }
        set(trim(rest.substr(0, comma)), rest.substr(comma + 1));
    }else if (word == ".string" || word == ".braille" || word == ".ascii"){
        size_t open = rest.find('"');
        size_t close = rest.rfind('"');
        if (open == std::string_view::npos || close <= open){
            fail(where, "not understood: " + std::string(line));
        }
        std::string_view text = rest.substr(open + 1, close - open - 1);
        for (size_t i = 0; i < text.size(); i++){
            if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == '"'){
                continue;
            }
            m_memory.push_back(text[i] == '$' ? END_OF_STRING : static_cast<uint8_t>(text[i]));
        }
    }else if (word == ".space"){
        int64_t value = 0;
        if (!evaluate(split_commas(rest).at(0), value)){
            fail(where, "not understood: " + std::string(line));
        }
        m_memory.resize(m_memory.size() + static_cast<size_t>(value), 0);
    }else if (word == ".align"){
        int64_t value = 0;
        if (!evaluate(split_commas(rest).at(0), value)){
            fail(where, "not understood: " + std::string(line));
        }
        while (m_memory.size() % (static_cast<size_t>(1) << value) != 0){
            m_memory.push_back(0);
        }
    }else if (word == ".include"){
        size_t open = rest.find('"');
        size_t close = rest.rfind('"');
        if (open == std::string_view::npos || close <= open){
            fail(where, "not understood: " + std::string(line));
        }
        std::string path(rest.substr(open + 1, close - open - 1));
        if (path != "constants/tms_hms.inc"){       //  see read_generated()
            assemble_file(path);
        }
    }else if (word == ".purgem"){
        m_macros.erase(std::string(rest));
    }else if (word == ".error"){
        fail(where, std::string(rest));
    }else if (word != ".section" && word != ".global" && word != ".warning" && word != ".text"){
        fail(where, "unknown directive " + std::string(word));
    }
}

void EmeraldScript::expand(const Macro& macro, std::string_view arguments, const Source& where, int depth){
    size_t count = macro.parameters.size();
    std::vector<std::string> values(count);
    std::vector<char> given(count, 0);
    size_t position = 0;
    for (std::string_view part : split_arguments(arguments)){
        std::string_view name = first_word(part);
        std::string_view rest = trim(part.substr(name.size()));
        size_t at = count;
        if (rest.size() > 1 && rest[0] == '=' && rest[1] != '='){
            for (size_t i = 0; i < count; i++){
                if (macro.parameters[i].name == name){
                    at = i;
                }
            }
        }
        if (at < count){
            values[at] = std::string(trim(rest.substr(1)));
        }else{
            at = position++;
            if (at >= count){
                fail(where, "too many arguments for " + macro.name);
            }
            values[at] = std::string(part);
        }
        given[at] = values[at].empty() ? 0 : 1;
    }
    for (size_t i = 0; i < count; i++){
        if (given[i] == 0){
            if (macro.parameters[i].required){
                fail(where, macro.name + " needs " + macro.parameters[i].name);
            }
            values[i] = macro.parameters[i].fallback;
        }
    }
    std::vector<std::string> lines;
    lines.reserve(macro.body.size());
    for (const std::string& body : macro.body){
        if (body.find('\\') == std::string::npos){
            lines.push_back(body);
            continue;
        }
        std::string line;
        for (size_t i = 0; i < body.size(); i++){
            if (body[i] != '\\'){
                line += body[i];
                continue;
            }
            if (body.compare(i, 3, "\\()") == 0){
                i += 2;
                continue;
            }
            size_t end = i + 1;
            while (end < body.size() && is_word(body[end]) && body[end] != '.'){
                end++;
            }
            std::string_view name = std::string_view(body).substr(i + 1, end - i - 1);
            size_t p = 0;
            while (p < count && macro.parameters[p].name != name){
                p++;
            }
            if (p == count){
                line += body[i];
                continue;
            }
            line += values[p];
            i = end - 1;
        }
        lines.push_back(std::move(line));
    }
    assemble(lines, where.file + ":" + std::to_string(where.line) + " " + macro.name, depth + 1);
}

void EmeraldScript::emit(int64_t value, int bytes){
    for (int i = 0; i < bytes; i++){
        m_memory.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
    }
}

void EmeraldScript::data(std::string_view list, int bytes, const Source& where){
    for (std::string_view part : split_commas(list)){
        int64_t value = 0;
        if (!evaluate(part, value)){
            m_fixups.push_back({static_cast<uint32_t>(m_memory.size()), bytes, std::string(part), where});
            value = 0;
        }
        emit(value, bytes);
    }
}


//  Scripts

uint32_t EmeraldScript::address(const std::string& label) const{
    if (label.empty() || label == "0x0" || label == "NULL" || label == "0"){
        return 0;
    }
    auto it = m_labels.find(label);
    if (it == m_labels.end()){
        throw std::runtime_error("The decompilation has no script " + label);
    }
    return it->second;
}

std::string EmeraldScript::label_at(uint32_t address) const{
    if (address == 0){
        return "NULL";
    }
    if (is_external(address)){
        return external_name(address);
    }
    auto it = std::upper_bound(m_label_list.begin(), m_label_list.end(), address,
        [](uint32_t x, const std::pair<uint32_t, std::string>& item){ return x < item.first; });
    if (it == m_label_list.begin()){
        return "?";
    }
    --it;
    uint32_t start = it->first;
    //  The first name of a place with several.
    while (it != m_label_list.begin() && std::prev(it)->first == start){
        --it;
    }
    if (start == address){
        return it->second;
    }
    static const char* HEX = "0123456789ABCDEF";
    std::string hex;
    for (uint32_t x = address - start; x != 0; x >>= 4){
        hex.insert(hex.begin(), HEX[x & 15]);
    }
    return it->second + "+0x" + hex;
}

std::string EmeraldScript::external_name(uint32_t address) const{
    size_t index = (address - SCRIPT_EXTERNAL_BASE) / 4;
    return is_external(address) && index < m_external_names.size() ? m_external_names[index] : std::string();
}

uint8_t EmeraldScript::read8(uint32_t address) const{
    if (!is_script_memory(address)){
        throw std::runtime_error("The scripts read outside themselves (" + std::to_string(address) + ")");
    }
    return m_memory[address - SCRIPT_MEMORY_BASE];
}
uint16_t EmeraldScript::read16(uint32_t address) const{
    return static_cast<uint16_t>(read8(address) | (read8(address + 1) << 8));
}
uint32_t EmeraldScript::read32(uint32_t address) const{
    return read16(address) | (static_cast<uint32_t>(read16(address + 2)) << 16);
}

std::string EmeraldScript::text(uint32_t address) const{
    std::string out;
    if (!is_script_memory(address)){
        return out;
    }
    for (uint32_t at = address; is_script_memory(at) && read8(at) != END_OF_STRING; at++){
        out += static_cast<char>(read8(at));
    }
    return out;
}

const char* EmeraldScript::operands(const std::string& command){
    static const std::unordered_map<std::string, const char*> MAP = []{
        std::unordered_map<std::string, const char*> map;
        for (const Operands& item : OPERANDS){
            map.emplace(item.command, item.operands);
        }
        return map;
    }();
    auto it = MAP.find(command);
    return it == MAP.end() ? nullptr : it->second;
}


std::vector<std::string> EmeraldScript::check(const std::vector<uint32_t>& entries, size_t& visited, std::set<int>* specials) const{
    std::vector<std::string> out;
    std::vector<uint32_t> todo = entries;
    std::vector<char> seen(m_memory.size(), 0);
    visited = 0;
    uint32_t std_scripts = address("gStdScripts");
    uint32_t std_count = (address("gStdScripts_End") - std_scripts) / 4;
    const uint8_t movement_end = static_cast<uint8_t>(constant("MOVEMENT_ACTION_STEP_END"));
    while (!todo.empty()){
        uint32_t at = todo.back();
        todo.pop_back();
        if (at == 0 || is_external(at)){
            continue;
        }
        uint32_t start = at;
        bool on = true;
        bool warped = false;
        while (on){
            if (!is_script_memory(at)){
                out.emplace_back(label_at(start) + ": runs out of the scripts");
                break;
            }
            if (seen[at - SCRIPT_MEMORY_BASE] != 0){
                break;
            }
            seen[at - SCRIPT_MEMORY_BASE] = 1;
            uint32_t here = at;
            uint8_t opcode = read8(at++);
            if (opcode >= m_commands.size()){
                out.emplace_back(label_at(here) + ": " + std::to_string(opcode) + " is no command");
                break;
            }
            visited++;
            const std::string& command = m_commands[opcode];
            std::vector<uint32_t> args;
            for (const char* p = operands(command); *p != '\0'; p++){
                if (*p == 'T'){
                    uint8_t type = read8(at);
                    int pointers = trainer_battle_pointers(type);
                    at += 5;
                    for (int i = 0; i < pointers; i++){
                        uint32_t pointer = read32(at);
                        at += 4;
                        if (i + 1 == pointers && trainer_battle_has_script(type)){
                            todo.push_back(pointer);
                        }else if (!is_script_memory(pointer) && !is_external(pointer)){
                            out.emplace_back(label_at(here) + ": a trainer battle without its text");
                        }
                    }
                    continue;
                }
                int bytes = *p == 'b' ? 1 : *p == 'h' ? 2 : 4;
                args.push_back(bytes == 1 ? read8(at) : bytes == 2 ? read16(at) : read32(at));
                at += static_cast<uint32_t>(bytes);
            }
            if (command == "CALL" || command == "GOTO"){
                todo.push_back(args[0]);
            }else if (command == "CALL_IF" || command == "GOTO_IF"){
                todo.push_back(args[1]);
            }else if (command == "GOTO_STD" || command == "CALL_STD" || command == "GOTO_STD_IF" || command == "CALL_STD_IF"){
                if (args.back() >= std_count){
                    out.emplace_back(label_at(here) + ": there is no standard script " + std::to_string(args.back()));
                }else{
                    todo.push_back(read32(std_scripts + 4 * args.back()));
                }
            }else if (command == "SPECIAL" || command == "SPECIALVAR"){
                if (args.back() >= m_specials.size()){
                    out.emplace_back(label_at(here) + ": there is no special " + std::to_string(args.back()));
                }else if (specials != nullptr){
                    specials->insert(static_cast<int>(args.back()));
                }
            }else if (command == "APPLYMOVEMENT" || command == "APPLYMOVEMENTAT"){
                uint32_t move = args[1];
                int steps = 0;
                while (is_script_memory(move) && read8(move) != movement_end && steps < 300){
                    move++;
                    steps++;
                }
                if (!is_script_memory(move) || steps >= 300){
                    out.emplace_back(label_at(here) + ": a movement without an end");
                }
            }
            on = command != "END" && command != "RETURN" && command != "GOTO" && command != "GOTO_STD" && command != "RETURNRAM" &&
                command != "ENDRAM" && command != "VGOTO" && command != "GOTOPOSTBATTLESCRIPT" && command != "GOTOBEATENSCRIPT" &&
                command != "GOTONATIVE" && !(warped && command == "WAITSTATE");     //  the next map forgets the script
            warped = warped || (command.compare(0, 4, "WARP") == 0);
        }
    }
    return out;
}

//  asm/macros/event.inc trainerbattle; the types in include/constants/battle_setup.h.
int EmeraldScript::trainer_battle_pointers(int type) const{
    static const char* const NAMES[] = {
        "SINGLE", "CONTINUE_SCRIPT_NO_MUSIC", "CONTINUE_SCRIPT", "SINGLE_NO_INTRO_TEXT", "DOUBLE", "REMATCH", "CONTINUE_SCRIPT_DOUBLE",
        "REMATCH_DOUBLE", "CONTINUE_SCRIPT_DOUBLE_NO_MUSIC", "PYRAMID", "SET_TRAINER_A", "SET_TRAINER_B", "HILL",
    };
    static const int POINTERS[] = {2, 3, 3, 1, 3, 2, 4, 3, 4, 2, 2, 2, 2};
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++){
        if (constant(std::string("TRAINER_BATTLE_") + NAMES[i]) == type){
            return POINTERS[i];
        }
    }
    throw std::runtime_error("There is no trainer battle of type " + std::to_string(type));
}
bool EmeraldScript::trainer_battle_has_script(int type) const{
    return type == constant("TRAINER_BATTLE_CONTINUE_SCRIPT_NO_MUSIC") || type == constant("TRAINER_BATTLE_CONTINUE_SCRIPT") ||
        type == constant("TRAINER_BATTLE_CONTINUE_SCRIPT_DOUBLE") || type == constant("TRAINER_BATTLE_CONTINUE_SCRIPT_DOUBLE_NO_MUSIC");
}



}
}
