/*  AIPlaysAll Nintendo 3DS: the picture from HzMod and ChirunoMod
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  NTR-HR, the other program for the picture, is made for the New 3DS and the
 *  New 2DS. On an older 3DS or 2DS these two give a picture, over one TCP
 *  connection to port 6464 of the 3DS:
 *
 *    HzMod       by Sono. Its builds since August 2017 send the top screen
 *                only.
 *    ChirunoMod  by ChainSwordCS, what HzMod became. Both screens, also on an
 *                older 3DS or 2DS.
 *
 *  They take other commands on the same port, and neither says which of the two
 *  it is: a wrong command closes the connection (AIPlaysAll_3DSLink.cpp tries the
 *  one, then the other).
 *
 *  A screen comes turned on its side. A New 3DS sends it whole, an older one in
 *  eight strips: the first 50 columns of the top screen (40 of the lower one),
 *  the next 50, and so on. JPEG, or TGA from HzMod for a game that draws in 16
 *  bits a pixel. In the JPEG pictures red and blue are exchanged.
 *
 *  Written here from the descriptions of both protocols in the wikis of Chokistream
 *  and ChirunoMod and from what their open clients do; no code of theirs is in it.
 *
 *  Experimental: only tried against a made-up 3DS.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSHzMod_H
#define PokemonAutomation_AIPlaysAll_3DSHzMod_H

#include <stdint.h>
#include <atomic>
#include <thread>
#include <QByteArray>
#include <QImage>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


constexpr int HZMOD_PORT = 6464;

enum class HzKind{
    HZMOD,
    CHIRUNOMOD,
};

//  What starts the pictures, as JPEG of this quality (1 to 100): the top screen
//  from HzMod, both screens from ChirunoMod.
QByteArray hz_start(HzKind kind, int quality);
//  The goodbye. Empty for HzMod, which has none.
QByteArray hz_goodbye(HzKind kind);


//  A message of the 3DS.
struct HzPacket{
    uint8_t type = 0;
    //  ChirunoMod only: what kind of picture, and which strip.
    uint8_t flags = 0;
    uint8_t strip = 0;
    QByteArray data;
};
enum class HzRead{
    MORE,       //  not there as a whole yet
    PACKET,
    NONSENSE,   //  no message is this long: the other program, or none of the two
};
//  Takes the first message off "buffer".
HzRead take_hz_packet(HzKind kind, QByteArray& buffer, HzPacket& packet);


//  Puts the strips together.
class HzScreens{
public:
    explicit HzScreens(HzKind kind)
        : m_kind(kind)
    {}

    //  True when this message ends a picture of a screen: "top" says of which
    //  one, "picture" is that screen upright (400 or 320 x 240), and "since_ms" is
    //  the "now_ms" of its first strip (all of it is as the 3DS showed it after
    //  that).
    bool add(const HzPacket& packet, int64_t now_ms, bool& top, QImage& picture, int64_t& since_ms);

private:
    bool strip_of(const HzPacket& packet, bool& top, int& column, QImage& strip);

    struct Screen{
        QImage picture;
        int next = -1;          //  the column where the next strip begins, -1: wait for a first one
        int64_t since_ms = 0;
    };
    const HzKind m_kind;
    Screen m_screens[2];        //  0: the lower screen, 1: the top
    int m_formats[2] = {1, 1};  //  HzMod: how the game draws, for TGA
};


//  A TGA picture of these programs (BGR, run-length encoded), as it comes: on its
//  side. "format" is how the 3DS keeps its pixels: 0 RGBA8, 1 RGB8, 2 RGB565, 3
//  RGB5A1, 4 RGBA4. Null when it is cut off or something else.
QImage hz_tga(const QByteArray& data, int format);


//  For the tests: one of the two programs as an older 3DS runs it, on port 6464 of
//  this computer, with made-up screens. A command that it does not know closes the
//  connection, and it serves one connection at a time.
class MadeUpHzMod{
public:
    explicit MadeUpHzMod(HzKind kind);
    ~MadeUpHzMod();

    //  False: another program has the port.
    bool listening() const{ return m_listening; }
    int connections() const{ return m_connections; }

private:
    void run();

    const HzKind m_kind;
    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_ready{false};
    std::atomic<bool> m_listening{false};
    std::atomic<int> m_connections{0};
    std::thread m_thread;
};


void add_tests_ThreeDSHzMod(UnitTestDatabase& database);


}
}
}
#endif
