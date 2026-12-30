/*  FRLG Story Generator: league_again_sim.py
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The League again (chapters 13 and 15), played as the AutoStory plays
 *  it: the team member for each foe by the C++ type score (a switch at
 *  the battle menu that costs the turn, a free one at "Will PLAYER change
 *  POKeMON?", the best one left after a faint, the legendary birds once
 *  the team is down); the foes come in the order the game picks, and use
 *  their items by its rule; one bag for all five battles (REVIVEs and MAX
 *  POTIONs, bought at the start of a round as far as the money goes, used
 *  between the rooms by the rules of story_heal_with_items()); a loss
 *  played again from the save in front of the room, or left standing
 *  (the game takes money and the League starts over). What does a policy
 *  cost, what does it bring, how long until the Champion is beaten?
 *
 */

#include <algorithm>
#include <cstdio>
#include "Sim.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


namespace{

using Types = std::pair<std::string, std::string>;

const std::map<std::string, std::vector<std::string>>& MOVES(){
    static const std::map<std::string, std::vector<std::string>> table = {
        {"STARTER", {"MOVE_CUT", "MOVE_FLAMETHROWER", "MOVE_SLASH", "MOVE_FLY"}},
        {"ELECTRODE", {"MOVE_SPARK", "MOVE_TACKLE", "MOVE_ROLLOUT", "MOVE_SONIC_BOOM"}},
        {"VAPOREON", {"MOVE_WATER_PULSE", "MOVE_BITE", "MOVE_AURORA_BEAM", "MOVE_HYDRO_PUMP"}},
        {"LAPRAS", {"MOVE_SURF", "MOVE_ROCK_SMASH", "MOVE_ICE_BEAM", "MOVE_STRENGTH"}},
    };
    return table;
}
struct Bird{ const char* species; int level; std::vector<std::string> moves; };
const std::vector<Bird>& BIRDS(){
    static const std::vector<Bird> table = {
        {"SPECIES_ZAPDOS", 50, {"MOVE_THUNDER_WAVE", "MOVE_AGILITY", "MOVE_DETECT", "MOVE_DRILL_PECK"}},
        {"SPECIES_ARTICUNO", 50, {"MOVE_MIST", "MOVE_AGILITY", "MOVE_MIND_READER", "MOVE_ICE_BEAM"}},
    };
    return table;
}
//  team_for() in PokemonFRLG_AutoStory.cpp: types, attack types, strength.
struct CppTeam{ Types types; std::vector<std::string> attacks; double strength; };
const std::map<std::string, CppTeam>& CPP(){
    static const std::map<std::string, CppTeam> table = {
        {"STARTER", {{"FIRE", "FLYING"}, {"FIRE", "FLYING", "NORMAL"}, 2.0}},
        {"ELECTRODE", {{"ELECTRIC", "ELECTRIC"}, {"ELECTRIC", "NORMAL"}, 1.0}},
        {"VAPOREON", {{"WATER", "WATER"}, {"WATER", "ICE", "DARK", "NORMAL"}, 1.0}},
        {"LAPRAS", {{"WATER", "ICE"}, {"WATER", "ICE", "NORMAL"}, 1.0}},
    };
    return table;
}
const std::map<std::string, std::vector<std::string>>& LEAGUE_ATTACKS(){
    static const std::map<std::string, std::vector<std::string>> table = {
        {"aerodactyl", {"FLYING", "NORMAL", "ROCK"}}, {"alakazam", {"PSYCHIC"}}, {"arbok", {"DARK", "POISON", "STEEL"}},
        {"arcanine", {"DARK", "FIRE", "NORMAL"}}, {"blastoise", {"DARK", "NORMAL", "WATER"}},
        {"charizard", {"FIRE", "FLYING", "NORMAL"}}, {"cloyster", {"WATER"}}, {"dewgong", {"ICE", "WATER"}},
        {"dragonair", {"DRAGON", "NORMAL"}}, {"dragonite", {"DRAGON", "FLYING", "NORMAL"}},
        {"exeggutor", {"GRASS", "NORMAL"}}, {"gengar", {"GHOST", "POISON"}}, {"golbat", {"DARK", "FLYING", "POISON"}},
        {"gyarados", {"DARK", "DRAGON", "NORMAL", "WATER"}}, {"hitmonchan", {"FIGHTING", "ROCK"}},
        {"hitmonlee", {"FIGHTING", "NORMAL"}}, {"jynx", {"ICE", "NORMAL"}}, {"lapras", {"ICE", "NORMAL", "WATER"}},
        {"machamp", {"FIGHTING", "ROCK"}}, {"onix", {"GROUND", "NORMAL", "ROCK", "STEEL"}}, {"pidgeot", {"FLYING"}},
        {"rhydon", {"GROUND", "NORMAL", "ROCK"}}, {"slowbro", {"ICE", "WATER"}}, {"venusaur", {"GRASS"}},
    };
    return table;
}
const int PRIZE[5] = {5400, 5600, 5800, 6000, 6300};
const double ROOM_MIN[5] = {6.0, 5.5, 4.0, 9.0, 5.5};     //  minutes a room takes
constexpr int WHITEOUT = 9360;
constexpr int PRICE_REV = 1500;
constexpr int PRICE_POT = 2500;

struct Cfg{
    int rev = 0;
    int pot = 0;
    double below = 0.0;
    double last_below = 0.0;
    int tries = 3;
    bool has_lead_below = false;
    double lead_below = 0;
    bool has_lead_last_below = false;
    double lead_last_below = 0;
    bool in_battle = false;
    bool in_last = false;           //  In the last battle, whatever "in_battle" says.
    bool has_strength = false;
    double strength = 0;
};
struct Bag{
    int rev = 0;
    int pot = 0;
    int used_rev = 0;
    int used_pot = 0;
};

class League{
public:
    explicit League(const Data& d) : data(d) {}

