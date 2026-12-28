/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the random numbers of the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Ported from 3DSRNGTool by wwwwwwzx (MIT, see CREDITS.md): the generator, the
 *  blinking, the delays and the Pokemon that comes out.
 *
 */

#include <algorithm>
#include <cmath>
#include "AIPlaysAll_UsumRng.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumRng{


//  ---- The row of numbers

namespace{

constexpr size_t WORDS = 624;
constexpr size_t WORDS_AHEAD = 122 * 4;     //  POS1 of SFMT-19937

constexpr uint32_t MASK[4] = {0xdfffffef, 0xddfecb7f, 0xbffaffff, 0xbffffff6};
constexpr uint32_t PARITY_3 = 0x13c9e684;   //  (word 0: 1, words 1 and 2: 0)

}

Numbers::Numbers(uint32_t seed)
    : m_seed(seed)
{
    m_state[0] = seed;
    for (uint32_t i = 1; i < WORDS; i++){
        m_state[i] = 1812433253 * (m_state[i - 1] ^ (m_state[i - 1] >> 30)) + i;
    }
    uint32_t parity = (m_state[0] & 1) ^ (m_state[3] & PARITY_3);
    for (int shift = 16; shift > 0; shift >>= 1){
        parity ^= parity >> shift;
    }
    if ((parity & 1) == 0){
        m_state[0] ^= 1;
    }
    m_ends.push_back({m_state[620], m_state[621], m_state[622], m_state[623]});
}

void Numbers::refill(){
    std::array<uint32_t, WORDS>& p = m_state;
    size_t c = WORDS - 8;
    size_t d = WORDS - 4;
    for (size_t a = 0; a < WORDS; a += 4){
        const size_t b = (a + WORDS_AHEAD) % WORDS;
        p[a + 3] ^= (p[a + 3] << 8) ^ (p[a + 2] >> 24) ^ (p[c + 3] >> 8) ^ ((p[b + 3] >> 11) & MASK[3]) ^ (p[d + 3] << 18);
        p[a + 2] ^= (p[a + 2] << 8) ^ (p[a + 1] >> 24) ^ (p[c + 3] << 24) ^ (p[c + 2] >> 8) ^ ((p[b + 2] >> 11) & MASK[2]) ^ (p[d + 2] << 18);
        p[a + 1] ^= (p[a + 1] << 8) ^ (p[a + 0] >> 24) ^ (p[c + 2] << 24) ^ (p[c + 1] >> 8) ^ ((p[b + 1] >> 11) & MASK[1]) ^ (p[d + 1] << 18);
        p[a + 0] ^= (p[a + 0] << 8) ^ (p[c + 1] << 24) ^ (p[c + 0] >> 8) ^ ((p[b + 0] >> 11) & MASK[0]) ^ (p[d + 0] << 18);
        c = d;
        d = a;
    }
    for (size_t i = 0; i < WORDS; i += 2){
        m_numbers.push_back(p[i] | ((uint64_t)p[i + 1] << 32));
    }
    m_ends.push_back({p[620], p[621], p[622], p[623]});
}

const Numbers::BlockEnd& Numbers::block_end(size_t block){
    while (block >= m_ends.size()){
        refill();
    }
    return m_ends[block];
}


std::optional<size_t> advance_of_state(Numbers& numbers, const Numbers::BlockEnd& end, uint32_t index, size_t from, size_t most){
    if (index > WORDS){
        return std::nullopt;
    }
    const auto place = [&](size_t block) -> std::optional<size_t>{
        if (numbers.block_end(block) != end){
            return std::nullopt;
        }
        if (block == 0){
            return index == WORDS ? std::optional<size_t>(0) : std::nullopt;
        }
        return (block - 1) * Numbers::BLOCK + index / 2;
    };
    const size_t first = from / Numbers::BLOCK;
    const size_t last = most / Numbers::BLOCK + 1;
    for (size_t block = first; block <= last; block++){
        if (const std::optional<size_t> found = place(block)){
            return found;
        }
    }
    for (size_t block = 0; block < first; block++){
        if (const std::optional<size_t> found = place(block)){
            return found;
        }
    }
    return std::nullopt;
}


