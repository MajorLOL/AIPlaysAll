/*  AIPlaysAll Pokemon XD: the random number generator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The order of the calls of the generator comes from PokemonXDRNGLibrary
 *  (QuickBattle, MenuAdvancePlanner, XDRNGSystem, GCSlot) and xddb of
 *  yatsuna827, MIT.
 *
 */

#include <algorithm>
#include <cmath>
#include <limits>
#include "AIPlaysAll_PokemonXdRng.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr uint32_t RNG_MULTIPLY = 0x343FD;
constexpr uint32_t RNG_ADD = 0x269EC3;

//  The next number, 16 bits.
inline uint32_t next(uint32_t& state){
    state = state * RNG_MULTIPLY + RNG_ADD;
    return state >> 16;
}
//  A number of steps that is known here already.
template <uint32_t STEPS>
inline void skip(uint32_t& state){
    struct Jump{
        uint32_t multiply = 1;
        uint32_t add = 0;
        constexpr Jump(){
            for (uint32_t c = 0; c < STEPS; c++){
                add = add * RNG_MULTIPLY + RNG_ADD;
                multiply *= RNG_MULTIPLY;
            }
        }
    };
    constexpr Jump JUMP;
    state = state * JUMP.multiply + JUMP.add;
}

inline bool would_be_shiny(uint32_t psv, uint32_t tsv){
    return (psv ^ tsv) < 8;
}

//  The EVs of a Pokemon of a quick battle: numbers are added until the sum is
//  close to 510, and then it is made 510. Only those of the HP matter here.
//  "tries": how many times it added numbers, minus one.
constexpr int MOST_EV_TRIES = 100;
constexpr uint32_t EVS_TOO_MANY = 530;
inline uint32_t make_hp_evs(uint32_t& state, int& tries){
    uint32_t evs[6] = {};
    uint32_t sum = 0;
    for (tries = 0; tries <= MOST_EV_TRIES; tries++){
        sum = 0;
        for (uint32_t& ev : evs){
            ev = (ev + next(state)) & 0xff;
            sum += ev;
        }
        if (sum <= 490){
            continue;
        }
        if (sum < EVS_TOO_MANY){
            break;
        }
        if (tries != MOST_EV_TRIES){
            std::fill(std::begin(evs), std::end(evs), 0);
        }
    }
    for (size_t c = 0; sum != 510; c = (c + 1) % 6){
        if (sum < 510 && evs[c] < 255){
            evs[c]++;
            sum++;
        }else if (sum > 510 && evs[c] != 0){
            evs[c]--;
            sum--;
        }
    }
    return evs[0];
}
inline uint32_t make_hp_evs(uint32_t& state){
    int tries;
    return make_hp_evs(state, tries);
}
//  Those of a Pokemon that is made when Quick Battle opens, and never shown.
inline void skip_hidden_evs(uint32_t& state){
    for (int tries = 0; tries <= 100; tries++){
        uint32_t sum = 0;
        for (int c = 0; c < 6; c++){
            sum += next(state) & 0xff;
        }
        if (sum <= 510){
            return;
        }
    }
}

inline uint32_t make_psv(uint32_t& state, uint32_t tsv){
    uint32_t psv;
    do{
        const uint32_t high = next(state);
        psv = high ^ next(state);
    }while (would_be_shiny(psv, tsv));
    return psv;
}

//  One of the four, level 100: its HP above the lowest that it can have.
inline int make_quick_pokemon(uint32_t& state, uint32_t tsv, uint32_t& psv){
    skip<2>(state);
    const uint32_t iv = next(state) & 31;
    skip<2>(state);     //  The other IVs, the ability.
    psv = make_psv(state, tsv);
    return (int)(iv + make_hp_evs(state) / 4);
}
//  The same, for the lower bits of the state alone.
inline int make_quick_hp(uint32_t& state){
    skip<2>(state);
    const uint32_t iv = next(state) & 31;
    skip<4>(state);
    return (int)(iv + make_hp_evs(state) / 4);
}

//  The ID of the opponent is made again until none of its Pokemon is shiny.
inline void make_other_tsv(uint32_t& state, uint32_t tsv, uint32_t psv0, uint32_t psv1){
    for (uint32_t psv : {psv0, psv1}){
        while (would_be_shiny(psv, tsv)){
            const uint32_t high = next(state);
            tsv = high ^ next(state);
        }
    }
}

//  From the state after the number that chooses the player's team.
//  "found(index, hp)": the HP of one of the four, in the order in which they are
//  made (the computer's two, the player's two). False: that is enough.
template <typename Found>
inline bool make_quick_teams(uint32_t& state, uint32_t tsv, std::array<uint16_t, 4>& psvs, Found&& found){
    skip<1>(state);     //  The field.
    uint32_t enemy_tsv = next(state);
    enemy_tsv ^= next(state);
    std::array<uint32_t, 4> psv{};
    for (int c = 0; c < 2; c++){
        const int hp = make_quick_pokemon(state, tsv, psv[(size_t)c]);
        if (!found(c, hp)){
            return false;
        }
    }
    make_other_tsv(state, enemy_tsv, psv[0], psv[1]);
    skip<1>(state);
    uint32_t player_tsv = next(state);
    player_tsv ^= next(state);
    for (int c = 2; c < 4; c++){
        const int hp = make_quick_pokemon(state, tsv, psv[(size_t)c]);
        if (!found(c, hp)){
            return false;
        }
    }
    make_other_tsv(state, player_tsv, psv[2], psv[3]);
    for (size_t c = 0; c < 4; c++){
        psvs[c] = (uint16_t)psv[c];
    }
    return true;
}

}   //  namespace


//
//  Quick Battle
//

