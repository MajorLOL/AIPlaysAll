/*  AIPlaysAll Phone View
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The live picture of the phone on the page of a phone program (the programs of
 *  Pokémon GO), while it runs and before: a Switch program shows the capture card,
 *  a phone program had nothing to look at. A click on the picture is a tap on the
 *  phone and a drag is a swipe, as in the setup.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneView_H
#define PokemonAutomation_AIPlaysAll_PhoneView_H

#include "Common/Cpp/Options/ConfigOption.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  An option that holds nothing: its widget is the picture.  Not locked while the program runs.
class PhoneViewOption : public UiState<PhoneViewOption, ConfigOption>{
public:
    PhoneViewOption();
};

//  Hides the picture of the phone in these options (and in the groups in them).
//  For the options panel of the main window: the Live panel next to it shows
//  the phone already, so the picture is only on the page of the program.
void hide_phone_views(ConfigOption& options);


}
}
#endif
