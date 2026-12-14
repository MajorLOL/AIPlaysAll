/*  AIPlaysAll Remote Play: viewers of the Twitch chat play along
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A viewer types !join in the chat and gets in line; on their turn they
 *  get a whisper with the link of co-op (AIPlaysAll_RemotePlay.h) and a code
 *  of their own, and play player 2, 3 or 4 for a few minutes. Then the next
 *  one (MajorLOL, 14 December 2026). Experimental: not tried on a stream or
 *  a console yet.
 *
 *  Against misuse:
 *
 *    - The link and the code never go in the chat: only by whisper, to the
 *      viewer whose turn it is. When Twitch will not whisper them (they take
 *      no whispers from strangers), the chat is told that, without the link,
 *      and the next one gets the turn.
 *    - The code joins one time (Invite with "once"): passed on, or the page
 *      loaded again, it does not get in. It ends with the turn.
 *    - A turn ends after its minutes, after the viewer did not join in time,
 *      or after their connection was gone for 30 seconds.
 *    - A ban or a timeout in the chat (CLEARCHAT) takes the viewer out of
 *      the line and ends their turn, and they cannot join again until the
 *      program is closed; so does "Kick" in the panel, or !kick <name> of a
 *      moderator.
 *    - Off each time the program starts; the streamer turns it on in the
 *      panel Co-op, and chooses which players the chat may play.
 *    - Optionally only subscribers, VIPs and moderators.
 *    - Players over the internet never press HOME or Capture unless the
 *      panel allows it, and nothing of player 2 reaches the console while a
 *      program runs on it (as for every player over the internet).
 *
 *  The commands (English, as the others of the chat):
 *      !join (!play)   in line
 *      !leave          out of line, or the end of one's own turn
 *      !queue (!line)  who plays and who waits
 *      !coop           how it works
 *      !kick <name>    moderators: out, until the program is closed
 *
 *  It reads the chat with the account of the saved Twitch token (the panel
 *  Twitch), which needs the scope user:manage:whispers and a verified phone
 *  number for the whispers.
 *
 *  It also writes who plays players 2 to 4 for the stream's co-op card
 *  (DirectStream::write_coop_status()), with or without the chat.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RemotePlayChat_H
#define PokemonAutomation_AIPlaysAll_RemotePlayChat_H

#include <stdint.h>
#include <deque>
#include <functional>
#include <set>
#include <string>
#include <vector>
#include <QString>
#include "AIPlaysAll_RemotePlay.h"
#include "AIPlaysAll_Twitch.h"

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{


//  ---- the rules of the turns (no Qt: for the test)

struct TurnRules{
    int turn_minutes = 5;           //  1 to 30
    int join_seconds = 120;         //  to open the link after the whisper
    int lost_seconds = 30;          //  the connection gone this long: the turn ends
    bool members_only = false;      //  subscribers, VIPs and moderators
    size_t line_max = 30;
};

struct ChatViewer{
    std::string login;              //  lower case
    std::string name;               //  as shown
    std::string user_id;            //  Twitch's, for the whisper
};

struct TurnAction{
    enum class Kind{
        SAY,        //  "text" in the chat
        INVITE,     //  open the seat for "viewer" and whisper the link and code
        CLOSE,      //  end the seat's invitation and its player
    };
    Kind kind = Kind::SAY;
    int seat = -1;
    ChatViewer viewer;
    std::string text;
};

enum class TurnPhase{
    FREE,
    INVITING,       //  the seat opens; the whisper goes out
    INVITED,        //  whispered: waiting for the viewer to join
    PLAYING,
};
struct SeatTurn{
    TurnPhase phase = TurnPhase::FREE;
    ChatViewer viewer;
    int64_t since = 0;
    int64_t ends_at = 0;            //  INVITED: by when to join; PLAYING: the end of the turn
    int64_t lost_since = 0;         //  PLAYING: when the connection went (0: there)
};

class ViewerTurns{
public:
    void set_rules(const TurnRules& rules);
    const TurnRules& rules() const{ return m_rules; }
    //  The seats the chat may hand out: bit 0 = player 2, bit 1 = player 3,
    //  bit 2 = player 4.
    void set_seats(uint32_t mask){ m_seats = mask; }
    uint32_t seats() const{ return m_seats; }

    //  A message of the chat ("user_id": the tag of Twitch).
    std::vector<TurnAction> handle(const Twitch::ChatMessage& message, const std::string& user_id, int64_t now);
    //  A ban or timeout in the chat (CLEARCHAT with a name).
    std::vector<TurnAction> banned(const std::string& login);
    //  "Kick" in the panel, or !kick of a moderator: out until the program
    //  is closed.
    std::vector<TurnAction> kick(const std::string& login);
    //  About each second. "seat_free(seat)": the chat may hand out the seat now
    //  (it is in the panel, no gamepad of this computer plays it, and no
    //  invitation of the streamer is open on it). "connected(seat)": the
    //  player on it is connected.
    std::vector<TurnAction> tick(
        int64_t now,
        const std::function<bool(int seat)>& seat_free,
        const std::function<bool(int seat)>& connected
    );
    //  The whisper of an INVITE went out, or not ("viewer_problem": Twitch
    //  would not whisper this viewer; otherwise the link or the token did
    //  not work, and the viewer stays first in line).
    std::vector<TurnAction> whispered(int seat, bool sent, bool viewer_problem, int64_t now);
    //  Off: every turn ends, the line is emptied.
    std::vector<TurnAction> stop();

    const std::deque<ChatViewer>& line() const{ return m_line; }
    const SeatTurn& seat(int seat) const;
    bool is_kicked(const std::string& login) const{ return m_kicked.count(login) != 0; }
    const std::set<std::string>& kicked() const{ return m_kicked; }
    //  Lets a kicked viewer join again (the panel).
    void forgive(const std::string& login){ m_kicked.erase(login); }

private:
    void end_turn(int seat, const std::string& line, std::vector<TurnAction>& out);
    int place_in_line(const std::string& login) const;
    int seat_of(const std::string& login) const;
    std::string queue_text(int64_t now) const;

private:
    TurnRules m_rules;
    uint32_t m_seats = 1;
    std::deque<ChatViewer> m_line;
    SeatTurn m_turns[SEATS];
    std::set<std::string> m_kicked;
    //  After the link could not be made: no new turn before this.
    int64_t m_pause_until = 0;
};

//  The whisper of a turn: the link, the code, and the rules.
std::string turn_whisper(
    const std::string& channel, int player, const std::string& link, const std::string& code,
    const TurnRules& rules
);
//  The answer to !coop.
std::string coop_help(const TurnRules& rules);


//  ---- the turns themselves (the window's thread)

//  Starts the timer that writes who plays for the stream's co-op card, and
//  runs the turns while they are on. Called as the co-op service starts.
void start_chat_turns_timer();
//  Off, and the chat closed (as the window closes).
void stop_chat_turns();
//  The part of the panel Co-op for the chat.
QWidget* make_chat_turns_box(QWidget* parent);

//  The checks of --setup-test.
int run_chat_turns_self_check(QString& log);


}
}
}
#endif
