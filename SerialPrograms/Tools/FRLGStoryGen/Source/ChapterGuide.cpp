/*  FRLG Story Generator: the guide to the AutoStory's chapters (chapter_guide.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  docs/FRLG-AUTOSTORY.md, made from the story: for each segment (the
 *  "Start at segment" option of the program) its name as the option shows
 *  it, where the player stands when it starts (where the segment before it
 *  saved), and what it does. The plan pictures of guide/START-POSITIONS.md
 *  are shown where that page has the segment. Byte for byte as
 *  chapter_guide.py writes it.
 *
 */

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "Decomp.h"
#include "ChapterGuide.h"
#include "Spec.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

using Variants = std::optional<std::vector<std::string>>;     //  nullopt: None

const std::vector<std::string>& ALL(){
    return Spec::STARTERS;
}
size_t all_index(const std::string& v){
    const std::vector<std::string>& all = ALL();
    auto it = std::find(all.begin(), all.end(), v);
    if (it == all.end()){
        throw std::runtime_error("Not a starter: " + v);
    }
    return (size_t)(it - all.begin());
}
void sort_by_all(std::vector<std::string>& v){
    std::stable_sort(v.begin(), v.end(), [](const std::string& a, const std::string& b){
        return all_index(a) < all_index(b);
    });
}
std::set<std::string> as_set(const std::vector<std::string>& v){
    return std::set<std::string>(v.begin(), v.end());
}

std::string starter_name(const std::string& v);

