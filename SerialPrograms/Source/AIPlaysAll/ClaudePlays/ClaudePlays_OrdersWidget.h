/*  AIPlaysAll AI Plays: the field "Tell the AI something", on the page
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The widget of OrdersOption (ClaudePlays_Orders.h): a field, a button and a
 *  line that says what became of it. For a player with a screen reader each of
 *  them says what it is, and what was sent is announced.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_OrdersWidget_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_OrdersWidget_H

#include <chrono>
#include <QWidget>

#include "Common/Qt/Options/ConfigWidget.h"
#include "ClaudePlays_Orders.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


class OrdersWidget : public QWidget, public ConfigWidget{
public:
    using ParentState = OrdersOption;

public:
    ~OrdersWidget();
    OrdersWidget(QWidget& parent, OrdersOption& value);

    virtual void update_value() override;

private:
    //  The field works while a program runs, and also while none does.
    virtual void on_program_state_changed(bool program_is_running) override;

    void send();
    void set_line(QLabel& label, const QString& text);
    //  The options are often wider than what is seen of them: the field and its
    //  button keep to what is seen.
    void keep_in_sight();

private:
    OrdersOption& m_value;
    QLabel* m_label;
    QLineEdit* m_field;
    QPushButton* m_button;
    QLabel* m_status;
    QLabel* m_warning;
    //  The program and the AI go on without telling this widget.
    QTimer* m_timer;
    //  What was wrong with what was sent stays in the line until then.
    std::chrono::steady_clock::time_point m_said_until;
};



}
}
}
#endif
