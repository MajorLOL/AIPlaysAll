/*  AIPlaysAll Button Map: which key of the keyboard is which button
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The panel "Buttons" of the top bar. Pokemon Automation showed a picture
 *  for this (a photo of the pad on white, blue boxes with the keys); this
 *  draws it in the theme instead: the pad by hand in the style of the
 *  pictures of the setup, and each key as a key cap beside the button it
 *  presses, with a thin line to it. Four pads: the Pro Controller of the
 *  Switch 2 and of the first Switch, and the Joy-Con upright and sideways.
 *
 *  The keys are read from the settings each time the panel is opened
 *  (Settings > Nintendo Switch > "Keyboard to Controller Mappings"), so a
 *  key that was changed there is shown here as it is now. On an AZERTY
 *  keyboard (the setting "Keyboard layout") the key caps say what is printed
 *  on that keyboard.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ButtonMap_H
#define PokemonAutomation_AIPlaysAll_ButtonMap_H

#include <stdint.h>
#include <functional>
#include <vector>
#include <QString>

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  One row of the tables of the settings.
struct ButtonMapRow{
    enum Table{
        PRO_CONTROLLER,
        LEFT_JOYCON,
        RIGHT_JOYCON,
    };
    Table table = PRO_CONTROLLER;
    QString label;          //  "Vertical: ...", "Sideways: ..." or neither (the Joy-Con)
    int key = 0;            //  the HID code of the key (KeyboardKey)
    uint32_t buttons = 0;   //  NintendoSwitch::Button flags
    int dpad_x = 0;
    int dpad_y = 0;
    int left_x = 0;         //  the left stick; the Joy-Con's only stick
    int left_y = 0;
    int right_x = 0;
    int right_y = 0;
};
struct ButtonMapData{
    std::vector<ButtonMapRow> rows;
    bool azerty = false;
};

//  The rows as they are in the settings now. Main thread.
ButtonMapData button_map_from_settings();

//  The name on the key cap: "W", "Enter", "Num 8", "↑"...
QString button_map_key_name(int hid_key, bool azerty);

//  The panel, a child of "parent". "source" gives the keys (empty: the
//  settings); it is asked when the panel is made and when the language
//  changes. "first_pad": 0 Switch 2 Pro Controller, 1 Switch Pro
//  Controller, 2 Joy-Con upright, 3 Joy-Con sideways.
QWidget* make_button_map(
    QWidget* parent,
    std::function<ButtonMapData()> source = nullptr,
    int first_pad = 0
);


}
}
#endif
