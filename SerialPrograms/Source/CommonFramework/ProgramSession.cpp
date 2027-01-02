/*  Program Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <future>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PanicDump.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Exceptions/FatalProgramException.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Options/Environment/SleepSuppressOption.h"
#include "CommonFramework/ProgramSession.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_Discord.h"
#include "AIPlaysAll/AIPlaysAll_DirectStream.h"
#include "AIPlaysAll/AIPlaysAll_ErrorHelp.h"
#include "AIPlaysAll/AIPlaysAll_GraphicsWatch.h"
#include "AIPlaysAll/AIPlaysAll_RunStats.h"
#include "CommonFramework/ProgramStats/StatsDatabase.h"
#include "CommonFramework/Notifications/ProgramInfo.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/Panels/ProgramDescriptor.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/ResourceDownload/ProgramMissingResourceTracker.h"
#include "CommonFramework/ResourceDownload/GlobalResourceDownloadManager.h"
#include "CommonFramework/ResourceDownload/ResourceDownloadHelpers.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/AIPlaysAll_TextFinder.h"
#include "AIPlaysAll/AIPlaysAll_TimeLeft.h"
#include "AIPlaysAll/AIPlaysAll_VideoMessages.h"

namespace PokemonAutomation{



ProgramSession::RunningProgramScope::RunningProgramScope(ProgramSession& session)
    : m_session(session)
{
    std::lock_guard<Mutex> lg(session.m_lock);
    if (session.m_scope != nullptr){
        throw InternalProgramError(
            &session.m_logger,
            PA_CURRENT_FUNCTION,
            "Program is already running."
        );
    }
    session.m_scope = &m_scope;
    if (session.m_stop_early){
        m_scope.cancel(std::make_exception_ptr(ProgramCancelledException()));
    }
}
ProgramSession::RunningProgramScope::~RunningProgramScope(){
    {
        std::lock_guard<Mutex> lg(m_session.m_lock);
        m_session.m_scope = nullptr;
    }
    m_session.m_cv.notify_all();
}





void ProgramSession::add_listener(Listener& listener){
    m_listeners.add(listener);
}
void ProgramSession::remove_listener(Listener& listener){
    m_listeners.remove(listener);
}



ProgramSession::ProgramSession(const ProgramDescriptor& descriptor)
    : m_descriptor(descriptor)
    , m_logger(global_logger_raw(), "Program")
    , m_last_state_change(current_time())
    , m_state(ProgramState::STOPPED)
    , m_scope(nullptr)
{
    //  AIPlaysAll: the name in the list, for the Discord status (the
    //  tracker has only the identifier).
    AIPlaysAll::remember_program_title(descriptor.identifier(), descriptor.category() + ": " + descriptor.display_name());
    load_historical_stats();
    try{
        validate_resource_list();
    }catch (FileException& e){
        e.log(global_logger_tagged());
    }
}
ProgramSession::~ProgramSession(){
//    ProgramSession::request_program_stop();
//    join_program_thread();
}

void ProgramSession::join_program_thread() noexcept{
    m_program_thread.wait_and_ignore_exceptions();
}



const std::string& ProgramSession::identifier() const{
    return m_descriptor.identifier();
}
std::string ProgramSession::current_stats() const{
    std::lock_guard<Mutex> lg(m_lock);
    if (m_current_stats){
        return m_current_stats->to_str(StatsTracker::DISPLAY_ON_SCREEN);
    }
    return "";
}
std::string ProgramSession::historical_stats() const{
    std::lock_guard<Mutex> lg(m_lock);
    if (m_historical_stats){
        return m_historical_stats->to_str(StatsTracker::DISPLAY_ON_SCREEN);
    }
    return "";
}
WallClock ProgramSession::last_state_change() const{
    return m_last_state_change.load(std::memory_order_relaxed);
}

void ProgramSession::internal_stop_program(){
    {
        std::lock_guard<Mutex> lg(program_lock());
        if (m_scope != nullptr){
            m_scope->cancel(std::make_exception_ptr(ProgramCancelledException()));
        }
    }
    wait_for_finish();
}


void ProgramSession::report_stats_changed(){
    std::lock_guard<Mutex> lg(m_lock);
    push_stats();
}
void ProgramSession::report_error(const std::string& message){
    AIPlaysAll::VideoMessages::program_error(message);
    {
        std::lock_guard<Mutex> lg(m_last_error_lock);
        m_last_error = message;
    }
    std::lock_guard<Mutex> lg(m_lock);
    push_error(message);
}
std::string ProgramSession::last_error() const{
    std::lock_guard<Mutex> lg(m_last_error_lock);
    return m_last_error;
}


void ProgramSession::validate_resource_list(){
    const std::unordered_set<std::string>& master_list = all_resource_names();
    for (const std::string& resource_string : m_descriptor.required_resources()){
        if (!master_list.contains(resource_string)){
            //  AIPlaysAll: not a reason to refuse the program. The list is a
            //  file of the package (Resources/ResourceDownloadList.json), and
            //  a broken one (v0.2.0.30 and 31) made every program that needs
            //  a resource fail to load with "Invalid resource in descriptor".
            //  The program opens; if the resource is not there when it starts,
            //  the start says so (find_missing_resources()).
            m_logger.log(
                "The resource list of this package (" + RESOURCE_PATH() + "ResourceDownloadList.json) does not have " +
                resource_string + ", which " + m_descriptor.display_name() + " needs. Update AIPlaysAll if it cannot start.",
                COLOR_RED
            );
        }
    }
}
void ProgramSession::report_download_error(const std::string& message){
    std::lock_guard<Mutex> lg(m_lock);
    push_download_error(message);
}
void ProgramSession::report_download_added(std::shared_ptr<ResourceDownload> download_ptr){
    // std::lock_guard<Mutex> lg(m_lock);
    m_listeners.run_method(&Listener::download_added, std::move(download_ptr));
}
void ProgramSession::report_all_downloads_done(){
    m_listeners.run_method(&Listener::all_downloads_done);
}


void ProgramSession::set_state(ProgramState state){
    switch (state){
    case ProgramState::NOT_READY:
        m_logger.log("Program State: NOT_READY");
        break;
    case ProgramState::STOPPED:
        m_logger.log("Program State: STOPPED");
        break;
    case ProgramState::RUNNING:
        m_logger.log("Program State: RUNNING");
        break;
    case ProgramState::STOPPING:
        m_logger.log("Program State: STOPPING");
        break;
    }
    m_state.store(state, std::memory_order_relaxed);
    m_listeners.run_method(&Listener::state_change, state);
}
void ProgramSession::push_stats(){
    m_listeners.run_method(
        &Listener::stats_update,
        m_current_stats.get(),
        m_historical_stats.get()
    );
}
void ProgramSession::push_error(const std::string& message){
    m_listeners.run_method(&Listener::error, message);
}

void ProgramSession::push_download_error(const std::string& message){
    m_listeners.run_method(&Listener::download_error, message);
}


void ProgramSession::load_historical_stats(){
    //  Load historical stats.
    std::unique_ptr<StatsTracker> stats = m_descriptor.make_stats();
    if (stats){
        m_logger.log("Loading historical stats...");
//        m_current_stats = m_descriptor.make_stats();
        StatSet set;
        set.open_from_file(GlobalSettings::instance().STATS_FILE);
        const std::string& identifier = m_descriptor.identifier();
        StatList& list = set[identifier];
        if (list.size() != 0){
            list.aggregate(*stats);
        }
        m_historical_stats = std::move(stats);
    }
}
void ProgramSession::save_stats_to_file(std::string stats_snapshot){
    if (stats_snapshot.empty()){
        return;
    }

    m_logger.log("Saving historical stats...");
    bool ok = StatSet::update_file(
        GlobalSettings::instance().STATS_FILE,
        m_descriptor.identifier(),
        stats_snapshot
    );
    if (ok){
        m_logger.log("Stats successfully saved!", COLOR_BLUE);
    }else{
        m_logger.log("Unable to save stats.", COLOR_RED);
        push_error("Unable to save stats.");
    }
}


std::string ProgramSession::start_program(){
    m_logger.log("Received Program Start Request");
    std::lock_guard<Mutex> lg(m_lock);

    ProgramState state = this->current_state();
    switch (state){
    case ProgramState::NOT_READY:
        m_logger.log("Program is not ready.", COLOR_RED);
        return "Program is not ready.";

    case ProgramState::STOPPED:{
        std::string error = check_validity();
        if (!error.empty()){
            m_logger.log(error, COLOR_RED);
            return error;
        }

        //  Wait for previous program thread to finish.
        join_program_thread();

        //  Now start the program. (What went wrong the last time is over.)
        {
            std::lock_guard<Mutex> error_lock(m_last_error_lock);
            m_last_error.clear();
        }
        m_was_stopped.store(false, std::memory_order_release);
        m_stop_early = false;
        m_logger.log("Starting program...");
        m_last_state_change.store(current_time(), std::memory_order_relaxed);
        set_state(ProgramState::RUNNING);
        m_program_thread = GlobalThreadPools::unlimited_realtime().dispatch_now_blocking(
            [this]{
                run_with_catch(
                    "ProgramSession::start_program()",
                    [this]{ run_program(); }
                );
            }
        );
#if 0
        m_thread = Thread([this]{
            run_with_catch(
                "ProgramSession::start_program()",
                [this]{ run_program(); }
            );
        });
#endif
        return "";
    }
    case ProgramState::RUNNING:
        m_logger.log("Program is already running.", COLOR_RED);
        return "Program is already running.";

    case ProgramState::STOPPING:
        m_logger.log("Program is currently stopping.", COLOR_RED);
        return "Program is currently stopping.";
    }

    throw InternalProgramError(
        &m_logger,
        PA_CURRENT_FUNCTION,
        "Invalid State: " + std::to_string((int)state)
    );
}
std::string ProgramSession::stop_program(){
    m_logger.log("Received Stop Request");
    {
        std::lock_guard<Mutex> lg(m_lock);

        ProgramState state = this->current_state();
        switch (state){
        case ProgramState::NOT_READY:
            m_logger.log("Program is not ready.", COLOR_RED);
            return "Program is not ready.";
        case ProgramState::STOPPED:
            m_logger.log("Program is already stopped.", COLOR_RED);
            return "Program is already stopped.";
        case ProgramState::RUNNING:
            m_logger.log("Stopping program...");
            m_was_stopped.store(true, std::memory_order_release);
            set_state(ProgramState::STOPPING);
            break;
        case ProgramState::STOPPING:
            m_logger.log("Program is already stopping.", COLOR_RED);
            return "Program is already stopping.";
        default:
            throw InternalProgramError(
                &m_logger,
                PA_CURRENT_FUNCTION,
                "Invalid State: " + std::to_string((int)state)
            );
        }
    }
    internal_stop_program();
    m_last_state_change.store(current_time(), std::memory_order_relaxed);
    return "";
}
void ProgramSession::request_stop(){
    m_logger.log("Received Stop Request");
    std::lock_guard<Mutex> lg(m_lock);
    if (current_state() != ProgramState::RUNNING){
        m_logger.log("There is no program to stop, or it stops already.");
        return;
    }
    m_logger.log("Stopping program...");
    m_was_stopped.store(true, std::memory_order_release);
    m_last_state_change.store(current_time(), std::memory_order_relaxed);
    if (m_scope == nullptr){
        //  It starts just now, or is done just now.
        m_stop_early = true;
        return;
    }
    set_state(ProgramState::STOPPING);
    m_scope->cancel(std::make_exception_ptr(ProgramCancelledException()));
}



void ProgramSession::run_program(){
    SleepSuppressScope sleep_scope(GlobalSettings::instance().SLEEP_SUPPRESS->PROGRAM_RUNNING);

    {
        std::lock_guard<Mutex> lg(m_lock);
        if (current_state() != ProgramState::RUNNING){
            return;
        }

        std::string error = check_validity();
        if (!error.empty()){
            throw UserSetupError(logger(), std::move(error));
        }

        m_current_stats = m_descriptor.make_stats();
        load_historical_stats();
        push_stats();
    }

    m_instance->options().reset_state();

    ProgramInfo program_info(
        identifier(),
        m_descriptor.category(),
        m_descriptor.display_name(),
        last_state_change()
    );

    {
        RunningProgramScope running_scope(*this);
        if (!download_prereqs(*m_scope)){
            //  AIPlaysAll: back to STOPPED. Before, a failed (or stopped)
            //  download returned here with the state still RUNNING: the
            //  timer kept going and Stop hung on "Stopping Program...".
            std::lock_guard<Mutex> lg(m_lock);
            logger().log("The program did not start: a resource it needs could not be downloaded.", COLOR_RED);
            set_state(ProgramState::STOPPED);
            return;
        }
        std::unique_ptr<ProgramEnvironment> env = make_env(program_info);
        //  AIPlaysAll: how the program ended, for a message to Discord when
        //  the program did not send its own (AIPlaysAll_Discord.h,
        //  program_ended()). An exception that is not caught below leaves
        //  it as an error.
        const WallClock run_started = current_time();
        //  AIPlaysAll: for the card of the stream while no program plays
        //  (AIPlaysAll_StoryProgress.h, program_run()).
        AIPlaysAll::program_run_started(m_descriptor.category() + ": " + m_descriptor.display_name());
        //  AIPlaysAll: its live log in Discord, when that is on
        //  (AIPlaysAll_DiscordLog.h).
        AIPlaysAll::Discord::program_started(m_descriptor.category() + ": " + m_descriptor.display_name());
        //  AIPlaysAll: which parts of it fail (AIPlaysAll_PartCounts.h).
        AIPlaysAll::PartCounts::run_started(m_descriptor.category() + ": " + m_descriptor.display_name());
        //  AIPlaysAll: how long it still takes, from its earlier runs
        //  (AIPlaysAll_TimeLeft.h).
        AIPlaysAll::TimeLeft::run_started(
            identifier(), m_descriptor.category() + ": " + m_descriptor.display_name(), m_instance->to_json().dump()
        );
        AIPlaysAll::Discord::ProgramEnd program_end = AIPlaysAll::Discord::ProgramEnd::FAILED;
        std::string program_end_reason;
        //  AIPlaysAll: a program that ends by itself can say that it did not
        //  reach its goal (AIPlaysAll_RunStats.h).
        (void)AIPlaysAll::RunStats::take_goal_missed();
        //  AIPlaysAll: a failure in the game (not the setup, the connection
        //  or the program), which a restart from the last save may get past
        //  (AIPlaysAll_AutoRestart.h).
        bool game_failure = false;
        try{
            logger().log("<b>Starting Program: " + identifier() + "</b>");
            env->log_to_ui("- Starting Program -");
            m_instance->run_start_program_checks(m_descriptor, *env);
            {
                //  AIPlaysAll: stops it when the graphics card of this computer
                //  goes away (AIPlaysAll_GraphicsWatch.h).
                AIPlaysAll::GraphicsWatch graphics_watch(logger(), *m_scope);
                internal_run_program(*env);
                graphics_watch.throw_if_stopped();
            }
            env->log_to_ui("- Program Finished -");
            logger().log("Program finished normally!", COLOR_BLUE);
            program_end = AIPlaysAll::Discord::ProgramEnd::FINISHED;
        }catch (OperationCancelledException&){
            env->log_to_ui("- Program Stopped -");
            program_end = AIPlaysAll::Discord::ProgramEnd::STOPPED;
        }catch (ProgramCancelledException&){
            env->log_to_ui("- Program Stopped -");
            program_end = AIPlaysAll::Discord::ProgramEnd::STOPPED;
        }catch (ProgramFinishedException& e){
            program_end = AIPlaysAll::Discord::ProgramEnd::FINISHED;
            program_end_reason = e.message();
            logger().log("Program finished early!", COLOR_BLUE);
            env->log_to_ui("- Program Finished -");
            send_program_finished_notification(
                *env, m_instance->NOTIFICATION_PROGRAM_FINISH,
                e.message(),
                e.screenshot_view()
            );
        }catch (InvalidConnectionStateException& e){
            logger().log("Program stopped due to connection issue.", COLOR_RED);
            env->log_to_ui("- Invalid Connection -", COLOR_RED);
            std::string message = e.message();
            if (message.empty()){
                message = e.name();
            }
            report_error(message);
        }catch (FatalProgramException& e){
            logger().log("Program stopped with an exception!", COLOR_RED);
            env->log_to_ui("- Program Error -", COLOR_RED);

            std::string message = e.message();
            if (message.empty()){
                message = e.name();
            }
            //  AIPlaysAll: which kind of failure it is, for the help with it
            //  (AIPlaysAll_ErrorHelp.h).
            AIPlaysAll::note_failure(message, AIPlaysAll::FailureKind::GAME);
            report_error(message);
            e.send_fatal_error_notif_and_telemetry_report(*env, m_instance->NOTIFICATION_ERROR_FATAL);
        }catch (OperationFailedExceptionWithScreenshot& e){
            game_failure = true;
            logger().log("Program stopped with an exception!", COLOR_RED);
            env->log_to_ui("- Program Error -", COLOR_RED);

            std::string message = e.message();
            if (message.empty()){
                message = e.name();
            }
            AIPlaysAll::note_failure(message, AIPlaysAll::FailureKind::GAME);
            report_error(message);
            e.send_fatal_error_notif_and_telemetry_report(*env, m_instance->NOTIFICATION_ERROR_FATAL);
        }catch (OperationFailedException& e){ // no screenshot
            game_failure = true;
            logger().log("Program stopped with an exception!", COLOR_RED);
            env->log_to_ui("- Program Error -", COLOR_RED);

            std::string message = e.message();
            if (message.empty()){
                message = e.name();
            }
            AIPlaysAll::note_failure(message, AIPlaysAll::FailureKind::GAME);
            report_error(message);
            e.send_fatal_error_notif_and_telemetry_report(*env, m_instance->NOTIFICATION_ERROR_FATAL);
        }catch (Exception& e){
            logger().log("Program stopped with an exception!", COLOR_RED);
            env->log_to_ui("- Program Error -", COLOR_RED);
            std::string message = e.message();
            if (message.empty()){
                message = e.name();
            }
            AIPlaysAll::note_failure(
                message,
                dynamic_cast<UserSetupError*>(&e) != nullptr ? AIPlaysAll::FailureKind::SETUP
                : dynamic_cast<InternalProgramError*>(&e) != nullptr ? AIPlaysAll::FailureKind::PROGRAM
                : AIPlaysAll::FailureKind::UNKNOWN
            );
            report_error(message);
            send_program_fatal_error_notification(
                *env, m_instance->NOTIFICATION_ERROR_FATAL,
                message
            );
        }catch (std::exception& e){
            logger().log("Program stopped with an exception!", COLOR_RED);
            env->log_to_ui("- Program Error -", COLOR_RED);
            std::string message = e.what();
            if (message.empty()){
                message = "Unknown std::exception.";
            }
            AIPlaysAll::note_failure(message, AIPlaysAll::FailureKind::PROGRAM);
            report_error(message);
            send_program_fatal_error_notification(
                *env, m_instance->NOTIFICATION_ERROR_FATAL,
                message
            );
        }catch (...){
            logger().log("Program stopped with an exception!", COLOR_RED);
            env->log_to_ui("- Unknown Error -", COLOR_RED);
            report_error("Unknown error.");
            send_program_fatal_error_notification(
                *env, m_instance->NOTIFICATION_ERROR_FATAL,
                "Unknown error."
            );
        }
        if (program_end == AIPlaysAll::Discord::ProgramEnd::FAILED){
            program_end_reason = last_error();
        }
        const std::string goal_missed = AIPlaysAll::RunStats::take_goal_missed();
        const bool missed = program_end == AIPlaysAll::Discord::ProgramEnd::FINISHED && !goal_missed.empty();
        if (missed){
            program_end_reason = goal_missed;
        }
        //  The program's own message about it went out during this run.
        const bool own_message = program_end == AIPlaysAll::Discord::ProgramEnd::FAILED
            ? m_instance->NOTIFICATION_ERROR_FATAL.last_sent() >= run_started
            : m_instance->NOTIFICATION_PROGRAM_FINISH.last_sent() >= run_started;
        std::string stats;
        {
            std::lock_guard<Mutex> lg(m_lock);
            if (m_current_stats){
                stats = m_current_stats->to_str(StatsTracker::DISPLAY_ON_SCREEN);
            }
        }
        //  AIPlaysAll: the block "What failed in this run" in the log (before
        //  the message and the list of the runs, which have it too).
        AIPlaysAll::PartCounts::run_ended(
            program_end == AIPlaysAll::Discord::ProgramEnd::FINISHED ? AIPlaysAll::PartCounts::End::FINISHED
                : program_end == AIPlaysAll::Discord::ProgramEnd::STOPPED ? AIPlaysAll::PartCounts::End::STOPPED
                : AIPlaysAll::PartCounts::End::FAILED,
            program_end_reason,
            std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - run_started).count(), stats
        );
        //  AIPlaysAll: start it again by itself? (Before the message, which
        //  says it.)
        const AIPlaysAll::RestartDecision restart = AIPlaysAll::note_program_end(
            m_descriptor.category() + ": " + m_descriptor.display_name(),
            program_end == AIPlaysAll::Discord::ProgramEnd::FINISHED ? AIPlaysAll::RunEnd::FINISHED
                : program_end == AIPlaysAll::Discord::ProgramEnd::STOPPED ? AIPlaysAll::RunEnd::STOPPED
                : game_failure ? AIPlaysAll::RunEnd::GAME_FAILURE : AIPlaysAll::RunEnd::OTHER_ERROR
        );
        AIPlaysAll::Discord::program_ended(
            m_descriptor.category() + ": " + m_descriptor.display_name(),
            program_end, program_end_reason, stats,
            std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - run_started).count(),
            own_message
        );
        //  AIPlaysAll: and in the list of the runs (AIPlaysAll_RunStats.h).
        AIPlaysAll::RunStats::record_program_end(
            m_descriptor.category() + ": " + m_descriptor.display_name(),
            missed ? AIPlaysAll::RunStats::End::MISSED
                : program_end == AIPlaysAll::Discord::ProgramEnd::FINISHED ? AIPlaysAll::RunStats::End::FINISHED
                : program_end == AIPlaysAll::Discord::ProgramEnd::STOPPED ? AIPlaysAll::RunStats::End::STOPPED
                : AIPlaysAll::RunStats::End::FAILED,
            program_end_reason, stats,
            std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - run_started).count()
        );
        AIPlaysAll::TimeLeft::run_ended(program_end == AIPlaysAll::Discord::ProgramEnd::FINISHED && !missed);
        AIPlaysAll::program_run_ended(
            program_end == AIPlaysAll::Discord::ProgramEnd::FINISHED ? AIPlaysAll::ProgramRunEnd::FINISHED
                : program_end == AIPlaysAll::Discord::ProgramEnd::STOPPED ? AIPlaysAll::ProgramRunEnd::STOPPED
                : AIPlaysAll::ProgramRunEnd::FAILED,
            program_end_reason
        );
        //  AIPlaysAll: stop the stream after an error, when its option says so
        //  and the program does not start again by itself in a minute (a board
        //  that it waits for can take hours)
        //  (AIPlaysAll_DirectStream.h, STOP_AFTER_ERROR).
        if (program_end == AIPlaysAll::Discord::ProgramEnd::FAILED){
            AIPlaysAll::DirectStream::program_failed(restart.restart && restart.board.empty());
        }
    }

    std::string stats_snapshot;
    {
        std::lock_guard<Mutex> lg(m_lock);

        //  Snapshot the stats while the tracker pointers are guaranteed valid.
        //  Only the serialization happens under the lock; the file I/O below
        //  must not run under it, or the UI thread waiting in
        //  wait_for_finish() would block on m_lock for the duration of the
        //  write, freezing the UI.
        if (m_current_stats){
            stats_snapshot = m_current_stats->to_str(StatsTracker::SAVE_TO_STATS_FILE);
        }

        push_stats();
    }

    save_stats_to_file(std::move(stats_snapshot));

    {
        std::lock_guard<Mutex> lg(m_lock);

        //  Publish STOPPED only after the stats are on disk, so an immediate
        //  restart cannot load historical stats before the save finishes.
        //  Must stay under the lock: the state machine in start/stop_program()
        //  does check-then-act on m_state under it.
        set_state(ProgramState::STOPPED);
    }
}



RequiredResourceResult ProgramSession::find_missing_resources(){

    bool upgrade_warning = false;

    std::vector<std::string> missing_resources;
    for(const std::string& resource_type : m_descriptor.required_resources()){
        //  AIPlaysAll: a model that is in the program needs no download.
        if (AIPlaysAll::replaces_download(resource_type)){
            continue;
        }
        //  AIPlaysAll: a resource the package's list does not have (see
        //  validate_resource_list()): what to do, instead of an internal error.
        if (!all_resource_names().contains(resource_type)){
            if (Filesystem::is_directory(Filesystem::Path(DOWNLOADED_RESOURCE_PATH() + resource_type))){
                continue;
            }
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "This program needs " + resource_type + ", but the list of resources of this package (" +
                RESOURCE_PATH() + "ResourceDownloadList.json) does not have it, so it cannot be downloaded. "
                "Update AIPlaysAll (Settings, or About), or put the files in the folder " +
                DOWNLOADED_RESOURCE_PATH() + resource_type + "."
            );
        }
        ResourceVersionStatus version_status = get_local_version_info(resource_type).version_status;

        switch(version_status){
        case ResourceVersionStatus::CURRENT:
            // we have this resource, check the next one
            continue;
        case ResourceVersionStatus::FUTURE_VERSION:
            // we have this resource, check the next one
            // however, the resource that was downloaded is more updated than what the program is expecting
            // warn the user to upgrade CC.
            upgrade_warning = true;
            continue;
        case ResourceVersionStatus::OUTDATED:
        case ResourceVersionStatus::NOT_APPLICABLE:{
            // we don't have the resource. check remote to see if correct version is available.
            DownloadedResourceMetadata remote_resource = get_remote_resource_metadata_from_resource_slug(resource_type);
            DownloadedResourceMetadata expected_resource = get_expected_resource_metadata_from_resource_slug(resource_type);
            uint16_t expected_version_num = expected_resource.version_num.value();
            uint16_t remote_version_num = remote_resource.version_num.value();

            if (expected_version_num < remote_version_num){
                // remote version is more updated than we expect
                // warn the user to upgrade CC.
                upgrade_warning = true;

            }else if (expected_version_num > remote_version_num){
                throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "resources_to_download: expected_version_num > remote_version_num. This shouldn't happen."); 
            }

            missing_resources.emplace_back(remote_resource.resource_name);

            break;
        }
        default:
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "resources_to_download: Unknown enum."); 
        }
    }


    return RequiredResourceResult{std::move(missing_resources), upgrade_warning};

}



bool ProgramSession::download_prereqs(CancellableScope& scope){
    try{
        auto [missing_resources, requires_upgrade] = find_missing_resources();

        if (requires_upgrade){ 
            std::string warning_string = 
                "The program is expecting an older version of a resource than is available. "
                "This likely means that your version of Computer Control is out of date. "
                "We recommend that you upgrade the Computer Control program.";
            report_error(warning_string);
            // cout << warning_string << endl;
        }
        if (missing_resources.empty()){
            // cout << "required_download_list is empty. Start the program." << endl;

            return true;
        }

        // 1. Create a C++ standard promise to hold the final boolean result
        std::promise<bool> download_promise;
        std::future<bool> download_future = download_promise.get_future();

        // ProgramMissingResourceTracker is responsible for calling report_error() if
        // the download fails, or if exceptions are thrown within the download.
        ProgramMissingResourceTracker missing_resource_tracker(scope, download_promise, *this);

        GlobalResourceDownloadManager& global_download_manager = GlobalResourceDownloadManager::instance();
        for (const std::string& resource_slug : missing_resources){
            // cout << download_ptr->get_name() << endl;

            auto download_ptr = global_download_manager.add_to_download_list(resource_slug);
            if (!download_ptr){
                std::cerr << "Error: Null download pointer for " << resource_slug << std::endl;
                continue;
            }
            missing_resource_tracker.add_resource(download_ptr);
            report_download_added(download_ptr);
        }
        missing_resource_tracker.finalize_initial_batch();

        // Block until the ProgramMissingResourceTracker calls set_value(), 
        // when the downloads all succeed, or one fails, or the user clicks "Stop Program"
        bool success = download_future.get();

        report_all_downloads_done();

        return success;
    }catch(OperationFailedException& e){
        report_error(e.message());
    }catch(InternalProgramError& e){
        report_error(e.message());
    }catch (const std::exception& e){
        std::string message = std::string(e.what()) + "Report this as an error.";
        report_error(message);
    }catch(...){
        report_error("show_download_prereqs_popup: Unknown exception caught. Report this as an error.");
    }

    return false;

}








}
