
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
//#include <QTextStream>
#include <QApplication>
#include <QThread>
#include <QThreadPool>
#include <QFileInfo>
#include <QLibrary>
#include <QLibraryInfo>
#include <QTimer>
#include <optional>
#include "Common/Cpp/Logging/LastLogTracker.h"
#include "Common/Cpp/Logging/FileLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/MultiOutputLogger.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Concurrency/Qt6.9ThreadBugWorkaround.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/FireForgetDispatcher.h"
#include "Common/Cpp/Concurrency/Watchdog.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/ImageResolution.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Qt/GlobalThreadPoolsQt.h"
#include "StaticRegistration.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/Panels/OptionsPanel.h"
#include "CommonFramework/VideoPipeline/Backends/CameraImplementations.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Tests/CommandLineTests.h"
#include "ControllerInput/ControllerInput.h"
#ifdef PA_SDL
#include "ControllerInput/Gamepad/GlobalGamepadTracker.h"
#endif
#include "Controllers/SerialPort/SerialPortPollerQt.h"
#include "Integrations/DiscordSettingsOption.h"
#include "Integrations/DiscordSocial/DiscordSocial.h"
#include "Integrations/DppIntegration/DppClient.h"
#include "Integrations/DiscordWebhook.h"
#include "Integrations/McpServer/McpServerHost.h"
#include "VideoPipeline/Backends/MediaServicesQt6.h"
#include "ErrorReports/ProgramDumper.h"
#include "ErrorReports/ErrorReports.h"
#include "Environment/HardwareValidation.h"
//#include "Tools/StatsDatabase.h"
//#include "Windows/DpiScaler.h"
#include "Logging/Logger.h"
#include "Logging/OutputRedirector.h"
#include "Options/Environment/ThemeSelectorOption.h"
#include "Options/QtWidget/WallpaperWidget.h"
#include "Startup/SetupSettings.h"
#include "Windows/MainWindow.h"
#include "AIPlaysAll/AIPlaysAll_Embed.h"
#include "AIPlaysAll/AIPlaysAll_CardClaim.h"
#include "AIPlaysAll/AIPlaysAll_Host.h"
#include "AIPlaysAll/AIPlaysAll_Mobile.h"
#include "AIPlaysAll/AIPlaysAll_Checkup.h"
#include "AIPlaysAll/AIPlaysAll_CrashReport.h"
#include "AIPlaysAll/AIPlaysAll_QtFaults.h"
#include "AIPlaysAll/AIPlaysAll_Resume.h"
#include "AIPlaysAll/AIPlaysAll_Rollback.h"
#include "AIPlaysAll/AIPlaysAll_Instances.h"
#include "AIPlaysAll/AIPlaysAll_SharedSettings.h"
#include "AIPlaysAll/AIPlaysAll_Intro.h"
#include "AIPlaysAll/AIPlaysAll_PaMcpServer.h"
#include "AIPlaysAll/AIPlaysAll_RecognitionTry.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_MemoryWatch.h"
#include "AIPlaysAll/AIPlaysAll_OldSettings.h"
#include "AIPlaysAll/AIPlaysAll_Packages.h"
#include "AIPlaysAll/AIPlaysAll_Setup.h"
#include "AIPlaysAll/AIPlaysAll_SelfTest.h"
#include "AIPlaysAll/AIPlaysAll_Updater.h"
#include "CommonFramework/Globals.h"
#include "AIPlaysAll/AIPlaysAll_UpdateDialog.h"
#include "AIPlaysAll/AIPlaysAll_MoreCheckups.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_StoryRun.h"
#include "AIPlaysAll/AIPlaysAll_SwitchSaves.h"
#include "AIPlaysAll/AIPlaysAll_WindowVideo.h"
#include "GlobalSettingsPanel.h"
#include "GlobalServices.h"
#include "PersistentSettings.h"
#include "NintendoSwitch/NintendoSwitch_SettingsPanel.h"

using namespace PokemonAutomation;

Q_DECLARE_METATYPE(std::string)

void set_working_directory(){
    const std::string app_dir = Filesystem::application_binary_directory().string_slash_normalized();
    const std::string bundle_dir = "/Contents/MacOS";
    const std::string bundle_suffix = ".app" + bundle_dir;
    if (app_dir.size() > bundle_suffix.size() &&
        app_dir.compare(app_dir.size() - bundle_suffix.size(), bundle_suffix.size(), bundle_suffix) == 0){
        // a macOS bundle. Change working directory to the folder that hosts the .app folder.
        const std::string app_bundle_path = app_dir.substr(0, app_dir.size() - bundle_dir.size());
        const Filesystem::Path base_folder_path = Filesystem::Path(app_bundle_path).parent_path();
        std::error_code ec;
        Filesystem::set_current_path(base_folder_path, ec);
    }
}

namespace PokemonAutomation{



FileLogger& global_file_logger(){
    static FileLogger logger(
        GlobalThreadPools::unlimited_normal(),
        FileLoggerConfig{
            //  The overview of the installations has a log of its own: it runs at the
            //  same time as the installation whose folder it was started in.
            .file_path = USER_FILE_PATH() + Filesystem::application_binary_name().stem().string() +
                (AIPlaysAll::is_overview_process() ? "-Installations" : "") + ".log",
        }
    );
    return logger;
}

}


struct CommandLineParsedArgs{
    bool command_line_test_mode = false;
    bool augment_test_color_distortions = false;
    std::string test_substring;
    bool test_substring_missing_value = false;
    std::string log_level_name;
    bool log_level_missing_value = false;
    bool disable_file_logger = false;
    //  The test of the interface: the folder for its pictures.
    std::string ui_screenshots_folder;
    bool ui_screenshots_missing_value = false;
    //  "--mcp" or "--mcp-port <port>": start the MCP server for AI agents at launch.
    bool start_mcp_server = false;
    std::string mcp_port_text;
    bool mcp_port_missing_value = false;
};

