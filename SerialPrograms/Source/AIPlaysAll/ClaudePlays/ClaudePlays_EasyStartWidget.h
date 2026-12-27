/*  AIPlaysAll AI Plays: one button to start a Game Boy game, on the page
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The button of EasyStartOption (ClaudePlays_EasyStart.h), and under it the
 *  line that says what is set.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_EasyStartWidget_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_EasyStartWidget_H

#include <QPointer>
#include <QWidget>

#include "Common/Qt/Options/ConfigWidget.h"
#include "ClaudePlays_EasyStart.h"

class QLabel;
class QPushButton;
class QTimer;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


class EasyStartWidget : public QWidget, public ConfigWidget{
public:
    using ParentState = EasyStartOption;

public:
    ~EasyStartWidget();
    EasyStartWidget(QWidget& parent, EasyStartOption& value);

    virtual void update_value() override;

private:
    virtual void on_config_value_changed(void* object) override;
    virtual void on_program_state_changed(bool program_is_running) override;

    //  The dialog, and then EasyStartOption::choose().
    void ask_for_file();

    //  On the page of a program the options come under the video, which is as
    //  high as the window: a user who has never seen it finds an empty page. There
    //  the button goes above the console, and this widget is left empty.
    void go_to_the_top(QWidget& page);
    //  Next to the list of programs the options are often wider than what is
    //  seen of them (another option asks for that room), and one scrolls to the
    //  side. The line here must be read whole: it keeps to what is seen.
    void keep_in_sight();

private:
    EasyStartOption& m_value;
    //  What is seen: in this widget, or at the top of the page.
    QPointer<QWidget> m_content;
    QPushButton* m_button;
    QLabel* m_mark;
    QLabel* m_text;
    //  The video and the controller can be changed by hand as well.
    QTimer* m_timer;
};



}
}
}
#endif
