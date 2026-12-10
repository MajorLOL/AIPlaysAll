/*  FRLG Story Generator: move_audit.py
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  At every training spot of the Charmander story, the wild Pokemon there
 *  (by how often they appear), which move the AutoStory picks against
 *  each of them and which one does the most damage (battle-sim's damage
 *  formula). Then the C++ rule (damage_estimate() in
 *  PokemonFRLG_AutoStoryBattle.cpp): how often its pick is not the best,
 *  and how often the lead comes in because the member needs 4 turns or
 *  more.
 *
 */

#include <algorithm>
#include <cmath>
#include <tuple>
#include <cstdio>
#include "Json.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace{

using Wild = std::vector<std::pair<std::pair<std::string, int>, int>>;     //  a Counter, in its order

std::string without(std::string s, const std::string& what){
    size_t p;
    while ((p = s.find(what)) != std::string::npos){
        s.erase(p, what.size());
    }
    return s;
}
std::string short_move(const std::string& m){ return without(m, "MOVE_"); }
std::string short_species(const std::string& s){ return without(s, "SPECIES_"); }

std::string get_string(const Json& j, const char* key){
    const Json* v = j.get(key);
    return v && v->is_string() ? v->as_string() : "";
}

bool wild(const Json& group, const std::string& map_id, Wild& out){
    static const int RATES[12] = {20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1};
    for (const Json& e : group.get("encounters")->items()){
        bool here = get_string(e, "map") == map_id;
        std::string label = get_string(e, "base_label");
        if ((here && label.find("FireRed") != std::string::npos) || (here && label.find("LeafGreen") == std::string::npos)){
            const Json* land = e.get("land_mons");
            if (here && land != nullptr){
                out.clear();
                const auto& mons = land->get("mons")->items();
                for (size_t i = 0; i < mons.size() && i < 12; i++){
                    std::pair<std::string, int> k(mons[i].get("species")->as_string(),
                        (int)((mons[i].get("min_level")->as_int() + mons[i].get("max_level")->as_int()) / 2));
                    auto it = std::find_if(out.begin(), out.end(), [&](const auto& x){ return x.first == k; });
                    if (it == out.end()){
                        out.emplace_back(k, RATES[i]);
                    }else{
                        it->second += RATES[i];
                    }
                }
                return true;
            }
        }
    }
    return false;
}

struct Spot{ const char* key; const char* map; std::vector<std::tuple<const char*, int, int>> who; };

int ceil_turns(int hp, double est){
    return est > 0 ? (int)std::ceil(hp / est) : 99;
}

}


