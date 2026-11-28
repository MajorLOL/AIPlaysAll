/*  ClaudeGG More Checkups
 *
 *  Part of ClaudeGG, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <mutex>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/MgbaLink/MgbaLink_Connection.h"
#include "Controllers/MgbaLink/MgbaLink_SharedLink.h"
#include "ClaudeGG_Language.h"
#include "ClaudeGG_MoreCheckups.h"

namespace PokemonAutomation{
namespace ClaudeGG{


namespace{

const char* const MGBA_ID = "mgba";
const char* const MGBA_NAME = "mGBA (the emulator)";
const char* const MGBA_HOST = "127.0.0.1";
const uint16_t MGBA_PORT = 47801;

CheckResult made(CheckState state, const char* detail, const QStringList& args = {}, const char* fix = nullptr){
    CheckResult check;
    check.id = QString::fromLatin1(MGBA_ID);
    check.name = QString::fromUtf8(MGBA_NAME);
    check.name_shown = tr_ui(MGBA_NAME);
    check.state = state;
    check.detail = QString::fromUtf8(detail);
    check.detail_shown = tr_ui(detail);
    for (const QString& arg : args){
        check.detail = check.detail.arg(arg);
        check.detail_shown = check.detail_shown.arg(arg);
    }
    if (fix != nullptr){
        check.fix = QString::fromUtf8(fix);
        check.fix_shown = tr_ui(fix);
    }
    return check;
}

CheckResult check_mgba(const CheckupInputs&){
    const bool listed = MgbaLink::lab_opt_in();
    std::string game;
    std::string bridge;
    std::string error;
    if (listed){
        try{
            MgbaLink::Connection connection(
                global_logger_tagged(), GlobalThreadPools::unlimited_normal(),
                MGBA_HOST, MGBA_PORT, std::chrono::milliseconds(2000)
            );
            const MgbaLink::HelloReply hello = connection.open();
            game = hello.game_code;
            bridge = hello.bridge_version;
            connection.close();
        }catch (ConnectionException& e){
            error = e.message();
            if (error.empty()){
                error = "no answer";
            }
        }
    }
    return mgba_check_result(mgba_found(listed, error), game, bridge, error);
}

}


MgbaFound mgba_found(bool listed, const std::string& error){
    if (!listed){
        return MgbaFound::OFF;
    }
    if (error.empty()){
        return MgbaFound::ANSWERED;
    }
    if (error.find("busy") != std::string::npos){
        return MgbaFound::BUSY;
    }
    if (error.find("HELLO") != std::string::npos || error.find("version") != std::string::npos){
        return MgbaFound::WRONG;
    }
    return MgbaFound::NOT_RUNNING;
}

CheckResult mgba_check_result(MgbaFound found, const std::string& game, const std::string& bridge, const std::string& error){
    switch (found){
    case MgbaFound::OFF:
        return made(CheckState::SKIPPED, "Turned off in this build (PA_MGBA_LINK=0).");
    case MgbaFound::NOT_RUNNING:
        return made(CheckState::SKIPPED,
            "mGBA is not open, or bridge.lua is not loaded in it. Only needed to play on the emulator.", {},
            "To play on the emulator: open the game in mGBA 0.10 or newer, Tools, Scripting, File, Load script: bridge.lua from the folder mGBA next to ClaudeGG.exe."
        );
    case MgbaFound::BUSY:
        return made(CheckState::OK, "The bridge in mGBA is open and a program is connected to it.");
    case MgbaFound::ANSWERED:
        return made(CheckState::OK, "The bridge in mGBA answered: game %1, %2.",
            {QString::fromStdString(game.empty() ? "?" : game), QString::fromStdString(bridge.empty() ? "?" : bridge)}
        );
    case MgbaFound::WRONG:
        break;
    }
    return made(CheckState::FAILED, "Something answers on 127.0.0.1:47801, but not the bridge of this build: %1",
        {QString::fromStdString(error)},
        "Load the bridge.lua that came with this build (the folder mGBA next to ClaudeGG.exe), or close the program that uses port 47801."
    );
}


void add_more_checkups(){
    static std::once_flag once;
    std::call_once(once, []{
        add_checkup(check_mgba);
    });
}


int more_checkup_tests(std::string& report){
    int failed = 0;
    auto expect = [&](bool ok, const std::string& what){
        if (!ok){
            failed++;
            report += (report.empty() ? "" : "\n") + what;
        }
    };
    expect(mgba_found(false, "") == MgbaFound::OFF, "not listed: off");
    expect(mgba_found(true, "") == MgbaFound::ANSWERED, "no error: answered");
    expect(mgba_found(true, "MgbaLink: HELLO -> ERR busy") == MgbaFound::BUSY, "ERR busy: busy");
    expect(mgba_found(true, "MgbaLink: Unable to connect to 127.0.0.1:47801: refused.") == MgbaFound::NOT_RUNNING, "refused: not running");
    expect(mgba_found(true, "MgbaLink: Unexpected HELLO reply: OK 2") == MgbaFound::WRONG, "another HELLO: wrong");

    expect(mgba_check_result(MgbaFound::OFF, "", "", "").state == CheckState::SKIPPED, "off: skipped");
    expect(mgba_check_result(MgbaFound::NOT_RUNNING, "", "", "x").state == CheckState::SKIPPED, "not running: skipped, it is not needed");
    expect(mgba_check_result(MgbaFound::BUSY, "", "", "busy").state == CheckState::OK, "busy: ok");
    const CheckResult answered = mgba_check_result(MgbaFound::ANSWERED, "BPRE", "bridge-0.1", "");
    expect(answered.state == CheckState::OK, "answered: ok");
    expect(answered.detail.contains("BPRE") && answered.detail.contains("bridge-0.1"), "answered: the game and the bridge in the detail");
    expect(answered.id == "mgba" && !answered.name.isEmpty(), "answered: id and name");
    const CheckResult wrong = mgba_check_result(MgbaFound::WRONG, "", "", "HELLO -> OK 2");
    expect(wrong.state == CheckState::FAILED && !wrong.fix.isEmpty(), "wrong: failed, with what to do");
    return failed;
}


namespace{
class Test_MoreCheckups : public UnitTest{
public:
    Test_MoreCheckups()
        : UnitTest("ClaudeGG::Checkup - the check of mGBA")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string report;
        if (more_checkup_tests(report) == 0){
            return true;
        }
        return report;
    }
};
}

void add_tests_MoreCheckups(UnitTestDatabase& database){
    database.add<Test_MoreCheckups>();
}


}
}
