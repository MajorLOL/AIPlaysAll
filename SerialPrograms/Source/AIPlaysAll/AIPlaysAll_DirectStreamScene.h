/*  AIPlaysAll Direct Stream: the scene of a stream without OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What OBS puts around the game with "Prepare everything" (the panel OBS),
 *  drawn by AIPlaysAll itself on the picture of the stream without OBS
 *  (AIPlaysAll_DirectStream.h):
 *
 *    - The game where "Prepare everything" puts it (Obs::scene_layout()):
 *      all of the picture, or the left part with the chat as a column on
 *      the right.
 *    - The overlay of the chat's game (vote, detour, timer, shiny alarm),
 *      drawn like the page /overlay for OBS, while a program reads the chat
 *      (Twitch::Stream gives its status here).
 *    - The chat column: the chat of the channel, read without an account
 *      ("justinfan", as anyone may read a channel), newest at the bottom.
 *      What a moderator deletes (CLEARMSG, CLEARCHAT: a timeout or ban)
 *      leaves the column too.
 *
 *  The layers are pictures of Qt (QImage, drawn with QPainter in the thread
 *  of the stream), laid on the NV12 picture of the stream here, in the part
 *  where they are: the game itself is never made RGB.
 *
 *  Nothing the chat wrote is read as markup: it is drawn as text.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DirectStreamScene_H
#define PokemonAutomation_AIPlaysAll_DirectStreamScene_H

#include <stdint.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <QColor>
#include <QImage>
#include <QRect>
#include <QString>
#include "AIPlaysAll_Twitch.h"
#include "AIPlaysAll_StoryProgress.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


//  Where each part goes on a picture of "width" x "height".
struct SceneParts{
    QRect game;
    QRect chat;         //  empty: no chat column
    QRect overlay;      //  empty: no overlay
};
SceneParts scene_parts(int width, int height, bool chat, bool overlay);


//  The status of the chat's game while a program reads the chat
//  (Twitch::Stream adds itself as it starts and removes itself as it ends).
//  Any thread.
uint64_t add_overlay_source(std::function<Twitch::StreamStatus()> source);
void remove_overlay_source(uint64_t id);
//  False: no program reads the chat now.
bool overlay_status(Twitch::StreamStatus& out);

//  The overlay card, as the page /overlay draws it on a box of 600 x 300
//  (made as big as "size"): transparent around the card.
QImage draw_overlay(const Twitch::StreamStatus& status, const QSize& size);
//  Without the chat: where a story program is (AIPlaysAll_StoryProgress.h),
//  on the same box, so that the strip under the game is not empty
//  (Dennis, 11 December 2026). Transparent when no story program runs.
QImage draw_progress(const StoryProgress& progress, const QSize& size);


//  A line of the chat column.
struct ChatLine{
    std::string id;         //  Twitch's id of the message (CLEARMSG)
    std::string login;
    QString name;
    QString text;
    QColor color;
};
//  The chat column: the newest lines at the bottom, as many as fit.
QImage draw_chat(const std::vector<ChatLine>& lines, const QString& channel, bool connected, const QSize& size);


//  Reads the chat of a channel without an account, in a thread of its own,
//  and keeps its last lines.
class ChatReader{
public:
    ChatReader() = default;
    ~ChatReader();
    ChatReader(const ChatReader&) = delete;
    void operator=(const ChatReader&) = delete;

    //  Starts (again, for another channel). An empty channel: stop().
    void start(const std::string& channel);
    void stop();

    //  The lines now; "serial" counts up with each change.
    std::vector<ChatLine> lines(uint64_t& serial) const;
    uint64_t serial() const{ return m_serial.load(); }
    bool connected() const{ return m_connected.load(); }
    std::string channel() const;

    //  One line of IRC (also for the test). True: the lines changed.
    //  "answer": a line to send back (PONG), "again": Twitch asks to
    //  connect again.
    bool handle(const std::string& line, std::string* answer = nullptr, bool* again = nullptr);

private:
    void run(std::string name);

private:
    mutable std::mutex m_lock;
    std::string m_channel;
    std::vector<ChatLine> m_lines;
    std::atomic<uint64_t> m_serial{0};
    std::atomic<bool> m_connected{false};
    std::atomic<bool> m_stop{false};
    std::thread m_thread;
};


//  Lays "layer" (premultiplied ARGB, or any format of QImage) over an NV12
//  picture with its top left corner at "left", "top" (made even), BT.709
//  limited range. What falls outside the picture is left out.
void blend_nv12(
    const QImage& layer, int left, int top,
    uint8_t* luma, int luma_stride, uint8_t* chroma, int chroma_stride,
    int width, int height
);
//  Fills "area" (made even) of an NV12 picture with "color".
void fill_nv12(
    const QRect& area, const QColor& color,
    uint8_t* luma, int luma_stride, uint8_t* chroma, int chroma_stride,
    int width, int height
);


//  0: all is well; otherwise how many checks failed (written to "log").
int run_scene_self_check(QString& log);


}
}
}
#endif