int move_audit_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp"}, {});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen move-audit --decomp <pokefirered>\n");
        return 2;
    }
    std::string root = args.get("--decomp");
    Data data(root);
    Json W = Json::parse(read_file(root + "/src/data/wild_encounters.json"));
    const Json* group = nullptr;
    for (const Json& g : W.get("wild_encounter_groups")->items()){
        const Json* f = g.get("for_maps");
        if (f && f->truthy()){
            group = &g;
            break;
        }
    }
    if (group == nullptr) throw std::runtime_error("No wild encounter group for maps.");

    std::array<int, 6> IV, EV;
    IV.fill(15);
    EV.fill(60);
    auto mon = [&](const std::string& species, int level, const std::vector<std::string>& moves, bool ours){
        return Mon(data, species, level, moves, IV, nullptr, ours ? &EV : nullptr);
    };
    auto trained = [&](const std::string& name, int level) -> std::pair<std::string, std::vector<std::string>>{
        if (name == "LEAD") return Team::candidate(data, "STARTER", level, "CHARMANDER");
        if (name == "VOLTORB") return Team::candidate(data, "ELECTRODE", level);
        if (name == "EEVEE"){
            std::vector<std::string> mv = data.default_moves("SPECIES_EEVEE", 25);
            mv.at(0) = "MOVE_WATER_PULSE";
            return Team::grow(data, "SPECIES_VAPOREON", 25, level, &mv);
        }
        return Team::candidate(data, "LAPRAS", level);
    };
    const std::vector<Spot> SPOTS = {
        {"BROCK", "MAP_ROUTE2", {{"LEAD", 9, 18}}},
        {"RIVAL2", "MAP_ROUTE4", {{"LEAD", 18, 25}}},
        {"MISTY", "MAP_ROUTE24", {{"LEAD", 25, 34}}},
        {"ERIKA", "MAP_ROUTE7", {{"VOLTORB", 16, 25}, {"EEVEE", 25, 30}, {"LEAD", 34, 36}}},
        {"KOGA", "MAP_ROUTE15", {{"VOLTORB", 25, 33}, {"EEVEE", 30, 35}, {"LEAD", 36, 50}}},
        {"SABRINA", "MAP_ROUTE7", {{"LAPRAS", 25, 32}, {"LEAD", 50, 50}}},
        {"BLAINE", "MAP_POKEMON_MANSION_1F", {{"VOLTORB", 33, 42}, {"EEVEE", 35, 42}, {"LAPRAS", 32, 42}, {"LEAD", 50, 52}}},
        {"GIOVANNI", "MAP_POKEMON_MANSION_1F", {{"VOLTORB", 42, 47}, {"EEVEE", 42, 47}, {"LAPRAS", 42, 47}, {"LEAD", 52, 66}}},
        {"LEAGUE", "MAP_VICTORY_ROAD_2F", {{"VOLTORB", 47, 53}, {"EEVEE", 47, 53}, {"LAPRAS", 47, 53}, {"LEAD", 66, 74}}},
    };
    auto argmax = [](const std::vector<std::string>& moves, auto value){
        size_t best = 0;
        double v = value(moves[0]);
        for (size_t i = 1; i < moves.size(); i++){
            double x = value(moves[i]);
            if (x > v){
                best = i;
                v = x;
            }
        }
        return moves[best];
    };
    auto est_of = [](const std::vector<std::pair<std::string, double>>& est, const std::string& m){
        for (const auto& x : est){
            if (x.first == m) return x.second;
        }
        return 0.0;
    };

    for (const Spot& spot : SPOTS){
        Wild enc;
        if (!wild(*group, spot.map, enc)){
            std::printf("%s %s no land encounters\n", spot.key, spot.map);
            continue;
        }
        int total = 0;
        for (const auto& x : enc) total += x.second;
        std::printf("%s\n", std::string(100, '=').c_str());
        Wild common = enc;
        std::stable_sort(common.begin(), common.end(), [](const auto& a, const auto& b){ return a.second > b.second; });
        std::string list;
        for (size_t i = 0; i < common.size(); i++){
            if (i) list += ", ";
            list += fmt("%s %d (%d%%)", short_species(common[i].first.first).c_str(), common[i].first.second,
                        common[i].second * 100 / total);
        }
        std::printf("%s  %s  wild: %s\n", spot.key, spot.map, list.c_str());
        for (const auto& w : spot.who){
            std::string who = std::get<0>(w);
            int level = (std::get<1>(w) + std::get<2>(w)) / 2;
            auto t = trained(who, level);
            Mon me = mon(t.first, level, t.second, true);
            std::string mlist;
            for (size_t i = 0; i < t.second.size(); i++){
                if (i) mlist += " / ";
                mlist += short_move(t.second[i]);
            }
            std::printf("  %-8s %s L%d  moves: %s\n", who.c_str(), short_species(t.first).c_str(), level, mlist.c_str());
            double t_choice = 0.0, t_best = 0.0;
            struct Row{ int r; std::string fs; int fl; std::string choice, best; int tc, tb, hp; std::vector<std::pair<std::string, double>> est; };
            std::vector<Row> rows;
            for (const auto& e : enc){
                const std::string& fs = e.first.first;
                int fl = e.first.second;
                int r = e.second;
                Mon foe = mon(fs, fl, data.default_moves(fs, fl), false);
                std::vector<std::pair<std::string, double>> est;
                for (const auto& m : t.second){
                    est.emplace_back(m, est_damage(data, me, foe, m));
                }
                std::string choice = argmax(t.second, [&](const std::string& m){ return autostory_value(data, m, me.types, &foe.types); });
                std::string best = argmax(t.second, [&](const std::string& m){ return est_of(est, m); });
                int tc = ceil_turns(foe.max_hp, est_of(est, choice));
                int tb = ceil_turns(foe.max_hp, est_of(est, best));
                t_choice += r * std::min(tc, 20);
                t_best += r * std::min(tb, 20);
                rows.push_back(Row{r, fs, fl, choice, best, tc, tb, foe.max_hp, est});
            }
            std::printf("     average turns to KO: picked %.1f, best %.1f\n", t_choice / total, t_best / total);
            std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b){ return a.r > b.r; });
            for (const Row& x : rows){
                std::string flag;
                if (x.tc > x.tb) flag += "  <-- better: " + short_move(x.best);
                if (x.tb >= 4) flag += fmt("  [slow: %d turns]", x.tb);
                std::string ests;
                for (size_t i = 0; i < t.second.size(); i++){
                    if (i) ests += ", ";
                    ests += fmt("%s %lld", short_move(t.second[i]).c_str(), (long long)est_of(x.est, t.second[i]));
                }
                std::printf("     %3d%% %-10s L%-2d HP%3d  picks %-12s %2d turns (%s)%s\n",
                    x.r * 100 / total, short_species(x.fs).c_str(), x.fl, x.hp, short_move(x.choice).c_str(), x.tc,
                    ests.c_str(), flag.c_str());
            }
        }
    }

    //  The new C++ rule.
    std::printf("\n%s\n", std::string(100, '#').c_str());
    std::printf("New rule (C++ damage_estimate: IVs 15, no EVs, foe at the member's level)\n");
    auto st = [](int b, int L){ return (2 * b + 15) * L / 100 + 5; };
    auto hpv = [](int b, int L){ return (2 * b + 15) * L / 100 + L + 10; };
    auto cpp_est = [&](const std::string& me_sp, int L, const std::string& move, const std::string& foe_sp) -> double{
        const Move& mv = data.move(move);
        const std::string& e = mv.effect;
        double eff = data.effectiveness(mv.type, data.species(foe_sp).types);
        double d;
        if (e == "EFFECT_SONICBOOM" || e == "EFFECT_DRAGON_RAGE" || e == "EFFECT_LEVEL_DAMAGE"){
            d = eff == 0 ? 0 : (e == "EFFECT_SONICBOOM" ? 20 : e == "EFFECT_DRAGON_RAGE" ? 40 : L);
        }else{
            double base = autostory_base_damage(mv);
            if (base <= 0) return 0;
            bool phys = false;
            for (const char* t : {"NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL"}){
                if (mv.type == t) phys = true;
            }
            const Species& me = data.species(me_sp);
            const Species& foe = data.species(foe_sp);
            int A = st(me.base[phys ? ATK : SPA], L);
            int D = st(foe.base[phys ? DF : SPD], L);
            d = ((2.0 * L / 5 + 2) * base * A / D) / 50 + 2;
            if (mv.type == me.types.first || mv.type == me.types.second) d *= 1.5;
            d *= eff;
        }
        if (mv.accuracy) d *= mv.accuracy / 100.0;
        return d;
    };
    for (const Spot& spot : SPOTS){
        Wild enc;
        if (!wild(*group, spot.map, enc)){
            throw std::runtime_error(std::string("No land encounters on ") + spot.map);
        }
        int total = 0;
        for (const auto& x : enc) total += x.second;
        for (const auto& w : spot.who){
            std::string who = std::get<0>(w);
            if (who == "LEAD") continue;
            int level = (std::get<1>(w) + std::get<2>(w)) / 2;
            auto t = trained(who, level);
            const std::string& species = t.first;
            const auto& moves = t.second;
            Mon me = mon(species, level, moves, true);
            int worse = 0, shared = 0, t_new = 0;
            for (const auto& e : enc){
                const std::string& fs = e.first.first;
                int fl = e.first.second;
                int r = e.second;
                Mon foe = mon(fs, fl, data.default_moves(fs, fl), false);
                std::vector<std::pair<std::string, double>> est;
                for (const auto& m : moves){
                    est.emplace_back(m, est_damage(data, me, foe, m));
                }
                std::string nw = argmax(moves, [&](const std::string& m){ return cpp_est(species, level, m, fs); });
                std::string best = argmax(moves, [&](const std::string& m){ return est_of(est, m); });
                int tb = ceil_turns(foe.max_hp, est_of(est, best));
                int tn = ceil_turns(foe.max_hp, est_of(est, nw));
                double top = cpp_est(species, level, moves[0], fs);
                for (size_t i = 1; i < moves.size(); i++){
                    top = std::max(top, cpp_est(species, level, moves[i], fs));
                }
                int turns = top <= 0 ? 99 : (int)std::ceil(hpv(data.species(fs).base[HP], level) / top);
                if (tn > tb) worse += r;
                if (turns >= 4) shared += r;
                t_new += r * std::min(tn, 20);
            }
            std::printf("%-9s %-8s L%d: new pick worse than best in %d%%, lead comes in for %d%% of the battles, avg turns %.1f\n",
                spot.key, who.c_str(), level, worse * 100 / total, shared * 100 / total, (double)t_new / total);
        }
    }
    return 0;
}


}
}
}
