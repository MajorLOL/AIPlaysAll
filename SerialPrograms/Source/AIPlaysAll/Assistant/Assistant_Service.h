/*  AIPlaysAll Assistant: Service
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Claude in the program: the one place that holds the keys, the settings,
 *  the connection to the Claude API and to GitHub, the tools and the chat's
 *  conversation. The panel shows it; the program that lets Claude play uses
 *  its connection.
 *
 *  It knows nothing of the rest of the program: the main window hands it
 *  what the tools may look at (the programs, the one that is open, the
 *  log), and where the settings are kept.
 *
 *  Everything here lives in the thread of the interface.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Assistant_Service_H
#define PokemonAutomation_AIPlaysAll_Assistant_Service_H

#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include "Assistant_Agent.h"
#include "Assistant_Budget.h"
#include "Assistant_Claude.h"
#include "Assistant_GitHub.h"
#include "Assistant_Http.h"
#include "Assistant_Settings.h"
#include "Assistant_Tools.h"
#include "Assistant_Watch.h"
#include "Assistant_Workspace.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Assistant{


struct ProgramInfo{
    QString game;
    QString section;
    QString name;
    QString description;
};

struct OpenProgramInfo{
    //  Nothing is open: the page with the games.
    bool open = false;
    QString game;
    QString name;
    QString description;
    bool running = false;
    //  Its options as it saves them (JSON). Empty for a page without
    //  options to show.
    QString settings;
};

//  What a look at the game gave: a picture (a JPEG) and a line on what it
//  shows, or the reason there is none.
struct GameLook{
    QByteArray image;
    QString note;
    QString error;
};

//  What the main window hands over.
struct AppHooks{
    QString name;               //  The program's name.
    QString build;              //  Its build.
    QString upstream;           //  What it is built on, with the version.
    QString settings_folder;    //  With a slash at the end.
    //  Where the program's source is, unless the user sets another place.
    Repository repository;

    std::function<std::vector<ProgramInfo>()> programs;
    std::function<OpenProgramInfo()> open_program;
    //  The last lines of the log, oldest first.
    std::function<QStringList(int lines)> recent_log;
    //  A picture of what a console of the open program shows now: "area" is
    //  a name of find_look_area() (Assistant_Play.h), "console" counts from
    //  1. Null: this program cannot be asked to look.
    std::function<GameLook(const QString& area, int console)> look_at_game;
};


class Service{
public:
    //  "transport": the network, unless a test hands in another one.
    explicit Service(AppHooks hooks, std::unique_ptr<HttpTransport> transport = nullptr);
    ~Service();
    Service(const Service&) = delete;
    void operator=(const Service&) = delete;

    //  The one of the running program. Null before the main window made it
    //  and after it is gone.
    static Service* instance();

    const AppHooks& hooks() const{ return m_hooks; }
    SecretStore& secrets(){ return *m_secrets; }
    Settings& settings(){ return m_settings; }
    void save_settings();

    ClaudeClient& claude(){ return *m_claude; }
    GitHubClient& github(){ return *m_github; }
    Workspace& workspace(){ return *m_workspace; }
    Agent& agent(){ return *m_agent; }
    const ToolSet& tools() const{ return m_tools; }

    //  There is something to talk to: a Claude API key, or a local model
    //  that is switched on and set up.
    bool has_api_key() const{ return uses_local_model() || m_secrets->has(Secret::CLAUDE_API_KEY); }

    //  A local model is switched on and set up (an address and a model):
    //  everything goes to it instead of Claude (Assistant_Claude.h).
    //  (It can also be at an address on the internet: see LocalModel.)
    bool uses_local_model() const;
    //  It as the client uses it.
    LocalModel local_model() const;
    //  The models of the local model's server, once refresh_models() asked
    //  it (their names).
    const std::vector<ModelChoice>& local_models() const{ return m_local_models; }
    //  Tries the local model as the settings have it: whether its server
    //  answers and has the model, whether the model calls a tool, and
    //  whether it sees a picture. "report": a few lines for the user; "ok":
    //  it can do all AIPlaysAll asks of it. A few short requests; a big model
    //  may take a minute.
    void test_local_model(std::function<void(const QString& report, bool ok)> done);

    //  What Claude cost per day, kept across runs; the limits of the
    //  settings hold for every request of the program (Assistant_Budget.h).
    const SpendLedger& spending() const{ return *m_ledger; }
    //  Claude looks at a running program now and then (Assistant_Watch.h),
    //  as often as the settings say: call after they changed.
    void apply_watch_settings();
    //  What Claude's watch has to tell: a line for the user, and whether it
    //  is a problem.
    std::function<void(const QString& line, bool problem)> on_watch;

    //  The repository the tools work on.
    Repository repository() const;

    //  The chat: a turn with what the user wrote, and a new conversation.
    void ask(const QString& text);
    void new_conversation();
    //  One line on where the user is in the program, put in front of each
    //  message for Claude.
    QString context_line() const;

    //  The models to choose from: the known ones, or the API's own list
    //  once refresh_models() got it. An empty error: it worked (also the
    //  test of the key). With a local model, refresh_models() asks its
    //  server instead, for local_models().
    const std::vector<ModelChoice>& models() const{ return m_models; }
    void refresh_models(std::function<void(const QString& error)> done);

    //  For what uses this service's connection from outside (a program in
    //  which Claude plays, Assistant_Play.h): "close" is called when the
    //  service ends, before anything of it is gone.
    void at_end(const void* owner, std::function<void()> close);
    void forget_end(const void* owner);

    //  A commit was made: for the panel, which shows it with its buttons.
    std::function<void(const CommitInfo& info)> on_commit;
    //  The user wants to see the changes of the conversation.
    std::function<void()> on_show_changes;

private:
    //  Tells the rest of the program where the AI is (Assistant_Place.h).
    void tell_place() const;

private:
    AppHooks m_hooks;
    std::unique_ptr<HttpTransport> m_transport;
    std::unique_ptr<SecretStore> m_secrets;
    Settings m_settings;
    std::unique_ptr<SpendLedger> m_ledger;
    std::unique_ptr<ClaudeClient> m_claude;
    std::unique_ptr<GitHubClient> m_github;
    std::unique_ptr<Workspace> m_workspace;
    ToolSet m_tools;
    std::unique_ptr<Agent> m_agent;
    std::vector<ModelChoice> m_models;
    std::vector<ModelChoice> m_local_models;
    //  After the client: it goes first.
    std::unique_ptr<Watcher> m_watcher;
    std::map<const void*, std::function<void()>> m_at_end;
    std::shared_ptr<bool> m_alive;
};


//  The instructions of the chat.
QString chat_instructions(const AppHooks& hooks, const Repository& repository);

//  The tools of the chat.
void add_chat_tools(ToolSet& tools, Service& service);



}
}
}
#endif
