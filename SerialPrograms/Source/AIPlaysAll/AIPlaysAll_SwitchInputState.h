/*  AIPlaysAll Switch Input State
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A Switch controller state as input, sent on as it is. Since Pokemon
 *  Automation's gamepad mapping (#2097), a gamepad's input carries the
 *  buttons of the gamepad, and the Pro Controller or Joy-Con maps them with
 *  the table in the settings. Co-op (AIPlaysAll_RemotePlay.h) sends Switch
 *  presses already: what the friend's browser pressed, or the board pressing
 *  its way to Change Grip/Order. Those must reach the board unchanged (HOME
 *  stays HOME, whatever the table says), and without a second mapping in
 *  between: this state goes straight to the controller, as the gamepad's did
 *  before #2097.
 *
 *  No Qt here: the controllers are in the GUI-free core (CoreLib).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchInputState_H
#define PokemonAutomation_AIPlaysAll_SwitchInputState_H

#include "ControllerInput/ControllerInput.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


class SwitchInputState final : public ControllerInputState{
public:
    SwitchInputState()
        : ControllerInputState(ControllerInputType::NintendoSwitch_State)
    {}
    explicit SwitchInputState(const NintendoSwitch::ProControllerState& state)
        : ControllerInputState(ControllerInputType::NintendoSwitch_State)
        , controller_state(state)
    {}

    virtual void clear() override{
        controller_state.clear();
    }
    virtual bool is_neutral() const override{
        return controller_state.is_neutral();
    }
    virtual bool operator==(const ControllerInputState& state) const override{
        const SwitchInputState* other = dynamic_cast<const SwitchInputState*>(&state);
        return other != nullptr && controller_state == other->controller_state;
    }

    NintendoSwitch::ProControllerState controller_state;
};


}
}
#endif
