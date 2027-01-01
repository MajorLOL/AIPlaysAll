/*  BDSP AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Program.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "Pokemon/AutoStory/Pokemon_StoryLog.h"
#include "Pokemon/AutoStory/Pokemon_StoryPreflight.h"
#include "Pokemon/Options/Pokemon_GameLanguages.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Actions/PokemonBDSP_AutoStoryHallOfFame.h"
#include "Actions/PokemonBDSP_AutoStoryMenuActions.h"
#include "Actions/PokemonBDSP_AutoStoryNewGame.h"
#include "Actions/PokemonBDSP_AutoStorySettings.h"
#include "PokemonBDSP_AutoStory.h"
#include "PokemonBDSP_AutoStoryExecutor.h"
#include "PokemonBDSP_AutoStoryLaunch.h"
#include "PokemonBDSP_AutoStoryProgress.h"
#include "PokemonBDSP_AutoStoryTable.h"
#include "Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "Utils/PokemonBDSP_AutoStoryLocation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;
//  (Pokemon::StoryCheckpoint is the engine's; the plan here is of BDSP's.)
using EngineCheckpoint = Pokemon::StoryCheckpoint;
using PlanCheckpoint = PokemonBDSP::StoryCheckpoint;


BDSPAutoStory_Descriptor::BDSPAutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:AutoStory",
        STRING_POKEMON + " BDSP", "Auto Story",
        "Programs/PokemonBDSP/AutoStory.html",
        "Play the story of Pokemon Brilliant Diamond or Shining Pearl, up to the Hall of Fame. "
        "The program saves after every checkpoint and sets the start below to the next one, and a failure goes back to that save. "
        "Checkpoint 00.00 starts a new game: the game has to be running, and without a save. "
        "Any other start closes the game without saving and loads the save. "
        "The program sets the options of the game itself: fast text, no battle effects, battle style Set, no nicknames, and Autosave off. "
        "Experimental: up to 01.11 it was played on a console, and what comes after that only in a simulation. "
        "More in docs/BDSP-AUTOSTORY.md.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct BDSPAutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : checkpoints(m_stats["Checkpoints"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , rescues(m_stats["Rescues"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Checkpoints");
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Rescues", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& checkpoints;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& rescues;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> BDSPAutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

std::shared_ptr<const StringSelectDatabase> checkpoint_database(){
    StringSelectDatabase entries;
    for (const PlanCheckpoint& checkpoint : story_checkpoints()){
        entries.add_entry(StringSelectEntry(checkpoint.id, bdsp_checkpoint_label(checkpoint.id, checkpoint.title)));
    }
    return std::make_shared<const StringSelectDatabase>(std::move(entries));
}

//  The checkpoint that is played, for "What failed" (AIPlaysAll_PartCounts.h).
using CheckpointGo = std::optional<AIPlaysAll::PartCounts::Go>;

//  The overlay of a stream shows the checkpoint, its step and the badges, and "go" counts how each
//  try at a checkpoint ends. The last step that failed goes to "failed_step", for when the save
//  cannot be loaded after it. "numbers" is the place of the first of "checkpoints" in the story.
void tell_steps(
    std::vector<EngineCheckpoint>& checkpoints, size_t first, size_t total,
    std::string& failed_step, CheckpointGo& go
){
    for (size_t index = 0; index < checkpoints.size(); index++){
        EngineCheckpoint& checkpoint = checkpoints[index];
        for (size_t c = 0; c < checkpoint.steps.size(); c++){
            StoryStep& step = checkpoint.steps[c];
            step.run = [
                id = checkpoint.id, title = checkpoint.title, number = first + index + 1, total,
                c, steps = checkpoint.steps.size(), doing = bdsp_step_for_viewers(step.name),
                &failed_step, &go, run = std::move(step.run)
            ](StoryBackend& backend, RunState& state) mutable -> std::optional<StoryFailure>{
                if (c == 0){
                    go.emplace(std::format("{} {}", id, title));
                    AIPlaysAll::story_progress_part(bdsp_chapter_of(id), id, title, number, total, bdsp_badges_before(id));
                }
                AIPlaysAll::story_progress_step(c + 1, steps, doing);
                std::optional<StoryFailure> failure;
                try{
                    failure = run(backend, state);
                }catch (OperationFailedException& e){
                    if (go){
                        go->failed(std::format("{}: {}", doing, e.message()));
                        go.reset();
                    }
                    throw;
                }
                if (failure){
                    failed_step = std::format("{}, step {} {}: {}", id, c + 1, doing, *failure);
                    //  (Not when the checkpoint goes on at a later step.)
                    if (go && !failure->resume_at_action){
                        go->failed(std::format("{}: {}", doing, *failure));
                        go.reset();
                    }
                }else if (c + 1 == steps){
                    const std::string badge = bdsp_badge_of(id);
                    if (!badge.empty()){
                        AIPlaysAll::story_progress_badge(badge);
                    }
                    if (go){
                        go->worked();
                        go.reset();
                    }
                }
                return failure;
            };
        }
    }
}

std::string failure_for_people(const CheckpointFailure& failure, const EngineCheckpoint& checkpoint){
    if (failure.event_index && *failure.event_index < checkpoint.steps.size()){
        return std::format(
            "{}, step {} {}: {}",
            failure.checkpoint_id, *failure.event_index + 1, checkpoint.steps[*failure.event_index].name, failure.failure
        );
    }
    return std::format("{}: {}", failure.checkpoint_id, failure.failure);
}

//  With a picture of where it went wrong, and then to HOME.
[[noreturn]] void stop_with_error(ConsoleHandle& console, ProControllerContext& context, std::string message){
    context.wait_for_all_requests();
    const VideoSnapshot frame = console.video().snapshot();
    go_home(console, context);
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT, std::move(message), console, frame.frame
    );
}

//  Loads the save, and checks that it is the one of the start: the save
//  screen names the place. Then the options of the game: the save can be one
//  that the player made. Nothing is saved.
std::optional<StoryFailure> load_start(ConsoleHandle& console, ProControllerContext& context, const PlanCheckpoint& start){
    if (std::optional<StoryFailure> failure = launch_bdsp_save(console, context)){
        return failure;
    }
    const std::string read = start.saves_in.empty() ? std::string() : read_location_from_save_screen(console, context);
    if (start.saves_in.empty() || location_banner_matches(read, start.saves_in)){
        verify_story_settings(console, context);
        return std::nullopt;
    }
    return StoryFailure{
        "wrong_save", std::format(
            "The save is in \"{}\", and {} starts in {}. Choose the start checkpoint that belongs to the save.",
            read, start.id, start.saves_in
        )
    };
}

//  The rows whose failure ends the run: there is no save to go back to.
std::set<std::string> rows_that_stop(const std::vector<PlanCheckpoint>& rows){
    std::set<std::string> ids;
    for (const PlanCheckpoint& row : rows){
        if (row.on_failure == StoryFailurePolicy::STOP){
            ids.insert(row.id);
        }
    }
    return ids;
}

}   //  namespace


std::string bdsp_rescue_goal(const StoryCheckpoint& checkpoint, const std::string& failure, uint16_t minutes){
    std::string goal = std::format(
        "The program that plays the story of this game by itself (the Auto Story) is stuck in the part \"{}\". "
        "The game is at the start of that part now. Play the part for it. These are its steps, in order:\n",
        checkpoint.title
    );
    for (size_t c = 0; c < checkpoint.steps.size(); c++){
        const BdspStep& step = checkpoint.steps[c];
        goal += std::format("{}. {}: {}\n", c + 1, bdsp_step_for_viewers(step.name), step.why);
    }
    goal += std::format("What went wrong for the program: \"{}\"\n", failure);
    goal += std::format(
        "When the last scene of these steps is over and the player can walk again, call done with reached=true "
        "at once, without another step: the program goes on from exactly that place. If it cannot be done, call "
        "done with reached=false.\n"
        "You have at most {} minutes. Do not save the game, do not reset it, and do not open the menus of the "
        "console (the program saves when you are done).",
        minutes
    );
    return goal;
}


BDSPAutoStory::BDSPAutoStory()
    : RANGE("Checkpoints", checkpoint_database())
    , GAME_LANGUAGE(
        "<b>Game Language:</b><br>The language of the game. A new game gets it (Japanese: the one in kana). "
        "Names of places and items are read in English; in the other languages the program goes by where things are on the screen. "
        "The story was only played in English so far.",
        Gen8ToGen9Languages_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        Language::English
    )
    , PLAYER_LOOK("<b>Player Look:</b><br>For a new game.")
    , PLAYER_NAME(
        false,
        "<b>Player Name:</b><br>For a new game. Letters without accents and digits. "
        "When the game takes fewer letters in its language, the program stops at the name.",
        LockMode::LOCK_WHILE_RUNNING,
        "Lucas", "Lucas"
    )
    , STARTER(
        "<b>Starter Pokemon:</b><br>The checkpoints were made and played with Chimchar. With another starter the first gym needs more training.",
        {
            {StarterChoice::TURTWIG,  "turtwig",  "Turtwig"},
            {StarterChoice::CHIMCHAR, "chimchar", "Chimchar"},
            {StarterChoice::PIPLUP,   "piplup",   "Piplup"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StarterChoice::CHIMCHAR
    )
    , STOP_FOR_STARTER_RNG(
        "<b>Stop for a shiny starter:</b><br>Stop after 00.01, with a save at Lake Verity, for the program \"Starter RNG\" "
        "(its start point is Verity Lakefront). When that is done, play on until you can walk at the lake again, save, and start "
        "this program at 00.03.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , ATTEMPTS_PER_CHECKPOINT(
        "<b>Attempts per Checkpoint:</b><br>A checkpoint that fails loads the save before it and tries again, up to this many times in all.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 1, 10
    )
    , RESTART_AFTER_ERROR(
        "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
        "went wrong, the programs page presses Start again after a minute and the story goes on from the save. "
        "At most 3 times an hour. Never after Stop, or in a new game before its first save. When the board comes "
        "loose from this computer in the middle of a run, it starts again once the board is back.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , AI_RESCUE(
        "<b>The AI rescues when stuck (experimental):</b><br>When a checkpoint fails as often as set above, AI Plays "
        "gets the game at the save before it, with the steps of that checkpoint as its goal. When it says that "
        "it got there, the program plays the next checkpoint and only saves after that. Once for each checkpoint. It is the AI that "
        "is set in the AI Assistant: Claude (Haiku, billed to you by Anthropic), or another one that sees pictures and uses tools.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RESCUE_MAX_COST(
        "<b>Rescue: cost at most (US dollars):</b><br>For each rescue, estimated from the public prices. A model on your own computer costs nothing.",
        LockMode::LOCK_WHILE_RUNNING,
        0.50, 0.01, 10
    )
    , RESCUE_MINUTES(
        "<b>Rescue: minutes at most:</b><br>For each rescue. A local model on a slow computer needs more.",
        LockMode::LOCK_WHILE_RUNNING,
        15, 1, 120
    )
    , RESCUE_COUNT(
        "<b>Rescues in a run at most:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        3, 1, 20
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(RANGE);
    PA_ADD_OPTION(GAME_LANGUAGE);
    PA_ADD_OPTION(PLAYER_LOOK);
    PA_ADD_OPTION(PLAYER_NAME);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(STOP_FOR_STARTER_RNG);
    PA_ADD_OPTION(ATTEMPTS_PER_CHECKPOINT);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(AI_RESCUE);
    PA_ADD_OPTION(RESCUE_MAX_COST);
    PA_ADD_OPTION(RESCUE_MINUTES);
    PA_ADD_OPTION(RESCUE_COUNT);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void BDSPAutoStory::tell_restart(bool saved) const{
    std::string why_not;
    if (RESTART_AFTER_ERROR && !saved){
        why_not = "The new game had not saved yet, so there is no save to go on from.";
    }
    AIPlaysAll::allow_restart(RESTART_AFTER_ERROR && why_not.empty(), why_not);
}


void BDSPAutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    BDSPAutoStory_Descriptor::Stats& stats = env.current_stats<BDSPAutoStory_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    const size_t attempts = ATTEMPTS_PER_CHECKPOINT;
    AIPlaysAll::PartCounts::tells_its_parts();
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", (int)attempts - 1);

    const std::vector<PlanCheckpoint>& story = story_checkpoints();
    if (const std::string missing = RANGE.missing_checkpoint(); !missing.empty()){
        throw UserSetupError(console, std::format("There is no checkpoint {}. Choose the start and end checkpoints again.", missing));
    }
    const size_t first = RANGE.start_index();
    if (RANGE.end_index() >= story.size() || first > RANGE.end_index()){
        throw UserSetupError(console, "The start checkpoint must not come after the end checkpoint.");
    }
    const bool new_game = first == 0;
    const StoryRunPlan plan = plan_story_run(story, first, RANGE.end_index(), STOP_FOR_STARTER_RNG);
    const size_t last = first + plan.rows.size() - 1;

    //  The reads that use text take the language of the game from here.
    set_story_language(GAME_LANGUAGE);
    StoryEnv story_env{env, context, STARTER, PLAYER_NAME, IntroPicks{GAME_LANGUAGE, PLAYER_LOOK.index()}};
    ConsoleStory executor(story_env);
    executor.set_stop_rows(rows_that_stop(plan.rows));

    std::string failed_step;
    CheckpointGo go;
    std::vector<EngineCheckpoint> checkpoints = executor.make_checkpoints(plan.rows);
    tell_steps(checkpoints, first, story.size(), failed_step, go);

    //  A save is loaded from HOME as well: after an error the program leaves
    //  the game there, and "Start again by itself" goes on from it.
    StoryPreflight preflight = StoryPreflight::read(console, context);
    preflight.game_running |= !new_game;
    if (const std::optional<StoryFailure> problem = preflight.check()){
        throw UserSetupError(console, std::string("The story did not start and nothing was pressed. ") +
            (new_game ? "The game has to be running and on the screen: " : "The console has to be on the screen: ") + problem->detail);
    }

    bool ai_rescue = AI_RESCUE;
    if (ai_rescue){
        const std::string why_not = AIPlaysAll::ClaudePlays::why_no_game_rescue(context);
        if (!why_not.empty()){
            ai_rescue = false;
            env.log("The AI cannot rescue in this run: " + why_not, COLOR_ORANGE);
        }
    }

    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Brilliant Diamond and Shining Pearl: Auto Story", bdsp_story_badges());

    //  The checkpoint (in "story") whose start the save is at. None: this
    //  run started a new game, and that has not saved yet.
    std::optional<size_t> save_at;
    if (!new_game){
        save_at = first;
    }
    tell_restart(!new_game);

    auto index_of = [&](const std::string& id){
        size_t index = first;
        while (index < last && story[index].id != id){
            index++;
        }
        return index;
    };
    //  How the story ended, when this run got there.
    std::string story_end;
    auto save_after = [&](size_t index) -> std::optional<StoryFailure>{
        const bool more = index + 1 < story.size();
        const bool hall_of_fame = bdsp_ends_in_hall_of_fame(story[index].id);
        AIPlaysAll::PartCounts::Go saving("Saving the game");
        std::optional<StoryFailure> failure;
        if (hall_of_fame){
            //  No menu to save in: the game does it.
            AIPlaysAll::story_progress_note("The Hall of Fame and the credits");
            story_end = watch_hall_of_fame(console, context)
                ? "The story is over: you are in the Hall of Fame. The game saved by itself, and shows its title screen."
                : "The Champion is beaten, but the title screen did not come after the credits: look at the game yourself. It saves by itself in the Hall of Fame.";
        }else{
            failure = executor.save_checkpoint(more ? story[index + 1].saves_in : std::string());
        }
        if (failure){
            saving.failed(std::format("{}", *failure));
            return failure;
        }
        saving.worked();
        save_at = index + 1;
        if (more){
            RANGE.START_CHECKPOINT.set_by_index(index + 1);
            request_panel_settings_save();
        }else{
            env.log("This was the last checkpoint there is. Choose another start before you press Start again.", COLOR_ORANGE);
        }
        AIPlaysAll::story_progress_saved(std::format("{} {}", story[index].id, story[index].title));
        AIPlaysAll::story_progress_note("");
        tell_restart(true);
        stats.saves++;
        env.update_stats();
        return std::nullopt;
    };
    //  Back to the save. Returns the checkpoint that the game is at.
    auto reload = [&]() -> std::optional<size_t>{
        if (!save_at){
            return std::nullopt;
        }
        stats.resets++;
        env.update_stats();
        AIPlaysAll::run_resets_count();
        if (const std::optional<StoryFailure> failure = launch_bdsp_save(console, context)){
            env.log(std::format("The save could not be loaded: {}", *failure), COLOR_RED);
            return std::nullopt;
        }
        if (!new_game && *save_at == first){
            //  Set at the start of this run, and not saved since.
            verify_story_settings(console, context);
        }
        executor.run_state() = BdspRunState{.pose = {}, .save_loaded = true};
        return save_at;
    };

    StoryGame game;
    game.attempts_per_checkpoint = attempts;
    game.save = [&](StoryBackend&, const EngineCheckpoint& passed) -> std::optional<StoryFailure>{
        stats.checkpoints++;
        env.update_stats();
        const size_t index = index_of(passed.id);
        //  The start of a row that cannot be tried again has no save.
        if (index + 1 < story.size() && story[index + 1].on_failure == StoryFailurePolicy::STOP){
            return std::nullopt;
        }
        return save_after(index);
    };
    game.reload = [&](StoryBackend&, const EngineCheckpoint& failed) -> std::optional<std::string>{
        if (!save_at){
            return std::nullopt;
        }
        AIPlaysAll::story_progress_note(std::format("Something went wrong in {}: back to the last save", failed.id));
        const VideoSnapshot frame = console.video().snapshot();
        send_program_recoverable_error_notification(
            env, NOTIFICATION_ERROR_RECOVERABLE,
            std::format("Checkpoint {} failed. Going back to the last save.", failed.id),
            frame ? ImageViewRGB32(frame) : ImageViewRGB32()
        );
        const std::optional<size_t> start = reload();
        return start ? std::optional<std::string>(story[*start].id) : std::nullopt;
    };

    //  Why the end of this run is not in the save. Empty: it is.
    std::string not_saved;
    try{
        if (!new_game){
            if (const std::optional<StoryFailure> failure = load_start(console, context, story[first])){
                stop_with_error(console, context, std::format("Auto Story could not start {}: {}", story[first].id, *failure));
            }
        }
        executor.run_state() = BdspRunState{.pose = {}, .save_loaded = !new_game};

        std::set<size_t> rescued;
        //  Runs the checkpoints from "from" through "to". Returns the failure.
        auto play = [&](size_t from, size_t to, StoryGame& with){
            RunState state;
            failed_step.clear();
            return run_checkpoints(
                executor.backend(), std::span<EngineCheckpoint>(checkpoints).subspan(from - first, to - from + 1), with, state
            );
        };
        size_t next = first;
        while (next <= last){
            const std::optional<CheckpointFailure> failure = play(next, last, game);
            if (!failure){
                break;
            }
            const size_t failed = index_of(failure->checkpoint_id);
            std::string what = failure_for_people(*failure, checkpoints[failed - first]);
            if (!failure->event_index && !failed_step.empty()){
                //  The step matters more than that there was no way back.
                what = failed_step + " (and there was no save to go back to)";
            }
            env.log("Auto Story: " + what, COLOR_RED);

            //  Only from a save right before it, and a step that failed.
            const bool can_rescue =
                ai_rescue && save_at == failed && failure->event_index && !failure->failure.repeats &&
                rescued.size() < RESCUE_COUNT && !rescued.contains(failed);
            if (!can_rescue){
                stop_with_error(console, context, "Auto Story stopped at " + what);
            }
            rescued.insert(failed);
            stats.rescues++;
            AIPlaysAll::story_progress_note(std::format("Stuck in {}: the AI tries to get past it", story[failed].id));
            if (!reload()){
                stop_with_error(console, context, "Auto Story stopped at " + what);
            }
            const AIPlaysAll::ClaudePlays::GameRescueResult rescue = AIPlaysAll::ClaudePlays::play_game_rescue(
                env, context, AIPlaysAll::ClaudePlays::GameId::BRILLIANT_DIAMOND_SHINING_PEARL, GAME_LANGUAGE,
                bdsp_rescue_goal(story[failed], what, RESCUE_MINUTES),
                RESCUE_MAX_COST, 300, (int64_t)RESCUE_MINUTES * 60000,
                "AI rescue of " + story[failed].id
            );
            if (!rescue.reached || rescue.actions == 0){
                env.log(std::format("The AI did not get past {}: {}", story[failed].id, rescue.note), COLOR_RED);
                stop_with_error(console, context, "Auto Story stopped at " + what);
            }

            //  The AI can be wrong, and a save in the wrong place would lose
            //  the good one. So nothing is saved until the checkpoint after it
            //  passes from there.
            if (failed == last){
                not_saved = std::format("The AI says that it got past {}, but nothing is saved: look where the game is, and save it yourself.", story[failed].id);
                break;
            }
            env.log(std::format("The AI says that it got past {}. Saving after the next checkpoint.", story[failed].id), COLOR_BLUE);
            executor.run_state() = BdspRunState{.pose = {}, .save_loaded = true};
            StoryGame once;
            once.attempts_per_checkpoint = 1;
            once.save = [&](StoryBackend& backend, const EngineCheckpoint& passed){ return game.save(backend, passed); };
            if (const std::optional<CheckpointFailure> wrong = play(failed + 1, failed + 1, once)){
                stop_with_error(console, context, std::format(
                    "Auto Story stopped at {}. The AI said that it got past it, but then it stopped at {}. The save is still the one before {}.",
                    what, failure_for_people(*wrong, checkpoints[failed + 1 - first]), story[failed].id
                ));
            }
            next = failed + 2;
        }
        if (not_saved.empty() && save_at != last + 1){
            not_saved = std::format("The save after {} failed: save the game yourself.", story[last].id);
        }
    }catch (OperationFailedException&){
        stats.errors++;
        env.update_stats();
        throw;
    }

    env.log(std::format("Auto Story: done through {}.", story[last].id), COLOR_BLUE);
    std::string message = not_saved.empty() ? story_end : not_saved;
    if (!not_saved.empty() && last + 1 < story.size()){
        //  The start checkpoint is still the one of the last save.
        message += std::format(" After that, set the start checkpoint to {} and press Start.", story[last + 1].id);
    }
    if (plan.stop == StoryHandoff::STARTER_RNG){
        message += std::string(message.empty() ? "" : " ") +
            "Stopped at Lake Verity for a shiny starter. Run \"Starter RNG\" now, with Verity Lakefront as its start point. "
            "When it is done, play on until you can walk at the lake again, save, and start this program at 00.03.";
    }
    if (!message.empty()){
        env.log("Auto Story: " + message, COLOR_ORANGE);
        console.overlay().add_log(message);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
