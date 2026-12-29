/*  AIPlaysAll Pokemon GO Fight (the state of one GO Battle League fight)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port to C++ of Mobile/battle_fight.py (issue #30): what was seen in, what
 *  to do out. No phone, no OCR and no picture in here: the pictures of the
 *  fight are read elsewhere (battle_vision.py) into "features" (the HP bars,
 *  the shield icons, the buttons that are lit), the names are read by OCR, and
 *  this class keeps the state of the fight and takes the decisions with the
 *  rules of AIPlaysAll_PokemonGoBattle.h: which charged attack to throw and when,
 *  whether to use a shield, who comes in after a faint, whether the fight is
 *  lost. What it cannot see it estimates (our energy from the lit buttons, the
 *  foe's moves from the ranking and from what the banners say it used, the
 *  foe's energy from the time it has fought).
 *
 *  What it answers is what Fight of battle_fight.py answers, to the letter (the
 *  lines it logs too): Mobile/tools/make_fight_golden.py plays fights with the
 *  Python one (the features of four real recorded fights and made-up events
 *  of every kind) and writes every call with its answer and the state after
 *  it; run_fight_checks() plays the same calls on this port in every build
 *  (--mobile-test).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoFight_H
#define PokemonAutomation_AIPlaysAll_PokemonGoFight_H

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include <QHash>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoBattle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Fight{


//  What a picture of the fight shows (the features of battle_vision.py that the fight uses).
struct Features{
    bool hud = false;               //  the name boxes and buttons are on the screen
    bool white = false;
    bool versus = false;
    bool ring = false;              //  the countdown ring of a question
    bool result = false;
    bool done = false;
    std::optional<double> hp_me;    //  the HP bars as a part of the full bar
    std::optional<double> hp_foe;
    std::optional<int> shields_me;  //  the shield icons
    std::optional<int> shields_foe;
    bool lit[2] = {false, false};   //  the charged attack buttons that are lit
    bool one = false;               //  the single button in the middle is lit (it counts as the left one)
    bool has_balls = false;         //  the red and the grey Poké Balls of our name box
    int balls[2] = {0, 0};
};

//  'result', 'prompt', 'fight' or 'other': what a picture shows.
QString state(const Features& feat);


//  What the foe was seen to use in earlier battles: species -> (charged attack -> in how many battles;
//  "first:<attack>" -> in how many of them it was thrown first), each in the order they came.
typedef std::vector<std::pair<QString, int>> Counts;
typedef std::vector<std::pair<QString, Counts>> Known;

struct Thrown{
    int button = 0;
    Battle::Move move;
    QString why;
};
struct Aim{
    int button = 0;
    Battle::Move move;
};
struct Switched{
    std::optional<int> tile;                //  the index into the tiles
    std::optional<int> mon;                 //  the party place of the one that comes in
    QString why;
};
//  A switch of our own, at the start of a fight or in the middle of it: ours loses to the foe and another one of ours fares clearly better.
struct LeadSwitch{
    int mon = 0;                            //  the party place of the one that comes in
    int tile = 0;                           //  its tile on the right of the fight: 0 the upper one, 1 the lower one
    QString why;
};
struct Predicted{
    Battle::Move move;
    int count = 0;
    int total = 0;
};


class Fight{
public:
    typedef std::function<void(const QString&)> Log;

    Fight(const std::vector<Battle::Mon>& team, Log log = Log(), Known known = Known());

    //  ---- what is seen
    void see(const Features& feat);
    bool foe_due() const;
    void read_names(const QString& side = QString());
    void fought(double seconds);
    std::optional<double> foe_energy() const;
    void foe_threw(bool sure = true);
    std::optional<double> threw_with() const;
    bool set_foe(const QString& name, std::optional<int> cp = {});
    std::optional<Battle::Move> foe_used(const QString& text);
    //  Our name box: who is on the field.  The CP alone does not say it when two of ours are one CP apart (29 December 2026: Toxtricity 1498,
    //  Doublade 1497, Aerodactyl 1496): then the name does, and without a name the CP to the point, read twice.
    void set_active(std::optional<int> cp, const QString& name = QString());
    //  Our name box: the name and the CP of the one on the field, whole, where the party screen showed only the upper part of the name.  One that was
    //  not known for certain is known from here on (Battle::Mon::sure); the others are left as they are.
    void name_mine(const QString& name, std::optional<int> cp);
    void buttons_swapped(int mon_pos);
    void set_buttons(const QString& left, const QString& right);
    const Battle::Move* move_of(int button) const;
    int energy() const;

    //  ---- what to do
    std::optional<Thrown> throw_now();
    std::optional<Aim> aim();
    std::pair<bool, QString> doomed();
    QString fights_on();
    std::pair<bool, QString> hopeless(int foes);
    std::optional<Predicted> predict_first() const;
    std::optional<LeadSwitch> lead_switch();
    //  The same question later in the fight, with the HP, the energy and the shields of this moment.
    std::optional<LeadSwitch> duel_switch();
    //  The tile of `mon` was tapped: who is on the field is told by the name box (set_active()), and it is this one that is waited for ...
    //  (Called again with every tap: until its name is read the HP bar on the pictures can be that of the new one already, and the one that leaves keeps
    //  what it had at the tap.)
    void switch_tapped(int mon);
    void switched_to(int mon);                              //  ... it came in ...
    void switch_missed();                                   //  ... or it did not: the one before is still there
    Battle::Mon with_energy(int mon) const;                 //  one of ours as it is now, with about the energy it has
    bool fainted_more() const;                              //  more Poké Balls of ours are grey than we count as fainted
    void paid(const Battle::Move& move);                    //  an attack of ours was thrown: its price is off the energy
    //  The charged attacks of our Pokémon as their buttons show them (party place -> move ids, left to right; one id: one button in
    //  the middle), from earlier fights: known from the start, no waiting for the names under the buttons.
    void know_moves(const std::map<int, QStringList>& moves);
    std::pair<bool, QString> shield(std::optional<int> foes = {}, bool ready = false);
    void faint();
    std::vector<int> alive() const;                         //  party places
    void revive(const std::vector<int>& mons);              //  (party places taken for fainted that are not)
    Switched switch_in(const std::vector<std::pair<int, int>>& tiles, std::optional<int> shown_n = {});

    //  ---- the state (public as the state of the Python one is: the fight loop and the test read it)
    std::vector<Battle::Mon> team;
    Known known;
    bool learned = false;
    double clock = 0.0;
    int me = 0;                                             //  the party place of the one on the field
    std::optional<Battle::Mon> foe;
    int my_shields = 2;
    int foe_shields = 2;
    double my_hp = 1.0;
    double foe_hp = 1.0;
    bool lit[2] = {false, false};
    bool one = false;                                       //  one charged attack: one button, in the middle (seen ready)
    std::optional<QString> button_slots[2];
    bool labels_ok = false;
    std::optional<int> foe_cp;
    int foe_every = 3;
    long long since_foe = 1000000;
    bool need_labels = true;
    int label_tries = 0;
    std::set<int> dead;
    int throws = 0;
    bool ask_balls = true;                                  //  nobody of ours is taken for fainted while the balls say otherwise (off only for the
                                                            //  stories of the Python fight, which were told without it)
    bool tell_apart = true;                                 //  two of ours whose CPs are one apart are told apart (off only for the same stories: those
                                                            //  took the first one whose CP was near)
    QString held_back;                                      //  why the last throw_now() did not throw what is ready ("" when it did, or nothing is)
    int shields_back = 6;
    std::pair<int, int> tile = {0, 1};
    QHash<QString, QStringList> foe_seen;

    //  the rest of the Python object's state, for the test
    double foe_e_base = 0.0;
    double foe_e_mark = 0.0;
    bool foe_e_ok = true;
    std::optional<double> change;
    double read_at = 0.0;
    bool has_threw = false;
    std::optional<double> threw_had;
    double threw_cost = 0.0;
    int balls_red = 3;
    int balls_rows = 0;
    long long seen = 0;
    long long balls_at = 0;
    long long balls_seen = -1000000;                        //  the last picture on which all three were seen
    long long named_at = -1;
    int my_reads = 0;
    double my_read = 1.0;
    std::optional<long long> switch_seen;
    bool lead_checked = false;                              //  lead_switch() has looked (once a fight, at its start)
    std::optional<int> switching;                           //  the one whose tile was tapped, and that was not seen on the field yet
    int named = 0;                                          //  how often our name box said who is on the field
    std::map<int, QStringList> own_moves;                   //  the charged attacks of ours known so far (know_moves() and the buttons)
    bool own_learned = false;                               //  ... and one of them was read in this fight
    std::map<int, QStringList> moves_before;                //  ... those of earlier fights (know_moves()): set whenever one comes in

    const Battle::Mon& me_mon() const{ return team[(size_t)me]; }
    Battle::Mon& me_mon(){ return team[(size_t)me]; }

private:
    struct Left{
        double energy;
        bool ok;
        std::optional<double> clock;
    };

    double believe(const QString& side, double old, std::optional<double> value);
    std::optional<int> named_one(std::optional<int> cp, const QString& name);
    void count_energy(const Features& feat);
    std::optional<LeadSwitch> better_one(double mine, const std::function<double(const Battle::Mon&)>& score, bool say_stays) const;
    void see_balls(int red);
    void see_shields(std::optional<int> sh_me, std::optional<int> sh_foe);
    double energy_at(std::optional<double> at = {}) const;
    bool apply_seen(Battle::Mon& foe_mon);
    void came_in();
    void calibrate();
    std::pair<bool, QString> doomed_inner();
    bool hp_sure() const;
    bool low_hp() const;
    bool going_down() const;
    Thrown thrown(int button, const Battle::Move& move, const QString& why);
    void enter(int mon, bool keep_hp = false);
    void apply_own_moves();
    void remember_own_moves();
    std::optional<QString> find_mine(const QString& text) const;
    std::optional<QString> find_species_move(const QString& text) const;
    std::optional<QString> find_any_move(const QString& text) const;
    void log(const QString& text) const;

    Log m_log;
    std::optional<double> m_pending_me;
    std::optional<double> m_pending_foe;
    std::optional<int> m_shield_seen_me;
    std::optional<int> m_shield_seen_foe;
    QHash<QString, Left> m_foe_left;
    std::set<QString> m_threw_species;
    std::optional<QString> m_first_pending;
    QString m_foe_miss;
    int m_shield_more = 0;
    std::optional<int> m_shield_more_n;
    std::optional<double> m_rise_reading;
    int m_rise_rows = 0;
    int m_before = -1;                      //  who was on the field before the one that came in last
    int m_came_mon = 0;                     //  who came in last, and the HP it had before that
    double m_came_hp = 0.0;
    bool m_came_hp_float = false;
    std::map<int, double> m_energy;         //  about how much energy each of ours has (its fast attacks, its buttons): for duel_switch() only
    bool m_box_agrees = false;              //  our name box was read since the one on the field came in, and says that it is this one
    double m_paid_at = -1000.0;             //  when the price of the last charged attack was taken off that
    int m_left = -1;                        //  the one that stood there when a tile was tapped, and what it had then (switch_tapped())
    double m_left_hp = 0.0;
    bool m_left_hp_float = false;
    double m_left_energy = 0.0;
    void give_back();
    bool m_by_switch = false;               //  the one on the field came in by a switch of our own
    std::optional<int> m_other_cp;          //  a CP without a name that is that of another one: believed when it is read twice
    long long m_entered_at = -1000000;
    double m_entered_clock = 0.0;

    //  What aim() was worked out for, and its answer.
    struct AimKey{
        int pos = -1;
        QString species;
        int my_hp = 0;
        int foe_hp = 0;
        int foe_shields = 0;
        std::optional<QString> button_slots[2];
        bool operator==(const AimKey& o) const;
    };
    bool m_aim_has_key = false;
    AimKey m_aim_key;
    std::optional<Aim> m_aim_result;

    friend class FightTest;
};


//  ---- the test: the answers of battle_fight.py
//
//  Reads the file of answers (Mobile/tests/fixtures/fight_golden.json) and the data, plays every
//  fight in it on this port and says where one differs. Returns how many fights differ.
int run_fight_checks(const QString& golden, const QString& data, QStringList& report);


}
}
}
}
#endif