const std::array<XdQuickTeam, XD_QUICK_TEAMS>& xd_quick_player_teams(){
    static const std::array<XdQuickTeam, XD_QUICK_TEAMS> TEAMS{{
        {{"MEWTWO",   "ENTEI"},   {322, 340}},
        {{"MEW",      "RAIKOU"},  {310, 290}},
        {{"DEOXYS",   "BLISSEY"}, {210, 620}},
        {{"RAYQUAZA", "CLAYDOL"}, {320, 230}},
        {{"JIRACHI",  "SUICUNE"}, {310, 310}},
    }};
    return TEAMS;
}
const std::array<XdQuickTeam, XD_QUICK_TEAMS>& xd_quick_enemy_teams(){
    static const std::array<XdQuickTeam, XD_QUICK_TEAMS> TEAMS{{
        {{"ARTICUNO",   "SWAMPERT"}, {290, 310}},
        {{"ZAPDOS",     "BLAZIKEN"}, {290, 270}},
        {{"MOLTRES",    "SCEPTILE"}, {290, 250}},
        {{"KANGASKHAN", "LATIOS"},   {320, 270}},
        {{"LATIAS",     "GENGAR"},   {270, 230}},
    }};
    return TEAMS;
}

std::string XdQuickBattle::to_str() const{
    const XdQuickTeam& ours = xd_quick_player_teams()[(size_t)player];
    const XdQuickTeam& theirs = xd_quick_enemy_teams()[(size_t)enemy];
    return std::string(ours.names[0]) + " " + std::to_string(hp[0]) + ", " + ours.names[1] + " " + std::to_string(hp[1])
        + " against " + theirs.names[0] + " " + std::to_string(hp[2]) + ", " + theirs.names[1] + " " + std::to_string(hp[3]);
}

XdQuickBattle xd_quick_battle(uint32_t state, uint32_t tsv){
    XdQuickBattle ret;
    skip<1>(state);
    ret.player = (int)(next(state) % XD_QUICK_TEAMS);
    ret.enemy = (int)(next(state) % XD_QUICK_TEAMS);
    const XdQuickTeam& ours = xd_quick_player_teams()[(size_t)ret.player];
    const XdQuickTeam& theirs = xd_quick_enemy_teams()[(size_t)ret.enemy];
    std::array<uint16_t, 4> psv{};
    make_quick_teams(state, tsv, psv, [&](int index, int hp){
        if (index < 2){
            ret.hp[(size_t)index + 2] = theirs.hp[(size_t)index] + hp;
        }else{
            ret.hp[(size_t)index - 2] = ours.hp[(size_t)index - 2] + hp;
        }
        return true;
    });
    ret.psv = {{psv[2], psv[3], psv[0], psv[1]}};
    ret.after = state;
    return ret;
}

uint32_t xd_enter_quick_battle(uint32_t state, uint32_t tsv){
    skip<122>(state);
    for (int team = 0; team < 4; team++){
        uint32_t other_tsv = next(state);
        other_tsv ^= next(state);
        for (int c = 0; c < 2; c++){
            skip<5>(state);
            const uint32_t psv = make_psv(state, tsv);
            while (would_be_shiny(psv, other_tsv)){
                other_tsv = next(state);
                other_tsv ^= next(state);
            }
            skip_hidden_evs(state);
        }
    }
    return state;
}


//
//  Reading the teams
//

namespace{

//  Letters as capitals, with the digits that OCR takes for letters; anything
//  else parts the words.
std::vector<std::string> words_of(const std::string& text){
    std::vector<std::string> ret(1);
    for (char ch : text){
        if (ch >= 'a' && ch <= 'z'){
            ch = (char)(ch - 'a' + 'A');
        }
        switch (ch){
        case '0': ch = 'O'; break;
        case '1': case '|': case '!': ch = 'I'; break;
        case '5': case '$': ch = 'S'; break;
        case '8': ch = 'B'; break;
        default: break;
        }
        if (ch >= 'A' && ch <= 'Z'){
            ret.back() += ch;
        }else if (!ret.back().empty()){
            ret.emplace_back();
        }
    }
    if (ret.back().empty()){
        ret.pop_back();
    }
    return ret;
}

//  Letters that are wrong, missing or too many.
int letters_wrong(const std::string& a, const std::string& b){
    std::vector<int> row(b.size() + 1);
    for (size_t c = 0; c < row.size(); c++){
        row[c] = (int)c;
    }
    for (size_t y = 1; y <= a.size(); y++){
        int diagonal = row[0];
        row[0] = (int)y;
        for (size_t x = 1; x <= b.size(); x++){
            const int above = row[x];
            row[x] = std::min({row[x] + 1, row[x - 1] + 1, diagonal + (a[y - 1] == b[x - 1] ? 0 : 1)});
            diagonal = above;
        }
    }
    return row[b.size()];
}

//  The name that this word is, as team * 2 + place, and 10 more for the
//  computer's. -1: none, or it can be more than one (LATIAS and LATIOS).
int name_of_word(const std::string& word, bool& exact){
    int best = -1;
    int least = 99;
    int second = 99;
    for (int side = 0; side < 2; side++){
        const std::array<XdQuickTeam, XD_QUICK_TEAMS>& teams = side == 0 ? xd_quick_player_teams() : xd_quick_enemy_teams();
        for (size_t team = 0; team < teams.size(); team++){
            for (size_t place = 0; place < 2; place++){
                const std::string name = teams[team].names[place];
                const int allowed = name.size() <= 3 ? 0 : name.size() <= 6 ? 1 : 2;
                const int wrong = letters_wrong(word, name);
                if (wrong > allowed){
                    continue;
                }
                if (wrong < least){
                    second = least;
                    least = wrong;
                    best = side * 10 + (int)team * 2 + (int)place;
                }else{
                    second = std::min(second, wrong);
                }
            }
        }
    }
    exact = least == 0;
    return least < second ? best : -1;
}

void find_numbers(const std::string& text, std::vector<int>& numbers){
    std::string digits;
    auto add = [&](const std::string& three){
        const int number = std::stoi(three);
        for (const std::array<XdQuickTeam, XD_QUICK_TEAMS>* teams : {&xd_quick_player_teams(), &xd_quick_enemy_teams()}){
            for (const XdQuickTeam& team : *teams){
                for (int hp : team.hp){
                    if (number >= hp && number <= hp + XD_QUICK_MOST_HP){
                        numbers.emplace_back(number);
                        return;
                    }
                }
            }
        }
    };
    auto end = [&]{
        if (digits.size() == 3){
            add(digits);
        }else if (digits.size() == 6 || digits.size() == 7){
            //  "362/362", with the line read as a digit or not at all.
            add(digits.substr(0, 3));
            add(digits.substr(digits.size() - 3));
        }
        digits.clear();
    };
    for (char ch : text){
        if (ch >= '0' && ch <= '9'){
            digits += ch;
        }else if (!digits.empty() && (ch == 'O' || ch == 'o')){
            digits += '0';
        }else if (!digits.empty() && (ch == 'l' || ch == 'I' || ch == '|')){
            digits += '1';
        }else if (!digits.empty() && ch == 'S'){
            digits += '5';
        }else if (!digits.empty() && ch == 'B'){
            digits += '8';
        }else{
            end();
        }
    }
    end();
}

bool has_hp_of(const std::vector<int>& numbers, int lowest){
    return std::any_of(numbers.begin(), numbers.end(), [&](int number){
        return number >= lowest && number <= lowest + XD_QUICK_MOST_HP;
    });
}

}   //  namespace

