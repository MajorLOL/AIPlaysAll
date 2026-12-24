/*  FRLG Story Generator: battle_sim.py and x_items_sim.py
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  battle-sim: for each of the story's big fights, the win rate of the lead
 *  alone by level, and the lowest level that wins at least --want of the
 *  battles.
 *
 *  x-items-sim: X items instead of training levels (the AutoStory option
 *  "X items instead of training"): for each training from Erika on, the
 *  lowest level at which every big fight up to the next training is won
 *  at least --want of the time, each with the best plan: no item, or one
 *  of PLANS against one of the trainer's Pokemon. Prints story_spec's
 *  LEVELS_X and X_ITEM_PLANS and the C++ table of
 *  PokemonFRLG_AutoStoryXItems.h (pasted in by hand).
 *
 */

#include <algorithm>
#include <cstdio>
#include <future>
#include <thread>
#include "Spec.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace{

size_t key_index(const std::string& key){
    for (size_t i = 0; i < FIGHTS.size(); i++){
        if (key == FIGHTS[i].key) return i;
    }
    return FIGHTS.size();
}
bool after_cut(const std::string& key){
    return key_index(key) >= key_index(CUT_AT_KEY);
}

std::string title_list(const std::vector<std::string>& moves){
    std::string out;
    for (size_t i = 0; i < moves.size(); i++){
        if (i) out += ", ";
        out += py_title(moves[i].substr(5));
    }
    return out;
}

//  One run's lead: random IVs and nature, no EVs.
Mon random_mon(const Data& data, const std::string& species, int level, const std::vector<std::string>& moves,
               PyRandom& rng, int badges){
    std::array<int, 6> ivs = random_ivs(rng);
    Nature nature = rng.choice(NATURES);
    Mon out(data, species, level, moves, ivs, &nature);
    out.ability = random_ability(data, species, rng);
    out.badges = badges;
    return out;
}

std::vector<Mon> party_of(const Data& data, const std::vector<PartyMon>& specs){
    std::vector<Mon> out;
    for (const auto& p : specs){
        out.push_back(trainer_mon(data, p));
    }
    return out;
}

double win_rate(const Data& data, const std::string& starter, int level, const std::string& trainer, int badges,
                int runs, uint64_t seed, bool cut, const std::vector<std::string>& setup = {}, int target = -2){
    const Trainer& t = data.trainer(trainer);
    const auto& specs = data.party(t.party);
    auto lm = lead_moves(data, "SPECIES_" + starter, level, cut ? level : -1);
    PyRandom rng(seed);
    int wins = 0;
    for (int i = 0; i < runs; i++){
        Mon lead = random_mon(data, lm.first, level, lm.second, rng, badges);
        std::vector<Mon> party = party_of(data, specs);
        if (battle(data, lead, party, t.items, rng, 200, t.smart, setup, nullptr, target)){
            wins++;
        }
    }
    return (double)wins / runs;
}

}


