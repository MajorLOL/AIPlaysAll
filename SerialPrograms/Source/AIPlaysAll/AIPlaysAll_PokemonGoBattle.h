/*  AIPlaysAll Pokemon GO Battle (the brain of the GO Battle League fights)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port to C++ of Mobile/battle_engine.py (issue #30): the part of the
 *  Pokémon GO bot that decides, and does not touch the phone. Which charged
 *  attack is best against the Pokémon on the field and when to throw it,
 *  whether to use a shield on the attack that is coming, who comes in after a
 *  faint, and the stats of a Pokémon worked out from its CP and HP. The data
 *  (base stats, moves, the type chart, the CP multipliers) is the file
 *  models/battle_data.json, made from PvPoke's data (MIT License, Copyright
 *  (c) 2019 pvpoke); the choice of the charged attack and of the shield in a
 *  duel follow PvPoke's ActionLogic.js.
 *
 *  What the functions answer is what battle_engine.py answers, to the letter
 *  (the reasons that come with a decision too): Mobile/tools/make_engine_golden.py
 *  makes a file with its answers to some 17,000 questions and run_engine_checks()
 *  holds this port to it in every build (--mobile-test). Change battle_engine.py
 *  and the test of Python says the file is old; make it again, and the test of
 *  this port says what is different.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoBattle_H
#define PokemonAutomation_AIPlaysAll_PokemonGoBattle_H

#include <optional>
#include <utility>
#include <vector>
#include <QJsonArray>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Battle{


//  The data. Load it once (the models folder of the bot has it); every function below needs it.
//  Returns false, with the reason, when the file is not there or is not what it should be.
bool load_data(const QString& path, QString& error);
bool data_loaded();
//  The copy of battle_data.json in the program (Resources/aiplaysall.qrc): load_team() loads it when nothing was loaded yet.
inline const QString BUILT_IN_DATA = ":/aiplaysall/battle_data.json";


//  A fast move (no energy to pay) or a charged one.
struct Move{
    QString id;
    QString name;
    QString type;
    int power = 0;
    int energy = 0;     //  what a charged move costs; 0 for a fast move
    int gain = 0;       //  the energy a fast move gives
    int turns = 0;      //  how many half seconds a fast move takes
    bool charged() const{ return energy > 0; }
};

//  One Pokémon in a battle: its stats, its moves and its state.
struct Mon{
    QString species;
    QString name;
    QStringList types;
    bool shadow = false;
    int base[3] = {0, 0, 0};            //  base attack, defense, HP
    int pos = 0;                        //  its place in the party
    double level = 0;
    int ivs[3] = {0, 0, 0};
    int cp = 0;
    double atk = 0;
    double dfn = 0;
    double max_hp = 0;
    Move fast;
    std::vector<Move> charged;
    double hp = 0;
    bool hp_float = false;              //  Python's hp is a float when the stats were fitted (it prints as 174.0) ...
    bool max_hp_float = false;          //  ... as does its maximum, which hp goes back to when it is full
    int energy = 0;
    int shields = 2;
    bool sure = true;                   //  it is this one for certain: what its buttons say is kept only then (see party_on_screen())

    QString label() const;
    double hp_frac() const;
    bool alive() const;
};

//  What Mon() of Python is given: what is not given is not set.
struct MonSpec{
    QString species;
    bool shadow = false;
    std::optional<double> level;
    std::optional<std::vector<int>> ivs;
    std::optional<QString> fast;
    std::optional<QStringList> charged;
    std::optional<std::vector<double>> stats;       //  fitted average stats (attack, defense, HP) replace the IVs'
    int pos = 0;
};
//  False when the species or a move is not in the data.
bool make_mon(const MonSpec& spec, Mon& out);


//  The move with this id, and the fast and the charged moves that a species can have (in the order of the data).
bool move_by_id(const QString& id, Move& out);
QStringList species_fast(const QString& species);
QStringList species_charged(const QString& species);
//  Can this species, or another form of it (the screens show one name for them all), have this charged attack?  True for a species that the data does not
//  know, and for Return and Frustration (the purified and the shadow ones have those, the data leaves them out).
bool can_have(const QString& species, const QString& move);


//  ---- types and names

double type_mult(const QString& move_type, const QStringList& def_types);

//  A name in lower case letters and digits with single spaces ("Pokémon" is "pokemon").
QString norm(const QString& text);
//  A move or a species from a name that OCR may have damaged: the id, or an empty string.
QString find_move(const QString& text, double cutoff = 0.78);
QString find_species(const QString& text, double cutoff = 0.8);

//  difflib.get_close_matches(word, possibilities, n=1, cutoff): the best one, or false.
bool close_match(const QString& word, const QStringList& possibilities, double cutoff, QString& best);


//  ---- stats and moves

double cpm(double level);
int calc_cp(const int base[3], const int ivs[3], double level);
//  Can a Pokémon of this species have this CP (any level, any IVs)?
bool cp_fits(const QString& species, int cp);
int damage(const Move& move, const Mon& attacker, const Mon& defender);

//  The moveset the rankings recommend (false when they have none), a guess, or the first and else the second.
bool ranked_moveset(const QString& species, std::pair<QString, QStringList>& out, const QString& cap = "1500");
std::pair<QString, QStringList> guessed_moveset(const QString& species);
std::pair<QString, QStringList> default_moveset(const QString& species);

//  Level, IVs and the average stats of the combinations that give this CP and HP; false when none does.
struct Fit{
    double level = 0;
    int ivs[3] = {0, 0, 0};
    double stats[3] = {0, 0, 0};
};
bool fit_stats(const QString& species, int cp, int hp, Fit& out);

//  The team from entries: species, shadow, cp + hp (fitted) or level + ivs, fast, charged.
struct TeamEntry{
    QString species;
    bool shadow = false;
    std::optional<int> cp;
    std::optional<int> hp;
    std::optional<double> level;
    std::optional<std::vector<int>> ivs;
    std::optional<QString> fast;
    std::optional<QStringList> charged;
};
std::vector<Mon> build_team(const std::vector<TeamEntry>& entries);
//  The team that really fights: the party screen showed `seen` (name, CP), the game's recommended party (build 0.3.0.20).  A Pokémon of
//  `team` with the same species and CP (one off at most) is taken as it is; any other one is made from its name and CP (the level that
//  gives that CP with the usual IVs, PvPoke's moves).  Nothing when a name is not known or nothing was seen (battle_engine.team_from_party).
constexpr double PARTY_CUTOFF = 0.7;     //  battle_engine.PARTY_CUTOFF: how close a name of the party screen has to be
std::optional<std::vector<Mon>> team_from_party(const std::vector<std::pair<QString, int>>& seen, const std::vector<Mon>& team);

//  A tile of the party screen: the name and the CP as they were read ("" and 0: not read).
struct PartyTile{
    QString name;
    int cp = 0;
};
//  The team that really fights, a Pokémon for every tile, whatever could not be read (27 December 2026).  The button USE THIS PARTY lies over the lower
//  part of the names: 'TASEDEMARIT' for Togedemaru, and until then one such name made the bot fight four battles with the attacks of a Raichu, a
//  Stunfisk and a Lapras in mind while three others stood there; a tile that was not read at all moved the others up.  A name that is not known is:
//  that of the party of `before` with the same three CPs, or else the name that looks most like it with the lower part gone, or with a letter wrong,
//  of a species that can have this CP.  Else it is a stand_in() and only that tile is not known.  What was not read plainly is not `sure`; `notes`: one
//  line for each of those.
std::vector<Mon> party_on_screen(
    const std::vector<PartyTile>& tiles, const std::vector<Mon>& team, const std::vector<std::vector<Mon>>& before, QStringList& notes
);
//  A Pokémon of which only the CP is known (0: not even that): no species, no types, the stats of one that is as strong everywhere, and an attack of
//  no type on each button.
Mon stand_in(int pos, int cp);
//  A Pokémon of this species with this CP (the level that gives it with the usual IVs, PvPoke's moves).
bool mon_of_cp(const QString& species, int cp, Mon& out);

//  The team to fight with, as battle_engine.load_team() has it: battle_team.json (team_file(): in the home folder, or the
//  file that is given) when it is there and can be read, else the preset (default_team(): Noctowl, Shadow Lapras, Lanturn).
//  A file that is not JSON, or cannot be read, is no file.  A file that is JSON but no team that can be fought with - an
//  entry without a species, a Pokémon or a move that is not in the data, a number that is no number - is an error:
//  std::runtime_error (the Python code raises an exception there, and the bot then fights no battles).  The way the entries
//  are read is that of Python's (what is true, what int() makes of a text), tested by the file of Mobile/tools/make_engine_golden.py.
//  (Python's json also reads NaN and Infinity; Qt's does not: a file with those is no file here.  Charged moves that are a table, whose
//  keys Python takes for the moves, are an error here.)
QString team_file();
std::vector<TeamEntry> default_team();
std::vector<Mon> load_team(const QString& path = QString());
//  The team of these entries, read as those of battle_team.json (the same errors).
std::vector<Mon> team_of(const QJsonArray& entries);

//  A guessed opponent from the name on the screen; false when it is not known.
bool foe_from_text(const QString& name, bool shadow, Mon& out);


//  ---- decisions

struct Choice{
    bool has_move = false;
    Move move;
    QString reason;
};
struct Verdict{
    bool use = false;
    QString reason;
};

//  The charged attack to throw now (has_move false: go on with the fast one).
Choice pick_charged(const Mon& me, const Mon& foe, int energy, int foe_shields = 0, std::optional<double> foe_hp = {});

//  The damage and the move of the charged attack that is coming (no move known: the hardest one the foe can pay for).
std::pair<int, Move> foe_hit(const Mon& foe, const Mon& me, const Move* foe_move = nullptr, std::optional<double> energy = {});
std::vector<Move> can_throw(const Mon& foe, std::optional<double> energy = {});
std::pair<double, int> fast_rate(const QString& species);
int cheapest_charged(const QString& species);
int cycle_damage(const Mon& foe, const Mon& me, const Move& move, int shields, std::optional<double> foe_energy = {});

//  The shield in a duel of one against one (PvPoke's rule).
Verdict should_shield(const Mon& foe, const Mon& me, int shields, const Move* foe_move = nullptr,
    std::optional<double> my_hp = {}, std::optional<double> foe_energy = {});

//  The shield in a real battle of three against three; foe is null when it is not known.
Verdict use_shield(const Mon* foe, const Mon& me, int shields, std::optional<double> my_hp = {},
    std::optional<int> mine_left = 3, std::optional<int> foes_left = {}, bool ready = false,
    const Move* foe_move = nullptr, std::optional<double> foe_energy = {});

//  A duel played out with these rules: the part of its HP that each has left. Neither is changed.
std::pair<double, double> simulate(const Mon& a, const Mon& b, int shields_a = 2, int shields_b = 2, int max_turns = 1200);
double matchup(const Mon& me, const Mon& foe, int my_shields = 2, int foe_shields = 2);

//  The best of the Pokémon that are alive against the foe: its index in the list (-1: none) and its score.
std::pair<int, double> best_switch(const std::vector<Mon>& candidates, const Mon& foe, int my_shields = 2, int foe_shields = 2);


//  ---- the test: the answers of battle_engine.py
//
//  Reads the file of answers (Mobile/tests/fixtures/engine_golden.json) and the data, answers every
//  question with this port and says what is different. Returns how many answers differ.
int run_engine_checks(const QString& golden, const QString& data, QStringList& report);


}
}
}
}
#endif
