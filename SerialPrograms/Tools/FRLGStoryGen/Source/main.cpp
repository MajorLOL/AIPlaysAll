/*  FRLG Story Generator: command line
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ port of the FRLG AutoStory generator
 *  (SerialPrograms/Scripts/PokemonFRLG/AutoStory/), one part at a time.
 *  While the port is under way, each part is held to the Python version:
 *
 *    frlg_storygen check-routes --decomp <pokefirered> --trace <routes.jsonl>
 *
 *  does every route search that check/trace_engine.py recorded during a run
 *  of generate.py, under the same world state, and compares the answers.
 *
 */

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <sstream>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "ChapterGuide.h"
#include "Dex.h"
#include "DexCollection.h"
#include "Engine.h"
#include "Generate.h"
#include "Render.h"
#include "Sim.h"
#include "Spec.h"
#include "SpecEmerald.h"
#include "Story.h"

using namespace PokemonAutomation::FRLGStoryGen;

namespace{

int usage(){
    std::fprintf(stderr,
        "Usage:\n"
        "  frlg_storygen check-routes --decomp <pokefirered> --trace <routes.jsonl> [--show N]\n"
        "      Does every route search of the trace and compares the answer with\n"
        "      the Python engine's. Exit code 1 when one differs.\n"
        "  frlg_storygen check-spec --expect <spec.jsonl> [--partial]\n"
        "      Compares the story (initial state, then each segment) with the\n"
        "      lines check/spec_dump.py wrote. --partial: only the segments the\n"
        "      C++ has so far (while the story is being moved).\n"
        "  frlg_storygen generate --decomp <pokefirered> --out <dir> [--variants A,B] [--no-images]\n"
        "      Builds the story of each starter and writes PokemonFRLG_AutoStoryData.h,\n"
        "      story.json and STORY.md (as generate.py), and every leg drawn on its\n"
        "      maps with the game's graphics in <dir>/images/ (to check by eye; not\n"
        "      for the repository), listed in STORY.md. --no-images: no pictures.\n"
        "  --game emerald (generate, check-story, check-spec): Pokemon Emerald on\n"
        "      pret/pokeemerald (PokemonRSE/AutoStory/generate.py): writes\n"
        "      PokemonRSE_AutoStoryData.h; starters TREECKO,TORCHIC,MUDKIP.\n"
        "  frlg_storygen check-story --decomp <pokefirered> --expect <story.json> [--variants A,B] [--show N]\n"
        "      Builds the story for each starter and compares every segment and\n"
        "      every leg with the story.json of generate.py.\n"
        "  frlg_storygen gen-dex --decomp <pokefirered> --out <file>\n"
        "      Writes PokemonFRLG_AutoStoryDex.h: moves, species and the type chart\n"
        "      for the AutoStory's battles (as gen_dex.py).\n"
        "  frlg_storygen gen-collection --decomp <pokefirered> --out <file> [--md <file>] [--json <file>]\n"
        "      Writes PokemonFRLG_AutoStoryDexCollection.h: every Pokemon one save can\n"
        "      register, per game and starter (as dex_availability.py + dex_report.py);\n"
        "      --md the page Pokedex-Availability.md, --json what dex_availability.py writes.\n"
        "  frlg_storygen chapter-guide --repo <repository> [--out <file>] [--check]\n"
        "      Writes docs/FRLG-AUTOSTORY.md, the guide to the chapters (as chapter_guide.py);\n"
        "      --check writes nothing and fails when the guide in the repository is not it.\n"
        "  frlg_storygen battle-sim --decomp <pokefirered> [--runs 1000] [--want 0.9] [--starter S] [--fight F]\n"
        "  frlg_storygen team-sim --decomp <pokefirered> [--team NAME:LEVEL,...] [--search] [--gauntlet] ...\n"
        "  frlg_storygen x-items-sim --decomp <pokefirered> [--runs 300] [--want 0.7] [--below 12]\n"
        "  frlg_storygen league-again-sim --decomp <pokefirered> [--runs 150] [--lead 78] [--level 62] [--money 15000]\n"
        "  frlg_storygen move-audit --decomp <pokefirered>\n"
        "  frlg_storygen nugget-bridge-walk <pokefirered> [--laps 20000]\n"
        "  frlg_storygen log-video-check SerialPrograms.log [more logs ...]\n"
        "  frlg_storygen start-positions <story.json> <pokefirered> <guide_dir> [CHARMANDER] [--images-url URL]\n"
        "      Writes <guide_dir>/START-POSITIONS.md and its pictures (a plan drawn\n"
        "      from the game data) for every place the AutoStory can start from.\n"
        "      The simulations and checks (as battle_sim.py, team_sim.py, x_items_sim.py,\n"
        "      league_again_sim.py, move_audit.py, nugget_bridge_walk.py and\n"
        "      log_video_check.py, with the same random numbers).\n"
    );
    return 2;
}

Node node_from_json(const Decomp& d, const Json& j){
    const auto& a = j.items();
    const MapData* m = d.find(a[0].as_string());
    if (m == nullptr){
        throw std::runtime_error("Unknown map in trace: " + a[0].as_string());
    }
    return Node{m->index, (int)a[1].as_int(), (int)a[2].as_int(), (int)a[3].as_int(), a[4].as_bool()};
}

int map_index(const Decomp& d, const std::string& id){
    const MapData* m = d.find(id);
    if (m == nullptr || m->id != id){
        //  A map the decompilation does not have: no tile is ever on it.
        return -1;
    }
    return m->index;
}

int check_routes(const std::string& decomp_path, const std::string& trace_path, int show){
    auto t0 = std::chrono::steady_clock::now();
    Decomp decomp(decomp_path);
    GameData gd(decomp);
    auto t1 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "Decompilation read: %zu maps (%.1f s)\n", decomp.maps().size(),
        std::chrono::duration<double>(t1 - t0).count());