//  ---- Who blinks

namespace{

//  Somewhere in the row, with those who blink there.
struct Run{
    Numbers& numbers;
    size_t advance;
    Models models;

    uint64_t next(){
        return numbers.at(advance++);
    }
    void one(int& wait){
        if (wait > 1){
            wait--;
        }else if (wait < 0){
            if (++wait == 0){
                wait = next() % 3 == 0 ? 36 : 30;
            }
        }else if ((next() & 0x7f) == 0){
            wait = -5;
        }
    }
    void ticks(int count){
        for (int c = 0; c < count; c++){
            for (size_t i = 0; i < models.count; i++){
                one(models.wait[i]);
            }
        }
    }
    //  A tick in which the Pokemon cries: a number more, before this model.
    void tick_with_cry(size_t before){
        for (size_t i = 0; i < models.count; i++){
            if (i == before){
                advance++;
            }
            one(models.wait[i]);
        }
        if (before >= models.count){
            advance++;
        }
    }
    void ticks_with_cry(int count, int after_the_cry){
        ticks(count - after_the_cry);
        advance++;
        ticks(after_the_cry);
    }

    //  From the press of A until the Pokemon is made.
    void delay(const Encounter& encounter, int correction){
        const int total = encounter.delay / 2 + 2 + correction;
        switch (encounter.delay_type){
        case 4:
            //  A step onto it.
            advance += 2;
            if (encounter.delay % 2 == 0){
                ticks(total - 2);
            }else{
                ticks(total - 27);
                advance++;
                ticks(25);
            }
            models.count = 1;
            ticks(2);
            break;
        case 11:    //  Nihilego
        case 21:
            ticks_with_cry(total, 36);
            break;
        case 12:    //  Buzzwole
            ticks_with_cry(total, 51);
            break;
        case 13:    //  Pheromosa
        case 23:
            ticks(29);
            models.count = 3;
            ticks(total - 64);
            tick_with_cry(2);
            ticks(34);
            break;
        case 14:    //  Xurkitree
            ticks(11);
            models.count = 2;
            ticks_with_cry(total - 11, 35);
            break;
        case 15:    //  Celesteela
            ticks_with_cry(total, 50);
            break;
        case 16:    //  Kartana
            ticks_with_cry(total, 43);
            break;
        case 17:    //  Guzzlord
            ticks_with_cry(total, 40);
            break;
        //  The first time that they are met, with more to see.
        case 22:    //  Buzzwole
            advance += 2;
            ticks(total - 376);
            models.count = 1;
            ticks(214);
            models.count = 2;
            ticks_with_cry(162, 51);
            break;
        case 24:    //  Xurkitree
            ticks(total - 412);
            models.count = 2;
            ticks(42);
            models.count = 1;
            ticks(93);
            models.count = 2;
            ticks_with_cry(277, 35);
            break;
        case 25:    //  Celesteela
            ticks(66);
            models.count = 1;
            ticks(34);
            models.count = 2;
            ticks(165);
            models.count = 1;
            ticks(77);
            models.count = 2;
            ticks_with_cry(total - 342, 50);
            break;
        case 26:    //  Kartana
            ticks(77);
            models.count = 1;
            ticks(34);
            models.count = 2;
            ticks(91);
            models.count = 3;
            ticks(61);
            models.count = 2;
            ticks(369);
            models.count = 4;
            models.wait[3] = models.wait[2];
            models.wait[2] = 0;
            ticks(71);
            models.count = 2;
            ticks_with_cry(total - 703, 43);
            break;
        case 27:    //  Guzzlord
            ticks(196);
            models.count = 1;
            ticks(101);
            models.count = 2;
            ticks_with_cry(total - 297, 40);
            break;
        default:
            ticks(total);
        }
    }
};

}

