/*  PokemonSwSh AutoStory: which level the story needs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <math.h>
#include <algorithm>
#include <format>
#include <memory>
#include <utility>
#include "AIPlaysAll/Showdown/Showdown_Battle.h"
#include "AIPlaysAll/Showdown/Showdown_Dex.h"
#include "PokemonSwSh_AutoStoryLevels.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

namespace{

using namespace AIPlaysAll::Showdown;

constexpr int OWN = 0;
constexpr int FOE = 1;
constexpr int LONGEST_BATTLE = 300;
//  How often a trainer does not use the best move but any other.
constexpr int OTHER_MOVE_PERCENT = 20;
//  A checkpoint is tried again when it fails.
constexpr int TRIES = 4;

const char* const ETERNATUS = "tower_summit_eternatus";
const char* const LEON = "champion_leon";


bool in_version(const StoryBattle& battle, StoryVersion version){
    return battle.version == StoryVersion::BOTH || battle.version == version;
}

KnownSet as_set(const Dex& dex, const std::string& ability, const std::vector<std::string>& moves, int level){
    KnownSet set;
    set.level = (uint8_t)level;
    set.ability = dex.find_ability(ability);
    for (const std::string& move : moves){
        set.moves.push_back(dex.find_move(move));
    }
    return set;
}

void heal(Mon& mon){
    mon.hp = mon.build->max_hp;
    mon.status = Status::NONE;
    mon.status_turns = 0;
    for (size_t c = 0; c < 4; c++){
        //  Showdown counts with PP Ups on every move; here nobody has one.
        mon.pp[c] = (uint8_t)(mon.build->pp[c] * 5 / 8);
    }
}
Mon as_mon(const Build* build){
    Mon mon;
    mon.build = build;
    heal(mon);
    return mon;
}


//  The player's three through the whole story.
class StoryPlay{
public:
    StoryPlay(const Dex& dex, uint64_t seed)
        : m_dex(dex)
        , m_random(seed)
        , m_builds(dex)
        , m_battle(dex, m_random)
    {}

    std::vector<Mon> make_party(const StoryTrio& trio, const StoryLevels& levels){
        std::vector<Mon> party;
        for (size_t c = 0; c < trio.team.size(); c++){
            const StoryFighter& fighter = trio.team[c];
            party.push_back(make_caught(fighter.species, as_set(m_dex, fighter.ability, fighter.moves, levels[c]), 4));
        }
        return party;
    }
    //  As it is caught after its battle.
    Mon make_eternatus(){
        const StoryFoe& foe = std::find_if(story_battles().begin(), story_battles().end(), [](const StoryBattle& battle){
            return battle.id == ETERNATUS;
        })->foes.front();
        KnownSet set = as_set(m_dex, foe.ability, foe.moves, foe.level);
        set.ability = m_dex.species(m_dex.find_species(foe.species)).abilities.front();
        return make_caught(foe.species, set, 3);
    }
    void rest(std::vector<Mon>& party){
        for (Mon& mon : party){
            heal(mon);
        }
    }

    //  True: won. "party" is what is left of it.
    bool fight(std::vector<Mon>& party, const StoryBattle& battle){
        std::vector<Mon> foes;
        for (const StoryFoe& foe : battle.foes){
            foes.push_back(make_foe(foe));
        }
        return battle.kind == StoryBattleKind::SINGLE
            ? single(party, foes, battle)
            : two_against_two(party, foes, battle);
    }

private:
    //  "perfect": of the six individual values, whichever.
    Mon make_caught(const std::string& species, KnownSet set, int perfect){
        std::array<size_t, 6> order{0, 1, 2, 3, 4, 5};
        for (size_t c = order.size(); c-- > 1;){
            std::swap(order[c], order[(size_t)m_random.below((int)c + 1)]);
        }
        for (size_t c = 0; c < order.size(); c++){
            set.ivs[order[c]] = (int)c < perfect ? (uint8_t)31 : (uint8_t)m_random.below(32);
        }
        return as_mon(m_builds.make(m_dex.find_species(species), set, 'M'));
    }
    Mon make_foe(const StoryFoe& foe){
        const uint16_t species = m_dex.find_species(foe.species);
        KnownSet set = as_set(m_dex, foe.ability, foe.moves, foe.level);
        if (foe.ability.empty()){
            set.ability = m_dex.species(species).abilities.front();
        }
        for (uint8_t& iv : set.ivs){
            iv = 31;
        }
        set.gigantamax = foe.max == StoryMax::GIGANTAMAX;
        return as_mon(m_builds.make(species, set, 'F'));
    }

    static int first_alive(const std::vector<Mon>& team){
        for (int c = 0; c < (int)team.size(); c++){
            if (team[(size_t)c].hp > 0){
                return c;
            }
        }
        return -1;
    }


    //  ---- One against one ----

    //  The move with the most damage among those from "from" on (MOVE_1, or
    //  SPECIAL_1 for the turn of the Dynamax).
    uint8_t best_move(State& state, int side, const uint8_t* list, size_t many, uint8_t from){
        uint8_t best = list[0];
        double most = -1;
        for (size_t c = 0; c < many; c++){
            if (list[c] < from || list[c] >= from + 4){
                continue;
            }
            const double share = m_battle.pressure(state, side, list[c] - from);
            if (share > most){
                most = share;
                best = list[c];
            }
        }
        return best;
    }

    uint8_t choose(State& state, int side, bool dynamax){
        uint8_t list[MAX_CHOICES];
        const size_t many = m_battle.choices(state, side, list);
        if (state.phase != Phase::CHOOSE || list[0] >= SPECIAL_1){
            return list[0];     //  The next one in the party, or there is no choice.
        }
        if (dynamax && std::any_of(list, list + many, [](uint8_t c){ return c >= SPECIAL_1 && c < SWITCH_1; })){
            State bigger = state;
            bigger.sides[side].active.dynamax = 3;
            return best_move(bigger, side, list, many, SPECIAL_1);
        }
        if (side == FOE && m_random.below(100) < OTHER_MOVE_PERCENT){
            size_t moves = 0;
            while (moves < many && list[moves] < SPECIAL_1){
                moves++;
            }
            return list[m_random.below((int)moves)];
        }
        return best_move(state, side, list, many, MOVE_1);
    }

    bool single(std::vector<Mon>& party, const std::vector<Mon>& foes, const StoryBattle& battle){
        const int first = first_alive(party);
        if (first < 0){
            return false;
        }
        State state;
        std::copy(party.begin(), party.end(), state.sides[OWN].team);
        std::copy(foes.begin(), foes.end(), state.sides[FOE].team);
        for (Side& side : state.sides){
            side.dynamax_used = !battle.dynamax;
        }
        m_battle.put_in(state, OWN, first);
        m_battle.put_in(state, FOE, 0);
        m_battle.start(state);

        int restores = battle.restores;
        for (int c = 0; c < LONGEST_BATTLE && state.phase != Phase::END; c++){
            Side& theirs = state.sides[FOE];
            const size_t slot = theirs.active.slot;
            const bool last = slot + 1 == foes.size();
            const uint8_t own = choose(state, OWN, last);
            uint8_t other;
            Mon& mon = theirs.mon();
            if (
                state.phase == Phase::CHOOSE && restores > 0 && mon.hp > 0 &&
                theirs.active.dynamax == 0 && mon.hp * 4 < mon.build->max_hp
            ){
                restores--;
                mon.hp = mon.build->max_hp;
                mon.status = Status::NONE;
                other = PASS;
            }else{
                other = choose(state, FOE, battle.foes[slot].max != StoryMax::NO);
            }
            m_battle.play(state, own, other);
        }

        for (size_t c = 0; c < party.size(); c++){
            Mon left = state.sides[OWN].team[c];
            if (state.sides[OWN].active.slot == c && state.sides[OWN].active.dynamax > 0){
                left.hp = (uint16_t)((left.hp + 1) / 2);
            }
            party[c].hp = std::min(left.hp, party[c].build->max_hp);
            party[c].status = left.status;
            party[c].status_turns = left.status_turns;
            std::copy(left.pp, left.pp + 4, party[c].pp);
        }
        return state.phase == Phase::END && state.winner == OWN;
    }


    //  ---- Two against two ----

    struct Fighter{
        Mon* mon = nullptr;
        bool own = false;
        uint8_t dynamax = 0;    //  Turns left.
    };

    //  The two as if they were alone.
    State pair(const Fighter& user, const Fighter& target){
        State state;
        const Fighter* both[2] = {&user, &target};
        for (int side = 0; side < 2; side++){
            state.sides[side].team[0] = *both[side]->mon;
            m_battle.put_in(state, side, 0);
            state.sides[side].active.dynamax = both[side]->dynamax;
        }
        return state;
    }
    static bool hits_both(M move){
        switch (move){
        case M::earthquake: case M::surf: case M::bulldoze: case M::brutalswing: case M::lavaplume:
        case M::paraboliccharge: case M::rockslide: case M::muddywater: case M::icywind: case M::razorleaf:
        case M::breakingswipe: case M::snarl: case M::dazzlinggleam: case M::heatwave: case M::blizzard:
            return true;
        default:
            return false;
        }
    }
    static bool hits_partner(M move){
        switch (move){
        case M::earthquake: case M::surf: case M::bulldoze: case M::brutalswing: case M::lavaplume:
        case M::paraboliccharge:
            return true;
        default:
            return false;
        }
    }

    void hit(const Fighter& user, Fighter& target, M id, bool shared){
        State state = pair(user, target);
        const Move& move = m_dex.move(id);
        if (user.dynamax == 0 && move.accuracy != 0 && m_random.below(100) >= move.accuracy){
            return;
        }
        int times = 1;
        if (user.dynamax == 0 && move.hits_most > 1){
            times = move.hits_least + m_random.below(move.hits_most - move.hits_least + 1);
        }
        for (int c = 0; c < times && target.mon->hp > 0; c++){
            const Damage damage = m_battle.damage(state, 0, id, m_random.chance(1, 24));
            int amount = damage.at(m_random.below(damage.rolls()));
            if (shared){
                amount = amount * 3 / 4;
            }
            target.mon->hp = (uint16_t)std::max(0, target.mon->hp - amount);
        }
    }

    void act(const Fighter& user, const std::vector<Fighter*>& all, bool any_move){
        std::vector<Fighter*> targets;
        Fighter* partner = nullptr;
        for (Fighter* fighter : all){
            if (fighter->mon->hp == 0 || fighter == &user){
                continue;
            }
            if (fighter->own == user.own){
                partner = fighter;
            }else{
                targets.push_back(fighter);
            }
        }
        if (targets.empty()){
            return;
        }
        double most = 0;
        int best = -1;
        Fighter* aim = nullptr;
        for (int slot = 0; slot < 4; slot++){
            const M id = user.mon->build->moves[slot];
            if (id == M::NONE || user.mon->pp[slot] == 0){
                continue;
            }
            const bool both = user.dynamax == 0 && hits_both(id);
            double sum = 0;
            for (Fighter* target : targets){
                State state = pair(user, *target);
                double share = m_battle.pressure(state, 0, slot);
                if (any_move && share > 0){
                    share = m_random.unit();
                }
                sum += share;
                const double value = both ? sum * 0.75 : share;
                if (value > most){
                    most = value;
                    best = slot;
                    aim = target;
                }
            }
        }
        if (best < 0){
            return;
        }
        user.mon->pp[best]--;
        const M id = user.mon->build->moves[best];
        if (user.dynamax > 0 || !hits_both(id)){
            hit(user, *aim, id, false);
            return;
        }
        if (partner != nullptr && hits_partner(id)){
            targets.push_back(partner);
        }
        for (Fighter* target : targets){
            State state = pair(user, *target);
            if (m_battle.pressure(state, 0, best) > 0){
                hit(user, *target, id, targets.size() > 1);
            }
        }
    }

    bool two_against_two(std::vector<Mon>& party, std::vector<Mon>& foes, const StoryBattle& battle){
        const bool with_hop = battle.kind == StoryBattleKind::WITH_HOP;
        std::vector<Mon> partner;
        if (with_hop){
            for (const StoryFoe& mon : story_partner()){
                partner.push_back(make_foe(mon));
            }
        }
        //  Two places a side. Who is next comes in at the end of a turn.
        std::array<Fighter, 4> places;
        const auto fill = [&](Fighter& place, std::vector<Mon>& team, bool own){
            if (place.mon != nullptr && place.mon->hp > 0){
                return;
            }
            for (size_t c = 0; c < team.size(); c++){
                Mon& mon = team[c];
                const bool out = std::any_of(places.begin(), places.end(), [&](const Fighter& other){ return other.mon == &mon; });
                if (mon.hp == 0 || out){
                    continue;
                }
                place = Fighter{&mon, own, 0};
                if (!own && battle.foes[c].max != StoryMax::NO){
                    place.dynamax = 3;
                    mon.hp = (uint16_t)(mon.hp * 2);
                }
                return;
            }
        };
        for (int turn = 0; turn < LONGEST_BATTLE; turn++){
            fill(places[0], party, true);
            fill(places[1], with_hop ? partner : party, true);
            fill(places[2], foes, false);
            fill(places[3], foes, false);
            if (first_alive(party) < 0){
                return false;
            }
            if (first_alive(foes) < 0){
                return true;
            }
            std::vector<Fighter*> order;
            for (Fighter& place : places){
                if (place.mon != nullptr){
                    order.push_back(&place);
                }
            }
            std::sort(order.begin(), order.end(), [](const Fighter* a, const Fighter* b){
                return a->mon->build->stats[SPE] > b->mon->build->stats[SPE];
            });
            for (const Fighter* place : order){
                if (place->mon->hp > 0){
                    act(*place, order, !place->own && m_random.below(100) < OTHER_MOVE_PERCENT);
                }
            }
            for (Fighter* place : order){
                if (place->dynamax > 0 && --place->dynamax == 0){
                    place->mon->hp = (uint16_t)((place->mon->hp + 1) / 2);
                }
            }
        }
        return false;
    }


private:
    const Dex& m_dex;
    Random m_random;
    Builds m_builds;
    Battle m_battle;
};

}


//  Species, abilities and moves as in Resources/PokemonSwSh/MaxLair/rental_pokemon.json.
const std::vector<StoryTrio>& typical_story_trios(){
    using Growth = StoryGrowth;
    static const StoryFighter KROOKODILE{"krookodile", "Krookodile", "Anger Point", {"Earth Power", "Swagger", "Darkest Lariat", "Sandstorm"}, Growth::MEDIUM_SLOW};
    static const StoryFighter NIDOKING{"nidoking", "Nidoking", "Rivalry", {"High Horsepower", "Fire Punch", "Ice Punch", "Thunder Punch"}, Growth::MEDIUM_SLOW};
    static const StoryFighter TENTACRUEL{"tentacruel", "Tentacruel", "Clear Body", {"Water Pulse", "Hydro Pump", "Poison Jab", "Swords Dance"}, Growth::SLOW};
    static const StoryFighter JOLTEON{"jolteon", "Jolteon", "Volt Absorb", {"Thunderbolt", "Swift", "Shadow Ball", "Helping Hand"}, Growth::MEDIUM_FAST};
    static const StoryFighter KANGASKHAN{"kangaskhan", "Kangaskhan", "Early Bird", {"Body Slam", "Sucker Punch", "Dig", "Outrage"}, Growth::MEDIUM_FAST};
    static const StoryFighter SWAMPERT{"swampert", "Swampert", "Damp", {"Water Pledge", "Blizzard", "Earth Power", "Amnesia"}, Growth::MEDIUM_SLOW};
    static const StoryFighter BLAZIKEN{"blaziken", "Blaziken", "Speed Boost", {"Fire Pledge", "Blaze Kick", "Close Combat", "Coaching"}, Growth::MEDIUM_SLOW};
    static const StoryFighter DRAPION{"drapion", "Drapion", "Battle Armor", {"Lash Out", "X-Scissor", "Acupressure", "Iron Tail"}, Growth::SLOW};
    static const StoryFighter STARMIE{"starmie", "Starmie", "Analytic", {"Power Gem", "Dazzling Gleam", "Psycho Cut", "Icy Wind"}, Growth::SLOW};
    static const StoryFighter MAGNETON{"magneton", "Magneton", "Analytic", {"Electro Ball", "Flash Cannon", "Magnet Rise", "Light Screen"}, Growth::MEDIUM_FAST};
    static const StoryFighter COMBUSKEN{"combusken", "Combusken", "Blaze", {"Fire Pledge", "Focus Blast", "Feather Dance", "Low Sweep"}, Growth::MEDIUM_SLOW};
    static const std::vector<StoryTrio> TRIOS{
        {"Krookodile, Nidoking, Tentacruel", {KROOKODILE, NIDOKING, TENTACRUEL}},
        {"Tentacruel, Jolteon, Kangaskhan", {TENTACRUEL, JOLTEON, KANGASKHAN}},
        {"Swampert, Blaziken, Drapion", {SWAMPERT, BLAZIKEN, DRAPION}},
        {"Starmie, Magneton, Combusken", {STARMIE, MAGNETON, COMBUSKEN}},
    };
    return TRIOS;
}


int64_t story_experience(StoryGrowth growth, int level){
    if (level <= 1){
        return 0;
    }
    const int64_t square = (int64_t)level * level;
    const int64_t cube = square * level;
    switch (growth){
    case StoryGrowth::MEDIUM_FAST:
        return cube;
    case StoryGrowth::MEDIUM_SLOW:
        return cube * 6 / 5 - 15 * square + 100 * level - 140;
    case StoryGrowth::SLOW:
        return cube * 5 / 4;
    }
    return cube;
}

int story_level(StoryGrowth growth, int64_t experience){
    int level = 1;
    while (level < 100 && story_experience(growth, level + 1) <= experience){
        level++;
    }
    return level;
}

int story_foe_experience(int base, int foe_level, int level, bool fought){
    const double ratio = (2.0 * foe_level + 10) / (foe_level + level + 10);
    const double full = base * foe_level / 5.0 * (fought ? 1.0 : 0.5) * pow(ratio, 2.5);
    return (int)full + 1;
}

StoryLevels story_levels_of(const StoryTrio& trio, int lead){
    const int64_t won =
        story_experience(trio.team[0].growth, lead) - story_experience(trio.team[0].growth, STORY_CATCH_LEVEL);
    StoryLevels levels{lead, lead, lead};
    for (size_t c = 1; c < levels.size(); c++){
        const StoryGrowth growth = trio.team[c].growth;
        levels[c] = story_level(growth, story_experience(growth, STORY_CATCH_LEVEL) + won / 2);
    }
    return levels;
}

std::vector<StoryLevels> story_levels_without_training(const StoryTrio& trio, StoryVersion version){
    std::array<int64_t, 3> experience;
    for (size_t c = 0; c < experience.size(); c++){
        experience[c] = story_experience(trio.team[c].growth, STORY_CATCH_LEVEL);
    }
    std::vector<StoryLevels> out;
    for (const StoryBattle& battle : story_battles()){
        StoryLevels levels;
        for (size_t c = 0; c < levels.size(); c++){
            levels[c] = story_level(trio.team[c].growth, experience[c]);
        }
        out.push_back(levels);
        if (!in_version(battle, version) || battle.instead){
            continue;
        }
        for (const StoryFoe& foe : battle.foes){
            const int base = story_base_experience(foe.species);
            for (size_t c = 0; c < levels.size(); c++){
                const bool fought = c == 0 || (c == 1 && battle.kind == StoryBattleKind::DOUBLE);
                experience[c] += story_foe_experience(base, foe.level, story_level(trio.team[c].growth, experience[c]), fought);
            }
        }
    }
    return out;
}


std::vector<std::optional<double>> play_story_battles(
    const StoryTrio& trio, const StoryLevels& levels, StoryVersion version, const StoryHelp& help, int runs, uint64_t seed
){
    const std::shared_ptr<const Dex> dex = Dex::get(8);
    const std::vector<StoryBattle>& battles = story_battles();
    std::vector<int> won(battles.size(), 0);
    for (int run = 0; run < runs; run++){
        StoryPlay play(*dex, seed + (uint64_t)run);
        std::vector<Mon> party = play.make_party(trio, levels);
        std::vector<Mon> before = party;    //  The battle that was played last.
        for (size_t c = 0; c < battles.size(); c++){
            if (!in_version(battles[c], version)){
                continue;
            }
            const StoryBattle& battle = battles[c];
            std::vector<Mon> now = battle.instead ? before : party;
            if (battle.id == LEON && help.eternatus_joins){
                now.push_back(play.make_eternatus());
            }
            if (battle.healed || (battle.id == ETERNATUS && help.heal_before_eternatus)){
                play.rest(now);
            }
            std::vector<Mon> after;
            bool win = false;
            for (int tries = 0; tries < TRIES && !win; tries++){
                after = now;
                win = play.fight(after, battle);
                won[c] += win && tries == 0 ? 1 : 0;
            }
            if (!battle.instead){
                before = now;
                party = win ? after : now;
            }
        }
    }
    std::vector<std::optional<double>> out;
    for (size_t c = 0; c < battles.size(); c++){
        out.push_back(
            in_version(battles[c], version)
                ? std::optional<double>((double)won[c] / runs)
                : std::nullopt
        );
    }
    return out;
}


namespace{

constexpr int LEAST_LEVEL = 65;
constexpr int MOST_LEVEL = 90;

//  For each level, both versions in one.
using LevelTable = std::vector<std::vector<std::optional<double>>>;

LevelTable level_table(const StoryTrio& trio, bool others_behind, const StoryHelp& help, int runs){
    LevelTable table;
    for (int level = LEAST_LEVEL; level <= MOST_LEVEL; level++){
        const StoryLevels levels = others_behind ? story_levels_of(trio, level) : StoryLevels{level, level, level};
        std::vector<std::optional<double>> sword = play_story_battles(trio, levels, StoryVersion::SWORD, help, runs);
        const std::vector<std::optional<double>> shield = play_story_battles(trio, levels, StoryVersion::SHIELD, help, runs);
        for (size_t c = 0; c < sword.size(); c++){
            if (!sword[c].has_value()){
                sword[c] = shield[c];
            }
        }
        table.push_back(std::move(sword));
    }
    return table;
}

std::string table_line(const LevelTable& table, size_t battle, const char* with, int without_training){
    const auto share = [&](int level){
        return table[(size_t)(level - LEAST_LEVEL)][battle].value_or(0);
    };
    //  From here on it is always at least 90%.
    int least = MOST_LEVEL + 1;
    while (least > LEAST_LEVEL && share(least - 1) >= 0.9){
        least--;
    }
    int highest = 0;
    for (const StoryFoe& foe : story_battles()[battle].foes){
        highest = std::max(highest, foe.level);
    }
    std::string line = std::format("{:<38} {:>4} |", story_battles()[battle].id + with, highest);
    for (int level = LEAST_LEVEL; level <= MOST_LEVEL; level += 5){
        line += std::format(" {:>4}", (int)lround(share(level) * 100));
    }
    return line + std::format(
        " | {:>4} | {}\n", least > MOST_LEVEL ? ">" + std::to_string(MOST_LEVEL) : std::to_string(least), without_training
    );
}

}   //  namespace

std::string story_level_report(int runs){
    std::string out;
    for (const StoryTrio& trio : typical_story_trios()){
        const std::vector<StoryLevels> without = story_levels_without_training(trio, StoryVersion::SWORD);
        for (const bool others_behind : {false, true}){
            out += std::format(
                "\n{}, {}\n{:<38} {:>4} |", trio.name,
                others_behind ? "the first at this level, the others with half of its experience" : "all three at this level",
                "battle", "foes"
            );
            for (int level = LEAST_LEVEL; level <= MOST_LEVEL; level += 5){
                out += std::format(" {:>4}", level);
            }
            out += " |  90% | the first without training\n";

            const LevelTable table = level_table(trio, others_behind, {}, runs);
            const LevelTable helped = level_table(
                trio, others_behind, {.heal_before_eternatus = true, .eternatus_joins = true}, runs
            );
            for (size_t c = 0; c < story_battles().size(); c++){
                const std::string& id = story_battles()[c].id;
                out += table_line(table, c, "", without[c][0]);
                if (id == ETERNATUS){
                    out += table_line(helped, c, ", healed", without[c][0]);
                }
                if (id == LEON){
                    out += table_line(helped, c, ", with Eternatus", without[c][0]);
                }
            }
        }
    }
    return out;
}


}
}
}
