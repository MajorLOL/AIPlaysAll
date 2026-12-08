/*  FRLG Story Generator: which Pokemon one save can register (dex_availability.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Which Pokemon one save of FireRed or LeafGreen can register as caught,
 *  without trading with another game, for each starter. From pret/pokefirered:
 *  wild encounters (grass and caves, surfing, fishing, Rock Smash, Safari
 *  Zone), gifts, one-time battles (legendaries, Snorlax, ...), the roaming
 *  legendary, Game Corner prizes, in-game trades with people in the game, the
 *  Togepi egg, breeding at the Four Island Day Care, and evolutions with what
 *  each needs. The same JSON dex_availability.py writes, key order included.
 *
 */

#include <algorithm>
#include <cstdio>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Decomp.h"
#include "DexCollection.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

const char* const VERSIONS[] = {"FireRed", "LeafGreen"};
const char* const STARTERS[] = {"BULBASAUR", "CHARMANDER", "SQUIRTLE"};
const std::vector<std::pair<std::string, std::string>> ROAMER{
    {"BULBASAUR", "ENTEI"}, {"CHARMANDER", "SUICUNE"}, {"SQUIRTLE", "RAIKOU"},
};

const int STORY = 0;            //  Before the Hall of Fame / after it.
const int POST = 1;
const int KANTO_END = 151;

const char* phase_name(int phase){
    return phase == STORY ? "story" : "post-game";
}