    std::ifstream f(trace_path, std::ios::binary);
    if (!f){
        std::fprintf(stderr, "Cannot open %s\n", trace_path.c_str());
        return 2;
    }
    WorldState state;
    std::unique_ptr<Engine> engine;
    size_t searches = 0, same = 0, states = 0, line_no = 0;
    std::string line;
    while (std::getline(f, line)){
        line_no++;
        if (!line.empty() && line.back() == '\r'){
            line.pop_back();
        }
        if (line.empty()){
            continue;
        }
        if (line.compare(0, 9, "{\"state\":") == 0){
            Json j = Json::parse(line);
            state = WorldState::from_json(*j.get("value"));
            engine = std::make_unique<Engine>(decomp, gd, state);
            states++;
            continue;
        }
        if (!engine){
            std::fprintf(stderr, "Line %zu: a search before any world state\n", line_no);
            return 2;
        }
        size_t a = line.rfind(",\"a\":");
        if (a == std::string::npos || line.back() != '}'){
            std::fprintf(stderr, "Line %zu: not a search\n", line_no);
            return 2;
        }
        std::string expected = line.substr(a + 5, line.size() - a - 6);
        Json q = *Json::parse(line.substr(0, a) + "}").get("q");

        Node start = node_from_json(decomp, *q.get("start"));
        Goals goals;
        const Json& g = *q.get("goals");
        if (const Json* maps = g.get("maps")){
            goals.by_map = true;
            for (const Json& m : maps->items()){
                goals.maps.insert(map_index(decomp, m.as_string()));
            }
        }else{
            for (const Json& t : g.get("tiles")->items()){
                const auto& v = t.items();
                goals.tiles.emplace(map_index(decomp, v[0].as_string()), (int)v[1].as_int(), (int)v[2].as_int());
            }
        }
        const Json* fj = q.get("facing");
        int facing = (fj == nullptr || fj->is_null()) ? NO_DIR : dir_from_name(fj->as_string());
        size_t max_nodes = (size_t)q.get("max_nodes")->as_int();
        std::set<int> allowed;
        const Json* aj = q.get("allowed");
        bool has_allowed = aj != nullptr && !aj->is_null();
        if (has_allowed){
            for (const Json& m : aj->items()){
                allowed.insert(map_index(decomp, m.as_string()));
            }
        }

        auto result = engine->route(start, goals, facing, max_nodes, has_allowed ? &allowed : nullptr);
        std::string got;
        if (!result){
            got = "null";
        }else{
            got = "[";
            bool first = true;
            for (const RouteStep& s : *result){
                if (!first){
                    got += ",";
                }
                first = false;
                got += "[";
                got += edge_json(decomp, s.edge);
                got += ",";
                got += node_json(decomp, s.node);
                got += "]";
            }
            got += "]";
        }
        searches++;
        if (got == expected){
            same++;
        }else if (show > 0){
            show--;
            std::fprintf(stderr, "\nDIFFERENT, line %zu: %s\n", line_no, line.substr(0, a).substr(5, 400).c_str());
            size_t k = 0;
            while (k < got.size() && k < expected.size() && got[k] == expected[k]){
                k++;
            }
            size_t from = k > 200 ? k - 200 : 0;
            std::fprintf(stderr, "  Python: ...%s\n", expected.substr(from, 500).c_str());
            std::fprintf(stderr, "  C++:    ...%s\n", got.substr(from, 500).c_str());
        }
    }
    auto t2 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "\n%zu route searches under %zu world states: %zu the same, %zu different (%.1f s)\n",
        searches, states, same, searches - same, std::chrono::duration<double>(t2 - t1).count());
    return same == searches ? 0 : 1;
}

