/*  FRLG Story Generator: the Pokedex collection table (dex_report.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  From what dex_availability() works out: the page Pokedex-Availability.md
 *  and PokemonFRLG_AutoStoryDexCollection.h, the program's Pokedex
 *  collection table, byte for byte as dex_report.py writes them.
 *
 */

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "DexCollection.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

std::string join(const std::vector<std::string>& v, const std::string& sep){
    std::string out;
    for (size_t i = 0; i < v.size(); i++){
        if (i){
            out += sep;
        }
        out += v[i];
    }
    return out;
}
std::vector<std::string> split(const std::string& s, const std::string& sep){
    std::vector<std::string> out;
    size_t p = 0;
    while (true){
        size_t q = s.find(sep, p);
        if (q == std::string::npos){
            out.push_back(s.substr(p));
            return out;
        }
        out.push_back(s.substr(p, q - p));
        p = q + sep.size();
    }
}
bool contains(const std::string& s, const std::string& p){
    return s.find(p) != std::string::npos;
}
void replace_all(std::string& s, const std::string& a, const std::string& b){
    size_t p = 0;
    while ((p = s.find(a, p)) != std::string::npos){
        s.replace(p, a.size(), b);
        p += b.size();
    }
}
std::string replaced(std::string s, const std::string& a, const std::string& b){
    replace_all(s, a, b);
    return s;
}
char upper(char c){
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}
char lower(char c){
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}
std::string first_upper(const std::string& s){
    std::string out = s;
    if (!out.empty()){
        out[0] = upper(out[0]);
    }
    return out;
}
std::string text_of(const char* pattern, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
;
std::string text_of(const char* pattern, ...){
    char buf[4096];
    va_list ap;
    va_start(ap, pattern);
    std::vsnprintf(buf, sizeof(buf), pattern, ap);
    va_end(ap);
    return buf;
}
std::vector<std::string> strings_of(const Json& list){
    std::vector<std::string> out;
    for (const Json& x : list.items()){
        out.push_back(x.as_string());
    }
    return out;
}
bool has(const std::vector<std::string>& v, const std::string& x){
    return std::find(v.begin(), v.end(), x) != v.end();
}


const char* const POST_WORDS[] = {"Four Island", "Five Island", "Six Island", "Seven Island", "Cerulean Cave", "Water Labyrinth"};

//  Group "method: place (needs ...)" texts by method; places before the
//  Hall of Fame first; breeding only when nothing else.
std::string summarize(const std::vector<std::string>& hows, size_t limit = 3, size_t groups_max = 3){
    static const std::regex breed_re(R"(breed (.*?)(?: holding the .*)? at the Four Island Day Care)");
    static const std::regex how_re(R"((.*?): (.*?)( \(needs .*?\))?( \[choice: .*\])?)");
    std::vector<std::pair<std::string, std::vector<std::string>>> groups;
    auto group = [&](const std::string& label) -> std::vector<std::string>&{
        for (auto& g : groups){
            if (g.first == label){
                return g.second;
            }
        }
        groups.emplace_back(label, std::vector<std::string>());
        return groups.back().second;
    };
    std::vector<std::string> breed;
    for (const std::string& h : hows){
        std::smatch mb;
        if (std::regex_match(h, mb, breed_re)){
            breed.push_back(mb[1].str());
            continue;
        }
        std::smatch m;
        if (!std::regex_match(h, m, how_re)){
            group(h);
            continue;
        }
        std::string method = m[1].str(), place = m[2].str();
        std::string needs = m[3].matched ? m[3].str() : "";
        std::string choice = m[4].matched ? m[4].str() : "";
        if (!needs.empty()){
            needs = needs.substr(8, needs.size() - 9);
        }
        std::vector<std::string> kept;
        for (const std::string& x : split(needs, ", ")){
            if (!x.empty() && !contains(method, x)){
                kept.push_back(x);
            }
        }
        needs = join(kept, ", ");
        std::string label = first_upper(method) + (needs.empty() ? "" : " (" + needs + ")") + choice;
        std::vector<std::string>& g = group(label);
        if (!has(g, place)){
            g.push_back(place);
        }
    }
    std::vector<std::string> parts;
    for (auto& g : groups){
        std::vector<std::string> places = g.second;
        auto rank = [](const std::string& p){
            for (const char* w : POST_WORDS){
                if (contains(p, w)){
                    return 2;
                }
            }
            for (const char* w : {"One Island", "Two Island", "Three Island", "Mt. Ember"}){
                if (contains(p, w)){
                    return 1;
                }
            }
            return 0;
        };
        std::stable_sort(places.begin(), places.end(), [&](const std::string& a, const std::string& b){
            return rank(a) < rank(b);
        });
        if (places.empty()){
            parts.push_back(g.first);
            continue;
        }
        std::vector<std::string> head(places.begin(), places.begin() + (std::ptrdiff_t)std::min(limit, places.size()));
        std::string shown = join(head, ", ");
        if (places.size() > limit){
            shown += text_of(" +%d more", (int)(places.size() - limit));
        }
        parts.push_back(g.first + ": " + shown);
    }
    if (parts.size() > groups_max){
        parts.resize(groups_max);
        parts.push_back("\xE2\x80\xA6");
    }
    if (parts.empty() && !breed.empty()){
        std::vector<std::string> inc;
        for (const std::string& h : hows){
            if (contains(h, "holding the")){
                inc.push_back(h);
            }
        }
        if (!inc.empty()){
            parts.push_back(first_upper(inc[0]));
        }else{
            std::set<std::string> uniq(breed.begin(), breed.end());
            parts.push_back("Breed " + join(std::vector<std::string>(uniq.begin(), uniq.end()), " or ") + " at the Four Island Day Care");
        }
    }
    return join(parts, "; ");
}


struct PlanRow{
    std::string src;
    int copies;
    std::vector<std::string> steps;
    const Json* entry;
};


class Report{
public:
    explicit Report(const Json& d)
        : m_d(d)
        , C(*m_d.get("combos"))
        , NAME(*m_d.get("names"))
        , DEX(*m_d.get("dex"))
        , PRE(*m_d.get("pre"))
        , EVOS(*m_d.get("evolutions"))
    {
        for (const Json& v : m_d.get("versions")->items()){
            V.push_back(v.as_string());
        }
        for (const Json& s : m_d.get("starters")->items()){
            ST.push_back(s.as_string());
        }
        for (const std::string& v : V){
            for (const std::string& s : ST){
                COMBOS.emplace_back(v, s);
            }
        }
    }

    void write(std::string& markdown, std::string& header);

private:
    static std::string key(const std::string& v, const std::string& s){
        return v + "_" + s;
    }
    const Json& combo(const std::string& v, const std::string& s) const{
        return *C.get(key(v, s));
    }
    const Json& species(const std::string& v, const std::string& s) const{
        return *combo(v, s).get("species");
    }
    std::string name(const std::string& sp) const{
        const Json* n = NAME.get(sp);
        return n == nullptr ? sp : n->as_string();
    }
    int dex(const std::string& sp) const{
        const Json* n = DEX.get(sp);
        if (n == nullptr){
            throw std::runtime_error("Not in the Pokedex: " + sp);
        }
        return (int)n->as_int();
    }
    std::string pre_from(const std::string& sp) const{
        const Json* p = PRE.get(sp);
        return p == nullptr ? "" : p->get("from")->as_string();
    }
    void sort_by_dex(std::vector<std::string>& v) const{
        std::stable_sort(v.begin(), v.end(), [&](const std::string& a, const std::string& b){
            return dex(a) < dex(b);
        });
    }
    std::string evo_text(const std::string& sp) const;
    std::vector<PlanRow> plan(const std::string& version, const std::string& starter) const;

private:
    Json m_d;
    const Json& C;
    const Json& NAME;
    const Json& DEX;
    const Json& PRE;
    const Json& EVOS;
    std::vector<std::string> V;
    std::vector<std::string> ST;
    std::vector<std::pair<std::string, std::string>> COMBOS;
};


std::string Report::evo_text(const std::string& sp) const{
    const Json* p = PRE.get(sp);
    if (p == nullptr || !p->truthy()){
        return "";
    }
    std::string from = p->get("from")->as_string();
    if (const Json* evos = EVOS.get(from)){
        for (const Json& e : evos->items()){
            if (e.get("to")->as_string() == sp){
                bool national = e.get("phase")->as_string() == "post-game" && e.get("possible")->truthy();
                return "from " + name(from) + ": " + e.get("need")->as_string() + (national ? " (National Dex)" : "");
            }
        }
    }
    return "";
}

std::vector<PlanRow> Report::plan(const std::string& version, const std::string& starter) const{
    const Json& c = species(version, starter);
    //  Evolution-only species, by the nearest form that can be caught/got.
    std::vector<std::pair<std::string, std::vector<std::string>>> need;
    for (const auto& kv : c.members()){
        if (!kv.second.get("direct")->is_null()){
            continue;
        }
        std::string cur = kv.first;
        while (PRE.get(cur) != nullptr){
            const Json* e = c.get(pre_from(cur));
            if (e != nullptr && !e->get("direct")->is_null()){
                break;
            }
            cur = pre_from(cur);
        }
        if (PRE.get(cur) == nullptr){
            throw std::runtime_error("No pre-evolution: " + cur);
        }
        std::string src = pre_from(cur);
        bool found = false;
        for (auto& n : need){
            if (n.first == src){
                n.second.push_back(kv.first);
                found = true;
            }
        }
        if (!found){
            need.emplace_back(src, std::vector<std::string>{kv.first});
        }
    }
    //  Leaves only: a copy evolved to the last form registers the ones between.
    std::vector<PlanRow> rows;
    for (const auto& n : need){
        const std::string& src = n.first;
        const std::vector<std::string>& lst = n.second;
        std::vector<std::string> leaves;
        for (const std::string& x : lst){
            bool inner = false;
            for (const std::string& y : lst){
                inner |= PRE.get(y) != nullptr && pre_from(y) == x;
            }
            if (!inner){
                leaves.push_back(x);
            }
        }
        std::vector<std::string> sorted = leaves;
        sort_by_dex(sorted);
        std::vector<std::string> steps;
        for (const std::string& leaf : sorted){
            std::vector<std::string> path{leaf};
            while (pre_from(path.back()) != src){
                path.push_back(pre_from(path.back()));
            }
            std::reverse(path.begin(), path.end());
            std::vector<std::string> txt;
            std::string prev = src;
            for (const std::string& x : path){
                if (const Json* evos = EVOS.get(prev)){
                    for (const Json& ev : evos->items()){
                        if (ev.get("to")->as_string() == x){
                            txt.push_back(name(x) + " (" + ev.get("need")->as_string() + ")");
                        }
                    }
                }
                prev = x;
            }
            steps.push_back(join(txt, " \xE2\x86\x92 "));
        }
        if (src == "TYROGUE"){
            steps.push_back("Hitmonlee or Hitmonchan, whichever the Dojo did not give (level 20 with Attack > Defense / Attack < Defense)");
            leaves.push_back("HITMON_OTHER");
        }
        const Json* e = c.get(src);
        if (e == nullptr){
            throw std::runtime_error("Not registrable: " + src);
        }
        rows.push_back(PlanRow{src, 1 + (int)leaves.size(), steps, e});
    }
    std::stable_sort(rows.begin(), rows.end(), [&](const PlanRow& a, const PlanRow& b){
        return dex(a.src) < dex(b.src);
    });
    return rows;
}


std::string short_name(const std::string& s){
    if (s == "FireRed") return "FR";
    if (s == "LeafGreen") return "LG";
    if (s == "BULBASAUR") return "Bulb.";
    if (s == "CHARMANDER") return "Char.";
    if (s == "SQUIRTLE") return "Squi.";
    return s;
}
std::string capitalize(const std::string& s){
    std::string out = s;
    for (size_t i = 0; i < out.size(); i++){
        out[i] = i == 0 ? upper(out[i]) : lower(out[i]);
    }
    return out;
}

std::string slug_of(const std::string& n){
    std::string s;
    for (char c : n){
        s += lower(c);
    }
    replace_all(s, "\xE2\x99\x80", "-f");
    replace_all(s, "\xE2\x99\x82", "-m");
    replace_all(s, ". ", "-");
    replace_all(s, ".", "");
    replace_all(s, "'", "");
    replace_all(s, " ", "-");
    //  As Pokemon Automation has it (see gen_dex.py).
    if (s == "farfetchd"){
        s = "farfetch-d";
    }
    return s;
}

std::string cstr(std::string s){
    replace_all(s, "\xC3\xA9", "e");
    replace_all(s, "\xE2\x99\x80", " F");
    replace_all(s, "\xE2\x99\x82", " M");
    replace_all(s, "\xE2\x86\x92", "->");
    replace_all(s, "\xE2\x80\x94", "-");
    replace_all(s, "\xE2\x80\xA6", "...");
    std::string ascii;
    for (size_t i = 0; i < s.size(); i++){
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80){
            ascii += (char)c;
            continue;
        }
        //  One character, one "?" (str.encode("ascii", "replace")).
        ascii += '?';
        while (i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xC0) == 0x80){
            i++;
        }
    }
    replace_all(ascii, "\\", "\\\\");
    replace_all(ascii, "\"", "\\\"");
    return "\"" + ascii + "\"";
}


