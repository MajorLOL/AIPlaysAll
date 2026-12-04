/*  AIPlaysAll Twitch: the overlay for OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a stream shows of the chat's part, without a plugin for OBS: the
 *  program serves a few pages on this computer only (127.0.0.1), and OBS
 *  shows one as a "Browser" source.
 *
 *    - /overlay  the card for on the stream: auto play, the vote with its
 *                choices and their votes, the detour with its timer, a line
 *                after it. A transparent background.
 *    - /info     what the chat can do, in a few lines (only what works).
 *    - /hall     the hall of fame: the best and the worst detours ever.
 *    - /status   the same as JSON (AIPlaysAll_Twitch.h, status_json()).
 *    - /status.txt  as lines, for a "Text" source or another tool.
 *    - /progress  only where a story program is (AIPlaysAll_StoryProgress.h),
 *                which /overlay shows at the top of its card too;
 *                /progress.json and /progress.txt the same as data.
 *
 *  A story program without the chat serves the overlay too (an
 *  OverlayServer without "status"): then the card shows only where the
 *  program is.
 *
 *  The same lines are also written to a file (Twitch-status.txt in the
 *  settings folder), for a "Text (GDI+)" source with "Read from file".
 *
 *  Nothing the chat wrote is ever put into a page as markup: the pages are
 *  fixed, and the text comes in as JSON and is set as text.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TwitchOverlay_H
#define PokemonAutomation_AIPlaysAll_TwitchOverlay_H

#include <stdint.h>
#include <functional>
#include <memory>
#include <string>
#include "AIPlaysAll_Twitch.h"

namespace PokemonAutomation{

class HttpServer;
class Logger;

namespace AIPlaysAll{
namespace Twitch{


//  The standard port: http://127.0.0.1:8765/overlay
constexpr uint16_t OVERLAY_PORT_DEFAULT = 8765;

//  The pages, as they are served.
const std::string& overlay_page();
const std::string& info_page();

const std::string& hall_page();

//  /progress, /progress.json, /progress.txt: false for another path.
bool progress_response(const std::string& path, std::string& content_type, std::string& body);

//  What is served at "path" (without the query): false if nothing is.
//  "hall" gives the hall of fame as JSON (hall_json()).
bool overlay_response(
    const std::string& path, const StreamStatus& status, const std::function<std::string()>& hall,
    std::string& content_type, std::string& body
);


//  Serves the pages while it lives. Without "status" (an empty function):
//  only the overlay and the story's progress, no /status, /info or /hall.
class OverlayServer{
public:
    OverlayServer(
        Logger& logger, uint16_t port,
        std::function<StreamStatus()> status, std::function<std::string()> hall
    );
    ~OverlayServer();
    OverlayServer(const OverlayServer&) = delete;
    void operator=(const OverlayServer&) = delete;

private:
    Logger& m_logger;
    std::function<StreamStatus()> m_status;
    std::function<std::string()> m_hall;
    std::unique_ptr<HttpServer> m_server;
};


//  Writes the lines of the status to a file whenever they change.
class StatusFile{
public:
    explicit StatusFile(std::string path);
    const std::string& path() const{ return m_path; }
    void write(const StreamStatus& status);
private:
    std::string m_path;
    std::string m_last;
};


}
}
}
#endif