size_t tick(Numbers& numbers, size_t advance, Models& models){
    Run run{numbers, advance, models};
    if (run.models.fidget > 0 && --run.models.fidget == 0){
        const int wait = (int)(run.next() % 90);
        const int kind = (int)(run.next() & 1);
        run.models.fidget = wait + (run.models.boy ? 407 : 402) + 5 * kind;
    }
    run.ticks(1);
    models = run.models;
    return run.advance;
}


//  ---- The Pokemon

const std::vector<Encounter>& encounters(){
    using enum Version;
    static const std::vector<Encounter> LIST{
        //  Name, species, version, level, gift, others, delay, its type, three IVs of 31, ability, gender, can walk.
        //  The Ultra Beasts, in their own Ultra Space.
        {"Nihilego (met before)", 793, BOTH, 60, false, 1, 134, 11, true, 1, 0, true},
        {"Nihilego (first time)", 793, BOTH, 60, false, 1, 702, 21, true, 1, 0, true},
        {"Buzzwole (met before)", 794, ULTRA_SUN, 60, false, 1, 178, 12, true, 1, 0, true},
        {"Buzzwole (first time)", 794, ULTRA_SUN, 60, false, 1, 1654, 22, true, 1, 0, true},
        {"Pheromosa", 795, ULTRA_MOON, 60, false, 1, 150, 13, true, 1, 0, true},
        {"Xurkitree (met before)", 796, BOTH, 60, false, 1, 134, 14, true, 1, 0, true},
        {"Xurkitree (first time)", 796, BOTH, 60, false, 1, 958, 24, true, 1, 0, true},
        {"Celesteela (met before)", 797, ULTRA_MOON, 60, false, 1, 186, 15, true, 1, 0, true},
        {"Celesteela (first time)", 797, ULTRA_MOON, 60, false, 1, 1170, 25, true, 1, 0, true},
        {"Kartana (met before)", 798, ULTRA_SUN, 60, false, 1, 130, 16, true, 1, 0, true},
        {"Kartana (first time)", 798, ULTRA_SUN, 60, false, 1, 1618, 26, true, 1, 0, true},
        {"Guzzlord (met before)", 799, BOTH, 60, false, 1, 124, 17, true, 1, 0, true},
        {"Guzzlord (first time)", 799, BOTH, 60, false, 1, 968, 27, true, 1, 0, true},
        //  Those of the Ultra Wormholes.
        {"Articuno", 144, BOTH, 60, false, 1, 150, 4, true, 1, 0, true},
        {"Zapdos", 145, BOTH, 60, false, 1, 151, 4, true, 1, 0, true},
        {"Moltres", 146, BOTH, 60, false, 1, 150, 4, true, 1, 0, true},
        {"Mewtwo", 150, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Raikou", 243, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Entei", 244, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Suicune", 245, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Lugia", 249, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Ho-Oh", 250, ULTRA_SUN, 60, false, 1, 150, 4, true, 1, 0, true},
        {"Regirock", 377, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Regice", 378, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Registeel", 379, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Latias", 380, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 2, true},
        {"Latios", 381, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 1, true},
        {"Kyogre", 382, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Groudon", 383, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Rayquaza", 384, BOTH, 60, false, 0, 150, 4, true, 1, 0, true},
        {"Uxie", 480, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Mesprit", 481, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Azelf", 482, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Dialga", 483, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Palkia", 484, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Heatran", 485, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 126, true},
        {"Regigigas", 486, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Giratina", 487, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Cresselia", 488, BOTH, 60, false, 1, 150, 4, true, 1, 2, true},
        {"Cobalion", 638, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Terrakion", 639, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Virizion", 640, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Tornadus", 641, ULTRA_SUN, 60, false, 1, 150, 4, true, 1, 1, true},
        {"Thundurus", 642, ULTRA_MOON, 60, false, 1, 150, 4, true, 1, 1, true},
        {"Landorus", 645, BOTH, 60, false, 1, 150, 4, true, 1, 1, true},
        {"Reshiram", 643, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Zekrom", 644, ULTRA_MOON, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Kyurem", 646, BOTH, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Xerneas", 716, ULTRA_SUN, 60, false, 1, 156, 4, true, 1, 0, true},
        {"Yveltal", 717, ULTRA_MOON, 60, false, 1, 150, 4, true, 1, 0, true},
        //  Gifts.
        {"Type: Null", 772, BOTH, 60, true, 3, 20, 0, true, 0, 0, false},
        {"Poipole", 803, BOTH, 40, true, 5, 20, 0, true, 0, 0, false},
        {"Rowlet", 722, BOTH, 5, true, 1, 20, 0, false, 0, 30, false},
        {"Litten", 725, BOTH, 5, true, 1, 20, 0, false, 0, 30, false},
        {"Popplio", 728, BOTH, 5, true, 1, 20, 0, false, 0, 30, false},
        {"Pikachu (Surf)", 25, BOTH, 40, true, 2, 20, 0, true, 0, 126, false},
        {"Porygon", 137, BOTH, 30, true, 4, 20, 0, false, 0, 0, false},
        {"Aerodactyl (gift)", 142, BOTH, 40, true, 3, 20, 0, false, 0, 30, false},
        //  Fossils.
        {"Omanyte", 138, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Kabuto", 140, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Aerodactyl (fossil)", 142, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Lileep", 345, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Anorith", 347, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Cranidos", 408, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Shieldon", 410, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Tirtouga", 564, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Archen", 566, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Tyrunt", 696, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
        {"Amaura", 698, BOTH, 15, true, 1, 26, 0, false, 0, 30, false},
    };
    return LIST;
}

const Encounter* find_encounter(const std::string& name){
    for (const Encounter& encounter : encounters()){
        if (name == encounter.name){
            return &encounter;
        }
    }
    return nullptr;
}

const char* nature_name(size_t nature){
    static const char* const NAMES[] = {
        "Hardy", "Lonely", "Brave", "Adamant", "Naughty",
        "Bold", "Docile", "Relaxed", "Impish", "Lax",
        "Timid", "Hasty", "Serious", "Jolly", "Naive",
        "Modest", "Mild", "Quiet", "Bashful", "Rash",
        "Calm", "Gentle", "Sassy", "Careful", "Quirky",
    };
    return nature < 25 ? NAMES[nature] : "?";
}


Pokemon pokemon_at(
    const Encounter& encounter, const Trainer& trainer,
    Numbers& numbers, size_t advance, const Models& models, int correction
){
    Run run{numbers, advance, models};
    run.delay(encounter, correction);

    Pokemon ret;
    //  Whether Synchronize works. A gift always takes the nature of it.
    bool synchronized = true;
    if (!encounter.gift){
        synchronized = run.next() % 100 >= 50;
        run.ticks(3);
        run.advance += 60;
    }

    ret.ec = (uint32_t)run.next();
    for (int rolls = trainer.shiny_charm && !encounter.gift ? 3 : 1; rolls > 0; rolls--){
        ret.pid = (uint32_t)run.next();
        if ((((ret.pid >> 16) ^ (ret.pid & 0xffff)) >> 4) == trainer.tsv){
            ret.shiny = true;
            break;
        }
    }

    ret.ivs.fill(0xff);
    for (int perfect = encounter.three_ivs ? 3 : 0; perfect > 0;){
        uint8_t& iv = ret.ivs[run.next() % 6];
        if (iv == 0xff){
            iv = 31;
            perfect--;
        }
    }
    for (uint8_t& iv : ret.ivs){
        if (iv == 0xff){
            iv = (uint8_t)(run.next() & 0x1f);
        }
    }

    ret.ability = encounter.ability != 0 ? encounter.ability : (uint8_t)((run.next() & 1) + 1);
    ret.nature = synchronized && trainer.synchronize >= 0
        ? (uint8_t)trainer.synchronize
        : (uint8_t)(run.next() % 25);
    ret.gender = encounter.gender > 15
        ? (uint8_t)(run.next() % 252 >= encounter.gender ? 1 : 2)
        : encounter.gender;
    return ret;
}


std::vector<Moment> find_shinies(
    const Encounter& encounter, const Trainer& trainer,
    Numbers& numbers, size_t advance, Models models,
    int64_t from, int64_t to, size_t most, int nature
){
    std::vector<Moment> ret;
    for (int64_t now = 0; now <= to; now++){
        if (now >= from){
            const Pokemon pokemon = pokemon_at(encounter, trainer, numbers, advance, models);
            if (pokemon.shiny && (nature < 0 || nature == pokemon.nature)){
                if (
                    !ret.empty() && ret.back().pokemon.pid == pokemon.pid &&
                    ret.back().tick + ret.back().more_ticks + 1 == now
                ){
                    ret.back().more_ticks++;
                }else if (ret.size() >= most){
                    break;
                }else{
                    ret.emplace_back(Moment{now, advance, pokemon, 0});
                }
            }
        }
        advance = tick(numbers, advance, models);
    }
    return ret;
}

int best_moment(const std::vector<Moment>& moments, int64_t now){
    //  A miss costs a reset and a new wait: about four minutes.
    constexpr double AGAIN = 240 * TICKS_A_SECOND;
    int best = -1;
    double best_cost = 0;
    for (size_t c = 0; c < moments.size(); c++){
        const Moment& moment = moments[c];
        const double miss = moment.more_ticks == 0 ? 0.4 : moment.more_ticks == 1 ? 0.15 : 0.05;
        const double cost = (double)(moment.tick - now) + miss * AGAIN;
        if (best < 0 || cost < best_cost){
            best = (int)c;
            best_cost = cost;
        }
    }
    return best;
}


//  ---- The trainer ID

TrainerId trainer_id(uint32_t both){
    TrainerId ret;
    ret.tid = (uint16_t)both;
    ret.sid = (uint16_t)(both >> 16);
    ret.tsv = (uint16_t)((ret.tid ^ ret.sid) >> 4);
    ret.trv = (uint8_t)((ret.tid ^ ret.sid) & 15);
    ret.shown = both % 1000000;
    return ret;
}
TrainerId trainer_id_of_number(uint64_t number){
    return trainer_id((uint32_t)number);
}
std::string shown_id(uint32_t shown){
    const std::string digits = std::to_string(shown);
    return digits.size() >= 6 ? digits : std::string(6 - digits.size(), '0') + digits;
}
bool id_pattern_valid(const std::string& pattern){
    return pattern.size() == 6 && std::all_of(pattern.begin(), pattern.end(), [](char ch){
        return ch == '*' || (ch >= '0' && ch <= '9');
    });
}
bool id_fits(const std::string& pattern, uint32_t shown){
    const std::string digits = shown_id(shown);
    if (pattern.size() != digits.size()){
        return false;
    }
    for (size_t c = 0; c < digits.size(); c++){
        if (pattern[c] != '*' && pattern[c] != digits[c]){
            return false;
        }
    }
    return true;
}


//  ---- Following a game that runs

namespace{

//  A blink takes 40 ticks. After so many ticks in which nobody started one,
//  nobody blinks.
constexpr size_t BLINK_TICKS = 41;
//  From one stretch to the next it is at most so long.
constexpr int64_t LONGEST_WAIT = 407 + 89 + 5;
constexpr size_t MOST_GUESSED = 10;
//  So many ideas at a time is more than ever needed.
constexpr size_t MOST_GUESSES = 400;
//  What a reading costs that does not fit an idea. One that fits costs the square
//  of how many ticks it was off, so 1 for a tick.
constexpr double MISS = 4;
//  An idea that is so much worse than the best one is given up.
constexpr double MUCH_WORSE = 5;

double median(std::vector<double> values){
    const size_t middle = values.size() / 2;
    std::nth_element(values.begin(), values.begin() + (ptrdiff_t)middle, values.end());
    return values[middle];
}

}

Follower::Follower(Numbers& numbers, bool boy)
    : m_numbers(numbers)
    , m_boy(boy)
{}

void Follower::restart(){
    m_known = false;
    m_seen.clear();
    m_guesses.clear();
    m_changes++;
}

const Follower::Step& Follower::step_at(Guess& guess, int64_t tick_wanted) const{
    const size_t index = (size_t)std::max<int64_t>(tick_wanted - guess.base, 0);
    while (guess.steps.size() <= index){
        Step step = guess.steps.back();
        step.advance = tick(m_numbers, step.advance, step.models);
        guess.steps.emplace_back(step);
    }
    return guess.steps[index];
}
void Follower::extend_to_advance(Guess& guess, size_t advance) const{
    while (guess.steps.back().advance <= advance){
        (void)step_at(guess, guess.base + (int64_t)guess.steps.size());
    }
}

//  For so many people: a place where surely nobody blinks. At the first tick after
//  it everybody takes one number, so there are as many ideas of where that tick
//  starts as there are people.
void Follower::first_guesses(size_t count, size_t from){
    const size_t needed = count * (BLINK_TICKS + 1);
    size_t zero_free = 0;
    size_t advance = from;
    while (zero_free < needed){
        zero_free = (m_numbers.at(advance) & 0x7f) == 0 ? 0 : zero_free + 1;
        advance++;
    }
    for (size_t c = 0; c < count; c++){
        Guess guess;
        guess.steps.emplace_back(Step{advance + c, Models{}});
        guess.steps.back().models.count = count;
        guess.steps.back().models.boy = m_boy;
        m_guesses.emplace_back(std::move(guess));
    }
}

void Follower::look(Guess& guess, const Seen& seen) const{
    if (seen.advance < guess.steps.front().advance){
        return;
    }
    extend_to_advance(guess, seen.advance);
    const auto range = std::equal_range(
        guess.steps.begin(), guess.steps.end(), Step{seen.advance, Models{}},
        [](const Step& a, const Step& b){ return a.advance < b.advance; }
    );
    if (range.first != range.second){
        const int64_t first = guess.base + (range.first - guess.steps.begin());
        const int64_t last = guess.base + (range.second - guess.steps.begin()) - 1;
        //  When tick 0 was, at the earliest and at the latest. (While everybody
        //  blinks the place stays the same for some ticks.)
        const double earliest = seen.ms - (double)(last + 1) * TICK_MS;
        const double latest = seen.ms - (double)first * TICK_MS;
        const double half = TICK_MS / 2;
        if (guess.starts.empty()){
            guess.start = (earliest + latest) / 2;
        }
        const double here = std::clamp(guess.start, earliest + half, latest - half);
        const double off = (here - guess.start) / TICK_MS;
        if (std::abs(off) < 2){
            guess.starts.push_back(here);
            if (guess.starts.size() > 30){
                guess.starts.erase(guess.starts.begin());
            }
            guess.start = median(guess.starts);
            guess.last_fit = first;
            guess.cost += off * off;
            if (guess.fits == 0){
                guess.first_ms = seen.ms;
            }
            guess.last_ms = seen.ms;
            guess.fits++;
            guess.misses_in_a_row = 0;
            return;
        }
    }
    guess.cost += MISS;
    guess.misses++;
    guess.misses_in_a_row++;
}

//  The game seems to be further than it should be: did the player stretch?
bool Follower::runs_ahead(const Guess& guess) const{
    if (guess.misses_in_a_row >= 3){
        return true;
    }
    constexpr size_t LAST = 5;
    if (guess.starts.size() < 2 * LAST){
        return false;
    }
    const std::vector<double> last(guess.starts.end() - (ptrdiff_t)LAST, guess.starts.end());
    return median(last) < guess.start - 0.6 * TICK_MS;
}

//  One idea for every tick at which the player can have stretched in the last
//  second, and one that it did not. They all are held against the same readings.
void Follower::add_stretched(std::vector<Guess>& guesses, Guess& known) const{
    const size_t window = std::min(known.misses_in_a_row + 9, m_seen.size());
    const auto first_seen = m_seen.end() - (ptrdiff_t)window;
    const int64_t from = std::max(
        (int64_t)std::floor((first_seen->ms - known.start) / TICK_MS) - 1,
        known.base
    );
    const int64_t until = (int64_t)std::ceil((m_seen.back().ms - known.start) / TICK_MS) + 1;

    Guess before;
    before.base = from;
    before.first_ms = known.first_ms;
    before.start = known.start;
    before.starts = known.starts;
    const size_t in_window = window - std::min(known.misses_in_a_row, window);
    if (before.starts.size() > in_window + 3){
        before.starts.resize(before.starts.size() - in_window);
        before.start = median(before.starts);
    }
    before.last_fit = from;
    before.next_try = until + 30;

    const auto held_against_all = [&](Guess& guess){
        for (auto seen = first_seen; seen != m_seen.end(); ++seen){
            look(guess, *seen);
        }
    };
    //  What it cost until then.
    Guess same = before;
    for (int64_t c = from; c <= until; c++){
        same.steps.emplace_back(step_at(known, c));
    }
    held_against_all(same);
    const double cost = std::max(known.cost - same.cost, 0.0);
    const size_t fits = known.fits - std::min(same.fits, known.fits);
    const size_t misses = known.misses - std::min(same.misses, known.misses);

    double best = same.cost;
    std::vector<Guess> found;
    found.emplace_back(std::move(same));
    for (int64_t when = from; when < until; when++){
        Guess guess = before;
        for (int64_t c = from; c <= when; c++){
            guess.steps.emplace_back(step_at(known, c));
        }
        Step step = guess.steps.back();
        step.models.fidget = 1;
        step.advance = tick(m_numbers, step.advance, step.models);
        guess.steps.emplace_back(step);
        guess.fidgets = true;
        held_against_all(guess);
        best = std::min(best, guess.cost);
        found.emplace_back(std::move(guess));
    }
    for (Guess& guess : found){
        if (guess.cost <= best + MUCH_WORSE){
            guess.cost += cost;
            guess.fits += fits;
            guess.misses += misses;
            guesses.emplace_back(std::move(guess));
        }
    }
}

bool Follower::good_enough(const Guess& guess) const{
    return guess.fits >= 12 && guess.last_ms - guess.first_ms >= 2000 && guess.average() < 0.6;
}

int64_t Follower::same_until(Guess& guess, Guess& other, int64_t from, int64_t until) const{
    const size_t place = step_at(guess, from).advance;
    extend_to_advance(other, place);
    const auto same = std::lower_bound(
        other.steps.begin(), other.steps.end(), place,
        [](const Step& step, size_t advance){ return step.advance < advance; }
    );
    const int64_t shift = other.base + (same - other.steps.begin()) - from;
    for (int64_t c = from; c <= until; c++){
        if (step_at(other, c + shift).advance != step_at(guess, c).advance){
            return c;
        }
    }
    return until;
}

void Follower::read(double ms, size_t advance){
    m_seen.push_back({ms, advance});
    if (m_seen.size() > 40){
        m_seen.erase(m_seen.begin());
    }
    std::vector<Guess> guesses;
    for (Guess& guess : m_guesses){
        look(guess, m_seen.back());
        if (guess.fits >= 8 && !guess.fidgets && guess.last_fit >= guess.next_try && runs_ahead(guess)){
            add_stretched(guesses, guess);
        }else if (guess.misses_in_a_row < 3){
            guesses.emplace_back(std::move(guess));
        }
    }
    m_guesses = std::move(guesses);
    if (m_known){
        keep_the_best();
        if (m_known){
            return;
        }
    }
    std::erase_if(m_guesses, [](const Guess& guess){
        return guess.fits + guess.misses >= 8 && guess.average() > 1;
    });
    if (m_guesses.size() > MOST_GUESSES){
        std::stable_sort(m_guesses.begin(), m_guesses.end(), [](const Guess& a, const Guess& b){
            return a.average() < b.average();
        });
        m_guesses.resize(MOST_GUESSES);
    }
    //  Nothing left for some number of people: from here again.
    std::array<bool, MOST_GUESSED + 1> has{};
    for (const Guess& guess : m_guesses){
        has[guess.count()] = true;
    }
    for (size_t count = 1; count <= MOST_GUESSED; count++){
        if (!has[count]){
            first_guesses(count, advance);
        }
    }
    find_the_one();
}

//  The ideas that are left all said the same until now.
void Follower::keep_the_best(){
    const auto best = std::min_element(m_guesses.begin(), m_guesses.end(), [](const Guess& a, const Guess& b){
        return a.cost < b.cost;
    });
    if (best == m_guesses.end()){
        m_known = false;
        m_changes++;
        return;
    }
    const size_t before = m_guesses.size();
    const bool other = best != m_guesses.begin() && best->cost + 1 < m_guesses.front().cost;
    if (other){
        std::iter_swap(best, m_guesses.begin());
    }
    const double most = m_guesses.front().cost + MUCH_WORSE;
    std::erase_if(m_guesses, [&](const Guess& guess){ return guess.cost > most; });
    if (other || m_guesses.size() != before){
        m_changes++;
    }
}

void Follower::find_the_one(){
    Guess* best = nullptr;
    for (Guess& guess : m_guesses){
        if (good_enough(guess) && (best == nullptr || guess.average() < best->average())){
            best = &guess;
        }
    }
    if (best == nullptr){
        return;
    }
    //  Others that fit as well have to say the same about what comes.
    std::vector<Guess> left;
    left.emplace_back(*best);
    for (Guess& guess : m_guesses){
        if (&guess == best || guess.fits + guess.misses < 6 || guess.average() > best->average() + 0.4){
            continue;
        }
        if (guess.count() != best->count() || same_until(left.front(), guess, best->last_fit, best->last_fit + 30) != best->last_fit + 30){
            return;
        }
        left.emplace_back(guess);
        left.back().cost = best->cost;
    }
    m_guesses = std::move(left);
    m_known = true;
    m_changes++;
}

size_t Follower::models() const{
    return m_guesses.empty() ? 0 : m_guesses.front().count();
}
bool Follower::fidgets() const{
    return !m_guesses.empty() && m_guesses.front().fidgets;
}
int64_t Follower::sure_until(int64_t horizon, bool standing_still){
    Guess& best = m_guesses.front();
    if (!best.fidgets && !standing_still && best.last_fit - best.base <= LONGEST_WAIT + 10){
        return best.last_fit;
    }
    int64_t ret = horizon;
    for (size_t c = 1; c < m_guesses.size(); c++){
        ret = same_until(best, m_guesses[c], best.last_fit, ret);
    }
    return ret;
}
int64_t Follower::tick_at(double ms) const{
    return (int64_t)std::floor((ms - m_guesses.front().start) / TICK_MS);
}
double Follower::middle_of(int64_t tick_wanted) const{
    return m_guesses.front().start + ((double)tick_wanted + 0.5) * TICK_MS;
}
size_t Follower::advance_at(int64_t tick_wanted){
    return step_at(m_guesses.front(), tick_wanted).advance;
}
Models Follower::models_at(int64_t tick_wanted){
    return step_at(m_guesses.front(), tick_wanted).models;
}


}
}
}
