/*  Lottery
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the lottery of Lilycove's Department Store gives for the Trainer IDs that the player has, and in Emerald at which
 *  moment to load the save for a prize. Only calculates: PokemonRSE_LotteryCore.h.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_Lottery_H
#define PokemonAutomation_PokemonRSE_Lottery_H

#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "ComputerPrograms/ComputerProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class Lottery_Descriptor : public ComputerProgramDescriptor{
public:
    Lottery_Descriptor();
};

class Lottery : public ComputerProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = Lottery_Descriptor;
    ~Lottery();
    Lottery();

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override;

private:
    virtual void on_config_value_changed(void* object) override;

    enum class Game{
        EMERALD,
        RUBY_SAPPHIRE,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<Game> GAME;
    StringOption TRAINER_IDS;
    StringOption NUMBER;
    StringOption SECRET_ID;
    EnumDropdownOption<int> PRIZE;
    SimpleIntegerOption<uint16_t> DAYS;
    SimpleIntegerOption<uint16_t> FIRST_SECONDS;
    SimpleIntegerOption<uint16_t> LAST_MINUTES;
    FloatingPointOption PRESSED_AT;
    SimpleIntegerOption<int32_t> CORRECTION;
    TextEditOption RESULT;

    //  The corrections that fit the numbers so far, when more than one does.
    std::vector<int32_t> m_corrections;
};


}
}
}
#endif
