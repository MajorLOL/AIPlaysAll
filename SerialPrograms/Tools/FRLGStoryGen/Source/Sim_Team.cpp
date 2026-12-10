/*  FRLG Story Generator: team_sim.py
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Team battles for the end of the game (Elite Four, Champion): which
 *  Pokemon to catch next to the starter, and how far to train them. The
 *  team plays as the AutoStory can in FRLG: the best answer to the
 *  trainer's first Pokemon leads, a free switch at "Will PLAYER change
 *  POKeMON?", the best answer after a faint; each member uses its
 *  strongest move. The trainer AI is battle-sim's.
 *
 */

#include <algorithm>
#include <cstdio>
#include "Json.h"
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace Team{

std::pair<std::string, std::vector<std::string>> grow(
    const Data& data, std::string species, int start_level, int level,
    const std::vector<std::string>* start_moves,
    const std::vector<std::pair<int, std::string>>& teach,
    int stone_at, const std::string& stone_to, bool no_level_evo
){
    std::vector<std::string> moves = start_moves && !start_moves->empty()
        ? *start_moves : data.default_moves(species, start_level);
    for (int lvl = start_level + 1; lvl <= level; lvl++){
        for (const auto& x : data.learnset(species)){
            if (x.first == lvl) learn_move(data, species, moves, x.second, false);
        }
        const auto* evo = no_level_evo ? nullptr : data.evolution(species);
        if (evo && lvl >= evo->first){
            species = evo->second;
            for (const auto& x : data.learnset(species)){
                if (x.first == lvl) learn_move(data, species, moves, x.second, false);
            }
        }
        if (stone_at >= 0 && lvl == stone_at){
            species = stone_to;
        }
        for (const auto& t : teach){
            if (t.first == lvl) learn_move(data, species, moves, t.second, true);
        }
    }
    for (const auto& t : teach){
        if (t.first <= start_level) learn_move(data, species, moves, t.second, true);
    }
    return {species, moves};
}

std::pair<std::string, std::vector<std::string>> candidate(
    const Data& data, const std::string& name, int level, const std::string& starter
){
    if (name == "STARTER"){
        return lead_moves(data, "SPECIES_" + starter, level, 30);
    }
    if (name == "LAPRAS"){
        //  Silph Co. gift at 25; Surf over slot 1, Strength over slot 4.
        std::vector<std::string> mv = data.default_moves("SPECIES_LAPRAS", 25);
        mv.at(0) = "MOVE_SURF";
        if (mv.size() >= 4){
            mv[3] = "MOVE_STRENGTH";
        }else{
            mv.push_back("MOVE_STRENGTH");
        }
        return grow(data, "SPECIES_LAPRAS", 25, level, &mv);
    }
    if (name == "RAICHU"){
        return grow(data, "SPECIES_PIKACHU", 5, level, nullptr, {}, 27, "SPECIES_RAICHU");
    }
    if (name == "JOLTEON" || name == "FLAREON" || name == "VAPOREON"){
        std::vector<std::string> mv = data.default_moves("SPECIES_EEVEE", 25);
        std::vector<std::pair<int, std::string>> teach;
        if (name == "JOLTEON"){
            teach.emplace_back(25, "MOVE_SHOCK_WAVE");
        }
        return grow(data, "SPECIES_" + name, 25, level, &mv, teach);
    }
    struct Simple{ const char* name; const char* species; int level; int stone_at; const char* stone_to; };
    static const Simple SIMPLE[] = {
        {"ELECTRODE", "SPECIES_VOLTORB", 16, -1, ""},
        {"KADABRA", "SPECIES_ABRA", 10, -1, ""},
        {"MACHOKE_RT", "SPECIES_MACHOP", 17, -1, ""},
        {"MACHOKE_VR", "SPECIES_MACHOKE", 46, -1, ""},
        {"MAROWAK_VR", "SPECIES_MAROWAK", 46, -1, ""},
        {"ONIX_VR", "SPECIES_ONIX", 46, -1, ""},
        {"GOLBAT_VR", "SPECIES_GOLBAT", 44, -1, ""},
        {"PRIMEAPE", "SPECIES_PRIMEAPE", 42, -1, ""},
        {"FEAROW", "SPECIES_FEAROW", 42, -1, ""},
        {"ARBOK", "SPECIES_ARBOK", 44, -1, ""},
        {"VILEPLUME", "SPECIES_ODDISH", 14, 32, "SPECIES_VILEPLUME"},
        {"GYARADOS", "SPECIES_MAGIKARP", 5, -1, ""},
        {"MAROWAK_T", "SPECIES_CUBONE", 17, -1, ""},
        {"HAUNTER", "SPECIES_GASTLY", 18, -1, ""},
        {"GRAVELER", "SPECIES_GEODUDE", 17, -1, ""},
        {"DUGTRIO", "SPECIES_DUGTRIO", 30, -1, ""},
        {"ARCANINE", "SPECIES_GROWLITHE", 18, 35, "SPECIES_ARCANINE"},
    };
    for (const Simple& s : SIMPLE){
        if (name == s.name){
            return grow(data, s.species, s.level, level, nullptr, {}, s.stone_at, s.stone_to);
        }
    }
    throw std::runtime_error("KeyError: " + name);
}

}


