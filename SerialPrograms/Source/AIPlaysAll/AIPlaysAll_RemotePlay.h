/*  AIPlaysAll Remote Play: a second player over the internet
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Player 1 plays with a controller of their own in the console; the board is
 *  the second controller, and a friend somewhere else plays it from a browser
 *  (MajorLOL, 14 December 2026). Experimental: not tried on a console or over
 *  the internet yet.
 *
 *  The fastest way there is the one cloud gaming takes: WebRTC, peer to peer
 *  over UDP (libdatachannel, cmake/DataChannel.cmake):
 *
 *    - The friend opens a link and gives the code. The page makes a WebRTC
 *      offer and posts it, with the code, to a small web server of this
 *      program that listens on 127.0.0.1 only; a Cloudflare quick tunnel
 *      (cloudflared, outgoing only, no port opened in the router) gives that
 *      server an https address. The answer goes back the same way. After that
 *      the tunnel carries nothing: browser and program talk directly.
 *    - The controller: a data channel without order and without resending.
 *      Each message is the whole state of the pad (decode_pad()), so a lost one
 *      costs nothing: the next one, at most 50 ms later, has it all. It goes
 *      straight to the board of the program that is open (set_target()), not
 *      through a virtual gamepad.
 *    - The picture of the capture card (offer(), from CardFeed::offer()): H.264
 *      of up to 60 pictures a second from the video chip (QuickSync through
 *      Media Foundation on Windows; AIPlaysAll_RemotePlayH264), on a channel
 *      that keeps the order, unpacked by the browser's WebCodecs. While the
 *      line is behind, the next picture is not made at all, so nothing waits
 *      in a queue. A browser without WebCodecs, or one that cannot show it,
 *      gets a JPEG of each frame on a channel without order instead.
 *    - The sound of the capture card: pieces of 20 ms (Opus, or PCM for a
 *      browser without Opus) on a channel without order and without resending
 *      (AIPlaysAll_RemotePlayAudio); the page plays them about 40 ms after
 *      they come.
 *
 *  Security (MajorLOL, 14 December 2026: "kijk ook naar de veiligheid"):
 *
 *    - The code: 10 characters, about 49 bits, made by the system's random
 *      generator, compared in constant time. It is in the part of the link
 *      after "#", which the browser does not send to any server (Cloudflare
 *      does not see it in an address); the page posts it in the body.
 *    - Ten wrong codes and the invitation is withdrawn for everybody (behind
 *      the tunnel every request comes from 127.0.0.1, so a lock per address
 *      would not hold); unused, it ends after 30 minutes; Stop ends it at once.
 *    - The server answers two pages and one POST, nothing else: none of the
 *      program's settings, logs or other pages. Its answers forbid other sites
 *      to frame or script it (Content-Security-Policy), the POST must come
 *      from the page itself (Origin) as JSON, at most 32 KB.
 *    - The connection is encrypted (DTLS); its fingerprint comes with the
 *      answer over https, so nobody in between can take it over.
 *    - Player 2 works the controller and nothing else; HOME and Capture are
 *      left out unless the host allows them (the HOME menu has the shop and
 *      the console's settings). While a program runs on the console, nothing
 *      of player 2 reaches it.
 *    - What goes out: the addresses of this computer on the home network are
 *      taken out of the answer; the public address is seen by player 2, as in
 *      every peer-to-peer game.
 *    - cloudflared is a pinned release, checked with its SHA-256 before every
 *      start, and runs only while the invitation is open.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RemotePlay_H
#define PokemonAutomation_AIPlaysAll_RemotePlay_H

#include <stdint.h>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <QString>
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"

class QVideoFrame;
class QWidget;

namespace PokemonAutomation{

class ControllerInputState;

namespace AIPlaysAll{
namespace RemotePlay{


//  ---- the controller over the wire

//  A message of the channel "pad": 16 bytes, little-endian.
//      0       1: the state of the pad
//      1       version, 1
//      2-3     a number that counts up (older ones are left out)
//      4-7     the buttons, as NintendoSwitch::Button
//      8       the d-pad, as NintendoSwitch::DpadPosition (8: none)
//      9-12    left x, left y, right x, right y, -127 to 127 (y: up)
//      13-15   0
//  A ping is 2 and 8 bytes of the page's own (16 in all is not needed: 9);
//  the program sends it back as 3 with the same bytes.
constexpr size_t PAD_MESSAGE_SIZE = 16;
constexpr uint8_t PAD_STATE = 1;
constexpr uint8_t PAD_PING = 2;
constexpr uint8_t PAD_PONG = 3;
//  One byte alone: the browser asks for a key frame of the H.264 picture (4),
//  or for JPEG because it cannot show the H.264 (5).
constexpr uint8_t PAD_KEY = 4;
constexpr uint8_t PAD_JPEG = 5;
//  ... or for the sound as PCM, because it cannot unpack Opus (6).
constexpr uint8_t PAD_PCM = 6;
//  The page tells the delay it measured (the round trip of a ping): 7 and
//  the milliseconds as 16 bits, little end first (3 bytes).
constexpr uint8_t PAD_DELAY = 7;

struct PadPacket{
    uint16_t sequence = 0;
    uint32_t buttons = 0;
    uint8_t dpad = 8;
    int8_t left_x = 0;
    int8_t left_y = 0;
    int8_t right_x = 0;
    int8_t right_y = 0;
};

//  False: not a state of the pad (wrong size, type, version or d-pad).
bool decode_pad(const uint8_t* data, size_t size, PadPacket& packet);
std::vector<uint8_t> encode_pad(const PadPacket& packet);
//  "sequence" came after "last" (with the wrap at 65536).
bool is_newer(uint16_t sequence, uint16_t last);
//  The buttons player 2 may press: those of a Pro Controller, without HOME and
//  Capture unless "allow_home".
uint32_t allowed_buttons(bool allow_home);
NintendoSwitch::ProControllerState pad_state(const PadPacket& packet, bool allow_home);


//  ---- the code

//  "ABCDE-FGHJK": 10 of 31 letters and digits that are not mistaken for each
//  other (no 0/O, 1/I/L).
std::string make_code();
//  Upper case, without spaces and dashes.
std::string clean_code(const std::string& code);
//  The same code, compared in constant time.
bool same_code(const std::string& a, const std::string& b);

enum class CodeCheck{
    OK,
    WRONG,
    WITHDRAWN,      //  ten wrong codes
    EXPIRED,        //  30 minutes without a player
    NONE,           //  no invitation open
    USED,           //  a code for one join (a viewer's turn) that joined already
};

class Invite{
public:
    static constexpr int MAX_WRONG = 10;
    static constexpr int64_t UNUSED_MS = 30 * 60 * 1000;

    //  "once": the code joins one time only (the turn of a viewer of the
    //  chat, who might pass the link on): the page loaded again does not
    //  get back in.
    void open(const std::string& code, int64_t now_ms, bool once = false);
    void close();
    bool is_open() const{ return !m_code.empty(); }
    const std::string& code() const{ return m_code; }
    //  A player joined (the 30 minutes no longer count).
    void used(){ m_used = true; }
    CodeCheck check(const std::string& code, int64_t now_ms);
    int wrong() const{ return m_wrong; }

private:
    std::string m_code;
    int64_t m_opened_ms = 0;
    int m_wrong = 0;
    bool m_withdrawn = false;
    bool m_used = false;
    bool m_once = false;
};


//  ---- the answer that goes out

//  The answer without the candidates of this computer's own network (10.x,
//  172.16-31.x, 192.168.x, 169.254.x, fc00::/7, fe80::/10).
std::string without_local_candidates(const std::string& sdp);
bool is_private_address(const std::string& address);


//  ---- the web server (127.0.0.1)

struct HttpRequest{
    std::string method;
    std::string path;
    std::map<std::string, std::string> headers;     //  names in lower case
    std::string body;
};
//  A request out of the bytes read so far. 0: more is needed; 1: "request"
//  is whole; -1: not one this server takes (too large, malformed).
int parse_request(const std::string& bytes, HttpRequest& request);

struct HttpResponse{
    int status = 200;
    std::string content_type;
    std::string body;
};
//  The bytes of a response, with the headers of security.
std::string http_bytes(const HttpResponse& response);
//  The POST /offer comes from the page itself: its Origin is the address of
//  the Host it was sent to.
bool same_origin(const HttpRequest& request);
//  GET / and /p2.js; whatever else, but the POST, is 404 (405 for another method).
//  False for the POST /offer, which the server answers itself.
bool static_response(const HttpRequest& request, HttpResponse& response);


//  ---- the boards

//  The seats over the internet: player 2 (seat 0) plays the board of the
//  program that is open; players 3 and 4 (seats 1 and 2) each a board of their
//  own, chosen in the panel (MajorLOL, 14 December 2026). A Switch gives each
//  board the next player number in the order they connect; Change Grip/Order
//  sets it.
constexpr int SEATS = 3;

//  What gets the state of player 2's pad: the controller of the program that
//  is open (MainWindow sets it when a program opens and clears it before it
//  closes). Returns why it was not sent, empty when it was.
using Target = std::function<std::string(const ControllerInputState& state)>;
void set_target(Target target);
void clear_target();
//  Without a program, player 2 plays the board of this installation (the one
//  the setup page shows) while invited or with a gamepad here (MajorLOL,
//  15 December 2026). A program is about to open: that board is let go first
//  (Windows gives a port to one program at a time), and stays let go a few
//  seconds, until the program has set its own.
void release_installation_board();
//  A program runs on the console: nothing of player 2 reaches it.
void set_busy(bool busy);

//  A picture of the capture card (CardFeed::offer()). Any thread; returns at once.
void offer(const QVideoFrame& frame);


//  ---- the panel

QWidget* make_remote_play_panel(QWidget* parent);
//  The invitation is open (for the window: closing it ends the invitation).
bool is_active();
void stop_all();
//  For the top bar, players 2, 3 and 4: -1 not used, 0 not active yet, 1 active
//  (the board answers and the player is connected). GUI thread.
std::vector<int> coop_lights();

//  The delay of each player (players 2, 3 and 4), for the run health: for a
//  friend over the internet the round trip of the line as their page measures
//  it, for a gamepad here the time from the gamepad to the board (half the
//  8 ms between two readings, and what the board takes to take a state).
struct CoopDelay{
    enum class Kind{ NONE, INTERNET, GAMEPAD };
    Kind kind = Kind::NONE;
    double ms = -1;     //  -1: not known (yet)
};
void coop_delays(CoopDelay out[SEATS]);

//  For a test with a real browser on this computer: the invitation without
//  the tunnel, whose page keeps the local addresses. The port of the page.
uint16_t start_local_for_test(std::string& code);
//  And then a seat more (1 = player 3, 2 = player 4) with a board of the
//  test's own. Its code.
std::string open_seat_for_test(int seat, Target target);

//  ---- for the turns of the chat's viewers (AIPlaysAll_RemotePlayChat.h)
//
//  All on the window's thread. A seat is 0 for player 2, 1 and 2 for
//  players 3 and 4.

//  The controller of the seat is in the panel (player 2 always).
bool seat_added(int seat);
//  A gamepad of this computer plays the seat.
bool seat_has_gamepad(int seat);
//  An invitation of the seat is open.
bool seat_invited(int seat);
//  Opens an invitation for the seat with a new code that joins once (and
//  the tunnel, if it is not open yet); one that was open ends.
void open_seat_once(int seat);
//  Ends the invitation of the seat and its player.
void close_seat(int seat);
//  The link of the invitations, without the code; empty while the tunnel is
//  being made.
std::string invitation_link();
//  Why the invitations could not be made (empty: they could).
std::string invitation_error();
std::string seat_code(int seat);
//  The player over the internet is connected.
bool seat_connected(int seat);
//  The round trip to that player in milliseconds (-1: not known yet).
int seat_delay_ms(int seat);


//  The checks of --setup-test: the wire, the code, the server, and, in a build
//  with libdatachannel, a whole connection on this computer.
int run_remote_play_self_check(QString& log);


}
}
}
#endif
