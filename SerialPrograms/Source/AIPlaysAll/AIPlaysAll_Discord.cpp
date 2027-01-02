/*  AIPlaysAll Discord
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStringList>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Notifications/EventNotificationOption.h"
#include "Integrations/DiscordSettingsOption.h"
#include "Integrations/DiscordWebhook.h"
#include "CommonFramework/Notifications/MessageAttachment.h"
#include "Integrations/ProgramTracker.h"
#include "CommonFramework/StaticGlobals.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_DiscordCleanup.h"
#include "AIPlaysAll_DiscordLog.h"
#include "AIPlaysAll_OtherWebhooks.h"
#include "AIPlaysAll_PartCounts.h"
#include "AIPlaysAll_PcAlert.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_SteadyFile.h"
#include "AIPlaysAll_StreamPanel.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_ErrorHelp.h"
#include "AIPlaysAll_Discord.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Discord{


const char* const PA_APPLICATION_ID = "1406867596585865326";
const char* const OWN_APPLICATION_ID = "1577087709976207470";
const char* const LOGO_URL = "https://raw.githubusercontent.com/MajorLOL/AIPlaysAll/main/IconResource/aiplaysall.png";


namespace{

const char* const SETTINGS_FILE = "AIPlaysAll-Discord.json";
const char* const GITHUB_URL = "https://github.com/MajorLOL/AIPlaysAll";
const char* const WEBHOOK_HELP_URL = "https://support.discord.com/hc/en-us/articles/228383668-Intro-to-Webhooks";
const char* const NTFY_URL = "https://ntfy.sh";

//  Discord takes 5 changes of the status in 20 seconds: one each 15
//  seconds at most, and only when something changed.
const int PRESENCE_TICK_MS = 15000;
//  Each installation tells the others what it shows (discord.json in its
//  folder of Installations) this often; older than the second is gone.
const int PRESENCE_SHARE_MS = 5000;
const int64_t PRESENCE_SHARE_FRESH_MS = 20000;
const char* const PRESENCE_SHARE_FILE = "discord.json";
const int STREAM_WATCH_MS = 3000;
//  After every pipe was tried: wait this long for the next round.
const int64_t RETRY_MS = 30000;
//  After Discord said no (a wrong application ID): longer.
const int64_t REFUSED_RETRY_MS = 120000;
//  A frame longer than this is not one of Discord's.
const uint32_t MAX_FRAME = 1024 * 1024;
const int PIPES = 10;

//  Colors of the messages, as the programs' notifications have them.
const uint32_t COLOR_LIVE = 0xe91e63;
const uint32_t COLOR_ENDED = 0x95a5a6;
const uint32_t COLOR_DONE = 0x2ecc71;
const uint32_t COLOR_FAILED = 0xe67e22;
const uint32_t COLOR_TEST = 0x5865f2;

Twitch::DebugLog& debug_log(){
    static Twitch::DebugLog log;
    return log;
}
void note(const std::string& text, bool problem = false){
    debug_log().add(text, problem);
}

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

QString settings_file(){
    return QString::fromStdString(SETTINGS_PATH()) + SETTINGS_FILE;
}

//  Discord takes 2 to 128 characters for a line of the status.
QString fit(QString text, int most = 128){
    text = text.simplified();
    if (text.size() > most){
        text = text.left(most - 1).trimmed() + QChar(0x2026);
    }
    while (!text.isEmpty() && text.size() < 2){
        text += ' ';
    }
    return text;
}

std::string duration_text(int64_t ms){
    return StreamPanel::duration_text(ms).toStdString();
}

QString twitch_channel(){
    return QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().toLower().remove('#');
}

//  The text of a field. Discord takes at most 1024 characters. Cut as letters
//  and not as bytes: with half a letter (an é is two bytes), or a byte that
//  is no UTF-8 (a text of Windows in its old code page), the message cannot be
//  written as JSON. That ended the thread that sends, and no message went out
//  any more until the next start.
std::string field_text(const std::string& value){
    const QString text = QString::fromStdString(value);
    return text.size() > 1000 ? QString(text.left(999) + QChar(0x2026)).toStdString() : text.toStdString();
}

//  The embed of a message: the title, the fields and "Powered By".
JsonObject make_embed(
    const std::string& title, uint32_t color,
    const std::vector<std::pair<std::string, std::string>>& fields
){
    JsonObject embed;
    embed["title"] = title;
    embed["color"] = (int)(color & 0xffffff);
    JsonArray list;
    for (const auto& item : fields){
        if (item.first.empty() || item.second.empty()){
            continue;
        }
        JsonObject field;
        field["name"] = item.first;
        field["value"] = field_text(item.second);
        list.push_back(std::move(field));
    }
    JsonObject credits;
    credits["name"] = "Powered By:";
    credits["value"] = PROGRAM_NAME + " build " + PROGRAM_BUILD + ", on " + UPSTREAM_PROGRAM_NAME + " " +
        PROGRAM_VERSION + " ([GitHub](" + PROJECT_HOME_URL + "))";
    list.push_back(std::move(credits));
    embed["fields"] = std::move(list);
    return embed;
}

//  The webhooks that take a message with these tags.
size_t matching_webhooks(const std::vector<std::string>& tags){
    Integration::DiscordSettingsOption& settings = GlobalSettings::instance().DISCORD;
    if (!settings.webhooks.enabled()){
        return 0;
    }
    std::set<std::string> wanted;
    for (const std::string& tag : tags){
        wanted.insert(QString::fromStdString(tag).toLower().toStdString());
    }
    size_t count = 0;
    for (const auto& url : settings.webhooks.urls.copy_snapshot()){
        if (!url->enabled || ((std::string)url->url).empty()){
            continue;
        }
        for (const std::string& tag : EventNotificationOption::parse_tags(url->tags_text)){
            if (wanted.count(QString::fromStdString(tag).toLower().toStdString())){
                count++;
                break;
            }
        }
    }
    return count;
}

std::atomic<int> g_detours_this_stream(0);

}



//  ---------------------------------------------------------------------
//  The settings
//  ---------------------------------------------------------------------

PresenceOption::PresenceOption()
    : GroupOption("Discord status", LockMode::UNLOCK_WHILE_RUNNING)
    , ON(
        "<b>Show in Discord what AIPlaysAll does:</b><br>Under your name in Discord: the program that runs, "
        "how it goes and its counters (the shinies too), and the stream while it is live. The Discord app "
        "must be open on this computer.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , APPLICATION_ID(
        false,
        "<b>Discord application ID:</b><br>Empty: AIPlaysAll's own application, so the status says "
        "\"Playing AIPlaysAll\". Another ID only for an application of your own, which then gives its name "
        "(1406867596585865326 is Pok\u00e9mon Automation's).",
        LockMode::UNLOCK_WHILE_RUNNING,
        "",
        ""
    )
    , STATS(
        "<b>Counters in the status:</b><br>What the program counts (encounters, shinies, raids) after how it goes.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , BUTTONS(
        "<b>Buttons in the status:</b><br>AIPlaysAll on GitHub, and Watch on Twitch while the stream is live.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
{
    PA_ADD_OPTION(ON);
    PA_ADD_OPTION(APPLICATION_ID);
    PA_ADD_OPTION(STATS);
    PA_ADD_OPTION(BUTTONS);
}

MessagesOption::MessagesOption()
    : GroupOption("AIPlaysAll's own messages", LockMode::UNLOCK_WHILE_RUNNING)
    , TEXT(
        "The programs send their own messages (a shiny, the program is done, an error) with their option "
        "Discord Notifications. AIPlaysAll adds these:"
    )
    , STREAM(
        "<b>The stream went live, and ended:</b><br>With the channel, the scene and how long it was live. "
        "Tags: Stream, Notifs. Pings when the webhook allows it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , DETOURS(
        "<b>Each detour of the chat (AI Plays):</b><br>What the chat chose, who proposed it, the votes, "
        "and whether the AI made it in time. Tags: AIPlays, Notifs.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , ENDS(
        "<b>A program ends (every program):</b><br>Done, stopped, or stopped by an error, with how long it ran, "
        "its counters and, for a story program, where it was. Not when the program already sent its own message "
        "about it, except a story program stopped by an error: its message also has what it was doing, the last "
        "save, the test log and whether it starts again by itself. Tags: Programs, Notifs.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , BADGES(
        "<b>A story program wins a badge:</b><br>Which one, the chapter, and how long the run took to get there. "
        "Tags: Story, Notifs.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , STUCK(
        "<b>A run seems stuck (while it runs):</b><br>Nothing changed for the minutes below (the counters, where a "
        "story program is), or it went back to its save (or Pokemon GO was started again) as often as below in "
        "30 minutes; and a message when it moves again. Also when the Pokemon storage of Pokemon GO is full, so that "
        "nothing is caught. Pings, as an error does, so that Discord on your phone buzzes. An error that stops the "
        "program is the message above. Tags: Programs, Stuck, Notifs.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , STUCK_MINUTES(
        "<b>Stuck after (minutes without progress):</b><br>0: not on time. A level of a grind can take half an hour; "
        "each battle counts as progress.",
        LockMode::UNLOCK_WHILE_RUNNING,
        30, 0, 1440
    )
    , STUCK_RECOVERIES(
        "<b>Stuck after (times back to the save in 30 minutes):</b><br>0: not on these.",
        LockMode::UNLOCK_WHILE_RUNNING,
        3, 0, 100
    )
    , PARTS(
        "<b>One part of a program keeps failing (while the rest goes on):</b><br>A Pokemon it cannot find, a battle it "
        "cannot start: as often in a row as below, over all runs, then again at twice as often; and a message when "
        "it works again. Says what it cost and why, and pings. Tags: Programs, Stuck, Notifs.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , PARTS_LIMIT(
        "<b>A part keeps failing after (times in a row):</b><br>0: never told, not in the log either. What often fails "
        "by itself (a ball, a rare Pokemon) is told after four times as many that cost 10 minutes.",
        LockMode::UNLOCK_WHILE_RUNNING,
        PartCounts::STANDARD_LIMIT, 0, 1000
    )
    , UPDATES(
        "<b>A newer build of AIPlaysAll is out:</b><br>Once per build, with what is new in it and how to get it "
        "(the green Update button in the top bar, or About). Only when the program checks for updates. "
        "Tags: Updates, Notifs.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , LIVE_LOG(
        "<b>The live log of the program that runs:</b><br>The lines of the log, as the Watch page shows them: at most "
        "once a minute, and the rest when the program ends. Of a busy minute only the newest lines, with how many were "
        "left out. Keys, tokens and the name of your Windows account are taken out, but whoever sees the channel reads "
        "along. Never pings. Only to a Discord webhook with the tag Log (not to Notifs): give it a channel of its own.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
{
    PA_ADD_STATIC(TEXT);
    PA_ADD_OPTION(STREAM);
    PA_ADD_OPTION(DETOURS);
    PA_ADD_OPTION(ENDS);
    PA_ADD_OPTION(BADGES);
    PA_ADD_OPTION(STUCK);
    PA_ADD_OPTION(STUCK_MINUTES);
    PA_ADD_OPTION(STUCK_RECOVERIES);
    PA_ADD_OPTION(PARTS);
    PA_ADD_OPTION(PARTS_LIMIT);
    PA_ADD_OPTION(UPDATES);
    PA_ADD_OPTION(LIVE_LOG);
}

DiscordOption::DiscordOption()
    : GroupOption("Discord", LockMode::UNLOCK_WHILE_RUNNING)
{
    PA_ADD_OPTION(PRESENCE);
    PA_ADD_OPTION(MESSAGES);
}

DiscordOption& discord_settings(){
    static DiscordOption* settings = []{
        DiscordOption* option = new DiscordOption();
        try{
            if (QFileInfo::exists(settings_file())){
                option->load_json(load_json_file(settings_file().toStdString()));
            }
        }catch (...){
            global_logger_tagged().log("Discord: its settings could not be read; the standard ones are used.", COLOR_ORANGE);
        }
        return option;
    }();
    return *settings;
}

namespace{
//  In this installation's own settings folder too: what a version from before
//  the sharing reads, and what the first start of the sharing compares.
void write_own_settings(){
    try{
        QDir().mkpath(QString::fromStdString(SETTINGS_PATH()));
        discord_settings().to_json().dump(settings_file().toStdString());
    }catch (...){
        global_logger_tagged().log("Discord: its settings could not be written.", COLOR_RED);
    }
}
}

void save_discord_settings(){
    write_own_settings();
    save_shared_settings();
}



//  ---------------------------------------------------------------------
//  The webhooks of every installation
//  ---------------------------------------------------------------------

namespace{

const char* const SHARED_WEBHOOKS_FILE = "AIPlaysAll-Discord-Webhooks.json";
const int SHARED_WEBHOOKS_CHECK_MS = 5000;

//  In the settings folder of installation 1 (the folder of the program).
std::string shared_settings_folder(){
    return path_with_slash(shared_base_path()) + "UserSettings/";
}
QString shared_webhooks_file(){
    return QString::fromStdString(shared_settings_folder()) + SHARED_WEBHOOKS_FILE;
}
int64_t file_time(const QString& path){
    const QFileInfo info(path);
    return info.exists() ? info.lastModified().toMSecsSinceEpoch() : -1;
}
//  The time of the file as this program read or wrote it last: another time
//  is a change of another installation.
int64_t& shared_seen(){
    static int64_t seen = -1;
    return seen;
}
//  While the panel is open, what is typed in it is not overwritten.
bool& panel_open(){
    static bool open = false;
    return open;
}

//  The webhooks in the settings file of installation 1, from before they
//  were shared: what another installation takes over at its first start.
bool main_installation_webhooks(JsonValue& out){
    try{
        const std::string& mine = PROGRAM_SETTING_JSON_PATH();
        const std::string path = shared_settings_folder() +
            QFileInfo(QString::fromStdString(mine)).fileName().toStdString();
        if (path == mine || !QFileInfo::exists(QString::fromStdString(path))){
            return false;
        }
        const JsonValue json = load_json_file(path);
        const JsonObject* root = json.to_object();
        const JsonObject* global = root == nullptr ? nullptr : root->get_object("20-GlobalSettings");
        const JsonObject* discord = global == nullptr ? nullptr : global->get_object("DISCORD");
        const JsonValue* webhooks = discord == nullptr ? nullptr : discord->get_value("webhooks");
        if (webhooks == nullptr){
            return false;
        }
        out = webhooks->clone();
        return true;
    }catch (...){
        return false;
    }
}

}

void save_shared_webhooks(){
    const QString path = shared_webhooks_file();
    try{
        QDir().mkpath(QString::fromStdString(shared_settings_folder()));
        GlobalSettings::instance().DISCORD->webhooks.to_json().dump(path.toStdString());
        shared_seen() = file_time(path);
    }catch (...){
        global_logger_tagged().log("Discord: the webhooks could not be written to " + path.toStdString() + ".", COLOR_RED);
    }
}

void take_shared_webhooks(){
    if (panel_open()){
        return;
    }
    Integration::DiscordWebhookSettingsOption& webhooks = GlobalSettings::instance().DISCORD->webhooks;
    const QString path = shared_webhooks_file();
    const int64_t time = file_time(path);
    if (time < 0){
        //  The first start since the webhooks are shared: what this
        //  installation has, or else what installation 1 has, becomes the
        //  list of all of them.
        if (webhooks.urls.current_rows() == 0){
            JsonValue json;
            if (main_installation_webhooks(json)){
                webhooks.load_json(json);
                if (webhooks.urls.current_rows() > 0){
                    global_logger_tagged().log("Discord: the webhooks of installation 1 are taken over.", COLOR_BLUE);
                }
            }
        }
        if (webhooks.urls.current_rows() > 0){
            save_shared_webhooks();
        }
        return;
    }
    if (time == shared_seen()){
        return;
    }
    try{
        webhooks.load_json(load_json_file(path.toStdString()));
        shared_seen() = time;
    }catch (...){
        //  Half written by another installation: read again at the next look.
        global_logger_tagged().log("Discord: the webhooks could not be read from " + path.toStdString() + ".", COLOR_ORANGE);
    }
}



//  ---------------------------------------------------------------------
//  The other Discord settings of every installation
//  ---------------------------------------------------------------------

namespace{

const char* const SHARED_SETTINGS_FILE = "AIPlaysAll-Discord-Shared.json";

QString shared_settings_file(){
    return QString::fromStdString(shared_settings_folder()) + SHARED_SETTINGS_FILE;
}
int64_t& shared_settings_seen(){
    static int64_t seen = -1;
    return seen;
}
//  What was shared last (read or written): something else is a change made
//  here (in this panel, or the User ID in Settings), and is shared then.
std::string& shared_settings_synced(){
    static std::string synced;
    return synced;
}

//  What every installation has the same: AIPlaysAll's own settings of the
//  panel (its messages, the status) and the Discord User ID of Pokemon
//  Automation's settings. Not the Instance Name: it says which installation
//  sent a message.
JsonObject shared_settings_json(){
    JsonObject json;
    json["settings"] = discord_settings().to_json();
    json["user_id"] = (std::string)GlobalSettings::instance().DISCORD->message.user_id;
    return json;
}
void load_shared_settings_json(const JsonValue& value){
    const JsonObject* json = value.to_object();
    if (json == nullptr){
        return;
    }
    const JsonValue* settings = json->get_value("settings");
    if (settings != nullptr){
        discord_settings().load_json(*settings);
    }
    const std::string* user_id = json->get_string("user_id");
    if (user_id != nullptr){
        GlobalSettings::instance().DISCORD->message.user_id.set(*user_id);
    }
}

//  The Discord User ID in an installation's settings of Pokemon Automation.
std::string user_id_in(const std::string& settings_file){
    try{
        if (!QFileInfo::exists(QString::fromStdString(settings_file))){
            return std::string();
        }
        const JsonValue json = load_json_file(settings_file);
        const JsonObject* root = json.to_object();
        const JsonObject* global = root == nullptr ? nullptr : root->get_object("20-GlobalSettings");
        const JsonObject* discord = global == nullptr ? nullptr : global->get_object("DISCORD");
        const JsonObject* message = discord == nullptr ? nullptr : discord->get_object("message");
        return message == nullptr ? std::string() : message->get_string_default("user_id");
    }catch (...){
        return std::string();
    }
}

//  The first start since these settings are shared: those of the installation
//  that changed its Discord settings last (the one that was set up), whatever
//  its number; an installation that never had them (new, or empty) gives
//  nothing. The User ID: that installation's, or else the first one set.
void share_settings_first_time(){
    const std::string scratch = shared_base_path();
    const QString self = QString::fromStdString(current_instance());
    const std::string settings_name = QFileInfo(QString::fromStdString(PROGRAM_SETTING_JSON_PATH())).fileName().toStdString();
    std::vector<std::pair<QString, int64_t>> times;
    std::map<QString, std::string> folders;
    std::vector<QString> ids;
    for (const InstanceInfo& info : InstanceRegistry(scratch).list(now_ms(), false)){
        ids.push_back(info.id);
    }
    if (std::find(ids.begin(), ids.end(), self) == ids.end()){
        ids.push_back(self);
    }
    for (const QString& id : ids){
        const std::string folder = instance_data_path(scratch, id.toStdString()) + "UserSettings/";
        folders[id] = folder;
        times.emplace_back(id, file_time(QString::fromStdString(folder) + SETTINGS_FILE));
    }
    const QString source = newest_discord_settings(times);
    if (source.isEmpty()){
        //  Nothing set anywhere yet: the first change shares it.
        return;
    }
    std::string user_id = user_id_in(folders[source] + settings_name);
    for (size_t c = 0; user_id.empty() && c < ids.size(); c++){
        user_id = user_id_in(folders[ids[c]] + settings_name);
    }
    if (source != self){
        try{
            discord_settings().load_json(load_json_file(folders[source] + SETTINGS_FILE));
            global_logger_tagged().log(
                "Discord: the settings of installation " + source.toStdString() + " are taken over.", COLOR_BLUE
            );
        }catch (...){
            global_logger_tagged().log("Discord: the settings of installation " + source.toStdString() + " could not be read.", COLOR_ORANGE);
            return;
        }
        write_own_settings();
    }
    if (!user_id.empty()){
        GlobalSettings::instance().DISCORD->message.user_id.set(user_id);
    }
    save_shared_settings();
}

}

QString newest_discord_settings(const std::vector<std::pair<QString, int64_t>>& times){
    QString out;
    int64_t newest = -1;
    for (const auto& item : times){
        if (item.second >= 0 && item.second > newest){
            newest = item.second;
            out = item.first;
        }
    }
    return out;
}

void save_shared_settings(){
    const QString path = shared_settings_file();
    try{
        QDir().mkpath(QString::fromStdString(shared_settings_folder()));
        const JsonObject json = shared_settings_json();
        json.dump(path.toStdString());
        shared_settings_synced() = json.dump();
        shared_settings_seen() = file_time(path);
    }catch (...){
        global_logger_tagged().log("Discord: the settings could not be written to " + path.toStdString() + ".", COLOR_RED);
    }
}

void sync_shared_settings(){
    if (panel_open()){
        return;
    }
    const QString path = shared_settings_file();
    const int64_t time = file_time(path);
    if (time < 0){
        static bool first_done = false;
        if (!first_done){
            first_done = true;
            share_settings_first_time();
            if (file_time(path) < 0){
                shared_settings_synced() = shared_settings_json().dump();
            }
            return;
        }
        //  Nothing was set anywhere at the first look: the first change here
        //  is what every installation gets.
        if (shared_settings_json().dump() != shared_settings_synced()){
            save_discord_settings();
        }
        return;
    }
    if (time != shared_settings_seen()){
        try{
            load_shared_settings_json(load_json_file(path.toStdString()));
            shared_settings_seen() = time;
            shared_settings_synced() = shared_settings_json().dump();
            write_own_settings();
        }catch (...){
            //  Half written by another installation: read again at the next look.
            global_logger_tagged().log("Discord: the settings could not be read from " + path.toStdString() + ".", COLOR_ORANGE);
        }
        return;
    }
    if (shared_settings_json().dump() != shared_settings_synced()){
        //  Changed here (the User ID in Settings, a switch in the menu): the
        //  others take it.
        save_discord_settings();
    }
}



//  ---------------------------------------------------------------------
//  The frames of the local connection
//  ---------------------------------------------------------------------

QByteArray ipc_frame(Op op, const QByteArray& json){
    QByteArray out;
    out.reserve(8 + json.size());
    const auto put = [&out](uint32_t value){
        for (int c = 0; c < 4; c++){
            out.append((char)((value >> (8 * c)) & 0xff));
        }
    };
    put((uint32_t)op);
    put((uint32_t)json.size());
    out.append(json);
    return out;
}

bool read_ipc_frame(const QByteArray& buffer, Op& op, QByteArray& json, int& used, bool& broken){
    broken = false;
    if (buffer.size() < 8){
        return false;
    }
    const auto get = [&buffer](int at){
        uint32_t value = 0;
        for (int c = 0; c < 4; c++){
            value |= (uint32_t)(uint8_t)buffer[at + c] << (8 * c);
        }
        return value;
    };
    const uint32_t code = get(0);
    const uint32_t length = get(4);
    if (code > (uint32_t)Op::PONG || length > MAX_FRAME){
        broken = true;
        return false;
    }
    if ((uint64_t)buffer.size() < 8 + (uint64_t)length){
        return false;
    }
    op = (Op)code;
    json = buffer.mid(8, (int)length);
    used = 8 + (int)length;
    return true;
}

QString story_status(const StoryProgress& progress, const RunResets& resets){
    if (!progress.running){
        return QString();
    }
    QStringList parts;
    if (!progress.part.empty()){
        QString part = progress.chapter > 0
            ? "Chapter " + QString::number(progress.chapter) + ": " + QString::fromStdString(progress.part)
            : QString::fromStdString(progress.part);
        if (progress.step_count > 0){
            part += " (step " + QString::number(progress.step) + " of " + QString::number(progress.step_count) + ")";
        }
        parts.append(part);
    }
    if (!progress.badges.empty()){
        size_t had = 0;
        for (size_t i = 0; i < progress.badges.size() && i < progress.badges_had.size(); i++){
            had += progress.badges_had[i] ? 1 : 0;
        }
        parts.append("Badges " + QString::number(had) + "/" + QString::number(progress.badges.size()));
    }
    if (resets.running){
        parts.append("Resets: " + QString::number(resets.resets));
    }
    return parts.join(" \u00b7 ");
}

namespace{

//  One installation's two lines: the name, and how it goes ("Running") with
//  what it counts or where its story is (without the stream).
struct PresenceLines{
    QString details;
    QString state;
    QString stats;
};
PresenceLines presence_lines(const PresenceInput& input){
    PresenceLines lines;
    if (input.program.isEmpty()){
        lines.details = "In the menu";
        lines.state = "Idle";
        return lines;
    }
    lines.details = input.story_name.isEmpty() ? input.program : input.story_name;
    lines.state = input.running ? "Running" : input.stopping ? "Stopping" : "Stopped";
    //  A story program: where it is, as the programs page and the
    //  overlay say it, which tells more than its counters (Steps, Wild
    //  Battles...).
    QString stats = input.story.isEmpty() ? input.stats : input.story;
    stats.replace("\r\n", " · ").replace('\n', QString(" · "));
    stats = stats.simplified();
    if (input.stats_on){
        lines.stats = stats;
    }
    return lines;
}

}

QJsonObject presence_activity(const PresenceInput& input){
    return presence_activity(std::vector<PresenceInput>{input});
}

QJsonObject presence_activity(const std::vector<PresenceInput>& inputs){
    QJsonObject activity;
    activity["type"] = 0;   //  "Playing"
    if (inputs.empty()){
        return activity;
    }
    const PresenceInput& own = inputs[0];

    bool live = false;
    QString channel;
    std::vector<const PresenceInput*> programs;
    for (const PresenceInput& input : inputs){
        live = live || input.live;
        if (channel.isEmpty() && input.live){
            channel = input.channel;
        }
        if (!input.program.isEmpty()){
            programs.push_back(&input);
        }
    }
    if (channel.isEmpty()){
        channel = own.channel;
    }
    //  Running ones first, else in the order of the installations.
    std::stable_sort(programs.begin(), programs.end(), [](const PresenceInput* a, const PresenceInput* b){
        return a->running && !b->running;
    });

    QString details;
    QString state;
    bool running = false;
    int64_t since = 0;
    if (programs.empty()){
        details = "In the menu";
        state = live ? "Live on Twitch" : "Idle";
    }else if (programs.size() == 1){
        PresenceInput one = *programs[0];
        one.stats_on = own.stats_on;
        const PresenceLines lines = presence_lines(one);
        details = lines.details;
        state = lines.state;
        if (live){
            state += " · live on Twitch";
        }
        if (!lines.stats.isEmpty()){
            state += " · " + lines.stats;
        }
        running = one.running;
        since = one.running ? one.since : 0;
    }else{
        QStringList names;
        QStringList states;
        for (const PresenceInput* input : programs){
            PresenceInput one = *input;
            one.stats_on = own.stats_on;
            const PresenceLines lines = presence_lines(one);
            names.append(lines.details);
            states.append(lines.stats.isEmpty() ? lines.state : lines.state + " · " + lines.stats);
            if (one.running){
                running = true;
                if (one.since > 0 && (since == 0 || one.since < since)){
                    since = one.since;
                }
            }
        }
        details = names.join(" + ");
        state = (live ? QString("Live on Twitch | ") : QString()) + states.join(" | ");
    }
    activity["details"] = fit(details);
    activity["state"] = fit(state);
    if (since > 0){
        QJsonObject timestamps;
        timestamps["start"] = (qint64)since;
        activity["timestamps"] = timestamps;
    }

    QJsonObject assets;
    if (own.pa_application){
        //  The pictures of Pokemon Automation's application.
        assets["large_image"] = "rotom";
        assets["large_text"] = "AIPlaysAll, on Pokemon Automation";
        if (programs.empty()){
            assets["small_image"] = "idle";
            assets["small_text"] = "Idle";
        }else if (running){
            assets["small_image"] = "running";
            assets["small_text"] = "Running";
        }else{
            assets["small_image"] = "stopped";
            assets["small_text"] = "Stopped";
        }
    }else{
        assets["large_image"] = LOGO_URL;
        assets["large_text"] = "AIPlaysAll";
    }
    activity["assets"] = assets;

    if (own.buttons_on){
        QJsonArray buttons;
        QJsonObject github;
        github["label"] = "AIPlaysAll on GitHub";
        github["url"] = GITHUB_URL;
        buttons.append(github);
        if (live && !channel.isEmpty()){
            QJsonObject twitch;
            twitch["label"] = "Watch on Twitch";
            twitch["url"] = "https://www.twitch.tv/" + QString::fromLatin1(QUrl::toPercentEncoding(channel));
            buttons.append(twitch);
        }
        activity["buttons"] = buttons;
    }
    return activity;
}

QJsonObject presence_input_json(const PresenceInput& input){
    QJsonObject json;
    json["program"] = input.program;
    json["running"] = input.running;
    json["stopping"] = input.stopping;
    json["stats"] = input.stats;
    json["story_name"] = input.story_name;
    json["story"] = input.story;
    json["since"] = (qint64)input.since;
    json["live"] = input.live;
    json["channel"] = input.channel;
    return json;
}
PresenceInput presence_input_from_json(const QJsonObject& json){
    PresenceInput input;
    input.program = json.value("program").toString();
    input.running = json.value("running").toBool();
    input.stopping = json.value("stopping").toBool();
    input.stats = json.value("stats").toString();
    input.story_name = json.value("story_name").toString();
    input.story = json.value("story").toString();
    input.since = (int64_t)json.value("since").toDouble();
    input.live = json.value("live").toBool();
    input.channel = json.value("channel").toString();
    return input;
}

QString presence_leader(const std::vector<std::pair<QString, bool>>& told){
    for (const auto& item : told){
        if (item.second){
            return item.first;
        }
    }
    return QString();
}



//  ---------------------------------------------------------------------
//  The status: the local connection to the Discord app
//  ---------------------------------------------------------------------

namespace{

enum class Link{
    OFF,            //  switched off
    NO_DISCORD,     //  no Discord app answers on this computer
    CONNECTING,
    READY,
    REFUSED,        //  Discord closed the connection (a wrong application ID)
    FOLLOWER,       //  another installation shows the status, this one's too
};

QString pipe_name(int index){
#ifdef _WIN32
    //  \\.\pipe\discord-ipc-N: Qt adds the start.
    return "discord-ipc-" + QString::number(index);
#else
    QString folder;
    for (const char* name : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"}){
        folder = qEnvironmentVariable(name);
        if (!folder.isEmpty()){
            break;
        }
    }
    if (folder.isEmpty()){
        folder = "/tmp";
    }
    return folder + "/discord-ipc-" + QString::number(index);
#endif
}

class Presence : public QObject{
public:
    explicit Presence(QObject* parent)
        : QObject(parent)
        , m_socket(new QLocalSocket(this))
        , m_timer(new QTimer(this))
        , m_watch(new QTimer(this))
        , m_share(new QTimer(this))
    {
        connect(m_socket, &QLocalSocket::connected, this, [this]{ on_connected(); });
        connect(m_socket, &QLocalSocket::readyRead, this, [this]{ on_read(); });
        connect(m_socket, &QLocalSocket::disconnected, this, [this]{ on_disconnected(); });
        connect(m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError){ on_error(); });
        m_timer->setInterval(PRESENCE_TICK_MS);
        connect(m_timer, &QTimer::timeout, this, [this]{ tick(); });
        m_timer->start();
        m_share->setInterval(PRESENCE_SHARE_MS);
        connect(m_share, &QTimer::timeout, this, [this]{ share(); });
        m_share->start();
        share();
        m_watch->setInterval(STREAM_WATCH_MS);
        connect(m_watch, &QTimer::timeout, this, [this]{ watch_stream(); watch_story(); watch_stuck(); watch_parts(); });
        m_watch->start();
        QTimer::singleShot(2000, this, [this]{ tick(); });
    }

    //  The settings changed (the panel was put away): the status takes them
    //  at once. Only a change of "on" or of the application ID connects
    //  again (tick() sees those); else the connection stays. (Build 0.3.0.79:
    //  each time the panel was put away the connection was dropped and made
    //  again, with "the connection to the app ended (Discord was closed?)"
    //  in the log.)
    void settings_changed(){
        if (m_link != Link::READY){
            m_next_try = 0;
            m_pipe = 0;
        }
        tick();
    }

    //  "Connect again".
    void again(){
        drop();
        m_next_try = 0;
        m_pipe = 0;
        tick();
    }

    QString status_text() const{
        switch (m_link){
        case Link::OFF:
            return tr_ui("The status is off.");
        case Link::NO_DISCORD:
            return tr_ui("The Discord app does not answer on this computer. Is it open?");
        case Link::CONNECTING:
            return tr_ui("Connecting to the Discord app...");
        case Link::READY:
            return m_user.isEmpty() ? tr_ui("Connected to Discord.") : tr_ui("Connected to Discord as %1.").arg(m_user);
        case Link::REFUSED:
            return tr_ui("Discord refused the connection: %1").arg(m_refusal);
        case Link::FOLLOWER:
            return tr_ui("%1 shows the status in Discord, for every installation.").arg(m_leader_name);
        }
        return QString();
    }
    //  What the status shows now (in English, as Discord shows it).
    QString preview() const{
        return m_preview;
    }

private:
    QString application_id() const{
        //  The field is only shown (and only counts) in developer mode: it
        //  changes only the name and the picture, and a wrong ID gives no
        //  status at all.
        const QString own = STATIC_GLOBALS.DEVELOPER_MODE
            ? QString::fromStdString((std::string)discord_settings().PRESENCE.APPLICATION_ID).trimmed()
            : QString();
        return own.isEmpty() ? QString(OWN_APPLICATION_ID) : own;
    }

    void tick(){
        const PresenceOption& options = discord_settings().PRESENCE;
        if (!options.ON){
            if (m_link == Link::READY){
                send_activity(QJsonObject(), true);
                m_socket->flush();
            }
            drop();
            m_link = Link::OFF;
            m_preview.clear();
            return;
        }
        if (m_follower){
            //  Another installation shows the status, with this one's in it.
            if (m_link == Link::READY){
                send_activity(QJsonObject(), true);
                m_socket->flush();
            }
            drop();
            m_link = Link::FOLLOWER;
            m_preview.clear();
            return;
        }
        if (m_link == Link::FOLLOWER){
            m_link = Link::OFF;
            m_next_try = 0;
            m_pipe = 0;
        }
        if (m_socket->state() != QLocalSocket::UnconnectedState && m_app != application_id()){
            note("Discord: the application ID changed; connecting again.");
            drop();
        }
        if (m_socket->state() == QLocalSocket::UnconnectedState){
            if (now_ms() >= m_next_try){
                connect_next();
            }
            return;
        }
        if (m_link == Link::READY){
            update();
        }
    }

    void connect_next(){
        if (m_link != Link::REFUSED && m_link != Link::NO_DISCORD){
            m_link = Link::CONNECTING;
        }
        m_app = application_id();
        m_buffer.clear();
        m_socket->connectToServer(pipe_name(m_pipe));
    }

    void on_connected(){
        m_link = Link::CONNECTING;
        QJsonObject hello;
        hello["v"] = 1;
        hello["client_id"] = m_app;
        m_socket->write(ipc_frame(Op::HANDSHAKE, QJsonDocument(hello).toJson(QJsonDocument::Compact)));
        note("Discord: the app answers on " + pipe_name(m_pipe).toStdString() + "; logging in with application " + m_app.toStdString() + ".");
    }

    void on_error(){
        if (m_link == Link::READY || m_socket->state() == QLocalSocket::ConnectedState){
            return;     //  on_disconnected() says it
        }
        m_pipe++;
        if (m_pipe < PIPES){
            QTimer::singleShot(0, this, [this]{
                if (m_socket->state() == QLocalSocket::UnconnectedState){
                    connect_next();
                }
            });
            return;
        }
        m_pipe = 0;
        if (m_link != Link::NO_DISCORD && m_link != Link::REFUSED){
            note("Discord: no Discord app answers on this computer (discord-ipc-0 to 9). Open Discord; AIPlaysAll tries again every 30 seconds.", true);
            m_link = Link::NO_DISCORD;
        }
        if (m_link != Link::REFUSED){
            m_next_try = now_ms() + RETRY_MS;
        }
    }

    void on_disconnected(){
        if (m_link == Link::READY){
            note("Discord: the connection to the app ended (Discord was closed?). Trying again in 30 seconds.", true);
            m_link = Link::NO_DISCORD;
            m_next_try = now_ms() + RETRY_MS;
        }
        m_buffer.clear();
        m_last_sent.clear();
    }

    void on_read(){
        m_buffer += m_socket->readAll();
        while (true){
            Op op = Op::FRAME;
            QByteArray json;
            int used = 0;
            bool broken = false;
            if (!read_ipc_frame(m_buffer, op, json, used, broken)){
                if (broken){
                    note("Discord: a frame that cannot be read; connecting again.", true);
                    drop();
                }
                return;
            }
            m_buffer.remove(0, used);
            handle(op, QJsonDocument::fromJson(json).object(), json);
        }
    }

    void handle(Op op, const QJsonObject& message, const QByteArray& raw){
        switch (op){
        case Op::PING:
            m_socket->write(ipc_frame(Op::PONG, raw));
            return;
        case Op::CLOSE:{
            const int code = message.value("code").toInt();
            m_refusal = message.value("message").toString() + " (" + QString::number(code) + ")";
            note("Discord closed the connection: " + m_refusal.toStdString() +
                (code == 4000 ? ". Is the application ID right?" : ""), true);
            m_link = Link::REFUSED;
            m_next_try = now_ms() + REFUSED_RETRY_MS;
            m_socket->abort();
            return;
        }
        case Op::FRAME:{
            const QString event = message.value("evt").toString();
            if (event == "READY"){
                const QJsonObject user = message.value("data").toObject().value("user").toObject();
                m_user = user.value("global_name").toString();
                if (m_user.isEmpty()){
                    m_user = user.value("username").toString();
                }
                m_link = Link::READY;
                m_last_sent.clear();
                note("Discord: connected" + (m_user.isEmpty() ? std::string() : " as " + m_user.toStdString()) + ".");
                update();
            }else if (event == "ERROR"){
                const QJsonObject data = message.value("data").toObject();
                note("Discord did not take the status: " + data.value("message").toString().toStdString() +
                    " (" + std::to_string(data.value("code").toInt()) + ").", true);
            }
            return;
        }
        default:
            return;
        }
    }

    PresenceInput gather() const{
        const PresenceOption& options = discord_settings().PRESENCE;
        PresenceInput input;
        input.pa_application = application_id() == PA_APPLICATION_ID;
        input.stats_on = options.STATS;
        input.buttons_on = options.BUTTONS;

        const std::map<uint64_t, ProgramTrackingState> programs = ProgramTracker::instance().all_programs();
        const ProgramTrackingState* shown = nullptr;
        for (const auto& item : programs){
            if (shown == nullptr || (item.second.state == ProgramState::RUNNING && shown->state != ProgramState::RUNNING)){
                shown = &item.second;
            }
        }
        if (shown != nullptr){
            //  The name in the list ("Pokemon FRLG: AutoStory"), not the
            //  identifier ("PokemonFRLG:AutoStory").
            const std::string title = program_title(shown->name);
            input.program = QString::fromStdString(title.empty() ? shown->name : title);
            input.running = shown->state == ProgramState::RUNNING;
            input.stopping = shown->state == ProgramState::STOPPING;
            input.stats = QString::fromStdString(shown->stats);
            const StoryProgress story = story_progress();
            if (story.running){
                input.story_name = QString::fromStdString(story.game);
                input.story = story_status(story, run_resets());
                m_story_program = shown->name;
                m_story_name = input.story_name;
                m_story_line = input.story;
            }else if (!input.running && shown->name == m_story_program){
                //  Stopped: where the story was when it stopped.
                input.story_name = m_story_name;
                input.story = m_story_line;
            }
            if (input.running){
                input.since = std::chrono::duration_cast<std::chrono::seconds>(
                    shown->last_state_change.time_since_epoch()
                ).count();
            }
        }
        input.live = stream_live();
        input.channel = twitch_channel();
        return input;
    }

    static bool stream_live(){
        //  AIPlaysAll's own stream to Twitch (AIPlaysAll_DirectStream.h).
        const DirectStream::State state = DirectStream::status().state;
        return state == DirectStream::State::LIVE || state == DirectStream::State::RECONNECTING;
    }

    void update(){
        std::vector<PresenceInput> inputs{gather()};
        for (const PresenceInput& other : m_others){
            inputs.push_back(other);
        }
        const QJsonObject activity = presence_activity(inputs);
        send_activity(activity, false);
    }

    //  Every few seconds: tells the other installations what this one does,
    //  and reads what they tell. The first installation (by number) that has
    //  the status on shows it for all: Discord shows one status, and two
    //  connections with the same application would take turns.
    void share(){
        const std::string scratch = shared_base_path();
        const QString own_file = QString::fromStdString(instance_meta_path(scratch, current_instance())) + PRESENCE_SHARE_FILE;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const bool on = discord_settings().PRESENCE.ON;
        if (on){
            QJsonObject json;
            json["updated"] = now;
            json["pid"] = (qint64)QCoreApplication::applicationPid();
            json["input"] = presence_input_json(gather());
            m_share_file.write(own_file, QJsonDocument(json).toJson(QJsonDocument::Compact));
        }else{
            m_share_file.close();
            QFile::remove(own_file);
        }

        std::vector<std::pair<QString, bool>> told;
        std::vector<std::pair<QString, PresenceInput>> inputs;
        QString leader_name;
        const QString self = QString::fromStdString(current_instance());
        const std::vector<InstanceInfo> infos = InstanceRegistry(scratch).list(now, false);
        std::map<QString, QString> names;
        bool self_listed = false;
        for (const InstanceInfo& info : infos){
            names[info.id] = info.name.isEmpty() ? tr_ui("Installation %1").arg(info.id) : info.name;
            if (info.id == self){
                told.emplace_back(self, on);
                self_listed = true;
                continue;
            }
            bool fresh = false;
            if (info.running){
                const QJsonObject json = read_steady_json(
                    QString::fromStdString(instance_meta_path(scratch, info.id.toStdString())) + PRESENCE_SHARE_FILE
                );
                const qint64 updated = (qint64)json.value("updated").toDouble();
                fresh = updated > 0 && now - updated <= PRESENCE_SHARE_FRESH_MS && now - updated >= -PRESENCE_SHARE_FRESH_MS;
                if (fresh){
                    inputs.emplace_back(info.id, presence_input_from_json(json.value("input").toObject()));
                }
            }
            told.emplace_back(info.id, fresh);
        }
        const QString leader = presence_leader(told);
        //  Not in the list (it should be): it shows its own.
        const bool follower = on && self_listed && !leader.isEmpty() && leader != self;
        m_leader_name = follower ? names[leader] : QString();
        m_others.clear();
        if (!follower){
            for (auto& item : inputs){
                m_others.push_back(std::move(item.second));
            }
        }
        if (follower != m_follower){
            m_follower = follower;
            note(follower
                ? "Discord: " + m_leader_name.toStdString() + " shows the status, for this installation too."
                : std::string("Discord: this installation shows the status (with the other installations in it)."));
            tick();
        }
    }

    void send_activity(const QJsonObject& activity, bool clear){
        const QByteArray body = QJsonDocument(activity).toJson(QJsonDocument::Compact);
        if (!clear && body == m_last_sent){
            return;
        }
        QJsonObject args;
        args["pid"] = (qint64)QCoreApplication::applicationPid();
        if (!clear){
            args["activity"] = activity;
        }
        QJsonObject command;
        command["cmd"] = "SET_ACTIVITY";
        command["args"] = args;
        command["nonce"] = QString::number(++m_nonce);
        m_socket->write(ipc_frame(Op::FRAME, QJsonDocument(command).toJson(QJsonDocument::Compact)));
        m_last_sent = clear ? QByteArray() : body;
        m_preview = clear ? QString() : activity.value("details").toString() + "\n" + activity.value("state").toString();
    }

    void drop(){
        //  Our own end of the connection: not "Discord was closed?" in
        //  on_disconnected(), which abort() calls.
        if (m_link == Link::READY || m_link == Link::CONNECTING){
            m_link = Link::OFF;
        }
        m_socket->abort();
        m_buffer.clear();
        m_last_sent.clear();
        if (m_link == Link::READY || m_link == Link::CONNECTING){
            m_link = Link::OFF;
        }
    }

    //  A story program: a message for each badge it wins. The badges it had
    //  when it started (a run from a later part) are not new; the count is
    //  taken once its first part is set.
    void watch_story(){
        const StoryProgress story = story_progress();
        const std::vector<size_t> won = m_badges.new_badges(story);
        if (won.empty() || !discord_settings().MESSAGES.BADGES){
            return;
        }
        const size_t had = badges_had_count(story);
        for (size_t i : won){
            send_message(
                story.badges[i] + " Badge", COLOR_DONE,
                badge_fields(story, i, had, now_ms()),
                {"Story"}, false
            );
        }
    }

    //  A run that seems stuck while it runs (AIPlaysAll_StuckWatch.h): what
    //  the program tells now, for the rules.
    void watch_stuck(){
        MessagesOption& options = discord_settings().MESSAGES;
        StuckInput input;
        const ProgramTrackingState* running = nullptr;
        const std::map<uint64_t, ProgramTrackingState> programs = ProgramTracker::instance().all_programs();
        for (const auto& item : programs){
            if (item.second.state == ProgramState::RUNNING){
                running = &item.second;
                break;
            }
        }
        if (!options.STUCK || running == nullptr){
            m_stuck.step(now_ms(), input, 0, 0, RECOVERY_WINDOW_MS);
            return;
        }
        const std::string title = program_title(running->name);
        input.running = true;
        input.program = title.empty() ? running->name : title;
        input.progress = running->stats;
        const StoryProgress story = story_progress();
        if (story.running){
            input.progress += "\n" + story.part_id + "|" + std::to_string(story.step) + "|" + story.doing + "|" +
                story.note + "|" + std::to_string(story.saved_when);
        }
        input.signs = run_signs();
        const int64_t ran_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time() - running->last_state_change
        ).count();
        const std::vector<StuckAlert> alerts = m_stuck.step(
            now_ms(), input,
            (int64_t)(uint16_t)options.STUCK_MINUTES * 60 * 1000,
            (size_t)(uint16_t)options.STUCK_RECOVERIES,
            RECOVERY_WINDOW_MS
        );
        for (const StuckAlert& alert : alerts){
            run_stuck(alert, input.program, running->stats, ran_ms);
        }
    }

    //  A part of the program that keeps failing, or that works again
    //  (AIPlaysAll_PartCounts.h, which wrote it in the log already).
    void watch_parts(){
        for (const auto& item : ProgramTracker::instance().all_programs()){
            if (item.second.state == ProgramState::RUNNING){
                PartCounts::watch_counters(item.second.stats);
                break;
            }
        }
        for (const PartCounts::Alert& alert : PartCounts::take_alerts()){
            if (!discord_settings().MESSAGES.PARTS){
                continue;
            }
            part_failing(alert);
        }
    }

    //  The stream: a message when it goes live and when it ends.
    void watch_stream(){
        const bool live = stream_live();
        if (!m_watching){
            //  A stream that was already live when AIPlaysAll started is not new.
            m_watching = true;
            m_was_live = live;
            return;
        }
        if (live){
            m_live_ms = DirectStream::status().live_ms;
        }
        if (live == m_was_live){
            return;
        }
        m_was_live = live;
        if (!discord_settings().MESSAGES.STREAM){
            return;
        }
        const QString channel = twitch_channel();
        const std::string link = channel.isEmpty()
            ? std::string()
            : "[twitch.tv/" + channel.toStdString() + "](https://www.twitch.tv/" + channel.toStdString() + ")";
        std::string program;
        for (const auto& item : ProgramTracker::instance().all_programs()){
            if (item.second.state == ProgramState::RUNNING){
                program = item.second.name;
                break;
            }
        }
        if (live){
            g_detours_this_stream.store(0);
            send_message(
                "Stream live", COLOR_LIVE,
                {
                    {"Channel:", link},
                    {"Program:", program},
                },
                {"Stream"}, true
            );
        }else{
            const int detours = g_detours_this_stream.load();
            send_message(
                "Stream ended", COLOR_ENDED,
                {
                    {"Channel:", link},
                    {"Live for:", duration_text(m_live_ms)},
                    {"Detours of the chat:", detours > 0 ? std::to_string(detours) : std::string()},
                },
                {"Stream"}, false
            );
            m_live_ms = 0;
        }
    }

private:
    QLocalSocket* m_socket;
    QTimer* m_timer;
    QTimer* m_watch;
    QTimer* m_share;
    SteadyFile m_share_file;
    Link m_link = Link::OFF;
    QString m_app;
    int m_pipe = 0;
    int64_t m_next_try = 0;
    QByteArray m_buffer;
    QByteArray m_last_sent;
    QString m_preview;
    QString m_user;
    QString m_refusal;
    uint64_t m_nonce = 0;
    bool m_watching = false;
    bool m_was_live = false;
    int64_t m_live_ms = 0;
    //  The last story program, to say where it stopped (gather() keeps it).
    mutable std::string m_story_program;
    mutable QString m_story_name;
    mutable QString m_story_line;
    //  The other installations (share()).
    bool m_follower = false;
    QString m_leader_name;
    std::vector<PresenceInput> m_others;
    //  The badges of the story program that runs (watch_story()).
    BadgeWatch m_badges;
    //  A run that seems stuck (watch_stuck()).
    StuckRules m_stuck;
};

QPointer<Presence>& presence(){
    static QPointer<Presence> instance;
    return instance;
}

}



//  ---------------------------------------------------------------------
//  The messages
//  ---------------------------------------------------------------------

void send_message(
    const std::string& title, uint32_t color,
    const std::vector<std::pair<std::string, std::string>>& fields,
    const std::vector<std::string>& tags, bool ping
){
    send_message(title, color, fields, tags, std::string(), ping);
}

size_t webhooks_for(const std::vector<std::string>& tags){
    return matching_webhooks(tags);
}

void send_message(
    const std::string& title, uint32_t color,
    const std::vector<std::pair<std::string, std::string>>& fields,
    const std::vector<std::string>& tags, const std::string& picture, bool ping
){
    if (ping){
        PcAlert::message(title, fields, tags);
    }
    std::vector<std::string> all = tags;
    if (std::find(all.begin(), all.end(), "Notifs") == all.end()){
        all.push_back("Notifs");
    }
    std::string tag_text;
    for (const std::string& tag : all){
        tag_text += (tag_text.empty() ? "" : ", ") + tag;
    }
    if (!GlobalSettings::instance().DISCORD->webhooks.enabled()){
        note("Discord: \"" + title + "\" not sent: the Discord webhooks are switched off.");
        return;
    }
    const size_t count = matching_webhooks(all);
    if (count == 0){
        note("Discord: \"" + title + "\" not sent: no webhook has one of the tags " + tag_text + ".");
        return;
    }
    std::shared_ptr<PendingFileSend> file;
    JsonObject embed = make_embed(title, color, fields);
    if (!picture.empty() && QFileInfo::exists(QString::fromStdString(picture))){
        file = std::make_shared<PendingFileSend>(picture, true);
        JsonObject image;
        image["url"] = "attachment://" + file->filename();
        embed["image"] = std::move(image);
    }
    JsonArray embeds;
    embeds.push_back(std::move(embed));
    Integration::DiscordWebhook::send_embed(global_logger_tagged(), ping, all, embeds, file);
    note("Discord: \"" + title + "\" sent to " + std::to_string(count) + " webhook(s) (tags " + tag_text + ").");
}

//  How long since the badge before "badge" was won in this run (empty when
//  that one was had at the start, or there is none).
static std::string since_last_badge(const StoryProgress& story, size_t badge, int64_t now){
    if (badge == 0 || badge > story.badges_won_when.size()){
        return "";
    }
    const int64_t before = story.badges_won_when[badge - 1];
    const int64_t at = badge < story.badges_won_when.size() && story.badges_won_when[badge] > 0
        ? story.badges_won_when[badge] : now;
    return before > 0 && at > before ? duration_text(at - before) : std::string();
}

std::vector<std::pair<std::string, std::string>> badge_fields(
    const StoryProgress& story, size_t badge, size_t had, int64_t now
){
    return {
        {"Program:", story.game},
        {"Badge:", badge < story.badges.size() ? story.badges[badge] + " Badge" : std::string()},
        {"Badges:", std::to_string(had) + "/" + std::to_string(story.badges.size())},
        {"Now:", story.chapter > 0 ? "Chapter " + std::to_string(story.chapter) + ": " + story.part : story.part},
        {"Run time:", story.started_when > 0 && now > story.started_when ? duration_text(now - story.started_when) : std::string()},
        {"Since the last badge:", since_last_badge(story, badge, now)},
    };
}

std::vector<std::pair<std::string, std::string>> program_end_fields(
    const std::string& title, ProgramEnd end, const std::string& reason,
    const std::string& stats, int64_t ran_ms, const QString& story, const QString& installation,
    const std::string& run_summary
){
    std::string counters = stats;
    while (!counters.empty() && (counters.back() == '\n' || counters.back() == '\r' || counters.back() == ' ')){
        counters.pop_back();
    }
    std::vector<std::pair<std::string, std::string>> fields{
        {"Program:", title},
        {"Installation:", installation.toStdString()},
        {end == ProgramEnd::FAILED ? "Error:" : "Why:", end == ProgramEnd::STOPPED ? std::string() : field_text(reason)},
        {"Ran for:", ran_ms > 0 ? duration_text(ran_ms) : std::string()},
        {"Where:", story.toStdString()},
        {"This run:", run_summary},
        {"Counters:", counters},
    };
    if (end == ProgramEnd::FAILED){
        //  After the error: what it means and what to do, when that is known
        //  (AIPlaysAll_ErrorHelp.h).
        fields.insert(fields.begin() + 3, help_field(reason));
    }
    return fields;
}

QString this_installation(){
    QString installation;
    if (!is_main_instance()){
        const QString id = QString::fromStdString(current_instance());
        installation = InstanceRegistry(shared_base_path()).read(id, QDateTime::currentMSecsSinceEpoch(), false).name;
        if (installation.isEmpty()){
            installation = "Installation " + id;
        }
    }
    return installation;
}

namespace{

//  The message about a story program that stopped by an error waits for
//  the test log (made by the window a moment later, story_stop_test_log())
//  for at most STOP_WAIT_MS; then it goes without.
constexpr int STOP_WAIT_MS = 20 * 1000;
struct PendingStop{
    bool waiting = false;
    uint64_t id = 0;
    std::string heading;
    std::vector<std::pair<std::string, std::string>> fields;
};
std::mutex& stop_lock(){
    static std::mutex lock;
    return lock;
}
PendingStop& pending_stop(){
    static PendingStop stop;
    return stop;
}
//  "id" 0: whichever waits.
void send_pending_stop(uint64_t id, const std::string& test_log){
    PendingStop stop;
    {
        std::lock_guard<std::mutex> lg(stop_lock());
        PendingStop& waiting = pending_stop();
        if (!waiting.waiting || (id != 0 && waiting.id != id)){
            return;
        }
        stop = waiting;
        waiting.waiting = false;
    }
    for (auto& field : stop.fields){
        if (field.first == "Test log:"){
            field.second = test_log;
        }
    }
    send_message(stop.heading, COLOR_FAILED, stop.fields, {"Programs"}, true);
}

}

std::string story_last_save_text(const StoryProgress& story, int64_t stopped){
    if (story.saved_when > 0 && story.saved_when >= story.started_when && !story.saved_at.empty()){
        std::string text = story.saved_at;
        if (stopped > story.saved_when){
            text += " (" + short_duration(stopped - story.saved_when) + " before the stop)";
        }
        return text;
    }
    if (!story.first_part.empty()){
        return "None in this run: the save it started from, " + story.first_part;
    }
    return "None in this run";
}

std::string story_next_text(const RestartDecision& decision){
    if (decision.restart && !decision.board.empty()){
        return "Starts again by itself from the last save when the board (" + decision.board + ") is connected to the computer again (" +
            decision.why + "). To prevent that, close the error card on the programs page.";
    }
    if (decision.restart){
        return "Starts again by itself from the last save in " + std::to_string(RESTART_WAIT_MS / 1000) + " seconds (" + decision.why +
            "). To prevent that, close the error card on the programs page.";
    }
    if (!decision.why.empty()){
        return "Not started again: " + decision.why + " Press Start on the programs page to go on from the last save.";
    }
    return "Press Start on the programs page to go on from the last save. (\"Start again by itself after an error\" "
        "in the program's options does that for you, at most " + std::to_string(RESTARTS_PER_HOUR) + " times an hour.)";
}

std::vector<std::pair<std::string, std::string>> story_stop_fields(
    const std::vector<std::pair<std::string, std::string>>& end_fields,
    const StoryProgress& story, int64_t stopped, const RestartDecision& decision, const std::string& test_log
){
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& field : end_fields){
        out.emplace_back(field.first, scrub_private_text(QString::fromStdString(field.second)).toStdString());
        if (field.first == "Where:"){
            std::string doing = story.note.empty() ? story.doing : story.note;
            if (story.step > 0 && story.step_count > 0){
                doing = "Step " + std::to_string(story.step) + " of " + std::to_string(story.step_count) +
                    (doing.empty() ? std::string() : ": " + doing);
            }
            out.emplace_back("Doing:", scrub_private_text(QString::fromStdString(doing)).toStdString());
            out.emplace_back("Last save:", story_last_save_text(story, stopped));
        }
    }
    out.emplace_back("Next:", story_next_text(decision));
    out.emplace_back("Test log:", test_log);
    return out;
}

void story_stop_test_log(const QString& path){
    if (path.isEmpty()){
        send_pending_stop(0, "");
        return;
    }
    //  Not the whole path: it has the name of the Windows account.
    send_pending_stop(0, "Debug/" + QFileInfo(path).fileName().toStdString() +
        " in the folder of AIPlaysAll (Copy for AI on the programs page gives the same)");
}

void program_started(const std::string& title){
    if (is_test_run()){
        return;
    }
    const QString installation = this_installation();
    DiscordLog::program_started(installation.isEmpty() ? title : title + " (" + installation.toStdString() + ")");
}

void program_ended(
    const std::string& title, ProgramEnd end, const std::string& reason,
    const std::string& stats, int64_t ran_ms, bool own_message
){
    if (is_test_run()){
        return;
    }
    //  The last lines of its log, after the message about the end (if there is one).
    ScopeExit last_lines([]{ DiscordLog::program_ended(); });
    const char* what = end == ProgramEnd::FINISHED ? "finished" : end == ProgramEnd::STOPPED ? "stopped" : "stopped by an error";
    if (end != ProgramEnd::STOPPED){
        PcAlert::message("Program " + std::string(what), {{"Message:", reason}}, {}, title);
    }
    if (!discord_settings().MESSAGES.ENDS){
        return;
    }
    //  A story program: where it was, if it ran in this run.
    QString story;
    std::string summary;
    StoryProgress last = last_story_progress();
    const bool story_ran = !last.game.empty() && last.started_when > 0 && last.started_when >= now_ms() - ran_ms - 5000;
    if (story_ran){
        summary = story_run_summary(last);
        last.running = true;
        RunResets resets = run_resets();
        resets.running = resets.known;
        story = story_status(last, resets);
    }
    //  A story program that stopped by an error says more than the
    //  program's own message (where, the last save, the test log, whether it
    //  starts again: 13 December 2026, it stopped while the stream was live),
    //  so it goes even then.
    const bool story_stop = story_ran && end == ProgramEnd::FAILED;
    if (own_message && !story_stop){
        note("Discord: " + title + " " + what + "; the program sent its own message about it.");
        return;
    }
    const QString installation = this_installation();
    std::string heading = "Program " + std::string(what);
    std::vector<std::pair<std::string, std::string>> fields =
        program_end_fields(title, end, reason, stats, ran_ms, story, installation, summary);
    //  What failed on the way, the most time lost first.
    fields.emplace_back("What failed:", scrub_private_text(
        QString::fromStdString(PartCounts::short_list(PartCounts::run_parts().parts))
    ).toStdString());
    if (story_stop){
        uint64_t id = 0;
        {
            static std::atomic<uint64_t> next_id{1};
            id = next_id.fetch_add(1);
            std::lock_guard<std::mutex> lg(stop_lock());
            PendingStop& waiting = pending_stop();
            waiting.waiting = true;
            waiting.id = id;
            waiting.heading = (last.game.empty() ? title : last.game) + " stopped by an error";
            waiting.fields = story_stop_fields(fields, last, now_ms(), last_restart_decision(), "");
        }
        //  From the program's thread: the timer goes on the window's.
        QCoreApplication* app = QCoreApplication::instance();
        if (app == nullptr){
            send_pending_stop(id, "");
            return;
        }
        QMetaObject::invokeMethod(app, [app, id]{
            QTimer::singleShot(STOP_WAIT_MS, app, [id]{ send_pending_stop(id, ""); });
        }, Qt::QueuedConnection);
        return;
    }
    send_message(
        heading, end == ProgramEnd::FINISHED ? COLOR_DONE : end == ProgramEnd::STOPPED ? COLOR_ENDED : COLOR_FAILED,
        fields, {"Programs"}, end == ProgramEnd::FAILED
    );
}

std::vector<std::pair<std::string, std::string>> new_build_fields(const NewBuild& build){
    //  At most 8 points: the message is a heads-up, the whole list is on the page.
    std::string news;
    const size_t SHOWN = 8;
    for (size_t c = 0; c < build.news.size() && c < SHOWN; c++){
        news += "- " + build.news[c] + "\n";
    }
    if (build.news.size() > SHOWN){
        news += "... and " + std::to_string(build.news.size() - SHOWN) + " more on its page.\n";
    }
    std::string build_text = build.build;
    if (!build.channel.empty()){
        build_text += " (" + build.channel + " builds)";
    }
    return {
        {"Build:", build_text},
        {"Published:", build.date},
        {"You have:", build.current},
        {"What's new:", news},
        {"How to get it:",
            "Click the green Update " + build.build + " button in the top bar of AIPlaysAll, or About > Check for updates. "
            "Nothing is installed until you click Install."},
        {"Page:", build.page_url.empty() ? std::string() : "[GitHub](" + build.page_url + ")"},
    };
}

std::string new_build_not_sent_reason(){
    if (!discord_settings().MESSAGES.UPDATES){
        return "the option \"A newer build of AIPlaysAll is out\" is off (Discord panel, tab Channels)";
    }
    if (!GlobalSettings::instance().DISCORD->webhooks.enabled()){
        return "the Discord webhooks are switched off (Discord panel, tab Channels)";
    }
    if (matching_webhooks({"Updates", "Notifs"}) == 0){
        return "no webhook has the tag Updates or Notifs: add Updates to the tags of a webhook (Discord panel, tab Channels)";
    }
    return "";
}

bool new_build_wanted(){
    return !is_test_run() && new_build_not_sent_reason().empty();
}

size_t new_build_test(){
    NewBuild build;
    build.build = PROGRAM_BUILD;
    build.current = PROGRAM_BUILD;
    build.news.push_back("This is a test: when a newer build is out, this message comes once, with what is new in it.");
    note("Discord: test of the message about a newer build.");
    const size_t count = matching_webhooks({"Updates", "Notifs"});
    send_message("Test: AIPlaysAll " + build.build + " is out", COLOR_TEST, new_build_fields(build), {"Updates"});
    return count;
}

void new_build_out(const NewBuild& build){
    if (is_test_run() || !discord_settings().MESSAGES.UPDATES){
        return;
    }
    send_message("AIPlaysAll " + build.build + " is out", COLOR_DONE, new_build_fields(build), {"Updates"});
}

std::string stuck_title(const StuckAlert& alert){
    switch (alert.kind){
    case StuckKind::NO_PROGRESS:
        return "Stuck? No progress for " + duration_text(alert.quiet_ms);
    case StuckKind::KEEPS_GOING_BACK:
        return "Stuck? Recovered " + std::to_string(alert.recoveries) + " times in 30 minutes";
    case StuckKind::MOVING_AGAIN:
        return "Moving again";
    }
    return "";
}

std::vector<std::pair<std::string, std::string>> stuck_fields(
    const StuckAlert& alert, const std::string& program, const QString& installation,
    const QString& story, const std::string& doing, const std::string& stats, int64_t ran_ms
){
    std::string counters = stats;
    while (!counters.empty() && (counters.back() == '\n' || counters.back() == '\r' || counters.back() == ' ')){
        counters.pop_back();
    }
    std::string what;
    switch (alert.kind){
    case StuckKind::NO_PROGRESS:
        what = "Nothing it tells changed for " + duration_text(alert.quiet_ms) + ". It still runs: look at it, or stop it.";
        break;
    case StuckKind::KEEPS_GOING_BACK:
        what = (alert.last_recovery.empty() ? std::string("It went back") : alert.last_recovery) + ": " +
            std::to_string(alert.recoveries) + " times in 30 minutes. It still runs.";
        break;
    case StuckKind::MOVING_AGAIN:
        what = "Something changed again after " + duration_text(alert.quiet_ms) + ".";
        break;
    }
    return {
        {"Program:", program},
        {"Installation:", installation.toStdString()},
        {"What:", what},
        {"Where:", story.toStdString()},
        {"Doing:", doing},
        {"Running for:", ran_ms > 0 ? duration_text(ran_ms) : std::string()},
        {"Counters:", story.isEmpty() ? counters : std::string()},
    };
}

void run_stuck(
    const StuckAlert& alert, const std::string& program, const std::string& stats, int64_t ran_ms
){
    if (is_test_run()){
        return;
    }
    const std::string title = stuck_title(alert);
    global_logger_tagged().log(
        "Stuck watch: " + program + ": " + title + ".",
        alert.kind == StuckKind::MOVING_AGAIN ? COLOR_BLUE : COLOR_ORANGE
    );
    QString story;
    std::string doing;
    const StoryProgress progress = story_progress();
    if (progress.running){
        story = story_status(progress, run_resets());
        doing = progress.note.empty() ? progress.doing : progress.note;
    }
    send_message(
        title, alert.kind == StuckKind::MOVING_AGAIN ? COLOR_DONE : COLOR_FAILED,
        stuck_fields(alert, program, this_installation(), story, doing, stats, ran_ms),
        {"Programs", "Stuck"}, alert.kind != StuckKind::MOVING_AGAIN
    );
}

void needs_person(
    const std::string& title, const std::vector<std::pair<std::string, std::string>>& fields, bool ping
){
    if (is_test_run() || !discord_settings().MESSAGES.STUCK){
        return;
    }
    std::vector<std::pair<std::string, std::string>> all = fields;
    all.emplace_back("Installation:", this_installation().toStdString());
    send_message(title, COLOR_FAILED, all, {"Programs", "Stuck"}, ping);
}

void part_failing(const PartCounts::Alert& alert){
    std::vector<std::pair<std::string, std::string>> fields =
        PartCounts::alert_fields(alert, this_installation().toStdString());
    for (auto& field : fields){
        field.second = scrub_private_text(QString::fromStdString(field.second)).toStdString();
    }
    send_message(
        PartCounts::alert_title(alert), alert.works_again ? COLOR_DONE : COLOR_FAILED,
        fields, {"Programs", "Stuck"}, !alert.works_again
    );
}

void detour_done(
    const std::string& game, const std::string& idea, const std::string& by, size_t votes,
    bool reached, bool timed_out, bool stopped, int64_t used_ms
){
    g_detours_this_stream.fetch_add(1);
    if (!discord_settings().MESSAGES.DETOURS){
        return;
    }
    std::string title;
    uint32_t color = COLOR_FAILED;
    if (reached){
        title = "Detour done";
        color = COLOR_DONE;
    }else if (stopped){
        title = "Detour ended by a moderator";
        color = COLOR_ENDED;
    }else if (timed_out){
        title = "Detour: the time ran out";
    }else{
        title = "Detour ended";
    }
    send_message(
        title, color,
        {
            {"Game:", game},
            {"Detour:", idea},
            {"Chosen by:", by.empty() ? std::string() : by + " (" + std::to_string(votes) + (votes == 1 ? " vote)" : " votes)")},
            {"Time:", used_ms > 0 ? duration_text(used_ms) : std::string()},
        },
        {"AIPlays"}, false
    );
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

void start(){
    if (is_test_run() || !presence().isNull()){
        return;
    }
    presence() = new Presence(QCoreApplication::instance());
    //  The webhooks are the same in every installation: what another one
    //  changed comes here within a few seconds.
    take_shared_webhooks();
    sync_shared_settings();
    QTimer* timer = new QTimer(QCoreApplication::instance());
    timer->setInterval(SHARED_WEBHOOKS_CHECK_MS);
    QObject::connect(timer, &QTimer::timeout, timer, []{
        take_shared_webhooks();
        sync_shared_settings();
    });
    timer->start();
    DiscordCleanup::start([](const std::string& text, bool problem){
        note(text, problem);
        global_logger_tagged().log(text, problem ? COLOR_ORANGE : COLOR_BLUE);
    });
    //  (Not in the log: what is in there would be sent.)
    DiscordLog::start(note);
}



//  ---------------------------------------------------------------------
//  The test of the webhooks: each one gets a message, and says what Discord
//  (or ntfy, or another address: AIPlaysAll_OtherWebhooks.h) answered.
//  ---------------------------------------------------------------------

namespace{

//  A row of the table of webhooks, and what Discord answered to its test.
struct WebhookRow{
    size_t row = 0;             //  as the table counts: from 1
    std::string label;
    std::string tags;
    std::string channel;        //  the ID of the channel it posted in
    std::string webhook;        //  the name of the webhook in Discord
};

std::string webhook_row_name(const WebhookRow& row){
    return std::to_string(row.row) + " (" + (row.label.empty() ? std::string("no description") : row.label) + ")";
}

//  The test message: which row sent it, so a row with the address of another
//  channel shows at once.
JsonObject webhook_test_embed(const WebhookRow& row){
    return make_embed(
        "Test from AIPlaysAll", COLOR_TEST,
        {
            {"Row in the table:", webhook_row_name(row)},
            {"Tags:", row.tags.empty() ? std::string("none") : row.tags},
            {"Message:", "This channel gets AIPlaysAll's messages with these tags. Not the channel you meant? "
                "Then this row has the webhook URL of another channel."},
        }
    );
}

//  Discord's answer to a message sent with wait=true: the message, with the
//  channel and the webhook's name as its author.
void read_webhook_answer(WebhookRow& row, const QByteArray& answer){
    const QJsonObject message = QJsonDocument::fromJson(answer).object();
    row.channel = message.value("channel_id").toString().toStdString();
    row.webhook = message.value("author").toObject().value("username").toString().toStdString();
}

//  The rows that post in the same channel, each group as "1 (a) + 4 (b)".
std::vector<std::string> rows_with_one_channel(const std::vector<WebhookRow>& rows){
    std::map<std::string, std::vector<WebhookRow>> channels;
    for (const WebhookRow& row : rows){
        if (!row.channel.empty()){
            channels[row.channel].push_back(row);
        }
    }
    std::vector<std::string> out;
    for (auto& channel : channels){
        std::vector<WebhookRow>& group = channel.second;
        if (group.size() < 2){
            continue;
        }
        //  The answers come in any order.
        std::sort(group.begin(), group.end(), [](const WebhookRow& a, const WebhookRow& b){ return a.row < b.row; });
        std::string text;
        for (const WebhookRow& row : group){
            text += (text.empty() ? "" : " + ") + webhook_row_name(row);
        }
        out.push_back(std::move(text));
    }
    return out;
}

class WebhookTest : public QObject{
public:
    //  "same_channel": the rows that post in one channel (empty: none do).
    explicit WebhookTest(std::function<void(bool ok, const std::string& same_channel)> done)
        : QObject(QCoreApplication::instance())
        , m_network(new QNetworkAccessManager(this))
        , m_done(std::move(done))
    {}

    void start(){
        note("Discord: test of the webhooks.");
        Integration::DiscordSettingsOption& settings = GlobalSettings::instance().DISCORD;
        if (!settings.webhooks.enabled()){
            note("The Discord webhooks are switched off: switch on \"Discord Webhook Settings\" on the tab Channels.", true);
            finish(false);
            return;
        }
        size_t index = 0;
        for (const auto& url : settings.webhooks.urls.copy_snapshot()){
            index++;
            if (!url->enabled){
                continue;
            }
            const std::string address = (std::string)url->url;
            std::string name = (std::string)url->label;
            if (name.empty()){
                name = "a webhook without a description";
            }
            if (address.empty()){
                note(name + ": no webhook URL.", true);
                m_failed = true;
                continue;
            }
            QUrl target = OtherWebhooks::address_of(address);
            if (OtherWebhooks::kind_of(target) != OtherWebhooks::Kind::DISCORD){
                test_other(target, name, (std::string)url->tags_text);
                continue;
            }
            if (!target.isValid() || target.scheme() != "https" || !target.path().contains("/webhooks/")){
                note(name + ": this is not the address of a webhook (https://discord.com/api/webhooks/...).", true);
                m_failed = true;
                continue;
            }
            QUrlQuery query(target);
            query.addQueryItem("wait", "true");
            target.setQuery(query);
            QNetworkRequest request(target);
            request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
            request.setTransferTimeout(15000);
            WebhookRow row;
            row.row = index;
            row.label = (std::string)url->label;
            row.tags = (std::string)url->tags_text;
            JsonArray embeds;
            embeds.push_back(webhook_test_embed(row));
            JsonObject body;
            body["embeds"] = std::move(embeds);
            QNetworkReply* reply = m_network->post(request, QByteArray::fromStdString(body.dump()));
            m_waiting++;
            connect(reply, &QNetworkReply::finished, this, [this, reply, name, row, target]{
                reply->deleteLater();
                const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                if (status == 200 || status == 204){
                    WebhookRow answered = row;
                    const QByteArray answer = reply->readAll();
                    read_webhook_answer(answered, answer);
                    DiscordCleanup::note_sent(target, answer);
                    note(
                        name + ": Discord took the message" +
                        (answered.webhook.empty() ? std::string() : ", posted by the webhook \"" + answered.webhook + "\"") +
                        ". Tags: " + (row.tags.empty() ? std::string("none") : row.tags) + "."
                    );
                    m_answered.push_back(std::move(answered));
                }else if (status == 401 || status == 404){
                    note(name + ": Discord does not know this webhook (HTTP " + std::to_string(status) + "): it was deleted, or the address is not whole.", true);
                    m_failed = true;
                }else if (status == 429){
                    note(name + ": Discord asks to wait (too many messages). Try again in a minute.", true);
                    m_failed = true;
                }else{
                    note(name + ": no answer from Discord (" + (status == 0 ? reply->errorString().toStdString() : "HTTP " + std::to_string(status)) + ").", true);
                    m_failed = true;
                }
                if (--m_waiting == 0){
                    finish(!m_failed);
                }
            });
        }
        if (m_waiting == 0){
            if (!m_failed){
                note("No webhook is set and switched on: add one on the tab Channels.", true);
            }
            finish(false);
        }
    }

private:
    //  A phone, or an address of the user's own.
    void test_other(const QUrl& target, const std::string& name, const std::string& tags){
        const OtherWebhooks::Kind kind = OtherWebhooks::kind_of(target);
        const bool phone = kind == OtherWebhooks::Kind::NTFY;
        if (phone && OtherWebhooks::topic_of(target).isEmpty()){
            note(name + ": there is no topic in this address (https://ntfy.sh/the-name-of-your-topic).", true);
            m_failed = true;
            return;
        }
        JsonArray embeds;
        embeds.push_back(make_embed(
            "Test from AIPlaysAll", COLOR_TEST,
            {
                {"Message:", phone ? "This phone gets AIPlaysAll's messages with these tags." : "This address gets AIPlaysAll's messages with these tags."},
                {"Tags:", tags.empty() ? std::string("none") : tags},
            }
        ));
        JsonObject json;
        json["embeds"] = std::move(embeds);
        const OtherWebhooks::Message message = OtherWebhooks::make_messages(target, JsonValue(std::move(json)), "").front();
        QNetworkReply* reply = m_network->post(message.request, message.body);
        m_waiting++;
        connect(reply, &QNetworkReply::finished, this, [this, reply, name, kind, phone]{
            reply->deleteLater();
            const std::string why = OtherWebhooks::refusal(kind, *reply);
            if (!why.empty()){
                note(name + ": the message was not taken: " + why + ".", true);
                m_failed = true;
            }else if (phone){
                note(name + ": ntfy took the message. Nothing on your phone? Then the topic in the app has another name.");
            }else{
                note(name + ": the address took the message.");
            }
            if (--m_waiting == 0){
                finish(!m_failed);
            }
        });
    }

    void finish(bool ok){
        std::string same_channel;
        for (const std::string& rows : rows_with_one_channel(m_answered)){
            note("These rows post in the same channel: " + rows + ".", true);
            same_channel += (same_channel.empty() ? "" : "; ") + rows;
        }
        if (m_done){
            m_done(ok, same_channel);
            m_done = nullptr;
        }
        deleteLater();
    }

private:
    QNetworkAccessManager* m_network;
    std::function<void(bool ok, const std::string& same_channel)> m_done;
    std::vector<WebhookRow> m_answered;
    int m_waiting = 0;
    bool m_failed = false;
};

}



//  ---------------------------------------------------------------------
//  The panel
//  ---------------------------------------------------------------------

namespace{

QLabel* label(QWidget* parent, const char* object_name, const QString& text, bool rich = false){
    QLabel* out = new QLabel(text, parent);
    out->setObjectName(object_name);
    out->setWordWrap(true);
    out->setTextFormat(rich ? Qt::RichText : Qt::PlainText);
    if (rich){
        out->setOpenExternalLinks(true);
    }
    return out;
}

QPushButton* button(QWidget* parent, const char* object_name, const QString& text){
    QPushButton* out = new QPushButton(text, parent);
    out->setObjectName(object_name);
    out->setCursor(Qt::PointingHandCursor);
    return out;
}

QWidget* scrolling_page(QWidget* parent, QVBoxLayout*& layout, QWidget*& page){
    QScrollArea* scroll = new QScrollArea(parent);
    scroll->setObjectName("ppStreamPanel");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(720, 520);
    page = new QWidget(scroll);
    layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);
    scroll->setWidget(page);
    return scroll;
}

void section(QWidget* page, QVBoxLayout* layout, const char* text){
    layout->addSpacing(6);
    layout->addWidget(label(page, "ppCardTitle", text));
}

QString link(const char* url, const QString& text){
    return "<a href=\"" + QString::fromLatin1(url) + "\">" + text.toHtmlEscaped() + "</a>";
}

size_t webhook_count(){
    size_t count = 0;
    for (const auto& url : GlobalSettings::instance().DISCORD->webhooks.urls.copy_snapshot()){
        if (url->enabled && !((std::string)url->url).empty()){
            count++;
        }
    }
    return count;
}

//  The topic of the first phone in the table; empty: there is none.
QString phone_topic(){
    for (const auto& url : GlobalSettings::instance().DISCORD->webhooks.urls.copy_snapshot()){
        const QString topic = OtherWebhooks::topic_of(OtherWebhooks::address_of(url->url));
        if (!topic.isEmpty()){
            return topic;
        }
    }
    return QString();
}
//  Is every address in the table one of Discord?
bool only_discord(){
    for (const auto& url : GlobalSettings::instance().DISCORD->webhooks.urls.copy_snapshot()){
        if (url->enabled && OtherWebhooks::kind_of(OtherWebhooks::address_of(url->url)) != OtherWebhooks::Kind::DISCORD){
            return false;
        }
    }
    return true;
}
void add_phone(){
    Integration::DiscordWebhookSettingsOption& webhooks = GlobalSettings::instance().DISCORD->webhooks;
    std::unique_ptr<Integration::DiscordWebhookUrl> row(new Integration::DiscordWebhookUrl(webhooks.urls));
    row->label.set("My phone (ntfy)");
    row->url.set("https://ntfy.sh/" + OtherWebhooks::new_topic().toStdString());
    webhooks.urls.append_row(std::move(row));
    webhooks.set_enabled(true);
    save_shared_webhooks();
    PERSISTENT_SETTINGS().write();
}

QWidget* channels_page(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* page = nullptr;
    QWidget* root = scrolling_page(parent, layout, page);

    QLabel* state = label(page, "ppAssistantTitle", QString());
    layout->addWidget(state);
    layout->addWidget(label(page, "ppCardText",
        "Messages to the channels of your Discord server, like the channels of Pok\u00e9mon Automation's server: "
        "a shiny with its picture, a program that is done or stopped by an error, the stream that goes live, a "
        "detour of the chat. Each channel gets a webhook: an address that posts in it. A message goes to every "
        "webhook that has one of its tags."
    ));

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton* test = button(page, "ppPrimary", "Send a test message");
    row->addWidget(test);
    QPushButton* test_update = button(page, "ppSecondary", "Test update message");
    row->addWidget(test_update);
    row->addStretch(1);
    layout->addLayout(row);
    QLabel* verdict = label(page, "ppAssistantSmall", QString());
    verdict->setVisible(false);
    layout->addWidget(verdict);
    //  Said while no webhook would take the message about a newer build.
    QLabel* no_updates = label(page, "ppAssistantSmall", QString());
    no_updates->setVisible(false);
    layout->addWidget(no_updates);
    //  Said while the live log is on, but no webhook would take it.
    QLabel* no_log = label(page, "ppAssistantSmall", QString());
    no_log->setVisible(false);
    layout->addWidget(no_log);

    section(page, layout, "A webhook for a channel");
    layout->addWidget(label(page, "ppCardText",
        "1. In Discord: the settings of the channel (the gear beside its name) > Integrations > Webhooks > "
        "New Webhook. You need the permission Manage Webhooks on the server.\n"
        "2. Give it a name (AIPlaysAll) and Copy Webhook URL.\n"
        "3. Here: the + under Discord Webhook URLs, paste the address under Webhook URL, and set its tags.\n"
        "4. Send a test message: the tab Debug says what Discord answered for each webhook."
    ));
    QLabel* help = label(page, "ppAssistantLink", QString(), true);
    layout->addWidget(help);

    section(page, layout, "On your phone, without Discord");
    layout->addWidget(label(page, "ppCardText",
        "ntfy is a free app that shows the same messages on your phone, with their picture. You need no account. "
        "Whoever knows the name of your topic can read along, so this button makes one that nobody can guess."
    ));
    QHBoxLayout* phone_row = new QHBoxLayout();
    QPushButton* phone = button(page, "ppSecondary", "Messages on my phone");
    phone_row->addWidget(phone);
    phone_row->addStretch(1);
    layout->addLayout(phone_row);
    QLabel* phone_steps = label(page, "ppCardText", QString());
    phone_steps->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(phone_steps);
    QLabel* phone_help = label(page, "ppAssistantLink", QString(), true);
    layout->addWidget(phone_help);
    layout->addWidget(label(page, "ppCardText",
        "The table below takes other addresses too. A topic on an ntfy server of your own: ntfy://server/topic. "
        "Any other address (Home Assistant, n8n, a program of your own) gets the message as JSON, without the picture."
    ));

    section(page, layout, "Tags: which messages go to which channel");
    layout->addWidget(label(page, "ppCardText",
        "Notifs: everything (the programs, the stream, the detours).\n"
        "Showcase: shinies and other rare finds of the programs.\n"
        "LiveHost: the raids that a program hosts.\n"
        "Stream: the stream went live, and ended.\n"
        "AIPlays: each detour of the chat.\n"
        "A channel such as #shinies gets only Showcase; a channel such as #live gets Stream."
    ));
    layout->addWidget(label(page, "ppCardText",
        "Updates: a newer build of AIPlaysAll is out (once per build)."
    ));
    layout->addWidget(label(page, "ppCardText",
        "Log: the live log of the program that runs, once its option below is on. Notifs does not get it."
    ));
    layout->addWidget(label(page, "ppCardText",
        "Programs: the end of every program (done, stopped, or an error), when it sent no message of its own.\n"
        "Story: a badge that a story program (Auto Story) wins."
    ));
    layout->addWidget(label(page, "ppCardText",
        "Stuck: a run that seems stuck while it runs (no progress, or back to its save again and again), and when "
        "it moves again; and one part of a program that keeps failing, and when it works again. Programs gets "
        "these too."
    ));
    layout->addWidget(label(page, "ppCardText",
        "The picture and the clip of a shiny come from the capture card, on this computer. A program with "
        "\"Take Video\" also presses Capture on the Switch: without a microSD card, a Switch 1 keeps only 100 "
        "videos and 1,000 screenshots, and once that is full it makes no new one. Delete old ones in the Album, "
        "or put a microSD card in the Switch."
    ));

    section(page, layout, "Webhooks");
    layout->addWidget(label(page, "ppCardText",
        "The webhooks are the same in every installation. What you fill in is kept when you leave the cell "
        "or close this panel; Load Table and Save Table are only for a file of your own."
    ));
    layout->addWidget(label(page, "ppCardText",
        "Delete After (hours): AIPlaysAll deletes its own messages from that channel once they are this old, for "
        "example 24 for a day. 0 keeps them. It only works in Discord, while AIPlaysAll is open, and for messages "
        "sent after you set it."
    ));
    Integration::DiscordSettingsOption& pa = GlobalSettings::instance().DISCORD;
    layout->addWidget(&ConfigWidget::make_from_option(pa.webhooks, page)->widget());
    layout->addWidget(&ConfigWidget::make_from_option(pa.message, page)->widget());
    layout->addWidget(label(page, "ppCardText",
        "The Discord User ID and everything below are the same in every installation too. The Instance Name "
        "is each installation's own: it says in a message which installation sent it."
    ));

    section(page, layout, "What AIPlaysAll sends");
    layout->addWidget(&ConfigWidget::make_from_option(discord_settings().MESSAGES, page)->widget());
    layout->addStretch(1);

    QPointer<QPushButton> test_ptr(test);
    QPointer<QLabel> verdict_ptr(verdict);
    QObject::connect(test, &QPushButton::clicked, page, [test_ptr, verdict_ptr](bool){
        save_shared_webhooks();
        PERSISTENT_SETTINGS().write();
        if (test_ptr){
            test_ptr->setEnabled(false);
        }
        if (verdict_ptr){
            verdict_ptr->setText(tr_ui("Sending..."));
            verdict_ptr->setVisible(true);
        }
        (new WebhookTest([test_ptr, verdict_ptr](bool ok, const std::string& same_channel){
            if (test_ptr){
                test_ptr->setEnabled(true);
            }
            if (verdict_ptr){
                QString text = !ok
                    ? tr_ui("Not every webhook took it: the tab Debug says which, and why.")
                    : only_discord()
                        ? tr_ui("Discord took the message on every webhook: look in your channels.")
                        : tr_ui("Every address took the message: look in your channels and on your phone.");
                if (!same_channel.empty()){
                    text += "\n" + tr_ui("These rows post in the same channel: %1. Not meant? Copy the webhook URL of the right channel again.")
                        .arg(QString::fromStdString(same_channel));
                }
                verdict_ptr->setText(text);
            }
        }))->start();
    });

    QObject::connect(test_update, &QPushButton::clicked, page, [verdict_ptr](bool){
        save_shared_webhooks();
        PERSISTENT_SETTINGS().write();
        const size_t count = new_build_test();
        if (verdict_ptr){
            verdict_ptr->setText(count == 0
                ? tr_ui("Not sent: no webhook has the tag Updates or Notifs. Add Updates to the tags of a channel's webhook below.")
                : tr_ui("The test of the update message went to %1 webhook(s): look in your channels. The tab Debug says what Discord answered.").arg(count));
            verdict_ptr->setVisible(true);
        }
    });

    const auto refresh = [state, help, no_updates, no_log, phone, phone_steps, phone_help]{
        const QString topic = phone_topic();
        phone->setVisible(topic.isEmpty());
        phone_steps->setVisible(!topic.isEmpty());
        phone_steps->setText(topic.isEmpty() ? QString() : tr_ui(
            "1. Install the app ntfy on your phone (Google Play, the App Store or F-Droid).\n"
            "2. Press + in the app and type the name of your topic: %1\n"
            "3. Here: Send a test message."
        ).arg(topic));
        phone_help->setText(link(NTFY_URL, tr_ui("About ntfy")));
        const size_t count = webhook_count();
        state->setText(count == 0
            ? tr_ui("No channel set up yet")
            : count == 1 ? tr_ui("1 channel set up") : tr_ui("%1 channels set up").arg(count));
        help->setText(link(WEBHOOK_HELP_URL, tr_ui("Discord's page about webhooks")));
        const bool missing = count > 0 && discord_settings().MESSAGES.UPDATES && webhooks_for({"Updates", "Notifs"}) == 0;
        no_updates->setText(missing
            ? tr_ui("No webhook has the tag Updates or Notifs: a newer build of AIPlaysAll is not said in Discord. Add Updates to the tags of a channel's webhook.")
            : QString());
        no_updates->setVisible(missing);
        const bool no_channel = discord_settings().MESSAGES.LIVE_LOG && !DiscordLog::has_webhook();
        no_log->setText(no_channel
            ? tr_ui("The live log goes nowhere yet: no Discord webhook that is on has the tag Log. Add Log to the tags of a channel's webhook.")
            : QString());
        no_log->setVisible(no_channel);
    };
    refresh();
    QObject::connect(phone, &QPushButton::clicked, page, [refresh](bool){
        if (phone_topic().isEmpty()){
            add_phone();
        }
        refresh();
    });
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);
    return root;
}

QWidget* status_page(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* page = nullptr;
    QWidget* root = scrolling_page(parent, layout, page);

    QLabel* state = label(page, "ppAssistantTitle", QString());
    layout->addWidget(state);
    layout->addWidget(label(page, "ppCardText",
        "Your friends and your server see under your name what AIPlaysAll does: the program, how it goes, its "
        "counters, and the stream. It goes through the Discord app on this computer, without anything to "
        "download. Only while Discord is open, and only when it is switched on below."
    ));
    QLabel* preview = label(page, "ppCardText", QString());
    layout->addWidget(preview);
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton* again = button(page, "ppSecondary", "Connect again");
    row->addWidget(again);
    row->addStretch(1);
    layout->addLayout(row);

    section(page, layout, "Settings");
    layout->addWidget(label(page, "ppCardText",
        "These settings are the same in every installation: what you change here, the others take within a "
        "few seconds."
    ));
    //  The application ID only in developer mode (application_id()).
    discord_settings().PRESENCE.APPLICATION_ID.set_visibility(
        STATIC_GLOBALS.DEVELOPER_MODE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
    layout->addWidget(&ConfigWidget::make_from_option(discord_settings().PRESENCE, page)->widget());

    layout->addStretch(1);

    QObject::connect(again, &QPushButton::clicked, page, [](bool){
        save_discord_settings();
        if (!presence().isNull()){
            presence()->again();
        }
    });

    const auto refresh = [state, preview]{
        const QPointer<Presence>& p = presence();
        state->setText(p.isNull() ? tr_ui("The status is off.") : p->status_text());
        const QString now = p.isNull() ? QString() : p->preview();
        preview->setVisible(!now.isEmpty());
        if (!now.isEmpty()){
            preview->setText(tr_ui("Shown now:") + "\n" + now);
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);
    return root;
}

QWidget* debug_page(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* page = nullptr;
    QWidget* root = scrolling_page(parent, layout, page);

    layout->addWidget(label(page, "ppCardText",
        "What happened with Discord, newest last: the messages that were sent (or why not), what Discord "
        "answered to the test, and the connection of the status. Copy puts the list on the clipboard."
    ));
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton* copy = button(page, "ppSecondary", "Copy");
    QPushButton* clear = button(page, "ppSecondary", "Clear");
    row->addWidget(copy);
    row->addWidget(clear);
    row->addStretch(1);
    layout->addLayout(row);

    QTextEdit* view = new QTextEdit(page);
    view->setObjectName("ppDebugLog");
    view->setReadOnly(true);
    view->setLineWrapMode(QTextEdit::WidgetWidth);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view->setMinimumHeight(320);
    layout->addWidget(view, 1);

    QObject::connect(copy, &QPushButton::clicked, page, [](bool){
        QApplication::clipboard()->setText(scrub_private_text(QString::fromStdString(debug_log().text())));
    });
    QObject::connect(clear, &QPushButton::clicked, page, [](bool){
        debug_log().clear();
    });

    std::shared_ptr<uint64_t> shown = std::make_shared<uint64_t>(UINT64_MAX);
    const auto refresh = [view, shown]{
        const uint64_t version = debug_log().version();
        if (version == *shown){
            return;
        }
        *shown = version;
        QScrollBar* bar = view->verticalScrollBar();
        const bool at_end = bar->value() >= bar->maximum() - 4;
        QString html;
        const std::vector<Twitch::DebugLine> lines = debug_log().lines();
        if (lines.empty()){
            html = "<i>" + tr_ui("Nothing yet.").toHtmlEscaped() + "</i>";
        }
        for (const Twitch::DebugLine& line : lines){
            QString text = QDateTime::fromMSecsSinceEpoch(line.time_ms).toString("HH:mm:ss") + "  " +
                QString::fromStdString(line.text);
            if (line.repeats > 1){
                text += " (x" + QString::number(line.repeats) + ")";
            }
            html += line.problem
                ? "<div style=\"color:#ff6b6b\">" + text.toHtmlEscaped() + "</div>"
                : "<div>" + text.toHtmlEscaped() + "</div>";
        }
        view->setHtml(html);
        if (at_end){
            bar->setValue(bar->maximum());
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(500);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, [refresh, shown]{
        *shown = UINT64_MAX;
        refresh();
    });
    return root;
}

}

namespace{

//  What is typed in a cell is taken when the cell loses the focus (Enter,
//  Tab, a click elsewhere). The panel can be put away while the cursor is
//  still in a cell: what is in it is taken then too, and all is written.
class SaveWhenPutAway : public QObject{
public:
    using QObject::QObject;
    virtual bool eventFilter(QObject* watched, QEvent* event) override{
        if (event->type() == QEvent::Show){
            //  What another installation changed while it was put away.
            panel_open() = false;
            take_shared_webhooks();
            sync_shared_settings();
            panel_open() = true;
        }
        if (event->type() == QEvent::Hide){
            QWidget* panel = qobject_cast<QWidget*>(watched);
            QLineEdit* typing = qobject_cast<QLineEdit*>(QApplication::focusWidget());
            if (panel != nullptr && typing != nullptr && panel->isAncestorOf(typing)){
                emit typing->editingFinished();
            }
            save_all();
            //  Put away: what another installation changes comes in again.
            panel_open() = false;
        }
        return false;
    }
    static void save_all(){
        save_discord_settings();
        save_shared_webhooks();
        PERSISTENT_SETTINGS().write();
    }
};

}

QWidget* make_discord_panel(QWidget* parent){
    //  What another installation changed, before the table is shown.
    take_shared_webhooks();
    sync_shared_settings();
    panel_open() = true;
    QTabWidget* tabs = new QTabWidget(parent);
    tabs->setObjectName("ppStreamTabs");
    tabs->setDocumentMode(true);
    tabs->addTab(channels_page(tabs), "Channels");
    tabs->addTab(status_page(tabs), "Status");
    tabs->addTab(debug_page(tabs), "Debug");
    //  What was set is written when the panel is put away, and the status
    //  takes it at once.
    tabs->installEventFilter(new SaveWhenPutAway(tabs));
    QObject::connect(tabs, &QObject::destroyed, []{
        panel_open() = false;
        SaveWhenPutAway::save_all();
        if (!presence().isNull()){
            presence()->settings_changed();
        }
    });
    return tabs;
}



//  ---------------------------------------------------------------------
//  The check
//  ---------------------------------------------------------------------

int run_discord_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    const auto check_text = [&](bool ok, const std::string& what){
        check(ok, what.c_str());
    };

    //  A frame, read back; half a frame waits; a length that cannot be right.
    {
        const QByteArray json("{\"v\":1,\"client_id\":\"1\"}");
        const QByteArray frame = ipc_frame(Op::HANDSHAKE, json);
        check(frame.size() == 8 + json.size() && frame[0] == 0 && frame[4] == (char)json.size() && frame[5] == 0,
            "a frame starts with the opcode and the length, little-endian");
        Op op = Op::PONG;
        QByteArray back;
        int used = 0;
        bool broken = true;
        check(read_ipc_frame(frame + ipc_frame(Op::PING, "{}"), op, back, used, broken) &&
            op == Op::HANDSHAKE && back == json && used == frame.size() && !broken,
            "a frame is read back, and the next one stays");
        check(!read_ipc_frame(frame.left(frame.size() - 1), op, back, used, broken) && !broken,
            "half a frame waits for the rest");
        QByteArray wrong = ipc_frame(Op::FRAME, "{}");
        wrong[7] = (char)0x7f;
        check(!read_ipc_frame(wrong, op, back, used, broken) && broken, "a length that cannot be right is broken");
    }

    //  The status.
    {
        PresenceInput menu;
        const QJsonObject a = presence_activity(menu);
        check(a.value("details").toString() == "In the menu" && a.value("state").toString() == "Idle" &&
            a.value("assets").toObject().value("large_image").toString() == "rotom" &&
            a.value("buttons").toArray().size() == 1 && !a.contains("timestamps"),
            "the status in the menu, with Pokemon Automation's pictures and one button");

        PresenceInput running;
        running.program = "Pokemon FRLG: Auto Story";
        running.running = true;
        running.stats = "Encounters: 120\nShinies: 1";
        running.since = 1790000000;
        running.live = true;
        running.channel = "AIPlaysAll";
        running.pa_application = false;
        const QJsonObject b = presence_activity(running);
        check(b.value("details").toString() == "Pokemon FRLG: Auto Story" &&
            b.value("state").toString() == QString("Running \u00b7 live on Twitch \u00b7 Encounters: 120 \u00b7 Shinies: 1"),
            "a program that runs, live, with its counters in a line");
        check(b.value("timestamps").toObject().value("start").toInteger() == 1790000000, "the time it started");
        check(b.value("assets").toObject().value("large_image").toString() == LOGO_URL, "AIPlaysAll's logo with an application of your own");
        const QJsonArray buttons = b.value("buttons").toArray();
        check(buttons.size() == 2 && buttons[1].toObject().value("url").toString() == "https://www.twitch.tv/AIPlaysAll",
            "Watch on Twitch while live");

        running.stats_on = false;
        running.buttons_on = false;
        running.stats = QString(300, 'x');
        const QJsonObject c = presence_activity(running);
        check(!c.contains("buttons") && !c.value("state").toString().contains("x"), "without the counters and the buttons");
        running.stats_on = true;
        const QJsonObject d = presence_activity(running);
        check(d.value("state").toString().size() <= 128, "a line of the status is at most 128 characters");
        //  A story program: where it is in the place of its counters, and the
        //  resets of the programs page (build 0.3.0.79 said "Segments: 0 ·
        //  Steps: 0 · ... · Resets: 1" twelve minutes into a grind).
        StoryProgress story;
        story.running = true;
        story.game = "Pokemon FireRed: Auto Story";
        story.chapter = 8;
        story.part = "Grind for Blaine";
        story.step = 3;
        story.step_count = 5;
        story.badges = {"Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth"};
        story.badges_had = {true, true, true, true, true, true, false, false};
        RunResets resets;
        resets.known = true;
        resets.running = true;
        resets.resets = 0;
        resets.retries = 8;
        const QString line = story_status(story, resets);
        check(line == QString("Chapter 8: Grind for Blaine (step 3 of 5) \u00b7 Badges 6/8 \u00b7 Resets: 0"),
            "where a story program is, in a line");
        story.running = false;
        check(story_status(story, resets).isEmpty(), "no story line while no story program runs");
        running.story_name = "Pokemon FireRed: Auto Story";
        running.story = line;
        running.stats = "Segments: 0\nSteps: 0\nResets: 1";
        const QJsonObject e = presence_activity(running);
        check(e.value("details").toString() == "Pokemon FireRed: Auto Story" &&
            e.value("state").toString() == "Running \u00b7 live on Twitch \u00b7 " + line,
            "a story program shows where it is, not its counters");

        PresenceInput one;
        one.program = "X";
        check(presence_activity(one).value("details").toString().size() >= 2, "a line of the status is at least 2 characters");

        //  Stopped: no clock (it ran from the start of AIPlaysAll before).
        PresenceInput stopped;
        stopped.program = "Pokemon FRLG: Auto Story";
        stopped.since = 1790000000;
        stopped.story_name = "Pokemon FireRed: Auto Story";
        stopped.story = "Chapter 8: Grind for Blaine";
        const QJsonObject f = presence_activity(stopped);
        check(f.value("details").toString() == "Pokemon FireRed: Auto Story" &&
            f.value("state").toString() == "Stopped \u00b7 Chapter 8: Grind for Blaine" && !f.contains("timestamps"),
            "a stopped story program says where it stopped, without a clock");

        //  Two installations: one status, the one that runs first.
        PresenceInput own;
        own.program = "Pokemon FRLG: Auto Story";
        own.stats = "Resets: 0";
        PresenceInput other;
        other.program = "Pokemon GO: Auto play";
        other.running = true;
        other.since = 1790000100;
        other.live = true;
        other.channel = "aiplaysall";
        const QJsonObject g = presence_activity(std::vector<PresenceInput>{own, other});
        check(g.value("details").toString() == "Pokemon GO: Auto play + Pokemon FRLG: Auto Story" &&
            g.value("state").toString() == "Live on Twitch | Running | Stopped \u00b7 Resets: 0",
            "two installations in one status, the one that runs first");
        check(g.value("timestamps").toObject().value("start").toInteger() == 1790000100 &&
            g.value("buttons").toArray().size() == 2, "the clock and the stream of the other installation");
        PresenceInput idle;
        const QJsonObject h = presence_activity(std::vector<PresenceInput>{idle, other});
        check(h.value("details").toString() == "Pokemon GO: Auto play", "an installation in the menu adds nothing");

        const PresenceInput back = presence_input_from_json(presence_input_json(other));
        check(back.program == other.program && back.running && back.since == other.since && back.live &&
            back.channel == other.channel, "what an installation tells, read back");

        check(presence_leader({{"1", false}, {"2", true}, {"3", true}}) == "2" &&
            presence_leader({{"1", true}, {"2", true}}) == "1" && presence_leader({{"1", false}}).isEmpty(),
            "the first installation with the status on shows it");
    }

    //  The first start of the shared settings: the installation set up last
    //  gives them; one without settings (new, empty) never does.
    {
        check(newest_discord_settings({{"1", 100}, {"2", 300}, {"3", -1}}) == "2" &&
            newest_discord_settings({{"1", 500}, {"2", 300}}) == "1" &&
            newest_discord_settings({{"1", -1}, {"2", -1}}).isEmpty() &&
            newest_discord_settings({}).isEmpty(),
            "the installation that changed its Discord settings last gives them to the others");
        DiscordOption settings;
        settings.MESSAGES.BADGES = false;
        settings.PRESENCE.ON = true;
        DiscordOption back;
        back.load_json(settings.to_json());
        check(!back.MESSAGES.BADGES && back.PRESENCE.ON && back.MESSAGES.ENDS,
            "the shared settings are read back as they were written");
    }

    //  The end of a program, and a badge.
    {
        const std::vector<std::pair<std::string, std::string>> stopped = program_end_fields(
            "Pokemon GO: Auto play", ProgramEnd::STOPPED, "ignored", "Caught: 12\nSpins: 30\n", 3723000, QString(), QString()
        );
        check(stopped.size() == 7 && stopped[0].second == "Pokemon GO: Auto play" && stopped[1].second.empty() &&
            stopped[2].second.empty() && !stopped[3].second.empty() && stopped[5].second.empty() &&
            stopped[6].second == "Caught: 12\nSpins: 30",
            "a stopped program: its name, how long it ran and its counters, no reason");
        const std::vector<std::pair<std::string, std::string>> error_end = program_end_fields(
            "Pokemon FRLG: Auto Story", ProgramEnd::FAILED, "Player does not move.", "", 0,
            "Chapter 2: Mt. Moon", "Installation 2"
        );
        check(error_end[2].first == "Error:" && error_end[2].second == "Player does not move." &&
            error_end[1].second == "Installation 2" && error_end[5].second == "Chapter 2: Mt. Moon" && error_end[4].second.empty(),
            "an error: the reason, the installation and where the story was");
        check(error_end[3].first == HELP_FIELD && error_end[3].second.find("\n1. ") != std::string::npos, "and what to do about it");

        StoryProgress story;
        story.running = true;
        story.game = "Pokemon FireRed: Auto Story";
        story.chapter = 3;
        story.part = "Lt. Surge";
        story.badges = {"Boulder", "Cascade", "Thunder"};
        story.badges_had = {true, true, true};
        story.started_when = 1000;
        const std::vector<std::pair<std::string, std::string>> badge = badge_fields(story, 2, 3, 1000 + 7200000);
        check(badge[1].second == "Thunder Badge" && badge[2].second == "3/3" && badge[3].second == "Chapter 3: Lt. Surge" &&
            !badge[4].second.empty() && badge[5].second.empty(), "a badge: which one, how many, the chapter and the run time");

        //  The summary of a run: from where to where, the badges it won and when.
        StoryProgress run;
        run.game = "Pokemon FireRed: Auto Story";
        run.badges = {"Boulder", "Cascade", "Thunder", "Rainbow"};
        run.badges_had = {true, true, true, false};
        run.badges_won_when = {0, 1000 + 3600000, 1000 + 3 * 3600000 + 40 * 60000, 0};
        run.started_when = 1000;
        run.first_part_number = 10;
        run.first_chapter = 2;
        run.first_part = "Mt. Moon";
        run.badges_at_start = 1;
        run.part_number = 25;
        run.chapter = 4;
        run.part = "Celadon City";
        const std::string summary = story_run_summary(run);
        check_text(summary == "Chapter 2: Mt. Moon to Chapter 4: Celadon City, 2 new badges (Cascade at 1h 0m, Thunder at 3h 40m), 3/4 badges",
            "the summary of a run: " + summary);
        check(since_last_badge(run, 2, 0) == duration_text(2 * 3600000 + 40 * 60000) && since_last_badge(run, 1, 0).empty(),
            "the time since the badge before, only when that one was won in the run");
        const std::vector<std::pair<std::string, std::string>> with_run = program_end_fields(
            "Pokemon FRLG: Auto Story", ProgramEnd::STOPPED, "", "", 1000, "Chapter 4", "", summary
        );
        check(with_run[5].first == "This run:" && with_run[5].second == summary, "the end of a story program has the summary");
        run.part_number = 10;
        run.chapter = 2;
        run.part = "Mt. Moon";
        run.badges_had = {true, false, false, false};
        run.badges_won_when = {0, 0, 0, 0};
        check_text(story_run_summary(run) == "Stayed at Chapter 2: Mt. Moon, no new badge, 1/4 badges",
            "a run that did not get past its first part: " + story_run_summary(run));
        check(story_run_summary(StoryProgress()).empty(), "no summary before the first part");

        //  The watch of the badges: not those of the start, each new one once.
        BadgeWatch watch;
        run.running = true;
        run.badges_at_start = 1;
        run.badges_had = {true, true, false, false};
        const std::vector<size_t> first = watch.new_badges(run);
        const std::vector<size_t> again = watch.new_badges(run);
        run.badges_had = {true, true, true, false};
        const std::vector<size_t> next = watch.new_badges(run);
        run.started_when = 5000;
        run.badges_at_start = 3;
        const std::vector<size_t> other_run = watch.new_badges(run);
        check(first.size() == 1 && first[0] == 1 && again.empty() && next.size() == 1 && next[0] == 2 && other_run.empty(),
            "the badge watch: a badge won just after the start counts, each once, a new run starts over");

        //  The same in the Twitch chat.
        run.badges_had = {true, true, true, false};
        run.started_when = 1000;
        check_text(Twitch::badge_line(run, 2, 3, 1000 + 2 * 3600000 + 5 * 60000) == "Thunder Badge won! 3/4 badges, 2h 5m into the run.",
            "the badge in the chat: " + Twitch::badge_line(run, 2, 3, 1000 + 2 * 3600000 + 5 * 60000));
        run.badges_won_when = {0, 0, 1000 + 60000, 0};
        const std::string end_line = Twitch::run_end_line(run, run.game, 500, 1000 + 4 * 3600000 + 12 * 60000);
        check_text(end_line == "The run ended after 4h 12m: Stayed at Chapter 2: Mt. Moon, 1 new badge (Thunder at 1m 0s), 3/4 badges.",
            "the end of the run in the chat: " + end_line);
        check(Twitch::run_end_line(run, "Chat test (no game)", 500, 2000).empty() &&
            Twitch::run_end_line(run, run.game, 1000 + 3600000, 2000).empty(),
            "no end line for the story of another program, or of an earlier run");
    }

    //  A run that seems stuck.
    {
        const int64_t MIN = 60 * 1000;
        StuckRules rules;
        StuckInput input;
        input.running = true;
        input.program = "Pokemon FRLG: Auto Story";
        input.progress = "C8_03|3";
        check(rules.step(0, input, 30 * MIN, 3, 30 * MIN).empty(), "the start of a run: nothing");
        check(rules.step(29 * MIN, input, 30 * MIN, 3, 30 * MIN).empty(), "29 minutes without progress: nothing yet");
        std::vector<StuckAlert> a = rules.step(30 * MIN, input, 30 * MIN, 3, 30 * MIN);
        check(a.size() == 1 && a[0].kind == StuckKind::NO_PROGRESS && a[0].quiet_ms == 30 * MIN, "30 minutes: no progress");
        check(rules.step(40 * MIN, input, 30 * MIN, 3, 30 * MIN).empty(), "said once");
        input.signs.progress = 1;   //  a battle of a grind
        a = rules.step(41 * MIN, input, 30 * MIN, 3, 30 * MIN);
        check(a.size() == 1 && a[0].kind == StuckKind::MOVING_AGAIN, "a battle: moving again");

        input.signs.recoveries = 2;
        input.signs.last_recovery = "Back to the last save";
        check(rules.step(42 * MIN, input, 30 * MIN, 3, 30 * MIN).empty(), "2 times back: nothing yet");
        input.signs.recoveries = 3;
        a = rules.step(43 * MIN, input, 30 * MIN, 3, 30 * MIN);
        check(a.size() == 1 && a[0].kind == StuckKind::KEEPS_GOING_BACK && a[0].recoveries == 3 &&
            a[0].last_recovery == "Back to the last save", "3 times back in 30 minutes");
        input.signs.recoveries = 5;
        check(rules.step(44 * MIN, input, 30 * MIN, 3, 30 * MIN).empty(), "then only after 3 more");
        input.signs.recoveries = 6;
        check(rules.step(80 * MIN, input, 0, 3, 30 * MIN).empty(), "back 3 times, but not in 30 minutes");

        StuckRules quiet;
        StuckInput silent;
        silent.running = true;
        silent.program = "Pokemon GO: Auto play";
        quiet.step(0, silent, 30 * MIN, 3, 30 * MIN);
        check(quiet.step(120 * MIN, silent, 30 * MIN, 3, 30 * MIN).empty(), "a program that tells nothing is not watched");
        silent.program = "Other";
        silent.signs.recoveries = 10;
        check(quiet.step(121 * MIN, silent, 30 * MIN, 3, 30 * MIN).empty(), "another program: a new run, earlier ones do not count");
        silent.running = false;
        check(quiet.step(122 * MIN, silent, 30 * MIN, 3, 30 * MIN).empty(), "nothing runs: nothing");

        StuckAlert alert;
        alert.kind = StuckKind::NO_PROGRESS;
        alert.quiet_ms = 30 * MIN;
        check(stuck_title(alert).find("No progress") != std::string::npos, "the title says what");
        const std::vector<std::pair<std::string, std::string>> fields = stuck_fields(
            alert, "Pokemon FRLG: Auto Story", "Installation 2", "Chapter 8: Grind for Blaine", "Grind", "Resets: 1\n", 3600000
        );
        check(fields.size() == 7 && fields[0].second == "Pokemon FRLG: Auto Story" && fields[1].second == "Installation 2" &&
            !fields[2].second.empty() && fields[3].second == "Chapter 8: Grind for Blaine" && fields[6].second.empty(),
            "stuck: the program, the installation, what, where; no counters for a story program");
    }

    //  A story program that stopped by an error: started again by itself
    //  (AIPlaysAll_AutoRestart.h), and the message about it.
    {
        const int64_t MIN = 60 * 1000;
        RestartRules rules;
        RestartInput in;
        in.allowed = true;
        in.end = RunEnd::GAME_FAILURE;
        in.now = 1000 * MIN;
        in.saved_at = "C11_02 step 95";
        RestartDecision d = rules.decide(in);
        check(d.restart && d.at == in.now + RESTART_WAIT_MS && d.why == "restart 1 of 3 in an hour",
            "a failure in the game, allowed: started again after a minute, 1 of 3");
        in.end = RunEnd::STOPPED;
        check(!rules.decide(in).restart && rules.decide(in).why.empty(), "Stop: never again, and nothing to say");
        in.end = RunEnd::FINISHED;
        check(!rules.decide(in).restart, "finished: not again");
        in.end = RunEnd::OTHER_ERROR;
        d = rules.decide(in);
        check(!d.restart && !d.why.empty(), "a setup, connection or internal error: not again, and why");
        in.end = RunEnd::GAME_FAILURE;
        in.allowed = false;
        in.not_allowed = "new game";
        d = rules.decide(in);
        check(!d.restart && d.why == "new game", "not allowed by the program: its reason");
        in.allowed = true;

        //  The restart from C11_02 step 95 stops again without a save: not a
        //  third time from there.
        RestartRules same;
        in.now = 2000 * MIN;
        in.saved_at = "C11_02 step 95";
        check(same.decide(in).restart, "the first stop from a save: again");
        in.now += 5 * MIN;
        in.saved_at.clear();
        d = same.decide(in);
        check(!d.restart && d.why.find("does not get past") != std::string::npos,
            "the restart stopped again before a save: not again from that save");
        in.now += 5 * MIN;
        check(same.decide(in).restart, "a run that a person started from there: again");
        in.now += 5 * MIN;
        in.saved_at = "C11_03 step 4";
        check(same.decide(in).restart, "a run that saved further: again");

        //  The board came loose from the computer: again when it is back, and it
        //  is no failure from that save.
        RestartRules loose;
        in.now = 2500 * MIN;
        in.saved_at = "C11_02 step 95";
        in.end = RunEnd::BOARD_LOST;
        in.board = "COM4";
        d = loose.decide(in);
        check(d.restart && d.board == "COM4" && d.at == in.now + RESTART_WAIT_MS && d.why == "restart 1 of 3 in an hour",
            "a lost board: started again when that board is back");
        const std::string back = story_next_text(d);
        check(back.find("when the board (COM4) is connected") != std::string::npos && back.find("60 seconds") == std::string::npos,
            "the message says that it waits for the board");
        in.now += 5 * MIN;
        in.saved_at.clear();
        in.end = RunEnd::GAME_FAILURE;
        d = loose.decide(in);
        check(d.restart && d.board.empty(), "the first failure in the game from that save after it: again, without waiting for a board");
        in.now += 5 * MIN;
        in.end = RunEnd::BOARD_LOST;
        check(loose.decide(in).restart, "the board again, before a save: again");
        in.now += 5 * MIN;
        in.end = RunEnd::GAME_FAILURE;
        d = loose.decide(in);
        check(!d.restart && d.why.find("does not get past") != std::string::npos,
            "then the second failure in the game from the same save: not again");
        in.now += 120 * MIN;
        in.end = RunEnd::BOARD_LOST;
        in.allowed = false;
        in.not_allowed.clear();
        check(!loose.decide(in).restart, "a lost board with the option off: not started again");
        in.allowed = true;
        for (int c = 0; c < 3; c++){
            in.now += 1 * MIN;
            check(loose.decide(in).restart, "a lost board, 1 to 3 in an hour: again");
        }
        in.now += 1 * MIN;
        check(!loose.decide(in).restart, "a cable that keeps coming loose: not a fourth time in the hour");
        in.end = RunEnd::GAME_FAILURE;
        in.board.clear();

        //  At most 3 in an hour; an hour later again.
        RestartRules hour;
        in.now = 3000 * MIN;
        for (int c = 0; c < 3; c++){
            in.now += 10 * MIN;
            in.saved_at = "save " + std::to_string(c);
            check(hour.decide(in).restart, "1 to 3 in an hour: again");
        }
        in.now += 1 * MIN;
        in.saved_at = "save 4";
        d = hour.decide(in);
        check(!d.restart && d.why.find("3 times in the last hour") != std::string::npos, "a fourth in the hour: not");
        hour.forget_last();
        in.now += 1 * MIN;
        check(hour.decide(in).restart, "a cancelled restart does not count");
        in.now += 1 * MIN;
        in.saved_at = "save 5";
        check(!hour.decide(in).restart, "then 3 in the hour again: not");
        in.now += 60 * MIN;
        check(hour.decide(in).restart, "an hour later: again");

        //  The message: what it did, the last save, what comes next, the test log;
        //  nothing private.
        StoryProgress story;
        story.game = "Pokemon FireRed: Auto Story";
        story.started_when = 1000;
        story.saved_when = 1000 + 30 * MIN;
        story.saved_at = "C11_02_POWER_PLANT step 95";
        story.step = 4;
        story.step_count = 12;
        story.doing = "Walk: Route 10";
        story.first_part = "Chapter 11: Zapdos";
        const std::vector<std::pair<std::string, std::string>> end_fields = program_end_fields(
            "Pokemon FRLG: Auto Story", ProgramEnd::FAILED,
            "Player does not move. Log: C:\\Users\\Someone\\AIPlaysAll\\x.log", "", 3600000,
            "Chapter 11: Route 10", ""
        );
        RestartDecision restart;
        restart.restart = true;
        restart.why = "restart 1 of 3 in an hour";
        const std::vector<std::pair<std::string, std::string>> f = story_stop_fields(
            end_fields, story, 1000 + 35 * MIN, restart, "Debug/AIPlaysAll-testlog-1.zip"
        );
        std::map<std::string, std::string> by;
        for (const auto& field : f){
            by[field.first] = field.second;
        }
        check(by["Doing:"] == "Step 4 of 12: Walk: Route 10" && by["Last save:"] == "C11_02_POWER_PLANT step 95 (5m 0s before the stop)",
            "a story stop: the step and what it did, the last save and how long before");
        check(by["Next:"].find("Starts again by itself") != std::string::npos && by["Test log:"] == "Debug/AIPlaysAll-testlog-1.zip",
            "a story stop: that it starts again, and the test log");
        check(by["Error:"].find("Someone") == std::string::npos && by["Error:"].find("Player does not move") != std::string::npos,
            "a story stop: the name of the Windows account is not sent");
        story.saved_when = 0;
        check(story_last_save_text(story, 5000).find("Chapter 11: Zapdos") != std::string::npos,
            "no save in the run: the save it started from");
        RestartDecision none;
        check(story_next_text(none).find("Press Start") != std::string::npos, "the option off: press Start, and the option");
        none.why = "It was started again 3 times in the last hour already (at most 3).";
        check(story_next_text(none).find("Not started again: It was started") != std::string::npos, "not again: why");
    }

    //  The message about a newer build.
    {
        NewBuild build;
        build.build = "0.3.0.95";
        build.current = "0.3.0.94";
        build.channel = "dev";
        build.page_url = "https://github.com/MajorLOL/AIPlaysAll/releases/tag/v0.3.0.95";
        for (int c = 0; c < 10; c++){
            build.news.push_back("Fixed: point " + std::to_string(c));
        }
        const std::vector<std::pair<std::string, std::string>> fields = new_build_fields(build);
        check(fields.size() == 6 && fields[0].second == "0.3.0.95 (dev builds)" && fields[1].second.empty() &&
            fields[2].second == "0.3.0.94" && fields[3].second.find("point 7") != std::string::npos &&
            fields[3].second.find("point 8") == std::string::npos && fields[3].second.find("2 more") != std::string::npos &&
            fields[4].second.find("Update 0.3.0.95") != std::string::npos && fields[5].second.find("v0.3.0.95") != std::string::npos,
            "a newer build: the build, what you have, at most 8 points of what is new, how to get it, its page");
    }

    //  The message.
    {
        const JsonObject embed = make_embed("Stream live", COLOR_LIVE, {{"Channel:", "x"}, {"Scene:", ""}});
        const JsonArray* fields = embed.get_array("fields");
        check(fields != nullptr && fields->size() == 2, "a field without a value is left out, and Powered By is added");
        const std::string text = embed.dump();
        check(text.find("Powered By:") != std::string::npos && text.find("\"Stream live\"") != std::string::npos,
            "the title and Powered By are in the message");

        //  A text that is too long, with an é on each place where it can be cut; and a byte that is no letter (é in the code page of
        //  Windows). Neither may stop the message: what cannot be written as JSON is thrown in the thread that sends.
        bool fits = true;
        std::string all;
        try{
            for (int before = 990; before < 1005; before++){
                const std::string value = std::string(before, 'x') + "\xc3\xa9\xc3\xa9\xc3\xa9" + std::string(100, 'y');
                const JsonObject cut = make_embed("Test", COLOR_LIVE, {{"What's new:", value}});
                all += cut.dump();
                const QString shown = QString::fromStdString(cut.get_array_throw("fields")[0].to_object_throw().get_string_throw("value"));
                fits = fits && shown.size() <= 1024 && shown.endsWith(QChar(0x2026)) && !shown.contains(QChar(0xfffd));
            }
            all += make_embed("Test", COLOR_LIVE, {{"Error:", "Acc\xe8s refus\xe9"}}).dump();
        }catch (const std::exception& e){
            all = std::string("thrown: ") + e.what();
        }
        check_text(fits && all.find("Acc") != std::string::npos && all.find("thrown: ") != 0,
            "a text that is cut in a letter, or with a byte that is no letter, is still a message" +
                (all.find("thrown: ") == 0 ? " (" + all + ")" : std::string()));
    }

    //  The test of the webhooks: which row sent it, and rows with one channel.
    {
        WebhookRow stream;
        stream.row = 1;
        stream.label = "#stream";
        stream.tags = "Stream, AIPlays";
        const std::string text = webhook_test_embed(stream).dump();
        check(text.find("1 (#stream)") != std::string::npos && text.find("Stream, AIPlays") != std::string::npos,
            "the test of a webhook says its row and its tags");
        read_webhook_answer(stream, "{\"channel_id\":\"111\",\"author\":{\"username\":\"Releases\"}}");
        check(stream.channel == "111" && stream.webhook == "Releases",
            "the answer to the test: the channel and the webhook's name");
        WebhookRow updates;
        updates.row = 4;
        updates.channel = "111";
        WebhookRow shiny;
        shiny.row = 3;
        shiny.channel = "333";
        WebhookRow unknown;
        unknown.row = 5;
        read_webhook_answer(unknown, "not JSON");
        WebhookRow unknown2 = unknown;
        unknown2.row = 6;
        const std::vector<std::string> same = rows_with_one_channel({updates, shiny, unknown, stream, unknown2});
        check(same.size() == 1 && same[0] == "1 (#stream) + 4 (no description)",
            "two rows with one channel are named, in the order of the table; an unknown channel is not");
        check(rows_with_one_channel({stream, shiny}).empty(), "each row its own channel: nothing to say");
    }
    return failed;
}



}
}
}