namespace{

using Members = std::vector<std::pair<std::string, int>>;

Mon make(const Data& data, const std::string& name, int level, PyRandom& rng, const std::string& starter){
    auto c = Team::candidate(data, name, level, starter);
    std::array<int, 6> ivs = random_ivs(rng);
    Nature nature = rng.choice(NATURES);
    std::array<int, 6> evs;
    evs.fill(Team::EVS);
    return Mon(data, c.first, level, c.second, ivs, &nature, &evs);
}

double matchup(const Data& data, const Mon& me, const Mon& foe){
    double mine = 0, theirs = 0;
    bool any = false;
    for (const auto& m : me.moves){
        if (me.pp_get(m, 1) > 0){
            double d = est_damage(data, me, foe, m);
            if (!any || d > mine) mine = d;
            any = true;
        }
    }
    any = false;
    for (const auto& m : foe.moves){
        double d = est_damage(data, foe, me, m);
        if (!any || d > theirs) theirs = d;
        any = true;
    }
    bool faster = me.stat(SPE) >= foe.stat(SPE);
    double turns_me = mine > 0 ? foe.hp / mine : 99;
    double turns_foe = theirs > 0 ? me.hp / theirs : 99;
    return (turns_foe + (faster ? 0.5 : 0)) - turns_me;
}

Mon* pick(const Data& data, std::vector<Mon>& team, const Mon& foe, const Mon* exclude = nullptr){
    Mon* best = nullptr;
    double best_value = 0;
    for (Mon& m : team){
        if (m.hp <= 0 || &m == exclude) continue;
        double v = matchup(data, m, foe);
        if (best == nullptr || v > best_value){
            best = &m;
            best_value = v;
        }
    }
    return best;
}

bool team_battle(const Data& data, std::vector<Mon>& team, std::vector<Mon>& foes, const std::vector<std::string>& items_in,
                 PyRandom& rng, bool smart_ai, const std::string& policy, std::map<std::string, int>& heals,
                 int max_turns = 300){
    std::vector<std::string> items = items_in;
    std::vector<std::string> none;
    bool smart = policy == "smart";
    Mon* cur = smart ? pick(data, team, foes[0]) : &team[0];
    for (size_t i = 0; i < foes.size(); i++){
        Mon& foe = foes[i];
        if (i > 0 && smart){
            Mon* best = pick(data, team, foe);
            if (best != nullptr && best != cur && matchup(data, *best, foe) > matchup(data, *cur, foe) + 0.5){
                cur = best;
            }
        }
        cur->reset_volatile();
        bool done = false;
        for (int turn = 0; turn < max_turns; turn++){
            std::string foe_move, heal_item;
            for (const auto& it : items){
                auto a = ITEM_HEAL.find(it);
                if (a != ITEM_HEAL.end() && a->second && foe.hp * 4 < foe.max_hp && foe.hp > 0){
                    heal_item = it;
                    break;
                }
            }
            if (heal_item.empty()){
                foe_move = !foe.charging.empty() ? foe.charging : trainer_choice(data, foe, *cur, rng, smart_ai);
            }
            std::string my_item;
            if (cur->charging.empty() && !cur->recharge){
                my_item = player_item(*cur, none, heals);
            }
            std::string my_move;
            if (my_item.empty()){
                my_move = !cur->charging.empty() ? cur->charging : lead_choice(data, *cur, foe);
            }
            if (my_move == "MOVE_STRUGGLE") my_move = cur->moves[0];
            if (!my_item.empty()) use_player_item(*cur, my_item, none, heals);
            int lp = my_move.empty() ? 6 : data.move(my_move).priority;
            int fp = foe_move.empty() ? 6 : data.move(foe_move).priority;
            bool me_first;
            if (fp != lp){
                me_first = lp > fp;
            }else{
                int ms = cur->stat(SPE), fs = foe.stat(SPE);
                me_first = ms > fs || (ms == fs && rng.random() < 0.5);
            }
            if (!heal_item.empty()){
                items.erase(std::find(items.begin(), items.end(), heal_item));
                int amount = ITEM_HEAL.at(heal_item);
                foe.hp = amount > 1000 ? foe.max_hp : std::min(foe.max_hp, foe.hp + amount);
                if (heal_item == "ITEM_FULL_RESTORE"){
                    foe.status.clear();
                    foe.confused = 0;
                }
                me_first = true;
            }
            struct Act{ Mon* a; Mon* d; const std::string* mv; };
            Act order[2] = {{cur, &foe, &my_move}, {&foe, cur, &foe_move}};
            if (!me_first) std::swap(order[0], order[1]);
            for (int k = 0; k < 2; k++){
                Act& x = order[k];
                if (x.mv->empty() || x.a->hp <= 0 || x.d->hp <= 0) continue;
                if (can_move(*x.a, rng)) use_move(data, *x.a, *x.d, *x.mv, rng, x.a == order[0].a);
                if (x.a->hp <= 0 || x.d->hp <= 0) break;
            }
            if (cur->hp > 0) end_of_turn(*cur, foe);
            if (foe.hp > 0) end_of_turn(foe, *cur);
            cur->flinch = foe.flinch = false;
            if (foe.hp <= 0){
                done = true;
                break;
            }
            if (cur->hp <= 0){
                Mon* nxt = nullptr;
                if (smart){
                    nxt = pick(data, team, foe);
                }else{
                    for (Mon& m : team){
                        if (m.hp > 0){
                            nxt = &m;
                            break;
                        }
                    }
                }
                if (nxt == nullptr) return false;
                cur = nxt;
                cur->reset_volatile();
            }
        }
        if (!done) return false;
    }
    return true;
}

const std::pair<const char*, const char*> E4[] = {
    {"Lorelei", "TRAINER_ELITE_FOUR_LORELEI"},
    {"Bruno", "TRAINER_ELITE_FOUR_BRUNO"},
    {"Agatha", "TRAINER_ELITE_FOUR_AGATHA"},
    {"Lance", "TRAINER_ELITE_FOUR_LANCE"},
    {"Champion", "TRAINER_CHAMPION_FIRST_{rival}"},
};

std::vector<Mon> foes_of(const Data& data, const Trainer& t){
    std::vector<Mon> out;
    for (const auto& p : data.party(t.party)){
        out.push_back(trainer_mon(data, p));
    }
    return out;
}

std::vector<double> rates(const Data& data, const std::string& starter, const Members& members, int runs,
                          uint64_t seed, const std::string& policy, bool gauntlet){
    std::vector<double> out;
    if (gauntlet){
        std::vector<int> reached(5, 0), won(5, 0);
        PyRandom rng(seed);
        for (int r = 0; r < runs; r++){
            std::vector<Mon> team;
            for (const auto& m : members){
                team.push_back(make(data, m.first, m.second, rng, starter));
            }
            std::map<std::string, int> bag;
            for (size_t i = 0; i < 5; i++){
                reached[i]++;
                const Trainer& t = data.trainer(with_rival(E4[i].second, starter));
                std::vector<Mon> foes = foes_of(data, t);
                if (!team_battle(data, team, foes, t.items, rng, t.smart, policy, bag)) break;
                won[i]++;
                for (Mon& m : team){
                    m.hp = m.max_hp;
                    m.status.clear();
                    m.sleep = 0;
                    m.toxic = 0;
                }
            }
        }
        for (size_t i = 0; i < 5; i++){
            out.push_back(reached[i] ? (double)won[i] / reached[i] : 0.0);
        }
        return out;
    }
    for (const auto& e : E4){
        const Trainer& t = data.trainer(with_rival(e.second, starter));
        PyRandom rng(seed);
        int wins = 0;
        for (int r = 0; r < runs; r++){
            std::vector<Mon> team;
            for (const auto& m : members){
                team.push_back(make(data, m.first, m.second, rng, starter));
            }
            std::vector<Mon> foes = foes_of(data, t);
            std::map<std::string, int> heals;
            if (team_battle(data, team, foes, t.items, rng, t.smart, policy, heals)) wins++;
        }
        out.push_back((double)wins / runs);
    }
    return out;
}

std::vector<std::string> split(const std::string& s, char c){
    std::vector<std::string> out;
    size_t p = 0;
    while (true){
        size_t q = s.find(c, p);
        out.push_back(s.substr(p, q == std::string::npos ? std::string::npos : q - p));
        if (q == std::string::npos) return out;
        p = q + 1;
    }
}

}