CommandLineParsedArgs parse_command_line_args(int argc, char *argv[]){
    CommandLineParsedArgs args;
    for (size_t i = 0; i < argc; i++){
        if (strcmp(argv[i], "--command-line-test-mode") == 0){
            args.command_line_test_mode = true;
        }
        else if (strcmp(argv[i], "--augment-color-distortions") == 0){
            args.augment_test_color_distortions = true;
        }
        else if (strcmp(argv[i], "--test-substring") == 0){
            if (i + 1 < argc){
                args.test_substring = argv[++i];
            }else{
                args.test_substring_missing_value = true;
            }
        }
        else if (strcmp(argv[i], "--log-level") == 0){
            if (i + 1 < argc){
                args.log_level_name = argv[++i];
            }else{
                args.log_level_missing_value = true;
            }
        }
        else if (strcmp(argv[i], "--disable-file-logger") == 0){
            args.disable_file_logger = true;
        }
        else if (strcmp(argv[i], AIPlaysAll::UI_SCREENSHOTS_OPTION) == 0){
            if (i + 1 < (size_t)argc){
                args.ui_screenshots_folder = argv[++i];
            }else{
                args.ui_screenshots_missing_value = true;
            }
        }
        else if (strcmp(argv[i], "--mcp") == 0){
            args.start_mcp_server = true;
        }
        else if (strcmp(argv[i], "--mcp-port") == 0){
            args.start_mcp_server = true;
            if (i + 1 < argc){
                args.mcp_port_text = argv[++i];
            }else{
                args.mcp_port_missing_value = true;
            }
        }
    }
    return args;
}

//  Given the text of "--mcp-port", return the port, or nothing if the text
//  is not a whole number from 1 to 65535.
std::optional<uint16_t> parse_mcp_port(const std::string& port_text){
    uint32_t port = 0;
    const char* text_end = port_text.data() + port_text.size();
    const std::from_chars_result parsed = std::from_chars(port_text.data(), text_end, port);
    if (parsed.ec != std::errc() || parsed.ptr != text_end || port == 0 || port > UINT16_MAX){
        return std::nullopt;
    }
    return (uint16_t)port;
}



int run_program(int argc, char *argv[]){
//    qputenv("QT_RHI_BACKEND", "opengl");

#if defined(__APPLE__)
    Filesystem::set_startup_profile(argc, argv);
    QApplication application(argc, argv);
#else
    QApplication application(argc, argv);
#endif

    //  AIPlaysAll: the last messages (that the program stopped, when its window
    //  is closed while it runs) are sent while the QApplication is still there:
    //  this is made right after it, so it is the last thing before that goes.
    //  Without it such a message never ends (see finish_and_stop()), and main()
    //  waited for it: the process stayed, with one core busy.
    ScopeExit last_messages([]{
        Integration::DiscordWebhook::DiscordWebhookSender::instance().finish_and_stop(std::chrono::seconds(5));
    });

    //  The AutoStory in the built-in mGBA, without a window
    //  (AIPlaysAll_StoryRun.h): a folder of its own for its data, and a clock
    //  that skips waiting. Before the first thread and the first path.
    const std::optional<std::string> story_run_folder = AIPlaysAll::story_run_folder(argc, argv);
    if (story_run_folder && !AIPlaysAll::prepare_story_run(*story_run_folder)){
        return 2;
    }

    //  A run of the tests does not report itself to the overview, does not
    //  start other processes and does not take the lock of its installation.
    {
        bool test_run = story_run_folder.has_value();
        for (int i = 1; i < argc; i++){
            if (strcmp(argv[i], AIPlaysAll::UI_SCREENSHOTS_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::SETUP_TEST_OPTION) == 0 ||
                strcmp(argv[i], "--new-design-pictures") == 0 ||
                strcmp(argv[i], AIPlaysAll::LANGUAGE_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::INTRO_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::TUTORIAL_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::INSTANCE_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::INSTANCES_HUB_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::CLOSING_TEST_CHILD_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::EMBED_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::EMBED_PROBE_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::MOBILE_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::PACKAGES_TEST_OPTION) == 0 ||
                //  (Also while the program is open: it only looks.)
                strcmp(argv[i], AIPlaysAll::SELF_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::CRASH_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::WINDOW_TEST_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::WINDOW_TEST_WINDOW_OPTION) == 0 ||
                strcmp(argv[i], "--command-line-test-mode") == 0
            ){
                test_run = true;
            }
        }
        AIPlaysAll::set_test_run(test_run);
        for (int i = 1; i < argc; i++){
            if (strcmp(argv[i], AIPlaysAll::NO_DEVICES_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::HOST_TEST_OPTION) == 0
            ){
                AIPlaysAll::set_keep_off_devices();
            }
        }
    }

    //  Windows shuts down or restarts (an update): a program that runs is
    //  started again at the next start (AIPlaysAll_Resume.h).
    AIPlaysAll::watch_session_end();

    //  The folder of an installation that is not the first is made before the
    //  log is: the log is in it.
    Filesystem::create_directories(Filesystem::Path(RUNTIME_BASE_PATH()));

    //  A crash leaves Debug/Crash-<time>/ (what happened, the stack, the end of
    //  the log, a minidump), which the next start offers to copy for Claude
    //  (AIPlaysAll_CrashReport.h). In place of Pokemon Automation's handler
    //  (ProgramDumper), whose reports in ErrorReportsLocal are only sent by
    //  their official builds.
    AIPlaysAll::install_crash_reporting(
        RUNTIME_BASE_PATH() + "Debug/",
        USER_FILE_PATH() + Filesystem::application_binary_name().stem().string() +
            (AIPlaysAll::is_overview_process() ? "-Installations" : "") + ".log",
        PROGRAM_BUILD
    );

    // Parse command line args:
    const CommandLineParsedArgs args = parse_command_line_args(argc, argv);

#ifdef PA_DPP
    // Configure OpenSSL before DPP or background tasks create a TLS context.
    std::string dpp_cert_message;
    bool dpp_cert_error = false;
    {
        const std::string cert_env = qgetenv("SSL_CERT_FILE").toStdString();
        const bool use_bundled_cert = cert_env.empty();
        const std::string cert_path = use_bundled_cert
            ? (Filesystem::application_binary_directory() / Filesystem::Path("dpp-cacert.pem")).string_slash_normalized()
            : cert_env;
        FileIO cert_file;
        if (!cert_file.open(Filesystem::Path(cert_path), FileMode::READ | FileMode::BINARY)){
            const std::string error = std::error_code(errno, std::generic_category()).message();
            dpp_cert_error = true;
            dpp_cert_message = "DPP CA certificate bundle cannot be read: " + cert_path +
                " (" + error + "). Discord bot connections may fail.";
        }else{
            if (use_bundled_cert){
                dpp_cert_error = !qputenv("SSL_CERT_FILE", cert_path.c_str());
#ifdef _WIN32
                // OpenSSL uses the release CRT even when Qt uses the debug CRT.
                // Set both environment copies so OpenSSL can find the bundle.
                const HMODULE crt = LoadLibraryExW(L"ucrtbase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                ScopeExit unload_crt([crt]{
                    if (crt){
                        FreeLibrary(crt);
                    }
                });
                using PutEnv = int (__cdecl *)(const char*, const char*);
                const PutEnv openssl_putenv = crt
                    ? reinterpret_cast<PutEnv>(GetProcAddress(crt, "_putenv_s"))
                    : nullptr;
                dpp_cert_error = dpp_cert_error ||
                    !openssl_putenv || openssl_putenv("SSL_CERT_FILE", cert_path.c_str()) != 0;
#endif
            }
            dpp_cert_message = dpp_cert_error
                ? "Failed to set SSL_CERT_FILE for DPP: " + cert_path
                : "DPP CA certificate bundle: " + cert_path;
        }
    }
