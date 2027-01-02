/*  FRLG Story Generator: the files it writes
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecRuby.h"
#include "SpecOakChallenge.h"
#include "Generate.h"
#include "Render.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  ----------------------------------------------------------------- sha1
std::string sha1_hex(const std::string& data){
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    std::string msg = data;
    uint64_t bits = (uint64_t)data.size() * 8;
    msg += '\x80';
    while (msg.size() % 64 != 56){
        msg += (char)0;
    }
    for (int i = 7; i >= 0; i--){
        msg += (char)((bits >> (i * 8)) & 0xFF);
    }
    auto rol = [](uint32_t x, int n){ return (x << n) | (x >> (32 - n)); };
    for (size_t chunk = 0; chunk < msg.size(); chunk += 64){
        uint32_t w[80];
        for (int i = 0; i < 16; i++){
            w[i] = ((uint32_t)(uint8_t)msg[chunk + 4 * i] << 24) | ((uint32_t)(uint8_t)msg[chunk + 4 * i + 1] << 16)
                 | ((uint32_t)(uint8_t)msg[chunk + 4 * i + 2] << 8) | (uint32_t)(uint8_t)msg[chunk + 4 * i + 3];
        }
        for (int i = 16; i < 80; i++){
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++){
            uint32_t f, k;
            if (i < 20){
                f = (b & c) | (~b & d);
                k = 0x5A827999;
            }else if (i < 40){
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            }else if (i < 60){
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            }else{
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rol(b, 30);
            b = a;
            a = t;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }
    char buf[41];
    for (int i = 0; i < 5; i++){
        std::snprintf(buf + 8 * i, 9, "%08x", h[i]);
    }
    return std::string(buf, 40);
}


namespace{

std::string dpad(int d){
    switch (d){
    case UP:    return "DPAD_UP";
    case DOWN:  return "DPAD_DOWN";
    case LEFT:  return "DPAD_LEFT";
    case RIGHT: return "DPAD_RIGHT";
    default:    return "DPAD_NONE";
    }
}
std::string dpad_json(const Json* d){
    if (d == nullptr || d->is_null()){
        return "DPAD_NONE";
    }
    return dpad(dir_from_name(d->as_string()));
}

//  str(s) with backslashes and quotes escaped, in quotes.
std::string cstr(const std::string& s){
    std::string out = "\"";
    for (char c : s){
        if (c == '\\' || c == '"'){
            out += '\\';
        }
        out += c;
    }
    out += '"';
    return out;
}
//  A value as Python's str() writes it (the steps' texts are strings).
std::string py_str(const Json& j){
    if (j.is_string()){
        return j.as_string();
    }
    if (j.is_null()){
        return "None";
    }
    if (j.is_bool()){
        return j.as_bool() ? "True" : "False";
    }
    return j.dump();
}

bool is_lower(char c){ return c >= 'a' && c <= 'z'; }
bool is_upper(char c){ return c >= 'A' && c <= 'Z'; }
bool is_digit(char c){ return c >= '0' && c <= '9'; }

}

//  VermilionCity_PokemonCenter_1F -> Vermilion City Pokemon Center 1F.
std::string readable_map_name(const std::string& name){
    std::vector<std::string> words;
    size_t p = 0;
    while (true){
        size_t e = name.find('_', p);
        std::string part = name.substr(p, e == std::string::npos ? std::string::npos : e - p);
        std::string w;
        for (size_t i = 0; i < part.size(); i++){
            if (i > 0){
                char a = part[i - 1];
                char b = part[i];
                bool split = (is_lower(a) && (is_upper(b) || is_digit(b)))
                    || (is_upper(a) && is_upper(b) && i + 1 < part.size() && is_lower(part[i + 1]));
                if (split){
                    w += ' ';
                }
            }
            w += part[i];
        }
        words.push_back(w);
        if (e == std::string::npos){
            break;
        }
        p = e + 1;
    }
    std::string out;
    for (size_t i = 0; i < words.size(); i++){
        out += (i ? " " : "") + words[i];
    }
    return out;
}

namespace{

int64_t int_of(const Json& st, const char* key, int64_t fallback){
    const Json* v = st.get(key);
    return v == nullptr ? fallback : v->as_int();
}

std::string fmt(const char* f, ...){
    char buf[1024];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof(buf), f, ap);
    va_end(ap);
    return buf;
}

}


std::string header_text(const std::vector<VariantStory>& results, const Decomp& decomp){
    static const std::set<std::string> DIR_STEPS{"GRIND", "RAISE", "OSCILLATE", "PACE", "HATCH", "PUSH"};
    std::vector<std::string> L{
        "/*  Pokemon FRLG Autostory Data",
        " *",
        " *  From: https://github.com/PokemonAutomation/",
        " *",
        " *  GENERATED by frlg_storygen generate (SerialPrograms/Tools/FRLGStoryGen)",
        " *  from the pret/pokefirered map data and the story in Source/Spec*.cpp. Do not edit by hand.",
        " *",
        " */",
        "",
        "#ifndef PokemonAutomation_PokemonFRLG_AutoStoryData_H",
        "#define PokemonAutomation_PokemonFRLG_AutoStoryData_H",
        "",
        "#include \"VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h\"",
        "",
        "namespace PokemonAutomation{",
        "namespace NintendoSwitch{",
        "namespace PokemonFRLG{",
        "namespace AutoStoryData{",
        "",
    };
    for (const VariantStory& vs : results){
        const std::string ns = "Data_" + vs.variant;
        const auto& legs = vs.legs;
        L.push_back("namespace " + ns + "{");
        L.push_back("");
        L.push_back("inline constexpr StoryRun RUNS[] = {");
        std::vector<size_t> run_index;
        size_t n = 0;
        for (const Leg& leg : legs){
            run_index.push_back(n);
            for (size_t i = 0; i < leg.runs.size(); i++){
                const StoryRunData& r = leg.runs[i];
                bool wall = i < leg.wall_end.size() && leg.wall_end[i];
                uint64_t slow = leg.slow[i];
                const char* k = run_kind_name(r.kind);
                if (wall){
                    L.push_back(fmt("    {%s, %d, RunKind::%s, 0x%llxull, true},", dpad(r.dir).c_str(), r.count, k, (unsigned long long)slow));
                }else if (slow){
                    L.push_back(fmt("    {%s, %d, RunKind::%s, 0x%llxull},", dpad(r.dir).c_str(), r.count, k, (unsigned long long)slow));
                }else{
                    L.push_back(fmt("    {%s, %d, RunKind::%s},", dpad(r.dir).c_str(), r.count, k));
                }
                n++;
            }
        }
        if (n == 0){
            L.push_back("    {DPAD_NONE, 0, RunKind::WALK},");
        }
        L.push_back("};");
        L.push_back("");
        std::set<std::string> map_ids;
        for (const Leg& leg : legs){
            map_ids.insert(leg.start.map);
        }
        std::map<std::string, int> map_index;
        L.push_back("inline constexpr const char* MAP_NAMES[] = {");
        for (const std::string& mid : map_ids){
            map_index[mid] = (int)map_index.size();
            L.push_back("    " + cstr(readable_map_name(decomp.map(mid).name)) + ",");
        }
        L.push_back("};");
        L.push_back("");
        L.push_back("inline constexpr StoryLeg LEGS[] = {");
        for (size_t i = 0; i < legs.size(); i++){
            const Leg& leg = legs[i];
            L.push_back(fmt("    {%s, %zu, %zu, %s, %s, %s, LegEnd::%s, %s, %s, MapPreview::%s, %s, %d, %d, %d},  //  %zu",
                cstr(leg.name).c_str(), run_index[i], leg.runs.size(),
                dpad(leg.start_facing).c_str(), dpad(leg.push).c_str(), dpad(leg.face).c_str(),
                leg.end.c_str(), leg.dark ? "true" : "false", leg.dest_dark ? "true" : "false",
                leg.preview.empty() ? "NONE" : leg.preview.c_str(), leg.run ? "true" : "false",
                map_index[leg.start.map], leg.start.x, leg.start.y, i));
        }
        L.push_back("};");
        L.push_back("");
        std::vector<int64_t> lists{0};
        std::vector<std::string> steps_out;
        std::vector<std::string> seg_out;
        for (const Json& seg : vs.segments){
            size_t first = steps_out.size();
            for (const Json& st : seg.get("steps")->items()){
                int64_t offs[3];
                int k = 0;
                for (const char* key : {"legs_to_grass", "legs_to_nurse", "legs_back"}){
                    const Json* lst = st.get(key);
                    if (lst == nullptr || lst->size() == 0){
                        offs[k++] = 0;
                        continue;
                    }
                    offs[k++] = (int64_t)lists.size();
                    lists.push_back((int64_t)lst->size());
                    for (const Json& x : lst->items()){
                        lists.push_back(x.as_int());
                    }
                }
                const Json* d = st.get("dir");
                const std::string& type = st.get("type")->as_string();
                Json text_dir;
                if ((d == nullptr || d->is_null()) && DIR_STEPS.count(type)){
                    const Json* t = st.get("text");
                    if (t != nullptr && t->truthy()){
                        text_dir = *t;
                        d = &text_dir;
                    }else{
                        d = nullptr;
                    }
                }
                const Json* label = st.get("label");
                const Json* text = st.get("text");
                steps_out.push_back(fmt("    {StepType::%s, %s, %lld, %lld, %lld, %lld, %lld, %lld, %s, %s, %lld, %lld, %lld},",
                    type.c_str(), cstr(label ? py_str(*label) : "").c_str(), (long long)int_of(st, "leg", -1),
                    (long long)int_of(st, "p0", 0), (long long)int_of(st, "p1", 0), (long long)int_of(st, "p2", -1),
                    (long long)int_of(st, "p3", 0), (long long)int_of(st, "p4", 0),
                    dpad_json(d).c_str(), cstr(text ? py_str(*text) : "").c_str(),
                    (long long)offs[0], (long long)offs[1], (long long)offs[2]));
            }
            seg_out.push_back(fmt("    {%s, %s, %lld, %s, %zu, %zu},",
                cstr(seg.get("id")->as_string()).c_str(), cstr(py_str(*seg.get("title"))).c_str(),
                (long long)seg.get("chapter")->as_int(), seg.get("has_dex")->truthy() ? "true" : "false",
                first, steps_out.size() - first));
        }
        L.push_back("inline constexpr int32_t LEG_LISTS[] = {");
        for (size_t i = 0; i < lists.size(); i += 20){
            std::string line = "    ";
            for (size_t j = i; j < lists.size() && j < i + 20; j++){
                line += (j > i ? ", " : "") + std::to_string(lists[j]);
            }
            L.push_back(line + ",");
        }
        L.push_back("};");
        L.push_back("");
        L.push_back("inline constexpr StoryStep STEPS[] = {");
        L.insert(L.end(), steps_out.begin(), steps_out.end());
        L.push_back("};");
        L.push_back("");
        L.push_back("inline constexpr StorySegment SEGMENTS[] = {");
        L.insert(L.end(), seg_out.begin(), seg_out.end());
        L.push_back("};");
        L.push_back("");
        L.push_back("}");
        L.push_back("");
        L.push_back("inline const StoryScript& story_" + vs.variant + "(){");
        L.push_back("    static const StoryScript script{");
        for (const char* a : {"RUNS", "LEGS", "LEG_LISTS", "STEPS", "SEGMENTS", "MAP_NAMES"}){
            L.push_back("        " + ns + "::" + a + ", std::size(" + ns + "::" + a + "),");
        }
        L.push_back("    };");
        L.push_back("    return script;");
        L.push_back("}");
        L.push_back("");
    }
    //  Which story data a build has: the program logs it when it starts.
    std::string joined;
    for (size_t i = 0; i < L.size(); i++){
        if (i){
            joined += '\n';
        }
        joined += L[i];
    }
    std::string digest = sha1_hex(joined).substr(0, 10);
    for (const char* line : {"//  A digest of all of the above."}){
        L.push_back(line);
    }
    L.push_back("inline constexpr const char* DATA_ID = \"" + digest + "\";");
    for (const char* line : {"", "}", "}", "}", "}", "#endif"}){
        L.push_back(line);
    }
    std::string out;
    for (const std::string& line : L){
        out += line;
        out += "\r\n";
    }
    return out;
}