const char* chapter_name(int64_t c){
    static const char* const NAMES[] = {
        "Pallet Town to the Pok\xC3\xA9" "dex",
        "Viridian Forest and Brock",
        "Mt. Moon, Bill and Misty",
        "S.S. Anne and Lt. Surge",
        "Rock Tunnel and Erika",
        "Rocket Hideout and Pok\xC3\xA9mon Tower",
        "Snorlax, Safari Zone and Koga",
        "Silph Co. and Sabrina",
        "Cinnabar Island and Blaine",
        "Giovanni and Victory Road",
        "Elite Four and Champion",
        "Master Ball, Zapdos and Articuno",
        "Sevii Islands 1-3 and Moltres",
        "The League again for prize money",
        "Pok\xC3\xA9" "dex: 60 species",
        "National Pok\xC3\xA9" "dex and EXP. SHARE",
        "The Ruby",
        "The Sapphire",
        "Suicune",
        "Mewtwo",
        "Pok\xC3\xA9" "dex collection",
    };
    return c >= 0 && c < (int64_t)(sizeof(NAMES) / sizeof(NAMES[0])) ? NAMES[c] : "";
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
std::string replaced(std::string s, const std::string& a, const std::string& b){
    size_t p = 0;
    while ((p = s.find(a, p)) != std::string::npos){
        s.replace(p, a.size(), b);
        p += b.size();
    }
    return s;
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
bool is_upper(char c){ return c >= 'A' && c <= 'Z'; }
bool is_lower(char c){ return c >= 'a' && c <= 'z'; }
bool is_digit(char c){ return c >= '0' && c <= '9'; }
char to_upper(char c){ return is_lower(c) ? (char)(c - 'a' + 'A') : c; }
char to_lower(char c){ return is_upper(c) ? (char)(c - 'A' + 'a') : c; }
std::string lower(std::string s){
    for (char& c : s){
        c = to_lower(c);
    }
    return s;
}
std::string capitalize(const std::string& s){
    std::string out = s;
    for (size_t i = 0; i < out.size(); i++){
        out[i] = i == 0 ? to_upper(out[i]) : to_lower(out[i]);
    }
    return out;
}
std::string title(const std::string& s){
    std::string out = s;
    bool prev = false;
    for (char& c : out){
        c = prev ? to_lower(c) : to_upper(c);
        prev = is_upper(c) || is_lower(c);
    }
    return out;
}
std::string fmt_int(int64_t x){
    return std::to_string(x);
}

std::string starter_name(const std::string& v){
    if (v == "BULBASAUR") return "Bulbasaur";
    if (v == "SQUIRTLE") return "Squirtle";
    if (v == "CHARMANDER") return "Charmander";
    return capitalize(v);
}

//  The text of a string value; "" for None or a missing key.
std::string text_of(const Json* j){
    return j == nullptr || j->is_null() ? "" : j->as_string();
}
bool has(const Json& obj, const char* key){
    return obj.get(key) != nullptr;
}
bool truthy(const Json* j){
    return j != nullptr && j->truthy();
}


//  ---------------------------------------------------------------- names
//  MAP_VIRIDIAN_CITY_POKEMON_CENTER_1F -> Viridian City Pok\xC3\xA9mon Center.
std::string place(const std::string& map_id){
    if (map_id.empty()){
        return "?";
    }
    std::string name = starts_with(map_id, "MAP_") ? map_id.substr(4) : map_id;
    name = replaced(name, "HEAL_LOCATION_", "");
    static const std::regex route(R"(ROUTE(\d+))");
    static const std::regex floor(R"(B?\d+F|\d+R)");
    std::vector<std::string> words;
    for (const std::string& w : split(name, "_")){
        std::smatch m;
        if (std::regex_match(w, m, route)){
            words.push_back("Route " + m[1].str());
        }else if (std::regex_match(w, floor)){
            words.push_back(w);
        }else if (w == "SS"){
            words.push_back("S.S.");
        }else if (w == "MT"){
            words.push_back("Mt.");
        }else if (w == "POKEMON"){
            words.push_back("Pok\xC3\xA9mon");
        }else{
            words.push_back(capitalize(w));
        }
    }
    std::string text = join(words, " ");
    text = replaced(text, "Pok\xC3\xA9mon Center 1F", "Pok\xC3\xA9mon Center");
    text = replaced(text, "Pok\xC3\xA9mon Center 2F", "Pok\xC3\xA9mon Center (upstairs)");
    text = replaced(text, "Players House", "Player's House");
    text = replaced(text, "Rivals House", "Rival's House");
    text = replaced(text, "Professor Oaks Lab", "Professor Oak's Lab");
    text = replaced(text, "Diglett S Cave", "Diglett's Cave");
    return text;
}

//  A step label for people: kept when it is already words.
std::string readable(const std::string& label){
    if (label.empty() || contains(label, "_")){
        return "";
    }
    static const std::regex word(R"([A-Z][a-z]+)");
    if (contains(label, " ") || std::regex_match(label, word)){
        return label;
    }
    return "";
}

//  CamelCase -> words: "BadgeGuard1" -> "Badge guard 1".
std::string words(const std::string& label){
    std::string text;
    for (size_t i = 0; i < label.size(); i++){
        if (i > 0){
            char a = label[i - 1], b = label[i];
            if ((is_lower(a) && (is_upper(b) || is_digit(b))) || (is_digit(a) && is_upper(b))){
                text += ' ';
            }
        }
        text += label[i];
    }
    text = replaced(text, "_", " ");
    if (text.empty()){
        return "";
    }
    return std::string(1, to_upper(text[0])) + lower(text.substr(1));
}

std::string heal_location(const std::string& name){
    return place(replaced(name, "HEAL_LOCATION_", "MAP_"));
}

std::string plural(const std::vector<std::string>& variants){
    std::vector<std::string> names;
    for (const std::string& v : variants){
        names.push_back(starter_name(v));
    }
    if (names.size() <= 2){
        return join(names, " and ");
    }
    std::vector<std::string> head(names.begin(), names.end() - 1);
    return join(head, ", ") + " and " + names.back();
}


//  ---------------------------------------------------------------- steps
//  Lines left out of the steps that are only done if needed (the POKeDEX
//  collection has many): the way there and back, not what is done.
const char* const QUIET_IF_NEEDED[] = {"Heal at", "Save the game", "Walk to", "Talk in", "Ferry", "Seagallop", "Fly to"};
//  At most this many lines per segment.
const size_t MAX_LINES = 12;

struct Event{
    std::string text;
    Variants variants;
    bool operator==(const Event& x) const{
        return text == x.text && variants == x.variants;
    }
};

bool any_stop(const Json& only){
    for (const Json& st : only.get("steps")->items()){
        if (truthy(st.get("stop"))){
            return true;
        }
    }
    return false;
}
std::vector<std::string> strings_of(const Json& list){
    std::vector<std::string> out;
    for (const Json& x : list.items()){
        out.push_back(x.as_string());
    }
    return out;
}

//  Goes through a segment's steps: what they do (lines) and the last map.
class Walker{
public:
    Walker(std::string map_id, const std::vector<std::string>& base)
        : map(std::move(map_id))
        , m_base(as_set(base))
    {}

    void add(const std::string& text, const Variants& variants){
        if (text.empty()){
            return;
        }
        Event key{text, variants && !variants->empty() ? variants : Variants()};
        if (text != "Save the game" && std::find(events.begin(), events.end(), key) != events.end()){
            return;
        }
        if (!events.empty() && events.back() == key){
            return;
        }
        events.push_back(std::move(key));
    }
    void at(const std::string& map_id){
        if (!map_id.empty()){
            map = map_id;
            heal_before_save = false;
        }
    }

    void steps(const std::vector<Json>& steps, const Variants& variants = Variants(), bool maybe = false){
        size_t i = 0;
        while (i < steps.size()){
            if (!has(steps[i], "only")){
                step(steps[i], variants, maybe);
                i++;
                continue;
            }
            //  A run of only(...) blocks: when every starter gets the same
            //  lines from it, they are said once, without a starter.
            size_t j = i;
            while (j < steps.size() && has(steps[j], "only")){
                j++;
            }
            std::vector<Json> run(steps.begin() + (std::ptrdiff_t)i, steps.begin() + (std::ptrdiff_t)j);
            i = j;
            std::vector<std::string> who;
            if (variants){
                std::set<std::string> s = as_set(*variants);
                who.assign(s.begin(), s.end());
            }else{
                who.assign(m_base.begin(), m_base.end());
            }
            sort_by_all(who);
            std::vector<Walker> per;
            for (const std::string& v : who){
                Walker sub(map, {v});
                for (const Json& blk : run){
                    const Json& only = *blk.get("only");
                    std::vector<std::string> vs = strings_of(*only.get("variants"));
                    if (std::find(vs.begin(), vs.end(), v) != vs.end() && !any_stop(only)){
                        sub.steps(only.get("steps")->items(), Variants(), maybe);
                    }
                }
                per.push_back(std::move(sub));
            }
            bool same = !per.empty();
            for (const Walker& p : per){
                same &= p.events == per[0].events;
            }
            if (same){
                for (const Event& e : per[0].events){
                    add(e.text, variants);
                }
                if (per[0].map != map){
                    map = per[0].map;
                    heal_before_save = per[0].heal_before_save;
                }
                continue;
            }
            for (const Json& blk : run){
                step(blk, variants, maybe);
            }
        }
    }

    void step(const Json& s, const Variants& variants, bool maybe);

public:
    std::string map;
    std::vector<Event> events;
    bool heal_before_save = false;

private:
    std::set<std::string> m_base;      //  the starters the segment is played with
    std::string m_maybe = "If needed: ";
};

void Walker::step(const Json& s, const Variants& variants, bool maybe){
    std::string label = text_of(s.get("label"));
    std::string pre = maybe ? m_maybe : "";

    auto say = [&](const std::string& text){
        if (maybe && !text.empty()){
            for (const char* q : QUIET_IF_NEEDED){
                if (starts_with(text, q)){
                    return;
                }
            }
        }
        add(text.empty() ? text : pre + text, variants);
    };
    auto sub = [&](const Json& x, const char* key) -> const Json&{
        return *x.get(key);
    };

    if (const Json* only = s.get("only")){
        if (any_stop(*only)){
            return;
        }
        std::vector<std::string> inner;
        for (const std::string& x : strings_of(*only->get("variants"))){
            if (!variants || std::find(variants->begin(), variants->end(), x) != variants->end()){
                inner.push_back(x);
            }
        }
        steps(only->get("steps")->items(), as_set(inner) != m_base ? Variants(inner) : variants, maybe);
        return;
    }
    if (const Json* go = s.get("goto")){
        at(text_of(go->get("map")));
        say("Walk to " + place(text_of(go->get("map"))));
    }else if (const Json* t = s.get("talk")){
        at(text_of(t->get("map")));
        if (text_of(t->get("mode")) == "battle"){
            std::string r = readable(label);
            say("Battle: " + (r.empty() ? words(label) : r));
        }else{
            say(readable(label));
        }
    }else if (has(s, "cutscene")){
        say(readable(label));
    }else if (has(s, "battle")){
        say(!label.empty() ? "Battle: " + label : "Battle");
    }else if (has(s, "rival1")){
        say("Battle: the rival");
    }else if (const Json* heal = s.get("heal")){
        at(text_of(heal));
        say("Heal at the " + place(text_of(heal)));
        heal_before_save = true;
    }else if (has(s, "save")){
        say("Save the game");
    }else if (const Json* g = s.get("grind")){
        at(text_of(g->get("pc")));
        const Json* slot = g->get("slot");
        std::string who = slot != nullptr && !slot->is_null() ? "a team member" : "the lead";
        const Json* level = g->get("level");
        std::string text = "Train on " + place(text_of(g->get("map")));
        if (truthy(level) && !truthy(g->get("raise"))){
            text += " until " + who + " is level " + fmt_int(level->as_int());
        }
        say(text);
        heal_before_save = true;
    }else if (const Json* c = s.get("catch")){
        at(text_of(c->get("map")));
        const Json& sp = sub(*c, "species");
        std::vector<std::string> species = sp.is_array() ? strings_of(sp) : std::vector<std::string>{sp.as_string()};
        for (std::string& x : species){
            x = capitalize(x);
        }
        say("Catch " + join(species, " or ") + " in " + place(text_of(c->get("map"))));
    }else if (const Json* teach = s.get("teach")){
        const std::string move = text_of(teach->get("move"));
        say("Teach " + title(replaced(move.substr(0, move.find('|')), "_", " ")));
    }else if (has(s, "buy")){
        std::string r = readable(label);
        say(r.empty() ? "Buy at the Pok\xC3\xA9 Mart" : r);
    }else if (const Json* fly = s.get("fly")){
        say("Fly to " + heal_location(text_of(fly)));
        at(replaced(text_of(fly), "HEAL_LOCATION_", "MAP_"));
    }else if (const Json* dex = s.get("dex")){
        at(text_of(dex->get("map")));
        say("Catch new species in " + place(text_of(dex->get("map"))) + " (Pok\xC3\xA9" "dex)");
    }else if (const Json* el = s.get("elevator")){
        std::string dest = el->get("dest")->items()[0].as_string();
        at(dest);
        say("Elevator to " + place(dest));
    }else if (has(s, "boulder")){
        say("Push a boulder onto its switch");
    }else if (has(s, "probe") || has(s, "switch_puzzle")){
        std::string r = readable(label);
        say("Puzzle: " + (r.empty() ? lower(words(label.empty() ? "switches" : label)) : r));
    }else if (has(s, "hall_of_fame")){
        say("Oak, Hall of Fame, credits");
    }else if (has(s, "legendary") || has(s, "roam")){
        std::string r = readable(label);
        say(r.empty() ? "Catch the legendary Pok\xC3\xA9mon" : r);
        if (const Json* roam = s.get("roam")){
            at(text_of(roam->get("map")));
        }
    }else if (has(s, "rematch")){
        std::string r = readable(label);
        say("Rematch: " + (!r.empty() ? r : !label.empty() ? label : "trainer"));
    }else if (has(s, "seagallop")){
        say("Seagallop ferry");
    }else if (const Json* pos = s.get("pos")){
        at(text_of(pos->get("map")));
    }else if (const Json* joined = s.get("joined")){
        steps(joined->get("steps")->items(), variants, maybe);
    }else if (const Json* cs = s.get("collect_segment")){
        steps(cs->get("steps")->items(), variants, maybe);
    }else if (const Json* uf = s.get("unless_fly")){
        steps(uf->items(), variants, true);
    }else if (const Json* il = s.get("if_left")){
        steps(il->get("steps")->items(), variants, true);
    }else if (const Json* ss = s.get("short_story")){
        const std::string before = m_maybe;
        m_maybe = has(*ss, "birds")
            ? "With \"Short story\" or \"Zapdos and Articuno before the Elite Four\": "
            : "With \"Short story\": ";
        steps(ss->get("steps")->items(), variants, true);
        m_maybe = before;
    }else if (const Json* em = s.get("earn_money")){
        const std::string before = m_maybe;
        m_maybe = "With \"Earn money for the Elite Four\": ";
        for (const Json& set : em->get("sets")->items()){
            steps(set.items(), variants, true);
        }
        m_maybe = before;
    }else if (const Json* eb = s.get("early_bird")){
        const std::string before = m_maybe;
        //  The segment has nothing else, and its title says so.
        m_maybe = "";
        for (const char* part : {"shop", "trip", "after"}){
            steps(eb->get(part)->items(), variants, true);
        }
        m_maybe = before;
    }else{
        for (const char* key : {"unless_dex", "rod_wanted", "unless_owned", "unless_boxes", "unless_no_stones",
                                "unless_no_levels", "unless_stones_in_bag", "unless_collection"}){
            if (const Json* x = s.get(key)){
                steps(x->get("steps")->items(), variants, true);
                return;
            }
        }
        for (const auto& kv : s.members()){
            const Json* st = kv.second.is_object() ? kv.second.get("steps") : nullptr;
            if (st != nullptr && st->is_array()){
                steps(st->items(), variants, true);
                return;
            }
        }
        std::string text = readable(label);
        if (!text.empty()){
            say(text);
        }
    }
}


//  The starters a segment is played with: all, unless the segment is
//  one "only" for some starters and one that stops the program for the
//  others (the chapters after the Sevii Islands were that way until
//  December 2026, when Charmander alone had FLY).
std::vector<std::string> segment_variants(const Json& seg){
    const std::vector<Json>& tops = seg.get("steps")->items();
    auto has_stop_key = [](const Json& t){
        for (const Json& st : t.get("only")->get("steps")->items()){
            if (st.get("stop") != nullptr){
                return true;
            }
        }
        return false;
    };
    if (tops.size() == 2 && has(tops[0], "only") && has(tops[1], "only") && (has_stop_key(tops[0]) || has_stop_key(tops[1]))){
        for (const Json& t : tops){
            if (!has_stop_key(t)){
                return strings_of(*t.get("only")->get("variants"));
            }
        }
    }
    return ALL();
}

//  Lines that every starter has the same way lose their note.
std::vector<Event> merge_variants(const std::vector<Event>& events, const std::vector<std::string>& base){
    std::vector<Event> out;
    for (const Event& e : events){
        if (e.variants && !e.variants->empty() && !out.empty() && out.back().text == e.text
            && out.back().variants && !out.back().variants->empty()){
            std::set<std::string> u = as_set(*out.back().variants);
            u.insert(e.variants->begin(), e.variants->end());
            std::vector<std::string> joined(u.begin(), u.end());
            sort_by_all(joined);
            out.back().variants = as_set(joined) == as_set(base) ? Variants() : Variants(joined);
            continue;
        }
        out.push_back(e);
    }
    return out;
}


//  ---------------------------------------------------------------- pictures
struct Start{
    bool has_place = false;
    std::string place;
    int64_t x = 0;
    int64_t y = 0;
    std::string facing;
    bool no_save = false;
    bool has_picture = false;
    std::string picture;
};

bool read_text(const std::string& path, std::string& text){
    std::ifstream f(path, std::ios::binary);
    if (!f){
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    text = ss.str();
    return true;
}

//  START-POSITIONS.md (made from the decompilation by start_positions.py):
//  for each segment, where step 1 starts (place, tile, facing, whether the
//  game can be saved there) and its picture.
std::map<std::string, Start> start_positions(const std::string& path){
    std::map<std::string, Start> starts;
    std::string text;
    if (!read_text(path, text)){
        return starts;
    }
    text = replaced(replaced(text, "\r\n", "\n"), "\r", "\n");
    static const std::regex heading(R"(## (C\d+_\S+))");
    static const std::regex row(R"(\| \*\*1\*\* \| ([^|]+) \| \((\d+), (\d+)\) \| (\w+|-) \| ([^|]+) \|)");
    static const std::regex pic(R"(!\[(\S+) step 1(?:, [\d, ]+)?\]\((\S+)\))");
    const auto start = std::regex_constants::match_continuous;
    std::string segment;
    bool in_segment = false;
    std::vector<std::string> lines = split(text, "\n");
    if (!lines.empty() && lines.back().empty()){
        lines.pop_back();
    }
    for (const std::string& line : lines){
        std::smatch m;
        if (std::regex_search(line, m, heading, start)){
            segment = m[1].str();
            in_segment = true;
            continue;
        }
        if (!in_segment){
            continue;
        }
        if (std::regex_search(line, m, row, start)){
            Start& s = starts[segment];
            std::string p = m[1].str();
            size_t b = p.find_first_not_of(" \t\n\r\f\v");
            size_t e = p.find_last_not_of(" \t\n\r\f\v");
            s.has_place = true;
            s.place = b == std::string::npos ? "" : p.substr(b, e - b + 1);
            s.x = std::stoll(m[2].str());
            s.y = std::stoll(m[3].str());
            s.facing = m[4].str();
            s.no_save = contains(m[5].str(), "No save here");
            continue;
        }
        std::string stripped = line;
        size_t b = stripped.find_first_not_of(" \t\n\r\f\v");
        size_t e = stripped.find_last_not_of(" \t\n\r\f\v");
        stripped = b == std::string::npos ? "" : stripped.substr(b, e - b + 1);
        if (std::regex_search(stripped, m, pic, start) && segment == m[1].str()){
            Start& s = starts[segment];
            s.has_picture = true;
            s.picture = m[2].str();
        }
    }
    return starts;
}

//  START-POSITIONS.md's place names ("Pewter City Pokemon Center 1F").
std::string tidy_place(std::string text){
    text = replaced(text, "Pokemon", "Pok\xC3\xA9mon");
    if (ends_with(text, "Pok\xC3\xA9mon Center 1F")){
        text = text.substr(0, text.size() - 3);
    }
    for (const auto& ab : std::vector<std::pair<const char*, const char*>>{
            {"Players House", "Player's House"}, {"Rivals House", "Rival's House"},
            {"Professor Oaks Lab", "Professor Oak's Lab"}, {"Mt Moon", "Mt. Moon"},
            {"SSAnne", "S.S. Anne"}, {"Ss Anne", "S.S. Anne"}}){
        text = replaced(text, ab.first, ab.second);
    }
    return text;
}

//  Pictures someone adds by hand for a segment: docs/images/frlg-autostory/<SEGMENT>.png
//  (or .jpg). They must not show the game's own graphics (Nintendo's / Game Freak's).
std::string own_picture(const std::string& repo, const std::string& seg_id){
    for (const char* ext : {".png", ".jpg"}){
        std::ifstream f(join_path(repo, "docs/images/frlg-autostory/" + seg_id + ext), std::ios::binary);
        if (f){
            return "images/frlg-autostory/" + seg_id + ext;
        }
    }
    return "";
}


//  ---------------------------------------------------------------- page
struct Row{
    const Json* seg;
    std::vector<std::string> variants;
    std::vector<Event> events;
    std::string starts_at;
    std::string start_note;
};

}


std::string chapter_guide(const std::string& repo){
    const std::vector<Json>& segs = Spec::story_spec().get("segments")->items();
    std::map<std::string, Start> starts = start_positions(
        join_path(repo, "SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS.md"));
    const std::string positions_rel = "../SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/";
    std::string start_place = place(text_of(segs[0].get("start")->get("map")));
    std::string start_note = "the bedroom, where a new game starts";
    std::vector<Row> rows;
    for (const Json& seg : segs){
        std::vector<std::string> variants = segment_variants(seg);
        Walker w("", variants);
        w.steps(seg.get("steps")->items());
        rows.push_back(Row{&seg, variants, merge_variants(w.events, variants), start_place, start_note});
        if (!w.map.empty()){
            start_place = place(w.map);
            start_note = w.heal_before_save && contains(start_place, "Pok\xC3\xA9mon Center") ? "in front of the nurse" : "";
        }
    }

    std::vector<std::string> L;
    L.push_back("# FireRed/LeafGreen Auto Story: the chapters");
    L.push_back("");
    L.push_back("<!-- Made by frlg_storygen chapter-guide (SerialPrograms/Tools/FRLGStoryGen) from the story in its Source/Spec*.cpp. "
                "Do not edit by hand: change the story or the tool and run it again. -->");
    L.push_back("");
    L.push_back("What the Auto Story program does in each part of the story, and where the player is when that part "
                "starts. Use it to find where to go on after a stop or an error.");
    L.push_back("");
    L.push_back("Each part is a **segment**. Its name here is the name in the program's option **Start at segment** "
                "(for example `C1_05_BROCK: Defeat Brock (Boulder Badge)`). Every segment ends by saving the game, "
                "and the next segment starts there. A segment can also save on the way (\"save\" below, and after "
                "healing at a Pok\xC3\xA9mon Center with *Save after healing* on): the program then goes on from that "
                "step of the segment.");
    L.push_back("");
    L.push_back("## Going on after a stop or an error");
    L.push_back("");
    L.push_back("1. **Usually you change nothing.** After every save the program sets *Start at segment* and "
                "*Start at step* to that save itself. Press Start again and it goes on from the last save. This "
                "also holds when you press Stop while the game is still showing \"saved the game\".");
    L.push_back("2. **To check where the last save was**, look at the end of the log: \"The last save of this run: "
                "segment C2_05_BILL, step 9\". Every save also writes \"Saved. To go on from this save later: start "
                "at segment ..., step ...\".");
    L.push_back("3. **Your own picture of every save** is in the program's folder under "
                "`Screenshots/AutoStory/saves/<segment>.jpg`: the game's save window (place, badges, play time) "
                "at the last save of that segment. Compare it with the game when you are not sure.");
    L.push_back("4. With **Check the start against the program's last save** on (the default), a start that is "
                "not the last save stops once, says which segment and step the last save was, and is set to it.");
    L.push_back("5. **Saved by hand somewhere else?** Find the place in the list below, choose that segment with "
                "*Start at step* 1 and press Start. The program says once that it last saved somewhere else: choose "
                "the same segment and step again and press Start (or turn off *Check the start against the "
                "program's last save*). The game must be saved where that segment starts. For the exact tile, the "
                "way to face and the other steps to start at, see the start positions of "
                "[Bulbasaur](" + positions_rel + "START-POSITIONS-BULBASAUR.md), "
                "[Charmander](" + positions_rel + "START-POSITIONS.md) or "
                "[Squirtle](" + positions_rel + "START-POSITIONS-SQUIRTLE.md): the step numbers differ per starter.");
    L.push_back("");
    L.push_back("From chapter 13 on the story flies: Charizard knows FLY since Erika; with Bulbasaur and Squirtle, "
                "ZAPDOS learns it at the start of chapter 13 (HM02 from the Route 16 house). Lines marked with a "
                "starter are only done with that starter.");
    L.push_back("");
    L.push_back("Pictures: the plans come from [Start positions](" + positions_rel + "START-POSITIONS.md): drawn "
                "from the game data (light = floor, gray = blocked, green = grass, blue = water, orange = door; the "
                "red arrow is the player). Screenshots of the game itself are not in the repository (the graphics "
                "are Nintendo's and Game Freak's); your own are in `Screenshots/AutoStory/saves/`.");
    L.push_back("");
    L.push_back("## Chapters");
    L.push_back("");
    std::vector<std::pair<int64_t, std::vector<const Row*>>> chapters;
    for (const Row& r : rows){
        int64_t c = r.seg->get("chapter")->as_int();
        if (chapters.empty() || chapters.back().first != c){
            chapters.emplace_back(c, std::vector<const Row*>());
        }
        chapters.back().second.push_back(&r);
    }
    for (const auto& ch : chapters){
        std::string name = chapter_name(ch.first);
        size_t n = ch.second.size();
        L.push_back("- [Chapter " + fmt_int(ch.first) + (name.empty() ? "" : ": " + name) + "](#chapter-" + fmt_int(ch.first)
                    + ") (" + std::to_string(n) + " segment" + (n == 1 ? "" : "s") + ", from `"
                    + text_of(ch.second[0]->seg->get("id")) + "`)");
    }
    L.push_back("");

    for (const auto& ch : chapters){
        std::string name = chapter_name(ch.first);
        L.push_back("<a id=\"chapter-" + fmt_int(ch.first) + "\"></a>");
        L.push_back("");
        L.push_back("## Chapter " + fmt_int(ch.first) + (name.empty() ? "" : ": " + name));
        L.push_back("");
        L.push_back("| Start at segment | Starts at | What it does |");
        L.push_back("|---|---|---|");
        for (const Row* r : ch.second){
            const Json& seg = *r->seg;
            std::string id = text_of(seg.get("id"));
            std::string seg_title = text_of(seg.get("title"));
            std::string option = id + ": " + seg_title;
            auto it = starts.find(id);
            Start known = it == starts.end() ? Start() : it->second;
            std::string where;
            if (known.has_place){
                where = tidy_place(known.place) + ", tile (" + fmt_int(known.x) + ", " + fmt_int(known.y) + ")"
                      + (known.facing != "-" ? ", facing " + known.facing : "");
                if (known.no_save){
                    where += ". *No save here*: the segment before goes on into this one; start from that one";
                }
            }else{
                where = r->starts_at + (r->start_note.empty() ? "" : " (" + r->start_note + ")");
            }
            std::string pic = own_picture(repo, id);
            if (!pic.empty()){
                where += "<br><img src=\"" + pic + "\" width=\"200\" alt=\"" + id + "\">";
            }else if (known.has_picture){
                where += "<br><img src=\"" + positions_rel + known.picture + "\" width=\"200\" alt=\"Plan of where " + id + " starts\">";
            }
            std::vector<Event> events = r->events;
            //  Every segment ends with a save: that one is said once, above.
            if (!events.empty() && events.back().text == "Save the game"){
                events.pop_back();
            }
            std::vector<std::string> parts;
            for (const Event& e : events){
                std::string text = e.text == "Save the game" ? "save" : e.text;
                parts.push_back(text + (e.variants ? " *(" + plural(*e.variants) + ")*" : ""));
            }
            if (parts.size() > MAX_LINES){
                size_t more = parts.size() - MAX_LINES;
                parts.resize(MAX_LINES);
                parts.push_back("and " + std::to_string(more) + " more");
            }
            std::string what = parts.empty() ? seg_title : join(parts, "; ");
            if (as_set(r->variants) != as_set(ALL())){
                what = "*Only with " + plural(r->variants) + ".* " + what;
            }
            L.push_back("| <a id=\"" + lower(id) + "\"></a>`" + replaced(option, "|", "/") + "` | " + where + " | "
                        + replaced(what, "|", "/") + " |");
        }
        L.push_back("");
    }
    std::string out = join(L, "\r\n");
    while (!out.empty() && (out.back() == '\r' || out.back() == '\n')){
        out.pop_back();
    }
    return out + "\r\n";
}



}
}