void Report::write(std::string& markdown, std::string& header){
    //  Forms that one cast of the rod brings so rarely that the table does not
    //  catch them (build 52): DRAGONAIR is 1 cast in 100 of the SUPER ROD in
    //  the Safari Zone. MAGCARGO (build 54) only in the rocks Rock Smash
    //  breaks on the bottom floor of Ruby Path. Both come by evolving.
    for (auto& combo_kv : m_d["combos"].members()){
        for (const char* form : {"DRAGONAIR", "MAGCARGO"}){
            Json& sp = combo_kv.second["species"];
            if (sp.get(form) != nullptr){
                Json& entry = sp[form];
                entry["direct"] = nullptr;
                entry["direct_how"] = Json::array();
            }
        }
    }

    std::vector<std::string> L;
    L.push_back("# Pok\xC3\xA9" "dex availability: FireRed and LeafGreen");
    L.push_back("");
    L.push_back("Which Pok\xC3\xA9mon one save can register as **caught**, for both games and all three starters. "
                "Worked out from the game's own data (pret/pokefirered: wild encounter tables, event scripts, "
                "in-game trades, evolutions, breeding), by `SerialPrograms/Scripts/PokemonFRLG/AutoStory/dex_availability.py`.");
    L.push_back("");
    L.push_back("**Counted as obtainable:** wild Pok\xC3\xA9mon (grass and caves, surfing, the three rods, Rock Smash, the Safari Zone), "
                "gifts, one-time battles (legendaries, Snorlax, the Power Plant's Electrode, Hypno in Berry Forest), the roaming "
                "legendary, Game Corner prizes, the in-game trades with people in the game (they need no other game), the Togepi "
                "egg, breeding at the Four Island Day Care, and evolutions that one game can do.");
    L.push_back("");
    L.push_back("**Not counted:** trading with another game (also every trade evolution), Mystery Gift events "
                "(Mew, Celebi, Jirachi, the other Altering Cave tables), and Pok\xC3\xA9mon that are not in these games at all.");
    L.push_back("");
    L.push_back("**Switch version:** it puts the Mystic Ticket and the Aurora Ticket in the bag after the Hall of Fame (on a GBA "
                "they came only from events), so Lugia, Ho-Oh (Navel Rock) and Deoxys (Birth Island) are counted. On a GBA the "
                "counts below are 3 lower. On Switch the roaming legendary also no longer disappears after it uses Roar.");
    L.push_back("");

    //  Summary.
    L.push_back("## Summary");
    L.push_back("");
    L.push_back("| Game | Starter | Registrable | Before the Hall of Fame | Only after it | Roaming legendary |");
    L.push_back("|---|---|---|---|---|---|");
    auto roamer = [](const std::string& s){
        return s == "BULBASAUR" ? "Entei" : s == "CHARMANDER" ? "Suicune" : "Raikou";
    };
    for (const auto& vs : COMBOS){
        const Json& c = combo(vs.first, vs.second);
        int count = (int)c.get("count")->as_int();
        int story = (int)c.get("story")->as_int();
        L.push_back(text_of("| %s | %s | **%d** | %d | %d | %s |", vs.first.c_str(), capitalize(vs.second).c_str(),
                           count - 2, story - 2, count - story, roamer(vs.second)));
    }
    L.push_back("");
    L.push_back("The numbers count one fossil: the Helix Fossil (Omanyte, Omastar) **or** the Dome Fossil (Kabuto, Kabutops) "
                "at Mt. Moon; the other is taken and never comes back. Hitmonlee and Hitmonchan are both counted: the Dojo gives "
                "one, the other (and Hitmontop) comes from breeding a Tyrogue after the Hall of Fame.");
    L.push_back("");

    //  Version differences.
    std::set<std::string> fr, lg;
    for (const auto& kv : species("FireRed", "CHARMANDER").members()){
        fr.insert(kv.first);
    }
    for (const auto& kv : species("LeafGreen", "CHARMANDER").members()){
        lg.insert(kv.first);
    }
    L.push_back("## 1. FireRed and LeafGreen");
    L.push_back("");
    L.push_back("Apart from these, both games can register exactly the same Pok\xC3\xA9mon (checked for every species).");
    L.push_back("");
    L.push_back("| Only in FireRed | How | Only in LeafGreen | How |");
    L.push_back("|---|---|---|---|");
    std::vector<std::string> fro, lgo;
    for (const std::string& s : fr){
        if (!lg.count(s)) fro.push_back(s);
    }
    for (const std::string& s : lg){
        if (!fr.count(s)) lgo.push_back(s);
    }
    sort_by_dex(fro);
    sort_by_dex(lgo);
    auto cell = [&](const std::string* sp, const std::string& v) -> std::pair<std::string, std::string>{
        if (sp == nullptr){
            return {"", ""};
        }
        const Json& e = *species(v, "CHARMANDER").get(*sp);
        std::string how = e.get("direct_how")->truthy()
            ? summarize(strings_of(*e.get("direct_how")), 2, 2)
            : join(strings_of(*e.get("evolve")), ", ");
        return {text_of("#%03d %s", dex(*sp), name(*sp).c_str()), how};
    };
    for (size_t i = 0; i < std::max(fro.size(), lgo.size()); i++){
        auto a = cell(i < fro.size() ? &fro[i] : nullptr, "FireRed");
        auto b = cell(i < lgo.size() ? &lgo[i] : nullptr, "LeafGreen");
        L.push_back("| " + a.first + " | " + a.second + " | " + b.first + " | " + b.second + " |");
    }
    L.push_back("");
    L.push_back("Version differences that are not exclusives:");
    L.push_back("");
    L.push_back("- **Game Corner prizes:** FireRed has Scyther, LeafGreen Pinsir (Abra, Clefairy, Dratini and Porygon in both, at other levels).");
    L.push_back("- **In-game trades:** Underground Path: FireRed gives Nidoran\xE2\x99\x80 for Nidoran\xE2\x99\x82, LeafGreen Nidoran\xE2\x99\x82 for Nidoran\xE2\x99\x80. "
                "Route 11 gate: FireRed gives Nidorina for Nidorino, LeafGreen Nidorino for Nidorina. Route 18 gate (Lickitung): "
                "FireRed asks for Golduck, LeafGreen for Slowbro. The others (Mr. Mime for Abra, Jynx for Poliwhirl, Farfetch'd for "
                "Spearow, Electrode for Raichu, Tangela for Venonat, Seel for Ponyta) are the same.");
    L.push_back("- **Breeding babies follow their parents:** Elekid only in FireRed (Electabuzz), Magby only in LeafGreen (Magmar).");
    L.push_back("");

    //  Starters.
    L.push_back("## 2. The starter");
    L.push_back("");
    L.push_back("The starter changes exactly two things about what one save can register (checked for every species):");
    L.push_back("");
    L.push_back("| Starter | Its line (the other two lines need another game) | Roaming legendary (the other two never appear) |");
    L.push_back("|---|---|---|");
    L.push_back("| Bulbasaur | Bulbasaur, Ivysaur, Venusaur | Entei |");
    L.push_back("| Charmander | Charmander, Charmeleon, Charizard | Suicune |");
    L.push_back("| Squirtle | Squirtle, Wartortle, Blastoise | Raikou |");
    L.push_back("");
    L.push_back("The roaming legendary starts roaming Kanto after the Sapphire is given to Celio (One Island), after the Hall of Fame.");
    L.push_back("");
    L.push_back("**HMs.** What the starter's line can learn, and what the program's team does about the rest:");
    L.push_back("");
    L.push_back("| Starter line | Cut | Fly | Surf | Strength | Flash | Rock Smash | Waterfall |");
    L.push_back("|---|---|---|---|---|---|---|---|");
    L.push_back("| Bulbasaur | \xE2\x9C\x93 | \xE2\x80\x93 | \xE2\x80\x93 | \xE2\x9C\x93 | \xE2\x9C\x93 | \xE2\x9C\x93 | \xE2\x80\x93 |");
    L.push_back("| Charmander | \xE2\x9C\x93 | \xE2\x9C\x93 (Charizard) | \xE2\x80\x93 | \xE2\x9C\x93 | \xE2\x80\x93 | \xE2\x9C\x93 | \xE2\x80\x93 |");
    L.push_back("| Squirtle | \xE2\x80\x93 | \xE2\x80\x93 | \xE2\x9C\x93 | \xE2\x9C\x93 | \xE2\x80\x93 | \xE2\x9C\x93 | \xE2\x9C\x93 |");
    L.push_back("");
    L.push_back("- **Cut** is needed before Lt. Surge: with Squirtle the program catches a helper on Route 24 \xE2\x80\x94 Oddish in FireRed, "
                "Bellsprout in LeafGreen (each game has only one of them there).");
    L.push_back("- **Surf and Strength:** Lapras (Silph Co. gift) in all three teams. **Fly:** only Charizard, so only the Charmander "
                "run flies. Flash is not needed by the route (Rock Tunnel is walked in the dark).");
    L.push_back("- The story's team: Voltorb (Route 10) and Lapras for all starters; Eevee becomes Vaporeon (Charmander), Jolteon "
                "(Bulbasaur) or Flareon (Squirtle).");
    L.push_back("");

    //  Full list.
    L.push_back("## 3. Every registrable Pok\xC3\xA9mon");
    L.push_back("");
    L.push_back("\xE2\x9C\x93 = can be registered in that game with that starter. *Post* = only after the Hall of Fame. "
                "*Evolve* = never met like this: only by evolving (see section 4).");
    L.push_back("");
    std::vector<std::string> hdr, dashes;
    for (const auto& vs : COMBOS){
        hdr.push_back(short_name(vs.first) + " " + short_name(vs.second));
        dashes.push_back("---");
    }
    L.push_back("| # | Pok\xC3\xA9mon | " + join(hdr, " | ") + " | When | How |");
    L.push_back("|---|---|" + join(dashes, "|") + "|---|---|");
    std::vector<std::string> allsp;
    {
        std::set<std::string> all;
        for (const auto& c : C.members()){
            for (const auto& kv : c.second.get("species")->members()){
                all.insert(kv.first);
            }
        }
        allsp.assign(all.begin(), all.end());
        sort_by_dex(allsp);
    }
    for (const std::string& sp : allsp){
        std::vector<std::string> marks;
        std::set<std::string> phases;
        const Json* entry = nullptr;
        for (const auto& vs : COMBOS){
            const Json* e = species(vs.first, vs.second).get(sp);
            marks.push_back(e ? "\xE2\x9C\x93" : "\xE2\x80\x93");
            if (e){
                phases.insert(e->get("phase")->as_string());
                if (entry == nullptr){
                    entry = e;
                }
            }
        }
        std::string when = phases.count("story") ? "story" : "post";
        std::string how;
        if (entry->get("direct_how")->truthy()){
            how = summarize(strings_of(*entry->get("direct_how")));
            const Json& direct = *entry->get("direct");
            if (!direct.is_null() && direct.as_string() == "post-game" && entry->get("phase")->as_string() == "story"){
                how = "Evolve (" + evo_text(sp) + "); " + how;
            }
        }else{
            how = "Evolve " + evo_text(sp);
        }
        if (sp == "OMANYTE" || sp == "OMASTAR" || sp == "KABUTO" || sp == "KABUTOPS"){
            how += " \xE2\x80\x94 *one fossil per save*";
        }
        L.push_back(text_of("| %03d | ", dex(sp)) + name(sp) + " | " + join(marks, " | ") + " | " + when + " | "
                    + replaced(how, "|", "/") + " |");
    }
    L.push_back("");

    //  Evolution catch list.
    L.push_back("## 4. Pok\xC3\xA9mon to evolve, and how many to catch");
    L.push_back("");
    L.push_back("Some Pok\xC3\xA9mon are never met in their evolved forms. Catching the first form registers only that form, so the "
                "catch list has **an extra copy for each form that must be evolved**: one copy is kept as it is, the other is "
                "trained and evolved (which registers every form on the way). A Pok\xC3\xA9mon that splits into several evolutions "
                "(Eevee, Tyrogue) needs a copy per evolution.");
    L.push_back("");
    L.push_back("Requirements: *level N* = level up to N; stones from the Celadon Dept. Store 4F (Fire, Water, Thunder, Leaf; "
                "\xC2\xA5" "2,100 each); Moon Stones: Mt. Moon 1F and B2F (hidden), Rocket Hideout B2F, Pok\xC3\xA9mon Mansion 1F (hidden), Lostelle's "
                "father (Two Island) \xE2\x80\x94 5 for the 4 needed (Nidorina, Nidorino, Clefairy, Jigglypuff); the one Sun Stone "
                "(Gloom \xE2\x86\x92 Bellossom) is in Ruin Valley, Six Island, after the Hall of Fame. "
                "*High friendship* = 220+ (walking with it, battles, vitamins). An evolution into a non-Kanto Pok\xC3\xA9mon "
                "(Crobat, Blissey, ...) needs the National Dex first (after the Hall of Fame).");
    L.push_back("");
    for (const std::string& v : V){
        L.push_back("### " + v);
        L.push_back("");
        L.push_back("| Catch / get | Copies | Evolve the extra copies into | Where the first form comes from |");
        L.push_back("|---|---|---|---|");
        for (const PlanRow& r : plan(v, "CHARMANDER")){
            if (r.src == "CHARMANDER" || r.src == "CHARMELEON"){
                continue;
            }
            std::string where = summarize(strings_of(*r.entry->get("direct_how")), 2);
            if (r.src == "EEVEE"){
                where += " \xE2\x80\x94 one gift: the extra copies by breeding it (after the Hall of Fame)";
            }
            if (r.src == "KABUTO"){
                where += " \xE2\x80\x94 one fossil: the extra copy by breeding it with a Ditto (after the Hall of Fame)";
            }
            if (r.src == "TYROGUE"){
                where += " (with Ditto)";
            }
            L.push_back("| " + name(r.src) + text_of(" | %d | ", r.copies) + join(r.steps, "<br>") + " | "
                        + replaced(where, "|", "/") + " |");
        }
        L.push_back("| *the starter* | 1 | it evolves in the story (Ivysaur/Venusaur, Charmeleon/Charizard, Wartortle/Blastoise) | "
                    "Professor Oak; a second copy to keep unevolved only by breeding after the Hall of Fame |");
        L.push_back("");
    }

    //  Not registrable.
    L.push_back("## 5. Not registrable without another game");
    L.push_back("");
    L.push_back("Kanto and Johto Pok\xC3\xA9mon (#001\xE2\x80\x93#251) that one save cannot register, and why. Of the Hoenn Pok\xC3\xA9mon "
                "(#252\xE2\x80\x93#386) only Azurill (LeafGreen), Wynaut (breeding with an incense from the Lost Cave) and Deoxys "
                "(Switch: Aurora Ticket) can be registered; the others are not in these games.");
    L.push_back("");
    L.push_back("| # | Pok\xC3\xA9mon | FireRed | LeafGreen |");
    L.push_back("|---|---|---|---|");
    {
        std::vector<std::string> all;
        for (const auto& kv : DEX.members()){
            all.push_back(kv.first);
        }
        sort_by_dex(all);
        const Json& mf = *combo("FireRed", "CHARMANDER").get("missing");
        const Json& ml = *combo("LeafGreen", "CHARMANDER").get("missing");
        for (const std::string& sp : all){
            if (dex(sp) > 251){
                continue;
            }
            std::string rf = mf.get(sp) ? mf.get(sp)->as_string() : "";
            std::string rl = ml.get(sp) ? ml.get(sp)->as_string() : "";
            if (sp == "BULBASAUR" || sp == "IVYSAUR" || sp == "VENUSAUR" || sp == "SQUIRTLE" || sp == "WARTORTLE"
                || sp == "BLASTOISE" || sp == "ENTEI" || sp == "RAIKOU"){
                rf = rl = "only with another starter";
            }
            if (sp == "CHARMANDER" || sp == "CHARMELEON" || sp == "CHARIZARD" || sp == "SUICUNE"){
                continue;
            }
            if (rf.empty() && rl.empty()){
                continue;
            }
            L.push_back(text_of("| %03d | ", dex(sp)) + name(sp) + " | " + (rf.empty() ? "\xE2\x9C\x93" : rf) + " | "
                        + (rl.empty() ? "\xE2\x9C\x93" : rl) + " |");
        }
    }
    L.push_back("");
    markdown = join(L, "\n") + "\n";

    //  C++ data for the program's Pokedex collection table. Bits of the
    //  program's Starter enum order: BULBASAUR 0, SQUIRTLE 1, CHARMANDER 2;
    //  FireRed bits 0-2, LeafGreen bits 3-5.
    auto s_bit = [](const std::string& s){
        return s == "BULBASAUR" ? 0 : s == "SQUIRTLE" ? 1 : 2;
    };
    std::vector<std::vector<PlanRow>> plans;
    for (const std::string& v : V){
        plans.push_back(plan(v, "CHARMANDER"));
    }
    std::vector<std::string> H;
    H.push_back("/*  Pokemon FRLG Autostory Dex Collection");
    H.push_back(" *");
    H.push_back(" *  From: https://github.com/PokemonAutomation/");
    H.push_back(" *");
    H.push_back(" *  GENERATED by SerialPrograms/Scripts/PokemonFRLG/AutoStory/dex_report.py from");
    H.push_back(" *  dex_availability.py (pret/pokefirered). Do not edit by hand.");
    H.push_back(" *");
    H.push_back(" *  Every Pokemon one save can register as caught without trading with");
    H.push_back(" *  another game (Switch version: the Mystic and Aurora Tickets).");
    H.push_back(" *");
    H.push_back(" */");
    H.push_back("");
    H.push_back("#ifndef PokemonAutomation_PokemonFRLG_AutoStoryDexCollection_H");
    H.push_back("#define PokemonAutomation_PokemonFRLG_AutoStoryDexCollection_H");
    H.push_back("");
    H.push_back("#include <stdint.h>");
    H.push_back("");
    H.push_back("namespace PokemonAutomation{");
    H.push_back("namespace NintendoSwitch{");
    H.push_back("namespace PokemonFRLG{");
    H.push_back("namespace AutoStoryDex{");
    H.push_back("");
    H.push_back("");
    H.push_back("struct CollectionEntry{");
    H.push_back("    uint16_t dex;           //  National POKeDEX number");
    H.push_back("    const char* slug;       //  Pokemon Automation slug");
    H.push_back("    const char* name;");
    H.push_back("    //  In which game with which starter: bit game * 3 + starter, game 0");
    H.push_back("    //  FireRed, 1 LeafGreen; starter 0 Bulbasaur, 1 Squirtle, 2 Charmander.");
    H.push_back("    uint8_t available;");
    H.push_back("    bool post_game;         //  only after the Hall of Fame");
    H.push_back("    //  Per game (FireRed, LeafGreen): copies to catch or get (1, or more");
    H.push_back("    //  to evolve the extra ones; 0: only by evolving), where and how, and");
    H.push_back("    //  what the extra copies are evolved into.");
    H.push_back("    uint8_t copies[2];");
    H.push_back("    const char* how[2];");
    H.push_back("    const char* evolve[2];");
    H.push_back("};");
    H.push_back("");
    H.push_back("inline const CollectionEntry* collection(size_t& count){");
    H.push_back("    static const CollectionEntry data[] = {");
    for (const std::string& sp : allsp){
        int mask = 0;
        for (size_t gi = 0; gi < V.size(); gi++){
            for (const std::string& s : ST){
                if (species(V[gi], s).get(sp) != nullptr){
                    mask |= 1 << (gi * 3 + (size_t)s_bit(s));
                }
            }
        }
        std::vector<int> copies;
        std::vector<std::string> how, evolve;
        bool post = true;
        for (size_t gi = 0; gi < V.size(); gi++){
            const Json* e = nullptr;
            for (const std::string& s : ST){
                if (e == nullptr){
                    e = species(V[gi], s).get(sp);
                }
            }
            if (e == nullptr){
                copies.push_back(0);
                how.push_back("");
                evolve.push_back("");
                continue;
            }
            post = post && e->get("phase")->as_string() == "post-game";
            if (sp == "CHARMANDER" || sp == "BULBASAUR" || sp == "SQUIRTLE"){
                copies.push_back(1);
                how.push_back("Professor Oak (the starter)");
                evolve.push_back("it evolves in the story");
                continue;
            }
            if (e->get("direct_how")->truthy()){
                std::string h = summarize(strings_of(*e->get("direct_how")), 2, 2);
                const PlanRow* row = nullptr;
                for (const PlanRow& r : plans[gi]){
                    if (r.src == sp){
                        row = &r;
                    }
                }
                if (row != nullptr){
                    copies.push_back(row->copies);
                    evolve.push_back(join(row->steps, "; "));
                }else{
                    copies.push_back(1);
                    evolve.push_back("");
                }
                how.push_back(h);
            }else{
                copies.push_back(0);
                how.push_back("evolve " + evo_text(sp));
                evolve.push_back("");
            }
        }
        H.push_back(text_of("        {%d, ", dex(sp)) + cstr(slug_of(name(sp))) + ", " + cstr(name(sp))
                    + text_of(", 0x%02x, %s, {%d, %d}, {", mask, post ? "true" : "false", copies[0], copies[1])
                    + cstr(how[0]) + ", " + cstr(how[1]) + "}, {" + cstr(evolve[0]) + ", " + cstr(evolve[1]) + "}},");
    }
    H.push_back("    };");
    H.push_back("    count = sizeof(data) / sizeof(data[0]);");
    H.push_back("    return data;");
    H.push_back("}");
    H.push_back("");
    H.push_back("");
    H.push_back("}");
    H.push_back("}");
    H.push_back("}");
    H.push_back("}");
    H.push_back("#endif");
    header = join(H, "\r\n") + "\r\n";
}

}


void dex_report(const Json& availability, std::string& markdown, std::string& header){
    Report r(availability);
    r.write(markdown, header);
}



}
}
