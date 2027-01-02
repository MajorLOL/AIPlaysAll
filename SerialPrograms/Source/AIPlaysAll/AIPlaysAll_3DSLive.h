/*  AIPlaysAll Nintendo 3DS: its picture on the page, also without a program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The page of the games of the 3DS shows both screens for as long as it is there: also
 *  when no program plays, and while one plays that needs no picture (Shiny RNG). A
 *  program that takes the picture itself and the page share one connection
 *  (AIPlaysAll_3DSLink.h).
 *
 *  It begins by itself only when a game is open: an older 3DS or 2DS can freeze when a
 *  game opens while its picture is sent. That a game is open shows by the debugger of
 *  Luma3DS, which is turned on after the game (an older one starts again when a big
 *  game opens, and then it is off), or by a program that is in the game or has its
 *  picture. The person can also ask for it with the button. When nothing comes for a
 *  while it lets go, and looks again.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSLive_H
#define PokemonAutomation_AIPlaysAll_3DSLive_H

#include <stdint.h>
#include <functional>
#include <memory>
#include <mutex>
#include <QString>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_3DSLink.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


//  The picture of the 3DS of this installation, for its page.
ConsolePicture live_picture();
//  At the end of the window: lets the 3DS go.
void stop_live_picture();


//  How it is decided, step by step.
class LivePicture{
public:
    using State = ConsolePicture::State;

    //  (Made up in the tests.)
    struct World{
        //  The setting.
        std::function<bool()> on;
        std::function<QString()> host;
        //  A game is open on the 3DS. "playing": a program is open on the page, and it is
        //  not to be bothered.
        std::function<bool(const QString& host, bool playing)> game_is_open;
        std::function<ProgramPicture(const QString& host)> program;
        std::function<std::unique_ptr<Stream>(const QString& host)> stream;
    };
    explicit LivePicture(World world);

    //  Without a page for this long: it lets go.
    static constexpr int PAGE_GONE_MS = 10000;
    //  No picture after this long: nothing comes. Shorter once it came: the 3DS may be
    //  starting again, and a connection would be there when a game opens.
    static constexpr int FIRST_MS = 20000;
    static constexpr int STOPPED_MS = 8000;
    //  How often it looks whether a game is open.
    static constexpr int AGAIN_MS = 5000;

    //  The page is there.
    void page(int64_t now_ms, bool playing);
    //  The person asks for the picture now.
    void ask();
    State state() const;

    //  Every quarter of a second, always on the same thread.
    void tick(int64_t now_ms);
    void let_go();

private:
    void set(State state);

    const World m_world;

    mutable std::mutex m_lock;
    State m_state = State::WAITS;
    int64_t m_page_ms = -1;
    bool m_playing = false;
    bool m_asked = false;

    //  Of the thread of tick().
    std::unique_ptr<Stream> m_stream;
    QString m_host;
    uint64_t m_count = 0;
    int64_t m_last_ms = 0;
    int64_t m_next_ms = 0;
    //  The program before took its picture another way: that window may have the only
    //  connection of the 3DS.
    bool m_other_way = false;
};


void add_tests_ThreeDSLive(UnitTestDatabase& database);


}
}
}
#endif
