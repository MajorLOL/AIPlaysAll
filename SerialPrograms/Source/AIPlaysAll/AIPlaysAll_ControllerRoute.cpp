/*  AIPlaysAll: how the presses reach the console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Controllers/Controller.h"
#include "Controllers/ControllerTypes.h"
#include "Controllers/StandardHid/StandardHid_Keyboard_PABotBase2.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_Controller.h"
#include "NintendoSwitch/Controllers/SysbotBase/SysbotBase3_ProController.h"
#include "AIPlaysAll_ControllerRoute.h"
#include "AIPlaysAll_SwitchPiController.h"
#include "AIPlaysAll_VirtualPad.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


std::string controller_route(AbstractController& controller){
    //  A board: every pad of it, and the keyboard for an iPhone.
    if (dynamic_cast<NintendoSwitch::PABotBase2_Controller*>(&controller) != nullptr ||
        dynamic_cast<StandardHid::PABotBase2_Keyboard*>(&controller) != nullptr
    ){
        switch (controller.performance_class()){
        case ControllerPerformanceClass::SerialPABotBase_Wired:
            return "wired";
        case ControllerPerformanceClass::SerialPABotBase_Wireless:
            return "wireless";
        default:
            return std::string();
        }
    }
    if (dynamic_cast<NintendoSwitch::ProController_SysbotBase3*>(&controller) != nullptr){
        return "sys-botbase";
    }
    if (dynamic_cast<NintendoSwitch::ProController_MgbaLink*>(&controller) != nullptr){
        return "mGBA";
    }
    if (dynamic_cast<ProController_VirtualPad*>(&controller) != nullptr){
        return "virtual";
    }
    if (dynamic_cast<ProController_SwitchPi*>(&controller) != nullptr){
        return "raspberry-pi";
    }
    return std::string();
}


}
}