std::string story_json_text(const std::vector<VariantStory>& results){
    Json all = Json::object();
    for (const VariantStory& vs : results){
        Json legs = Json::array();
        for (const Leg& l : vs.legs){
            legs.push_back(l.to_json());
        }
        Json segs = Json::array();
        for (const Json& s : vs.segments){
            segs.push_back(s);
        }
        all[vs.variant] = obj({{"legs", legs}, {"segments", segs}});
    }
    std::string out;
    all.dump_indented(out, 1);
    return out;
}

std::string story_markdown(const std::vector<VariantStory>& results, const std::string& which, const LegImages& images){
    const VariantStory* b = nullptr;
    for (const VariantStory& vs : results){
        if (vs.variant == which){
            b = &vs;
        }
    }
    if (b == nullptr){
        return "";
    }
    std::vector<std::string> L{
        "# FRLG Autostory: all segments", "",
        "Generated from the pret/pokefirered map data and the story in `Source/Spec*.cpp`.", "",
        "Run kinds: WALK = continuous, CHECKED = one step at a time, watching for a wild battle, "
        "CHECKED_TRAINER = the same for trainers, APPROACH = the same, the last moves up to a trainer "
        "that turns around (if it comes to the player, the leg ends there), BACK = back out of its line "
        "(only as far as the approach got), JUMP = ledge, SPIN = spinner tiles, SURF = surfing, "
        "DISMOUNT = off the water.",
        "",
    };
    for (const Json& seg : b->segments){
        L.push_back("## " + seg.get("id")->as_string());
        L.push_back("");
        const auto& s = seg.get("start")->items();
        const auto& e = seg.get("end")->items();
        L.push_back(py_str(*seg.get("title")) + ". Start: `" + s[0].as_string() + " (" + std::to_string(s[1].as_int()) + ","
            + std::to_string(s[2].as_int()) + ")`. End: `" + e[0].as_string() + " (" + std::to_string(e[1].as_int()) + ","
            + std::to_string(e[2].as_int()) + ")`.");
        L.push_back("");
        for (const Json& st : seg.get("steps")->items()){
            const std::string& type = st.get("type")->as_string();
            if (type == "WALK"){
                const Leg& leg = b->legs[(size_t)st.get("leg")->as_int()];
                std::string runs;
                for (const StoryRunData& r : leg.runs){
                    std::string k = run_kind_name(r.kind);
                    std::string lower;
                    for (char c : k){
                        lower += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
                    }
                    char first = (char)(dir_name(r.dir)[0] - 'a' + 'A');
                    runs += (runs.empty() ? "" : " ") + std::string(1, first) + std::to_string(r.count)
                        + (k == "WALK" ? "" : "(" + lower + ")");
                }
                std::string extra;
                if (leg.push != NO_DIR){
                    extra += std::string(" -> warp (") + dir_name(leg.push) + ")";
                }
                if (leg.end == "WARP_STEP"){
                    extra += " -> warp";
                }
                if (leg.face != NO_DIR){
                    extra += std::string(" -> face ") + dir_name(leg.face);
                }
                if (leg.end == "TRIGGER"){
                    extra += " -> trigger";
                }
                L.push_back("- WALK `" + leg.name + "`: " + (runs.empty() ? "(stand still)" : runs) + extra);
                auto im = images.find({"BULBASAUR", leg.id});
                if (im != images.end()){
                    for (const std::string& file : im->second){
                        L.push_back("  - ![](images/" + file + ")");
                    }
                }
            }else{
                const Json* label = st.get("label");
                const Json* text = st.get("text");
                L.push_back("- " + type + ": " + (label ? py_str(*label) : "")
                    + ((text != nullptr && text->truthy()) ? " (" + py_str(*text) + ")" : ""));
            }
        }
        L.push_back("");
    }
    std::string out;
    for (size_t i = 0; i < L.size(); i++){
        out += (i ? "\n" : "") + L[i];
    }
    return out;
}


