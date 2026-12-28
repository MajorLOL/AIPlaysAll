/*  AIPlaysAll Qt Faults
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Three faults of Qt 6.12.1, kept away here until Qt's own repair is in. The
 *  first two would close the program. All are repaired in Qt 6.12.2 (planned for
 *  14 January 2027): take this file out when the builds use that version.
 *
 *    - Linux, GNOME with Wayland (QTBUG-151374): GNOME takes a dialog that
 *      opens for the second time for a mistake and closes the program. As Qt
 *      6.12.2 does, the program does not use the "session manager" there.
 *
 *    - Windows (QTBUG-150974): Qt asks each sound device which formats it
 *      has, on a thread of its own. Some sound software (Nahimic, in the tools
 *      of ASUS) answers in the place of Windows and crashes on that thread.
 *      Qt 6.12.2 catches that and goes on without the answer; so does this.
 *
 *    - A computer with a proxy, and a list of addresses that do not need it
 *      (QTBUG-153371): Qt asks twice if a connection needs the proxy, the second
 *      time without the address. The list cannot help then, and a Raspberry Pi,
 *      a Vita or a Switch in the house is refused with "The proxy type is
 *      invalid for this operation". Qt only gets to that second question when
 *      the first answer was "no proxy", so that is the answer here too.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_QtFaults_H
#define PokemonAutomation_AIPlaysAll_QtFaults_H

#if defined(_WIN32)
struct _EXCEPTION_POINTERS;
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Before the QApplication is made: what has to be set for it.
void work_around_qt_faults();


#if defined(_WIN32)
//  For the handler of a crash that nobody caught. If it was a question of Qt to
//  a sound device: true, and the thread goes on (EXCEPTION_CONTINUE_EXECUTION)
//  in Qt as if the device had said "that failed".
bool skip_crashed_sound_question(struct _EXCEPTION_POINTERS* crash);

//  For the crash test: asks such a question itself, one that crashes. True if
//  the thread went on after it. (Without the handler of the crash report the
//  program ends here.)
bool survives_crashed_sound_question();
#endif


}
}
#endif