int check_spec(const std::string& expect_path, bool partial, Game game){
    std::ifstream f(expect_path, std::ios::binary);
    if (!f){
        std::fprintf(stderr, "Cannot open %s\n", expect_path.c_str());
        return 2;
    }
    std::vector<std::string> expected;
    std::string line;
    while (std::getline(f, line)){
        if (!line.empty() && line.back() == '\r'){
            line.pop_back();
        }
        expected.push_back(line);
    }
    const Json& spec = game == Game::EMERALD ? Spec::Emerald::story_spec() : Spec::story_spec();
    std::vector<std::string> got{spec.get("initial_state")->dump_ordered()};
    std::vector<std::string> ids{"initial_state"};
    for (const Json& seg : spec.get("segments")->items()){
        got.push_back(seg.dump_ordered());
        ids.push_back(seg.get("id")->as_string());
    }
    size_t same = 0, different = 0;
    for (size_t i = 0; i < got.size() && i < expected.size(); i++){
        if (got[i] == expected[i]){
            same++;
            continue;
        }
        different++;
        size_t k = 0;
        while (k < got[i].size() && k < expected[i].size() && got[i][k] == expected[i][k]){
            k++;
        }
        size_t from = k > 150 ? k - 150 : 0;
        std::fprintf(stderr, "\nDIFFERENT: %s\n  Python: ...%s\n  C++:    ...%s\n", ids[i].c_str(),
            expected[i].substr(from, 300).c_str(), got[i].substr(from, 300).c_str());
    }
    std::fprintf(stderr, "\nStory: %zu of %zu parts the same, %zu different (C++ has %zu, Python %zu)\n",
        same, expected.size(), different, got.size(), expected.size());
    if (different != 0){
        return 1;
    }
    return (partial || got.size() == expected.size()) ? 0 : 1;
}

void show_difference(const char* what, const std::string& id, const std::string& a, const std::string& b){
    size_t k = 0;
    while (k < a.size() && k < b.size() && a[k] == b[k]){
        k++;
    }
    size_t from = k > 150 ? k - 150 : 0;
    std::fprintf(stderr, "\nDIFFERENT %s %s\n  Python: ...%s\n  C++:    ...%s\n", what, id.c_str(),
        a.substr(from, 300).c_str(), b.substr(from, 300).c_str());
}

