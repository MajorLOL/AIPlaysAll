/*  AIPlaysAll Pokemon GO Fight (the state of one GO Battle League fight)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoNav.h"
#include "AIPlaysAll_PokemonGoFight.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Fight{

using Battle::Mon;
using Battle::Move;


//  The numbers of battle_fight.py.
static const int PREDICT_MIN = 4;           //  battles in which a species was seen to throw its first charged attack ...
static const double PREDICT_SHARE = 0.8;    //  ... and the share of them with the same one: then that one is expected first
static const double HP_JUMP = 0.30;         //  a bigger change between two pictures has to be seen twice before it is believed
static const double FAINTED_BELOW = 0.25;   //  a Pokémon with less HP than this that is replaced has fainted
static const char* const LABEL_HINTS[] = {"not", "very", "super", "effective"};    //  the game's hints next to the name under a button
static const double ANY_MOVE_CUTOFF = 0.85;  //  a name under the button that is no move of the species: this sure of the move
static const int LABEL_TRIES = 8;           //  pictures to read the labels under the buttons from
static const int FOE_RETRY = 8;             //  a name box that gave nothing is read again after this many pictures at most
static const double GOING_DOWN_HP = 0.20;
static const int GOING_DOWN_FAST = 4;
static const double JUST_CAME_IN_S = 8.0;
static const int JUST_CAME_IN = 60;
static const int SWITCH_MISSED = 250;
static const int HP_BACK_UP = 12;
static const double FOE_BACK_SOON = 6.0;
static const long long LONG_AGO = 1000000;
static const double LEAD_LOSES = 0.0;       //  a switch at the start: our lead's duel with the foe's lead ends below this (it loses) ...
static const double LEAD_GAIN = 0.3;        //  ... and another one of ours does at least this much better in the same duel
//  A switch in the middle of a fight, with the same two numbers.  Found by playing 8,000 fights of three against three out (species, attacks and stats of
//  the Great League, 45 seconds between two switches): with it 53.7% are won against a side that switches too, 47.1% with only the switch at the start
//  and 40.7% without any.  Waiting for a duel that is lost by more, or for one that does much better, wins less; so does waiting longer.
static const double DUEL_SWITCH_HP = 0.15;  //  one with less HP than this fights on: when it faints the next one comes in for nothing
static const double DUEL_SWITCH_AFTER = 2.0;    //  seconds of the plain fight after one came in before it is looked at
static const double PAID_LIT = 3.0;        //  seconds after a throw in which a lit button says nothing: the attack starts 1 to 2 s after the tap
static const double TAPS_COUNT = 0.9;       //  the part of the fast attacks that the taps make (a phone is a little late now and then)


namespace{

//  Python's int(round(x)): halves go to the even one.
int round_half_even(double x){
    return (int)std::nearbyint(x);
}

//  f"{x:.0%}" and f"{x:+.2f}" of Python.
QString percent(double x){
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.0f%%", x * 100);
    return QString::fromLatin1(buffer);
}
QString signed_two(double x){
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%+.2f", x);
    return QString::fromLatin1(buffer);
}

//  f"{mon.hp}": a float prints as 174.0.
QString hp_text(const Mon& mon){
    const QString whole = QString::number((long long)mon.hp);
    return mon.hp_float ? whole + ".0" : whole;
}

//  str.split() with no argument.
QStringList py_split(const QString& text){
    return text.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
}

//  the names of a list of moves, joined
QString names_of(const std::vector<Move>& moves, const QString& by){
    QStringList names;
    for (const Move& m : moves){
        names << m.name;
    }
    return names.join(by);
}

//  A counter dictionary of Python with the order of the keys kept.
Counts* find_counts(Known& known, const QString& species){
    for (std::pair<QString, Counts>& item : known){
        if (item.first == species){
            return &item.second;
        }
    }
    return nullptr;
}
const Counts* find_counts(const Known& known, const QString& species){
    for (const std::pair<QString, Counts>& item : known){
        if (item.first == species){
            return &item.second;
        }
    }
    return nullptr;
}
Counts& counts_of(Known& known, const QString& species){
    if (Counts* found = find_counts(known, species)){
        return *found;
    }
    known.emplace_back(species, Counts());
    return known.back().second;
}
void add_count(Counts& counts, const QString& key){
    for (std::pair<QString, int>& item : counts){
        if (item.first == key){
            item.second++;
            return;
        }
    }
    counts.emplace_back(key, 1);
}

}   //  namespace


QString state(const Features& feat){
    if (feat.white || feat.versus){
        return "other";
    }
    if ((feat.result || feat.done) && !feat.hud){
        return "result";
    }
    if (feat.ring){
        return "prompt";
    }
    if (feat.hud){
        return "fight";
    }
    return "other";
}


bool Fight::AimKey::operator==(const AimKey& o) const{
    return pos == o.pos && species == o.species && my_hp == o.my_hp && foe_hp == o.foe_hp
        && foe_shields == o.foe_shields && button_slots[0] == o.button_slots[0] && button_slots[1] == o.button_slots[1];
}

Fight::Fight(const std::vector<Mon>& team_, Log log_, Known known_)
    : team(team_)
    , known(std::move(known_))
    , m_log(std::move(log_))
{
    me = 0;
    m_came_mon = 0;
    m_came_hp = team[0].hp;
    m_came_hp_float = team[0].hp_float;
}

void Fight::log(const QString& text) const{
    if (m_log){
        m_log(text);
    }
}


//  ---------------------------------------------------------------------
//  What is seen
//  ---------------------------------------------------------------------

//  New HP fraction of one side: small steps are taken at once, a big jump has to be seen twice (the
//  readings are wrong now and then while a banner covers the bar).
double Fight::believe(const QString& side, double old, std::optional<double> value){
    std::optional<double>& pending = side == "me" ? m_pending_me : m_pending_foe;
    if (!value.has_value()){
        return old;
    }
    if (std::abs(*value - old) <= HP_JUMP){
        pending.reset();
        return *value;
    }
    if (pending.has_value() && std::abs(*pending - *value) <= 0.06){
        pending.reset();
        return *value;
    }
    pending = value;
    return old;
}

void Fight::see(const Features& feat){
    seen++;
    const std::optional<double> mine = feat.hp_me;
    const std::optional<double> foe_read = feat.hp_foe;
    double old = my_hp;
    my_hp = believe("me", my_hp, mine);
    if (old < my_hp && my_hp <= old + HP_JUMP){     //  (a Pokémon never heals: a small rise is a misread ...
        my_hp = old;
        if (feat.hud && m_rise_reading.has_value() && std::abs(*mine - *m_rise_reading) <= 0.10){
            m_rise_rows++;
        }else if (feat.hud){
            m_rise_reading = mine;
            m_rise_rows = 1;
        }
        if (m_rise_rows >= HP_BACK_UP){             //  ... unless the bar says so on picture after picture: then what
            my_hp = *mine;                          //  was believed before was the misread
            m_rise_reading.reset();
            m_rise_rows = 0;
        }
    }else if (old < FAINTED_BELOW && my_hp > 0.6){
        came_in();                                  //  (a full bar after a nearly empty one: the next one of ours)
    }
    if (mine.has_value() && *mine <= old + 0.03){
        m_rise_reading.reset();                     //  (the bar does not read higher on this picture: no misread below)
        m_rise_rows = 0;
    }
    if (mine.has_value() && feat.hud && std::abs(*mine - my_hp) <= 0.06){
        my_reads++;                                 //  (its HP is known from its own bar, read in the plain fight)
        my_read = my_hp;
    }
    me_mon().hp = round_half_even(my_hp * me_mon().max_hp);
    me_mon().hp_float = false;
    count_energy(feat);

    old = foe_hp;
    double fresh = believe("foe", foe_hp, foe_read);
    if (fresh > old + HP_JUMP){                     //  the foe's HP went up: its next Pokémon is on the field
        log("fight: the foe's HP bar is full again - a new foe");
        since_foe = LONG_AGO;                       //  (read its name now)
    }else if (fresh > old){
        fresh = old;
    }
    foe_hp = fresh;
    if (foe.has_value()){
        foe->hp = round_half_even(foe_hp * foe->max_hp);
        foe->hp_float = false;
    }
    if (feat.hud && !feat.white){
        since_foe++;
        see_shields(feat.shields_me, feat.shields_foe);
        lit[0] = feat.lit[0];
        lit[1] = feat.lit[1];
        if (feat.one && !one){
            one = true;
            log("fight: " + me_mon().label() + " has one charged attack - its button is in the middle");
            if (labels_ok && button_slots[1].has_value() && moves_before.count(me) != 0){
                read_names("me");                   //  (it had two in earlier fights: is it the one we think?)
            }
            if (!labels_ok){                        //  (its name was read as two halves, left and right: again)
                need_labels = true;
                label_tries = 0;
            }
        }else if ((feat.lit[0] || feat.lit[1]) && !feat.one && one){
            one = false;                            //  (two buttons after all)
        }
        calibrate();
        if (feat.has_balls && feat.balls[0] + feat.balls[1] == 3){      //  (all three are seen: none under a banner)
            see_balls(feat.balls[0]);
        }
    }
}

//  The Poké Balls of our name box: `red` of our three can still fight. A Pokémon that faints from a
//  charged attack is gone without its HP bar ever being seen empty; its ball turning grey is the sign.
void Fight::see_balls(int red){
    balls_seen = seen;
    if (red != balls_red){
        balls_red = red;
        balls_rows = 1;
        balls_at = seen;
    }else{
        balls_rows++;
    }
    if (balls_rows != 2 || 3 - red != (int)dead.size() + 1){
        return;
    }
    std::vector<int> others;
    for (const Mon& m : team){
        if (dead.count(m.pos) == 0 && m.pos != me){
            others.push_back(m.pos);
        }
    }
    if (others.size() != 1){
        return;
    }
    Mon& other = team[(size_t)others[0]];
    //  (when a tile was tapped and the last one but one fainted before it, it is the one that left that is grey, not the one that has just come in)
    if (named_at >= balls_at || (m_by_switch && other.pos == m_before && seen - m_entered_at < JUST_CAME_IN)){
        log("fight: another Poké Ball of ours is grey - " + other.label() + " has fainted too");
        dead.insert(other.pos);
        other.hp = 0;
        other.hp_float = false;
    }else{
        log("fight: another Poké Ball of ours is grey - " + me_mon().label() + " fainted, " + other.label()
            + " is on the field");
        faint();
        enter(other.pos);
    }
}

bool Fight::fainted_more() const{
    return 3 - balls_red > (int)dead.size();
}

//  Shield icons: a lower number is believed after two pictures that agree. The foe's never goes up.
//  Ours does, after shields_back pictures that agree.
void Fight::see_shields(std::optional<int> sh_me, std::optional<int> sh_foe){
    const int now_me = my_shields;
    const int now_foe = foe_shields;
    for (int which = 0; which < 2; which++){
        const bool mine = which == 0;
        const std::optional<int> n = mine ? sh_me : sh_foe;
        const int now = mine ? now_me : now_foe;
        std::optional<int>& seen_before = mine ? m_shield_seen_me : m_shield_seen_foe;
        if (mine && n.has_value() && *n > now){
            m_shield_more = (m_shield_more_n.has_value() && *m_shield_more_n == *n) ? m_shield_more + 1 : 1;
            m_shield_more_n = n;
            if (m_shield_more >= shields_back){
                log(QString("fight: we still have %1 shield(s) - one that was counted as used was not used").arg(*n));
                my_shields = *n;
                m_shield_more = 0;
            }
            seen_before.reset();
            continue;
        }
        if (mine){
            m_shield_more = 0;
        }
        if (!n.has_value() || *n >= now){
            seen_before.reset();
            continue;
        }
        if (seen_before.has_value() && *seen_before == *n){
            seen_before.reset();
            if (mine){
                my_shields = *n;
            }else{
                foe_shields = *n;
                log(QString("fight: the foe has %1 shield(s) left").arg(*n));
            }
        }else{
            seen_before = n;
        }
    }
}

//  Time to read the name boxes again.
bool Fight::foe_due() const{
    return since_foe >= foe_every;
}

//  Something changed in a name box (side: "me" / "foe"): read the names at the next picture.
void Fight::read_names(const QString& side){
    since_foe = LONG_AGO;
    if (side != "me" && !change.has_value()){
        change = clock;
    }
}


//  ---------------------------------------------------------------------
//  The foe's energy
//  ---------------------------------------------------------------------

//  `seconds` more of the plain fight have passed: both sides were tapping fast attacks.
void Fight::fought(double seconds){
    clock += std::max(seconds, 0.0);
    const Move& fast = me_mon().fast;
    if (fast.turns > 0){
        double& have = m_energy[me];
        have = std::min(100.0, have + TAPS_COUNT * std::max(seconds, 0.0) * fast.gain / (0.5 * fast.turns));
    }
}

//  About how much energy ours has: a button that is lit has its price, one that is dark has not.
void Fight::count_energy(const Features& feat){
    if (!feat.hud || feat.white || !feat.hp_me.has_value() || !feat.hp_foe.has_value() || !labels_ok){
        return;
    }
    double& have = m_energy[me];
    for (int i = 0; i < 2; i++){
        const Move* m = move_of(i);
        if (m == nullptr || (i == 1 && feat.one)){
            continue;
        }
        if (feat.lit[i] && clock - m_paid_at < PAID_LIT){
            continue;                               //  (the attack that was thrown has not started yet)
        }
        have = feat.lit[i] ? std::max(have, (double)m->energy) : std::min(have, m->energy - 1.0);
    }
}

//  One of ours as it is now, with that energy.
Mon Fight::with_energy(int mon) const{
    Mon out = team[(size_t)mon];
    const auto it = m_energy.find(mon);
    out.energy = it == m_energy.end() ? 0 : (int)it->second;
    return out;
}

//  What the foe on the field has at most at time `at` of the clock (now), without any margin.
double Fight::energy_at(std::optional<double> at) const{
    const double rate = Battle::fast_rate(foe->species).first;
    return std::min(100.0, foe_e_base + rate * std::max((at.has_value() ? *at : clock) - foe_e_mark, 0.0));
}

//  The energy the foe has at most right now, none when that is not known.
std::optional<double> Fight::foe_energy() const{
    if (!foe.has_value() || !foe_e_ok || change.has_value()){
        return {};
    }
    return std::min(100.0, energy_at() + Battle::fast_rate(foe->species).second);
}

//  The foe has thrown a charged attack (the question about it is up). Its energy went down by the cost
//  of that attack: by the least any attack of its species costs, until the banner names it (foe_used).
void Fight::foe_threw(bool sure){
    if (!foe.has_value()){
        has_threw = false;
        return;
    }
    if (m_threw_species.count(foe->species) == 0){          //  its first charged attack of this battle
        m_threw_species.insert(foe->species);
        m_first_pending = foe->species;
    }
    const std::optional<double> had = foe_energy();
    const int cost = sure ? Battle::cheapest_charged(foe->species) : 0;
    has_threw = true;
    threw_had = had;
    threw_cost = cost;
    if (had.has_value()){                       //  (counted on from here; the margin is only added when it is asked)
        foe_e_base = std::max(energy_at() - cost, 0.0);
        foe_e_mark = clock;
    }
}

//  The energy the foe had at most when it threw the attack that is on its way (none: not known).
std::optional<double> Fight::threw_with() const{
    return has_threw ? threw_had : foe_energy();
}

//  The foe's name box was read. Returns true when the foe is known now.
bool Fight::set_foe(const QString& name, std::optional<int> cp){
    since_foe = 0;
    Mon fresh;
    const bool known_foe = !name.isEmpty() && Battle::foe_from_text(name, false, fresh);
    if (!known_foe){
        //  Nothing was read, or a name that is not known: a banner over the box? Try again soon - until then
        //  the one before is taken to be on the field.
        since_foe = std::max(foe_every - FOE_RETRY, 0);
        if (!name.isEmpty() && name != m_foe_miss){
            m_foe_miss = name;
            log("fight: foe '" + name + "' not recognised" + (!foe.has_value() ? " - playing without knowing it" : ""));
        }
        return foe.has_value();
    }
    const bool cp_given = cp.has_value() && *cp != 0;
    const bool old_cp_given = foe_cp.has_value() && *foe_cp != 0;
    if (foe.has_value() && foe->species == fresh.species && (!cp_given || !old_cp_given || std::abs(*cp - *foe_cp) <= 1)){
        foe_cp = cp_given ? cp : foe_cp;
        change.reset();
        read_at = clock;                        //  (it is still the one whose energy is counted)
        return true;                            //  the same foe
    }
    //  When the new one came in, at the earliest: when its name box was seen to change - or, when that was
    //  not noticed, when the one before it was last read there (its energy must not be counted too low).
    double came = change.has_value() ? *change : read_at;
    if (foe.has_value()){                       //  a new one: it comes in with a full HP bar
        foe_hp = 1.0;
        m_pending_foe.reset();
        m_foe_left.insert(foe->species, Left{energy_at(came), foe_e_ok, came});     //  (it keeps its energy)
    }else if (m_foe_left.isEmpty()){
        came = 0.0;                             //  (the first one of the battle: there from the start)
    }
    Left left = {0.0, true, std::nullopt};
    const auto before = m_foe_left.constFind(fresh.species);
    if (before != m_foe_left.constEnd()){
        left = *before;
    }
    if (left.clock.has_value() && came - *left.clock < FOE_BACK_SOON){
        came = *left.clock;                     //  (back that soon: a name that was misread - it never left)
    }
    foe_e_base = left.energy;
    foe_e_mark = came;
    foe_e_ok = left.ok;
    change.reset();
    has_threw = false;
    threw_had.reset();
    read_at = clock;
    fresh.hp = round_half_even(foe_hp * fresh.max_hp);
    fresh.hp_float = false;
    const bool seen_before = apply_seen(fresh);     //  (what it used before - in this battle or in earlier ones)
    foe = fresh;
    foe_cp = cp;
    log("fight: foe is " + fresh.label() + (cp_given ? QString(" (CP %1)").arg(*cp) : QString())
        + " - moves " + fresh.fast.name + " / " + names_of(fresh.charged, ", ")
        + (seen_before ? " (as seen before)" : ""));
    return true;
}

//  Put the charged attacks this species was seen to use at the front of the attacks of `foe_mon`: those of
//  this battle first, then those of earlier battles (the ones seen most often first). A Pokémon has two
//  at most: a guessed one makes room. True when that changed something.
bool Fight::apply_seen(Mon& foe_mon){
    QStringList seen_ids = foe_seen.value(foe_mon.species);
    const QStringList pool = Battle::species_charged(foe_mon.species);
    Counts before;
    if (const Counts* found = find_counts(known, foe_mon.species)){
        before = *found;
    }
    std::stable_sort(before.begin(), before.end(), [](const std::pair<QString, int>& a, const std::pair<QString, int>& b){
        return -a.second < -b.second;
    });
    for (const std::pair<QString, int>& item : before){
        if (pool.contains(item.first) && !seen_ids.contains(item.first)){
            seen_ids << item.first;
        }
    }
    if (seen_ids.isEmpty()){
        return false;
    }
    QStringList ids = seen_ids;
    for (const Move& m : foe_mon.charged){
        if (!seen_ids.contains(m.id)){
            ids << m.id;
        }
    }
    const qsizetype keep = std::min<qsizetype>(2, std::max<qsizetype>((qsizetype)foe_mon.charged.size(), seen_ids.size()));
    ids = ids.mid(0, keep);
    QStringList now;
    for (const Move& m : foe_mon.charged){
        now << m.id;
    }
    if (ids == now){
        return false;
    }
    std::vector<Move> moves;
    for (const QString& id : ids){
        Move move;
        Battle::move_by_id(id, move);
        moves.push_back(move);
    }
    foe_mon.charged = moves;
    return true;
}

//  The banner at the top was read: 'Mismagius used Dark Pulse!'. When it names the foe on the field and one
//  of the charged attacks its species can have, that attack is one of its two for sure.
std::optional<Move> Fight::foe_used(const QString& text){
    if (!foe.has_value() || text.isEmpty()){
        return {};
    }
    QString spaced = text;
    spaced.replace("!", "! ");
    const QStringList words = py_split(spaced);
    int at = -1;
    for (int i = 0; i < words.size(); i++){
        const QString& w = words[i];
        if (w.size() >= 3 && w.size() <= 5 && Nav::similarity(w.toLower(), "used") >= 0.75){
            at = i;
            break;
        }
    }
    if (at < 0 || at == 0 || at + 1 >= words.size()){
        return {};
    }
    static const QRegularExpression brackets("\\(.*?\\)");
    auto plain = [&](const QString& name){
        QString cleaned = name;
        cleaned.replace(brackets, " ");
        return Battle::norm(cleaned).remove(' ');
    };
    auto like = [&](const QString& name){           //  how well the words before 'used' fit this name
        double best = 0;
        bool first = true;
        for (int n = 1; n <= 3; n++){
            const QString heard = plain(words.mid(std::max(at - n, 0), at - std::max(at - n, 0)).join(' '));
            const double r = Nav::similarity(heard, plain(name));
            if (first || r > best){
                best = r;
                first = false;
            }
        }
        return best;
    };
    const double theirs = like(foe->name);
    double ours = 0;
    for (size_t c = 0; c < team.size(); c++){
        const double r = like(team[c].name);
        if (c == 0 || r > ours){
            ours = r;
        }
    }
    if (theirs < 0.75 || theirs <= ours){
        return {};                                  //  (ours, or not a name at all)
    }
    QStringList rest = words.mid(at + 1);
    int end = (int)rest.size() - 1;
    for (int i = 0; i < rest.size(); i++){
        if (rest[i].contains('!')){
            end = i;
            break;
        }
    }
    rest = rest.mid(0, end + 1).mid(0, 4);
    const QStringList pool = Battle::species_charged(foe->species);
    double best = 0.0;
    QString found;
    for (const QString& mid : pool){
        Move candidate;
        Battle::move_by_id(mid, candidate);
        const QString target = plain(candidate.name);
        for (int n = 1; n <= rest.size(); n++){
            const double r = Nav::similarity(plain(rest.mid(0, n).join(' ')), target);
            if (r > best){
                best = r;
                found = mid;
            }
        }
    }
    if (found.isEmpty() || best < 0.82){
        return {};
    }
    Move move;
    Battle::move_by_id(found, move);
    if (has_threw){                                 //  the attack that was thrown: its real cost comes off the energy
        const std::optional<double> had = threw_had;
        const double cost = threw_cost;
        has_threw = false;
        threw_had.reset();
        if (had.has_value() && move.energy > *had + 5){
            if (foe_e_ok){                          //  (it threw what it could not have had the energy for)
                log("fight: " + foe->label() + " threw " + move.name + QString(" (%1 energy) when it should have had %2 at most - its energy is not counted any more")
                    .arg(move.energy).arg((int)*had));
            }
            foe_e_ok = false;
        }else if (had.has_value() && move.energy > cost){
            foe_e_base = std::max(foe_e_base - (move.energy - cost), 0.0);
        }
    }
    if (m_first_pending.has_value() && *m_first_pending == foe->species){   //  which attack a species throws first
        m_first_pending.reset();
        add_count(counts_of(known, foe->species), "first:" + found);
        learned = true;
    }
    QStringList& seen_list = foe_seen[foe->species];
    if (seen_list.contains(found)){
        return move;
    }
    seen_list << found;
    while (seen_list.size() > 2){
        seen_list.removeFirst();                    //  (two at most: the newest count)
    }
    add_count(counts_of(known, foe->species), found);   //  (once a battle: for the battles to come)
    learned = true;
    QStringList guess;
    for (const Move& m : foe->charged){
        guess << m.name;
    }
    apply_seen(*foe);
    QStringList after;
    for (const Move& m : foe->charged){
        after << m.name;
    }
    QStringList sorted_guess = guess;
    QStringList sorted_after = after;
    sorted_guess.sort();
    sorted_after.sort();
    if (sorted_guess != sorted_after){              //  (not when only their order changed)
        log("fight: " + foe->label() + " used " + move.name + " - its charged attacks are taken to be "
            + after.join(", ") + " now (the guess was " + guess.join(", ") + ")");
    }
    return move;
}

void Fight::name_mine(const QString& name, std::optional<int> cp){
    const bool all_sure = std::all_of(team.begin(), team.end(), [](const Mon& m){ return m.sure; });
    if (all_sure || name.isEmpty() || !cp.has_value() || *cp == 0){
        return;
    }
    const QString species = Battle::find_species(name);
    if (species.isEmpty() || !Battle::cp_fits(species, *cp)){
        return;
    }
    //  Which of ours is it?  The one with this CP (two of ours can be one CP apart); when no one has it, one whose CP is not known.
    //  (Never two of a kind, the game does not take those: then the CP of the one that is known was misread, as the 1456 of a foe as 456 on 6 December.)
    const bool known_one = std::any_of(team.begin(), team.end(), [&](const Mon& m){ return m.sure && m.species == species; });
    int which = -1;
    int most = -1;
    for (const Mon& m : team){
        const bool same_cp = m.cp > 0 && std::abs(m.cp - *cp) <= 1;
        if (!same_cp && (m.cp > 0 || known_one || dead.count(m.pos) != 0)){
            continue;
        }
        const int fits = 8 * (int)same_cp + 4 * (int)(m.species == species) + 2 * (int)(m.cp == *cp) + (int)(m.pos == me);
        if (fits > most){
            most = fits;
            which = m.pos;
        }
    }
    if (which < 0 || team[(size_t)which].sure){
        return;
    }
    Mon& mon = team[(size_t)which];
    if (mon.species != species || mon.cp == 0){
        Mon now;
        if (!Battle::mon_of_cp(species, *cp, now)){
            return;
        }
        log("fight: our name box says " + now.label() + QString(" (CP %1)").arg(*cp)
            + (mon.species.isEmpty() ? " - that is " + mon.label() : mon.species == species ? QString() : ", not " + mon.label()));
        now.pos = mon.pos;
        now.energy = mon.energy;
        now.shields = mon.shields;
        now.hp = round_half_even(mon.hp_frac() * now.max_hp);
        //  (the attacks of one that was not known are those that its buttons said, when this species can have them)
        const bool read = mon.species.isEmpty() && std::all_of(mon.charged.begin(), mon.charged.end(), [&](const Move& m){ return Battle::can_have(species, m.id); });
        if (read){
            now.charged = mon.charged;
        }
        if (m_came_mon == which){                   //  (the HP it came in with is counted in that of the new one too)
            m_came_hp = round_half_even(m_came_hp / mon.max_hp * now.max_hp);
        }
        mon = now;
        own_moves.erase(which);                     //  (those were the moves of another one)
        moves_before.erase(which);
        m_aim_has_key = false;
        if (which == me && !read){
            button_slots[0].reset();
            button_slots[1].reset();
            labels_ok = false;
            need_labels = true;
            label_tries = 0;
        }
    }else{
        log("fight: our name box says " + mon.label() + " too");
        mon.sure = true;
    }
    if (which == me && labels_ok){
        remember_own_moves();
    }
}

//  Which of ours is it, by what its name box says?  Nothing when that is not plain.
std::optional<int> Fight::named_one(std::optional<int> cp, const QString& name){
    const bool has_cp = cp.has_value() && *cp != 0;
    std::vector<int> near_cp;
    for (const Mon& m : team){
        if (has_cp && std::abs(m.cp - *cp) <= 1){
            near_cp.push_back(m.pos);
        }
    }
    if (!tell_apart){
        std::stable_sort(near_cp.begin(), near_cp.end(), [&](int a, int b){
            const auto rank = [&](int pos){ return pos == me ? 0 : dead.count(pos) == 0 ? 1 : 2; };
            return rank(a) < rank(b);
        });
        return near_cp.empty() ? std::nullopt : std::optional<int>(near_cp[0]);
    }
    //  The name first: one digit of a CP is misread now and then, and next to 1498 and 1497 the 1496 of a third one is not far (then the CP names the wrong
    //  one to the point).  The screen shows one name for all the forms of a species.
    const QString species = name.isEmpty() ? QString() : Battle::find_species(name);
    if (!species.isEmpty()){
        const auto base = [](const QString& id){ return id.section('_', 0, 0); };
        std::vector<int> same;
        for (const bool whole : {true, false}){
            for (const Mon& m : team){
                if (m.sure && !m.species.isEmpty() && (whole ? m.species == species : base(m.species) == base(species))){
                    same.push_back(m.pos);
                }
            }
            if (!same.empty()){
                break;
            }
        }
        if (same.size() == 1){
            m_other_cp.reset();
            return same[0];
        }
    }
    //  No name, or that of nobody (or of two): the CP.  One that has fainted comes last, and not at all when one that can fight has the same.
    std::erase_if(near_cp, [&](int pos){
        return dead.count(pos) != 0 && std::any_of(team.begin(), team.end(), [&](const Mon& m){ return dead.count(m.pos) == 0 && m.cp == team[(size_t)pos].cp; });
    });
    std::stable_partition(near_cp.begin(), near_cp.end(), [&](int pos){ return dead.count(pos) == 0; });
    if (near_cp.empty()){
        return {};
    }
    if (near_cp.size() == 1){
        m_other_cp.reset();
        return near_cp[0];
    }
    int exact = -1;
    int exact_n = 0;
    for (const int pos : near_cp){
        if (team[(size_t)pos].cp == *cp){
            exact = pos;
            exact_n++;
        }
    }
    if (exact_n > 1 && switching.has_value() && team[(size_t)*switching].cp == *cp){
        return team[(size_t)me].cp == *cp ? std::nullopt : switching;       //  (the same CP twice: it does not tell whether the tap counted)
    }
    //  The CP to the point.  That it is another one than the one we think is believed when it is read twice.
    const bool with_me = std::find(near_cp.begin(), near_cp.end(), me) != near_cp.end();
    if (exact_n == 1 && exact != me && with_me){
        const bool again = m_other_cp.has_value() && *m_other_cp == *cp;
        m_other_cp = cp;
        return again ? std::optional<int>(exact) : std::nullopt;
    }
    m_other_cp.reset();
    return with_me ? me : exact_n == 1 ? exact : near_cp[0];
}

//  Our name box: correct who is on the field when it is somebody else than expected.
void Fight::set_active(std::optional<int> cp_in, const QString& name){
    const std::optional<int> who = named_one(cp_in, name);
    if (!who.has_value()){
        return;
    }
    named++;
    if (*who == me){
        switch_seen.reset();                        //  (the one that was chosen is on the field: the tap counted)
        m_box_agrees = true;
        return;
    }
    if (switching.has_value() && *switching == *who){
        switched_to(*who);                          //  (the one whose tile was tapped: nobody fainted, whatever the HP bar said)
        named_at = seen;
        m_box_agrees = true;
        return;
    }
    Mon& m = team[(size_t)*who];
    if (dead.count(m.pos) == 0){
        if (switch_seen.has_value() && seen - *switch_seen <= SWITCH_MISSED){
            //  Right after the switch question: our choice did not come in, the game chose the other one
            //  (the tap on its tile did not count) - nobody fainted.
            log("fight: " + m.label() + " is on the field, not " + me_mon().label() + " - the tap on the tile of "
                + me_mon().label() + " did not count, the game chose");
            switch_seen.reset();
            enter(m.pos);
            named_at = seen;
            m_box_agrees = true;
            return;
        }
        //  (a tile was tapped and it is the other one that came in: nobody fainted either, unless the balls say so)
        const bool fainted = (my_hp < FAINTED_BELOW && !switching.has_value()) || fainted_more();
        log("fight: " + m.label() + " is on the field (not " + me_mon().label() + (fainted ? ", which fainted)" : ")"));
        if (fainted){
            faint();
        }else if (m_left == me){
            give_back();
        }else if (m_came_mon == me && !(tell_apart && m_box_agrees)){               //  (it never was on the field: the HP that was read meanwhile
            me_mon().hp = m_came_hp;                //  was not its own - it still has what it had before)
            me_mon().hp_float = m_came_hp_float;
        }
        const int reads = my_reads;
        enter(m.pos, !fainted);
        named_at = seen;                            //  (the name box says so, now)
        m_box_agrees = true;
        if (!fainted){
            my_reads = reads;                       //  (the bar that was read is the bar of this one)
        }
        return;
    }
    if (balls_rows >= 2 && 3 - balls_red == (int)dead.size() && seen - balls_at >= foe_every){
        //  The name box shows one that was taken for fainted, the Poké Balls agree with the count and have
        //  done so for a while: two were mixed up - the game had chosen the other one when the switch
        //  question ran out.
        log("fight: " + m.label() + " is on the field - it was " + me_mon().label() + " that fainted");
        dead.erase(m.pos);
        m.hp = m.max_hp;
        m.hp_float = m.max_hp_float;
        faint();
        enter(m.pos);
        named_at = seen;
        m_box_agrees = true;
        return;
    }
    if (ask_balls && m.pos == m_before && balls_rows >= 2
        && 3 - balls_red < (int)dead.size() && seen - balls_seen <= foe_every
        && !(switch_seen.has_value() && seen - *switch_seen <= SWITCH_MISSED)){        //  (the game only asks who comes in when one of ours did faint)
        //  The name box shows the one that was taken for fainted last, and fewer balls are grey than we count: it did not faint, and the
        //  one that we took to have come in for it never did (see came_in()).
        log("fight: " + m.label() + " is on the field - it had not fainted, " + me_mon().label() + " did not come in");
        if (m_came_mon == me){
            me_mon().hp = m_came_hp;
            me_mon().hp_float = m_came_hp_float;
        }
        dead.erase(m.pos);
        const int reads = my_reads;
        enter(m.pos, true);                         //  (the bar that was read is the bar of this one)
        my_reads = reads;
        m.hp = round_half_even(my_hp * m.max_hp);
        m.hp_float = false;
        named_at = seen;
        m_box_agrees = true;
        return;
    }
}

//  Our HP bar was nearly empty and is full now: our Pokémon fainted and the next one came in.
void Fight::came_in(){
    if (switching.has_value() && !fainted_more()){  //  (the one whose tile was tapped came in: nobody fainted)
        switched_to(*switching);
        return;
    }
    std::vector<int> others;
    for (const Mon& m : team){
        if (dead.count(m.pos) == 0 && m.pos != me){
            others.push_back(m.pos);
        }
    }
    if (others.size() != 1){
        return;
    }
    if (seen - m_entered_at < JUST_CAME_IN && clock - m_entered_clock < JUST_CAME_IN_S){
        return;                                     //  (it came in a moment ago: the empty bar was its entrance)
    }
    if (ask_balls && balls_rows >= 2 && !fainted_more() && seen - balls_seen <= foe_every){
        //  Nobody fainted: the nearly empty bar was the misread (24 December 2026, 16:35:12: Zeraora stood there with 74% and one grey
        //  ball, Snorlax was taken to be on the field for the 40 seconds that followed, its attack and its HP were counted with).
        log("fight: our HP bar is full again, but no other Pok\u00e9 Ball of ours is grey - " + me_mon().label() + " is still on the field");
        return;
    }
    log("fight: our HP bar is full again - " + team[(size_t)others[0]].label() + " is on the field (not "
        + me_mon().label() + ", which fainted)");
    faint();
    enter(others[0]);
}

//  The icons of a little game showed that our tap on a button threw the other attack: the names under the
//  buttons were read the wrong way round. Swap them.
void Fight::buttons_swapped(int mon_pos){
    if (mon_pos != me || me_mon().charged.size() != 2){
        return;
    }
    const Move* a = move_of(0);
    const Move* b = move_of(1);
    if (a == nullptr || b == nullptr){
        return;
    }
    const QString a_id = a->id;
    const QString b_id = b->id;
    const QString a_name = a->name;
    const QString b_name = b->name;
    button_slots[0] = b_id;
    button_slots[1] = a_id;
    labels_ok = true;
    need_labels = false;
    log("fight: the buttons are the other way round - " + b_name + " on the left, " + a_name + " on the right");
    remember_own_moves();
}

//  The texts under the buttons were read: which move is on which button.
//  (GCC's -O3 sees std::optional<QString> in an array as maybe uninitialized,
//  a known false warning: off for this function on GCC.)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
void Fight::set_buttons(const QString& left, const QString& right){
    label_tries++;
    if (one){
        //  One button in the middle: its name is split at the middle of the screen, both halves are its name, and the Pokémon
        //  has that move alone (any charged move of its species is looked for).
        QStringList parts;
        for (const QString& t : {left, right}){
            if (!t.isEmpty()){
                parts << t;
            }
        }
        const QString text = parts.join(' ');
        std::optional<QString> mid = find_mine(text);
        if (!mid.has_value() || mid->isEmpty()){
            mid = find_species_move(text);
        }
        bool other = false;
        if (!mid.has_value() || mid->isEmpty()){
            mid = find_any_move(text);
            other = mid.has_value() && !mid->isEmpty();
        }
        if (mid.has_value() && !mid->isEmpty()){
            Move move;
            Battle::move_by_id(*mid, move);
            const QString was = me_mon().label();
            me_mon().charged = {move};
            button_slots[0] = *mid;
            button_slots[1].reset();
            labels_ok = true;
            need_labels = false;
            log("fight: the button in the middle is " + move.name
                + (other ? " - not a move of " + was + ": its little game is swiped for that move" : QString()));
            remember_own_moves();
        }else if (label_tries >= LABEL_TRIES){
            need_labels = false;
            log("fight: the move under the button in the middle was not read ('" + text + "') - " + me_mon().charged.at(0).name + " is taken");
        }
        return;
    }
    if (me_mon().species.isEmpty()){                //  who it is is not known: the names under the buttons are its attacks, whatever they are
        std::vector<Move>& mine = me_mon().charged;
        if (mine.size() != 2){                      //  (it was taken for one with one attack)
            mine = Battle::stand_in(me, 0).charged;
        }
        QStringList names;
        const QString texts[2] = {left, right};
        for (size_t i = 0; i < 2; i++){
            const std::optional<QString> any = find_any_move(texts[i]);
            if (any.has_value() && *any != mine[1 - i].id){
                Battle::move_by_id(*any, mine[i]);
                button_slots[i] = *any;
            }
            if (button_slots[i].has_value()){
                names << mine[i].name;
            }
        }
        labels_ok = names.size() == 2;
        need_labels = !labels_ok && label_tries < LABEL_TRIES;
        if (!need_labels){
            log("fight: the attacks of " + me_mon().label() + " are " + (names.isEmpty() ? QString("not read") : names.join(" / ")));
        }
        return;
    }
    QStringList ids;
    for (const Move& m : me_mon().charged){
        ids << m.id;
    }
    std::optional<QString> found[2] = {find_mine(left), find_mine(right)};
    const bool first = found[0].has_value() && !found[0]->isEmpty();
    const bool second = found[1].has_value() && !found[1]->isEmpty();
    if (first && second && *found[0] == *found[1]){
        found[0].reset();
        found[1].reset();
    }
    const bool got_left = found[0].has_value() && !found[0]->isEmpty();
    const bool got_right = found[1].has_value() && !found[1]->isEmpty();
    if (ids.size() == 2){
        if (got_left && !got_right){
            for (const QString& id : ids){
                if (id != *found[0]){
                    found[1] = id;
                    break;
                }
            }
        }else if (got_right && !got_left){
            for (const QString& id : ids){
                if (id != *found[1]){
                    found[0] = id;
                    break;
                }
            }
        }
    }
    const bool both = found[0].has_value() && !found[0]->isEmpty() && found[1].has_value() && !found[1]->isEmpty();
    const bool single = found[0].has_value() && !found[0]->isEmpty();
    if ((ids.size() == 2 && both) || (ids.size() == 1 && single)){
        button_slots[0] = found[0];
        button_slots[1] = found[1];
        labels_ok = true;
        need_labels = false;
        QStringList names;
        for (const std::optional<QString>& s : found){
            if (s.has_value() && !s->isEmpty()){
                Move move;
                Battle::move_by_id(*s, move);
                names << move.name;
            }
        }
        log("fight: buttons are " + names.join(" / "));
        remember_own_moves();
    }else if (label_tries >= LABEL_TRIES){
        need_labels = false;                        //  keep the party order
        log("fight: the moves under the buttons were not read ('" + left + "' / '" + right + "') - party order");
    }
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

//  A move as the button names it: it says Weather Ball, the data has Weather Ball (Water) (27 December 2026: that of a Pelipper was taken for the
//  one of ice, the nearest name of all moves).
static QString button_name(const Move& move){
    return Battle::norm(move.name.section(" (", 0, 0));
}

//  Which of our charged moves is named in a text (a hint like 'Super effective' may stand next to the
//  name, and a letter may be misread).
std::optional<QString> Fight::find_mine(const QString& text) const{
    const QStringList words = Battle::norm(text).split(' ', Qt::SkipEmptyParts);
    double best = 0.0;
    QString found;
    for (const Move& m : me_mon().charged){
        const QString target = button_name(m);
        const int n = (int)target.split(' ', Qt::SkipEmptyParts).size();
        const int last = std::max((int)words.size() - n + 1, 0);
        for (int i = 0; i < last; i++){
            const double r = Nav::similarity(words.mid(i, n).join(' '), target);
            if (r > best){
                best = r;
                found = m.id;
            }
        }
    }
    if (best >= 0.8){
        return found;
    }
    return {};
}

//  Which charged move of the species of our Pokémon is named in a text (as find_mine()).
std::optional<QString> Fight::find_species_move(const QString& text) const{
    const QStringList words = Battle::norm(text).split(' ', Qt::SkipEmptyParts);
    double best = 0.0;
    QString found;
    for (const QString& id : Battle::species_charged(me_mon().species)){
        Move m;
        Battle::move_by_id(id, m);
        const QString target = button_name(m);
        const int n = (int)target.split(' ', Qt::SkipEmptyParts).size();
        const int last = std::max((int)words.size() - n + 1, 0);
        for (int i = 0; i < last; i++){
            const double r = Nav::similarity(words.mid(i, n).join(' '), target);
            if (r > best){
                best = r;
                found = id;
            }
        }
    }
    if (best >= 0.8){
        return found;
    }
    return {};
}

//  Any charged move named in a text, when it is not one of the species of our Pokemon: the name under the button tells which move it
//  is, even when the Pokemon on the field is not the one we have in mind (build 0.3.0.75: POWER-UP PUNCH under the button, Weezing
//  in mind - Sludge Bomb was thrown and its little game swiped for poison).  The hints of the game ('Not very effective') are left out.
std::optional<QString> Fight::find_any_move(const QString& text) const{
    QStringList words;
    for (const QString& w : Battle::norm(text).split(' ', Qt::SkipEmptyParts)){
        bool hint = false;
        for (const char* h : LABEL_HINTS){
            hint = hint || w == QLatin1String(h);
        }
        if (!hint){
            words << w;
        }
    }
    if (words.isEmpty()){
        return {};
    }
    const QString mid = Battle::find_move(words.join(' '), ANY_MOVE_CUTOFF);
    Move m;
    if (mid.isEmpty() || !Battle::move_by_id(mid, m) || !m.charged()){
        return {};
    }
    return mid;
}

//  The Move under a button (the party order when the labels are not known).
const Move* Fight::move_of(int button) const{
    const std::optional<QString>& id = button_slots[button];
    const std::vector<Move>& charged = me_mon().charged;
    if (id.has_value() && !id->isEmpty()){
        for (const Move& m : charged){
            if (m.id == *id){
                return &m;
            }
        }
        return nullptr;
    }
    return button < (int)charged.size() ? &charged[(size_t)button] : nullptr;
}

//  Without labels: when only one button is lit it is the cheaper move.
void Fight::calibrate(){
    if (labels_ok || one || (int)lit[0] + (int)lit[1] != 1 || me_mon().charged.size() != 2 || me_mon().species.isEmpty()){
        return;                                     //  (one button in the middle: its name tells, not which side is lit)
    }
    const Move& a = me_mon().charged[0];
    const Move& b = me_mon().charged[1];
    if (a.energy == b.energy){
        return;
    }
    const Move& cheap = a.energy < b.energy ? a : b;
    const Move& dear = a.energy < b.energy ? b : a;
    const int which = lit[0] ? 0 : 1;
    const Move* under = move_of(which);
    if (under != nullptr && under->id == dear.id){
        button_slots[which] = cheap.id;
        button_slots[1 - which] = dear.id;
        log(QString("fight: only the %1 button is lit, so it is the cheaper %2").arg(which == 0 ? "left" : "right", cheap.name));
    }
}

//  At least this much energy: the dearest move whose button is lit.
int Fight::energy() const{
    int best = 0;
    bool any = false;
    for (int i = 0; i < 2; i++){
        const Move* m = move_of(i);
        if (m != nullptr && lit[i]){
            if (!any || m->energy > best){
                best = m->energy;
            }
            any = true;
        }
    }
    return any ? best : 0;
}


//  ---------------------------------------------------------------------
//  What to do
//  ---------------------------------------------------------------------

void Fight::paid(const Move& move){
    m_energy[me] = std::max(m_energy[me] - move.energy, 0.0);
    m_paid_at = clock;
}

Thrown Fight::thrown(int button, const Move& move, const QString& why){
    throws++;
    paid(move);
    lit[0] = false;                                 //  (spent: the next picture shows what is lit now)
    lit[1] = false;
    return {button, move, why};
}

//  (button, Move, why) of the charged attack to throw now, none to go on with the fast attack.
std::optional<Thrown> Fight::throw_now(){
    held_back.clear();
    if (!lit[0] && !lit[1]){
        return {};
    }
    if (one && need_labels){                        //  one button in the middle and its name not read yet: PvPoke's guess may be another move
        held_back = "the name under its button is not read yet";
        return {};                                  //  (Night Slash thrown, Dig it was: its little game swiped for the wrong type, build 0.3.0.25)
    }
    if (me_mon().species.isEmpty() && need_labels){ //  (who it is is not known: only the names under its buttons say what is thrown)
        held_back = "the names under its buttons are not read yet";
        return {};
    }
    std::vector<std::pair<int, Move>> lit_moves;
    for (int i = 0; i < 2; i++){
        const Move* m = move_of(i);
        if (lit[i] && m != nullptr){
            lit_moves.emplace_back(i, *m);
        }
    }
    if (lit_moves.empty()){
        held_back = "it is not known which attack is on the button";
        return {};
    }
    if (!foe.has_value()){                          //  (foe unknown) the move with the most damage per energy
        size_t best = 0;
        for (size_t c = 1; c < lit_moves.size(); c++){
            const Move& x = lit_moves[c].second;
            const Move& y = lit_moves[best].second;
            if (x.power / (double)std::max(x.energy, 1) > y.power / (double)std::max(y.energy, 1)){
                best = c;
            }
        }
        const Move& m = lit_moves[best].second;
        return thrown(lit_moves[best].first, m, m.name + " (foe not known)");
    }
    me_mon().energy = energy();
    const Battle::Choice choice = Battle::pick_charged(me_mon(), *foe, energy(), foe_shields, (double)foe->hp);
    if (!choice.has_move){
        if (!going_down()){
            //  Both sides nearly down and the foe has no shield: a fast attack would finish it, but its fast attack can land in the
            //  same turn and both faint (13 December, build 0.3.8.6: Toxtricity at 10% with Power-Up Punch ready farmed a Ninetales
            //  at 5% for 6 s, and fainted with it).  A charged attack finishes it at once and nothing hits back meanwhile.
            if (!low_hp() || foe_shields > 0){
                held_back = choice.reason;
                return {};
            }
            std::optional<size_t> finisher;
            for (size_t c = 0; c < lit_moves.size(); c++){
                const Move& m = lit_moves[c].second;
                if (Battle::damage(m, me_mon(), *foe) >= foe->hp
                    && (!finisher.has_value() || m.energy < lit_moves[*finisher].second.energy)){
                    finisher = c;
                }
            }
            if (!finisher.has_value()){
                held_back = choice.reason;
                return {};
            }
            const Move& m = lit_moves[*finisher].second;
            return thrown(lit_moves[*finisher].first, m, m.name + " finishes " + foe->label() + " before it can hit back (our HP is "
                + percent(my_hp) + ")");
        }
        //  The plan was to go on with the fast attack (or to save up for the dearer move), but we will not
        //  live to see it: energy that is not used is lost, and even an attack that is shielded costs the
        //  foe a shield - the next one of ours is glad of that.
        size_t best = 0;
        for (size_t c = 1; c < lit_moves.size(); c++){
            const int dx = Battle::damage(lit_moves[c].second, me_mon(), *foe);
            const int dy = Battle::damage(lit_moves[best].second, me_mon(), *foe);
            if (dx > dy || (dx == dy && -lit_moves[c].second.energy > -lit_moves[best].second.energy)){
                best = c;
            }
        }
        const Move& m = lit_moves[best].second;
        return thrown(lit_moves[best].first, m, m.name + " before we go down (our HP is " + percent(my_hp) + ")");
    }
    for (const std::pair<int, Move>& item : lit_moves){
        if (item.second.id == choice.move.id){
            return thrown(item.first, choice.move, choice.reason);
        }
    }
    //  The picked move is not on a lit button. When it costs no more than one that is lit, it is ready too
    //  (the energy is the same for both): its button was not seen lit on this picture. Throw it there - the
    //  fast attacks are tapped on that button anyway, a tap on the other one would race them.
    if (labels_ok){
        int most = lit_moves[0].second.energy;
        for (const std::pair<int, Move>& item : lit_moves){
            most = std::max(most, item.second.energy);
        }
        for (int i = 0; i < 2; i++){
            const Move* m = move_of(i);
            if (m != nullptr && m->id == choice.move.id && choice.move.energy <= most){
                return thrown(i, choice.move, lit_moves.size() == 1
                    ? choice.reason + " (ready: it costs no more than " + lit_moves[0].second.name + ")"
                    : choice.reason);
            }
        }
    }
    //  The picked move is not on a lit button (labels not read, the buttons may be the other way round).
    size_t best = 0;
    for (size_t c = 1; c < lit_moves.size(); c++){
        if (lit_moves[c].second.energy > lit_moves[best].second.energy){
            best = c;
        }
    }
    const Move& m = lit_moves[best].second;
    return thrown(lit_moves[best].first, m, m.name + " (lit) instead of " + choice.move.name);
}

//  (button, Move): the charged attack that is thrown the moment its button lights up, none when there is
//  no such attack right now. Only when it is known which attack is on which button.
std::optional<Aim> Fight::aim(){
    Mon& mon = me_mon();
    const bool both_slots = button_slots[0].has_value() && !button_slots[0]->isEmpty() && button_slots[1].has_value() && !button_slots[1]->isEmpty();
    if (mon.charged.size() != 2 || !(labels_ok || both_slots)){
        return {};
    }
    AimKey key;
    key.pos = mon.pos;
    key.species = foe.has_value() ? foe->species : QString();
    key.my_hp = (int)(my_hp * 50);
    key.foe_hp = (int)(foe_hp * 50);
    key.foe_shields = foe_shields;
    key.button_slots[0] = button_slots[0];
    key.button_slots[1] = button_slots[1];
    if (m_aim_has_key && key == m_aim_key){
        return m_aim_result;
    }
    std::vector<std::pair<const Move*, int>> moves = {{move_of(0), 0}, {move_of(1), 1}};
    std::optional<Aim> res;
    if (moves[0].first != nullptr && moves[1].first != nullptr){
        const int first = std::min(moves[0].first->energy, moves[1].first->energy);    //  (what lights up first)
        std::vector<std::pair<const Move*, int>> early;
        for (const std::pair<const Move*, int>& item : moves){
            if (item.first->energy == first){
                early.push_back(item);
            }
        }
        if (!foe.has_value()){                      //  (foe unknown: throw() takes what is lit, see there)
            size_t best = 0;
            for (size_t c = 1; c < early.size(); c++){
                const Move& x = *early[c].first;
                const Move& y = *early[best].first;
                if (x.power / (double)std::max(x.energy, 1) > y.power / (double)std::max(y.energy, 1)){
                    best = c;
                }
            }
            res = Aim{early[best].second, *early[best].first};
        }else{
            const int energy_before = mon.energy;
            std::vector<int> costs = {moves[0].first->energy, moves[1].first->energy};
            std::sort(costs.begin(), costs.end());
            costs.erase(std::unique(costs.begin(), costs.end()), costs.end());
            for (const int cost : costs){
                mon.energy = cost;
                const Battle::Choice pick = Battle::pick_charged(mon, *foe, cost, foe_shields, (double)foe->hp);
                if (!pick.has_move){
                    continue;                       //  (it saves up - for the dearer one, perhaps)
                }
                if (pick.move.energy == cost){      //  (thrown the moment it is ready)
                    for (const std::pair<const Move*, int>& item : moves){
                        if (item.first->id == pick.move.id){
                            res = Aim{item.second, *item.first};
                            break;
                        }
                    }
                }
                break;                              //  (a cheaper one, thrown only now: not to be thrown early)
            }
            mon.energy = energy_before;
            if (!res.has_value() && going_down()){  //  (anything that lights up, see throw())
                size_t best = 0;
                for (size_t c = 1; c < early.size(); c++){
                    if (Battle::damage(*early[c].first, mon, *foe) > Battle::damage(*early[best].first, mon, *foe)){
                        best = c;
                    }
                }
                res = Aim{early[best].second, *early[best].first};
            }
        }
    }
    m_aim_has_key = true;
    m_aim_key = key;
    m_aim_result = res;
    return res;
}


//  ---------------------------------------------------------------------
//  Giving up
//  ---------------------------------------------------------------------

//  An attack is coming and we have no shield. (true, why) when that ends the fight: this is our last
//  Pokémon, its HP was read from its own bar and the foe's hardest charged attack knocks it out.
std::pair<bool, QString> Fight::doomed(){
    const std::pair<bool, QString> lost = doomed_inner();
    return lost.first ? std::make_pair(true, lost.second) : std::make_pair(false, QString());
}

//  Why doomed() says that the fight is not over (for the log; '' when it is over).
QString Fight::fights_on(){
    const std::pair<bool, QString> lost = doomed_inner();
    return lost.first ? QString() : lost.second;
}

std::pair<bool, QString> Fight::doomed_inner(){
    if (!foe.has_value()){
        return {false, "the foe is not known"};
    }
    if (my_shields > 0){
        return {false, QString("we have %1 shield(s) left by our count").arg(my_shields)};
    }
    if (alive().size() != 1){
        return {false, QString("%1 of ours can still fight by our count").arg(alive().size())};
    }
    if (!me_mon().sure){                            //  (no fight is given up on the stats of a Pokémon that may be another one)
        return {false, "it is not certain that " + me_mon().label() + " is on the field"};
    }
    if (!hp_sure()){
        return {false, QString("the HP of %1 is not sure (read from its bar %2 time(s), last %3, taken to be %4)")
            .arg(me_mon().label()).arg(my_reads).arg(percent(my_read), percent(my_hp))};
    }
    //  Which attack comes is not known: only when EVERY attack the foe can pay for knocks ours out is the
    //  fight over. In doubt the fight goes on.
    const std::vector<Move> moves = Battle::can_throw(*foe, threw_with());
    std::vector<std::pair<int, QString>> hits;
    for (const Move& m : moves){
        hits.emplace_back(Battle::damage(m, *foe, me_mon()), m.name);
    }
    std::sort(hits.begin(), hits.end());
    int dmg = hits.front().first;
    QString name = hits.front().second;
    if (dmg < me_mon().hp){
        return {false, foe->label() + "'s " + name + QString(" does %1, ").arg(dmg) + me_mon().label() + " has " + hp_text(me_mon()) + " HP"
            + (moves.size() < foe->charged.size() ? " (its other attack costs more energy than it can have)" : "")};
    }
    dmg = hits.back().first;
    name = hits.back().second;
    return {true, me_mon().label() + " is our last Pokémon, it has " + hp_text(me_mon()) + " HP and no shield, and "
        + foe->label() + "'s " + name + QString(" does %1").arg(dmg)
        + (hits.size() > 1 ? " (and " + hits.front().second + QString(" %1)").arg(hits.front().first) : QString())};
}

//  Is our HP known well enough to give a fight up on it?
bool Fight::hp_sure() const{
    return my_reads >= 2 && std::abs(my_read - my_hp) <= 0.10;
}

//  The plain fight, our last Pokémon against `foes` of theirs that can still fight. (true, why) when
//  there are two or more of them and ours loses the duel it is in.
std::pair<bool, QString> Fight::hopeless(int foes){
    if (foes < 2 || !foe.has_value() || alive().size() != 1 || !hp_sure() || !me_mon().sure){
        return {false, QString()};
    }
    Mon mine = me_mon();
    Mon theirs = *foe;
    int next_cost = 100;
    bool any = false;
    const int have = energy();
    for (const Move& m : mine.charged){
        if (m.energy > have){
            if (!any || m.energy - 1 < next_cost){
                next_cost = m.energy - 1;
            }
            any = true;
        }
    }
    mine.energy = any ? next_cost : 100;
    theirs.energy = 0;
    const std::pair<double, double> result = Battle::simulate(mine, theirs, my_shields, foe_shields);
    if (result.first > 0){
        return {false, QString()};
    }
    return {true, me_mon().label() + " (" + percent(my_hp) + " HP) is our last Pok\u00e9mon and loses to " + foe->label()
        + " (" + percent(foe_hp) + " HP, it would keep " + percent(result.second) + QString("), and %1 more ").arg(foes - 1)
        + (foes == 2 ? "is" : "are") + " waiting"};
}

//  Is our HP so low that a few fast attacks of the foe knock us out?
bool Fight::low_hp() const{
    if (!foe.has_value()){
        return false;
    }
    const double low = std::max(GOING_DOWN_HP * me_mon().max_hp, (double)(GOING_DOWN_FAST * Battle::damage(foe->fast, *foe, me_mon())));
    return me_mon().hp <= low;
}

//  The one of ours that does clearly better than `mine` in the duel with the foe, when ours loses it.
std::optional<LeadSwitch> Fight::better_one(double mine, const std::function<double(const Mon&)>& score, bool say_stays) const{
    std::vector<int> others;                        //  the tiles on the right: the others that can still fight, in party order
    for (const Mon& m : team){
        if (m.pos != me && dead.count(m.pos) == 0){
            others.push_back(m.pos);
        }
    }
    std::pair<int, double> picked = {-1, 0.0};
    for (size_t c = 0; c < others.size(); c++){
        const Mon& m = team[(size_t)others[c]];
        if (m.species.isEmpty() || m.hp <= 0){
            continue;
        }
        const double s = score(m);
        if (picked.first < 0 || s > picked.second){
            picked = {(int)c, s};
        }
    }
    if (picked.first < 0){
        return {};
    }
    const int pos = others[(size_t)picked.first];
    if (mine >= LEAD_LOSES || picked.second - mine < LEAD_GAIN){
        if (say_stays){
            log("fight: " + me_mon().label() + " stays in against " + foe->label() + " (score " + signed_two(mine) + "; "
                + team[(size_t)pos].label() + " would score " + signed_two(picked.second) + ")");
        }
        return {};
    }
    LeadSwitch out;
    out.mon = pos;
    out.tile = picked.first;
    out.why = me_mon().label() + " loses to " + foe->label() + " (score " + signed_two(mine) + "), "
        + team[(size_t)pos].label() + " fares best against it (score " + signed_two(picked.second) + ")";
    return out;
}

//  At the start of a fight, as soon as the foe's lead is known: does our lead lose to it while another one of ours does clearly
//  better?  Then that one comes in now (a quick swap costs one turn; the energy of the lead is still nothing).  Looked at once a
//  fight, from then on duel_switch() does (13 December, build 0.3.8.6: Toxtricity stayed in against Ninetales and fainted, Oricorio
//  came in 54 s later and fared best).
std::optional<LeadSwitch> Fight::lead_switch(){
    if (lead_checked || !foe.has_value() || foe_due()){
        return {};
    }
    lead_checked = true;
    if (!dead.empty() || team.size() < 2 || me_mon().species.isEmpty()){       //  (no duel is played out with one that is not known)
        return {};
    }
    //  (the duel with 0, 1 and 2 shields on each side, on average: one way to use the shields decides less)
    const auto score = [&](const Mon& m){
        double sum = 0.0;
        for (int sh = 0; sh <= 2; sh++){
            sum += Battle::matchup(m, *foe, sh, sh);
        }
        return sum / 3.0;
    };
    return better_one(score(me_mon()), score, true);
}

//  In the middle of the fight (29 December 2026: the bot only ever switched at the start and after a faint, and Doublade fought Jellicent to the end while
//  Aerodactyl stood there with all its HP).  Asked again and again, so only with what is certain: the name of the foe, who of ours is on the field (its own
//  name box says so since it came in) and its HP from its own bar.
std::optional<LeadSwitch> Fight::duel_switch(){
    if (!foe.has_value() || foe_due() || change.has_value() || switching.has_value() || !m_box_agrees || !hp_sure()
        || me_mon().species.isEmpty() || my_hp < DUEL_SWITCH_HP || clock - m_entered_clock < DUEL_SWITCH_AFTER){
        return {};
    }
    //  The energy of the foe is counted as the most that it can have; it throws what it can pay for, so not more than its dearest attack costs.
    Mon theirs = *foe;
    double dearest = 0.0;
    for (const Move& m : theirs.charged){
        dearest = std::max(dearest, (double)m.energy);
    }
    theirs.energy = (int)std::min(energy_at(), dearest);
    const auto score = [&](const Mon& m){
        return Battle::matchup(with_energy(m.pos), theirs, my_shields, foe_shields);
    };
    return better_one(score(me_mon()), score, false);
}

void Fight::switch_tapped(int mon){
    if (mon == me || mon < 0 || mon >= (int)team.size()){
        return;
    }
    switching = mon;
    if (m_left != me){
        m_left = me;
        m_left_hp = me_mon().hp;
        m_left_hp_float = me_mon().hp_float;
        m_left_energy = m_energy[me];
        return;
    }
    //  (another tap: it was hit meanwhile and its fast attacks went on.  HP that is higher now is that of the new one: the first tap did count)
    if (me_mon().hp < m_left_hp){
        m_left_hp = me_mon().hp;
        m_left_hp_float = me_mon().hp_float;
    }
    m_left_energy = std::max(m_left_energy, m_energy[me]);
}
//  The one that leaves by a switch gets back what it had.
void Fight::give_back(){
    if (m_left == me){
        me_mon().hp = m_left_hp;
        me_mon().hp_float = m_left_hp_float;
        m_energy[me] = m_left_energy;
    }
    m_left = -1;
}
void Fight::switch_missed(){
    switching.reset();
    m_left = -1;
}

//  `mon` came in by a switch of our own (not after a faint).  When it did not after all, the name box says so and set_active() takes the
//  other one back.
void Fight::switched_to(int mon){
    switching.reset();
    if (mon == me || mon < 0 || mon >= (int)team.size()){
        return;
    }
    give_back();
    enter(mon);
    m_by_switch = true;
}

//  Are we about to faint while the foe is not?
bool Fight::going_down() const{
    return low_hp() && foe->hp > 2 * Battle::damage(me_mon().fast, me_mon(), *foe);
}

//  The charged attack the foe on the field will throw first, when earlier battles say so clearly.
std::optional<Predicted> Fight::predict_first() const{
    if (!foe.has_value() || m_threw_species.count(foe->species) != 0){
        return {};
    }
    Counts firsts;
    int total = 0;
    if (const Counts* found = find_counts(known, foe->species)){
        for (const std::pair<QString, int>& item : *found){
            if (item.first.startsWith("first:")){
                firsts.emplace_back(item.first.mid(6), item.second);
                total += item.second;
            }
        }
    }
    if (total < PREDICT_MIN){
        return {};
    }
    size_t best = 0;
    for (size_t c = 1; c < firsts.size(); c++){
        if (firsts[c].second > firsts[best].second){
            best = c;
        }
    }
    const QString mid = firsts[best].first;
    const int n = firsts[best].second;
    if (n < PREDICT_SHARE * total){
        return {};
    }
    const Move* move = nullptr;
    for (const Move& m : foe->charged){
        if (m.id == mid){
            move = &m;
            break;
        }
    }
    if (move == nullptr){
        return {};
    }
    bool can = false;
    for (const Move& m : Battle::can_throw(*foe, foe_energy())){
        if (m.id == move->id){
            can = true;
        }
    }
    if (!can){
        return {};
    }
    return Predicted{*move, n, total};
}

//  The question 'Attack incoming! Use a Protect Shield?': (use it, why).
std::pair<bool, QString> Fight::shield(std::optional<int> foes, bool ready){
    if (my_shields <= 0){
        return {false, "no shields left"};
    }
    int left = 0;
    for (const Mon& m : team){
        if (dead.count(m.pos) == 0){
            left++;
        }
    }
    const int mine = std::max(left, 1);
    const std::optional<Predicted> guess = predict_first();
    const Battle::Verdict verdict = Battle::use_shield(
        foe.has_value() ? &*foe : nullptr, me_mon(), my_shields, me_mon().hp, mine, foes, ready,
        guess.has_value() ? &guess->move : nullptr, foe_energy()
    );
    QString why = verdict.reason;
    if (guess.has_value()){
        why = "predicted " + guess->move.name + " (the first attack of " + foe->label()
            + QString(" in %1 of %2 earlier battles) - ").arg(guess->count).arg(guess->total) + why;
    }
    if (verdict.use){
        my_shields--;
    }
    return {verdict.use, why};
}

//  The Pokémon on the field fainted.
void Fight::faint(){
    dead.insert(me_mon().pos);
    me_mon().hp = 0;
    me_mon().hp_float = false;
    my_hp = 0.0;
}

std::vector<int> Fight::alive() const{
    std::vector<int> out;
    for (const Mon& m : team){
        if (dead.count(m.pos) == 0 && m.hp > 0){
            out.push_back(m.pos);
        }
    }
    return out;
}

//  Pokémon that were taken for fainted and are not: back in the count, their HP not known - full.
void Fight::revive(const std::vector<int>& mons){
    for (const int pos : mons){
        dead.erase(pos);
        Mon& m = team[(size_t)pos];
        if (m.hp <= 0){
            m.hp = m.max_hp;
            m.hp_float = m.max_hp_float;
        }
    }
}

//  'Switch in a new Pokémon?' tiles: [(cp, x)] left to right as read on the pop-up. Every Pokémon that is
//  left is a choice all the same (the tiles stand in party order), so the best one is taken, read or not.
Switched Fight::switch_in(const std::vector<std::pair<int, int>>& tiles, std::optional<int> shown_n){
    const int fainted = me;
    switching.reset();
    faint();
    std::vector<int> left = alive();
    if (shown_n.has_value() && *shown_n != 0 && *shown_n > (int)left.size()){
        //  The question shows more Pokémon than our count says are left: one was taken for fainted that is
        //  not (a missed switch, a name box read during the change). The tiles are the truth.
        std::vector<int> back;
        for (const Mon& m : team){
            if (dead.count(m.pos) != 0 && m.pos != me && (int)back.size() < *shown_n - (int)left.size()){
                back.push_back(m.pos);
            }
        }
        revive(back);
        if (!back.empty()){
            QStringList labels;
            for (const int pos : back){
                labels << team[(size_t)pos].label();
            }
            log(QString("fight: the question shows %1 Pokémon - ").arg(*shown_n) + labels.join(", ") + " did not faint after all");
        }
        left = alive();
    }
    if (left.empty()){
        //  The game asks only when one of ours can still fight: the question itself says that one is left (11 December,
        //  build 0.3.0.78: the tiles were still coming in and one was taken for fainted that was not - nothing was tapped
        //  and the countdown ran out).
        std::vector<int> back;
        for (const Mon& m : team){
            if (dead.count(m.pos) != 0 && m.pos != me){
                back.push_back(m.pos);
            }
        }
        revive(back);
        if (!back.empty()){
            QStringList labels;
            for (const int pos : back){
                labels << team[(size_t)pos].label();
            }
            log("fight: the game asks for another Pokémon - " + labels.join(", ") + " did not faint after all");
        }
        left = alive();
    }
    if (left.empty()){
        return {std::nullopt, std::nullopt, "nobody left"};
    }
    std::vector<std::pair<int, int>> shown;         //  (tile index, party place) for tiles whose CP is a Pokémon of ours
    for (const int off : {tell_apart ? 0 : 1, 1}){  //  (the CP to the point first: two of ours can be one CP apart)
        for (size_t i = 0; i < tiles.size(); i++){
            const auto has = [&](int tile_index, int pos){
                return std::any_of(shown.begin(), shown.end(), [&](const std::pair<int, int>& s){ return s.first == tile_index || s.second == pos; });
            };
            for (const int pos : left){
                if (std::abs(team[(size_t)pos].cp - tiles[i].first) <= off && !has((int)i, pos)){
                    shown.emplace_back((int)i, pos);
                    break;
                }
            }
        }
    }
    if (shown.empty() && tiles.size() == left.size()){      //  no CP read, but as many tiles as choices: in party order
        for (size_t i = 0; i < tiles.size(); i++){
            shown.emplace_back((int)i, left[i]);
        }
    }
    int best = left[0];
    QString why;
    if (foe.has_value()){
        std::vector<Mon> candidates;
        for (const int pos : left){
            candidates.push_back(team[(size_t)pos]);
        }
        const std::pair<int, double> picked = Battle::best_switch(candidates, *foe, my_shields, foe_shields);
        if (picked.first >= 0){
            best = left[(size_t)picked.first];
        }
        why = team[(size_t)best].label() + " fares best against " + foe->label() + " (score " + signed_two(picked.second);
    }else{
        why = "foe not known, taking " + team[(size_t)left[0]].label() + " (";
    }
    std::optional<int> idx;
    for (const std::pair<int, int>& s : shown){
        if (s.second == best){
            idx = s.first;
            break;
        }
    }
    const bool by_cp = idx.has_value() && std::abs(tiles[(size_t)*idx].first - team[(size_t)best].cp) <= 1;
    why += (why.endsWith("(") ? QString() : QString(", ")) + (by_cp ? "by CP)" : "by party order)");
    int place = 0;
    for (size_t c = 0; c < left.size(); c++){
        if (left[c] == best){
            place = (int)c;
        }
    }
    tile = {place, (int)left.size()};
    if (left.size() < 2 && team.size() == 3){
        //  The game asks only when two are left, so two tiles are on the screen whatever our count says: the
        //  two that did not just faint, in party order.
        int where = 0;
        int index = 0;
        for (const Mon& m : team){
            if (m.pos != fainted){
                if (m.pos == best){
                    where = index;
                }
                index++;
            }
        }
        tile = {where, 2};
    }
    switch_seen = seen;
    enter(best);
    return {idx, best, why};
}

void Fight::enter(int mon, bool keep_hp){
    Mon& m = team[(size_t)mon];
    m_before = me;
    m_came_mon = mon;
    m_came_hp = m.hp;
    m_came_hp_float = m.hp_float;
    me = mon;
    m_entered_at = seen;
    m_entered_clock = clock;
    m_box_agrees = false;
    m_other_cp.reset();
    m_left = -1;
    switching.reset();                              //  (somebody came in: no tap is waited for any more, whoever it was for)
    m_by_switch = false;
    m_paid_at = -1000.0;
    my_reads = 0;
    m_aim_has_key = false;
    m_aim_result.reset();
    if (!keep_hp){
        my_hp = m.hp_frac();
    }
    button_slots[0].reset();
    button_slots[1].reset();
    labels_ok = false;
    need_labels = true;
    label_tries = 0;
    lit[0] = false;
    lit[1] = false;
    one = false;
    m_pending_me.reset();
    apply_own_moves();
}

//  The moves of earlier fights for the one on the field: its buttons are known.  (Within a fight the buttons are read again each
//  time one comes in, as the Python fight did.)
void Fight::apply_own_moves(){
    const auto it = moves_before.find(me);
    if (it == moves_before.end() || it->second.isEmpty() || it->second.size() > 2){
        return;
    }
    std::vector<Move> moves;
    for (const QString& id : it->second){
        Move m;
        if (!Battle::move_by_id(id, m) || !m.charged()){
            return;
        }
        moves.push_back(m);
    }
    me_mon().charged = moves;
    button_slots[0] = it->second.at(0);
    if (it->second.size() > 1){
        button_slots[1] = it->second.at(1);
    }else{
        button_slots[1].reset();
    }
    one = it->second.size() == 1;
    labels_ok = true;
    need_labels = false;
    label_tries = 0;
    m_aim_has_key = false;
}

//  The buttons of the one on the field were read (or found the other way round): kept for the fights to come.
void Fight::remember_own_moves(){
    QStringList ids;
    for (const std::optional<QString>& slot : button_slots){
        if (slot.has_value() && !slot->isEmpty()){
            ids << *slot;
        }
    }
    if (ids.isEmpty() || (ids.size() == 1) != one){
        return;
    }
    if (!me_mon().sure || !std::all_of(ids.begin(), ids.end(), [&](const QString& id){ return Battle::can_have(me_mon().species, id); })){
        return;                                     //  (27 December 2026: the buttons of a Kecleon were kept as those of the Raichu in mind)
    }
    const auto it = own_moves.find(me);
    if (it == own_moves.end() || it->second != ids){
        own_moves[me] = ids;
        own_learned = true;
    }
}

void Fight::know_moves(const std::map<int, QStringList>& moves){
    for (const auto& item : moves){
        if (item.first >= 0 && item.first < (int)team.size()){
            own_moves[item.first] = item.second;
            moves_before[item.first] = item.second;
            if (item.first != me){              //  (the others: their moves count in the duels of the switches)
                std::vector<Move> list;
                for (const QString& id : item.second){
                    Move m;
                    if (Battle::move_by_id(id, m) && m.charged()){
                        list.push_back(m);
                    }
                }
                if (!list.empty() && list.size() == (size_t)item.second.size()){
                    team[(size_t)item.first].charged = list;
                }
            }
        }
    }
    apply_own_moves();
}


//  ---------------------------------------------------------------------
//  The test: the fights of battle_fight.py
//  ---------------------------------------------------------------------

namespace{

QJsonValue number_or_null(const std::optional<double>& value){
    return value.has_value() ? QJsonValue(*value) : QJsonValue(QJsonValue::Null);
}
QJsonValue string_or_null(const std::optional<QString>& value){
    return value.has_value() ? QJsonValue(*value) : QJsonValue(QJsonValue::Null);
}

bool same(const QJsonValue& a, const QJsonValue& b){
    if (a.isDouble() && b.isDouble()){
        const double x = a.toDouble();
        const double y = b.toDouble();
        return x == y || std::abs(x - y) <= 1e-9 * std::max(1.0, std::max(std::abs(x), std::abs(y)));
    }
    if (a.type() != b.type()){
        return false;
    }
    if (a.isArray()){
        const QJsonArray x = a.toArray();
        const QJsonArray y = b.toArray();
        if (x.size() != y.size()){
            return false;
        }
        for (qsizetype c = 0; c < x.size(); c++){
            if (!same(x[c], y[c])){
                return false;
            }
        }
        return true;
    }
    if (a.isObject()){
        const QJsonObject x = a.toObject();
        const QJsonObject y = b.toObject();
        if (x.keys() != y.keys()){
            return false;
        }
        for (const QString& key : x.keys()){
            if (!same(x.value(key), y.value(key))){
                return false;
            }
        }
        return true;
    }
    return a == b;
}

QString compact(const QJsonValue& value){
    return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
}

std::optional<double> optional_number(const QJsonValue& value){
    if (value.isNull() || value.isUndefined()){
        return {};
    }
    return value.toDouble();
}
std::optional<int> optional_int(const QJsonValue& value){
    if (value.isNull() || value.isUndefined()){
        return {};
    }
    return value.toInt();
}

Features features_of(const QJsonObject& f){
    Features out;
    out.hud = f.value("hud").toBool();
    out.white = f.value("white").toBool();
    out.versus = f.value("versus").toBool();
    out.ring = f.value("ring").toBool();
    out.result = f.value("result").toBool();
    out.done = f.value("done").toBool();
    const QJsonArray hp = f.value("hp").toArray();
    out.hp_me = optional_number(hp.at(0));
    out.hp_foe = optional_number(hp.at(1));
    const QJsonObject shields = f.value("shields").toObject();
    out.shields_me = optional_int(shields.value("me"));
    out.shields_foe = optional_int(shields.value("foe"));
    const QJsonArray ready = f.value("ready").toArray();
    out.lit[0] = ready.at(0).toBool();
    out.lit[1] = ready.at(1).toBool();
    out.one = f.value("one").toBool();
    const QJsonObject balls = f.value("balls").toObject();
    if (balls.contains("me")){
        const QJsonArray me = balls.value("me").toArray();
        out.has_balls = true;
        out.balls[0] = me.at(0).toInt();
        out.balls[1] = me.at(1).toInt();
    }
    return out;
}

bool mon_of(const QJsonObject& spec, Mon& out){
    Battle::MonSpec s;
    s.species = spec.value("species").toString();
    s.shadow = spec.value("shadow").toBool();
    s.pos = spec.value("pos").toInt();
    s.level = spec.value("level").toDouble();
    std::vector<int> ivs;
    for (const QJsonValue& v : spec.value("ivs").toArray()){
        ivs.push_back(v.toInt());
    }
    s.ivs = ivs;
    s.fast = spec.value("fast").toString();
    QStringList charged;
    for (const QJsonValue& v : spec.value("charged").toArray()){
        charged << v.toString();
    }
    s.charged = charged;
    if (!Battle::make_mon(s, out)){
        return false;
    }
    out.atk = spec.value("atk").toDouble();
    out.dfn = spec.value("dfn").toDouble();
    out.max_hp = spec.value("max_hp").toDouble();
    out.hp = spec.value("hp").toDouble();
    out.cp = spec.value("cp").toInt();
    out.hp_float = spec.value("hp_float").toBool();
    out.max_hp_float = spec.value("max_hp_float").toBool();
    return true;
}

Known known_of(const QJsonArray& array){
    Known out;
    for (const QJsonValue& item : array){
        const QJsonArray pair = item.toArray();
        Counts counts;
        for (const QJsonValue& c : pair.at(1).toArray()){
            const QJsonArray kv = c.toArray();
            counts.emplace_back(kv.at(0).toString(), kv.at(1).toInt());
        }
        out.emplace_back(pair.at(0).toString(), counts);
    }
    return out;
}

QJsonArray known_json(const Known& known){
    QJsonArray out;
    for (const std::pair<QString, Counts>& item : known){
        QJsonArray counts;
        for (const std::pair<QString, int>& c : item.second){
            counts.append(QJsonArray{c.first, c.second});
        }
        out.append(QJsonArray{item.first, counts});
    }
    return out;
}

QJsonArray strings_json(const QStringList& list){
    QJsonArray out;
    for (const QString& s : list){
        out.append(s);
    }
    return out;
}

QJsonArray snap(const Fight& f){
    const Mon& me = f.me_mon();
    QJsonArray mine;
    for (const Move& m : me.charged){
        mine.append(m.id);
    }
    QJsonArray dead;
    for (const int pos : f.dead){
        dead.append(pos);
    }
    QJsonArray charged;
    if (f.foe.has_value()){
        for (const Move& m : f.foe->charged){
            charged.append(m.id);
        }
    }
    return QJsonArray{
        me.pos, f.my_hp, f.foe_hp, f.my_shields, f.foe_shields, f.lit[0], f.lit[1],
        string_or_null(f.button_slots[0]), string_or_null(f.button_slots[1]), f.labels_ok, f.need_labels, f.label_tries,
        f.foe.has_value() ? QJsonValue(f.foe->species) : QJsonValue(QJsonValue::Null),
        f.foe_cp.has_value() ? QJsonValue(*f.foe_cp) : QJsonValue(QJsonValue::Null),
        f.foe.has_value() ? QJsonValue(charged) : QJsonValue(QJsonValue::Null),
        f.foe.has_value() ? QJsonValue(f.foe->hp) : QJsonValue(QJsonValue::Null),
        me.hp, dead, f.throws, f.clock, f.tile.first, f.tile.second, f.learned, (double)f.since_foe, f.energy(),
        number_or_null(f.foe_energy()), f.one, mine,
    };
}

QJsonObject internals(const Fight& f){
    QJsonObject out;
    out.insert("foe_e", QJsonArray{f.foe_e_base, f.foe_e_mark});
    out.insert("foe_e_ok", f.foe_e_ok);
    out.insert("change", number_or_null(f.change));
    out.insert("read_at", f.read_at);
    out.insert("threw", f.has_threw ? QJsonValue(QJsonArray{number_or_null(f.threw_had), f.threw_cost}) : QJsonValue(QJsonValue::Null));
    out.insert("balls", QJsonArray{f.balls_red, f.balls_rows});
    out.insert("seen", (double)f.seen);
    out.insert("balls_at", (double)f.balls_at);
    out.insert("named_at", (double)f.named_at);
    out.insert("my_reads", f.my_reads);
    out.insert("my_read", f.my_read);
    out.insert("switch_seen", f.switch_seen.has_value() ? QJsonValue((double)*f.switch_seen) : QJsonValue(QJsonValue::Null));
    out.insert("known", known_json(f.known));
    QStringList species = f.foe_seen.keys();
    species.sort();
    QJsonArray foe_seen;
    for (const QString& s : species){
        foe_seen.append(QJsonArray{s, strings_json(f.foe_seen.value(s))});
    }
    out.insert("foe_seen", foe_seen);
    QJsonArray alive;
    for (const int pos : f.alive()){
        alive.append(pos);
    }
    out.insert("alive", alive);
    return out;
}

//  What the port answers to one call of the file, as the file has it; "known" is false for a call that
//  this port has not got.
QJsonValue answer(Fight& fight, const QString& call, const QJsonArray& args, const std::vector<Features>& feats,
    bool& known){
    known = true;
    if (call == "see"){
        fight.see(feats[(size_t)args.at(0).toInt()]);
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "set_foe"){
        return fight.set_foe(args.at(0).toString(), optional_int(args.at(1)));
    }
    if (call == "set_active"){
        fight.set_active(optional_int(args.at(0)));
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "set_buttons"){
        fight.set_buttons(args.at(0).toString(), args.at(1).toString());
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "throw"){
        const std::optional<Thrown> t = fight.throw_now();
        return t.has_value() ? QJsonValue(QJsonArray{t->button, t->move.id, t->why}) : QJsonValue(QJsonValue::Null);
    }
    if (call == "aim"){
        const std::optional<Aim> a = fight.aim();
        return a.has_value() ? QJsonValue(QJsonArray{a->button, a->move.id}) : QJsonValue(QJsonValue::Null);
    }
    if (call == "shield"){
        const std::pair<bool, QString> r = fight.shield(optional_int(args.at(0)), args.at(1).toBool());
        return QJsonArray{r.first, r.second};
    }
    if (call == "foe_threw"){
        fight.foe_threw(args.at(0).toBool());
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "foe_used"){
        const std::optional<Move> m = fight.foe_used(args.at(0).toString());
        return m.has_value() ? QJsonValue(m->id) : QJsonValue(QJsonValue::Null);
    }
    if (call == "fought"){
        fight.fought(args.at(0).toDouble());
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "read_names"){
        fight.read_names(args.at(0).isNull() ? QString() : args.at(0).toString());
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "buttons_swapped"){
        fight.buttons_swapped(args.at(0).toInt());
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "switch"){
        std::vector<std::pair<int, int>> tiles;
        for (const QJsonValue& t : args.at(0).toArray()){
            tiles.emplace_back(t.toArray().at(0).toInt(), t.toArray().at(1).toInt());
        }
        const Switched r = fight.switch_in(tiles, optional_int(args.at(1)));
        return QJsonArray{r.tile.has_value() ? QJsonValue(*r.tile) : QJsonValue(QJsonValue::Null),
            r.mon.has_value() ? QJsonValue(*r.mon) : QJsonValue(QJsonValue::Null), r.why};
    }
    if (call == "doomed"){
        const std::pair<bool, QString> r = fight.doomed();
        return QJsonArray{r.first, r.second};
    }
    if (call == "fights_on"){
        return fight.fights_on();
    }
    if (call == "hopeless"){
        const std::pair<bool, QString> r = fight.hopeless(args.at(0).toInt());
        return QJsonArray{r.first, r.second};
    }
    if (call == "predict_first"){
        const std::optional<Predicted> p = fight.predict_first();
        return p.has_value() ? QJsonValue(QJsonArray{p->move.id, p->count, p->total}) : QJsonValue(QJsonValue::Null);
    }
    if (call == "misc"){
        QJsonArray moves;
        for (int i = 0; i < 2; i++){
            const Move* m = fight.move_of(i);
            moves.append(m != nullptr ? QJsonValue(m->id) : QJsonValue(QJsonValue::Null));
        }
        QJsonArray alive;
        for (const int pos : fight.alive()){
            alive.append(pos);
        }
        return QJsonArray{fight.energy(), number_or_null(fight.foe_energy()), number_or_null(fight.threw_with()),
            fight.foe_due(), moves, alive};
    }
    if (call == "faint"){
        fight.faint();
        return QJsonValue(QJsonValue::Null);
    }
    if (call == "state"){
        return state(features_of(args.at(0).toObject()));
    }
    known = false;
    return QJsonValue();
}

}   //  namespace

//  27 December 2026: one of ours whose name could not be read on the party screen.  The fight goes on with it - it attacks with what its buttons say,
//  the others are chosen as before - and what is learned of it is kept only when it is certain who it is.
static int check_unknown(QStringList& report){
    int wrong = 0;
    const auto check = [&](bool fine, const QString& what){
        if (!fine){
            wrong++;
            report << "FAILED: one of ours is not known: " + what;
        }
    };
    const auto team_of = [&](const std::vector<Battle::PartyTile>& tiles){
        QStringList notes;
        return Battle::party_on_screen(tiles, {}, {}, notes);
    };
    const auto picture = [](Fight& f, bool left, bool right, bool one = false, double hp = 0.8){
        Features feat;
        feat.hud = true;
        feat.hp_me = hp;
        feat.hp_foe = 0.9;
        feat.lit[0] = left;
        feat.lit[1] = right;
        feat.one = one;
        f.see(feat);
    };
    const std::vector<Battle::PartyTile> middle = {{"TOXTRICITY", 1498}, {"NYY", 1468}, {"ORICORIO", 1497}};     //  (two of them one CP apart, as that day)
    const std::vector<Battle::PartyTile> first = {{"NYY", 1468}, {"TOXTRICITY", 1498}, {"ORICORIO", 1497}};
    {
        Fight f(team_of(first));
        check(f.team.size() == 3 && f.team[0].species.isEmpty() && f.team[0].cp == 1468 && !f.team[0].sure && f.team[0].hp > 50 && f.team[1].sure,
              "the party is not made with a stand-in for the one tile");
        check(f.set_foe("Azumarill"), "the foe is not in the data");
        check(!f.lead_switch().has_value(), "a duel is played out with a lead that is not known");
        for (int i = 0; i < 4; i++){
            picture(f, true, true);
            check(!f.throw_now().has_value() && !f.held_back.isEmpty(), "an attack is thrown before the names under the buttons were read");
        }
        f.set_buttons("GYRO BALL", "WILD CHARGE");
        picture(f, false, true);
        const std::optional<Thrown> t = f.throw_now();
        check(t.has_value() && t->button == 1 && t->move.id == "WILD_CHARGE" && t->move.type == "electric",
              "the attack that its button names is not thrown: " + (t.has_value() ? t->move.name : f.held_back));
        check(!f.own_learned && f.own_moves.empty(), "its buttons are kept, and nobody knows whose they are");
        const std::pair<bool, QString> use = f.shield(3, false);
        check(!use.second.isEmpty(), "the shield question gets no answer");
        //  The name box tells: it is known from here on, and what its buttons say is kept.
        f.name_mine("Togedemaru", 1468);
        check(f.me_mon().species == "togedemaru" && f.me_mon().sure && f.me_mon().pos == 0 && f.labels_ok && f.my_hp > 0.7
              && std::abs(f.me_mon().hp_frac() - f.my_hp) < 0.02, "the name box says Togedemaru, and it is " + f.me_mon().label());
        check(f.own_moves.count(0) == 1 && f.own_moves[0] == QStringList({"GYRO_BALL", "WILD_CHARGE"}), "the buttons of Togedemaru are not kept");
        f.name_mine("Seismitoad", 1498);
        check(f.team[1].species == "toxtricity" && f.me == 0, "a name box that says something else changes one that is certain");
    }
    {                                               //  the names under the buttons are never read: what is lit is thrown, after a while
        for (const bool one : {false, true}){
            Fight f(team_of(first));
            f.set_foe("Altaria");
            for (int i = 0; i < 2 * LABEL_TRIES && f.need_labels; i++){
                picture(f, !one, one, one);
                f.set_buttons(QString(), "NOT VERY EFFECTIVE");
            }
            picture(f, true, one, one);
            const std::optional<Thrown> t = f.throw_now();
            check(!f.need_labels && t.has_value() && !t->move.name.isEmpty(), QString("with %1 whose name is not read its attack is never thrown: ")
                .arg(one ? "one button" : "two buttons") + f.held_back);
        }
        Fight f(team_of(first));
        f.set_foe("Altaria");
        for (int i = 0; i < 2 * LABEL_TRIES && f.need_labels; i++){
            f.set_buttons("GYRO BALL", QString());
        }
        picture(f, false, true);
        const std::optional<Thrown> t = f.throw_now();
        check(t.has_value() && t->button == 1 && t->move.id != "GYRO_BALL" && f.move_of(0) != nullptr && f.move_of(0)->id == "GYRO_BALL",
              "with one of two names read the other button is not its own");
        f.name_mine("Togedemaru", 1468);            //  (with one name read its buttons are read again)
        check(f.me_mon().species == "togedemaru" && f.need_labels && f.me_mon().charged.size() == 2 && f.own_moves.empty(), "the attacks of Togedemaru are not read again");
        Fight g(team_of(first));                    //  one attack: its button is in the middle, its name read as two halves
        g.set_foe("Altaria");
        picture(g, true, false, true);
        g.set_buttons("POWER-UP", "PUNCH");
        const std::optional<Thrown> p = g.throw_now();
        check(p.has_value() && p->move.id == "POWER_UP_PUNCH" && g.own_moves.empty(), "the button in the middle is not thrown for what it says");
        picture(g, true, true);                     //  (two buttons after all)
        g.need_labels = true;
        g.set_buttons("GYRO BALL", "WILD CHARGE");
        check(g.move_of(0) != nullptr && g.move_of(1) != nullptr && g.move_of(0)->id == "GYRO_BALL" && g.move_of(1)->id == "WILD_CHARGE",
              "two buttons after one are not read");
    }
    {                                               //  it comes in, and another one comes in after it
        Fight f(team_of(middle));
        f.set_foe("Seismitoad");
        const std::optional<LeadSwitch> sw = f.lead_switch();
        check(sw.has_value() && sw->mon == 2 && sw->tile == 1, "Toxtricity does not make place for Oricorio when the third one is not known");
        f.set_foe("Lanturn");
        const Switched in = f.switch_in({{1468, 600}, {1497, 1100}}, 2);
        check(in.mon.has_value() && in.tile.has_value(), "nobody is chosen when one of the two that are left is not known");
        f.set_active(1468);
        check(f.me == 1, "the name box shows the CP of the one that is not known: it is taken for " + f.me_mon().label());
        picture(f, true, true);
        const Switched next = f.switch_in({{1497, 850}}, 1);
        check(next.mon == 2 && f.alive() == std::vector<int>{2}, "after it Oricorio does not come in");
        //  The last one, no shields: no fight is given up on the stats of a stand-in.
        Fight last(team_of(first));
        last.set_foe("Lanturn");
        last.dead = {1, 2};
        last.team[1].hp = last.team[2].hp = 0;
        last.my_shields = 0;
        for (int i = 0; i < 6; i++){
            picture(last, false, false, false, 0.05);
        }
        check(last.my_hp < 0.1 && !last.doomed().first && !last.hopeless(3).first, "the fight is given up without knowing who is on the field");
    }
    {                                               //  a name that is only like it: its attacks are kept when the name box says the same
        Fight f(team_of({{"TASEDEMARIT", 1468}, {"TOXTRICITY", 1498}, {"ORICORIO", 1497}}));
        check(f.me_mon().species == "togedemaru" && !f.me_mon().sure, "TASEDEMARIT (CP 1468) is not Togedemaru");
        f.set_buttons("GYRO BALL", "WILD CHARGE");
        check(f.labels_ok && f.own_moves.empty(), "the buttons of a Pokémon that is not certain are kept");
        f.name_mine("Togedemaru", 1468);
        check(f.me_mon().sure && f.labels_ok && f.own_learned && f.own_moves[0].size() == 2, "the name box says Togedemaru too, and its buttons are not kept");
        Fight g(team_of({{"TASEDEMARIT", 1468}, {"TOXTRICITY", 1498}, {"ORICORIO", 1497}}));
        g.know_moves({{0, {"GYRO_BALL", "WILD_CHARGE"}}});
        g.name_mine("Heliolisk", 1468);
        check(g.me_mon().species == "heliolisk" && !g.labels_ok && g.need_labels && g.own_moves.empty(), "it was another one, and it keeps the attacks of Togedemaru");
    }
    {                                               //  the CP of a tile was not read
        Fight f(team_of({{"TOXTRICITY", 1498}, {"", 0}, {"ORICORIO", 1497}}));
        f.set_foe("Lanturn");
        f.name_mine("Toxtricity", 1498);
        check(f.team[1].species.isEmpty(), "the name box of Toxtricity is taken for the one without a CP");
        f.name_mine("Toxtricity", 498);             //  (its CP was misread)
        f.set_active(498);
        check(f.team[1].species.isEmpty() && f.me == 0, "the CP of Toxtricity is misread, and the one without a CP is taken for a second Toxtricity");
        f.name_mine("Togedemaru", 1468);
        f.set_active(1468);
        check(f.team[1].species == "togedemaru" && f.team[1].cp == 1468 && f.me == 1, "the name box shows one that is none of the others: it is not taken for the "
              "tile without a CP");
    }
    {                                               //  the tap on its tile did not count, the one before it is still there: it has its full HP when it does come in
        Fight f(team_of({{"TOXTRICITY", 1498}, {"NYY", 1461}, {"ORICORIO", 1497}}));
        f.switched_to(1);
        f.name_mine("Snorlax", 1461);
        f.set_active(1498);
        check(f.me == 0 && f.team[1].species == "snorlax" && std::abs(f.team[1].hp_frac() - 1.0) < 0.01,
              QString("a Snorlax that did not fight yet has %1 of its HP").arg(f.team[1].hp_frac()));
    }
    {                                               //  the team in mind may be another one (its CPs are not taken for those of the party): the name box tells
        std::vector<Mon> mind = *Battle::team_from_party({{"Raichu", 1484}, {"Stunfisk", 1471}, {"Lapras", 1489}}, {});
        for (Mon& m : mind){
            m.sure = false;
            m.cp = 0;
        }
        Fight f(mind);
        f.set_foe("Altaria");
        f.one = true;
        f.set_buttons("THUNDER", "PUNCH");
        check(f.own_moves.empty(), "what its button says is kept for the Raichu in mind");
        f.name_mine("Kecleon", 1495);
        f.set_active(1495);
        f.set_buttons("THUNDER", "PUNCH");
        check(f.me == 0 && f.me_mon().species == "kecleon" && f.me_mon().cp == 1495 && f.own_moves.size() == 1 && f.own_moves[0] == QStringList{"THUNDER_PUNCH"},
              "the name box says Kecleon, and it is " + f.me_mon().label());
        f.name_mine("Lapras", 1489);                //  (and this one is there, with its own CP)
        f.set_active(1489);
        check(f.me == 2 && f.me_mon().sure && f.team[1].species == "stunfisk" && !f.team[1].sure, "the name box says Lapras, and on the field is " + f.me_mon().label());
    }
    {                                               //  a move that the species cannot have is that of another one: thrown, and not kept
        Fight f(*Battle::team_from_party({{"Raichu", 1484}, {"Stunfisk", 1471}, {"Lapras", 1489}}, {}));
        f.one = true;
        f.set_buttons("ICE", "BEAM");
        check(f.labels_ok && f.me_mon().charged[0].id == "ICE_BEAM" && !f.own_learned && f.own_moves.empty(), "Ice Beam is kept as the attack of a Raichu");
    }
    {                                               //  the screen does not say which form it is: a Galarian Stunfisk is "Stunfisk", and keeps its own attack
        Fight f(*Battle::team_from_party({{"Stunfisk", 1471}, {"Raichu", 1484}, {"Lapras", 1489}}, {}));
        f.one = true;
        f.set_buttons("ROCK", "SLIDE");
        check(f.labels_ok && f.own_learned && f.own_moves[0] == QStringList{"ROCK_SLIDE"}, "Rock Slide is not kept as the attack of a (Galarian) Stunfisk");
    }
    {                                               //  the button says WEATHER BALL: that of the species, not the one of ice
        Fight f(*Battle::team_from_party({{"Pelipper", 1490}, {"Stunfisk", 1471}, {"Lapras", 1489}}, {}));
        f.one = true;
        f.set_buttons("WEATHER", "BALL");
        check(f.me_mon().charged[0].id == "WEATHER_BALL_WATER" && f.own_learned, "WEATHER BALL of a Pelipper is " + f.me_mon().charged[0].name);
    }
    {                                               //  the duels with a stand-in come to an end
        const Battle::Mon some = Battle::stand_in(0, 1468);
        Battle::Mon foe;
        check(Battle::foe_from_text("Lanturn", false, foe), "Lanturn is not in the data");
        const double score = Battle::matchup(some, foe);
        check(score > -1.01 && score < 1.01, QString("a stand-in scores %1").arg(score));
    }
    return wrong;
}

//  29 December 2026: Toxtricity (CP 1498), Doublade (1497) and Aerodactyl (1496) are one CP apart.  The tap on the tile of Doublade did not count, and the name
//  box of Toxtricity was taken for that of Doublade.
static int check_switches(QStringList& report){
    int wrong = 0;
    const auto check = [&](bool fine, const QString& what){
        if (!fine){
            wrong++;
            report << "FAILED: three of ours are one CP apart: " + what;
        }
    };
    const std::optional<std::vector<Mon>> party = Battle::team_from_party({{"Toxtricity", 1498}, {"Doublade", 1497}, {"Aerodactyl", 1496}}, {});
    check(party.has_value() && party->size() == 3, "the party is not made from the data");
    if (wrong != 0){
        return wrong;
    }
    //  (`red`: the red Poké Balls of ours, -1: they are not on the picture; `lit`: both buttons)
    const auto pictures = [](Fight& f, int n, double hp, int red = -1, bool lit = false){
        for (int i = 0; i < n; i++){
            Features feat;
            feat.hud = true;
            feat.hp_me = hp;
            feat.hp_foe = 0.9;
            feat.has_balls = red >= 0;
            feat.balls[0] = std::max(red, 0);
            feat.balls[1] = 3 - feat.balls[0];
            feat.lit[0] = feat.lit[1] = lit;
            f.see(feat);
        }
    };
    {                                               //  who is on the field: the name, else the CP to the point read twice
        Fight f(*party);
        pictures(f, 3, 0.9);
        f.set_active(1497, "Toxtricity");
        check(f.me == 0 && f.named == 1, "a digit of the CP is misread, the name says Toxtricity");
        f.set_active(1496, "Toxtricity");
        f.set_active(1495, "Toxtricity");
        check(f.me == 0 && f.named == 3, "a digit of the CP is misread as that of Aerodactyl, the name says Toxtricity");
        f.named = 1;
        f.set_active(1497);
        check(f.me == 0 && f.named == 1, "the CP of Doublade without a name is believed at once");
        f.set_active(1498);
        f.set_active(1497);
        check(f.me == 0, "the CP of Doublade was not read twice in a row");
        f.set_active(1497);
        check(f.me == 1 && f.dead.empty(), "the CP of Doublade was read twice");
        f.set_active(1496, "Aerodactyl");
        check(f.me == 2 && f.dead.empty(), "the name box says Aerodactyl");
        f.set_active(1498, "Aerodactyl");
        check(f.me == 2, "the CP is misread as that of Toxtricity, the name says Aerodactyl");
        f.set_active(1493, "Doublade");
        check(f.me == 1, "the CP is nobody's and the name says Doublade");
        f.set_active(1493, "Azumarill");
        f.set_active(std::nullopt, "Azumarill");
        f.set_active(std::nullopt);
        check(f.me == 1 && f.dead.empty(), "a name box that is nobody's changes who is on the field");
    }
    {                                               //  the same CP twice, and one of the two has fainted
        std::vector<Mon> two = *party;
        two[2].cp = 1498;
        Fight f(two);
        pictures(f, 3, 0.9);
        f.set_active(1497, "Doublade");
        f.dead = {0};
        f.set_active(1498);
        f.set_active(1498);
        check(f.me == 2 && f.dead == std::set<int>{0}, "the CP is that of one that fainted and of one that did not");
        Fight same(two);                            //  the one that leaves and the one that comes in have the same CP: without a name it says nothing
        pictures(same, 3, 0.9);
        same.switch_tapped(2);
        same.set_active(1498);
        same.set_active(1498);
        check(same.me == 0 && same.named == 0 && same.switching == std::optional<int>(2), "the CP is that of the one that leaves and of the one that comes in");
        Fight next(two);                            //  ... and here it does: the third one is on the field, one CP lower
        pictures(next, 3, 0.9);
        next.set_active(1497, "Doublade");
        next.switch_tapped(2);
        next.set_active(1498);
        check(next.me == 2 && !next.switching.has_value(), "the CP is that of the one whose tile was tapped (and of another one, that was not on the field)");
        two[0].cp = 1400;                           //  a misread CP, next to that of one that fainted and next to that of one that did not
        two[1].cp = 1498;
        two[2].cp = 1496;
        Fight other(two);
        pictures(other, 3, 0.9);
        other.dead = {1};
        other.set_active(1497);
        check(other.me == 2 && other.dead == std::set<int>{1}, "the CP is next to that of one that fainted and next to that of one that did not");
    }
    {                                               //  a tap that counted late, or one of the player: the one that leaves keeps the HP that it had
        Fight f(*party);
        pictures(f, 3, 0.9);
        f.set_active(1497, "Doublade");
        f.set_active(1497, "Doublade");
        pictures(f, 5, 0.5);
        const int had = (int)f.team[1].hp;
        f.set_active(1496, "Aerodactyl");
        check(f.me == 2 && f.dead.empty() && had < f.team[1].max_hp && (int)f.team[1].hp == had,
              QString("Doublade left with %1 HP without a tap of ours, and has %2").arg(had).arg(f.team[1].hp));
    }
    {                                               //  a tap on a tile: nobody is on the field before the name box says so
        Fight f(*party);
        pictures(f, 3, 0.9);
        f.switch_tapped(1);
        f.set_active(1498, "Toxtricity");
        check(f.me == 0 && f.switching == std::optional<int>(1), "the tap did not count, and Doublade is taken to be there");
        f.set_active(1497, "Doublade");
        check(f.me == 1 && !f.switching.has_value() && f.dead.empty() && f.need_labels, "Doublade came in");
        f.switch_tapped(0);
        f.switch_missed();
        check(f.me == 1 && !f.switching.has_value(), "a switch that did not come through is still waited for");
    }
    for (const bool box : {true, false}){           //  one with hardly any HP leaves: it did not faint
        Fight f(*party);
        pictures(f, 3, 0.9);
        pictures(f, 6, 0.06);
        const int had = (int)f.team[0].hp;
        f.switch_tapped(2);
        if (box){
            f.set_active(1496, "Aerodactyl");
        }
        pictures(f, 6, 1.0);
        check(f.me == 2 && f.dead.empty() && (int)f.team[0].hp == had && had > 0 && f.my_hp > 0.9 && !f.switching.has_value(),
              QString("Toxtricity left with %1 HP and has %2, and it is %3 that is on the field").arg(had).arg(f.team[0].hp).arg(f.me_mon().label()));
    }
    {                                               //  ... and it is the third one that came in (the tap was on the edge of its tile)
        Fight f(*party);
        pictures(f, 3, 0.9);
        pictures(f, 6, 0.06);
        const int had = (int)f.team[0].hp;
        f.switch_tapped(2);
        f.set_active(1497, "Doublade");
        check(f.me == 1 && f.dead.empty() && (int)f.team[0].hp == had && had > 0 && !f.switching.has_value(),
              QString("Toxtricity left with %1 HP, Doublade came in, and Toxtricity has %2 (%3 fainted)").arg(had).arg(f.team[0].hp).arg(f.dead.size()));
    }
    //  On the video the bar of the new one is seen a second before its name is read: the one that left keeps its own HP.  Also when the other one came in.
    for (const double left : {0.9, 0.55, 0.3}){
        for (const double came : {1.0, 0.35}){
            for (const int n : {2, 20}){
                for (const int who : {2, 1}){
                    Fight f(*party);
                    f.set_active(1498, "Toxtricity");
                    pictures(f, 3, left);
                    const int had = (int)f.team[0].hp;
                    f.switch_tapped(2);
                    pictures(f, n, came);
                    f.set_active((*party)[(size_t)who].cp, (*party)[(size_t)who].name);
                    check(f.me == who && f.dead.empty() && (int)f.team[0].hp == had,
                          QString("Toxtricity left with %1 HP, one with %2% came in for %3 pictures, and Toxtricity has %4").arg(had).arg(100 * came).arg(n).arg(f.team[0].hp));
                }
            }
        }
    }
    {                                               //  ... and what it lost until the second tap
        Fight f(*party);
        f.set_active(1498, "Toxtricity");
        pictures(f, 3, 0.7);
        f.switch_tapped(2);
        pictures(f, 3, 0.5);
        const int had = (int)f.team[0].hp;
        f.switch_tapped(2);
        pictures(f, 20, 1.0);
        f.switch_tapped(2);                         //  (a third tap that was not needed: this is the bar of Aerodactyl)
        f.set_active(1496, "Aerodactyl");
        check(f.me == 2 && had > 0 && (int)f.team[0].hp == had, QString("Toxtricity left with %1 HP at the second tap and has %2").arg(had).arg(f.team[0].hp));
        Fight g(*party);                            //  ... and what its fast attacks earned until then
        g.set_active(1498, "Toxtricity");
        pictures(g, 3, 0.7);
        g.fought(2);
        g.switch_tapped(2);
        const int first = g.with_energy(0).energy;
        g.fought(3);
        g.switch_tapped(2);
        const int second = g.with_energy(0).energy;
        g.fought(2);
        g.set_active(1496, "Aerodactyl");
        check(g.me == 2 && first > 0 && second > first && g.with_energy(0).energy == second,
              QString("Toxtricity had %1 energy at the first tap and %2 at the second, and has %3").arg(first).arg(second).arg(g.with_energy(0).energy));
    }
    for (const int late : {-5, 0, 5}){              //  two are left, and ours faints after the tap: the last one comes in by itself
        Fight f(*party);
        f.foe_every = 50;
        f.dead = {1};
        f.team[1].hp = 0;
        f.set_active(1498, "Toxtricity");
        pictures(f, 3, 0.9, 2);
        pictures(f, 6, 0.2, 2);
        f.switch_tapped(2);
        pictures(f, 3, 0.03, 2);
        pictures(f, std::max(-late, 0), 0.03, 1);
        pictures(f, std::max(late, 0), 1.0, 2);
        pictures(f, 4, 1.0, 1);
        check(f.me == 2 && f.dead == std::set<int>{0, 1}, QString("Toxtricity fainted after the tap (its ball is grey %1 pictures after the new bar), and before a name is read %2 is on the field")
              .arg(late).arg(f.me_mon().label()));
        f.set_active(1496, "Aerodactyl");
        check(f.me == 2 && f.dead == std::set<int>{0, 1}, QString("Toxtricity fainted after the tap (its ball is grey %1 pictures after the new bar), and %2 is on the field")
              .arg(late).arg(f.me_mon().label()));
    }
    {                                               //  the tiles of the switch question: each one is its own
        for (const bool turned : {false, true}){
            for (const char* foe : {"Seismitoad", "Froslass", "Azumarill", "Talonflame"}){
                Fight f(*party);
                f.set_foe(foe);
                pictures(f, 3, 0.9);
                const std::vector<std::pair<int, int>> tiles = turned ? std::vector<std::pair<int, int>>{{1496, 600}, {1497, 1100}}
                                                                      : std::vector<std::pair<int, int>>{{1497, 600}, {1496, 1100}};
                const Switched in = f.switch_in(tiles, 2);
                check(in.mon.has_value() && in.tile.has_value() && f.me == *in.mon && tiles[(size_t)*in.tile].first == f.me_mon().cp,
                      QString("the tile that is tapped against %1 is not that of the one that is chosen").arg(foe));
            }
        }
    }
    //  In the middle of the fight.  Against Seismitoad Toxtricity loses and Aerodactyl does best.
    const auto fighting = [&](const char* foe, double hp){
        Fight f(*party);
        f.foe_every = 50;
        f.set_foe(foe);
        (void)f.lead_switch();
        f.set_active(1498, "Toxtricity");
        pictures(f, 8, hp);
        f.fought(3);
        return f;
    };
    {
        Fight f = fighting("Seismitoad", 0.8);
        const std::optional<LeadSwitch> to = f.duel_switch();
        check(to.has_value() && to->mon == 2 && to->tile == 1, "Toxtricity does not make place for Aerodactyl");
        Fight hurt = fighting("Seismitoad", 0.8);
        hurt.dead = {1};
        hurt.team[1].hp = 0;
        const std::optional<LeadSwitch> last = hurt.duel_switch();
        check(last.has_value() && last->mon == 2 && last->tile == 0, "Doublade fainted: the tile of Aerodactyl is the upper one");
        hurt.dead = {1, 2};
        hurt.team[2].hp = 0;
        check(!hurt.duel_switch().has_value(), "one that fainted is asked for");
        f.switch_tapped(2);
        check(!f.duel_switch().has_value(), "another switch is asked for while one is under way");
        check(!fighting("Lanturn", 0.8).duel_switch().has_value(), "Toxtricity wins against Lanturn and leaves");
        check(!fighting("Seismitoad", 0.1).duel_switch().has_value(), "one that is nearly down leaves");
        for (const int after : {0, 5}){             //  (a charged attack was thrown: the energy is gone, however long its button is still seen lit)
            Fight thrown = fighting("Seismitoad", 0.8);
            thrown.set_buttons((*party)[0].charged[0].name, (*party)[0].charged[1].name);
            pictures(thrown, 3, 0.8, -1, true);
            check(!thrown.duel_switch().has_value(), "Toxtricity has its attacks ready and leaves");
            const std::optional<Thrown> out = thrown.throw_now();
            check(out.has_value(), "Toxtricity has its attacks ready and does not throw one");
            pictures(thrown, after, 0.8, -1, true);
            pictures(thrown, 3, 0.8);
            const std::optional<LeadSwitch> then = thrown.duel_switch();
            check(then.has_value() && then->mon == 2, QString("Toxtricity has thrown, its button was lit on %1 more pictures, and it is taken to be nearly ready again").arg(after));
        }
        Fight early(*party);                        //  (the name box was not read since the start)
        early.foe_every = 50;
        early.set_foe("Seismitoad");
        (void)early.lead_switch();
        pictures(early, 8, 0.8);
        early.fought(3);
        check(!early.duel_switch().has_value(), "a switch without knowing who is on the field");
    }
    return wrong;
}

int run_fight_checks(const QString& golden, const QString& data, QStringList& report){
    QString error;
    if (!Battle::load_data(data, error)){
        report << "FAILED: " + error;
        return 1;
    }
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the fights of battle_fight.py are not there: " + golden;
        return 1;
    }
    const QByteArray json = qUncompress(file.readAll());
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonArray fights = root.value("fights").toArray();
    if (fights.isEmpty()){
        report << "FAILED: the file of fights of battle_fight.py is empty or not right: " + golden;
        return 1;
    }
    std::vector<Features> feats;
    for (const QJsonValue& f : root.value("feats").toArray()){
        feats.push_back(features_of(f.toObject()));
    }

    int wrong = 0;
    int steps_done = 0;
    for (qsizetype index = 0; index < fights.size(); index++){
        const QJsonObject fight_json = fights[index].toObject();
        const QJsonObject start = fight_json.value("start").toObject();
        std::vector<Mon> team;
        bool fine = true;
        for (const QJsonValue& m : start.value("team").toArray()){
            Mon mon;
            fine = fine && mon_of(m.toObject(), mon);
            team.push_back(mon);
        }
        if (!fine){
            wrong++;
            report << QString("FAILED: fight %1: a Pok\u00e9mon of the team is not in the data").arg(index);
            continue;
        }
        QStringList logs;
        Fight fight(team, [&logs](const QString& line){ logs << line; }, known_of(start.value("known").toArray()));
        fight.ask_balls = false;
        fight.tell_apart = false;
        fight.foe_every = start.value("foe_every").toInt();
        fight.shields_back = start.value("shields_back").toInt();
        const QJsonArray steps = fight_json.value("steps").toArray();
        bool broken = false;
        for (qsizetype c = 0; c < steps.size() && !broken; c++){
            const QJsonObject step = steps[c].toObject();
            const QString call = step.value("call").toString();
            logs.clear();
            bool known = false;
            const QJsonValue got = answer(fight, call, step.value("args").toArray(), feats, known);
            const QJsonValue got_log = strings_json(logs);
            const QJsonValue got_state = snap(fight);
            steps_done++;
            const char* what = nullptr;
            QJsonValue expected;
            QJsonValue shown;
            if (!known){
                what = "not in the port";
            }else if (!same(got, step.value("out"))){
                what = "the answer";
                expected = step.value("out");
                shown = got;
            }else if (!same(got_log, step.value("log"))){
                what = "the log";
                expected = step.value("log");
                shown = got_log;
            }else if (!same(got_state, step.value("st"))){
                what = "the state after it";
                expected = step.value("st");
                shown = got_state;
            }
            if (what != nullptr){
                wrong++;
                broken = true;
                if (wrong <= 12){
                    report << QString("FAILED: fight %1, step %2, %3 %4: %5 differs: battle_fight.py says %6, the port says %7")
                        .arg(index).arg(c).arg(call, compact(step.value("args")).left(200), what,
                            compact(expected).left(400), compact(shown).left(400));
                }
            }
        }
        if (!broken && !same(internals(fight), fight_json.value("final"))){
            wrong++;
            if (wrong <= 12){
                report << QString("FAILED: fight %1, at the end: battle_fight.py says %2, the port says %3").arg(index)
                    .arg(compact(fight_json.value("final")).left(500), compact(internals(fight)).left(500));
            }
        }
    }
    //  ---- checks of our own, with no answer of the Python fight: the switch at the start of a fight and the throw that finishes the
    //  foe when both sides are nearly down (13 December 2026, build 0.3.8.6: the party of that run)
    const std::optional<std::vector<Mon>> party = Battle::team_from_party(
        {{"Toxtricity", 1498}, {"Weezing", 1499}, {"Oricorio (Baile)", 1497}}, {});
    auto own = [&](bool fine, const QString& what){
        if (!fine){
            wrong++;
            report << "FAILED: " + what;
        }
    };
    own(party.has_value() && party->size() == 3, "the party Toxtricity, Weezing, Oricorio (Baile) is not made from the data");
    if (party.has_value() && party->size() == 3){
        struct Case{ const char* foe; int mon; int tile; };
        const Case cases[] = {
            {"Seismitoad", 2, 1},                   //  (ground: Toxtricity loses, Oricorio flies over it - the lower tile)
            {"Lanturn", -1, 0},                     //  (Toxtricity wins: it stays)
            {"Azumarill", -1, 0},
        };
        for (const Case& c : cases){
            Fight f(*party);
            own(f.set_foe(c.foe), QString("lead switch: the foe %1 is not in the data").arg(c.foe));
            const std::optional<LeadSwitch> sw = f.lead_switch();
            own(c.mon < 0 ? !sw.has_value() : (sw.has_value() && sw->mon == c.mon && sw->tile == c.tile),
                QString("lead switch against %1: %2 expected, %3 given").arg(c.foe)
                    .arg(c.mon < 0 ? QString("staying in") : (*party)[(size_t)c.mon].label())
                    .arg(sw.has_value() ? (*party)[(size_t)sw->mon].label() + " (tile " + QString::number(sw->tile) + ")" : QString("staying in")));
            own(!f.lead_switch().has_value(), QString("lead switch against %1: asked twice, it has to look only once").arg(c.foe));
            if (sw.has_value()){
                f.switched_to(sw->mon);
                own(f.me == sw->mon && !f.labels_ok && f.need_labels, QString("lead switch against %1: the one that came in is not on the field").arg(c.foe));
            }
        }
        {                                           //  the buttons of earlier fights: known from the start, also for the one that comes in
            Fight k(*party);
            k.know_moves({{0, {"POWER_UP_PUNCH"}}, {1, {"SLUDGE_BOMB", "DARK_PULSE"}}});
            own(k.one && k.labels_ok && !k.need_labels && k.me_mon().charged.size() == 1 && k.me_mon().charged[0].id == "POWER_UP_PUNCH",
                "known moves: Toxtricity does not start with its one button, Power-Up Punch");
            k.switched_to(1);
            own(!k.one && k.labels_ok && k.button_slots[0] == QString("SLUDGE_BOMB") && k.button_slots[1] == QString("DARK_PULSE"),
                "known moves: Weezing does not come in with Sludge Bomb / Dark Pulse on its buttons");
            own(!k.own_learned, "known moves: nothing was read, yet something is to be kept");
            Fight r(*party);
            r.one = true;
            r.set_buttons("POWER-UP", "PUNCH");
            own(r.own_learned && r.own_moves.count(0) == 1 && r.own_moves[0] == QStringList{"POWER_UP_PUNCH"},
                "known moves: the button in the middle that was read is not kept for the fights to come");
        }
        Fight f(*party);
        f.set_foe("Ninetales");
        f.lead_checked = true;
        f.me = 1;                                   //  Weezing, two buttons, nearly down; the foe too, without shields
        f.team[1].hp = 4;
        f.my_hp = 0.04;
        f.foe->hp = 1;                              //  (a fast attack would finish it too: no charged attack planned)
        f.foe_hp = 0.01;
        f.foe_shields = 0;
        f.lit[0] = true;
        const std::optional<Thrown> t = f.throw_now();
        own(t.has_value(), "both nearly down, the foe without shields: no charged attack is thrown (the energy is lost when we faint)");
        own(f.held_back.isEmpty(), "an attack that is thrown was held back: " + f.held_back);
    }
    //  ---- 24 December 2026, 16:35: who is on the field when our HP bar is misread.  Toxtricity has fainted, Weezing is on the field.
    if (party.has_value() && party->size() == 3){
        const auto pictures = [](Fight& f, int n, double hp, int red){
            for (int i = 0; i < n; i++){
                Features feat;
                feat.hud = true;
                feat.hp_me = hp;
                feat.hp_foe = 0.5;
                feat.has_balls = true;
                feat.balls[0] = red;
                feat.balls[1] = 3 - red;
                f.see(feat);
            }
        };
        const auto second = [&](Fight& f){
            f.foe_every = 50;
            f.dead = {0};
            f.team[0].hp = 0;
            f.me = 1;
            pictures(f, 60, 0.75, 2);
        };
        Fight f(*party);
        second(f);
        pictures(f, 3, 0.1, 2);                     //  (a misread, on picture after picture)
        pictures(f, 3, 0.75, 2);
        own(f.me == 1 && f.dead == std::set<int>{0} && std::abs(f.my_hp - 0.75) < 0.01,
            "our HP bar is full again and no other ball is grey: another one is taken to be on the field");
        Fight g(*party);
        second(g);
        pictures(g, 3, 0.1, 2);
        pictures(g, 1, 1.0, 1);                     //  (its ball is grey now: this one did faint)
        pictures(g, 2, 1.0, 1);
        own(g.me == 2 && g.dead == std::set<int>{0, 1}, "ours fainted and its ball is grey: the next one is not on the field");
        Fight h(*party);                            //  taken for fainted all the same: the name box and the balls say that it is there
        second(h);
        h.ask_balls = false;
        pictures(h, 3, 0.1, 2);
        pictures(h, 60, 0.75, 2);
        own(h.me == 2 && h.dead == std::set<int>{0, 1}, "the story of a Pok\u00e9mon that is taken for fainted and is not does not hold any more");
        h.ask_balls = true;
        h.set_active((*party)[1].cp);
        own(h.me == 1 && h.dead == std::set<int>{0} && h.team[1].hp > 0.7 * h.team[1].max_hp && h.team[2].hp > 0,
            "the name box shows Weezing and one ball is grey: it is still taken for fainted");
    }
    wrong += check_unknown(report);
    wrong += check_switches(report);
    report << QString("%1 fights of battle_fight.py (%2 calls): %3 differ").arg(fights.size()).arg(steps_done).arg(wrong);
    return wrong;
}


}
}
}
}