    double score(const std::string& key, const Mon& foe, const Cfg& cfg) const{
        const CppTeam& c = CPP().at(key);
        double s = c.strength;
        if (cfg.has_strength && key == "STARTER") s = cfg.strength;
        double off = 0.25;
        for (const auto& t : c.attacks){
            double e = data.effectiveness(t, foe.types);
            if (t == c.types.first || t == c.types.second) e *= 1.5;
            off = std::max(off, e);
        }
        std::string slug = lower(foe.species.substr(8));
        auto it = LEAGUE_ATTACKS().find(slug);
        std::vector<std::string> foe_attacks = it != LEAGUE_ATTACKS().end()
            ? it->second : std::vector<std::string>{foe.types.first, foe.types.second};
        double dfn = 0.25;
        for (const auto& t : foe_attacks){
            double e = data.effectiveness(t, c.types);
            if (t == foe.types.first || t == foe.types.second) e *= 1.5;
            dfn = std::max(dfn, e);
        }
        return s * off / dfn;
    }

    void make_team(const std::vector<std::pair<std::string, int>>& levels, PyRandom& rng,
                   std::vector<Mon>& team, std::vector<Mon>& birds) const{
        team.clear();
        birds.clear();
        for (const auto& l : levels){
            auto c = Team::candidate(data, l.first, l.second, "CHARMANDER");
            std::array<int, 6> ivs = random_ivs(rng);
            Nature nature = rng.choice(NATURES);
            std::array<int, 6> evs;
            evs.fill(Team::EVS);
            Mon m(data, c.first, l.second, MOVES().at(l.first), ivs, &nature, &evs);
            m.ability = random_ability(data, c.first, rng);
            m.badges = Team::BADGES;
            m.key = l.first;
            team.push_back(m);
        }
        for (const Bird& b : BIRDS()){
            std::array<int, 6> ivs = random_ivs(rng);
            Nature nature = rng.choice(NATURES);
            std::array<int, 6> evs{};
            Mon m(data, b.species, b.level, b.moves, ivs, &nature, &evs);
            m.ability = random_ability(data, b.species, rng);
            m.badges = Team::BADGES;
            birds.push_back(m);
        }
    }

