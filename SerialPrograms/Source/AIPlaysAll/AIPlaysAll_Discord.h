/*  AIPlaysAll Discord
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Discord, from the button with Discord's logo in the top bar:
 *
 *    - Messages to the channels of a Discord server (webhooks), like the
 *      channels of Pokemon Automation's server that show what a program
 *      found. The webhooks are Pokemon Automation's own (Settings >
 *      Discord, GlobalSettings::DISCORD): every program that sends a
 *      notification already uses them. AIPlaysAll adds its own messages:
 *      the stream went live or ended, and each detour of the chat in
 *      AI Plays. The panel has the steps to make a webhook and a test
 *      that says, for each one, whether Discord took the message. The same
 *      table takes a phone (ntfy) and other addresses
 *      (AIPlaysAll_OtherWebhooks.h).
 *
 *    - The status under your name in Discord (Rich Presence): the program
 *      that runs, how it goes, its counters (the shinies too) and the
 *      stream. Without the Discord Social SDK: the Discord app on this
 *      computer is reached through its local connection (a named pipe,
 *      "discord-ipc-0", the one every game uses), so nothing has to be
 *      downloaded or built in for it. Off until it is switched on. With
 *      several installations (each a process of its own) the first one
 *      that has it on shows one status for all of them.
 *
 *  Experimental: the frames, the status and the messages are checked by
 *  run_discord_self_check(); nothing has run against a real Discord yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Discord_H
#define PokemonAutomation_AIPlaysAll_Discord_H

#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_PartCounts.h"
#include "AIPlaysAll_StuckWatch.h"

class QWidget;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Discord{


//  Pokemon Automation's Discord application: the status says "Playing
//  Pokemon Automation" with it. With its ID set, its pictures are used.
extern const char* const PA_APPLICATION_ID;
//  AIPlaysAll's own Discord application (made 30 November 2026): the status
//  says "Playing AIPlaysAll". Used while no other ID is set.
extern const char* const OWN_APPLICATION_ID;
//  AIPlaysAll's logo, for the status of an application of your own (Discord
//  takes an image address in place of an uploaded picture).
extern const char* const LOGO_URL;


//  The status under your name.
class PresenceOption : public GroupOption{
public:
    PresenceOption();

    BooleanCheckBoxOption ON;
    StringOption APPLICATION_ID;
    BooleanCheckBoxOption STATS;
    BooleanCheckBoxOption BUTTONS;
};

//  AIPlaysAll's own messages to the channels.
class MessagesOption : public GroupOption{
public:
    MessagesOption();

    StaticTextOption TEXT;
    BooleanCheckBoxOption STREAM;
    BooleanCheckBoxOption DETOURS;
    BooleanCheckBoxOption ENDS;
    BooleanCheckBoxOption BADGES;
    //  A run that is stuck while it runs (AIPlaysAll_StuckWatch.h).
    BooleanCheckBoxOption STUCK;
    SimpleIntegerOption<uint16_t> STUCK_MINUTES;
    SimpleIntegerOption<uint16_t> STUCK_RECOVERIES;
    //  One part of a program keeps failing (AIPlaysAll_PartCounts.h).
    BooleanCheckBoxOption PARTS;
    SimpleIntegerOption<uint16_t> PARTS_LIMIT;
    //  A newer build of AIPlaysAll is out (AIPlaysAll_UpdateDialog.cpp).
    BooleanCheckBoxOption UPDATES;
    //  The live log of the program that runs (AIPlaysAll_DiscordLog.h).
    BooleanCheckBoxOption LIVE_LOG;
};

class DiscordOption : public GroupOption{
public:
    DiscordOption();

    PresenceOption PRESENCE;
    MessagesOption MESSAGES;
};
//  The one of the program, read from AIPlaysAll-Discord.json in the settings
//  folder at the first call.
DiscordOption& discord_settings();
void save_discord_settings();

//  The webhooks (Pokemon Automation's GlobalSettings::DISCORD->webhooks) are
//  the same in every installation: they are kept in
//  AIPlaysAll-Discord-Webhooks.json in the settings folder of installation 1,
//  besides each installation's own settings. The first start without that
//  file takes this installation's webhooks, or else those of installation 1.
//  take_shared_webhooks() reads the file when another installation changed
//  it (not while the panel is open); start() looks every few seconds.
void take_shared_webhooks();
void save_shared_webhooks();

//  The other settings of Discord are the same in every installation too:
//  AIPlaysAll's own (the messages and the status of this panel) and the
//  Discord User ID of Pokemon Automation's settings, in
//  AIPlaysAll-Discord-Shared.json beside the webhooks. Not the Instance Name:
//  it says which installation sent a message. save_discord_settings() writes
//  it too. sync_shared_settings() (every few seconds, not while the panel is
//  open) takes what another installation changed, and shares what changed
//  here. The first start without the file takes the settings of the
//  installation that changed its Discord settings last (the one that was set
//  up); a new or empty installation gives nothing, it only takes.
void sync_shared_settings();
void save_shared_settings();
//  Of the installations and when each one's AIPlaysAll-Discord.json changed
//  (-1: it has none), the one changed last. Empty: none has one.
QString newest_discord_settings(const std::vector<std::pair<QString, int64_t>>& times);


//  ---- The local connection to the Discord app (pure parts, for the test)

//  A frame: the opcode and the length (both 32-bit, little-endian), then
//  the JSON.
enum class Op : uint32_t{
    HANDSHAKE   = 0,
    FRAME       = 1,
    CLOSE       = 2,
    PING        = 3,
    PONG        = 4,
};
QByteArray ipc_frame(Op op, const QByteArray& json);
//  Reads one frame from the start of "buffer". False while it is not whole
//  (or a length that cannot be right: "broken" is set then).
bool read_ipc_frame(const QByteArray& buffer, Op& op, QByteArray& json, int& used, bool& broken);

//  What the status is made from.
struct PresenceInput{
    QString program;            //  empty: no program is open
    bool running = false;
    bool stopping = false;
    QString stats;              //  the program's counters, in a line
    //  A story program (the AutoStories): its name, and where it is, in the
    //  place of the counters (story_status()). Empty for other programs.
    QString story_name;
    QString story;
    int64_t since = 0;          //  seconds since 1970: started, or 0
    bool live = false;          //  the stream to Twitch is live
    QString channel;            //  the Twitch channel, for the button
    bool pa_application = true; //  Pokemon Automation's application: its pictures
    bool stats_on = true;
    bool buttons_on = true;
};
//  The "activity" of SET_ACTIVITY (in English: Discord shows it to others).
QJsonObject presence_activity(const PresenceInput& input);
//  The same for several installations at once (each one is a process of its
//  own, and Discord shows one status for all of them): the first is this
//  installation's own (its options: pictures, counters, buttons), the others
//  come from their discord.json. One program: as above. Two or more: their
//  names on the first line ("A + B"), how each goes on the second ("Running
//  ... | Stopped"), running ones first.
QJsonObject presence_activity(const std::vector<PresenceInput>& inputs);
//  What an installation tells the others (discord.json in its folder of
//  Installations), and back.
QJsonObject presence_input_json(const PresenceInput& input);
PresenceInput presence_input_from_json(const QJsonObject& json);
//  Which installation shows the status for all: the first (installation 1
//  first, then by number) of those that have the status on and told it in
//  the last PRESENCE_SHARE_FRESH_MS. "told": the ids in that order, with
//  whether each one's discord.json is fresh and on. Empty: none.
QString presence_leader(const std::vector<std::pair<QString, bool>>& told);
//  Where a story program is, in a line, as the programs page and the stream
//  overlay say it: "Chapter 8: Grind for Blaine (step 3 of 5) · Badges 6/8 ·
//  Resets: 0". The resets are those of the programs page (back to the save
//  after a failure), not the one that loads the save at the start.
QString story_status(const StoryProgress& progress, const RunResets& resets);


//  ---- The messages

//  The name of this installation, when there is more than one; empty for
//  installation 1.
QString this_installation();

//  A message to every webhook that has one of "tags" (and Notifs), with the
//  line "Powered By" at the end, as the programs' notifications have.
void send_message(
    const std::string& title, uint32_t color,
    const std::vector<std::pair<std::string, std::string>>& fields,
    const std::vector<std::string>& tags, bool ping = false
);
//  The same with a picture (a file, kept) in the message.
void send_message(
    const std::string& title, uint32_t color,
    const std::vector<std::pair<std::string, std::string>>& fields,
    const std::vector<std::string>& tags, const std::string& picture, bool ping
);
//  How many webhooks take a message with one of these tags (0 when the webhooks are off).
size_t webhooks_for(const std::vector<std::string>& tags);

//  How a program ended.
enum class ProgramEnd{
    FINISHED,   //  done (also "finished early")
    STOPPED,    //  Stop was pressed
    FAILED,     //  stopped by an error (not ERROR: a macro of Windows)
};
//  Every program, when it starts (ProgramSession::run_program(), from the
//  program's thread): for the live log (AIPlaysAll_DiscordLog.h).
void program_started(const std::string& title);
//  Every program, when it ends (ProgramSession::run_program(), from the
//  program's thread): a message "Program finished / stopped / stopped by an
//  error" with how long it ran, its counters and, for a story program, where
//  it was. Not when "own_message": the program sent its own about it (its
//  Program Finished or Program Error (Fatal) notification). Tags: Programs,
//  Notifs.
void program_ended(
    const std::string& title, ProgramEnd end, const std::string& reason,
    const std::string& stats, int64_t ran_ms, bool own_message
);
//  A story program that stopped by an error (13 December 2026: it stopped
//  while the stream was live): its message is sent even when the program
//  sent its own, and has also what it was doing, its last save, what
//  happens next (AIPlaysAll_AutoRestart.h) and the test log. It waits up to
//  20 s for the test log, which the window makes after the end:
//  story_stop_test_log() gives its path (only its file name is sent, the
//  rest has the name of the Windows account) and sends it; empty: none.
void story_stop_test_log(const QString& path);
//  Its parts (for the test).
std::string story_last_save_text(const StoryProgress& story, int64_t stopped);
std::string story_next_text(const RestartDecision& decision);
std::vector<std::pair<std::string, std::string>> story_stop_fields(
    const std::vector<std::pair<std::string, std::string>>& end_fields,
    const StoryProgress& story, int64_t stopped, const RestartDecision& decision, const std::string& test_log
);
//  The fields of the message for a badge that a story program won: "badge"
//  is its index in story.badges, "had" how many it has now.
std::vector<std::pair<std::string, std::string>> badge_fields(
    const StoryProgress& story, size_t badge, size_t had, int64_t now
);
//  The fields of that message (for the test). "run_summary": what a story
//  program did in the run (story_run_summary()).
std::vector<std::pair<std::string, std::string>> program_end_fields(
    const std::string& title, ProgramEnd end, const std::string& reason,
    const std::string& stats, int64_t ran_ms, const QString& story, const QString& installation,
    const std::string& run_summary = std::string()
);

//  One part of the program keeps failing, or works again
//  (AIPlaysAll_PartCounts.h). The same tags, and a ping when it fails.
void part_failing(const PartCounts::Alert& alert);

//  A run seems stuck while it runs, or moves again (AIPlaysAll_StuckWatch.h;
//  the status looks every few seconds). Tags: Programs, Stuck, Notifs. Pings
//  (as an error does), so that Discord on the phone buzzes.
void run_stuck(
    const StuckAlert& alert, const std::string& program, const std::string& stats, int64_t ran_ms
);
//  A run goes on, but it cannot do its work until the person does something
//  (Pokemon GO: the storage of the Pokemon is full). With the messages of a run
//  that seems stuck: the same option and tags.
void needs_person(
    const std::string& title, const std::vector<std::pair<std::string, std::string>>& fields, bool ping
);
//  The title and the fields of that message (for the test).
std::string stuck_title(const StuckAlert& alert);
std::vector<std::pair<std::string, std::string>> stuck_fields(
    const StuckAlert& alert, const std::string& program, const QString& installation,
    const QString& story, const std::string& doing, const std::string& stats, int64_t ran_ms
);

//  A newer build of AIPlaysAll is out: what the update check (at the start
//  and every half hour, AIPlaysAll_UpdateDialog.cpp) found. Tags: Updates,
//  Notifs. The check says it once per build, for all installations
//  (new_build_announce()).
struct NewBuild{
    std::string build;          //  "0.3.0.95"
    std::string date;           //  "2026-12-12", or empty
    std::string current;        //  The build that runs, or empty (a local build).
    std::string channel;        //  "stable", "beta" or "dev"
    std::string page_url;       //  Its page on GitHub.
    std::vector<std::string> news;  //  What is new since the build that runs.
};
//  Whether the message would go anywhere now: the option is on and a webhook
//  has the tag Updates or Notifs. Not in a run of the tests.
bool new_build_wanted();
//  Why the message would go nowhere now, in plain words (empty: it would go):
//  the option is off, the webhooks are switched off, or no webhook has the
//  tag Updates or Notifs. The update check logs it, so a message that does
//  not come is explained in the log (12 December 2026: MajorLOL's webhooks had
//  only Stream, Programs and Showcase, and nothing said so).
std::string new_build_not_sent_reason();
void new_build_out(const NewBuild& build);
//  "Test update message" in the panel: the message about a newer build, now,
//  with the build that runs and marked as a test. Not kept as said, so the
//  real message of the next build still goes. Returns the number of webhooks
//  it went to (0: none has the tag Updates or Notifs, or they are off).
size_t new_build_test();
//  The fields of that message (for the test).
std::vector<std::pair<std::string, std::string>> new_build_fields(const NewBuild& build);

//  A detour of the chat ended (AIPlaysAll_TwitchStream.cpp, Stream::record()).
//  From any thread.
void detour_done(
    const std::string& game, const std::string& idea, const std::string& by, size_t votes,
    bool reached, bool timed_out, bool stopped, int64_t used_ms
);


//  ---- The program

//  Starts the status and the watch on the stream (once; on the window's
//  thread). Does nothing in a run of the tests.
void start();

//  The panel behind the button in the top bar: Channels, Status, Debug.
QWidget* make_discord_panel(QWidget* parent);

//  The frames, the status and the message, checked. Returns the failures.
int run_discord_self_check(QString& log);


}
}
}
#endif
