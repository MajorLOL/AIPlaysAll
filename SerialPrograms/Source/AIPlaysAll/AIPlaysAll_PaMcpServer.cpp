/*  AIPlaysAll: Pokemon Automation's MCP server, on and off in the settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <memory>
#include <string>
#include <QCoreApplication>
#include <QMetaObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "Integrations/McpServer/McpServerHost.h"
#include "Tests/TestUtils.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_PartCounts.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_PaMcpServer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


uint16_t pa_mcp_port_of_installation(uint16_t setting, const std::string& installation){
    if (setting != Integration::MCP_SERVER_DEFAULT_PORT){
        return setting;
    }
    unsigned long number = 0;
    try{
        size_t used = 0;
        number = std::stoul(installation, &used);
        if (used != installation.size()){
            return setting;
        }
    }catch (...){
        return setting;
    }
    if (number <= 1 || number > 1000){
        return setting;
    }
    return (uint16_t)(setting + number - 1);
}


namespace{

class PaMcpSwitch final : public ConfigOption::Listener{
public:
    PaMcpSwitch(bool command_line_on, std::optional<uint16_t> command_line_port)
        : m_command_line_port(command_line_port)
    {
        GlobalSettings& settings = GlobalSettings::instance();
        //  "--mcp" turns the option on for this start only: the file keeps
        //  what the user chose, as Pokemon Automation's checkbox does.
        apply(command_line_on || settings.MCP_SERVER);
        settings.MCP_SERVER.add_listener(*this);
        settings.MCP_PORT.add_listener(*this);
    }
    ~PaMcpSwitch(){
        GlobalSettings& settings = GlobalSettings::instance();
        settings.MCP_PORT.remove_listener(*this);
        settings.MCP_SERVER.remove_listener(*this);
        m_closed = true;
        Integration::shut_down_global_mcp_server();
        m_port = 0;
    }

private:
    virtual void on_config_value_changed(void*) override{
        //  The server is started and stopped in the thread of the interface.
        QMetaObject::invokeMethod(QCoreApplication::instance(), [this]{
            if (!m_closed){
                apply(GlobalSettings::instance().MCP_SERVER);
            }
        }, Qt::QueuedConnection);
    }

    uint16_t wanted_port() const{
        if (m_command_line_port){
            return *m_command_line_port;
        }
        return pa_mcp_port_of_installation(GlobalSettings::instance().MCP_PORT, current_instance());
    }

    void apply(bool on){
        Logger& logger = global_logger_tagged();
        if (!on){
            //  Off: no server at all, so it holds no socket, thread or memory.
            if (m_port != 0){
                Integration::shut_down_global_mcp_server();
                m_port = 0;
            }
            return;
        }
        const uint16_t port = wanted_port();
        if (m_port == port && Integration::global_mcp_server().is_running()){
            return;
        }
        //  The port of a server is fixed when it is made: another port is a
        //  new server (the old one stops first).
        Integration::shut_down_global_mcp_server();
        Integration::set_up_global_mcp_server(port);
        m_port = port;
        Integration::McpServerHost& server = Integration::global_mcp_server();
        const std::string error = server.start();
        if (!error.empty()){
            //  Already in the log in red. Off again, so the setting says what is so.
            logger.log("MCP server: turned off again. Another port in the settings, or close what uses it.", COLOR_ORANGE);
            if (GlobalSettings::instance().MCP_SERVER){
                GlobalSettings::instance().MCP_SERVER = false;
            }
            return;
        }
        logger.log(
            "MCP server: an AI agent on this computer connects with: claude mcp add --transport http pokemon-automation " +
            server.url(),
            COLOR_BLUE
        );
    }

private:
    const std::optional<uint16_t> m_command_line_port;
    uint16_t m_port = 0;
    bool m_closed = false;
};

std::unique_ptr<PaMcpSwitch>& pa_mcp_switch(){
    static std::unique_ptr<PaMcpSwitch> instance;
    return instance;
}

}


void start_pa_mcp_server(bool command_line_on, std::optional<uint16_t> command_line_port){
    if (pa_mcp_switch() == nullptr){
        pa_mcp_switch() = std::make_unique<PaMcpSwitch>(command_line_on, command_line_port);
    }
}
void stop_pa_mcp_server(){
    pa_mcp_switch().reset();
}


std::string pa_mcp_run_text(
    const ProgramRun& run, const StoryProgress& story,
    const RunResets& resets, const PartCounts::RunParts& parts, int64_t now
){
    std::string lines;
    //  What was told last can be of an earlier run, of another program.
    if (story.started_when > 0 && story.started_when >= run.started_when){
        StoryProgress told = story;
        told.running = true;    //  Also where a run ended.
        lines += story_progress_text(told, now);
    }
    if (resets.known && resets.resets > 0 && (resets.running || run.title.ends_with(": " + resets.program))){
        lines += "Resets back to the last save: " + std::to_string(resets.resets) + "\n";
    }
    if (parts.known && parts.program == run.title){
        const std::string failed = PartCounts::short_list(parts.parts);
        if (!failed.empty()){
            lines += failed + "\n";
        }
    }
    if (lines.empty()){
        return "";
    }

    std::string text = std::string("\n") + (run.running ? "This" : "The last") + " run of " + run.title + ":\n";
    for (size_t start = 0; start < lines.size();){
        const size_t end = lines.find('\n', start);
        text += "- " + lines.substr(start, end - start) + "\n";
        start = end + 1;
    }
    return text;
}
std::string pa_mcp_run_text(){
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    return scrub_private_text(QString::fromStdString(
        pa_mcp_run_text(program_run(), last_story_progress(), run_resets(), PartCounts::run_parts(), now)
    )).toStdString();
}


class Test_PaMcpRunText : public UnitTest{
public:
    Test_PaMcpRunText()
        : UnitTest("AIPlaysAll::PaMcpServer - what get_status says about a run")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ProgramRun run;
        StoryProgress story;
        RunResets resets;
        PartCounts::RunParts parts;
        TEST_RESULT_COMPONENT_EQUAL_STR(pa_mcp_run_text(run, story, resets, parts, 0), "", "nothing ran");

        run.running = true;
        run.title = "Pokemon FRLG: Auto Story";
        run.started_when = 1'000'000;
        parts.known = true;
        parts.running = true;
        parts.program = run.title;
        TEST_RESULT_COMPONENT_EQUAL_STR(pa_mcp_run_text(run, story, resets, parts, 1'000'000), "", "nothing to say");

        story.running = true;
        story.game = "Pokemon FireRed: Auto Story";
        story.chapter = 2;
        story.part = "Defeat Misty (Cascade Badge)";
        story.step = 3;
        story.step_count = 7;
        story.badges = {"Boulder", "Cascade"};
        story.badges_had = {true, false};
        story.started_when = 1'000'100;
        resets.known = true;
        resets.running = true;
        resets.program = "Auto Story";
        resets.resets = 4;
        PartCounts::Part part;
        part.name = "Trainer battle";
        part.worked = 5;
        part.failed = 2;
        parts.parts.emplace_back(part);
        const std::string rest =
            " run of Pokemon FRLG: Auto Story:\n"
            "- Pokemon FireRed: Auto Story\n"
            "- Chapter 2: Defeat Misty (Cascade Badge) (step 3 of 7)\n"
            "- Badges 1/2: Boulder\n"
            "- Not saved yet in this run\n"
            "- Resets back to the last save: 4\n"
            "- " + PartCounts::short_list(parts.parts) + "\n";
        TEST_RESULT_COMPONENT_EQUAL_STR(pa_mcp_run_text(run, story, resets, parts, 1'060'000), "\nThis" + rest, "a story");

        //  It ended: still where it was.
        run.running = false;
        story.running = false;
        resets.running = false;
        parts.running = false;
        TEST_RESULT_COMPONENT_EQUAL_STR(pa_mcp_run_text(run, story, resets, parts, 1'060'000), "\nThe last" + rest, "after its end");

        //  Another program: nothing of the one before.
        run.running = true;
        run.title = "Pokemon LA: Shiny Hunt";
        run.started_when = 2'000'000;
        parts = PartCounts::RunParts{true, true, run.title, {}};
        TEST_RESULT_COMPONENT_EQUAL_STR(pa_mcp_run_text(run, story, resets, parts, 2'060'000), "", "another program");
        return true;
    }
};

void add_tests_PaMcpServer(UnitTestDatabase& database){
    database.add<Test_PaMcpRunText>();
}


}
}