#endif

    {
        const std::string qml_import_path =
            (Filesystem::application_binary_directory() / Filesystem::Path("qml")).string_slash_normalized();
        qputenv("QML_IMPORT_PATH", qml_import_path.c_str());
    }

    GlobalOutputRedirector redirect_stdout(std::cout, "stdout", Color());
    GlobalOutputRedirector redirect_stderr(std::cerr, "stderr", COLOR_RED);

    {
        MultiOutputLogger& logger = global_multi_logger();
        logger.add_listener(global_last_log_history());
        if (!args.disable_file_logger){
            logger.add_listener(global_file_logger());
        }
    }

    Logger& logger = global_logger_tagged();

    logger.log("================================================================================");
    logger.log("Starting Program...");
    logger.log("Current path: " + Filesystem::current_path().string_slash_normalized());
    logger.log("Executable path: " + Filesystem::application_binary_directory().string_slash_normalized());
    logger.log("Installation: " + AIPlaysAll::current_instance() + (AIPlaysAll::is_overview_process() ? " (the overview of the installations)" : ""));
    logger.log("Program setting folder: " + SETTINGS_PATH());
    logger.log("Program resources folder: " + RESOURCE_PATH());
#ifdef PA_DPP
    logger.log(dpp_cert_message, dpp_cert_error ? COLOR_RED : Color());
#endif

    qRegisterMetaType<size_t>("size_t");
    qRegisterMetaType<uint8_t>("uint8_t");
    qRegisterMetaType<std::string>("std::string");
    qRegisterMetaType<Resolution>("Resolution");

#if defined(__linux) || defined(__APPLE__)
    // By default Qt uses native menubar but this only works on Windows.
    // We use menubar in our ButtonDiagram window to choose which controller's button mapping image to show.
    // So we fix it by don't using native menubar on non-Windows OS.
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeMenuBar);
#endif

