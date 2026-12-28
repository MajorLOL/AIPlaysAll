/*  AIPlaysAll Shiny Clip
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A clip of the video of the last seconds when a shiny is found.
 *
 *  Pokemon Automation keeps the last seconds of the video in the stream
 *  history ("History (seconds)" in the settings, 30 by default) and can write
 *  them to a file, but no program of the games used it for a shiny: the
 *  message has a screenshot, and the "take video" options press the Capture
 *  button of the console. Here:
 *
 *    - a program that can meet a shiny has a ShinyClipScope: while it runs, the
 *      last 12 seconds are kept at 15 pictures a second (the history's own 2 do
 *      not show the sparkles; AIPlaysAll_ClipRate.h). For Sword/Shield,
 *      Brilliant Diamond/Shining Pearl, Scarlet/Violet, Legends: Arceus and
 *      Legends: Z-A it is in what looks or listens for the shiny, not in each
 *      program;
 *    - for those games the clip is made where they tell of a shiny together
 *      (Pokemon_Notification.cpp and the two ShinyDetectedAction.cpp), with
 *      send_shiny_clip_once();
 *    - the clip is those 12 seconds, without sound (the history has none), in a
 *      size that Discord takes: about 768 x 432;
 *    - the clip is saved in Screenshots/ShinyClips, with the program and the
 *      time in its name, so it is kept even when no message is sent;
 *    - when the notification of the program has a place to go to, the clip
 *      follows in a message of its own ("Shiny clip") if it is small enough
 *      for Discord. A clip that is too big after all stays in the folder, and
 *      the log says so;
 *    - nothing is sent that is not the video of the console itself, and the
 *      message has only the name of the file, not the folder it is in.
 *
 *  With the history switched off (the option itself, or "History (seconds)"
 *  at 0) there is no clip; the log says that.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ShinyClip_H
#define PokemonAutomation_AIPlaysAll_ShinyClip_H

#include <stdint.h>
#include <chrono>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{

class ProgramEnvironment;
class EventNotificationOption;
class StreamHistorySession;
class VideoStream;

namespace AIPlaysAll{


//  The largest file that is sent. Discord's limit for a file in a webhook is
//  10 MiB for a server without boosts (it was 8 before, and 25 in a short
//  time): under both of the older ones.
const uint64_t CLIP_SEND_LIMIT = 8 * 1024 * 1024;

//  What the clip is made for: an encoder may go somewhat over what it is asked.
const uint64_t CLIP_VIDEO_BYTES = CLIP_SEND_LIMIT / 10 * 9;

//  At the top of every program that can send a clip: while it exists, this
//  console's history keeps enough for one. After it, also when the program ends
//  by an exception, the user's own setting holds again. Several at once (on one
//  console, or each on its own) are fine.
class ShinyClipScope{
public:
    //  A ConsoleHandle is one.
    explicit ShinyClipScope(const StreamHistorySession& history);
    ~ShinyClipScope();

    ShinyClipScope(const ShinyClipScope&) = delete;
    void operator=(const ShinyClipScope&) = delete;

private:
    const StreamHistorySession& m_history;
};

//  The name of a clip: "Shiny-<program>-<time>.mp4". Only letters, digits,
//  "-" and "_" of the program's name stay (a name with a space or a slash in
//  it makes a file that cannot be sent or opened by every program).
std::string clip_file_name(const std::string& program, const std::string& time);

//  A size as it is read in the log: "812 KB", "6.4 MB".
std::string clip_size_text(uint64_t bytes);

//  A clip of this size can be sent: it has something in it and is not over
//  the limit.
bool clip_can_be_sent(uint64_t bytes);

//  Saves the last 12 seconds of the stream as a clip. Returns the path of the
//  file, or an empty string when there is none (and says why in the log): the
//  history is off or empty, or the file could not be written. It takes a few
//  seconds. Does not stop the program for a problem with a file.
std::string save_shiny_clip(VideoStream& stream, const std::string& program);

//  Saves the clip, and sends it in a message of its own through "settings"
//  (the notification of the program for a shiny) when it can be sent.
void send_shiny_clip(
    ProgramEnvironment& env, VideoStream& stream,
    EventNotificationOption& settings,
    const std::string& program
);

//  A shiny may be told in more than one place: whether this is the first. Not
//  when it is told again within SAME_SHINY of the last clip of that video.
const std::chrono::seconds SAME_SHINY{30};
class OneClipPerShiny{
public:
    bool first(const void* video, WallClock now);
private:
    std::map<const void*, WallClock> m_last;
};

//  The name of a program for the file of its clip: "PokemonSwSh-StatsReset" of
//  the identifier "PokemonSwSh:StatsReset".
std::string clip_program_name(const std::string& identifier);

//  For the places that many programs share: send_shiny_clip() with the name of
//  the program that runs, and one clip per shiny. It waits for the clip, so on
//  the thread of the program, where the game can wait too.
void send_shiny_clip_once(
    ProgramEnvironment& env, VideoStream& stream,
    EventNotificationOption& settings
);
//  The same where only the program is known: the video of its one console. No
//  clip for a program with several (nothing says which of them it was).
void send_shiny_clip_once(ProgramEnvironment& env, EventNotificationOption& settings);

//  The name of a species as it is read: a slug of Pokemon Automation
//  ("nidoran-f", "mr-mime") by its display name ("Nidoran\u2640", "Mr. Mime"),
//  or else with a capital and spaces ("Pidgey" for "pidgey"). A name that is
//  no slug stays as it is; nothing read: "not read".
std::string shiny_species_text(const std::string& species);

//  A shiny was found. Pokemon Automation's notification of the program for
//  it ("settings": "Shiny found", tags Notifs and Showcase by default) with
//  the picture of the screen now and the species in a field "Species:",
//  then "fields" (where it was, what happens to it) and the counters of the
//  program, as every notification has them. After it, the clip of the last
//  seconds (send_shiny_clip()). Empty "species": the field is left out (a
//  program that does not read it). "before_clip": what the program does
//  between the message and the clip, such as the console's own recording.
void send_shiny_found(
    ProgramEnvironment& env, VideoStream& stream,
    EventNotificationOption& settings,
    const std::string& program,
    const std::string& species,
    std::vector<std::pair<std::string, std::string>> fields = {},
    const std::function<void()>& before_clip = nullptr
);

//  The fields of that message (for the test).
std::vector<std::pair<std::string, std::string>> shiny_found_fields(
    const std::string& species,
    std::vector<std::pair<std::string, std::string>> fields
);


}
}
#endif
