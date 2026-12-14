/*  AIPlaysAll Stream Panel: the panel "Twitch" of the top bar
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  AIPlaysAll streams to Twitch itself (AIPlaysAll_DirectStream.h): the game,
 *  its sound, the overlay of the chat's game and the chat as a column beside
 *  it, without OBS. (Until 13 December 2026 it could also drive OBS Studio
 *  through its WebSocket server; MajorLOL had that taken out, to save the
 *  computer's processor and memory.)
 *
 *    - make_twitch_panel(): the panel behind the Twitch logo of the top bar:
 *      the channel, the chat's settings, the stream key and Start / Stop of
 *      the stream, with the tabs "Steps", "Settings" and "Debug".
 *    - scene_layout(): where the game, the overlay and the chat go on the
 *      picture of the stream (AIPlaysAll_DirectStreamScene.h).
 *    - duration_text(): how long the stream is live, for the top bar.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StreamPanel_H
#define PokemonAutomation_AIPlaysAll_StreamPanel_H

#include <stdint.h>
#include <functional>
#include <QRect>
#include <QString>

class QObject;
class QVBoxLayout;
class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace StreamPanel{


//  Where each part goes on a picture of "width" x "height": the game on the
//  left (all of it without the chat), the chat as a column on the right, the
//  overlay in the top right corner of the game.
struct SceneLayout{
    QRect game;
    QRect chat;         //  Empty without the chat.
    QRect overlay;
};
SceneLayout scene_layout(int width, int height, bool chat);

//  The address of the chat of a Twitch channel (dark). Empty without a channel.
QString chat_url(const QString& channel);

//  How long the stream is live: "1:05", "1:02:03".
QString duration_text(int64_t ms);


//  The token box of Twitch (saved encrypted), as in the panel.
void add_twitch_token_box(QWidget* parent, QVBoxLayout* layout);
//  A token that was typed, before it is saved: Twitch says whether it is one.
void check_twitch_token(const QString& typed, QObject* owner, std::function<void(bool ok, const QString& text)> done);


//  The panel behind the Twitch logo of the top bar. The panel deletes it
//  when it is put away; its settings are written then. It has the tabs
//  "Steps" (what to do once, step by step, AIPlaysAll_StreamSteps.cpp),
//  "Settings", and "Debug" (what went wrong, Twitch::twitch_debug(), and a
//  button that tests the connection step by step). It opens on Steps until
//  all the steps are done, then on Settings.
QWidget* make_twitch_panel(QWidget* parent);

//  The tabs of the panel, for the buttons of the tab Steps.
enum class PanelTab{ STEPS = 0, SETTINGS = 1, DEBUG = 2 };
//  The tab Steps (AIPlaysAll_StreamSteps.cpp). "show_tab" goes to another tab.
QWidget* make_twitch_steps(QWidget* parent, std::function<void(PanelTab)> show_tab);
//  All the steps that are not optional are done.
bool twitch_steps_done();

//  The chat between runs: while the stream is live and no program reads the
//  chat, !help is still answered (BetweenRunsChat in the .cpp). Once, in
//  the main window; nothing in an installation inside it.
void start_between_runs_chat(QObject* parent);

//  The test of the tab Debug (its steps go to its list). "done" gets whether
//  it passed, also when the panel was put away by then.
void run_twitch_test(std::function<void(bool ok)> done);
//  The last test since the program started: -1 none, 0 failed, 1 passed.
int last_twitch_test();


//  0: all is well; otherwise how many checks failed (written to "log"):
//  the layout, the debug list and the stream itself (--setup-test).
int run_stream_self_check(QString& log);


}
}
}
#endif