namespace{
void write_file(const std::string& path, const std::string& text){
    std::ofstream f(path, std::ios::binary);
    if (!f){
        throw StoryError("Cannot write " + path);
    }
    f.write(text.data(), (std::streamsize)text.size());
}
}

int generate(const std::string& decomp_root, const std::string& out_dir, const std::string& variants, bool images){
    Decomp d(decomp_root);
    GameData gd(d);
    const Json& spec = Spec::story_spec();
    std::vector<VariantStory> results;
    bool failed = false;
    size_t p = 0;
    while (p <= variants.size()){
        size_t e = variants.find(',', p);
        if (e == std::string::npos){
            e = variants.size();
        }
        std::string variant = variants.substr(p, e - p);
        p = e + 1;
        Builder b(d, gd, variant);
        try{
            b.build(spec);
        }catch (const StoryError& ex){
            std::fprintf(stderr, "ERROR: %s\n", ex.what());
            failed = true;
            continue;
        }
        size_t steps = 0;
        for (const Json& s : b.segments){
            steps += s.get("steps")->size();
        }
        long long walk = 0, checked = 0;
        for (const Leg& l : b.legs){
            for (const StoryRunData& r : l.runs){
                walk += r.count * (r.kind == RunKind::JUMP ? 2 : 1);
            }
            checked += l.encounter_steps + l.trainer_steps;
        }
        std::printf("%-11s %3zu segments, %4zu steps, %4zu legs, %5lld tiles walked, %4lld checked steps\n",
            variant.c_str(), b.segments.size(), steps, b.legs.size(), walk, checked);
        for (const std::string& w : b.warnings){
            std::printf("  WARNING: %s\n", w.c_str());
        }
        for (const auto& sc : b.shortcut_log){
            char gain[32];
            std::snprintf(gain, sizeof(gain), sc.kind == "MAX REPEL" ? "%.1f" : "%.0f", sc.gain);
            std::printf("  SHORTCUT: %-26s %-36s %-34s %7s\n", sc.segment.c_str(), sc.label.substr(0, 36).c_str(),
                sc.kind.substr(0, 34).c_str(), gain);
        }
        if (!b.state.items.empty()){
            std::string items;
            for (const auto& kv : b.state.items){
                items += (items.empty() ? "" : ", ") + kv.first + " " + std::to_string(kv.second);
            }
            std::printf("  ITEMS LEFT: %s\n", items.c_str());
        }
        results.push_back(VariantStory{variant, std::move(b.legs), std::move(b.segments)});
    }
    if (failed){
        return 1;
    }
    std::filesystem::create_directories(out_dir);
    write_file(join_path(out_dir, "story.json"), story_json_text(results));
    write_file(join_path(out_dir, "PokemonFRLG_AutoStoryData.h"), header_text(results, d));
    LegImages leg_images;
    if (images){
        leg_images = render_images(d, results, out_dir);
    }
    std::string md = story_markdown(results, "BULBASAUR", leg_images);
    if (!md.empty()){
        write_file(join_path(out_dir, "STORY.md"), md);
    }
    return 0;
}


