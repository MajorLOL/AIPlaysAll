/*  Pokemon LGPE AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonLGPE_AutoStory.h"
#include "PokemonLGPE_AutoStoryConsoleBackend.h"
#include "PokemonLGPE_AutoStoryPlan.h"
#include "PokemonLGPE_AutoStoryPlay.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

using namespace Pokemon;


AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLGPE:AutoStory",
        STRING_POKEMON + " LGPE", "Auto Story",
        "",
        "Play the story of Let's Go, Pikachu! or Let's Go, Eevee! from a new game through the eight badges and Victory Road to the credits after the Pokémon League (checkpoints 00.01 through 19.02). "
        "The program saves after every checkpoint and sets the start below to the next one, and a failure goes back to that save. "
        "Checkpoint 00.01 starts a new game from the HOME screen: the game on the first tile, and a user without a save of it. "
        "A game that is running gets closed without saving. "
        "It was tested on recordings and in a made-up game, not on a console yet. "
        "More in docs/LGPE-AUTOSTORY.md.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::SpecializedController,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : checkpoints(m_stats["Checkpoints"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Checkpoints");
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& checkpoints;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

std::shared_ptr<const StringSelectDatabase> checkpoint_database(){
    const LgpeStoryHooks hooks;
    StringSelectDatabase entries;
    for (const StoryCheckpoint& checkpoint : load_lgpe_story(hooks)){
        entries.add_entry(StringSelectEntry(checkpoint.id, std::format("{} {}", checkpoint.id, checkpoint.title)));
    }
    return std::make_shared<const StringSelectDatabase>(std::move(entries));
}

const EnumDropdownDatabase<StoryLanguage>& language_database(){
    static const EnumDropdownDatabase<StoryLanguage> database{
        {StoryLanguage::ENGLISH, "en", "English"},
        {StoryLanguage::SPANISH, "es", "Espa\xc3\xb1ol"},
        {StoryLanguage::FRENCH,  "fr", "Fran\xc3\xa7" "ais"},
        {StoryLanguage::GERMAN,  "de", "Deutsch"},
        {StoryLanguage::ITALIAN, "it", "Italiano"},
        {StoryLanguage::JAPANESE,            "ja",      "\xe3\x81\xab\xe3\x81\xbb\xe3\x82\x93\xe3\x81\x94"},
        {StoryLanguage::KOREAN,              "ko",      "\xed\x95\x9c\xea\xb5\xad\xec\x96\xb4"},
        {StoryLanguage::CHINESE_SIMPLIFIED,  "zh-hans", "\xe7\xae\x80\xe4\xbd\x93\xe4\xb8\xad\xe6\x96\x87"},
        {StoryLanguage::CHINESE_TRADITIONAL, "zh-hant", "\xe7\xb9\x81\xe9\xab\x94\xe4\xb8\xad\xe6\x96\x87"},
    };
    return database;
}

Language ocr_language(StoryLanguage language){
    switch (language){
    case StoryLanguage::ENGLISH:                return Language::English;
    case StoryLanguage::SPANISH:                return Language::Spanish;
    case StoryLanguage::FRENCH:                 return Language::French;
    case StoryLanguage::GERMAN:                 return Language::German;
    case StoryLanguage::ITALIAN:                return Language::Italian;
    case StoryLanguage::JAPANESE:               return Language::Japanese;
    case StoryLanguage::KOREAN:                 return Language::Korean;
    case StoryLanguage::CHINESE_SIMPLIFIED:     return Language::ChineseSimplified;
    case StoryLanguage::CHINESE_TRADITIONAL:    return Language::ChineseTraditional;
    }
    return Language::English;
}

//  The keyboard has the letters that the program types.
bool types_letters(StoryLanguage language){
    switch (language){
    case StoryLanguage::JAPANESE:
    case StoryLanguage::KOREAN:
    case StoryLanguage::CHINESE_SIMPLIFIED:
    case StoryLanguage::CHINESE_TRADITIONAL:
        return false;
    default:
        return true;
    }
}

//  "01.06" -> 1.
int chapter_of(const std::string& checkpoint_id){
    return std::atoi(checkpoint_id.c_str());
}

//  The checkpoint that is played, for "What failed" (AIPlaysAll_PartCounts.h).
using CheckpointGo = std::optional<AIPlaysAll::PartCounts::Go>;

//  The overlay of a stream shows the checkpoint, its step and the badges, and "go" counts how each
//  try at a checkpoint ends. The last step that failed goes to "failed_step", for when the save
//  cannot be loaded after it.
void tell_steps(std::vector<StoryCheckpoint>& checkpoints, std::string& failed_step, CheckpointGo& go){
    for (size_t index = 0; index < checkpoints.size(); index++){
        StoryCheckpoint& checkpoint = checkpoints[index];
        for (size_t c = 0; c < checkpoint.steps.size(); c++){
            StoryStep& step = checkpoint.steps[c];
            step.run = [
                id = checkpoint.id, title = checkpoint.title, number = index + 1, total = checkpoints.size(),
                c, steps = checkpoint.steps.size(), doing = step.name,
                &failed_step, &go, run = std::move(step.run)
            ](StoryBackend& backend, RunState& state) mutable -> std::optional<StoryFailure>{
                if (c == 0){
                    go.emplace(std::format("{} {}", id, title));
                    AIPlaysAll::story_progress_part(chapter_of(id), id, title, number, total, badges_before(id));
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
                    failed_step = std::format("{}, step {} \"{}\": {}", id, c + 1, doing, *failure);
                    if (go){
                        go->failed(std::format("{}: {}", doing, *failure));
                        go.reset();
                    }
                }else if (c + 1 == steps){
                    AIPlaysAll::story_progress_badge(badge_of(id));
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

std::string failure_for_people(const CheckpointFailure& failure, const StoryCheckpoint& checkpoint){
    if (failure.event_index && *failure.event_index < checkpoint.steps.size()){
        return std::format(
            "{}, step {} \"{}\": {}",
            failure.checkpoint_id, *failure.event_index + 1, checkpoint.steps[*failure.event_index].name, failure.failure
        );
    }
    return std::format("{}: {}", failure.checkpoint_id, failure.failure);
}

//  With a picture of where it went wrong, and then to HOME.
[[noreturn]] void stop_with_error(ConsoleHandle& console, JoyconContext& context, std::string message){
    context.wait_for_all_requests();
    const VideoSnapshot frame = console.video().snapshot();
    go_home(console, context);
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT, std::move(message), console, frame.frame
    );
}

}   //  namespace


AutoStory::AutoStory()
    : RANGE("Checkpoints", checkpoint_database())
    , CONTROLLER(
        "<b>What you need:</b><br>A board that plays as a wireless right Joy-Con: these games take no Pro Controller. "
        "To catch a Pokemon the program swings the Joy-Con, as in the game. That was never tried on a console: it goes "
        "through eight ways to swing until one throws the ball."
    )
    , GAME_LANGUAGE(
        "<b>Game Language:</b><br>The language of the game. A new game gets it, and the program reads the names of wild Pokemon in it. "
        "The names below can only be typed in English, Spanish, French, German and Italian.",
        language_database(),
        LockMode::LOCK_WHILE_RUNNING,
        StoryLanguage::ENGLISH
    )
    , PLAYER_NAME(
        false,
        "<b>Player Name:</b><br>For a new game. At most 12 letters without accents, or digits.",
        LockMode::LOCK_WHILE_RUNNING,
        "Red", "Red"
    )
    , RIVAL_NAME(
        false,
        "<b>Rival Name:</b><br>For a new game. At most 12 letters without accents, or digits.",
        LockMode::LOCK_WHILE_RUNNING,
        "Trace", "Trace"
    )
    , ATTEMPTS_PER_CHECKPOINT(
        "<b>Attempts per Checkpoint:</b><br>A checkpoint that fails loads the save before it and tries again, up to this many times in all.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 1, 10
    )
    , LOAD_SAVE_FIRST(
        "<b>Load the save first:</b><br>A run from a checkpoint after 00.01 loads the save before it starts. "
        "Off: it starts from wherever the game is, which must be the start of that checkpoint.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , RESTART_AFTER_ERROR(
        "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
        "went wrong, AIPlaysAll presses Start again after a minute and the story goes on from the save. "
        "At most 3 times an hour. Never after Stop, or in a new game before its first save. When the board comes "
        "loose from this computer in the middle of a run, it starts again once the board is back.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(RANGE);
    PA_ADD_OPTION(CONTROLLER);
    PA_ADD_OPTION(GAME_LANGUAGE);
    PA_ADD_OPTION(PLAYER_NAME);
    PA_ADD_OPTION(RIVAL_NAME);
    PA_ADD_OPTION(ATTEMPTS_PER_CHECKPOINT);
    PA_ADD_OPTION(LOAD_SAVE_FIRST);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void AutoStory::tell_restart(bool saved) const{
    std::string why_not;
    if (RESTART_AFTER_ERROR){
        if (!saved){
            why_not = "The new game had not saved yet, so there is no save to go on from.";
        }else if (!LOAD_SAVE_FIRST){
            why_not = "\"Load the save first\" is off, so a restart would not know where the game is.";
        }
    }
    AIPlaysAll::allow_restart(RESTART_AFTER_ERROR && why_not.empty(), why_not);
}


void AutoStory::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    JoyconContext context(scope, env.console.controller<RightJoycon>());
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    const size_t attempts = ATTEMPTS_PER_CHECKPOINT;
    AIPlaysAll::PartCounts::tells_its_parts();
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", (int)attempts - 1);

    const StoryLanguage language = GAME_LANGUAGE;
    LgpeConsoleBackend backend(console, context, ocr_language(language));
    StoryPlayer player(backend);
    LgpeStoryHooks hooks;
    hooks.player = &player;
    hooks.start_game = [&]{
        return start_story_game(console, context);
    };
    hooks.new_game = StoryNewGame{
        .language = (size_t)language,
        .player = PLAYER_NAME,
        .rival = RIVAL_NAME,
    };
    std::string failed_step;
    CheckpointGo go;
    std::vector<StoryCheckpoint> checkpoints = load_lgpe_story(hooks);
    tell_steps(checkpoints, failed_step, go);

    if (const std::string missing = RANGE.missing_checkpoint(); !missing.empty()){
        throw UserSetupError(console, std::format("There is no checkpoint {}. Choose the start and end checkpoints again.", missing));
    }
    const size_t first = RANGE.start_index();
    const size_t last = RANGE.end_index();
    if (last >= checkpoints.size() || first > last){
        throw UserSetupError(console, "The start checkpoint must not come after the end checkpoint.");
    }
    const bool new_game = starts_new_game(checkpoints[first]);
    if (new_game){
        if (!types_letters(language)){
            throw UserSetupError(
                console,
                "The program cannot type names on the keyboard of this language. Start the game yourself, "
                "save it in Pallet Town after leaving the house, and start from checkpoint 00.02."
            );
        }
        for (const std::string& name : {hooks.new_game.player, hooks.new_game.rival}){
            if (const std::string problem = why_no_story_name(name); !problem.empty()){
                throw UserSetupError(console, problem);
            }
        }
        //  This shows that nobody is in a game.
        if (!story_on_switch_home(console, context)){
            throw UserSetupError(
                console,
                "A new game starts from the HOME screen of the console, with the game on the first tile and a user without a save of it. "
                "The HOME screen does not show."
            );
        }
    }

    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Let's Go: Auto Story", lgpe_story_badges());

    //  The checkpoint whose start the save is at. None: there is no save of
    //  this run, and none was loaded.
    std::optional<size_t> save_at;
    if (!new_game && LOAD_SAVE_FIRST){
        save_at = first;
    }
    tell_restart(!new_game);

    auto index_of = [&](const std::string& id){
        size_t index = 0;
        while (index + 1 < checkpoints.size() && checkpoints[index].id != id){
            index++;
        }
        return index;
    };

    StoryGame game;
    game.attempts_per_checkpoint = attempts;
    game.save = [&](StoryBackend&, const StoryCheckpoint& passed) -> std::optional<StoryFailure>{
        const size_t index = index_of(passed.id);
        stats.checkpoints++;
        env.update_stats();
        AIPlaysAll::PartCounts::Go saving("Saving the game");
        //  (At its end the game has saved by itself.)
        if (std::optional<StoryFailure> failure = ends_the_story(passed) ? std::nullopt : player.save()){
            saving.failed(std::format("{}", *failure));
            return failure;
        }
        saving.worked();
        save_at = index + 1;
        if (index + 1 < checkpoints.size()){
            RANGE.START_CHECKPOINT.set_by_index(index + 1);
            request_panel_settings_save();
        }else{
            env.log("This was the last checkpoint there is. Choose another start before you press Start again.", COLOR_ORANGE);
        }
        AIPlaysAll::story_progress_saved(std::format("{} {}", passed.id, passed.title));
        AIPlaysAll::story_progress_note("");
        tell_restart(true);
        stats.saves++;
        env.update_stats();
        return std::nullopt;
    };
    //  Back to the save, or to HOME for another new game.
    game.reload = [&](StoryBackend&, const StoryCheckpoint& failed) -> std::optional<std::string>{
        if (!save_at && !new_game){
            //  "Load the save first" is off: the save is not known.
            return std::nullopt;
        }
        AIPlaysAll::story_progress_note(std::format("Something went wrong in {}: back to the last save", failed.id));
        const VideoSnapshot frame = console.video().snapshot();
        send_program_recoverable_error_notification(
            env, NOTIFICATION_ERROR_RECOVERABLE,
            std::format("Checkpoint {} failed. Going back to the last save.", failed.id),
            frame ? ImageViewRGB32(frame) : ImageViewRGB32()
        );
        stats.resets++;
        env.update_stats();
        AIPlaysAll::run_resets_count();
        if (!save_at){
            go_home(console, context);
            return checkpoints[first].id;
        }
        if (const std::optional<StoryFailure> failure = load_story_save(env, console, context)){
            backend.log(std::format("The save could not be loaded: {}", *failure));
            return std::nullopt;
        }
        const std::string saved = checkpoints[std::min(*save_at, checkpoints.size() - 1)].id;
        player.loaded();
        const std::string next = checkpoint_after_load(saved, player.needs_training(), player.needs_kinds());
        if (next == saved || index_of(next) < first){
            return saved;
        }
        env.log(
            player.lost_battle()
                ? std::format("The battle was lost: {} again, for the experience.", next)
                : std::format("Too few kinds of Pokemon are caught: {} again.", next),
            COLOR_BLUE
        );
        return next;
    };

    try{
        if (save_at){
            if (const std::optional<StoryFailure> failure = load_story_save(env, console, context)){
                stop_with_error(console, context, std::format("Auto Story: the save could not be loaded: {}", *failure));
            }
        }
        RunState state;
        const std::optional<CheckpointFailure> failure = run_checkpoints(
            backend, std::span<StoryCheckpoint>(checkpoints).subspan(first, last - first + 1), game, state
        );
        backend.let_go();
        if (failure){
            std::string what = failure_for_people(*failure, checkpoints[index_of(failure->checkpoint_id)]);
            if (!failure->event_index && !failed_step.empty()){
                //  The step matters more than that there was no way back.
                what = failed_step + " (and there was no save to go back to)";
            }
            stop_with_error(console, context, "Auto Story stopped at " + what);
        }
    }catch (OperationFailedException&){
        stats.errors++;
        env.update_stats();
        throw;
    }

    env.log(std::format("Auto Story: done through {}.", checkpoints[last].id), COLOR_BLUE);
    std::string message;
    if (save_at != last + 1){
        message = std::format("The save after {} failed: save the game yourself.", checkpoints[last].id);
        env.log("Auto Story: " + message, COLOR_ORANGE);
        console.overlay().add_log(message);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message);
    if (GO_HOME_WHEN_DONE){
        go_home(console, context);
    }
}



}
}
}
