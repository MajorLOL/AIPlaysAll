/*  AIPlaysAll Checkup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <QApplication>
#include <QCameraDevice>
#include <QClipboard>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSerialPortInfo>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/ResourceDownload/ResourceDownloadHelpers.h"
#include "CommonFramework/VideoPipeline/Backends/CameraWidgetQt6_QQuickWidget.h"
#include "CommonFramework/VideoPipeline/Backends/MediaServicesQt6.h"
#include "Assistant/Assistant_Claude.h"
#include "Assistant/Assistant_Http.h"
#include "Assistant/Assistant_Service.h"
#include "Assistant/Assistant_Settings.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeRoutines.h"
#include "VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudeRules.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_GameNames.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "AIPlaysAll_Brownout.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_CardColors.h"
#include "AIPlaysAll_ConsoleGuide.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_HardwareOverview.h"
#include "AIPlaysAll_RunHealth.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_ImageShrink.h"
#include "AIPlaysAll_SteadyFile.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_PokemonGoModels.h"
#include "AIPlaysAll_PokemonGoText.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_Testers.h"
#include "AIPlaysAll_Twitch.h"
#include "AIPlaysAll_Update.h"
#include "AIPlaysAll_UpdateDialog.h"
#include "AIPlaysAll_WaitTimes.h"
#include "AIPlaysAll_Checkup.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const SELF_TEST_OPTION = "--self-test";

namespace{

//  The files of Claude's panel (as Assistant_Service.cpp names them).
const char* const ASSISTANT_KEYS_FILE = "AIPlaysAll-Assistant-Keys.json";
const char* const ASSISTANT_SETTINGS_FILE = "AIPlaysAll-Assistant.json";

//  How long a check that asks the network or the phone may take.
const int NETWORK_LIMIT_MS = 20000;
const int AGENT_LIMIT_MS = 5000;

//  A measured delay from a press to the picture above this is worth a look.
//  (A guess from LATENCY.md: the card 1 to 3 frames, the game 3 to 8 frames,
//  so about 50 to 200 ms on a capture card.)
const int SLOW_DELAY_MS = 250;


//  A text in English (for the report) and in the language of the program
//  (for the window), with its %1, %2, ... filled in.
struct Said{
    QString en;
    QString shown;
};
Said say(const char* text, const QStringList& args = QStringList()){
    Said said{QString::fromUtf8(text), tr_ui(text)};
    for (const QString& arg : args){
        said.en = said.en.arg(arg);
        said.shown = said.shown.arg(arg);
    }
    return said;
}
//  As it is, in both (a name, an error of the system).
Said plain(const QString& text){
    return Said{text, text};
}
Said joined(const Said& a, const Said& b){
    if (a.en.isEmpty()){
        return b;
    }
    if (b.en.isEmpty()){
        return a;
    }
    return Said{a.en + " " + b.en, a.shown + " " + b.shown};
}

//  The home folder as "~": the name of the user's account does not go into a
//  report that is handed to Claude.
QString private_paths(QString text){
    const QString home = QDir::homePath();
    if (home.size() > 3){
        text.replace(home, "~", Qt::CaseInsensitive);
        text.replace(QDir::toNativeSeparators(home), "~", Qt::CaseInsensitive);
    }
    return text;
}

CheckResult result(const char* id, const char* name, CheckState state, const Said& detail, const Said& fix = Said()){
    CheckResult check;
    check.id = QString::fromLatin1(id);
    check.name = QString::fromUtf8(name);
    check.name_shown = tr_ui(name);
    check.state = state;
    check.detail = private_paths(detail.en);
    check.detail_shown = private_paths(detail.shown);
    check.fix = private_paths(fix.en);
    check.fix_shown = private_paths(fix.shown);
    return check;
}

//  Waits in an event loop of its own until "start" calls what it is given,
//  or "limit_ms" passed. True: it was called. (Whatever "start" sent must be
//  stopped by the caller when this returns false.)
bool wait_until(int limit_ms, const std::function<void(std::function<void()> finished)>& start){
    QEventLoop loop;
    std::shared_ptr<bool> finished = std::make_shared<bool>(false);
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QEventLoop* pointer = &loop;
    std::shared_ptr<bool> waiting = std::make_shared<bool>(true);
    start([finished, waiting, pointer]{
        *finished = true;
        if (*waiting){
            pointer->quit();
        }
    });
    if (!*finished){
        timer.start(limit_ms);
        loop.exec();
    }
    *waiting = false;
    return *finished;
}

bool writable(const QString& folder){
    if (folder.isEmpty() || !QDir().mkpath(folder)){
        return false;
    }
    QFile file(QDir(folder).filePath(".aiplaysall-self-test.tmp"));
    if (!file.open(QIODevice::WriteOnly)){
        return false;
    }
    const bool written = file.write("self-test\n") > 0;
    file.close();
    file.remove();
    return written;
}


//  "folder" is "parent", or lies in it: whole names of folders are compared
//  ("C:/Users/x/OneDrive - Work" does not lie in "C:/Users/x/OneDrive"),
//  without case, as Windows does.
bool lies_in(const QString& folder, const QString& parent){
    //  Not QDir::fromNativeSeparators(): that leaves "\\" alone outside Windows,
    //  where the tests run too.
    auto cleaned = [](QString path){
        path = QDir::cleanPath(path.trimmed().replace('\\', '/'));
        if (!path.isEmpty() && !path.endsWith('/')){
            path += '/';
        }
        return path;
    };
    const QString outer = cleaned(parent);
    return !outer.isEmpty() && cleaned(folder).startsWith(outer, Qt::CaseInsensitive);
}

//  Where the folders of OneDrive are, as Windows tells every program: the one
//  in use, the personal one and the one of work or school.
QStringList onedrive_folders(){
    QStringList folders;
    for (const char* variable : {"OneDrive", "OneDriveConsumer", "OneDriveCommercial"}){
        const QString folder = qEnvironmentVariable(variable);
        if (!folder.isEmpty() && !folders.contains(folder)){
            folders += folder;
        }
    }
    return folders;
}


//  --  The checks  -----------------------------------------------------------

CheckResult check_folders(const CheckupInputs& inputs){
    QStringList bad;
    if (!writable(inputs.settings_folder)){
        bad += inputs.settings_folder;
    }
    if (!writable(inputs.user_folder)){
        bad += inputs.user_folder;
    }
    if (!bad.isEmpty()){
        return result("folders", "Folders", CheckState::FAILED,
            say("These folders cannot be written: %1.", {bad.join(", ")}),
            say("Move the AIPlaysAll folder out of Program Files, to a folder outside OneDrive such as C:\\AIPlaysAll, or give your account the right to write in it.")
        );
    }
    //  It works there, until OneDrive takes a file at the wrong moment.
    for (const QString& folder : {inputs.program_folder, inputs.settings_folder}){
        for (const QString& onedrive : inputs.onedrive_folders){
            if (lies_in(folder, onedrive)){
                return result("folders", "Folders", CheckState::WARNING,
                    say("AIPlaysAll is in a folder of OneDrive (%1). It writes settings, logs and pictures there all the time, and OneDrive can lock or move them: settings get lost, and a long run can stop.", {folder}),
                    say("Close AIPlaysAll and move its whole folder to a place outside OneDrive, such as C:\\AIPlaysAll. Your settings are in that folder and move with it.")
                );
            }
        }
    }
    return result("folders", "Folders", CheckState::OK,
        say("The settings folder and the user folder can be written (%1).", {inputs.settings_folder})
    );
}

CheckResult check_resources(const CheckupInputs& inputs){
    if (!QDir(inputs.resource_folder).exists()){
        return result("resources", "Resources", CheckState::FAILED,
            say("The folder Resources is not there (%1).", {inputs.resource_folder}),
            say("Unpack the whole zip of the build again: the folder Resources belongs next to AIPlaysAll.exe.")
        );
    }
    const std::vector<DownloadedResourceMetadata>& list = expected_resource_download_list();
    if (list.empty()){
        return result("resources", "Resources", CheckState::FAILED,
            say("The list of the resources to download is empty or cannot be read: programs that need one stop with \"Invalid resource in descriptor\"."),
            say("Install the newest build. If it stays, run the self-test again and give the report to the AI Assistant.")
        );
    }
    int downloaded = 0;
    QStringList outdated;
    for (const DownloadedResourceMetadata& resource : list){
        try{
            const ResourceVersionInfo info = get_local_version_info(resource.resource_name);
            if (info.is_downloaded){
                downloaded++;
            }
            if (info.version_status == ResourceVersionStatus::OUTDATED){
                outdated += QString::fromStdString(resource.resource_name);
            }
        }catch (...){
            outdated += QString::fromStdString(resource.resource_name);
        }
    }
    const Said found = say("%1 resources are listed, %2 of them downloaded (the others are downloaded when a program needs them).",
        {QString::number(list.size()), QString::number(downloaded)}
    );
    if (!outdated.isEmpty()){
        return result("resources", "Resources", CheckState::WARNING,
            joined(found, say("Older than this build expects: %1.", {outdated.join(", ")})),
            say("Settings, Resource downloads: download these again.")
        );
    }
    return result("resources", "Resources", CheckState::OK, found);
}

CheckResult check_own_tests(){
    QStringList failed;
    //  "The log says what": the failed checks go to the program's log (and
    //  stderr). Before, they went to stderr only, which a window does not show.
    auto tell = [](const std::string& line){
        std::cerr << line << std::endl;
        global_logger_tagged().log("Self-test, own checks: " + line, COLOR_RED);
    };
    if (console_guide_self_test() != 0){
        failed += "the guide of the consoles";
    }
    {
        std::string report;
        if (ClaudePlays::console_traits_tests(report) != 0){
            failed += "the timing per console of AI Plays";
        }
    }
    if (!Twitch::twitch_test_failures().empty()){
        failed += "the rules of the Twitch chat";
    }
    {
        const std::string report = NintendoSwitch::PokemonFRLG::claude_rules_test_failures();
        if (!report.empty()){
            failed += "what the AI may not do in FireRed and LeafGreen";
            tell(report);
        }
    }
    {
        const std::string report = NintendoSwitch::PokemonFRLG::claude_routines_test_failures();
        if (!report.empty()){
            failed += "the AI's routines for HMs, Fly, elevators and boulders in FireRed and LeafGreen";
            tell(report);
        }
    }
    {
        //  The AutoStory in another language of the game: its words, the
        //  game's names of items and moves.
        const std::string report =
            NintendoSwitch::PokemonFRLG::story_words_test_failures() +
            NintendoSwitch::PokemonFRLG::game_names_test_failures();
        if (!report.empty()){
            failed += "the words of the FireRed and LeafGreen languages";
            tell(report);
        }
    }
    {
        QStringList report;
        if (checkup_tests(report) != 0){
            failed += "the self-test itself";
            //  "The log says what": which of its checks.
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        std::string report;
        if (wait_times_tests(report) != 0){
            failed += "the wait times";
            tell(report);
        }
    }
    {
        QStringList report;
        if (brownout_tests(report) != 0){
            failed += "the lines of a board with too little power";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (capture_card_tests(report) != 0){
            failed += "the list of the capture cards";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (card_color_tests(report) != 0){
            failed += "the color check of the capture card";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (hardware_overview_tests(report) != 0){
            failed += "the hardware overview";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (run_health_tests(report) != 0){
            failed += "the run health (memory, processor, frames)";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (testers_tests(report) != 0){
            failed += "the testers and the credits in About";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (usage_tests(report) != 0){
            failed += "where the processor goes (by part, by thread)";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (image_shrink_tests(report) != 0){
            failed += "the smaller picture for the screen";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        QStringList report;
        if (steady_file_tests(report) != 0){
            failed += "the small files that are written over";
            for (const QString& line : report){
                tell(line.toStdString());
            }
        }
    }
    {
        //  A card that sends 120 frames a second when opened at 60 (HD60 X):
        //  every other one is left out; at 60, or opened at 120, none.
        auto kept = [](qint64 step_us, size_t fps){
            qint64 last = -1;
            int count = 0;
            for (int c = 0; c < 120; c++){
                if (!CameraQt6_QQuickWidget::surplus_frame(last, c * step_us, fps)){
                    count++;
                }
            }
            return count;
        };
        if (kept(8333, 60) != 60 || kept(16667, 60) != 120 || kept(8333, 120) != 120 || kept(16667, 30) != 60){
            failed += "leaving out the frames a card sends above the chosen rate";
            tell("surplus_frame: kept " + std::to_string(kept(8333, 60)) + ", " + std::to_string(kept(16667, 60)) + ", " +
                std::to_string(kept(8333, 120)) + ", " + std::to_string(kept(16667, 30)));
        }
    }
    if (!failed.isEmpty()){
        return result("own_tests", "The program's own checks", CheckState::FAILED,
            say("These checks of the program failed: %1. The log says what.", {failed.join(", ")}),
            say("This is a fault of the build, not of your setup: give the report and the log to the AI Assistant.")
        );
    }
    return result("own_tests", "The program's own checks", CheckState::OK,
        say("The guide of the consoles, the timing per console, the rules of the Twitch chat and the self-test itself are in order.")
    );
}

CheckResult check_capture(CheckupInputs inputs){
    //  Asked here, in the thread of the checks: it waits until the system has
    //  listed them (at the start of the program that takes a moment). Each
    //  card with the formats it offers, which say how it will do.
    std::vector<std::vector<CaptureMode>> modes;
    QString missing;
    if (inputs.cameras.isEmpty()){
        for (const QCameraDevice& camera : GlobalMediaServices::instance().get_all_cameras_blocking()){
            inputs.cameras += camera.description();
            modes.push_back(capture_modes(camera));
        }
        missing = QString::fromStdString(missing_setup_card().name);
    }
    if (!missing.isEmpty()){
        //  (24 December 2026: "OK", while the HD60 X of FireRed was gone.)
        const Said gone = say("%1, the capture card of this installation, is not connected.", {missing});
        return result("capture", "Capture card", CheckState::WARNING,
            inputs.cameras.isEmpty() ? gone : joined(gone, say("Seen: %1.", {inputs.cameras.join(", ")})),
            say("Plug it into this computer. To use another one, click on the name of the card under the picture, on the page with the programs, and pick it.")
        );
    }
    if (inputs.cameras.isEmpty()){
        return result("capture", "Capture card", CheckState::WARNING,
            say("No capture card or camera is seen."),
            joined(
                say("Plug the capture card in (in a USB 3 port, if it has a blue plug) and close other programs that use it, such as OBS, then run the self-test again. The phone and Remote Play do not need one."),
                say("These cards need the maker's driver first: %1.", {cards_that_need_a_driver()})
            )
        );
    }
    Said detail = say("Seen: %1.", {inputs.cameras.join(", ")});
    bool slow = false;
    bool only_cameras = true;
    for (int c = 0; c < inputs.cameras.size(); c++){
        const CaptureAdvice advice = capture_advice(
            inputs.cameras[c],
            (size_t)c < modes.size() ? modes[(size_t)c] : std::vector<CaptureMode>()
        );
        detail = joined(detail, Said{advice.en, advice.shown});
        slow = slow || advice.slow;
        only_cameras = only_cameras && advice.not_a_card;
    }
    if (only_cameras){
        return result("capture", "Capture card", CheckState::WARNING, detail,
            say("Only a camera is seen, no capture card: plug the capture card in (in a USB 3 port, if it has a blue plug).")
        );
    }
    if (slow){
        return result("capture", "Capture card", CheckState::WARNING, detail,
            say("Give the capture card 60 frames a second: a USB 3 port, or a lower resolution under the video.")
        );
    }
    return result("capture", "Capture card", CheckState::OK,
        joined(detail, say("The picture and its frames a second are checked when a program opens the card (the bar under the video)."))
    );
}

CheckResult check_board(const CheckupInputs& inputs, const std::vector<MissingDriver>& no_driver = std::vector<MissingDriver>()){
    //  An ESP32 that restarted from too little power (a tip of Pokemon
    //  Automation's Discord: another USB port or cable).
    if (!inputs.brownout_time.isEmpty()){
        Said detail = inputs.brownout_not_connected_since
            ? say("At %1 the board restarted because it gets too little power from its USB port (the log says ESP_RST_BROWNOUT), and no board connected after that.", {inputs.brownout_time})
            : say("At %1 the board restarted because it gets too little power from its USB port (the log says ESP_RST_BROWNOUT). It connected again after that, but it can drop off again in the middle of a program.", {inputs.brownout_time});
        if (!inputs.ports.isEmpty()){
            detail = joined(detail, say("COM ports: %1.", {inputs.ports.join("; ")}));
        }
        return result("board", "Controller board",
            inputs.brownout_not_connected_since ? CheckState::FAILED : CheckState::WARNING,
            detail, say(BROWNOUT_FIX)
        );
    }
    //  A board without its driver has no COM port, but Windows does list it.
    if (!no_driver.empty()){
        Said detail = say("A board is plugged in, but Windows has no driver for it.");
        if (!inputs.ports.isEmpty()){
            detail = joined(detail, say("COM ports: %1.", {inputs.ports.join("; ")}));
        }
        Said fix;
        for (const MissingDriver& board : no_driver){
            fix = joined(fix, say("Its USB chip is a %1. Install the %2 driver, then unplug the board and plug it in again.", {board.chip, board.driver}));
            fix = joined(fix, plain(driver_url(board.driver)));
        }
        return result("board", "Controller board", CheckState::WARNING, detail, fix);
    }
    if (inputs.ports.isEmpty()){
        return result("board", "Controller board", CheckState::WARNING,
            say("No COM port is seen: no board for a console is plugged in, its USB cable only charges, or its driver is missing."),
            joined(
                say("Plug the board in with a USB cable that carries data (some only charge). Device Manager should then show a COM port. The phone and Remote Play do not need a board."),
                say("Still no COM port? Install the driver of its USB chip (CP210x or CH340): the setup has a button for each.")
            )
        );
    }
    bool board = false;
    bool ftdi = false;
    for (const QString& hint : inputs.port_hints){
        board = board || hint == "esp32" || hint == "pico";
        ftdi = ftdi || hint == "ftdi";
    }
    Said detail = say("COM ports: %1.", {inputs.ports.join("; ")});
    detail = joined(detail, say("No button is pressed here: a program does that when it connects to the board."));
    Said fix;
    if (ftdi){
        fix = say("A port has an FTDI chip: in Device Manager, the port, Port Settings, Advanced, set Latency Timer to 1 ms (Windows waits 16 ms otherwise).");
    }
    if (!board){
        return result("board", "Controller board", CheckState::WARNING,
            joined(detail, say("None of them is known as an ESP32 or a Pico (it can still be one, behind a USB-to-serial chip).")),
            fix.en.isEmpty() ? say("If the board is not among them: another cable or USB port, and the driver of its USB chip (CP210x or CH340).") : fix
        );
    }
    return result("board", "Controller board", CheckState::OK, detail, fix);
}

CheckResult check_timing(const CheckupInputs& inputs){
    QFile file(inputs.settings_folder + "ClaudePlays-Timing.json");
    QJsonObject saved;
    if (file.open(QIODevice::ReadOnly)){
        saved = QJsonDocument::fromJson(file.readAll()).object();
    }
    if (saved.isEmpty()){
        return result("timing", "Reaction time", CheckState::SKIPPED,
            say("Not measured yet on any console."),
            say("Start AI Plays once with \"Measure the timing first\" on, with a menu on the screen: the delay and the shortest press are then kept for that console.")
        );
    }
    QStringList lines;
    QStringList slow;
    for (auto iter = saved.begin(); iter != saved.end(); ++iter){
        const QJsonObject entry = iter.value().toObject();
        const int delay = entry.value("delay_ms").toInt(-1);
        const int shortest = entry.value("shortest_press_ms").toInt(-1);
        if (delay < 0){
            continue;
        }
        QString line = QString("%1: %2 ms").arg(iter.key()).arg(delay);
        if (shortest > 0){
            line += QString(", %1 ms").arg(shortest);
        }
        const QString date = entry.value("date").toString();
        if (!date.isEmpty()){
            line += " (" + date + ")";
        }
        lines += line;
        if (delay > SLOW_DELAY_MS){
            slow += iter.key();
        }
    }
    const Said detail = say("Measured from the end of a press to the picture, and the shortest press that arrived: %1.", {lines.join("; ")});
    if (!slow.isEmpty()){
        return result("timing", "Reaction time", CheckState::WARNING,
            joined(detail, say("Slower than %1 ms on: %2.", {QString::number(SLOW_DELAY_MS), slow.join(", ")})),
            say("Give the capture card 60 frames a second, use a wired board, put Remote Play on a cable, then measure again (AI Plays, \"Measure the timing first\").")
        );
    }
    return result("timing", "Reaction time", CheckState::OK, detail);
}

//  The wait times (AIPlaysAll_WaitTimes.h): what the last program measured
//  at its start, the advice for it, and the games that needed more time.
Said wait_advice(const QString& code, const QJsonObject& hardware){
    const QString fps = QString::number(hardware.value("fps").toDouble(), 'f', 0);
    const QString convert = QString::number(hardware.value("convert_ms").toDouble(), 'f', 0);
    const QString age = QString::number(hardware.value("age_ms").toDouble(), 'f', 0);
    const QString size = QString("%1x%2").arg(hardware.value("width").toInt()).arg(hardware.value("height").toInt());
    const QString busy = QString::number(hardware.value("cpu_busy").toDouble(), 'f', 0);
    if (code == "no_picture"){
        return say("No picture came from the capture card at the start of the program: choose it under the video.");
    }
    if (code == "above_1080p"){
        return say("The picture is %1: set the capture card to 1080p under the video. The programs read 1080p, a larger picture is only more work.", {size});
    }
    if (code == "fps_high"){
        return say("The capture card sends %1 frames a second and this computer needs %2 ms for each: set it to 1080p60 under the video (60 is enough for every console), that is half the work.", {fps, convert});
    }
    if (code == "low_fps"){
        return say("The capture card sends only %1 frames a second: put it in a USB 3 port (blue), or a lower resolution under the video.", {fps});
    }
    if (code == "slow_convert"){
        return say("This computer needs %1 ms to convert a picture: close the preview in OBS and other programs that use the card or the processor.", {convert});
    }
    if (code == "late_picture"){
        return say("The picture is %1 ms old when the program can use it: a capture card without passthrough delay, 60 frames a second, and fewer programs on the computer help.", {age});
    }
    if (code == "cpu_busy"){
        return say("The processor was %1% busy: close what is not needed (a browser with video, a game, OBS's preview).", {busy});
    }
    return plain(code);
}

CheckResult check_wait_times(const CheckupInputs& inputs){
    QFile file(inputs.settings_folder + "AIPlaysAll-WaitTimes.json");
    QJsonObject saved;
    if (file.open(QIODevice::ReadOnly)){
        saved = QJsonDocument::fromJson(file.readAll()).object();
    }
    const QJsonObject hardware = saved.value("hardware").toObject();
    if (hardware.isEmpty()){
        return result("wait_times", "Speed of the computer and the picture", CheckState::SKIPPED,
            say("Not measured yet: it is measured at the start of each program (Settings, \"Wait times\" on Automatic).")
        );
    }
    Said detail;
    if (hardware.value("picture").toBool()){
        detail = say("Last measured (%1): picture %2x%3 at %4 frames a second, %5 ms to get one, %6 ms old when used.", {
            hardware.value("date").toString(),
            QString::number(hardware.value("width").toInt()),
            QString::number(hardware.value("height").toInt()),
            QString::number(hardware.value("fps").toDouble(), 'f', 0),
            QString::number(hardware.value("convert_ms").toDouble(), 'f', 0),
            QString::number(hardware.value("age_ms").toDouble(), 'f', 0),
        });
    }else{
        detail = say("Last measured (%1): no picture.", {hardware.value("date").toString()});
    }
    const QString cpu = hardware.value("cpu").toString().trimmed();
    if (!cpu.isEmpty()){
        detail = joined(detail, say("Processor: %1, %2 threads.", {cpu, QString::number(hardware.value("threads").toInt())}));
    }
    detail = joined(detail, say("The programs wait x%1 as long for this hardware.", {
        QString::number(hardware.value("factor").toDouble(1.0), 'f', 2)
    }));

    //  The games that needed more time than their programs had.
    QStringList slow_games;
    const QJsonObject programs = saved.value("programs").toObject();
    for (auto iter = programs.begin(); iter != programs.end(); ++iter){
        const double factor = iter.value().toObject().value("factor").toDouble(1.0);
        if (factor >= 1.05){
            slow_games += QString("%1 x%2").arg(iter.key().section('|', 0, 0)).arg(QString::number(factor, 'f', 2));
        }
    }
    if (!slow_games.isEmpty()){
        detail = joined(detail, say("Learned longer waits: %1.", {slow_games.join(", ")}));
    }

    Said fix;
    for (const QJsonValue& code : hardware.value("advice").toArray()){
        fix = joined(fix, wait_advice(code.toString(), hardware));
    }
    if (!slow_games.isEmpty()){
        fix = joined(fix, say("A game that needs longer waits often has its text speed on Slow or Mid: put it on Fast in the game's options."));
    }
    if (fix.en.isEmpty()){
        return result("wait_times", "Speed of the computer and the picture", CheckState::OK, detail);
    }
    return result("wait_times", "Speed of the computer and the picture", CheckState::WARNING, detail, fix);
}

//  "AI Assistant, Settings, AI services" is the way there in the program.
CheckResult check_openrouter(const CheckupInputs& inputs, const Assistant::OtherModel& model){
    if (!inputs.network){
        return result("claude_api", "OpenRouter", CheckState::SKIPPED, say("A key is saved; the network was not asked."));
    }
    std::unique_ptr<Assistant::HttpTransport> transport = Assistant::make_network_transport();
    Assistant::OpenRouterKey key;
    std::vector<Assistant::ModelChoice> models;
    QString error;
    std::shared_ptr<Assistant::HttpCall> key_call;
    std::shared_ptr<Assistant::HttpCall> models_call;
    int waiting = 2;
    const bool answered = wait_until(NETWORK_LIMIT_MS, [&](std::function<void()> finished){
        const auto one = [&waiting, finished]{
            if (--waiting == 0){
                finished();
            }
        };
        key_call = Assistant::check_openrouter_key(*transport, model.key, [&key, one](const Assistant::OpenRouterKey& answer){
            key = answer;
            one();
        });
        models_call = Assistant::list_openrouter_models(
            *transport,
            [&models, &error, one](const std::vector<Assistant::ModelChoice>& list, const QString& message){
                models = list;
                error = message;
                one();
            }
        );
    });
    if (!answered){
        key_call->abort();
        models_call->abort();
        return result("claude_api", "OpenRouter", CheckState::FAILED,
            say("OpenRouter did not answer in %1 seconds.", {QString::number(NETWORK_LIMIT_MS / 1000)}),
            say("Check the internet connection (and a firewall or proxy for openrouter.ai), then run the self-test again.")
        );
    }
    if (!key.error.isEmpty() || !error.isEmpty()){
        return result("claude_api", "OpenRouter", CheckState::FAILED, plain(key.error.isEmpty() ? error : key.error),
            say("AI Assistant, Settings, AI services: sign in at OpenRouter again, or check the key.")
        );
    }
    const bool listed = std::any_of(models.begin(), models.end(), [&](const Assistant::ModelChoice& entry){
        return entry.id == model.model;
    });
    if (!listed){
        return result("claude_api", "OpenRouter", CheckState::WARNING,
            say("The key works, but OpenRouter does not list the model %1 among the ones that can use tools.", {model.model}),
            say("AI Assistant, Settings, AI services: choose another model from the list.")
        );
    }
    return result("claude_api", "OpenRouter", CheckState::OK,
        say("The key works, and OpenRouter has the model %1. (Asking costs nothing.)", {model.model})
    );
}

CheckResult check_openai(const CheckupInputs& inputs, const Assistant::OtherModel& model){
    if (!inputs.network){
        return result("claude_api", "OpenAI", CheckState::SKIPPED, say("A key is saved; the network was not asked."));
    }
    std::unique_ptr<Assistant::HttpTransport> transport = Assistant::make_network_transport();
    Assistant::OpenAiList list;
    std::shared_ptr<Assistant::HttpCall> call;
    const bool answered = wait_until(NETWORK_LIMIT_MS, [&](std::function<void()> finished){
        call = Assistant::list_openai_models(*transport, model.key, [&list, finished](const Assistant::OpenAiList& came){
            list = came;
            finished();
        });
    });
    const Said connection =
        say("Check the internet connection (and a firewall or proxy for api.openai.com), then run the self-test again.");
    if (!answered){
        call->abort();
        return result("claude_api", "OpenAI", CheckState::FAILED,
            say("OpenAI did not answer in %1 seconds.", {QString::number(NETWORK_LIMIT_MS / 1000)}), connection
        );
    }
    if (!list.error.isEmpty()){
        const bool about_key = list.error_type == "authentication_error" || list.error_type == "permission_error";
        return result("claude_api", "OpenAI", CheckState::FAILED, plain(list.error),
            about_key ? say("AI Assistant, Settings, AI services: check the key of OpenAI, or make a new one there.") :
            list.error_type == "network" ? connection : Said()
        );
    }
    if (list.ids.isEmpty()){
        return result("claude_api", "OpenAI", CheckState::WARNING,
            say("OpenAI does not show its models to this key, so it is not known whether the key can use the model %1.", {model.model}),
            say("AI Assistant, Settings, AI services: press \"Test this AI\" there, which asks the model something.")
        );
    }
    if (list.lacks(model.model)){
        return result("claude_api", "OpenAI", CheckState::WARNING,
            say("The key works, but OpenAI does not list the model %1 for it.", {model.model}),
            say("AI Assistant, Settings, AI services: choose another model from the list.")
        );
    }
    return result("claude_api", "OpenAI", CheckState::OK,
        say("The key works, and OpenAI has the model %1. (Asking costs nothing.)", {model.model})
    );
}

CheckResult check_chatgpt(const CheckupInputs& inputs, const Assistant::OtherModel& model){
    if (!inputs.network){
        return result("claude_api", "ChatGPT", CheckState::SKIPPED,
            say("You are signed in with ChatGPT; the network was not asked.")
        );
    }
    //  (Getting the next token is up to the panel: each works once.)
    if (inputs.chatgpt_expires < QDateTime::currentSecsSinceEpoch() + NETWORK_LIMIT_MS / 1000){
        return result("claude_api", "ChatGPT", CheckState::SKIPPED,
            say("You are signed in with ChatGPT. OpenAI was not asked: AIPlaysAll renews the sign-in at the next question."),
            say("AI Assistant, Settings, AI services: press \"Test this AI\" there, which asks the model something.")
        );
    }
    std::unique_ptr<Assistant::HttpTransport> transport = Assistant::make_network_transport();
    std::vector<Assistant::ModelChoice> models;
    QString error;
    bool refused = false;
    std::shared_ptr<Assistant::HttpCall> call;
    const bool answered = wait_until(NETWORK_LIMIT_MS, [&](std::function<void()> finished){
        call = Assistant::list_chatgpt_models(*transport, model.key,
            [&models, &error, &refused, finished](const std::vector<Assistant::ModelChoice>& list, const QString& message, bool no){
                models = list;
                error = message;
                refused = no;
                finished();
            }
        );
    });
    if (!answered){
        call->abort();
        return result("claude_api", "ChatGPT", CheckState::FAILED,
            say("OpenAI did not answer in %1 seconds.", {QString::number(NETWORK_LIMIT_MS / 1000)}),
            say("Check the internet connection (and a firewall or proxy for api.openai.com), then run the self-test again.")
        );
    }
    if (!error.isEmpty()){
        return result("claude_api", "ChatGPT", CheckState::FAILED, plain(error),
            refused ? say("AI Assistant, Settings, AI services: sign out there, and sign in with ChatGPT again.") : Said()
        );
    }
    if (std::none_of(models.begin(), models.end(), [&](const Assistant::ModelChoice& one){ return one.id == model.model; })){
        return result("claude_api", "ChatGPT", CheckState::WARNING,
            say("The sign-in works, but your ChatGPT plan does not list the model %1.", {model.model}),
            say("AI Assistant, Settings, AI services: choose another model from the list.")
        );
    }
    return result("claude_api", "ChatGPT", CheckState::OK,
        say("The sign-in works, and your ChatGPT plan has the model %1. (Asking for that costs nothing.)", {model.model})
    );
}

CheckResult check_local_model(const CheckupInputs& inputs, const Assistant::OtherModel& local){
    if (!inputs.network){
        return result("claude_api", "Local AI model", CheckState::SKIPPED, say("A local model is set up; the network was not asked."));
    }
    std::unique_ptr<Assistant::HttpTransport> transport = Assistant::make_network_transport();
    std::unique_ptr<Assistant::ClaudeClient> client = std::make_unique<Assistant::ClaudeClient>(
        *transport, []{ return QString(); }
    );
    std::vector<Assistant::ModelChoice> models;
    QString error;
    std::shared_ptr<Assistant::HttpCall> call;
    const bool answered = wait_until(NETWORK_LIMIT_MS, [&](std::function<void()> finished){
        call = client->list_models(local, [&models, &error, finished](const std::vector<Assistant::ModelChoice>& list, const QString& message){
            models = list;
            error = message;
            finished();
        });
    });
    if (!answered){
        if (call){
            call->abort();
        }
        return result("claude_api", "Local AI model", CheckState::FAILED,
            say("The local model's server at %1 did not answer in %2 seconds.", {local.base_url, QString::number(NETWORK_LIMIT_MS / 1000)}),
            say("Start the server (Ollama, LM Studio, llama.cpp), or check its address in the AI Assistant, Settings, AI services.")
        );
    }
    if (!error.isEmpty()){
        return result("claude_api", "Local AI model", CheckState::FAILED, plain(error),
            say("Start the server (Ollama, LM Studio, llama.cpp), or check its address in the AI Assistant, Settings, AI services.")
        );
    }
    bool found = false;
    for (const Assistant::ModelChoice& model : models){
        found = found || model.id == local.model || model.id == local.model + ":latest";
    }
    if (!found){
        return result("claude_api", "Local AI model", CheckState::WARNING,
            say("The server at %1 answers, but does not list the model %2.", {local.base_url, local.model}),
            say("AI Assistant, Settings, AI services: press \"Test the connection\" and pick the model from the list.")
        );
    }
    return result("claude_api", "Local AI model", CheckState::OK,
        say("The server at %1 answers and has the model %2. (Asking costs nothing.)", {local.base_url, local.model})
    );
}

CheckResult check_claude(const CheckupInputs& inputs){
    if (inputs.claude_key_unreadable){
        return result("claude_api", "Claude API key", CheckState::FAILED,
            say("A key is saved, but it cannot be read here: it was saved by another Windows account or on another computer."),
            say("AI Assistant, Connect: paste the key again and press \"Test the key\".")
        );
    }
    if (inputs.claude_key.isEmpty()){
        return result("claude_api", "Claude API key", CheckState::SKIPPED,
            say("No API key is saved. Only the AI Assistant and AI Plays with a key of your own need one (AI Plays through Claude Code or Codex does not)."),
            say("AI Assistant, Connect: the steps to get a key.")
        );
    }
    if (!inputs.network){
        return result("claude_api", "Claude API key", CheckState::SKIPPED, say("A key is saved; the network was not asked."));
    }
    std::unique_ptr<Assistant::HttpTransport> transport = Assistant::make_network_transport();
    const QString key = inputs.claude_key;
    const QString workspace = inputs.claude_workspace;
    std::unique_ptr<Assistant::ClaudeClient> client = std::make_unique<Assistant::ClaudeClient>(
        *transport, [key]{ return key; }, [workspace]{ return workspace; }
    );
    size_t models = 0;
    QString error;
    std::shared_ptr<Assistant::HttpCall> call;
    const bool answered = wait_until(NETWORK_LIMIT_MS, [&](std::function<void()> finished){
        call = client->list_models([&models, &error, finished](const std::vector<Assistant::ModelChoice>& list, const QString& message){
            models = list.size();
            error = message;
            finished();
        });
    });
    if (!answered){
        if (call){
            call->abort();
        }
        return result("claude_api", "Claude API key", CheckState::FAILED,
            say("The Claude API did not answer in %1 seconds.", {QString::number(NETWORK_LIMIT_MS / 1000)}),
            say("Check the internet connection (and a firewall or proxy for api.anthropic.com), then run the self-test again.")
        );
    }
    if (!error.isEmpty()){
        return result("claude_api", "Claude API key", CheckState::FAILED, plain(error),
            say("AI Assistant, Connect: check the key there, or make a new one in the Claude Console.")
        );
    }
    return result("claude_api", "Claude API key", CheckState::OK,
        say("The key works: it can use %1 models. (Asking costs nothing.)", {QString::number(models)})
    );
}

CheckResult check_ai(const CheckupInputs& inputs, const Assistant::OtherModel& other){
    if (!other.active()){
        return check_claude(inputs);
    }
    if (!other.ready() && other.service == Assistant::AiService::CHATGPT){
        return result("claude_api", "ChatGPT", CheckState::WARNING,
            say("ChatGPT is chosen, but you are not signed in, or no model is chosen yet."),
            say("AI Assistant, Settings, AI services: fill in what is missing.")
        );
    }
    if (!other.ready()){
        return result("claude_api", "The AI", CheckState::WARNING,
            say("An AI is chosen, but not set up yet: its key, its address or its model is missing."),
            say("AI Assistant, Settings, AI services: fill in what is missing.")
        );
    }
    return
        other.service == Assistant::AiService::CHATGPT ? check_chatgpt(inputs, other) :
        other.service == Assistant::AiService::OPENAI ? check_openai(inputs, other) :
        other.service == Assistant::AiService::OPENROUTER ? check_openrouter(inputs, other) :
        check_local_model(inputs, other);
}

CheckResult check_phone(const CheckupInputs& inputs){
    if (inputs.mobile_host.trimmed().isEmpty()){
        return result("phone", "Android phone", CheckState::SKIPPED,
            say("No Android phone is set up.")
        );
    }
    //  The phone on this computer's USB (the only way since 12 December
    //  2026): the advice is about the phone and adb.
    const MobileAgent agent("usb", inputs.mobile_port, inputs.mobile_token.trimmed(), AGENT_LIMIT_MS);
    QString error;
    if (!agent.ping(&error)){
        return result("phone", "Android phone", CheckState::FAILED,
            say("No answer from the phone on USB: %1.", {error}),
            say("Is the phone plugged into this computer's USB, unlocked, and with USB debugging on? The setup (console Android phone) tests it.")
        );
    }
    MobileInfo info;
    if (!agent.info(info, &error) || (info.model.isEmpty() && info.width <= 0)){
        return result("phone", "Android phone", CheckState::FAILED,
            error.isEmpty() ? say("No phone is seen over adb.") : say("The phone on USB: %1.", {error}),
            say("Plug the phone in, turn on USB debugging, and allow this computer on the phone (Always allow).")
        );
    }
    QString phone = info.model.isEmpty() ? QString("?") : info.model;
    if (!info.android.isEmpty()){
        phone += ", Android " + info.android;
    }
    if (info.width > 0 && info.height > 0){
        phone += QString(", %1 x %2").arg(info.width).arg(info.height);
    }
    //  (a key that means nothing: does its Android take touches from this computer?)
    if (!agent.keycode(0, &error) && phone_refuses_touches(error)){
        return result("phone", "Android phone", CheckState::FAILED,
            say("The phone %1 is there, but it refuses touches from this computer.", {phone}),
            say("In the Developer options of the phone: turn on 'USB debugging (Security settings)' (Xiaomi, Redmi, POCO) or "
                "'Disable permission monitoring' (OPPO, realme, OnePlus; on newer phones 'Disable system optimization'), then start the phone again.")
        );
    }
    return result("phone", "Android phone", CheckState::OK, say("Phone %1, on this computer's USB.", {phone}));
}

CheckResult check_tesseract(const CheckupInputs& inputs){
    const bool needed = !inputs.mobile_host.trimmed().isEmpty();
    const QString program = PokemonGo::Text::Reader::find_program();
    if (program.isEmpty()){
        if (!needed){
            return result("tesseract", "Tesseract (text of the phone)", CheckState::SKIPPED,
                say("Not found; only the phone needs it.")
            );
        }
        return result("tesseract", "Tesseract (text of the phone)", CheckState::FAILED,
            say("The tesseract program is not found: AIPlaysAll cannot read the text of the phone."),
            say("Install Tesseract for Windows (UB Mannheim, github.com/UB-Mannheim/tesseract/wiki) in its usual folder, then run the self-test again.")
        );
    }
    QProcess process;
    process.start(program, {"--list-langs"});
    QString languages;
    if (process.waitForFinished(10000)){
        languages = QString::fromUtf8(process.readAllStandardOutput() + process.readAllStandardError());
    }else{
        process.kill();
        process.waitForFinished(1000);
    }
    QProcess version_process;
    version_process.start(program, {"--version"});
    QString version;
    if (version_process.waitForFinished(10000)){
        const QString out = QString::fromUtf8(version_process.readAllStandardOutput() + version_process.readAllStandardError());
        version = out.section('\n', 0, 0).trimmed();
    }else{
        version_process.kill();
        version_process.waitForFinished(1000);
    }
    if (!languages.split(QRegularExpression("\\s+")).contains("eng")){
        return result("tesseract", "Tesseract (text of the phone)", CheckState::FAILED,
            say("%1 is there (%2), but it has no English (eng).", {version.isEmpty() ? QString("tesseract") : version, program}),
            say("Install Tesseract again with the English language data.")
        );
    }
    return result("tesseract", "Tesseract (text of the phone)", CheckState::OK,
        say("%1, with English (%2).", {version.isEmpty() ? QString("tesseract") : version, program})
    );
}

CheckResult check_models(const CheckupInputs& inputs){
    if (inputs.mobile_host.trimmed().isEmpty()){
        return result("go_models", "Models of the Pokémon GO bot", CheckState::SKIPPED,
            say("Only the phone needs them.")
        );
    }
    const QString folder = inputs.user_folder + "PokemonGo/models/";
    QStringList missing;
    for (const char* name : {
        PokemonGo::Models::FILE_CLASSIFIER, PokemonGo::Models::FILE_MAP, PokemonGo::Models::FILE_CLICKABLE,
        PokemonGo::Models::FILE_ENCOUNTER, PokemonGo::Models::FILE_PREDICTOR
    }){
        if (!QFileInfo::exists(folder + name)){
            missing += QString::fromLatin1(name);
        }
    }
    if (!missing.isEmpty()){
        return result("go_models", "Models of the Pokémon GO bot", CheckState::WARNING,
            say("Not in %1: %2. Without them AIPlaysAll cannot see the game of the phone.", {folder, missing.join(", ")}),
            say("AIPlaysAll downloads them from GitHub (about 50 MB, once) when a Pokémon GO program needs them. Without internet: put the files of the release go-models-1 (github.com/MajorLOL/AIPlaysAll/releases) into this folder by hand.")
        );
    }
    return result("go_models", "Models of the Pokémon GO bot", CheckState::OK,
        say("The five models are in %1.", {folder})
    );
}

CheckResult check_updates(const CheckupInputs& inputs){
    if (!inputs.network || !inputs.updates){
        return result("updates", "Updates", CheckState::SKIPPED, say("Not asked this time."));
    }
    if (build_of_this_program(inputs.build) == 0){
        return result("updates", "Updates", CheckState::SKIPPED,
            say("This is a local build or one of a pull request (%1): there is nothing to compare.", {inputs.build})
        );
    }
    std::unique_ptr<Assistant::HttpTransport> transport = Assistant::make_network_transport();
    std::unique_ptr<UpdateCheck> check = std::make_unique<UpdateCheck>(*transport, inputs.project_url, inputs.build, update_channel());
    UpdateResult answer;
    const bool answered = wait_until(NETWORK_LIMIT_MS, [&](std::function<void()> finished){
        check->start([&answer, finished](const UpdateResult& update){
            answer = update;
            finished();
        });
    });
    check.reset();
    if (!answered || answer.state == UpdateState::FAILED){
        return result("updates", "Updates", CheckState::WARNING,
            say("github.com could not be asked for the newest build: %1.", {answered ? answer.error : tr_ui("no answer")}),
            say("Check the internet connection; About, \"Check for updates\" tries again.")
        );
    }
    if (answer.state == UpdateState::NEWER_AVAILABLE){
        return result("updates", "Updates", CheckState::WARNING,
            say("Build %1 is out; this is %2.", {version_text(answer.latest.build), inputs.build}),
            say("About, \"Check for updates\", then Install: your settings stay.")
        );
    }
    return result("updates", "Updates", CheckState::OK, say("This is the newest build (%1).", {inputs.build}));
}


std::mutex& extra_lock(){
    static std::mutex lock;
    return lock;
}
std::vector<std::function<CheckResult(const CheckupInputs&)>>& extra_checks(){
    static std::vector<std::function<CheckResult(const CheckupInputs&)>> checks;
    return checks;
}

QString state_word_en(CheckState state){
    switch (state){
    case CheckState::OK:        return "OK";
    case CheckState::WARNING:   return "WARNING";
    case CheckState::FAILED:    return "FAILED";
    case CheckState::SKIPPED:   return "skipped";
    }
    return "?";
}
QString state_word_shown(CheckState state){
    switch (state){
    case CheckState::OK:        return tr_ui("OK");
    case CheckState::WARNING:   return tr_ui("Worth a look");
    case CheckState::FAILED:    return tr_ui("Does not work");
    case CheckState::SKIPPED:   return tr_ui("Skipped");
    }
    return "?";
}

CheckState state_of_code(const QString& code){
    if (code == "ok"){
        return CheckState::OK;
    }
    if (code == "warning"){
        return CheckState::WARNING;
    }
    if (code == "failed"){
        return CheckState::FAILED;
    }
    return CheckState::SKIPPED;
}

void log_line(const std::string& text, Color color = COLOR_BLUE){
    global_logger_tagged().log("Self-test: " + text, color);
}

}   //  namespace



const char* check_state_code(CheckState state){
    switch (state){
    case CheckState::OK:        return "ok";
    case CheckState::WARNING:   return "warning";
    case CheckState::FAILED:    return "failed";
    case CheckState::SKIPPED:   return "skipped";
    }
    return "skipped";
}


int CheckupReport::count(CheckState state) const{
    int total = 0;
    for (const CheckResult& check : checks){
        if (check.state == state){
            total++;
        }
    }
    return total;
}

QString CheckupReport::text() const{
    QStringList lines;
    lines += QString("AIPlaysAll self-test, build %1, %2%3.").arg(
        build, time, computer.isEmpty() ? QString() : ", " + computer
    );
    lines += QString("%1 FAILED, %2 warning(s), %3 OK, %4 skipped.").arg(
        QString::number(count(CheckState::FAILED)), QString::number(count(CheckState::WARNING)),
        QString::number(count(CheckState::OK)), QString::number(count(CheckState::SKIPPED))
    );
    lines += QString();
    //  The hardware next: whether the computer or the capture card is slow.
    lines += hardware_overview(hardware).text_lines();
    lines += QString();
    //  The ones that need something first.
    for (CheckState state : {CheckState::FAILED, CheckState::WARNING, CheckState::OK, CheckState::SKIPPED}){
        for (const CheckResult& check : checks){
            if (check.state != state){
                continue;
            }
            lines += "[" + state_word_en(state) + "] " + check.name + " (" + check.id + "): " + check.detail;
            if (!check.fix.isEmpty() && state != CheckState::OK){
                lines += "    What to do: " + check.fix;
            }else if (!check.fix.isEmpty()){
                lines += "    Tip: " + check.fix;
            }
        }
    }
    return lines.join("\n") + "\n";
}

QJsonObject CheckupReport::json() const{
    QJsonArray list;
    for (const CheckResult& check : checks){
        QJsonObject entry;
        entry["id"] = check.id;
        entry["name"] = check.name;
        entry["state"] = QString::fromLatin1(check_state_code(check.state));
        entry["detail"] = check.detail;
        entry["fix"] = check.fix;
        entry["ms"] = (double)check.ms;
        list.append(entry);
    }
    QJsonObject object;
    object["program"] = "AIPlaysAll";
    object["build"] = build;
    object["time"] = time;
    object["computer"] = computer;
    object["failed"] = count(CheckState::FAILED);
    object["warnings"] = count(CheckState::WARNING);
    object["hardware"] = hardware;
    object["hardware_overview"] = hardware_overview(hardware).json();
    object["checks"] = list;
    return object;
}

CheckupReport CheckupReport::from_json(const QJsonObject& json){
    CheckupReport report;
    report.build = json.value("build").toString();
    report.time = json.value("time").toString();
    report.computer = json.value("computer").toString();
    report.hardware = json.value("hardware").toObject();
    for (const QJsonValue& value : json.value("checks").toArray()){
        const QJsonObject entry = value.toObject();
        CheckResult check;
        check.id = entry.value("id").toString();
        check.name = entry.value("name").toString();
        check.state = state_of_code(entry.value("state").toString());
        check.detail = entry.value("detail").toString();
        check.fix = entry.value("fix").toString();
        check.name_shown = tr_ui(check.name);
        check.detail_shown = check.detail;
        check.fix_shown = check.fix;
        check.ms = (qint64)entry.value("ms").toDouble();
        report.checks.push_back(std::move(check));
    }
    return report;
}


CheckupInputs current_checkup_inputs(){
    CheckupInputs inputs;
    inputs.build = QString::fromStdString(PROGRAM_BUILD);
    inputs.project_url = QString::fromStdString(PROJECT_HOME_URL);
    inputs.settings_folder = QString::fromStdString(SETTINGS_PATH());
    inputs.user_folder = QString::fromStdString(USER_FILE_PATH());
    inputs.resource_folder = QString::fromStdString(RESOURCE_PATH());
    inputs.program_folder = QCoreApplication::applicationDirPath();
    inputs.onedrive_folders = onedrive_folders();

    //  The key of Claude's panel: the panel's own when it is there (a key
    //  that is kept in memory only is not in the file).
    const auto read_choices = [&inputs](const Assistant::Settings& settings, const Assistant::SecretStore& secrets){
        using namespace Assistant;
        const AiService service = chosen_service(settings, AiUse::CHAT);
        const AiService plays = chosen_service(settings, AiUse::PLAY);
        inputs.other_model = model_of(settings, secrets, service, AiUse::CHAT);
        inputs.play_model = model_of(settings, secrets, plays, AiUse::PLAY);
        inputs.chatgpt_expires = ChatGptAccount::read(secrets.get(Secret::CHATGPT_ACCOUNT)).expires;
        inputs.play_apart =
            plays != service || inputs.play_model.model != inputs.other_model.model;
    };
    if (Assistant::Service* service = Assistant::Service::instance()){
        inputs.claude_key = service->secrets().get(Assistant::Secret::CLAUDE_API_KEY);
        inputs.claude_key_unreadable = inputs.claude_key.isEmpty() && service->secrets().unreadable(Assistant::Secret::CLAUDE_API_KEY);
        inputs.claude_workspace = service->settings().api_workspace_id;
        read_choices(service->settings(), service->secrets());
    }else{
        const Assistant::SecretStore secrets(inputs.settings_folder + ASSISTANT_KEYS_FILE);
        inputs.claude_key = secrets.get(Assistant::Secret::CLAUDE_API_KEY);
        inputs.claude_key_unreadable = inputs.claude_key.isEmpty() && secrets.unreadable(Assistant::Secret::CLAUDE_API_KEY);
        Assistant::Settings settings;
        settings.load(inputs.settings_folder + ASSISTANT_SETTINGS_FILE);
        inputs.claude_workspace = settings.api_workspace_id;
        read_choices(settings, secrets);
    }

    GlobalSettings& settings = GlobalSettings::instance();
    inputs.mobile_host = QString::fromStdString(std::string(settings.MOBILE_HOST));
    inputs.mobile_port = (int)settings.MOBILE_PORT.current_value();
    inputs.mobile_token = mobile_token();

    for (const QSerialPortInfo& port : QSerialPortInfo::availablePorts()){
        QString line = port.portName();
        QString hint;
        if (port.hasVendorIdentifier()){
            const quint16 vendor = port.vendorIdentifier();
            const int product = port.hasProductIdentifier() ? port.productIdentifier() : 0;
            line += QString(" (USB VID %1 PID %2").arg(vendor, 4, 16, QChar('0')).arg(product, 4, 16, QChar('0')).toUpper();
            switch (vendor){
            case 0x303a: hint = "esp32"; line += ", Espressif"; break;
            case 0x2e8a: hint = "pico"; line += ", Raspberry Pi"; break;
            case 0x10c4:
            case 0x1a86: hint = "usb-serial"; line += ", " + port_chip(vendor, product); break;
            case 0x0403: hint = "ftdi"; line += ", FTDI"; break;
            case 0x067b: hint = "usb-serial"; line += ", Prolific"; break;
            default: break;
            }
            line += ")";
        }else if (!port.description().isEmpty()){
            line += " (" + port.description() + ")";
        }
        inputs.ports += line;
        inputs.port_hints += hint;
    }
    const BrownoutState brownout = current_brownout_state();
    if (brownout.seen()){
        inputs.brownout_time = brownout.brownout.toString("HH:mm");
        inputs.brownout_not_connected_since = brownout.not_connected_since();
    }
    return inputs;
}


void add_checkup(std::function<CheckResult(const CheckupInputs& inputs)> check){
    std::lock_guard<std::mutex> lg(extra_lock());
    extra_checks().push_back(std::move(check));
}


CheckupReport run_checkups(const CheckupInputs& inputs, const std::function<void(const CheckResult&)>& progress){
    CheckupReport report;
    report.build = inputs.build;
    report.time = QDateTime::currentDateTime().toString(Qt::ISODate);
    report.computer = QSysInfo::prettyProductName();
    report.hardware = last_hardware_measurement(inputs.settings_folder);

    std::vector<std::function<CheckResult()>> checks{
        [&]{ return check_folders(inputs); },
        [&]{ return check_resources(inputs); },
        [&]{ return check_own_tests(); },
        [&]{ return check_capture(inputs); },
        [&]{ return check_board(inputs, missing_drivers(find_usb_boards())); },
        [&]{ return check_timing(inputs); },
        [&]{ return check_wait_times(inputs); },
        [&]{ return check_ai(inputs, inputs.other_model); },
        [&]{ return check_phone(inputs); },
        [&]{ return check_tesseract(inputs); },
        [&]{ return check_models(inputs); },
        [&]{ return check_updates(inputs); },
    };
    if (inputs.play_apart){
        checks.push_back([&]{
            CheckResult done = check_ai(inputs, inputs.play_model);
            done.id = "play_ai";
            done.name = "The AI that plays";
            done.name_shown = tr_ui("The AI that plays");
            return done;
        });
    }
    {
        std::lock_guard<std::mutex> lg(extra_lock());
        for (const auto& extra : extra_checks()){
            checks.push_back([&inputs, extra]{ return extra(inputs); });
        }
    }
    for (const auto& check : checks){
        QElapsedTimer timer;
        timer.start();
        CheckResult done;
        try{
            done = check();
        }catch (const std::exception& e){
            done = result("error", "A check", CheckState::FAILED,
                say("A check stopped with an error: %1.", {QString::fromUtf8(e.what())}),
                say("Give the report and the log to the AI Assistant.")
            );
        }catch (...){
            done = result("error", "A check", CheckState::FAILED,
                say("A check stopped with an error."),
                say("Give the report and the log to the AI Assistant.")
            );
        }
        done.ms = timer.elapsed();
        if (progress){
            progress(done);
        }
        report.checks.push_back(std::move(done));
    }
    return report;
}

void start_checkups(QObject* context, const CheckupInputs& inputs, std::function<void(const CheckupReport& report)> done){
    QPointer<QObject> guard(context);
    QThread* thread = QThread::create([inputs, done, guard]{
        const CheckupReport report = run_checkups(inputs);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [report, done, guard]{
            if (guard != nullptr && done){
                done(report);
            }
        }, Qt::QueuedConnection);
    });
    QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}


QString last_checkup_path(){
    return QString::fromStdString(SETTINGS_PATH()) + "AIPlaysAll-SelfTest.json";
}

bool read_last_checkup(CheckupReport& report){
    QFile file(last_checkup_path());
    if (!file.open(QIODevice::ReadOnly)){
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()){
        return false;
    }
    report = CheckupReport::from_json(document.object());
    return !report.checks.empty();
}

bool write_checkup(const CheckupReport& report, const QString& json_path, QString& error){
    auto write = [&](const QString& path, const QByteArray& bytes){
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()){
            error = QString("%1 could not be written (%2).").arg(path, file.errorString());
            return false;
        }
        return true;
    };
    QString text_path = json_path;
    if (text_path.endsWith(".json", Qt::CaseInsensitive)){
        text_path.chop(5);
    }
    text_path += ".txt";
    return
        write(json_path, QJsonDocument(report.json()).toJson(QJsonDocument::Indented)) &&
        write(text_path, report.text().toUtf8());
}

QStringList new_failures(const CheckupReport& before, const CheckupReport& now){
    QStringList found;
    for (const CheckResult& check : now.checks){
        if (check.state != CheckState::FAILED){
            continue;
        }
        bool failed_before = false;
        for (const CheckResult& old : before.checks){
            if (old.id == check.id && old.state == CheckState::FAILED){
                failed_before = true;
            }
        }
        if (!failed_before){
            found += check.id;
        }
    }
    return found;
}


bool is_self_test(int argc, char* argv[]){
    for (int i = 1; i < argc; i++){
        if (strcmp(argv[i], SELF_TEST_OPTION) == 0){
            return true;
        }
    }
    return false;
}

int run_self_test(QApplication& application, int argc, char* argv[]){
    (void)application;
    QString path = last_checkup_path();
    for (int i = 1; i + 1 < argc; i++){
        if (strcmp(argv[i], SELF_TEST_OPTION) == 0 && strncmp(argv[i + 1], "--", 2) != 0){
            path = QFileInfo(QString::fromLocal8Bit(argv[i + 1])).absoluteFilePath();
        }
    }
    log_line("the setup is checked; nothing is pressed and no setting is changed. The report goes to " + path.toStdString() + ".");
    const CheckupInputs inputs = current_checkup_inputs();
    const CheckupReport report = run_checkups(inputs, [](const CheckResult& check){
        log_line(
            "[" + state_word_en(check.state).toStdString() + "] " + check.name.toStdString() + ": " + check.detail.toStdString(),
            check.state == CheckState::FAILED ? COLOR_RED : check.state == CheckState::WARNING ? COLOR_ORANGE : COLOR_BLUE
        );
    });
    const std::string text = report.text().toStdString();
    std::cout << text << std::flush;
    QString error;
    bool written = write_checkup(report, path, error);
    //  The last report is also kept where the program looks for it.
    if (written && QFileInfo(path) != QFileInfo(last_checkup_path())){
        QString ignored;
        (void)write_checkup(report, last_checkup_path(), ignored);
    }
    if (!written){
        log_line("the report could not be written: " + error.toStdString(), COLOR_RED);
        return 2;
    }
    log_line(
        std::to_string(report.count(CheckState::FAILED)) + " FAILED, " +
        std::to_string(report.count(CheckState::WARNING)) + " warning(s)."
    );
    return report.any_failed() ? 1 : 0;
}


namespace{

QString report_html(const CheckupReport& report, bool running){
    QString html;
    if (running){
        html += "<p><i>" + tr_ui("Checking... (this takes up to a minute)").toHtmlEscaped() + "</i></p>";
    }
    if (report.checks.empty()){
        return html + (running ? QString() : "<p>" + tr_ui("Not run yet.").toHtmlEscaped() + "</p>");
    }
    html += "<p>" + tr_ui("Build %1, %2.").arg(report.build, report.time).toHtmlEscaped() + "</p>";
    {
        //  The hardware first, in colour: a look says whether the computer or
        //  the capture card is slow.
        const ThemeColors& colors = theme_colors();
        html += hardware_overview(report.hardware).html(
            colors.ok.name(), colors.warning.name(), colors.danger.name(), colors.muted.name()
        );
    }
    html += "<table cellspacing='0' cellpadding='4'>";
    for (CheckState state : {CheckState::FAILED, CheckState::WARNING, CheckState::OK, CheckState::SKIPPED}){
        for (const CheckResult& check : report.checks){
            if (check.state != state){
                continue;
            }
            //  In the colors of the theme, so that they read on Night and on Day.
            const ThemeColors& colors = theme_colors();
            const QString color = (
                state == CheckState::OK ? colors.ok :
                state == CheckState::WARNING ? colors.warning :
                state == CheckState::FAILED ? colors.danger : colors.muted
            ).name();
            html += "<tr><td valign='top'><b style='color:" + color + "'>" +
                state_word_shown(state).toHtmlEscaped() + "</b></td><td><b>" +
                check.name_shown.toHtmlEscaped() + "</b><br>" + check.detail_shown.toHtmlEscaped();
            if (!check.fix_shown.isEmpty()){
                html += "<br><i>" + check.fix_shown.toHtmlEscaped() + "</i>";
            }
            html += "</td></tr>";
        }
    }
    html += "</table>";
    return html;
}

}


namespace{

//  The list of the checks, "Run again", "Copy the report" and "Close", with
//  "headline" over it (empty: none). "close" puts it away. It runs the checks
//  once when it is made.
QWidget* make_checkup_page(QWidget* parent, const QString& headline, std::function<void()> close_page){
    QWidget* page = new QWidget(parent);
    page->setObjectName("ppSelfTestPage");
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    if (!headline.isEmpty()){
        QLabel* problem = new QLabel(headline, page);
        problem->setObjectName("ppAssistantProblem");
        problem->setWordWrap(true);
        layout->addWidget(problem);
    }
    QLabel* intro = new QLabel(tr_ui(
        "Checks each part of your setup: nothing is pressed on a console and no setting is changed. "
        "\"Copy the report\" gives a text to hand to an AI."
    ), page);
    intro->setObjectName("ppCardText");
    intro->setWordWrap(true);
    layout->addWidget(intro);
    QTextBrowser* list = new QTextBrowser(page);
    list->setObjectName("ppSelfTestList");
    list->setOpenExternalLinks(true);
    layout->addWidget(list, 1);
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    QPushButton* again = new QPushButton(tr_ui("Run again"), page);
    again->setObjectName("ppPrimary");
    QPushButton* copy = new QPushButton(tr_ui("Copy the report"), page);
    copy->setObjectName("ppSecondary");
    QPushButton* close = new QPushButton(tr_ui("Close"), page);
    close->setObjectName("ppSecondary");
    buttons->addWidget(again);
    buttons->addWidget(copy);
    buttons->addStretch(1);
    buttons->addWidget(close);
    layout->addLayout(buttons);

    std::shared_ptr<CheckupReport> shown = std::make_shared<CheckupReport>();
    (void)read_last_checkup(*shown);
    QPointer<QTextBrowser> list_pointer(list);
    QPointer<QPushButton> again_pointer(again);
    auto run = [page, shown, list_pointer, again_pointer]{
        if (again_pointer != nullptr){
            again_pointer->setEnabled(false);
        }
        if (list_pointer != nullptr){
            list_pointer->setHtml(report_html(*shown, true));
        }
        start_checkups(page, current_checkup_inputs(), [shown, list_pointer, again_pointer](const CheckupReport& report){
            *shown = report;
            QString ignored;
            (void)write_checkup(report, last_checkup_path(), ignored);
            if (list_pointer != nullptr){
                list_pointer->setHtml(report_html(report, false));
            }
            if (again_pointer != nullptr){
                again_pointer->setEnabled(true);
            }
        });
    };
    QObject::connect(again, &QPushButton::clicked, page, run);
    QObject::connect(copy, &QPushButton::clicked, page, [shown, copy]{
        QApplication::clipboard()->setText(shown->checks.empty() ? tr_ui("Not run yet.") : shown->text());
        copy->setText(tr_ui("Copied"));
    });
    QObject::connect(close, &QPushButton::clicked, page, [close_page]{
        if (close_page){
            close_page();
        }
    });
    QTimer::singleShot(0, page, run);
    return page;
}

}


void show_checkup_window(QWidget* parent, const QString& headline){
    //  In the panel of the main window, like About, OBS and the others: no
    //  window of its own. A window only where there is no panel.
    PanelOverlay* panel = PanelOverlay::of(parent);
    if (panel != nullptr){
        QPointer<PanelOverlay> panel_pointer(panel);
        QWidget* page = make_checkup_page(panel, headline, [panel_pointer]{
            if (panel_pointer != nullptr){
                panel_pointer->hide_panel();
            }
        });
        PanelOverlay::Options options;
        options.wide = true;
        options.own = true;
        panel->show_panel(tr_ui("Self-test"), page, options);
        if (panel->content() != page){
            //  The panel has to stay open for something else (an update): not now.
            delete page;
        }
        return;
    }
    QDialog* dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr_ui("Self-test"));
    dialog->resize(640, 560);
    QVBoxLayout* layout = new QVBoxLayout(dialog);
    QPointer<QDialog> dialog_pointer(dialog);
    layout->addWidget(make_checkup_page(dialog, headline, [dialog_pointer]{
        if (dialog_pointer != nullptr){
            dialog_pointer->close();
        }
    }));
    dialog->show();
}


void start_checkup_at_start(QWidget* window){
    if (is_test_run()){
        return;
    }
    //  A board that restarts from too little power while the program runs: a
    //  message with the fix at once (the check of the board says it too).
    show_brownout_messages_in(window);
    QPointer<QWidget> pointer(window);
    //  A while after the window is up, after the check for updates (5 s).
    QTimer::singleShot(20000, window, [pointer]{
        if (pointer == nullptr){
            return;
        }
        CheckupInputs inputs = current_checkup_inputs();
        inputs.updates = false;     //  The program asks at its start already.
        start_checkups(pointer.data(), inputs, [pointer](const CheckupReport& report){
            CheckupReport before;
            const bool had = read_last_checkup(before);
            QString error;
            if (!write_checkup(report, last_checkup_path(), error)){
                log_line("the report could not be kept: " + error.toStdString(), COLOR_RED);
            }
            log_line(
                "at the start: " + std::to_string(report.count(CheckState::FAILED)) + " FAILED, " +
                std::to_string(report.count(CheckState::WARNING)) + " warning(s). " +
                last_checkup_path().toStdString(),
                report.any_failed() ? COLOR_RED : COLOR_BLUE
            );
            for (const CheckResult& check : report.checks){
                if (check.state == CheckState::FAILED){
                    log_line(check.name.toStdString() + ": " + check.detail.toStdString(), COLOR_RED);
                }
            }
            //  A message only for what broke since the last time (or after an
            //  update: a new build checks itself the first time it runs).
            const QStringList fresh = new_failures(had && before.build == report.build ? before : CheckupReport(), report);
            if (fresh.isEmpty() || pointer == nullptr){
                return;
            }
            QStringList names;
            for (const CheckResult& check : report.checks){
                if (fresh.contains(check.id)){
                    names += check.name_shown;
                }
            }
            const QString headline = tr_ui("Something in your setup does not work: %1.").arg(names.join(", "));
            //  The report in the panel of the window, with what broke over it; while
            //  another panel is open (the user reads it) only a small message, which
            //  opens the report.
            PanelOverlay* panel = PanelOverlay::of(pointer.data());
            if (panel != nullptr && !panel->is_open()){
                show_checkup_window(pointer, headline);
                return;
            }
            QMessageBox* box = new QMessageBox(
                QMessageBox::Warning, tr_ui("Self-test"), headline,
                QMessageBox::Close, pointer
            );
            box->setAttribute(Qt::WA_DeleteOnClose);
            QPushButton* show = box->addButton(tr_ui("Show the report"), QMessageBox::AcceptRole);
            QObject::connect(show, &QPushButton::clicked, pointer.data(), [pointer, headline]{
                if (pointer != nullptr){
                    show_checkup_window(pointer, headline);
                }
            });
            box->setModal(false);
            box->show();
        });
    });
}


int checkup_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: " + what;
        }
    };

    const Said said = say("%1 of %2", {"3", "5"});
    check(said.en == "3 of 5", "a text with its numbers");
    check(older_agent("0.2.4", "0.2.6") && !older_agent("0.2.6", "0.2.6") && !older_agent("0.3", "0.2.6") &&
        older_agent("0.2", "0.2.1"), "the versions of the agent in their order");
    check(private_paths(QDir::homePath() + "/AIPlaysAll") == "~/AIPlaysAll" || QDir::homePath().size() <= 3, "the home folder as ~");
    //  What the test of the connection says to do, for the errors of the agent and of the network.
    //  In the language of the interface: compared with the translation of the
    //  same text, so this passes in every language (not only in English).
    check(mobile_advice("adb: insufficient permissions for device: missing udev rules? user is in the plugdev group").startsWith(
        tr_ui("Unplug the phone and plug it in again.")),
        "no USB permission: plug the phone in again");
    check(mobile_advice("adb: device unauthorized.").contains(
        tr_ui("It asks 'Allow USB debugging?': tick 'Always allow from this computer' and tap Allow.")), "unauthorized: allow it on the phone");
    check(mobile_advice("adb: no devices/emulators found").contains(
        tr_ui("On the phone, turn on USB debugging in the Developer options.")), "no phone: plug it in, USB debugging");
    check(mobile_advice("adb: more than one device/emulator").contains(
        tr_ui("Unplug the other phones and tablets, and close Android emulators.")), "more than one phone: unplug the others");
    check(mobile_advice("something else").startsWith(tr_ui("Unplug the phone and plug it in again.")), "the rest: plug the phone in again");
    check(mobile_problem("adb: device unauthorized.\nThis adb server's $ADB_VENDOR_KEYS is not set\nTry 'adb kill-server' if that seems wrong.") == tr_ui("the phone has not allowed this computer yet"),
        "what went wrong, in plain words, without adb's own talk");
    check(mobile_problem("first line.\nsecond line") == "first line", "an error of several lines: its first");
    check(mobile_advice("adb: device unauthorized.").count('\n') == 3, "what to do: one step a line");
    //  A Samsung that asks for permission again after a restart of the computer: adb finds no phone at all, but its cable is in.
    const QString no_phone = "adb: adb.exe: no devices/emulators found";
    check(mobile_problem(no_phone, true) == tr_ui("the phone has not allowed this computer yet") && mobile_problem(no_phone) == tr_ui("no phone is found on the USB of this computer"),
        "no phone for adb, while its cable is in: it has to allow this computer");
    check(mobile_advice(no_phone, true).startsWith(tr_ui("Unlock the phone and look at its screen.")), "then its owner looks at the phone first");
    for (const QString& waits : {no_phone, QString("adb: device unauthorized.\nTry 'adb kill-server' if that seems wrong."), QString("adb: device still authorizing"), QString("adb: device offline")}){
        const QString told = phone_permission_text(waits, true);
        check(told.contains(phone_permission_advice()) && phone_waits_for_person(told) && phone_waits_for_person(told.simplified()) && !told.contains("adb"),
            "what a program says about it, without adb's own words");
    }
    check(phone_permission_text("adb: more than one device/emulator", true).isEmpty() && phone_permission_text("the picture stopped", false).isEmpty() &&
        !phone_waits_for_person(no_phone), "other errors stay errors");
    const QString refuses = "the phone refuses touches from this computer (java.lang.SecurityException: Injecting input events requires ... INJECT_EVENTS permission.)";
    check(mobile_problem(refuses) == tr_ui("the phone refuses touches from this computer") && mobile_advice(refuses).contains(
        tr_ui("Start the phone again, then press Test the connection again.")), "a phone that refuses touches: its Developer options");

    CheckupReport report_a;
    report_a.build = "0.2.0.99";
    report_a.time = "2026-11-28T14:00:00+01:00";
    report_a.checks.push_back(result("phone", "Android phone", CheckState::FAILED, plain("no answer"), plain("turn it on")));
    report_a.checks.push_back(result("board", "Controller board", CheckState::OK, plain("COM3")));
    report_a.checks.push_back(result("timing", "Reaction time", CheckState::SKIPPED, plain("not measured")));
    check(report_a.count(CheckState::FAILED) == 1 && report_a.any_failed(), "the count of the states");
    const QString text = report_a.text();
    check(text.contains("1 FAILED, 0 warning(s), 1 OK, 1 skipped."), "the line with the counts");
    check(text.indexOf("[FAILED]") < text.indexOf("[OK]") && text.contains("What to do: turn it on"), "the failures come first, with what to do");

    const CheckupReport back = CheckupReport::from_json(report_a.json());
    check(back.checks.size() == 3 && back.checks[0].id == "phone" && back.checks[0].state == CheckState::FAILED &&
        back.checks[2].state == CheckState::SKIPPED && back.build == "0.2.0.99", "the JSON there and back");

    //  The hardware overview: in the text and back from the JSON.
    CheckupReport report_hw = report_a;
    report_hw.hardware["picture"] = true;
    report_hw.hardware["width"] = 1920;
    report_hw.hardware["height"] = 1080;
    report_hw.hardware["fps"] = 60.0;
    report_hw.hardware["convert_ms"] = 40.0;
    report_hw.hardware["age_ms"] = 50.0;
    report_hw.hardware["cpu_busy"] = 30.0;
    report_hw.hardware["threads"] = 8;
    report_hw.hardware["factor"] = 1.4;
    check(report_hw.text().contains("[POOR] Computer, Time to get a picture: 40.0 ms") &&
        report_hw.text().contains("Most likely cause: the computer."), "the report has the hardware, Good/Fair/Poor per part");
    check(CheckupReport::from_json(report_hw.json()).hardware == report_hw.hardware &&
        report_hw.json().value("hardware_overview").toObject().value("computer").toString() == "poor", "the hardware in the JSON there and back");
    check(report_a.text().contains("Hardware: not measured yet"), "no measurement is said");

    //  A folder that OneDrive keeps in the cloud.
    check(lies_in("C:/Users/x/OneDrive/Documents/AIPlaysAll/", "C:\\Users\\x\\OneDrive"), "a folder in OneDrive");
    check(lies_in("c:\\users\\X\\onedrive\\AIPlaysAll", "C:/Users/x/OneDrive/"), "a folder in OneDrive, whatever the case and the slashes");
    check(lies_in("C:/Users/x/OneDrive", "C:/Users/x/OneDrive"), "the folder of OneDrive itself");
    check(!lies_in("C:/Users/x/OneDrive - Work/AIPlaysAll", "C:/Users/x/OneDrive"), "\"OneDrive - Work\" is not in \"OneDrive\"");
    check(lies_in("C:/Users/x/OneDrive - Work/AIPlaysAll", "C:\\Users\\x\\OneDrive - Work"), "a folder in the OneDrive of work");
    check(!lies_in("C:/Users/x/OneDrive/../AIPlaysAll", "C:/Users/x/OneDrive"), "a path that leaves OneDrive again");
    check(!lies_in("C:/AIPlaysAll", "C:/Users/x/OneDrive") && !lies_in("C:/AIPlaysAll", "") && !lies_in("", "C:/Users/x/OneDrive"),
        "a folder outside it, no OneDrive, no folder");
    {
        QTemporaryDir folder;
        CheckupInputs inputs;
        inputs.settings_folder = folder.path() + "/UserSettings/";
        inputs.user_folder = folder.path() + "/";
        inputs.program_folder = folder.path();
        check(check_folders(inputs).state == CheckState::OK, "folders that can be written, no OneDrive: OK");
        inputs.onedrive_folders = QStringList{folder.path() + " - Work"};
        check(check_folders(inputs).state == CheckState::OK, "folders outside OneDrive: OK");
        inputs.onedrive_folders += folder.path();
        const CheckResult cloud = check_folders(inputs);
        check(cloud.state == CheckState::WARNING && cloud.detail.contains("OneDrive") && cloud.fix.contains("C:\\AIPlaysAll"),
            "the program in OneDrive: a warning, with where to move it");
        inputs.program_folder = "C:/AIPlaysAll";
        check(check_folders(inputs).state == CheckState::WARNING, "only the settings in OneDrive: a warning too");
        //  A folder that cannot be written comes first. (A file is in its place.)
        QFile file(folder.filePath("file"));
        check(file.open(QIODevice::WriteOnly), "a file to test with");
        file.close();
        inputs.settings_folder = folder.path() + "/file/UserSettings/";
        const CheckResult closed = check_folders(inputs);
        check(closed.state == CheckState::FAILED && !closed.fix.contains("Documents"), "a folder that cannot be written: FAILED, and not to Documents");
    }

    CheckupReport report_b = report_a;
    report_b.checks[1].state = CheckState::FAILED;
    check(new_failures(report_a, report_b) == QStringList{"board"}, "only what failed since the last time");
    check(new_failures(CheckupReport(), report_b).size() == 2, "everything that failed when there was no report");
    check(new_failures(report_b, report_a).isEmpty(), "nothing new when less failed");

    //  A board that restarted from too little power: the check of the board says so.
    {
        CheckupInputs inputs;
        inputs.ports = QStringList{"COM4 (USB VID 303A PID 1001, Espressif)"};
        inputs.port_hints = QStringList{"esp32"};
        check(check_board(inputs).state == CheckState::OK, "a board on its port: OK");
        inputs.brownout_time = "14:02";
        inputs.brownout_not_connected_since = true;
        const CheckResult failed = check_board(inputs);
        check(failed.state == CheckState::FAILED && failed.detail.contains("14:02") &&
            failed.fix == QString::fromUtf8(BROWNOUT_FIX), "too little power and not connected since: FAILED, another USB port or cable");
        inputs.brownout_not_connected_since = false;
        check(check_board(inputs).state == CheckState::WARNING, "connected again after it: a warning");
        inputs.ports.clear();
        inputs.port_hints.clear();
        check(check_board(inputs).state == CheckState::WARNING, "also when the board is not on a port now");
    }

    //  A board without its driver: named with its chip and the driver to
    //  install; without one the three reasons for no COM port.
    {
        CheckupInputs inputs;
        const CheckResult none = check_board(inputs, missing_drivers({{"USB\\VID_0BDA&PID_8153\\1", 28, ""}}));
        check(none.state == CheckState::WARNING && none.detail.contains("only charges") && none.detail.contains("driver is missing") &&
            none.fix.contains("CP210x or CH340"), "no COM port: no board, a cable that only charges or no driver");
        const std::vector<MissingDriver> missing = missing_drivers({{"USB\\VID_10C4&PID_EA60\\0001", 28, ""}});
        CheckResult found = check_board(inputs, missing);
        check(found.state == CheckState::WARNING && found.detail == "A board is plugged in, but Windows has no driver for it." &&
            found.fix.contains("Install the CP210x driver") && found.fix.endsWith(driver_url("CP210x")), "a board without a driver: its chip and its driver");
        inputs.ports = QStringList{"COM1"};
        inputs.port_hints = QStringList{""};
        found = check_board(inputs, missing);
        check(found.detail.startsWith("A board is plugged in, but") && found.detail.contains("COM1"), "also next to the COM port of something else");
    }
    return failures;
}



}
}