namespace{
//  str.replace(a, b): every time.
std::string replace_all(std::string s, const std::string& a, const std::string& b){
    size_t p = 0;
    while ((p = s.find(a, p)) != std::string::npos){
        s.replace(p, a.size(), b);
        p += b.size();
    }
    return s;
}
}

//  generate.py of PokemonRSE/AutoStory: the FRLG header writer's output, in
//  the PokemonRSE namespace with the script types taken from FRLG (to_rse()).
std::string emerald_header_text(const std::vector<VariantStory>& results, const Decomp& decomp){
    std::string text = header_text(results, decomp);
    text = replace_all(text, "Pokemon FRLG Autostory Data", "Pokemon RSE Autostory Data (Emerald)");
    text = replace_all(text, "GENERATED by frlg_storygen generate (",
                       "GENERATED by frlg_storygen generate --game emerald (");
    text = replace_all(text, "from the pret/pokefirered map data and the story in Source/Spec*.cpp",
                       "from the pret/pokeemerald map data and the story in Source/Spec_Emerald.cpp");
    text = replace_all(text, "PokemonAutomation_PokemonFRLG_AutoStoryData_H", "PokemonAutomation_PokemonRSE_AutoStoryData_H");
    text = replace_all(text, "namespace PokemonFRLG{\r\nnamespace AutoStoryData{",
                       "namespace PokemonRSE{\r\nnamespace AutoStoryData{\r\n\r\n"
                       "using PokemonFRLG::StoryRun;\r\nusing PokemonFRLG::StoryLeg;\r\n"
                       "using PokemonFRLG::StoryStep;\r\nusing PokemonFRLG::StorySegment;\r\n"
                       "using PokemonFRLG::StoryScript;\r\nusing PokemonFRLG::RunKind;\r\n"
                       "using PokemonFRLG::LegEnd;\r\nusing PokemonFRLG::MapPreview;\r\n"
                       "using PokemonFRLG::StepType;");
    return text;
}