XdQuickSeen xd_read_quick_battle(const std::vector<std::string>& texts){
    std::array<int, 20> names{};
    XdQuickSeen ret;
    for (const std::string& text : texts){
        for (const std::string& word : words_of(text)){
            bool exact = false;
            const int name = name_of_word(word, exact);
            if (name >= 0){
                names[(size_t)name] = std::max(names[(size_t)name], exact ? 3 : 1);
            }
        }
        find_numbers(text, ret.numbers);
    }
    std::sort(ret.numbers.begin(), ret.numbers.end());
    ret.numbers.erase(std::unique(ret.numbers.begin(), ret.numbers.end()), ret.numbers.end());

    //  The team with the most of its two names, if there is one.
    for (int side = 0; side < 2; side++){
        int best = -1;
        int most = 0;
        bool shared = false;
        for (int team = 0; team < (int)XD_QUICK_TEAMS; team++){
            const int points = names[(size_t)(side * 10 + team * 2)] + names[(size_t)(side * 10 + team * 2 + 1)];
            if (points > most){
                most = points;
                best = team;
                shared = false;
            }else{
                shared |= points != 0 && points == most;
            }
        }
        (side == 0 ? ret.player : ret.enemy) = shared ? -1 : best;
    }
    return ret;
}

bool XdQuickSeen::complete() const{
    if (player < 0 || enemy < 0){
        return false;
    }
    const XdQuickTeam& ours = xd_quick_player_teams()[(size_t)player];
    const XdQuickTeam& theirs = xd_quick_enemy_teams()[(size_t)enemy];
    return has_hp_of(numbers, ours.hp[0]) && has_hp_of(numbers, ours.hp[1])
        && has_hp_of(numbers, theirs.hp[0]) && has_hp_of(numbers, theirs.hp[1]);
}
std::string XdQuickSeen::to_str() const{
    std::string ret = player < 0 ? "?" : xd_quick_player_teams()[(size_t)player].names[0];
    ret += " against ";
    ret += enemy < 0 ? "?" : xd_quick_enemy_teams()[(size_t)enemy].names[0];
    ret += ", HP";
    for (int number : numbers){
        ret += " " + std::to_string(number);
    }
    return numbers.empty() ? ret + " ?" : ret;
}

int xd_quick_misses(const XdQuickBattle& battle, const XdQuickSeen& seen){
    if ((seen.player >= 0 && seen.player != battle.player) || (seen.enemy >= 0 && seen.enemy != battle.enemy)){
        return 5;
    }
    return (int)std::count_if(battle.hp.begin(), battle.hp.end(), [&](int hp){
        return !std::binary_search(seen.numbers.begin(), seen.numbers.end(), hp);
    });
}


//
//  From the teams to the state
//

namespace{

//  For each of the four, in the order in which they are made: which HP above
//  the lowest were read. For a team that was not read: of any of the five.
using HpTable = std::array<std::array<bool, XD_QUICK_MOST_HP + 1>, 4>;
HpTable make_hp_table(const XdQuickSeen& seen){
    HpTable ret{};
    for (size_t c = 0; c < 4; c++){
        const bool ours = c >= 2;
        const int read = ours ? seen.player : seen.enemy;
        const std::array<XdQuickTeam, XD_QUICK_TEAMS>& teams = ours ? xd_quick_player_teams() : xd_quick_enemy_teams();
        for (int team = 0; team < (int)XD_QUICK_TEAMS; team++){
            if (read >= 0 && read != team){
                continue;
            }
            for (int number : seen.numbers){
                const int above = number - teams[(size_t)team].hp[c % 2];
                if (above >= 0 && above <= XD_QUICK_MOST_HP){
                    ret[c][(size_t)above] = true;
                }
            }
        }
    }
    return ret;
}

//  Calls "found" with every state in this block (of 256) from which the HP of all
//  these rolls come, when no Pokemon would have been shiny. All HP follow from the
//  lower 24 bits of the state. So there are 2^24 of them, and the blocks have them
//  in the order in which the generator gives them.
//  The numbers for the EVs are the most work: about 180 for each Pokemon. For most
//  states the first six are thrown away, and then it goes on like the state six
//  numbers later. So for the first Pokemon it goes from the last state to the
//  first one, and remembers what came six states later.
template <typename Found>
void find_quick_hp(uint32_t block, const std::vector<HpTable>& tables, int misses, Found&& found){
    constexpr uint32_t STATES = 0x10000;
    constexpr uint32_t TO_IV = 4;           //  From the IV to the first EV.
    constexpr uint32_t TO_START = 13;       //  From the state before the teams.
    std::vector<uint32_t> states(TO_START + STATES + 6);
    states[0] = xd_rng_advance(0, block * STATES);
    for (size_t c = 1; c < states.size(); c++){
        uint32_t state = states[c - 1];
        next(state);
        states[c] = state;
    }

    struct Evs{
        uint32_t hp = 0;
        uint32_t after = 0;
        int tries = MOST_EV_TRIES;
    };
    std::array<Evs, 6> later;
    for (uint32_t c = STATES; c-- > 0;){
        const uint32_t* now = states.data() + TO_START + c;
        Evs& evs = later[c % 6];
        uint32_t sum = 0;
        for (int ev = 1; ev <= 6; ev++){
            sum += (now[ev] >> 16) & 0xff;
        }
        if (sum >= EVS_TOO_MANY && evs.tries < MOST_EV_TRIES){
            evs.tries++;
        }else{
            evs.after = *now;
            evs.hp = make_hp_evs(evs.after, evs.tries);
        }

        int left = misses;
        const uint32_t iv = (now[-(ptrdiff_t)TO_IV] >> 16) & 31;
        left -= !tables[0][0][(size_t)(iv + evs.hp / 4)];
        uint32_t state = evs.after;
        for (size_t roll = 0; roll < tables.size() && left >= 0; roll++){
            if (roll != 0){
                skip<6>(state);
            }
            for (size_t index = roll == 0 ? 1 : 0; index < 4 && left >= 0; index++){
                if (index == 2){
                    skip<3>(state);
                }
                left -= !tables[roll][index][(size_t)make_quick_hp(state)];
            }
        }
        if (left >= 0){
            found(now[-(ptrdiff_t)TO_START]);
        }
    }
}

}   //  namespace

