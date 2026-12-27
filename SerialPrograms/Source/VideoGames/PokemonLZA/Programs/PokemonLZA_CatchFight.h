/*  PokemonLZA - Catch Fight
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  A fight against one strong wild Pokemon that can be caught once it is down,
 *  such as Xerneas, Yveltal, Zygarde and Diancie.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_CatchFight_H
#define PokemonAutomation_PokemonLZA_CatchFight_H

#include <functional>
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonLZA_BallThrow.h"

namespace PokemonAutomation{
    class ProgramEnvironment;
namespace NintendoSwitch{

class ConsoleHandle;

namespace PokemonLZA{

class BattleAIOption;


enum class FightScreen{
    BATTLE,
    OVERWORLD,
    //  Neither showed in time.
    NOTHING,
};

//  What the fight needs of the game, for the tests to play it too.
struct CatchFightHooks{
    //  Through the talks and scenes before it.
    std::function<bool()> wait_for_battle;

    //  Through what the battle shows in between.
    std::function<FightScreen()> look;

    //  One attack. False with nothing to lock on to: the wild Pokemon is down,
    //  or out of sight.
    std::function<bool()> attack;

    std::function<void()> throw_ball;

    //  Through the talks after a catch.
    std::function<FightScreen()> look_after_ball;

    std::function<void()> wait_a_moment;
    std::function<bool()> time_is_up;
};

enum class FightEnd{
    //  The battle ended after a ball. Whether it was a catch is for the box to say.
    AFTER_BALL,
    //  The battle ended with no ball in the air: the player lost, or it left.
    LOST,
    NEVER_BEGAN,
    STUCK,
    TIME_UP,
};
const char* to_string(FightEnd end);

//  Attacks while there is something to lock on to, and throws a ball after
//  `misses_before_ball` attacks in a row without.
FightEnd fight_and_catch(const CatchFightHooks& hooks, size_t misses_before_ball);

FightEnd fight_and_catch(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const BallThrowOptions& ball,
    size_t misses_before_ball, Milliseconds time_limit
);



}
}
}
#endif
