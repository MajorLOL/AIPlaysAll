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
 *  --gauntlet: the five rooms one after the other with one bag, as the
 *  story plays its first League (chapter 10). The PP do not come back
 *  between the rooms, HP only with the items of that bag.
 *
 */

#include <algorithm>
#include <cstdio>
#include <stdexcept>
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
        {"ZAPDOS", "SPECIES_ZAPDOS", LEGENDARY_BIRD_LEVEL, -1, ""},
        {"ARTICUNO", "SPECIES_ARTICUNO", LEGENDARY_BIRD_LEVEL, -1, ""},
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

struct Member{
    std::string name;
    int level;
    std::vector<std::string> moves;     //  empty: the ones it learns
    double strength = 1.0;              //  --policy story: StoryTeamMember::strength, 0 = it does not fight
};
using Members = std::vector<Member>;
using Bag = std::map<std::string, int>;

//  What the story buys at the Indigo Plateau (C10_02_ITEMS).
constexpr int STORY_FULL_RESTORES = 20;
constexpr int STORY_REVIVES = 4;
//  --retry-room: how often one room is tried.
constexpr int ROOM_TRIES = 10;

//  What the options change. The lead: the first of the team.
struct Plan{
    std::vector<std::string> lead_moves;        //  empty: the ones it learns
    std::array<int, 6> evs{};                   //  hp atk df spe spa spd
    std::array<int, 6> lead_evs{};
    Bag bag;
    bool retry_room = false;
    std::vector<const Fight*> fights;           //  each on its own (--fights), or the League's rooms
};

//  A member's species and moves.
std::pair<std::string, std::vector<std::string>> member_of(
    const Data& data, const Members& members, size_t index, const std::string& starter, const Plan& plan
){
    auto c = Team::candidate(data, members[index].name, members[index].level, starter);
    if (!members[index].moves.empty()){
        c.second = members[index].moves;
    }else if (index == 0 && !plan.lead_moves.empty()){
        c.second = plan.lead_moves;
    }
    return c;
}

std::vector<Mon> make_team(const Data& data, const Members& members, PyRandom& rng, const std::string& starter, const Plan& plan){
    static const std::array<int, 6> UNTRAINED{};
    std::vector<Mon> team;
    for (size_t i = 0; i < members.size(); i++){
        auto c = member_of(data, members, i, starter, plan);
        std::array<int, 6> ivs = random_ivs(rng);
        Nature nature = rng.choice(NATURES);
        //  A legendary bird at the level it is caught at has fought no one yet.
        const bool caught = members[i].level == Team::LEGENDARY_BIRD_LEVEL
            && (members[i].name == "ZAPDOS" || members[i].name == "ARTICUNO");
        const std::array<int, 6>& evs = i == 0 ? plan.lead_evs : caught ? UNTRAINED : plan.evs;
        Mon m(data, c.first, members[i].level, c.second, ivs, &nature, &evs);
        m.ability = random_ability(data, c.first, rng);
        m.badges = Team::BADGES;
        team.push_back(m);
    }
    return team;
}

