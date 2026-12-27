/*  AIPlaysAll Switch Pi Selector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The address and the token of the Raspberry Pi, in the row of the controller
 *  of a program (AIPlaysAll_SwitchPiController.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchPiSelector_H
#define PokemonAutomation_AIPlaysAll_SwitchPiSelector_H

#include <QLineEdit>
#include <QWidget>
#include "Common/Qt/UiStateQtWidget.h"
#include "Controllers/ControllerDescriptor.h"
#include "Controllers/ControllerSelectorWidget.h"
#include "AIPlaysAll_SwitchPiController.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


class SwitchPi_SelectorWidget final
    : public QWidget
    , public UiComponentQtWidget
{
public:
    using ParentState = const SwitchPi_Descriptor;

    SwitchPi_SelectorWidget(QWidget& parent, const ParentState& current);
    ~SwitchPi_SelectorWidget();

    virtual QWidget& widget() override{
        return *this;
    }

protected:
    virtual void showEvent(QShowEvent* event) override;

private:
    void apply(ControllerSession& session);
    void show_token();

private:
    QLineEdit* m_address;
    //  Empty when it is kept: it is typed here, and not shown again.
    QLineEdit* m_token;
};



}
}
#endif
