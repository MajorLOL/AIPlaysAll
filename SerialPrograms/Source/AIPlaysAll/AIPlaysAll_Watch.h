/*  AIPlaysAll: the watch page in the browser
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A page that shows the programs that run, each console's picture (a new one
 *  every second), the end of the log and a Stop button, in a browser on this
 *  computer or, if the user allows it, on a phone on the home network. After
 *  the run pages of GamePilot (https://github.com/dayfine/GamePilot, MIT).
 *
 *  Three layers, each testable on its own:
 *
 *  -   The rules: which requests are served (check_watch_request(): the
 *      token, the address it came from, the method).
 *  -   The routes: a path in, a response out (watch_response()). Other parts
 *      of AIPlaysAll add their own pages with add_watch_route() (the Twitch
 *      overlay, for one), so the program has one web server.
 *  -   The server: QTcpServer in the thread of the interface, several
 *      connections at a time (a phone and OBS together).
 *
 *  Every request needs the token: in the address ("?t=...") for the page and
 *  the pictures, and in the header X-Watch-Token for Stop. A web page of
 *  another site cannot send that header without asking first, and this
 *  server answers no such question, so it cannot press Stop through the
 *  user's browser.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Watch_H
#define PokemonAutomation_AIPlaysAll_Watch_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <QByteArray>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


struct WatchRequest{
    std::string method;
    //  Without the query.
    std::string path;
    std::map<std::string, std::string> query;
    //  The names in lower case.
    std::map<std::string, std::string> headers;
    //  The request came from this computer.
    bool local = true;

    std::string header(const std::string& name) const;
    std::string param(const std::string& name) const;
};

struct WatchResponse{
    int status = 200;
    std::string content_type = "text/html; charset=utf-8";
    QByteArray body;
};

//  0 if the request may be served, else the status to refuse it with: 403
//  (from the home network while only this computer is allowed), 401 (no or
//  a wrong token).
int check_watch_request(const WatchRequest& request, const std::string& token, bool home_network);

//  The bytes of a response.
QByteArray watch_http_response(const WatchResponse& response, bool keep_alive);


//  A page of another part of AIPlaysAll: the requests whose path starts with
//  "prefix" (after the token was checked). Returns false to leave the
//  request to the next route.
using WatchRoute = std::function<bool(const WatchRequest& request, WatchResponse& response)>;
void add_watch_route(const std::string& prefix, WatchRoute route);
void remove_watch_route(const std::string& prefix);


//  What the built-in pages show. Behind an interface for the tests.
class WatchSource{
public:
    virtual ~WatchSource() = default;
    struct Program{
        uint64_t id = 0;
        std::string name;
        //  "running", "stopping", "stopped" or "not ready".
        std::string state;
        std::vector<uint64_t> consoles;
    };
    virtual std::vector<Program> programs() = 0;
    //  The console's picture as a JPEG, empty if there is none.
    virtual QByteArray picture(uint64_t console) = 0;
    //  The last "lines" of the log, oldest first.
    virtual std::vector<std::string> log(size_t lines) = 0;
    //  Empty if it was asked to stop, else why not.
    virtual std::string stop(uint64_t program) = 0;
};

//  The answer to a request that passed check_watch_request(): the page
//  ("/"), "/api/programs", "/api/log", "/frame.jpg?console=", POST
//  "/api/stop?program=", then the added routes, else 404.
WatchResponse watch_response(const WatchRequest& request, WatchSource& source);


//  The server. Only in the thread of the interface.
class WatchServer{
public:
    WatchServer(WatchSource& source, std::string token, bool home_network);
    ~WatchServer();
    WatchServer(const WatchServer&) = delete;
    void operator=(const WatchServer&) = delete;

    //  False if it cannot listen, and "error" says why.
    bool listen(int port, std::string& error);
    int port() const;
    void close();

    static constexpr size_t MAX_CONNECTIONS = 16;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};


//  Starts the server as the global settings say (Watch page), and again when
//  they change. Once, from the main window.
void start_watch_service();

//  The checks of this file: the number that failed, what failed in "report".
int watch_tests(std::string& report);
//  The same as a unit test (Unit Test Runner, --command-line-test-mode).
void add_tests_Watch(UnitTestDatabase& database);


}
}
#endif
