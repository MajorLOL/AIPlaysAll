/*  FRLG Story Generator: battle simulations
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include "Json.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


//  --------------------------------------------------------------- PyRandom

PyRandom::PyRandom(uint64_t seed){
    std::vector<uint32_t> key;
    do{
        key.push_back((uint32_t)(seed & 0xffffffffu));
        seed >>= 32;
    }while (seed != 0);

    m_mt[0] = 19650218u;
    for (int i = 1; i < 624; i++){
        m_mt[i] = 1812433253u * (m_mt[i - 1] ^ (m_mt[i - 1] >> 30)) + (uint32_t)i;
    }
    m_index = 624;
    int i = 1;
    size_t j = 0;
    size_t k = std::max<size_t>(624, key.size());
    for (; k; k--){
        m_mt[i] = (m_mt[i] ^ ((m_mt[i - 1] ^ (m_mt[i - 1] >> 30)) * 1664525u)) + key[j] + (uint32_t)j;
        i++;
        j++;
        if (i >= 624){
            m_mt[0] = m_mt[623];
            i = 1;
        }
        if (j >= key.size()){
            j = 0;
        }
    }
    for (k = 623; k; k--){
        m_mt[i] = (m_mt[i] ^ ((m_mt[i - 1] ^ (m_mt[i - 1] >> 30)) * 1566083941u)) - (uint32_t)i;
        i++;
        if (i >= 624){
            m_mt[0] = m_mt[623];
            i = 1;
        }
    }
    m_mt[0] = 0x80000000u;
}
uint32_t PyRandom::genrand(){
    if (m_index >= 624){
        for (int kk = 0; kk < 624; kk++){
            uint32_t y = (m_mt[kk] & 0x80000000u) | (m_mt[(kk + 1) % 624] & 0x7fffffffu);
            m_mt[kk] = m_mt[(kk + 397) % 624] ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
        }
        m_index = 0;
    }
    uint32_t y = m_mt[m_index++];
    y ^= (y >> 11);
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    y ^= (y >> 18);
    return y;
}
double PyRandom::random(){
    uint32_t a = genrand() >> 5;
    uint32_t b = genrand() >> 6;
    return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}
uint32_t PyRandom::getrandbits(int k){
    if (k <= 0){
        return 0;
    }
    return genrand() >> (32 - k);
}
int PyRandom::randbelow(int n){
    if (n <= 0){
        throw std::runtime_error("randbelow: empty range");
    }
    int k = 0;
    while ((n >> k) != 0){
        k++;
    }
    uint32_t r = getrandbits(k);
    while (r >= (uint32_t)n){
        r = getrandbits(k);
    }
    return (int)r;
}


//  ----------------------------------------------------------------- helpers

const char* const STAT_NAMES[6] = {"hp", "atk", "df", "spe", "spa", "spd"};
int stage_of(int stat){
    switch (stat){
    case ATK: return S_ATK;
    case DF: return S_DF;
    case SPE: return S_SPE;
    case SPA: return S_SPA;
    case SPD: return S_SPD;
    }
    throw std::runtime_error("stage_of: hp");
}

const std::vector<Nature> NATURES = [](){
    std::vector<Nature> out;
    const int order[5] = {ATK, DF, SPE, SPA, SPD};
    for (int a : order){
        for (int b : order){
            out.emplace_back(a, b);
        }
    }
    return out;
}();

std::string py_title(const std::string& s){
    std::string out = s;
    bool prev_cased = false;
    for (char& c : out){
        bool upper = c >= 'A' && c <= 'Z';
        bool low = c >= 'a' && c <= 'z';
        if (upper || low){
            if (prev_cased){
                if (upper) c = (char)(c - 'A' + 'a');
            }else{
                if (low) c = (char)(c - 'a' + 'A');
            }
            prev_cased = true;
        }else{
            prev_cased = false;
        }
    }
    return out;
}
std::string lower(std::string s){
    for (char& c : s){
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    return s;
}
long long py_round(double x){
    return (long long)std::nearbyint(x);
}
double py_round2(double x, int digits){
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", digits, x);
    return std::strtod(buf, nullptr);
}
std::string fmt(const char* format, ...){
    va_list ap;
    va_start(ap, format);
    va_list ap2;
    va_copy(ap2, ap);
    int n = std::vsnprintf(nullptr, 0, format, ap);
    va_end(ap);
    std::string out((size_t)std::max(n, 0), '\0');
    std::vsnprintf(out.data(), out.size() + 1, format, ap2);
    va_end(ap2);
    return out;
}


//  ------------------------------------------------------------ text matching
//
//  The regular expressions of battle_sim.Data, by hand: std::regex runs out
//  of stack on whole files.

namespace{

bool word(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
bool space(char c){
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
bool digit(char c){
    return c >= '0' && c <= '9';
}
std::string strip(const std::string& s){
    size_t b = 0, e = s.size();
    while (b < e && space(s[b])) b++;
    while (e > b && space(s[e - 1])) e--;
    return s.substr(b, e - b);
}
//  "literal\w+" at p: the end of the word (p + literal + at least one
//  word character), or npos.
size_t word_after(const std::string& t, size_t p, const std::string& literal){
    if (t.compare(p, literal.size(), literal) != 0){
        return std::string::npos;
    }
    size_t e = p + literal.size();
    size_t s = e;
    while (e < t.size() && word(t[e])) e++;
    return e > s ? e : std::string::npos;
}
//  \s* at p.
size_t skip_space(const std::string& t, size_t p){
    while (p < t.size() && space(t[p])) p++;
    return p;
}
//  \[(PREFIX\w+)\]\s*=\s* at p (newline: the second \s* must hold a "\n",
//  as "\s*\n\s*"): where it ends, or npos.
size_t bracket_head(const std::string& t, size_t p, const std::string& prefix, std::string& key, bool newline = false){
    if (p >= t.size() || t[p] != '['){
        return std::string::npos;
    }
    size_t e = word_after(t, p + 1, prefix);
    if (e == std::string::npos || e >= t.size() || t[e] != ']'){
        return std::string::npos;
    }
    key = t.substr(p + 1, e - p - 1);
    e = skip_space(t, e + 1);
    if (e >= t.size() || t[e] != '='){
        return std::string::npos;
    }
    size_t s = e + 1;
    e = skip_space(t, s);
    if (newline && t.substr(s, e - s).find('\n') == std::string::npos){
        return std::string::npos;
    }
    return e;
}
//  Every match of "head (.*?) end" (re.S, re.finditer): head(p) gives where
//  the body starts or npos.
template <typename Head>
std::vector<std::pair<size_t, std::string>> lazy_blocks(const std::string& t, char first, Head head, const std::string& end){
    std::vector<std::pair<size_t, std::string>> out;
    size_t p = 0;
    while ((p = t.find(first, p)) != std::string::npos){
        size_t body = head(p);
        if (body == std::string::npos){
            p++;
            continue;
        }
        size_t e = t.find(end, body);
        if (e == std::string::npos){
            p++;
            continue;
        }
        out.emplace_back(p, t.substr(body, e - body));
        p = e + end.size();
    }
    return out;
}
//  re.search(r"\.NAME\s*=\s*(\d+)", body)
bool int_field(const std::string& body, const std::string& name, int& out){
    std::string lit = "." + name;
    for (size_t p = body.find(lit); p != std::string::npos; p = body.find(lit, p + 1)){
        size_t e = skip_space(body, p + lit.size());
        if (e >= body.size() || body[e] != '=') continue;
        e = skip_space(body, e + 1);
        size_t s = e;
        while (e < body.size() && digit(body[e])) e++;
        if (e == s) continue;
        out = std::atoi(body.substr(s, e - s).c_str());
        return true;
    }
    return false;
}
//  re.search(r"\.NAME\s*=\s*([^,\n]+)", body), stripped.
bool text_field(const std::string& body, const std::string& name, std::string& out){
    std::string lit = "." + name;
    for (size_t p = body.find(lit); p != std::string::npos; p = body.find(lit, p + 1)){
        size_t e = skip_space(body, p + lit.size());
        if (e >= body.size() || body[e] != '=') continue;
        size_t s0 = e + 1;
        size_t w = skip_space(body, s0);
        //  \s* gives back what [^,\n]+ needs.
        for (size_t s = w + 1; s-- > s0;){
            if (s >= body.size() || body[s] == ',' || body[s] == '\n') continue;
            size_t f = s;
            while (f < body.size() && body[f] != ',' && body[f] != '\n') f++;
            out = strip(body.substr(s, f - s));
            return true;
        }
    }
    return false;
}
//  re.search(r"\.NAME\s*=\s*\{([^}]*)\}", body)
bool brace_field(const std::string& body, const std::string& name, std::string& out){
    std::string lit = "." + name;
    for (size_t p = body.find(lit); p != std::string::npos; p = body.find(lit, p + 1)){
        size_t e = skip_space(body, p + lit.size());
        if (e >= body.size() || body[e] != '=') continue;
        e = skip_space(body, e + 1);
        if (e >= body.size() || body[e] != '{') continue;
        size_t c = body.find('}', e + 1);
        if (c == std::string::npos) continue;
        out = body.substr(e + 1, c - e - 1);
        return true;
    }
    return false;
}
//  re.search(r"\.NAME\s*=\s*(PREFIX\w+)", body)
bool word_field(const std::string& body, const std::string& name, const std::string& prefix, std::string& out){
    std::string lit = "." + name;
    for (size_t p = body.find(lit); p != std::string::npos; p = body.find(lit, p + 1)){
        size_t e = skip_space(body, p + lit.size());
        if (e >= body.size() || body[e] != '=') continue;
        e = skip_space(body, e + 1);
        size_t w = word_after(body, e, prefix);
        if (w == std::string::npos) continue;
        out = body.substr(e, w - e);
        return true;
    }
    return false;
}
//  [x.strip() for x in s.split(",") if x.strip() and x.strip() != none]
std::vector<std::string> split_list(const std::string& s, const char* none){
    std::vector<std::string> out;
    size_t p = 0;
    while (true){
        size_t c = s.find(',', p);
        std::string x = strip(s.substr(p, c == std::string::npos ? std::string::npos : c - p));
        if (!x.empty() && x != none){
            out.push_back(x);
        }
        if (c == std::string::npos) break;
        p = c + 1;
    }
    return out;
}

}


//  ------------------------------------------------------------------- Data

Data::Data(const std::string& root)
    : m_root(root)
{
    std::string sep = root.empty() || root.back() == '/' || root.back() == '\\' ? "" : "/";
    auto read = [&](const char* path){ return read_file(root + sep + path); };

    {   //  species
        std::string t = read("src/data/pokemon/species_info.h");
        std::string key;
        auto blocks = lazy_blocks(t, '[', [&](size_t p){
            size_t e = bracket_head(t, p, "SPECIES_", key, true);
            if (e == std::string::npos || t[e] != '{') return std::string::npos;
            return e + 1;
        }, "\n    }");
        for (auto& b : blocks){
            bracket_head(t, b.first, "SPECIES_", key, true);
            const std::string& body = b.second;
            Species s;
            if (!int_field(body, "baseHP", s.base[HP])) continue;
            const char* names[6] = {"baseHP", "baseAttack", "baseDefense", "baseSpeed", "baseSpAttack", "baseSpDefense"};
            for (int i = 1; i < 6; i++){
                if (!int_field(body, names[i], s.base[i])){
                    s.base[i] = 0;
                }
            }
            //  \.types\s*=\s*\{TYPE_(\w+),\s*TYPE_(\w+)\}
            std::string inner;
            if (!brace_field(body, "types", inner)){
                throw std::runtime_error(key + ": no .types");
            }
            size_t c = inner.find(',');
            std::string a = inner.substr(0, c), d = inner.substr(c + 1);
            //  (pokeemerald writes them with spaces inside the braces.)
            auto trimmed = [](const std::string& x){
                size_t from = 0, to = x.size();
                while (from < to && space(x[from])) from++;
                while (to > from && space(x[to - 1])) to--;
                return x.substr(from, to - from);
            };
            s.types = {trimmed(a).substr(5), trimmed(d).substr(5)};
            //  .abilities = {ABILITY_X, ABILITY_NONE}
            if (brace_field(body, "abilities", inner)){
                std::vector<std::string> list = split_list(inner, "ABILITY_NONE");
                if (list.size() > 0) s.abilities.first = list[0].substr(8);
                if (list.size() > 1) s.abilities.second = list[1].substr(8);
            }
            int_field(body, "expYield", s.exp_yield);
            const char* yields[6] = {"evYield_HP", "evYield_Attack", "evYield_Defense", "evYield_Speed", "evYield_SpAttack", "evYield_SpDefense"};
            for (int i = 0; i < 6; i++){
                int_field(body, yields[i], s.ev_yield[(size_t)i]);
            }
            text_field(body, "genderRatio", s.gender);
            m_species[key] = s;
        }
    }
    {   //  moves
        std::string t = read("src/data/battle_moves.h");
        std::string key;
        auto blocks = lazy_blocks(t, '[', [&](size_t p){
            size_t e = bracket_head(t, p, "MOVE_", key);
            if (e == std::string::npos || t[e] != '{') return std::string::npos;
            return e + 1;
        }, "\n    }");
        for (auto& b : blocks){
            bracket_head(t, b.first, "MOVE_", key);
            const std::string& body = b.second;
            auto f = [&](const char* k, const char* fallback){
                std::string v;
                return text_field(body, k, v) ? v : std::string(fallback);
            };
            Move m;
            m.name = key;
            m.effect = f("effect", "");
            m.power = std::atoi(f("power", "0").c_str());
            m.type = f("type", "TYPE_NORMAL").substr(5);
            m.accuracy = std::atoi(f("accuracy", "0").c_str());
            m.pp = std::atoi(f("pp", "0").c_str());
            m.chance = std::atoi(f("secondaryEffectChance", "0").c_str());
            m.priority = std::atoi(f("priority", "0").c_str());
            m.contact = f("flags", "").find("FLAG_MAKES_CONTACT") != std::string::npos;
            m.protect = f("flags", "").find("FLAG_PROTECT_AFFECTED") != std::string::npos;
            m_moves[key] = m;
        }
    }
    {   //  type chart
        std::string t = read("src/battle_main.c");
        size_t s = t.find("gTypeEffectiveness[");
        std::string body = t.substr(s);
        body = body.substr(0, body.find("};"));
        std::vector<std::string> tokens;
        for (size_t p = body.find("TYPE_"); p != std::string::npos; p = body.find("TYPE_", p)){
            size_t e = p + 5;
            while (e < body.size() && word(body[e])) e++;
            tokens.push_back(body.substr(p, e - p));
            p = e;
        }
        std::map<std::pair<std::string, std::string>, double> seen;
        for (size_t i = 0; i + 2 < tokens.size();){
            const std::string& a = tokens[i];
            const std::string& d = tokens[i + 1];
            const std::string& mul = tokens[i + 2];
            if (a == "TYPE_FORESIGHT" || a == "TYPE_ENDTABLE"){
                i++;
                continue;
            }
            double value;
            if (mul == "TYPE_MUL_SUPER_EFFECTIVE") value = 2.0;
            else if (mul == "TYPE_MUL_NOT_EFFECTIVE") value = 0.5;
            else if (mul == "TYPE_MUL_NO_EFFECT") value = 0.0;
            else{
                i++;
                continue;
            }
            auto& list = m_chart[a.substr(5)];
            bool found = false;
            for (auto& x : list){
                if (x.first == d.substr(5)){
                    x.second = value;
                    found = true;
                }
            }
            if (!found){
                list.emplace_back(d.substr(5), value);
            }
            i += 3;
        }
    }
    {   //  learnsets
        std::string t = read("src/data/pokemon/level_up_learnsets.h");
        std::map<std::string, std::vector<std::pair<int, std::string>>> arrays;
        const std::string lit = "static const u16 ";
        std::string name;
        auto blocks = lazy_blocks(t, 's', [&](size_t p){
            size_t e = word_after(t, p, lit);
            if (e == std::string::npos) return std::string::npos;
            name = t.substr(p + lit.size(), e - p - lit.size());
            if (t.compare(e, 2, "[]") != 0) return std::string::npos;
            e = skip_space(t, e + 2);
            if (e >= t.size() || t[e] != '=') return std::string::npos;
            e = skip_space(t, e + 1);
            if (e >= t.size() || t[e] != '{') return std::string::npos;
            return e + 1;
        }, "};");
        for (auto& b : blocks){
            size_t e = word_after(t, b.first, lit);
            name = t.substr(b.first + lit.size(), e - b.first - lit.size());
            std::vector<std::pair<int, std::string>> moves;
            const std::string& body = b.second;
            //  LEVEL_UP_MOVE\(\s*(\d+),\s*(MOVE_\w+)\)
            for (size_t p = body.find("LEVEL_UP_MOVE("); p != std::string::npos; p = body.find("LEVEL_UP_MOVE(", p + 1)){
                size_t q = skip_space(body, p + 14);
                size_t s = q;
                while (q < body.size() && digit(body[q])) q++;
                if (q == s || q >= body.size() || body[q] != ',') continue;
                size_t m = skip_space(body, q + 1);
                size_t w = word_after(body, m, "MOVE_");
                if (w == std::string::npos || w >= body.size() || body[w] != ')') continue;
                moves.emplace_back(std::atoi(body.substr(s, q - s).c_str()), body.substr(m, w - m));
            }
            arrays[name] = moves;
        }
        std::string ptrs = read("src/data/pokemon/level_up_learnset_pointers.h");
        for (size_t p = ptrs.find('['); p != std::string::npos;){
            std::string key;
            size_t e = bracket_head(ptrs, p, "SPECIES_", key);
            size_t w = e;
            while (w != std::string::npos && w < ptrs.size() && word(ptrs[w])) w++;
            if (e == std::string::npos || w == e){
                p = ptrs.find('[', p + 1);
                continue;
            }
            std::string arr = ptrs.substr(e, w - e);
            auto it = arrays.find(arr);
            m_learnsets[key] = it == arrays.end() ? std::vector<std::pair<int, std::string>>() : it->second;
            p = ptrs.find('[', w);
        }
    }
    {   //  evolutions: \[(SPECIES_\w+)\]\s*=\s*\{\{EVO_LEVEL,\s*(\d+),\s*(SPECIES_\w+)\}
        std::string t = read("src/data/pokemon/evolution.h");
        for (size_t p = t.find('['); p != std::string::npos;){
            std::string key;
            size_t e = bracket_head(t, p, "SPECIES_", key);
            bool ok = false;
            size_t end = 0;
            if (e != std::string::npos && t.compare(e, 12, "{{EVO_LEVEL,") == 0){
                size_t q = skip_space(t, e + 12);
                size_t s = q;
                while (q < t.size() && digit(t[q])) q++;
                if (q > s && q < t.size() && t[q] == ','){
                    size_t m = skip_space(t, q + 1);
                    size_t w = word_after(t, m, "SPECIES_");
                    if (w != std::string::npos && w < t.size() && t[w] == '}'){
                        m_evolutions[key] = {std::atoi(t.substr(s, q - s).c_str()), t.substr(m, w - m)};
                        ok = true;
                        end = w + 1;
                    }
                }
            }
            p = t.find('[', ok ? end : p + 1);
        }
    }
    {   //  parties
        std::string t = read("src/data/trainer_parties.h");
        const std::string lit = "static const struct ";
        auto blocks = lazy_blocks(t, 's', [&](size_t p){
            size_t e = word_after(t, p, lit);
            if (e == std::string::npos || e >= t.size() || t[e] != ' ') return std::string::npos;
            e = word_after(t, e + 1, "sParty_");
            if (e == std::string::npos || t.compare(e, 2, "[]") != 0) return std::string::npos;
            e = skip_space(t, e + 2);
            if (e >= t.size() || t[e] != '=') return std::string::npos;
            e = skip_space(t, e + 1);
            if (e >= t.size() || t[e] != '{') return std::string::npos;
            return e + 1;
        }, "\n};");
        for (auto& b : blocks){
            size_t e = word_after(t, b.first, lit);
            size_t n = word_after(t, e + 1, "sParty_");
            std::string name = t.substr(e + 1, n - e - 1);
            const std::string& group = b.second;
            std::vector<PartyMon> mons;
            auto inner = lazy_blocks(group, '{', [](size_t p){ return p + 1; }, "\n    }");
            for (auto& ib : inner){
                const std::string& body = ib.second;
                PartyMon pm;
                if (!int_field(body, "lvl", pm.level)) continue;
                if (!word_field(body, "species", "SPECIES_", pm.species)) continue;
                if (!int_field(body, "iv", pm.iv)) pm.iv = 0;
                std::string mv;
                if (brace_field(body, "moves", mv)){
                    pm.has_moves = true;
                    pm.moves = split_list(mv, "MOVE_NONE");
                }
                if (!word_field(body, "heldItem", "ITEM_", pm.item) || pm.item == "ITEM_NONE") pm.item.clear();
                mons.push_back(pm);
            }
            m_parties[name] = mons;
        }
    }
    {   //  trainers
        std::string t = read("src/data/trainers.h");
        std::string key;
        auto blocks = lazy_blocks(t, '[', [&](size_t p){
            size_t e = bracket_head(t, p, "TRAINER_", key);
            if (e == std::string::npos || t[e] != '{') return std::string::npos;
            return e + 1;
        }, "\n    }");
        for (auto& b : blocks){
            bracket_head(t, b.first, "TRAINER_", key);
            const std::string& body = b.second;
            Trainer tr;
            tr.smart = body.find("AI_SCRIPT_TRY_TO_FAINT") != std::string::npos;
            //  \.party\s*=\s*\w+\((sParty_\w+)\), else =\s*(sParty_\w+)
            bool found = false;
            for (size_t p = body.find(".party"); p != std::string::npos && !found; p = body.find(".party", p + 1)){
                size_t e = skip_space(body, p + 6);
                if (e >= body.size() || body[e] != '=') continue;
                e = skip_space(body, e + 1);
                size_t w = e;
                while (w < body.size() && word(body[w])) w++;
                //  \w+ gives back characters until "(" follows.
                for (size_t x = w; x > e && !found; x--){
                    if (x < body.size() && body[x] == '('){
                        size_t s = word_after(body, x + 1, "sParty_");
                        if (s != std::string::npos && s < body.size() && body[s] == ')'){
                            tr.party = body.substr(x + 1, s - x - 1);
                            found = true;
                        }
                    }
                }
            }
            for (size_t p = body.find('='); p != std::string::npos && !found; p = body.find('=', p + 1)){
                size_t e = skip_space(body, p + 1);
                size_t s = word_after(body, e, "sParty_");
                if (s != std::string::npos){
                    tr.party = body.substr(e, s - e);
                    found = true;
                }
            }
            std::string items;
            if (brace_field(body, "items", items)){
                tr.items = split_list(items, "ITEM_NONE");
            }
            std::string text;
            if (text_field(body, "trainerName", text)){
                size_t a = text.find('"'), z = text.rfind('"');
                if (a != std::string::npos && z > a) tr.name = text.substr(a + 1, z - a - 1);
            }
            word_field(body, "trainerClass", "TRAINER_CLASS_", tr.trainer_class);
            text.clear();
            text_field(body, "encounterMusic_gender", text);
            tr.female = text.find("F_TRAINER_FEMALE") != std::string::npos;
            text.clear();
            tr.double_battle = text_field(body, "doubleBattle", text) && text == "TRUE";
            text.clear();
            text_field(body, "aiFlags", text);
            for (size_t p = text.find("AI_SCRIPT_"); p != std::string::npos; p = text.find("AI_SCRIPT_", p + 1)){
                size_t e = p;
                while (e < text.size() && word(text[e])) e++;
                tr.ai.push_back(text.substr(p, e - p));
            }
            m_trainers[key] = tr;
        }
    }
}

const Move& Data::move(const std::string& id) const{
    auto it = m_moves.find(id);
    if (it == m_moves.end()) throw std::runtime_error("KeyError: " + id);
    return it->second;
}
const Species& Data::species(const std::string& id) const{
    auto it = m_species.find(id);
    if (it == m_species.end()) throw std::runtime_error("KeyError: " + id);
    return it->second;
}
const std::vector<std::pair<int, std::string>>& Data::learnset(const std::string& species) const{
    static const std::vector<std::pair<int, std::string>> none;
    auto it = m_learnsets.find(species);
    return it == m_learnsets.end() ? none : it->second;
}
const std::pair<int, std::string>* Data::evolution(const std::string& species) const{
    auto it = m_evolutions.find(species);
    return it == m_evolutions.end() ? nullptr : &it->second;
}
const std::vector<PartyMon>& Data::party(const std::string& id) const{
    auto it = m_parties.find(id);
    if (it == m_parties.end()) throw std::runtime_error("KeyError: " + id);
    return it->second;
}
const Trainer& Data::trainer(const std::string& id) const{
    auto it = m_trainers.find(id);
    if (it == m_trainers.end()) throw std::runtime_error("KeyError: " + id);
    return it->second;
}
const std::vector<std::pair<std::string, double>>& Data::chart_of(const std::string& move_type) const{
    static const std::vector<std::pair<std::string, double>> none;
    auto it = m_chart.find(move_type);
    return it == m_chart.end() ? none : it->second;
}
double Data::effectiveness(const std::string& move_type, const std::pair<std::string, std::string>& types) const{
    double e = 1.0;
    for (const auto& x : chart_of(move_type)){
        if (x.first == types.first || x.first == types.second){
            e *= x.second;
        }
    }
    return e;
}
std::vector<std::string> Data::default_moves(const std::string& species, int level) const{
    std::vector<std::string> known;
    for (const auto& x : learnset(species)){
        if (x.first > level) break;
        if (std::find(known.begin(), known.end(), x.second) != known.end()) continue;
        if (known.size() == 4) known.erase(known.begin());
        known.push_back(x.second);
    }
    return known;
}


//  --------------------------------------------------- the AutoStory's value

namespace{

bool in(const std::string& e, std::initializer_list<const char*> list){
    for (const char* x : list){
        if (e == x) return true;
    }
    return false;
}
const std::map<std::string, int>& FIXED(){
    static const std::map<std::string, int> table = {
        {"EFFECT_LEVEL_DAMAGE", 70}, {"EFFECT_PSYWAVE", 70}, {"EFFECT_DRAGON_RAGE", 45},
        {"EFFECT_SONICBOOM", 25}, {"EFFECT_SUPER_FANG", 25},
    };
    return table;
}
bool fixed(const std::string& e){
    return FIXED().count(e) != 0;
}
#define AVOID {"EFFECT_OHKO", "EFFECT_EXPLOSION", "EFFECT_DREAM_EATER", "EFFECT_SNORE", "EFFECT_FOCUS_PUNCH", \
               "EFFECT_SPIT_UP", "EFFECT_COUNTER", "EFFECT_MIRROR_COAT", "EFFECT_BIDE", "EFFECT_FUTURE_SIGHT", \
               "EFFECT_BEAT_UP"}
#define HALF {"EFFECT_RECHARGE", "EFFECT_TWO_TURNS_ATTACK", "EFFECT_SOLAR_BEAM", "EFFECT_SKY_ATTACK", \
              "EFFECT_SKULL_BASH", "EFFECT_RAZOR_WIND", "EFFECT_SEMI_INVULNERABLE"}
#define CHARGES_FIRST {"EFFECT_SOLAR_BEAM", "EFFECT_SKY_ATTACK", "EFFECT_SKULL_BASH", "EFFECT_RAZOR_WIND"}
#define VARIABLE {"EFFECT_FLAIL", "EFFECT_RETURN", "EFFECT_FRUSTRATION", "EFFECT_LOW_KICK", \
                  "EFFECT_PRESENT", "EFFECT_MAGNITUDE"}

}

double autostory_base_damage(const Move& move){
    const std::string& e = move.effect;
    auto f = FIXED().find(e);
    if (f != FIXED().end()) return f->second;
    if (in(e, AVOID)) return 0;
    if (move.power <= 1 && !in(e, VARIABLE)) return 0;
    if (e == "EFFECT_FALSE_SWIPE") return move.power * 0.5;
    if (in(e, HALF)) return move.power * 0.5;
    if (e == "EFFECT_MULTI_HIT") return move.power * 3.0;
    if (in(e, {"EFFECT_DOUBLE_HIT", "EFFECT_TWINEEDLE", "EFFECT_TRIPLE_KICK"})) return move.power * 2.0;
    if (in(e, {"EFFECT_RECOIL", "EFFECT_DOUBLE_EDGE", "EFFECT_RECOIL_IF_MISS"})) return move.power * 0.85;
    if (in(e, VARIABLE)) return 50;
    return move.power;
}

double autostory_value(const Data& data, const std::string& move_id,
                       const std::pair<std::string, std::string>& lead_types,
                       const std::pair<std::string, std::string>* opponent_types){
    const Move& move = data.move(move_id);
    double score = autostory_base_damage(move);
    if (score <= 0) return 0;
    bool fx = fixed(move.effect);
    double eff = opponent_types ? data.effectiveness(move.type, *opponent_types) : 1.0;
    if (!fx){
        if (move.type == lead_types.first || move.type == lead_types.second){
            score *= 1.5;
        }
        score *= eff;
    }else if (eff == 0){
        score = 0;
    }
    if (move.accuracy > 0){
        score *= move.accuracy / 100.0;
    }
    return score;
}

//  learn() of lead_moves and team_sim.grow.
void learn_move(const Data& data, const std::string& species, std::vector<std::string>& moves,
           const std::string& mv, bool force){
    if (std::find(moves.begin(), moves.end(), mv) != moves.end()) return;
    if (moves.size() < 4){
        moves.push_back(mv);
        return;
    }
    const auto& types = data.species(species).types;
    double values[4];
    for (int i = 0; i < 4; i++){
        values[i] = autostory_value(data, moves[(size_t)i], types);
    }
    int worst = 0;
    for (int i = 1; i < 4; i++){
        if (values[i] < values[worst]) worst = i;
    }
    double nw = autostory_value(data, mv, types);
    if (force || nw > values[worst] * 1.1 + 1){
        moves[(size_t)worst] = mv;
    }
}

std::pair<std::string, std::vector<std::string>> lead_moves(
    const Data& data, const std::string& starter, int level, int cut_at
){
    std::string species = starter;
    std::vector<std::string> moves = data.default_moves(starter, 5);
    for (int lvl = 6; lvl <= level; lvl++){
        for (const auto& x : data.learnset(species)){
            if (x.first == lvl) learn_move(data, species, moves, x.second, false);
        }
        const auto* evo = data.evolution(species);
        if (evo && lvl >= evo->first){
            species = evo->second;
            for (const auto& x : data.learnset(species)){
                if (x.first == lvl) learn_move(data, species, moves, x.second, false);
            }
        }
        if (cut_at >= 0 && lvl == cut_at){
            learn_move(data, species, moves, "MOVE_CUT", true);
        }
    }
    return {species, moves};
}


//  -------------------------------------------------------------------- Mon

namespace{
const int STAGE_RATIO[13][2] = {{10, 40}, {10, 35}, {10, 30}, {10, 25}, {10, 20}, {10, 15}, {10, 10},
                                {15, 10}, {20, 10}, {25, 10}, {30, 10}, {35, 10}, {40, 10}};
const int ACC_RATIO[13][2] = {{33, 100}, {36, 100}, {43, 100}, {50, 100}, {60, 100}, {75, 100}, {1, 1},
                              {133, 100}, {166, 100}, {2, 1}, {233, 100}, {133, 50}, {3, 1}};
const int CRIT_CHANCE[5] = {16, 8, 4, 3, 2};

int floordiv(long long a, long long b){
    long long q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
    return (int)q;
}
}

Mon::Mon(const Data& d, const std::string& sp, int lvl, const std::vector<std::string>& mv,
         const std::array<int, 6>& ivs, const Nature* nature, const std::array<int, 6>* evs)
    : data(&d), species(sp), level(lvl)
{
    const Species& base = d.species(sp);
    types = base.types;
    std::array<int, 6> zero{};
    const std::array<int, 6>& ev = evs ? *evs : zero;
    for (int s = 0; s < 6; s++){
        int v = floordiv((long long)(2 * base.base[s] + ivs[s] + floordiv(ev[s], 4)) * level, 100);
        if (s == HP){
            v += level + 10;
        }else{
            v += 5;
            if (nature && nature->first != nature->second){
                if (nature->first == s){
                    v = floordiv((long long)v * 110, 100);
                }else if (nature->second == s){
                    v = floordiv((long long)v * 90, 100);
                }
            }
        }
        stats[s] = v;
    }
    max_hp = stats[HP];
    hp = max_hp;
    moves = mv;
    reset_pp();
    reset_volatile();
}
void Mon::reset_pp(){
    pp.clear();
    for (const auto& m : moves){
        int v = data->move(m).pp;
        bool found = false;
        for (auto& x : pp){
            if (x.first == m){
                x.second = v;
                found = true;
            }
        }
        if (!found) pp.emplace_back(m, v);
    }
}
//  The next foe, and this Pokemon stays in: its stages, confusion, LEECH SEED
//  and a turn it still owes (HYPER BEAM, FLY) stay with it. Only what the
//  foe before did for as long as it was there ends (FaintClearSetData()).
void Mon::new_foe(){
    flinch = false;
    trapped = 0;
    protect = false;
}
void Mon::reset_volatile(){
    stage.fill(0);
    confused = 0;
    flinch = false;
    recharge = false;
    charging.clear();
    invulnerable = false;
    trapped = 0;
    seeded = false;
    crit_stage = 0;
    protect = false;
    reflect = 0;
    light_screen = 0;
    flash_fire = false;
    blocked = 0;
    blocked_last = false;
    //  TOXIC starts over: the count is not in the party's data.
    if (status == "tox") toxic = 1;
}
void Mon::clear_status(){
    status.clear();
    sleep = 0;
    toxic = 0;
}
//  CalculateBaseDamage() (ShouldGetStatBadgeBoost) and GetWhoStrikesFirst():
//  the BOULDER BADGE (the 1st) raises ATTACK by 10%, the THUNDER BADGE (3rd)
//  SPEED, the SOUL BADGE (5th) DEFENSE, the VOLCANO BADGE (7th) both SPECIALs.
int Mon::badge_stat(int s) const{
    static const int BADGE[6] = {0, 1, 5, 3, 7, 7};     //  hp atk df spe spa spd
    if (s == HP || badges < BADGE[s]) return stats[(size_t)s];
    return floordiv((long long)stats[(size_t)s] * 110, 100);
}
int Mon::stat(int s) const{
    const int* r = STAGE_RATIO[stage[(size_t)stage_of(s)] + 6];
    int v = floordiv((long long)badge_stat(s) * r[0], r[1]);
    if (s == SPE && status == "par"){
        v = floordiv(v, 4);
    }
    return v;
}
int Mon::pp_get(const std::string& m, int fallback) const{
    for (const auto& x : pp){
        if (x.first == m) return x.second;
    }
    return fallback;
}
bool Mon::has_pp(const std::string& m) const{
    for (const auto& x : pp){
        if (x.first == m) return true;
    }
    return false;
}
void Mon::use_pp(const std::string& m){
    for (auto& x : pp){
        if (x.first == m){
            x.second = std::max(0, x.second - 1);
            return;
        }
    }
}


//  ------------------------------------------------------------------ items

const std::map<std::string, int> ITEM_HEAL = {
    {"ITEM_POTION", 20}, {"ITEM_SUPER_POTION", 50}, {"ITEM_HYPER_POTION", 200},
    {"ITEM_MAX_POTION", 9999}, {"ITEM_FULL_RESTORE", 9999},
};
namespace{
const std::map<std::string, int>& X_ITEMS(){
    static const std::map<std::string, int> table = {
        {"ITEM_X_ATTACK", S_ATK}, {"ITEM_X_DEFEND", S_DF}, {"ITEM_X_SPEED", S_SPE},
        {"ITEM_X_SPECIAL", S_SPA}, {"ITEM_X_ACCURACY", S_ACC},
    };
    return table;
}
const char* const HEAL_ORDER[] = {"ITEM_FULL_RESTORE", "ITEM_MAX_POTION", "ITEM_HYPER_POTION", "ITEM_SUPER_POTION", "ITEM_POTION"};
}

std::string player_item(const Mon& mon, const std::vector<std::string>& setup,
                        const std::map<std::string, int>& heals){
    if (mon.hp * 3 < mon.max_hp){
        for (const char* it : HEAL_ORDER){
            auto h = heals.find(it);
            if (h != heals.end() && h->second > 0) return it;
        }
    }
    if (!setup.empty() && mon.hp * 2 > mon.max_hp){
        return setup[0];
    }
    return "";
}
void use_player_item(Mon& mon, const std::string& item, std::vector<std::string>& setup,
                     std::map<std::string, int>& heals){
    auto x = X_ITEMS().find(item);
    if (x != X_ITEMS().end()){
        setup.erase(std::find(setup.begin(), setup.end(), item));
        change_stage(mon, x->second, 1);
        return;
    }
    heals[item] -= 1;
    int amount = ITEM_HEAL.at(item);
    mon.hp = amount > 1000 ? mon.max_hp : std::min(mon.max_hp, mon.hp + amount);
    if (item == "ITEM_FULL_RESTORE"){
        mon.clear_status();
        mon.confused = 0;
    }
}


//  --------------------------------------------------------------- battling

namespace{

bool physical(const std::string& type){
    return in(type, {"NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL"});
}
bool struggle(const Move& move){
    return move.name == "MOVE_STRUGGLE";
}
//  The ability of "dfn" makes the move do nothing (ABILITYEFFECT_ABSORBING,
//  Cmd_typecalc()).
bool ability_blocks(const Mon& dfn, const Move& move){
    if (struggle(move)) return false;
    if (dfn.ability == "FLASH_FIRE"){
        //  Also WILL-O-WISP; SUNNY DAY is not aimed at it.
        return move.type == "FIRE" && move.effect != "EFFECT_SUNNY_DAY" && dfn.status != "frz";
    }
    if (move.power == 0) return false;
    return (dfn.ability == "LEVITATE" && move.type == "GROUND")
        || (dfn.ability == "WATER_ABSORB" && move.type == "WATER")
        || (dfn.ability == "VOLT_ABSORB" && move.type == "ELECTRIC");
}

//  CalculateBaseDamage() and the scripts after it.
//  rng == nullptr: the roll of random.Random(0) (est_damage).
int damage(const Data& data, const Mon& att, const Mon& dfn, const Move& move, PyRandom* rng, bool crit, int power){
    bool phys = physical(move.type);
    int a_s = phys ? ATK : SPA;
    int d_s = phys ? DF : SPD;
    int a_stage = att.stage[(size_t)stage_of(a_s)];
    int d_stage = dfn.stage[(size_t)stage_of(d_s)];
    if (crit){
        a_stage = std::max(a_stage, 0);
        d_stage = std::min(d_stage, 0);
    }
    long long attack = att.badge_stat(a_s);
    if (dfn.ability == "THICK_FAT" && (move.type == "FIRE" || move.type == "ICE")) attack /= 2;
    const bool guts = att.ability == "GUTS" && !att.status.empty();
    if (guts && phys) attack = attack * 150 / 100;
    //  At a third of its HP or less, the starters' abilities.
    if (att.hp <= att.max_hp / 3){
        if ((att.ability == "OVERGROW" && move.type == "GRASS") || (att.ability == "BLAZE" && move.type == "FIRE")
            || (att.ability == "TORRENT" && move.type == "WATER") || (att.ability == "SWARM" && move.type == "BUG")){
            power = power * 150 / 100;
        }
    }
    const int* an = STAGE_RATIO[a_stage + 6];
    const int* dn = STAGE_RATIO[d_stage + 6];
    attack = floordiv(attack * an[0], an[1]);
    long long defense = std::max(1, floordiv((long long)dfn.badge_stat(d_s) * dn[0], dn[1]));
    if (move.effect == "EFFECT_EXPLOSION"){
        defense = std::max(1, floordiv(defense, 2));
    }
    long long dmg = floordiv(floordiv(attack * power * (floordiv(2 * att.level, 5) + 2), defense), 50);
    if (phys && att.status == "brn" && !guts) dmg = floordiv(dmg, 2);
    if (!crit && ((phys && dfn.reflect) || (!phys && dfn.light_screen))) dmg = floordiv(dmg, 2);
    if (phys && dmg == 0) dmg = 1;
    if (att.flash_fire && move.type == "FIRE") dmg = floordiv(dmg * 15, 10);
    dmg += 2;
    if (crit) dmg *= 2;
    //  Cmd_typecalc(): STRUGGLE has no type (no bonus for a NORMAL Pokemon,
    //  and it hits a GHOST).
    if (!struggle(move)){
        if (move.type == att.types.first || move.type == att.types.second){
            dmg = floordiv(dmg * 15, 10);
        }
        for (const auto& x : data.chart_of(move.type)){
            if (x.first == dfn.types.first || x.first == dfn.types.second){
                dmg = (long long)((double)dmg * x.second);
            }
        }
    }
    if (dmg){
        int roll;
        if (rng){
            roll = rng->randrange(16);
        }else{
            static const int r0 = PyRandom(0).randrange(16);
            roll = r0;
        }
        dmg = floordiv(dmg * (100 - roll), 100);
        dmg = std::max<long long>(dmg, 1);
    }
    return (int)dmg;
}

//  by: who did it, for SYNCHRONIZE (it gets the same back, TOXIC as poison).
bool apply_status(Mon& dfn, const std::string& status, PyRandom& rng, Mon* by = nullptr){
    if (!dfn.status.empty() || dfn.hp <= 0) return false;
    if (status == "par" && dfn.ability == "LIMBER") return false;
    if (status == "slp" && dfn.ability == "VITAL_SPIRIT") return false;
    //  (An ELECTRIC Pokemon can be paralyzed in these games.)
    if ((status == "psn" || status == "tox") && (dfn.has_type("POISON") || dfn.has_type("STEEL"))) return false;
    if (status == "brn" && dfn.has_type("FIRE")) return false;
    if (status == "frz" && dfn.has_type("ICE")) return false;
    dfn.status = status;
    if (status == "slp") dfn.sleep = rng.randint(2, 5);
    if (status == "tox") dfn.toxic = 1;
    if (by != nullptr && dfn.ability == "SYNCHRONIZE" && in(status, {"psn", "tox", "brn", "par"})){
        apply_status(*by, status == "tox" ? "psn" : status, rng);
    }
    return true;
}

struct StatEffect{ bool foe; int stage; int n; };
const std::map<std::string, StatEffect>& STAT_EFFECTS(){
    static const std::map<std::string, StatEffect> table = {
        {"ATTACK_UP", {false, S_ATK, 1}}, {"DEFENSE_UP", {false, S_DF, 1}}, {"SPEED_UP", {false, S_SPE, 1}},
        {"SPECIAL_ATTACK_UP", {false, S_SPA, 1}}, {"SPECIAL_DEFENSE_UP", {false, S_SPD, 1}},
        {"ACCURACY_UP", {false, S_ACC, 1}}, {"EVASION_UP", {false, S_EVA, 1}},
        {"ATTACK_UP_2", {false, S_ATK, 2}}, {"DEFENSE_UP_2", {false, S_DF, 2}}, {"SPEED_UP_2", {false, S_SPE, 2}},
        {"SPECIAL_ATTACK_UP_2", {false, S_SPA, 2}}, {"SPECIAL_DEFENSE_UP_2", {false, S_SPD, 2}},
        {"EVASION_UP_2", {false, S_EVA, 2}}, {"DEFENSE_CURL", {false, S_DF, 1}}, {"MINIMIZE", {false, S_EVA, 1}},
        {"ATTACK_DOWN", {true, S_ATK, -1}}, {"DEFENSE_DOWN", {true, S_DF, -1}}, {"SPEED_DOWN", {true, S_SPE, -1}},
        {"SPECIAL_ATTACK_DOWN", {true, S_SPA, -1}}, {"SPECIAL_DEFENSE_DOWN", {true, S_SPD, -1}},
        {"ACCURACY_DOWN", {true, S_ACC, -1}}, {"EVASION_DOWN", {true, S_EVA, -1}},
        {"ATTACK_DOWN_2", {true, S_ATK, -2}}, {"DEFENSE_DOWN_2", {true, S_DF, -2}}, {"SPEED_DOWN_2", {true, S_SPE, -2}},
        {"SPECIAL_DEFENSE_DOWN_2", {true, S_SPD, -2}}, {"ACCURACY_DOWN_2", {true, S_ACC, -2}},
    };
    return table;
}
struct Secondary{ const char* kind; const char* status; int stage; int n; };
const std::map<std::string, Secondary>& HIT_SECONDARY(){
    static const std::map<std::string, Secondary> table = {
        {"EFFECT_POISON_HIT", {"status", "psn", 0, 0}}, {"EFFECT_BURN_HIT", {"status", "brn", 0, 0}},
        {"EFFECT_FREEZE_HIT", {"status", "frz", 0, 0}}, {"EFFECT_PARALYZE_HIT", {"status", "par", 0, 0}},
        {"EFFECT_CONFUSE_HIT", {"confuse", "", 0, 0}}, {"EFFECT_FLINCH_HIT", {"flinch", "", 0, 0}},
        {"EFFECT_ATTACK_DOWN_HIT", {"stage", "", S_ATK, -1}}, {"EFFECT_DEFENSE_DOWN_HIT", {"stage", "", S_DF, -1}},
        {"EFFECT_SPEED_DOWN_HIT", {"stage", "", S_SPE, -1}}, {"EFFECT_SPECIAL_ATTACK_DOWN_HIT", {"stage", "", S_SPA, -1}},
        {"EFFECT_SPECIAL_DEFENSE_DOWN_HIT", {"stage", "", S_SPD, -1}}, {"EFFECT_ACCURACY_DOWN_HIT", {"stage", "", S_ACC, -1}},
        {"EFFECT_TWINEEDLE", {"status", "psn", 0, 0}}, {"EFFECT_THUNDER", {"status", "par", 0, 0}},
        {"EFFECT_BLAZE_KICK", {"status", "brn", 0, 0}}, {"EFFECT_POISON_FANG", {"status", "tox", 0, 0}},
        {"EFFECT_SECRET_POWER", {"status", "par", 0, 0}}, {"EFFECT_FLINCH_MINIMIZE_HIT", {"flinch", "", 0, 0}},
    };
    return table;
}
std::string effect_name(const std::string& e){
    return e.empty() ? "" : e.substr(7);
}

int move_power(const Mon& att, const Move& move, PyRandom& rng){
    const std::string& e = move.effect;
    if (e == "EFFECT_FLAIL"){
        int r = floordiv((long long)att.hp * 48, att.max_hp);
        return r <= 1 ? 200 : r <= 4 ? 150 : r <= 9 ? 100 : r <= 16 ? 80 : r <= 32 ? 40 : 20;
    }
    if (e == "EFFECT_RETURN" || e == "EFFECT_FRUSTRATION") return 70;
    if (e == "EFFECT_LOW_KICK") return 60;
    if (e == "EFFECT_MAGNITUDE"){
        static const std::vector<int> c = {10, 30, 50, 70, 70, 90, 110, 150};
        return rng.choice(c);
    }
    if (e == "EFFECT_PRESENT"){
        static const std::vector<int> c = {40, 80, 120};
        return rng.choice(c);
    }
    if (e == "EFFECT_FACADE" && in(att.status, {"psn", "tox", "brn", "par"})) return move.power * 2;
    return move.power;
}

bool hits(const Mon& att, const Mon& dfn, const Move& move, PyRandom& rng){
    if (dfn.invulnerable) return false;     //  Also SWIFT and AERIAL ACE (AccuracyCalcHelper()).
    if (move.accuracy == 0) return true;
    int stage = std::max(0, std::min(12, att.stage[S_ACC] + 6 - dfn.stage[S_EVA]));
    int acc = floordiv((long long)move.accuracy * ACC_RATIO[stage][0], ACC_RATIO[stage][1]);
    return rng.randrange(100) + 1 <= acc;
}

}

std::string random_ability(const Data& data, const std::string& species, PyRandom& rng){
    const auto& abilities = data.species(species).abilities;
    if (abilities.second.empty()) return abilities.first;
    return rng.randrange(2) ? abilities.second : abilities.first;
}
void comes_in(Mon& mon, Mon& other){
    other.trapped = 0;
    other.blocked = 0;
    other.blocked_last = false;
    if (mon.ability == "INTIMIDATE") change_stage(other, S_ATK, -1);
}

bool change_stage(Mon& mon, int stage, int n){
    int before = mon.stage[(size_t)stage];
    mon.stage[(size_t)stage] = std::max(-6, std::min(6, before + n));
    return mon.stage[(size_t)stage] != before;
}

bool can_move(Mon& mon, PyRandom& rng){
    if (mon.recharge){
        mon.recharge = false;
        return false;
    }
    if (mon.status == "slp"){
        mon.sleep -= 1;
        if (mon.sleep > 0) return false;
        mon.status.clear();
    }
    if (mon.status == "frz"){
        if (rng.random() < 0.2){
            mon.status.clear();
        }else{
            return false;
        }
    }
    if (mon.flinch){
        mon.flinch = false;
        return false;
    }
    if (mon.confused){
        mon.confused -= 1;
        if (mon.confused && rng.random() < 0.5){
            long long attack = mon.stat(ATK);
            long long defense = std::max(1, mon.stat(DF));
            long long dmg = floordiv(floordiv(attack * 40 * (floordiv(2 * mon.level, 5) + 2), defense), 50) + 2;
            dmg = floordiv(dmg * (100 - rng.randrange(16)), 100);
            mon.hp -= (int)std::max<long long>(1, dmg);
            return false;
        }
    }
    if (mon.status == "par" && rng.random() < 0.25) return false;
    return true;
}

void use_move(const Data& data, Mon& att, Mon& dfn, const std::string& move_id, PyRandom& rng, bool first){
    const Move& move = data.move(move_id);
    const std::string& e = move.effect;
    //  The second turn of FLY or SOLAR BEAM costs no PP.
    if (att.has_pp(move_id) && att.charging != move_id){
        att.use_pp(move_id);
    }
    if (in(e, {"EFFECT_TWO_TURNS_ATTACK", "EFFECT_SOLAR_BEAM", "EFFECT_SKY_ATTACK", "EFFECT_SKULL_BASH",
               "EFFECT_RAZOR_WIND", "EFFECT_SEMI_INVULNERABLE"})){
        if (att.charging != move_id){
            att.charging = move_id;
            att.invulnerable = e == "EFFECT_SEMI_INVULNERABLE";
            return;
        }
        att.charging.clear();
        att.invulnerable = false;
    }
    if (dfn.protect && e != "EFFECT_PROTECT") return;
    //  A miss comes before the ability (JumpIfMoveFailed()).
    const bool blocks = ability_blocks(dfn, move);
    dfn.blocked_last = blocks && hits(att, dfn, move, rng);
    if (dfn.blocked_last){
        dfn.blocked++;
        if (dfn.ability == "FLASH_FIRE") dfn.flash_fire = true;
        if (dfn.ability == "WATER_ABSORB" || dfn.ability == "VOLT_ABSORB"){
            dfn.hp = std::min(dfn.max_hp, dfn.hp + std::max(1, dfn.max_hp / 4));
        }
    }
    if (blocks) return;
    int power = move.power;
    bool is_damaging = power > 1 || fixed(e) || in(e, VARIABLE);
    if (is_damaging){
        if (e == "EFFECT_OHKO"){
            if (att.level < dfn.level) return;
            if (rng.randrange(100) < move.accuracy + att.level - dfn.level && data.effectiveness(move.type, dfn.types) > 0){
                dfn.hp = 0;
            }
            return;
        }
        if (e == "EFFECT_DREAM_EATER" && dfn.status != "slp") return;
        if (!hits(att, dfn, move, rng)){
            if (e == "EFFECT_RECOIL_IF_MISS") att.hp -= floordiv(att.max_hp, 2);
            if (e == "EFFECT_EXPLOSION") att.hp = 0;
            return;
        }
        double eff = struggle(move) ? 1.0 : data.effectiveness(move.type, dfn.types);
        if (fixed(e)){
            if (eff == 0) return;
            int dmg;
            if (e == "EFFECT_LEVEL_DAMAGE") dmg = att.level;
            else if (e == "EFFECT_PSYWAVE") dmg = std::max(1, floordiv((long long)att.level * rng.randint(5, 15), 10));
            else if (e == "EFFECT_DRAGON_RAGE") dmg = 40;
            else if (e == "EFFECT_SONICBOOM") dmg = 20;
            else dmg = std::max(1, floordiv(dfn.hp, 2));
            dfn.hp -= dmg;
            return;
        }
        if (eff == 0) return;
        int hits_n = 1;
        if (e == "EFFECT_MULTI_HIT"){
            static const std::vector<int> c = {2, 2, 2, 3, 3, 3, 4, 5};
            hits_n = rng.choice(c);
        }else if (e == "EFFECT_DOUBLE_HIT" || e == "EFFECT_TWINEEDLE"){
            hits_n = 2;
        }else if (e == "EFFECT_TRIPLE_KICK"){
            hits_n = 3;
        }
        int total = 0;
        int landed = 0;
        for (int k = 0; k < hits_n; k++){
            int stage = std::min(4, att.crit_stage + (in(e, {"EFFECT_HIGH_CRITICAL", "EFFECT_BLAZE_KICK", "EFFECT_SKY_ATTACK"}) ? 1 : 0));
            bool crit = rng.randrange(CRIT_CHANCE[stage]) == 0
                && dfn.ability != "SHELL_ARMOR" && dfn.ability != "BATTLE_ARMOR";
            int p = move_power(att, move, rng);
            if (e == "EFFECT_TRIPLE_KICK") p = 10 * (k + 1);
            int dmg = damage(data, att, dfn, move, &rng, crit, p);
            if (e == "EFFECT_FALSE_SWIPE") dmg = std::min(dmg, dfn.hp - 1);
            //  gHpDealt: no more than the HP that were left.
            total += std::min(dmg, dfn.hp);
            dfn.hp -= dmg;
            landed++;
            if (dfn.hp <= 0) break;
        }
        if (e == "EFFECT_ABSORB") att.hp = std::min(att.max_hp, att.hp + std::max(1, floordiv(total, 2)));
        //  ROCK HEAD does not help against STRUGGLE's own recoil.
        const bool rock_head = att.ability == "ROCK_HEAD";
        if (e == "EFFECT_RECOIL" && (struggle(move) || !rock_head)) att.hp -= std::max(1, floordiv(total, 4));
        if (e == "EFFECT_DOUBLE_EDGE" && !rock_head) att.hp -= std::max(1, floordiv(total, 3));
        if (e == "EFFECT_EXPLOSION") att.hp = 0;
        if (e == "EFFECT_RECHARGE") att.recharge = true;
        if (e == "EFFECT_TRAP") dfn.trapped = rng.randint(2, 5);
        if (e == "EFFECT_RAPID_SPIN"){
            att.trapped = 0;
            att.seeded = false;
        }
        const bool shield_dust = dfn.ability == "SHIELD_DUST";
        if (e == "EFFECT_TRI_ATTACK" && !shield_dust && rng.randrange(100) < 20){
            static const std::vector<std::string> c = {"brn", "par", "frz"};
            std::string s = rng.choice(c);
            apply_status(dfn, s, rng, &att);
        }
        auto sec = HIT_SECONDARY().find(e);
        int chance = move.chance ? move.chance : (e == "EFFECT_SPEED_DOWN_HIT" ? 100 : 0);
        if (sec != HIT_SECONDARY().end() && dfn.hp > 0 && rng.randrange(100) < chance){
            std::string kind = sec->second.kind;
            if (kind == "stage"){
                //  SetMoveEffect(): SHIELD DUST does not stop these.
                change_stage(dfn, sec->second.stage, sec->second.n);
            }else if (shield_dust){
                //  No status, confusion or flinch.
            }else if (kind == "status"){
                apply_status(dfn, sec->second.status, rng, &att);
            }else if (kind == "confuse"){
                if (!dfn.confused) dfn.confused = rng.randint(2, 5);
            }else if (kind == "flinch"){
                if (first && dfn.ability != "INNER_FOCUS") dfn.flinch = true;
            }
        }
        //  Touched (ABILITYEFFECT_ON_DAMAGE): one time in three for each hit,
        //  also when the move made it faint.
        if (move.contact && att.hp > 0 && (dfn.ability == "STATIC" || dfn.ability == "POISON_POINT")){
            for (int k = 0; k < landed && att.status.empty(); k++){
                if (rng.randrange(3) == 0) apply_status(att, dfn.ability == "STATIC" ? "par" : "psn", rng, &dfn);
            }
        }
        if (e == "EFFECT_SUPERPOWER"){
            change_stage(att, S_ATK, -1);
            change_stage(att, S_DF, -1);
        }
        if (e == "EFFECT_OVERHEAT") change_stage(att, S_SPA, -2);
        if (e == "EFFECT_ATTACK_UP_HIT" && rng.randrange(100) < move.chance) change_stage(att, S_ATK, 1);
        if (e == "EFFECT_DEFENSE_UP_HIT" && rng.randrange(100) < move.chance) change_stage(att, S_DF, 1);
        return;
    }
    //  Status moves.
    auto se = STAT_EFFECTS().find(effect_name(e));
    if (se != STAT_EFFECTS().end()){
        if (se->second.foe){
            if (!hits(att, dfn, move, rng)) return;
            change_stage(dfn, se->second.stage, se->second.n);
        }else{
            change_stage(att, se->second.stage, se->second.n);
        }
        return;
    }
    if (in(e, {"EFFECT_SLEEP", "EFFECT_POISON", "EFFECT_TOXIC", "EFFECT_PARALYZE", "EFFECT_WILL_O_WISP"})){
        if (e == "EFFECT_PARALYZE" && data.effectiveness(move.type, dfn.types) == 0) return;
        if (!hits(att, dfn, move, rng)) return;
        std::string s = e == "EFFECT_SLEEP" ? "slp" : e == "EFFECT_POISON" ? "psn" : e == "EFFECT_TOXIC" ? "tox"
                      : e == "EFFECT_PARALYZE" ? "par" : "brn";
        apply_status(dfn, s, rng, &att);
        return;
    }
    if (in(e, {"EFFECT_CONFUSE", "EFFECT_SWAGGER", "EFFECT_FLATTER"})){
        if (!hits(att, dfn, move, rng)) return;
        if (e == "EFFECT_SWAGGER") change_stage(dfn, S_ATK, 2);
        if (e == "EFFECT_FLATTER") change_stage(dfn, S_SPA, 1);
        if (!dfn.confused) dfn.confused = rng.randint(2, 5);
        return;
    }
    if (in(e, {"EFFECT_RESTORE_HP", "EFFECT_SOFTBOILED", "EFFECT_MORNING_SUN", "EFFECT_SYNTHESIS", "EFFECT_MOONLIGHT"})){
        att.hp = std::min(att.max_hp, att.hp + floordiv(att.max_hp, 2));
        return;
    }
    if (e == "EFFECT_REST"){
        att.hp = att.max_hp;
        att.status = "slp";
        att.sleep = 3;
        return;
    }
    if (e == "EFFECT_LEECH_SEED"){
        if (!dfn.has_type("GRASS") && hits(att, dfn, move, rng)) dfn.seeded = true;
        return;
    }
    if (e == "EFFECT_REFLECT"){
        att.reflect = 5;
        return;
    }
    if (e == "EFFECT_LIGHT_SCREEN"){
        att.light_screen = 5;
        return;
    }
    if (e == "EFFECT_HAZE"){
        att.stage.fill(0);
        dfn.stage.fill(0);
        return;
    }
    if (e == "EFFECT_FOCUS_ENERGY"){
        att.crit_stage = 2;
        return;
    }
    if (e == "EFFECT_PROTECT"){
        att.protect = rng.random() < 0.5;
        return;
    }
    if (e == "EFFECT_BELLY_DRUM"){
        if (att.hp > floordiv(att.max_hp, 2)){
            att.hp -= floordiv(att.max_hp, 2);
            att.stage[S_ATK] = 6;
        }
        return;
    }
    if (e == "EFFECT_CURSE"){
        change_stage(att, S_ATK, 1);
        change_stage(att, S_DF, 1);
        change_stage(att, S_SPE, -1);
        return;
    }
    //  Anything else: no effect in this simulation.
}

//  In the order of DoBattlerEndTurnEffects().
void end_of_turn(Mon& mon, Mon& foe, PyRandom& rng){
    if (mon.hp <= 0) return;
    if (mon.ability == "SHED_SKIN" && !mon.status.empty() && rng.randrange(3) == 0){
        mon.clear_status();
    }
    if (mon.seeded && foe.hp > 0){
        int d = std::max(1, floordiv(mon.max_hp, 8));
        d = std::min(d, mon.hp);
        mon.hp -= d;
        foe.hp = std::min(foe.max_hp, foe.hp + d);
        if (mon.hp <= 0) return;
    }
    if (mon.status == "psn" || mon.status == "brn"){
        mon.hp -= std::max(1, floordiv(mon.max_hp, 8));
    }else if (mon.status == "tox"){
        mon.hp -= std::max(1, floordiv((long long)mon.max_hp * mon.toxic, 16));
        mon.toxic += 1;
    }
    if (mon.trapped && mon.hp > 0){
        mon.trapped -= 1;
        mon.hp -= std::max(1, floordiv(mon.max_hp, 16));
    }
    mon.protect = false;
    if (mon.reflect) mon.reflect -= 1;
    if (mon.light_screen) mon.light_screen -= 1;
}

double est_damage(const Data& data, const Mon& att, const Mon& dfn, const std::string& move_id){
    const Move& move = data.move(move_id);
    const std::string& e = move.effect;
    if (ability_blocks(dfn, move)) return 0;
    if (fixed(e)){
        if (data.effectiveness(move.type, dfn.types) == 0) return 0;
        if (e == "EFFECT_LEVEL_DAMAGE" || e == "EFFECT_PSYWAVE") return att.level;
        if (e == "EFFECT_DRAGON_RAGE") return 40;
        if (e == "EFFECT_SONICBOOM") return 20;
        return floordiv(dfn.hp, 2);
    }
    if (move.power <= 1 || (e == "EFFECT_DREAM_EATER" && dfn.status != "slp")) return 0;
    if (e == "EFFECT_OHKO") return 0;
    double mult = e == "EFFECT_MULTI_HIT" ? 3 : (e == "EFFECT_DOUBLE_HIT" || e == "EFFECT_TWINEEDLE") ? 2 : 1;
    if (in(e, HALF)) mult = 0.5;
    int d = damage(data, att, dfn, move, nullptr, false, move.power);
    double acc = move.accuracy ? move.accuracy / 100.0 : 1.0;
    return d * mult * acc;
}

namespace{

bool useless(const Data& data, const Mon& att, const Mon& dfn, const std::string& move_id){
    const Move& move = data.move(move_id);
    const std::string& e = move.effect;
    if (att.pp_get(move_id, 1) <= 0) return true;
    if (ability_blocks(dfn, move)) return true;     //  AI_CheckBadMove
    std::string name = effect_name(e);
    auto se = STAT_EFFECTS().find(name);
    if (se != STAT_EFFECTS().end()){
        const Mon& mon = se->second.foe ? dfn : att;
        int st = mon.stage[(size_t)se->second.stage];
        return se->second.n > 0 ? st >= 6 : (st <= -6 || (se->second.foe && st <= -2));
    }
    if (in(e, {"EFFECT_SLEEP", "EFFECT_POISON", "EFFECT_TOXIC", "EFFECT_PARALYZE", "EFFECT_WILL_O_WISP"})){
        return !dfn.status.empty() || (e == "EFFECT_PARALYZE" && data.effectiveness(move.type, dfn.types) == 0);
    }
    if (e == "EFFECT_CONFUSE" || e == "EFFECT_SWAGGER") return dfn.confused > 0;
    if (in(e, {"EFFECT_RESTORE_HP", "EFFECT_SOFTBOILED", "EFFECT_MORNING_SUN", "EFFECT_SYNTHESIS",
               "EFFECT_MOONLIGHT", "EFFECT_REST"})){
        return att.hp * 2 > att.max_hp;
    }
    if (e == "EFFECT_LEECH_SEED") return dfn.seeded || dfn.has_type("GRASS");
    if (e == "EFFECT_REFLECT") return att.reflect > 0;
    if (e == "EFFECT_LIGHT_SCREEN") return att.light_screen > 0;
    if (e == "EFFECT_FOCUS_ENERGY") return att.crit_stage > 0;
    if (move.power > 1 && data.effectiveness(move.type, dfn.types) == 0) return true;
    if (move.power <= 1 && !fixed(e) && !in(e, {"EFFECT_HAZE", "EFFECT_PROTECT", "EFFECT_BELLY_DRUM", "EFFECT_CURSE", "EFFECT_FLATTER"})){
        return true;    //  not simulated: the AI would rarely pick it
    }
    return false;
}

#define DISCOURAGED {"EFFECT_EXPLOSION", "EFFECT_DREAM_EATER", "EFFECT_RAZOR_WIND", "EFFECT_SKY_ATTACK", \
                     "EFFECT_RECHARGE", "EFFECT_SKULL_BASH", "EFFECT_SOLAR_BEAM", "EFFECT_SPIT_UP", \
                     "EFFECT_FOCUS_PUNCH", "EFFECT_SUPERPOWER", "EFFECT_ERUPTION", "EFFECT_OVERHEAT"}
#define HEALING {"EFFECT_RESTORE_HP", "EFFECT_SOFTBOILED", "EFFECT_MORNING_SUN", "EFFECT_SYNTHESIS", \
                 "EFFECT_MOONLIGHT", "EFFECT_REST"}

}

std::string trainer_choice(const Data& data, const Mon& me, const Mon& foe, PyRandom& rng, bool smart){
    std::vector<std::string> options;
    for (const auto& m : me.moves){
        if (!useless(data, me, foe, m)) options.push_back(m);
    }
    if (options.empty()){
        for (const auto& m : me.moves){
            if (me.pp_get(m, 0) > 0) return m;
        }
        return "MOVE_STRUGGLE";
    }
    if (!smart) return rng.choice(options);
    std::vector<std::string> healing;
    for (const auto& m : options){
        if (in(data.move(m).effect, HEALING)) healing.push_back(m);
    }
    if (!healing.empty() && me.hp * 2 <= me.max_hp && rng.random() < 0.7){
        return rng.choice(healing);
    }
    std::vector<double> dmg;
    for (const auto& m : options){
        dmg.push_back(est_damage(data, me, foe, m));
    }
    //  {m: est} keeps the last value of a move listed twice.
    auto dmg_of = [&](const std::string& m){
        double v = 0;
        for (size_t i = 0; i < options.size(); i++){
            if (options[i] == m) v = dmg[i];
        }
        return v;
    };
    int best = -1;
    for (size_t i = 0; i < options.size(); i++){
        if (dmg_of(options[i]) > 0 && !in(data.move(options[i]).effect, DISCOURAGED)){
            if (best < 0 || dmg_of(options[i]) > dmg_of(options[(size_t)best])) best = (int)i;
        }
    }
    if (best >= 0){
        if (dmg_of(options[(size_t)best]) >= foe.hp) return options[(size_t)best];
        if (rng.random() < 0.8) return options[(size_t)best];
    }
    std::vector<std::string> boom, rest;
    for (const auto& m : options){
        if (data.move(m).effect == "EFFECT_EXPLOSION") boom.push_back(m);
        else rest.push_back(m);
    }
    if (!boom.empty() && me.hp * 10 < me.max_hp * 3 && rng.random() < 0.5) return boom[0];
    return rng.choice(rest.empty() ? options : rest);
}

//  The program does not know the foe's ability. It finds a move that does
//  nothing the way StoryBattleMemory::useless does: after it another one is
//  tried once, and when the first does nothing again it is left out until
//  the foe changes (or no other move does damage).
std::string lead_choice(const Data& data, const Mon& me, const Mon& foe){
    const bool leave_out = foe.blocked >= 2 || foe.blocked_last;
    std::string best;
    double best_score = -1;
    for (int pass = leave_out ? 0 : 1; pass < 2 && best_score <= 0; pass++){
        for (const auto& m : me.moves){
            if (me.pp_get(m, 0) <= 0) continue;
            if (pass == 0 && ability_blocks(foe, data.move(m))) continue;
            double s = autostory_value(data, m, me.types, &foe.types);
            if (data.move(m).type == "GROUND" && foe.ability == "LEVITATE"){
                s = 0;          //  effectiveness(): it knows who has LEVITATE.
            }
            if (in(data.move(m).effect, CHARGES_FIRST)){
                s *= 0.8;       //  best_move_slot(): the foe hits while it charges.
            }
            if (s > best_score){
                best = m;
                best_score = s;
            }
        }
    }
    //  No PP left at all: the game picks STRUGGLE itself.
    return best.empty() ? "MOVE_STRUGGLE" : best;
}

bool battle(const Data& data, Mon& lead, std::vector<Mon>& party, const std::vector<std::string>& items_in,
            PyRandom& rng, int max_turns, bool smart,
            const std::vector<std::string>& setup_in, const std::map<std::string, int>* heals_in,
            int target){
    std::vector<std::string> items = items_in;
    std::vector<std::string> setup = setup_in;
    std::map<std::string, int> heals;
    if (heals_in) heals = *heals_in;
    lead.reset_volatile();
    for (size_t index = 0; index < party.size(); index++){
        Mon& foe = party[index];
        lead.new_foe();
        comes_in(foe, lead);
        bool done = false;
        for (int turn = 0; turn < max_turns; turn++){
            std::string foe_move;
            std::string heal_item;
            for (const auto& it : items){
                auto a = ITEM_HEAL.find(it);
                if (a != ITEM_HEAL.end() && a->second && (foe.hp * 4 < foe.max_hp || foe.max_hp - foe.hp > a->second) && foe.hp > 0){
                    heal_item = it;
                    break;
                }
            }
            if (heal_item.empty()){
                foe_move = !foe.charging.empty() ? foe.charging : trainer_choice(data, foe, lead, rng, smart);
            }
            std::string my_item;
            if (lead.charging.empty() && !lead.recharge && (target == -2 || (int)index == target)){
                my_item = player_item(lead, setup, heals);
            }
            std::string lead_move;
            if (my_item.empty()){
                lead_move = !lead.charging.empty() ? lead.charging : lead_choice(data, lead, foe);
            }
            if (!my_item.empty()) use_player_item(lead, my_item, setup, heals);
            int lp = lead_move.empty() ? 6 : data.move(lead_move).priority;
            int fp = foe_move.empty() ? 6 : data.move(foe_move).priority;
            bool lead_first;
            if (fp != lp){
                lead_first = lp > fp;
            }else{
                int ls = lead.stat(SPE), fs = foe.stat(SPE);
                lead_first = ls > fs || (ls == fs && rng.random() < 0.5);
            }
            if (!heal_item.empty()){
                items.erase(std::find(items.begin(), items.end(), heal_item));
                int amount = ITEM_HEAL.at(heal_item);
                foe.hp = amount > 1000 ? foe.max_hp : std::min(foe.max_hp, foe.hp + amount);
                if (heal_item == "ITEM_FULL_RESTORE"){
                    foe.status.clear();
                    foe.confused = 0;
                }
                lead_first = true;
            }
            struct Act{ Mon* a; Mon* d; const std::string* mv; };
            Act order[2] = {{&lead, &foe, &lead_move}, {&foe, &lead, &foe_move}};
            if (!lead_first) std::swap(order[0], order[1]);
            for (int k = 0; k < 2; k++){
                Act& x = order[k];
                if (x.mv->empty() || x.a->hp <= 0 || x.d->hp <= 0) continue;
                if (can_move(*x.a, rng)) use_move(data, *x.a, *x.d, *x.mv, rng, k == 0);
                if (x.a->hp <= 0 || x.d->hp <= 0) break;
            }
            if (lead.hp > 0) end_of_turn(lead, foe, rng);
            if (foe.hp > 0) end_of_turn(foe, lead, rng);
            lead.flinch = foe.flinch = false;
            if (lead.hp <= 0) return false;
            if (foe.hp <= 0){
                done = true;
                break;
            }
        }
        if (!done) return false;
    }
    return true;
}

std::array<int, 6> random_ivs(PyRandom& rng){
    std::array<int, 6> out{};
    for (int s = 0; s < 6; s++){
        out[s] = rng.randint(0, 31);
    }
    return out;
}

Mon trainer_mon(const Data& data, const PartyMon& spec){
    int iv = floordiv((long long)spec.iv * 31, 255);
    std::vector<std::string> moves = spec.has_moves && !spec.moves.empty()
        ? spec.moves : data.default_moves(spec.species, spec.level);
    std::array<int, 6> ivs;
    ivs.fill(iv);
    Mon out(data, spec.species, spec.level, moves, ivs);
    //  Always the first ability: CreateNPCTrainerParty() makes the
    //  personality out of 0x78, 0x80 or 0x88 and the names times 256, so its
    //  lowest bit, which picks the ability, is 0.
    out.ability = data.species(spec.species).abilities.first;
    return out;
}


//  -------------------------------------------------------------- the fights

const std::map<std::string, std::string> RIVAL = {
    {"CHARMANDER", "SQUIRTLE"}, {"BULBASAUR", "CHARMANDER"}, {"SQUIRTLE", "BULBASAUR"},
};
const std::vector<Fight> FIGHTS = {
    {"BROCK", "Brock", "TRAINER_LEADER_BROCK", 0},
    {"RIVAL2", "Rival (Cerulean)", "TRAINER_RIVAL_CERULEAN_{rival}", 1},
    {"MISTY", "Misty", "TRAINER_LEADER_MISTY", 1},
    {"MISTY", "Rival (S.S. Anne)", "TRAINER_RIVAL_SS_ANNE_{rival}", 2},
    {"SURGE", "Lt. Surge", "TRAINER_LEADER_LT_SURGE", 2},
    {"ERIKA", "Erika", "TRAINER_LEADER_ERIKA", 3},
    {"ERIKA", "Giovanni (Hideout)", "TRAINER_BOSS_GIOVANNI", 4},
    {"ERIKA", "Rival (Pokemon Tower)", "TRAINER_RIVAL_POKEMON_TOWER_{rival}", 4},
    {"KOGA", "Koga", "TRAINER_LEADER_KOGA", 4},
    {"KOGA", "Rival (Silph Co.)", "TRAINER_RIVAL_SILPH_{rival}", 5},
    {"KOGA", "Giovanni (Silph Co.)", "TRAINER_BOSS_GIOVANNI_2", 5},
    {"SABRINA", "Sabrina", "TRAINER_LEADER_SABRINA", 5},
    {"BLAINE", "Blaine", "TRAINER_LEADER_BLAINE", 6},
    {"GIOVANNI", "Giovanni (Gym)", "TRAINER_LEADER_GIOVANNI", 7},
    {"GIOVANNI", "Rival (Route 22)", "TRAINER_RIVAL_ROUTE22_LATE_{rival}", 8},
    {"LEAGUE", "Lorelei", "TRAINER_ELITE_FOUR_LORELEI", 8},
    {"LEAGUE", "Bruno", "TRAINER_ELITE_FOUR_BRUNO", 8},
    {"LEAGUE", "Agatha", "TRAINER_ELITE_FOUR_AGATHA", 8},
    {"LEAGUE", "Lance", "TRAINER_ELITE_FOUR_LANCE", 8},
    {"LEAGUE", "Champion", "TRAINER_CHAMPION_FIRST_{rival}", 8},
};
const char* const CUT_AT_KEY = "SURGE";

std::string with_rival(const std::string& trainer, const std::string& starter){
    std::string out = trainer;
    size_t p = out.find("{rival}");
    if (p != std::string::npos){
        out.replace(p, 7, RIVAL.at(starter));
    }
    return out;
}


//  ------------------------------------------------------------------- Args

Args::Args(const std::vector<std::string>& args, const std::vector<std::string>& valued,
           const std::vector<std::string>& flags){
    for (size_t i = 0; i < args.size(); i++){
        const std::string& a = args[i];
        if (std::find(valued.begin(), valued.end(), a) != valued.end() && i + 1 < args.size()){
            m_values[a] = args[++i];
        }else if (std::find(flags.begin(), flags.end(), a) != flags.end()){
            m_values[a] = "1";
        }else{
            std::fprintf(stderr, "Unknown argument: %s\n", a.c_str());
            m_ok = false;
        }
    }
}
std::string Args::get(const std::string& name, const std::string& fallback) const{
    auto it = m_values.find(name);
    return it == m_values.end() ? fallback : it->second;
}
int Args::get_int(const std::string& name, int fallback) const{
    auto it = m_values.find(name);
    return it == m_values.end() ? fallback : std::atoi(it->second.c_str());
}
double Args::get_double(const std::string& name, double fallback) const{
    auto it = m_values.find(name);
    return it == m_values.end() ? fallback : std::strtod(it->second.c_str(), nullptr);
}
bool Args::flag(const std::string& name) const{
    return m_values.count(name) != 0;
}


}
}
}
