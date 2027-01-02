/*  AIPlaysAll Legends: Arceus: the group seed of a spot without a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Written new; how it works is in AIPlaysAll_LASeedCrack.h.
 *
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cmath>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>
#include <QSaveFile>
#include <QFile>
#include <QString>
#include "CommonFramework/GlobalAutoPaths.h"
#include "AIPlaysAll_LASeedCrack.h"
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace LegendsArceus{



namespace{

constexpr uint64_t S1 = 0x82A2B175229D6A5B;

inline uint64_t rotl(uint64_t x, int k){
    return (x << k) | (x >> (64 - k));
}

struct Rng{
    uint64_t s0;
    uint64_t s1;
    uint64_t next(){
        const uint64_t ret = s0 + s1;
        s1 ^= s0;
        s0 = rotl(s0, 24) ^ s1 ^ (s1 << 16);
        s1 = rotl(s1, 37);
        return ret;
    }
    //  As the game: masked to the next power of two, again until it fits.
    uint64_t next_int(uint64_t bound, int& again){
        uint64_t mask = 1;
        while (mask < bound){
            mask <<= 1;
        }
        mask--;
        uint64_t ret = next() & mask;
        while (ret >= bound){
            again++;
            ret = next() & mask;
        }
        return ret;
    }
};

inline int parity(uint64_t x){
    return std::popcount(x) & 1;
}
inline int lowest_bit(uint64_t x){
    return std::countr_zero(x);
}


//  ---- Linear equations over the 64 bits of an unknown seed

//  A linear function of the seed's bits (mask) plus a constant bit.
struct Form{
    uint64_t mask = 0;
    uint8_t constant = 0;
};
inline Form operator^(const Form& a, const Form& b){
    return Form{a.mask ^ b.mask, (uint8_t)(a.constant ^ b.constant)};
}

//  Equations "mask . x = value", each kept under its lowest bit. A row only
//  has bits above its own, so reducing goes up and ends.
struct System{
    uint64_t pivots = 0;
    uint64_t rows[64];
    uint8_t values[64];

    void reduce(uint64_t& mask, uint8_t& value) const{
        uint64_t hit;
        while ((hit = mask & pivots) != 0){
            const int p = lowest_bit(hit);
            mask ^= rows[p];
            value ^= values[p];
        }
    }
    //  -1: it contradicts. 64: nothing new. Else the new row, for remove().
    int add(uint64_t mask, uint8_t value){
        reduce(mask, value);
        if (mask == 0){
            return value ? -1 : 64;
        }
        const int p = lowest_bit(mask);
        rows[p] = mask;
        values[p] = value;
        pivots |= (uint64_t)1 << p;
        return p;
    }
    void remove(int row){
        if (0 <= row && row < 64){
            pivots &= ~((uint64_t)1 << row);
        }
    }
    //  0 or 1 when the equations fix it, -1 when not.
    int value_of(const Form& form) const{
        uint64_t mask = form.mask;
        uint8_t value = form.constant;
        reduce(mask, value);
        return mask == 0 ? value : -1;
    }

    //  One solution with the free bits 0, and for each free bit what
    //  changes with it.
    void solutions(uint64_t& first, std::vector<uint64_t>& changes) const{
        first = 0;
        changes.clear();
        for (int p = 63; p >= 0; p--){
            if (pivots >> p & 1){
                const uint64_t others = rows[p] & ~((uint64_t)1 << p);
                if ((values[p] ^ parity(others & first)) != 0){
                    first |= (uint64_t)1 << p;
                }
            }
        }
        const uint64_t free_bits = ~pivots;
        for (int f = 0; f < 64; f++){
            if ((free_bits >> f & 1) == 0){
                continue;
            }
            uint64_t x = (uint64_t)1 << f;
            for (int p = 63; p >= 0; p--){
                if (pivots >> p & 1){
                    const uint64_t others = rows[p] & ~((uint64_t)1 << p);
                    if (parity(others & x)){
                        x |= (uint64_t)1 << p;
                    }
                }
            }
            changes.emplace_back(x);
        }
    }
};


//  The two halves of Xoroshiro128+ before each number, as forms of the
//  unknown first half; the second half starts as S1.
class Halves{
public:
    explicit Halves(size_t numbers){
        std::array<Form, 64> s0;
        std::array<Form, 64> s1;
        for (int k = 0; k < 64; k++){
            s0[k] = Form{(uint64_t)1 << k, 0};
            s1[k] = Form{0, (uint8_t)(S1 >> k & 1)};
        }
        for (size_t n = 0; n < numbers; n++){
            m_s0.emplace_back(s0);
            m_s1.emplace_back(s1);
            std::array<Form, 64> t;
            for (int k = 0; k < 64; k++){
                t[k] = s1[k] ^ s0[k];
            }
            const std::array<Form, 64> old = s0;
            for (int k = 0; k < 64; k++){
                Form a = old[(k - 24) & 63] ^ t[k];
                if (k >= 16){
                    a = a ^ t[k - 16];
                }
                s0[k] = a;
            }
            for (int k = 0; k < 64; k++){
                s1[k] = t[(k - 37) & 63];
            }
        }
    }
    const Form& s0(size_t number, int bit) const{ return m_s0[number][bit]; }
    const Form& s1(size_t number, int bit) const{ return m_s1[number][bit]; }

private:
    std::vector<std::array<Form, 64>> m_s0;
    std::vector<std::array<Form, 64>> m_s1;
};


//  The low "bits" bits of number "number" are "value".
struct LowBits{
    size_t number;
    int bits;
    uint64_t value;
};

//  Every way of carrying in those sums, each with the equations it gives.
class CarrySearch{
public:
    CarrySearch(const Halves& halves, const std::vector<LowBits>& wanted, std::vector<System>& leaves)
        : m_halves(halves)
        , m_wanted(wanted)
        , m_leaves(leaves)
    {}
    void run(){
        System system;
        go(system, 0, 0, 0);
    }

private:
    void go(System& system, size_t index, int bit, uint8_t carry){
        if (index == m_wanted.size()){
            m_leaves.emplace_back(system);
            return;
        }
        const LowBits& want = m_wanted[index];
        const Form& a = m_halves.s0(want.number, bit);
        const Form& b = m_halves.s1(want.number, bit);
        const uint8_t sum = (uint8_t)(want.value >> bit & 1);
        //  a ^ b ^ carry = sum
        const Form both = a ^ b;
        const int row = system.add(both.mask, (uint8_t)(sum ^ carry ^ both.constant));
        if (row < 0){
            return;
        }
        if (bit + 1 == want.bits){
            go(system, index + 1, 0, 0);
        }else if ((sum ^ carry) != 0){
            //  a != b: the carry goes on as it is.
            go(system, index, bit + 1, carry);
        }else{
            //  a == b: the next carry is a.
            const int known = system.value_of(a);
            if (known >= 0){
                go(system, index, bit + 1, (uint8_t)known);
            }else{
                for (uint8_t v = 0; v < 2; v++){
                    const int added = system.add(a.mask, (uint8_t)(v ^ a.constant));
                    go(system, index, bit + 1, v);
                    system.remove(added);
                }
            }
        }
        system.remove(row);
    }

private:
    const Halves& m_halves;
    const std::vector<LowBits>& m_wanted;
    std::vector<System>& m_leaves;
};


size_t thread_count(const SearchControl& control){
    if (control.threads != 0){
        return control.threads;
    }
    return std::max<size_t>(1, std::thread::hardware_concurrency());
}
bool stopped(const SearchControl& control){
    return control.stop != nullptr && control.stop->load(std::memory_order_relaxed);
}


//  What the fixed seed makes, as far as it can be seen. "gender_again" and
//  "nature_again": how often the game rolled again.
struct Made{
    const char* misfit = nullptr;
    int gender_again = 0;
    int nature_again = 0;
};

Made make_and_compare(uint64_t fixed_seed, const SeenPokemon& seen){
    Made ret;
    Rng rng{fixed_seed, S1};
    (void)rng.next();                           //  EC
    const uint64_t id = rng.next();
    const uint32_t id_xor = (uint32_t)((id >> 16) ^ id) & 0xffff;
    for (uint8_t c = 0; c < seen.rolls; c++){
        const uint64_t pid = rng.next();
        if ((((uint32_t)((pid >> 16) ^ pid) & 0xffff) ^ id_xor) < 16){
            ret.misfit = "it would be shiny";
            return ret;
        }
    }
    for (int c = 0; c < 6; c++){
        if ((int)(rng.next() & 31) != seen.ivs[c]){
            ret.misfit = "the IVs";
            return ret;
        }
    }
    if ((int)(rng.next() & 1) != seen.ability){
        ret.misfit = "the ability";
        return ret;
    }
    SeenGender gender = SeenGender::NONE;
    switch (seen.gender_ratio){
    case 0:     gender = SeenGender::MALE; break;
    case 254:   gender = SeenGender::FEMALE; break;
    case 255:   gender = SeenGender::NONE; break;
    default:
        gender = rng.next_int(253, ret.gender_again) + 1 < seen.gender_ratio
            ? SeenGender::FEMALE
            : SeenGender::MALE;
    }
    if (gender != seen.gender){
        ret.misfit = "the gender";
        return ret;
    }
    if ((int)rng.next_int(25, ret.nature_again) != seen.nature){
        ret.misfit = "the nature";
        return ret;
    }
    if (!seen.sizes.empty()){
        int again = 0;
        uint64_t height = rng.next_int(0x81, again);
        height += rng.next_int(0x80, again);
        uint64_t weight = rng.next_int(0x81, again);
        weight += rng.next_int(0x80, again);
        if (seen.sizes[(size_t)(height * 256 + weight)] == 0){
            ret.misfit = "the sizes";
            return ret;
        }
    }
    return ret;
}


//  ---- From a fixed seed back to the generator seed, fast
//
//  Needs <algorithm>, <bit>, <cstdint>, <utility> and <vector>.
//
//  F = A + B with A = P(H), B = rotl(H, 37), H = generator seed ^ S1. With
//  x = A ^ B, the carry into bit j is !f(j-1) when x(j-1) is 1, and a(j-1)
//  when it is 0, so every bit j > 0 of the sum is one linear equation once
//  x(j-1) is known. The unknowns are the bits of x (H follows from x, up to
//  one bit t, since x = M H with M of rank 63); a search branches on an x bit
//  that is still open and adds every equation that becomes linear, in a
//  reduced system where "x(i) is known" is one look.
namespace FastInvert{

constexpr uint64_t SEED_S1 = 0x82A2B175229D6A5B;

inline uint64_t rotate_left(uint64_t x, int k){
    return (x << k) | (x >> (64 - k));
}
inline uint64_t odd_bits(uint64_t x){
    return (uint64_t)(std::popcount(x) & 1);
}

uint64_t second_number(uint64_t generator_seed){
    uint64_t s0 = generator_seed;
    uint64_t s1 = SEED_S1;
    s1 ^= s0;
    s0 = rotate_left(s0, 24) ^ s1 ^ (s1 << 16);
    s1 = rotate_left(s1, 37);
    return s0 + s1;
}

//  The parts of the step that do not depend on F.
struct Tables{
    uint64_t k = 0;             //  x = M H ^ k
    uint64_t kernel = 0;        //  M kernel = 0
    uint64_t consistency = 0;   //  x ^ k must have an even number of bits here
    uint64_t h_of_x[64] = {};   //  H bit = odd_bits(h_of_x[bit] & (x ^ k)), with t = 0
    uint64_t a_of_x[64] = {};   //  a bit = odd_bits(a_of_x[bit] & (x ^ k)) ^ a_t[bit] t ^ a_k[bit]
    uint64_t slot_h[64] = {};  //  H of slot i alone (slot 0: t, others: x(i)), without k
    uint64_t h_of_k = 0;        //  H of x = k
    uint64_t h_of_x0 = 0;       //  what x0 = 1 adds to H
    uint8_t a_t[64] = {};
    uint8_t a_k[64] = {};
    bool usable = false;
};

Tables make_tables(){
    Tables ret;
    uint64_t p[64];
    uint64_t m[64];
    for (int b = 0; b < 64; b++){
        const int r24 = (b - 24) & 63;
        uint64_t mask = ((uint64_t)1 << r24) ^ ((uint64_t)1 << b);
        if (b >= 16){
            mask ^= (uint64_t)1 << (b - 16);
        }
        p[b] = mask;
        m[b] = mask ^ ((uint64_t)1 << ((b - 37) & 63));
        ret.a_k[b] = (uint8_t)(SEED_S1 >> r24 & 1);
        ret.k |= (uint64_t)ret.a_k[b] << b;
    }
    //  Solve M H = y for the rows that have a pivot.
    uint64_t left[64];
    uint64_t right[64];
    for (int b = 0; b < 64; b++){
        left[b] = m[b];
        right[b] = (uint64_t)1 << b;
    }
    int where[64];
    int rows = 0;
    for (int col = 0; col < 64; col++){
        where[col] = -1;
        int found = -1;
        for (int r = rows; r < 64; r++){
            if (left[r] >> col & 1){
                found = r;
                break;
            }
        }
        if (found < 0){
            continue;
        }
        std::swap(left[found], left[rows]);
        std::swap(right[found], right[rows]);
        for (int r = 0; r < 64; r++){
            if (r != rows && (left[r] >> col & 1)){
                left[r] ^= left[rows];
                right[r] ^= right[rows];
            }
        }
        where[col] = rows;
        rows++;
    }
    if (rows != 63){
        return ret;
    }
    int free_col = 0;
    for (int col = 0; col < 64; col++){
        if (where[col] < 0){
            free_col = col;
        }
    }
    ret.kernel = (uint64_t)1 << free_col;
    for (int col = 0; col < 64; col++){
        if (where[col] >= 0 && (left[where[col]] >> free_col & 1)){
            ret.kernel |= (uint64_t)1 << col;
        }
        ret.h_of_x[col] = where[col] >= 0 ? right[where[col]] : 0;
    }
    ret.consistency = right[63];
    for (int i = 0; i < 64; i++){
        uint64_t column = 0;
        for (int b = 0; b < 64; b++){
            column |= (ret.h_of_x[b] >> i & 1) << b;
        }
        if (i == 0){
            ret.h_of_x0 = column;
            ret.slot_h[0] = ret.kernel;
        }else{
            ret.slot_h[i] = column;
        }
    }
    for (int b = 0; b < 64; b++){
        ret.h_of_k |= odd_bits(ret.h_of_x[b] & ret.k) << b;
    }
    for (int b = 0; b < 64; b++){
        uint64_t mask = 0;
        for (int i = 0; i < 64; i++){
            if (p[b] >> i & 1){
                mask ^= ret.h_of_x[i];
            }
        }
        ret.a_of_x[b] = mask;
        ret.a_t[b] = (uint8_t)odd_bits(p[b] & ret.kernel);
    }
    ret.usable = true;
    return ret;
}

const Tables& tables(){
    static const Tables ret = make_tables();
    return ret;
}

//  The unknowns: slot 0 is t (x0 is known: it is f0), slot i is x(i).
struct Form{
    uint64_t mask;
    uint8_t constant;
};

//  Linear equations in reduced form: each row has its lowest bit as pivot,
//  and no other row has that bit. A slot is known when its row has no other
//  bit; such a row never changes again.
struct System{
    uint64_t row[64];
    uint64_t value = 0;     //  bit p: the right side of the row with pivot p
    uint64_t pivots = 0;
    uint64_t known = 0;     //  slots whose value is known
    uint64_t added = 0;     //  bit j: the equation of sum bit j is in

    //  False: no solution.
    bool add(uint64_t mask, uint64_t v){
        //  Known slots have rows of one bit; the other rows hold no pivot
        //  but their own.
        const uint64_t known_part = mask & known;
        mask ^= known_part;
        v ^= odd_bits(value & known_part);
        uint64_t take = mask & pivots;
        while (take != 0){
            const int p = std::countr_zero(take);
            take &= take - 1;
            mask ^= row[p];
            v ^= value >> p & 1;
        }
        if (mask == 0){
            return v == 0;
        }
        const int pivot = std::countr_zero(mask);
        uint64_t others = pivots & ~known;
        while (others != 0){
            const int r = std::countr_zero(others);
            others &= others - 1;
            const uint64_t hit = row[r] >> pivot & 1;
            const uint64_t changed = row[r] ^ (mask & (0 - hit));
            row[r] = changed;
            value ^= (v & hit) << r;
            known |= (uint64_t)((changed & (changed - 1)) == 0) << r;
        }
        row[pivot] = mask;
        value |= v << pivot;
        pivots |= (uint64_t)1 << pivot;
        known |= (uint64_t)((mask & (mask - 1)) == 0) << pivot;
        return true;
    }
};

struct Search{
    uint64_t f;
    uint64_t one_needs;     //  bit j: what x(j) is when x(j - 1) is 1
    Form a[64];
    uint64_t h_base;        //  H when every slot is 0
    std::vector<uint64_t>* out;

    //  The equation of sum bit j > 1, once x(j - 1) is known.
    bool add_bit(System& system, int j) const{
        system.added |= (uint64_t)1 << j;
        const uint64_t xj = (uint64_t)1 << j;
        if (system.value >> (j - 1) & 1){
            return system.add(xj, one_needs >> j & 1);
        }
        return system.add(xj ^ a[j - 1].mask, (uint64_t)(a[j - 1].constant ^ (f >> j & 1)));
    }
    bool propagate(System& system) const{
        while (true){
            //  x(j - 1) known: the equation of bit j.
            const uint64_t ready = (system.known << 1) & ~system.added;
            if (ready != 0){
                if (!add_bit(system, std::countr_zero(ready))){
                    return false;
                }
                continue;
            }
            //  x(j) known and not what x(j - 1) = 1 needs: x(j - 1) is 0.
            const uint64_t forced = system.known & ~system.added & ~(system.known << 1) & (system.value ^ one_needs);
            if (forced != 0){
                if (!system.add((uint64_t)1 << (std::countr_zero(forced) - 1), 0)){
                    return false;
                }
                continue;
            }
            return true;
        }
    }
    //  Every solution of the equations so far, tried on F itself.
    void try_all(const System& system) const{
        const Tables& t = tables();
        uint64_t h = h_base;
        uint64_t ones = system.pivots & system.value;
        while (ones != 0){
            h ^= t.slot_h[std::countr_zero(ones)];
            ones &= ones - 1;
        }
        uint64_t directions[64];
        int count = 0;
        uint64_t free_slots = ~system.pivots;
        while (free_slots != 0){
            const int s = std::countr_zero(free_slots);
            free_slots &= free_slots - 1;
            uint64_t direction = t.slot_h[s];
            uint64_t rows = system.pivots & ~system.known;
            while (rows != 0){
                const int r = std::countr_zero(rows);
                rows &= rows - 1;
                if (system.row[r] >> s & 1){
                    direction ^= t.slot_h[r];
                }
            }
            directions[count++] = direction;
        }
        const uint64_t total = (uint64_t)1 << count;
        for (uint64_t c = 0;;){
            if (second_number(h ^ SEED_S1) == f){
                out->emplace_back(h ^ SEED_S1);
            }
            c++;
            if (c == total){
                break;
            }
            h ^= directions[std::countr_zero(c)];
        }
    }
    void go(System system) const{
        if (!propagate(system)){
            return;
        }
        if (system.added == ~(uint64_t)0){
            try_all(system);
            return;
        }
        //  Branch on x(j - 1) of the lowest open equation.
        const uint64_t slot = (uint64_t)1 << (std::countr_zero(~system.added) - 1);
        System zero = system;
        if (zero.add(slot, 0)){
            go(zero);
        }
        if (system.add(slot, 1)){
            go(system);
        }
    }
};

}   //  namespace FastInvert

//  Every generator seed whose second number is this fixed seed, sorted. About
//  0.2 s on one core (about 650,000 steps of the search).
std::vector<uint64_t> fast_generator_seeds_of(uint64_t fixed_seed){
    const FastInvert::Tables& t = FastInvert::tables();
    std::vector<uint64_t> ret;
    if (!t.usable){
        return ret;
    }
    FastInvert::Search search;
    search.f = fixed_seed;
    search.out = &ret;
    const uint8_t f0 = (uint8_t)(fixed_seed & 1);
    for (int b = 0; b < 64; b++){
        const uint64_t r = t.a_of_x[b];
        search.a[b].mask = (r & ~(uint64_t)1) | t.a_t[b];
        search.a[b].constant = (uint8_t)(FastInvert::odd_bits(r & t.k) ^ t.a_k[b] ^ ((r & 1) != 0 ? f0 : 0));
    }
    search.one_needs = ~(fixed_seed ^ (fixed_seed << 1));
    search.h_base = t.h_of_k ^ (f0 != 0 ? t.h_of_x0 : 0);
    FastInvert::System system;
    //  Bit 0: x0 = f0 (slot 0 is t instead). Bit 1 needs x0.
    system.added = 3;
    const uint64_t c = t.consistency;
    bool fine = system.add(c & ~(uint64_t)1, FastInvert::odd_bits(c & t.k) ^ ((c & 1) != 0 ? f0 : 0));
    if (fine){
        fine = f0 != 0
            ? system.add((uint64_t)1 << 1, search.one_needs >> 1 & 1)
            : system.add(((uint64_t)1 << 1) ^ search.a[0].mask, (uint64_t)(search.a[0].constant ^ (fixed_seed >> 1 & 1)));
    }
    if (fine){
        search.go(system);
    }
    std::sort(ret.begin(), ret.end());
    ret.erase(std::unique(ret.begin(), ret.end()), ret.end());
    return ret;
}

}   //  namespace



uint64_t fixed_seed_of(uint64_t generator_seed){
    Rng rng{generator_seed, S1};
    (void)rng.next();
    return rng.next();
}

std::vector<uint64_t> generator_seeds_of(uint64_t fixed_seed){
    return fast_generator_seeds_of(fixed_seed);
}


const char* fixed_seed_misfit(uint64_t fixed_seed, const SeenPokemon& seen){
    return make_and_compare(fixed_seed, seen).misfit;
}


std::vector<uint64_t> find_fixed_seeds(const SeenPokemon& seen, const SearchControl& control, bool* complete){
    if (complete != nullptr){
        *complete = true;
    }
    const bool gender_roll = seen.gender_ratio != 0 && seen.gender_ratio != 254 && seen.gender_ratio != 255;

    //  How often the game rolled the gender and the nature again (it can't be
    //  seen). These cover all but about 1 in 100.
    struct Again{
        int gender;
        int nature;
    };
    std::vector<Again> agains{{0, 0}, {0, 1}, {0, 2}};
    if (gender_roll){
        agains.emplace_back(Again{1, 0});
        agains.emplace_back(Again{1, 1});
    }

    const size_t first_iv = 2 + (size_t)seen.rolls;
    const size_t nature_number = first_iv + 6 + 1 + (gender_roll ? 1 : 0);
    const Halves halves(nature_number + 4);

    //  The equations of every way of carrying.
    struct Leaf{
        System system;
        Again again;
    };
    std::vector<Leaf> leaves;
    for (const Again& again : agains){
        std::vector<LowBits> wanted;
        for (size_t c = 0; c < 6; c++){
            wanted.emplace_back(LowBits{first_iv + c, 5, (uint64_t)seen.ivs[c]});
        }
        wanted.emplace_back(LowBits{first_iv + 6, 1, (uint64_t)seen.ability});
        wanted.emplace_back(LowBits{nature_number + (size_t)again.gender + (size_t)again.nature, 5, (uint64_t)seen.nature});
        std::vector<System> systems;
        CarrySearch(halves, wanted, systems).run();
        for (const System& system : systems){
            leaves.emplace_back(Leaf{system, again});
        }
    }

    //  Then every seed of each, made into a Pokemon.
    std::vector<uint64_t> ret;
    std::mutex lock;
    std::atomic<size_t> next_leaf(0);
    std::atomic<size_t> done(0);
    std::atomic<bool> cut(false);
    auto work = [&]{
        std::vector<uint64_t> found;
        std::vector<uint64_t> changes;
        while (true){
            const size_t index = next_leaf.fetch_add(1);
            if (index >= leaves.size()){
                break;
            }
            if (stopped(control)){
                cut.store(true);
                break;
            }
            const Leaf& leaf = leaves[index];
            uint64_t seed;
            leaf.system.solutions(seed, changes);
            const uint64_t count = (uint64_t)1 << changes.size();
            for (uint64_t c = 0;;){
                const Made made = make_and_compare(seed, seen);
                if (made.misfit == nullptr && made.gender_again == leaf.again.gender && made.nature_again == leaf.again.nature){
                    found.emplace_back(seed);
                }
                c++;
                if (c == count){
                    break;
                }
                seed ^= changes[(size_t)lowest_bit(c)];
            }
            const size_t now = done.fetch_add(1) + 1;
            if (control.progress && (now % 64 == 0 || now == leaves.size())){
                control.progress((double)now / (double)leaves.size());
            }
        }
        std::lock_guard<std::mutex> lg(lock);
        ret.insert(ret.end(), found.begin(), found.end());
    };
    std::vector<PoolThread> threads;
    const size_t thread_total = thread_count(control);
    for (size_t c = 1; c < thread_total; c++){
        threads.emplace_back(work);
    }
    work();
    for (PoolThread& thread : threads){
        thread.join();
    }
    if (complete != nullptr && cut.load()){
        *complete = false;
    }
    std::sort(ret.begin(), ret.end());
    ret.erase(std::unique(ret.begin(), ret.end()), ret.end());
    return ret;
}


void generator_seeds_of_group(uint64_t group_seed, SpotSize spot, uint64_t& first, uint64_t& second){
    Rng group{group_seed, S1};
    first = group.next();
    (void)group.next();                         //  the move of an alpha
    const uint64_t third = group.next();
    second = spot == SpotSize::ONE_AT_A_TIME
        ? third + S1                            //  the next group seed's first number
        : third;
}

GroupSeedSearch find_group_seed(
    const std::vector<uint64_t>& first_fixed, const std::vector<uint64_t>& second_fixed,
    SpotSize spot, const SearchControl& control
){
    GroupSeedSearch ret;
    ret.first_fixed_seeds = first_fixed.size();
    ret.second_fixed_seeds = second_fixed.size();
    const std::unordered_set<uint64_t> second(second_fixed.begin(), second_fixed.end());

    std::mutex lock;
    std::atomic<size_t> next(0);
    std::atomic<size_t> done(0);
    std::atomic<bool> cut(false);
    auto work = [&]{
        std::vector<uint64_t> found;
        while (true){
            const size_t index = next.fetch_add(1);
            if (index >= first_fixed.size()){
                break;
            }
            if (stopped(control)){
                cut.store(true);
                break;
            }
            for (uint64_t generator : generator_seeds_of(first_fixed[index])){
                const uint64_t group_seed = generator - S1;
                uint64_t a, b;
                generator_seeds_of_group(group_seed, spot, a, b);
                if (second.count(fixed_seed_of(b)) != 0){
                    found.emplace_back(group_seed);
                }
            }
            const size_t now = done.fetch_add(1) + 1;
            if (control.progress){
                control.progress((double)now / (double)first_fixed.size());
            }
        }
        std::lock_guard<std::mutex> lg(lock);
        ret.group_seeds.insert(ret.group_seeds.end(), found.begin(), found.end());
    };
    std::vector<PoolThread> threads;
    const size_t thread_total = thread_count(control);
    for (size_t c = 1; c < thread_total; c++){
        threads.emplace_back(work);
    }
    work();
    for (PoolThread& thread : threads){
        thread.join();
    }
    ret.complete = !cut.load();
    std::sort(ret.group_seeds.begin(), ret.group_seeds.end());
    ret.group_seeds.erase(std::unique(ret.group_seeds.begin(), ret.group_seeds.end()), ret.group_seeds.end());
    return ret;
}

//  ---------------------------------------------------------------------
//  The species
//  ---------------------------------------------------------------------

namespace{

//  The Pokemon of the Hisui Pokedex, and their forms of Hisui: the average
//  height (cm) and weight (100 g), and the gender ratio of the games. From
//  PokeAPI (https://github.com/PokeAPI/pokeapi, data/v2/csv, BSD 3-Clause):
//  its height in 10 cm times 10, its weight, and its gender rate in eighths
//  female as the games' number.
const SpeciesSize SPECIES[] = {
    {"rowlet", 30, 15, 31},
    {"dartrix", 70, 160, 31},
    {"decidueye", 160, 366, 31},
    {"decidueye-hisui", 160, 370, 31},
    {"cyndaquil", 50, 79, 31},
    {"quilava", 90, 190, 31},
    {"typhlosion", 170, 795, 31},
    {"typhlosion-hisui", 160, 698, 31},
    {"oshawott", 50, 59, 31},
    {"dewott", 80, 245, 31},
    {"samurott", 150, 946, 31},
    {"samurott-hisui", 150, 582, 31},
    {"bidoof", 50, 200, 127},
    {"bibarel", 100, 315, 127},
    {"starly", 30, 20, 127},
    {"staravia", 60, 155, 127},
    {"staraptor", 120, 249, 127},
    {"shinx", 50, 95, 127},
    {"luxio", 90, 305, 127},
    {"luxray", 140, 420, 127},
    {"wurmple", 30, 36, 127},
    {"silcoon", 60, 100, 127},
    {"beautifly", 100, 284, 127},
    {"cascoon", 70, 115, 127},
    {"dustox", 120, 316, 127},
    {"ponyta", 100, 300, 127},
    {"rapidash", 170, 950, 127},
    {"eevee", 30, 65, 31},
    {"vaporeon", 100, 290, 31},
    {"jolteon", 80, 245, 31},
    {"flareon", 90, 250, 31},
    {"espeon", 90, 265, 31},
    {"umbreon", 100, 270, 31},
    {"leafeon", 100, 255, 31},
    {"glaceon", 80, 259, 31},
    {"sylveon", 100, 235, 31},
    {"zubat", 80, 75, 127},
    {"golbat", 160, 550, 127},
    {"crobat", 180, 750, 127},
    {"drifloon", 40, 12, 127},
    {"drifblim", 120, 150, 127},
    {"kricketot", 30, 22, 127},
    {"kricketune", 100, 255, 127},
    {"buizel", 70, 295, 127},
    {"floatzel", 110, 335, 127},
    {"burmy", 20, 34, 127},
    {"wormadam", 50, 65, 254},
    {"mothim", 90, 233, 0},
    {"geodude", 40, 200, 127},
    {"graveler", 100, 1050, 127},
    {"golem", 140, 3000, 127},
    {"stantler", 140, 712, 127},
    {"wyrdeer", 180, 951, 127},
    {"munchlax", 60, 1050, 31},
    {"snorlax", 210, 4600, 31},
    {"paras", 30, 54, 127},
    {"parasect", 100, 295, 127},
    {"pichu", 30, 20, 127},
    {"pikachu", 40, 60, 127},
    {"raichu", 80, 300, 127},
    {"abra", 90, 195, 63},
    {"kadabra", 130, 565, 63},
    {"alakazam", 150, 480, 63},
    {"chimchar", 50, 62, 31},
    {"monferno", 90, 220, 31},
    {"infernape", 120, 550, 31},
    {"buneary", 40, 55, 127},
    {"lopunny", 120, 333, 127},
    {"cherubi", 40, 33, 127},
    {"cherrim", 50, 93, 127},
    {"psyduck", 80, 196, 127},
    {"golduck", 170, 766, 127},
    {"combee", 30, 55, 31},
    {"vespiquen", 120, 385, 254},
    {"scyther", 150, 560, 127},
    {"kleavor", 180, 890, 127},
    {"scizor", 180, 1180, 127},
    {"heracross", 150, 540, 127},
    {"mime-jr", 60, 130, 127},
    {"mr-mime", 130, 545, 127},
    {"aipom", 80, 115, 127},
    {"ambipom", 120, 203, 127},
    {"magikarp", 90, 100, 127},
    {"gyarados", 650, 2350, 127},
    {"shellos", 30, 63, 127},
    {"gastrodon", 90, 299, 127},
    {"qwilfish", 50, 39, 127},
    {"qwilfish-hisui", 50, 39, 127},
    {"overqwil", 250, 605, 127},
    {"happiny", 60, 244, 254},
    {"chansey", 110, 346, 254},
    {"blissey", 150, 468, 254},
    {"budew", 20, 12, 127},
    {"roselia", 30, 20, 127},
    {"roserade", 90, 145, 127},
    {"carnivine", 140, 270, 127},
    {"petilil", 50, 66, 254},
    {"lilligant", 110, 163, 254},
    {"lilligant-hisui", 120, 192, 254},
    {"tangela", 100, 350, 127},
    {"tangrowth", 200, 1286, 127},
    {"barboach", 40, 19, 127},
    {"whiscash", 90, 236, 127},
    {"croagunk", 70, 230, 127},
    {"toxicroak", 130, 444, 127},
    {"ralts", 40, 66, 127},
    {"kirlia", 80, 202, 127},
    {"gardevoir", 160, 484, 127},
    {"gallade", 160, 520, 0},
    {"yanma", 120, 380, 127},
    {"yanmega", 190, 515, 127},
    {"hippopotas", 80, 495, 127},
    {"hippowdon", 200, 3000, 127},
    {"pachirisu", 40, 39, 127},
    {"stunky", 40, 192, 127},
    {"skuntank", 100, 380, 127},
    {"teddiursa", 60, 88, 127},
    {"ursaring", 180, 1258, 127},
    {"ursaluna", 240, 2900, 127},
    {"goomy", 30, 28, 127},
    {"sliggoo", 80, 175, 127},
    {"sliggoo-hisui", 70, 685, 127},
    {"goodra", 200, 1505, 127},
    {"goodra-hisui", 170, 3341, 127},
    {"onix", 880, 2100, 127},
    {"steelix", 920, 4000, 127},
    {"rhyhorn", 100, 1150, 127},
    {"rhydon", 190, 1200, 127},
    {"rhyperior", 240, 2828, 127},
    {"bonsly", 50, 150, 127},
    {"sudowoodo", 120, 380, 127},
    {"lickitung", 120, 655, 127},
    {"lickilicky", 170, 1400, 127},
    {"togepi", 30, 15, 31},
    {"togetic", 60, 32, 31},
    {"togekiss", 150, 380, 31},
    {"turtwig", 40, 102, 31},
    {"grotle", 110, 970, 31},
    {"torterra", 220, 3100, 31},
    {"porygon", 80, 365, 255},
    {"porygon2", 60, 325, 255},
    {"porygon-z", 90, 340, 255},
    {"gastly", 130, 1, 127},
    {"haunter", 160, 1, 127},
    {"gengar", 150, 405, 127},
    {"spiritomb", 100, 1080, 127},
    {"murkrow", 50, 21, 127},
    {"honchkrow", 90, 273, 127},
    {"unown", 50, 50, 255},
    {"spheal", 80, 395, 127},
    {"sealeo", 110, 876, 127},
    {"walrein", 140, 1506, 127},
    {"remoraid", 60, 120, 127},
    {"octillery", 90, 285, 127},
    {"skorupi", 80, 120, 127},
    {"drapion", 130, 615, 127},
    {"growlithe", 70, 190, 63},
    {"growlithe-hisui", 80, 227, 63},
    {"arcanine", 190, 1550, 63},
    {"arcanine-hisui", 200, 1680, 63},
    {"glameow", 50, 39, 191},
    {"purugly", 100, 438, 191},
    {"machop", 80, 195, 63},
    {"machoke", 150, 705, 63},
    {"machamp", 160, 1300, 63},
    {"chatot", 50, 19, 127},
    {"duskull", 80, 150, 127},
    {"dusclops", 160, 306, 127},
    {"dusknoir", 220, 1066, 127},
    {"piplup", 40, 52, 31},
    {"prinplup", 80, 230, 31},
    {"empoleon", 170, 845, 31},
    {"mantyke", 100, 650, 127},
    {"mantine", 210, 2200, 127},
    {"basculin", 100, 180, 127},
    {"basculegion", 300, 1100, 127},
    {"vulpix", 60, 99, 191},
    {"ninetales", 110, 199, 191},
    {"tentacool", 90, 455, 127},
    {"tentacruel", 160, 550, 127},
    {"finneon", 40, 70, 127},
    {"lumineon", 120, 240, 127},
    {"magby", 70, 214, 63},
    {"magmar", 130, 445, 63},
    {"magmortar", 160, 680, 63},
    {"magnemite", 30, 60, 255},
    {"magneton", 100, 600, 255},
    {"magnezone", 120, 1800, 255},
    {"bronzor", 50, 605, 255},
    {"bronzong", 130, 1870, 255},
    {"elekid", 60, 235, 63},
    {"electabuzz", 110, 300, 63},
    {"electivire", 180, 1386, 63},
    {"gligar", 110, 648, 127},
    {"gliscor", 200, 425, 127},
    {"gible", 70, 205, 127},
    {"gabite", 140, 560, 127},
    {"garchomp", 190, 950, 127},
    {"nosepass", 100, 970, 127},
    {"probopass", 140, 3400, 127},
    {"voltorb", 50, 104, 255},
    {"voltorb-hisui", 50, 130, 255},
    {"electrode", 120, 666, 255},
    {"electrode-hisui", 120, 710, 255},
    {"rotom", 30, 3, 255},
    {"chingling", 20, 6, 127},
    {"chimecho", 60, 10, 127},
    {"misdreavus", 70, 10, 127},
    {"mismagius", 90, 44, 127},
    {"cleffa", 30, 30, 191},
    {"clefairy", 60, 75, 191},
    {"clefable", 130, 400, 191},
    {"sneasel", 90, 280, 127},
    {"sneasel-hisui", 90, 270, 127},
    {"sneasler", 130, 430, 127},
    {"weavile", 110, 340, 127},
    {"snorunt", 70, 168, 127},
    {"glalie", 150, 2565, 127},
    {"froslass", 130, 266, 254},
    {"cranidos", 90, 315, 31},
    {"rampardos", 160, 1025, 31},
    {"shieldon", 50, 570, 31},
    {"bastiodon", 130, 1495, 31},
    {"swinub", 40, 65, 127},
    {"piloswine", 110, 558, 127},
    {"mamoswine", 250, 2910, 127},
    {"bergmite", 100, 995, 127},
    {"avalugg", 200, 5050, 127},
    {"avalugg-hisui", 140, 2624, 127},
    {"snover", 100, 505, 127},
    {"abomasnow", 220, 1355, 127},
    {"zorua", 70, 125, 31},
    {"zorua-hisui", 70, 125, 31},
    {"zoroark", 160, 811, 31},
    {"zoroark-hisui", 160, 730, 31},
    {"rufflet", 50, 105, 0},
    {"braviary", 150, 410, 0},
    {"braviary-hisui", 170, 434, 0},
    {"riolu", 70, 202, 31},
    {"lucario", 120, 540, 31},
    {"uxie", 30, 3, 255},
    {"mesprit", 30, 3, 255},
    {"azelf", 30, 3, 255},
    {"heatran", 170, 4300, 127},
    {"regigigas", 370, 4200, 255},
    {"cresselia", 150, 856, 254},
    {"tornadus", 150, 630, 0},
    {"thundurus", 150, 610, 0},
    {"landorus", 150, 680, 0},
    {"enamorus", 160, 480, 254},
    {"dialga", 540, 6830, 255},
    {"palkia", 420, 3360, 255},
    {"giratina", 450, 7500, 255},
    {"arceus", 320, 3200, 255},
    {"phione", 40, 31, 255},
    {"manaphy", 30, 14, 255},
    {"shaymin", 20, 21, 255},
    {"darkrai", 150, 505, 255},};

std::string species_key(const std::string& name){
    std::string ret;
    for (char ch : name){
        if ('A' <= ch && ch <= 'Z'){
            ch = (char)(ch - 'A' + 'a');
        }
        if (('a' <= ch && ch <= 'z') || ('0' <= ch && ch <= '9')){
            ret += ch;
        }
    }
    //  "Growlithe (Hisuian)" and "hisuian growlithe" are "growlithehisui".
    const std::string hisuian = "hisuian";
    const size_t at = ret.find(hisuian);
    if (at != std::string::npos){
        ret.erase(at, hisuian.size());
        ret += "hisui";
    }
    return ret;
}

}   //  namespace

const SpeciesSize* find_species(const std::string& name){
    const std::string key = species_key(name);
    if (key.empty()){
        return nullptr;
    }
    for (const SpeciesSize& species : SPECIES){
        if (species_key(species.slug) == key){
            return &species;
        }
    }
    return nullptr;
}



//  ---------------------------------------------------------------------
//  The sizes
//  ---------------------------------------------------------------------

namespace{

//  "0.46" -> 0.46 with the last digit 0.01. False when it is no number.
bool read_number(const std::string& text, double& value, double& last_digit){
    const QString trimmed = QString::fromStdString(text).trimmed();
    if (trimmed.isEmpty()){
        return false;
    }
    bool ok = false;
    value = trimmed.toDouble(&ok);
    if (!ok || !std::isfinite(value) || value <= 0){
        return false;
    }
    const qsizetype dot = trimmed.indexOf('.');
    const qsizetype decimals = dot < 0 ? 0 : trimmed.size() - dot - 1;
    last_digit = std::pow(10.0, -(double)decimals);
    return true;
}

//  The game's own arithmetic (in single precision).
float scalar_percent(int scalar){
    const float percent = (float)scalar / 255.0f;
    return percent * 0.40000004f + 0.8f;
}

//  How far from the shown value the real one can be, in steps of its last
//  digit: rounded to the nearest (half a step, and a little for the game's
//  own arithmetic), or one whole step when that is not sure.
double steps_off(bool sure_of_rounding){
    return sure_of_rounding ? 0.52 : 1.0;
}

}   //  namespace

bool shown_height_cm(const std::string& text, bool imperial, double& min_cm, double& max_cm, bool sure_of_rounding){
    const double off = steps_off(sure_of_rounding);
    if (!imperial){
        double meters, last;
        if (!read_number(text, meters, last)){
            return false;
        }
        min_cm = (meters - off * last) * 100;
        max_cm = (meters + off * last) * 100;
        return true;
    }
    //  1'6" or 1 6
    QString cleaned = QString::fromStdString(text);
    cleaned.replace(QChar(0x2019), '\'');
    cleaned.replace(QChar(0x201D), '"');
    cleaned.replace('\'', ' ');
    cleaned.replace('"', ' ');
    const QStringList parts = cleaned.split(' ', Qt::SkipEmptyParts);
    if (parts.size() != 2){
        return false;
    }
    bool ok_feet = false;
    bool ok_inches = false;
    const int feet = parts[0].toInt(&ok_feet);
    const int inches = parts[1].toInt(&ok_inches);
    if (!ok_feet || !ok_inches || feet < 0 || inches < 0 || inches >= 12 || feet * 12 + inches <= 0){
        return false;
    }
    const double total = feet * 12.0 + inches;
    min_cm = (total - off) * 2.54;
    max_cm = (total + off) * 2.54;
    return true;
}

bool shown_weight_hg(const std::string& text, bool imperial, double& min_hg, double& max_hg, bool sure_of_rounding){
    const double off = steps_off(sure_of_rounding);
    double value, last;
    if (!read_number(text, value, last)){
        return false;
    }
    //  1 lb is 0.45359237 kg; 1 kg is 10 of 100 g.
    const double factor = imperial ? 4.5359237 : 10.0;
    min_hg = (value - off * last) * factor;
    max_hg = (value + off * last) * factor;
    return true;
}

std::vector<uint8_t> possible_sizes(const std::vector<SizeMeasurement>& measurements){
    std::vector<uint8_t> ret(65536, 1);
    for (const SizeMeasurement& measurement : measurements){
        if (measurement.species == nullptr){
            continue;
        }
        for (int h = 0; h < 256; h++){
            const float height_ratio = scalar_percent(h);
            const double height = (double)((float)measurement.species->height_cm * height_ratio);
            const bool height_fits = measurement.min_height_cm - 1e-6 <= height && height <= measurement.max_height_cm + 1e-6;
            for (int w = 0; w < 256; w++){
                uint8_t& flag = ret[(size_t)(h * 256 + w)];
                if (!flag){
                    continue;
                }
                const double weight = (double)((float)measurement.species->weight_hg * (height_ratio * scalar_percent(w)));
                flag = height_fits && measurement.min_weight_hg - 1e-6 <= weight && weight <= measurement.max_weight_hg + 1e-6;
            }
        }
    }
    return ret;
}

size_t count_sizes(const std::vector<uint8_t>& sizes){
    return (size_t)std::count(sizes.begin(), sizes.end(), (uint8_t)1);
}



//  ---------------------------------------------------------------------
//  The last one found
//  ---------------------------------------------------------------------

std::string last_group_seed_file(){
    return SETTINGS_PATH() + "AIPlaysAll-LegendsArceus-GroupSeed.txt";
}

bool save_last_group_seed(const std::string& path, uint64_t seed, std::string& error){
    QSaveFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::WriteOnly)){
        error = "Can't write " + path + ".";
        return false;
    }
    const QByteArray text = QString("0x%1\n").arg(seed, 16, 16, QChar('0')).toUpper().replace("0X", "0x").toUtf8();
    if (file.write(text) != text.size() || !file.commit()){
        error = "Can't write " + path + ".";
        return false;
    }
    return true;
}

bool load_last_group_seed(const std::string& path, uint64_t& seed, std::string& error){
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)){
        error = "No group seed was found yet: there is no " + path + ".";
        return false;
    }
    QString text = QString::fromUtf8(file.readAll()).trimmed();
    if (text.startsWith("0x", Qt::CaseInsensitive)){
        text = text.mid(2);
    }
    bool ok = false;
    seed = text.toULongLong(&ok, 16);
    if (!ok){
        error = path + " does not hold a group seed.";
        return false;
    }
    return true;
}



}
}
}
