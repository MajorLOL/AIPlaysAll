/*  AIPlaysAll Direct Stream: the scene of a stream without OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What AIPlaysAll draws around the game on the picture of its own stream
 *  (AIPlaysAll_DirectStream.h):
 *
 *    - The game: all of the picture, or all of it left of a column on the
 *      right (scene_parts()). Its black edges are cut off first (the
 *      stream, AIPlaysAll_DirectStream.cpp), so a GBA game in the middle of
 *      a 16:9 picture is as big as the space lets it be.
 *    - The card of the chat's game (vote, detour, timer, shiny alarm), with
 *      the texts the overlay page for OBS had, while a program reads the
 *      chat (Twitch::Stream gives its status here), or else where a story
 *      program is. At the top of the column, over the chat's oldest lines;
 *      without the chat in the top right corner of the game. Its text is
 *      as big at 720p as at 1080p (MajorLOL, 13 December 2026: on 720p the
 *      old card could not be read).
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
#include <vector>
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QString>
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Twitch.h"
#include "AIPlaysAll_StoryProgress.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


//  Where each part goes on a picture of "width" x "height".
struct SceneParts{
    QRect game;
    QRect chat;         //  empty: no chat column
    QRect overlay;      //  empty: no overlay; the card at its top, as wide
    double scale = 1;   //  of the texts: 1 on a picture 720 high
};
SceneParts scene_parts(int width, int height, bool chat, bool overlay);
//  How high the head of the chat column is ("Chat · #channel").
int chat_head_height(double scale);


//  The status of the chat's game while a program reads the chat
//  (Twitch::Stream adds itself as it starts and removes itself as it ends).
//  Any thread.
uint64_t add_overlay_source(std::function<Twitch::StreamStatus()> source);
void remove_overlay_source(uint64_t id);
//  False: no program reads the chat now.
bool overlay_status(Twitch::StreamStatus& out);

//  The overlay card, as wide as "size", at its top, its text at "scale"
//  (SceneParts::scale): transparent under the card.
//  "card_height": how high the card is.
QImage draw_overlay(const Twitch::StreamStatus& status, const QSize& size, double scale, int* card_height = nullptr);
//  Without the chat: where a story program is (AIPlaysAll_StoryProgress.h),
//  the same way, so that the card is not empty (MajorLOL, 11 December 2026).
//  Transparent when no story program runs. The badges: "Badges 6/8 · next:
//  Volcano" and a medal for each (gold when had, a purple ring for the next).
QImage draw_progress(const StoryProgress& progress, const QSize& size, double scale);
//  "under_card": under the chat's card, without the pill and the game's name.
QImage draw_progress(const StoryProgress& progress, const QSize& size, double scale, bool under_card, int* card_height);
//  What the stream shows in the overlay's box: the chat's card ("status",
//  null when no program reads the chat) with where the story is under it,
//  or where the story is alone.
QImage draw_scene_card(const Twitch::StreamStatus* status, const StoryProgress& story, const QSize& size, double scale);
//  While no story and no chat game is on the stream (MajorLOL, 13 December
//  2026: the stream showed nothing then): a program that is not a story
//  ("AUTO PLAY", its name, how long), or the one that ended in this stream
//  ("PAUSED" by Stop, by an error with its reason in a line, or "RUN
//  DONE"; since when; where its story stopped, its badges and last save),
//  or "STARTING SOON" when none ran since "stream_started". "chat": the
//  chat is read (the card tells about !help). Times in ms since 1970.
QImage draw_pause_card(
    const ProgramRun& run, const StoryProgress& last_story,
    int64_t stream_started, int64_t now, bool chat,
    const QSize& size, double scale
);
//  The card in the middle of the game while no picture comes (the capture
//  card, or the phone, gave none for a few seconds): the last picture
//  would stand still on the stream without a word.
QImage draw_no_picture(const QSize& size, double scale, bool phone);
//  A line of the commentator (AIPlaysAll_Commentary.h), as a card of its
//  own at most "most_width" wide: laid at the bottom of the game, in the
//  middle. "from_claude": the AI wrote it (the pill says so).
QImage draw_commentary(const QString& text, bool from_claude, int most_width, double scale);


//  ---- co-op: who plays players 2 to 4 (MajorLOL, 14 December 2026)
//
//  The panel Co-op (AIPlaysAll_RemotePlay.h) may run in an installation of
//  its own, and the stream in the main window's process: it writes who plays
//  to a small file in the temp folder each second (write_coop_status()), and
//  the stream reads it (read_coop_status()). A file older than a few seconds
//  counts as nobody.

struct CoopPlayer{
    enum class How{
        FRIEND,     //  over the internet with link and code
        VIEWER,     //  a viewer of the chat, by !join (their name is shown)
        GAMEPAD,    //  a gamepad of this computer
    };
    int player = 2;             //  2, 3 or 4
    How how = How::FRIEND;
    std::string name;           //  the viewer's name (VIEWER only)
    bool connected = false;
    int delay_ms = -1;          //  the round trip to the player; -1: not known
    int64_t left_ms = -1;       //  what is left of a viewer's turn; -1: no end
};
struct CoopStatus{
    std::vector<CoopPlayer> players;
    bool chat = false;          //  viewers may join with !join
    int waiting = 0;            //  in line for a turn
    bool empty() const{ return players.empty() && !chat; }
};
std::string coop_status_json(const CoopStatus& status, int64_t now_ms);
//  False: no JSON of a status, or one older than 5 seconds.
bool coop_status_of_json(const std::string& json, int64_t now_ms, CoopStatus& out);
//  The file in the temp folder. An empty status removes it.
void write_coop_status(const CoopStatus& status);
bool read_coop_status(CoopStatus& out);
//  The co-op card for the top left corner of the game ("size": of the
//  game; "at": where the card goes in it): each player with their name and
//  delay, and "Type !join to play" while the chat may join. Only the card
//  itself, to lay on each picture; a null image when the status is empty.
QImage draw_coop(const CoopStatus& status, const QSize& size, double scale, QPoint* at = nullptr);


//  Where the game is in a picture with black edges (a GBA game in the middle
//  of the 16:9 picture of a console): the part that is not black, with even
//  edges. "dark(x, y)" says if a pixel is black. Empty: all of it is black.
QRect content_area(int width, int height, const std::function<bool(int x, int y)>& dark);
//  Keeps the cut of the stream steady, looked at once a second. A bigger cut
//  is taken at once, a smaller one after it was seen a few times in a row. A
//  black picture (a door, the start of a battle) changes nothing, and neither
//  does a scene that is black around its middle, unless it stays for a minute.
class ContentCrop{
public:
    //  The cut to use now, for a picture of "width" x "height" of which
    //  "found" is not black (content_area()).
    QRect update(int width, int height, const QRect& found);
    void reset(){ m_size = QSize(); }
private:
    //  How many times in a row: a smaller cut; a cut that is no message in
    //  passing; and one that is most likely no game but a dark scene.
    static constexpr int QUICK = 3;
    static constexpr int STAYS = 10;
    static constexpr int SLOW = 60;

    QSize m_size;
    QRect m_used;       //  the cut now
    QRect m_game;       //  the edges of the game, once known
    QRect m_seen;       //  what was seen "m_count" times in a row
    int m_count = 0;
};


//  A line of the chat column.
struct ChatLine{
    std::string id;         //  Twitch's id of the message (CLEARMSG)
    std::string login;
    QString name;
    QString text;
    QColor color;
};
//  The chat column: the newest lines at the bottom, as many as fit.
//  "top": the cards lie over the column down to there (pixels from its
//  top), so no line is drawn above it (MajorLOL, 13 December 2026: lines ran
//  under the cards, cut in half). A line that does not fit whole is left
//  out, the oldest first; a long one is cut after a few lines with "...".
//  "scale": of the text (SceneParts::scale; 0: from the height).
QImage draw_chat(const std::vector<ChatLine>& lines, const QString& channel, bool connected, const QSize& size, int top = 0, double scale = 0);
//  How far down "image" has something on it: the row under its lowest
//  pixel that is not transparent (0 when it is all transparent).
int drawn_bottom(const QImage& image);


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
    PoolThread m_thread;
};


//  Lays "layer" (premultiplied ARGB, or any format of QImage) over an NV12
//  picture with its top left corner at "left", "top" (made even), BT.709
//  limited range. What falls outside the picture is left out. "fast": with AVX2,
//  where the processor has it (the same numbers; the test compares both).
void blend_nv12(
    const QImage& layer, int left, int top,
    uint8_t* luma, int luma_stride, uint8_t* chroma, int chroma_stride,
    int width, int height, bool fast = true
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