int check_story(const std::string& root, const std::string& expect, const std::string& variants, int show, Game game){
    auto t0 = std::chrono::steady_clock::now();
    Decomp d(root, game);
    GameData gd(d);
    Json expected = Json::parse(read_file(expect));
    const Json& spec = game == Game::EMERALD ? Spec::Emerald::story_spec() : Spec::story_spec();
    int bad = 0;
    size_t p = 0;
    while (p <= variants.size()){
        size_t e = variants.find(',', p);
        if (e == std::string::npos){
            e = variants.size();
        }
        std::string variant = variants.substr(p, e - p);
        p = e + 1;
        const Json* want = expected.get(variant);
        if (want == nullptr){
            std::fprintf(stderr, "%s: not in %s\n", variant.c_str(), expect.c_str());
            bad++;
            continue;
        }
        Builder b(d, gd, variant);
        try{
            b.build(spec);
        }catch (const StoryError& ex){
            std::fprintf(stderr, "ERROR: %s\n", ex.what());
            bad++;
            continue;
        }
        size_t steps = 0;
        for (const Json& s : b.segments){
            steps += s.get("steps")->size();
        }
        int64_t walk = 0, checked = 0;
        for (const Leg& l : b.legs){
            for (const StoryRunData& r : l.runs){
                walk += r.count * (r.kind == RunKind::JUMP ? 2 : 1);
            }
            checked += l.encounter_steps + l.trainer_steps;
        }
        std::printf("%-11s %3zu segments, %4zu steps, %4zu legs, %5lld tiles walked, %4lld checked steps\n",
            variant.c_str(), b.segments.size(), steps, b.legs.size(), (long long)walk, (long long)checked);
        for (const std::string& w : b.warnings){
            std::printf("  WARNING: %s\n", w.c_str());
        }
        for (const auto& sc : b.shortcut_log){
            char gain[32];
            std::snprintf(gain, sizeof(gain), sc.kind == "MAX REPEL" ? "%.1f" : "%.0f", sc.gain);
            std::printf("  SHORTCUT: %-26s %-36s %-34s %7s\n", sc.segment.c_str(), sc.label.substr(0, 36).c_str(),
                sc.kind.substr(0, 34).c_str(), gain);
        }
        const auto& wsegs = want->get("segments")->items();
        const auto& wlegs = want->get("legs")->items();
        int shown = 0;
        size_t seg_same = 0, leg_same = 0;
        for (size_t i = 0; i < std::max(wsegs.size(), b.segments.size()); i++){
            std::string a = i < wsegs.size() ? wsegs[i].dump() : "(none)";
            std::string c = i < b.segments.size() ? b.segments[i].dump() : "(none)";
            if (a == c){
                seg_same++;
                continue;
            }
            if (shown++ < show){
                show_difference("segment", variant + " " + std::to_string(i), a, c);
            }
        }
        shown = 0;
        for (size_t i = 0; i < std::max(wlegs.size(), b.legs.size()); i++){
            std::string a = i < wlegs.size() ? wlegs[i].dump() : "(none)";
            std::string c = i < b.legs.size() ? b.legs[i].to_json().dump() : "(none)";
            if (a == c){
                leg_same++;
                continue;
            }
            if (shown++ < show){
                show_difference("leg", variant + " " + std::to_string(i), a, c);
            }
        }
        std::printf("%s: %zu of %zu segments, %zu of %zu legs the same\n", variant.c_str(),
            seg_same, wsegs.size(), leg_same, wlegs.size());
        if (seg_same != wsegs.size() || seg_same != b.segments.size() || leg_same != wlegs.size() || leg_same != b.legs.size()){
            bad++;
        }
    }
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("Story: %s in %.1f s\n", bad == 0 ? "the same" : "DIFFERENT", secs);
    return bad == 0 ? 0 : 1;
}

int gen_collection(const std::string& root, const std::string& out, const std::string& md, const std::string& json){
    std::string summary;
    Json availability = dex_availability(root, summary);
    std::string markdown, header;
    dex_report(availability, markdown, header);
    auto write = [](const std::string& path, const std::string& text){
        std::ofstream f(path, std::ios::binary);
        f << text;
        if (!f){
            throw std::runtime_error("Cannot write " + path);
        }
    };
    if (!json.empty()){
        std::string text;
        availability.dump_indented(text, 1);
        write(json, text);
    }
    if (!md.empty()){
        write(md, markdown);
    }
    write(out, header);
    std::printf("%s", summary.c_str());
    return 0;
}

int write_chapter_guide(const std::string& repo, std::string out, bool check){
    if (out.empty()){
        out = join_path(repo, "docs/FRLG-AUTOSTORY.md");
    }
    std::string text = chapter_guide(repo);
    if (check){
        std::ifstream f(out, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        if (!f || ss.str() != text){
            std::printf("%s is not up to date: run chapter-guide.\n", out.c_str());
            return 1;
        }
        std::printf("%s is up to date.\n", out.c_str());
        return 0;
    }
    std::ofstream f(out, std::ios::binary);
    f << text;
    if (!f){
        std::fprintf(stderr, "Cannot write %s\n", out.c_str());
        return 2;
    }
    std::printf("Wrote %s\n", out.c_str());
    return 0;
}

}

