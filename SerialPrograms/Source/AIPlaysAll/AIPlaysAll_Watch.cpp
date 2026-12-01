/*  AIPlaysAll: the watch page in the browser
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <list>
#include <QCoreApplication>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/LastLogTracker.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Logging/Logger.h"
#include "Integrations/ProgramTracker.h"
#include "Assistant/Assistant_McpServer.h"
#include "Assistant/Assistant_Play.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Watch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


std::string WatchRequest::header(const std::string& name) const{
    auto iter = headers.find(name);
    return iter == headers.end() ? std::string() : iter->second;
}
std::string WatchRequest::param(const std::string& name) const{
    auto iter = query.find(name);
    return iter == query.end() ? std::string() : iter->second;
}


namespace{

//  The same length and the same bytes, in a time that does not depend on
//  where they differ.
bool same_token(const std::string& a, const std::string& b){
    if (a.size() != b.size()){
        return false;
    }
    unsigned char difference = 0;
    for (size_t c = 0; c < a.size(); c++){
        difference |= (unsigned char)(a[c] ^ b[c]);
    }
    return difference == 0;
}

const char* status_text(int status){
    switch (status){
    case 200: return "OK";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 411: return "Length Required";
    case 413: return "Payload Too Large";
    case 431: return "Request Header Fields Too Large";
    default: return "Error";
    }
}

QByteArray json_body(const QJsonValue& value){
    return value.isArray()
        ? QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact)
        : QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact);
}

WatchResponse json_response(const QJsonValue& value, int status = 200){
    WatchResponse response;
    response.status = status;
    response.content_type = "application/json";
    response.body = json_body(value);
    return response;
}

WatchResponse error_response(int status, const std::string& text){
    WatchResponse response;
    response.status = status;
    response.content_type = "text/plain; charset=utf-8";
    response.body = QByteArray::fromStdString(text);
    return response;
}

bool parse_id(const std::string& text, uint64_t& id){
    if (text.empty() || text.size() > 19 ||
        !std::all_of(text.begin(), text.end(), [](char c){ return c >= '0' && c <= '9'; })
    ){
        return false;
    }
    id = std::stoull(text);
    return true;
}


struct Routes{
    Mutex lock;
    std::vector<std::pair<std::string, WatchRoute>> routes;
};
Routes& routes(){
    static Routes routes;
    return routes;
}


//  The page. Its texts come from tr_ui (the language of the program), as a
//  JSON object the script reads.
QByteArray watch_page(const std::string& token){
    QJsonObject texts;
    texts["title"] = tr_ui("AIPlaysAll: watch");
    texts["none"] = tr_ui("No program is open.");
    texts["stop"] = tr_ui("Stop");
    texts["stopping"] = tr_ui("Stopping...");
    texts["log"] = tr_ui("Log");
    texts["offline"] = tr_ui("AIPlaysAll does not answer. Is it still open?");
    texts["running"] = tr_ui("running");
    texts["stopped"] = tr_ui("stopped");
    texts["not ready"] = tr_ui("not ready");
    const QByteArray texts_json = QJsonDocument(texts).toJson(QJsonDocument::Compact);
    const QByteArray token_json = QJsonDocument(QJsonArray{QString::fromStdString(token)}).toJson(QJsonDocument::Compact);

    QByteArray page = R"(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>AIPlaysAll</title>
<style>
body{margin:0;font-family:system-ui,sans-serif;background:#16161a;color:#eee}
header{padding:12px 16px;font-size:20px;font-weight:600;background:#222228}
main{padding:12px 16px;display:grid;gap:16px}
.program{background:#222228;border-radius:10px;padding:12px}
.top{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
.name{font-size:18px;font-weight:600;flex:1}
.state{opacity:.75}
button{font-size:16px;padding:8px 18px;border:0;border-radius:8px;background:#d9534f;color:#fff}
button:disabled{opacity:.5}
img{width:100%;max-width:960px;display:block;margin-top:10px;border-radius:6px;background:#000}
pre{white-space:pre-wrap;word-break:break-word;font-size:12px;background:#0e0e11;padding:10px;border-radius:8px;max-height:45vh;overflow:auto}
.note{opacity:.7}
</style></head><body>
<header id="title"></header><main><div id="programs"></div><div><h3 id="logtitle"></h3><pre id="log"></pre></div></main>
<script>
const T=)" + texts_json + R"(;
const TOKEN=)" + token_json + R"([0];
const q="t="+encodeURIComponent(TOKEN);
document.getElementById("title").textContent=T.title;
document.getElementById("logtitle").textContent=T.log;
document.title=T.title;
let n=0;
function el(tag,cls,text){const e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e;}
async function stop(id,button){
  button.disabled=true;button.textContent=T.stopping;
  await fetch("/api/stop?program="+id,{method:"POST",headers:{"X-Watch-Token":TOKEN}}).catch(()=>{});
}
async function tick(){
  n++;
  const box=document.getElementById("programs");
  try{
    const r=await fetch("/api/programs?"+q,{cache:"no-store"});
    const list=await r.json();
    box.replaceChildren();
    if(list.length===0){box.appendChild(el("p","note",T.none));}
    for(const p of list){
      const card=el("div","program");
      const top=el("div","top");
      top.appendChild(el("span","name",p.name));
      top.appendChild(el("span","state",T[p.state]||p.state));
      if(p.state==="running"){const b=el("button","",T.stop);b.onclick=()=>stop(p.id,b);top.appendChild(b);}
      card.appendChild(top);
      for(const c of p.consoles){const i=el("img");i.alt=p.name;i.src="/frame.jpg?console="+c+"&n="+n+"&"+q;card.appendChild(i);}
      box.appendChild(card);
    }
    const l=await fetch("/api/log?lines=120&"+q,{cache:"no-store"});
    const lines=await l.json();
    const pre=document.getElementById("log");
    const bottom=pre.scrollTop+pre.clientHeight>=pre.scrollHeight-20;
    pre.textContent=lines.join("\n");
    if(bottom)pre.scrollTop=pre.scrollHeight;
  }catch(e){box.replaceChildren(el("p","note",T.offline));}
  setTimeout(tick,1000);
}
tick();
</script></body></html>
)";
    return page;
}

}   //  namespace


int check_watch_request(const WatchRequest& request, const std::string& token, bool home_network){
    if (!request.local && !home_network){
        return 403;
    }
    if (token.empty()){
        return 401;
    }
    //  Stop only with the header: a page of another site cannot send it.
    std::string given = request.header("x-watch-token");
    if (given.empty() && request.method == "GET"){
        given = request.param("t");
    }
    if (!same_token(given, token)){
        return 401;
    }
    return 0;
}

QByteArray watch_http_response(const WatchResponse& response, bool keep_alive){
    QByteArray out = "HTTP/1.1 " + QByteArray::number(response.status) + " " + status_text(response.status) + "\r\n";
    if (!response.body.isEmpty()){
        out += "Content-Type: " + QByteArray::fromStdString(response.content_type) + "\r\n";
    }
    out += "Content-Length: " + QByteArray::number(response.body.size()) + "\r\n";
    out += "Cache-Control: no-store\r\n";
    out += "X-Content-Type-Options: nosniff\r\n";
    out += "Referrer-Policy: no-referrer\r\n";
    out += keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
    out += "\r\n";
    out += response.body;
    return out;
}


void add_watch_route(const std::string& prefix, WatchRoute route){
    Routes& all = routes();
    std::lock_guard<Mutex> lg(all.lock);
    for (auto& item : all.routes){
        if (item.first == prefix){
            item.second = std::move(route);
            return;
        }
    }
    all.routes.emplace_back(prefix, std::move(route));
}
void remove_watch_route(const std::string& prefix){
    Routes& all = routes();
    std::lock_guard<Mutex> lg(all.lock);
    all.routes.erase(
        std::remove_if(all.routes.begin(), all.routes.end(), [&](const auto& item){ return item.first == prefix; }),
        all.routes.end()
    );
}


WatchResponse watch_response(const WatchRequest& request, WatchSource& source){
    const bool get = request.method == "GET" || request.method == "HEAD";
    if (request.path == "/" || request.path == "/index.html"){
        if (!get){
            return error_response(405, "GET only.");
        }
        WatchResponse response;
        //  The token is in the address the user opened; the page needs it.
        response.body = watch_page(request.param("t"));
        return response;
    }
    if (request.path == "/api/programs"){
        if (!get){
            return error_response(405, "GET only.");
        }
        QJsonArray list;
        for (const WatchSource::Program& program : source.programs()){
            QJsonArray consoles;
            for (uint64_t console : program.consoles){
                consoles.append(QString::number(console));
            }
            QJsonObject item;
            item["id"] = QString::number(program.id);
            item["name"] = QString::fromStdString(program.name);
            item["state"] = QString::fromStdString(program.state);
            item["consoles"] = consoles;
            list.append(item);
        }
        return json_response(list);
    }
    if (request.path == "/api/log"){
        if (!get){
            return error_response(405, "GET only.");
        }
        uint64_t lines = 100;
        parse_id(request.param("lines"), lines);
        lines = std::clamp<uint64_t>(lines, 1, 1000);
        QJsonArray list;
        for (const std::string& line : source.log((size_t)lines)){
            list.append(QString::fromStdString(line));
        }
        return json_response(list);
    }
    if (request.path == "/frame.jpg"){
        if (!get){
            return error_response(405, "GET only.");
        }
        uint64_t console = 0;
        if (!parse_id(request.param("console"), console)){
            return error_response(400, "console=<id> is needed.");
        }
        WatchResponse response;
        response.content_type = "image/jpeg";
        response.body = source.picture(console);
        if (response.body.isEmpty()){
            return error_response(404, "No picture.");
        }
        return response;
    }
    if (request.path == "/api/stop"){
        if (request.method != "POST"){
            return error_response(405, "POST only.");
        }
        uint64_t program = 0;
        if (!parse_id(request.param("program"), program)){
            return error_response(400, "program=<id> is needed.");
        }
        const std::string error = source.stop(program);
        QJsonObject answer;
        answer["stopping"] = error.empty();
        if (!error.empty()){
            answer["error"] = QString::fromStdString(error);
        }
        return json_response(answer, error.empty() ? 200 : 409);
    }

    std::vector<std::pair<std::string, WatchRoute>> added;
    {
        Routes& all = routes();
        std::lock_guard<Mutex> lg(all.lock);
        added = all.routes;
    }
    for (const auto& item : added){
        if (request.path.compare(0, item.first.size(), item.first) == 0){
            WatchResponse response;
            if (item.second(request, response)){
                return response;
            }
        }
    }
    return error_response(404, "Not found.");
}



//  --  The server  -----------------------------------------------------------

struct WatchServer::Impl{
    struct Connection{
        QTcpSocket* socket = nullptr;
        QByteArray buffer;
        QTimer* idle = nullptr;
    };

    WatchSource& source;
    const std::string token;
    const bool home_network;
    std::unique_ptr<QTcpServer> server;
    std::list<std::shared_ptr<Connection>> connections;

    Impl(WatchSource& source_, std::string token_, bool home_network_)
        : source(source_)
        , token(std::move(token_))
        , home_network(home_network_)
    {}

    void accept(){
        while (server && server->hasPendingConnections()){
            QTcpSocket* socket = server->nextPendingConnection();
            if (socket == nullptr){
                return;
            }
            const bool local = socket->peerAddress().isLoopback();
            if ((!local && !home_network) || connections.size() >= MAX_CONNECTIONS){
                socket->abort();
                socket->deleteLater();
                continue;
            }
            std::shared_ptr<Connection> connection = std::make_shared<Connection>();
            connection->socket = socket;
            connection->idle = new QTimer(socket);
            connection->idle->setSingleShot(true);
            connection->idle->setInterval(30000);
            std::weak_ptr<Connection> weak = connection;
            QObject::connect(connection->idle, &QTimer::timeout, socket, [this, weak]{
                if (std::shared_ptr<Connection> c = weak.lock()){
                    drop(c);
                }
            });
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, weak]{
                if (std::shared_ptr<Connection> c = weak.lock()){
                    process(c);
                }
            });
            QObject::connect(socket, &QTcpSocket::disconnected, socket, [this, weak]{
                if (std::shared_ptr<Connection> c = weak.lock()){
                    drop(c);
                }
            });
            connections.push_back(connection);
            connection->idle->start();
        }
    }

    void drop(const std::shared_ptr<Connection>& connection){
        connections.remove(connection);
        if (connection->socket != nullptr){
            QTcpSocket* socket = connection->socket;
            connection->socket = nullptr;
            socket->disconnect();
            socket->close();
            socket->deleteLater();
        }
    }

    void process(const std::shared_ptr<Connection>& connection){
        if (connection->socket == nullptr){
            return;
        }
        connection->buffer += connection->socket->readAll();
        connection->idle->start();
        while (connection->socket != nullptr){
            Assistant::McpHttpRequest http;
            bool expect_continue = false;
            const Assistant::McpHttpParse parsed = Assistant::parse_mcp_http_request(connection->buffer, http, expect_continue);
            if (parsed == Assistant::McpHttpParse::INCOMPLETE){
                if (expect_continue){
                    connection->socket->write("HTTP/1.1 100 Continue\r\n\r\n");
                }
                return;
            }
            if (parsed != Assistant::McpHttpParse::COMPLETE){
                const int status =
                    parsed == Assistant::McpHttpParse::HEADERS_TOO_LARGE ? 431 :
                    parsed == Assistant::McpHttpParse::BODY_TOO_LARGE ? 413 :
                    parsed == Assistant::McpHttpParse::LENGTH_REQUIRED ? 411 : 400;
                connection->socket->write(watch_http_response(error_response(status, status_text(status)), false));
                connection->socket->flush();
                drop(connection);
                return;
            }

            WatchRequest request;
            request.method = http.method.toStdString();
            request.local = connection->socket->peerAddress().isLoopback();
            for (const auto& item : http.headers){
                request.headers[item.first.toStdString()] = item.second.toStdString();
            }
            const QUrl url(QString::fromUtf8("http://x" + http.target));
            request.path = url.path().toStdString();
            for (const auto& item : QUrlQuery(url).queryItems(QUrl::FullyDecoded)){
                request.query[item.first.toStdString()] = item.second.toStdString();
            }

            const int refused = check_watch_request(request, token, home_network);
            WatchResponse response = refused != 0
                ? error_response(refused, refused == 401
                    ? "The token is missing or wrong: open the address that AIPlaysAll shows in its log."
                    : "Only this computer may open this page (Settings: Watch page, home network).")
                : watch_response(request, source);
            const bool keep_alive = http.header("connection").toLower() != "close";
            if (request.method == "HEAD"){
                const qsizetype length = response.body.size();
                response.body.clear();
                QByteArray head = watch_http_response(response, keep_alive);
                head.replace("Content-Length: 0", "Content-Length: " + QByteArray::number(length));
                connection->socket->write(head);
            }else{
                connection->socket->write(watch_http_response(response, keep_alive));
            }
            if (!keep_alive){
                connection->socket->flush();
                drop(connection);
                return;
            }
        }
    }
};

WatchServer::WatchServer(WatchSource& source, std::string token, bool home_network)
    : m_impl(std::make_unique<Impl>(source, std::move(token), home_network))
{}
WatchServer::~WatchServer(){
    close();
}

bool WatchServer::listen(int port, std::string& error){
    if (m_impl->server){
        error = "The watch page is open already.";
        return false;
    }
    if (m_impl->token.empty()){
        error = "There is no token: the page would be open to everybody.";
        return false;
    }
    std::unique_ptr<QTcpServer> server = std::make_unique<QTcpServer>();
    server->setMaxPendingConnections((int)MAX_CONNECTIONS);
    const QHostAddress address = m_impl->home_network ? QHostAddress(QHostAddress::Any) : QHostAddress(QHostAddress::LocalHost);
    if (!server->listen(address, (quint16)port)){
        error = server->errorString().toStdString();
        return false;
    }
    Impl* impl = m_impl.get();
    QObject::connect(server.get(), &QTcpServer::newConnection, server.get(), [impl]{
        impl->accept();
    });
    m_impl->server = std::move(server);
    return true;
}
int WatchServer::port() const{
    return m_impl->server ? (int)m_impl->server->serverPort() : 0;
}
void WatchServer::close(){
    if (m_impl->server){
        m_impl->server->close();
    }
    std::list<std::shared_ptr<Impl::Connection>> connections = std::move(m_impl->connections);
    m_impl->connections.clear();
    for (const std::shared_ptr<Impl::Connection>& connection : connections){
        m_impl->drop(connection);
    }
    m_impl->server.reset();
}



//  --  What the page shows: the programs of ProgramTracker  ------------------

namespace{

class TrackerSource : public WatchSource{
public:
    virtual std::vector<Program> programs() override{
        std::vector<Program> list;
        for (const auto& item : ProgramTracker::instance().all_programs()){
            Program program;
            program.id = item.first;
            program.name = item.second.program_name;
            switch (item.second.state){
            case ProgramState::RUNNING:     program.state = "running"; break;
            case ProgramState::STOPPING:    program.state = "stopping"; break;
            case ProgramState::STOPPED:     program.state = "stopped"; break;
            default:                        program.state = "not ready"; break;
            }
            program.consoles = item.second.console_ids;
            list.push_back(std::move(program));
        }
        return list;
    }
    virtual QByteArray picture(uint64_t console) override{
        std::shared_ptr<const ImageRGB32> image;
        const std::string error = ProgramTracker::instance().grab_screenshot(console, image);
        if (!error.empty() || !image || !*image){
            return QByteArray();
        }
        const std::string jpeg = Assistant::play_picture(*image, 960, 540, 1, Assistant::PlayPictureFormat::JPEG);
        return QByteArray(jpeg.data(), (qsizetype)jpeg.size());
    }
    virtual std::vector<std::string> log(size_t lines) override{
        std::vector<std::string> list;
        for (LogLine& line : global_last_log_history().get_recent(lines)){
            list.push_back(std::move(line.text));
        }
        return list;
    }
    virtual std::string stop(uint64_t program) override{
        return ProgramTracker::instance().stop_program(program);
    }
};

std::string new_token(){
    static const char HEX[] = "0123456789abcdef";
    std::string token;
    for (int c = 0; c < 24; c++){
        token += HEX[QRandomGenerator::system()->bounded(16)];
    }
    return token;
}

class WatchService : public ConfigOption::Listener{
public:
    WatchService(){
        GlobalSettings& settings = GlobalSettings::instance();
        settings.WATCH_PAGE.add_listener(*this);
        settings.WATCH_HOME_NETWORK.add_listener(*this);
        settings.WATCH_PORT.add_listener(*this);
        settings.WATCH_TOKEN.add_listener(*this);
        apply();
    }
    ~WatchService(){
        GlobalSettings& settings = GlobalSettings::instance();
        settings.WATCH_TOKEN.remove_listener(*this);
        settings.WATCH_PORT.remove_listener(*this);
        settings.WATCH_HOME_NETWORK.remove_listener(*this);
        settings.WATCH_PAGE.remove_listener(*this);
    }

    //  At the end of the program, while Qt is still there.
    void shutdown(){
        m_closed = true;
        m_server.reset();
    }

private:
    virtual void on_config_value_changed(void*) override{
        //  Listeners may be called from another thread; the server lives in
        //  the thread of the interface.
        QMetaObject::invokeMethod(QCoreApplication::instance(), [this]{ apply(); }, Qt::QueuedConnection);
    }

    void apply(){
        if (m_closed){
            return;
        }
        GlobalSettings& settings = GlobalSettings::instance();
        const bool on = settings.WATCH_PAGE;
        const bool home = settings.WATCH_HOME_NETWORK;
        const int port = (int)(uint16_t)settings.WATCH_PORT;
        std::string token = settings.WATCH_TOKEN;
        if (on && token.empty()){
            //  Setting it calls apply() again.
            settings.WATCH_TOKEN.set(new_token());
            return;
        }
        if (m_server && on && home == m_home && port == m_port && token == m_token){
            return;
        }
        m_server.reset();
        if (!on){
            return;
        }
        m_home = home;
        m_port = port;
        m_token = token;
        std::unique_ptr<WatchServer> server = std::make_unique<WatchServer>(m_source, token, home);
        std::string error;
        Logger& logger = global_logger_tagged();
        if (!server->listen(port, error)){
            logger.log("Watch page: cannot listen on port " + std::to_string(port) + ": " + error, COLOR_RED);
            return;
        }
        m_server = std::move(server);
        logger.log(
            "Watch page: http://" + std::string(home ? "<this computer's address>" : "127.0.0.1") + ":" +
            std::to_string(port) + "/?t=" + token, COLOR_BLUE
        );
    }

private:
    TrackerSource m_source;
    std::unique_ptr<WatchServer> m_server;
    bool m_home = false;
    int m_port = 0;
    std::string m_token;
    bool m_closed = false;
};

}   //  namespace


void start_watch_service(){
    //  Never destroyed: the settings outlive it, and its server is closed
    //  when the program quits.
    static WatchService* service = nullptr;
    if (service != nullptr){
        return;
    }
    service = new WatchService();
    QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, []{
        service->shutdown();
    });
}



//  --  The checks  -----------------------------------------------------------

int watch_tests(std::string& report){
    int wrong = 0;
    auto fail = [&](const std::string& what){
        wrong++;
        report += (report.empty() ? "" : "\n") + what;
    };

    class MadeUp : public WatchSource{
    public:
        std::vector<uint64_t> stopped;
        virtual std::vector<Program> programs() override{
            return {Program{7, "AutoStory", "running", {11, 12}}};
        }
        virtual QByteArray picture(uint64_t console) override{
            return console == 11 ? QByteArray("\xff\xd8 jpeg") : QByteArray();
        }
        virtual std::vector<std::string> log(size_t lines) override{
            std::vector<std::string> all{"one", "two", "three"};
            if (lines < all.size()){
                all.erase(all.begin(), all.end() - (std::ptrdiff_t)lines);
            }
            return all;
        }
        virtual std::string stop(uint64_t program) override{
            if (program != 7){
                return "no such program";
            }
            stopped.push_back(program);
            return "";
        }
    };

    auto make = [](const std::string& method, const std::string& path, std::map<std::string, std::string> query){
        WatchRequest request;
        request.method = method;
        request.path = path;
        request.query = std::move(query);
        return request;
    };
    const std::string token = "abc123";

    //  The rules.
    {
        WatchRequest request = make("GET", "/", {{"t", token}});
        if (check_watch_request(request, token, false) != 0){
            fail("a GET with the token in the address is refused");
        }
        request.query["t"] = "abc124";
        if (check_watch_request(request, token, false) != 401){
            fail("a wrong token is served");
        }
        request.query.clear();
        if (check_watch_request(request, token, false) != 401){
            fail("no token is served");
        }
        WatchRequest post = make("POST", "/api/stop", {{"program", "7"}, {"t", token}});
        if (check_watch_request(post, token, false) != 401){
            fail("Stop with the token only in the address is served (another site could send it)");
        }
        post.headers["x-watch-token"] = token;
        if (check_watch_request(post, token, false) != 0){
            fail("Stop with the token in its header is refused");
        }
        post.local = false;
        if (check_watch_request(post, token, false) != 403){
            fail("the home network is served while only this computer may");
        }
        if (check_watch_request(post, token, true) != 0){
            fail("the home network is refused while it is allowed");
        }
        if (check_watch_request(make("GET", "/", {{"t", ""}}), "", false) == 0){
            fail("a server without a token serves");
        }
    }

    //  The routes.
    {
        MadeUp source;
        WatchResponse page = watch_response(make("GET", "/", {{"t", token}}), source);
        if (page.status != 200 || !page.body.contains("abc123") || !page.body.contains("/api/programs")){
            fail("the page does not come, or lacks the token");
        }
        WatchResponse programs = watch_response(make("GET", "/api/programs", {}), source);
        const QJsonArray list = QJsonDocument::fromJson(programs.body).array();
        if (programs.status != 200 || list.size() != 1 ||
            list[0].toObject()["name"].toString() != "AutoStory" ||
            list[0].toObject()["consoles"].toArray().size() != 2 ||
            list[0].toObject()["id"].toString() != "7"
        ){
            fail("the list of programs is wrong: " + programs.body.toStdString());
        }
        WatchResponse log = watch_response(make("GET", "/api/log", {{"lines", "2"}}), source);
        if (QJsonDocument::fromJson(log.body).array() != QJsonArray{"two", "three"}){
            fail("the log is wrong: " + log.body.toStdString());
        }
        WatchResponse frame = watch_response(make("GET", "/frame.jpg", {{"console", "11"}}), source);
        if (frame.status != 200 || frame.content_type != "image/jpeg"){
            fail("the picture does not come");
        }
        if (watch_response(make("GET", "/frame.jpg", {{"console", "12"}}), source).status != 404 ||
            watch_response(make("GET", "/frame.jpg", {{"console", "x"}}), source).status != 400
        ){
            fail("a console without a picture, or a bad id, gets a picture");
        }
        if (watch_response(make("GET", "/api/stop", {{"program", "7"}}), source).status != 405 || !source.stopped.empty()){
            fail("a GET stops a program");
        }
        if (watch_response(make("POST", "/api/stop", {{"program", "7"}}), source).status != 200 || source.stopped != std::vector<uint64_t>{7}){
            fail("Stop does not stop");
        }
        if (watch_response(make("POST", "/api/stop", {{"program", "8"}}), source).status != 409){
            fail("Stop of an unknown program says it stops");
        }
        if (watch_response(make("GET", "/nothing", {}), source).status != 404){
            fail("an unknown path is served");
        }
        add_watch_route("/overlay", [](const WatchRequest& request, WatchResponse& response){
            if (request.path != "/overlay"){
                return false;
            }
            response.body = "overlay";
            return true;
        });
        if (watch_response(make("GET", "/overlay", {}), source).body != "overlay" ||
            watch_response(make("GET", "/overlay2", {}), source).status != 404
        ){
            fail("an added route is not served, or serves what it declines");
        }
        remove_watch_route("/overlay");
        if (watch_response(make("GET", "/overlay", {}), source).status != 404){
            fail("a removed route is still served");
        }
    }

    //  The bytes.
    {
        WatchResponse response;
        response.body = "hello";
        response.content_type = "text/plain";
        const QByteArray bytes = watch_http_response(response, false);
        if (!bytes.startsWith("HTTP/1.1 200 OK\r\n") || !bytes.contains("Content-Length: 5\r\n") ||
            !bytes.contains("Connection: close\r\n") || !bytes.endsWith("\r\n\r\nhello")
        ){
            fail("the response's bytes are wrong");
        }
    }
    return wrong;
}



namespace{
class Test_Watch : public UnitTest{
public:
    Test_Watch()
        : UnitTest("AIPlaysAll::Watch - the watch page's rules, routes and responses")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string report;
        if (watch_tests(report) == 0){
            return true;
        }
        return report;
    }
};
}
void add_tests_Watch(UnitTestDatabase& database){
    database.add<Test_Watch>();
}



}
}
