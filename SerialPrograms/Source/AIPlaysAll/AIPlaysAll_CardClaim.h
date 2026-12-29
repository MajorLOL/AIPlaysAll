/*  AIPlaysAll Card Claim: which installation has a capture card open
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Windows gives a capture card to one program at a time (an Elgato HD60 X:
 *  "not enough hardware resources", or a picture that never comes). With two
 *  installations in the main window, the second one opened the card that the
 *  first had open, and showed a black picture without a word (MajorLOL, 7
 *  December 2026).
 *
 *  So a process that opens a card says so, in a small named block of memory
 *  that Windows takes away when the process ends (also when it crashes):
 *  which installation, its name, and whether a program uses the card or only
 *  the page with the programs shows it. Before a card is opened, the block is
 *  looked at:
 *
 *    - The page with the programs (LiveInput) of another installation does
 *      not open it: it shows the picture of the one that has it (CardFeed,
 *      127.0.0.1, at the port of that installation) and says where the card is.
 *    - A program that is started asks an installation that only shows the
 *      card to let go of it (RELEASE_CARD_COMMAND), and opens it then. When a
 *      program of another installation has it, it does not open it and says
 *      so (StartProgramChecks: "the capture card is in use in ...").
 *
 *  On Linux and macOS the same is a small file per card in the folder of
 *  the user's running programs, locked with flock() while it is open (a
 *  V4L2 card, too, streams to one program at a time).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_CardClaim_H
#define PokemonAutomation_AIPlaysAll_CardClaim_H

#include <stdint.h>
#include <functional>
#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace CardClaim{


//  Another process that has the card open.
struct Holder{
    bool held = false;
    QString installation;       //  its id: "1", "2", ...
    QString name;               //  the name given to it (may be empty)
    QString link;               //  the name of its connection (instance_link_name)
    qint64 pid = 0;
    bool program = false;       //  a program uses it (not only the page)
};

//  The holder of a card ("card": QCameraDevice::id()) in another process; not
//  held when it is free, or when this process has it.
Holder other_holder(const QByteArray& card);

//  This process opens a card: a page that shows it ("program" false) or a
//  program. Counted; the last release() lets the card go for the others.
//  False: another process has it (nothing is claimed then).
bool claim(const QByteArray& card, bool program);
void release(const QByteArray& card, bool program);

//  A program of this process has the card open. A page does not open it then:
//  Windows gives the card to the one that opens it last, and the program
//  would be without a picture.
bool used_by_program_here(const QByteArray& card);

//  This process has a capture card open (not counting boards, which are
//  claimed as "board-port:COMx"). An installation that runs nothing but has
//  a card open, after a program of another installation took its card,
//  shows another console: it does not close then (two consoles at once,
//  MajorLOL 10 December 2026; AIPlaysAll_Instances.h, close-if-idle).
bool holds_a_card();
//  The same of a list of what is claimed (for the self-check).
bool any_card(const QList<QByteArray>& claimed);
//  The capture cards in a list of what is claimed (their ids), and those that
//  this process has open.
QList<QByteArray> cards(const QList<QByteArray>& claimed);
QList<QByteArray> held_cards();
//  The COM ports of the boards in a list of what is claimed ("COM4"), and
//  those that this process has open (written into status.json, so the
//  overview of the installations shows which board each one uses).
QStringList board_ports(const QList<QByteArray>& claimed);
QStringList held_board_ports();

//  "installation 2 (Shiny hunt)", "installation 1".
QString installation_text(const Holder& holder);
//  "The capture card is in use in installation 1 (...)." in plain words, with
//  what to do. For the page ("program" false) and for a program.
QString in_use_text(const Holder& holder, bool for_program);

//  A program here could not open the card because of "holder": what
//  StartProgramChecks says when no picture came (empty: nothing was refused
//  in the last minute).
void note_refused(const QString& text);
QString recently_refused();

//  Asks the holder to let go of the card (only when no program of it uses
//  it), and waits until it did, at most "wait_msec". True: the card is free.
bool ask_to_let_go(const QByteArray& card, const Holder& holder, int wait_msec);

//  What an installation does with RELEASE_CARD_COMMAND: the pages that show a
//  card let go of it (each one registers how). Main thread.
extern const char* const RELEASE_CARD_COMMAND;      //  "release-card"
using LetGo = std::function<void()>;
uint64_t add_let_go(LetGo let_go);
void remove_let_go(uint64_t id);
void handle_release_request();

//  The holder's text in the block, and back (for the self-check).
QByteArray encode_holder(const Holder& holder);
Holder decode_holder(const QByteArray& data);

int run_card_claim_self_check(QString& log);


}
}
}
#endif