OrreSeeds xd_find_states(
    const std::vector<XdQuickSeen>& rolls, int misses, uint32_t tsv,
    bool everything, const OrreSearchProgress& progress
){
    std::vector<HpTable> tables;
    for (const XdQuickSeen& roll : rolls){
        tables.emplace_back(make_hp_table(roll));
    }
    if (tables.empty()){
        return OrreSeeds();
    }

    //  All of it, from the state before the first teams.
    auto check = [&](uint32_t state, std::vector<uint32_t>& found){
        int left = misses;
        for (const XdQuickSeen& roll : rolls){
            const XdQuickBattle battle = xd_quick_battle(state, tsv);
            left -= xd_quick_misses(battle, roll);
            if (left < 0){
                return;
            }
            state = battle.after;
        }
        found.emplace_back(state);
    };

    OrreSeeds ret;
    if (everything){
        ret = orre_search_blocks(
            [&](uint16_t high, std::vector<uint32_t>& found){
                //  From the state after the number that chooses the player's team.
                if (rolls[0].player >= 0 && high % XD_QUICK_TEAMS != (uint32_t)rolls[0].player){
                    return;
                }
                const uint32_t upper = (uint32_t)high << 16;
                for (uint32_t low = 0; low < 0x10000; low++){
                    uint32_t state = upper | low;
                    const uint32_t enemy = (uint32_t)(next(state) % XD_QUICK_TEAMS);
                    if (rolls[0].enemy >= 0 && enemy != (uint32_t)rolls[0].enemy){
                        continue;
                    }
                    int left = misses;
                    std::array<uint16_t, 4> psv{};
                    const bool fits = make_quick_teams(state, tsv, psv, [&](int index, int hp){
                        left -= !tables[0][(size_t)index][(size_t)hp];
                        return left >= 0;
                    });
                    if (fits){
                        check(xd_rng_advance(upper | low, (uint32_t)-2), found);
                    }
                }
            },
            progress
        );
    }else{
        //  All HP follow from the lower 24 bits, as long as no Pokemon would
        //  have been shiny. The upper 8 only choose the teams.
        ret = orre_search_blocks(
            [&](uint16_t block, std::vector<uint32_t>& found){
                if (block < 0x100){
                    find_quick_hp(block, tables, misses, [&](uint32_t start){
                        for (uint32_t top = 0; top < 0x100; top++){
                            check((top << 24) | (start & 0xffffff), found);
                        }
                    });
                }
            },
            progress
        );
    }
    ret.seeds.erase(std::unique(ret.seeds.begin(), ret.seeds.end()), ret.seeds.end());
    return ret;
}


namespace{

//  The teams that are kept, for finding the state.
constexpr size_t MOST_ROLLS = 5;
//  This many HP may be read wrong when it is known what should be there.
constexpr int FITS_WITH = 1;

}   //  namespace

void XdQuickTracker::moved_to(uint32_t state){
    m_seen.clear();
    m_shown.reset();
    m_state = state;
}
void XdQuickTracker::forget(){
    m_seen.clear();
    m_shown.reset();
    m_state.reset();
    m_confirmed = 0;
    m_left = 0;
}

XdQuickTracker::Outcome XdQuickTracker::add(const XdQuickSeen& seen, const OrreSearchProgress& progress){
    if (m_state){
        auto take = [&](const XdQuickBattle& battle){
            m_shown = battle;
            m_state = battle.after;
        };
        const XdQuickBattle expected = xd_quick_battle(*m_state, m_tsv);
        if (xd_quick_misses(expected, seen) <= FITS_WITH){
            take(expected);
            m_confirmed++;
            return Outcome::FITS;
        }
        if (m_shown && xd_quick_misses(*m_shown, seen) <= FITS_WITH){
            return Outcome::SAME;
        }
        if (m_tsv == XD_NO_TSV){
            //  One of the four would have been shiny for this player: another
            //  PID was made for it.
            for (uint16_t psv : expected.psv){
                const XdQuickBattle other = xd_quick_battle(*m_state, psv);
                if (xd_quick_misses(other, seen) == 0){
                    m_tsv = psv;
                    take(other);
                    return Outcome::SKIPPED;
                }
            }
        }
        XdQuickBattle later = expected;
        for (int c = 0; c < 2; c++){
            later = xd_quick_battle(later.after, m_tsv);
            if (xd_quick_misses(later, seen) == 0){
                take(later);
                return Outcome::SKIPPED;
            }
        }
        forget();
        m_seen.emplace_back(seen);
        return Outcome::LOST;
    }

    m_seen.emplace_back(seen);
    if (m_seen.size() > MOST_ROLLS){
        m_seen.erase(m_seen.begin());
    }
    //  The last teams of these: something can have been read wrong, or have
    //  moved the generator, before them.
    m_left = 0;
    OrreSeeds states;
    for (int misses = 0; misses <= 1 && m_left == 0; misses++){
        for (size_t count = std::min<size_t>(m_seen.size(), 4); count >= 2 + (size_t)misses && m_left == 0; count--){
            const std::vector<XdQuickSeen> last(m_seen.end() - (ptrdiff_t)count, m_seen.end());
            states = xd_find_states(last, misses, m_tsv, false, progress);
            m_left = states.seeds.size();
        }
    }
    if (m_left == 0 && m_seen.size() == MOST_ROLLS){
        const std::vector<XdQuickSeen> last(m_seen.end() - 3, m_seen.end());
        states = xd_find_states(last, 0, m_tsv, true, progress);
        m_left = states.seeds.size();
        if (m_left == 0){
            m_seen.erase(m_seen.begin(), m_seen.end() - 1);
        }
    }
    if (m_left != 1 || !states.complete){
        return Outcome::MORE;
    }
    m_state = states.seeds[0];
    m_shown.reset();
    m_seen.clear();
    m_confirmed = 0;
    return Outcome::FOUND;
}