namespace{
//  "TREECKO,TORCHIC"
std::vector<std::string> split_variants(const std::string& variants){
    std::vector<std::string> out;
    size_t p = 0;
    while (p <= variants.size()){
        const size_t e = std::min(variants.find(',', p), variants.size());
        out.push_back(variants.substr(p, e - p));
        p = e + 1;
    }
    return out;
}
void print_built(const std::string& variant, const Builder& b){
    size_t steps = 0;
    for (const Json& s : b.segments){
        steps += s.get("steps")->size();
    }
    long long walk = 0, checked = 0;
    for (const Leg& l : b.legs){
        for (const StoryRunData& r : l.runs){
            walk += r.count * (r.kind == RunKind::JUMP ? 2 : 1);
        }
        checked += l.encounter_steps + l.trainer_steps;
    }
    std::printf("%-8s %3zu segments, %4zu steps, %4zu legs, %5lld tiles walked, %4lld checked steps\n",
        variant.c_str(), b.segments.size(), steps, b.legs.size(), walk, checked);
    for (const std::string& w : b.warnings){
        std::printf("  WARNING: %s\n", w.c_str());
    }
}
}

int generate_emerald(const std::string& decomp_root, const std::string& out_dir, const std::string& variants){
    Decomp d(decomp_root, Game::EMERALD);
    GameData gd(d);
    const Json& spec = Spec::Emerald::story_spec();
    std::vector<VariantStory> results;
    bool failed = false;
    for (const std::string& variant : split_variants(variants)){
        Builder b(d, gd, variant);
        try{
            b.build(spec);
        }catch (const StoryError& ex){
            std::fprintf(stderr, "ERROR: %s\n", ex.what());
            failed = true;
            continue;
        }
        print_built(variant, b);
        results.push_back(VariantStory{variant, std::move(b.legs), std::move(b.segments)});
    }
    if (failed){
        return 1;
    }
    std::filesystem::create_directories(out_dir);
    write_file(join_path(out_dir, "story.json"), story_json_text(results));
    write_file(join_path(out_dir, "PokemonRSE_AutoStoryData.h"), emerald_header_text(results, d));
    //  STORY.md: the FRLG writer, on the first starter.
    std::string md = story_markdown(results, Spec::Emerald::STARTERS[0]);
    if (!md.empty()){
        md = replace_all(md, "# FRLG Autostory: all segments", "# Emerald Autostory: all segments (TREECKO)");
        md = replace_all(md, "pret/pokefirered", "pret/pokeemerald");
        md = replace_all(md, "`Source/Spec*.cpp`", "`Source/Spec_Emerald.cpp`");
        write_file(join_path(out_dir, "STORY.md"), md);
    }
    return 0;
}