int main(int argc, char* argv[]){
    if (argc < 2){
        return usage();
    }
    std::string cmd = argv[1];
    {
        //  The battle simulations take the arguments of their Python scripts.
        using namespace Sim;
        int (*sim)(const std::vector<std::string>&) =
            cmd == "battle-sim" ? battle_sim_main :
            cmd == "team-sim" ? team_sim_main :
            cmd == "x-items-sim" ? x_items_sim_main :
            cmd == "league-again-sim" ? league_again_sim_main :
            cmd == "move-audit" ? move_audit_main :
            cmd == "nugget-bridge-walk" ? nugget_bridge_walk_main :
            cmd == "log-video-check" ? log_video_check_main :
            cmd == "start-positions" ? start_positions_main : nullptr;
        if (sim != nullptr){
            try{
                return sim(std::vector<std::string>(argv + 2, argv + argc));
            }catch (const std::exception& e){
                std::fprintf(stderr, "Error: %s\n", e.what());
                return 2;
            }
        }
    }
    std::string decomp, trace, expect, out, md, json, repo;
    bool check = false;
    std::string variants;
    Game game = Game::FRLG;
    int show = 5;
    bool partial = false;
    bool images = true;
    for (int i = 2; i < argc; i++){
        std::string a = argv[i];
        if (a == "--decomp" && i + 1 < argc){
            decomp = argv[++i];
        }else if (a == "--trace" && i + 1 < argc){
            trace = argv[++i];
        }else if (a == "--expect" && i + 1 < argc){
            expect = argv[++i];
        }else if (a == "--out" && i + 1 < argc){
            out = argv[++i];
        }else if (a == "--repo" && i + 1 < argc){
            repo = argv[++i];
        }else if (a == "--check"){
            check = true;
        }else if (a == "--md" && i + 1 < argc){
            md = argv[++i];
        }else if (a == "--json" && i + 1 < argc){
            json = argv[++i];
        }else if (a == "--variants" && i + 1 < argc){
            variants = argv[++i];
        }else if (a == "--game" && i + 1 < argc){
            std::string g = argv[++i];
            if (g == "emerald"){
                game = Game::EMERALD;
            }else if (g != "frlg"){
                return usage();
            }
        }else if (a == "--no-images"){
            images = false;
        }else if (a == "--partial"){
            partial = true;
        }else if (a == "--show" && i + 1 < argc){
            show = std::atoi(argv[++i]);
        }else{
            return usage();
        }
    }
    if (variants.empty()){
        variants = game == Game::EMERALD ? "TREECKO,TORCHIC,MUDKIP" : "BULBASAUR,SQUIRTLE,CHARMANDER";
    }
    try{
        if (cmd == "check-routes" && !decomp.empty() && !trace.empty()){
            return check_routes(decomp, trace, show);
        }
        if (cmd == "generate" && !decomp.empty() && !out.empty()){
            return game == Game::EMERALD ? generate_emerald(decomp, out, variants) : generate(decomp, out, variants, images);
        }
        if (cmd == "gen-dex" && !decomp.empty() && !out.empty()){
            std::string summary;
            std::string text = dex_header(decomp, summary);
            std::ofstream f(out, std::ios::binary);
            f << text;
            if (!f){
                std::fprintf(stderr, "Cannot write %s\n", out.c_str());
                return 2;
            }
            std::printf("%s\n", summary.c_str());
            return 0;
        }
        if (cmd == "gen-collection" && !decomp.empty() && !out.empty()){
            return gen_collection(decomp, out, md, json);
        }
        if (cmd == "chapter-guide" && !repo.empty()){
            return write_chapter_guide(repo, out, check);
        }
        if (cmd == "check-story" && !decomp.empty() && !expect.empty()){
            return check_story(decomp, expect, variants, show, game);
        }
        if (cmd == "check-spec" && !expect.empty()){
            return check_spec(expect, partial, game);
        }
    }catch (const std::exception& e){
        std::fprintf(stderr, "Error: %s\n", e.what());
        return 2;
    }
    return usage();
}