//
//  Counting to a state
//

uint32_t XdMenuPlan::count(XdMenuAction action) const{
    uint32_t ret = 0;
    for (const XdMenuStep& step : steps){
        ret += step.action == action ? step.times : 0;
    }
    return ret;
}

std::optional<XdMenuPlan> xd_plan_menus(
    uint32_t state, const std::function<bool(uint32_t state)>& wanted,
    const XdMenuCosts& costs, double max_cost, uint32_t tsv,
    const OrreSearchProgress& progress
){
    //  Every action moves the generator forward, so where the player can be is a
    //  number of steps from here, in Quick Battle or in the main menu. The
    //  cheapest way to each of them is found from the first to the last one:
    //  the work grows with the distance, not with the number of ways.
    //  No action is longer than this, not even with bad luck. So when all the
    //  places in so many steps cost more than the best way so far, those after
    //  them do too.
    constexpr uint32_t LONGEST_ACTION = 8192;
    constexpr float NOWHERE = std::numeric_limits<float>::infinity();

    struct Place{
        float cost = NOWHERE;
        uint16_t steps = 0;
        XdMenuAction action = XdMenuAction::ROLL;
    };
    std::vector<Place> quick(1);
    std::vector<Place> menu(1);
    quick[0].cost = 0;

    auto go = [&](std::vector<Place>& places, size_t from, uint32_t steps, float cost, XdMenuAction action){
        if (steps >= LONGEST_ACTION || cost > max_cost){
            return;
        }
        const size_t to = from + steps;
        if (to >= quick.size()){
            const size_t size = std::max<size_t>(to + 1, quick.size() + LONGEST_ACTION);
            quick.resize(size);
            menu.resize(size);
        }
        if (cost < places[to].cost){
            places[to] = Place{cost, (uint16_t)steps, action};
        }
    };

    float best = NOWHERE;
    size_t best_at = 0;
    uint32_t best_state = 0;
    float least_before = NOWHERE;
    float least = NOWHERE;
    uint32_t now = state;
    for (size_t at = 0; at < quick.size(); at++, next(now)){
        const float in_quick = quick[at].cost;
        if (in_quick < best){
            go(menu, at, 0, in_quick + (float)costs.leave, XdMenuAction::LEAVE);
            const uint32_t after = xd_quick_battle(now, tsv).after;
            go(quick, at, xd_rng_steps(now, after), in_quick + (float)costs.roll, XdMenuAction::ROLL);
        }
        const float in_menu = menu[at].cost;
        if (in_menu < best){
            if (wanted(now)){
                best = in_menu;
                best_at = at;
                best_state = now;
            }
            const uint32_t after = xd_enter_quick_battle(now, tsv);
            go(quick, at, xd_rng_steps(now, after), in_menu + (float)costs.enter, XdMenuAction::ENTER);
            go(menu, at, XD_RUMBLE_SAVE_STEPS, in_menu + (float)costs.rumble_save, XdMenuAction::RUMBLE_SAVE);
            if (costs.name_screens){
                go(menu, at, XD_NAME_SCREEN_STEPS, in_menu + (float)costs.name_screen, XdMenuAction::NAME_SCREEN);
            }
        }
        least = std::min({least, in_quick, in_menu});
        if (at % LONGEST_ACTION == LONGEST_ACTION - 1){
            const float least_now = std::min(least_before, least);
            if (least_now >= best || least_now > max_cost){
                break;
            }
            if (progress && !progress(std::min(1.0, least_now / max_cost))){
                return std::nullopt;
            }
            least_before = least;
            least = NOWHERE;
        }
    }
    if (best > max_cost){
        return std::nullopt;
    }

    XdMenuPlan plan;
    plan.state = best_state;
    plan.distance = (uint32_t)best_at;
    plan.cost = best;
    std::vector<XdMenuAction> actions;
    bool in_menu = true;
    for (size_t at = best_at; in_menu || at != 0;){
        const Place& place = in_menu ? menu[at] : quick[at];
        actions.emplace_back(place.action);
        at -= place.steps;
        in_menu = place.action != XdMenuAction::LEAVE && (place.action != XdMenuAction::ROLL);
    }
    std::reverse(actions.begin(), actions.end());

    //  The same ones together. What is done in the main menu can be done in any
    //  order.
    for (auto from = actions.begin(); from != actions.end();){
        auto in_main_menu = [](XdMenuAction action){
            return action == XdMenuAction::RUMBLE_SAVE || action == XdMenuAction::NAME_SCREEN;
        };
        auto to = std::find_if_not(from, actions.end(), in_main_menu);
        std::sort(from, to);
        from = to == actions.end() ? to : to + 1;
    }
    for (XdMenuAction action : actions){
        if (!plan.steps.empty() && plan.steps.back().action == action){
            plan.steps.back().times++;
        }else{
            plan.steps.emplace_back(XdMenuStep{action, 1});
        }
    }
    return plan;
}


