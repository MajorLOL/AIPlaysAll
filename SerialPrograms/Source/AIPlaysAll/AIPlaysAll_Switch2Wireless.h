/*  AIPlaysAll Switch 2 Wireless: an ESP32-S3 as a wireless Pro Controller 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The boards run Pokemon Automation's firmware, which plays a Switch 2 over a
 *  cable, or as a controller of the first Switch. This puts another firmware on
 *  an ESP32-S3: one of AIPlaysAll's own (the folder Switch2Wireless of the
 *  repository), with which the board is a Pro Controller 2 over Bluetooth LE.
 *  It then needs no cable to the console, and it wakes the console as a real
 *  one does.
 *
 *  To the program it is a board like the others, with the controller "NS2:
 *  Wireless Pro Controller": every program for a Pro Controller can use it. So
 *  there is nothing else here than this one step.
 *
 *  The same step gives the controller its colors, as the console shows them. The
 *  board keeps them, so they can also be changed without the firmware.
 *
 *  Bluetooth and pairing are the work of espp (https://github.com/esp-cpp/espp),
 *  whose authors tried them with a real Switch 2.
 *
 *  Experimental: the firmware was built and its part between the computer and
 *  the radio is tested here (add_tests_Switch2Wireless()). It was not tried on
 *  a board or a console yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Switch2Wireless_H
#define PokemonAutomation_AIPlaysAll_Switch2Wireless_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ColorOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ComputerPrograms/ComputerProgram.h"

namespace PokemonAutomation{
namespace PABotBase2{
    class DeviceHandle;
}
namespace AIPlaysAll{
namespace Switch2Wireless{
    struct Design;
}


//  Gives the board its colors, and reads them back. False: it did not take
//  them. Nothing is sent to another firmware, or to one of before the colors.
bool put_design_on_board(PABotBase2::DeviceHandle& device, const Switch2Wireless::Design& design);

void add_tests_Switch2Wireless(UnitTestDatabase& database);


class Switch2Wireless_Descriptor : public ComputerProgramDescriptor{
public:
    Switch2Wireless_Descriptor();
};

class Switch2WirelessBoard : public ComputerProgramInstance{
public:
    using Descriptor = Switch2Wireless_Descriptor;
    Switch2WirelessBoard();

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    StaticTextOption HOW_TO;
    StringOption PORT;
    BooleanCheckBoxOption ONLY_COLORS;
    StaticTextOption COLORS;
    ColorOption BODY;
    ColorOption BUTTONS;
    ColorOption ACCENT;
    ColorOption GRIPS;
};


}
}
#endif
