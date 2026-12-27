/*  Typewriter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_Typewriter_H
#define PokemonAutomation_NintendoSwitch_Typewriter_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "Controllers/StandardHid/StandardHid_Keyboard.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_CodeEntrySettingsOption.h"
#include "NintendoSwitch_TypewriterJapanese.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace Typewriter{


class Typewriter_Descriptor : public SingleSwitchProgramDescriptor{
public:
    Typewriter_Descriptor();
};


class Typewriter : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = Typewriter_Descriptor;
    ~Typewriter();
    Typewriter();

    virtual void program(SingleSwitchProgramEnvironment& env, CancellableScope& scope) override;

private:
    virtual void on_config_value_changed(void* object) override;

    std::vector<std::vector<KeyboardKey>> to_key_chords(const std::string& text) const;

private:
    TextEditOption TEXT;
    EnumDropdownOption<TypewriterKeyboard> KEYBOARD_LAYOUT;
    BooleanCheckBoxOption CONFIRM_KANA;
    EnumDropdownOption<JapaneseKatakana> KATAKANA;
    EnumDropdownOption<JapaneseLatin> LATIN;
    MillisecondsOption DELAY;
    MillisecondsOption HOLD;
    MillisecondsOption COOLDOWN;
};



}
}
}
#endif