//  emerald_header_text(), for the story of Ruby and Sapphire.
std::string ruby_header_text(const std::vector<VariantStory>& results, const Decomp& decomp){
    std::string text = emerald_header_text(results, decomp);
    text = replace_all(text, "Pokemon RSE Autostory Data (Emerald)", "Pokemon RSE Autostory Data (Ruby and Sapphire)");
    text = replace_all(text, "generate --game emerald", "generate --game ruby");
    text = replace_all(text, "pret/pokeemerald map data and the story in Source/Spec_Emerald.cpp",
                       "pret/pokeruby map data and the story in Source/Spec_RubyStory.cpp");
    text = replace_all(text, "PokemonRSE_AutoStoryData_H", "PokemonRSE_AutoStoryDataRS_H");
    text = replace_all(text, "namespace AutoStoryData{", "namespace AutoStoryDataRS{");
    return text;
}

int generate_ruby(const std::string& decomp_root, const std::string& out_dir, const std::string& variants){
    //  Each game with its own scripts and wild Pokemon.
    const Decomp d(decomp_root, Game::RUBY);
    const Decomp d_sapphire(decomp_root, Game::RUBY, true);
    const GameData gd(d);
    const GameData gd_sapphire(d_sapphire);
    std::vector<VariantStory> results;
    bool failed = false;
    for (const std::string& variant : split_variants(variants)){
        const size_t p = variant.find('_');
        const std::string game = variant.substr(0, p);
        if (p == std::string::npos || (game != "RUBY" && game != "SAPPHIRE")){
            std::fprintf(stderr, "ERROR: %s: RUBY_TREECKO, SAPPHIRE_MUDKIP, ...\n", variant.c_str());
            return 1;
        }
        const bool sapphire = game == "SAPPHIRE";
        Builder b(sapphire ? d_sapphire : d, sapphire ? gd_sapphire : gd, variant.substr(p + 1));
        try{
            b.build(Spec::Ruby::story_spec(sapphire ? Spec::Ruby::Version::SAPPHIRE : Spec::Ruby::Version::RUBY));
        }catch (const StoryError& ex){
            std::fprintf(stderr, "ERROR: %s: %s\n", variant.c_str(), ex.what());
            failed = true;
            continue;
        }
        print_built(variant, b);
        results.push_back(VariantStory{variant, std::move(b.legs), std::move(b.segments)});
    }
    if (failed || results.empty()){
        return 1;
    }
    std::filesystem::create_directories(out_dir);
    write_file(join_path(out_dir, "story.json"), story_json_text(results));
    write_file(join_path(out_dir, "PokemonRSE_AutoStoryDataRS.h"), ruby_header_text(results, d));
    //  STORY.md: the FRLG writer, on the first story.
    std::string md = story_markdown(results, results[0].variant);
    if (!md.empty()){
        md = replace_all(md, "# FRLG Autostory: all segments", "# Ruby and Sapphire Autostory: all segments (" + results[0].variant + ")");
        md = replace_all(md, "pret/pokefirered", "pret/pokeruby");
        md = replace_all(md, "`Source/Spec*.cpp`", "`Source/Spec_RubyStory.cpp`");
        write_file(join_path(out_dir, "STORY.md"), md);
    }
    return 0;
}


