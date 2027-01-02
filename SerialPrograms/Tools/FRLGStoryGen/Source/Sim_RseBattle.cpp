/*  FRLG Story Generator: battles of Pokemon Emerald, Ruby and Sapphire
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  See Sim_RseBattle.h. The names in the comments are the functions of
 *  pret/pokeemerald (src/battle_script_commands.c, src/battle_util.c,
 *  src/pokemon.c, src/battle_main.c).
 *
 */

#include <algorithm>
#include <cctype>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include "Json.h"
#include "Sim_RseAI.h"
#include "Sim_RseBattle.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{
namespace Rse{


//  ------------------------------------------------------------------ names

namespace{
struct Symbols{
    std::unordered_map<std::string, int> ids;
    std::deque<std::string> names;
};
std::mutex& symbols_lock(){
    static std::mutex m;
    return m;
}
Symbols& symbols(){
    static Symbols s;
    return s;
}
constexpr int FIRST_SYM = 1000;
}

int sym(const std::string& name){
    if (name.empty()) return 0;
    std::lock_guard<std::mutex> lock(symbols_lock());
    Symbols& s = symbols();
    auto it = s.ids.find(name);
    if (it != s.ids.end()) return it->second;
    int id = FIRST_SYM + (int)s.names.size();
    s.ids[name] = id;
    s.names.push_back(name);
    return id;
}
const std::string& sym_name(int id){
    static const std::string none;
    std::lock_guard<std::mutex> lock(symbols_lock());
    Symbols& s = symbols();
    return id < FIRST_SYM || id - FIRST_SYM >= (int)s.names.size() ? none : s.names[(size_t)(id - FIRST_SYM)];
}

const char* status_name(Status s){
    switch (s){
    case Status::NONE: return "";
    case Status::PSN: return "psn";
    case Status::TOX: return "tox";
    case Status::BRN: return "brn";
    case Status::FRZ: return "frz";
    case Status::PAR: return "par";
    case Status::SLP: return "slp";
    }
    return "";
}


int type_index(const std::string& name){
    static const char* const NAMES[] = {
        "NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL", "MYSTERY",
        "FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK",
    };
    for (int i = 0; i < 18; i++){
        if (name == NAMES[i]) return i;
    }
    throw std::runtime_error("Unknown type " + name);
}

namespace{

#define E(name) static const int E_##name = sym("EFFECT_" #name)
E(HIT); E(SLEEP); E(ABSORB); E(EXPLOSION); E(ALWAYS_HIT); E(MULTI_HIT); E(DOUBLE_HIT); E(TRAP); E(HIGH_CRITICAL);
E(RECOIL_IF_MISS); E(MIST); E(FOCUS_ENERGY); E(RECOIL); E(DOUBLE_EDGE); E(CONFUSE); E(POISON); E(TOXIC); E(PARALYZE);
E(LEVEL_DAMAGE); E(SONICBOOM); E(DRAGON_RAGE); E(PSYWAVE); E(SUPER_FANG); E(COUNTER); E(MIRROR_COAT); E(ENCORE);
E(FLAIL); E(FALSE_SWIPE); E(TRIPLE_KICK); E(PROTECT); E(SANDSTORM); E(ROLLOUT); E(FURY_CUTTER);
E(ATTRACT); E(RETURN); E(FRUSTRATION); E(SAFEGUARD); E(MAGNITUDE); E(RAPID_SPIN); E(RAIN_DANCE); E(SUNNY_DAY);
E(BELLY_DRUM); E(PSYCH_UP); E(HAZE); E(UPROAR); E(HAIL); E(SWAGGER); E(FLATTER); E(WILL_O_WISP);
E(FACADE); E(FOCUS_PUNCH); E(CHARGE); E(SUPERPOWER); E(YAWN); E(LOW_KICK); E(REVENGE); E(BRICK_BREAK);
E(MUD_SPORT); E(WATER_SPORT); E(OVERHEAT); E(TICKLE); E(COSMIC_POWER); E(BULK_UP); E(CALM_MIND); E(DRAGON_DANCE);
E(TEETER_DANCE); E(REST); E(RESTORE_HP); E(SOFTBOILED); E(MORNING_SUN); E(SYNTHESIS); E(MOONLIGHT);
E(LEECH_SEED); E(REFLECT); E(LIGHT_SCREEN); E(CURSE); E(DEFENSE_CURL); E(MINIMIZE); E(BIDE); E(RAMPAGE); E(RAGE);
E(RECHARGE); E(SEMI_INVULNERABLE); E(SOLAR_BEAM); E(RAZOR_WIND); E(SKY_ATTACK); E(SKULL_BASH); E(VITAL_THROW);
E(FAKE_OUT); E(NATURE_POWER); E(HIDDEN_POWER); E(TRI_ATTACK); E(TWINEEDLE); E(THUNDER); E(BLAZE_KICK); E(POISON_TAIL);
E(POISON_FANG); E(SECRET_POWER); E(ATTACK_UP_HIT); E(DEFENSE_UP_HIT); E(ALL_STATS_UP_HIT); E(OHKO); E(DREAM_EATER);
E(FORESIGHT); E(REFRESH); E(SPIT_UP); E(ENDEAVOR); E(ERUPTION); E(SNORE);
#undef E

#define A(name) static const int A_##name = sym("ABILITY_" #name)
A(LEVITATE); A(WATER_ABSORB); A(VOLT_ABSORB); A(FLASH_FIRE); A(THICK_FAT); A(OVERGROW); A(BLAZE); A(TORRENT); A(SWARM);
A(GUTS); A(HUSTLE); A(HUGE_POWER); A(PURE_POWER); A(MARVEL_SCALE); A(INTIMIDATE); A(ROCK_HEAD); A(SHELL_ARMOR);
A(BATTLE_ARMOR); A(SHIELD_DUST); A(INNER_FOCUS); A(LIMBER); A(VITAL_SPIRIT); A(INSOMNIA); A(SYNCHRONIZE); A(STATIC);
A(POISON_POINT); A(FLAME_BODY); A(EFFECT_SPORE); A(CUTE_CHARM); A(ROUGH_SKIN); A(SHED_SKIN); A(IMMUNITY); A(WATER_VEIL);
A(MAGMA_ARMOR); A(OWN_TEMPO); A(OBLIVIOUS); A(KEEN_EYE); A(HYPER_CUTTER); A(CLEAR_BODY); A(WHITE_SMOKE); A(TRUANT);
A(SOUNDPROOF); A(STURDY); A(COMPOUND_EYES); A(SWIFT_SWIM); A(CHLOROPHYLL); A(SPEED_BOOST); A(SAND_VEIL); A(NATURAL_CURE);
A(STICKY_HOLD); A(SUCTION_CUPS); A(SERENE_GRACE); A(EARLY_BIRD); A(WONDER_GUARD); A(DAMP); A(RAIN_DISH); A(LIQUID_OOZE);
#undef A

static const int M_STRUGGLE = sym("MOVE_STRUGGLE");
static const int I_ORAN = sym("ITEM_ORAN_BERRY");
static const int I_SITRUS = sym("ITEM_SITRUS_BERRY");
static const int I_WHITE_HERB = sym("ITEM_WHITE_HERB");
static const int I_POTION = sym("ITEM_POTION");
static const int I_SUPER_POTION = sym("ITEM_SUPER_POTION");
static const int I_HYPER_POTION = sym("ITEM_HYPER_POTION");
static const int I_FULL_RESTORE = sym("ITEM_FULL_RESTORE");
static const int I_X_ATTACK = sym("ITEM_X_ATTACK");
static const int I_X_DEFEND = sym("ITEM_X_DEFEND");
static const int I_X_SPEED = sym("ITEM_X_SPEED");
static const int I_X_SPECIAL = sym("ITEM_X_SPECIAL");
static const int I_X_ACCURACY = sym("ITEM_X_ACCURACY");
static const int I_DIRE_HIT = sym("ITEM_DIRE_HIT");
static const int I_GUARD_SPEC = sym("ITEM_GUARD_SPEC");
static const int W_SUN = sym("AI_WEATHER_SUN");
static const int W_RAIN = sym("AI_WEATHER_RAIN");
static const int W_SAND = sym("AI_WEATHER_SANDSTORM");
static const int W_HAIL = sym("AI_WEATHER_HAIL");

const int RATIO[13][2] = {{10, 40}, {10, 35}, {10, 30}, {10, 25}, {10, 20}, {10, 15}, {10, 10},
                          {15, 10}, {20, 10}, {25, 10}, {30, 10}, {35, 10}, {40, 10}};
//  sAccuracyStageRatios
const int ACC[13][2] = {{33, 100}, {36, 100}, {43, 100}, {50, 100}, {60, 100}, {75, 100}, {1, 1},
                        {133, 100}, {166, 100}, {2, 1}, {233, 100}, {133, 50}, {3, 1}};
const int CRIT[5] = {16, 8, 4, 3, 2};

bool physical(int type){
    return type < (int)Dex::Type::MYSTERY;
}
constexpr int T_NORMAL = (int)Dex::Type::NORMAL;
constexpr int T_POISON = (int)Dex::Type::POISON;
constexpr int T_GROUND = (int)Dex::Type::GROUND;
constexpr int T_ROCK = (int)Dex::Type::ROCK;
constexpr int T_STEEL = (int)Dex::Type::STEEL;
constexpr int T_FIRE = (int)Dex::Type::FIRE;
constexpr int T_WATER = (int)Dex::Type::WATER;
constexpr int T_GRASS = (int)Dex::Type::GRASS;
constexpr int T_ELECTRIC = (int)Dex::Type::ELECTRIC;
constexpr int T_ICE = (int)Dex::Type::ICE;

//  "THUNDERSHOCK" and "THUNDER_SHOCK": letters and digits only.
std::string plain(const std::string& s){
    std::string out;
    for (char c : s){
        if (std::isalnum((unsigned char)c)) out += (char)std::toupper((unsigned char)c);
    }
    return out;
}

//  The game's character codes of a name, added up (charmap.txt).
uint32_t name_sum(const std::string& s){
    uint32_t sum = 0;
    for (size_t i = 0; i < s.size(); i++){
        unsigned char c = (unsigned char)s[i];
        if (c >= 'A' && c <= 'Z') sum += 0xBB + (c - 'A');
        else if (c >= 'a' && c <= 'z') sum += 0xD5 + (c - 'a');
        else if (c >= '0' && c <= '9') sum += 0xA1 + (c - '0');
        else if (c == ' ') sum += 0x00;
        else if (c == '&') sum += 0x2D;
        else if (c == '.') sum += 0xAD;
        else if (c == '-') sum += 0xAE;
        else if (c == '\'') sum += 0xB4;
        //  Others (an accent) are in no name of the trainers up to Norman.
    }
    return sum;
}
int gender_threshold(const std::string& text){
    if (text == "MON_MALE") return 0;
    if (text == "MON_FEMALE") return 254;
    if (text.empty() || text == "MON_GENDERLESS") return 255;
    size_t p = text.find('(');
    double percent = p == std::string::npos ? 50 : std::strtod(text.c_str() + p + 1, nullptr);
    return std::min(254, (int)(percent * 255 / 100));       //  PERCENT_FEMALE()
}
//  GetGenderFromSpeciesAndPersonality()
int gender_of(int threshold, uint32_t personality){
    if (threshold == 255) return 2;
    if (threshold == 254) return 1;
    if (threshold == 0) return 0;
    return threshold > (int)(personality & 0xFF) ? 1 : 0;
}

}


//  ------------------------------------------------------------------- World

World::World(const Data& d)
    : data(d), ruby(is_pokeruby(d.root()))
{
    std::map<std::string, int> dex_moves;
    for (size_t i = 0; i < Dex::moves().size(); i++){
        dex_moves[plain(Dex::moves()[i].name)] = (int)i;
    }
    for (const auto& x : d.moves()){
        const Move& m = x.second;
        MoveData out;
        out.id = sym(x.first);
        out.effect = sym(m.effect);
        out.power = m.power;
        out.type = type_index(m.type);
        out.accuracy = m.accuracy;
        out.pp = m.pp;
        out.chance = m.chance;
        out.priority = m.priority;
        out.contact = m.contact;
        out.protect = m.protect;
        auto it = dex_moves.find(plain(x.first.substr(5)));
        if (it != dex_moves.end()) out.dex = it->second;
        m_moves[x.first] = out;
    }
    for (const auto& x : m_moves) m_move_ids[x.second.id] = &x.second;
    for (int t = 0; t < 18; t++){
        static const char* const NAMES[] = {
            "NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL", "MYSTERY",
            "FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK",
        };
        std::vector<std::pair<int, int>> list;
        for (const auto& c : d.chart_of(NAMES[t])){
            list.emplace_back(type_index(c.first), (int)(c.second * 10 + 0.5));
        }
        m_chart.push_back(list);
    }

    //  [SPECIES_COMBUSKEN] = _("COMBUSKEN"),
    std::map<std::string, std::string> names;
    {
        const std::string t = read_decomp(d.root(), "src/data/text/species_names.h");
        for (size_t p = t.find("[SPECIES_"); p != std::string::npos; p = t.find("[SPECIES_", p + 1)){
            size_t e = t.find(']', p), a = t.find('"', p), z = a == std::string::npos ? a : t.find('"', a + 1);
            if (z == std::string::npos) break;
            names[t.substr(p + 1, e - p - 1)] = t.substr(a + 1, z - a - 1);
        }
    }
    //  [NATIONAL_DEX_COMBUSKEN] = { ... .weight = 195,
    std::map<std::string, int> weights;
    {
        const std::string t = read_decomp(d.root(), "src/data/pokemon/pokedex_entries.h");
        for (size_t p = t.find("[NATIONAL_DEX_"); p != std::string::npos; p = t.find("[NATIONAL_DEX_", p + 1)){
            size_t e = t.find(']', p), w = t.find(".weight = ", p);
            if (w == std::string::npos) break;
            weights[t.substr(p + 14, e - p - 14)] = std::atoi(t.c_str() + w + 10);
        }
    }
    //  [SPECIES_COMBUSKEN] = { .learnset = { .FOCUS_PUNCH = TRUE, ... } },
    std::map<std::string, std::set<std::string>> machines;
    {
        const std::string t = read_decomp(d.root(), "src/data/pokemon/tmhm_learnsets.h");
        for (size_t p = t.find("[SPECIES_"); p != std::string::npos;){
            size_t next = t.find("[SPECIES_", p + 1);
            size_t e = t.find(']', p);
            std::set<std::string>& list = machines[t.substr(p + 1, e - p - 1)];
            size_t end = std::min(next, t.size());
            for (size_t q = t.find(" = TRUE", p); q < end; q = t.find(" = TRUE", q + 1)){
                size_t dot = t.rfind('.', q);
                list.insert(t.substr(dot + 1, q - dot - 1));
            }
            p = next;
        }
    }

    std::map<std::string, const Dex::SpeciesInfo*> dex_species;
    for (const Dex::SpeciesInfo& s : Dex::species()){
        dex_species[plain(s.name)] = &s;
    }
    for (const auto& x : d.all_species()){
        const Species& s = x.second;
        SpeciesData out;
        out.id = sym(x.first);
        const std::string key = x.first.substr(8);
        out.name = names.count(x.first) ? names[x.first] : key;
        for (int i = 0; i < 6; i++){
            out.base[i] = s.base[(size_t)i];
            out.ev_yield[i] = s.ev_yield[(size_t)i];
        }
        out.type[0] = type_index(s.types.first);
        out.type[1] = type_index(s.types.second);
        out.ability[0] = s.abilities.first.empty() ? 0 : sym("ABILITY_" + s.abilities.first);
        out.ability[1] = s.abilities.second.empty() ? 0 : sym("ABILITY_" + s.abilities.second);
        out.exp_yield = s.exp_yield;
        out.gender = gender_threshold(s.gender);
        out.weight = weights.count(key) ? weights[key] : 0;
        for (const auto& l : d.learnset(x.first)){
            out.learnset.emplace_back(l.first, &m_moves.at(l.second));
        }
        if (const auto* e = d.evolution(x.first)){
            out.evolves_at = e->first;
            out.evolves_to = e->second;
        }
        out.machines = machines[x.first];
        auto it = dex_species.find(plain(out.name));
        out.dex = it == dex_species.end() ? nullptr : it->second;
        m_species[x.first] = out;
    }

    for (const auto& x : d.trainers()){
        const Trainer& t = x.second;
        if (t.party.empty()) continue;
        TrainerData out;
        out.key = x.first;
        out.name = t.name;
        out.trainer_class = t.trainer_class;
        out.double_battle = t.double_battle;
        for (const std::string& a : t.ai) out.ai.push_back(sym(a));
        for (const std::string& i : t.items) out.items.push_back(sym(i));
        //  CreateNPCTrainerParty(): the personality of each Pokemon.
        uint32_t hash = 0;
        for (const PartyMon& p : d.party(t.party)){
            FoeSpec f;
            f.species = &m_species.at(p.species);
            f.level = p.level;
            f.iv = p.iv * 31 / 255;
            f.item = sym(p.item);
            hash += name_sum(t.name) + name_sum(f.species->name);
            uint32_t personality = (t.double_battle ? 0x80u : t.female ? 0x78u : 0x88u) + (hash << 8);
            f.nature = (int)(personality % 25);
            f.gender = gender_of(f.species->gender, personality);
            if (p.has_moves && !p.moves.empty()){
                for (size_t i = 0; i < p.moves.size() && i < 4; i++) f.moves[i] = &m_moves.at(p.moves[i]);
            }else{
                f.moves = level_moves(*f.species, f.level);
            }
            out.party.push_back(f);
        }
        m_trainers[x.first] = out;
    }
    m_ai = std::make_unique<AiScripts>(d.root());
}
World::~World() = default;

const MoveData& World::move(const std::string& id) const{
    auto it = m_moves.find(id);
    if (it == m_moves.end()) throw std::runtime_error("Unknown move " + id);
    return it->second;
}
const MoveData* World::move_of(int id) const{
    auto it = m_move_ids.find(id);
    return it == m_move_ids.end() ? nullptr : it->second;
}
const SpeciesData& World::species(const std::string& id) const{
    auto it = m_species.find(id);
    if (it == m_species.end()) throw std::runtime_error("Unknown species " + id);
    return it->second;
}
const TrainerData& World::trainer(const std::string& key) const{
    auto it = m_trainers.find(key);
    if (it == m_trainers.end()) throw std::runtime_error("Unknown trainer " + key);
    return it->second;
}
const MoveData* World::move_named(const std::string& shown) const{
    const std::string want = plain(shown);
    for (const auto& x : m_moves){
        if (plain(x.first.substr(5)) == want) return &x.second;
    }
    return nullptr;
}
std::array<const MoveData*, 4> World::level_moves(const SpeciesData& species, int level) const{
    std::array<const MoveData*, 4> out{};
    size_t n = 0;
    for (const auto& l : species.learnset){
        if (l.first > level) break;
        if (std::find(out.begin(), out.end(), l.second) != out.end()) continue;
        if (n == 4){
            std::rotate(out.begin(), out.begin() + 1, out.end());
            n--;
        }
        out[n++] = l.second;
    }
    return out;
}


//  --------------------------------------------------------------------- Mon

const MoveData* Volatile::locked() const{
    if (charging != nullptr) return charging;
    if ((rollout > 0 || uproar > 0 || thrash > 0 || bide > 0) && last_move != nullptr) return last_move;
    return nullptr;
}

//  CalculateMonStats()
void Mon::make_stats(){
    const int before = stats[HP];
    for (int s = 0; s < 6; s++){
        int x = (2 * species->base[s] + ivs[(size_t)s] + evs[(size_t)s] / 4) * level / 100;
        if (s == HP){
            x += level + 10;
        }else{
            x += 5;
            const Nature& n = NATURES[(size_t)nature];
            if (n.first != n.second){
                if (n.first == s) x = x * 110 / 100;
                else if (n.second == s) x = x * 90 / 100;
            }
        }
        stats[(size_t)s] = x;
    }
    if (hp > 0) hp += stats[HP] - before;
}
void Mon::heal(){
    hp = max_hp();
    status = Status::NONE;
    sleep = toxic = 0;
    for (size_t i = 0; i < 4; i++) pp[i] = moves[i] ? moves[i]->pp : 0;
}
int Mon::slot_of(const MoveData* m) const{
    for (int i = 0; i < 4; i++){
        if (m != nullptr && moves[(size_t)i] == m) return i;
    }
    return -1;
}
Mon make_foe(const FoeSpec& spec){
    Mon out;
    out.species = spec.species;
    out.level = spec.level;
    out.ivs.fill(spec.iv);
    out.nature = spec.nature;
    out.gender = spec.gender;
    out.moves = spec.moves;
    out.item = spec.item;
    //  The personality is even: always the first ability.
    out.ability = spec.species->ability[0];
    out.make_stats();
    out.heal();
    return out;
}
int exp_at(int level){
    if (level <= 1) return 0;
    const int n = level;
    return 6 * n * n * n / 5 - 15 * n * n + 100 * n - 140;
}

namespace{
std::string shown(const MoveData* m){
    return m == nullptr || m->dex < 0 ? "" : Dex::moves()[(size_t)m->dex].name;
}
}

bool learn(const World&, Mon& mon, const std::string& starter, const MoveData& move, bool by_level){
    if (mon.slot_of(&move) >= 0) return false;
    int slot = -1;
    std::string names[4];
    for (int i = 0; i < 4; i++){
        names[i] = shown(mon.moves[(size_t)i]);
        if (slot < 0 && by_level && mon.moves[(size_t)i] == nullptr) slot = i;
    }
    if (slot < 0) slot = Fight::forget_slot(starter, names, shown(&move));
    if (slot < 0) return false;
    mon.moves[(size_t)slot] = &move;
    mon.pp[(size_t)slot] = move.pp;
    return true;
}
bool teach(const World& world, Mon& mon, const std::string& name, const std::string& forget){
    const MoveData* move = world.move_named(name);
    if (move == nullptr) throw std::runtime_error("Unknown move " + name);
    const std::string key = sym_name(move->id).substr(5);
    if (mon.species->machines.count(key) == 0 || mon.slot_of(move) >= 0) return false;
    int slot = -1;
    for (int i = 0; i < 4 && slot < 0; i++){
        if (mon.moves[(size_t)i] == nullptr) slot = i;
    }
    for (size_t p = 0; slot < 0 && p <= forget.size();){
        size_t e = std::min(forget.find('|', p), forget.size());
        for (int i = 0; i < 4 && slot < 0; i++){
            if (shown(mon.moves[(size_t)i]) == forget.substr(p, e - p)) slot = i;
        }
        p = e + 1;
    }
    if (slot < 0) return false;
    mon.moves[(size_t)slot] = move;
    mon.pp[(size_t)slot] = move->pp;
    return true;
}
bool evolve(const World& world, Mon& mon, const std::string& starter){
    if (mon.species->evolves_at == 0 || mon.level < mon.species->evolves_at) return false;
    mon.species = &world.species(mon.species->evolves_to);
    mon.ability = mon.species->ability[0];
    mon.make_stats();
    for (const auto& l : mon.species->learnset){
        if (l.first == mon.level) learn(world, mon, starter, *l.second, true);
    }
    return true;
}
void gain_exp(const World& world, Mon& mon, const std::string& starter, int exp){
    mon.exp += exp;
    while (mon.level < 100 && mon.exp >= exp_at(mon.level + 1)){
        mon.level++;
        mon.make_stats();
        for (const auto& l : mon.species->learnset){
            if (l.first == mon.level) learn(world, mon, starter, *l.second, true);
        }
    }
}
//  Cmd_getexp(): base EXP * level / 7, half more from a trainer.
void reward(const World& world, Mon& lead, const std::string& starter, const Mon& beaten, bool trainer){
    int exp = beaten.species->exp_yield * beaten.level / 7;
    if (trainer) exp = exp * 150 / 100;
    //  MonGainEVs()
    int total = 0;
    for (int e : lead.evs) total += e;
    for (int s : {HP, ATK, DF, SPE, SPA, SPD}){
        const int n = std::min({beaten.species->ev_yield[s], 510 - total, 255 - lead.evs[(size_t)s]});
        lead.evs[(size_t)s] += n;
        total += n;
    }
    gain_exp(world, lead, starter, exp);
}
Mon make_starter(const World& world, const std::string& starter, const std::array<int, 6>& ivs, int nature, int gender){
    Mon out;
    out.species = &world.species("SPECIES_" + starter);
    out.level = 5;
    out.exp = exp_at(5);
    out.ivs = ivs;
    out.nature = nature;
    out.gender = gender;
    out.ability = out.species->ability[0];
    out.moves = world.level_moves(*out.species, 5);
    out.make_stats();
    out.heal();
    return out;
}


//  ------------------------------------------------------------------ Battle

Battle::Battle(const World& w, PyRandom& r, Mon& l, std::vector<Mon> p, const TrainerData* t, const Policy& pol)
    : world(w), rng(r), lead(l), party(std::move(p)), trainer(t), policy(pol)
{
    if (t != nullptr){
        m_items = t->items;
        m_items_no = t->items.size();
    }
    m_potions = pol.potions;
}

int Battle::usable_foes() const{
    int n = 0;
    for (size_t i = 0; i < party.size(); i++){
        if ((int)i != m_out && party[i].hp > 0) n++;
    }
    return n;
}

//  The speed of GetWhoStrikesFirst().
int Battle::speed(const Mon& mon, bool player) const{
    int v = mon.stats[SPE];
    if ((mon.ability == A_SWIFT_SWIM && weather == W_RAIN) || (mon.ability == A_CHLOROPHYLL && weather == W_SUN)) v *= 2;
    const int* r = RATIO[mon.v.stage[S_SPE]];
    v = v * r[0] / r[1];
    if (player && policy.badges >= 3) v = v * 110 / 100;
    if (mon.status == Status::PAR) v /= 4;
    return v;
}
int Battle::who_first_for_foe(){
    const int f = speed(foe(), false), l = speed(lead, true);
    if (f == l) return rng.randrange(2) ? 2 : 0;
    return f < l ? 1 : 0;
}

int Battle::base_damage(const Mon& att, const Mon& def, const MoveData& move, int power, int type, bool crit) const{
    const bool phys = physical(type);
    const bool by_player = &att == &lead;
    int attack = att.stats[phys ? ATK : SPA];
    int defense = def.stats[phys ? DF : SPD];
    if (phys && (att.ability == A_HUGE_POWER || att.ability == A_PURE_POWER)) attack *= 2;
    //  ShouldGetStatBadgeBoost()
    const int badges = world.ruby && trainer == nullptr ? 0 : policy.badges;
    if (by_player && badges >= (phys ? 1 : 7)) attack = attack * 110 / 100;
    if (!by_player && badges >= (phys ? 5 : 7)) defense = defense * 110 / 100;
    if (by_player && policy.held_type == type) attack = attack * 110 / 100;
    if (def.ability == A_THICK_FAT && (type == T_FIRE || type == T_ICE)) attack /= 2;
    if (phys && att.ability == A_HUSTLE) attack = attack * 150 / 100;
    if (phys && att.ability == A_GUTS && att.status != Status::NONE) attack = attack * 150 / 100;
    if (phys && def.ability == A_MARVEL_SCALE && def.status != Status::NONE) defense = defense * 150 / 100;
    if (type == T_ELECTRIC && (att.v.mud_sport || def.v.mud_sport)) power /= 2;
    if (type == T_FIRE && (att.v.water_sport || def.v.water_sport)) power /= 2;
    if (att.hp <= att.max_hp() / 3){
        if ((type == T_GRASS && att.ability == A_OVERGROW) || (type == T_FIRE && att.ability == A_BLAZE)
            || (type == T_WATER && att.ability == A_TORRENT)
            || (type == (int)Dex::Type::BUG && att.ability == A_SWARM)) power = power * 150 / 100;
    }
    if (move.effect == E_EXPLOSION) defense /= 2;

    const int a = att.v.stage[phys ? S_ATK : S_SPA];
    const int b = def.v.stage[phys ? S_DF : S_SPD];
    long long damage = attack;
    if (!crit || a > 6) damage = damage * RATIO[a][0] / RATIO[a][1];
    damage = damage * power * (2 * att.level / 5 + 2);
    long long helper = defense;
    if (!crit || b < 6) helper = helper * RATIO[b][0] / RATIO[b][1];
    damage = damage / std::max<long long>(1, helper) / 50;
    const Side& s = side[by_player ? 1 : 0];
    if (phys){
        if (att.status == Status::BRN && att.ability != A_GUTS) damage /= 2;
        if (s.reflect && !crit) damage /= 2;
        if (damage == 0) damage = 1;
    }else{
        if (s.light_screen && !crit) damage /= 2;
        if (weather == W_RAIN && type == T_FIRE) damage /= 2;
        if (weather == W_RAIN && type == T_WATER) damage = damage * 15 / 10;
        if (weather == W_SUN && type == T_FIRE) damage = damage * 15 / 10;
        if (weather == W_SUN && type == T_WATER) damage /= 2;
        if (att.v.flash_fire && type == T_FIRE) damage = damage * 15 / 10;
    }
    return (int)damage + 2;
}

int Battle::type_calc(int damage, int type, const Mon& att, const Mon& def, bool has_power, int* flags) const{
    int f = 0;
    if (att.has_type(type)) damage = damage * 15 / 10;
    if (def.ability == A_LEVITATE && type == T_GROUND){
        f = NO_EFFECT;
    }else{
        auto modulate = [&](int times){
            damage = damage * times / 10;
            if (damage == 0 && times != 0) damage = 1;
            if (times == 0){
                f = (f | NO_EFFECT) & ~(SUPER | WEAK);
            }else if (times == 5 && has_power && !(f & NO_EFFECT)){
                f = f & SUPER ? f & ~SUPER : f | WEAK;
            }else if (times == 20 && has_power && !(f & NO_EFFECT)){
                f = f & WEAK ? f & ~WEAK : f | SUPER;
            }
        };
        for (const auto& x : world.chart(type)){
            if (def.v.foresight && x.second == 0) continue;
            if (x.first == def.species->type[0]) modulate(x.second);
            if (x.first == def.species->type[1] && def.species->type[0] != def.species->type[1]) modulate(x.second);
        }
    }
    if (flags != nullptr) *flags = f;
    return damage;
}


//  ---------------------------------------------------------------- choosing

const MoveData* Battle::lead_move(){
    if (const MoveData* m = lead.v.locked()) return m;
    if (lead.v.encored != nullptr) return lead.v.encored;
    int moves[4];
    uint8_t blocked = 0;
    for (int i = 0; i < 4; i++){
        const MoveData* m = lead.moves[(size_t)i];
        moves[i] = m == nullptr ? -1 : m->dex;
        if (m == nullptr || lead.pp[(size_t)i] <= 0 || m_blocked_moves[(size_t)i]) blocked = (uint8_t)(blocked | (1 << i));
    }
    Fight::Fighter me{lead.species->dex, lead.level, (double)lead.hp / lead.max_hp()};
    Fight::Fighter other{foe().species->dex, foe().level, (double)foe().hp / foe().max_hp()};
    me.attack_up = m_bulked;
    int slot = Fight::pick_move(moves, blocked, me, other, world.ruby);
    if (slot < 0){
        //  No move does anything: the first with PP. None: STRUGGLE.
        for (int i = 0; i < 4 && slot < 0; i++){
            if (lead.moves[(size_t)i] != nullptr && lead.pp[(size_t)i] > 0) slot = i;
        }
    }
    if (slot >= 0 && lead.moves[(size_t)slot]->effect == E_BULK_UP) m_bulked++;
    return slot < 0 ? world.move_of(M_STRUGGLE) : lead.moves[(size_t)slot];
}
//  OpponentHandleChooseMove() without the AI: any of its moves.
const MoveData* Battle::wild_move(){
    std::vector<const MoveData*> list;
    for (size_t i = 0; i < 4; i++){
        if (foe().moves[i] != nullptr && foe().pp[i] > 0) list.push_back(foe().moves[i]);
    }
    return list.empty() ? world.move_of(M_STRUGGLE) : rng.choice(list);
}

//  ShouldSwitch() (src/battle_ai_switch_items.c), without what does not come
//  up here (PERISH SONG, WONDER GUARD, trapping abilities).
bool Battle::foe_switch(int& to){
    Mon& f = foe();
    if (f.v.trapped || usable_foes() == 0) return false;
    auto flags_of = [&](const MoveData& m, const SpeciesData& target, int ability){
        //  AI_TypeCalc()
        int out = 0;
        if (ability == A_LEVITATE && m.type == T_GROUND) return (int)NO_EFFECT;
        for (const auto& x : world.chart(m.type)){
            for (int k = 0; k < 2; k++){
                if (x.first != target.type[k] || (k == 1 && target.type[0] == target.type[1])) continue;
                if (x.second == 0) out = (out | NO_EFFECT) & ~(SUPER | WEAK);
                else if (m.power && !(out & NO_EFFECT)){
                    if (x.second == 5) out = out & SUPER ? out & ~SUPER : out | WEAK;
                    else out = out & WEAK ? out & ~WEAK : out | SUPER;
                }
            }
        }
        return out;
    };
    auto has_super = [&](bool no_rng){
        for (const MoveData* m : f.moves){
            if (m != nullptr && (flags_of(*m, *lead.species, lead.ability) & SUPER)){
                if (no_rng || rng.randrange(10) != 0) return true;
            }
        }
        return false;
    };
    const MoveData* landed = f.v.last_landed;
    //  FindMonThatAbsorbsOpponentsMove()
    if (!(has_super(true) && rng.randrange(3) != 0) && landed != nullptr && landed->power != 0){
        int absorbs = landed->type == T_FIRE ? A_FLASH_FIRE : landed->type == T_WATER ? A_WATER_ABSORB
                    : landed->type == T_ELECTRIC ? A_VOLT_ABSORB : 0;
        if (absorbs && f.ability != absorbs){
            for (size_t i = 0; i < party.size(); i++){
                if ((int)i == m_out || party[i].hp <= 0) continue;
                if (party[i].ability == absorbs && rng.randrange(2)){
                    to = (int)i;
                    return true;
                }
            }
        }
    }
    if (has_super(false)) return false;
    int raised = 0;
    for (int s : f.v.stage) raised += std::max(0, s - 6);
    if (raised > 3) return false;                       //  AreStatsRaised()
    //  FindMonWithFlagsAndSuperEffective()
    if (landed == nullptr || landed->power == 0) return false;
    for (int round = 0; round < 2; round++){
        for (size_t i = 0; i < party.size(); i++){
            if ((int)i == m_out || party[i].hp <= 0) continue;
            if (!(flags_of(*landed, *party[i].species, party[i].ability) & (round == 0 ? NO_EFFECT : WEAK))) continue;
            for (const MoveData* m : party[i].moves){
                if (m == nullptr) continue;
                if ((flags_of(*m, *lead.species, lead.ability) & SUPER) && rng.randrange(round == 0 ? 2 : 3) == 0){
                    to = (int)i;
                    return true;
                }
            }
        }
    }
    return false;
}

//  ShouldUseItem(): 0 for none.
int Battle::foe_item(){
    const Mon& f = foe();
    const int alive = usable_foes() + 1;
    for (size_t i = 0; i < m_items.size(); i++){
        if (i != 0 && alive > (int)(m_items_no - i) + 1) continue;
        const int item = m_items[i];
        if (item == 0) continue;
        bool use = false;
        if (item == I_FULL_RESTORE){
            use = f.hp < f.max_hp() / 4;
        }else if (item == I_POTION || item == I_SUPER_POTION || item == I_HYPER_POTION){
            const int heals = item == I_POTION ? 20 : item == I_SUPER_POTION ? 50 : 200;
            use = f.hp < f.max_hp() / 4 || f.max_hp() - f.hp > heals;
        }else if (world.ruby){
            //  AI_ITEM_X_STAT, AI_ITEM_GUARD_SPECS: those of the trainers in
            //  the rooms of the PETALBURG GYM, in the first turn.
            use = f.v.first_turn && !(item == I_GUARD_SPEC && side[1].mist);
        }
        if (use){
            m_items[i] = 0;
            return item;
        }
    }
    return 0;
}
void Battle::use_item(int item){
    Mon& f = foe();
    const int raised = item == I_X_ATTACK ? S_ATK : item == I_X_DEFEND ? S_DF : item == I_X_SPEED ? S_SPE
                     : item == I_X_SPECIAL ? S_SPA : item == I_X_ACCURACY ? S_ACC : -1;
    if (raised >= 0){
        change_stage(f, raised, 1, false);
        return;
    }
    if (item == I_DIRE_HIT){
        f.v.focus_energy = true;
        return;
    }
    if (item == I_GUARD_SPEC){
        side[1].mist = 5;
        return;
    }
    const int heals = item == I_POTION ? 20 : item == I_SUPER_POTION ? 50 : item == I_HYPER_POTION ? 200 : 9999;
    f.hp = std::min(f.max_hp(), f.hp + heals);
    if (item == I_FULL_RESTORE){
        f.status = Status::NONE;
        f.v.confused = 0;
    }
}

//  GetMostSuitableMonToSwitchInto(), with its bugs: it takes the Pokemon the
//  player's types do the most to, and only one with a very effective move;
//  else the one with the move that does the most with the stats of the one
//  that fainted and the power of the last move used.
int Battle::suitable_foe(){
    std::vector<bool> invalid(party.size(), false);
    auto can = [&](size_t i){ return (int)i != m_out && party[i].hp > 0; };
    while (true){
        int best = 0, at = -1;
        for (size_t i = 0; i < party.size(); i++){
            if (!can(i) || invalid[i]) continue;
            int d = 10;
            for (int k = 0; k < 2; k++){
                for (const auto& x : world.chart(lead.species->type[k])){
                    const SpeciesData& s = *party[i].species;
                    if (x.first == s.type[0]) d = d * x.second / 10;
                    if (x.first == s.type[1] && s.type[0] != s.type[1]) d = d * x.second / 10;
                }
            }
            if (best < d){
                best = d;
                at = (int)i;
            }
        }
        if (at < 0) break;
        for (const MoveData* m : party[(size_t)at].moves){
            int flags = 0;
            if (m != nullptr) type_calc(40, m->type, foe(), lead, m->power != 0, &flags);
            if (flags & SUPER) return at;
        }
        invalid[(size_t)at] = true;
    }
    int best = 0, at = -1;
    int base = 0;
    if (m_current_move != nullptr){
        base = base_damage(foe(), lead, *m_current_move, m_current_move->power, m_current_move->type, false);
    }
    for (size_t i = 0; i < party.size(); i++){
        if (!can(i)) continue;
        for (const MoveData* m : party[i].moves){
            int d = 0;
            if (m != nullptr && m->power != 1) d = type_calc(base, m->type, foe(), lead, m->power != 0);
            if (best < d){
                best = d & 0xFF;
                at = (int)i;
            }
        }
    }
    for (size_t i = 0; at < 0 && i < party.size(); i++){
        if (can(i)) at = (int)i;
    }
    return at;
}

void Battle::send_out(int index, bool start){
    if (!start && foe().hp > 0 && foe().ability == A_NATURAL_CURE) foe().status = Status::NONE;
    m_out = index;
    Mon& f = foe();
    f.v = Volatile();
    f.v.first_turn = start ? 1 : 2;
    f.v.truant = start ? 0 : 1;
    if (f.status == Status::TOX) f.toxic = 0;
    //  What the one before it did to the lead for as long as it was there.
    lead.v.trapped = 0;
    lead.v.infatuated = false;
    m_blocked_moves.fill(0);
    if (f.ability == A_INTIMIDATE) change_stage(lead, S_ATK, -1, true);
    if (log != nullptr) note("sent out");
}


//  ----------------------------------------------------------------- effects

void Battle::cancel_multi(Mon& m){
    m.v.charging = nullptr;
    m.v.away = false;
    m.v.rollout = 0;
    m.v.uproar = 0;
    m.v.thrash = 0;
    m.v.bide = 0;
    m.v.fury_cutter = 0;
}
void Battle::hurt(Mon& m, int damage){
    m.hp = std::max(0, m.hp - std::max(1, damage));
}
bool Battle::give_status(Mon& d, Status s, Mon* by){
    if (d.hp <= 0 || d.status != Status::NONE) return false;
    if (by != &d && side[&d == &lead ? 0 : 1].safeguard) return false;
    switch (s){
    case Status::PAR: if (d.ability == A_LIMBER) return false; break;
    case Status::SLP:
        if (d.ability == A_VITAL_SPIRIT || d.ability == A_INSOMNIA || lead.v.uproar || foe().v.uproar) return false;
        break;
    case Status::PSN: case Status::TOX:
        if (d.ability == A_IMMUNITY || d.has_type(T_POISON) || d.has_type(T_STEEL)) return false;
        break;
    case Status::BRN: if (d.ability == A_WATER_VEIL || d.has_type(T_FIRE)) return false; break;
    case Status::FRZ: if (d.ability == A_MAGMA_ARMOR || d.has_type(T_ICE) || weather == W_SUN) return false; break;
    case Status::NONE: return false;
    }
    d.status = s;
    if (s == Status::SLP){
        d.sleep = rng.randint(2, 5);
        cancel_multi(d);
    }
    if (s == Status::TOX) d.toxic = 0;
    if (by != nullptr && by != &d && d.ability == A_SYNCHRONIZE && s != Status::SLP && s != Status::FRZ){
        give_status(*by, s == Status::TOX ? Status::PSN : s, by);
    }
    return true;
}
bool Battle::happens(int percent){
    return rng.randrange(100) < percent + (world.ruby ? 1 : 0);
}
bool Battle::confuse(Mon& d){
    if (d.hp <= 0 || d.v.confused || d.ability == A_OWN_TEMPO) return false;
    d.v.confused = rng.randint(2, 5);
    return true;
}
bool Battle::change_stage(Mon& m, int stage, int n, bool by_other){
    if (by_other && n < 0){
        if (side[&m == &lead ? 0 : 1].mist) return false;
        if (m.ability == A_CLEAR_BODY || m.ability == A_WHITE_SMOKE) return false;
        if (m.ability == A_KEEN_EYE && stage == S_ACC) return false;
        if (m.ability == A_HYPER_CUTTER && stage == S_ATK) return false;
    }
    int& s = m.v.stage[(size_t)stage];
    const int before = s;
    s = std::max(0, std::min(12, s + n));
    return s != before;
}
bool Battle::hits(const Mon& a, const Mon& d, const MoveData& move){
    if (d.v.away) return false;
    if (move.accuracy == 0 || move.effect == E_ALWAYS_HIT || move.effect == E_VITAL_THROW) return true;
    if (weather == W_RAIN && move.effect == E_THUNDER) return true;
    int buff = d.v.foresight ? a.v.stage[S_ACC] : a.v.stage[S_ACC] + 6 - d.v.stage[S_EVA];
    buff = std::max(0, std::min(12, buff));
    int accuracy = weather == W_SUN && move.effect == E_THUNDER ? 50 : move.accuracy;
    int calc = ACC[buff][0] * accuracy / ACC[buff][1];
    if (a.ability == A_COMPOUND_EYES) calc = calc * 130 / 100;
    if (d.ability == A_SAND_VEIL && weather == W_SAND) calc = calc * 80 / 100;
    if (a.ability == A_HUSTLE && physical(move.type)) calc = calc * 80 / 100;
    return rng.randrange(100) + 1 <= calc;
}

//  AtkCanceller_UnableToUseMove()
bool Battle::can_act(Mon& a, Mon&, const MoveData*& move){
    auto cancel = [&]{
        cancel_multi(a);
        return false;
    };
    if (a.status == Status::SLP){
        a.sleep -= a.ability == A_EARLY_BIRD ? 2 : 1;
        if (a.sleep > 0) return cancel();
        a.status = Status::NONE;
        a.sleep = 0;
    }
    if (a.status == Status::FRZ){
        if (rng.randrange(5)) return cancel();
        a.status = Status::NONE;
    }
    if (a.ability == A_TRUANT && a.v.truant) return cancel();
    if (a.v.recharge){
        a.v.recharge = false;
        return cancel();
    }
    if (a.v.flinch){
        a.v.flinch = false;
        return cancel();
    }
    if (a.v.confused){
        a.v.confused--;
        if (a.v.confused && rng.randrange(2) == 0){
            //  Power 40, no type.
            static const MoveData pound = []{ MoveData m; m.power = 40; m.effect = E_HIT; return m; }();
            int d = base_damage(a, a, pound, 40, T_NORMAL, false);
            hurt(a, d * (100 - rng.randrange(16)) / 100);
            return cancel();
        }
    }
    if (a.status == Status::PAR && rng.randrange(4) == 0) return cancel();
    if (a.v.infatuated && rng.randrange(2) == 0) return cancel();
    if (a.v.bide){
        a.v.bide--;
        if (a.v.bide) return false;                     //  storing energy
        const int stored = a.v.bide_damage * 2;
        a.v.bide_damage = 0;
        Mon& d = &a == &lead ? foe() : lead;
        if (stored > 0 && d.hp > 0){
            hurt(d, stored);
            d.v.physical_taken += stored;
        }
        return false;
    }
    if (move->effect == E_FOCUS_PUNCH && a.v.physical_taken + a.v.special_taken > 0) return false;
    return true;
}

void Battle::act(Mon& a, Mon& d, const MoveData* move, bool first){
    if (!can_act(a, d, move)){
        if (log != nullptr) note((a.species->name + " cannot act").c_str());
        return;
    }
    a.v.moved = true;
    const bool going_on = a.v.locked() == move && move != nullptr;
    if (!going_on){
        int slot = a.slot_of(move);
        if (slot >= 0 && a.pp[(size_t)slot] > 0) a.pp[(size_t)slot]--;
    }
    if (move->effect != E_FURY_CUTTER) a.v.fury_cutter = 0;
    a.v.rage = move->effect == E_RAGE;
    if (move->effect != E_PROTECT) a.v.protect_uses = 0;
    a.v.last_move = move;
    m_current_move = move;
    const int hp_before = d.hp;
    if (&a == &lead) lead_used.insert(move);
    const MoveData* used = move;
    if (used->effect == E_NATURE_POWER) used = &world.move("MOVE_SWIFT");       //  a plain field, a building
    const bool damaging = used->power > 0;
    if (damaging) hit(a, d, *used, first);
    else status_move(a, d, *used, first);
    after_move(a);
    after_move(d);
    if (log != nullptr) note((a.species->name + " uses " + sym_name(move->id) + (damaging ? " -" + std::to_string(hp_before - d.hp) : "")).c_str());
}
void Battle::note(const char* what){
    auto one = [](const Mon& m){
        std::string s = m.species->name + " " + std::to_string(m.level) + " " + std::to_string(m.hp) + "/" + std::to_string(m.max_hp());
        if (m.status != Status::NONE) s += std::string(" ") + status_name(m.status);
        for (size_t i = 0; i < STAGES; i++){
            static const char* const NAMES[] = {"atk", "def", "spe", "spa", "spd", "acc", "eva"};
            if (m.v.stage[i] != 6) s += std::string(" ") + NAMES[i] + (m.v.stage[i] > 6 ? "+" : "") + std::to_string(m.v.stage[i] - 6);
        }
        return s;
    };
    *log += "  " + std::to_string(turn + 1) + ": " + what + "   [" + one(lead) + " | " + one(foe()) + "]\n";
}
//  ITEMEFFECT_MOVE_END: the WHITE HERB.
void Battle::after_move(Mon& a){
    if (a.item != I_WHITE_HERB) return;
    bool low = false;
    for (int& s : a.v.stage){
        if (s < 6){
            s = 6;
            low = true;
        }
    }
    if (low) a.item = 0;
}

namespace{
struct HitEffect{ char kind; Status status; int stage; int n; };
//  The effect of a hit, with the move's chance.
const HitEffect* hit_effect(int effect){
    static const std::unordered_map<int, HitEffect> table = {
        {sym("EFFECT_POISON_HIT"), {'s', Status::PSN, 0, 0}}, {sym("EFFECT_BURN_HIT"), {'s', Status::BRN, 0, 0}},
        {sym("EFFECT_FREEZE_HIT"), {'s', Status::FRZ, 0, 0}}, {sym("EFFECT_PARALYZE_HIT"), {'s', Status::PAR, 0, 0}},
        {sym("EFFECT_THUNDER"), {'s', Status::PAR, 0, 0}}, {sym("EFFECT_BLAZE_KICK"), {'s', Status::BRN, 0, 0}},
        {sym("EFFECT_POISON_TAIL"), {'s', Status::PSN, 0, 0}}, {sym("EFFECT_POISON_FANG"), {'s', Status::TOX, 0, 0}},
        {sym("EFFECT_TWINEEDLE"), {'s', Status::PSN, 0, 0}}, {sym("EFFECT_SECRET_POWER"), {'s', Status::PAR, 0, 0}},
        {sym("EFFECT_CONFUSE_HIT"), {'c', Status::NONE, 0, 0}},
        {sym("EFFECT_FLINCH_HIT"), {'f', Status::NONE, 0, 0}}, {sym("EFFECT_FLINCH_MINIMIZE_HIT"), {'f', Status::NONE, 0, 0}},
        {sym("EFFECT_FAKE_OUT"), {'f', Status::NONE, 0, 0}}, {sym("EFFECT_SNORE"), {'f', Status::NONE, 0, 0}},
        {sym("EFFECT_SKY_ATTACK"), {'f', Status::NONE, 0, 0}},
        {sym("EFFECT_ATTACK_DOWN_HIT"), {'d', Status::NONE, S_ATK, -1}},
        {sym("EFFECT_DEFENSE_DOWN_HIT"), {'d', Status::NONE, S_DF, -1}},
        {sym("EFFECT_SPEED_DOWN_HIT"), {'d', Status::NONE, S_SPE, -1}},
        {sym("EFFECT_SPECIAL_ATTACK_DOWN_HIT"), {'d', Status::NONE, S_SPA, -1}},
        {sym("EFFECT_SPECIAL_DEFENSE_DOWN_HIT"), {'d', Status::NONE, S_SPD, -1}},
        {sym("EFFECT_ACCURACY_DOWN_HIT"), {'d', Status::NONE, S_ACC, -1}},
        {sym("EFFECT_EVASION_DOWN_HIT"), {'d', Status::NONE, S_EVA, -1}},
    };
    auto it = table.find(effect);
    return it == table.end() ? nullptr : &it->second;
}
}

void Battle::hit(Mon& a, Mon& d, const MoveData& move, bool first){
    const int e = move.effect;
    //  Two turns: DIG, FLY, SOLARBEAM.
    if (e == E_SEMI_INVULNERABLE || e == E_RAZOR_WIND || e == E_SKY_ATTACK || e == E_SKULL_BASH
        || (e == E_SOLAR_BEAM && weather != W_SUN)){
        if (a.v.charging == nullptr){
            a.v.charging = &move;
            a.v.away = e == E_SEMI_INVULNERABLE;
            if (e == E_SKULL_BASH) change_stage(a, S_DF, 1, false);
            return;
        }
        a.v.charging = nullptr;
        a.v.away = false;
    }
    if (e == E_FAKE_OUT && !a.v.first_turn) return;
    if (e == E_DREAM_EATER && d.status != Status::SLP) return;
    if (e == E_SNORE && a.status != Status::SLP) return;
    if (e == E_SPIT_UP) return;                         //  nothing stored
    if (e == E_BIDE){
        a.v.bide = 2;
        a.v.bide_damage = 0;
        return;
    }
    if (e == E_EXPLOSION && (a.ability == A_DAMP || d.ability == A_DAMP)) return;

    auto misses = [&]{
        d.v.last_landed = nullptr;
        a.v.rollout = 0;
        a.v.fury_cutter = 0;
        a.v.thrash = 0;
        if (e == E_EXPLOSION) a.hp = 0;
    };
    if (e == E_COUNTER || e == E_MIRROR_COAT){
        const int taken = e == E_COUNTER ? a.v.physical_taken : a.v.special_taken;
        if (taken == 0 || d.v.protect || world.chart(move.type).empty()){ misses(); return; }
        int flags = 0;
        type_calc(10, move.type, a, d, true, &flags);
        if ((flags & NO_EFFECT) || !hits(a, d, move)){ misses(); return; }
        hurt(d, taken * 2);
        return;
    }
    if (d.v.protect && move.protect){ misses(); return; }
    int type = move.type;
    int power = move.power;
    if (e == E_HIDDEN_POWER){
        int bits = 0, kind = 0;
        static const int ORDER[6] = {HP, ATK, DF, SPE, SPA, SPD};
        for (int i = 0; i < 6; i++){
            bits |= ((a.ivs[(size_t)ORDER[i]] >> 1) & 1) << i;
            kind |= (a.ivs[(size_t)ORDER[i]] & 1) << i;
        }
        power = 40 * bits / 63 + 30;
        type = 15 * kind / 63 + 1;
        if (type >= (int)Dex::Type::MYSTERY) type++;
    }
    const bool landed = hits(a, d, move);
    //  ABILITYEFFECT_ABSORBING, after the accuracy.
    if (landed && ((d.ability == A_WATER_ABSORB && type == T_WATER) || (d.ability == A_VOLT_ABSORB && type == T_ELECTRIC)
        || (d.ability == A_FLASH_FIRE && type == T_FIRE && d.status != Status::FRZ))){
        if (d.ability == A_FLASH_FIRE) d.v.flash_fire = true;
        else d.hp = std::min(d.max_hp(), d.hp + std::max(1, d.max_hp() / 4));
        misses();
        if (&a == &lead && a.slot_of(&move) >= 0) m_blocked_moves[(size_t)a.slot_of(&move)] = 1;
        return;
    }
    int flags = 0;
    const bool struggle = move.id == M_STRUGGLE;
    if (!struggle) type_calc(10, type, a, d, true, &flags);
    if (!landed || (flags & NO_EFFECT)){
        if (landed && &a == &lead && a.slot_of(&move) >= 0) m_blocked_moves[(size_t)a.slot_of(&move)] = 1;
        misses();
        if (e == E_RECOIL_IF_MISS && !(flags & NO_EFFECT)){
            //  Half of what it would have done, at most half of the foe's HP.
            int w = type_calc(base_damage(a, d, move, power, type, false), type, a, d, true);
            hurt(a, std::min(std::max(1, w / 2), std::max(1, d.max_hp() / 2)));
        }
        return;
    }

    if (e == E_LEVEL_DAMAGE || e == E_SONICBOOM || e == E_DRAGON_RAGE || e == E_PSYWAVE || e == E_SUPER_FANG || e == E_ENDEAVOR){
        int amount = e == E_LEVEL_DAMAGE ? a.level : e == E_SONICBOOM ? 20 : e == E_DRAGON_RAGE ? 40
                   : e == E_PSYWAVE ? a.level * (rng.randrange(11) * 10 + 50) / 100
                   : e == E_SUPER_FANG ? d.hp / 2 : d.hp - a.hp;
        if (e == E_ENDEAVOR && amount <= 0){ misses(); return; }
        amount = std::max(1, amount);
        (physical(type) ? d.v.physical_taken : d.v.special_taken) += std::min(amount, d.hp);
        d.v.bide_damage += std::min(amount, d.hp);
        hurt(d, amount);
        d.v.last_landed = &move;
        return;
    }
    if (e == E_OHKO){
        if (d.ability != A_STURDY && a.level >= d.level) d.hp = 0;
        return;
    }

    //  The power.
    if (e == E_FLAIL){
        int r = a.hp * 48 / a.max_hp();
        power = r <= 1 ? 200 : r <= 4 ? 150 : r <= 9 ? 100 : r <= 16 ? 80 : r <= 32 ? 40 : 20;
    }else if (e == E_RETURN){
        power = 10 * 70 / 25;                           //  STANDARD_FRIENDSHIP, as it is received
    }else if (e == E_FRUSTRATION){
        power = 10 * (255 - 70) / 25;
    }else if (e == E_LOW_KICK){
        const int w = d.species->weight;
        power = w < 100 ? 20 : w < 250 ? 40 : w < 500 ? 60 : w < 1000 ? 80 : w < 2000 ? 100 : 120;
    }else if (e == E_MAGNITUDE){
        const int r = rng.randrange(100);
        power = r < 5 ? 10 : r < 15 ? 30 : r < 35 ? 50 : r < 65 ? 70 : r < 85 ? 90 : r < 95 ? 110 : 150;
    }else if (e == E_ROLLOUT){
        if (a.v.rollout == 0) a.v.rollout = 5;
        a.v.rollout--;
        for (int i = 1; i < 5 - a.v.rollout; i++) power *= 2;
        if (a.v.curled) power *= 2;
    }else if (e == E_FURY_CUTTER){
        a.v.fury_cutter = std::min(5, a.v.fury_cutter + 1);
        for (int i = 1; i < a.v.fury_cutter; i++) power *= 2;
    }else if (e == E_ERUPTION){
        power = std::max(1, power * a.hp / a.max_hp());
    }
    int times = 1;                                      //  gBattleScripting.dmgMultiplier
    if (e == E_FACADE && (a.status == Status::PSN || a.status == Status::TOX || a.status == Status::BRN || a.status == Status::PAR)) times = 2;
    if (e == E_REVENGE && a.v.physical_taken + a.v.special_taken > 0) times = 2;

    if (e == E_BRICK_BREAK){
        Side& s = side[&d == &lead ? 0 : 1];
        s.reflect = s.light_screen = 0;
    }
    int count = 1;
    if (e == E_MULTI_HIT){
        count = rng.randrange(4);
        count = count > 1 ? rng.randrange(4) + 2 : count + 2;
    }else if (e == E_DOUBLE_HIT || e == E_TWINEEDLE){
        count = 2;
    }else if (e == E_TRIPLE_KICK){
        count = 3;
    }
    const bool high = e == E_HIGH_CRITICAL || e == E_BLAZE_KICK || e == E_POISON_TAIL || e == E_SKY_ATTACK || e == E_RAZOR_WIND;
    int total = 0;
    for (int k = 0; k < count && d.hp > 0 && a.hp > 0; k++){
        const int stage = std::min(4, (a.v.focus_energy ? 2 : 0) + (high ? 1 : 0));
        const bool crit = d.ability != A_SHELL_ARMOR && d.ability != A_BATTLE_ARMOR && rng.randrange(CRIT[stage]) == 0;
        long long dmg = base_damage(a, d, move, e == E_TRIPLE_KICK ? 10 * (k + 1) : power, type, crit);
        dmg = dmg * (crit ? 2 : 1) * times;
        if (a.v.charged && type == T_ELECTRIC) dmg *= 2;
        if (!struggle) dmg = type_calc((int)dmg, type, a, d, true);
        dmg = std::max<long long>(1, dmg * (100 - rng.randrange(16)) / 100);
        int done = (int)std::min<long long>(dmg, d.hp);
        if (e == E_FALSE_SWIPE) done = std::min(done, d.hp - 1);
        d.hp -= done;
        total += done;
        (physical(type) ? d.v.physical_taken : d.v.special_taken) += done;
        d.v.bide_damage += done;
        if (d.v.rage && d.hp > 0) change_stage(d, S_ATK, 1, false);
        //  Touched (ABILITYEFFECT_ON_DAMAGE).
        if (move.contact && a.hp > 0){
            if (d.ability == A_ROUGH_SKIN) hurt(a, a.max_hp() / 16);
            else if (d.ability == A_STATIC && rng.randrange(3) == 0) give_status(a, Status::PAR, &d);
            else if (d.ability == A_POISON_POINT && rng.randrange(3) == 0) give_status(a, Status::PSN, &d);
            else if (d.ability == A_FLAME_BODY && rng.randrange(3) == 0) give_status(a, Status::BRN, &d);
            else if (d.ability == A_EFFECT_SPORE && rng.randrange(10) == 0){
                const int r = rng.randrange(3);
                give_status(a, r == 0 ? Status::SLP : r == 1 ? Status::PSN : Status::PAR, &d);
            }else if (d.ability == A_CUTE_CHARM && d.hp > 0 && rng.randrange(3) == 0
                && a.gender != 2 && d.gender != 2 && a.gender != d.gender && a.ability != A_OBLIVIOUS) a.v.infatuated = true;
        }
    }
    d.v.last_landed = &move;
    if (d.status == Status::FRZ && type == T_FIRE && d.hp > 0) d.status = Status::NONE;

    if (e == E_ABSORB || e == E_DREAM_EATER){
        if (d.ability == A_LIQUID_OOZE) hurt(a, total / 2);
        else a.hp = std::min(a.max_hp(), a.hp + std::max(1, total / 2));
    }
    if (e == E_RECOIL && (struggle || a.ability != A_ROCK_HEAD)) hurt(a, total / 4);
    if (e == E_DOUBLE_EDGE && a.ability != A_ROCK_HEAD) hurt(a, total / 3);
    if (e == E_EXPLOSION) a.hp = 0;
    if (e == E_RECHARGE) a.v.recharge = true;
    if (e == E_TRAP && d.hp > 0 && !d.v.trapped) d.v.trapped = rng.randint(3, 6);
    if (e == E_RAPID_SPIN){
        a.v.trapped = 0;
        a.v.seeded = false;
    }
    if (e == E_UPROAR && a.v.uproar == 0){
        a.v.uproar = rng.randint(2, 5);
        for (Mon* m : {&a, &d}){
            if (m->status == Status::SLP && m->ability != A_SOUNDPROOF) m->status = Status::NONE;
        }
    }
    if (e == E_RAMPAGE && a.v.thrash == 0) a.v.thrash = rng.randint(2, 3);
    if (e == E_OVERHEAT) change_stage(a, S_SPA, -2, false);
    if (e == E_SUPERPOWER){
        change_stage(a, S_ATK, -1, false);
        change_stage(a, S_DF, -1, false);
    }
    const int chance = a.ability == A_SERENE_GRACE ? move.chance * 2 : move.chance;
    if (e == E_ATTACK_UP_HIT && happens(chance)) change_stage(a, S_ATK, 1, false);
    if (e == E_DEFENSE_UP_HIT && happens(chance)) change_stage(a, S_DF, 1, false);
    if (e == E_ALL_STATS_UP_HIT && happens(chance)){
        for (int s : {S_ATK, S_DF, S_SPE, S_SPA, S_SPD}) change_stage(a, s, 1, false);
    }
    if (d.hp <= 0) return;
    if (e == E_TRI_ATTACK && d.ability != A_SHIELD_DUST && happens(chance)){
        const int r = rng.randrange(3);
        give_status(d, r == 0 ? Status::BRN : r == 1 ? Status::FRZ : Status::PAR, &a);
    }
    const HitEffect* he = hit_effect(e);
    if (he != nullptr && happens(chance ? chance : e == E_FAKE_OUT ? 100 : 0)){
        if (he->kind == 'd'){
            change_stage(d, he->stage, he->n, true);
        }else if (d.ability == A_SHIELD_DUST){
            //  SetMoveEffect(): no status, confusion or flinch.
        }else if (he->kind == 's'){
            give_status(d, he->status, &a);
        }else if (he->kind == 'c'){
            confuse(d);
        }else if (first && d.ability != A_INNER_FOCUS){
            d.v.flinch = true;
        }
    }
}

namespace{
struct Raise{ bool other; int stage; int n; };
const std::vector<Raise>* raises(int effect){
    static const std::unordered_map<int, std::vector<Raise>> table = []{
        std::unordered_map<int, std::vector<Raise>> out;
        const std::pair<const char*, int> stats[] = {
            {"ATTACK", S_ATK}, {"DEFENSE", S_DF}, {"SPEED", S_SPE}, {"SPECIAL_ATTACK", S_SPA},
            {"SPECIAL_DEFENSE", S_SPD}, {"ACCURACY", S_ACC}, {"EVASION", S_EVA},
        };
        for (const auto& s : stats){
            const std::string base = std::string("EFFECT_") + s.first;
            out[sym(base + "_UP")] = {{false, s.second, 1}};
            out[sym(base + "_UP_2")] = {{false, s.second, 2}};
            out[sym(base + "_DOWN")] = {{true, s.second, -1}};
            out[sym(base + "_DOWN_2")] = {{true, s.second, -2}};
        }
        out[E_DEFENSE_CURL] = {{false, S_DF, 1}};
        out[E_MINIMIZE] = {{false, S_EVA, 1}};
        out[E_BULK_UP] = {{false, S_ATK, 1}, {false, S_DF, 1}};
        out[E_CALM_MIND] = {{false, S_SPA, 1}, {false, S_SPD, 1}};
        out[E_COSMIC_POWER] = {{false, S_DF, 1}, {false, S_SPD, 1}};
        out[E_DRAGON_DANCE] = {{false, S_ATK, 1}, {false, S_SPE, 1}};
        out[E_CURSE] = {{false, S_ATK, 1}, {false, S_DF, 1}, {false, S_SPE, -1}};      //  not a GHOST
        out[E_TICKLE] = {{true, S_ATK, -1}, {true, S_DF, -1}};
        return out;
    }();
    auto it = table.find(effect);
    return it == table.end() ? nullptr : &it->second;
}
}

void Battle::status_move(Mon& a, Mon& d, const MoveData& move, bool first){
    const int e = move.effect;
    const int mine = &a == &lead ? 0 : 1;
    auto lands = [&]{
        //  JumpIfMoveFailed(): FLASH FIRE takes WILL-O-WISP, too.
        return !(d.v.protect && move.protect) && hits(a, d, move);
    };
    if (const std::vector<Raise>* list = raises(e)){
        if (e == E_DEFENSE_CURL) a.v.curled = true;
        if ((*list)[0].other && !lands()) return;
        for (const Raise& r : *list) change_stage(r.other ? d : a, r.stage, r.n, r.other);
        return;
    }
    if (e == E_SLEEP){ if (lands()) give_status(d, Status::SLP, &a); return; }
    if (e == E_POISON){ if (lands()) give_status(d, Status::PSN, &a); return; }
    if (e == E_TOXIC){ if (lands()) give_status(d, Status::TOX, &a); return; }
    if (e == E_WILL_O_WISP){ if (lands()) give_status(d, Status::BRN, &a); return; }
    if (e == E_PARALYZE){
        int flags = 0;
        type_calc(10, move.type, a, d, true, &flags);
        if (!(flags & NO_EFFECT) && lands()) give_status(d, Status::PAR, &a);
        return;
    }
    if (e == E_CONFUSE || e == E_TEETER_DANCE || e == E_SWAGGER || e == E_FLATTER){
        if (e == E_CONFUSE && side[1 - mine].safeguard) return;
        if (!lands()) return;
        if (e == E_SWAGGER) change_stage(d, S_ATK, 2, false);
        if (e == E_FLATTER) change_stage(d, S_SPA, 1, false);
        if (!side[1 - mine].safeguard) confuse(d);
        return;
    }
    if (e == E_YAWN){
        if (lands() && d.status == Status::NONE && !d.v.yawn && !side[1 - mine].safeguard
            && d.ability != A_VITAL_SPIRIT && d.ability != A_INSOMNIA) d.v.yawn = 2;
        return;
    }
    if (e == E_ATTRACT){
        if (lands() && !d.v.infatuated && d.ability != A_OBLIVIOUS && a.gender != 2 && d.gender != 2 && a.gender != d.gender){
            d.v.infatuated = true;
        }
        return;
    }
    if (e == E_ENCORE){
        if (!lands() || d.v.encored != nullptr) return;
        const int slot = d.slot_of(d.v.last_move);
        if (slot < 0 || d.pp[(size_t)slot] == 0) return;
        d.v.encored = d.v.last_move;
        d.v.encore = rng.randint(3, 6);
        return;
    }
    if (e == E_LEECH_SEED){ if (!d.has_type(T_GRASS) && lands()) d.v.seeded = true; return; }
    if (e == E_REFLECT){ if (!side[mine].reflect) side[mine].reflect = 5; return; }
    if (e == E_LIGHT_SCREEN){ if (!side[mine].light_screen) side[mine].light_screen = 5; return; }
    if (e == E_SAFEGUARD){ if (!side[mine].safeguard) side[mine].safeguard = 5; return; }
    if (e == E_MIST){ if (!side[mine].mist) side[mine].mist = 5; return; }
    if (e == E_FOCUS_ENERGY){ a.v.focus_energy = true; return; }
    if (e == E_PROTECT){
        //  Fails when it moves last; half as likely each time in a row.
        if (first && rng.randrange(1 << std::min(3, a.v.protect_uses)) == 0){
            a.v.protect = true;
            a.v.protect_uses++;
        }else{
            a.v.protect_uses = 0;
        }
        return;
    }
    if (e == E_SUNNY_DAY || e == E_RAIN_DANCE || e == E_SANDSTORM || e == E_HAIL){
        const int w = e == E_SUNNY_DAY ? W_SUN : e == E_RAIN_DANCE ? W_RAIN : e == E_SANDSTORM ? W_SAND : W_HAIL;
        if (weather != w){
            weather = w;
            weather_turns = 5;
        }
        return;
    }
    if (e == E_RESTORE_HP || e == E_SOFTBOILED){ a.hp = std::min(a.max_hp(), a.hp + a.max_hp() / 2); return; }
    if (e == E_MORNING_SUN || e == E_SYNTHESIS || e == E_MOONLIGHT){
        const int part = weather == 0 ? a.max_hp() / 2 : weather == W_SUN ? 20 * a.max_hp() / 30 : a.max_hp() / 4;
        a.hp = std::min(a.max_hp(), a.hp + part);
        return;
    }
    if (e == E_REST){
        if (a.hp < a.max_hp() && a.ability != A_VITAL_SPIRIT && a.ability != A_INSOMNIA){
            a.hp = a.max_hp();
            a.status = Status::SLP;
            a.sleep = 3;
        }
        return;
    }
    if (e == E_REFRESH){
        if (a.status == Status::PSN || a.status == Status::TOX || a.status == Status::BRN || a.status == Status::PAR) a.status = Status::NONE;
        return;
    }
    if (e == E_HAZE){ a.v.stage.fill(6); d.v.stage.fill(6); return; }
    if (e == E_PSYCH_UP){ a.v.stage = d.v.stage; return; }
    if (e == E_BELLY_DRUM){
        if (a.hp > a.max_hp() / 2 && a.v.stage[S_ATK] < 12){
            a.hp -= a.max_hp() / 2;
            a.v.stage[S_ATK] = 12;
        }
        return;
    }
    if (e == E_CHARGE){ a.v.charged = 2; return; }
    if (e == E_MUD_SPORT){ a.v.mud_sport = true; return; }
    if (e == E_WATER_SPORT){ a.v.water_sport = true; return; }
    if (e == E_FORESIGHT){ if (lands()) d.v.foresight = true; return; }
    //  Anything else (SPLASH, BLOCK, ROAR against the last Pokemon,
    //  HELPING HAND, TELEPORT...) does nothing here.
}


//  -------------------------------------------------------------- end of turn

//  DoBattlerEndTurnEffects()
void Battle::end_turn(Mon& m, Mon& other){
    if (m.hp > 0){
        if (m.ability == A_SHED_SKIN && m.status != Status::NONE && rng.randrange(3) == 0) m.status = Status::NONE;
        if (m.ability == A_SPEED_BOOST && m.v.first_turn != 2) change_stage(m, S_SPE, 1, false);
        if (m.ability == A_RAIN_DISH && weather == W_RAIN) m.hp = std::min(m.max_hp(), m.hp + std::max(1, m.max_hp() / 16));
    }
    if (m.ability == A_TRUANT) m.v.truant ^= 1;
    if (m.hp <= 0) return;
    if ((m.item == I_ORAN || m.item == I_SITRUS) && m.hp <= m.max_hp() / 2){
        m.hp = std::min(m.max_hp(), m.hp + (m.item == I_ORAN ? 10 : 30));
        m.item = 0;
    }
    if (m.v.seeded && other.hp > 0){
        const int before = m.hp;
        hurt(m, m.max_hp() / 8);
        if (m.ability == A_LIQUID_OOZE) hurt(other, before - m.hp);
        else other.hp = std::min(other.max_hp(), other.hp + (before - m.hp));
    }
    if (m.hp > 0 && (m.status == Status::PSN || m.status == Status::BRN)) hurt(m, m.max_hp() / 8);
    if (m.hp > 0 && m.status == Status::TOX){
        m.toxic = std::min(15, m.toxic + 1);
        hurt(m, std::max(1, m.max_hp() / 16) * m.toxic);
    }
    if (m.hp > 0 && m.v.trapped){
        if (--m.v.trapped) hurt(m, m.max_hp() / 16);
    }
    if (m.v.uproar) m.v.uproar--;
    if (m.v.thrash && --m.v.thrash == 0) confuse(m);
    if (m.v.encored != nullptr){
        const int slot = m.slot_of(m.v.encored);
        if (--m.v.encore <= 0 || slot < 0 || m.pp[(size_t)slot] == 0){
            m.v.encored = nullptr;
            m.v.encore = 0;
        }
    }
    if (m.v.charged) m.v.charged--;
    if (m.v.yawn && --m.v.yawn == 0 && m.hp > 0) give_status(m, Status::SLP, &m);
}

bool Battle::faints(){
    if (foe().hp > 0) return true;
    if (lead.hp > 0) reward(world, lead, policy.starter, foe(), trainer != nullptr);
    if (usable_foes() == 0) return false;
    send_out(suitable_foe(), false);
    return true;
}

Result Battle::run(){
    Result out;
    lead.v = Volatile();
    lead.v.first_turn = 1;
    lead.v.truant = 0;
    send_out(0, true);
    while (turn < 500){
        Mon* f = &foe();
        lead.v.flinch = f->v.flinch = false;
        lead.v.moved = f->v.moved = false;
        lead.v.protect = f->v.protect = false;
        lead.v.physical_taken = lead.v.special_taken = 0;
        f->v.physical_taken = f->v.special_taken = 0;

        //  What both do. The game asks the player first.
        bool potion = m_potions > 0 && lead.v.locked() == nullptr && lead.hp * 3 < lead.max_hp();
        const bool x_item = !potion && m_x_used < policy.x_items.size() && lead.v.locked() == nullptr && lead.hp * 2 > lead.max_hp();
        const MoveData* mine = potion || x_item ? nullptr : lead_move();
        const MoveData* theirs = f->v.locked();
        int to = -1, item = 0;
        if (theirs == nullptr && !f->v.recharge){
            if (trainer != nullptr && foe_switch(to)){
                //  a switch
            }else if (trainer != nullptr && (item = foe_item()) != 0){
                to = -1;
            }else if (f->v.encored != nullptr){
                theirs = f->v.encored;
            }else{
                theirs = trainer != nullptr ? ai_move(*this) : wild_move();
            }
        }else if (theirs == nullptr){
            theirs = world.move_of(M_STRUGGLE);              //  recharging: does nothing
        }

        //  Items and switches come before the moves.
        if (potion){
            m_potions--;
            out.potions_used++;
            lead.hp = std::min(lead.max_hp(), lead.hp + policy.potion_heals);
            if (log != nullptr) note("the player uses a potion");
        }
        if (x_item){
            change_stage(lead, policy.x_items[m_x_used++], 1, false);
            if (log != nullptr) note("the player uses an X item");
        }
        if (to >= 0){
            send_out(to, false);
            f = &foe();
            theirs = nullptr;
        }
        if (item){
            use_item(item);
            if (log != nullptr) note(("the trainer uses " + sym_name(item)).c_str());
            theirs = nullptr;
        }
        bool lead_first = true;
        if (mine != nullptr && theirs != nullptr){
            if (mine->priority != theirs->priority){
                lead_first = mine->priority > theirs->priority;
            }else{
                const int l = speed(lead, true), s = speed(*f, false);
                lead_first = l > s || (l == s && rng.randrange(2) == 0);
            }
        }
        bool over = false;
        for (int k = 0; k < 2 && !over; k++){
            const bool player = (k == 0) == lead_first;
            const MoveData* m = player ? mine : theirs;
            if (m == nullptr || lead.hp <= 0 || f->hp <= 0) continue;
            const bool first = k == 0 && (player ? theirs : mine) != nullptr;
            if (player) act(lead, *f, m, first);
            else act(*f, lead, m, first);
            if (f->hp <= 0){
                //  The next one comes at once, and does not act in this turn.
                over = !faints();
                f = &foe();
                break;
            }
        }
        if (lead.hp <= 0) break;                    //  (also with the foe: a loss)
        if (over){
            out.won = true;
            break;
        }
        //  DoFieldEndTurnEffects(), then the faster one first.
        for (Side& s : side){
            for (int* t : {&s.reflect, &s.light_screen, &s.safeguard, &s.mist}) if (*t) --*t;
        }
        if (weather && --weather_turns <= 0) weather = 0;
        if (weather == W_SAND || weather == W_HAIL){
            for (Mon* m : {&lead, f}){
                const bool safe = weather == W_HAIL ? m->has_type(T_ICE)
                    : m->has_type(T_ROCK) || m->has_type(T_GROUND) || m->has_type(T_STEEL) || m->ability == A_SAND_VEIL;
                if (!safe && !m->v.away && m->hp > 0) hurt(*m, m->max_hp() / 16);
            }
        }
        const bool lead_faster = speed(lead, true) >= speed(*f, false);
        end_turn(lead_faster ? lead : *f, lead_faster ? *f : lead);
        end_turn(lead_faster ? *f : lead, lead_faster ? lead : *f);
        if (lead.v.first_turn) lead.v.first_turn--;
        if (f->v.first_turn) f->v.first_turn--;
        if (lead.hp <= 0) break;
        if (f->hp <= 0 && !faints()){
            out.won = true;
            break;
        }
        turn++;
    }
    out.turns = turn + 1;
    lead.v = Volatile();
    return out;
}


}
}
}
}