//
//  What to count to
//

std::string XdPokemon::to_str() const{
    std::string ret = xd_nature_names()[(size_t)nature];
    if (male){
        ret += *male ? ", male" : ", female";
    }
    ret += ", IVs ";
    for (size_t c = 0; c < ivs.size(); c++){
        ret += (c == 0 ? "" : "/") + std::to_string(ivs[c]);
    }
    return ret;
}


namespace{

//  A number at the begin of "text", which is cut off. -1: there is none, or it
//  is larger than "most".
int take_number(std::string& text, int most){
    const size_t begin = text.find_first_not_of(" \t");
    if (begin == std::string::npos){
        return -1;
    }
    size_t end = begin;
    int ret = 0;
    while (end < text.size() && text[end] >= '0' && text[end] <= '9'){
        ret = ret * 10 + (text[end] - '0');
        if (ret > most){
            return -1;
        }
        end++;
    }
    if (end == begin){
        return -1;
    }
    text = text.substr(std::min(text.find_first_not_of(" \t", end), text.size()));
    return ret;
}
bool take(std::string& text, const std::string& one_of){
    if (text.empty() || one_of.find(text[0]) == std::string::npos){
        return false;
    }
    text = text.substr(1);
    return true;
}
bool is_blank(const std::string& text){
    return text.find_first_not_of(" \t") == std::string::npos;
}

}   //  namespace

std::optional<std::vector<std::pair<uint16_t, uint16_t>>> xd_parse_ids(const std::string& text){
    std::vector<std::pair<uint16_t, uint16_t>> ret;
    std::string left = text;
    while (!is_blank(left)){
        const int from = take_number(left, 0xffff);
        const int to = take(left, "-") ? take_number(left, 0xffff) : from;
        if (from < 0 || to < from || (!left.empty() && !take(left, ",;"))){
            return std::nullopt;
        }
        ret.emplace_back((uint16_t)from, (uint16_t)to);
    }
    return ret;
}
std::optional<XdStats> xd_parse_ivs(const std::string& text){
    XdStats ret{};
    if (is_blank(text)){
        return ret;
    }
    std::string left = text;
    for (size_t c = 0; c < ret.size(); c++){
        ret[c] = c == 0 || take(left, "/,") ? take_number(left, 31) : -1;
        if (ret[c] < 0){
            return std::nullopt;
        }
    }
    return left.empty() ? std::optional<XdStats>(ret) : std::nullopt;
}
std::optional<uint32_t> xd_parse_tsv(const std::string& text){
    if (is_blank(text)){
        return XD_NO_TSV;
    }
    std::string left = text;
    const int trainer_id = take_number(left, 0xffff);
    const int secret_id = take(left, "/,") ? take_number(left, 0xffff) : -1;
    if (trainer_id < 0 || secret_id < 0 || !left.empty()){
        return std::nullopt;
    }
    return (uint32_t)(trainer_id ^ secret_id);
}


namespace{

constexpr int NO_GENDER = 300;

//  The natures that the games give to the ordinary Pokemon of a trainer.
constexpr int HARDY = 0;
constexpr int DOCILE = 6;
constexpr int SERIOUS = 12;
constexpr int BASHFUL = 18;
constexpr int QUIRKY = 24;
constexpr XdShadow::Before SHADOW{};

//  The IVs, the ability and the PID.
XdPokemon make_pokemon(uint32_t state, int female_below, uint32_t tsv){
    XdPokemon ret;
    const uint32_t ivs1 = next(state);
    const uint32_t ivs2 = next(state);
    ret.ivs = {{
        (int)(ivs1 & 31), (int)((ivs1 >> 5) & 31), (int)((ivs1 >> 10) & 31),
        (int)((ivs2 >> 5) & 31), (int)((ivs2 >> 10) & 31), (int)(ivs2 & 31),
    }};
    ret.ability = (int)(next(state) & 1);
    uint32_t high;
    uint32_t low;
    do{
        high = next(state);
        low = next(state);
    }while (would_be_shiny(high ^ low, tsv));
    ret.pid = (high << 16) | low;
    ret.nature = (int)(ret.pid % 25);
    if (female_below != NO_GENDER){
        ret.male = (int)(ret.pid & 0xff) >= female_below;
    }
    return ret;
}

//  The first camera position of a battle, when none was taken before: 3 is
//  never the first one, and each needs more numbers for itself.
void skip_first_camera(uint32_t& state){
    uint32_t position;
    do{
        position = next(state) % 10;
    }while (position == 3);
    if (position == 8){
        skip<5>(state);
    }else if (position < 5){
        skip<1>(state);
    }else{
        skip<2>(state);
    }
}

}   //  namespace