int battle_sim_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp", "--runs", "--want", "--starter", "--fight"}, {});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen battle-sim --decomp <pokefirered> [--runs 1000] [--want 0.9] [--starter S] [--fight F]\n");
        return 2;
    }
    int runs = args.get_int("--runs", 1000);
    double want = args.get_double("--want", 0.9);
    std::string only_starter = args.get("--starter");
    std::string fight = lower(args.get("--fight"));
    Data data(args.get("--decomp"));

    for (const char* starter : {"CHARMANDER", "BULBASAUR", "SQUIRTLE"}){
        if (!only_starter.empty() && only_starter != starter) continue;
        std::printf("%s\n%s\n", std::string(70, '=').c_str(), starter);
        for (const Fight& f : FIGHTS){
            std::string label = f.label;
            if (!fight.empty() && lower(label).find(fight) == std::string::npos) continue;
            std::string trainer = with_rival(f.trainer, starter);
            int planned = Spec::LEVELS(f.key, starter);
            bool cut = after_cut(f.key);
            std::vector<std::pair<int, double>> row;
            int need = -1;
            for (int level = std::max(5, planned - 4); level < std::min(100, planned + 21); level++){
                double rate = win_rate(data, starter, level, trainer, f.badges, runs, (uint64_t)level, cut);
                row.emplace_back(level, rate);
                if (need < 0 && rate >= want) need = level;
                if (rate >= 0.99 && level >= planned) break;
            }
            const auto& party = data.party(data.trainer(trainer).party);
            std::string foes;
            for (size_t i = 0; i < party.size(); i++){
                if (i) foes += ", ";
                foes += fmt("%s %d", py_title(party[i].species.substr(8)).c_str(), party[i].level);
            }
            std::string need_s = need < 0 ? "None" : std::to_string(need);
            std::printf("%-22s planned %2d  needed %s   [%s]\n", label.c_str(), planned, need_s.c_str(), foes.c_str());
            std::string line = "    ";
            for (size_t i = 0; i < row.size(); i++){
                if (i) line += "  ";
                line += fmt("%d:%lld%%", row[i].first, py_round(row[i].second * 100));
            }
            std::printf("%s\n", line.c_str());
            int at = need < 0 ? planned : need;
            auto lm = lead_moves(data, "SPECIES_" + std::string(starter), at, cut ? at : -1);
            std::printf("    at %d: %s %s\n", at, py_title(lm.first.substr(8)).c_str(), title_list(lm.second).c_str());
        }
    }
    return 0;
}


//  ------------------------------------------------------------ x_items_sim

namespace{

const char* const PLANS[] = {"SS", "SSP", "SSSS", "AA", "AAP", "SSD"};
const char* const X_KEYS[] = {"ERIKA", "KOGA", "SABRINA", "BLAINE", "GIOVANNI"};
constexpr double BETTER_BY = 0.03;

std::vector<std::string> plan_items(const std::string& plan){
    std::vector<std::string> out;
    for (char c : plan){
        switch (c){
        case 'S': out.push_back("ITEM_X_SPECIAL"); break;
        case 'A': out.push_back("ITEM_X_ATTACK"); break;
        case 'P': out.push_back("ITEM_X_SPEED"); break;
        case 'D': out.push_back("ITEM_X_DEFEND"); break;
        }
    }
    return out;
}

struct Plan{
    double rate;
    std::string plan;
    std::string species;
};

double x_win_rate(const Data& data, const std::string& starter, int level, const std::string& trainer, int badges,
                  int runs, bool cut, const std::string& plan, int target){
    return win_rate(data, starter, level, trainer, badges, runs, (uint64_t)(level * 1000 + target), cut,
                    plan_items(plan), target);
}

Plan best_plan(const Data& data, const std::string& starter, int level, const std::string& trainer, int badges, int runs, bool cut){
    double none = x_win_rate(data, starter, level, trainer, badges, runs, cut, "", -1);
    Plan best{none, "", ""};
    const auto& specs = data.party(data.trainer(trainer).party);
    for (size_t target = 0; target < specs.size(); target++){
        for (const char* plan : PLANS){
            double rate = x_win_rate(data, starter, level, trainer, badges, runs, cut, plan, (int)target);
            if (rate > best.rate + (best.plan.empty() ? BETTER_BY : 0)){
                std::string slug = lower(specs[target].species.substr(8));
                std::replace(slug.begin(), slug.end(), '_', '-');
                best = Plan{rate, plan, slug};
            }
        }
    }
    return best;
}

}

