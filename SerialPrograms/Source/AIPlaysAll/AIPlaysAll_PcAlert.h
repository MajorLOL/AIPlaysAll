/*  AIPlaysAll PC Alert
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A message on this computer, with a sound: a card in the corner of the screen,
 *  over the other windows, and the button of AIPlaysAll on the taskbar that
 *  blinks. Before, a shiny or a program that ended was only told on Discord,
 *  ntfy and the like (AIPlaysAll_OtherWebhooks.h): at the computer itself you
 *  saw and heard nothing.
 *
 *  Given for what would ping you on Discord (a shiny, a program that needs you),
 *  also when no webhook is set, and for every program that is done or stopped by
 *  an error. Not after Stop.
 *
 *  A card of our own, not a message of Windows: that one has a sound of its own
 *  that cannot be left out, and it stays away with "Do not disturb".
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PcAlert_H
#define PokemonAutomation_AIPlaysAll_PcAlert_H

#include <stdint.h>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include <QString>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{


//  On the settings page.
class PcAlertOption : public GroupOption, private ButtonListener{
public:
    ~PcAlertOption();
    PcAlertOption();

    BooleanCheckBoxOption CARD;
    SimpleIntegerOption<uint8_t> VOLUME;    //  0: no sound
    ButtonOption TRY;

private:
    virtual void on_press(ButtonCell& button) override;
};


namespace PcAlert{

//  Each has its own sound.
enum class Kind{
    FOUND,      //  a shiny, or something else that a program was looking for
    FINISHED,
    FAILED,
    ATTENTION,  //  the rest that pings: the program waits for you, or seems stuck
};

struct Alert{
    Kind kind = Kind::ATTENTION;
    QString title;
    QString text;
};

using Fields = std::vector<std::pair<std::string, std::string>>;

//  A message for Discord as an alert: its first lines, without what is only for
//  Discord (names of emoji, the counters of the run).
Alert alert_of(const std::string& title, const Fields& fields, const std::vector<std::string>& tags);

//  One event is told more than once: by the program, when it ends, and for a
//  story program again when its test log is ready.
class Rules{
public:
    //  Whether this one is given. If so, it counts for the next.
    bool take(Kind kind, int64_t now_ms);

private:
    std::map<Kind, int64_t> m_last;
};

//  What a program (or AIPlaysAll itself) tells, with a ping: given here too. From
//  any thread. Nothing happens in a run of the tests.
void message(
    const std::string& title, Fields fields, const std::vector<std::string>& tags,
    const std::string& program = std::string()
);

}

void add_tests_PcAlert(UnitTestDatabase& database);



}
}
#endif
