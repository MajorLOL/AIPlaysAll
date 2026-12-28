/*  AIPlaysAll Pokemon Showdown: thinking ahead
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Tries what both can do, thousands of times, in the battle of Showdown_Battle, and
 *  looks at who stands better after it (Judge). What does well is tried more often: a
 *  Monte Carlo tree search in which both choose at the same time, each for itself, and
 *  the luck is drawn anew every time.
 *
 *  What the opponent has is not known. So it does this for several teams that it could
 *  have (the "worlds"), and adds up what comes out of them.
 *
 *  No Qt in this file.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Search_H
#define PokemonAutomation_AIPlaysAll_Showdown_Search_H

#include <atomic>
#include <vector>
#include "Showdown_Battle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


//  Who stands better?
class Judge{
public:
    //  What it looks at: for each the number of side 0 minus that of side 1.
    enum Feature : size_t{
        ALIVE, HP, HP_LOW, ITEM,
        BURN, PARALYSIS, SLEEP, FROZEN, POISON, TOXIC,
        BOOST_ATK, BOOST_DEF, BOOST_SPA, BOOST_SPD, BOOST_SPE, BOOST_AIM,
        SUBSTITUTE, SEEDED, CONFUSED, HINDERED, RECHARGE, PERISH, YAWN,
        ROCKS, SPIKES, TOXIC_SPIKES, WEB, SCREENS, TAILWIND, WISH,
        SPECIAL_LEFT, DYNAMAXED,
        HITS, KNOCKS_OUT, KNOCKS_OUT_FIRST, FASTER,
        DUELS, ANSWERS,
        COUNT,
    };

    //  Looks at how every Pokemon does against every other one first.
    //  "other": other weights than usual (for the tests).
    Judge(Battle& battle, const State& state, const float* other = nullptr);

    void look(Battle& battle, State& state, float out[COUNT]) const;
    //  The chance that side 0 wins, 0 to 1.
    double worth(Battle& battle, State& state) const;

    //  How much each counts: for the generation of the battle.
    const float* weights;
    static const float* weights_of(int gen);

private:
    //  The part of its HP that "j" of the other side loses a turn by the best move of "i".
    float m_share[2][6][6] = {};
    bool m_faster[6][6] = {};       //  Slot i of side 0 than slot j of side 1.
};


struct SearchSettings{
    double seconds = 3;
    size_t iterations = 0;          //  For the tests: this many a world, whatever the time.
    size_t threads = 1;
    uint64_t seed = 1;
    double explore = 0.14;           //  Found by playing against itself.
    const float* weights = nullptr; //  For the tests: others than usual.
};

struct Tried{
    uint8_t choice = PASS;
    double share = 0;               //  Of the tries: 0 to 1
    double worth = 0;               //  The chance to win after it, 0 to 1.
};
struct SearchResult{
    std::vector<Tried> tried;       //  The best first.
    size_t iterations = 0;
    size_t nodes = 0;
};

//  "worlds": the same battle, with different teams of the opponent. "options": what "side"
//  can choose (empty: what the battle says).
SearchResult search(
    const Dex& dex, const std::vector<State>& worlds, int side, const std::vector<uint8_t>& options,
    const SearchSettings& settings, const std::atomic<bool>* stop = nullptr
);



}
}
}
#endif