int x_items_sim_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp", "--runs", "--want", "--below"}, {});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen x-items-sim --decomp <pokefirered> [--runs 300] [--want 0.7] [--below 12]\n");
        return 2;
    }
    int runs = args.get_int("--runs", 300);
    double want = args.get_double("--want", 0.7);
    int below = args.get_int("--below", 12);
    Data data(args.get("--decomp"));

    std::vector<std::pair<std::string, std::vector<std::pair<std::string, int>>>> levels_x;
    struct Row{ std::string starter, label, species, plan; };
    std::vector<Row> table;
    for (const char* starter : {"BULBASAUR", "SQUIRTLE", "CHARMANDER"}){
        for (const char* key : X_KEYS){
            std::vector<std::pair<std::string, std::string>> fights;
            std::vector<int> badges;
            for (const Fight& f : FIGHTS){
                if (std::string(f.key) == key){
                    fights.emplace_back(f.label, with_rival(f.trainer, starter));
                    badges.push_back(f.badges);
                }
            }
            int planned = Spec::LEVELS(key, starter);
            bool cut = after_cut(key);
            int found = -1;
            std::vector<Plan> plans;
            for (int level = std::max(5, planned - below); level <= planned; level++){
                //  The fights of one level side by side (multiprocessing.Pool.map).
                std::vector<std::future<Plan>> jobs;
                for (size_t i = 0; i < fights.size(); i++){
                    std::string trainer = fights[i].second;
                    int have = badges[i];
                    jobs.push_back(std::async(std::launch::async, [&data, starter, level, trainer, have, runs, cut](){
                        return best_plan(data, starter, level, trainer, have, runs, cut);
                    }));
                }
                plans.clear();
                for (auto& j : jobs){
                    plans.push_back(j.get());
                }
                bool all = true;
                for (const auto& p : plans){
                    if (!(p.rate >= want)) all = false;
                }
                if (all || level == planned){
                    found = level;
                    break;
                }
            }
            int level = found;
            if (level < planned){
                auto it = std::find_if(levels_x.begin(), levels_x.end(), [&](const auto& x){ return x.first == key; });
                if (it == levels_x.end()){
                    levels_x.emplace_back(key, std::vector<std::pair<std::string, int>>());
                    it = levels_x.end() - 1;
                }
                it->second.emplace_back(starter, level);
            }
            std::printf("%-10s %-8s planned %2d  with X items %2d\n", starter, key, planned, level);
            std::fflush(stdout);
            for (size_t i = 0; i < fights.size(); i++){
                const Plan& p = plans[i];
                std::string what = p.plan.empty() ? "no item" : fmt("%s against %s", p.plan.c_str(), p.species.c_str());
                std::printf("    %-22s %3lld%%  %s\n", fights[i].first.c_str(), py_round(p.rate * 100), what.c_str());
                if (!p.plan.empty()){
                    table.push_back(Row{starter, fights[i].first, p.species, p.plan});
                }
            }
        }
    }
    std::printf("\nLEVELS_X = {\n");
    for (const char* key : X_KEYS){
        for (const auto& x : levels_x){
            if (x.first != key) continue;
            std::string inner = "{";
            for (size_t i = 0; i < x.second.size(); i++){
                if (i) inner += ", ";
                inner += fmt("\"%s\": %d", x.second[i].first.c_str(), x.second[i].second);
            }
            inner += "}";
            std::printf("    %-10s %s,\n", fmt("\"%s\":", key).c_str(), inner.c_str());
        }
    }
    std::printf("}\n\nX_ITEM_PLANS = {\n");
    for (const char* starter : {"BULBASAUR", "SQUIRTLE", "CHARMANDER"}){
        std::printf("    \"%s\": [\n", starter);
        for (const auto& r : table){
            if (r.starter == starter){
                std::printf("        (\"%s\", \"%s\", \"%s\"),\n", r.label.c_str(), r.species.c_str(), r.plan.c_str());
            }
        }
        std::printf("    ],\n");
    }
    std::printf("}\n\n");
    for (const auto& r : table){
        std::printf("    {\"%s\", \"%s\", \"%s\", \"%s\"},\n", r.starter.c_str(), r.label.c_str(), r.species.c_str(), r.plan.c_str());
    }
    return 0;
}


}
}
}
