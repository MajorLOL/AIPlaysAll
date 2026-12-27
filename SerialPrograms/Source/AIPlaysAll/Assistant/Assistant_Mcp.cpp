/*  AIPlaysAll Assistant: MCP Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <deque>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QString>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Assistant_McpServer.h"
#include "Assistant_Settings.h"
#include "Assistant_Mcp.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


namespace{

//  Runs "work" in the thread of the interface, some time soon. False if
//  there is no interface (any more).
bool post(std::function<void()> work){
    QCoreApplication* application = QCoreApplication::instance();
    if (application == nullptr){
        return false;
    }
    return QMetaObject::invokeMethod(application, std::move(work), Qt::QueuedConnection);
}

//  How long a waiting program sleeps between two looks.
const std::chrono::milliseconds LOOK_EVERY(20);

}


std::string mcp_token(const std::string& settings_folder, bool make_new, std::string& error){
    SecretStore store(QString::fromStdString(settings_folder) + "AIPlaysAll-Mcp-Token.json");
    //  Nothing shorter than what this makes counts: a token that somebody
    //  typed into the file, or that an older build made, is not trusted.
    const int LENGTH = 32;
    if (!make_new && store.get(Secret::MCP_TOKEN).size() == 2 * LENGTH){
        return store.get(Secret::MCP_TOKEN).toStdString();
    }
    QByteArray bytes(LENGTH, 0);
    QRandomGenerator* generator = QRandomGenerator::system();
    for (int index = 0; index < LENGTH; index++){
        bytes[index] = (char)(generator->generate() & 0xff);
    }
    const QString token = QString::fromLatin1(bytes.toHex());
    QString message;
    if (!store.set(Secret::MCP_TOKEN, token, message)){
        error = message.toStdString();
    }
    return token.toStdString();
}


std::string mcp_connect_text(int port, const std::string& token){
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + "/mcp";
    const std::string bearer = "Bearer " + token;
    //  How long a call may take: a whole battle or a long text is one call.
    const std::string seconds = "1800";
    const std::string text =
        "AIPlaysAll: letting an AI program of your own play (AI Plays, \"Another AI program\")\n"
        "\n"
        "1. Once: add the program's server to your AI program, as below. Did you do that before, with another port "
        "or an older token? Then take the old one out first.\n"
        "2. Start the program AI Plays with \"Who plays\" set to \"Another AI program\". The log says when it listens.\n"
        "3. Start your AI program and give it the goal, for example: \"Use the aiplaysall tools to play the game on "
        "the screen: ...\". Its tools are the game's (look, press, ...) and done.\n"
        "4. It asks before it uses a tool. Allow the tools of aiplaysall (for this session or always), or every "
        "press waits for you.\n"
        "\n"
        "\n"
        "Claude Code\n"
        "-----------\n"
        "In a terminal (Windows Terminal, PowerShell or cmd):\n"
        "\n"
        "   claude mcp add --scope user --transport http aiplaysall " + url + " --header \"Authorization: " + bearer + "\"\n"
        "\n"
        "It then has the tools in every folder. To take it out again:\n"
        "\n"
        "   claude mcp remove --scope user aiplaysall\n"
        "\n"
        "A long call (a battle) needs no setting: every ten seconds the server says that it still runs. Only if you "
        "have set MCP_TOOL_TIMEOUT yourself: that is the most a call may take, in thousandths of a second. Make it " +
        seconds + "000 or more.\n"
        "\n"
        "\n"
        "Codex\n"
        "-----\n"
        "Codex in the ChatGPT desktop app, in the terminal and in your editor read the same file: config.toml in the "
        "folder .codex of your user folder (Windows: %USERPROFILE%\\.codex\\config.toml, else ~/.codex/config.toml). "
        "Open it in a text editor (Notepad), or make it, put these lines at the end, and start Codex again. If "
        "[mcp_servers.aiplaysall] is in it already, take those old lines out: with two of them Codex does not start.\n"
        "\n"
        "   [mcp_servers.aiplaysall]\n"
        "   url = \"" + url + "\"\n"
        "   http_headers = { \"Authorization\" = \"" + bearer + "\" }\n"
        "   tool_timeout_sec = " + seconds + "\n"
        "\n"
        "Without the last line Codex gives up on a call after a minute, and a battle can take longer. With one more "
        "line it never asks before it uses a tool of aiplaysall (of nothing else):\n"
        "\n"
        "   default_tools_approval_mode = \"approve\"\n"
        "\n"
        "To see that Codex knows the server: /mcp in Codex.\n"
        "\n"
        "\n"
        "Google Antigravity\n"
        "------------------\n"
        "In a terminal, with Antigravity's command line program:\n"
        "\n"
        "   agy mcp add --type http -H \"Authorization: " + bearer + "\" aiplaysall " + url + "\n"
        "\n"
        "It writes that in mcp_config.json (in the folder .gemini/config of your user folder), which Antigravity's "
        "other programs read too. A call may take 3 minutes there; for more, put \"timeoutSeconds\": " + seconds +
        " beside its address in that file. (Written from Google's documentation of December 2026, not tried.)\n"
        "\n"
        "\n"
        "Another AI program\n"
        "------------------\n"
        "Any program that can use an MCP server over HTTP (\"Streamable HTTP\") should do. What it asks for:\n"
        "\n"
        "   Name:     aiplaysall\n"
        "   Address:  " + url + "\n"
        "   Header:   Authorization: " + bearer + "\n"
        "   Time limit of a tool, if there is one: " + seconds + " seconds\n"
        "\n"
        "\n"
        "Good to know\n"
        "------------\n"
        "- The server runs only while the program does, and listens on this computer only (127.0.0.1). Port " +
        std::to_string(port) + " is set in the options of the program. An AI program inside WSL (Linux in Windows) "
        "usually does not reach it: use the one for Windows.\n"
        "- The token (the long code after \"Bearer\") is what keeps other programs and web pages on this computer from "
        "using the server. Do not post this file. For a new token, delete AIPlaysAll-Mcp-Token.json in the settings "
        "folder, start the program again, take the old server out of your AI program and add it again, from the new "
        "file.\n"
        "- Your AI program runs on your own subscription or key: AIPlaysAll has no key of its own in this mode and "
        "pays nothing. The pictures of the game go to whatever AI that program is set to use.\n";
    //  Notepad and the terminals of Windows: its line ends.
    std::string lines;
    for (const char ch : text){
        if (ch == '\n'){
            lines += '\r';
        }
        lines += ch;
    }
    return lines;
}

std::string write_mcp_connect_file(const std::string& settings_folder, int port, const std::string& token, std::string& error){
    const QString path = QString::fromStdString(settings_folder) + "AIPlaysAll-Mcp-Connect.txt";
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)){
        error = "The file could not be written (" + file.errorString().toStdString() + ").";
        return std::string();
    }
    const std::string text = mcp_connect_text(port, token);
    file.write(text.data(), (qint64)text.size());
    if (!file.commit()){
        error = "The file could not be written (" + file.errorString().toStdString() + ").";
        return std::string();
    }
    return path.toStdString();
}


struct McpSession::Shared : public McpBackend, public std::enable_shared_from_this<McpSession::Shared>{
    Setup setup;

    //  For both threads, under the lock.
    mutable Mutex lock;
    std::deque<PlayCall> queue;
    uint64_t clients = 0;
    uint64_t calls = 0;
    uint64_t given_up = 0;
    //  The answer of the start.
    bool started = false;
    std::string start_error;
    int port = 0;

    //  Only in the thread of the interface.
    std::unique_ptr<McpServer> server;
    uint64_t numbering = 0;
    std::map<std::string, std::function<void(PlayResult result)>> waiting;
    //  Those of them that run on without a client that waits.
    std::set<std::string> alone;

    virtual ~Shared(){
        //  close() has taken it down, in the thread it lives in. Unless the window
        //  was closed during a session: then the work that was posted for that is
        //  thrown away unrun, by Qt, under a lock that the end of a server needs
        //  too. The process ends right after: it closes the sockets.
        (void)server.release();
    }

    virtual std::string server_name() const override{
        return setup.server_name;
    }
    virtual std::string server_version() const override{
        return setup.version;
    }
    virtual std::string instructions() const override{
        return setup.instructions;
    }
    virtual std::vector<PlayTool> tools() const override{
        return setup.tools;
    }
    virtual void initialized() override{
        LockGuard<Mutex> lg(lock);
        clients++;
    }
    static std::string id_of(uint64_t number){
        return "mcp-" + std::to_string(number);
    }
    virtual uint64_t call(
        const std::string& name, const std::string& arguments,
        std::function<void(PlayResult result)> done
    ) override{
        const uint64_t number = ++numbering;
        PlayCall incoming;
        incoming.id = id_of(number);
        incoming.name = name;
        incoming.input = arguments;
        waiting[incoming.id] = std::move(done);
        LockGuard<Mutex> lg(lock);
        calls++;
        queue.push_back(std::move(incoming));
        return number;
    }
    virtual void give_up(uint64_t number) override{
        const std::string id = id_of(number);
        //  Cancelled first and closed after it: still one call.
        if (waiting.find(id) == waiting.end() || !alone.insert(id).second){
            return;
        }
        bool begun = true;
        {
            LockGuard<Mutex> lg(lock);
            given_up++;
            for (auto iter = queue.begin(); iter != queue.end(); ++iter){
                if (iter->id == id){
                    queue.erase(iter);
                    begun = false;
                    break;
                }
            }
        }
        //  One that runs goes on to its end: half a battle is no place to stop.
        //  One that has not begun is not run: nobody would see what came of it,
        //  and a client that tries again would press everything twice.
        if (!begun){
            PlayResult result;
            result.is_error = true;
            result.text = "The call was cancelled before it began. Nothing was done.";
            finish(id, std::move(result));
        }
    }

    void open(){
        std::string error;
        std::unique_ptr<McpServer> made = std::make_unique<McpServer>(*this, setup.token);
        const bool listening = made->listen(setup.port, error);
        if (listening){
            server = std::move(made);
        }
        LockGuard<Mutex> lg(lock);
        start_error = listening ? std::string() : error;
        port = listening ? server->port() : 0;
        started = true;
    }

    void close(){
        //  The calls that wait are answered first, while their connections
        //  are still there: the client is told, not left hanging.
        std::map<std::string, std::function<void(PlayResult result)>> left = std::move(waiting);
        waiting.clear();
        alone.clear();
        for (auto& entry : left){
            PlayResult result;
            result.is_error = true;
            result.text = "The program stopped: the session is over.";
            entry.second(std::move(result));
        }
        server.reset();
    }

    void finish(const std::string& id, PlayResult result){
        auto iter = waiting.find(id);
        if (iter == waiting.end()){
            return;
        }
        std::function<void(PlayResult result)> done = std::move(iter->second);
        waiting.erase(iter);
        alone.erase(id);
        done(std::move(result));
    }
};


McpSession::McpSession(Setup setup)
    : m_shared(std::make_shared<Shared>())
{
    m_shared->setup = std::move(setup);
}

McpSession::~McpSession(){
    //  The server goes where it lives: in the thread of the interface.
    const std::shared_ptr<Shared> shared = m_shared;
    post([shared]{
        shared->close();
    });
}

std::string McpSession::start(CancellableScope& scope){
    const std::shared_ptr<Shared> shared = m_shared;
    if (!post([shared]{ shared->open(); })){
        return "The program has no interface: nothing can listen.";
    }
    while (true){
        {
            LockGuard<Mutex> lg(m_shared->lock);
            if (m_shared->started){
                return m_shared->start_error;
            }
        }
        scope.wait_for(LOOK_EVERY);
    }
}

int McpSession::port() const{
    LockGuard<Mutex> lg(m_shared->lock);
    return m_shared->port;
}

bool McpSession::wait(CancellableScope& scope, std::chrono::milliseconds timeout, PlayCall& call){
    const std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now() + timeout;
    while (true){
        //  A program that was stopped runs nothing more, whatever is waiting.
        scope.throw_if_cancelled();
        {
            LockGuard<Mutex> lg(m_shared->lock);
            if (!m_shared->queue.empty()){
                call = std::move(m_shared->queue.front());
                m_shared->queue.pop_front();
                return true;
            }
        }
        if (std::chrono::steady_clock::now() >= until){
            return false;
        }
        scope.wait_for(LOOK_EVERY);
    }
}

void McpSession::finish(const PlayCall& call, PlayResult result){
    const std::shared_ptr<Shared> shared = m_shared;
    const std::string id = call.id;
    post([shared, id, result]{
        shared->finish(id, result);
    });
}

uint64_t McpSession::clients() const{
    LockGuard<Mutex> lg(m_shared->lock);
    return m_shared->clients;
}

uint64_t McpSession::calls() const{
    LockGuard<Mutex> lg(m_shared->lock);
    return m_shared->calls;
}

uint64_t McpSession::given_up() const{
    LockGuard<Mutex> lg(m_shared->lock);
    return m_shared->given_up;
}



}
}
}
