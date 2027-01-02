/*  AIPlaysAll Twitch: the channel itself
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the program does on the Twitch channel itself, next to its chat
 *  (experimental: not tried on a stream yet), with Twitch's API
 *  (api.twitch.tv/helix) and the token of "Log in with Twitch":
 *
 *    - As a story program starts: the category of the stream becomes the
 *      game ("Pokemon FireRed: AutoStory" -> "Pokemon FireRed/LeafGreen"),
 *      and the title the one of the panel Twitch, if one is set.
 *    - A stream marker at each badge, shiny, detour and rescue, so that
 *      they are easy to find in the video afterwards.
 *    - A clip of the last seconds at each badge and shiny.
 *    - Highlights (14 December 2026): a clip with a title of its own
 *      ("Zapdos caught! | Pokemon FireRed AutoStory") and a length that
 *      fits the moment, at each badge, each legendary Pokemon caught
 *      (the three birds, Mewtwo, the roaming dog, the ones of the Sevii
 *      Islands) and at the Champion. Never left out for "one a minute",
 *      and with "Clip links in the chat" the link goes in the chat as well.
 *      Twitch's API cannot upload a video or make a highlight of the past
 *      broadcast: the markers are there for the Highlighter of Twitch.
 *
 *  It needs the token of the channel's own account, with the scopes
 *  channel:manage:broadcast (title, category, markers) and clips:edit. A
 *  token without them, or of another account (a bot that answers in the
 *  chat), only gets a line in the tab Debug of the panel Twitch: the chat
 *  and the program go on as before. Markers and clips only work while the
 *  channel is live.
 *
 *  All of it runs on a thread of its own: the program never waits for
 *  Twitch.
 *
 *  No Qt in this header: programs of the games include it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TwitchChannel_H
#define PokemonAutomation_AIPlaysAll_TwitchChannel_H

#include <stdint.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{
namespace Twitch{


//  The scopes that "Log in with Twitch" asks for: the chat, and the channel.
extern const char* const TWITCH_LOGIN_SCOPES;


//  The title of a highlight's clip: "what | game" ("Zapdos caught! |
//  Pokemon FireRed AutoStory"), on one line, at most 100 bytes (Twitch's
//  limit for a clip's title). Without a game: "what" alone.
std::string clip_title(const std::string& what, const std::string& game);
//  The length Twitch is asked for: 5 to 60 seconds (Twitch's own limits).
int clip_seconds(int seconds);
//  The line in the chat for a clip: "Clip: <title> https://clips.twitch.tv/<id>".
std::string clip_chat_line(const std::string& title, const std::string& id);


//  While a program of a game runs: sets the category and the title of the
//  stream at the start, and makes markers and clips (the options of the
//  panel Twitch, global_twitch_settings()). "game" is what the program
//  calls itself ("Pokemon FireRed: AutoStory"); the badges of a story
//  program with that name are marked and clipped by this itself.
//  One at a time: a second one makes the first quiet.
class ChannelActions{
public:
    ChannelActions(Logger& logger, std::string game);
    ~ChannelActions();
    ChannelActions(const ChannelActions&) = delete;
    void operator=(const ChannelActions&) = delete;

    //  A stream marker ("Shiny: a shiny Pidgey").
    void marker(const std::string& what);
    //  A clip of the last seconds (at most one a minute), with a marker.
    void clip(const std::string& what);
    //  A highlight: a marker and a clip of the last "seconds" (5 to 60),
    //  titled clip_title(what, game), not held back by "one a minute".
    void highlight(const std::string& what, int seconds);

private:
    struct Job{
        bool info = false;
        bool clip = false;
        bool highlight = false;
        int seconds = 0;
        std::string text;
    };
    void add(Job job);
    void run();

private:
    Logger& m_logger;
    const std::string m_game;
    const std::string m_channel;
    const bool m_info;
    const std::string m_title;
    const bool m_markers;
    const bool m_clips;
    const bool m_clip_chat;

    std::mutex m_lock;
    std::condition_variable m_cv;
    bool m_stopping = false;
    std::deque<Job> m_jobs;
    PoolThread m_thread;
};

//  A whisper from the account of the saved token to a viewer (Twitch's
//  user id, the tag "user-id" of their messages), with Twitch's API
//  (helix/whispers): the scope user:manage:whispers, and an account with a
//  verified phone number. Twitch lets an account whisper at most 40 people
//  it never whispered before a day, and a viewer can refuse whispers from
//  strangers. Blocks for at most about 25 seconds: not on the window's thread.
struct WhisperResult{
    bool sent = false;
    std::string error;          //  English, for the log and the tab Debug
    bool token_problem = false; //  the token is missing, expired or may not whisper
    bool viewer_problem = false;    //  Twitch would not whisper this viewer
};
WhisperResult send_whisper(const std::string& to_user_id, const std::string& text);


//  A marker or a clip for the ChannelActions of the program that runs, if
//  there is one (the chat's Stream uses these for shinies, detours and
//  rescues). Nothing happens without one.
void channel_marker(const std::string& what);
void channel_clip(const std::string& what);
//  A highlight (ChannelActions::highlight()) for the one that runs.
void channel_highlight(const std::string& what, int seconds);


}
}
}
#endif
