/*  AIPlaysAll Nintendo 3DS: the picture from ChirunoMod
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  NTR-HR, the other program for the picture, is made for the New 3DS and the
 *  New 2DS. On an older 3DS or 2DS, ChirunoMod (by ChainSwordCS) sends both
 *  screens, over one TCP connection to port 6464 of the 3DS. Another program for
 *  the picture can have that port too: it gives none here, and closes the
 *  connection.
 *
 *  A screen comes turned on its side. A New 3DS sends it whole, an older one in
 *  eight strips: the first 50 columns of the top screen (40 of the lower one),
 *  the next 50, and so on. In the JPEG pictures red and blue are exchanged.
 *
 *  Written here from the description of the protocol in the wikis of ChirunoMod
 *  and Chokistream and from what their open clients do; no code of theirs is in
 *  it.
 *
 *  Experimental: only tried against a made-up 3DS.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSChiruno_H
#define PokemonAutomation_AIPlaysAll_3DSChiruno_H

#include <stdint.h>
#include <atomic>
#include <QByteArray>
#include <QImage>
#include "AIPlaysAll_PoolThread.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


constexpr int CHIRUNO_PORT = 6464;

//  ChirunoMod (0.2.2) takes a connection, and looks every tenth of a second whether
//  it has begun. One that is over before it looks never has: then it waits forever,
//  the LED of the 3DS goes on flashing yellow and purple, and only turning the 3DS
//  off and on helps. So each connection stays open for a moment, also when nobody
//  needs it any more: this long after its first bytes, which show that it was
//  taken, or after it was made when none came.
constexpr int CHIRUNO_STAY_MS = 500;
constexpr int CHIRUNO_STAY_SILENT_MS = 1500;

//  What starts the pictures of both screens, as JPEG of this quality (1 to 100).
QByteArray chiruno_start(int quality);
QByteArray chiruno_goodbye();


//  A message of the 3DS.
struct ChirunoPacket{
    uint8_t type = 0;
    //  What kind of picture, and which strip.
    uint8_t flags = 0;
    uint8_t strip = 0;
    QByteArray data;
};
enum class ChirunoRead{
    MORE,       //  not there as a whole yet
    PACKET,
    NONSENSE,   //  no message is this long: it is another program
};
//  Takes the first message off "buffer".
ChirunoRead take_chiruno_packet(QByteArray& buffer, ChirunoPacket& packet);


//  Puts the strips together.
class ChirunoScreens{
public:
    //  True when this message ends a picture of a screen: "top" says of which
    //  one, "picture" is that screen upright (400 or 320 x 240), and "since_ms" is
    //  the "now_ms" of its first strip (all of it is as the 3DS showed it after
    //  that).
    bool add(const ChirunoPacket& packet, int64_t now_ms, bool& top, QImage& picture, int64_t& since_ms);

private:
    struct Screen{
        QImage picture;
        int next = -1;          //  the column where the next strip begins, -1: wait for a first one
        int64_t since_ms = 0;
    };
    Screen m_screens[2];        //  0: the lower screen, 1: the top
};


//  A TGA picture of ChirunoMod (BGR, run-length encoded), as it comes: on its
//  side. "format" is how the 3DS keeps its pixels: 0 RGBA8, 1 RGB8, 2 RGB565, 3
//  RGB5A1, 4 RGBA4. Null when it is cut off or something else.
QImage chiruno_tga(const QByteArray& data, int format);


//  For the tests: ChirunoMod as an older 3DS runs it, on port 6464 of this computer,
//  with made-up screens. It serves one connection at a time, and hangs on one that
//  is over within a tenth of a second, as ChirunoMod does (see CHIRUNO_STAY_MS).
//  "another_program": one on the same port that does not know these commands, and
//  closes the connection.
class MadeUpChiruno{
public:
    explicit MadeUpChiruno(bool another_program = false);
    ~MadeUpChiruno();

    //  False: another program has the port.
    bool listening() const{ return m_listening; }
    int connections() const{ return m_connections; }
    //  A connection was over too soon: it answers nobody any more.
    bool hangs() const{ return m_hangs; }

private:
    void run();

    const bool m_another_program;
    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_ready{false};
    std::atomic<bool> m_listening{false};
    std::atomic<bool> m_hangs{false};
    std::atomic<int> m_connections{0};
    PoolThread m_thread;
};


void add_tests_ThreeDSChiruno(UnitTestDatabase& database);


}
}
}
#endif
