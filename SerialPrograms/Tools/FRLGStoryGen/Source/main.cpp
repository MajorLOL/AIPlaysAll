/*  FRLG Story Generator: command line
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The AutoStory generator of FireRed/LeafGreen and Emerald: the story
 *  headers, the battle data, the guides, and the battle simulations. See
 *  ../README.md.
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
#include "Replay.h"
#include "Sim.h"
#include "Spec.h"
#include "SpecEmerald.h"
#include "SpecRuby.h"
#include "Story.h"

using namespace PokemonAutomation::FRLGStoryGen;

namespace{

int usage(){
    std::fprintf(stderr,
        "Usage:\n"
        "  frlg_storygen generate --decomp <pokefirered> --out <dir> [--variants A,B] [--no-images]\n"
        "      Builds the story of each starter and writes PokemonFRLG_AutoStoryData.h,\n"
        "      story.json and STORY.md, and every leg drawn on its\n"
        "      maps with the game's graphics in <dir>/images/ (to check by eye; not\n"
        "      for the repository), listed in STORY.md. --no-images: no pictures.\n"
        "  --game emerald (generate, check-story): Pokemon Emerald on\n"
        "      pret/pokeemerald: writes\n"
        "      PokemonRSE_AutoStoryData.h; starters TREECKO,TORCHIC,MUDKIP.\n"
        "  --game ruby (generate): Ruby and Sapphire on pret/pokeruby:\n"
        "      writes PokemonRSE_AutoStoryDataRS.h; variants RUBY_TREECKO,\n"
        "      SAPPHIRE_TREECKO, ... --places: the training places of the Level Trainer\n"
        "      instead: PokemonRSE_LevelTrainerDataRS.h and story.json.\n"
        "  frlg_storygen check-story --decomp <pokefirered> --expect <story.json> [--variants A,B] [--show N]\n"
        "      Builds the story for each starter and compares every segment and\n"
        "      every leg with a story.json written before (by generate).\n"
        "  frlg_storygen replay --game emerald --decomp <pokeemerald> --story <story.json> [--variants A,B]\n"
        "      [--from C2_01] [--trace]\n"
        "      Plays a story of Emerald, written by generate, in a model of the game\n"
        "      (map, people, trainers, event scripts) and lists where the game would do\n"
        "      something else. --from: report from this segment on; --trace: every\n"
        "      step, and the flags and variables each segment changes.\n"
        "      --game ruby --decomp <pokeruby>: the story of Ruby and Sapphire; the\n"
        "      variants say which (RUBY_TREECKO, SAPPHIRE_MUDKIP, ...).\n"
        "  frlg_storygen gen-dex --decomp <pokefirered> --out <file>\n"
        "      Writes PokemonFRLG_AutoStoryDex.h: moves, species and the type chart\n"
        "      for the Auto Story's battles.\n"
        "  frlg_storygen gen-collection --decomp <pokefirered> --out <file> [--md <file>] [--json <file>]\n"
        "      Writes PokemonFRLG_AutoStoryDexCollection.h: every Pokemon one save can\n"
        "      register, per game and starter; --md the page Pokedex-Availability.md,\n"
        "      --json the same as JSON.\n"
        "  frlg_storygen gen-oak-challenge --decomp <pokefirered> --out <file> [--json <file>]\n"
        "      Writes PokemonFRLG_OakChallenge_Data.h: the ways of the program\n"
        "      \"Professor Oak Challenge\" (Source/Spec_OakChallenge.cpp).\n"
        "  frlg_storygen gen-maps --decomp <pokefirered> --out <file>\n"
        "      Writes PokemonFRLG_AutoStoryMapsData.h: how bright each quarter of each\n"
        "      tile of the maps is, to find where the player stands from the picture.\n"
        "  frlg_storygen gen-maps --game emerald --decomp <pokeemerald> --story <story.json> --out <file>\n"
        "      The same for Emerald (PokemonRSE_AutoStoryMapsData.h): only the maps that\n"
        "      story goes over, and the ones that join on to them.\n"
        "      --game ruby --decomp <pokeruby>: PokemonRSE_AutoStoryMapsDataRS.h, with\n"
        "      --places PokemonRSE_LevelTrainerMapsDataRS.h.\n"
        "      --maps <MAP_A,MAP_B> --program <name> instead of --story: only those maps,\n"
        "      PokemonRSE_<name>MapsData.h (Ruby: ...MapsDataRS.h).\n"
        "  frlg_storygen chapter-guide --repo <repository> [--out <file>] [--check]\n"
        "      Writes docs/FRLG-AUTOSTORY.md, the guide to the chapters;\n"
        "      --check writes nothing and fails when the guide in the repository is not it.\n"
        "  frlg_storygen battle-sim --decomp <pokefirered> [--runs 1000] [--want 0.9] [--starter S] [--fight F]\n"
        "  frlg_storygen team-sim --decomp <pokefirered> [--team NAME:LEVEL,...] [--search] [--gauntlet] ...\n"
        "  frlg_storygen x-items-sim --decomp <pokefirered> [--runs 300] [--want 0.7] [--below 12]\n"
        "  frlg_storygen league-again-sim --decomp <pokefirered> [--runs 150] [--lead 78] [--level 62] [--money 15000]\n"
        "  frlg_storygen sim-check --decomp <pokefirered>\n"
        "      The rules of these battles against known results.\n"
        "  frlg_storygen rse-sim --decomp <pokeemerald> --story <story.json> [--runs 200] [--variants MUDKIP] [--levels]\n"
        "      The battles of the Emerald story with the starter alone: how often each is\n"
        "      won and at what level; --levels: the level each big one needs.\n"
        "  frlg_storygen move-audit --decomp <pokefirered>\n"
        "  frlg_storygen nugget-bridge-walk <pokefirered> [--laps 20000]\n"
        "  frlg_storygen log-video-check SerialPrograms.log [more logs ...]\n"
        "  frlg_storygen log-time SerialPrograms.log [more logs ...] [--top 25]\n"
        "      Where the time of Auto Story runs goes: battles, heals, saves, scenes,\n"
        "      and the pauses after each kind of the program's lines.\n"
        "  frlg_storygen start-positions <story.json> <pokefirered> <guide_dir> [STARTER] [--images-url URL]\n"
        "      Writes <guide_dir>/START-POSITIONS.md (CHARMANDER, the default) or\n"
        "      START-POSITIONS-<STARTER>.md, and its pictures (a plan drawn\n"
        "      from the game data) for every place the Auto Story can start from.\n"
    );
    return 2;
}

void show_difference(const char* what, const std::string& id, const std::string& a, const std::string& b){
    size_t k = 0;
    while (k < a.size() && k < b.size() && a[k] == b[k]){
        k++;
    }
    size_t from = k > 150 ? k - 150 : 0;
    std::fprintf(stderr, "\nDIFFERENT %s %s\n  before: ...%s\n  now:    ...%s\n", what, id.c_str(),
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
        //  The battle simulations and tools: arguments of their own.
        using namespace Sim;
        int (*sim)(const std::vector<std::string>&) =
            cmd == "battle-sim" ? battle_sim_main :
            cmd == "team-sim" ? team_sim_main :
            cmd == "x-items-sim" ? x_items_sim_main :
            cmd == "league-again-sim" ? league_again_sim_main :
            cmd == "sim-check" ? sim_check_main :
            cmd == "rse-sim" ? rse_sim_main :
            cmd == "move-audit" ? move_audit_main :
            cmd == "nugget-bridge-walk" ? nugget_bridge_walk_main :
            cmd == "log-video-check" ? log_video_check_main :
            cmd == "log-time" ? log_time_main :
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
    std::string decomp, expect, out, md, json, repo, story;
    bool check = false;
    std::string variants;
    std::string from;
    std::set<std::string> only;
    std::string program;
    bool trace = false;
    bool places = false;
    Game game = Game::FRLG;
    int show = 5;
    bool images = true;
    for (int i = 2; i < argc; i++){
        std::string a = argv[i];
        if (a == "--decomp" && i + 1 < argc){
            decomp = argv[++i];
        }else if (a == "--expect" && i + 1 < argc){
            expect = argv[++i];
        }else if (a == "--out" && i + 1 < argc){
            out = argv[++i];
        }else if (a == "--repo" && i + 1 < argc){
            repo = argv[++i];
        }else if (a == "--story" && i + 1 < argc){
            story = argv[++i];
        }else if (a == "--maps" && i + 1 < argc){
            std::stringstream ids(argv[++i]);
            for (std::string id; std::getline(ids, id, ',');){
                only.insert(id);
            }
        }else if (a == "--program" && i + 1 < argc){
            program = argv[++i];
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
            }else if (g == "ruby"){
                game = Game::RUBY;
            }else if (g != "frlg"){
                return usage();
            }
        }else if (a == "--from" && i + 1 < argc){
            from = argv[++i];
        }else if (a == "--trace"){
            trace = true;
        }else if (a == "--places"){
            places = true;
        }else if (a == "--no-images"){
            images = false;
        }else if (a == "--show" && i + 1 < argc){
            show = std::atoi(argv[++i]);
        }else{
            return usage();
        }
    }
    if (variants.empty()){
        variants =
            game == Game::EMERALD ? "TREECKO,TORCHIC,MUDKIP" :
            game == Game::RUBY ? "RUBY_TREECKO,RUBY_TORCHIC,RUBY_MUDKIP,SAPPHIRE_TREECKO,SAPPHIRE_TORCHIC,SAPPHIRE_MUDKIP" :
            "BULBASAUR,SQUIRTLE,CHARMANDER";
    }
    try{
        if (places && (game != Game::RUBY || (cmd != "generate" && cmd != "gen-maps"))){
            return usage();
        }
        if (cmd == "generate" && game == Game::RUBY && !decomp.empty() && !out.empty()){
            return places ? generate_ruby_places(decomp, out) : generate_ruby(decomp, out, variants);
        }
        if (cmd == "generate" && !decomp.empty() && !out.empty()){
            return game == Game::EMERALD ? generate_emerald(decomp, out, variants) : generate(decomp, out, variants, images);
        }
        if ((cmd == "gen-dex" || cmd == "gen-maps") && !decomp.empty() && !out.empty()){
            std::string summary;
            std::string text = cmd == "gen-dex"
                ? dex_header(decomp, summary)
                : maps_header(decomp, summary, game, story, places, only, program);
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
        if (cmd == "gen-oak-challenge" && !decomp.empty() && !out.empty()){
            return generate_oak_challenge(decomp, out, json);
        }
        if (cmd == "chapter-guide" && !repo.empty()){
            return write_chapter_guide(repo, out, check);
        }
        if (cmd == "replay" && game != Game::FRLG && !decomp.empty() && !story.empty()){
            ReplayOptions options;
            options.ruby = game == Game::RUBY;
            options.decomp = decomp;
            options.story = story;
            options.variants = variants;
            options.from = from;
            options.trace = trace;
            return replay_hoenn(options);
        }
        if (cmd == "check-story" && game != Game::RUBY && !decomp.empty() && !expect.empty()){
            return check_story(decomp, expect, variants, show, game);
        }
    }catch (const std::exception& e){
        std::fprintf(stderr, "Error: %s\n", e.what());
        return 2;
    }
    return usage();
}
