/*  AIPlaysAll Brownout
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A board (an ESP32) that gets too little power from its USB port restarts
 *  by itself: the chip's "brownout detector" resets it when the voltage
 *  drops. It then does not connect, or it drops off in the middle of a
 *  program, and nothing on the screen says why. The firmware tells the reason
 *  of its last restart, which comes in the log as "Reset Reason:
 *  ESP_RST_BROWNOUT" (the ROM of the chip says "BROWNOUT_RST", ESP-IDF
 *  "Brownout detector was triggered"). The fix is another USB port or
 *  another cable (a tip of the Discord of Pokemon Automation).
 *
 *  This file watches the log for those lines, so that the setup (looking for
 *  a board that works already, AIPlaysAll_BoardReady.h), the self-test
 *  (AIPlaysAll_Checkup.h, the check "Controller board") and the main window
 *  (a message while a program runs) can say so with that fix.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Brownout_H
#define PokemonAutomation_AIPlaysAll_Brownout_H

#include <stdint.h>
#include <string>
#include <QDateTime>
#include <QString>
#include <QStringList>

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{


//  What to do about it, in English (tr_ui() for the interface).
extern const char BROWNOUT_TEXT[];      //  "The board restarted because ..."
extern const char BROWNOUT_FIX[];       //  "Plug the board into another USB port ..."


//  A line of the log that says the board restarted from too little power.
bool line_shows_brownout(const std::string& line);
//  A line of the log that says a board connected (Pokemon Automation's
//  "[MLC]: Device Name: ...", after the firmware's version).
bool line_shows_board_connected(const std::string& line);


//  The last brownout and the last connection of a board that some lines of
//  the log show. Invalid times: none.
struct BrownoutState{
    QDateTime brownout;
    QDateTime connected;
    QString line;           //  The line of the last brownout.

    bool seen() const{ return brownout.isValid(); }
    //  No board connected after it: the board likely still does not work.
    bool not_connected_since() const{
        return brownout.isValid() && (!connected.isValid() || connected < brownout);
    }
};

//  The lines of a log, oldest first, each with its time at the start as the
//  log file has it ("2026-12-04 17:57:24.123456 - ..."); a line without a
//  time counts as "now". Only what is younger than "max_age_s" counts.
BrownoutState brownout_in_lines(const QStringList& lines, const QDateTime& now, qint64 max_age_s = 24 * 3600);


//  Starts watching the log of this program, once (also the lines it has
//  already). Any thread.
void watch_for_brownout();
//  How many brownouts the watcher has seen since it started.
uint64_t brownouts_seen();
//  What the watcher has seen, together with the end of the log file of this
//  program (the self-test on the command line runs in a process of its own),
//  of the last day.
BrownoutState current_brownout_state();

//  While "window" is there, a board that restarts from too little power
//  brings a message with the fix (at most once every ten minutes).
void show_brownout_messages_in(QWidget* window);


//  The checks of this file (the lines that count, their times): the number
//  that failed, and what failed in "report".
int brownout_tests(QStringList& report);


}
}
#endif