int team_sim_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp", "--runs", "--starter", "--team", "--policy", "--level", "--lead", "--size", "--pool"},
              {"--search", "--gauntlet"});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen team-sim --decomp <pokefirered> [--runs 300] [--starter CHARMANDER]\n"
                             "    [--team NAME:LEVEL,...] [--policy smart] [--search] [--level 55] [--lead 70] [--size 2]\n"
                             "    [--gauntlet] [--pool NAME,...]\n");
        return 2;
    }
    int runs = args.get_int("--runs", 300);
    std::string starter = args.get("--starter", "CHARMANDER");
    std::string policy = args.get("--policy", "smart");
    bool gauntlet = args.flag("--gauntlet");
    Data data(args.get("--decomp"));

    auto show = [&](const Members& members){
        std::vector<double> r = rates(data, starter, members, runs, 1, policy, gauntlet);
        double total = 1.0;
        for (double x : r) total *= x;
        std::string desc, cols;
        for (size_t i = 0; i < members.size(); i++){
            if (i) desc += ", ";
            desc += fmt("%s %d", py_title(members[i].first).c_str(), members[i].second);
        }
        for (size_t i = 0; i < r.size(); i++){
            if (i) cols += " ";
            cols += fmt("%3lld%%", py_round(r[i] * 100));
        }
        std::printf("%-60s %s  all: %3lld%%\n", desc.c_str(), cols.c_str(), py_round(total * 100));
        return std::make_pair(r, total);
    };

    if (!args.get("--team").empty()){
        Members members;
        for (const auto& p : split(args.get("--team"), ',')){
            auto f = split(p, ':');
            members.emplace_back(f.at(0), std::atoi(f.at(1).c_str()));
        }
        show(members);
        for (const auto& m : members){
            auto c = Team::candidate(data, m.first, m.second, starter);
            std::string moves;
            for (size_t i = 0; i < c.second.size(); i++){
                if (i) moves += ", ";
                moves += py_title(c.second[i].substr(5));
            }
            std::printf("   %s %d: %s %s\n", m.first.c_str(), m.second, py_title(c.first.substr(8)).c_str(), moves.c_str());
        }
        return 0;
    }
    if (args.flag("--search")){
        std::vector<std::string> pool = split(args.get("--pool",
            "VAPOREON,JOLTEON,FLAREON,ONIX_VR,MACHOKE_VR,MAROWAK_VR,GOLBAT_VR,ARBOK,FEAROW,PRIMEAPE,ELECTRODE,KADABRA"), ',');
        int level = args.get_int("--level", 55);
        int size = args.get_int("--size", 2);
        Members base = {{"STARTER", args.get_int("--lead", 70)}, {"LAPRAS", level}};
        const std::map<std::string, int> late = {
            {"ONIX_VR", 46}, {"MACHOKE_VR", 46}, {"MAROWAK_VR", 46}, {"GOLBAT_VR", 45}, {"ARBOK", 44},
            {"FEAROW", 42}, {"PRIMEAPE", 42},
        };
        struct Result{ double total; std::vector<double> r; std::vector<std::string> combo; };
        std::vector<Result> results;
        //  itertools.combinations(pool, size)
        std::vector<size_t> idx;
        for (int i = 0; i < size; i++) idx.push_back((size_t)i);
        bool more = size >= 0 && (size_t)size <= pool.size();
        while (more){
            std::vector<std::string> combo;
            for (size_t i : idx) combo.push_back(pool[i]);
            int eevees = 0;
            for (const char* e : {"VAPOREON", "JOLTEON", "FLAREON"}){
                if (std::find(combo.begin(), combo.end(), e) != combo.end()) eevees++;
            }
            if (eevees <= 1){
                Members members = base;
                for (const auto& c : combo){
                    auto it = late.find(c);
                    members.emplace_back(c, it == late.end() ? level : it->second);
                }
                auto shown = show(members);
                std::vector<double> rounded;
                for (double x : shown.first) rounded.push_back(py_round2(x, 2));
                results.push_back(Result{shown.second, rounded, combo});
            }
            //  The next combination.
            int i = size - 1;
            while (i >= 0 && idx[(size_t)i] == (size_t)i + pool.size() - (size_t)size) i--;
            if (i < 0) break;
            idx[(size_t)i]++;
            for (size_t j = (size_t)i + 1; j < (size_t)size; j++) idx[j] = idx[j - 1] + 1;
        }
        std::stable_sort(results.begin(), results.end(), [](const Result& a, const Result& b){
            if (a.total != b.total) return a.total > b.total;
            if (a.r != b.r) return a.r > b.r;
            return a.combo > b.combo;
        });
        for (size_t k = 0; k < results.size() && k < 10; k++){
            const Result& x = results[k];
            std::string s = "(" + python_float_repr(x.total) + ", [";
            for (size_t i = 0; i < x.r.size(); i++){
                if (i) s += ", ";
                s += python_float_repr(x.r[i]);
            }
            s += "], (";
            for (size_t i = 0; i < x.combo.size(); i++){
                if (i) s += ", ";
                s += "'" + x.combo[i] + "'";
            }
            if (x.combo.size() == 1) s += ",";
            s += "))";
            std::printf("best: %s\n", s.c_str());
        }
    }
    return 0;
}


}
}
}
