/*  AIPlaysAll Own Devices: what this installation uses
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The table "Device Aliases" of the Global Settings listed everything that is
 *  plugged into the PC, in every installation: the one that plays on a phone
 *  showed the boards and the capture cards of the others too (MajorLOL, 22
 *  December 2026). It now lists what this installation uses.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_OwnDevices_H
#define PokemonAutomation_AIPlaysAll_OwnDevices_H

#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  As the device lists of the program name them.
struct OwnDevices{
    std::vector<std::string> boards;    //  "COM4"
    std::vector<std::string> cards;     //  QCameraDevice::id()
    std::vector<std::string> sounds;    //  QAudioDevice::id()
};

//  What this installation has open now, and further:
//    - The board that it used last. When it never used one: the board that it
//      would take, unless that is the board of another installation.
//    - The port of the phone, when it is the one that uses the phone.
//    - The capture card of its setup page. When that one is not there: the
//      card that it would take, unless another installation has it open.
//    - The sound of those cards.
//  An installation that plays on a phone has only what is open and
//  the phone. Main thread.
OwnDevices own_devices();


}
}
#endif