bool is_word(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
bool is_space(char c){
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
bool starts_with(const std::string& s, const std::string& p){
    return s.compare(0, p.size(), p) == 0;
}
bool ends_with(const std::string& s, const std::string& p){
    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;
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
//  Python's str.split(sep).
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
char lower(char c){
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}
char upper(char c){
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}
bool is_alpha(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
//  Python's str.capitalize() and str.title() (ASCII).
std::string capitalize(const std::string& s){
    std::string out = s;
    for (size_t i = 0; i < out.size(); i++){
        out[i] = i == 0 ? upper(out[i]) : lower(out[i]);
    }
    return out;
}
std::string title(const std::string& s){
    std::string out = s;
    bool prev = false;
    for (char& c : out){
        c = prev ? lower(c) : upper(c);
        prev = is_alpha(c);
    }
    return out;
}

//  \[PREFIX(\w+)\]\s*=\s*\{ at p: the name (without the prefix) and where the
//  body starts.
bool block_head(const std::string& text, size_t p, const std::string& prefix, std::string& key, size_t& body){
    if (text.compare(p, 1 + prefix.size(), "[" + prefix) != 0){
        return false;
    }
    size_t b = p + 1 + prefix.size();
    size_t e = b;
    while (e < text.size() && is_word(text[e])) e++;
    if (e == b || e >= text.size() || text[e] != ']'){
        return false;
    }
    key = text.substr(b, e - b);
    e++;
    while (e < text.size() && is_space(text[e])) e++;
    if (e >= text.size() || text[e] != '=') return false;
    e++;
    while (e < text.size() && is_space(text[e])) e++;
    if (e >= text.size() || text[e] != '{') return false;
    body = e + 1;
    return true;
}
//  re.findall(r"\[PREFIX(\w+)\]\s*=\s*\{(.*?)\n    \}", text, re.S)
std::vector<std::pair<std::string, std::string>> blocks(const std::string& text, const std::string& prefix){
    std::vector<std::pair<std::string, std::string>> out;
    size_t p = 0;
    while ((p = text.find("[" + prefix, p)) != std::string::npos){
        std::string key;
        size_t body;
        if (!block_head(text, p, prefix, key, body)){
            p++;
            continue;
        }
        size_t end = text.find("\n    }", body);
        if (end == std::string::npos){
            p++;
            continue;
        }
        out.emplace_back(key, text.substr(body, end - body));
        p = end + 6;
    }
    return out;
}


//  A dict that keeps its order, as Python's.
template <typename V>
class OrderedMap{
public:
    bool has(const std::string& k) const{ return m_index.count(k) != 0; }
    const V* find(const std::string& k) const{
        auto it = m_index.find(k);
        return it == m_index.end() ? nullptr : &m_items[it->second].second;
    }
    V* find(const std::string& k){
        auto it = m_index.find(k);
        return it == m_index.end() ? nullptr : &m_items[it->second].second;
    }
    V& operator[](const std::string& k){
        auto it = m_index.find(k);
        if (it != m_index.end()){
            return m_items[it->second].second;
        }
        m_index[k] = m_items.size();
        m_items.emplace_back(k, V());
        return m_items.back().second;
    }
    const std::vector<std::pair<std::string, V>>& items() const{ return m_items; }
    std::vector<std::string> keys() const{
        std::vector<std::string> out;
        for (const auto& kv : m_items){
            out.push_back(kv.first);
        }
        return out;
    }
    size_t size() const{ return m_items.size(); }

private:
    std::vector<std::pair<std::string, V>> m_items;
    std::map<std::string, size_t> m_index;
};


struct Evo{
    std::string method;
    std::string param;
    std::string target;
};
struct Pre{
    std::string from;
    std::string method;
    std::string param;
};
struct Need{
    bool possible;
    int phase;
    std::string text;
};
struct Got{
    int phase = 0;
    std::vector<std::string> how;
    std::string via;
    int direct = -1;        //  -1: None
    std::vector<std::string> direct_how;
    std::vector<std::string> evolve;
};

bool has(const std::vector<std::string>& v, const std::string& x){
    return std::find(v.begin(), v.end(), x) != v.end();
}


class Availability{
public:
    explicit Availability(const std::string& root) : m_root(root) {}

    Json run(std::string& summary);

private:
    std::string read(const std::string& path) const{
        return read_file(join_path(m_root, path));
    }
    int nat(const std::string& sp) const{
        const int* n = m_natdex.find(sp);
        return n == nullptr ? 9999 : *n;
    }
    std::string pretty(const std::string& sp) const{
        auto it = m_names.find(sp);
        std::string n = it == m_names.end() ? sp : it->second;
        if (n == "HO-OH"){
            return "Ho-Oh";
        }
        std::vector<std::string> words = split(n, " ");
        for (std::string& w : words){
            for (size_t i = 1; i < w.size(); i++){
                w[i] = lower(w[i]);
            }
        }
        return join(words, " ");
    }
    Need evo_need(const std::string& meth, const std::string& param, const std::string& tgt) const;
    void add(const std::string& sp, Json src);
    std::string lowest(std::string sp) const{
        while (const Pre* p = m_pre.find(sp)){
            sp = p->from;
        }
        return sp;
    }
    bool can_breed(const std::string& sp) const{
        const std::vector<std::string>* eg = m_egg.find(sp);
        return eg != nullptr && !eg->empty() && !has(*eg, "UNDISCOVERED");
    }
    std::vector<std::pair<std::string, std::string>> egg_species(const std::string& parent) const;
    OrderedMap<Got> solve(const std::string& version, const std::string& starter) const;
    std::vector<std::string> line_of(const std::string& sp) const;
    std::string why_not(const std::string& sp, const std::string& version, const std::string& starter,
                        const OrderedMap<Got>& got) const;

    void read_species();
    void read_sources();

private:
    std::string m_root;
    OrderedMap<int> m_natdex;
    std::map<std::string, std::string> m_names;
    OrderedMap<std::vector<std::string>> m_egg;
    OrderedMap<std::vector<Evo>> m_evos;
    OrderedMap<Pre> m_pre;
    OrderedMap<std::vector<Json>> m_sources;
};


void Availability::read_species(){
    //  re.findall(r"^\s*NATIONAL_DEX_(\w+),", ..., re.M), without NONE.
    std::string dex = read("include/constants/pokedex.h");
    int n = 0;
    for (const std::string& raw : split(dex, "\n")){
        size_t p = 0;
        while (p < raw.size() && is_space(raw[p])) p++;
        if (raw.compare(p, 13, "NATIONAL_DEX_") != 0){
            continue;
        }
        size_t b = p + 13;
        size_t e = b;
        while (e < raw.size() && is_word(raw[e])) e++;
        if (e == b || e >= raw.size() || raw[e] != ','){
            continue;
        }
        std::string name = raw.substr(b, e - b);
        if (name == "NONE"){
            continue;
        }
        m_natdex[name] = ++n;
    }
    static const std::regex names(R"x(\[SPECIES_(\w+)\]\s*=\s*_\("([^"]*)"\))x");
    std::string text = read("src/data/text/species_names.h");
    for (auto it = std::sregex_iterator(text.begin(), text.end(), names); it != std::sregex_iterator(); ++it){
        m_names[(*it)[1].str()] = (*it)[2].str();
    }

    //  Egg groups.
    static const std::regex egg(R"(\.eggGroups\s*=\s*\{(EGG_GROUP_\w+),\s*(EGG_GROUP_\w+)\})");
    for (const auto& b : blocks(read("src/data/pokemon/species_info.h"), "SPECIES_")){
        std::smatch m;
        std::vector<std::string>& e = m_egg[b.first];
        e.clear();
        if (std::regex_search(b.second, m, egg)){
            e.push_back(m[1].str().substr(10));
            e.push_back(m[2].str().substr(10));
        }
    }

    //  Evolutions: re.findall(r"\[SPECIES_(\w+)\]\s*=\s*\{(\{.*?\})\},?\n", ..., re.S)
    std::string evo = read("src/data/pokemon/evolution.h");
    static const std::regex one(R"(\{(EVO_\w+),\s*(\w+),\s*SPECIES_(\w+)\})");
    size_t p = 0;
    while ((p = evo.find("[SPECIES_", p)) != std::string::npos){
        std::string key;
        size_t body;
        if (!block_head(evo, p, "SPECIES_", key, body) || body >= evo.size() || evo[body] != '{'){
            p++;
            continue;
        }
        size_t end = std::string::npos;
        for (size_t q = evo.find("}}", body + 1); q != std::string::npos; q = evo.find("}}", q + 1)){
            size_t r = q + 2;
            if (r < evo.size() && evo[r] == ','){
                r++;
            }
            if (r < evo.size() && evo[r] == '\n'){
                end = q;
                p = r + 1;
                break;
            }
        }
        if (end == std::string::npos){
            p++;
            continue;
        }
        std::string b = evo.substr(body, end + 1 - body);
        for (auto it = std::sregex_iterator(b.begin(), b.end(), one); it != std::sregex_iterator(); ++it){
            m_evos[key].push_back(Evo{(*it)[1].str(), (*it)[2].str(), (*it)[3].str()});
            m_pre[(*it)[3].str()] = Pre{key, (*it)[1].str(), (*it)[2].str()};
        }
    }
}

Need Availability::evo_need(const std::string& meth, const std::string& param, const std::string& tgt) const{
    static const std::vector<std::pair<std::string, std::string>> STONES{
        {"ITEM_FIRE_STONE", "Fire Stone"}, {"ITEM_WATER_STONE", "Water Stone"},
        {"ITEM_THUNDER_STONE", "Thunder Stone"}, {"ITEM_LEAF_STONE", "Leaf Stone"},
        {"ITEM_MOON_STONE", "Moon Stone"}, {"ITEM_SUN_STONE", "Sun Stone"},
    };
    bool post = nat(tgt) > KANTO_END;   //  Into a non-Kanto species: National Dex first.
    int phase = post ? POST : STORY;
    auto item_name = [&]{
        std::string s = param.size() > 5 ? param.substr(5) : "";
        replace_all(s, "_", " ");
        return title(s);
    };
    if (meth == "EVO_LEVEL"){
        return {true, phase, "level " + param};
    }
    if (meth == "EVO_FRIENDSHIP"){
        return {true, phase, "level up with high friendship (220+)"};
    }
    if (meth == "EVO_LEVEL_ATK_GT_DEF" || meth == "EVO_LEVEL_ATK_EQ_DEF" || meth == "EVO_LEVEL_ATK_LT_DEF"){
        std::string rel = meth == "EVO_LEVEL_ATK_GT_DEF" ? "Attack > Defense"
                        : meth == "EVO_LEVEL_ATK_EQ_DEF" ? "Attack = Defense" : "Attack < Defense";
        return {true, phase, "level " + param + " with " + rel};
    }
    if (meth == "EVO_ITEM"){
        for (const auto& s : STONES){
            if (s.first == param){
                //  The one Sun Stone: an item ball in Ruin Valley (Six Island),
                //  after the Hall of Fame.
                if (param == "ITEM_SUN_STONE"){
                    return {true, POST, s.second + " (the only one: Ruin Valley, Six Island)"};
                }
                return {true, phase, s.second};
            }
        }
        return {false, phase, item_name() + " (not in FireRed/LeafGreen)"};
    }
    if (meth == "EVO_TRADE"){
        return {false, phase, "trade (needs another game)"};
    }
    if (meth == "EVO_TRADE_ITEM"){
        return {false, phase, "trade holding " + item_name() + " (needs another game)"};
    }
    if (meth == "EVO_FRIENDSHIP_DAY" || meth == "EVO_FRIENDSHIP_NIGHT"){
        return {false, phase, std::string("friendship by ") + (ends_with(meth, "DAY") ? "day" : "night")
                              + ": no clock in FireRed/LeafGreen"};
    }
    return {false, phase, meth};
}


//  A source: kind, where, phase, needs (list of text), version (None: both),
//  starter (None: all), requested (species given in a trade), choice (text);
//  the keys in the order dex_availability.py's add() gives them.
void Availability::add(const std::string& sp, Json src){
    if (!src.get("version")) src["version"] = nullptr;
    if (!src.get("starter")) src["starter"] = nullptr;
    if (!src.get("needs")) src["needs"] = arr();
    if (!src.get("choice")) src["choice"] = nullptr;
    if (!src.get("requested")) src["requested"] = nullptr;
    m_sources[sp].push_back(std::move(src));
}

Json strings(const std::vector<std::string>& v){
    Json out = arr();
    for (const std::string& s : v){
        out.push_back(s);
    }
    return out;
}
Json levels(int64_t a, int64_t b){
    Json out = arr();
    out.push_back(Json(a));
    out.push_back(Json(b));
    return out;
}

const char* const POST_PREFIXES[] = {"FOUR_ISLAND", "FIVE_ISLAND", "SIX_ISLAND", "SEVEN_ISLAND", "CERULEAN_CAVE"};

int map_phase(const std::string& m){
    std::string s = m.substr(4);
    for (const char* p : POST_PREFIXES){
        if (starts_with(s, p)){
            return POST;
        }
    }
    return STORY;
}

std::string map_name(const std::string& m){
    std::string s = m.substr(4);
    //  re.sub(r"ROUTE(\d+)", r"ROUTE \1", s)
    static const std::regex route(R"(ROUTE(\d+))");
    s = std::regex_replace(s, route, "ROUTE $1");
    std::vector<std::string> out;
    for (const std::string& w : split(s, "_")){
        if (w == "1F" || w == "2F" || w == "3F" || w == "B1F" || w == "B2F" || w == "B3F" || w == "B4F"){
            out.push_back(w);
        }else if (starts_with(w, "ROOM")){
            out.push_back("Room " + w.substr(4));
        }else if (w == "SSANNE"){
            out.push_back("S.S. Anne");
        }else{
            out.push_back(capitalize(w));
        }
    }
    s = join(out, " ");
    replace_all(s, "Mt ", "Mt. ");
    replace_all(s, "Pokemon", "Pok\xC3\xA9mon");
    return s;
}


void Availability::read_sources(){
    Json wild = Json::parse(read("src/data/wild_encounters.json"));
    const Json& group = wild.get("wild_encounter_groups")->items()[0];
    const Json* fish_groups = nullptr;
    for (const Json& f : group.get("fields")->items()){
        if (f.get("type")->as_string() == "fishing_mons"){
            fish_groups = f.get("groups");
        }
    }
    static const std::regex altering(R"(AlteringCave_\d)");
    for (const Json& e : group.get("encounters")->items()){
        std::string label = e.get("base_label")->as_string();
        Json version = ends_with(label, "_FireRed") ? Json("FireRed") : ends_with(label, "_LeafGreen") ? Json("LeafGreen") : Json(nullptr);
        std::string m = e.get("map")->as_string();
        //  Altering Cave: its other tables only by Mystery Gift.
        if (contains(label, "AlteringCave_") && std::regex_search(label, altering)){
            continue;
        }
        std::string where = map_name(m);
        int phase = map_phase(m);
        std::vector<std::string> base_needs;
        if (starts_with(m, "MAP_SAFARI_ZONE")){
            base_needs = {"Safari Zone"};
        }
        if (starts_with(m, "MAP_POKEMON_TOWER")){
            base_needs = {"Silph Scope"};
        }
        if (starts_with(m, "MAP_POWER_PLANT")){
            base_needs = {"Surf"};
        }
        struct Field{ const char* field; const char* method; std::vector<std::string> needs; };
        for (const Field& f : {Field{"land_mons", "grass/cave", {}}, Field{"water_mons", "surfing", {"Surf"}},
                               Field{"rock_smash_mons", "Rock Smash", {"HM06 Rock Smash"}}}){
            const Json* field = e.get(f.field);
            if (field == nullptr){
                continue;
            }
            for (const Json& slot : field->get("mons")->items()){
                std::vector<std::string> needs = base_needs;
                needs.insert(needs.end(), f.needs.begin(), f.needs.end());
                add(slot.get("species")->as_string().substr(8), obj({
                    {"kind", "wild"}, {"method", f.method}, {"where", where}, {"phase", phase},
                    {"needs", strings(needs)}, {"version", version},
                    {"levels", levels(slot.get("min_level")->as_int(), slot.get("max_level")->as_int())},
                }));
            }
        }
        if (const Json* fish = e.get("fishing_mons")){
            const std::vector<Json>& mons = fish->get("mons")->items();
            for (const auto& rod : fish_groups->members()){
                std::string rod_name = rod.first == "old_rod" ? "Old Rod" : rod.first == "good_rod" ? "Good Rod" : "Super Rod";
                for (const Json& i : rod.second.items()){
                    const Json& slot = mons[(size_t)i.as_int()];
                    std::vector<std::string> needs = base_needs;
                    needs.push_back(rod_name);
                    add(slot.get("species")->as_string().substr(8), obj({
                        {"kind", "wild"}, {"method", "fishing (" + rod_name + ")"}, {"where", where}, {"phase", phase},
                        {"needs", strings(needs)}, {"version", version},
                        {"levels", levels(slot.get("min_level")->as_int(), slot.get("max_level")->as_int())},
                    }));
                }
            }
        }
    }

    //  One-time battles (catchable). The Pokemon Tower's Marowak is a ghost: it
    //  cannot be caught.
    struct Static{ const char* sp; const char* where; int phase; std::vector<std::string> needs; int level; };
    const Static statics[] = {
        {"ARTICUNO", "Seafoam Islands B4F", STORY, {"Surf", "Strength"}, 50},
        {"ZAPDOS", "Power Plant", STORY, {"Surf"}, 50},
        {"MOLTRES", "Mt. Ember summit", STORY, {"Rock Smash", "Strength"}, 50},
        {"MEWTWO", "Cerulean Cave B1F", POST, {"Surf", "after the Sapphire is given to Celio"}, 70},
        {"SNORLAX", "Route 12", STORY, {"Pok\xC3\xA9 Flute"}, 30},
        {"SNORLAX", "Route 16", STORY, {"Pok\xC3\xA9 Flute"}, 30},
        {"ELECTRODE", "Power Plant (2 Pok\xC3\xA9 Ball look-alikes)", STORY, {"Surf"}, 34},
        {"HYPNO", "Berry Forest, Three Island", STORY, {}, 30},
    };
    for (const Static& s : statics){
        add(s.sp, obj({{"kind", "static"}, {"method", "one-time battle"}, {"where", s.where}, {"phase", s.phase},
                       {"needs", strings(s.needs)}, {"levels", levels(s.level, s.level)}}));
    }
    //  The Switch version gives the Mystic Ticket and the Aurora Ticket after
    //  the Hall of Fame (on a GBA they came only from events): the ferry from
    //  Vermilion goes to Navel Rock and Birth Island.
    struct Ticket{ const char* sp; const char* where; const char* ticket; int level; };
    const Ticket tickets[] = {
        {"LUGIA", "Navel Rock (base)", "Mystic Ticket", 70},
        {"HO_OH", "Navel Rock (summit)", "Mystic Ticket", 70},
        {"DEOXYS", "Birth Island", "Aurora Ticket", 30},
    };
    for (const Ticket& t : tickets){
        add(t.sp, obj({{"kind", "static"}, {"method", "one-time battle"}, {"where", t.where}, {"phase", POST},
                       {"needs", strings({std::string(t.ticket) + " (Switch version: given after the Hall of Fame)"})},
                       {"levels", levels(t.level, t.level)}}));
    }
    for (const auto& r : ROAMER){
        add(r.second, obj({{"kind", "roaming"}, {"method", "roams Kanto's routes"},
                           {"where", "Kanto (after the Sapphire is given to Celio)"}, {"phase", POST},
                           {"needs", strings({"Master Ball advised"})}, {"starter", r.first}, {"levels", levels(50, 50)}}));
    }

    //  Gifts.
    for (const char* st : STARTERS){
        add(st, obj({{"kind", "gift"}, {"method", "starter"}, {"where", "Professor Oak's Lab"}, {"phase", STORY},
                     {"starter", st}, {"levels", levels(5, 5)}}));
    }
    auto gift = [&](const char* sp, const char* method, const char* where, int lvl){
        add(sp, obj({{"kind", "gift"}, {"method", method}, {"where", where}, {"phase", STORY}, {"levels", levels(lvl, lvl)}}));
    };
    auto choice = [&](const char* sp, const char* method, const char* where, const char* ch, int lvl){
        add(sp, obj({{"kind", "gift"}, {"method", method}, {"where", where}, {"phase", STORY},
                     {"choice", ch}, {"levels", levels(lvl, lvl)}}));
    };
    gift("MAGIKARP", "bought (\xC2\xA5" "500)", "Route 4 Pok\xC3\xA9mon Center", 5);
    gift("EEVEE", "gift", "Celadon Condominiums roof", 25);
    gift("LAPRAS", "gift", "Silph Co. 7F", 25);
    choice("HITMONLEE", "gift", "Saffron Fighting Dojo", "Hitmonlee or Hitmonchan at the Dojo", 25);
    choice("HITMONCHAN", "gift", "Saffron Fighting Dojo", "Hitmonlee or Hitmonchan at the Dojo", 25);
    choice("OMANYTE", "Helix Fossil revived", "Cinnabar Lab", "Helix Fossil or Dome Fossil at Mt. Moon", 5);
    choice("KABUTO", "Dome Fossil revived", "Cinnabar Lab", "Helix Fossil or Dome Fossil at Mt. Moon", 5);
    gift("AERODACTYL", "Old Amber revived", "Cinnabar Lab", 5);
    add("TOGEPI", obj({{"kind", "egg"}, {"method", "egg (gift)"}, {"where", "Water Labyrinth, Five Island"}, {"phase", POST},
                       {"needs", strings({"a Pok\xC3\xA9mon with high friendship to show"})}, {"levels", levels(5, 5)}}));

    //  Game Corner prizes (Celadon), per version.
    const std::vector<std::pair<const char*, std::vector<std::pair<const char*, int>>>> prizes{
        {"FireRed", {{"ABRA", 9}, {"CLEFAIRY", 8}, {"DRATINI", 18}, {"SCYTHER", 25}, {"PORYGON", 26}}},
        {"LeafGreen", {{"ABRA", 7}, {"CLEFAIRY", 12}, {"PINSIR", 18}, {"DRATINI", 24}, {"PORYGON", 18}}},
    };
    for (const auto& v : prizes){
        for (const auto& s : v.second){
            add(s.first, obj({{"kind", "prize"}, {"method", "Game Corner prize"}, {"where", "Celadon Game Corner"},
                              {"phase", STORY}, {"needs", strings({"coins"})}, {"version", v.first},
                              {"levels", levels(s.second, s.second)}}));
        }
    }

    //  In-game trades with people in the game (no other game needed).
    static const std::map<std::string, std::string> TRADE_PLACE{
        {"MR_MIME", "Route 2 house"}, {"JYNX", "Cerulean City house"}, {"NIDORAN", "Underground Path north entrance"},
        {"FARFETCHD", "Vermilion City house"}, {"NIDORINOA", "Route 11 gate 2F"}, {"LICKITUNG", "Route 18 gate 2F"},
        {"ELECTRODE", "Cinnabar Lab lounge"}, {"TANGELA", "Cinnabar Lab lounge"}, {"SEEL", "Cinnabar Lab experiment room"},
    };
    static const std::regex species(R"(\.species\s*=\s*SPECIES_(\w+))");
    static const std::regex requested(R"(\.requestedSpecies\s*=\s*SPECIES_(\w+))");
    for (const auto& kb : blocks(read("src/data/ingame_trades.h"), "INGAME_TRADE_")){
        const std::string& body = kb.second;
        std::vector<std::pair<std::string, std::string>> parts;
        const std::string IF = "#if defined(FIRERED)";
        if (contains(body, IF)){
            std::vector<std::string> by_if = split(body, IF);
            std::vector<std::string> fr = split(by_if[1], "#elif defined(LEAFGREEN)");
            std::string lg = split(fr[1], "#endif")[0];
            std::string common = contains(fr[1], "#endif") ? by_if[0] + split(fr[1], "#endif")[1] : "";
            parts.emplace_back("FireRed", by_if[0] + fr[0] + common);
            parts.emplace_back("LeafGreen", by_if[0] + lg + common);
        }else{
            parts.emplace_back("FireRed", body);
            parts.emplace_back("LeafGreen", body);
        }
        for (const auto& vb : parts){
            std::smatch m1, m2;
            if (!std::regex_search(vb.second, m1, species) || !std::regex_search(vb.second, m2, requested)){
                throw std::runtime_error("In-game trade without species: " + kb.first);
            }
            std::string req = m2[1].str();
            auto place = TRADE_PLACE.find(kb.first);
            add(m1[1].str(), obj({{"kind", "trade"}, {"method", "in-game trade (give " + pretty(req) + ")"},
                                  {"where", place == TRADE_PLACE.end() ? kb.first : place->second}, {"phase", STORY},
                                  {"version", vb.first}, {"requested", req}}));
        }
    }
}


//  [(egg species, what the parent holds or "")].
std::vector<std::pair<std::string, std::string>> Availability::egg_species(const std::string& parent) const{
    std::string base = lowest(parent);
    //  Azurill and Wynaut only when a parent holds an incense (both in the
    //  Lost Cave, Five Island); else the egg is Marill / Wobbuffet.
    if (base == "AZURILL"){
        return {{"MARILL", ""}, {base, "Sea Incense"}};
    }
    if (base == "WYNAUT"){
        return {{"WOBBUFFET", ""}, {base, "Lax Incense"}};
    }
    return {{base, ""}};
}


//  species -> what this save can register, and how.
OrderedMap<Got> Availability::solve(const std::string& version, const std::string& starter) const{
    OrderedMap<Got> got;

    auto offer = [&](const std::string& sp, int phase, const std::string& how, const std::string& via){
        Got* cur = got.find(sp);
        bool changed = false;
        if (cur == nullptr){
            cur = &got[sp];
            cur->phase = phase;
            cur->via = via;
            changed = true;
        }else if (phase < cur->phase){
            cur->phase = phase;
            cur->via = via;
            changed = true;
        }
        if (via == "evolution"){
            if (!has(cur->evolve, how)){
                cur->evolve.push_back(how);
            }
        }else{
            if (cur->direct < 0 || phase < cur->direct){
                cur->direct = phase;
                changed = true;
            }
            if (!has(cur->direct_how, how)){
                cur->direct_how.push_back(how);
            }
        }
        if (!has(cur->how, how)){
            cur->how.push_back(how);
        }
        return changed;
    };

    bool changed = true;
    while (changed){
        changed = false;
        for (const auto& kv : m_sources.items()){
            for (const Json& s : kv.second){
                const Json& v = *s.get("version");
                const Json& st = *s.get("starter");
                if ((!v.is_null() && v.as_string() != version) || (!st.is_null() && st.as_string() != starter)){
                    continue;
                }
                int phase = (int)s.get("phase")->as_int();
                const Json& req = *s.get("requested");
                if (req.truthy()){
                    const Got* g = got.find(req.as_string());
                    if (g == nullptr){
                        continue;
                    }
                    phase = std::max(phase, g->phase);
                }
                std::string how = s.get("method")->as_string() + ": " + s.get("where")->as_string();
                const Json& needs = *s.get("needs");
                if (needs.truthy()){
                    std::vector<std::string> n;
                    for (const Json& x : needs.items()){
                        n.push_back(x.as_string());
                    }
                    how += " (needs " + join(n, ", ") + ")";
                }
                const Json& ch = *s.get("choice");
                if (ch.truthy()){
                    how += " [choice: " + ch.as_string() + "]";
                }
                changed |= offer(kv.first, phase, how, s.get("kind")->as_string());
            }
        }
        //  Evolutions.
        for (const std::string& sp : got.keys()){
            const std::vector<Evo>* evos = m_evos.find(sp);
            if (evos == nullptr){
                continue;
            }
            for (const Evo& e : *evos){
                Need n = evo_need(e.method, e.param, e.target);
                if (!n.possible){
                    continue;
                }
                int phase = std::max(n.phase, got.find(sp)->phase);
                changed |= offer(e.target, phase, "evolve " + pretty(sp) + ": " + n.text, "evolution");
            }
        }
        //  Breeding at the Four Island Day Care (with Ditto or a partner).
        if (got.has("DITTO")){
            for (const std::string& sp : got.keys()){
                if (!can_breed(sp)){
                    continue;
                }
                int phase = std::max(POST, got.find(sp)->phase);
                for (const auto& egg : egg_species(sp)){
                    std::string how = "breed " + pretty(sp) + " at the Four Island Day Care";
                    if (!egg.second.empty()){
                        how = "breed " + pretty(sp) + " holding the " + egg.second + " (Lost Cave) at the Four Island Day Care";
                    }
                    changed |= offer(egg.first, phase, how, "breeding");
                }
            }
        }
    }
    return got;
}


//  Why the rest cannot be registered.
std::vector<std::string> Availability::line_of(const std::string& sp) const{
    std::vector<std::string> out;
    std::vector<std::string> todo{lowest(sp)};
    while (!todo.empty()){
        std::string s = todo.back();
        todo.pop_back();
        out.push_back(s);
        if (const std::vector<Evo>* evos = m_evos.find(s)){
            for (const Evo& e : *evos){
                todo.push_back(e.target);
            }
        }
    }
    return out;
}

bool is_starter(const std::string& sp){
    for (const char* s : STARTERS){
        if (sp == s){
            return true;
        }
    }
    return false;
}

std::string Availability::why_not(const std::string& sp, const std::string& version, const std::string& starter,
                                  const OrderedMap<Got>& got) const{
    (void)starter;
    const Pre* pre = m_pre.find(sp);
    if (is_starter(sp) || (pre != nullptr && is_starter(pre->from)) || is_starter(lowest(sp))){
        return "another starter";
    }
    std::string other = version == VERSIONS[0] ? VERSIONS[1] : VERSIONS[0];
    std::vector<std::string> line = line_of(sp);
    bool here = false, there = false, any_got = false;
    for (const std::string& m : line){
        if (const std::vector<Json>* srcs = m_sources.find(m)){
            for (const Json& s : *srcs){
                const Json& v = *s.get("version");
                if (s.get("kind")->as_string() != "trade" && (v.is_null() || v.as_string() == version)){
                    here = true;
                }
                if (!v.is_null() && v.as_string() == other){
                    there = true;
                }
            }
        }
        any_got |= got.has(m);
    }
    if (there && !here && !any_got){
        return other + " only";
    }
    for (const auto& r : ROAMER){
        if (r.second == sp){
            return "the roaming legendary of another starter";
        }
    }
    if (pre != nullptr){
        Need n = evo_need(pre->method, pre->param, sp);
        if (!n.possible){
            return "evolves from " + pretty(pre->from) + " by " + n.text;
        }
        if (!got.has(pre->from)){
            return "its pre-evolution " + pretty(pre->from) + " cannot be registered";
        }
    }
    if (const std::vector<Json>* srcs = m_sources.find(sp)){
        for (const Json& s : *srcs){
            const Json& v = *s.get("version");
            if (v.truthy() && v.as_string() != version){
                return v.as_string() + " only";
            }
        }
    }
    if (sp == "MEW" || sp == "CELEBI" || sp == "JIRACHI"){
        return "event only (Mystery Gift)";
    }
    if (nat(sp) > 251){
        return "not in FireRed/LeafGreen (Hoenn: Ruby/Sapphire/Emerald)";
    }
    return "not in FireRed/LeafGreen (Johto: Gold/Silver/Crystal)";
}


Json Availability::run(std::string& summary){
    read_species();
    read_sources();

    std::vector<std::string> by_dex = m_natdex.keys();
    std::stable_sort(by_dex.begin(), by_dex.end(), [&](const std::string& a, const std::string& b){
        return nat(a) < nat(b);
    });

    Json out = obj({{"versions", strings({VERSIONS[0], VERSIONS[1]})},
                    {"starters", strings({STARTERS[0], STARTERS[1], STARTERS[2]})},
                    {"combos", Json::object()}});
    Json& combos = out["combos"];
    for (const char* version : VERSIONS){
        for (const char* starter : STARTERS){
            OrderedMap<Got> got = solve(version, starter);
            std::vector<std::pair<std::string, const Got*>> sorted;
            for (const auto& kv : got.items()){
                sorted.emplace_back(kv.first, &kv.second);
            }
            std::stable_sort(sorted.begin(), sorted.end(), [&](const auto& a, const auto& b){
                return nat(a.first) < nat(b.first);
            });
            int story = 0;
            Json species = Json::object();
            for (const auto& kv : sorted){
                const Got& g = *kv.second;
                story += g.phase == STORY ? 1 : 0;
                species[kv.first] = obj({
                    {"dex", nat(kv.first)}, {"name", pretty(kv.first)}, {"phase", phase_name(g.phase)},
                    {"via", g.via}, {"how", strings(g.how)},
                    {"direct", g.direct < 0 ? Json(nullptr) : Json(phase_name(g.direct))},
                    {"direct_how", strings(g.direct_how)}, {"evolve", strings(g.evolve)},
                });
            }
            Json missing = Json::object();
            for (const std::string& sp : by_dex){
                if (!got.has(sp)){
                    missing[sp] = why_not(sp, version, starter, got);
                }
            }
            std::string key = std::string(version) + "_" + starter;
            combos[key] = obj({{"count", (int64_t)got.size()}, {"story", story},
                               {"species", std::move(species)}, {"missing", std::move(missing)}});
            char line[128];
            std::snprintf(line, sizeof(line), "%s %zu story %d\n", key.c_str(), got.size(), story);
            summary += line;
        }
    }
    Json evolutions = Json::object();
    for (const auto& kv : m_evos.items()){
        Json list = arr();
        for (const Evo& e : kv.second){
            Need n = evo_need(e.method, e.param, e.target);
            list.push_back(obj({{"to", e.target}, {"method", e.method}, {"param", e.param},
                                {"possible", n.possible}, {"need", n.text}, {"phase", phase_name(n.phase)}}));
        }
        evolutions[kv.first] = std::move(list);
    }
    out["evolutions"] = std::move(evolutions);
    Json names = Json::object();
    Json dex = Json::object();
    for (const auto& kv : m_natdex.items()){
        names[kv.first] = pretty(kv.first);
        dex[kv.first] = kv.second;
    }
    out["names"] = std::move(names);
    out["dex"] = std::move(dex);
    Json sources = Json::object();
    for (const auto& kv : m_sources.items()){
        Json list = arr();
        for (const Json& s : kv.second){
            list.push_back(s);
        }
        sources[kv.first] = std::move(list);
    }
    out["sources"] = std::move(sources);
    Json pre = Json::object();
    for (const auto& kv : m_pre.items()){
        pre[kv.first] = obj({{"from", kv.second.from}, {"method", kv.second.method}, {"param", kv.second.param}});
    }
    out["pre"] = std::move(pre);
    return out;
}

}


Json dex_availability(const std::string& root, std::string& summary){
    Availability a(root);
    return a.run(summary);
}



}
}