    static void full_heal(std::vector<Mon>& mons){
        for (Mon& m : mons){
            m.hp = m.max_hp;
            m.clear_status();
            m.reset_pp();
        }
    }

    //  GetMostSuitableMonToSwitchInto(): who comes in for a foe that fainted
    //  (place "i" and later are still in its party, in the order it has them).
    //  First whose types do the least well against the player's Pokemon (the
    //  game's own mistake), if it has a move that is super effective. Else the
    //  first with the best move by type alone: AI_CalcDmg() reckons with the
    //  stats of the one that fainted and the last move used in the battle, and
    //  only the types are those of the move it looks at.
    size_t next_foe(const std::vector<Mon>& foes, size_t i, const Mon& mine) const{
        std::vector<size_t> left;
        for (size_t k = i; k < foes.size(); k++) left.push_back(k);
        std::vector<std::string> mine_types{mine.types.first};
        if (mine.types.second != mine.types.first) mine_types.push_back(mine.types.second);
        while (!left.empty()){
            double most = 0;
            size_t best = 0;
            for (size_t k : left){
                double e = 1;
                for (const auto& t : mine_types) e *= data.effectiveness(t, foes[k].types);
                if (e > most){
                    most = e;
                    best = k;
                }
            }
            if (most <= 0) break;
            for (const auto& m : foes[best].moves){
                if (data.move(m).power > 0 && data.effectiveness(data.move(m).type, mine.types) > 1) return best;
            }
            left.erase(std::find(left.begin(), left.end(), best));
        }
        //  (The base damage is the same for all of them. It is kept in a byte,
        //  which matters only above 255: not here.)
        double most = 0;
        size_t best = i;
        const Mon& out = foes[i - 1];
        for (size_t k = i; k < foes.size(); k++){
            for (const auto& m : foes[k].moves){
                const Move& move = data.move(m);
                if (move.power == 1) continue;
                double d = data.effectiveness(move.type, mine.types);
                if (move.type == out.types.first || move.type == out.types.second) d *= 1.5;
                if (most < d){
                    most = d;
                    best = k;
                }
            }
        }
        return best;
    }

