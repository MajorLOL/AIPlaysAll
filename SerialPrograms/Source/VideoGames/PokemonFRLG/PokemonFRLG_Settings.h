/*  Pokemon FRLG Settings
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_Settings_H
#define PokemonAutomation_PokemonFRLG_Settings_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Options/BoxOption.h"
#include "CommonFramework/Panels/OptionsPanel.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class GameSettings : public BatchOption, private ConfigOption::Listener{
    ~GameSettings();
    GameSettings();
public:
    static GameSettings& instance();

    enum class Device{
        switch_1_2,
        //  AIPlaysAll: the emulator mGBA through the mGBA Link controller and
        //  video input (experimental, mGBA/README.md). The picture is placed
        //  where the Switch version shows it; no HOME menu or black border.
        GbaEmulator,
        dev_test,
        custom,
    };

    SectionDividerOption m_game_device_settings;
    EnumDropdownOption<Device> DEVICE;

    BoxOption GAME_BOX;

    SectionDividerOption m_soft_reset_timings;
    MillisecondsOption SELECT_BUTTON_MASH0;
    MillisecondsOption ENTER_GAME_WAIT0;
    MillisecondsOption ENTER_GAME_MASH0;

    SectionDividerOption m_rng_settings;
    BooleanCheckBoxOption HANDLE_ONLINE_LICENSE_CHECK;
    BooleanCheckBoxOption RUN_RNG_START_CHECKS;

    SectionDividerOption m_shiny_audio_settings;
    FloatingPointOption SHINY_SOUND_THRESHOLD;
    FloatingPointOption SHINY_SOUND_LOW_FREQUENCY;

    //  AIPlaysAll: the second sign of a shiny (PokemonFRLG_ShinyColorReader.h).
    SectionDividerOption m_shiny_color_settings;
    BooleanCheckBoxOption SHINY_COLORS;

    SectionDividerOption m_catch_audio_settings;
    FloatingPointOption CATCH_FANFARE_THRESHOLD;

private:
    virtual void on_config_value_changed(void* object) override;
};



class GameSettings_Descriptor : public OptionsPanelDescriptor{
public:
    GameSettings_Descriptor();
};


class GameSettingsPanel : public OptionsPanelInstance{
public:
    using Descriptor = GameSettings_Descriptor;
    GameSettingsPanel();
private:
    GameSettings& settings;
};


}
}
}
#endif
