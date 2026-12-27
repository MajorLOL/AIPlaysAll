/*  AIPlaysAll Turn In Place
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstddef>
#include <functional>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "AIPlaysAll_TurnInPlace.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  After a battle the game takes no buttons until the picture has faded in. A
//  turn that is lost there would put another one first, and that can be the
//  direction the player faces.
constexpr Milliseconds FADE_IN{700};

//  The screen of a battle turns black about 1.5 seconds after the turn that
//  started it.
constexpr Milliseconds BATTLE_START{2500};

}


std::array<JoystickPosition, 3> turn_in_place_order(bool leftright){
    if (leftright){
        return {JoystickPosition(+1, 0), JoystickPosition(-1, 0), JoystickPosition(0, +1)};
    }else{
        return {JoystickPosition(0, -1), JoystickPosition(0, +1), JoystickPosition(-1, 0)};
    }
}

void turn_in_place(NintendoSwitch::ProControllerContext& context, bool leftright, Milliseconds time){
    const std::array<JoystickPosition, 3> order = turn_in_place_order(leftright);
    const Milliseconds round = 3 * (TURN_HOLD + TURN_RELEASE);
    if (time >= round){
        NintendoSwitch::pbf_wait(context, FADE_IN);
    }
    for (; time >= round; time -= round){
        for (const JoystickPosition& turn : order){
            NintendoSwitch::pbf_move_left_joystick(context, turn, TURN_HOLD, TURN_RELEASE);
        }
    }
    NintendoSwitch::pbf_wait(context, BATTLE_START);
}



namespace{


bool same(const JoystickPosition& x, const JoystickPosition& y){
    return x.x == y.x && x.y == y.y;
}

//  Plays the turns by the rules of the game (pret/pokefirered,
//  field_player_avatar.c): a press in the direction the player faces is a
//  step of 16 frames, any other a turn of 8, and the game sees no press that
//  is over before that one is. "missed" tells which presses do not arrive.
//  Returns the number of steps, and leaves the direction in "facing".
size_t count_steps(
    bool leftright, JoystickPosition& facing, size_t presses,
    const std::function<bool(size_t)>& missed
){
    const double FRAMES_PER_MILLISECOND = 59.7275 / 1000;
    const double hold = FRAMES_PER_MILLISECOND * (double)TURN_HOLD.count();
    const double period = FRAMES_PER_MILLISECOND * (double)(TURN_HOLD + TURN_RELEASE).count();

    const std::array<JoystickPosition, 3> order = turn_in_place_order(leftright);
    size_t steps = 0;
    double busy_until = 0;
    for (size_t c = 0; c < presses; c++){
        const double start = period * (double)c;
        if (missed(c) || start + hold <= busy_until){
            continue;
        }
        const bool step = same(order[c % order.size()], facing);
        busy_until = (start > busy_until ? start : busy_until) + (step ? 16 : 8);
        steps += step ? 1 : 0;
        facing = order[c % order.size()];
    }
    return steps;
}


class Test_TurnInPlace : public UnitTest{
public:
    Test_TurnInPlace()
        : UnitTest("AIPlaysAll::TurnInPlace")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const size_t PRESSES = 330;     //  A minute.
        for (bool leftright : {true, false}){
            const std::string name = leftright ? "right first: " : "down first: ";
            const std::array<JoystickPosition, 3> order = turn_in_place_order(leftright);

            //  Whichever turn started the last battle, no step after it, and
            //  none when the game misses a press either.
            for (const JoystickPosition& before : turn_in_place_order(!leftright)){
                for (size_t miss = 1; miss <= PRESSES; miss++){
                    JoystickPosition facing = before;
                    const size_t steps = count_steps(leftright, facing, PRESSES, [=](size_t c){ return c == miss; });
                    if (steps != 0){
                        return name + std::to_string(steps) + " steps when press " + std::to_string(miss) + " is missed";
                    }
                }
            }

            //  The first press missed, two in a row, or a player who faces the
            //  first direction: one step, and not on and on.
            for (const JoystickPosition& before : turn_in_place_order(!leftright)){
                for (size_t miss = 0; miss <= PRESSES; miss++){
                    JoystickPosition facing = before;
                    const size_t steps = count_steps(leftright, facing, PRESSES, [=](size_t c){ return c + 1 == miss || c == miss; });
                    if (steps > 1){
                        return name + std::to_string(steps) + " steps when press " + std::to_string(miss) + " and the one before are missed";
                    }
                }
            }
            JoystickPosition facing = order[0];
            const size_t steps = count_steps(leftright, facing, PRESSES, [](size_t){ return false; });
            if (steps != 1){
                return name + std::to_string(steps) + " steps when the player faces the first direction";
            }
        }
        return true;
    }
};


}


void add_tests_TurnInPlace(UnitTestDatabase& database){
    database.add<Test_TurnInPlace>();
}



}
}
