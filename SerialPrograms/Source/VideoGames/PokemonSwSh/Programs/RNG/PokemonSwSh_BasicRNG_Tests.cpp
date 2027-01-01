/*  Basic RNG manipulation Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonSwSh_BasicRNG.h"
#include "PokemonSwSh_CramomaticRNG.h"
#include "PokemonSwSh_BasicRNG_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace{


Xoroshiro128PlusState state_after(Xoroshiro128PlusState state, size_t advances){
    Xoroshiro128Plus rng(state);
    for (size_t c = 0; c < advances; c++){
        rng.next();
    }
    return rng.state;
}

Xoroshiro128PlusState random_state(Xoroshiro128Plus& seeds){
    uint64_t s0 = seeds.next();
    uint64_t s1 = seeds.next();
    return Xoroshiro128PlusState(s0, s1);
}

bool same(const Xoroshiro128PlusState& a, const Xoroshiro128PlusState& b){
    return a.s0 == b.s0 && a.s1 == b.s1;
}

//  The game's RNG is at "current". Its animations are matched against the states from
//  "first" to "first" + "range".
AnimationMatch match_state(
    Xoroshiro128PlusState first, size_t range,
    Xoroshiro128Plus& current, size_t confirmations
){
    std::vector<bool> sequence = Xoroshiro128Plus(first).generate_last_bit_sequence(range + 1 + 128 + confirmations);
    return match_animations(sequence, range + 1, confirmations, [&]{
        return (current.next() & 1) != 0;
    });
}


class Test_MatchAnimationsInRange : public UnitTest{
public:
    Test_MatchAnimationsInRange()
        : UnitTest("PokemonSwSh::BasicRNG - state inside the range")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Xoroshiro128Plus seeds(0x0123456789abcdef, 0xfedcba9876543210);
        for (size_t range : {(size_t)0, (size_t)1, (size_t)2, (size_t)100, (size_t)300, (size_t)10000, (size_t)50000}){
            for (size_t advances : {(size_t)0, (size_t)1, range / 2, range - range / 100, range}){
                if (advances > range){
                    continue;
                }
                for (size_t confirmations : {(size_t)0, DEFAULT_CONFIRMATIONS}){
                    Xoroshiro128PlusState first = random_state(seeds);
                    Xoroshiro128Plus current(state_after(first, advances));
                    AnimationMatch match = match_state(first, range, current, confirmations);
                    if (!match.found || match.start != advances){
                        return std::format(
                            "Range {}, state at {}, {} confirmations: found = {} at {}",
                            range, advances, confirmations, match.found, match.start
                        );
                    }
                    if (!same(current.state, state_after(first, match.start + match.animations))){
                        return "The state after the animations is wrong.";
                    }
                }
            }
        }
        return true;
    }
};


class Test_MatchAnimationsOutOfRange : public UnitTest{
public:
    Test_MatchAnimationsOutOfRange()
        : UnitTest("PokemonSwSh::BasicRNG - state outside the range")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t TRIALS = 2000;
        Xoroshiro128Plus seeds(0x0123456789abcdef, 0xfedcba9876543210);
        size_t false_matches = 0;
        for (size_t c = 0; c < TRIALS; c++){
            Xoroshiro128PlusState first = random_state(seeds);
            Xoroshiro128Plus current(state_after(first, 301));
            false_matches += match_state(first, 300, current, DEFAULT_CONFIRMATIONS).found;
        }
        //  Around 2%. It is 70% without confirmations.
        if (false_matches > TRIALS / 25){
            return std::format("{} of {} were matched.", false_matches, TRIALS);
        }

        //  The state 0/0 never changes, so nothing can tell its places apart.
        Xoroshiro128Plus zero(0, 0);
        if (match_state(zero.state, 300, zero, DEFAULT_CONFIRMATIONS).found){
            return "The state 0/0 was matched.";
        }
        return true;
    }
};


//  A game that loses clicks, and a target of which "needed_advances" only knows how it looks.
class Test_AdvanceToTarget : public UnitTest{
public:
    Test_AdvanceToTarget()
        : UnitTest("PokemonSwSh::BasicRNG - lost clicks on the way to a target")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t TRIALS = 20;
        Xoroshiro128Plus seeds(0x0123456789abcdef, 0xfedcba9876543210);
        //  One of "rarity" states is a target, and one of "lost" checked clicks is lost (0: none).
        for (size_t rarity : {(size_t)10, (size_t)100, (size_t)1000, (size_t)4000}){
            for (size_t lost : {(size_t)0, (size_t)200, (size_t)10, (size_t)3}){
                for (size_t trial = 0; trial < TRIALS; trial++){
                    Xoroshiro128Plus game(random_state(seeds));
                    Xoroshiro128Plus rng = game;
                    size_t unchecked = 0;
                    bool last_checked = true;
                    std::string error;
                    const auto is_target = [&](Xoroshiro128PlusState state){
                        return Xoroshiro128Plus(state).nextInt(rarity) == 0;
                    };
                    advance_to_target(
                        rng,
                        [&](Xoroshiro128PlusState state){
                            Xoroshiro128Plus search(state);
                            size_t advances = 0;
                            while (!is_target(search.state)){
                                search.next();
                                advances++;
                            }
                            return advances;
                        },
                        [&](size_t advances, bool checked){
                            last_checked = checked;
                            unchecked += checked ? 0 : advances;
                            for (size_t c = 0; c < advances; c++){
                                if (!checked || lost == 0 || seeds.nextInt(lost) != 0){
                                    game.next();
                                }
                            }
                        },
                        [&](Xoroshiro128PlusState before, size_t min_advances, size_t max_advances){
                            const AnimationMatch match = match_state(
                                state_after(before, min_advances), max_advances - min_advances, game, DEFAULT_CONFIRMATIONS
                            );
                            if (!match.found){
                                error = std::format("1 of {}, 1 of {} lost: the state was not found again.", rarity, lost);
                                return game.state;
                            }
                            return state_after(before, min_advances + match.start + match.animations);
                        }
                    );
                    if (!error.empty()){
                        return error;
                    }
                    if (!same(rng.state, game.state) || !is_target(game.state)){
                        return std::format("1 of {}, 1 of {} lost: the game is not at the target.", rarity, lost);
                    }
                    if (last_checked || unchecked > MAX_UNCHECKED_ADVANCES){
                        return std::format("{} advances were not checked.", unchecked);
                    }
                }
            }
        }
        return true;
    }
};


class Test_PossibleNpcCounts : public UnitTest{
public:
    Test_PossibleNpcCounts()
        : UnitTest("PokemonSwSh::BasicRNG - NPC counts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const size_t TRIALS = 200;
        const size_t ANIMATIONS = 9;
        Xoroshiro128Plus seeds(0x0123456789abcdef, 0xfedcba9876543210);
        for (uint8_t max_npcs : {(uint8_t)0, (uint8_t)8, (uint8_t)255}){
            for (uint8_t npcs : {(uint8_t)0, (uint8_t)3, (uint8_t)8, (uint8_t)10, (uint8_t)255}){
                size_t ambiguous = 0;
                size_t none = 0;
                for (size_t c = 0; c < TRIALS; c++){
                    Xoroshiro128PlusState before = random_state(seeds);
                    Xoroshiro128PlusState after = state_after(predict_state_after_menu_close(before, npcs), ANIMATIONS);
                    std::vector<uint8_t> counts = possible_npc_counts(before, after, ANIMATIONS, max_npcs);
                    if (npcs <= max_npcs && std::find(counts.begin(), counts.end(), npcs) == counts.end()){
                        return std::format("{} NPCs with a maximum of {}: not in the result.", npcs, max_npcs);
                    }
                    ambiguous += counts.size() > 1;
                    none += counts.empty();
                }
                if (npcs <= max_npcs && ambiguous > TRIALS / 4){
                    return std::format("{} NPCs with a maximum of {}: ambiguous {} times.", npcs, max_npcs, ambiguous);
                }
                if (npcs > max_npcs && none < TRIALS * 9 / 10){
                    return std::format("{} NPCs with a maximum of {}: only {} times no result.", npcs, max_npcs, none);
                }
            }
        }
        return true;
    }
};


class Test_CountNpcs : public UnitTest{
public:
    Test_CountNpcs()
        : UnitTest("PokemonSwSh::BasicRNG - counting the NPCs")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        const uint8_t MAX_NPCS = 40;
        const size_t MAX_CHECKS = 5;
        const size_t NEEDED = 2;
        const size_t TRIALS = 20;
        Xoroshiro128Plus seeds(0x0123456789abcdef, 0xfedcba9876543210);
        size_t not_counted = 0;
        size_t checks = 0;
        for (uint8_t npcs = 0; npcs <= MAX_NPCS; npcs++){
            for (size_t c = 0; c < TRIALS; c++){
                Xoroshiro128Plus rng(random_state(seeds));
                Xoroshiro128PlusState last = rng.get_state();
                bool wrong_start = false;
                const NpcCount count = count_npcs(
                    logger, rng, MAX_NPCS, MAX_CHECKS, NEEDED,
                    [&](Xoroshiro128PlusState state){
                        wrong_start |= !same(state, last);
                        const uint64_t animations = 9 + seeds.next() % 8;
                        last = state_after(predict_state_after_menu_close(state, npcs), (size_t)animations);
                        return std::pair<Xoroshiro128PlusState, uint64_t>(last, animations);
                    }
                );
                if (wrong_start || !same(rng.get_state(), last)){
                    return "The state is not the one of the last check.";
                }
                if (count.unexplained != 0){
                    return std::format("{} NPCs: {} checks fitted no number.", npcs, count.unexplained);
                }
                checks += count.checks;
                if (!count.npcs){
                    not_counted++;
                }else if (*count.npcs != npcs){
                    return std::format("{} NPCs were counted as {}.", npcs, *count.npcs);
                }
            }
        }
        const size_t games = TRIALS * (MAX_NPCS + (size_t)1);
        if (not_counted > games / 100 || checks > games * 5 / 2){
            return std::format("{} games: {} were not counted, {} checks.", games, not_counted, checks);
        }

        //  A game that uses the RNG for something else too.
        Xoroshiro128Plus rng(random_state(seeds));
        const NpcCount count = count_npcs(
            logger, rng, MAX_NPCS, MAX_CHECKS, NEEDED,
            [&](Xoroshiro128PlusState state){
                return std::pair<Xoroshiro128PlusState, uint64_t>(state_after(state, 290), 9);
            }
        );
        if (count.npcs || count.checks != MAX_CHECKS || count.unexplained != MAX_CHECKS){
            return "NPCs were counted in a game that does not fit.";
        }
        return true;
    }
};


class Test_CramomaticBalls : public UnitTest{
public:
    Test_CramomaticBalls()
        : UnitTest("PokemonSwSh::CramomaticRNG - balls")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const CramomaticBallType TYPES[] = {
            CramomaticBallType::Poke, CramomaticBallType::Great, CramomaticBallType::Shop1, CramomaticBallType::Shop2,
            CramomaticBallType::Apricorn, CramomaticBallType::Safari, CramomaticBallType::Sport
        };
        const std::pair<std::string, CramomaticBallType> BALLS[] = {
            {"poke-ball", CramomaticBallType::Poke},
            {"great-ball", CramomaticBallType::Great},
            {"premier-ball", CramomaticBallType::Shop1},
            {"luxury-ball", CramomaticBallType::Shop2},
            {"love-ball", CramomaticBallType::Apricorn},
            {"safari-ball", CramomaticBallType::Safari},
            {"sport-ball", CramomaticBallType::Sport},
        };
        for (const auto& ball : BALLS){
            for (CramomaticBallType type : TYPES){
                if (is_ball_of_type(type, ball.first) != (type == ball.second)){
                    return ball.first + " is not taken for the right kind of ball.";
                }
            }
        }
        return true;
    }
};


}

void add_tests_BasicRNG(UnitTestDatabase& database){
    database.add<Test_MatchAnimationsInRange>();
    database.add<Test_MatchAnimationsOutOfRange>();
    database.add<Test_AdvanceToTarget>();
    database.add<Test_PossibleNpcCounts>();
    database.add<Test_CountNpcs>();
    database.add<Test_CramomaticBalls>();
}


}
}
}