//#if QT_VERSION_MAJOR == 5 // AA_EnableHighDpiScaling is deprecated in Qt6
//    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
//#endif

    Filesystem::create_directories(Filesystem::Path(SETTINGS_PATH()));
    Filesystem::create_directories(Filesystem::Path(SCREENSHOTS_PATH()));



    ScopeExit cleanup([]{
#ifdef PA_SDL
        global_gamepad_tracker().stop();
#endif
        SerialPortPoller::instance().stop();
        GlobalMediaServices::instance().stop();
    });

    //  Several novice developers struggled to build and run the program due to missing Resources folder.
    //  Add this check to pop a message box when Resources folder is missing.
    if (!check_resource_folder(logger)){
        return 1;
    }

    //  Pokemon Automation's files are not in the package: the program fetches
    //  them from Pokemon Automation (AIPlaysAll_Packages.h). The test of that
    //  fetches all of them and checks each, without a window.
    for (int i = 1; i < argc; i++){
        if (strcmp(argv[i], AIPlaysAll::PACKAGES_TEST_OPTION) == 0){
            return AIPlaysAll::run_packages_test(application, argc, argv);
        }
    }
    //  An installation that was started on its own ("--installation <id>" and
    //  nothing more: how an update starts the program again) goes in the main
    //  window instead of making a window of its own (AIPlaysAll_Host.h). In build
    //  0.2.0.167 it was a second window, next to one of the installations.
    if (AIPlaysAll::hand_installation_to_host(argc, argv)){
        return 0;
    }
    //  Else they are fetched in the background while the intro and the setup
    //  run; the program waits for them only where they are needed (below,
    //  before the main window). Not for the tests and not for the overview of
    //  the installations, which reads none of them.
    if (!AIPlaysAll::is_test_run() && !AIPlaysAll::is_overview_process()){
        AIPlaysAll::start_packages_download(logger);
    }
    ScopeExit stop_packages([]{
        AIPlaysAll::stop_packages_download();
    });

    //  An installation runs once: starting one that already runs shows the
    //  overview of the installations instead (where it can be opened, and a new
    //  one made). Nothing of it is read or written first. Not for the tests, and
    //  not for the overview itself, which has its own way of being once.
    std::unique_ptr<AIPlaysAll::InstanceGuard> instance_guard;
    std::unique_ptr<AIPlaysAll::InstanceLink> instance_link;
    if (!AIPlaysAll::is_test_run() && !AIPlaysAll::is_overview_process()){
        const std::string scratch = AIPlaysAll::shared_base_path();
        instance_guard = std::make_unique<AIPlaysAll::InstanceGuard>(
            QString::fromStdString(AIPlaysAll::instance_meta_path(scratch, AIPlaysAll::current_instance()))
        );
        if (!instance_guard->acquired()){
            logger.log(
                "Installation " + AIPlaysAll::current_instance() + " runs already: showing the overview of the installations.",
                COLOR_BLUE
            );
            AIPlaysAll::show_instances_overview();
            return 0;
        }
        //  The overview asks it to come forward on this connection.
        instance_link = std::make_unique<AIPlaysAll::InstanceLink>(
            AIPlaysAll::instance_link_name(scratch, QString::fromStdString("i" + AIPlaysAll::current_instance())),
            [](const QString& command){
                if (command == "show"){
                    AIPlaysAll::bring_instance_forward();
                }else if (command == "close"){
                    AIPlaysAll::close_instance_windows();
                }else if (command.startsWith("room ")){
                    //  The new look: another window asks for one of the rooms.
                    const QString room = command.mid(5);
                    QTimer::singleShot(0, qApp, [room]{
                        AIPlaysAll::show_room(room);
                    });
                }else if (command == AIPlaysAll::CLOSE_IF_IDLE_COMMAND){
                    //  Later, not inside the answer: the main window waits for it.
                    QTimer::singleShot(0, qApp, []{
                        AIPlaysAll::handle_close_if_idle();
                    });
                }else if (command == AIPlaysAll::STOP_PROGRAM_COMMAND){
                    QTimer::singleShot(0, qApp, []{
                        global_logger_tagged().log("Installations: Stop was pressed for this one in another window.", COLOR_BLUE);
                        AIPlaysAll::stop_room_program();
                    });
                }else if (command == AIPlaysAll::CardClaim::RELEASE_CARD_COMMAND){
                    //  A program in another installation needs the capture
                    //  card that this one only shows (AIPlaysAll_CardClaim.h).
                    QTimer::singleShot(0, qApp, []{
                        AIPlaysAll::CardClaim::handle_release_request();
                    });
                }
            }
        );
    }

    //  Read program settings from json file: AIPlaysAll-Settings.json (named
    //  after the program; the settings of SerialPrograms-Settings.json are taken
    //  over at the first start).
    if (!settings_taken_over_from().empty()){
        logger.log(
            "Settings: taken over from " + settings_taken_over_from() +
            " (the file of Pokemon Automation's program). The old file is still there.",
            COLOR_BLUE
        );
    }
    //  A new installation has no settings file yet: that is no error to show.
    if (!QFileInfo::exists(QString::fromStdString(PROGRAM_SETTING_JSON_PATH()))){
        logger.log("Settings: none yet (a new installation): the defaults are used.", COLOR_BLUE);
    }else{
        try{
            PERSISTENT_SETTINGS().read();
        }catch (const FileException& error){
            logger.log(error.message(), COLOR_RED);
        }catch (const ParseException& error){
            logger.log(error.message(), COLOR_RED);
        }
    }

    //  AIPlaysAll: Qt's own threads (it makes pictures smaller on them, for
    //  the window) at normal priority. They took the priority of the window's
    //  thread (High), and drawing then went before everything else on the PC
    //  (11 December 2026: five threads of the main window at Highest). The
    //  main window only shows the overview: its own thread is normal too.
    QThreadPool::globalInstance()->setThreadPriority(QThread::NormalPriority);
    if (AIPlaysAll::is_overview_process()){
        QThread::currentThread()->setPriority(QThread::NormalPriority);
    }

    //  AIPlaysAll: the look, the language and "Start with Windows" are the same
    //  in every installation.
    AIPlaysAll::start_shared_settings();

    //  The theme, before any window is made. Settings that were saved have
    //  applied it when they were read; a new installation has nothing to
    //  read. Not in the main window's constructor: a change of style sends
    //  an event to every widget, also to a window that is still being made.
    apply_current_theme();
    //  The picture of your own behind the screens, also for the setup.
    apply_custom_background(GlobalSettings::instance().WALLPAPER);

    //  The intro: the short film with the two Joy-Cons. Not in the tests
    //  (nobody is there to watch it) and not when the setting or --no-intro
    //  turns it off. It plays on the screen of the setup (see below), so that
    //  the film goes over into the first question without a window opening or
    //  closing in between. The test of the intro itself decodes the film
    //  without a window.
    //  (Not for an installation that is not the first: the film was seen. It
    //  starts at once with the setup.)
    bool play_intro = GlobalSettings::instance().PLAY_INTRO && AIPlaysAll::is_main_instance();
    //  A program ran when the program was ended (a crash, a power cut, a
    //  restart of the computer) and is to be started again: its page comes
    //  at once, without the intro (AIPlaysAll_Resume.h). And Windows starts
    //  the program at sign-in, or not, as installation 1's setting says.
    if (!AIPlaysAll::is_test_run() && !AIPlaysAll::is_overview_process()){
        if (AIPlaysAll::prepare_resume_at_start(GlobalSettings::instance().RESUME_AFTER_RESTART)){
            play_intro = false;
        }
        AIPlaysAll::set_start_with_windows(GlobalSettings::instance().START_WITH_WINDOWS);
    }
    //  The test of typing in the main window (--embed-test): the program itself, in a window it was given, with its
    //  settings open at once (no intro, no setup).
    const bool settings_probe = AIPlaysAll::is_embed_settings_probe(argc, argv);
    if (settings_probe || story_run_folder){
        play_intro = false;
    }
    {
        bool intro_test = false;
        bool tutorial_test = false;
        for (int i = 1; i < argc; i++){
            if (strcmp(argv[i], AIPlaysAll::NO_INTRO_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::UI_SCREENSHOTS_OPTION) == 0 ||
                strcmp(argv[i], "--command-line-test-mode") == 0
            ){
                play_intro = false;
            }
            if (strcmp(argv[i], AIPlaysAll::INTRO_TEST_OPTION) == 0){
                intro_test = true;
            }
            if (strcmp(argv[i], AIPlaysAll::TUTORIAL_TEST_OPTION) == 0){
                tutorial_test = true;
            }
        }
        if (intro_test){
            return AIPlaysAll::run_intro_test(application);
        }
        if (tutorial_test){
            //  What it found goes in the log, where the workflow reads it.
            QStringList report;
            const int code = AIPlaysAll::run_tutorial_test(application, report);
            Logger& test_logger = global_logger_tagged();
            for (const QString& line : report){
                test_logger.log(line.toStdString(), Color());
            }
            return code;
        }
    }

    //  The language: put into use now, before any window is made. The setup
    //  (the language, then the microcontroller) is asked once, on the screen
    //  of the intro. Not in the tests (nobody is there to answer).
    {
        bool ask_setup = true;
        bool language_test = false;
        bool setup_test = false;
        bool instance_test = false;
        bool hub_test = false;
        bool embed_test = false;
        bool embed_probe = false;
        bool host_test = false;
        bool mobile_test = false;
        QString mobile_folder;
        QString setup_folder;
        QString hub_folder;
        QString embed_folder;
        QString host_folder;
        for (int i = 1; i < argc; i++){
            if (strcmp(argv[i], AIPlaysAll::INSTANCE_TEST_OPTION) == 0){
                instance_test = true;
            }
            if (strcmp(argv[i], AIPlaysAll::EMBED_PROBE_OPTION) == 0){
                embed_probe = true;
            }
            if (strcmp(argv[i], AIPlaysAll::MOBILE_TEST_OPTION) == 0){
                mobile_test = true;
                ask_setup = false;
                if (i + 1 < argc){
                    mobile_folder = QString::fromLocal8Bit(argv[i + 1]);
                }
            }
            if (strcmp(argv[i], AIPlaysAll::HOST_TEST_OPTION) == 0){
                host_test = true;
                ask_setup = false;
                if (i + 1 < argc){
                    host_folder = QString::fromLocal8Bit(argv[i + 1]);
                }
            }
            if (strcmp(argv[i], AIPlaysAll::EMBED_TEST_OPTION) == 0){
                embed_test = true;
                if (i + 1 < argc){
                    embed_folder = QString::fromLocal8Bit(argv[i + 1]);
                }
            }
            if (strcmp(argv[i], AIPlaysAll::INSTANCES_HUB_TEST_OPTION) == 0){
                hub_test = true;
                if (i + 1 < argc){
                    hub_folder = QString::fromLocal8Bit(argv[i + 1]);
                }
            }
            if (strcmp(argv[i], AIPlaysAll::NO_LANGUAGE_PROMPT_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::UI_SCREENSHOTS_OPTION) == 0 ||
                strcmp(argv[i], AIPlaysAll::INTRO_TEST_OPTION) == 0 ||
                strcmp(argv[i], "--command-line-test-mode") == 0
            ){
                ask_setup = false;
            }
            if (strcmp(argv[i], AIPlaysAll::LANGUAGE_TEST_OPTION) == 0){
                language_test = true;
            }
            if (strcmp(argv[i], AIPlaysAll::SETUP_TEST_OPTION) == 0){
                setup_test = true;
                if (i + 1 < argc){
                    setup_folder = QString::fromLocal8Bit(argv[i + 1]);
                }
            }
        }
        if (settings_probe){
            embed_probe = false;
            ask_setup = false;
        }
        if (story_run_folder){
            ask_setup = false;
        }
        if (language_test){
            return AIPlaysAll::run_language_test(application);
        }
        AIPlaysAll::install_language_support(application);
        if (setup_test){
            return AIPlaysAll::run_setup_test(application, setup_folder);
        }
        //  "--new-design-pictures <folder>": every room of the new look with
        //  sample consoles, as pictures (AIPlaysAll_NewRooms.h).
        for (int i = 1; i + 1 < argc; i++){
            if (strcmp(argv[i], "--new-design-pictures") == 0){
                AIPlaysAll::SetupRequest request;
                std::string error;
                describe_all_games(request.games, &error, &request.programs);
                return AIPlaysAll::run_new_design_pictures(application, QString::fromLocal8Bit(argv[i + 1]), request);
            }
        }
        //  The tests of the installations, and the overview of them: a process
        //  of its own that shows the miniatures (see AIPlaysAll_Instances.h).
        if (instance_test){
            return AIPlaysAll::run_instance_test(application);
        }
        if (AIPlaysAll::is_closing_test_child(argc, argv)){
            return AIPlaysAll::run_closing_test_child(argc, argv);
        }
        if (hub_test){
            return AIPlaysAll::run_instances_hub(application, hub_folder);
        }
        //  The self-test of the setup, without a window: a report and an exit
        //  code, for Claude Code and the workflow (AIPlaysAll_Checkup.h).
        AIPlaysAll::add_more_checkups();
        if (AIPlaysAll::is_self_test(argc, argv)){
            return AIPlaysAll::run_self_test(application, argc, argv);
        }
        //  The test of the crash report: the program crashes on purpose, three
        //  ways, in a process of its own each time.
        if (AIPlaysAll::is_crash_test(argc, argv)){
            return AIPlaysAll::run_crash_test(argc, argv);
        }
        //  The connection to a phone through its agent, against the agent
        //  of Mobile/agent with a phone that is not there.
        if (mobile_test){
            return AIPlaysAll::run_mobile_test(application, mobile_folder);
        }
        //  A window on this computer as the video input, with a window of
        //  another process (this one is also that window).
        if (AIPlaysAll::is_window_test(argc, argv)){
            return AIPlaysAll::run_window_test(application, argc, argv);
        }
        //  The proof of the embedding: a window in a window of another process.
        if (embed_probe){
            return AIPlaysAll::run_embed_probe(application);
        }
        if (embed_test){
            return AIPlaysAll::run_embed_test(application, embed_folder);
        }
        //  The main window, with the installations in it, as a person uses it.
        if (host_test){
            return AIPlaysAll::run_host_test(application, host_folder);
        }
        if (AIPlaysAll::is_overview_process()){
            //  Windows may start the main window again after a restart for an
            //  update, when the program is to go on then (and Windows does not
            //  start it at sign-in already).
            if (AIPlaysAll::is_host()){
                AIPlaysAll::register_restart_with_windows(
                    GlobalSettings::instance().RESUME_AFTER_RESTART && !GlobalSettings::instance().START_WITH_WINDOWS
                );
            }
            return AIPlaysAll::run_instances_hub(application, QString());
        }
        //  The last starts of this build did not get as far as a minute of its
        //  window (a crash at the start): offer to go back to the build before
        //  the last update (AIPlaysAll_Rollback.h). Installation 1 only.
        if (!settings_probe && AIPlaysAll::is_main_instance() &&
            AIPlaysAll::offer_rollback_at_start(QString::fromStdString(PROGRAM_BUILD))
        ){
            return 0;
        }
        //  First a newer build, before the intro and the setup: when the start
        //  of a build is broken (build 110 stayed black in its intro), the update
        //  that fixes it can still come in (AIPlaysAll_UpdateDialog.h).
        if (!settings_probe && AIPlaysAll::update_before_start(
            QString::fromStdString(PROJECT_HOME_URL), QString::fromStdString(PROGRAM_BUILD)
        )){
            return 0;
        }
        //  The setup ends with the choice of a game: these are the games.
        AIPlaysAll::set_game_lister([](std::vector<AIPlaysAll::HomeGame>& games, std::vector<AIPlaysAll::HomeProgram>& programs){
            std::string error;
            describe_all_games(games, &error, &programs);
            if (!error.empty()){
                global_logger_tagged().log("Setup: the games could not be listed: " + error, COLOR_RED);
            }
        });
        //  The options of a program, as the widgets that its page has, for the
        //  panel next to the list of programs.
        AIPlaysAll::set_options_maker([](QWidget* parent, int game, const QString& program){
            return make_setup_options(parent, game, program);
        });
        //  And as text, for the debug report of that page.
        AIPlaysAll::set_options_texter([](int game, const QString& program){
            return setup_options_text(game, program);
        });
        //  The test of the interface also checks that the games can be listed
        //  now, before the main window is made, as the setup needs.
        for (int i = 1; i < argc; i++){
            if (strcmp(argv[i], AIPlaysAll::UI_SCREENSHOTS_OPTION) == 0){
                global_logger_tagged().log(
                    "Setup: the games before the window: " + std::to_string(AIPlaysAll::count_games_for_setup()) + "."
                );
                global_logger_tagged().log(
                    "Setup: the programs before the window: " + std::to_string(AIPlaysAll::count_programs_for_setup()) + "."
                );
                global_logger_tagged().log(
                    "Setup: the options before the window: " + std::to_string(AIPlaysAll::count_options_for_setup()) + "."
                );
            }
        }
        //  The intro and the setup: one screen. It stays up until the main
        //  window is shown (see below).
        AIPlaysAll::show_start_screens(play_intro, ask_setup);
    }

    //  Pokemon Automation's files must be there before the panels and the
    //  main window read them. Usually the download is done during the intro
    //  and the setup; if not, a small window shows how far it is.
    if (!AIPlaysAll::wait_for_packages(true)){
        logger.log("Pokemon Automation's files are missing and the user chose to close the program.", COLOR_ORANGE);
        AIPlaysAll::release_setup_curtain();
        return 0;
    }

    //  Load the Switch framework settings now, not only when their panel is opened.
    OptionsPanelWrapper<NintendoSwitch::ConsoleSettingsPanel>().make_panel()->load_json_from_global();

    //  Preload a bunch of stuff now so they are ready later.
    SerialPortPoller::instance().ports();
    get_all_cameras();

    //  Force all the Qt thread pools to be constructed now on the main thread.
    GlobalThreadPools::qt_worker_threadpool();
    GlobalThreadPools::qt_event_threadpool();

    if (story_run_folder){
        return AIPlaysAll::run_story(application);
    }

    // Handle command line args
    if (args.command_line_test_mode){
        GlobalSettings::instance().COMMAND_LINE_TEST_MODE = true;
    }
   
    if (args.test_substring_missing_value){
        global_logger_command_line().error("--test-substring requires a value");
        return 1;
    }
    if (args.ui_screenshots_missing_value){
        global_logger_command_line().log(std::string(AIPlaysAll::UI_SCREENSHOTS_OPTION) + " requires a folder", COLOR_RED);
        return 1;
    }
    if (args.log_level_missing_value){
        global_logger_command_line().error("--log-level requires a value, one of: " + all_log_level_names());
        return 1;
    }
    if (!args.log_level_name.empty()){
        //  Which log lines the command-line tests print, e.g. "verbose" to also print every OCR read.
        const std::optional<LogLevel> log_level = parse_log_level(args.log_level_name);
        if (!log_level){
            global_logger_command_line().error(
                "Unknown --log-level \"" + args.log_level_name + "\". Use one of: " + all_log_level_names()
            );
            return 1;
        }
        set_command_line_log_level(*log_level);
    }
    if (args.mcp_port_missing_value){
        global_logger_command_line().error("--mcp-port requires a port number");
        return 1;
    }
    //  AIPlaysAll: empty when "--mcp-port" was not given (the port is then the
    //  one of the settings, AIPlaysAll/AIPlaysAll_PaMcpServer.h).
    std::optional<uint16_t> mcp_port;
    if (!args.mcp_port_text.empty()){
        const std::optional<uint16_t> parsed_port = parse_mcp_port(args.mcp_port_text);
        if (!parsed_port){
            global_logger_command_line().error(
                "Invalid --mcp-port \"" + args.mcp_port_text + "\". Use a number from 1 to 65535."
            );
            return 1;
        }
        mcp_port = parsed_port;
    }

    if (GlobalSettings::instance().COMMAND_LINE_TEST_MODE){
        return run_command_line_tests(args.augment_test_color_distortions, args.test_substring);
    }

    //  Check whether the hardware is powerful enough to run this program.
    //  (Not for the test of the interface: nobody is there to answer a
    //  message box, and it runs no program.)
    //  (Nor in an installation that runs in the main window: that window
    //  asks, once, before it opens, since a message of this check would be a
    //  window of its own, outside the main window.)
    if (args.ui_screenshots_folder.empty() && !AIPlaysAll::is_embedded() && !check_hardware()){
        return 1;
    }

    //  No check for a new version: that check is for Pokemon Automation's
    //  own releases, not for this fork's builds.

    set_working_directory();

    //  Run this asynchronously to we don't block startup.
    AsyncTask task = send_all_unsent_reports(logger, true);



    Integration::DiscordIntegrationSettingsOption& discord_settings = GlobalSettings::instance().DISCORD->integration;
    if (discord_settings.run_on_start){
#ifdef PA_DPP
        Integration::DppClient::Client::instance().connect();
#endif
        discord_settings.on_config_value_changed(nullptr);
    }