const std::vector<XdShadow>& xd_shadows(){
    static const std::vector<XdShadow> SHADOWS{
        {"Teddiursa", 11, 127, true, {}},
        {"Ledyba", 10, 127, true, {{HARDY, 127, true}}},
        {"Poochyena", 10, 127, true, {{SERIOUS, 127, true}}},
        {"Houndour", 17, 127, true, {}},
        {"Spheal", 17, 127, true, {{QUIRKY, 127, false}, {SERIOUS, 127, true}}},
        {"Baltoy", 17, 300, true, {}},
        {"Mareep", 17, 127, true, {}},
        {"Gulpin", 17, 127, true, {{SERIOUS, 127, true}, {DOCILE, 127, false}}},
        {"Seedot", 17, 127, true, {{DOCILE, 127, false}, {QUIRKY, 127, true}, {BASHFUL, 127, true}, {HARDY, 127, false}, {SERIOUS, 127, false}}},
        {"Spinarak", 14, 127, true, {{SERIOUS, 127, true}, {DOCILE, 127, false}}},
        {"Numel", 14, 127, true, {{DOCILE, 127, false}, {HARDY, 0, false}, {QUIRKY, 127, true}}},
        {"Carvanha", 15, 127, true, {}},
        {"Shroomish", 15, 127, true, {{QUIRKY, 191, true}, {HARDY, 127, true}}},
        {"Delcatty", 18, 191, true, {{DOCILE, 191, true}, {HARDY, 127, false}, {QUIRKY, 127, false}}},
        {"Voltorb", 19, 300, true, {{HARDY, 127, false}, {BASHFUL, 127, false}, {SERIOUS, 127, true}}},
        {"Makuhita", 18, 63, true, {{DOCILE, 127, false}, {BASHFUL, 127, true}}},
        {"Vulpix", 18, 191, true, {{HARDY, 127, false}, {DOCILE, 127, true}, {BASHFUL, 127, false}}},
        {"Duskull", 19, 127, true, {{SERIOUS, 127, false}, {BASHFUL, 127, true}, {QUIRKY, 127, false}}},
        {"Ralts", 20, 127, true, {{HARDY, 63, false}, {DOCILE, 127, true}, {BASHFUL, 127, false}}},
        {"Mawile", 22, 127, true, {{DOCILE, 127, false}, {BASHFUL, 127, true}}},
        {"Snorunt", 20, 127, true, {{DOCILE, 127, true}}},
        {"Pineco", 20, 127, true, {{DOCILE, 127, false}}},
        {"Natu", 22, 127, true, {{HARDY, 127, false}, {HARDY, 127, true}}},
        {"Roselia", 22, 127, true, {{DOCILE, 127, false}, {BASHFUL, 127, false}}},
        {"Meowth", 22, 127, true, {{DOCILE, 63, false}, {HARDY, 127, true}, {BASHFUL, 127, true}}},
        {"Swinub", 22, 127, true, {{BASHFUL, 127, true}, {HARDY, 127, false}}},
        {"Spearow", 22, 127, true, {{BASHFUL, 127, true}, {DOCILE, 127, false}}},
        {"Grimer", 23, 127, true, {{SERIOUS, 127, false}, {BASHFUL, 127, false}}},
        {"Seel", 23, 127, true, {{DOCILE, 127, false}, {BASHFUL, 127, false}, {BASHFUL, 127, true}}},
        {"Lunatone", 25, 300, true, {{HARDY, 127, true}, {BASHFUL, 127, false}}},
        {"Zangoose", 28, 127, true, {}},
        {"Nosepass", 26, 127, true, {{HARDY, 127, false}, {BASHFUL, 127, false}, {SERIOUS, 127, true}}},
        {"Togepi", 25, 31, false, {}},
        {"Paras", 28, 127, true, {{QUIRKY, 127, false}, {DOCILE, 127, true}}},
        {"Growlithe", 28, 63, true, {{QUIRKY, 127, false}, {DOCILE, 127, true}, SHADOW}},
        {"Shellder", 29, 127, true, {}},
        {"Beedrill", 30, 127, true, {}},
        {"Pidgeotto", 30, 127, true, {SHADOW, {SERIOUS, 127, false}, {BASHFUL, 31, false}}},
        {"Tangela", 30, 127, true, {{SERIOUS, 191, true}, {DOCILE, 127, false}, {HARDY, 127, true}}},
        {"Butterfree", 30, 127, true, {{SERIOUS, 191, true}, {DOCILE, 127, false}, {HARDY, 127, true}, SHADOW}},
        {"Magneton", 30, 300, true, {{BASHFUL, 0, false}, {HARDY, 127, false}, {SERIOUS, 127, true}}},
        {"Venomoth", 32, 127, true, {{BASHFUL, 127, true}, {QUIRKY, 0, false}, {SERIOUS, 63, false}}},
        {"Weepinbell", 32, 127, true, {{BASHFUL, 127, true}, {QUIRKY, 0, false}, {SERIOUS, 63, false}, SHADOW}},
        {"Arbok", 33, 127, true, {{DOCILE, 127, false}, {HARDY, 127, true}, {SERIOUS, 127, true}, {BASHFUL, 127, true}}},
        {"Primeape", 34, 127, true, {{BASHFUL, 127, true}, {SERIOUS, 127, true}, {DOCILE, 127, true}, {QUIRKY, 127, false}}},
        {"Hypno", 34, 127, true, {{BASHFUL, 127, true}, {SERIOUS, 127, true}, {DOCILE, 127, true}, {QUIRKY, 127, false}, SHADOW}},
        {"Golduck", 34, 127, true, {{QUIRKY, 127, false}, {DOCILE, 127, true}, {BASHFUL, 127, true}}},
        {"Sableye", 34, 127, true, {{QUIRKY, 127, false}, {DOCILE, 127, true}, {BASHFUL, 127, true}, SHADOW}},
        {"Dodrio", 34, 127, true, {{BASHFUL, 127, true}}},
        {"Raticate", 34, 127, true, {{BASHFUL, 127, true}, SHADOW, {BASHFUL, 127, false}}},
        {"Farfetch'd", 36, 127, true, {{SERIOUS, 127, false}, {HARDY, 127, true}, {QUIRKY, 127, false}}},
        {"Altaria", 36, 127, true, {{SERIOUS, 127, false}, {HARDY, 127, true}, {QUIRKY, 127, false}, SHADOW}},
        {"Kangaskhan", 35, 256, true, {{HARDY, 0, false}, {BASHFUL, 127, true}, {SERIOUS, 0, false}}},
        {"Banette", 37, 127, true, {{HARDY, 0, false}, {BASHFUL, 127, true}, {SERIOUS, 0, false}, SHADOW}},
        {"Magmar", 36, 63, true, {{BASHFUL, 127, false}, {BASHFUL, 191, false}, {HARDY, 127, true}}},
        {"Pinsir", 35, 127, true, {{BASHFUL, 127, false}, {BASHFUL, 191, false}, {HARDY, 127, true}, SHADOW}},
        {"Rapidash", 40, 127, true, {{QUIRKY, 127, false}, {DOCILE, 127, false}, {SERIOUS, 127, true}}},
        {"Magcargo", 38, 127, true, {{QUIRKY, 127, false}, {DOCILE, 127, false}, {SERIOUS, 127, true}, SHADOW}},
        {"Hitmonchan", 38, 0, true, {{QUIRKY, 127, false}, {DOCILE, 127, true}, {BASHFUL, 127, true}}},
        {"Hitmonlee", 38, 0, true, {{BASHFUL, 127, false}, {SERIOUS, 127, true}, {DOCILE, 0, false}, {QUIRKY, 63, true}}},
        {"Lickitung", 38, 127, true, {{QUIRKY, 127, false}, {DOCILE, 0, false}}},
        {"Scyther", 40, 127, true, {{DOCILE, 127, true}, {QUIRKY, 127, false}}},
        {"Chansey", 39, 256, true, {{DOCILE, 127, true}, {QUIRKY, 127, false}, SHADOW}},
        {"Solrock", 41, 300, true, {{QUIRKY, 0, false}, {DOCILE, 127, false}, {HARDY, 127, true}}},
        {"Starmie", 41, 300, true, {{QUIRKY, 0, false}, {DOCILE, 127, false}, {HARDY, 127, true}, SHADOW, {BASHFUL, 127, false}}},
        {"Swellow", 43, 127, true, {}},
        {"Electabuzz", 43, 63, true, {SHADOW, {QUIRKY, 63, false}, {DOCILE, 127, true}, {BASHFUL, 127, true}}},
        {"Snorlax", 43, 31, true, {SHADOW, {QUIRKY, 63, false}, {DOCILE, 127, true}, {BASHFUL, 127, true}, SHADOW}},
        {"Poliwrath", 42, 127, true, {{BASHFUL, 127, false}, {BASHFUL, 127, false}, {QUIRKY, 127, false}, {DOCILE, 127, true}}},
        {"Mr. Mime", 42, 127, true, {{BASHFUL, 127, false}, {BASHFUL, 127, false}, {QUIRKY, 127, false}, {DOCILE, 127, true}, SHADOW}},
        {"Dugtrio", 40, 127, true, {{HARDY, 127, false}, {BASHFUL, 127, false}, {DOCILE, 127, true}, {SERIOUS, 127, false}}},
        {"Manectric", 44, 127, true, {{DOCILE, 127, true}}},
        {"Salamence", 50, 127, true, {{DOCILE, 127, true}, SHADOW}},
        {"Marowak", 44, 127, true, {{DOCILE, 127, true}, SHADOW, SHADOW, {QUIRKY, 127, false}}},
        {"Lapras", 44, 127, true, {{DOCILE, 127, true}, SHADOW, SHADOW, {QUIRKY, 127, false}, SHADOW}},
        {"Lugia", 50, 300, true, {}},
        {"Rhydon", 46, 127, true, {}},
        {"Moltres", 50, 300, true, {SHADOW}},
        {"Exeggutor", 46, 127, true, {SHADOW, SHADOW}},
        {"Tauros", 46, 0, true, {SHADOW, SHADOW, SHADOW}},
        {"Articuno", 50, 300, true, {SHADOW, SHADOW, SHADOW, SHADOW}},
        {"Zapdos", 50, 300, true, {SHADOW, SHADOW, SHADOW, SHADOW, SHADOW}},
        {"Dragonite", 55, 127, true, {{HARDY, 127, false}, {BASHFUL, 127, false}, {SERIOUS, 127, true}, {SERIOUS, 127, true}, {HARDY, 127, false}}},
    };
    return SHADOWS;
}