    bool battle(std::vector<Mon>& team, std::vector<Mon>& birds, std::vector<Mon>& foes,
                const std::vector<std::string>& items_in, PyRandom& rng, const Cfg& cfg, Bag& bag) const{
        std::vector<std::string> items = items_in;
        //  Nothing of the room before (stat stages, confusion).
        for (Mon& m : team) m.reset_volatile();
        for (Mon& m : birds) m.reset_volatile();
        Mon* cur = nullptr;
        for (Mon& m : team){
            if (m.hp > 0){
                cur = &m;
                break;
            }
        }
        if (cur == nullptr){
            for (Mon& b : birds){
                if (b.hp > 0){
                    cur = &b;
                    break;
                }
            }
        }
        if (cur == nullptr) return false;

        auto best = [&](const Mon& foe, const Mon* exclude) -> Mon*{
            Mon* out = nullptr;
            double v = 0;
            for (Mon& m : team){
                if (m.hp <= 0 || &m == exclude) continue;
                double s = score(m.key, foe, cfg);
                if (out == nullptr || s > v){
                    out = &m;
                    v = s;
                }
            }
            return out;
        };
        auto sc = [&](const Mon& m, const Mon& foe){
            return m.key.empty() ? 0.0 : score(m.key, foe, cfg);
        };

        for (size_t i = 0; i < foes.size(); i++){
            if (i > 0){
                //  (The others keep their order: the first one wins a tie.)
                const auto next = foes.begin() + (std::ptrdiff_t)next_foe(foes, i, *cur);
                std::rotate(foes.begin() + (std::ptrdiff_t)i, next, next + 1);
            }
            Mon& foe = foes[i];
            bool switching = false;
            Mon* b = best(foe, cur);
            if (i > 0){
                if (b != nullptr && sc(*b, foe) >= sc(*cur, foe) * 1.25 + 0.25){
                    cur = b;
                    cur->reset_volatile();
                }
                comes_in(foe, *cur);
            }else{
                comes_in(foe, *cur);
                if (b != nullptr && sc(*b, foe) >= sc(*cur, foe) * 1.5 + 0.5){
                    cur = b;
                    switching = true;
                }
            }
            if (!switching){
                cur->new_foe();
            }else{
                cur->reset_volatile();
            }
            bool done = false;
            for (int turn = 0; turn < 300; turn++){
                std::string foe_move, heal_item;
                //  ShouldUseItem(): each item after the first only with that
                //  many Pokemon left, so most of the four FULL RESTOREs of
                //  the Champion go to his last ones.
                const size_t used = items_in.size() - items.size();
                const bool held_back = used > 0 && foes.size() - i > items.size() + 1;
                for (const auto& it : items){
                    if (held_back) break;
                    auto a = ITEM_HEAL.find(it);
                    if (a != ITEM_HEAL.end() && a->second && foe.hp * 4 < foe.max_hp && foe.hp > 0){
                        heal_item = it;
                        break;
                    }
                }
                if (heal_item.empty()){
                    foe_move = !foe.charging.empty() ? foe.charging : trainer_choice(data, foe, *cur, rng, true);
                }
                bool my_item = false;
                if (cfg.in_battle && !switching && cur->charging.empty() && !cur->recharge){
                    if (cur->hp * 3 < cur->max_hp && bag.pot > 0) my_item = true;
                }
                std::string my_move;
                if (!my_item && !switching){
                    my_move = !cur->charging.empty() ? cur->charging : lead_choice(data, *cur, foe);
                }
                if (my_item){
                    bag.pot--;
                    bag.used_pot++;
                    cur->hp = cur->max_hp;
                }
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
                    foe.hp = foe.max_hp;
                    foe.status.clear();
                    foe.confused = 0;
                    me_first = true;
                }
                switching = false;
                struct Act{ Mon* a; Mon* d; const std::string* mv; };
                Act order[2] = {{cur, &foe, &my_move}, {&foe, cur, &foe_move}};
                if (!me_first) std::swap(order[0], order[1]);
                for (int k = 0; k < 2; k++){
                    Act& x = order[k];
                    if (x.mv->empty() || x.a->hp <= 0 || x.d->hp <= 0) continue;
                    if (can_move(*x.a, rng)) use_move(data, *x.a, *x.d, *x.mv, rng, x.a == order[0].a);
                    if (x.a->hp <= 0 || x.d->hp <= 0) break;
                }
                if (cur->hp > 0) end_of_turn(*cur, foe, rng);
                if (foe.hp > 0) end_of_turn(foe, *cur, rng);
                cur->flinch = foe.flinch = false;
                if (cur->hp <= 0){
                    Mon* nxt = best(foe, cur);
                    if (nxt == nullptr){
                        for (Mon& bd : birds){
                            if (bd.hp > 0){
                                nxt = &bd;
                                break;
                            }
                        }
                    }
                    //  The last one down is a loss, also with the foe down.
                    if (nxt == nullptr) return false;
                    cur = nxt;
                    cur->reset_volatile();
                    comes_in(*cur, foe);
                }
                if (foe.hp <= 0){
                    done = true;
                    break;
                }
            }
            if (!done) return false;
        }
        return true;
    }