#ifdef PA_SOCIAL_SDK
    if (GlobalSettings::instance().RICH_PRESENCE){
        Integration::DiscordSocialSDK::DiscordSocial::instance().run();
    }
#endif


#ifdef PA_SDL
    global_gamepad_tracker().start();
#endif

    //  The MCP server lets AI agents control the Switch. AIPlaysAll: the option
    //  "MCP server for AI agents" in the settings turns it on and off (Pokemon
    //  Automation's checkbox is in a sidebar this window does not have). With
    //  "--mcp", it runs from launch; if it fails to start, the error is in the
    //  log and the app runs on without it.
    AIPlaysAll::start_pa_mcp_server(args.start_mcp_server, mcp_port);

    //  The window is the screens of the setup (the games, the programs, the
    //  program itself). The test of the interface goes through this window
    //  with a clock of its own, then through one that its pictures drive.
    std::unique_ptr<MainWindow> window = std::make_unique<MainWindow>();
    MainWindow& w = *window;
    //  An installation in the main window: its window is a child of that.
    if (AIPlaysAll::is_embedded()){
        if (!AIPlaysAll::embed_instance_window(&w)){
            global_logger_tagged().log(
                "Embedding: the main window could not be put in the window of the overview (" +
                std::to_string((unsigned long long)AIPlaysAll::embed_parent()) + "): it is a window of its own.", COLOR_RED
            );
        }
        //  The fields of the main window (the search of the settings, the options of a program) get the keyboard when
        //  they are clicked, as the pages of the setup do: without it the keys went to the overview's window.
        AIPlaysAll::keyboard_on_click(&w);
        if (settings_probe){
            AIPlaysAll::start_embed_settings_probe();
            QMetaObject::invokeMethod(&w, [&w]{
                w.show_settings();
            }, Qt::QueuedConnection);
        }
    }
    if (!args.ui_screenshots_folder.empty()){
        //  The test of the interface draws the window without putting it
        //  on the screen: the screen of a build machine is small, and a
        //  window on the screen cannot be larger than it.
        w.setAttribute(Qt::WA_DontShowOnScreen, true);
    }
    w.show();
    w.raise(); // bring the window to front on macOS
    //  An installation in the main window: the keyboard is taken for this window once it is up (the screen at the
    //  start, that had it, is gone; in v0.2.0.82 nothing could be typed in the settings that were opened from there).
    if (AIPlaysAll::is_embedded()){
        QTimer::singleShot(300, &w, [&w]{
            AIPlaysAll::take_keyboard(&w);
        });
    }
    set_permissions(w);
    //  The screen of the intro and the setup goes now, over the window.
    AIPlaysAll::release_setup_curtain();

    //  The test of the interface: pictures of every page, then exit. The
    //  settings are not written, since the test changes the theme.
    if (!args.ui_screenshots_folder.empty()){
        AIPlaysAll::stop_pa_mcp_server();
        const int window_code = AIPlaysAll::run_ui_screenshots(application, w, args.ui_screenshots_folder);
        window.reset();
        const int app_code = AIPlaysAll::run_app_screenshots(application, args.ui_screenshots_folder + "/app");
        return window_code != 0 ? window_code : app_code;
    }

    //  When the last run crashed: offer its report, once the window is up.
    if (!AIPlaysAll::is_test_run() && !settings_probe){
        QTimer::singleShot(1500, &w, [&w]{
            AIPlaysAll::offer_last_crash(&w, QString::fromStdString(RUNTIME_BASE_PATH() + "Debug"));
        });
    }

    //  A minute with the window up: this start of the build went well
    //  (AIPlaysAll_Rollback.h).
    QTimer::singleShot(AIPlaysAll::START_WELL_AFTER_MS, &w, []{
        AIPlaysAll::start_went_well();
    });

    //  The memory of the program in the log every 10 minutes, with a warning
    //  when it keeps on growing (long streams; AIPlaysAll_MemoryWatch.h).
    AIPlaysAll::start_memory_watch();

    //  Copies of the saves of a modded Switch, when that is on in the settings
    //  (AIPlaysAll_SwitchSaves.h).
    if (!AIPlaysAll::is_test_run() && !settings_probe){
        AIPlaysAll::SwitchSaves::start();
    }

    const int ret = application.exec();

    //  Closed normally: no program is to start again at the next start (unless
    //  Windows is shutting down), and the start of this build went well.
    AIPlaysAll::closing_normally();
    AIPlaysAll::start_went_well();

    AIPlaysAll::SwitchSaves::stop();

    //  The built-in mGBA stops (the game's own save is written).
    AIPlaysAll::stop_builtin_mgba();

    //  The overview sees that it does not run any more.
    AIPlaysAll::clear_instance_report();

    //  Write program settings back to the json file.
    std::cout << "Saving Settings..." << std::endl;
    PERSISTENT_SETTINGS().write();

    AIPlaysAll::stop_pa_mcp_server();

    return ret;
}