XdPokemon xd_shadow_pokemon(const XdShadow& shadow, uint32_t state, uint32_t tsv, bool others_seen){
    if (shadow.battle){
        skip_first_camera(state);
        skip<2>(state);         //  The ID of the opponent.
    }
    for (const XdShadow::Before& before : shadow.before){
        skip<5>(state);         //  A PID that is not used, the IVs, the ability.
        if (before.nature < 0 && others_seen){
            continue;
        }
        while (true){
            const uint32_t high = next(state);
            const uint32_t low = next(state);
            const uint32_t pid = (high << 16) | low;
            if (before.nature >= 0 && pid % 25 != (uint32_t)before.nature){
                continue;
            }
            if (before.female_below != 0 && ((int)(pid & 0xff) < before.female_below) != before.female){
                continue;
            }
            if (!would_be_shiny(high ^ low, tsv)){
                break;
            }
        }
    }
    skip<2>(state);
    return make_pokemon(state, shadow.female_below, tsv);
}


const std::vector<XdGift>& xd_gifts(){
    static const std::vector<XdGift> GIFTS{
        {"Chikorita",   5,  31,     2,  true},
        {"Cyndaquil",   5,  31,     2,  true},
        {"Totodile",    5,  31,     2,  true},
        {"Elekid",      20, 63,     10, false},
        {"Meditite",    20, 127,    10, false},
        {"Shuckle",     20, 127,    10, false},
        {"Larvitar",    20, 127,    10, false},
    };
    return GIFTS;
}
XdPokemon xd_gift_pokemon(const XdGift& gift, uint32_t state){
    return make_pokemon(xd_rng_advance(state, gift.skip), gift.female_below, XD_NO_TSV);
}


//
//  Learning how many steps the game takes by itself
//

std::optional<int64_t> xd_steps_off(
    uint32_t menu, uint32_t expected, uint16_t trainer_id, int nature, uint32_t most
){
    std::optional<int64_t> ret;
    const uint32_t first = expected > most ? expected - most : 0;
    uint32_t state = xd_rng_advance(menu, first);
    for (uint32_t steps = first; steps <= expected + most; steps++, next(state)){
        if ((state >> 16) != trainer_id || (nature >= 0 && xd_new_game(state).nature != nature)){
            continue;
        }
        const int64_t off = (int64_t)steps - (int64_t)expected;
        if (!ret || std::abs(off) < std::abs(*ret)){
            ret = off;
        }
    }
    return ret;
}



}
}
