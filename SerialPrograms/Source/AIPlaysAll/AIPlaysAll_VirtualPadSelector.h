/*  AIPlaysAll Virtual Pad Selector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The box beside "Virtual controller" in the list of controllers: which
 *  controller VIIPER makes (AIPlaysAll_VirtualPad.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_VirtualPadSelector_H
#define PokemonAutomation_AIPlaysAll_VirtualPadSelector_H

#include "Common/Qt/NoWheelComboBox.h"
#include "Common/Qt/UiStateQtWidget.h"
#include "Controllers/ControllerDescriptor.h"
#include "Controllers/ControllerSelectorWidget.h"
#include "AIPlaysAll_VirtualPad.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


class VirtualPad_SelectorWidget final
    : public NoWheelCompactComboBox
    , public UiComponentQtWidget
{
public:
    using ParentState = const VirtualPad_Descriptor;

    VirtualPad_SelectorWidget(QWidget& parent, const ParentState& current);

    virtual QWidget& widget() override{
        return *this;
    }
};



}
}
#endif
