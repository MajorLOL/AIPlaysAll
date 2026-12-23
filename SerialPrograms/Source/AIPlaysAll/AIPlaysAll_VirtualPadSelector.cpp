/*  AIPlaysAll Virtual Pad Selector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "AIPlaysAll_VirtualPadSelector.h"

namespace PokemonAutomation{

template class RegisterUiStateQtWidget<AIPlaysAll::VirtualPad_SelectorWidget>;

namespace AIPlaysAll{


VirtualPad_SelectorWidget::VirtualPad_SelectorWidget(QWidget& parent, const ParentState& current)
    : NoWheelCompactComboBox(&parent)
{
    ControllerSelectorWidget& selector = static_cast<ControllerSelectorWidget&>(parent);
    for (const Viiper::PadInfo& info : Viiper::all_pads()){
        this->addItem(info.name);
        if (info.pad == current.pad()){
            this->setCurrentIndex(this->count() - 1);
        }
    }
    connect(
        this, static_cast<void(QComboBox::*)(int)>(&QComboBox::activated),
        &selector, [&selector](int index){
            const std::vector<Viiper::PadInfo>& pads = Viiper::all_pads();
            if (index < 0 || index >= (int)pads.size()){
                return;
            }
            selector.session().set_device(std::make_shared<VirtualPad_Descriptor>(pads[index].pad));
        }
    );
}



}
}
