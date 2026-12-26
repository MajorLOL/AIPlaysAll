/*  AIPlaysAll More Checkups
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <mutex>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/MgbaLink/MgbaLink_Connection.h"
#include "Controllers/MgbaLink/MgbaLink_SharedLink.h"
#include "ClaudePlays/ClaudePlays_Measure.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll_MgbaCore.h"
#include "AIPlaysAll_RunHealth.h"
#include "AIPlaysAll_MoreCheckups.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

const char* const MGBA_ID = "mgba";
const char* const MGBA_NAME = "mGBA (the emulator)";
const char* const MGBA_HOST = "127.0.0.1";
const uint16_t MGBA_PORT = 47801;

const char* const STEADY_ID = "steadiness";
const char* const STEADY_NAME = "Strict reaction-time test";

CheckResult made_as(
    const char* id, const char* name,
    CheckState state, const char* detail, const QStringList& args = {}, const char* fix = nullptr
){
    CheckResult check;
    check.id = QString::fromLatin1(id);
    check.name = QString::fromUtf8(name);
    check.name_shown = tr_ui(name);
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
CheckResult made(CheckState state, const char* detail, const QStringList& args = {}, const char* fix = nullptr){
    return made_as(MGBA_ID, MGBA_NAME, state, detail, args, fix);
}

CheckResult check_steadiness(const CheckupInputs& inputs){
    QFile file(inputs.settings_folder + QString::fromLatin1(ClaudePlays::STEADINESS_FILE));
    QJsonObject saved;
    if (file.open(QIODevice::ReadOnly)){
        saved = QJsonDocument::fromJson(file.readAll()).object();
    }
    return steadiness_check_result(saved);
}

//  The check asks mGBA's bridge whether it is there, on any console: mGBA not open is
//  the usual answer, and the check says so itself. The connection would log that as a
//  red ConnectionException, which looked like a fault (on the phone, say): it gets a
//  logger of its own that keeps quiet.
class QuietLogger : public Logger{
public:
    using Logger::log;
    virtual void log(const std::string& msg, Color color, LogLevel level) override{
        (void)msg;
        (void)color;
        (void)level;
    }
};

CheckResult check_mgba(const CheckupInputs&){
    const bool listed = MgbaLink::lab_opt_in();
    if (listed){
        //  mGBA built into the program: no bridge to ask.
        std::shared_ptr<MgbaBuiltIn> builtin = running_builtin_mgba();
        if (builtin){
            return made(CheckState::OK, "The built-in mGBA runs %1 (libmgba %2).", {
                QString::fromStdString(builtin->game_code()),
                QString::fromStdString(MgbaCore::library_version()),
            });
        }
    }
    std::string game;
    std::string bridge;
    std::string error;
    if (listed){
        try{
            QuietLogger quiet;
            MgbaLink::Connection connection(
                quiet, GlobalThreadPools::unlimited_normal(),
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
            "To play on the emulator: open the game in mGBA 0.10 or newer, Tools, Scripting, File, Load script: bridge.lua from the folder mGBA next to AIPlaysAll.exe."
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
        "Load the bridge.lua that came with this build (the folder mGBA next to AIPlaysAll.exe), or close the program that uses port 47801."
    );
}


CheckResult steadiness_check_result(const QJsonObject& saved){
    QStringList lines;
    QStringList failed;
    bool from_the_end = false;
    for (auto iter = saved.begin(); iter != saved.end(); ++iter){
        const QJsonObject entry = iter.value().toObject();
        const int presses = entry.value("presses").toInt(0);
        if (presses <= 0){
            continue;
        }
        if (!reaction_from_press(entry)){
            from_the_end = true;
            continue;
        }
        const bool passed = entry.value("passed").toBool(false);
        QString line = QString("%1: %2 of %3 seen, median %4 ms, p99 %5 ms")
            .arg(iter.key())
            .arg(presses - entry.value("missed").toInt(0))
            .arg(presses)
            .arg(entry.value("median_ms").toInt(0))
            .arg(entry.value("p99_ms").toInt(0));
        const QString date = entry.value("date").toString();
        if (!date.isEmpty()){
            line += " (" + date + ")";
        }
        lines += line;
        if (!passed){
            failed += iter.key();
        }
    }
    if (lines.isEmpty()){
        return made_as(STEADY_ID, STEADY_NAME, CheckState::SKIPPED,
            from_the_end
                ? "Only run with an older version, which counted from the end of a press. Those times say too little and are left out."
                : "Not run yet on any console.",
            {},
            "Start AI Plays once with \"Test the reaction time strictly\" on, with a menu on the screen."
        );
    }
    if (!failed.isEmpty()){
        CheckResult check = made_as(STEADY_ID, STEADY_NAME, CheckState::WARNING,
            "Missed a press, or the picture came at uneven times, on: %1. The last results: %2.", {failed.join(", "), lines.join("; ")},
            "Give the capture card 60 frames a second, use a wired board, put Remote Play on a cable, then test again."
        );
        return check;
    }
    return made_as(STEADY_ID, STEADY_NAME, CheckState::OK,
        "Every press arrived and the picture came at even times. The last results: %1.", {lines.join("; ")}
    );
}


void add_more_checkups(){
    static std::once_flag once;
    std::call_once(once, []{
        add_checkup(check_mgba);
        add_checkup(check_steadiness);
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

    expect(steadiness_check_result(QJsonObject()).state == CheckState::SKIPPED, "steadiness, nothing kept: skipped");
    QJsonObject good{
        {"passed", true}, {"presses", 100}, {"missed", 0}, {"median_ms", 80}, {"p99_ms", 110}, {"date", "2026-12-24"},
        {REACTION_COUNTS_FROM, REACTION_FROM_PRESS},
    };
    QJsonObject bad{
        {"passed", false}, {"presses", 100}, {"missed", 2}, {"median_ms", 80}, {"p99_ms", 200},
        {REACTION_COUNTS_FROM, REACTION_FROM_PRESS},
    };
    const CheckResult ok = steadiness_check_result(QJsonObject{{"SW1", good}});
    expect(ok.state == CheckState::OK && ok.detail.contains("SW1: 100 of 100 seen, median 80 ms, p99 110 ms"), "steadiness, passed: ok, with the numbers");
    //  A wired and a wireless board on one console: both are told.
    const CheckResult both = steadiness_check_result(QJsonObject{{"switch wired", good}, {"switch wireless", good}});
    expect(both.detail.contains("switch wired: 100") && both.detail.contains("switch wireless: 100"), "steadiness, two boards: both told");
    //  Counted from the end of the press, as before 24 December 2026.
    QJsonObject from_the_end = bad;
    from_the_end.remove(REACTION_COUNTS_FROM);
    const CheckResult old = steadiness_check_result(QJsonObject{{"PS4", from_the_end}});
    expect(old.state == CheckState::SKIPPED && old.detail.contains("older version"), "steadiness, only old results: skipped, and it says why");
    expect(
        steadiness_check_result(QJsonObject{{"SW1", good}, {"PS4", from_the_end}}).state == CheckState::OK,
        "steadiness, an old result does not count"
    );
    const CheckResult warn = steadiness_check_result(QJsonObject{{"SW1", good}, {"PS4", bad}});
    expect(warn.state == CheckState::WARNING && warn.detail.contains("PS4") && !warn.fix.isEmpty(), "steadiness, one failed: a warning naming it");
    expect(warn.detail.contains("98 of 100"), "steadiness, the missed presses counted");
    return failed;
}


namespace{
class Test_MoreCheckups : public UnitTest{
public:
    Test_MoreCheckups()
        : UnitTest("AIPlaysAll::Checkup - the checks of mGBA and of the strict reaction-time test")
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
