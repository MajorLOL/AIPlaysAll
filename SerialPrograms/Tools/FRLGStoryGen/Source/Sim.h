/*  FRLG Story Generator: battle simulations
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ port of battle_sim.py (Gen 3 battles from the decomp: stats,
 *  damage, crits, accuracy, the common move effects, trainer items, the
 *  AutoStory's move choice) and of what team_sim.py adds to it. The
 *  random numbers are Python's (PyRandom). Since then the battles were
 *  corrected against the decomp (STRUGGLE, PP, abilities, badges, stat
 *  stages): the numbers are no longer the ones of the Python scripts.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Sim_H
#define PokemonAutomation_FRLGStoryGen_Sim_H

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{


//  Python's random.Random: MT19937, seeded with an int as Python does.
class PyRandom{
public:
    explicit PyRandom(uint64_t seed);
    uint32_t genrand();
    double random();
    uint32_t getrandbits(int k);       //  k <= 32
    int randbelow(int n);
    int randrange(int n){ return randbelow(n); }
    int randint(int a, int b){ return a + randbelow(b - a + 1); }
    template <typename T>
    const T& choice(const std::vector<T>& v){ return v[(size_t)randbelow((int)v.size())]; }

private:
    std::array<uint32_t, 624> m_mt;
    int m_index;
};


//  Stats: hp atk df spe spa spd (STATS), stages: atk df spe spa spd acc eva.
enum{ HP, ATK, DF, SPE, SPA, SPD };
enum{ S_ATK, S_DF, S_SPE, S_SPA, S_SPD, S_ACC, S_EVA, STAGES };
extern const char* const STAT_NAMES[6];
int stage_of(int stat);                 //  ATK..SPD -> S_ATK..S_SPD

using Nature = std::pair<int, int>;     //  (raised, lowered), STATS indices
extern const std::vector<Nature> NATURES;

struct Move{
    std::string name;
    std::string effect;                 //  "" = None
    int power = 0;
    std::string type;
    int accuracy = 0;
    int pp = 0;
    int chance = 0;
    int priority = 0;
    bool contact = false;               //  FLAG_MAKES_CONTACT
    bool protect = false;               //  FLAG_PROTECT_AFFECTED
};
struct Species{
    std::array<int, 6> base{};
    std::pair<std::string, std::string> types;
    std::pair<std::string, std::string> abilities;  //  without "ABILITY_", "" = none
    //  What it leaves when it is beaten, and .genderRatio as written.
    int exp_yield = 0;
    std::array<int, 6> ev_yield{};
    std::string gender;
};
struct PartyMon{
    int iv = 0;
    int level = 0;
    std::string species;
    bool has_moves = false;
    std::vector<std::string> moves;
    std::string item;                   //  .heldItem, "" = None
};
struct Trainer{
    bool smart = false;
    std::string party;                  //  "" = None
    std::vector<std::string> items;
    std::string name;                   //  as the game shows it
    std::string trainer_class;          //  "TRAINER_CLASS_LEADER"
    bool female = false;
    bool double_battle = false;
    std::vector<std::string> ai;        //  "AI_SCRIPT_CHECK_BAD_MOVE", ...
};

//  A file of the decompilation "root", as pokefirered and pokeemerald have it:
//  pokeruby's own tables have other names and forms (Sim_RubyData.cpp).
std::string read_decomp(const std::string& root, const std::string& path);
bool is_pokeruby(const std::string& root);
//  constants/version.inc of pokeruby: the names of its scripts that mean
//  something else in Ruby than in Sapphire ("TRAINER_PETALBURG_WOODS_GRUNT":
//  "TRAINER_GRUNT_36"). Empty for other decompilations.
std::map<std::string, std::string> version_names(const std::string& root, bool sapphire);

class Data{
public:
    explicit Data(const std::string& root);

    const std::string& root() const{ return m_root; }
    const Move& move(const std::string& id) const;
    const Species& species(const std::string& id) const;
    bool has_species(const std::string& id) const{ return m_species.count(id) != 0; }
    const std::vector<std::pair<int, std::string>>& learnset(const std::string& species) const;
    const std::pair<int, std::string>* evolution(const std::string& species) const;
    const std::vector<PartyMon>& party(const std::string& id) const;
    const Trainer& trainer(const std::string& id) const;
    bool has_trainer(const std::string& id) const{ return m_trainers.count(id) != 0; }
    const std::map<std::string, Trainer>& trainers() const{ return m_trainers; }
    const std::map<std::string, Move>& moves() const{ return m_moves; }
    const std::map<std::string, Species>& all_species() const{ return m_species; }

    double effectiveness(const std::string& move_type, const std::pair<std::string, std::string>& types) const;
    //  The type chart's entries for one attacking type, in the chart's order.
    const std::vector<std::pair<std::string, double>>& chart_of(const std::string& move_type) const;
    std::vector<std::string> default_moves(const std::string& species, int level) const;

private:
    std::string m_root;
    std::map<std::string, Species> m_species;
    std::map<std::string, Move> m_moves;
    std::map<std::string, std::vector<std::pair<std::string, double>>> m_chart;
    std::map<std::string, std::vector<std::pair<int, std::string>>> m_learnsets;
    std::map<std::string, std::pair<int, std::string>> m_evolutions;
    std::map<std::string, std::vector<PartyMon>> m_parties;
    std::map<std::string, Trainer> m_trainers;
};


//  The AutoStory's move value.
double autostory_base_damage(const Move& move);
double autostory_value(const Data& data, const std::string& move_id,
                       const std::pair<std::string, std::string>& lead_types,
                       const std::pair<std::string, std::string>* opponent_types = nullptr);
//  A new move for "moves" the way the AutoStory learns it: in a free slot,
//  else over the weakest when it is clearly better (or always: force).
void learn_move(const Data& data, const std::string& species, std::vector<std::string>& moves,
                const std::string& mv, bool force);
//  The lead's (species, moves) at "level"; cut_at < 0: no Cut.
std::pair<std::string, std::vector<std::string>> lead_moves(
    const Data& data, const std::string& starter, int level, int cut_at = -1
);


class Mon{
public:
    Mon(const Data& data, const std::string& species, int level, const std::vector<std::string>& moves,
        const std::array<int, 6>& ivs, const Nature* nature = nullptr, const std::array<int, 6>* evs = nullptr);

    void new_foe();
    void reset_volatile();
    int stat(int s) const;              //  ATK..SPD with the stage
    int pp_get(const std::string& m, int fallback) const;
    bool has_pp(const std::string& m) const;
    void use_pp(const std::string& m);
    void reset_pp();
    //  The stat with its badge's 10%, without the stages.
    int badge_stat(int s) const;
    void clear_status();

    const Data* data;
    std::string species;
    int level;
    std::pair<std::string, std::string> types;
    std::array<int, 6> stats{};
    int max_hp;
    int hp;
    std::vector<std::string> moves;
    std::vector<std::pair<std::string, int>> pp;
    std::string status;                 //  "" = None
    int sleep = 0;
    int toxic = 0;
    //  Without "ABILITY_". "" = none: only trainer_mon() and the player's
    //  Pokemon of the simulations have one.
    std::string ability;
    //  The player's Pokemon: how many badges the player has. 0 for a foe.
    int badges = 0;

    std::array<int, STAGES> stage{};
    int confused = 0;
    bool flinch = false;
    bool recharge = false;
    std::string charging;               //  "" = None
    bool invulnerable = false;
    int trapped = 0;
    bool seeded = false;
    int crit_stage = 0;
    bool protect = false;
    int reflect = 0;
    int light_screen = 0;
    bool flash_fire = false;            //  FLASH FIRE took a FIRE move: its own do 50% more
    //  A foe: how often its ability made the player's move do nothing, and
    //  whether it was the player's last move (lead_choice()).
    int blocked = 0;
    bool blocked_last = false;

    bool has_type(const char* t) const{ return types.first == t || types.second == t; }

    //  league_again_sim: the C++ team key, "" = None.
    std::string key;
};


extern const std::map<std::string, int> ITEM_HEAL;
//  The player's items: "" = attack.
std::string player_item(const Mon& mon, const std::vector<std::string>& setup,
                        const std::map<std::string, int>& heals);
void use_player_item(Mon& mon, const std::string& item, std::vector<std::string>& setup,
                     std::map<std::string, int>& heals);

//  One of a species' abilities, as the game gives them to a Pokemon that is
//  caught or received (half the time each).
std::string random_ability(const Data& data, const std::string& species, PyRandom& rng);
//  "mon" is sent out against "other": INTIMIDATE, and what the Pokemon
//  before it did to "other" and what is known of "other" ends.
void comes_in(Mon& mon, Mon& other);

bool change_stage(Mon& mon, int stage, int n);
bool can_move(Mon& mon, PyRandom& rng);
void use_move(const Data& data, Mon& att, Mon& dfn, const std::string& move_id, PyRandom& rng, bool first);
void end_of_turn(Mon& mon, Mon& foe, PyRandom& rng);
double est_damage(const Data& data, const Mon& att, const Mon& dfn, const std::string& move_id);
std::string trainer_choice(const Data& data, const Mon& me, const Mon& foe, PyRandom& rng, bool smart = true);
std::string lead_choice(const Data& data, const Mon& me, const Mon& foe);

//  battle_sim.battle(); target >= 0: the X items only against party[target]
//  (x_items_sim's battle_target).
bool battle(const Data& data, Mon& lead, std::vector<Mon>& party, const std::vector<std::string>& items,
            PyRandom& rng, int max_turns = 200, bool smart = true,
            const std::vector<std::string>& setup = {}, const std::map<std::string, int>* heals = nullptr,
            int target = -2);

std::array<int, 6> random_ivs(PyRandom& rng);
Mon trainer_mon(const Data& data, const PartyMon& spec);

extern const std::map<std::string, std::string> RIVAL;
//  badges: how many the player has when the story gets to the fight.
struct Fight{ const char* key; const char* label; const char* trainer; int badges; };
extern const std::vector<Fight> FIGHTS;
extern const char* const CUT_AT_KEY;
std::string with_rival(const std::string& trainer, const std::string& starter);


//  Python's str.title(), round() to an int, "%" formatting.
std::string py_title(const std::string& s);
long long py_round(double x);
double py_round2(double x, int digits);
std::string fmt(const char* format, ...);
std::string lower(std::string s);


//  team_sim.py
namespace Team{
    constexpr int EVS = 60;
    constexpr int BADGES = 8;       //  the League
    constexpr int LEGENDARY_BIRD_LEVEL = 50;    //  ZAPDOS and ARTICUNO, where they are caught
    std::pair<std::string, std::vector<std::string>> grow(
        const Data& data, std::string species, int start_level, int level,
        const std::vector<std::string>* start_moves = nullptr,
        const std::vector<std::pair<int, std::string>>& teach = {},
        int stone_at = -1, const std::string& stone_to = "", bool no_level_evo = false
    );
    std::pair<std::string, std::vector<std::string>> candidate(
        const Data& data, const std::string& name, int level, const std::string& starter = ""
    );
    //  After a room of the League: items on the team, out of the bag.
    void heal_between(const Data& data, std::vector<Mon>& team, std::map<std::string, int>& bag, bool before_last);
}


//  The command line: battle-sim, team-sim, x-items-sim, league-again-sim,
//  move-audit, with the arguments of the Python scripts. sim-check: the
//  rules of the battles against numbers worked out from the decomp.
int battle_sim_main(const std::vector<std::string>& args);
int team_sim_main(const std::vector<std::string>& args);
int sim_check_main(const std::vector<std::string>& args);
int x_items_sim_main(const std::vector<std::string>& args);
int league_again_sim_main(const std::vector<std::string>& args);
int move_audit_main(const std::vector<std::string>& args);
int nugget_bridge_walk_main(const std::vector<std::string>& args);
int log_video_check_main(const std::vector<std::string>& args);
int log_time_main(const std::vector<std::string>& args);
int rse_sim_main(const std::vector<std::string>& args);

//  --name value / --flag from args; false (and a message) on an unknown one.
class Args{
public:
    Args(const std::vector<std::string>& args, const std::vector<std::string>& valued,
         const std::vector<std::string>& flags);
    bool ok() const{ return m_ok; }
    std::string get(const std::string& name, const std::string& fallback = "") const;
    int get_int(const std::string& name, int fallback) const;
    double get_double(const std::string& name, double fallback) const;
    bool flag(const std::string& name) const;
private:
    bool m_ok = true;
    std::map<std::string, std::string> m_values;
};


}
}
}
#endif