//  emerald_header_text(), for the walks of the Level Trainer.
std::string ruby_places_header_text(const std::vector<VariantStory>& results, const Decomp& decomp){
    std::string text = emerald_header_text(results, decomp);
    text = replace_all(text, "Pokemon RSE Autostory Data (Emerald)", "Pokemon RSE Level Trainer Data (Ruby and Sapphire)");
    text = replace_all(text, "generate --game emerald", "generate --game ruby --places");
    text = replace_all(text, "pret/pokeemerald map data and the story in Source/Spec_Emerald.cpp",
                       "pret/pokeruby map data and the places in Source/Spec_Ruby.cpp");
    text = replace_all(text, "PokemonRSE_AutoStoryData_H", "PokemonRSE_LevelTrainerDataRS_H");
    text = replace_all(text, "namespace AutoStoryData{", "namespace LevelTrainerDataRS{");
    return text;
}

int generate_ruby_places(const std::string& decomp_root, const std::string& out_dir){
    Decomp d(decomp_root, Game::RUBY);
    GameData gd(d);
    Builder b(d, gd, "RS");
    try{
        b.build(Spec::Ruby::training_spec());
    }catch (const StoryError& ex){
        std::fprintf(stderr, "ERROR: %s\n", ex.what());
        return 1;
    }
    std::printf("%zu places, %zu legs\n", b.segments.size(), b.legs.size());
    for (const std::string& w : b.warnings){
        std::printf("  WARNING: %s\n", w.c_str());
    }
    const std::vector<VariantStory> results{VariantStory{"RS", std::move(b.legs), std::move(b.segments)}};
    std::filesystem::create_directories(out_dir);
    write_file(join_path(out_dir, "story.json"), story_json_text(results));
    write_file(join_path(out_dir, "PokemonRSE_LevelTrainerDataRS.h"), ruby_places_header_text(results, d));
    return 0;
}


