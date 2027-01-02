/*  FRLG Story Generator: battles of Pokemon Emerald, Ruby and Sapphire
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The battles of the Emerald story and of the one of Ruby and Sapphire
 *  (rse-sim, Sim_Rse.cpp): one Pokemon of the player, the starter, against the
 *  trainers and the wild Pokemon of pret/pokeemerald or pret/pokeruby. An
 *  engine of its own next to the one of Sim.cpp, which the FRLG tables are made
 *  with and which keeps giving the same numbers. What this one has more:
 *
 *   - The trainers choose as the game does: the scripts of
 *     data/battle_ai_scripts.s are read and played (Sim_RseAI.cpp), with the
 *     flags each trainer has, and the switches and items of
 *     src/battle_ai_switch_items.c.
 *   - The natures of the trainers' Pokemon (from their names, as
 *     CreateNPCTrainerParty() makes the personality), their genders, and
 *     the berries they hold.
 *   - Experience, effort values, level-ups and moves learned in the middle
 *     of a battle; HP, PP and status stay from battle to battle.
 *   - The effects the battles up to Norman use: TRUANT, YAWN, ENCORE,
 *     ATTRACT, FOCUS PUNCH, COUNTER, BULK UP, FACADE, ROLLOUT, the weather...
 *
 *  The rules of pokeruby's src/battle_*.c and src/calculate_base_damage.c are
 *  the same but for what World::ruby is asked for:
 *
 *   - The badges raise the stats of the damage only in battles with trainers
 *     (CalculateBaseDamage()), the SPEED in all, as in Emerald.
 *   - The extra effect of a hit comes in one percent more of the hits
 *     (atk15_seteffectwithchance: "Random() % 100 <= percentChance").
 *   - Which of the best moves the AI takes (ai_move(), Sim_RseAI.cpp), and what
 *     it thinks of moves it saw (BattleAICmd_if_move_effect(), Sim_RubyData.cpp).
 *   - X ATTACK, DIRE HIT, GUARD SPEC. and the like of the trainers: used in the
 *     first turn (battle_ai_switch_items.c). Emerald's trainers do so too, but
 *     that simulation was made without them.
 *
 *  The lead plays by PokemonRSE_AutoStoryFight.h, the same code as the
 *  program's.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Sim_RseBattle_H
#define PokemonAutomation_FRLGStoryGen_Sim_RseBattle_H

#include <array>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "Sim.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryFight.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{
namespace Rse{

namespace Fight = NintendoSwitch::PokemonRSE::StoryFight;
namespace Dex = NintendoSwitch::PokemonFRLG::AutoStoryDex;


//  A name of the decompilation ("EFFECT_HIT", "ABILITY_LEVITATE") as a
//  number, from 1000 on. "": 0.
int sym(const std::string& name);
const std::string& sym_name(int id);
//  "FIRE" to Dex::Type.
int type_index(const std::string& name);


struct MoveData{
    int id = 0;                         //  sym("MOVE_TACKLE")
    int effect = 0;                     //  sym("EFFECT_HIT")
    int power = 0;
    int type = 0;                       //  Dex::Type
    int accuracy = 0;
    int pp = 0;
    int chance = 0;
    int priority = 0;
    bool contact = false;
    bool protect = false;
    int dex = -1;                       //  index into Dex::moves()
};
struct SpeciesData{
    int id = 0;
    std::string name;                   //  as the game shows it
    int base[6] = {};
    int type[2] = {};
    int ability[2] = {};
    int exp_yield = 0;
    int ev_yield[6] = {};
    int gender = 0;                     //  0 male, 254 female, 255 none, else the threshold
    int weight = 0;                     //  in 0.1 kg
    std::vector<std::pair<int, const MoveData*>> learnset;
    int evolves_at = 0;                 //  0: not by level
    std::string evolves_to;
    std::set<std::string> machines;     //  "BULK_UP": the TMs and HMs it can learn
    const Dex::SpeciesInfo* dex = nullptr;
};
//  One Pokemon of a trainer, as CreateNPCTrainerParty() makes it.
struct FoeSpec{
    const SpeciesData* species = nullptr;
    int level = 0;
    int iv = 0;
    int item = 0;
    int nature = 0;                     //  index into NATURES
    int gender = 0;                     //  0 male, 1 female, 2 none
    std::array<const MoveData*, 4> moves{};
};
struct TrainerData{
    std::string key;                    //  "TRAINER_ROXANNE_1"
    std::string name;
    std::string trainer_class;
    bool double_battle = false;
    std::vector<int> ai;                //  AI_SCRIPT_* symbols, lowest bit first
    std::vector<int> items;
    std::vector<FoeSpec> party;
};

class AiScripts;

class World{
public:
    explicit World(const Data& data);
    ~World();

    const MoveData& move(const std::string& id) const;
    //  By MoveData::id; nullptr for anything else.
    const MoveData* move_of(int id) const;
    const SpeciesData& species(const std::string& id) const;
    const TrainerData& trainer(const std::string& key) const;
    bool has_trainer(const std::string& key) const{ return m_trainers.count(key) != 0; }
    const std::map<std::string, TrainerData>& trainers() const{ return m_trainers; }
    //  The game's name of a TM's move ("BULK UP") to the move.
    const MoveData* move_named(const std::string& shown) const;
    //  A wild Pokemon's moves at a level (GiveBoxMonInitialMoveset()).
    std::array<const MoveData*, 4> level_moves(const SpeciesData& species, int level) const;
    //  gTypeEffectiveness for one attacking type, in the table's order:
    //  (defending type, 0, 5 or 20).
    const std::vector<std::pair<int, int>>& chart(int type) const{ return m_chart[(size_t)type]; }
    const AiScripts& ai() const{ return *m_ai; }
    const Data& data;
    const bool ruby;                    //  the rules of Ruby and Sapphire

private:
    std::map<std::string, MoveData> m_moves;
    std::map<int, const MoveData*> m_move_ids;
    std::map<std::string, SpeciesData> m_species;
    std::map<std::string, TrainerData> m_trainers;
    std::vector<std::vector<std::pair<int, int>>> m_chart;
    std::unique_ptr<AiScripts> m_ai;
};


enum class Status{ NONE, PSN, TOX, BRN, FRZ, PAR, SLP };
const char* status_name(Status s);

//  What ends when the Pokemon leaves the battle.
struct Volatile{
    //  6 is the normal one, as in the game: ATK DF SPE SPA SPD ACC EVA.
    std::array<int, STAGES> stage{{6, 6, 6, 6, 6, 6, 6}};
    int confused = 0;
    bool flinch = false;
    bool recharge = false;
    const MoveData* charging = nullptr;     //  the second turn of DIG
    bool away = false;                      //  underground, in the air
    int trapped = 0;
    bool seeded = false;
    bool focus_energy = false;
    bool protect = false;
    int protect_uses = 0;
    int bide = 0;
    int bide_damage = 0;
    int rollout = 0;                        //  turns left
    int fury_cutter = 0;
    bool rage = false;
    bool infatuated = false;
    int yawn = 0;
    int truant = 0;
    const MoveData* encored = nullptr;
    int encore = 0;
    int uproar = 0;
    int thrash = 0;
    int charged = 0;
    bool curled = false;
    bool foresight = false;
    bool flash_fire = false;
    bool mud_sport = false;
    bool water_sport = false;
    int physical_taken = 0;                 //  this turn (COUNTER, FOCUS PUNCH)
    int special_taken = 0;
    int first_turn = 0;
    bool moved = false;                     //  has acted this turn
    const MoveData* last_move = nullptr;    //  the last one it used
    const MoveData* last_landed = nullptr;  //  the last one that hit it
    const MoveData* locked() const;
};

struct Mon{
    const SpeciesData* species = nullptr;
    int level = 0;
    std::array<int, 6> ivs{};
    std::array<int, 6> evs{};
    int nature = 0;
    std::array<int, 6> stats{};
    int hp = 0;
    std::array<const MoveData*, 4> moves{};
    std::array<int, 4> pp{};
    int ability = 0;
    int item = 0;
    int gender = 0;
    Status status = Status::NONE;
    int sleep = 0;
    int toxic = 0;
    int exp = 0;                            //  only the player's
    Volatile v;

    int max_hp() const{ return stats[HP]; }
    bool has_type(int t) const{ return species->type[0] == t || species->type[1] == t; }
    void make_stats();
    void heal();
    int slot_of(const MoveData* m) const;
};
Mon make_foe(const FoeSpec& spec);
//  EXP needed for a level: GROWTH_MEDIUM_SLOW, the starters' curve.
int exp_at(int level);


struct Side{
    int reflect = 0;
    int light_screen = 0;
    int safeguard = 0;
    int mist = 0;
};

//  How the player plays.
struct Policy{
    std::string starter;                    //  "TORCHIC"
    int badges = 0;                         //  how many: +10% ATTACK from 1, SPEED 3, DEFENSE 5, SP. 7
    //  Healing items the program would use in the battle (it uses none now):
    //  how many, and how much each heals. Below a third of the HP.
    int potions = 0;
    int potion_heals = 50;
    //  X items, one a turn from the first turn on while the lead has more than
    //  half of its HP: the stages they raise (S_ATK...).
    std::vector<int> x_items;
    //  A type's item held by the lead (CHARCOAL): +10%. -1: none.
    int held_type = -1;
};

struct Result{
    bool won = false;
    int turns = 0;
    int potions_used = 0;
};

class Battle{
public:
    //  trainer == nullptr: a wild battle.
    Battle(const World& world, PyRandom& rng, Mon& lead, std::vector<Mon> party, const TrainerData* trainer,
           const Policy& policy);
    Result run();

    const World& world;
    PyRandom& rng;
    Mon& lead;
    std::vector<Mon> party;
    const TrainerData* trainer;
    const Policy& policy;

    //  For the scripts of the AI: "me" the trainer's Pokemon.
    Mon& foe(){ return party[(size_t)m_out]; }
    const Mon& foe() const{ return party[(size_t)m_out]; }
    Side side[2];                           //  0 the player's, 1 the foe's
    int weather = 0;                        //  sym("AI_WEATHER_SUN"), 0: none
    int weather_turns = 0;
    int turn = 0;
    std::string* log = nullptr;             //  what happens, a line for each move (--log)
    std::set<const MoveData*> lead_used;    //  BATTLE_HISTORY->usedMoves

    int usable_foes() const;                //  besides the one that is out
    //  1: the lead is faster, 0: the foe is (GetWhoStrikesFirst() for the foe).
    int who_first_for_foe();
    int speed(const Mon& mon, bool player) const;
    //  CalculateBaseDamage() with the +2, no critical hit, times and types.
    int base_damage(const Mon& att, const Mon& def, const MoveData& move, int power, int type, bool crit) const;
    //  TypeCalc(): STAB and the type chart on "damage".
    int type_calc(int damage, int type, const Mon& att, const Mon& def, bool has_power, int* flags = nullptr) const;
    enum{ SUPER = 1, WEAK = 2, NO_EFFECT = 4 };

private:
    void note(const char* what);
    int m_out = 0;
    std::vector<int> m_items;               //  the trainer's
    size_t m_items_no = 0;
    std::array<int, 4> m_blocked_moves{};   //  the lead's moves that did nothing to this foe
    int m_potions = 0;
    size_t m_x_used = 0;
    int m_bulked = 0;                       //  BULK UPs the lead used
    const MoveData* m_current_move = nullptr;

    const MoveData* lead_move();
    const MoveData* wild_move();
    bool foe_switch(int& to);
    int foe_item();
    int suitable_foe();
    void send_out(int index, bool start);
    void use_item(int item);

    bool can_act(Mon& a, Mon& d, const MoveData*& move);
    void act(Mon& a, Mon& d, const MoveData* move, bool first);
    void hit(Mon& a, Mon& d, const MoveData& move, bool first);
    void status_move(Mon& a, Mon& d, const MoveData& move, bool first);
    bool hits(const Mon& a, const Mon& d, const MoveData& move);
    bool give_status(Mon& d, Status s, Mon* by);
    bool confuse(Mon& d);
    bool happens(int percent);          //  the extra effect of a hit
    bool change_stage(Mon& m, int stage, int n, bool by_other);
    void hurt(Mon& m, int damage);
    void after_move(Mon& a);
    void end_turn(Mon& m, Mon& other);
    //  A foe that fainted: EXP, the next one. false: there is none.
    bool faints();
    static void cancel_multi(Mon& m);
};

//  Which move the AI chooses for the foe that is out (Sim_RseAI.cpp).
const MoveData* ai_move(Battle& battle);

//  A move the lead is offered: learned by the policy's list, or not.
//  "by_level": a level's move goes into a free slot by itself.
bool learn(const World& world, Mon& mon, const std::string& starter, const MoveData& move, bool by_level);
//  "taught": a TM's move, over the slot of the first of "forget" it knows.
bool teach(const World& world, Mon& mon, const std::string& shown, const std::string& forget);
//  After a battle: the starters evolve at 16 and 36.
bool evolve(const World& world, Mon& mon, const std::string& starter);
//  EXP to the lead, with the level-ups and their moves.
void gain_exp(const World& world, Mon& mon, const std::string& starter, int exp);
//  EXP and effort values for a Pokemon that was beaten.
void reward(const World& world, Mon& mon, const std::string& starter, const Mon& beaten, bool trainer);
//  The starter as it is given (level 5).
Mon make_starter(const World& world, const std::string& starter, const std::array<int, 6>& ivs, int nature, int gender = 0);


}
}
}
}
#endif
