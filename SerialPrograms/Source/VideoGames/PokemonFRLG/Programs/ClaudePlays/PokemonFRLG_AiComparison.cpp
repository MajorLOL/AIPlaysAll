/*  Pokemon FRLG AI Comparison
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdio.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Trials.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNewGame.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_AiTrials.h"
#include "PokemonFRLG_AiComparison.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;

namespace Plays = AIPlaysAll::ClaudePlays;
using AIPlaysAll::Assistant::PlayAi;
using AIPlaysAll::Assistant::PlayAiFacts;
using AIPlaysAll::Assistant::PlaySession;
using Plays::TrialTry;
using Plays::TryEnd;


AiComparison_Descriptor::AiComparison_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:AiComparison",
        Pokemon::STRING_POKEMON + " FRLG", "AI Comparison",
        "",
        "Which AI plays best, and which one is the cheapest? Several AIs play the same short tasks from the same moment of the "
        "game, in the built-in mGBA.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Multi-line OCR (the text of the game).
            "PaddleOCRDetection",
        }
    )
{}

struct AiComparison_Descriptor::Stats : public StatsTracker{
    Stats()
        : tries(m_stats["Tries"])
        , solved(m_stats["Solved"])
        , actions(m_stats["Actions"])
        , requests(m_stats["Requests to the AI"])
        , tokens(m_stats["Tokens"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Tries");
        m_display_order.emplace_back("Solved");
        m_display_order.emplace_back("Actions");
        m_display_order.emplace_back("Requests to the AI");
        m_display_order.emplace_back("Tokens");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& tries;
    std::atomic<uint64_t>& solved;
    std::atomic<uint64_t>& actions;
    std::atomic<uint64_t>& requests;
    std::atomic<uint64_t>& tokens;
    std::atomic<uint64_t>& errors;
};

std::unique_ptr<StatsTracker> AiComparison_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


namespace{

IntegerEnumDropdownDatabase task_database(){
    IntegerEnumDropdownDatabase database;
    const std::vector<AiTrial>& trials = new_game_trials();
    for (size_t index = 0; index < trials.size(); index++){
        database.add(index, trials[index].id, trials[index].name);
    }
    return database;
}

//  FNV-1a, as 16 hexadecimal digits: which game, and which beginning.
std::string fingerprint(const void* data, size_t bytes, uint64_t& hash){
    const uint8_t* const begin = (const uint8_t*)data;
    for (size_t c = 0; c < bytes; c++){
        hash = (hash ^ begin[c]) * 0x100000001b3;
    }
    return tostr_hex_padded(16, hash);
}
std::string fingerprint(const std::string& text){
    uint64_t hash = 0xcbf29ce484222325;
    return fingerprint(text.data(), text.size(), hash);
}
//  Empty: the file cannot be read.
std::string file_fingerprint(const std::string& path){
    FileIO file;
    if (!file.open(path, FileMode::READ | FileMode::BINARY)){
        return std::string();
    }
    std::vector<uint8_t> buffer(1 << 16);
    uint64_t hash = 0xcbf29ce484222325;
    std::string print;
    while (true){
        const size_t bytes = file.read(buffer.data(), buffer.size());
        if (bytes == 0){
            return print;
        }
        print = fingerprint(buffer.data(), bytes, hash);
    }
}

void write_file(const std::string& path, const std::string& text){
    FileIO file;
    if (
        !file.open(path, FileMode::WRITE | FileMode::BINARY) ||
        file.write(text) != text.size()
    ){
        throw FileException(nullptr, PA_CURRENT_FUNCTION, "Unable to write file.", path);
    }
}

//  The console: the built-in mGBA, with the game as the program wants it.
class Emulator{
public:
    Emulator(SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_env(env)
        , m_context(context)
        , m_controller(dynamic_cast<ProController_MgbaLink*>(&context.controller()))
        , m_builtin(AIPlaysAll::running_builtin_mgba())
    {
        const char* const HOW =
            "This program needs the built-in mGBA: only there can every AI begin at exactly the same moment, and only there can "
            "the program read from the game whether a task is done.\n\n"
            "Under Video Input, pick \"Built-in mGBA (experimental)\" and choose the file of your own FireRed or LeafGreen game; "
            "as the controller, \"TCP: mGBA Link\" with its default address.";
        if (m_controller == nullptr || !m_builtin || !m_builtin->ok() || !shows_builtin()){
            throw UserSetupError(env.console, HOW);
        }
        if (GameSettings::instance().DEVICE != GameSettings::Device::GbaEmulator){
            throw UserSetupError(
                env.console,
                "Set the Device in this game's Game Settings to \"GBA Emulator (mGBA, experimental)\" first."
            );
        }
        if (!controller_has_it(context)){
            throw UserSetupError(env.console, HOW);
        }
        m_language = frlg_language_of(m_builtin->game_code());
        if (m_language == Language::None){
            throw UserSetupError(
                env.console,
                "The game in the built-in mGBA is not Pokémon FireRed or LeafGreen (its code is " + m_builtin->game_code() + ")."
            );
        }
    }
    ~Emulator(){
        try{
            m_context.controller().cancel_all_commands();
        }catch (...){}
        m_builtin->bring_back();
    }
    Emulator(const Emulator&) = delete;
    void operator=(const Emulator&) = delete;

    Language language() const{ return m_language; }
    const std::string& game_code() const{ return m_builtin->game_code(); }
    std::string game_fingerprint() const{ return file_fingerprint(m_builtin->rom_path()); }

    //  The user's game stops where it is, and its save stays as it is.
    void put_users_game_aside(const std::string& save_path){
        Filesystem::remove_no_throw(save_path);
        const std::string error = m_builtin->set_aside(save_path);
        if (!error.empty()){
            throw UserSetupError(m_env.console, "Your game could not be put aside: " + error);
        }
        m_aside = true;
        m_env.log("Your own game is put aside: it goes on where it was when this program ends.", COLOR_BLUE);
    }

    //  Video Input can be changed while a program runs: then the buttons, or a
    //  state that is loaded, would go to another game, with a save that counts.
    bool is_other_game() const{
        return !shows_builtin() || AIPlaysAll::running_builtin_mgba() != m_builtin || (m_aside && !m_builtin->is_set_aside());
    }
    void check_game() const{
        if (is_other_game()){
            throw UserSetupError(
                m_env.console,
                "The Video Input was changed while this program ran, so it stopped. Leave it on the built-in mGBA until the "
                "program is done."
            );
        }
    }
    //  For a lost connection: the old video goes a moment before Video Input
    //  says what the new one is.
    void check_game_after_lost_connection(){
        for (int attempt = 0; attempt < 20; attempt++){
            check_game();
            m_context.wait_for(100ms);
        }
    }

    void save_state(const std::string& path){
        check_controller();
        const std::string reply = m_builtin->command("SAVE " + path);
        if (reply.compare(0, 2, "OK") != 0 || !Filesystem::exists(path)){
            throw FileException(&m_env.console.logger(), PA_CURRENT_FUNCTION, "The state of the game could not be saved: " + reply, path);
        }
    }
    //  Returns false if it cannot be loaded.
    bool load_state(const std::string& path){
        check_controller();
        try{
            m_controller->load_state(path);
        }catch (ConnectionException& e){
            check_game_after_lost_connection();
            m_env.log("The beginning could not be loaded: " + e.message(), COLOR_RED);
            return false;
        }
        //  The video shows it.
        pbf_wait(m_context, 500ms);
        m_context.wait_for_all_requests();
        return true;
    }

    //  How it stands in the game. While the player goes through a door the game
    //  moves its data: then a moment later.
    std::optional<GameMoment> moment(ProControllerContext& context) const{
        for (int attempt = 0; attempt < 10; attempt++){
            const std::optional<GameMoment> now = read_game_moment([this](uint32_t address, size_t bytes){
                return m_controller->read_memory(address, bytes);
            });
            if (now){
                return now;
            }
            pbf_wait(context, 100ms);
            context.wait_for_all_requests();
        }
        return std::nullopt;
    }

private:
    bool shows_builtin() const{
        const VideoSession* const video = dynamic_cast<const VideoSession*>(&m_env.console.video());
        return video == nullptr || video->descriptor()->type == VideoSourceType::MgbaBuiltIn;
    }
    //  The controller takes hold of the emulator at its first command. One that
    //  plays another mGBA leaves this one without a grant.
    bool controller_has_it(ProControllerContext& context) const{
        pbf_wait(context, 200ms);
        context.wait_for_all_requests();
        const std::string status = m_builtin->command("STATUS");
        const size_t grant = status.find("grant=");
        return grant != std::string::npos && grant + 6 < status.size() && status[grant + 6] >= '0' && status[grant + 6] <= '9';
    }
    void check_controller() const{
        check_game();
        if (!controller_has_it(m_context)){
            throw UserSetupError(
                m_env.console,
                "The controller no longer plays the game in the built-in mGBA, so the program stopped."
            );
        }
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    ProController_MgbaLink* const m_controller;
    const std::shared_ptr<AIPlaysAll::MgbaBuiltIn> m_builtin;
    Language m_language = Language::None;
    bool m_aside = false;
};

//  An AI that plays, and how it does.
struct Player : public Plays::TrialBudget::Payer{
    explicit Player(PlayAiFacts p_facts){
        facts = std::move(p_facts);
    }
    //  So many tries after each other in which it could not be reached.
    size_t failures = 0;
    bool out() const{ return failures >= 2; }
};

//  "2026-12-26 15:04"
std::string now_words(){
    //  (It goes on with the seconds.)
    return current_time_to_str().substr(0, 16);
}

}   //  namespace



AiComparison::~AiComparison(){
    START.remove_listener(*this);
    TASK.remove_listener(*this);
}
AiComparison::AiComparison()
    : SETUP_TEXT(
        "<b>Experimental:</b> this program is new. It has not been tried with a real game, and not with a real AI.<br>"
        "<b>What it does:</b> each AI of the table plays the same short tasks, each time from exactly the same moment, with the "
        "tools of AI Plays. The program reads from the game's memory whether a task is done. At the end a table says which AI "
        "plays best and which one is the cheapest.<br>"
        "<b>It costs money:</b> the services of the AIs bill you for each request. The limits below hold for this program. An "
        "AI whose price is not known only keeps to the limits on actions and time; each of its tries then counts for an equal "
        "share of the most that everything together may cost.<br>"
        "<b>What it needs:</b> no console, capture card or board. Under Video Input, pick <i>Built-in mGBA (experimental)</i> and "
        "choose the file of your own FireRed or LeafGreen game; as the controller, <i>TCP: mGBA Link</i>; and in this game's Game "
        "Settings, <i>GBA Emulator</i> as the Device. The AIs are connected in the panel \"AI Assistant\".<br>"
        "<b>Your own game</b> is put aside while this program runs, and goes on afterwards where it was. Its save is not touched."
    )
    , START(
        "<b>Where the tries begin:</b><br>A new game: eight tasks, each of which begins where the one before ended. The program "
        "starts a new game for them once and keeps the beginnings, so later comparisons begin at the same moments. (English and "
        "Spanish games.) Where the game is now: one task, from the moment you press Start.",
        {
            {Start::NEW_GAME,   "new-game", "A new game: several tasks, one after the other"},
            {Start::HERE,       "here",     "Where the game is now: one task"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Start::NEW_GAME
    )
    , LAST_TASK(
        "<b>Up to this task:</b><br>The tasks from the start of the game up to this one. The later ones take longer and cost more. "
        "A task can only be played once an AI solved the one before it.",
        task_database(),
        LockMode::LOCK_WHILE_RUNNING,
        3
    )
    , TASK(
        "<b>Task:</b><br>What each AI has to do from there.",
        {
            {Task::HEAL,    "heal",     "Heal at a Pokémon Center"},
            {Task::CATCH,   "catch",    "Catch a Pokémon"},
            {Task::BADGE,   "badge",    "Win a badge"},
            {Task::OWN,     "own",      "Your own goal"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Task::HEAL
    )
    , GOAL(
        "<b>Goal:</b><br>In your own words. The AIs may not save, buy, sell or trade for it. The program cannot check it: a try "
        "counts as solved when the AI says that the goal is reached. Read the report to see if you agree.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "For example: Walk to the next town and go into its Poke Mart."
    )
    , TRIES(
        "<b>Tries for each task:</b><br>How often each AI plays each task. The same AI does not play the same way twice: three "
        "tries say far more than one, and cost three times as much.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 20
    )
    , MAX_ACTIONS(
        "<b>Most actions for each try:</b><br>An action is one thing the AI has the program do: a look, some button presses, a "
        "walk, a whole battle. 0: what fits the task (40 to 300).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 2000
    )
    , MAX_COST(
        "<b>Most that each try may cost (US dollars):</b><br>Estimated from the public prices; the invoice is what counts. The "
        "last request of a try can go a little over it. 0: no limit for each try.",
        LockMode::LOCK_WHILE_RUNNING,
        0.50, 0, 100
    )
    , TOTAL_COST(
        "<b>Most that everything together may cost (US dollars):</b><br>The program stops before a round (one try of every AI) "
        "that could go over it. When little is left, a try gets less than the limit above. 0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        2.00, 0, 1000
    )
    , MINUTES(
        "<b>Most minutes for each try:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        30, 1, 600
    )
    , NEW_BEGINNINGS(
        "<b>Make the beginnings anew:</b><br>Starts a new game again and forgets where the tasks began. Tries from before then "
        "no longer count along with new ones. Turns itself off once it is done.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RESULTS("")
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(AIS);
    PA_ADD_OPTION(START);
    PA_ADD_OPTION(LAST_TASK);
    PA_ADD_OPTION(TASK);
    PA_ADD_OPTION(GOAL);
    PA_ADD_OPTION(TRIES);
    PA_ADD_OPTION(MAX_ACTIONS);
    PA_ADD_OPTION(MAX_COST);
    PA_ADD_OPTION(TOTAL_COST);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(NEW_BEGINNINGS);
    PA_ADD_STATIC(RESULTS);
    PA_ADD_OPTION(NOTIFICATIONS);

    AiComparison::on_config_value_changed(this);
    START.add_listener(*this);
    TASK.add_listener(*this);
}
void AiComparison::on_config_value_changed(void*){
    const bool here = START == Start::HERE;
    const auto show = [](ConfigOption& option, bool used){
        option.set_visibility(used ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    };
    show(LAST_TASK, !here);
    show(NEW_BEGINNINGS, !here);
    show(TASK, here);
    show(GOAL, here && TASK == Task::OWN);
}



void AiComparison::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AiComparison_Descriptor::Stats& stats = env.current_stats<AiComparison_Descriptor::Stats>();
    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG AI Comparison, experimental)", COLOR_BLUE);
    RESULTS.set_text("");

    //
    //  What is played.
    //
    const bool here = START == Start::HERE;
    std::vector<AiTrial> trials;
    if (!here){
        const std::vector<AiTrial>& all = new_game_trials();
        const size_t last = std::min(LAST_TASK.current_value(), all.size() - 1);
        trials.assign(all.begin(), all.begin() + (ptrdiff_t)(last + 1));
    }else{
        switch ((Task)TASK){
        case Task::HEAL:    trials.push_back(heal_trial()); break;
        case Task::CATCH:   trials.push_back(catch_trial()); break;
        case Task::BADGE:   trials.push_back(badge_trial()); break;
        case Task::OWN:{
            const std::string goal = Plays::trimmed(GOAL);
            if (goal.empty()){
                throw UserSetupError(env.console, "Write down a goal for the AIs first.");
            }
            trials.push_back(own_trial(goal));
            //  Another goal is another task.
            trials.back().id += "-" + fingerprint(goal);
            break;
        }
        }
    }
    if (MAX_ACTIONS > 0){
        for (AiTrial& trial : trials){
            trial.max_actions = MAX_ACTIONS;
        }
    }
    const size_t tries = TRIES;

    //
    //  Who plays. All that is wrong at once, before anything is played.
    //
    Emulator emulator(env, context);
    std::vector<Player> players;
    std::string problems;
    for (const PlayAi& ai : AIS.ais()){
        const PlayAiFacts facts = PlaySession::look_up(context, ai);
        if (!facts.why_not.empty()){
            //  (Two rows can have the same AI.)
            const std::string problem = "\n\n" + facts.name + ": " + facts.why_not;
            if (problems.find(problem) == std::string::npos){
                problems += problem;
            }
            continue;
        }
        const bool twice = std::any_of(players.begin(), players.end(), [&](const Player& player){
            return player.facts.ai == facts.ai;
        });
        if (twice){
            env.log(facts.name + " is in the table twice: it plays once.", COLOR_ORANGE);
            continue;
        }
        players.emplace_back(facts);
    }
    if (!problems.empty()){
        throw UserSetupError(env.console, "Not every AI of the table can play:" + problems);
    }
    if (players.empty()){
        throw UserSetupError(env.console, "The table of AIs is empty: add a row for each AI that you want to compare.");
    }
    {
        std::string names;
        for (const Player& player : players){
            names += (names.empty() ? "" : ", ") + player.facts.name;
            if (player.facts.price == PlayAiFacts::Price::UNKNOWN){
                env.log(
                    "The price of " + player.facts.name + " is not known: " + (player.facts.estimated
                        ? "the limits on cost go by the price of a model like it."
                        : "the limit on the cost of a try cannot stop it, the ones on actions and time do. Each of its tries "
                          "counts for an equal share of the most that everything together may cost."),
                    COLOR_ORANGE
                );
            }
        }
        env.log(
            "AI Comparison: " + names + ". " + std::to_string(trials.size()) + (trials.size() == 1 ? " task, " : " tasks, ") +
            std::to_string(tries) + (tries == 1 ? " try" : " tries") + " each, together " +
            std::to_string(trials.size() * tries * players.size()) + ".",
            COLOR_BLUE
        );
    }

    //
    //  The files: one folder for each game file, since a state fits no other.
    //
    const std::string game_print = emulator.game_fingerprint();
    if (game_print.empty()){
        throw UserSetupError(env.console, "The file of the game cannot be read.");
    }
    const std::string folder =
        USER_FILE_PATH() + "PokemonFRLG-AiComparison/" + emulator.game_code() + "-" + game_print.substr(0, 8) + "/";
    Filesystem::create_directories(folder);
    const std::string results_path = folder + "results.json";
    const std::string report_path = folder + "report.html";
    const auto beginning_path = [&](const AiTrial& trial){
        return folder + (here ? std::string("here") : std::string("start-") + NEW_GAME_TRIALS_VERSION + "-" + trial.id) + ".ss0";
    };

    if (here){
        //  (On the title screen the save is in memory already.)
        const std::optional<GameMoment> before = emulator.moment(context);
        pbf_wait(context, 500ms);
        context.wait_for_all_requests();
        const std::optional<GameMoment> now = emulator.moment(context);
        if (!before || !now || !game_goes_on(*before, *now)){
            throw UserSetupError(
                env.console,
                "The program cannot read from the game's memory where the player is. Load your save first, and wait until the "
                "player can walk."
            );
        }
        if (TASK == Task::CATCH && now->safari && now->party >= 6){
            throw UserSetupError(
                env.console,
                "In the Safari Zone the program only sees a catch when it joins the team, and yours is full. Make room in the team "
                "first."
            );
        }
        emulator.save_state(beginning_path(trials.front()));
    }else if (emulator.language() != Language::English && emulator.language() != Language::Spanish){
        throw UserSetupError(
            env.console,
            "The program can only start a new game by itself in English and Spanish. For this game, choose \"Where the game is "
            "now: one task\"."
        );
    }
    emulator.put_users_game_aside(folder + "comparison.sav");

    if (!here){
        if (NEW_BEGINNINGS){
            for (const AiTrial& trial : new_game_trials()){
                Filesystem::remove_no_throw(beginning_path(trial));
            }
            NEW_BEGINNINGS = false;
        }
        const std::string first = beginning_path(trials.front());
        if (!Filesystem::exists(first)){
            env.log("The beginning of the first task: a new game.", COLOR_BLUE);
            env.console.overlay().add_log("A new game, for the first task", COLOR_WHITE);
            //  In a scope of its own: this writes over the save of the game that
            //  is played, so it stops at once if that becomes another one.
            const int64_t LONGEST = 60 * 60 * 1000;
            ProControllerContext sub(context);
            StoryRuntime rt(env.console, sub);
            rt.standalone = true;
            rt.segment_id = "AI Comparison";
            rt.has_dex = false;
            story_memory_reset();
            story_set_language(emulator.language());
            try{
                AIPlaysAll::Twitch::DeviationWatch watch(sub, LONGEST, [&]{ return emulator.is_other_game(); }, LONGEST);
                //  The game that was just started is still at its first screens.
                pbf_wait(sub, 8000ms);
                sub.wait_for_all_requests();
                emulator.check_game();
                story_new_game(rt, "Red", "Blue", false);
            }catch (ConnectionException&){
                emulator.check_game_after_lost_connection();
                throw;
            }catch (OperationCancelledException&){
                context.throw_if_cancelled();
                emulator.check_game();
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT, "Starting a new game took more than an hour, so the program stopped."
                );
            }
            pbf_wait(context, 2000ms);
            emulator.save_state(first);
        }
    }

    //
    //  The tries.
    //
    std::string damaged;
    const std::vector<TrialTry> before = Plays::load_tries(results_path, &damaged);
    if (!damaged.empty()){
        env.log("The results of earlier comparisons cannot be read. They are kept in " + damaged, COLOR_RED);
    }
    std::vector<TrialTry> played;
    //  Why it ended before every try was played.
    Plays::TrialStop stopped;
    Plays::TrialBudget budget(
        TOTAL_COST, MAX_COST,
        trials.size() * tries * (size_t)std::count_if(players.begin(), players.end(), [](const Player& each){ return each.pays(); })
    );
    //  The AIs that still play, from this row of the table on.
    const auto payers = [&](size_t from){
        std::vector<Plays::TrialBudget::Payer> list;
        for (size_t row = from; row < players.size(); row++){
            if (!players[row].out()){
                list.push_back(players[row]);
            }
        }
        return list;
    };
    const auto limits_of = [&](const AiTrial& trial){
        return Plays::TrialLimits{trial.max_actions, MAX_COST, (double)MINUTES};
    };

    const auto show_results = [&]{
        std::vector<TrialTry> all = before;
        all.insert(all.end(), played.begin(), played.end());
        //  (Thousands of tries: the oldest go.)
        if (all.size() > 5000){
            all.erase(all.begin(), all.end() - 5000);
        }
        Plays::save_tries(results_path, all);
        std::vector<TrialTry> earlier;
        for (const TrialTry& old : before){
            const auto trial = std::find_if(trials.begin(), trials.end(), [&](const AiTrial& each){ return each.id == old.trial; });
            if (
                trial != trials.end() && Plays::fits_limits(old, limits_of(*trial)) &&
                std::any_of(played.begin(), played.end(), [&](const TrialTry& now){
                    return now.trial == old.trial && now.beginning == old.beginning;
                })
            ){
                earlier.push_back(old);
            }
        }
        write_file(report_path, Plays::trial_report_html("Pokémon FireRed / LeafGreen", played, earlier));
        RESULTS.set_text(Plays::trial_results_html(played, report_path));
    };

    for (size_t index = 0; index < trials.size() && !stopped; index++){
        const AiTrial& trial = trials[index];
        const std::string beginning = beginning_path(trial);
        if (!Filesystem::exists(beginning)){
            stopped.kind = Plays::TrialStop::Kind::NO_BEGINNING;
            stopped.task = trials[index - 1].name;
            stopped.next_task = trial.name;
            break;
        }
        const std::string beginning_print = file_fingerprint(beginning);

        //  In turns, so that a slow hour of a service does not hit one AI alone.
        for (size_t round = 0; round < tries && !stopped; round++){
            if (!budget.begin_round(payers(0))){
                stopped = budget.stop();
                break;
            }
            for (size_t turn = 0; turn < players.size() && !stopped; turn++){
                Player& player = players[turn];
                //  (An AI that could not be reached gets one more chance.)
                bool second_go = false;
                for (bool again = true; again && !player.out() && !stopped;){
                    again = false;
                    const std::optional<double> allowed = budget.allow(player, payers(turn + 1));
                    if (!allowed && second_go){
                        env.log("There is no money left for another go of " + player.facts.name + " in this round.", COLOR_ORANGE);
                        break;
                    }
                    if (!allowed){
                        stopped = budget.stop();
                        break;
                    }
                    if (!emulator.load_state(beginning)){
                        throw UserSetupError(
                            env.console,
                            "The beginning of \"" + trial.name + "\" cannot be loaded. Turn on \"Make the beginnings anew\"."
                        );
                    }
                    const std::optional<GameMoment> start = emulator.moment(context);
                    if (!start || (trial.check && trial.check(*start, *start) != TrialCheck::NOT_YET)){
                        throw UserSetupError(
                            env.console,
                            "The beginning of \"" + trial.name + "\" is not what it should be (" +
                            (start ? start->words() : std::string("no game")) + "). Turn on \"Make the beginnings anew\"."
                        );
                    }

                    const std::string title = player.facts.name + ", \"" + trial.name + "\"";
                    env.log(
                        title + (tries > 1 ? ", try " + std::to_string(round + 1) + " of " + std::to_string(tries) : std::string()) +
                        ". It begins at: " + start->words() + ".",
                        COLOR_BLUE
                    );
                    AiTrialSetup setup;
                    setup.ai = player.facts.ai;
                    setup.title = title;
                    setup.goal = trial.goal;
                    setup.language = emulator.language();
                    setup.max_actions = trial.max_actions;
                    setup.max_cost = *allowed;
                    setup.limit_ms = (int64_t)MINUTES * 60 * 1000;
                    if (trial.check){
                        setup.look = [&](ProControllerContext& trial_context){
                            const std::optional<GameMoment> now = emulator.moment(trial_context);
                            return now ? trial.check(*start, *now) : TrialCheck::NOT_YET;
                        };
                    }
                    setup.guard = [&]{ emulator.check_game(); };
                    setup.other_game = [&]{ return emulator.is_other_game(); };
                    AiTrialResult result;
                    try{
                        result = play_ai_trial(env, context, setup);
                    }catch (ConnectionException&){
                        emulator.check_game_after_lost_connection();
                        throw;
                    }
                    budget.count(player, result.usage, result.end, *allowed);

                    TrialTry record;
                    record.ai = player.facts.ai;
                    record.ai_name = player.facts.name;
                    record.trial = trial.id;
                    record.trial_name = trial.name;
                    record.beginning = beginning_print;
                    record.end = result.end;
                    record.checked = (bool)trial.check;
                    record.actions = result.actions;
                    record.requests = result.usage.requests;
                    record.tokens = result.usage.tokens;
                    record.price = player.facts.price;
                    record.cost_usd = result.usage.cost_usd;
                    record.seconds = result.seconds;
                    record.thinking_seconds = result.thinking_seconds;
                    record.turns = result.turns;
                    record.note = result.note;
                    record.when = now_words();
                    record.limits = limits_of(trial);
                    record.limits.cost_usd = *allowed;
                    record.build = PROGRAM_BUILD;
                    played.push_back(record);

                    stats.tries++;
                    stats.solved += record.solved() ? 1 : 0;
                    stats.actions += record.actions;
                    stats.requests += record.requests;
                    stats.tokens += record.tokens;
                    stats.errors += record.counts() ? 0 : 1;
                    env.update_stats();
                    env.log(
                        title + ": " + Plays::try_end_slug(record.end) + ", " + std::to_string(record.actions) + " actions, " +
                        Plays::usage_line(result.usage) + ". Spent so far: about " + Plays::money(budget.spent_usd()) +
                        (budget.reserved_usd() > 0
                            ? ", and " + Plays::money(budget.reserved_usd()) + " is set aside for what cannot be counted."
                            : "."),
                        record.solved() ? COLOR_BLUE : COLOR_ORANGE
                    );

                    //  The next task begins where the first one that solved
                    //  this one ended.
                    if (record.solved() && !here && index + 1 < new_game_trials().size()){
                        const std::string next = beginning_path(new_game_trials()[index + 1]);
                        if (!Filesystem::exists(next)){
                            emulator.save_state(next);
                        }
                    }
                    show_results();

                    if (record.counts()){
                        player.failures = 0;
                        continue;
                    }
                    player.failures++;
                    if (player.out()){
                        env.log(player.facts.name + " could not be reached twice: it plays no more.", COLOR_RED);
                        if (std::all_of(players.begin(), players.end(), [](const Player& each){ return each.out(); })){
                            stopped.kind = Plays::TrialStop::Kind::NOBODY;
                            stopped.note = record.note;
                        }
                    }else{
                        context.wait_for(10s);
                        again = true;
                        second_go = true;
                    }
                }
            }
        }
    }

    context.wait_for_all_requests();

    std::string summary;
    for (const std::string& line : Plays::trial_verdict(Plays::make_trial_table(played))){
        env.log("AI Comparison: " + line, COLOR_BLUE);
        summary += (summary.empty() ? "" : "\n") + line;
    }
    if (stopped){
        const std::string why = Plays::trial_stop_words(stopped);
        env.log("AI Comparison: " + why, COLOR_ORANGE);
        summary += (summary.empty() ? "" : "\n") + why;
        RESULTS.set_text(Plays::trial_results_html(played, report_path, stopped));
    }
    if (!played.empty()){
        env.log("AI Comparison: every try is in " + report_path, COLOR_BLUE);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, summary);
}


}
}
}
