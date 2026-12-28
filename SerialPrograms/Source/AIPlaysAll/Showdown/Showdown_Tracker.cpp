/*  AIPlaysAll Pokemon Showdown: what is known of the battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The lines are described in Pokemon Showdown's sim/SIM-PROTOCOL.md. Those of a turn come
 *  first, then the request of the next choice.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "Showdown_Tracker.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{

namespace{

constexpr uint8_t FOREVER = 255;

std::string text_of(const QJsonValue& value){
    return value.toString().toStdString();
}

//  "move: Leech Seed" and "Leech Seed": leechseed
std::string effect_id(const std::string& effect){
    const size_t colon = effect.find(": ");
    return to_showdown_id(colon == std::string::npos ? effect : effect.substr(colon + 2));
}
bool starts_with(const std::string& text, const char* start){
    return text.rfind(start, 0) == 0;
}

template <typename Type>
bool has(const std::vector<Type>& list, Type one){
    return std::find(list.begin(), list.end(), one) != list.end();
}

int stat_of(const std::string& name){
    static const char* NAMES[] = {"atk", "def", "spa", "spd", "spe", "accuracy", "evasion"};
    for (int c = 0; c < (int)STATS; c++){
        if (name == NAMES[c]){
            return c;
        }
    }
    return -1;
}
Status find_status(const std::string& name){
    return
        name == "brn" ? Status::BRN : name == "par" ? Status::PAR : name == "slp" ? Status::SLP :
        name == "frz" ? Status::FRZ : name == "psn" ? Status::PSN : name == "tox" ? Status::TOX : Status::NONE;
}
const char* status_name(Status status){
    switch (status){
    case Status::BRN: return "burned";
    case Status::PAR: return "paralyzed";
    case Status::SLP: return "asleep";
    case Status::FRZ: return "frozen";
    case Status::PSN: return "poisoned";
    case Status::TOX: return "badly poisoned";
    default: return "";
    }
}

//  What a line of the server says to do with a Pokemon as long as it is out.
Volatile find_volatile(const std::string& id){
    static const std::pair<const char*, Volatile> LIST[] = {
        {"leechseed", Volatile::LEECH_SEED}, {"torment", Volatile::TORMENT}, {"curse", Volatile::CURSE}, {"nightmare", Volatile::NIGHTMARE},
        {"attract", Volatile::ATTRACT}, {"focusenergy", Volatile::FOCUS_ENERGY}, {"dragoncheer", Volatile::DRAGON_CHEER}, {"charge", Volatile::CHARGE},
        {"aquaring", Volatile::AQUA_RING}, {"ingrain", Volatile::INGRAIN}, {"smackdown", Volatile::SMACK_DOWN}, {"saltcure", Volatile::SALT_CURE},
        {"tarshot", Volatile::TAR_SHOT}, {"octolock", Volatile::OCTOLOCK}, {"noretreat", Volatile::NO_RETREAT}, {"imprison", Volatile::IMPRISON},
        {"foresight", Volatile::FORESIGHT}, {"miracleeye", Volatile::FORESIGHT}, {"gastroacid", Volatile::GASTRO_ACID}, {"powertrick", Volatile::POWER_TRICK},
        {"flashfire", Volatile::FLASH_FIRE}, {"reflect", Volatile::REFLECT}, {"lightscreen", Volatile::LIGHT_SCREEN}, {"mist", Volatile::MIST},
        {"bide", Volatile::BIDE}, {"uproar", Volatile::UPROAR}, {"rage", Volatile::RAGE},
    };
    for (const auto& one : LIST){
        if (id == one.first){
            return one.second;
        }
    }
    return Volatile::NONE;
}

SideCondition find_condition(const std::string& id){
    static const std::pair<const char*, SideCondition> LIST[] = {
        {"reflect", SideCondition::REFLECT}, {"lightscreen", SideCondition::LIGHT_SCREEN}, {"auroraveil", SideCondition::AURORA_VEIL},
        {"safeguard", SideCondition::SAFEGUARD}, {"mist", SideCondition::MIST}, {"tailwind", SideCondition::TAILWIND}, {"luckychant", SideCondition::LUCKY_CHANT},
        {"stealthrock", SideCondition::STEALTH_ROCK}, {"spikes", SideCondition::SPIKES}, {"toxicspikes", SideCondition::TOXIC_SPIKES}, {"stickyweb", SideCondition::STICKY_WEB},
    };
    for (const auto& one : LIST){
        if (id == one.first){
            return one.second;
        }
    }
    return SideCondition::NONE;
}
Weather find_weather(const std::string& id){
    static const std::pair<const char*, Weather> LIST[] = {
        {"raindance", Weather::RAIN}, {"sunnyday", Weather::SUN}, {"sandstorm", Weather::SAND}, {"hail", Weather::HAIL}, {"snow", Weather::SNOW},
        {"snowscape", Weather::SNOW}, {"desolateland", Weather::HARSH_SUN}, {"primordialsea", Weather::HEAVY_RAIN}, {"deltastream", Weather::STRONG_WINDS},
    };
    for (const auto& one : LIST){
        if (id == one.first){
            return one.second;
        }
    }
    return Weather::NONE;
}
Terrain find_terrain(const std::string& id){
    return
        id == "electricterrain" ? Terrain::ELECTRIC : id == "grassyterrain" ? Terrain::GRASSY :
        id == "mistyterrain" ? Terrain::MISTY : id == "psychicterrain" ? Terrain::PSYCHIC : Terrain::NONE;
}

bool goes_on(M move){
    switch (move){
    case M::outrage: case M::thrash: case M::petaldance: case M::ragingfury: case M::rollout: case M::iceball:
        return true;
    default:
        return false;
    }
}
bool holds(M move){         //  Of generation 1: the other cannot do anything.
    return move == M::wrap || move == M::bind || move == M::clamp || move == M::firespin;
}
bool goes_away(M move){     //  Out of reach while it charges.
    return move == M::fly || move == M::dig || move == M::dive || move == M::bounce || move == M::phantomforce || move == M::shadowforce;
}
bool is_hidden_power(M move, const Dex& dex){
    return starts_with(dex.move(move).name, "Hidden Power");
}
bool same_move(M seen, M other, const Dex& dex){
    return seen == other || (seen == M::hiddenpower && is_hidden_power(other, dex));
}

//  One turn less, but not yet over: the server says when it is.
void one_less(uint8_t& turns){
    if (turns > 1){
        turns--;
    }
}

}


//  "|-damage|p2a: Garchomp|50/100|[from] item: Rocky Helmet|[of] p1a: Ferrothorn"
struct Tracker::Line{
    std::string tag;
    std::vector<std::string> args;
    std::vector<std::pair<std::string, std::string>> marks;

    explicit Line(const std::string& text){
        size_t from = 1;
        std::vector<std::string> parts;
        while (from <= text.size()){
            const size_t to = std::min(text.find('|', from), text.size());
            parts.push_back(text.substr(from, to - from));
            from = to + 1;
        }
        if (parts.empty()){
            return;
        }
        tag = parts[0];
        for (size_t c = 1; c < parts.size(); c++){
            const std::string& part = parts[c];
            const size_t close = part.find(']');
            if (c >= 2 && !part.empty() && part[0] == '[' && close != std::string::npos){
                std::string value = part.substr(close + 1);
                if (!value.empty() && value[0] == ' '){
                    value.erase(0, 1);
                }
                marks.emplace_back(part.substr(1, close - 1), value);
            }else{
                args.push_back(part);
            }
        }
    }
    const std::string& arg(size_t index) const{
        static const std::string NOTHING;
        return index < args.size() ? args[index] : NOTHING;
    }
    const std::string& mark(const char* name) const{
        for (const auto& one : marks){
            if (one.first == name){
                return one.second;
            }
        }
        return arg((size_t)-1);
    }
    bool marked(const char* name) const{
        for (const auto& one : marks){
            if (one.first == name){
                return true;
            }
        }
        return false;
    }
};



Tracker::Tracker(std::shared_ptr<const Dex> dex, bool random)
    : m_dex(std::move(dex))
    , m_random(random)
{}


//  ---- Who ----

Seen* Tracker::at(int side){
    const int slot = m_slot[side];
    return slot >= 0 && slot < (int)m_teams[side].size() ? &m_teams[side][slot] : nullptr;
}
//  "p1a: Name" is who is out, whatever its name says; "p1: Name" one of the team.
Seen* Tracker::find(const std::string& ident, int* side){
    if (ident.size() < 3 || ident[0] != 'p' || (ident[1] != '1' && ident[1] != '2')){
        return nullptr;
    }
    const int who = ident[1] - '1';
    if (side != nullptr){
        *side = who;
    }
    if (ident[2] == 'a'){
        return at(who);
    }
    const size_t colon = ident.find(": ");
    const std::string name = colon == std::string::npos ? "" : ident.substr(colon + 2);
    Seen* found = nullptr;
    for (Seen& mon : m_teams[who]){
        if (mon.met && mon.name == name && (found == nullptr || (!found->alive() && mon.alive()))){
            found = &mon;
        }
    }
    return found;
}

//  The species of a name that may be of a forme for a while: what that tells goes into "mon".
uint16_t Tracker::species_of(const std::string& name, Seen* mon) const{
    std::string id = to_showdown_id(name);
    if (id == "mimikyubusted" || id == "mimikyubustedtotem"){
        id = "mimikyu";
        if (mon != nullptr){
            mon->ability_used = true;
        }
    }else if (id == "eiscuenoice"){
        if (mon != nullptr){
            mon->ability_used = true;
        }
    }else if (id == "morpekohangry"){
        id = "morpeko";
    }else if (id == "cramorantgulping" || id == "cramorantgorging"){
        id = "cramorant";
    }else if (id == "xerneasneutral"){
        id = "xerneas";
    }
    return m_dex->find_species(id);
}

//  "Zoroark-Hisui, L80, F, shiny, tera:Fire"
void Tracker::details(Seen& mon, const std::string& text){
    std::vector<std::string> parts;
    for (size_t from = 0; from <= text.size();){
        const size_t to = std::min(text.find(", ", from), text.size());
        parts.push_back(text.substr(from, to - from));
        from = to + 2;
    }
    std::string name = parts[0];
    if (name.size() > 2 && name.compare(name.size() - 2, 2, "-*") == 0){
        name.resize(name.size() - 2);
    }
    uint16_t species = species_of(name, &mon);
    mon.level = 100;
    mon.gender = 'N';
    for (size_t c = 1; c < parts.size(); c++){
        const std::string& part = parts[c];
        if (part == "M" || part == "F"){
            mon.gender = (uint8_t)part[0];
        }else if (part.size() > 1 && part[0] == 'L' && part[1] >= '0' && part[1] <= '9'){
            mon.level = (uint8_t)std::clamp(std::atoi(part.c_str() + 1), 1, 100);
        }else if (starts_with(part, "tera:")){
            mon.terastallized = true;
            mon.tera = Dex::find_type(part.substr(5));
        }
    }
    if (species == 0){
        return;
    }
    if (mon.species == 0){
        mon.species = mon.now = species;
        const Species& data = m_dex->species(species);
        if (data.mega){
            mon.species = data.base;
        }
    }else{
        mon.now = species;
    }
}

//  "50/100 par", "0 fnt"
void Tracker::condition(Seen& mon, const std::string& text){
    if (text.empty()){
        return;
    }
    const size_t space = text.find(' ');
    const std::string health = text.substr(0, space);
    const std::string status = space == std::string::npos ? "" : text.substr(space + 1);
    const size_t slash = health.find('/');
    const double left = std::atof(health.c_str());
    if (left <= 0 || status == "fnt"){
        mon.part = 0;
        mon.status = Status::NONE;
        mon.count = 0;
        return;
    }
    if (slash == std::string::npos){
        return;
    }
    const double whole = std::max(1.0, std::atof(health.c_str() + slash + 1));
    //  "50/100" is everything from 49 to 50 percent.
    const bool rounded = (whole == 100 || whole == 48) && left < whole;
    mon.part = std::min(1.0, (rounded ? left + (m_dex->champions() ? 0.5 : -0.5) : left) / whole);
    const Status now = find_status(status);
    if (now != mon.status){
        mon.status = now;
        mon.count = 0;
        mon.rested = false;
    }
}

void Tracker::knows_move(Seen& mon, M move, int uses){
    if (move == M::NONE || move == M::struggle || m_dex->move(move).is_max || m_dex->move(move).is_z){
        return;
    }
    mon.uses.resize(mon.moves.size());
    for (size_t c = 0; c < mon.moves.size(); c++){
        if (same_move(move, mon.moves[c], *m_dex)){
            mon.uses[c] = (uint8_t)std::min(mon.uses[c] + uses, 250);
            return;
        }
    }
    if (mon.moves.size() < 4){
        mon.moves.push_back(move);
        mon.uses.push_back((uint8_t)uses);
    }
}
//  It has this item now, and did not get it from anybody.
void Tracker::knows_item(int side, Seen& mon, I item){
    if (item == I::NONE){
        return;
    }
    mon.item = item;
    mon.item_known = true;
    if (!mon.item_changed && mon.had == I::NONE){
        mon.had = item;
    }
    if (side == m_me){
        return;
    }
}
void Tracker::knows_ability(int side, Seen& mon, A ability){
    if (ability == A::NONE){
        return;
    }
    const bool out = at(side) == &mon;
    const SeenActive& active = m_out[side];
    if (out && (active.active.has(Volatile::TRANSFORMED) || active.ability != A::NONE)){
        active.active.has(Volatile::TRANSFORMED) ? (void)0 : (void)(m_out[side].ability = ability);
        return;
    }
    if (mon.now != mon.species && m_dex->species(mon.now).mega){
        return;             //  That of the Mega, which is known anyway.
    }
    if (mon.ability == A::NONE){
        mon.ability = ability;
    }else if (mon.ability != ability && out){
        m_out[side].ability = ability;
    }
}
A Tracker::ability_of(int side){
    const Seen* mon = at(side);
    if (mon == nullptr || m_out[side].ability != A::NONE){
        return mon == nullptr ? A::NONE : m_out[side].ability;
    }
    const std::vector<A>& all = m_dex->species(mon->now).abilities;
    return mon->ability != A::NONE ? mon->ability : all.size() == 1 && m_dex->gen() >= 3 ? all[0] : A::NONE;
}
I Tracker::item_of(int side){
    const Seen* mon = at(side);
    return mon != nullptr && mon->item_known ? mon->item : I::NONE;
}


//  ---- The lines ----

bool Tracker::line(const std::string& text){
    if (text.empty() || text[0] != '|'){
        return false;
    }
    if (starts_with(text, "|request|")){
        const std::string json = text.substr(9);
        if (json.empty()){
            return false;
        }
        read_request(json);
        return m_asked != Asked::NOTHING;
    }
    read(Line(text));
    return false;
}

void Tracker::read(const Line& line){
    const std::string& tag = line.tag;
    if (tag.empty()){
        //  "|": the moves are done, what comes after them follows.
        for (int side = 0; side < 2; side++){
            const Seen* mon = at(side);
            m_out[side].low = mon != nullptr && mon->part < 0.99;
            m_out[side].toxic = mon != nullptr && mon->status == Status::TOX;
        }
        return;
    }
    if ( tag == "t:" || tag == "c" || tag == "c:" || tag == "chat" || tag == "j" || tag == "l" || tag == "raw" || tag == "html" || tag == "inactive"){
        return;
    }
    const auto side_of = [](const std::string& ident){
        return ident.size() >= 2 && ident[0] == 'p' && (ident[1] == '1' || ident[1] == '2') ? ident[1] - '1' : -1;
    };
    if (tag[0] == '-'){
        read_change(line);
        return;
    }
    if (tag == "player"){
        const int side = side_of(line.arg(0));
        if (side >= 0 && !line.arg(1).empty()){
            m_players[side] = line.arg(1);
        }
    }else if (tag == "teamsize"){
        const int side = side_of(line.arg(0));
        if (side >= 0){
            m_team_size[side] = std::clamp(std::atoi(line.arg(1).c_str()), 1, 6);
        }
    }else if (tag == "rule"){
        if (starts_with(line.arg(0), "Dynamax Clause") || starts_with(line.arg(0), "Terastal Clause")){
            m_no_special[0] = m_no_special[1] = true;
        }
    }else if (tag == "poke"){
        read_team(line);
    }else if (tag == "switch" || tag == "drag"){
        come_in(line);
    }else if (tag == "replace"){
        unmask(line);
    }else if (tag == "move"){
        noticed();
        moved(line);
    }else if (tag == "cant"){
        noticed();
        could_not(line);
    }else if (tag == "faint"){
        int side = 0;
        Seen* mon = find(line.arg(0), &side);
        if (mon != nullptr){
            mon->part = 0;
            mon->status = Status::NONE;
            mon->count = 0;
            mon->terastallized = false;
            m_sides[side].fainted_now = true;
        }
    }else if (tag == "detailschange" || tag == "swap"){
        int side = 0;
        Seen* mon = find(line.arg(0), &side);
        if (mon != nullptr && mon->alive()){
            const uint8_t gender = mon->gender;
            const Type tera = mon->tera;
            details(*mon, line.arg(1));
            mon->gender = gender;
            if (tera != Type::NONE){
                mon->tera = tera;
            }
            if (mon == at(side)){
                m_out[side].forme = 0;
                m_out[side].types_changed = false;
                m_out[side].ability = A::NONE;
            }
        }
    }else if (tag == "upkeep"){
        after_turn();
    }else if (tag == "turn"){
        m_turn = std::atoi(line.arg(0).c_str());
        next_turn();
    }else if (tag == "win"){
        ended = true;
        winner = line.arg(0);
        m_asked = Asked::NOTHING;
    }else if (tag == "tie"){
        ended = tie = true;
        m_asked = Asked::NOTHING;
    }
}

//  The teams are shown: "p2|Dragapult, M|item"
void Tracker::read_team(const Line& line){
    const int side = line.arg(0) == "p1" ? 0 : line.arg(0) == "p2" ? 1 : -1;
    if (side < 0){
        return;
    }
    m_preview = true;
    if (side == m_me && !m_teams[side].empty()){
        return;             //  The request says more.
    }
    Seen mon;
    details(mon, line.arg(1));
    if (mon.species != 0 && m_teams[side].size() < 6){
        mon.name = m_dex->species(m_dex->species(mon.species).base).name;
        m_teams[side].push_back(mon);
        m_team_size[side] = (int)m_teams[side].size();
    }
}

void Tracker::come_in(const Line& line){
    const std::string& ident = line.arg(0);
    if (ident.size() < 3 || ident[0] != 'p' || (ident[1] != '1' && ident[1] != '2')){
        return;
    }
    const int side = ident[1] - '1';
    const size_t colon = ident.find(": ");
    const std::string name = colon == std::string::npos ? "" : ident.substr(colon + 2);
    Seen looks;
    looks.name = name;
    details(looks, line.arg(1));

    //  Which one of the team?
    std::vector<Seen>& team = m_teams[side];
    const auto base = [&](uint16_t species){ return m_dex->species(species).base; };
    int slot = -1;
    int best = 0;
    for (int c = 0; c < (int)team.size(); c++){
        const Seen& mon = team[c];
        if (base(mon.species) != base(looks.species) || (mon.met && mon.name != name)){
            continue;
        }
        const int fits = 1 + (mon.met ? 4 : 0) + (mon.alive() ? 8 : 0) + (mon.species == looks.species || mon.now == looks.species ? 2 : 0) + (c != m_slot[side] ? 16 : 0);
        if (fits > best){
            best = fits;
            slot = c;
        }
    }
    if (slot < 0){
        if (team.size() >= 6){
            //  Cannot be. The room of one that was never seen, or that is gone.
            for (int c = 0; c < (int)team.size() && slot < 0; c++){
                if (!team[c].met || !team[c].alive()) slot = c;
            }
            if (slot < 0){
                slot = 0;
            }
            team[slot] = Seen();
        }else{
            slot = (int)team.size();
            team.emplace_back();
        }
    }

    SeenActive before = m_out[side];
    const Seen* gone = at(side);
    const int old_slot = m_slot[side];
    Seen& mon = team[slot];
    m_before[side] = mon;
    if (mon.species == 0 || !mon.met){
        const Seen known = mon;
        mon = looks;
        if (known.species != 0){
            //  Of a team that was shown, or its own: only the name and the like were not known.
            mon = known;
            mon.name = name;
            mon.now = looks.now;
            mon.gender = looks.gender;
            mon.level = looks.level;
            mon.species = known.stats_of != 0 ? known.species : looks.species;
        }
        m_before[side].name = name;
        m_before[side].species = mon.species;
        m_before[side].now = mon.now;
        m_before[side].level = mon.level;
        m_before[side].gender = mon.gender;
    }else{
        mon.now = looks.now;
        mon.gender = looks.gender;
        if (looks.ability_used){
            mon.ability_used = true;
        }
    }
    mon.met = m_before[side].met = true;
    condition(mon, line.arg(2));
    if (mon.status == Status::TOX || (mon.status == Status::SLP && m_dex->gen() == 5)){
        mon.count = 0;
    }
    if (old_slot >= 0 && old_slot != slot && old_slot < (int)team.size()){
        Seen& old = team[old_slot];
        old.rests = !before.healed;
        if (old.status == Status::TOX && m_dex->gen() <= 2){
            old.status = Status::PSN;
        }
    }
    mon.rests = false;
    m_slot[side] = slot;

    SeenActive now;
    now.active.fresh = true;
    if (m_dex->gen() == 3){
        now.active.set(Volatile::TRUANT);           //  (Only for who has that ability: put_active().)
    }
    if (m_dex->gen() == 1){
        now.active.slowed = mon.status == Status::PAR ? 1 : 0;
        now.active.weakened = mon.status == Status::BRN ? 1 : 0;
    }
    const std::string from = effect_id(line.mark("from"));
    if (gone != nullptr && (from == "batonpass" || from == "shedtail")){
        const Active& old = before.active;
        if (from == "batonpass"){
            std::copy(old.boosts, old.boosts + STATS, now.active.boosts);
            now.active.perish = old.perish;
            now.active.magnet_rise = old.magnet_rise;
            now.confused = before.confused;
            now.confused_turns = before.confused_turns;
            for (const Volatile v : {
                Volatile::LEECH_SEED, Volatile::CONFUSION, Volatile::FOCUS_ENERGY, Volatile::AQUA_RING, Volatile::INGRAIN,
                Volatile::CURSE, Volatile::GASTRO_ACID, Volatile::PERISH, Volatile::TRAPPED,
            }){
                if (old.has(v)) now.active.set(v);
            }
        }
        if (old.has(Volatile::SUBSTITUTE)){
            now.active.set(Volatile::SUBSTITUTE);
            now.substitute_hit = from == "batonpass" && before.substitute_hit;
        }
    }
    now.rocks_due = m_sides[side].conditions[(size_t)SideCondition::STEALTH_ROCK] > 0;
    m_out[side] = now;

    //  What the one before it did to the other ends with it.
    SeenActive& foe = m_out[1 - side];
    foe.bound = false;
    foe.active.clear(Volatile::TRAPPED);
    foe.active.clear(Volatile::ATTRACT);
    foe.active.clear(Volatile::OCTOLOCK);
    if (m_dex->gen() < 8){
        m_sides[side].healing_wish = m_sides[side].lunar_dance = false;
    }
}

//  It was a Zoroark all the time.
void Tracker::unmask(const Line& line){
    int side = 0;
    Seen* mask = find(line.arg(0), &side);
    if (mask == nullptr){
        return;
    }
    const size_t colon = line.arg(0).find(": ");
    Seen looks;
    looks.name = colon == std::string::npos ? "" : line.arg(0).substr(colon + 2);
    details(looks, line.arg(1));

    if (side == m_me && m_dex->species(mask->species).base == m_dex->species(looks.species).base){
        return;             //  The request said so already.
    }
    const Seen seen = *mask;
    const Seen before = m_before[side];
    const SeenActive active = m_out[side];

    std::vector<Seen>& team = m_teams[side];
    int slot = -1;
    for (int c = 0; c < (int)team.size(); c++){
        if (m_dex->species(team[c].species).base == m_dex->species(looks.species).base && team[c].alive()){
            slot = c;
        }
    }
    if (slot < 0){
        if (team.size() >= 6){
            return;
        }
        slot = (int)team.size();
        team.emplace_back();
    }
    //  What it did since it came in is of the Zoroark.
    team[m_slot[side]] = before;
    Seen& mon = team[slot];
    if (!mon.met){
        const Seen known = mon;
        mon = known.species != 0 && known.stats_of != 0 ? known : looks;
        mon.name = looks.name;
        mon.gender = looks.gender;
        mon.level = looks.level;
    }
    mon.met = true;
    mon.part = seen.part;
    mon.status = seen.status;
    mon.count = seen.count;
    mon.rested = seen.rested;
    mon.ability = A::illusion;
    if (seen.item_known && !before.item_known){
        mon.item = seen.item;
        mon.item_known = true;
        mon.had = seen.had;
        mon.item_changed = seen.item_changed;
    }
    for (size_t c = 0; c < seen.moves.size(); c++){
        const uint8_t uses = c < seen.uses.size() ? seen.uses[c] : (uint8_t)0;
        const auto old = std::find(before.moves.begin(), before.moves.end(), seen.moves[c]);
        const uint8_t old_uses = old == before.moves.end() ? (uint8_t)0 : before.uses[old - before.moves.begin()];
        if (old == before.moves.end() || uses > old_uses){
            knows_move(mon, seen.moves[c], uses - old_uses);
        }
    }
    m_slot[side] = slot;
    m_before[side] = mon;
    m_out[side] = active;
    m_out[side].ability = A::NONE;
}

void Tracker::moved(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    const int foe = 1 - side;
    SeenActive& out = m_out[side];
    Active& active = out.active;
    const bool z_status = starts_with(line.arg(1), "Z-");
    M move = m_dex->find_move(z_status ? line.arg(1).substr(2) : line.arg(1));
    if (move == M::hiddenpower){
        for (const M known : mon->moves){
            if (is_hidden_power(known, *m_dex)) move = known;
        }
    }
    const Move& data = m_dex->move(move);
    const std::string from = effect_id(line.mark("from"));
    const std::string move_id = to_showdown_id(line.arg(1));
    const bool charged = active.has(Volatile::CHARGING);
    const bool locked = from == "lockedmove" || (charged && from == move_id) || (move != M::NONE && active.locked == move);
    const bool pursuit = from == "pursuit" && move_id == "pursuit";
    const bool called = !from.empty() && !locked && !pursuit;
    because(line);
    m_mover = side;

    if (called){
        if (from == "sleeptalk" && !active.has(Volatile::TRANSFORMED)){
            knows_move(*mon, move, 0);
        }
        return;
    }

    active.moved = true;
    active.clear(Volatile::DESTINY_BOND);
    active.clear(Volatile::GLAIVE_RUSH);
    active.clear(Volatile::MUST_RECHARGE);
    active.rolls = active.last_move == move && !active.failed ? (uint8_t)std::min(active.rolls + 1, 20) : (uint8_t)0;
    active.failed = line.marked("miss") || line.marked("notarget");
    active.last_move = move;
    if (active.acts < 250){
        active.acts++;
    }
    if (active.has(Volatile::CHARGING)){
        active.clear(Volatile::CHARGING);
        active.hidden = false;
        active.locked = M::NONE;
    }
    if (!(data.has(F_STALLING) || move == M::endure || move == M::maxguard)){
        active.stall = 0;
    }
    if (m_dex->gen() >= 5){
        active.set(Volatile::TRUANT);
    }
    if (move == M::struggle){
        return;
    }

    if (data.is_max){
        mon->gigantamax = mon->gigantamax || starts_with(move_id, "gmax");
        //  One of its own, if it is clear which.
        std::vector<size_t> could_be;
        for (size_t c = 0; c < mon->moves.size(); c++){
            const Move& known = m_dex->move(mon->moves[c]);
            if (move == M::maxguard ? known.status() : !known.status() && known.type == data.type) could_be.push_back(c);
        }
        if (could_be.size() == 1 && could_be[0] < mon->uses.size()){
            mon->uses[could_be[0]]++;
        }
    }else if (data.is_z){
        if (side != m_me){
            for (size_t c = 1; c < m_dex->item_count(); c++){
                const Item& item = m_dex->item((I)c);
                if (item.exists && item.z_crystal && (item.z_move == move || (item.z_move == M::NONE && item.type == data.type && !mon->item_known))){
                    knows_item(side, *mon, (I)c);
                    if (item.z_from != M::NONE){
                        knows_move(*mon, item.z_from, 1);
                    }
                }
            }
        }
    }else if (!locked){
        const bool at_foe = data.target != Target::SELF && data.target != Target::OWN_SIDE && (move != M::curse || line.arg(2).empty() || line.arg(2).substr(0, 2) != line.arg(0).substr(0, 2));
        const bool presses = at_foe && at(foe) != nullptr && at(foe)->alive() && ability_of(foe) == A::pressure;
        const int uses = presses ? 2 : 1;
        if (active.has(Volatile::TRANSFORMED)){
            for (int c = 0; c < 4; c++){
                if (same_move(move, active.moves[c], *m_dex)) active.copied_pp[c] = (uint8_t)std::max(0, active.copied_pp[c] - uses);
            }
        }else if (out.mimic != move){
            knows_move(*mon, move, uses);
        }
        if (!has(out.chosen, move)){
            out.chosen.push_back(move);
        }else{
            std::rotate(std::find(out.chosen.begin(), out.chosen.end(), move), std::find(out.chosen.begin(), out.chosen.end(), move) + 1, out.chosen.end());
        }
        if (out.chosen.size() >= 2 && out.items == 0 && active.dynamax == 0 && !active.has(Volatile::TRANSFORMED) && !mon->item_changed){
            mon->no_choice = true;
        }
        if (data.status() && move != M::mefirst && side != m_me && !mon->item_changed && !has(mon->not_items, I::assaultvest)){
            mon->not_items.push_back(I::assaultvest);
        }
    }

    if (goes_on(move) && active.dynamax == 0){
        out.locked_turns = active.locked == move ? (uint8_t)(out.locked_turns + 1) : (uint8_t)1;
        active.locked = move;
        if (move != M::rollout && move != M::iceball){
            active.set(Volatile::LOCKED_MOVE);
        }
        if (active.failed || out.locked_turns >= 5){
            active.locked = M::NONE;
            active.clear(Volatile::LOCKED_MOVE);
        }
    }else if (m_dex->gen() == 1 && holds(move) && !active.failed){
        out.locked_turns = active.locked == move ? (uint8_t)(out.locked_turns + 1) : (uint8_t)1;
        active.locked = move;
        active.set(Volatile::TRAPPED_BY_MOVE);
    }else{
        active.locked = M::NONE;
        active.clear(Volatile::LOCKED_MOVE);
        active.clear(Volatile::TRAPPED_BY_MOVE);
    }

    Side& own = m_sides[side];
    Side& there = m_sides[foe];
    switch (move){
    case M::wish:
        if (own.wish == 0){
            own.wish = 2;
            own.wish_hp = (uint16_t)m_slot[side];       //  Who: put_active() makes HP of it.
        }
        break;
    case M::futuresight: case M::doomdesire:
        if (there.future == 0){
            there.future = 3;
            there.future_from = (uint8_t)std::max(0, m_slot[side]);
            there.future_move = move;
        }
        break;
    case M::healingwish: own.healing_wish = true; break;
    case M::lunardance: own.healing_wish = own.lunar_dance = true; break;
    case M::minimize: active.set(Volatile::MINIMIZE); break;
    case M::defensecurl: active.set(Volatile::DEFENSE_CURL); break;
    default: break;
    }
}

void Tracker::could_not(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    SeenActive& out = m_out[side];
    Active& active = out.active;
    const std::string why = effect_id(line.arg(1));
    if (starts_with(line.arg(1), "ability: ") && !line.mark("of").empty()){
        //  "|cant|p1a: Tsareena|ability: Queenly Majesty|Mach Punch|[of] p2a: Gurdurr"
        knows_ability(side, *mon, m_dex->find_ability(line.arg(1).substr(9)));
        int other = 0;
        Seen* mover = find(line.mark("of"), &other);
        if (mover != nullptr && other != side){
            m_out[other].active.failed = true;
        }
        return;
    }
    m_mover = side;
    if (why == "slp"){
        const bool early = mon->ability == A::earlybird;
        mon->count = (uint8_t)std::min(mon->count + (early ? 2 : 1), 200);
    }else if (why == "frz"){
        mon->count = (uint8_t)std::min(mon->count + 1, 200);
    }else if (why == "recharge"){
        active.clear(Volatile::MUST_RECHARGE);
        if (m_dex->gen() >= 5) active.clear(Volatile::TRUANT);
    }else if (why == "truant"){
        if (m_dex->gen() >= 5) active.clear(Volatile::TRUANT);
        knows_ability(side, *mon, A::truant);
    }
    if (!line.arg(2).empty() && !active.has(Volatile::TRANSFORMED)){
        knows_move(*mon, m_dex->find_move(line.arg(2)), 0);
    }
    if (active.acts < 250){
        active.acts++;
    }
    active.moved = true;
    active.failed = true;
    active.stall = 0;
    active.clear(Volatile::DESTINY_BOND);
    active.clear(Volatile::GLAIVE_RUSH);
    if (m_dex->gen() == 1 && why == "slp"){
        return;                 //  It goes on when it wakes up.
    }
    if (active.has(Volatile::CHARGING)){
        active.clear(Volatile::CHARGING);
        active.hidden = false;
    }
    active.locked = M::NONE;
    active.clear(Volatile::LOCKED_MOVE);
}

//  Whose ability or item did it?
void Tracker::because(const Line& line){
    const std::string& from = line.mark("from");
    const bool ability = starts_with(from, "ability: ");
    const bool item = starts_with(from, "item: ");
    if (!ability && !item){
        return;
    }
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    int other = 0;
    Seen* of = line.mark("of").empty() ? nullptr : find(line.mark("of"), &other);
    const std::string& tag = line.tag;
    const bool of_other = tag == "-damage" || tag == "-status" || tag == "-immune" || tag == "-start" || tag == "-weather" || tag == "-fieldstart" || (tag == "-item" && from == "ability: Frisk");
    if (of_other && of != nullptr){
        mon = of;
        side = other;
    }
    if (mon == nullptr){
        return;
    }
    if (ability){
        knows_ability(side, *mon, m_dex->find_ability(from.substr(9)));
        return;
    }
    const I held = m_dex->find_item(from.substr(6));
    if (held == I::NONE){
        return;
    }
    if (m_dex->item(held).berry || tag == "-boost" || held == I::berryjuice || held == I::whiteherb || held == I::mentalherb){
        if (!mon->item_changed && mon->had == I::NONE) mon->had = held;     //  It is gone: "-enditem" said so.
        return;
    }
    knows_item(side, *mon, held);
}

void Tracker::read_item(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    SeenActive& out = m_out[side];
    const I item = m_dex->find_item(line.arg(1));
    const std::string from = effect_id(line.mark("from"));
    if (line.tag == "-item"){
        const bool swapped = from == "trick" || from == "switcheroo";
        const bool taken = swapped || from == "thief" || from == "covet" || from == "magician" || from == "pickpocket" || from == "bestow";
        if (taken){
            //  It was of the other one.
            Seen* other = at(1 - side);
            if (other != nullptr && !other->item_changed && other->had == I::NONE){
                other->had = item;
            }
            if (other != nullptr && !swapped){
                other->item = I::NONE;
                other->item_known = other->item_changed = true;
                m_out[1 - side].items++;
            }
            mon->item = item;
            mon->item_known = mon->item_changed = true;
            out.items++;
            out.chosen.clear();
        }else if (from == "recycle" || from == "harvest" || from == "pickup" || from == "cudchew"){
            mon->item = item;
            mon->item_known = true;
            mon->used_item = I::NONE;
            out.items++;
        }else{
            knows_item(side, *mon, item);
        }
        because(line);
        return;
    }
    //  "-enditem"
    if (!mon->item_changed && mon->had == I::NONE){
        mon->had = item;
    }
    mon->item = I::NONE;
    mon->item_known = mon->item_changed = true;
    out.items++;
    out.lost_item = true;
    if (from != "knockoff" && from != "trick" && from != "switcheroo" && from != "incinerate" && from != "corrosivegas"){
        mon->used_item = item;
    }
    if (line.marked("silent") && (from == "trick" || from == "switcheroo")){
        out.lost_item = true;
        out.chosen.clear();
        Seen* other = at(1 - side);
        if (other != nullptr && item != I::NONE){
            other->item = item;
            other->item_known = other->item_changed = true;
        }
    }
}

void Tracker::read_ability(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    A ability = m_dex->find_ability(line.arg(1));
    const std::string& from = line.mark("from");
    if (to_showdown_id(line.arg(1)) == "asone" && !m_dex->species(mon->now).abilities.empty()){
        ability = m_dex->species(mon->now).abilities[0];
    }else if ((mon->ability == A::asoneglastrier || mon->ability == A::asonespectrier) && m_out[side].ability == A::NONE && from.empty()){
        return;             //  One of the two that it is made of.
    }
    if (from == "ability: Trace"){
        knows_ability(side, *mon, A::trace);
        m_out[side].ability = ability;
        int other = 0;
        Seen* of = find(line.mark("of"), &other);
        if (of != nullptr){
            knows_ability(other, *of, ability);
        }
        return;
    }
    if (starts_with(from, "move: ") || starts_with(from, "ability: ")){
        m_out[side].ability = ability;
        return;
    }
    knows_ability(side, *mon, ability);
    switch (ability){
    case A::intrepidsword: case A::dauntlessshield:
        mon->ability_used = m_dex->gen() >= 9;
        break;
    case A::supersweetsyrup:
    case A::embodyaspectteal: case A::embodyaspecthearthflame: case A::embodyaspectwellspring: case A::embodyaspectcornerstone:
        mon->ability_used = true;
        break;
    default:
        break;
    }
}

void Tracker::start(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    SeenActive& out = m_out[side];
    Active& active = out.active;
    const std::string id = effect_id(line.arg(1));
    const bool late = active.moved;
    const int gen = m_dex->gen();
    because(line);

    if (id == "confusion"){
        active.set(Volatile::CONFUSION);
        out.confused = true;
        out.confused_turns = 0;
        if (line.marked("fatigue")){
            active.locked = M::NONE;
            active.clear(Volatile::LOCKED_MOVE);
        }
    }else if (id == "substitute"){
        active.set(Volatile::SUBSTITUTE);
        out.substitute_hit = false;
        out.bound = false;
    }else if (id == "encore"){
        active.encore = gen >= 5 ? (late ? 4 : 3) : 4;
        active.encored = active.last_move;
    }else if (id == "disable"){
        active.disable = gen >= 5 ? (late && m_mover != side ? 5 : 4) : 4;
        active.disabled = m_dex->find_move(line.arg(2));
        for (const M known : mon->moves){
            if (same_move(active.disabled, known, *m_dex)) active.disabled = known;
        }
    }else if (id == "taunt"){
        active.taunt = gen >= 5 ? (late ? 4 : 3) : gen == 4 ? 4 : 2;
    }else if (id == "healblock"){
        active.heal_block = m_mover >= 0 && m_out[m_mover].active.last_move == M::psychicnoise ? 2 : 5;
    }else if (id == "throatchop"){
        active.throat_chop = 2;
    }else if (id == "yawn"){
        active.yawn = 2;
    }else if (id == "magnetrise"){
        active.magnet_rise = 5;
    }else if (id == "syrupbomb"){
        active.syrup = 4;
    }else if (id == "slowstart"){
        active.slow_start = 5;
        knows_ability(side, *mon, A::slowstart);
    }else if (id == "flashfire"){
        active.set(Volatile::FLASH_FIRE);
        knows_ability(side, *mon, A::flashfire);
    }else if (id == "dynamax"){
        active.dynamax = 3;
        out.big = true;
        active.locked = M::NONE;
        active.clear(Volatile::LOCKED_MOVE);
        m_sides[side].dynamax_used = true;
        mon->gigantamax = mon->gigantamax || line.arg(2) == "Gmax";
        out.chosen.clear();
    }else if (starts_with(id, "perish") && id.size() == 7){
        active.perish = (uint8_t)(id[6] - '0' + (line.marked("silent") ? 1 : 0));
        active.set(Volatile::PERISH);
    }else if (starts_with(id, "stockpile") && id.size() == 10){
        active.stockpile = (uint8_t)(id[9] - '0');
        active.set(Volatile::STOCKPILE);
    }else if (starts_with(id, "protosynthesis") || starts_with(id, "quarkdrive")){
        const std::string stat = id.substr(starts_with(id, "p") ? 14 : 10);
        active.best_stat = (uint8_t)(stat_of(stat) + 1);
        knows_ability(side, *mon, starts_with(id, "p") ? A::protosynthesis : A::quarkdrive);
    }else if (id == "typechange"){
        out.types_changed = true;
        active.types[0] = active.types[1] = active.extra_type = Type::NONE;
        const std::string& types = line.arg(2);
        int count = 0;
        for (size_t from = 0; from <= types.size() && count < 2;){
            const size_t to = std::min(types.find('/', from), types.size());
            const Type type = Dex::find_type(types.substr(from, to - from));
            if (type != Type::NONE){
                active.types[count++] = type;
            }
            from = to + 1;
        }
        const std::string from = effect_id(line.mark("from"));
        if (from == "protean" || from == "libero"){
            active.changed = true;
        }
    }else if (id == "typeadd"){
        active.extra_type = Dex::find_type(line.arg(2));
    }else if (id == "mimic"){
        out.mimic = m_dex->find_move(line.arg(2));
    }else if (id == "futuresight" || id == "doomdesire"){
        Side& there = m_sides[1 - side];
        there.future = 3;
        there.future_from = (uint8_t)std::max(0, m_slot[side]);
        there.future_move = m_dex->find_move(id);
    }else{
        const Volatile v = find_volatile(id);
        if (v != Volatile::NONE){
            active.set(v);
        }
    }
}

void Tracker::end(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    SeenActive& out = m_out[side];
    Active& active = out.active;
    const std::string id = effect_id(line.arg(1));
    if (line.marked("partiallytrapped")){
        out.bound = false;
    }else if (id == "confusion"){
        active.clear(Volatile::CONFUSION);
        out.confused = false;
    }else if (id == "substitute"){
        active.clear(Volatile::SUBSTITUTE);
    }else if (id == "encore"){
        active.encore = 0;
        active.encored = M::NONE;
    }else if (id == "disable"){
        active.disable = 0;
        active.disabled = M::NONE;
    }else if (id == "taunt"){
        active.taunt = 0;
    }else if (id == "healblock"){
        active.heal_block = 0;
        out.ate = true;         //  It could not, this turn.
    }else if (id == "throatchop"){
        active.throat_chop = 0;
    }else if (id == "yawn"){
        active.yawn = 0;
    }else if (id == "magnetrise"){
        active.magnet_rise = 0;
    }else if (id == "syrupbomb"){
        active.syrup = 0;
    }else if (id == "slowstart"){
        active.slow_start = 0;
    }else if (id == "dynamax"){
        active.dynamax = 0;
        out.big = false;
    }else if (id == "stockpile"){
        active.stockpile = 0;
        active.clear(Volatile::STOCKPILE);
    }else if (id == "protosynthesis" || id == "quarkdrive"){
        active.best_stat = 0;
        active.clear(Volatile::PROTOSYNTHESIS);
    }else if (id == "typechange"){
        out.types_changed = false;
    }else if (id == "typeadd"){
        active.extra_type = Type::NONE;
    }else if (id == "futuresight" || id == "doomdesire"){
        m_sides[side].future = 0;
    }else if (id == "illusion"){
        knows_ability(side, *mon, A::illusion);
    }else{
        const Volatile v = find_volatile(id);
        if (v != Volatile::NONE){
            active.clear(v);
        }
    }
}

void Tracker::activate(const Line& line){
    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    SeenActive& out = m_out[side];
    Active& active = out.active;
    const std::string id = effect_id(line.arg(1));
    if (starts_with(line.arg(1), "ability: ")){
        const A ability = m_dex->find_ability(line.arg(1).substr(9));
        if (line.marked("ability")){
            //  Mummy and the like: the other one had this, and has it no more.
            int other = 0;
            Seen* victim = find(line.arg(2), &other);
            if (victim != nullptr){
                knows_ability(other, *victim, m_dex->find_ability(line.mark("ability")));
                m_out[other].ability = ability;
            }
        }
        knows_ability(side, *mon, ability);
        if (ability == A::disguise || ability == A::iceface || ability == A::battlebond){
            mon->ability_used = true;
        }
        if ((ability == A::protosynthesis || ability == A::quarkdrive) && line.marked("fromitem")){
            active.set(Volatile::PROTOSYNTHESIS);
        }
    }else if (id == "confusion"){
        out.confused_turns++;
    }else if (id == "substitute" && line.marked("damage")){
        out.substitute_hit = true;
    }else if (id == "trapped"){
        active.set(Volatile::TRAPPED);
    }else if (id == "mimic"){
        out.mimic = m_dex->find_move(line.arg(2));
    }else if (id == "poltergeist"){
        knows_item(side, *mon, m_dex->find_item(line.arg(2)));
    }else if (id == "skillswap"){
        int other = 0;
        Seen* second = find(line.mark("of"), &other);
        const A one = m_dex->find_ability(line.arg(2)), two = m_dex->find_ability(line.arg(3));
        if (second != nullptr && one != A::NONE && two != A::NONE){
            knows_ability(side, *mon, two);
            knows_ability(other, *second, one);
            out.ability = one;
            m_out[other].ability = two;
        }
    }else if (m_dex->gen() >= 2 && !line.mark("of").empty()){
        const M move = m_dex->find_move(id);
        if (move != M::NONE && m_dex->move(move).effect.volatile_status == Volatile::TRAPPED_BY_MOVE){
            out.bound = true;
            out.bound_turns = 0;
        }
    }
}

//  What starts with a "-": the small things.
void Tracker::read_change(const Line& line){
    const std::string& tag = line.tag;
    if (
        tag == "-weather" || tag == "-fieldstart" || tag == "-fieldend" || tag == "-sidestart" || tag == "-sideend" || tag == "-swapsideconditions" ||
        tag == "-clearallboost" || tag == "-fieldactivate"
    ){
        read_field(line);
        return;
    }
    if (tag == "-start"){ start(line); return; }
    if (tag == "-end"){ end(line); return; }
    if (tag == "-activate"){ activate(line); return; }
    if (tag == "-item" || tag == "-enditem"){ read_item(line); return; }
    if (tag == "-ability"){ read_ability(line); return; }

    int side = 0;
    Seen* mon = find(line.arg(0), &side);
    if (mon == nullptr){
        return;
    }
    SeenActive& out = m_out[side];
    Active& active = out.active;
    const bool is_out = mon == at(side);
    const std::string from = effect_id(line.mark("from"));

    if (tag == "-damage" || tag == "-heal" || tag == "-sethp"){
        const Status status = mon->status;
        condition(*mon, line.arg(1));
        because(line);
        if (tag == "-damage"){
            if (line.mark("from").empty()){
                active.hurt = true;
                if (m_mover == 1 - side){
                    m_out[1 - side].dealt = true;
                    if (mon->times_hit < 6) mon->times_hit++;
                }
            }else if (from == "psn" && status == Status::TOX){
                mon->count = (uint8_t)std::min(mon->count + 1, 15);
                out.toxic = false;
            }else if (from == "lifeorb"){
                out.paid = true;
            }else if (from == "stealthrock" || from == "spikes"){
                out.rocks_due = false;
                if (!mon->item_changed && !has(mon->not_items, I::heavydutyboots)) mon->not_items.push_back(I::heavydutyboots);
            }else if (line.marked("partiallytrapped")){
                out.bound = true;
                out.bound_turns++;
            }
        }else if (tag == "-heal"){
            if (from == "leftovers" || from == "blacksludge") out.ate = true;
            if (from == "regenerator") out.healed = true;
            if (mon->part > 0.99) out.low = false;
            if (from == "poisonheal" && status == Status::TOX){
                mon->count = (uint8_t)std::min(mon->count + 1, 15);
                out.toxic = false;
            }
            if (from == "wish") m_sides[side].wish = 0;
            if (from == "healingwish" || from == "lunardance") m_sides[side].healing_wish = m_sides[side].lunar_dance = false;
        }
    }else if (tag == "-status"){
        mon->status = find_status(line.arg(1));
        mon->count = 0;
        mon->rested = from == "rest";
        because(line);
        if (m_dex->gen() == 1 && is_out){
            active.clear(mon->status == Status::SLP ? Volatile::MUST_RECHARGE : Volatile::NONE);
            if (mon->status == Status::PAR) active.slowed++;
            if (mon->status == Status::BRN) active.weakened++;
        }
    }else if (tag == "-curestatus"){
        mon->status = Status::NONE;
        mon->count = 0;
        mon->rested = false;
        because(line);
    }else if (tag == "-cureteam"){
        for (Seen& one : m_teams[side]){
            one.status = Status::NONE;
            one.count = 0;
            one.rested = false;
        }
    }else if (tag == "-boost" || tag == "-unboost" || tag == "-setboost"){
        const int stat = stat_of(line.arg(1));
        if (stat >= 0){
            const int amount = std::atoi(line.arg(2).c_str());
            const int now = tag == "-setboost" ? amount : active.boosts[stat] + (tag == "-boost" ? amount : -amount);
            active.boosts[stat] = (int8_t)std::clamp(now, -6, 6);
            if (tag == "-unboost") active.dropped = true;
            if (tag == "-boost") active.raised = true;
            if (m_dex->gen() == 1){
                if (stat == SPE) active.slowed = 0;
                if (stat == ATK) active.weakened = 0;
                const Seen* other = at(1 - side);
                if (other != nullptr && m_mover == side && stat != SPD){       //  (The Special is one stat, told twice.)
                    Active& theirs = m_out[1 - side].active;
                    if (other->status == Status::PAR) theirs.slowed = (uint8_t)std::min(theirs.slowed + 1, 8);
                    if (other->status == Status::BRN) theirs.weakened = (uint8_t)std::min(theirs.weakened + 1, 8);
                }
            }
        }
        because(line);
    }else if (tag == "-swapboost"){
        Active& other = m_out[1 - side].active;
        for (size_t c = 0; c < STATS; c++){
            static const char* NAMES[] = {"atk", "def", "spa", "spd", "spe", "accuracy", "evasion"};
            if (line.arg(2).empty() || line.arg(2).find(NAMES[c]) != std::string::npos){
                std::swap(active.boosts[c], other.boosts[c]);
            }
        }
    }else if (tag == "-invertboost"){
        for (int8_t& boost : active.boosts) boost = (int8_t)-boost;
    }else if (tag == "-clearboost"){
        std::fill(active.boosts, active.boosts + STATS, (int8_t)0);
    }else if (tag == "-clearpositiveboost"){
        for (int8_t& boost : active.boosts) boost = std::min(boost, (int8_t)0);
    }else if (tag == "-clearnegativeboost"){
        for (int8_t& boost : active.boosts) boost = std::max(boost, (int8_t)0);
    }else if (tag == "-copyboost"){
        const Active& other = m_out[1 - side].active;
        std::copy(other.boosts, other.boosts + STATS, active.boosts);
    }else if (tag == "-endability"){
        const A ability = m_dex->find_ability(line.arg(1));
        knows_ability(side, *mon, ability);
        if (line.mark("from").empty() || from == "gastroacid"){
            active.set(Volatile::GASTRO_ACID);
        }
    }else if (tag == "-transform"){
        int other = 0;
        const Seen* into = find(line.arg(1), &other);
        if (into != nullptr && other != side){
            const SeenActive& theirs = m_out[other];
            active.set(Volatile::TRANSFORMED);
            mon->times_hit = into->times_hit;
            out.copy_slot = m_slot[other];
            out.ability = theirs.ability != A::NONE ? theirs.ability : into->ability;
            out.forme = theirs.forme;
            out.types_changed = theirs.types_changed;
            std::copy(theirs.active.types, theirs.active.types + 2, active.types);
            active.extra_type = theirs.active.extra_type;
            std::copy(theirs.active.boosts, theirs.active.boosts + STATS, active.boosts);
            for (int c = 0; c < 4; c++){
                active.moves[c] = c < (int)into->moves.size() ? into->moves[c] : M::NONE;
                active.copied_pp[c] = 5;
            }
            if (line.mark("from") == "ability: Imposter"){
                mon->ability = mon->ability == A::NONE ? A::imposter : mon->ability;
            }
        }
    }else if (tag == "-formechange"){
        Seen looks;
        const uint16_t forme = species_of(line.arg(1), &looks);
        const std::string id = to_showdown_id(line.arg(1));
        because(line);
        out.forme = forme == mon->now ? (uint16_t)0 : forme;
        active.hangry = id == "morpekohangry";
        active.catch_of = id == "cramorantgulping" ? 1 : id == "cramorantgorging" ? 2 : 0;
        if (id == "eiscue") mon->ability_used = false;
        if (looks.ability_used) mon->ability_used = true;
        if (!active.has(Volatile::TRANSFORMED)) out.types_changed = false;
    }else if (tag == "-mega" || tag == "-burst"){
        m_sides[side].mega_used = true;
        knows_item(side, *mon, m_dex->find_item(line.arg(2)));
    }else if (tag == "-primal"){
        knows_item(side, *mon, m_dex->find_item(line.arg(1)));
    }else if (tag == "-zpower"){
        m_sides[side].z_used = true;
    }else if (tag == "-terastallize"){
        mon->tera = Dex::find_type(line.arg(1));
        mon->terastallized = true;
        active.extra_type = Type::NONE;
        m_sides[side].tera_used = true;
    }else if (tag == "-mustrecharge"){
        active.set(Volatile::MUST_RECHARGE);
    }else if (tag == "-prepare"){
        const M move = m_dex->find_move(line.arg(1));
        active.set(Volatile::CHARGING);
        active.locked = move;
        active.hidden = goes_away(move);
    }else if (tag == "-anim"){
        active.clear(Volatile::CHARGING);
        active.locked = M::NONE;
        active.hidden = false;
    }else if (tag == "-singleturn"){
        const M move = m_dex->find_move(effect_id(line.arg(1)));
        if (move != M::NONE && (m_dex->move(move).has(F_STALLING) || move == M::endure || move == M::maxguard)){
            active.stall = (uint8_t)std::min(active.stall + 1, 6);
        }
    }else if (tag == "-singlemove"){
        const std::string id = effect_id(line.arg(1));
        if (id == "destinybond") active.set(Volatile::DESTINY_BOND);
        if (id == "glaiverush") active.set(Volatile::GLAIVE_RUSH);
        if (id == "rage") active.set(Volatile::RAGE);
    }else if (tag == "-immune" || tag == "-fail" || tag == "-miss" || tag == "-block"){
        because(line);
        if (m_mover >= 0){
            Active& mover = m_out[m_mover].active;
            mover.failed = true;
            if (goes_on(mover.last_move)){
                mover.locked = M::NONE;
                mover.clear(Volatile::LOCKED_MOVE);
            }
            if (m_mover == side && tag == "-fail"){
                mover.stall = 0;
                Side& own = m_sides[side];
                if (mover.last_move == M::wish && own.wish == 2) own.wish = 0;
                if (mover.last_move == M::healingwish || mover.last_move == M::lunardance) own.healing_wish = own.lunar_dance = false;
                if ((mover.last_move == M::futuresight || mover.last_move == M::doomdesire) && m_sides[1 - side].future == 3) m_sides[1 - side].future = 0;
            }
        }
    }else{
        because(line);
    }
}

//  What is on the whole field or a side of it.
void Tracker::read_field(const Line& line){
    const std::string& tag = line.tag;
    const int gen = m_dex->gen();
    //  Who did it holds what makes it last longer?
    const auto longer = [&](I rock, int side){ return side >= 0 && item_of(side) == rock ? 8 : 5; };
    int of = -1;
    if (find(line.mark("of"), &of) == nullptr){
        of = m_mover;
    }

    if (tag == "-weather"){
        const std::string id = to_showdown_id(line.arg(0));
        const Weather weather = find_weather(id);
        if (line.marked("upkeep") && weather == m_field.weather){
            if (m_field.weather_turns != FOREVER && --m_field.weather_turns == 0){
                m_field.weather_turns = 3;
            }
            return;
        }
        m_field.weather = weather;
        m_field.weather_turns = 0;
        if (weather == Weather::NONE){
            return;
        }
        const std::string& from = line.mark("from");
        if (starts_with(from, "ability: ")){
            because(line);
            Seen* holder = find(line.mark("of"), &of);
            if (holder != nullptr){
                knows_ability(of, *holder, m_dex->find_ability(from.substr(9)));
            }
        }
        const I rock =
            weather == Weather::RAIN ? I::damprock : weather == Weather::SUN ? I::heatrock : weather == Weather::SAND ? I::smoothrock :
            weather == Weather::HAIL || weather == Weather::SNOW ? I::icyrock : I::NONE;
        const bool lasting = rock == I::NONE || (gen <= 5 && starts_with(from, "ability: "));
        m_field.weather_turns = (uint8_t)(lasting ? FOREVER : longer(rock, of));
    }else if (tag == "-fieldstart" || tag == "-fieldend"){
        const bool on = tag == "-fieldstart";
        const std::string id = effect_id(line.arg(0));
        const Terrain terrain = find_terrain(id);
        const uint8_t turns = on ? (uint8_t)5 : (uint8_t)0;
        if (on){
            const std::string& from = line.mark("from");
            Seen* holder = find(line.mark("of"), &of);
            if (starts_with(from, "ability: ") && holder != nullptr){
                knows_ability(of, *holder, m_dex->find_ability(from.substr(9)));
            }
        }
        if (terrain != Terrain::NONE){
            m_field.terrain = on ? terrain : Terrain::NONE;
            m_field.terrain_turns = (uint8_t)(on ? longer(I::terrainextender, of) : 0);
        }else if (id == "trickroom"){
            m_field.trick_room = turns;
        }else if (id == "gravity"){
            m_field.gravity = turns;
        }else if (id == "magicroom"){
            m_field.magic_room = turns;
        }else if (id == "wonderroom"){
            m_field.wonder_room = turns;
        }
    }else if (tag == "-sidestart" || tag == "-sideend"){
        const std::string& who = line.arg(0);
        const int side = who.size() >= 2 && who[1] == '2' ? 1 : 0;
        const SideCondition what = find_condition(effect_id(line.arg(1)));
        if (what == SideCondition::NONE){
            return;
        }
        uint8_t& turns = m_sides[side].conditions[(size_t)what];
        if (tag == "-sideend"){
            turns = 0;
            return;
        }
        switch (what){
        case SideCondition::REFLECT: case SideCondition::LIGHT_SCREEN: case SideCondition::AURORA_VEIL:
            turns = (uint8_t)longer(I::lightclay, side);
            break;
        case SideCondition::TAILWIND: turns = gen == 4 ? 3 : 4; break;
        case SideCondition::STEALTH_ROCK: case SideCondition::STICKY_WEB: turns = 1; break;
        case SideCondition::SPIKES: turns = (uint8_t)std::min(turns + 1, gen == 2 ? 1 : 3); break;
        case SideCondition::TOXIC_SPIKES: turns = (uint8_t)std::min(turns + 1, 2); break;
        default: turns = 5; break;
        }
    }else if (tag == "-swapsideconditions"){
        for (size_t c = 0; c < SIDE_CONDITIONS; c++){
            std::swap(m_sides[0].conditions[c], m_sides[1].conditions[c]);
        }
    }else if (tag == "-clearallboost"){
        for (SeenActive& out : m_out){
            std::fill(out.active.boosts, out.active.boosts + STATS, (int8_t)0);
        }
    }
}

//  Lines that did not come tell something too.
void Tracker::noticed(){
    for (int side = 0; side < 2; side++){
        SeenActive& out = m_out[side];
        Seen* mon = at(side);
        if (!out.rocks_due || mon == nullptr){
            continue;
        }
        out.rocks_due = false;
        if (side == m_me || m_dex->gen() < 8 || mon->item_known || !mon->alive()){
            continue;
        }
        const std::vector<A>& abilities = m_dex->species(mon->species).abilities;
        if (!has(abilities, A::magicguard) && mon->ability != A::magicguard){
            knows_item(side, *mon, I::heavydutyboots);
        }
    }
}

//  "|upkeep": what comes after the moves is done.
void Tracker::after_turn(){
    noticed();
    m_late = true;
    for (int side = 0; side < 2; side++){
        SeenActive& out = m_out[side];
        Active& active = out.active;
        Side& own = m_sides[side];
        Seen* mon = at(side);
        if (mon != nullptr && mon->alive()){
            if (side != m_me && !mon->item_known && !mon->item_changed){
                if (out.low && !out.ate && active.heal_block == 0){
                    for (const I item : {I::leftovers, I::blacksludge}){
                        if (!has(mon->not_items, item)) mon->not_items.push_back(item);
                    }
                }
                const std::vector<A>& abilities = m_dex->species(mon->species).abilities;
                if (out.dealt && !out.paid && !has(mon->not_items, I::lifeorb) && !has(abilities, A::magicguard) && !has(abilities, A::sheerforce)){
                    mon->not_items.push_back(I::lifeorb);
                }
            }
            for (uint8_t* turns : {
                &active.taunt, &active.throat_chop, &active.heal_block, &active.magnet_rise, &active.encore, &active.disable, &active.yawn, &active.syrup,
            }){
                one_less(*turns);
            }
            if (active.dynamax > 0) active.dynamax--;       //  The line that it is over comes only after this one.
            if (m_dex->gen() <= 4){
                if (active.has(Volatile::TRUANT)) active.clear(Volatile::TRUANT);
                else if (m_dex->gen() == 3 || !active.fresh) active.set(Volatile::TRUANT);
            }
            if (out.toxic && m_dex->gen() >= 3) mon->count = (uint8_t)std::min(mon->count + 1, 15);      //  Nobody saw it, by Magic Guard and the like.
            if (!active.fresh){
                one_less(active.slow_start);
            }
            if (active.has(Volatile::LOCKED_MOVE) && (!active.moved || mon->status == Status::SLP || out.locked_turns >= 3)){
                active.clear(Volatile::LOCKED_MOVE);
                active.locked = M::NONE;
            }
        }
        for (size_t c = 0; c < SIDE_CONDITIONS; c++){
            const SideCondition what = (SideCondition)c;
            if (
                what == SideCondition::REFLECT || what == SideCondition::LIGHT_SCREEN || what == SideCondition::AURORA_VEIL || what == SideCondition::SAFEGUARD ||
                what == SideCondition::MIST || what == SideCondition::TAILWIND || what == SideCondition::LUCKY_CHANT
            ){
                //  It would have ended: it holds what makes it last longer.
                if (own.conditions[c] == 1) own.conditions[c] = 4;
                if (own.conditions[c] > 0) own.conditions[c]--;
            }
        }
        if (own.future > 0) own.future--;
        if (own.wish > 0) own.wish--;
    }
    if (m_field.terrain != Terrain::NONE){
        if (m_field.terrain_turns <= 1) m_field.terrain_turns = 4;
        m_field.terrain_turns--;
    }
    one_less(m_field.trick_room);
    one_less(m_field.gravity);
    one_less(m_field.magic_room);
    one_less(m_field.wonder_room);
}

void Tracker::next_turn(){
    m_late = false;
    m_mover = -1;
    for (int side = 0; side < 2; side++){
        SeenActive& out = m_out[side];
        Active& active = out.active;
        out.dealt = out.paid = out.ate = false;
        if (!active.moved){
            active.stall = 0;
        }
        active.moved = active.hurt = active.dropped = active.raised = active.fresh = false;
        m_sides[side].fainted_last_turn = m_sides[side].fainted_now;
        m_sides[side].fainted_now = false;
    }
}


//  ---- The request ----

void Tracker::read_request(const std::string& json){
    const QJsonObject request = QJsonDocument::fromJson(QByteArray::fromStdString(json)).object();
    m_asked = Asked::NOTHING;
    m_options.clear();
    m_maybe_trapped = false;
    if (request.isEmpty()){
        return;
    }
    m_request_id = request["rqid"].toInt(m_request_id);
    const QJsonObject side = request["side"].toObject();
    const std::string id = text_of(side["id"]);
    if (id != "p1" && id != "p2"){
        return;
    }
    noticed();
    m_me = id == "p1" ? 0 : 1;
    if (!side["name"].toString().isEmpty()){
        m_players[m_me] = text_of(side["name"]);
    }

    //  Its own team
    std::vector<Seen>& team = m_teams[m_me];
    const QJsonArray list = side["pokemon"].toArray();
    std::vector<int> places;                 //  Of each of the list, in "team".
    std::vector<bool> taken(team.size());
    const bool preview = request["teamPreview"].toBool();
    int out = -1;
    for (const QJsonValue& value : list){
        const QJsonObject object = value.toObject();
        const std::string ident = text_of(object["ident"]);
        const size_t colon = ident.find(": ");
        Seen looks;
        looks.name = colon == std::string::npos ? "" : ident.substr(colon + 2);
        details(looks, text_of(object["details"]));
        int stats[5] = {};
        static const char* NAMES[] = {"atk", "def", "spa", "spd", "spe"};
        for (int c = 0; c < 5; c++){
            stats[c] = object["stats"].toObject()[NAMES[c]].toInt();
        }
        int slot = -1, best = 0;
        for (int c = 0; c < (int)team.size(); c++){
            const Seen& mon = team[c];
            if (taken[c] || m_dex->species(mon.species).base != m_dex->species(looks.species).base){
                continue;
            }
            const bool same = mon.stats_of != 0 && std::equal(stats, stats + 5, mon.stats);
            const int fits = 1 + (mon.name == looks.name ? 4 : 0) + (same ? 2 : 0) + (mon.stats_of == 0 || same || mon.stats_of != looks.now ? 1 : 0);
            if (fits > best){
                best = fits;
                slot = c;
            }
        }
        if (slot < 0){
            slot = (int)team.size();
            team.push_back(looks);
            taken.push_back(false);
        }
        taken[slot] = true;
        places.push_back(slot);
        Seen& mon = team[slot];
        mon.name = looks.name;
        mon.gender = looks.gender;
        mon.level = looks.level;
        mon.now = looks.now;
        const bool active = object["active"].toBool() && !preview;
        if (active){
            out = slot;
        }
        condition(mon, text_of(object["condition"]));
        const std::string health = text_of(object["condition"]);
        const size_t slash = health.find('/');
        const bool big = active && m_out[m_me].big;
        if (slash != std::string::npos){
            const int left = std::atoi(health.c_str()), whole = std::atoi(health.c_str() + slash + 1);
            mon.max_hp = big ? std::max(1, whole / 2) : whole;
            mon.hp = big && m_out[m_me].active.dynamax == 0 ? (left + 1) / 2 : left;
            mon.part = whole > 0 ? (double)left / whole : 1;
        }else{
            mon.hp = 0;
        }
        if (mon.stats_of == 0 || !(active && m_out[m_me].forme != 0)){
            for (int c = 0; c < 5; c++){
                mon.stats[c] = (uint16_t)std::clamp(stats[c], 0, 65535);
            }
            mon.stats_of = looks.now;
        }
        const A ability = m_dex->find_ability(text_of(object["baseAbility"]));
        mon.ability = ability;
        const I item = m_dex->find_item(text_of(object["item"]));
        mon.item_known = true;
        mon.item = item;
        if (mon.had == I::NONE && !mon.item_changed){
            mon.had = item;
        }
        if (object.contains("teraType")){
            mon.tera = Dex::find_type(text_of(object["teraType"]));
            mon.terastallized = !object["terastallized"].toString().isEmpty();
        }
        mon.gigantamax = mon.gigantamax || object["gigantamax"].toBool() || object["canGmax"].toBool();
        //  Its moves, but not those that it only has for now.
        const bool borrowed = active && (m_out[m_me].active.has(Volatile::TRANSFORMED) || m_out[m_me].mimic != M::NONE);
        if (!borrowed){
            std::vector<M> moves;
            for (const QJsonValue& name : object["moves"].toArray()){
                std::string move = text_of(name);
                if (starts_with(move, "hiddenpower")){
                    while (!move.empty() && move.back() >= '0' && move.back() <= '9') move.pop_back();
                }
                moves.push_back(m_dex->find_move(move));
            }
            std::vector<uint8_t> uses(moves.size());
            for (size_t c = 0; c < moves.size(); c++){
                for (size_t k = 0; k < mon.moves.size() && k < mon.uses.size(); k++){
                    if (same_move(mon.moves[k], moves[c], *m_dex)) uses[c] = mon.uses[k];
                }
            }
            mon.moves = moves;
            mon.uses = uses;
        }
        if (active && object.contains("ability")){
            const A now = m_dex->find_ability(text_of(object["ability"]));
            m_out[m_me].ability = now == ability ? A::NONE : now;
        }
    }
    if (m_turn == 0 && !preview && list.size() > 0){
        //  Only some of the team were brought.
        std::vector<Seen> kept;
        for (int& slot : places){
            kept.push_back(team[slot]);
            if (slot == out){
                out = -2 - (int)kept.size();
            }
            slot = (int)kept.size() - 1;
        }
        team = kept;
        if (out <= -3){
            out = -out - 3;
        }
        m_slot[m_me] = -1;
    }
    if (preview){
        m_team_size[m_me] = (int)list.size();
    }
    if (out >= 0){
        m_slot[m_me] = out;
        team[out].met = true;
    }
    if (request["wait"].toBool()){
        return;
    }

    //  What it can do
    if (preview){
        m_asked = Asked::TEAM;
        for (size_t c = 0; c < places.size(); c++){
            std::string order = std::to_string(c + 1);
            for (size_t k = 0; k < places.size(); k++){
                if (k != c) order += std::to_string(k + 1);
            }
            m_options.push_back({(uint8_t)(SWITCH_1 + places[c]), "team " + order, "Start with " + team[places[c]].name});
        }
        return;
    }
    const auto add_switches = [&](bool fainted){
        for (size_t c = 0; c < places.size(); c++){
            const Seen& mon = team[places[c]];
            if (places[c] != m_slot[m_me] && mon.alive() != fainted){
                m_options.push_back({(uint8_t)(SWITCH_1 + places[c]), "switch " + std::to_string(c + 1), (fainted ? "Revive " : "Switch to ") + mon.name});
            }
        }
    };
    if (request.contains("forceSwitch")){
        bool revive = false;
        for (const QJsonValue& value : list){
            revive = revive || value.toObject()["reviving"].toBool();
        }
        m_asked = revive ? Asked::REVIVE : Asked::SWITCH;
        add_switches(revive);
        return;
    }

    m_asked = Asked::MOVE;
    const QJsonObject active = request["active"].toArray().at(0).toObject();
    m_maybe_trapped = active["maybeTrapped"].toBool();
    const QJsonArray moves = active["moves"].toArray();
    if (m_slot[m_me] < 0){
        return;
    }
    Seen& mon = team[m_slot[m_me]];
    SeenActive& own = m_out[m_me];
    const bool borrowed = own.active.has(Volatile::TRANSFORMED) || own.mimic != M::NONE;
    const size_t has_moves = borrowed ? 4 : mon.moves.size();
    const bool only_one = moves.size() == 1 && (has_moves != 1 || active["trapped"].toBool());
    const std::string first = text_of(moves.at(0).toObject()["id"]);
    if (!only_one || first == "fight"){
        //  It is not in the middle of anything.
        own.active.clear(Volatile::MUST_RECHARGE);
        own.active.clear(Volatile::CHARGING);
        own.active.clear(Volatile::LOCKED_MOVE);
        own.active.locked = M::NONE;
        own.active.hidden = false;
    }
    if (only_one){
        uint8_t code = FORCED;
        if (first == "fight"){
            //  Generation 1: it cannot move, or hardly. Which move does not matter then.
            code = MOVE_1;
        }
        m_options.push_back({code, "move 1", text_of(moves.at(0).toObject()["move"])});
    }else{
        const QJsonArray big = active["maxMoves"].toObject()["maxMoves"].toArray();
        const QJsonArray z_moves = active["canZMove"].toArray();
        for (int c = 0; c < moves.size() && c < 4; c++){
            const QJsonObject move = moves.at(c).toObject();
            std::string name = text_of(move["id"]);
            const M known = m_dex->find_move(name);
            const std::string text = text_of(move["move"]);
            if (borrowed){
                own.active.moves[c] = known;
                own.active.copied_pp[c] = (uint8_t)std::clamp(move["pp"].toInt(), 0, 250);
            }else if (c < (int)mon.uses.size() && move.contains("pp") && move.contains("maxpp")){
                mon.uses[c] = (uint8_t)std::clamp(move["maxpp"].toInt() - move["pp"].toInt(), 0, 250);
            }
            const std::string choice = "move " + std::to_string(c + 1);
            const bool possible = !move["disabled"].toBool() && !(move["disabled"].isString() && !move["disabled"].toString().isEmpty());
            if (possible){
                m_options.push_back({(uint8_t)(MOVE_1 + c), choice, text});
            }
            const uint8_t special = (uint8_t)(SPECIAL_1 + c);
            if (possible && active["canMegaEvo"].toBool()) m_options.push_back({special, choice + " mega", text + ", with the Mega Evolution"});
            else if (possible && active["canMegaEvoX"].toBool()) m_options.push_back({special, choice + " megax", text + ", with the Mega Evolution"});
            else if (possible && active["canMegaEvoY"].toBool()) m_options.push_back({special, choice + " megay", text + ", with the Mega Evolution"});
            else if (possible && active["canUltraBurst"].toBool()) m_options.push_back({special, choice + " ultra", text + ", with the Ultra Burst"});
            else if (active["canDynamax"].toBool()){
                if (!big.at(c).toObject()["disabled"].toBool()) m_options.push_back({special, choice + " dynamax", text + ", dynamaxed"});
            }else if (z_moves.at(c).isObject()) m_options.push_back({special, choice + " zmove", text_of(z_moves.at(c).toObject()["move"])});
            else if (possible && !active["canTerastallize"].toString().isEmpty()) m_options.push_back({special, choice + " terastallize", text + ", terastallized"});
        }
    }
    if (!active["trapped"].toBool()){
        add_switches(false);
    }

    //  A format can be without Dynamax or Terastallization: then nobody has it.
    const int gen = m_dex->gen();
    if (m_turn == 1 && moves.size() > 1){
        if (gen == 8 && !m_sides[m_me].dynamax_used && !active["canDynamax"].toBool()){
            const std::string& name = m_dex->species(m_dex->species(mon.species).base).id;
            if (name != "zacian" && name != "zamazenta" && name != "eternatus") m_no_special[0] = m_no_special[1] = true;
        }
        if (gen == 9 && !m_sides[m_me].tera_used && active["canTerastallize"].toString().isEmpty()){
            m_no_special[0] = m_no_special[1] = true;
        }
    }
}


//  ---- What it could be ----

//  Its own: everything is known.
KnownSet Tracker::own_set(const Seen& mon) const{
    KnownSet set;
    set.level = mon.level;
    set.moves = mon.moves;
    set.ability = mon.ability;
    set.item = mon.had != I::NONE ? mon.had : mon.item;
    set.tera = mon.tera;
    set.gigantamax = mon.gigantamax;
    for (int c = 0; c < 6; c++){
        set.evs[c] = m_dex->gen() <= 2 ? (uint8_t)252 : (uint8_t)84;
        set.ivs[c] = m_dex->gen() <= 2 ? (uint8_t)30 : (uint8_t)31;
    }
    return set;
}

//  A set that this Pokemon can have, by what was seen of it.
KnownSet Tracker::guess(const Seen& mon, Random& random) const{
    const std::vector<KnownSet>& sets = m_dex->sets(mon.species, m_random);
    const bool mega = mon.now != mon.species && m_dex->species(mon.now).mega;
    const auto wrong = [&](const KnownSet& set){
        int points = 0;
        for (const M move : mon.moves){
            bool found = false;
            for (const M other : set.moves) found = found || same_move(move, other, *m_dex);
            points += found ? 0 : 6;
        }
        if (mon.had != I::NONE){
            points += set.item == mon.had ? 0 : 3;
        }else if (mon.item_known && !mon.item_changed && mon.item == I::NONE){
            points += set.item == I::NONE ? 0 : 3;
        }else{
            if (has(mon.not_items, set.item)) points += 3;
            if (mon.no_choice && m_dex->item(set.item).choice) points += 3;
        }
        if (mega){
            const auto& megas = m_dex->item(set.item).mega;
            points += std::any_of(megas.begin(), megas.end(), [&](const auto& one){ return one.second == mon.now; }) ? 0 : 3;
        }
        if (mon.ability != A::NONE && mon.ability != set.ability) points += 2;
        if (mon.tera != Type::NONE && mon.tera != set.tera) points += 1;
        return points;
    };
    int least = 1000;
    uint64_t total = 0;
    const KnownSet* chosen = nullptr;
    for (const KnownSet& set : sets){
        const int points = wrong(set);
        if (points < least){
            least = points;
            total = 0;
        }
        if (points == least){
            total += set.times;
            if (random.unit() * (double)total < set.times) chosen = &set;
        }
    }
    KnownSet set;
    if (chosen != nullptr){
        set = *chosen;
    }else{
        for (int c = 0; c < 6; c++){
            set.evs[c] = m_dex->gen() <= 2 ? (uint8_t)252 : (uint8_t)84;
            set.ivs[c] = m_dex->gen() <= 2 ? (uint8_t)30 : (uint8_t)31;
        }
    }
    if (mon.level != 0){
        set.level = mon.level;
    }

    //  What is known goes for what was guessed.
    std::vector<M> moves = mon.moves;
    for (M& move : moves){
        for (const M other : set.moves){
            if (same_move(move, other, *m_dex)) move = other;
        }
    }
    for (const M other : set.moves){
        if (moves.size() < 4 && !has(moves, other)) moves.push_back(other);
    }
    //  The order of the known ones first: put_team() reads their PP by it.
    set.moves = moves;
    if (set.moves.size() < 4 && sets.empty()){
        //  Nobody knows: a good move of each of its types.
        const Species& data = m_dex->species(mon.species);
        const Category category = data.stats[SPA] > data.stats[ATK] ? Category::SPECIAL : Category::PHYSICAL;
        for (const Type type : data.types){
            const Move* good = nullptr;
            for (size_t c = 1; c < m_dex->move_count(); c++){
                const Move& move = m_dex->move((M)c);
                if (
                    !move.exists || move.is_z || move.is_max || move.type != type || move.power < 60 || move.power > 95 || (move.accuracy != 0 && move.accuracy < 95) ||
                    move.has(F_CHARGE) || move.has(F_RECHARGE) || move.has(F_FUTURE) || move.pp < 16 || (m_dex->gen() >= 4 && move.category != category) || is_hidden_power((M)c, *m_dex)
                ){
                    continue;
                }
                if (good == nullptr || move.power > good->power) good = &move;
            }
            if (good != nullptr && set.moves.size() < 4 && !has(set.moves, good->id)) set.moves.push_back(good->id);
        }
    }
    if (mon.had != I::NONE){
        set.item = mon.had;
    }else if (mon.item_known && !mon.item_changed){
        set.item = mon.item;
    }
    if (mon.ability != A::NONE){
        set.ability = mon.ability;
    }else if (set.ability == A::NONE && m_dex->gen() >= 3 && !m_dex->species(mon.species).abilities.empty()){
        set.ability = m_dex->species(mon.species).abilities[0];
    }
    if (mon.tera != Type::NONE){
        set.tera = mon.tera;
    }
    set.gigantamax = set.gigantamax || mon.gigantamax;
    return set;
}

//  The team of a side as it could be. "places": where each of m_teams went to; -1: nowhere.
void Tracker::put_team(State& state, int side, std::vector<int>& places, Worlds& worlds, Random& random) const{
    std::vector<Seen> team = m_teams[side];
    places.assign(team.size(), -1);
    const bool own = side == m_me;
    const size_t size = own ? team.size() : (size_t)std::clamp(m_team_size[side], 1, 6);

    //  Those that were seen, then some of those that were only shown, then anybody.
    std::vector<int> order;
    for (int c = 0; c < (int)team.size(); c++){
        if (own || team[c].met) order.push_back(c);
    }
    if (!own){
        std::vector<int> rest;
        for (int c = 0; c < (int)team.size(); c++){
            if (!team[c].met) rest.push_back(c);
        }
        while (order.size() < size && !rest.empty()){
            const int pick = random.below((int)rest.size());
            order.push_back(rest[pick]);
            rest.erase(rest.begin() + pick);
        }
        const std::vector<uint16_t>& all = m_dex->random_species();
        while (order.size() < size && !all.empty()){
            Seen anybody;
            bool twice = true;
            for (int tries = 0; tries < 50 && twice; tries++){
                anybody.species = anybody.now = all[random.below((int)all.size())];
                twice = false;
                for (const int c : order){
                    twice = twice || m_dex->species(team[c].species).base == m_dex->species(anybody.species).base;
                }
            }
            order.push_back((int)team.size());
            team.push_back(anybody);
        }
    }

    Side& there = state.sides[side];
    for (size_t k = 0; k < order.size() && k < 6; k++){
        const Seen& seen = team[order[k]];
        if (order[k] < (int)places.size()){
            places[order[k]] = (int)k;
        }
        const KnownSet set = own ? own_set(seen) : guess(seen, random);
        uint16_t now = seen.now;
        uint16_t species = seen.stats_of != 0 ? seen.stats_of : seen.species;
        if (set.ability == A::battlebond && species == now && m_dex->species(species).id == "greninja"){
            const uint16_t bond = m_dex->find_species("greninjabond");      //  Its name does not always say so.
            if (bond != 0) species = now = bond;
        }
        const uint16_t known[6] = {(uint16_t)seen.max_hp, seen.stats[0], seen.stats[1], seen.stats[2], seen.stats[3], seen.stats[4]};
        const Build* build = worlds.builds.make(species, set, seen.gender, seen.stats_of != 0 ? known : nullptr);
        if (now != build->species){
            //  It became another: is that one of those it can become?
            const Build* next = nullptr;
            for (const Build* one : {build->mega, build->other, build->other != nullptr ? build->other->other : nullptr}){
                if (one != nullptr && one->species == now && next == nullptr) next = one;
            }
            if (next == nullptr){
                KnownSet same = set;
                const Species& data = m_dex->species(now);
                if (data.mega || data.abilities.size() == 1){
                    same.ability = data.abilities.empty() ? set.ability : data.abilities[0];
                }
                next = worlds.builds.make(now, same, seen.gender, nullptr);
            }
            build = next;
        }

        Mon& mon = there.team[k];
        mon.build = build;
        const bool big = m_slot[side] == order[k] && m_out[side].active.dynamax > 0 && build->max_hp > 1;
        const int whole = build->max_hp * (big ? 2 : 1);
        if (!seen.alive()){
            mon.hp = 0;
        }else if (own && seen.max_hp > 0){
            mon.hp = (uint16_t)std::clamp(seen.hp, 1, whole);
        }else{
            const double more = seen.rests && set.ability == A::regenerator && seen.now == seen.species ? 1.0 / 3 : 0;
            mon.hp = (uint16_t)std::clamp((int)std::lround((seen.part + more) * whole), 1, whole);
        }
        mon.item = seen.item_known ? seen.item : set.item;
        mon.used_item = seen.used_item;
        mon.terastallized = seen.terastallized;
        mon.ability_used = seen.ability_used;
        mon.times_hit = seen.times_hit;
        for (int c = 0; c < 4; c++){
            const int used = c < (int)seen.uses.size() ? seen.uses[c] : 0;
            mon.pp[c] = build->moves[c] == M::NONE ? (uint8_t)0 : (uint8_t)std::max(seen.uses.empty() || own ? 0 : 1, build->pp[c] - used);
        }

        //  How much longer?
        mon.status = mon.hp > 0 ? seen.status : Status::NONE;
        mon.rested = seen.rested;
        const int gen = m_dex->gen();
        if (mon.status == Status::SLP){
            int least = 2, most = 4;
            if (seen.rested){
                least = most = gen == 1 ? 2 : 3;
            }else if (gen == 1){
                least = 1; most = 7;
            }else if (gen == 2){
                most = 7;
            }else if (gen <= 4){
                most = 5;
            }else if (m_dex->champions()){
                most = 3;
            }
            least = std::max(least, seen.count + 1);
            mon.status_turns = (uint8_t)(most <= least ? std::max(1, least - seen.count) : least + random.below(most - least + 1) - seen.count);
        }else if (mon.status == Status::TOX){
            mon.status_turns = seen.count;
        }else if (mon.status == Status::FRZ && m_dex->champions()){
            mon.status_turns = (uint8_t)std::max(1, 3 - seen.count);
        }
    }

    const Side& known = m_sides[side];
    std::copy(known.conditions, known.conditions + SIDE_CONDITIONS, there.conditions);
    there.future = known.future;
    there.future_move = known.future_move;
    there.wish = known.wish;
    there.healing_wish = known.healing_wish;
    there.lunar_dance = known.lunar_dance;
    there.mega_used = known.mega_used;
    there.z_used = known.z_used;
    there.dynamax_used = known.dynamax_used || m_no_special[side];
    there.tera_used = known.tera_used || m_no_special[side];
    there.fainted_last_turn = known.fainted_last_turn;
    there.fainted_now = known.fainted_now;
}

//  Who is out, once both teams are there.
void Tracker::put_active(State& state, int side, const std::vector<int> places[2], Random& random) const{
    Side& there = state.sides[side];
    const SeenActive& seen = m_out[side];
    const Seen& mon = m_teams[side][m_slot[side]];
    const int gen = m_dex->gen();
    const Active made = there.active;       //  As it comes in.
    Active active = seen.active;
    active.slot = made.slot;
    active.ability = made.ability;
    active.species = made.species;
    for (int c = 0; c < 4; c++){
        if (!active.has(Volatile::TRANSFORMED)) active.moves[c] = made.moves[c];
    }
    std::copy(made.stats, made.stats + 5, active.stats);
    if (!seen.types_changed){
        std::copy(made.types, made.types + 2, active.types);
    }

    if (active.has(Volatile::TRANSFORMED) && seen.copy_slot >= 0 && seen.copy_slot < (int)places[1 - side].size() && places[1 - side][seen.copy_slot] >= 0){
        const Build& into = *state.sides[1 - side].team[places[1 - side][seen.copy_slot]].build;
        active.species = into.species;
        active.ability = into.ability;
        std::copy(into.stats, into.stats + 5, active.stats);
        if (!seen.types_changed){
            std::copy(into.types, into.types + 2, active.types);
        }
        for (int c = 0; c < 4; c++){
            //  What was seen of its moves then may be less than it has.
            if (side != m_me || active.moves[c] == M::NONE){
                active.moves[c] = into.moves[c];
                if (active.copied_pp[c] == 0 && side != m_me) active.copied_pp[c] = 1;
            }
        }
    }else if (seen.mimic != M::NONE){
        for (int c = 0; c < 4; c++){
            if (made.moves[c] == M::mimic) active.moves[c] = seen.mimic;
        }
    }
    if (seen.ability != A::NONE){
        active.ability = seen.ability;
    }

    //  "Hidden Power" says nothing of its type.
    for (M* move : {&active.last_move, &active.locked, &active.encored, &active.disabled}){
        for (int c = 0; c < 4; c++){
            if (*move == M::hiddenpower && is_hidden_power(active.moves[c], *m_dex)) *move = active.moves[c];
        }
    }

    //  What only the server knows
    const int whole = there.mon().build->max_hp;
    if (active.has(Volatile::SUBSTITUTE)){
        const int most = std::max(1, whole / 4);
        active.substitute = (uint16_t)(seen.substitute_hit ? 1 + random.below(most) : most);
    }
    active.confusion = 0;
    if (seen.confused){
        const int least = std::max(2, seen.confused_turns + 1);
        active.confusion = (uint8_t)std::max(1, least + random.below(std::max(1, 5 - least + 1)) - seen.confused_turns);
        active.set(Volatile::CONFUSION);
    }
    active.bound = 0;
    if (seen.bound && gen >= 2){
        const bool claw = state.sides[1 - side].mon().item == I::gripclaw;
        const int most = claw ? 8 : gen >= 5 ? 6 : 6;
        const int least = std::max(claw ? 8 : gen >= 5 ? 5 : 3, seen.bound_turns + 1);
        active.bound = (uint8_t)std::max(1, least + random.below(std::max(1, most - least + 1)) - seen.bound_turns);
    }
    active.locked_turns = 0;
    if (active.has(Volatile::LOCKED_MOVE)){
        //  Two or three turns in all.
        active.locked_turns = seen.locked_turns >= 2 ? (uint8_t)0 : (uint8_t)random.below(2);
    }else if (active.has(Volatile::TRAPPED_BY_MOVE)){
        //  Two to five.
        int total;
        do{
            const int luck = random.below(8);
            total = luck < 3 ? 2 : luck < 6 ? 3 : luck < 7 ? 4 : 5;
        }while (total <= seen.locked_turns && seen.locked_turns < 5);
        active.locked_turns = (uint8_t)std::max(1, total - seen.locked_turns);
    }

    //  What follows from what it has
    const Mon& own = there.mon();
    active.choice = M::NONE;
    if (!seen.chosen.empty() && active.dynamax == 0 && (m_dex->item(own.item).choice || active.ability == A::gorillatactics)){
        for (const M move : active.moves){
            if (same_move(seen.chosen.back(), move, *m_dex)) active.choice = move;
        }
    }
    if (active.ability != A::truant){
        active.clear(Volatile::TRUANT);
    }
    if (seen.lost_item && own.item == I::NONE && active.ability == A::unburden){
        active.set(Volatile::UNBURDEN);
    }
    if (active.ability != A::slowstart){
        active.slow_start = 0;
    }
    there.active = active;
    (void)mon;
}

//  What is the opponent still going to do this turn?
uint8_t Tracker::guess_move(State& state, int side, Random& random) const{
    Battle battle(*m_dex, random);
    double total = 0;
    uint8_t chosen = PASS;
    const Active& active = state.sides[side].active;
    for (uint8_t slot = 0; slot < 4; slot++){
        if (active.moves[slot] == M::NONE || (active.choice != M::NONE && active.moves[slot] != active.choice)){
            continue;
        }
        const double worth = 0.05 + std::max(0.0, battle.pressure(state, side, slot));
        total += worth;
        if (random.unit() * total < worth) chosen = slot;
    }
    return chosen;
}

std::unique_ptr<Worlds> Tracker::worlds(size_t count, Random& random) const{
    auto worlds = std::make_unique<Worlds>(*m_dex);
    if (m_me < 0){
        return worlds;
    }
    const bool lead = m_asked == Asked::TEAM;
    if (!lead && (m_slot[0] < 0 || m_slot[1] < 0 || m_slot[0] >= (int)m_teams[0].size() || m_slot[1] >= (int)m_teams[1].size())){
        return worlds;
    }
    for (size_t c = 0; c < count; c++){
        State state;
        state.terrain = m_field.terrain;
        state.terrain_turns = m_field.terrain_turns;
        state.trick_room = m_field.trick_room;
        state.gravity = m_field.gravity;
        state.magic_room = m_field.magic_room;
        state.wonder_room = m_field.wonder_room;
        state.turn = (uint16_t)std::max(1, m_turn);
        std::vector<int> places[2];
        put_team(state, 0, places[0], *worlds, random);
        put_team(state, 1, places[1], *worlds, random);
        if (lead){
            worlds->states.push_back(state);
            continue;
        }

        Battle battle(*m_dex, random);
        for (int side = 0; side < 2; side++){
            Side& there = state.sides[side];
            const int slot = std::max(0, places[side][m_slot[side]]);
            const uint8_t count_down = there.team[slot].status_turns;
            battle.put_in(state, side, slot);
            there.mon().status_turns = count_down;
            //  Who it was that wished, and foresaw.
            const Side& known = m_sides[side];
            if (known.wish > 0){
                const int from = m_dex->gen() >= 5 && known.wish_hp < places[side].size() ? std::max(0, places[side][known.wish_hp]) : slot;
                there.wish_hp = (uint16_t)std::max(1, there.team[from].build->max_hp / 2);
            }
            if (known.future > 0){
                there.future_from = (uint8_t)(known.future_from < places[1 - side].size() ? std::max(0, places[1 - side][known.future_from]) : 0);
            }
        }
        //  (Only now: it goes when somebody comes in that does not bring it.)
        state.weather = m_field.weather;
        state.weather_turns = m_field.weather_turns;
        //  Another forme, for as long as it is out
        for (int side = 0; side < 2; side++){
            const SeenActive& seen = m_out[side];
            if (seen.forme == 0 || seen.active.has(Volatile::TRANSFORMED)){
                continue;
            }
            const Build* build = state.sides[side].mon().build;
            const Build* next = nullptr;
            for (const Build* one : {build->mega, build->other, build->other != nullptr ? build->other->other : nullptr}){
                if (one != nullptr && one->species == seen.forme && next == nullptr) next = one;
            }
            if (next == nullptr){
                KnownSet same = side == m_me ? own_set(m_teams[side][m_slot[side]]) : KnownSet();
                same.level = build->level;
                same.ability = build->ability;
                next = worlds->builds.make(seen.forme, same, build->gender, nullptr);
            }
            battle.look_like(state, side, next);
        }
        for (int side = 0; side < 2; side++){
            put_active(state, side, places, random);
        }

        const int foe = 1 - m_me;
        const bool down = state.sides[foe].mon().hp == 0;
        if (m_asked == Asked::SWITCH || m_asked == Asked::REVIVE){
            const bool fainted = state.sides[m_me].mon().hp == 0;
            state.phase = fainted ? Phase::REPLACE : Phase::PIVOT;
            state.choosers = (uint8_t)(1 << m_me | (fainted && down ? 1 << foe : 0));
            const M last = state.sides[m_me].active.last_move;
            state.pivot =
                fainted ? Move::Pivot::NONE : last == M::batonpass ? Move::Pivot::BATON_PASS : last == M::shedtail ? Move::Pivot::SHED_TAIL : Move::Pivot::YES;
            state.started = true;
            state.late = m_late || (m_dex->gen() == 1 && fainted);
            if (!fainted && !m_late && !down && !m_out[foe].active.moved && !m_out[foe].active.fresh){
                state.todo[foe] = guess_move(state, foe, random);
            }
        }else{
            for (Side& side : state.sides){
                Active& active = side.active;
                active.moved = active.hurt = active.dropped = active.raised = active.fresh = false;
            }
        }
        worlds->states.push_back(state);
    }
    return worlds;
}


//  ---- For whoever helps to choose ----

std::string Tracker::describe() const{
    std::string text = "Generation " + std::to_string(m_dex->gen()) + ", turn " + std::to_string(m_turn) + ".\n";
    static const char* WEATHERS[] = {"", "harsh sunlight", "rain", "a sandstorm", "hail", "snow", "extremely harsh sunlight", "heavy rain", "strong winds"};
    static const char* TERRAINS[] = {"", "Electric Terrain", "Grassy Terrain", "Misty Terrain", "Psychic Terrain"};
    if (m_field.weather != Weather::NONE) text += std::string("Weather: ") + WEATHERS[(size_t)m_field.weather] + ".\n";
    if (m_field.terrain != Terrain::NONE) text += std::string("Terrain: ") + TERRAINS[(size_t)m_field.terrain] + ".\n";
    if (m_field.trick_room > 0) text += "Trick Room is up.\n";
    if (m_field.gravity > 0) text += "Gravity is up.\n";

    static const char* STAT_NAMES[] = {"Attack", "Defense", "Sp. Atk", "Sp. Def", "Speed", "accuracy", "evasion"};
    static const char* CONDITIONS[] = {
        "", "Reflect", "Light Screen", "Aurora Veil", "Safeguard", "Mist", "Tailwind", "Lucky Chant", "Stealth Rock", "Spikes", "Toxic Spikes", "Sticky Web",
    };
    for (const int side : {std::max(0, m_me), 1 - std::max(0, m_me)}){
        const bool own = side == m_me;
        text += own ? "\nYour team:\n" : "\nThe opponent's team, as far as it was seen:\n";
        for (int c = 0; c < (int)m_teams[side].size(); c++){
            const Seen& mon = m_teams[side][c];
            const bool out = c == m_slot[side];
            const Species& data = m_dex->species(mon.now);
            text += "- " + data.name;
            if (mon.level != 0) text += ", level " + std::to_string(mon.level);
            if (out) text += ", in the battle now";
            if (!mon.alive()){
                text += ", fainted\n";
                continue;
            }
            text += ", " + std::to_string((int)std::ceil(mon.part * 100)) + "% HP";
            if (mon.status != Status::NONE) text += std::string(", ") + status_name(mon.status);
            if (mon.terastallized) text += std::string(", terastallized to ") + Dex::type_name(mon.tera);
            if (mon.ability != A::NONE && m_dex->ability(mon.ability).exists) text += ", ability " + m_dex->ability(mon.ability).name;
            if (mon.item_known) text += mon.item == I::NONE ? std::string(", no item") : ", holds " + m_dex->item(mon.item).name;
            if (!mon.moves.empty()){
                text += ", moves: ";
                for (size_t k = 0; k < mon.moves.size(); k++){
                    text += (k == 0 ? "" : ", ") + m_dex->move(mon.moves[k]).name;
                }
            }
            if (out){
                const Active& active = m_out[side].active;
                for (size_t k = 0; k < STATS; k++){
                    if (active.boosts[k] != 0) text += std::string(", ") + STAT_NAMES[k] + (active.boosts[k] > 0 ? " +" : " ") + std::to_string(active.boosts[k]);
                }
                if (active.has(Volatile::SUBSTITUTE)) text += ", behind a substitute";
                if (active.has(Volatile::LEECH_SEED)) text += ", seeded";
                if (m_out[side].confused) text += ", confused";
                if (active.dynamax > 0) text += ", dynamaxed";
                if (active.perish > 0) text += ", faints in " + std::to_string(active.perish) + " turns (Perish Song)";
            }
            text += "\n";
        }
        const int unseen = own ? 0 : m_team_size[side] - (int)m_teams[side].size();
        if (unseen > 0) text += "- and " + std::to_string(unseen) + " that were not seen yet\n";
        std::string on;
        for (size_t c = 1; c < SIDE_CONDITIONS; c++){
            if (m_sides[side].conditions[c] > 0) on += (on.empty() ? "" : ", ") + std::string(CONDITIONS[c]);
        }
        if (!on.empty()) text += std::string(own ? "On your side: " : "On the opponent's side: ") + on + ".\n";
    }
    return text;
}



}
}
}
