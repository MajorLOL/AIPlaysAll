/*  Overworld RNG Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <chrono>
#include <cmath>
#include <format>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonSwSh_OverworldRNG.h"
#include "PokemonSwSh_OverworldRNGOptions.h"
#include "PokemonSwSh_OverworldRNG_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace{


bool same_state(const Xoroshiro128PlusState& x, const Xoroshiro128PlusState& y){
    return x.s0 == y.s0 && x.s1 == y.s1;
}
Xoroshiro128PlusState moved(const Xoroshiro128PlusState& state, size_t advances){
    Xoroshiro128Plus rng(state);
    for (size_t c = 0; c < advances; c++){
        rng.next();
    }
    return rng.state;
}

//  "male" is only compared when "check_gender" is set.
std::string compare(const OverworldPokemon& found, const OverworldPokemon& expected, bool check_gender){
    if (found.shiny != expected.shiny) return "shiny";
    if (check_gender && found.male != expected.male) return "gender";
    if (found.nature != expected.nature) return "nature";
    if (found.ability != expected.ability) return "ability";
    if (found.seed != expected.seed) return "seed";
    if (found.ec != expected.ec) return "EC";
    if (found.pid != expected.pid) return "PID";
    if (found.ivs != expected.ivs) return "IVs";
    if (found.mark != expected.mark) return "mark";
    if (found.personality != expected.personality) return "personality mark";
    return "";
}


//  What the game makes of a state, as other calculators for the game give it.
struct SpawnExample{
    Xoroshiro128PlusState state;
    TrainerLuck luck;
    OverworldWeather weather;

    bool close_menu;
    size_t num_npcs;
    bool holding_direction;

    FixedSpawn spawn;

    size_t advances;
    OverworldPokemon pokemon;
    bool gender_is_known;
};
const SpawnExample SPAWN_EXAMPLES[] = {
    {
        {0xc3837e547376a197, 0xea97ffb656cf6e49}, {28360, false, true}, OverworldWeather::SNOWSTORM,
        false, 0, false, {false, false, 0},
        27, {false, true, 14, 2, 0x3394881c, 0x5631f277, 0x43a510e9, {8, 28, 24, 22, 23, 23}, PokemonMark::NONE, 0}, true,
    },
    {
        {0x75ae297bd8ab2485, 0xc5805c10eb634b76}, {48934, true, true}, OverworldWeather::CLEAR,
        false, 0, false, {false, false, 0},
        35, {false, false, 17, 1, 0xbfef0bab, 0xe28c7606, 0xabd890a3, {0, 31, 15, 26, 0, 18}, PokemonMark::NONE, 0}, true,
    },
    {
        {0x9458c695f73c0581, 0x6cb778319215a421}, {21285, false, false}, OverworldWeather::OVERCAST,
        false, 0, false, {false, false, 0},
        12, {false, false, 8, 1, 0x6deb1144, 0x90887b9f, 0xc4bfa9c8, {7, 20, 5, 9, 22, 26}, PokemonMark::TIME, 0}, true,
    },
    {
        {0xedcce76b9b5b3faf, 0x5c552692f21d0b94}, {13837, false, true}, OverworldWeather::CLEAR,
        true, 2, true, {false, false, 0},
        33, {false, true, 18, 2, 0x7b80c1d6, 0x9e1e2c31, 0x78e6da38, {28, 8, 7, 7, 19, 14}, PokemonMark::NONE, 0}, true,
    },
    {
        {0x06a37ed310b57d64, 0x8f1ca60d6b5370a6}, {12601, false, false}, OverworldWeather::FOG,
        false, 0, false, {false, false, 0},
        14, {false, false, 7, 1, 0x3a3deba0, 0x5cdb55fb, 0x8db1b09e, {25, 20, 26, 12, 20, 9}, PokemonMark::NONE, 0}, false,
    },
    {
        {0x712b6173270679b4, 0x8286df3bc82bbb6d}, {22424, false, true}, OverworldWeather::FOG,
        false, 0, false, {false, true, 0},
        27, {false, true, 13, 0, 0x92511071, 0xb4ee7acc, 0x103ca8e0, {9, 6, 3, 9, 3, 9}, PokemonMark::NONE, 0}, true,
    },
    {
        {0x6a06d4b9a4354747, 0xe6b68dbcaa6e65d3}, {7242, false, true}, OverworldWeather::SANDSTORM,
        true, 3, true, {false, false, 0},
        32, {false, true, 12, 2, 0x87fdbb4e, 0xaa9b25a9, 0x8ecbffc9, {21, 2, 5, 22, 27, 1}, PokemonMark::NONE, 0}, true,
    },
    {
        {0xd8a466edcd49930e, 0xe1f8d68c91403381}, {49076, true, false}, OverworldWeather::SUN,
        false, 0, false, {false, false, 0},
        15, {false, false, 4, 1, 0x38d518cb, 0x5b728326, 0xf82ea133, {11, 28, 25, 12, 17, 24}, PokemonMark::NONE, 0}, false,
    },
    {
        {0x74dd7b909b3aecb4, 0x897ec886f4f11aa8}, {37975, false, true}, OverworldWeather::CLEAR,
        false, 0, false, {false, false, 0},
        28, {false, true, 11, 2, 0xc6d0cb98, 0xe96e35f3, 0x31e4d07f, {11, 3, 10, 15, 31, 31}, PokemonMark::NONE, 0}, true,
    },
    {
        {0x862c8b3581e61d29, 0x8ecb395382847d6b}, {12433, true, false}, OverworldWeather::SANDSTORM,
        false, 0, false, {false, false, 0},
        15, {false, false, 8, 1, 0xd0bf48a2, 0xf35cb2fd, 0xc73151b7, {31, 8, 9, 16, 17, 24}, PokemonMark::TIME, 0}, true,
    },
    {
        {0x3a1bc49ab5338536, 0xfd8fb33ac521bc8f}, {15484, true, false}, OverworldWeather::SANDSTORM,
        false, 0, false, {false, false, 0},
        16, {false, true, 13, 1, 0xc0b63740, 0xe353a19b, 0x53868bd7, {23, 11, 4, 19, 2, 10}, PokemonMark::PERSONALITY, 21}, true,
    },
    {
        {0x36f6d91b08adb61d, 0x85b1a9765c95fd84}, {26968, true, false}, OverworldWeather::SNOW,
        true, 5, false, {false, false, 0},
        22, {true, true, 8, 2, 0x37f7c773, 0x5a9531ce, 0xb292dbca, {12, 29, 0, 16, 17, 15}, PokemonMark::NONE, 0}, true,
    },
    {
        {0x084faa37ac3fadbb, 0x871d935692a0e30a}, {48555, false, true}, OverworldWeather::CLEAR,
        true, 3, true, {false, false, 3},
        29, {false, false, 5, 2, 0xf132e912, 0x13d0536d, 0x973cb203, {31, 11, 17, 31, 21, 31}, PokemonMark::PERSONALITY, 13}, true,
    },
    {
        {0xf7df0dcc301a17c3, 0x6856978dd938ad8a}, {13123, true, false}, OverworldWeather::OVERCAST,
        true, 6, false, {false, false, 0},
        26, {true, true, 1, 1, 0xa236b5d3, 0xc4d4202e, 0x3d7b0e38, {26, 21, 8, 4, 21, 18}, PokemonMark::PERSONALITY, 18}, true,
    },
    {
        {0xfe8eedabeb7fa83d, 0x5cee44dd6767bd65}, {9020, false, true}, OverworldWeather::OVERCAST,
        false, 0, false, {false, false, 0},
        19, {false, true, 22, 1, 0x593942c3, 0x7bd6ad1e, 0xe4925747, {28, 27, 17, 31, 5, 10}, PokemonMark::PERSONALITY, 14}, true,
    },
    {
        {0x33931d597f006987, 0xf0e3a0d3c117787b}, {43957, false, true}, OverworldWeather::CLEAR,
        false, 0, false, {false, false, 0},
        20, {false, true, 6, 1, 0x4fa59c19, 0x72430674, 0xd6d124ef, {16, 12, 9, 12, 18, 13}, PokemonMark::PERSONALITY, 4}, true,
    },
    {
        {0xca775a4e11f0f9e3, 0xc75a8e98e652a353}, {21301, true, true}, OverworldWeather::CLEAR,
        true, 11, true, {false, false, 0},
        50, {true, true, 2, 2, 0x10ad27a2, 0x334a91fd, 0x2faa7c9f, {2, 6, 3, 24, 11, 15}, PokemonMark::PERSONALITY, 0}, true,
    },
    {
        {0x5fb9b04004684561, 0x64ab8d5782bca8f1}, {39799, false, true}, OverworldWeather::OVERCAST,
        false, 0, false, {false, false, 0},
        22, {true, false, 1, 1, 0xf174114d, 0x14117ba8, 0x32a7a9d0, {16, 28, 30, 6, 29, 6}, PokemonMark::PERSONALITY, 8}, true,
    },
    {
        {0x5494116a47c41666, 0xce5bd633e0770453}, {6084, false, false}, OverworldWeather::FOG,
        true, 10, false, {false, false, 0},
        27, {false, true, 24, 2, 0x1f0dff7d, 0x41ab69d8, 0x2a0cc3cd, {16, 6, 7, 24, 22, 24}, PokemonMark::PERSONALITY, 9}, true,
    },
    {
        {0x1dca4c177a1d8013, 0xd18edd2ebacfedc5}, {27646, true, true}, OverworldWeather::CLEAR,
        false, 0, false, {false, false, 3},
        22, {true, true, 1, 2, 0xf1159cce, 0x13b30729, 0x4eb1254f, {17, 31, 31, 20, 9, 31}, PokemonMark::PERSONALITY, 23}, true,
    },
    {
        {0xa147e17cbf59e31d, 0x40eda4dbf79d52c4}, {13955, false, true}, OverworldWeather::CLEAR,
        true, 11, true, {false, false, 0},
        32, {false, true, 11, 1, 0x59e4f758, 0x7c8261b3, 0x12d0cbb2, {31, 26, 17, 3, 13, 2}, PokemonMark::PERSONALITY, 25}, true,
    },
    {
        {0xf009beac669a070c, 0x1f8a658edd87968c}, {36945, true, true}, OverworldWeather::CLEAR,
        false, 0, false, {false, false, 0},
        15, {true, false, 14, 1, 0x5ceca83e, 0x7f8a1299, 0x6145f114, {3, 27, 14, 25, 17, 21}, PokemonMark::PERSONALITY, 3}, true,
    },
    {
        {0x53a2d4a90e162345, 0x80e50d5418dfd817}, {64678, true, true}, OverworldWeather::FOG,
        false, 0, false, {false, false, 0},
        30, {true, false, 14, 2, 0xff134429, 0x21b0ae84, 0xa18b5d2d, {7, 24, 1, 23, 25, 16}, PokemonMark::RARE, 0}, true,
    },
    {
        {0xaba7d42175f14440, 0xb8a55cf7d3f338f0}, {13479, false, true}, OverworldWeather::OVERCAST,
        false, 0, false, {false, false, 0},
        26, {false, false, 18, 2, 0x698cc03d, 0x8c2a2a98, 0x30cdd90f, {10, 24, 26, 25, 15, 22}, PokemonMark::WEATHER, 0}, true,
    },
    //  With a fixed gender.
    {
        {0x3f8476bfcd64d5e9, 0x5f775439bca3e324}, {26104, false, true}, OverworldWeather::SNOWSTORM,
        false, 0, false, {true, false, 0},
        13, {false, false, 24, 1, 0x631a1d4d, 0x85b787a8, 0xcfe7a5be, {25, 8, 11, 16, 27, 13}, PokemonMark::UNCOMMON, 0}, false,
    },
};

class Test_OverworldRNG_FixedSpawns : public UnitTest{
public:
    Test_OverworldRNG_FixedSpawns()
        : UnitTest("PokemonSwSh::OverworldRNG - fixed spawns")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t index = 0;
        for (const SpawnExample& example : SPAWN_EXAMPLES){
            Xoroshiro128Plus rng(example.state);
            if (example.close_menu){
                advance_menu_close(rng, example.num_npcs, example.weather, example.holding_direction);
            }
            OverworldPokemon pokemon = generate_fixed_spawn(rng, example.spawn, example.luck, example.weather);
            std::string difference = compare(pokemon, example.pokemon, example.gender_is_known);
            if (!difference.empty()){
                return std::format("Example {}: the {} is wrong.", index, difference);
            }
            if (!same_state(rng.state, moved(example.state, example.advances))){
                return std::format("Example {}: it does not take {} advances.", index, example.advances);
            }
            index++;
        }
        return true;
    }
};


class Test_OverworldRNG_Seeds : public UnitTest{
public:
    Test_OverworldRNG_Seeds()
        : UnitTest("PokemonSwSh::OverworldRNG - EC, PID and IVs of a seed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Example{
            uint32_t seed;
            bool shiny;
            uint8_t perfect_ivs;
            uint32_t ec;
            uint32_t pid;
            OverworldIVs ivs;
        };
        const Example EXAMPLES[] = {
            {0x12345678, true,  0, 0x34d1c0d3, 0x6a9e6ac9, {20, 8, 19, 29, 3, 29}},
            {0x12345678, false, 3, 0x34d1c0d3, 0xc8e06ac9, {31, 29, 3, 31, 31, 29}},
            //  The PID is already a square shiny.
            {0x2000002c, true,  2, 0x429d6a87, 0x99409917, {28, 8, 31, 31, 7, 6}},
            {0x2000002c, false, 0, 0x429d6a87, 0x89409917, {6, 6, 10, 14, 18, 27}},
            //  The PID is already a star shiny.
            {0x2000802c, true,  2, 0x429dea87, 0x19411917, {31, 4, 20, 31, 6, 29}},
            {0x2000802c, false, 0, 0x429dea87, 0x09411917, {22, 22, 14, 0, 0, 11}},
        };
        const uint16_t SHINY_VALUE = 87;
        for (const Example& example : EXAMPLES){
            OverworldPokemon pokemon{};
            generate_from_seed(pokemon, example.seed, example.shiny, SHINY_VALUE, example.perfect_ivs);
            if (pokemon.ec != example.ec || pokemon.pid != example.pid || pokemon.ivs != example.ivs){
                return std::format("Seed {:08x}, shiny = {} is wrong.", example.seed, example.shiny);
            }
        }
        return true;
    }
};


class Test_OverworldRNG_MenuClose : public UnitTest{
public:
    Test_OverworldRNG_MenuClose()
        : UnitTest("PokemonSwSh::OverworldRNG - closing the menu")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Example{
            OverworldWeather weather;
            size_t num_npcs;
            bool holding_direction;
            std::vector<size_t> advances;   //  After closing the menu again and again.
        };
        const Example EXAMPLES[] = {
            {OverworldWeather::CLEAR, 3, false, {6, 11, 19, 24, 31, 37, 42}},
            {OverworldWeather::CLEAR, 0, false, {2, 4, 6, 8, 10, 12}},
            {OverworldWeather::CLEAR, 5, true, {6, 15, 21}},
            {OverworldWeather::FOG, 2, false, {5, 9, 17, 22}},
            {OverworldWeather::SANDSTORM, 2, false, {4, 7, 10, 17, 21}},
        };
        const Xoroshiro128PlusState START(0x0123456789abcdef, 0xfedcba9876543210);
        for (size_t c = 0; c < std::size(EXAMPLES); c++){
            Xoroshiro128Plus rng(START);
            for (size_t advances : EXAMPLES[c].advances){
                advance_menu_close(rng, EXAMPLES[c].num_npcs, EXAMPLES[c].weather, EXAMPLES[c].holding_direction);
                if (!same_state(rng.state, moved(START, advances))){
                    return std::format("Example {}: it is not at {} advances.", c, advances);
                }
            }
        }
        return true;
    }
};


class Test_OverworldRNG_Target : public UnitTest{
public:
    Test_OverworldRNG_Target()
        : UnitTest("PokemonSwSh::OverworldRNG - the next shiny")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t TRIALS = 40;
        size_t more_than_one = 0;
        Xoroshiro128Plus seeds(0x0f1e2d3c4b5a6978, 0x8796a5b4c3d2e1f0);
        for (size_t c = 0; c < TRIALS; c++){
            const FixedSpawnSearch search{
                {false, false, 0},
                {(uint16_t)seeds.next(), true, false},
                OverworldWeather::CLEAR, c % 6, c % 2 == 0, c % 3
            };
            const Xoroshiro128PlusState start{seeds.next(), seeds.next()};
            const auto pokemon_after = [&](size_t advances){
                Xoroshiro128Plus rng(moved(start, advances));
                advance_menu_close(rng, search.num_npcs, search.weather, search.holding_direction);
                for (size_t i = 0; i < search.extra_advances; i++){
                    rng.next();
                }
                return generate_fixed_spawn(rng, search.spawn, search.luck, search.weather);
            };

            const size_t MIN = 5;
            std::optional<FixedSpawnTarget> target = find_fixed_spawn(
                start, MIN, 100000, search,
                [](const OverworldPokemon& pokemon){ return pokemon.shiny; }
            );
            if (!target.has_value()){
                return std::format("Trial {}: no shiny.", c);
            }
            const size_t first = target->first_advances;
            const size_t last = target->last_advances;
            const size_t middle = target->middle_advances();
            if (first < MIN || middle < first || middle > last || last - middle > middle - first + 1){
                return std::format("Trial {}: {} is not in the middle of {} to {}.", c, middle, first, last);
            }
            if (first > MIN && pokemon_after(first - 1).shiny){
                return std::format("Trial {}: there is a shiny before {}.", c, first);
            }
            for (size_t advances = first; advances <= last; advances++){
                OverworldPokemon pokemon = pokemon_after(advances);
                if (!pokemon.shiny || pokemon.pid != target->pokemon.pid || pokemon.nature != target->pokemon.nature){
                    return std::format("Trial {}: {} gives another Pokemon.", c, advances);
                }
            }
            OverworldPokemon next = pokemon_after(last + 1);
            if (next.shiny && next.pid == target->pokemon.pid && next.nature == target->pokemon.nature){
                return std::format("Trial {}: {} is not the last one.", c, last);
            }
            more_than_one += last > first;
        }
        if (more_than_one == 0 || more_than_one == TRIALS){
            return std::format("{} of {} have more than one state.", more_than_one, TRIALS);
        }
        return true;
    }
};


class Test_OverworldRNG_PreviousState : public UnitTest{
public:
    Test_OverworldRNG_PreviousState()
        : UnitTest("PokemonSwSh::OverworldRNG - previous state")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Xoroshiro128Plus rng(0x0123456789abcdef, 0xfedcba9876543210);
        for (size_t c = 0; c < 1000; c++){
            Xoroshiro128PlusState before = rng.state;
            rng.next();
            if (!same_state(previous_state(rng.state), before)){
                return std::format("Wrong after {} advances.", c);
            }
        }
        return true;
    }
};


class Test_OverworldRNG_SinceBoot : public UnitTest{
public:
    Test_OverworldRNG_SinceBoot()
        : UnitTest("PokemonSwSh::OverworldRNG - state after the start of the game")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t MAX_FIRST = 2000;
        const size_t ANIMATIONS = animations_needed_since_boot(MAX_FIRST, 8);
        Xoroshiro128Plus seeds(0x0123456789abcdef, 0xfedcba9876543210);
        for (size_t first : {(size_t)0, (size_t)1, (size_t)437, (size_t)1234, MAX_FIRST}){
            Xoroshiro128PlusState state = moved({seeds.next(), XOROSHIRO_BOOT_S1}, first);
            std::vector<bool> animations = Xoroshiro128Plus(state).generate_last_bit_sequence(ANIMATIONS);

            std::vector<Xoroshiro128PlusState> found = find_states_since_boot(animations, MAX_FIRST, 100);
            if (found.size() != 1 || !same_state(found[0], moved(state, ANIMATIONS))){
                return std::format("First animation at {}: {} states found, or the wrong one.", first, found.size());
            }

            //  Too few animations: more states fit, and this one is among them.
            animations.resize(68);
            found = find_states_since_boot(animations, MAX_FIRST, 10000);
            size_t correct = 0;
            for (const Xoroshiro128PlusState& item : found){
                correct += same_state(item, moved(state, animations.size()));
            }
            if (correct != 1){
                return std::format("First animation at {}, {} of them: the state is not in the result.", first, animations.size());
            }
        }

        //  A state that is too far from the start of the game does not fit.
        std::vector<bool> animations = Xoroshiro128Plus(moved({seeds.next(), XOROSHIRO_BOOT_S1}, MAX_FIRST + 1))
            .generate_last_bit_sequence(ANIMATIONS + 10);
        if (!find_states_since_boot(animations, MAX_FIRST, 100).empty()){
            return "Found a state that is out of range.";
        }
        return true;
    }
};


class Test_OverworldRNG_ShinyValue : public UnitTest{
public:
    Test_OverworldRNG_ShinyValue()
        : UnitTest("PokemonSwSh::OverworldRNG - shiny value from a shiny")
    {}

    //  The first shiny after "advances" with this shiny value, and the state after it was made.
    static std::pair<OverworldPokemon, Xoroshiro128PlusState> next_shiny(
        const Xoroshiro128PlusState& state, const FixedSpawnSearch& search
    ){
        std::optional<FixedSpawnTarget> target = find_fixed_spawn(
            state, 0, 100000, search,
            [](const OverworldPokemon& pokemon){ return pokemon.shiny; }
        );
        if (!target.has_value()){
            return {OverworldPokemon{}, state};
        }
        Xoroshiro128Plus rng(moved(state, target->first_advances));
        advance_menu_close(rng, search.num_npcs, search.weather, search.holding_direction);
        OverworldPokemon pokemon = generate_fixed_spawn(rng, search.spawn, search.luck, search.weather);
        return {pokemon, rng.state};
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t TRIALS = 40;
        size_t matches = 0;
        Xoroshiro128Plus seeds(0xfedcba9876543210, 0x0123456789abcdef);
        for (size_t c = 0; c < TRIALS; c++){
            FixedSpawnSearch search{
                {c % 5 == 0, c % 3 == 0, (uint8_t)(c % 2 == 0 ? 0 : 3)},
                {(uint16_t)seeds.next(), c % 3 == 0, c % 4 == 0},
                OverworldWeather::OVERCAST, c, false, 0
            };
            auto [pokemon, after] = next_shiny({seeds.next(), XOROSHIRO_BOOT_S1}, search);
            if (!pokemon.shiny){
                return std::format("Trial {}: no shiny.", c);
            }
            const size_t LATER = 1000 * c + 1;
            Xoroshiro128PlusState now = moved(after, LATER);

            ObservedShiny observed{search.spawn, pokemon.male, pokemon.nature, pokemon.ability, {}};
            for (size_t i = 0; i < pokemon.ivs.size(); i++){
                observed.ivs[i] = {pokemon.ivs[i], pokemon.ivs[i]};
            }
            ShinyValueSearch result = find_shiny_values(now, observed, 1000000, 1000000);
            if (!result.reached_boot){
                return std::format("Trial {}: did not get back to the start of the game.", c);
            }
            size_t correct = 0;
            for (const ShinyValueMatch& match : result.matches){
                //  Skipping or using one more number can lead to the same Pokemon. That gives
                //  another shiny value, but always right next to the correct one.
                if (match.advances_ago <= LATER || match.advances_ago > LATER + 100){
                    return std::format("Trial {}: a match {} advances ago.", c, match.advances_ago);
                }
                correct += match.shiny_value == (search.luck.shiny_value & 0xfff0);
            }
            if (correct != 1){
                return std::format("Trial {}: {} matches, {} of them correct.", c, result.matches.size(), correct);
            }
            matches += result.matches.size();

            //  Not in the part that it may look at.
            if (!find_shiny_values(now, observed, LATER, 1000000).matches.empty()){
                return std::format("Trial {}: found it later than it was.", c);
            }

            //  One thing that is wrong, and it does not fit any more.
            observed.nature = (uint8_t)((observed.nature + 1) % 25);
            if (!find_shiny_values(now, observed, 1000000, 1000000).matches.empty()){
                return std::format("Trial {}: it also fits another nature.", c);
            }
        }
        if (matches > TRIALS * 2){
            return std::format("{} matches in {} trials are too many.", matches, TRIALS);
        }
        return true;
    }
};


class Test_OverworldRNG_Input : public UnitTest{
public:
    Test_OverworldRNG_Input()
        : UnitTest("PokemonSwSh::OverworldRNG - reading what was typed")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Values = std::vector<uint16_t>;
        if (parse_shiny_values("") != Values{}) return "Empty shiny value";
        if (parse_shiny_values(" 2816") != Values{2816}) return "One shiny value";
        if (parse_shiny_values("0, 2816,65535 ") != Values{0, 2816, 65535}) return "Three shiny values";
        for (const char* text : {"65536", "99999999999999999999", "0x10", "-1", "12.5"}){
            if (parse_shiny_values(text).has_value()) return std::format("Not a shiny value: {}", text);
        }
        if (shiny_values_to_string({0, 2816}) != "0, 2816") return "Shiny values to text";

        auto ivs = parse_ivs("31/4/ 20-22 /x/0/29");
        if (!ivs.has_value()) return "IVs";
        const uint8_t EXPECTED[6][2] = {{31, 31}, {4, 4}, {20, 22}, {99, 99}, {0, 0}, {29, 29}};
        for (size_t c = 0; c < 6; c++){
            ObservedShiny::Range range = ivs.value()[c].value_or(ObservedShiny::Range{99, 99});
            if (range.min != EXPECTED[c][0] || range.max != EXPECTED[c][1]){
                return std::format("IV {}", c);
            }
        }
        for (const char* text : {
            "", "31", "31/4/20/31/6", "31/4/20/31/6/29/1", "32/4/20/31/6/29", "31/4/22-20/31/6/29",
            "31/4//31/6/29", "31/4/a/31/6/29", "31/4/20-/31/6/29", "31/4/20/31/6/",
        }){
            if (parse_ivs(text).has_value()) return std::format("Not IVs: {}", text);
        }

        //  0x12345678 = 305419896: Trainer ID 419896, Secret ID 0305.
        if (shiny_value_from_ids(419896, 305) != (0x1234 ^ 0x5678)) return "IDs";
        if (shiny_value_from_ids(967295, 4294) != 0) return "The highest IDs";
        if (shiny_value_from_ids(967296, 4294).has_value()) return "IDs that are too high";
        if (shiny_value_from_ids(1000000, 0).has_value()) return "A Trainer ID of 7 digits";
        return true;
    }
};




//  AIPlaysAll: the filters of Overworld Shiny RNG, against the Pokemon that the generator makes.
class Test_OverworldRNG_Filters : public UnitTest{
public:
    Test_OverworldRNG_Filters()
        : UnitTest("PokemonSwSh::OverworldRNG - filters and how far a target is")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        struct Case{
            const char* name;
            FixedSpawn spawn;
            bool mark_charm;
            OverworldWeather weather;
            OverworldTargetFilter filter;
        };
        OverworldTargetFilter adamant;
        adamant.shiny = false;
        adamant.natures = 1u << 3;
        OverworldTargetFilter hp_31 = adamant;
        hp_31.natures = (1u << 25) - 1;
        hp_31.ivs[0] = {31, 31};
        OverworldTargetFilter good = hp_31;
        good.ivs = {{{26, 31}, {0, 31}, {16, 25}, {0, 31}, {0, 0}, {30, 31}}};
        OverworldTargetFilter any_mark = hp_31;
        any_mark.ivs = OverworldTargetFilter().ivs;
        any_mark.mark = OverworldMarkFilter::ANY_MARK;
        OverworldTargetFilter rare = any_mark;
        rare.mark = OverworldMarkFilter::RARE_MARK;
        OverworldTargetFilter personality = any_mark;
        personality.mark = OverworldMarkFilter::PERSONALITY_MARK;
        OverworldTargetFilter weather = any_mark;
        weather.mark = OverworldMarkFilter::WEATHER_MARK;
        OverworldTargetFilter time = any_mark;
        time.mark = OverworldMarkFilter::TIME_MARK;
        const Case CASES[] = {
            {"Adamant",                 {false, false, 0}, false, OverworldWeather::CLEAR,    adamant},
            {"HP 31",                   {false, false, 0}, false, OverworldWeather::CLEAR,    hp_31},
            {"HP 31, 3 guaranteed",     {false, false, 3}, false, OverworldWeather::CLEAR,    hp_31},
            {"Judge, 3 guaranteed",     {false, false, 3}, false, OverworldWeather::CLEAR,    good},
            {"Any mark",                {false, false, 0}, false, OverworldWeather::CLEAR,    any_mark},
            {"Any mark, charm",         {false, false, 0}, true,  OverworldWeather::OVERCAST, any_mark},
            {"Rare mark, charm",        {false, false, 0}, true,  OverworldWeather::CLEAR,    rare},
            {"Personality mark",        {false, false, 0}, false, OverworldWeather::CLEAR,    personality},
            {"Weather mark, clear",     {false, false, 0}, true,  OverworldWeather::CLEAR,    weather},
            {"Weather mark, snow",      {false, false, 0}, true,  OverworldWeather::SNOW,     weather},
            {"Time mark, sandstorm",    {false, false, 0}, false, OverworldWeather::SANDSTORM, time},
        };
        const size_t ADVANCES = (size_t)1 << 20;
        for (const Case& item : CASES){
            const TrainerLuck luck{12345, false, item.mark_charm};
            Xoroshiro128Plus current(0x0123456789abcdef, XOROSHIRO_BOOT_S1);
            size_t matches = 0;
            for (size_t c = 0; c < ADVANCES; c++){
                Xoroshiro128Plus rng(current);
                if (target_filter_match(item.filter, generate_fixed_spawn(rng, item.spawn, luck, item.weather))){
                    matches++;
                }
                current.next();
            }
            const double chance = target_filter_chance(item.filter, item.spawn, luck, item.weather);
            const double expected = chance * (double)ADVANCES;
            //  Advances in a row are not independent: a wide margin.
            const double margin = 8 * std::sqrt(expected + 1) + 2;
            logger.log(std::format("{}: {} matches, {:.1f} expected.", item.name, matches, expected));
            if (std::abs((double)matches - expected) > margin){
                return std::format("{}: {} matches, {:.1f} expected.", item.name, matches, expected);
            }
        }

        OverworldTargetFilter six = OverworldTargetFilter();
        six.shiny = false;
        for (ObservedShiny::Range& range : six.ivs){
            range = {31, 31};
        }
        if (target_filter_chance(six, {false, false, 0}, {0, false, false}, OverworldWeather::CLEAR) != 0){
            return "Six IVs of 31 without guaranteed IVs";
        }
        const double six_of_ditto = target_filter_chance(six, {false, false, 3}, {0, false, false}, OverworldWeather::CLEAR);
        if (std::abs(six_of_ditto * 32768 - 1) > 1e-9) return "Six IVs of 31 with 3 guaranteed";

        //  A shiny is needed.
        OverworldPokemon pokemon{};
        pokemon.nature = 3;
        if (target_filter_match(OverworldTargetFilter(), pokemon)) return "Not shiny";
        pokemon.shiny = true;
        if (!target_filter_match(OverworldTargetFilter(), pokemon)) return "Shiny";

        //  How often another Pokemon and another shiny start. Consecutive advances often give the
        //  same Pokemon, and with the Shiny Charm the same shiny about 3 times in a row.
        for (bool charm : {false, true}){
            const FixedSpawnSearch search{{false, false, 0}, {12345, charm, false}, OverworldWeather::CLEAR, 0, false, 0};
            const auto start = std::chrono::steady_clock::now();
            const FixedSpawnRates rates = measure_fixed_spawn_rates(search, (size_t)1 << 21);
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            logger.log(std::format(
                "Shiny Charm {}: a new Pokemon every {:.2f} advances, a new shiny every {:.0f}; 2^21 advances in {:.2f} s.",
                charm, 1 / rates.pokemon, 1 / rates.shiny, seconds
            ));
            if (rates.pokemon < 0.55 || rates.pokemon > 0.7) return "Rate of Pokemon";
            const double shiny = 1 / rates.shiny;
            if (charm ? (shiny < 3600 || shiny > 4700) : (shiny < 4700 || shiny > 6200)) return "Rate of shinies";
        }

        //  The fastest Max Advances. Restarting is cheaper than advancing far: with 1,875 advances
        //  per attempt, a target 60,000 away on average takes about 15,700 in all.
        double total = 0;
        const size_t best = best_max_advances(60000, 1875, 1e9, total);
        logger.log(std::format("60,000 on average, 1,875 per attempt: Max Advances {}, {:.0f} in all.", best, total));
        if (best < 10000 || best > 25000 || total < 14000 || total > 18000) return "Best Max Advances";
        for (double value : {1000., 5000., 20000., 60000., 200000.}){
            if (total_advances_to_target(60000, 1875, value) < total - 1) return "Not the best";
        }
        //  Without restarts it is the average itself.
        if (std::abs(total_advances_to_target(60000, 0, 1e12) - 60000) > 1) return "No restarts";
        for (double average : {52000., 65000., 4300. * 32768}){
            best_max_advances(average, 1875, 60000, total);
            logger.log(std::format("{:.0f} on average, at most 60,000: {:.0f} in all.", average, total));
        }
        if (std::abs(chance_within_advances(1000, 1000) - (1 - std::exp(-1.0))) > 1e-9) return "Chance within";
        if (!std::isinf(average_advances_to_target({0.6, 0.0002}, true, 0))) return "Never";
        return true;
    }
};


}

void add_tests_OverworldRNG(UnitTestDatabase& database){
    database.add<Test_OverworldRNG_FixedSpawns>();
    database.add<Test_OverworldRNG_Seeds>();
    database.add<Test_OverworldRNG_MenuClose>();
    database.add<Test_OverworldRNG_Target>();
    database.add<Test_OverworldRNG_PreviousState>();
    database.add<Test_OverworldRNG_SinceBoot>();
    database.add<Test_OverworldRNG_ShinyValue>();
    database.add<Test_OverworldRNG_Input>();
    database.add<Test_OverworldRNG_Filters>();
}


}
}
}
