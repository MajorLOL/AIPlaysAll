/*  AIPlaysAll Switch Pi Selector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QHBoxLayout>
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_SwitchPiSelector.h"
#include "AIPlaysAll_SwitchPiSetup.h"

namespace PokemonAutomation{

template class RegisterUiStateQtWidget<AIPlaysAll::SwitchPi_SelectorWidget>;

namespace AIPlaysAll{

namespace{

//  Another address makes this widget anew, while the user is on the way to the
//  field of the token: the new one takes that over.
constexpr const char* TO_THE_TOKEN = "switch_pi_to_the_token";

}


SwitchPi_SelectorWidget::SwitchPi_SelectorWidget(QWidget& parent, const ParentState& current)
    : QWidget(&parent)
{
    QSizePolicy policy;
    policy.setHorizontalStretch(3);
    this->setSizePolicy(policy);

    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_address = new QLineEdit(QString::fromStdString(current.address()), this);
    m_address->setPlaceholderText("192.168.1.90");
    m_address->setToolTip(tr_ui("The address of the Raspberry Pi. The installation of SwitchPi on the Pi shows it, with the token."));
    layout->addWidget(m_address, 3);

    m_token = new QLineEdit(this);
    m_token->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    layout->addWidget(m_token, 2);
    show_token();

    ControllerSession& session = static_cast<ControllerSelectorWidget&>(parent).session();
    for (QLineEdit* field : {m_address, m_token}){
        connect(field, &QLineEdit::editingFinished, this, [this, &session]{ apply(session); });
    }
}

SwitchPi_SelectorWidget::~SwitchPi_SelectorWidget(){
    //  A field that goes away loses the focus, which counts as typed.
    m_address->disconnect(this);
    m_token->disconnect(this);
}

void SwitchPi_SelectorWidget::showEvent(QShowEvent* event){
    QWidget::showEvent(event);
    //  Not before: a field that is not on the screen yet does not take it, and
    //  this one may already be the second in a row.
    if (parentWidget()->property(TO_THE_TOKEN).toBool()){
        parentWidget()->setProperty(TO_THE_TOKEN, false);
        m_token->setFocus();
    }
}

void SwitchPi_SelectorWidget::show_token(){
    m_token->setPlaceholderText(switch_pi_token_kept(m_address->text()) ? tr_ui("Token: kept") : tr_ui("Token"));
}

void SwitchPi_SelectorWidget::apply(ControllerSession& session){
    const std::string address = m_address->text().trimmed().toStdString();
    const std::optional<SwitchPi::Address> where = SwitchPi::read_address(address);

    const bool new_token = where && !m_token->text().trimmed().isEmpty();
    if (new_token){
        SwitchPi::keep_token(*where, m_token->text().toStdString());
        m_token->clear();
    }
    show_token();

    const std::shared_ptr<ControllerDescriptor> selected = std::make_shared<SwitchPi_Descriptor>(address);
    if (!(*session.descriptor() == *selected)){
        parentWidget()->setProperty(TO_THE_TOKEN, m_token->hasFocus());
        session.set_device(selected);
    }else if (new_token){
        session.reset(false);
    }
}



}
}