    static void heal_between(std::vector<Mon>& team, Bag& bag, const Cfg& cfg, bool last){
        for (Mon& m : team){
            if (m.hp <= 0 && bag.rev > 0){
                bag.rev--;
                bag.used_rev++;
                m.hp = m.max_hp / 2;
                m.clear_status();
            }
        }
        double below = last ? cfg.last_below : cfg.below;
        double lead_below = last
            ? (cfg.has_lead_last_below ? cfg.lead_last_below : below)
            : (cfg.has_lead_below ? cfg.lead_below : below);
        for (size_t k = 0; k < team.size(); k++){
            Mon& m = team[k];
            double limit = k == 0 ? lead_below : below;
            if (m.hp > 0 && m.hp < m.max_hp * limit && bag.pot > 0){
                bag.pot--;
                bag.used_pot++;
                m.hp = m.max_hp;
                m.clear_status();
            }
        }
    }

    struct Result{ bool won; double minutes; long long money; int rounds; int whiteouts; Bag bag; };

    Result campaign(const std::vector<std::pair<std::string, int>>& levels, const Cfg& cfg, PyRandom& rng, long long money0) const{
        std::vector<Mon> team, birds;
        make_team(levels, rng, team, birds);
        static const char* const ROOMS[5] = {
            "TRAINER_ELITE_FOUR_LORELEI", "TRAINER_ELITE_FOUR_BRUNO", "TRAINER_ELITE_FOUR_AGATHA",
            "TRAINER_ELITE_FOUR_LANCE", "TRAINER_CHAMPION_FIRST_SQUIRTLE",
        };
        long long money = money0;
        Bag bag;
        double minutes = 0.0;
        int whiteouts = 0;
        const int rounds = 8;
        for (int rnd = 0; rnd < rounds; rnd++){
            full_heal(team);
            full_heal(birds);
            //  The kit: top up as far as the money goes, REVIVEs first.
            for (int want = cfg.rev - bag.rev; want > 0 && money >= PRICE_REV; want--){
                money -= PRICE_REV;
                bag.rev++;
            }
            for (int want = cfg.pot - bag.pot; want > 0 && money >= PRICE_POT; want--){
                money -= PRICE_POT;
                bag.pot++;
            }
            minutes += 1.5;
            int room = 0;
            int tries = 0;
            while (room < 5){
                std::vector<Mon> saved_team = team, saved_birds = birds;
                Bag saved_bag = bag;
                int fit = 0;
                for (const Mon& m : team){
                    if (m.hp > 0) fit++;
                }
                const Trainer& t = data.trainer(ROOMS[room]);
                std::vector<Mon> foes;
                for (const auto& p : data.party(t.party)){
                    foes.push_back(trainer_mon(data, p));
                }
                Cfg here = cfg;
                here.in_battle = cfg.in_battle || (cfg.in_last && room == 4);
                bool ok = battle(team, birds, foes, t.items, rng, here, bag);
                minutes += ROOM_MIN[room];
                if (ok){
                    money += PRIZE[room];
                    if (room < 4) heal_between(team, bag, cfg, room == 3);
                    room++;
                    tries = 0;
                    continue;
                }
                tries++;
                bool worn = fit * 2 <= (int)team.size();
                if (!worn && tries < cfg.tries){
                    team = saved_team;
                    birds = saved_birds;
                    bag = saved_bag;
                    minutes += 0.5;
                    continue;
                }
                break;
            }
            if (room >= 5){
                return Result{true, minutes, money, rnd + 1, whiteouts, bag};
            }
            whiteouts++;
            money -= std::min<long long>(money, WHITEOUT);
            minutes += 1.0;
        }
        return Result{false, minutes, money, rounds, whiteouts, bag};
    }

