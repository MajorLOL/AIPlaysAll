/*  AIPlaysAll: mGBA built into the program (experimental)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Runs a Game Boy, Game Boy Color or Game Boy Advance game in the program
 *  itself with libmgba (AIPlaysAll_MgbaCore), so no separate mGBA and no
 *  bridge.lua are needed.
 *  It speaks the same line protocol as bridge.lua (MgbaLink v1,
 *  mGBA/PROTOCOL.md) on 127.0.0.1, so the existing mGBA controller, video
 *  source, frame pacing and the FRLG memory reader work on it unchanged. The
 *  video source of the same program takes the pictures straight from memory
 *  instead of through FRAME's PNG file.
 *
 *  The emulator runs on its own thread. Without a client, or while the
 *  client has not sent GRANT, it runs at the GBA's own speed (59.7275 frames
 *  a second) times "speed" (0 = as fast as the computer can). With GRANT it
 *  runs to the granted frame and waits there, as bridge.lua does.
 *
 *  It listens on the first free port from 47811 (bridge.lua in a real mGBA
 *  uses 47801..47810, so both can run at once). The video source publishes
 *  the connection under the mGBA controller's default address, so that
 *  controller works without typing a port.
 *
 *  Differences with bridge.lua 0.2: HELLO says "builtin-<libmgba version>";
 *  without a client the keys are released (there is no mGBA window with a
 *  keyboard); a second client is closed without "ERR busy".
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MgbaBuiltIn_H
#define PokemonAutomation_AIPlaysAll_MgbaBuiltIn_H

#include <stdint.h>
#include <chrono>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Sockets/AbstractServerSocket.h"
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
class ThreadPool;
class UnitTestDatabase;
namespace AIPlaysAll{

class MgbaCore;


class MgbaBuiltIn final : private AbstractServerSocket::Listener{
public:
    static constexpr uint16_t FIRST_PORT = 47811;
    static constexpr uint16_t PORT_TRIES = 10;

    struct Options{
        //  The game (UTF-8). Its save goes next to it as .sav (as in mGBA),
        //  unless "save_path" is given.
        std::string rom_path;
        std::string save_path;

        //  Instead of a file: a game in memory, with a save in memory (tests).
        std::vector<uint8_t> rom_bytes;

        //  Off: no socket, only the client in this program
        //  (attach_local_client()).
        bool listen = true;

        uint16_t first_port = FIRST_PORT;
        uint16_t port_tries = PORT_TRIES;
        //  Then this many random ports in 20000..31999 (in case Windows
        //  reserved the block above).
        uint16_t random_port_tries = 10;

        //  Speed while no client paces it: 1 = the GBA's own, 2 = twice as
        //  fast, 0 = as fast as possible.
        double speed = 1.0;

        //  Paced: a wait for GRANT longer than this drops the grant and runs
        //  free (as bridge.lua's stall limit). 0 = no limit.
        std::chrono::seconds stall_limit = std::chrono::seconds(30);

        //  FRAME writes the picture here as a PNG; empty = the file the
        //  client names, or else aiplaysall-mgba-<port>.png in the temporary
        //  folder.
        std::string frame_path;
    };

    //  A finished frame: its number and width x height pixels, 0xAARRGGBB
    //  (Game Boy Advance: 240 x 160, Game Boy and Game Boy Color: 160 x 144).
    struct Frame{
        uint64_t number = 0;
        size_t width = 0;
        size_t height = 0;
        std::shared_ptr<const std::vector<uint32_t>> pixels;
    };

public:
    //  Loads the game and starts listening and running. On failure,
    //  error() says why and nothing runs.
    MgbaBuiltIn(Logger& logger, ThreadPool& thread_pool, Options options);
    ~MgbaBuiltIn();
    MgbaBuiltIn(const MgbaBuiltIn&) = delete;
    MgbaBuiltIn& operator=(const MgbaBuiltIn&) = delete;

    const std::string& error() const{ return m_error; }
    bool ok() const{ return m_error.empty(); }

    uint16_t port() const{ return m_port; }
    //  "127.0.0.1:<port>", or "this program" without a socket.
    std::string address() const;

    const std::string& rom_path() const{ return m_options.rom_path; }
    const std::string& game_code() const{ return m_game_code; }
    const std::string& game_title() const{ return m_game_title; }

    //  The last finished frame (no pixels before the first one).
    Frame latest_frame() const;

    //  Frames run since the start, and how many a second over the last
    //  second or so (for the log and the tests).
    uint64_t frames_run() const;

    //  Runs a command line as if a client had sent it and returns the reply
    //  (for the tests; the program goes through the socket).
    std::string command(std::string_view line);

    //  A client in this program, without the socket: until it says "BYE",
    //  command() is that client. The emulator has one client at a time: false
    //  if there is one already.
    bool attach_local_client();

    //  The cartridge's save as it is now (see MgbaCore::save_data()).
    std::vector<uint8_t> save_data() const;
    //  The same of the player's own game, also while it is put aside.
    std::vector<uint8_t> players_save_data() const;

    //  The game's memory, without the side effects of a real read.
    std::vector<uint8_t> read_memory(uint32_t address, size_t bytes) const;

    //  Changes the speed while no client paces it (see Options::speed).
    void set_speed(double speed);

    //  Puts the game that runs aside, exactly where it is, and starts the same
    //  game anew in its place, with a save of its own in "save_path" (not the
    //  player's). For a program that starts over from save states of its own
    //  (a LOAD writes over the save too). The controller and the video source
    //  notice nothing: the frame numbers go on. Returns an empty string, or
    //  what went wrong (then the game that ran still runs).
    std::string set_aside(const std::string& save_path);
    //  The game that was put aside goes on where it was. Nothing if none is.
    void bring_back();
    bool is_set_aside() const;

private:
    struct KeysEntry{
        uint64_t frame;
        uint16_t mask;
    };

    virtual void on_listen_finished(const std::string& error_message) override;
    virtual void on_connect(AbstractServerSocket::ConnectionPtr connection) override;
    virtual void on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes) override;
    virtual void on_disconnect(AbstractServerSocket::ConnectionPtr connection, const std::string& error_message) override;

    std::string listen();
    void run_loop();

    //  m_lock held.
    std::string handle_line_locked(std::string_view line, bool& bye);
    void drop_client_locked(const std::string& reason);
    void take_place_locked(std::unique_ptr<MgbaCore>& core);
    void apply_due_locked(uint64_t frame);
    //  "asked": the file the client named with FRAME, or empty. Only a .png:
    //  other programs on this computer can connect too.
    std::string frame_path(const std::string& asked) const;

private:
    Logger& m_logger;
    Options m_options;
    std::string m_error;
    uint16_t m_port = 0;
    std::string m_game_code;
    std::string m_game_title;

    mutable Mutex m_lock;
    ConditionVariable m_cv;
    bool m_stopping = false;

    //  Everything below: m_lock.
    std::unique_ptr<MgbaCore> m_core;
    std::unique_ptr<MgbaCore> m_aside;
    std::optional<std::string> m_listen_result;
    AbstractServerSocket::ConnectionPtr m_client;
    bool m_local_client = false;
    std::string m_inbuf;
    std::optional<uint64_t> m_grant;
    WallClock m_stall_start;
    bool m_stalled = false;
    std::deque<KeysEntry> m_pending;
    std::optional<uint16_t> m_held;
    std::optional<uint64_t> m_applied_frame;
    std::optional<uint16_t> m_applied_mask;
    Frame m_latest;
    uint64_t m_frames_run = 0;
    bool m_reset_clock = true;

    std::unique_ptr<AbstractServerSocket> m_server;
    std::thread m_thread;
};



//  The program's one built-in mGBA, kept running while the video source
//  that started it is made again (Reset Video does not reset the game).
//  Starts it for "rom_path" if none runs for that game; a game that is
//  already running is returned as it is. Returns the error as the
//  emulator's error() if the game cannot be loaded. "save_path": where the
//  save is, empty for next to the game.
std::shared_ptr<MgbaBuiltIn> builtin_mgba(const std::string& rom_path, const std::string& save_path = "");

//  The built-in mGBA that runs, if any.
std::shared_ptr<MgbaBuiltIn> running_builtin_mgba();

//  Stops it (the game's own save is written as it goes). At the end of the
//  program.
void stop_builtin_mgba();


void add_tests_MgbaBuiltIn(UnitTestDatabase& database);


}
}
#endif
