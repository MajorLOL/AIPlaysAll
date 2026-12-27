/*  Max Lair AI Tests
 *
 *  AIPlaysAll: tests of the field, the lives and the choice of a move. The last ones
 *  play whole battles in a model of the game (not the game itself) and count how
 *  many of them are won with the choices from before and with those of now.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <random>
#include <stdexcept>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Battle.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Matchup.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Pokemon.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_FieldTracker.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_State.h"
#include "PokemonSwSh_MaxLair_AI.h"
#include "PokemonSwSh_MaxLair_AI_MaxMoveEffect.h"
#include "PokemonSwSh_MaxLair_AI_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{
namespace{


using papkmnlib::Field;
using papkmnlib::MoveCategory;
using papkmnlib::Terrain;
using papkmnlib::Type;
using papkmnlib::Weather;
using Mon = papkmnlib::Pokemon;
using Player = FieldTracker::Player;


class Test_MaxLairAI : public UnitTest{
public:
    Test_MaxLairAI(std::string name, std::function<std::string()> function)
        : UnitTest("PokemonSwSh::MaxLairAI - " + name)
        , m_function(std::move(function))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error = m_function();
        return error.empty() ? UnitTestResult(true) : UnitTestResult(std::move(error));
    }
private:
    std::function<std::string()> m_function;
};


const Mon& mon(const char* slug){
    return papkmnlib::get_pokemon(slug);
}


class NoLogger final : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string&, Color, LogLevel) override{}
};



//
//  The field
//

std::string check_field(const FieldTracker& tracker, const std::string& opponent, Weather weather, Terrain terrain, const char* when){
    Field field = tracker.field(opponent);
    if (field.weather() == weather && field.terrain() == terrain){
        return "";
    }
    return std::string(when) + ": " + tracker.dump();
}

std::string test_field_abilities(){
    std::string error;

    //  The slowest one has the last word: Politoed (70), Torkoal (20).
    {
        FieldTracker tracker;
        Player players[4]{{"politoed"}, {"torkoal"}, {"pincurchin"}, {"ivysaur"}};
        tracker.start_turn({"zekrom"}, players);
        error = check_field(tracker, "zekrom", Weather::SUN, Terrain::ELECTRIC, "Torkoal is slower");
        if (!error.empty()){ return error; }

        //  They last 5 turns.
        for (int c = 0; c < 4; c++){
            tracker.start_turn({"zekrom"}, players);
        }
        error = check_field(tracker, "zekrom", Weather::SUN, Terrain::ELECTRIC, "Turn 5");
        if (!error.empty()){ return error; }
        tracker.start_turn({"zekrom"}, players);
        error = check_field(tracker, "zekrom", Weather::CLEAR, Terrain::NONE, "Turn 6");
        if (!error.empty()){ return error; }

        //  Politoed faints and comes back.
        players[0].dead = true;
        tracker.start_turn({"zekrom"}, players);
        error = check_field(tracker, "zekrom", Weather::CLEAR, Terrain::NONE, "Politoed is gone");
        if (!error.empty()){ return error; }
        players[0].dead = false;
        tracker.start_turn({"zekrom"}, players);
        error = check_field(tracker, "zekrom", Weather::RAIN, Terrain::NONE, "Politoed is back");
        if (!error.empty()){ return error; }
    }
    //  Nobody knows who this is. So use what is known of the opponent, as before.
    {
        FieldTracker tracker;
        Player players[4];
        tracker.start_turn({}, players);
        error = check_field(tracker, "palkia", Weather::RAIN, Terrain::NONE, "Usual field of Palkia");
        if (!error.empty()){ return error; }
        error = check_field(tracker, "zekrom", Weather::CLEAR, Terrain::NONE, "Nothing known");
        if (!error.empty()){ return error; }
    }
    //  Altaria: Cloud Nine
    {
        FieldTracker tracker;
        Player players[4]{{"altaria"}, {"torkoal"}, {}, {}};
        tracker.start_turn({"kyogre"}, players);
        error = check_field(tracker, "kyogre", Weather::CLEAR, Terrain::ELECTRIC, "Cloud Nine");
        if (!error.empty()){ return error; }
        players[0].dead = true;
        tracker.start_turn({"kyogre"}, players);
        error = check_field(tracker, "kyogre", Weather::SUN, Terrain::ELECTRIC, "Altaria is gone");
        if (!error.empty()){ return error; }
    }
    return "";
}
std::string test_field_max_moves(){
    std::string error;
    FieldTracker tracker;
    Player players[4]{{"ivysaur"}, {"raichu"}, {}, {}};

    //  A Max Move can't be there before the first turn.
    players[0].max_move = Type::fire;
    tracker.start_turn({"zekrom"}, players);
    error = check_field(tracker, "zekrom", Weather::CLEAR, Terrain::NONE, "Turn 1");
    if (!error.empty()){ return error; }

    players[0].max_move = Type::grass;
    players[1].max_move = Type::water;
    tracker.start_turn({"zekrom"}, players);
    error = check_field(tracker, "zekrom", Weather::RAIN, Terrain::GRASSY, "Max Overgrowth and Max Geyser");
    if (!error.empty()){ return error; }

    //  This one may not have had its turn.
    players[1].max_move = Type::electric;
    players[1].dead = true;
    tracker.start_turn({"zekrom"}, players);
    error = check_field(tracker, "zekrom", Weather::RAIN, Terrain::GRASSY, "Raichu fainted");
    if (!error.empty()){ return error; }

    //  The turn of the move is the first one. So 4 are left after it.
    players[0].max_move = Type::none;
    tracker.start_turn({"zekrom"}, players);
    tracker.start_turn({"zekrom"}, players);
    error = check_field(tracker, "zekrom", Weather::RAIN, Terrain::GRASSY, "4th turn after it");
    if (!error.empty()){ return error; }
    tracker.start_turn({"zekrom"}, players);
    return check_field(tracker, "zekrom", Weather::CLEAR, Terrain::NONE, "5th turn after it");
}



//
//  Damage
//

size_t find_move(const Mon& pokemon, const std::string& move){
    for (size_t c = 0; c < pokemon.num_moves(); c++){
        if (pokemon.move(c).name() == move){
            return c;
        }
    }
    throw std::runtime_error(pokemon.name() + " doesn't have " + move);
}
std::string check_ratio(const Mon& attacker, const Mon& defender, const std::string& move, const Field& field, double expected){
    size_t index = find_move(attacker, move);
    double ratio = damage_score(attacker, defender, index, field) / damage_score(attacker, defender, index, Field());
    return std::abs(ratio - expected) < 0.05
        ? ""
        : attacker.name() + " with " + move + ": " + std::to_string(ratio) + " instead of " + std::to_string(expected);
}
std::string test_damage(){
    const Mon& mewtwo = mon("mewtwo");
    Mon pokemon = mon("vaporeon");
    const Field rain(Weather::RAIN, Terrain::NONE);
    const Field hail(Weather::HAIL, Terrain::NONE);

    //  Weather Ball: 2x power, 1.5x of its own type, 1.5x of the rain.
    std::string error = check_ratio(pokemon, mewtwo, "weather-ball", rain, 4.5);
    if (!error.empty()){ return error; }
    error = check_ratio(pokemon, mewtwo, "weather-ball", hail, 2.0);
    if (!error.empty()){ return error; }

    //  The Max Move only takes the type.
    size_t index = find_move(pokemon, "weather-ball");
    if (max_move_type(pokemon, index, Field()) != Type::normal){ return "Max Strike"; }
    if (max_move_type(pokemon, index, rain) != Type::water){ return "Max Geyser"; }
    pokemon.set_is_dynamax(true);
    error = check_ratio(pokemon, mewtwo, "weather-ball", rain, 2.25);
    if (!error.empty()){ return error; }

    //  Terrain Pulse: 2x power, 1.3x of the terrain.
    pokemon = mon("exploud");
    error = check_ratio(pokemon, mewtwo, "terrain-pulse", Field(Weather::CLEAR, Terrain::ELECTRIC), 2.6 / 1.5);
    if (!error.empty()){ return error; }

    //  Refrigerate makes normal moves ice: 4x on Rayquaza, and hail as a Max Move.
    pokemon = mon("aurorus");
    index = find_move(pokemon, "body-slam");
    if (max_move_type(pokemon, index, Field()) != Type::ice){ return "Max Hailstorm"; }
    double on_dragon = damage_score(pokemon, mon("rayquaza"), index, Field());
    double on_steel = damage_score(pokemon, mon("dialga"), index, Field());
    if (on_dragon < 3 * on_steel){ return "Refrigerate does nothing"; }

    index = find_move(pokemon, "thunder-wave");
    return max_move_type(pokemon, index, Field()) == Type::none ? "" : "Max Guard has a type";
}
std::string test_max_move_effect(){
    const Mon& boss = mon("zekrom");
    const Mon& water = mon("vaporeon");
    const Mon& fire = mon("torkoal");
    const Mon& cloud_nine = mon("altaria");

    if (max_move_effect_value(boss, {&water, &water}, Type::none, Field()) != 0){ return "Max Guard"; }
    if (max_move_effect_value(boss, {}, Type::fire, Field()) != 0){ return "Nobody is left"; }
    if (max_move_effect_value(boss, {&water, &water}, Type::water, Field()) <= 0){ return "Rain for water types"; }
    if (max_move_effect_value(boss, {&fire, &fire}, Type::water, Field()) >= 0){ return "Rain for fire types"; }
    if (max_move_effect_value(boss, {&water, &cloud_nine}, Type::water, Field()) != 0){ return "Cloud Nine"; }
    if (max_move_effect_value(boss, {&water}, Type::water, Field(Weather::RAIN, Terrain::NONE)) != 0){ return "It rains already"; }
    //  Zekrom does physical and special damage. So both of these help.
    if (max_move_effect_value(boss, {&water}, Type::steel, Field()) <= 0){ return "Max Steelspike"; }
    if (max_move_effect_value(boss, {&water}, Type::ground, Field()) <= 0){ return "Max Quake"; }
    return "";
}



//
//  Lives and health
//

std::string test_lives(){
    GlobalState state;
    if (state.lives_left != -1){ return "Lives are known at the start"; }
    auto count = [&](int dead0, int dead1){
        state.players[0].health = Health{dead0 ? 0. : 1., (int8_t)dead0};
        state.players[1].health = Health{dead1 ? 0. : 1., (int8_t)dead1};
        state.update_lives();
        return (int)state.lives_left;
    };
    if (count(0, 0) != 4){ return "Nobody fainted"; }
    if (count(1, 0) != 3){ return "First one"; }
    if (count(1, 0) != 3){ return "Counted twice"; }
    if (count(0, 1) != 2){ return "Second one"; }
    state.clear_battle_state();
    if (count(0, 0) != 2){ return "Next battle"; }
    if (count(1, 1) != 1){ return "Two at once"; }
    return "";
}
//  With fewer lives left, a Pokemon that is nearly out is worth less.
std::string test_swap(){
    NoLogger logger;
    std::map<int8_t, size_t> swaps;
    for (int8_t lives : {(int8_t)-1, (int8_t)4, (int8_t)2, (int8_t)1}){
        for (const auto& boss : papkmnlib::all_boss_pokemon()){
            GlobalState state;
            state.boss = boss.first;
            state.wins = 1;
            state.lives_left = lives;
            state.players[0].console_id = 0;
            state.players[0].pokemon = "vaporeon";
            state.players[0].health = Health{0.2, 0};
            state.players[1].pokemon = "raichu";
            state.players[2].pokemon = "ivysaur";
            state.players[3].pokemon = "pelipper";
            const std::string options[2]{"vaporeon", "exploud"};
            swaps[lives] += should_swap_with_newly_caught(logger, state, 0, options);
        }
    }
    if (swaps[-1] != swaps[4]){ return "Unknown lives aren't the same as 4"; }
    if (swaps[1] != swaps[2]){ return "1 life isn't the same as 2"; }
    if (swaps[4] >= swaps[2]){
        return "Swaps with 4 lives: " + std::to_string(swaps[4]) + ", with 2 lives: " + std::to_string(swaps[2]);
    }
    return "";
}
std::string test_unknown_health(){
    NoLogger logger;
    GlobalState state;
    state.opponent = {"zekrom"};
    state.players[0].console_id = 0;
    state.players[0].pokemon = "vaporeon";
    state.players[0].can_dmax = true;
    //  Nothing else was read. It must still pick something that does damage.
    std::pair<uint8_t, bool> move = select_move(logger, state, 0);
    if (!move.second){ return "Does not dynamax"; }
    if (get_max_move_type(state, 0, move.first) == Type::none){ return "Picks a Max Guard"; }
    if (get_max_move_type(GlobalState(), 0, 0) != Type::none){ return "Type of an unknown move"; }
    return "";
}



//
//  A model of a battle
//
//  This is not the game. What is known is in here: the damage, the weather and the
//  terrain, the stats that Max Moves change, 3 turns of Dynamax that go to one player
//  after the other, the shield, 10 turns, and a player that faints comes back after a
//  turn with full health. What isn't known is a setting: how much health the opponent
//  has and how often it moves.
//

struct ModelSettings{
    size_t consoles;
    double opponent_health;     //  Times its normal health.
    size_t opponent_moves;      //  In a turn.
};

enum Stat{ ATTACK, DEFENSE, SPECIAL_ATTACK, SPECIAL_DEFENSE, SPEED, STATS };

struct Fighter{
    const Mon* pokemon = nullptr;
    double health = 0;
    int turns_out = 0;
    int stages[STATS] = {0, 0, 0, 0, 0};

    double ratio(Stat stat) const{
        int stage = stages[stat];
        return stage >= 0 ? (2. + stage) / 2 : 2. / (2 - stage);
    }
    void add_stage(Stat stat, int stage){
        stages[stat] = std::min(std::max(stages[stat] + stage, -6), 6);
    }
};

class BattleModel{
public:
    using Policy = std::function<std::pair<uint8_t, bool>(const GlobalState& state, size_t player_index)>;

    BattleModel(const ModelSettings& settings, uint32_t seed);

    //  Returns true if the battle is won.
    bool run(const Policy& policy);

private:
    double random(){ return (double)m_random() / 4294967296.; }
    const Mon* pick(const std::map<std::string, Mon>& list);
    Field field() const;
    void set_field(Type max_move);
    void enter(const Mon& pokemon);
    void change_stats(Type max_move, bool from_players);
    //  These return true if the battle is over.
    bool player_moves(size_t player, uint8_t slot, bool max_move, double luck);
    bool opponent_moves(double which, double max_move, double target, double luck);

private:
    const ModelSettings m_settings;
    std::mt19937 m_random;
    Fighter m_players[4];
    Fighter m_opponent;
    int m_lives = 3;
    int m_shield = 0;
    bool m_had_shield = false;
    bool m_dynamax_used = false;
    size_t m_dynamax_offer;
    Weather m_weather = Weather::CLEAR;
    Terrain m_terrain = Terrain::NONE;
    int m_weather_turns = 0;
    int m_terrain_turns = 0;
    GlobalState m_state;    //  What the program knows.
};

BattleModel::BattleModel(const ModelSettings& settings, uint32_t seed)
    : m_settings(settings)
    , m_random(seed)
{
    m_opponent.pokemon = pick(papkmnlib::all_boss_pokemon());
    m_opponent.health = m_opponent.pokemon->max_hp() * settings.opponent_health;
    m_state.opponent = {m_opponent.pokemon->name()};
    for (size_t c = 0; c < 4; c++){
        do{
            m_players[c].pokemon = pick(papkmnlib::all_rental_pokemon());
        }while (m_players[c].pokemon->name() == "ditto");
        m_players[c].health = m_players[c].pokemon->max_hp();
        PlayerState& player = m_state.players[c];
        player.pokemon = m_players[c].pokemon->name();
        player.console_id = c < settings.consoles ? (int8_t)c : (int8_t)-1;
        player.dmax_turns_left = 0;
        for (size_t i = 0; i < 4; i++){
            player.pp[i] = (int8_t)m_players[c].pokemon->pp(i);
        }
    }
    m_dynamax_offer = m_random() % 4;
}
const Mon* BattleModel::pick(const std::map<std::string, Mon>& list){
    auto iter = list.begin();
    std::advance(iter, m_random() % list.size());
    return &iter->second;
}
Field BattleModel::field() const{
    bool works = !stops_weather(*m_opponent.pokemon);
    for (const Fighter& player : m_players){
        works &= player.turns_out > 0 || !stops_weather(*player.pokemon);
    }
    return Field(works ? m_weather : Weather::CLEAR, m_terrain);
}
void BattleModel::set_field(Type max_move){
    Weather weather = max_move_weather(max_move);
    if (weather != Weather::CLEAR && weather != m_weather){
        m_weather = weather;
        m_weather_turns = 5;
    }
    Terrain terrain = max_move_terrain(max_move);
    if (terrain != Terrain::NONE && terrain != m_terrain){
        m_terrain = terrain;
        m_terrain_turns = 5;
    }
}
void BattleModel::enter(const Mon& pokemon){
    static const std::map<std::string, Type> ABILITIES{
        {"drought", Type::fire}, {"drizzle", Type::water},
        {"electric-surge", Type::electric}, {"grassy-surge", Type::grass},
        {"misty-surge", Type::fairy}, {"psychic-surge", Type::psychic},
    };
    auto iter = ABILITIES.find(pokemon.ability());
    if (iter != ABILITIES.end()){
        set_field(iter->second);
    }
}
void BattleModel::change_stats(Type max_move, bool from_players){
    auto own_side = [&](Stat stat){
        if (!from_players){
            m_opponent.add_stage(stat, 1);
            return;
        }
        for (Fighter& player : m_players){
            if (player.turns_out == 0){ player.add_stage(stat, 1); }
        }
    };
    auto other_side = [&](Stat stat){
        if (from_players){
            if (m_shield == 0){ m_opponent.add_stage(stat, -1); }
            return;
        }
        for (Fighter& player : m_players){
            if (player.turns_out == 0){ player.add_stage(stat, -1); }
        }
    };
    switch (max_move){
    case Type::fighting:    own_side(ATTACK); break;
    case Type::steel:       own_side(DEFENSE); break;
    case Type::poison:      own_side(SPECIAL_ATTACK); break;
    case Type::ground:      own_side(SPECIAL_DEFENSE); break;
    case Type::flying:      own_side(SPEED); break;
    case Type::dragon:      other_side(ATTACK); break;
    case Type::ghost:       other_side(DEFENSE); break;
    case Type::bug:         other_side(SPECIAL_ATTACK); break;
    case Type::dark:        other_side(SPECIAL_DEFENSE); break;
    case Type::normal:      other_side(SPEED); break;
    default:;
    }
}
bool BattleModel::player_moves(size_t player, uint8_t slot, bool max_move, double luck){
    const Fighter& fighter = m_players[player];
    m_state.players[player].pp[slot]--;
    Mon pokemon = *fighter.pokemon;
    pokemon.set_is_dynamax(max_move);
    const papkmnlib::Move& move = max_move ? pokemon.max_move(slot) : pokemon.move(slot);
    if (move.category() == MoveCategory::STATUS){
        return false;
    }
    bool physical = move.category() == MoveCategory::PHYSICAL;
    Type type = max_move_type(pokemon, slot, field());
    double damage = damage_score(pokemon, *m_opponent.pokemon, slot, field()) * luck;
    damage *= fighter.ratio(physical ? ATTACK : SPECIAL_ATTACK);
    damage /= m_opponent.ratio(physical ? DEFENSE : SPECIAL_DEFENSE);
    if (damage <= 0){
        return false;
    }

    if (m_shield > 0){
        m_opponent.health -= damage * 0.1;
        m_shield -= max_move ? 2 : 1;
        if (m_shield <= 0){
            m_shield = 0;
            m_opponent.add_stage(DEFENSE, -2);
            m_opponent.add_stage(SPECIAL_DEFENSE, -2);
        }
    }else{
        m_opponent.health -= damage;
        if (!m_had_shield && m_opponent.health < 0.5 * m_settings.opponent_health * m_opponent.pokemon->max_hp()){
            m_had_shield = true;
            m_shield = 4;
        }
    }
    if (max_move){
        set_field(type);
        change_stats(type, true);
    }
    return m_opponent.health <= 0;
}
bool BattleModel::opponent_moves(double which, double max_move, double target, double luck){
    std::vector<size_t> targets;
    for (size_t c = 0; c < 4; c++){
        if (m_players[c].turns_out == 0){ targets.emplace_back(c); }
    }
    if (targets.empty()){
        return false;
    }
    Mon pokemon = *m_opponent.pokemon;
    pokemon.set_is_dynamax(max_move < 0.3);
    size_t slot = (size_t)(which * (double)pokemon.num_moves());
    const papkmnlib::Move& move = pokemon.is_dynamax() ? pokemon.max_move(slot) : pokemon.move(slot);
    if (move.category() == MoveCategory::STATUS){
        return false;
    }
    bool physical = move.category() == MoveCategory::PHYSICAL;
    bool spread = !pokemon.is_dynamax() && move.is_spread();
    if (!spread){
        size_t chosen = targets[(size_t)(target * (double)targets.size())];
        targets.clear();
        targets.emplace_back(chosen);
    }
    Type type = max_move_type(pokemon, slot, field());
    for (size_t c : targets){
        Fighter& player = m_players[c];
        double damage = damage_score(pokemon, *player.pokemon, slot, field(), spread) * luck;
        damage *= m_opponent.ratio(physical ? ATTACK : SPECIAL_ATTACK);
        damage /= player.ratio(physical ? DEFENSE : SPECIAL_DEFENSE);
        if (m_state.players[c].dmax_turns_left > 0){
            damage /= 1.5;
        }
        player.health -= damage;
        if (player.health <= 0){
            std::fill_n(player.stages, (size_t)STATS, 0);
            player.turns_out = 2;
            m_state.players[c].dmax_turns_left = 0;
            if (--m_lives == 0){
                return true;
            }
        }
    }
    if (pokemon.is_dynamax()){
        set_field(type);
        change_stats(type, false);
    }
    return false;
}
bool BattleModel::run(const Policy& policy){
    {
        std::multimap<int, const Mon*, std::greater<int>> order;
        order.emplace(m_opponent.pokemon->speed(), m_opponent.pokemon);
        for (const Fighter& player : m_players){
            order.emplace(player.pokemon->speed(), player.pokemon);
        }
        for (const auto& item : order){ enter(*item.second); }
    }

    for (size_t turn = 0; turn < 10; turn++){
        //  Always the same luck, whatever is chosen.
        double luck[8][4];
        for (auto& row : luck){
            for (double& value : row){ value = random(); }
        }

        for (size_t c = 0; c < 4; c++){
            const Fighter& player = m_players[c];
            m_state.players[c].health = Health{player.health / player.pokemon->max_hp(), (int8_t)(player.turns_out > 0)};
            m_state.players[c].can_dmax = !m_dynamax_used && (m_dynamax_offer + turn) % 4 == c;
        }
        m_state.opponent_hp = m_opponent.health / m_opponent.pokemon->max_hp() / m_settings.opponent_health;
        m_state.update_lives();
        m_state.start_turn(m_state.field);

        std::pair<uint8_t, bool> moves[4];
        std::multimap<double, size_t, std::greater<double>> order;
        for (size_t c = 0; c < 4; c++){
            PlayerState& player = m_state.players[c];
            player.last_max_move = Type::none;
            if (m_players[c].turns_out > 0){
                continue;
            }
            moves[c] = c < m_settings.consoles
                ? policy(m_state, c)
                : std::pair<uint8_t, bool>{(uint8_t)(luck[c][1] * 4), player.can_dmax && luck[c][2] < 0.5};
            order.emplace(m_players[c].pokemon->speed() * m_players[c].ratio(SPEED), c);
        }
        for (size_t c = 0; c < 4; c++){
            PlayerState& player = m_state.players[c];
            if (moves[c].second && player.dmax_turns_left == 0){
                player.dmax_turns_left = 3;
                m_dynamax_used = true;
            }
            moves[c].second = player.dmax_turns_left > 0;
            if (moves[c].second && c < m_settings.consoles){
                player.last_max_move = get_max_move_type(m_state, c, moves[c].first);
            }
        }
        for (size_t c = 0; c < m_settings.opponent_moves; c++){
            //  The first one by its speed, the others at the end of the turn.
            order.emplace(c == 0 ? m_opponent.pokemon->speed() * m_opponent.ratio(SPEED) : -(double)c, 4 + c);
        }

        for (const auto& item : order){
            size_t c = item.second;
            double strength = 0.92 + 0.16 * luck[c][0];
            if (c >= 4){
                if (opponent_moves(luck[c][1], luck[c][2], luck[c][3], strength)){ return false; }
            }else if (m_players[c].turns_out == 0){
                if (player_moves(c, moves[c].first, moves[c].second, strength)){ return true; }
            }
        }

        if (m_weather_turns > 0 && --m_weather_turns == 0){ m_weather = Weather::CLEAR; }
        if (m_terrain_turns > 0 && --m_terrain_turns == 0){ m_terrain = Terrain::NONE; }
        for (size_t c = 0; c < 4; c++){
            PlayerState& player = m_state.players[c];
            player.dmax_turns_left = (int8_t)std::max(player.dmax_turns_left - 1, 0);
            if (m_players[c].turns_out > 0 && --m_players[c].turns_out == 0){
                m_players[c].health = m_players[c].pokemon->max_hp();
                enter(*m_players[c].pokemon);
            }
        }
    }
    return false;
}


//  What the program did before: only count the damage, in the usual field.
std::pair<uint8_t, bool> old_policy(const GlobalState& state, size_t player_index){
    const PlayerState& player = state.players[player_index];
    const Mon& opponent = papkmnlib::get_pokemon(*state.opponent.begin());
    Mon pokemon = papkmnlib::get_pokemon(player.pokemon);
    Field field;
    field.set_default_field(opponent.name());
    std::pair<uint8_t, bool> best;
    double best_damage = -1;
    for (bool max_move : {false, true}){
        if (max_move ? !player.can_dmax && player.dmax_turns_left <= 0 : player.dmax_turns_left > 0){
            continue;
        }
        pokemon.set_is_dynamax(max_move);
        for (size_t c = 0; c < 4; c++){
            double damage = damage_score(pokemon, opponent, c, field);
            if (player.pp[c] > 0 && damage > best_damage){
                best_damage = damage;
                best = {(uint8_t)c, max_move};
            }
        }
    }
    return best;
}
std::pair<uint8_t, bool> new_policy(const GlobalState& state, size_t player_index){
    NoLogger logger;
    return select_move(logger, state, player_index);
}

size_t count_wins(const ModelSettings& settings, const BattleModel::Policy& policy, size_t battles){
    size_t wins = 0;
    for (size_t c = 0; c < battles; c++){
        wins += BattleModel(settings, (uint32_t)c).run(policy);
    }
    return wins;
}

std::string test_model(){
    const size_t BATTLES = 200;
    size_t old_wins = 0;
    size_t new_wins = 0;
    for (size_t consoles : {1, 4}){
        ModelSettings settings{consoles, 5, 2};
        old_wins += count_wins(settings, old_policy, BATTLES);
        new_wins += count_wins(settings, new_policy, BATTLES);
    }
    std::string str = "Wins in " + std::to_string(2 * BATTLES) + " battles: ";
    str += std::to_string(old_wins) + " before, " + std::to_string(new_wins) + " now";
    return new_wins > old_wins ? "" : str;
}



}


void add_tests_MaxLairAI(UnitTestDatabase& database){
    database.add<Test_MaxLairAI>("field from abilities", test_field_abilities);
    database.add<Test_MaxLairAI>("field from Max Moves", test_field_max_moves);
    database.add<Test_MaxLairAI>("damage", test_damage);
    database.add<Test_MaxLairAI>("effect of a Max Move", test_max_move_effect);
    database.add<Test_MaxLairAI>("lives", test_lives);
    database.add<Test_MaxLairAI>("swap", test_swap);
    database.add<Test_MaxLairAI>("unknown health", test_unknown_health);
    database.add<Test_MaxLairAI>("battles in a model of the game", test_model);
}



}
}
}
}
