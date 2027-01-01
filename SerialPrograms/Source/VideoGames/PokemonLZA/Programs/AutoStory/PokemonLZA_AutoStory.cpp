/*  PokemonLZA AutoStory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Actions/PokemonLZA_AutoStoryNewGame.h"
#include "Actions/PokemonLZA_AutoStoryWorldWalks.h"
#include "VideoGames/PokemonLZA/Programs/MysteryGift/PokemonLZA_ClaimMysteryGift.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_FollowStory.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "PokemonLZA_AutoStoryScreenEvents.h"
#include "PokemonLZA_AutoStoryConsoleBackend.h"
#include "PokemonLZA_AutoStoryFiles.h"
#include "PokemonLZA_AutoStoryGame.h"
#include "PokemonLZA_AutoStoryStarts.h"
#include "PokemonLZA_AutoStoryPlan.h"
#include "PokemonLZA_AutoStory.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;
using namespace std::chrono_literals;


AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:AutoStory",
        std::format("{} LZA", STRING_POKEMON), "Auto Story",
        "Programs/PokemonLZA/AutoStory.html",
        "Play the main story of Pokemon Legends: Z-A from a new game through Main Mission 03 (checkpoints 01.00a through 03.11), "
        "choosing the selected starter. "
        "After every autosave of the game the start below is set to it, and a failure goes back to the latest save and on from there. "
        "Checkpoint 01.00a starts a new game (delete the save first): it goes to HOME, closes the game that runs (save in it first), opens this one (its tile among the first 8) "
        "and makes the language, look and name below, up to Confirm Choices. 01.00b starts on Confirm Choices (made by the program or by hand), "
        "checks them and confirms. "
        "Later checkpoints load the latest save first, unless that is turned off. "
        "Parts of your own can be added as files (docs/LZA-AUTOSTORY.md).",
        //  AIPlaysAll: the story is dayfine's, played on their console. One run
        //  with AIPlaysAll on a console came to its end (31 December 2026).
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : checkpoints(m_stats["Checkpoints"])
        , missions(m_stats["Missions"])
        , battles(m_stats["Battles"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Checkpoints");
        //  After the last checkpoint.
        m_display_order.emplace_back("Missions", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& checkpoints;
    std::atomic<uint64_t>& missions;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

//  With the files of the user that can be used; the others are told at the start.
std::shared_ptr<const StringSelectDatabase> checkpoint_database(){
    PlzaConsoleHooks no_hooks;
    StringSelectDatabase entries;
    for (const StoryCheckpoint& checkpoint : load_plza_story(no_hooks, read_own_story_files(own_story_folder()).plans).checkpoints){
        entries.add_entry(StringSelectEntry(checkpoint.id, std::format("{} {}", checkpoint.id, checkpoint.title)));
    }
    return std::make_shared<const StringSelectDatabase>(std::move(entries));
}

//  The files of the user as they are now, so that a change to one counts at
//  the next start. Throws UserSetupError when one cannot be used.
StoryPlanTexts own_plans(ConsoleHandle& console){
    OwnStoryFiles own = read_own_story_files(own_story_folder());
    if (!own.problems.empty()){
        std::string message = std::format("A story file in {} cannot be used:", own_story_folder());
        for (const std::string& problem : own.problems){
            message += "\n" + problem;
        }
        throw UserSetupError(console, std::move(message));
    }
    for (const auto& [name, text] : own.plans){
        console.log(std::format("Auto Story: the story file {} is used.", name));
    }
    return std::move(own.plans);
}

//  The dropdowns list the checkpoints as they were when the page was opened.
void check_same_checkpoints(ConsoleHandle& console, const Pokemon::StoryRangeOptions& range, std::span<const StoryCheckpoint> checkpoints){
    if (const std::string missing = range.missing_checkpoint(); !missing.empty()){
        throw UserSetupError(console, std::format(
            "Checkpoint {} was set as the start or the end, but it is not in the list now: its story file is gone or has another id. "
            "Put the file back, or choose the start and end checkpoints again.", missing
        ));
    }
    const std::shared_ptr<const StringSelectDatabase> database = range.START_CHECKPOINT.database();
    const StringSelectDatabase& listed = *database;
    const std::vector<StringSelectEntry>& entries = listed.case_list();
    const bool same = std::equal(
        entries.begin(), entries.end(), checkpoints.begin(), checkpoints.end(),
        [](const StringSelectEntry& entry, const StoryCheckpoint& checkpoint){ return entry.slug == checkpoint.id; }
    );
    if (!same){
        throw UserSetupError(console, "The story files changed the list of checkpoints. Go back to the list of programs and open this program again.");
    }
}

void check_checkpoint_range(ConsoleHandle& console, size_t first, size_t last, size_t checkpoints){
    if (last >= checkpoints){
        throw UserSetupError(console, "The checkpoint selection is out of range: pick the start and end checkpoints again.");
    }
    if (first > last){
        throw UserSetupError(console, "The start checkpoint must not come after the end checkpoint.");
    }
}

const EnumDropdownDatabase<StarterChoice>& starter_database(){
    static const EnumDropdownDatabase<StarterChoice> database{
        {StarterChoice::CHIKORITA, "chikorita", "Chikorita"},
        {StarterChoice::TOTODILE,  "totodile",  "Totodile"},
        {StarterChoice::TEPIG,     "tepig",     "Tepig"},
    };
    return database;
}

//  The walk from 01.03's start to each starter (console B, 2026-11-20);
//  Chikorita: none, the plan's legs ([-66, 600] held). All three hold the
//  stick directly for 600 ms with no L recenter.
std::optional<StoryMove> starter_move(StarterChoice starter){
    switch (starter){
    case StarterChoice::TOTODILE:
        return StoryMove{.legs = {{.turn = -50, .walk = 600ms}}, .style = StoryWalkStyle::HELD};
    case StarterChoice::TEPIG:
        return StoryMove{.legs = {{.turn = -34, .walk = 600ms}}, .style = StoryWalkStyle::HELD};
    case StarterChoice::CHIKORITA:
        break;
    }
    return std::nullopt;
}

//  Before `run_from` (dash is not unlocked yet), each step's run legs walk.
void walk_before(std::vector<StoryCheckpoint>& checkpoints, std::string_view run_from, StoryEnv& story){
    for (StoryCheckpoint& checkpoint : checkpoints){
        const bool walk_only = checkpoint.id < run_from;
        for (StoryStep& step : checkpoint.steps){
            step.run = [&story, walk_only, run = std::move(step.run)](PlzaBackend& backend, Pokemon::RunState& state) mutable{
                story.walk_only = walk_only;
                return run(backend, state);
            };
        }
    }
}

//  "battle_totodile" -> "Battle totodile", for the viewers of a stream.
std::string step_for_viewers(std::string_view name){
    std::string ret(name);
    std::replace(ret.begin(), ret.end(), '_', ' ');
    if (!ret.empty()){
        ret[0] = (char)std::toupper((unsigned char)ret[0]);
    }
    return ret;
}

//  The main mission of a checkpoint: "03.02b" -> 3.
int mission_of(std::string_view checkpoint_id){
    int mission = 0;
    std::from_chars(checkpoint_id.data(), checkpoint_id.data() + checkpoint_id.size(), mission);
    return mission;
}

//  The last step that failed, for the messages. A failed checkpoint's own
//  failure can be another one: the reload after it that had no start.
struct FailedStep{
    size_t number = 0;
    std::string name = {};
    std::string failure = {};
};

//  "03.02b, step 5 battle_totodile: battle_lost: ...".
std::string failure_for_people(const CheckpointFailure& failed, const FailedStep& step){
    if (step.number == 0){
        return std::format("{}: {}", failed.checkpoint_id, failed.failure);
    }
    return std::format("{}, step {} {}: {}", failed.checkpoint_id, step.number, step.name, step.failure);
}

//  The checkpoint that is played, for "What failed" (AIPlaysAll_PartCounts.h).
using CheckpointGo = std::optional<AIPlaysAll::PartCounts::Go>;

//  `failure` ended this try at the checkpoint `title`. A lost battle is bad luck, and the commentator
//  of the stream may say something about it.
void tell_failure(CheckpointGo& go, const std::string& title, const std::string& doing, const Pokemon::StoryFailure& failure){
    const bool lost = failure.code == "battle_lost";
    if (lost){
        AIPlaysAll::Commentary::comment_on(
            AIPlaysAll::Commentary::Event::BATTLE_LOST, AIPlaysAll::Twitch::place_for_viewers(title)
        );
    }
    if (!go){
        return;
    }
    const std::string why = std::format("{}: {}", doing, failure);
    if (lost){
        go->failed_by_luck(why);
    }else{
        go->failed(why);
    }
    go.reset();
}

//  Each step tells the stream's overlay what it does, `failed` how it failed, and `go` how each try
//  at a checkpoint ends.
void tell_steps(std::vector<StoryCheckpoint>& checkpoints, FailedStep& failed, CheckpointGo& go){
    for (StoryCheckpoint& checkpoint : checkpoints){
        const size_t count = checkpoint.steps.size();
        for (size_t c = 0; c < count; c++){
            StoryStep& step = checkpoint.steps[c];
            step.run = [
                &failed, &go, id = checkpoint.id, title = checkpoint.title, number = c + 1, count,
                name = step.name, doing = step_for_viewers(step.name), run = std::move(step.run)
            ](
                PlzaBackend& backend, Pokemon::RunState& state
            ) mutable -> std::optional<Pokemon::StoryFailure>{
                if (number == 1){
                    go.emplace(std::format("{} {}", id, title));
                }
                AIPlaysAll::story_progress_step(number, count, doing);
                failed = FailedStep{};
                std::optional<Pokemon::StoryFailure> failure;
                try{
                    failure = run(backend, state);
                }catch (OperationFailedException& e){
                    if (go){
                        go->failed(std::format("{}: {}", doing, e.message()));
                        go.reset();
                    }
                    throw;
                }
                if (failure && !failure->resume_at_action){
                    failed = FailedStep{.number = number, .name = name, .failure = std::format("{}", *failure)};
                    tell_failure(go, title, doing, *failure);
                }else if (!failure && number == count && go){
                    go->worked();
                    go.reset();
                }
                return failure;
            };
        }
    }
}

} // namespace

const EnumDropdownDatabase<NewGameLanguage>& new_game_language_database(){
    static const EnumDropdownDatabase<NewGameLanguage> database{
        {NewGameLanguage::English,             "en",      "English"},
        {NewGameLanguage::SpanishSpain,        "es-ES",   "Espa\xc3\xb1ol (Espa\xc3\xb1" "a)"},
        {NewGameLanguage::SpanishLatinAmerica, "es-419",  "Espa\xc3\xb1ol (Latinoam\xc3\xa9rica)"},
        {NewGameLanguage::French,              "fr",      "Fran\xc3\xa7" "ais"},
        {NewGameLanguage::German,              "de",      "Deutsch"},
        {NewGameLanguage::Italian,             "it",      "Italiano"},
        {NewGameLanguage::Japanese,            "ja",      "Japanese"},
        {NewGameLanguage::Korean,              "ko",      "Korean"},
        {NewGameLanguage::ChineseSimplified,   "zh-Hans", "Chinese (Simplified)"},
        {NewGameLanguage::ChineseTraditional,  "zh-Hant", "Chinese (Traditional)"},
    };
    return database;
}

namespace{

//  Throws UserSetupError, before any press, if `choices` cannot play the new game.
void check_new_game_choices(ConsoleHandle& console, std::span<const StoryCheckpoint> checkpoints, const NewGameChoices& choices){
    if (checkpoints.empty() || !checkpoint_starts_without_save(checkpoints.front())){
        return;
    }
    if (const std::optional<std::string> problem = new_game_run_problem(checkpoints, choices)){
        throw UserSetupError(console, *problem);
    }
}

//  Confirm Choices proves the save is fresh, so it is checked before any
//  press, the connect press included. A new game goes to HOME with the
//  controller, so there the controller comes first: one that the console
//  refuses would look like a HOME that is not found.
void connect_controller(ConsoleHandle& console, ProControllerContext& context, const StoryCheckpoint& first_row){
    const bool new_game = checkpoint_makes_new_game_choices(first_row);
    if (!new_game && checkpoint_starts_without_save(first_row)){
        require_confirm_choices(console, context);
    }
    require_player(console, context, BUTTON_L);
    if (new_game){
        go_to_new_game_home(console, context);
    }
}

//  First checkpoint whose walks hold B to run; dash unlocks after Taunie's battle in 03.02b.
constexpr std::string_view RUN_FROM = "03.03";

//  Captures the failure screenshot while the game is still on screen, then
//  immediately suspends to Switch HOME so PLZA cannot be attacked or overwrite
//  the save while stopped.
[[noreturn]] void stop_with_error(
    ConsoleHandle& console, ProControllerContext& context,
    ErrorReportMode mode, std::string message
){
    const VideoSnapshot frame = console.video().snapshot();
    go_home(console, context);
    OperationFailedExceptionWithScreenshot::fire(mode, std::move(message), console, frame.frame);
}

//  A run after the new game starts from the latest save, not from wherever
//  the game is. Throws OperationFailedException if it does not load.
void load_first_save(ConsoleHandle& console, ProControllerContext& context, StoryGame& game, PlzaBackend& backend, const StoryCheckpoint& checkpoint){
    const std::optional<Pokemon::StoryFailure> loaded = load_checkpoint_start(game, backend, checkpoint);
    if (loaded){
        stop_with_error(
            console, context, ErrorReportMode::SEND_ERROR_REPORT,
            std::format("Auto Story: could not load the save for {}: {}", checkpoint.id, *loaded)
        );
    }
    console.log(std::format("Auto Story: loaded the latest save for {}.", checkpoint.id));
}

//  The same reading on this many frames in a row, within the budget.
constexpr size_t SIGNATURE_AGREEING_FRAMES = 3;
constexpr size_t SIGNATURE_FRAME_BUDGET = 20;
constexpr Milliseconds SIGNATURE_POLL = 500ms;

//  Nothing read when the frames never agree. Presses nothing.
StartSignature read_start_signature(ConsoleHandle& console, ProControllerContext& context){
    std::optional<StartSignature> last;
    size_t agreeing = 0;
    for (size_t frame = 0; frame < SIGNATURE_FRAME_BUDGET; frame++){
        context.wait_for(SIGNATURE_POLL);
        const VideoSnapshot snapshot = console.video().snapshot();
        const StartSignature read = snapshot ? read_start_screen(*snapshot.frame) : StartSignature{};
        agreeing = last == read ? agreeing + 1 : 1;
        last = read;
        if (agreeing >= SIGNATURE_AGREEING_FRAMES && read != StartSignature{}){
            return read;
        }
    }
    return StartSignature{};
}

//  On the overworld, also opens the full map for wild_zone and caches the pin
//  so the checkpoint's first map action does not immediately reopen the map.
StartSignature read_start_position(StoryEnv& story, PlzaBackend& backend){
    StartSignature read = read_start_signature(story.env.console, story.context);
    if (read != StartSignature{}){
        const std::optional<MapPoint> pin = read_pin_on_map(story, backend);
        story.cached_map_pin = pin;
        read.wild_zone = wild_zone_from_map(pin);
    }
    return read;
}

//  The checkpoint to play from: `first` or an earlier one, by where the player
//  stands. An unknown start throws "start_position_unknown": nothing runs
//  from the wrong place.
size_t checked_first_checkpoint(
    StoryEnv& story, PlzaBackend& backend,
    std::span<const StoryCheckpoint> checkpoints, size_t first, std::span<const CheckpointStart> starts, bool reads_map
){
    ConsoleHandle& console = story.env.console;
    //  The new game's checkpoints, before any save.
    if (find_start(starts, checkpoints[first].id) == nullptr){
        console.log(std::format("Auto Story: {} has no start signature: running it, no start check", checkpoints[first].id));
        backend.log(std::format("[Boundary] {} start: unchecked", checkpoints[first].id));
        return first;
    }
    const StartSignature read = reads_map
        ? read_start_position(story, backend)
        : read_start_signature(console, story.context);
    std::optional<size_t> from = checkpoint_at(checkpoints, starts, first, read);
    //  AIPlaysAll: an earlier start that half the city fits is a guess.
    if (from && *from != first && !names_one_place(find_start(starts, checkpoints[*from].id)->signature)){
        from.reset();
    }
    if (!from){
        stop_with_error(
            console, story.context, ErrorReportMode::NO_ERROR_REPORT,
            std::format(
                "Auto Story: start_position_unknown: the screen ({}) matches no checkpoint start up to {}; nothing was run. "
                "Is the save after Main Mission 3? Then start Follow the Story instead.",
                to_string(read), checkpoints[first].id
            )
        );
    }
    if (*from != first){
        console.log(std::format(
            "Auto Story: the save is at {}'s start ({}), not {}'s: running from {}", checkpoints[*from].id, to_string(read), checkpoints[first].id, checkpoints[*from].id
        ));
    }else{
        console.log(std::format("Auto Story: the screen ({}) is {}'s start", to_string(read), checkpoints[first].id));
    }
    backend.log(std::format("[Boundary] {} start: pinned by minimap", checkpoints[*from].id));
    return *from;
}

//  The story does not need the gift: what goes wrong is told, and the game is
//  brought back to the overworld for what comes next. Returns what came of it.
std::string get_free_vivillon(SingleSwitchProgramEnvironment& env, StoryEnv& story, EventNotificationOption& recoverable){
    if (free_vivillon_is_over()){
        env.console.log("Auto Story: no free Vivillon: it ended on 26 February 2027.");
        return {};
    }
    AIPlaysAll::story_progress_note("Getting the free Vivillon from Mystery Gift");
    story.cached_map_pin.reset();
    std::string told;
    VideoSnapshot frame;
    //  Before the gift: the last checkpoint itself is not known to save, and
    //  a load after a gift that went wrong must not undo it.
    bool saved = false;
    FreeVivillon result;
    try{
        saved = save_game_to_menu(env.console, story.context);
        if (saved){
            result = claim_free_vivillon(env.console, story.context, new_game_ocr_language(story.new_game.language));
            told = tell_free_vivillon(result);
            frame = result.claim.frame;
        }else{
            told = "The program did not get the free Vivillon: the game could not be saved first. " + GET_VIVILLON_LATER;
        }
    }catch (OperationFailedException& e){
        told = std::format("The free Vivillon was not received: {} {}", e.message(), GET_VIVILLON_LATER);
    }
    const bool good = result.received() && result.saved;
    env.console.log(std::format("Auto Story: {}", told), good ? COLOR_BLUE : COLOR_RED);
    if (result.received() && !result.saved){
        //  The story loads the save after a failure: that could lose the gift.
        stop_with_error(env.console, story.context, ErrorReportMode::SEND_ERROR_REPORT, told);
    }
    if (!good){
        if (!frame){
            frame = env.console.video().snapshot();
        }
        send_program_recoverable_error_notification(env, recoverable, told, frame ? ImageViewRGB32(frame) : ImageViewRGB32());
    }
    if (result.on_overworld || back_to_overworld(env.console, story.context)){
        return told;
    }
    if (!saved){
        env.console.log("Auto Story: going on from the screen that shows: there is no save to go back to that is sure to be after the last checkpoint.", COLOR_ORANGE);
        return told;
    }
    go_home(env.console, story.context);
    if (const std::optional<StoryFailure> not_loaded = reload_latest_save(story)){
        stop_with_error(
            env.console, story.context, ErrorReportMode::SEND_ERROR_REPORT,
            std::format("{} After that the save did not load: {}", told, *not_loaded)
        );
    }
    return told;
}

} // namespace


AutoStory::AutoStory()
    : RANGE("Checkpoints", checkpoint_database())
    , GAME_LANGUAGE(
        "<b>Game Language:</b><br>For a new game: 01.00a picks it on the game's language list, 01.00b checks it on \"Confirm Choices\". "
        "For a run from a save too: the program reads the names of places, and of the free Vivillon, in it.",
        new_game_language_database(),
        LockMode::LOCK_WHILE_RUNNING,
        NewGameLanguage::English
    )
    , PLAYER_LOOK(
        "<b>Player Look:</b><br>For a new game: 1 to 4 along the top row of the game's choices, 5 to 8 along the bottom.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 8
    )
    , PLAYER_NAME(
        /*is_password=*/false,
        "<b>Player Name:</b><br>For a new game. Letters, digits and - / : ' , . ? ! (the keyboard's first page); "
        "at most 12 characters, 6 in Japanese, Korean and Chinese.",
        LockMode::LOCK_WHILE_RUNNING, /*default_value=*/"Kosmos", /*placeholder_text=*/"Kosmos"
    )
    , ATTEMPTS_PER_CHECKPOINT(
        "<b>Attempts per Checkpoint:</b><br>A failed checkpoint that started from a save loads it and tries again, up to this many times in all. "
        "Any other failure goes back to the latest save as often, and the story goes on from there.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/3, /*min_value=*/1, /*max_value=*/5
    )
    , LOAD_SAVE_FIRST(
        "<b>Load the save first:</b><br>A run from a checkpoint after 01.00b loads the latest save before it starts. "
        "Off: it starts from wherever the game is, which must be that checkpoint's start.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/true
    )
    , RESTART_AFTER_ERROR(
        "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
        "went wrong (after its attempts), the programs page presses Start again after a minute: the story goes on "
        "from the latest save. At most 3 times an hour, and not again when a restart from a save stops again "
        "before it saves. Never after Stop, a setup error (board, capture card, the start), in a new game before "
        "its first save, or with \"Load the save first\" off. When the board comes loose from this computer in the "
        "middle of a run, it starts again once the board is back. Close the error card to prevent it.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/false
    )
    , FREE_VIVILLON(
        "<b>Get the free Vivillon:</b><br>Mystery Gift opens at the last checkpoint of the list. A run that ends there gets the free Vivillon "
        "with the Poke Ball pattern over the Internet (until 26 February 2027, 01:59 UTC). The user of the console must be linked to a Nintendo Account. "
        "Without the gift the story goes on just the same.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/true
    )
    , GO_ON_AFTER_LAST(
        "<b>Go on after the last checkpoint:</b><br>A run that ends at the last checkpoint of the list plays on without checkpoints: "
        "it walks to the marker of each next mission, like the program Follow the Story.",
        LockMode::LOCK_WHILE_RUNNING,
        /*default_value=*/true
    )
    , STARTER(
        "<b>Starter:</b><br>The starter to pick in 01.03.",
        starter_database(),
        LockMode::LOCK_WHILE_RUNNING,
        StarterChoice::CHIKORITA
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
    PA_ADD_OPTION(ATTEMPTS_PER_CHECKPOINT);
    PA_ADD_OPTION(LOAD_SAVE_FIRST);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(FREE_VIVILLON);
    PA_ADD_OPTION(GO_ON_AFTER_LAST);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(BATTLE_AI);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

//  May the programs page start it again after a failure? A new game only
//  after its first save: before it there is nothing to go on from. `problem`:
//  what else keeps a restart from going on from the save.
void AutoStory::allow_restart(bool new_game_unsaved, std::string problem) const{
    std::string why_not;
    if (!RESTART_AFTER_ERROR){
        //  Off: nothing to say.
    }else if (new_game_unsaved){
        why_not = "The new game had not saved yet, so there is no save to go on from.";
    }else if (!LOAD_SAVE_FIRST){
        why_not = "\"Load the save first\" is off, so a restart would not know where the game is.";
    }else{
        why_not = std::move(problem);
    }
    AIPlaysAll::allow_restart(RESTART_AFTER_ERROR && why_not.empty(), why_not);
}

void AutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    const size_t attempts = ATTEMPTS_PER_CHECKPOINT;
    AIPlaysAll::PartCounts::tells_its_parts();
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", (int)attempts - 1);
    const NewGameChoices new_game{.language = GAME_LANGUAGE, .look = PLAYER_LOOK, .name = PLAYER_NAME};
    StoryEnv story{.env = env, .context = context, .battle_ai = BATTLE_AI, .new_game = new_game};
    AutosaveSightings sightings;
    PlzaConsoleHooks hooks = plza_console_hooks(story, sightings, starter_move(STARTER));
    StoryData story_data = load_plza_story(hooks, own_plans(env.console));
    note_autosaves(story_data.checkpoints, sightings);
    std::vector<StoryCheckpoint>& checkpoints = story_data.checkpoints;
    check_same_checkpoints(env.console, RANGE, checkpoints);
    walk_before(checkpoints, RUN_FROM, story);
    FailedStep failed_step;
    CheckpointGo go;
    tell_steps(checkpoints, failed_step, go);
    size_t first = RANGE.start_index();
    const size_t last = RANGE.end_index();
    check_checkpoint_range(env.console, first, last, checkpoints.size());
    check_new_game_choices(env.console, std::span<const StoryCheckpoint>(checkpoints).subspan(first, last - first + 1), new_game);
    connect_controller(env.console, context, checkpoints[first]);
    const bool without_save = checkpoint_starts_without_save(checkpoints[first]);
    bool new_game_unsaved = without_save;
    allow_restart(new_game_unsaved);
    //  The game has no gym badges.
    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Legends: Z-A: Auto Story", {});

    PlzaConsoleBackend backend(story);
    StoryGame game = make_plza_story_game(story, story_data, sightings);
    RunState state;
    CheckpointRunOptions run_options{
        .attempts_per_checkpoint = attempts, .reload_when_chained = story_data.reload_when_chained,
        .starts = story_data.starts,
        .read_start = [&story, &backend](const StartSignature& start){
            return start.wild_zone ? read_start_position(story, backend) : read_start_signature(story.env.console, story.context);
        },
    };
    if (!without_save){
        if (LOAD_SAVE_FIRST){
            load_first_save(env.console, context, game, backend, checkpoints[first]);
        }
        allow_restart(new_game_unsaved, "The save is not at the start that is set.");
        first = checked_first_checkpoint(
            story, backend, checkpoints, first, run_options.starts, start_reads_map(story_data, checkpoints[first].id)
        );
        allow_restart(new_game_unsaved);
    }

    //  AIPlaysAll: a failure goes back to the latest save, the start follows
    //  that save, and the overlay and the programs page tell where it is.
    run_options.recoveries = attempts - 1;
    //  01.00a can start over from HOME; 01.00b has no save to go back to.
    run_options.first_start_saved = without_save ? checkpoint_makes_new_game_choices(checkpoints[first]) : (bool)LOAD_SAVE_FIRST;
    std::optional<size_t> running;
    run_options.on_checkpoint = [&](size_t index){
        const StoryCheckpoint& checkpoint = checkpoints[first + index];
        if (running && index == *running + 1){
            stats.checkpoints++;
        }
        running = index;
        AIPlaysAll::story_progress_part(
            mission_of(checkpoint.id), checkpoint.id, checkpoint.title, first + index + 1, checkpoints.size(), 0
        );
        env.update_stats();
    };
    auto count_reset = [&](size_t attempt){
        stats.resets++;
        env.update_stats();
        AIPlaysAll::run_resets_count();
        AIPlaysAll::story_progress_note(std::format("Something went wrong: back to the last save (retry {} of {})", attempt, attempts - 1));
    };
    size_t retried = first;
    size_t retries = 0;
    run_options.on_retry = [&](size_t index){
        retries = retried == first + index ? retries + 1 : 1;
        retried = first + index;
        count_reset(retries);
    };
    run_options.on_recovery = [&](const CheckpointFailure& failed, size_t recovery){
        count_reset(recovery);
        const VideoSnapshot frame = env.console.video().snapshot();
        send_program_recoverable_error_notification(
            env, NOTIFICATION_ERROR_RECOVERABLE,
            std::format("{}. Going back to the latest save.", failure_for_people(failed, failed_step)),
            frame ? ImageViewRGB32(frame) : ImageViewRGB32()
        );
    };
    //  The furthest save so far: going back to one is no new save.
    size_t saved_at = first;
    run_options.on_saved = [&](size_t index){
        //  One past the last: the story as far as the program knows it.
        const size_t at = std::min(first + index, checkpoints.size() - 1);
        if (first + index >= checkpoints.size()){
            env.console.log(std::format(
                "Auto Story: the save is now past the end of {}, the last checkpoint there is: from this save, start Follow the Story instead.", checkpoints[at].id
            ), COLOR_ORANGE);
        }
        if (at > saved_at){
            saved_at = at;
            stats.saves++;
            env.update_stats();
            AIPlaysAll::story_progress_saved(std::format("{} {}", checkpoints[at].id, checkpoints[at].title));
        }
        //  The next Start, also after the program was closed, goes on here.
        RANGE.START_CHECKPOINT.set_by_index(at);
        request_panel_settings_save();
        new_game_unsaved = checkpoint_starts_without_save(checkpoints[at]);
        allow_restart(new_game_unsaved);
    };
    run_options.on_save_lost = [&]{
        allow_restart(new_game_unsaved, "The game saved in the middle of a checkpoint, so a restart would not know where to go on.");
    };

    const std::optional<CheckpointFailure> failure = run_plza_checkpoints(
        game, std::span<StoryCheckpoint>(checkpoints).subspan(first, last - first + 1), run_options, backend, state, sightings
    );
    if (failure){
        stats.errors++;
        env.update_stats();
        stop_with_error(
            env.console, context, ErrorReportMode::SEND_ERROR_REPORT,
            std::format("Auto Story stopped at {}", failure_for_people(*failure, failed_step))
        );
    }
    stats.checkpoints++;
    env.update_stats();
    env.console.log(std::format("Auto Story: done through {}.", checkpoints[last].id));
    std::string done;
    const bool past_last = last + 1 == checkpoints.size();
    if (past_last){
        allow_restart(new_game_unsaved, "The story is past the last checkpoint of the Auto Story: start Follow the Story to go on.");
    }
    if (FREE_VIVILLON && past_last){
        done = get_free_vivillon(env, story, NOTIFICATION_ERROR_RECOVERABLE);
        done += done.empty() ? "" : "\n";
    }
    if (GO_ON_AFTER_LAST && past_last){
        AIPlaysAll::story_progress_part(
            mission_of(checkpoints[last].id) + 1, "FOLLOW", "Follow the Story", checkpoints.size(), checkpoints.size(), 0
        );
        done += follow_story(env, story, backend, FollowStoryRun{
            .royale = true,
            .reloads = attempts - 1,
            //  Its end, back in the hotel, is not one of the checkpoints.
            .mission = mission_of(checkpoints[last].id),
            .recoverable = NOTIFICATION_ERROR_RECOVERABLE,
            .on_progress = [&](const PilotProgress& more){
                stats.missions += more.missions;
                stats.battles += more.battles;
                env.update_stats();
            },
            .on_reload = [&]{
                stats.resets++;
                env.update_stats();
            },
            .on_stop = [&]{
                stats.errors++;
                env.update_stats();
            },
        });
    }else if (past_last){
        done += "The story is past the last checkpoint of the Auto Story: to go on, start the program Follow the Story.";
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, done);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
