/*  AIPlaysAll AI Plays: the field "Tell the AI something", on the page
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QAccessible>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "ClaudePlays_OrdersWidget.h"

namespace PokemonAutomation{

template class RegisterUiStateQtWidget<AIPlaysAll::ClaudePlays::OrdersWidget>;

namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

//  A field that keeps its keys to itself: the page around it starts and stops
//  the program with Enter, and walks through the list with Up and Down.
class OrderField final : public QLineEdit{
public:
    using QLineEdit::QLineEdit;

protected:
    virtual void keyPressEvent(QKeyEvent* event) override{
        QLineEdit::keyPressEvent(event);
        if (event->key() != Qt::Key_Escape){
            event->accept();
        }
    }
};

}   //  namespace


OrdersWidget::~OrdersWidget(){
    m_value.remove_listener(*this);
}
OrdersWidget::OrdersWidget(QWidget& parent, OrdersOption& value)
    : QWidget(&parent)
    , ConfigWidget(value, *this)
    , m_value(value)
    , m_label(new QLabel(this))
    , m_field(new OrderField(this))
    , m_button(new QPushButton(this))
    , m_status(new QLabel(this))
    , m_warning(new QLabel(this))
    , m_timer(new QTimer(this))
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 8);
    layout->setSpacing(6);

    m_label->setText(tr_ui(
        "<b>Tell the AI something:</b><br>An order, a tip or an answer, in your own words, also while it plays. It goes "
        "before the goal. On Windows you can say it: press Win + H in the field."
    ));
    m_label->setTextFormat(Qt::RichText);
    m_label->setWordWrap(true);
    m_label->setBuddy(m_field);
    layout->addWidget(m_label);

    QHBoxLayout* line = new QHBoxLayout();
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(8);
    m_field->setObjectName(QStringLiteral("ppTellAi"));
    m_field->setMaxLength((int)OrderBook::MOST_CHARACTERS);
    m_field->setPlaceholderText(tr_ui("For example: go to the Pokemon Center first"));
    m_field->setMinimumHeight(30);
    m_field->setAccessibleName(tr_ui("Tell the AI something"));
    m_field->setAccessibleDescription(tr_ui("Type an order, a tip or an answer for the AI and press Enter."));
    line->addWidget(m_field, 1);
    m_button->setObjectName(QStringLiteral("ppTellAiSend"));
    m_button->setText(tr_ui("Send"));
    m_button->setMinimumHeight(30);
    m_button->setCursor(Qt::PointingHandCursor);
    m_button->setAccessibleName(tr_ui("Send it to the AI"));
    m_button->setAccessibleDescription(tr_ui("The AI gets what is in the field with its next action."));
    line->addWidget(m_button);
    layout->addLayout(line);

    for (QLabel* label : {m_status, m_warning}){
        label->setWordWrap(true);
        //  (What the AI asks is in it.)
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(label);
    }
    m_status->setObjectName(QStringLiteral("ppTellAiStatus"));
    m_status->setAccessibleDescription(tr_ui("What became of what you told the AI"));
    m_warning->setObjectName(QStringLiteral("ppTellAiWarning"));
    m_warning->setStyleSheet(QStringLiteral("QLabel{color:#e69a1f;}"));

    OrdersWidget::update_value();

    connect(m_field, &QLineEdit::returnPressed, this, [this]{ send(); });
    connect(m_button, &QPushButton::clicked, this, [this]{ send(); });
    m_timer->setInterval(300);
    connect(m_timer, &QTimer::timeout, this, [this]{
        if (m_field->isVisible()){
            keep_in_sight();
            update_value();
        }
    });
    m_timer->start();
    value.add_listener(*this);
}

void OrdersWidget::set_line(QLabel& label, const QString& text){
    if (label.text() != text){
        label.setText(text);
        //  (Without it a screen reader would read the name of the widget.)
        label.setAccessibleName(text);
    }
    label.setVisible(!text.isEmpty());
}
void OrdersWidget::update_value(){
    if (std::chrono::steady_clock::now() >= m_said_until){
        set_line(*m_status, QString::fromStdString(m_value.status()));
    }
    set_line(*m_warning, QString::fromStdString(m_value.warning()));
}
void OrdersWidget::on_program_state_changed(bool){
    QMetaObject::invokeMethod(this, [this]{
        update_value();
    }, Qt::QueuedConnection);
}

void OrdersWidget::send(){
    QString said;
    m_said_until = std::chrono::steady_clock::time_point();
    switch (m_value.give(m_field->text().toStdString())){
    case OrderBook::Given::YES:
        m_field->clear();
        update_value();
        said = m_status->text();
        break;
    case OrderBook::Given::EMPTY:
        said = tr_ui("The field is empty: nothing was sent.");
        break;
    case OrderBook::Given::TOO_MANY:
        said = tr_ui("The AI has not had your last orders yet. Wait a moment.");
        break;
    }
    if (said != m_status->text()){
        set_line(*m_status, said);
        m_said_until = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    }
    //  The next one comes in the same place.
    m_field->setFocus(Qt::OtherFocusReason);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (QAccessible::isActive()){
        QAccessibleAnnouncementEvent event(m_status, said);
        QAccessible::updateAccessibility(&event);
    }
#endif
}

void OrdersWidget::keep_in_sight(){
    QWidget* widget = parentWidget();
    while (widget != nullptr && qobject_cast<QScrollArea*>(widget) == nullptr){
        widget = widget->parentWidget();
    }
    if (widget == nullptr){
        return;
    }
    const int seen = static_cast<QScrollArea*>(widget)->viewport()->width() - mapTo(widget, QPoint(0, 0)).x() - 12;
    const int hidden = std::clamp(width() - seen, 0, std::max(width() - 200, 0));
    if (layout()->contentsMargins().right() != hidden){
        layout()->setContentsMargins(0, 4, hidden, 8);
    }
}



}
}
}