//  ---- The Professor Oak Challenge: the header writer's output, with names of
//  its own and the script types of the AutoStory.
static std::string oak_challenge_header_text(const std::vector<VariantStory>& results, const Decomp& decomp){
    std::string text = header_text(results, decomp);
    text = replace_all(text, "Pokemon FRLG Autostory Data", "Pokemon FRLG Professor Oak Challenge Data");
    text = replace_all(text, " *  From: https://github.com/PokemonAutomation/\r\n",
                       " *  Part of AIPlaysAll, which is based on Pokemon Automation\r\n"
                       " *  (https://github.com/PokemonAutomation/). Experimental.\r\n");
    text = replace_all(text, "GENERATED by frlg_storygen generate (",
                       "GENERATED by frlg_storygen gen-oak-challenge (");
    text = replace_all(text, "from the pret/pokefirered map data and the story in Source/Spec*.cpp",
                       "from the pret/pokefirered map data and Source/Spec_OakChallenge.cpp");
    text = replace_all(text, "PokemonAutomation_PokemonFRLG_AutoStoryData_H", "PokemonAutomation_PokemonFRLG_OakChallenge_Data_H");
    text = replace_all(text, "namespace AutoStoryData{", "namespace OakChallengeData{");
    return text;
}

int generate_oak_challenge(const std::string& decomp_root, const std::string& out_file, const std::string& story){
    Decomp d(decomp_root);
    GameData gd(d);
    std::vector<VariantStory> results;
    for (int part = 1; part <= Spec::OakChallenge::PARTS; part++){
        //  (The ways do not depend on the starter.)
        Builder b(d, gd, "BULBASAUR");
        try{
            b.build(Spec::OakChallenge::part_spec(part));
        }catch (const StoryError& ex){
            std::fprintf(stderr, "ERROR: %s\n", ex.what());
            return 1;
        }
        std::printf("Part %d: %zu segments, %zu legs\n", part, b.segments.size(), b.legs.size());
        for (const std::string& w : b.warnings){
            std::printf("  WARNING: %s\n", w.c_str());
        }
        results.push_back(VariantStory{"PART" + std::to_string(part), std::move(b.legs), std::move(b.segments)});
    }
    write_file(out_file, oak_challenge_header_text(results, d));
    if (!story.empty()){
        write_file(story, story_json_text(results));
    }
    return 0;
}



}
}
