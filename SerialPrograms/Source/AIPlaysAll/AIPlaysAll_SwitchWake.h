/*  AIPlaysAll Switch Wake: wake a sleeping Switch 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A Switch 2 that sleeps does not listen to its USB ports, nor to a
 *  controller of the first Switch: only a controller of its own can wake it,
 *  with a small Bluetooth LE message. The boards run Pokemon Automation's
 *  firmware, which does not send that. So this needs a second ESP32 or
 *  ESP32-S3 with a small firmware of AIPlaysAll's own (the folder SwitchWake
 *  of the repository, where the messages between the two are described):
 *
 *    1. Install: puts that firmware on the board.
 *    2. Learn: the board listens while HOME is pressed on a controller that
 *       belongs to the console, and keeps what it hears. Since the second
 *       firmware (24 December 2026) every button will do.
 *    3. Wake: the board sends what HOME sends, for 2 seconds, three times.
 *
 *  The program is in the list "Nintendo Switch". It needs no controller and
 *  no picture: a sleeping console has neither.
 *
 *  The idea is that of switch-bcon (https://github.com/Moi-poke/Switch-bcon)
 *  and of switch2-wake-up (https://github.com/tv/switch2-wake-up); no code of
 *  them is in here.
 *
 *  Experimental: the firmware was built, and nothing of this was tried on a
 *  board or a console yet.
 *
 *  The messages are tested (add_tests_SwitchWake()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchWake_H
#define PokemonAutomation_AIPlaysAll_SwitchWake_H

#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ComputerPrograms/ComputerProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A line from the board.
struct SwitchWakeAnswer{
    //  The first word: "switch-wake", "listening", "seen", "learned",
    //  "nothing", "sending", "sent", "empty", "forgotten" or "error". Empty:
    //  the line is not from this firmware.
    std::string word;
    //  "switch-wake": the chip, "esp32s3".
    std::string chip;
    //  The address of the controller, when there is one.
    std::string address;
    //  "error": what went wrong.
    std::string error;
};
SwitchWakeAnswer parse_switch_wake(const std::string& line);

void add_tests_SwitchWake(UnitTestDatabase& database);


class SwitchWake_Descriptor : public ComputerProgramDescriptor{
public:
    SwitchWake_Descriptor();
};

class SwitchWake : public ComputerProgramInstance{
public:
    using Descriptor = SwitchWake_Descriptor;
    SwitchWake();

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    enum class Task{
        WAKE,
        LEARN,
        INSTALL_ESP32,
        INSTALL_ESP32S3,
    };

    void install(ProgramEnvironment& env, CancellableScope& scope, const std::string& chip);

    StaticTextOption HOW_TO;
    EnumDropdownOption<Task> TASK;
    StringOption PORT;
};


}
}
#endif
