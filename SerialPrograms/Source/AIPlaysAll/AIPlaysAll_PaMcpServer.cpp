/*  AIPlaysAll: Pokemon Automation's MCP server, on and off in the settings
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <memory>
#include <string>
#include <QCoreApplication>
#include <QMetaObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Options/ConfigOption.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "Integrations/McpServer/McpServerHost.h"
#include "AIPlaysAll_InstancePaths.h"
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


}
}