std::vector<double> strengths(const Members& members){
    std::vector<double> out;
    for (const Member& m : members) out.push_back(m.strength);
    return out;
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

//  --policy story: who comes in as the program chooses it (team_score() in
//  PokemonFRLG_AutoStoryBattle.cpp), by the types alone: the best hit of the
//  member on the foe over the best hit of the foe on it, times "strength".
//  The levels, the PP and the HP that are left do not count.
double best_hit(const Data& data, const Mon& att, const Mon& def){
    double best = 0.25;
    for (const std::string& name : att.moves){
        const Move& m = data.move(name);
        if (m.power <= 0) continue;
        double e = data.effectiveness(m.type, def.types);
        if (m.type == "GROUND" && def.ability == "LEVITATE") e = 0;
        if (att.has_type(m.type.c_str())) e *= 1.5;
        best = std::max(best, e);
    }
    return best;
}
double story_score(const Data& data, const Mon& me, double strength, const Mon& foe){
    return me.hp <= 0 ? 0 : strength * best_hit(data, me, foe) / best_hit(data, foe, me);
}
//  The best of the ones that fight and are not down, without "exclude".
Mon* story_pick(const Data& data, std::vector<Mon>& team, const std::vector<double>& strength, const Mon& foe, const Mon* exclude){
    Mon* best = nullptr;
    double best_score = -1;
    for (size_t i = 0; i < team.size(); i++){
        if (&team[i] == exclude || team[i].hp <= 0 || strength[i] <= 0) continue;
        const double score = story_score(data, team[i], strength[i], foe);
        if (score > best_score){
            best = &team[i];
            best_score = score;
        }
    }
    return best;
}
Mon* first_standing(std::vector<Mon>& team){
    for (Mon& m : team){
        if (m.hp > 0) return &m;
    }
    return nullptr;
}

//  The player's turns, and how many of them were STRUGGLE.
struct Tally{
    long long turns = 0;
    long long struggles = 0;
};

bool team_battle(const Data& data, std::vector<Mon>& team, std::vector<Mon>& foes, const std::vector<std::string>& items_in,
                 PyRandom& rng, bool smart_ai, const std::string& policy, const std::vector<double>& strength,
                 Bag& heals, Tally& tally, int max_turns = 300){
    std::vector<std::string> items = items_in;
    std::vector<std::string> none;
    //  Nothing of the room before (stat stages, confusion): pick() looks at
    //  the whole team.
    for (Mon& m : team) m.reset_volatile();
    const bool smart = policy == "smart";
    const bool story = policy == "story";
    auto score = [&](const Mon& m, const Mon& foe){
        return story_score(data, m, strength[(size_t)(&m - team.data())], foe);
    };
    Mon* cur = smart ? pick(data, team, foes[0]) : first_standing(team);
    if (cur == nullptr) return false;
    comes_in(*cur, foes[0]);
    for (size_t i = 0; i < foes.size(); i++){
        Mon& foe = foes[i];
        Mon* before = cur;
        if (i > 0 && smart){
            Mon* best = pick(data, team, foe);
            if (best != nullptr && best != cur && matchup(data, *best, foe) > matchup(data, *cur, foe) + 0.5){
                cur = best;
            }
        }else if (i > 0 && story){
            //  "Will PLAYER change POKeMON?"
            Mon* best = story_pick(data, team, strength, foe, cur);
            if (best != nullptr && score(*best, foe) >= score(*cur, foe) * 1.25 + 0.25) cur = best;
        }
        if (cur != before){
            before->reset_volatile();
            comes_in(*cur, foe);
        }else{
            cur->new_foe();     //  Its stat stages stay until it is switched.
        }
        comes_in(foe, *cur);
        bool done = false;
        for (int turn = 0; turn < max_turns; turn++){
            //  The trainer's first Pokemon: no free switch, it costs the turn.
            bool switched = false;
            if (story && i == 0 && turn == 0){
                Mon* best = story_pick(data, team, strength, foe, cur);
                if (best != nullptr && score(*best, foe) >= score(*cur, foe) * 1.5 + 0.5){
                    cur->reset_volatile();
                    cur = best;
                    comes_in(*cur, foe);
                    switched = true;
                }
            }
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
            if (!switched && cur->charging.empty() && !cur->recharge){
                my_item = player_item(*cur, none, heals);
            }
            std::string my_move;
            if (!switched && my_item.empty()){
                my_move = !cur->charging.empty() ? cur->charging : lead_choice(data, *cur, foe);
            }
            tally.turns++;
            if (my_move == "MOVE_STRUGGLE") tally.struggles++;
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
            if (cur->hp > 0) end_of_turn(*cur, foe, rng);
            if (foe.hp > 0) end_of_turn(foe, *cur, rng);
            cur->flinch = foe.flinch = false;
            if (cur->hp <= 0){
                Mon* nxt = smart ? pick(data, team, foe) : story ? story_pick(data, team, strength, foe, cur) : nullptr;
                //  --policy story: the ones that do not fight, when nobody else is left.
                if (nxt == nullptr) nxt = first_standing(team);
                //  The last one down is a loss, also when it took the foe
                //  along (recoil, STRUGGLE).
                if (nxt == nullptr) return false;
                cur = nxt;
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

//  How much of the damage that all of its PP can do is left: 0 to 1.
double attack_left(const Data& data, const Mon& m){
    double left = 0, full = 0;
    for (const auto& x : m.pp){
        double value = autostory_value(data, x.first, m.types);
        left += value * x.second;
        full += value * data.move(x.first).pp;
    }
    return full > 0 ? left / full : 1.0;
}

//  One of the bag, if there is one.
bool take(Bag& bag, const char* item){
    auto it = bag.find(item);
    if (it == bag.end() || it->second <= 0) return false;
    it->second--;
    return true;
}

}

//  After a room. The HP as the program's story_heal_with_items() does in the
//  first League: a REVIVE for who is down, a FULL RESTORE for who is below
//  60% of its HP, the lead first (a status alone is left as it is).
//  The PP: only with --elixirs and --max-elixirs (the program does not do
//  this), and only the lead's. An ELIXIR gives each of its moves 10 PP, a
//  MAX ELIXIR all of them (sItemEffect_Elixir, sItemEffect_MaxElixir). They
//  are used when less than half of its attack is left (attack_left()),
//  before the last room when any PP of an attack is missing.
void Team::heal_between(const Data& data, std::vector<Mon>& team, std::map<std::string, int>& bag, bool before_last){
    for (Mon& m : team){
        if (m.hp <= 0 && take(bag, "ITEM_REVIVE")){
            m.hp = m.max_hp / 2;
            m.clear_status();
        }
    }
    for (Mon& m : team){
        if (m.hp > 0 && m.hp * 100 < m.max_hp * 60 && take(bag, "ITEM_FULL_RESTORE")){
            m.hp = m.max_hp;
            m.clear_status();
        }
    }
    Mon& lead = team[0];
    while (lead.hp > 0 && attack_left(data, lead) < (before_last ? 1.0 : 0.5)){
        if (take(bag, "ITEM_ELIXIR")){
            for (auto& x : lead.pp){
                x.second = std::min(data.move(x.first).pp, x.second + 10);
            }
        }else if (take(bag, "ITEM_MAX_ELIXIR")){
            lead.reset_pp();
        }else{
            break;
        }
    }
}

namespace{

struct Rates{
    //  Of the ones that got to each room: how many got through it.
    std::vector<double> rooms;
    //  The gauntlet only.
    std::vector<double> first_try;      //  ... at the first try
    std::vector<double> lost;           //  lost battles in each room, per League
    Bag used;                           //  items of all the Leagues won
    int won = 0;
    Tally tally;
};

Rates gauntlet_rates(const Data& data, const std::string& starter, const Members& members, int runs,
                     uint64_t seed, const std::string& policy, const Plan& plan){
    std::vector<int> reached(5, 0), won(5, 0), first(5, 0), lost(5, 0);
    const std::vector<double> strength = strengths(members);
    Rates out;
    PyRandom rng(seed);
    for (int r = 0; r < runs; r++){
        std::vector<Mon> team = make_team(data, members, rng, starter, plan);
        Bag bag = plan.bag;
        size_t room = 0;
        for (; room < 5; room++){
            reached[room]++;
            const Trainer& t = data.trainer(with_rival(E4[room].second, starter));
            //  The save in front of the room: HP, PP, status and the bag.
            const std::vector<Mon> saved_team = team;
            const Bag saved_bag = bag;
            bool ok = false;
            for (int k = 0; k < (plan.retry_room ? ROOM_TRIES : 1) && !ok; k++){
                team = saved_team;
                bag = saved_bag;
                std::vector<Mon> foes = foes_of(data, t);
                ok = team_battle(data, team, foes, t.items, rng, t.smart, policy, strength, bag, out.tally);
                if (!ok) lost[room]++;
                else if (k == 0) first[room]++;
            }
            if (!ok) break;
            won[room]++;
            if (room < 4) Team::heal_between(data, team, bag, room == 3);
        }
        if (room < 5) continue;
        out.won++;
        for (const auto& x : plan.bag){
            out.used[x.first] += x.second - bag[x.first];
        }
    }
    for (size_t i = 0; i < 5; i++){
        out.rooms.push_back(reached[i] ? (double)won[i] / reached[i] : 0.0);
        out.first_try.push_back(reached[i] ? (double)first[i] / reached[i] : 0.0);
        out.lost.push_back((double)lost[i] / runs);
    }
    return out;
}

//  Each room on its own, the team at full HP and PP.
Rates single_rates(const Data& data, const std::string& starter, const Members& members, int runs,
                   uint64_t seed, const std::string& policy, const Plan& plan){
    Rates out;
    const std::vector<double> strength = strengths(members);
    for (const Fight* f : plan.fights){
        const Trainer& t = data.trainer(with_rival(f->trainer, starter));
        PyRandom rng(seed);
        int wins = 0;
        for (int r = 0; r < runs; r++){
            std::vector<Mon> team = make_team(data, members, rng, starter, plan);
            for (Mon& m : team) m.badges = f->badges;
            std::vector<Mon> foes = foes_of(data, t);
            Bag bag = plan.bag;
            if (team_battle(data, team, foes, t.items, rng, t.smart, policy, strength, bag, out.tally)) wins++;
        }
        out.rooms.push_back((double)wins / runs);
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

//  Up to four moves, FLAMETHROWER or MOVE_FLAMETHROWER.
std::vector<std::string> moves_of(const Data& data, const std::string& list, char separator, const char* option){
    std::vector<std::string> out;
    if (list.empty()) return out;
    for (const std::string& name : split(list, separator)){
        const std::string id = name.compare(0, 5, "MOVE_") == 0 ? name : "MOVE_" + name;
        data.move(id);      //  Throws on a move the game does not have.
        out.push_back(id);
    }
    if (out.size() > 4) throw std::runtime_error(std::string(option) + ": four moves at most");
    return out;
}

//  --moves, --evs and the items.
Plan plan_of(const Data& data, const Args& args, bool gauntlet){
    Plan plan;
    plan.lead_moves = moves_of(data, args.get("--moves"), ',', "--moves");

    plan.evs.fill(Team::EVS);
    plan.lead_evs = plan.evs;
    if (!args.get("--evs").empty()){
        std::vector<int> evs;
        for (const std::string& x : split(args.get("--evs"), ',')){
            if (x.empty() || x.size() > 3 || x.find_first_not_of("0123456789") != std::string::npos){
                throw std::runtime_error("--evs: not a number: \"" + x + "\"");
            }
            evs.push_back(std::atoi(x.c_str()));
        }
        if (evs.size() == 1){
            plan.evs.fill(evs[0]);
            plan.lead_evs = plan.evs;
        }else if (evs.size() == 6){
            const int order[6] = {HP, ATK, DF, SPA, SPD, SPE};      //  the summary screen's
            for (size_t i = 0; i < 6; i++) plan.lead_evs[(size_t)order[i]] = evs[i];
        }else{
            throw std::runtime_error("--evs: one number, or HP,ATTACK,DEFENSE,SP.ATK,SP.DEF,SPEED of the lead");
        }
        int total = 0;
        for (int x : plan.lead_evs){
            if (x < 0 || x > 255) throw std::runtime_error("--evs: 0 to 255 for a stat");
            total += x;
        }
        if (total > 510) throw std::runtime_error("--evs: 510 together at most (85 for each stat)");
    }

    plan.bag = {
        {"ITEM_FULL_RESTORE", args.get_int("--full-restores", gauntlet ? STORY_FULL_RESTORES : 0)},
        {"ITEM_REVIVE", args.get_int("--revives", gauntlet ? STORY_REVIVES : 0)},
        {"ITEM_ELIXIR", args.get_int("--elixirs", 0)},
        {"ITEM_MAX_ELIXIR", args.get_int("--max-elixirs", 0)},
    };
    const std::vector<std::string> keys = split(args.get("--fights", "LEAGUE"), ',');
    for (const std::string& key : keys){
        const size_t before = plan.fights.size();
        for (const Fight& f : FIGHTS){
            if (key == f.key) plan.fights.push_back(&f);
        }
        if (plan.fights.size() == before) throw std::runtime_error("--fights: no fight for \"" + key + "\"");
    }
    if (gauntlet && args.flag("--fights")) throw std::runtime_error("--fights: not with --gauntlet");
    plan.retry_room = args.flag("--retry-room");
    if (!gauntlet){
        for (const char* option : {"--revives", "--elixirs", "--max-elixirs", "--retry-room"}){
            if (args.flag(option)) throw std::runtime_error(std::string(option) + ": only with --gauntlet");
        }
    }
    return plan;
}

std::string percents(const std::vector<double>& v){
    std::string out;
    for (size_t i = 0; i < v.size(); i++){
        if (i) out += " ";
        out += fmt("%3lld%%", py_round(v[i] * 100));
    }
    return out;
}

}


int team_sim_main(const std::vector<std::string>& argv){
    Args args(argv, {"--decomp", "--runs", "--starter", "--team", "--policy", "--level", "--lead", "--size", "--pool",
                     "--moves", "--evs", "--fights", "--full-restores", "--revives", "--elixirs", "--max-elixirs"},
              {"--search", "--gauntlet", "--retry-room"});
    if (!args.ok() || args.get("--decomp").empty()){
        std::fprintf(stderr, "Usage: frlg_storygen team-sim --decomp <pokefirered> [--runs 300] [--starter CHARMANDER]\n"
                             "    [--team NAME:LEVEL[:MOVE/MOVE/...[:STRENGTH]],...] [--policy smart|story] [--search]\n"
                             "    [--level 55] [--lead 70] [--size 2] [--fights NAME,...]\n"
                             "    [--gauntlet] [--pool NAME,...]\n"
                             "  A plan (the lead is the first of the team):\n"
                             "    [--moves A,B,C,D]     the lead's moves instead of the ones it learns by itself\n"
                             "    [--evs N]             effort values of each stat of everyone (60), or six numbers\n"
                             "                          for the lead: HP,ATTACK,DEFENSE,SP.ATK,SP.DEF,SPEED\n"
                             "    [--full-restores N]   in battle below a third of the HP; with --gauntlet one bag for\n"
                             "                          the League, between the rooms below 60%% (20; without it 0)\n"
                             "  With --gauntlet:\n"
                             "    [--revives N]         for who is down between the rooms (4)\n"
                             "    [--elixirs N] [--max-elixirs N]  between the rooms, 10 PP or all PP for each of\n"
                             "                          the lead's four moves (0)\n"
                             "    [--retry-room]        a lost room again from the save in front of it, 10 tries at most\n");
        return 2;
    }
    int runs = args.get_int("--runs", 300);
    std::string starter = args.get("--starter", "CHARMANDER");
    std::string policy = args.get("--policy", "smart");
    bool gauntlet = args.flag("--gauntlet");
    Data data(args.get("--decomp"));
    const Plan plan = plan_of(data, args, gauntlet);

    auto show = [&](const Members& members, bool details){
        const Rates rates = gauntlet
            ? gauntlet_rates(data, starter, members, runs, 1, policy, plan)
            : single_rates(data, starter, members, runs, 1, policy, plan);
        const std::vector<double>& r = rates.rooms;
        double total = 1.0;
        for (double x : r) total *= x;
        std::string desc;
        for (size_t i = 0; i < members.size(); i++){
            if (i) desc += ", ";
            desc += fmt("%s %d", py_title(members[i].name).c_str(), members[i].level);
        }
        std::printf("%-60s %s  all: %3lld%%\n", desc.c_str(), percents(r).c_str(), py_round(total * 100));
        if (details && plan.retry_room){
            double lost = 0;
            std::string each;
            for (double x : rates.lost){
                lost += x;
                each += fmt(" %.1f", x);
            }
            std::printf("   At the first try%-41s %s\n", ":", percents(rates.first_try).c_str());
            std::printf("   Lost battles in a League: %.1f (%s)\n", lost, each.substr(1).c_str());
        }
        if (details && gauntlet && rates.won > 0){
            std::string items;
            for (const auto& x : plan.bag){
                if (x.second <= 0) continue;
                items += fmt("%s%.1f of %d %ss", items.empty() ? "" : ", ",
                             (double)rates.used.at(x.first) / rates.won, x.second, py_title(x.first.substr(5)).c_str());
            }
            std::printf("   Items used in a League won: %s\n", items.empty() ? "none in the bag" : items.c_str());
        }
        if (details){
            std::printf("   Turns with Struggle: %.1f%%\n", 100.0 * (double)rates.tally.struggles / (double)std::max(1LL, rates.tally.turns));
        }
        return std::make_pair(r, total);
    };

    if (!args.get("--team").empty()){
        Members members;
        for (const auto& p : split(args.get("--team"), ',')){
            auto f = split(p, ':');
            Member m{f.at(0), std::atoi(f.at(1).c_str()), moves_of(data, f.size() > 2 ? f[2] : "", '/', "--team")};
            //  The program's own: the starter counts double (team_for()).
            m.strength = f.size() > 3 ? std::atof(f[3].c_str()) : members.empty() ? 2.0 : 1.0;
            members.push_back(m);
        }
        show(members, true);
        for (size_t k = 0; k < members.size(); k++){
            const auto& m = members[k];
            auto c = member_of(data, members, k, starter, plan);
            std::string moves;
            for (size_t i = 0; i < c.second.size(); i++){
                if (i) moves += ", ";
                moves += py_title(c.second[i].substr(5));
            }
            std::printf("   %s %d: %s %s\n", m.name.c_str(), m.level, py_title(c.first.substr(8)).c_str(), moves.c_str());
        }
        return 0;
    }
    if (args.flag("--search")){
        std::vector<std::string> pool = split(args.get("--pool",
            "VAPOREON,JOLTEON,FLAREON,ONIX_VR,MACHOKE_VR,MAROWAK_VR,GOLBAT_VR,ARBOK,FEAROW,PRIMEAPE,ELECTRODE,KADABRA"), ',');
        int level = args.get_int("--level", 55);
        int size = args.get_int("--size", 2);
        Members base = {{"STARTER", args.get_int("--lead", 70), {}, 2.0}, {"LAPRAS", level, {}}};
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
                    members.push_back({c, it == late.end() ? level : it->second, {}});
                }
                auto shown = show(members, false);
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