int main(int argc, char *argv[]){
#if 0
    // Retrieve and store program name
    set_program_path(argv[0]);
#endif

    //  The test of the crash report (AIPlaysAll_CrashReport.h): this process
    //  only crashes, on purpose, before anything else of the program runs.
    if (AIPlaysAll::is_crash_child(argc, argv)){
        return AIPlaysAll::run_crash_child(argc, argv);
    }

    //  The new build of an update, started by the old one to put itself in
    //  its place (AIPlaysAll_Updater.h): nothing else of the program runs.
    if (AIPlaysAll::is_apply_update(argc, argv)){
        return AIPlaysAll::run_apply_update(argc, argv);
    }

    //  What this build makes of a file of repairs for the screens of a game
    //  (docs/RECOGNITION.md): nothing else of the program runs either.
    if (AIPlaysAll::is_recognition_try(argc, argv)){
        return AIPlaysAll::run_recognition_try(argc, argv);
    }

    //  Started by Windows (at sign-in, or again after an update): the folder of
    //  the data first (AIPlaysAll_Resume.h).
    AIPlaysAll::apply_start_in(argc, argv);

    //  Whether this is the main window (the overview with the installations in it)
    //  and whether this is an installation in one: before any folder is asked for.
    AIPlaysAll::read_host_options(argc, argv);
    //  Which installation this is: before any folder of the program is asked for.
    {
        QString error;
        if (!AIPlaysAll::read_instance_options(argc, argv, &error)){
            std::cerr << error.toStdString() << std::endl;
            return 1;
        }
        AIPlaysAll::read_embed_options(argc, argv);
    }

    //  What Qt 6.12.1 does wrong and can be told not to.
    AIPlaysAll::work_around_qt_faults();

#if defined(__linux__)
    // Qt multimedia, default to gstreamer to prevent flickering
    // Easier than the alternative which is compiling qt6multimedia with QT_DEFAULT_MEDIA_BACKEND
    // See: https://doc.qt.io/qt-6.5/qtmultimedia-index.html
    //  AIPlaysAll: only when Qt has that backend and it loads. Qt's own builds (aqtinstall,
    //  and so the AppImage) ship only the FFmpeg backend on Linux; forcing
    //  gstreamer there left no media player at all (no films, no sound).
    if (qEnvironmentVariableIsEmpty("QT_MEDIA_BACKEND")){
        QStringList folders{QLibraryInfo::path(QLibraryInfo::PluginsPath)};
        for (const QString& folder : qEnvironmentVariable("QT_PLUGIN_PATH").split(':', Qt::SkipEmptyParts)){
            folders.append(folder);
        }
        const QString exe_folder = QFileInfo(QStringLiteral("/proc/self/exe")).canonicalPath();
        if (!exe_folder.isEmpty()){
            folders.append(exe_folder + "/plugins");
            folders.append(exe_folder + "/../plugins");
        }
        for (const QString& folder : folders){
            //  Only a plugin that loads: Qt for ARM ships the gstreamer plugin
            //  without the GStreamer libraries it needs.
            const QString plugin = folder + "/multimedia/libgstreamermediaplugin.so";
            if (QFileInfo::exists(plugin)){
                QLibrary library(plugin);
                if (library.load()){
                    qputenv("QT_MEDIA_BACKEND", "gstreamer");
                    break;
                }
            }
        }
    }
#endif

    //  So far, this is only needed on Mac where static initialization is fucked up.
    PokemonAutomation::register_all_statics();

    setup_crash_handler();

    int ret = run_program(argc, argv);

    //  AIPlaysAll: the window is gone and everything is saved. Whatever hangs
    //  below, the process ends: one that stays keeps its capture card, its board
    //  and its log from the next one. (Not in a run of the tests: there it shows.)
    if (!AIPlaysAll::is_test_run()){
        AIPlaysAll::end_process_after(std::chrono::seconds(20), ret);
    }

#ifdef PA_SOCIAL_SDK
    Integration::DiscordSocialSDK::DiscordSocial::instance().stop();
#endif

#ifdef PA_DPP
    Integration::DppClient::Client::instance().stop();
#endif

    //  We must clear the OCR cache or it will crash on Linux when the library
    //  unloads before the cache is destructed from static memory.
    OCR::clear_ocr_cache();

    //  Stop the controllers.
    global_input_stop();

    //  Stop misc. services.
    Integration::DiscordWebhook::DiscordWebhookSender::instance().stop();
    SystemSleepController::instance().stop();
    global_periodic_runner().stop();
    global_watchdog().stop();
    global_file_logger().stop();

//
//  Workaround Qt 6.9 thread-adoption bug on Windows.
//      https://github.com/PokemonAutomation/Arduino-Source/issues/570
//      https://bugreports.qt.io/browse/QTBUG-131892
//
//  Joining threads on Qt 6.9+ Windows will hang!
//
//  Command-line test mode gets the same exit treatment: the tests are
//  done by the time we get here, nothing after this needs the thread
//  pools, and skipping the joins avoids a hang with no diagnostics when
//  a thread is still inside a task that never finishes.
//
#ifdef PA_ENABLE_QT_ADOPTION_WORKAROUND
    std::cout << "Qt6.9 bug workaround: std::quick_exit() to avoid thread join hangs." << std::endl;
    std::quick_exit(ret);
#else
    if (GlobalSettings::instance().COMMAND_LINE_TEST_MODE){
        std::cout << "Command-line test mode: std::quick_exit() to avoid thread join hangs." << std::endl;
        std::quick_exit(ret);
    }
#endif

    //  Force stop the thread pools.
    //  This is where all the threads in the program are joined.
    PokemonAutomation::GlobalThreadPools::computation_realtime().stop();
    PokemonAutomation::GlobalThreadPools::computation_normal().stop();
    PokemonAutomation::GlobalThreadPools::unlimited_realtime().stop();
    PokemonAutomation::GlobalThreadPools::unlimited_normal().stop();
    PokemonAutomation::global_dispatcher.stop();

    GlobalThreadPools::qt_worker_threadpool().stop();
    GlobalThreadPools::qt_event_threadpool().stop();

    std::cout << "Exiting main()..." << std::endl;

    return ret;
}