    void run(const char* name, const std::vector<std::pair<std::string, int>>& levels, const Cfg& cfg,
             int n, long long money0, uint64_t seed = 7) const{
        PyRandom rng(seed);
        int won = 0, first = 0;
        double mins = 0;
        long long monies = 0, rounds = 0, wo = 0, ur = 0, up = 0;
        for (int i = 0; i < n; i++){
            Result r = campaign(levels, cfg, rng, money0);
            won += r.won ? 1 : 0;
            mins += r.minutes;
            monies += r.money - money0;
            rounds += r.rounds;
            wo += r.whiteouts;
            ur += r.bag.used_rev;
            up += r.bag.used_pot;
            if (r.whiteouts == 0) first++;
        }
        double avg_mins = mins / n, avg_money = (double)monies / n;
        std::printf("%-44s done %3lld%%  first round %3lld%%  %5.0f min  money %+7.0f  per hour %+6.0f  rounds %.2f  whiteouts %.2f  rev %.1f pot %.1f\n",
            name, py_round(100.0 * won / n), py_round(100 * ((double)first / n)), avg_mins, avg_money,
            avg_money / avg_mins * 60, (double)rounds / n, (double)wo / n, (double)ur / n, (double)up / n);
        std::fflush(stdout);
    }

private:
    const Data& data;
};

}


int league_again_sim_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp", "--runs", "--lead", "--level", "--money"}, {});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen league-again-sim --decomp <pokefirered> [--runs 150] [--lead 78] [--level 62] [--money 15000]\n");
        return 2;
    }
    Data data(args.get("--decomp"));
    League league(data);
    int n = args.get_int("--runs", 150);
    int lead = args.get_int("--lead", 78);
    int level = args.get_int("--level", 62);
    long long money = args.get_int("--money", 15000);
    std::vector<std::pair<std::string, int>> levels = {
        {"STARTER", lead}, {"ELECTRODE", level}, {"VAPOREON", level}, {"LAPRAS", level},
    };
    std::printf("Charizard %d, the others %d; %d campaigns each; %lld to start with\n", lead, level, n, money);
    Cfg base;
    //  story_heal_with_items(), modes 2 and 3.
    Cfg program = base;
    program.rev = 4;
    program.pot = 8;
    program.in_last = true;
    program.below = 0.25;
    program.last_below = 0.5;
    program.has_lead_below = true;
    program.lead_below = 0.5;
    program.has_lead_last_below = true;
    program.lead_last_below = 0.7;

    auto with = [&](Cfg c, int rev, int pot, double below, double last_below, bool in_battle = false){
        c.rev = rev;
        c.pot = pot;
        c.below = below;
        c.last_below = last_below;
        c.in_battle = in_battle;
        return c;
    };
    league.run("no items, 3 tries a save", levels, base, n, money);
    league.run("4 REVIVE", levels, with(base, 4, 0, 0.0, 0.0), n, money);
    league.run("4 REVIVE + 4 pot (<60% always)", levels, with(base, 4, 4, 0.6, 0.6), n, money);
    league.run("4 REVIVE + 4 pot (<40%, last <60%)", levels, with(base, 4, 4, 0.4, 0.6), n, money);
    league.run("  the same, in battle as well", levels, with(base, 4, 4, 0.4, 0.6, true), n, money);
    league.run("the program: 4 + 8, in battle at the last", levels, program, n, money);
    Cfg fewer = program;
    fewer.pot = 4;
    league.run("  the same, 4 + 4", levels, fewer, n, money);
    fewer.in_last = false;
    league.run("  4 + 4, not in battle", levels, fewer, n, money);
    Cfg in_all = program;
    in_all.in_battle = true;
    league.run("  the program, in every battle", levels, in_all, n, money);
    Cfg one_try = program;
    one_try.tries = 1;
    league.run("  the same, 1 try a save", levels, one_try, n, money);
    Cfg three = program;
    three.rev = 3;
    three.pot = 3;
    league.run("  the same, 3 + 3", levels, three, n, money);
    Cfg strong = program;
    strong.has_strength = true;
    strong.strength = 3.0;
    league.run("  the same, starter strength 3", levels, strong, n, money);
    league.run("  the same, no money to start with", levels, program, n, 0);
    return 0;
}


}
}
}
