/*  PokemonSwSh AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <format>
#include <set>
#include <span>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Program.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/AutoStory/Engine/Pokemon_StoryEngine.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonSwSh_AutoStory.h"
#include "PokemonSwSh_AutoStoryConsoleBackend.h"
#include "PokemonSwSh_AutoStoryLairConsole.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:AutoStory",
        STRING_POKEMON + " SwSh", "Auto Story",
        "Programs/PokemonSwSh/AutoStory.html",
        "Play the story of Pokemon Sword or Shield, from a new game to the Champion (checkpoints 00.00 through 16.05), with Sobble. "
        "From 01.20 on, after the first trip to the Wild Area, it needs the expansion The Crown Tundra. "
        "Where nobody has a route it looks for the way itself, so a first run takes long. "
        "The program saves after every checkpoint and sets the start below to the next one, and a failure goes back to that save. "
        "Checkpoint 00.00 starts a new game from the HOME screen: the game on the first tile, and a user without a save of it. "
        "A game that is running gets closed without saving. "
        "More in docs/SWSH-AUTOSTORY.md.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct AutoStory_Descriptor::Stats : public StatsTracker{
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
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

std::shared_ptr<const StringSelectDatabase> checkpoint_database(){
    const SwShStoryHooks hooks;
    StringSelectDatabase entries;
    for (const StoryCheckpoint& checkpoint : load_swsh_story(hooks)){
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
        {StoryLanguage::JAPANESE_KANA,       "ja-hira", "\xe3\x81\xab\xe3\x81\xbb\xe3\x82\x93\xe3\x81\x94"},
        {StoryLanguage::JAPANESE_KANJI,      "ja",      "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e"},
        {StoryLanguage::CHINESE_SIMPLIFIED,  "zh-hans", "\xe7\xae\x80\xe4\xbd\x93\xe4\xb8\xad\xe6\x96\x87"},
        {StoryLanguage::CHINESE_TRADITIONAL, "zh-hant", "\xe7\xb9\x81\xe9\xab\x94\xe4\xb8\xad\xe6\x96\x87"},
    };
    return database;
}

Language ocr_language(StoryLanguage language){
    switch (language){
    case StoryLanguage::ENGLISH:    return Language::English;
    case StoryLanguage::SPANISH:    return Language::Spanish;
    case StoryLanguage::FRENCH:     return Language::French;
    case StoryLanguage::GERMAN:     return Language::German;
    case StoryLanguage::ITALIAN:    return Language::Italian;
    case StoryLanguage::JAPANESE_KANA:
    case StoryLanguage::JAPANESE_KANJI:
        return Language::Japanese;
    case StoryLanguage::CHINESE_SIMPLIFIED:
        return Language::ChineseSimplified;
    case StoryLanguage::CHINESE_TRADITIONAL:
        return Language::ChineseTraditional;
    }
    return Language::English;
}

//  "walk_to_bag" -> "Walk to bag", for the viewers of a stream.
std::string step_for_viewers(std::string name){
    std::replace(name.begin(), name.end(), '_', ' ');
    if (!name.empty()){
        name[0] = (char)std::toupper((unsigned char)name[0]);
    }
    return name;
}

//  "04.11" -> 4.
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
                c, steps = checkpoint.steps.size(), doing = step_for_viewers(step.name),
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
                    failed_step = std::format("{}, step {} {}: {}", id, c + 1, doing, *failure);
                    //  (Not when the checkpoint goes on at a later step.)
                    if (go && !failure->resume_at_action){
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
            "{}, step {} {}: {}",
            failure.checkpoint_id, *failure.event_index + 1, checkpoint.steps[*failure.event_index].name, failure.failure
        );
    }
    return std::format("{}: {}", failure.checkpoint_id, failure.failure);
}

//  What the player can do about a failure that means the same each time. Empty:
//  nothing is known.
std::string advice_after(const CheckpointFailure& failure){
    const std::string& id = failure.checkpoint_id;
    const std::string& code = failure.failure.code;
    if (id == "08.04" && code == "battle_not_started"){
        return " If you have Opal's badge already (older versions of this program ended here), set the start checkpoint to 09.01 and press Start.";
    }
    if ((id == "06.11" || id == "06.12" || id == "06.13") && code == "ball_menu_not_open"){
        return
            " If there is no Poke Ball left: leave the Gym mission, buy at least 15 Poke Balls, save at the door of Motostoke Stadium, "
            "set the start checkpoint to 06.10 and press Start.";
    }
    return "";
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

}   //  namespace


std::string story_rescue_goal(const StoryCheckpoint& checkpoint, const std::string& failure, uint16_t minutes){
    std::string goal = std::format(
        "The program that plays the story of this game by itself (the Auto Story) is stuck in the part \"{}\". "
        "The game is at the start of that part now. Play the part for it. These are its steps, in order:\n",
        checkpoint.title
    );
    for (size_t c = 0; c < checkpoint.steps.size(); c++){
        goal += std::format("{}. {}\n", c + 1, checkpoint.steps[c].why);
    }
    goal += std::format("What went wrong for the program: \"{}\"\n", failure);
    goal += std::format(
        "The player walks with the left stick; up is up on the screen. When the last scene of these steps is "
        "over and the player can walk again, call done with reached=true at once, without another step: the "
        "program goes on from exactly that place. If it cannot be done, call done with reached=false.\n"
        "You have at most {} minutes. Do not save the game, do not reset it, and do not open the menus of the "
        "console (the program saves when you are done).",
        minutes
    );
    return goal;
}


AutoStory::AutoStory()
    : RANGE("Checkpoints", checkpoint_database())
    , OWN_PARTS(
        "<b>What the game needs:</b><br>The expansion The Crown Tundra, from 01.20 on: "
        "there the program gets the strong Pokemon for the rest of the story."
    )
    , STRONG_THREE(
        "<b>The three strong Pokemon:</b><br>From 02.01 on the story needs three Pokemon of level 65 from the Max Lair. "
        "The program can play Dynamax Adventures for them, alone with three Trainers of the game (experimental, it takes some hours). "
        "Or you catch them yourself: then it stops after 01.25, says what to do, and goes on at 02.01.",
        {
            {StoryStrongThree::PROGRAM, "program", "The program catches them"},
            {StoryStrongThree::PLAYER, "player", "I catch them myself"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StoryStrongThree::PROGRAM
    )
    , GAME_LANGUAGE(
        "<b>Game Language:</b><br>The language of the game. A new game gets it, and in the Wild Area the program reads the names "
        "of the areas when it is English. The story was only played in English so far.",
        language_database(),
        LockMode::LOCK_WHILE_RUNNING,
        StoryLanguage::ENGLISH
    )
    , PLAYER_LOOK(
        "<b>Player Look:</b><br>For a new game: 1 to 4 along the top row of the game's choices, 5 to 8 along the bottom.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 8
    )
    , PLAYER_NAME(
        false,
        "<b>Player Name:</b><br>For a new game. At most 12 letters (6 in Japanese and Chinese) without accents, digits and - / : ' , . ? !",
        LockMode::LOCK_WHILE_RUNNING,
        "Shield", "Shield"
    )
    , ATTEMPTS_PER_CHECKPOINT(
        "<b>Attempts per Checkpoint:</b><br>A checkpoint that fails loads the save before it and tries again, up to this many times in all.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 1, 10
    )
    , LOAD_SAVE_FIRST(
        "<b>Load the save first:</b><br>A run from a checkpoint after 00.00 loads the save before it starts. "
        "Off: it starts from wherever the game is, which must be the start of that checkpoint.",
        LockMode::LOCK_WHILE_RUNNING,
        true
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
    PA_ADD_OPTION(OWN_PARTS);
    PA_ADD_OPTION(STRONG_THREE);
    PA_ADD_OPTION(GAME_LANGUAGE);
    PA_ADD_OPTION(PLAYER_LOOK);
    PA_ADD_OPTION(PLAYER_NAME);
    PA_ADD_OPTION(ATTEMPTS_PER_CHECKPOINT);
    PA_ADD_OPTION(LOAD_SAVE_FIRST);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(AI_RESCUE);
    PA_ADD_OPTION(RESCUE_MAX_COST);
    PA_ADD_OPTION(RESCUE_MINUTES);
    PA_ADD_OPTION(RESCUE_COUNT);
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


void AutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    const size_t attempts = ATTEMPTS_PER_CHECKPOINT;
    AIPlaysAll::PartCounts::tells_its_parts();
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", (int)attempts - 1);

    const Language language = ocr_language(GAME_LANGUAGE);
    SwShConsoleBackend backend(console, context, language);
    const StoryNewGameChoices choices{.language = GAME_LANGUAGE, .look = PLAYER_LOOK, .name = PLAYER_NAME};
    const SwShStoryHooks hooks{
        .backend = &backend,
        .new_game = [&](SwShStoryBackend& story){
            return make_story_new_game_on_console(console, context, story, choices);
        },
        .max_lair = [adventure = story_lair_adventure_on_console(env, console, context, language)](
            SwShStoryBackend& story, const StoryLairCatch& lair
        ){
            return catch_in_max_lair(story, lair, adventure);
        },
    };
    std::string failed_step;
    CheckpointGo go;
    //  Without the ones that the player does.
    const StoryStrongThree strong_three = STRONG_THREE;
    std::vector<StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    const size_t all_checkpoints = checkpoints.size();
    //  Their places in the list of the options, which has all of them.
    const std::vector<size_t> listed = keep_story_played(checkpoints, strong_three);
    tell_steps(checkpoints, failed_step, go);

    if (const std::string missing = RANGE.missing_checkpoint(); !missing.empty()){
        throw UserSetupError(console, std::format("There is no checkpoint {}. Choose the start and end checkpoints again.", missing));
    }
    if (RANGE.end_index() >= all_checkpoints || RANGE.start_index() > RANGE.end_index()){
        throw UserSetupError(console, "The start checkpoint must not come after the end checkpoint.");
    }
    size_t first = (size_t)(std::lower_bound(listed.begin(), listed.end(), RANGE.start_index()) - listed.begin());
    if (listed[first] != RANGE.start_index()){
        throw UserSetupError(console, std::format(
            "The start checkpoint is one of the Max Lair, and you chose to catch the three strong Pokemon yourself. {} "
            "After that, set the start checkpoint to {} and press Start.",
            own_part_after(checkpoints[first - 1].id, strong_three), checkpoints[first].id
        ));
    }
    //  The last one of the range.
    const size_t end = (size_t)(std::upper_bound(listed.begin(), listed.end(), RANGE.end_index()) - listed.begin()) - 1;
    //  Not past a part that the player does.
    size_t last = first;
    while (last < end && own_part_after(checkpoints[last].id, strong_three).empty()){
        last++;
    }
    const std::string own_part = own_part_after(checkpoints[last].id, strong_three);
    const bool new_game = starts_new_game(checkpoints[first]);
    if (new_game){
        if (const std::optional<std::string> problem = new_game_problem(choices)){
            throw UserSetupError(console, *problem);
        }
    }
    //  First, since a controller that the console refuses would look like a HOME
    //  that does not show.
    require_player(console, context, BUTTON_L);
    if (new_game){
        //  This shows that nobody is in a game.
        if (!story_on_switch_home(console, context)){
            throw UserSetupError(
                console,
                "A new game starts from the HOME screen of the console, with the game on the first tile and a user without a save of it. "
                "The HOME screen does not show."
            );
        }
    }

    bool ai_rescue = AI_RESCUE;
    if (ai_rescue){
        const std::string why_not = AIPlaysAll::ClaudePlays::why_no_game_rescue(context);
        if (!why_not.empty()){
            ai_rescue = false;
            env.log("The AI cannot rescue in this run: " + why_not, COLOR_ORANGE);
        }
    }

    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Sword and Shield: Auto Story", swsh_story_badges());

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
    auto save_after = [&](size_t index) -> std::optional<StoryFailure>{
        AIPlaysAll::PartCounts::Go saving("Saving the game");
        const std::optional<StoryFailure> failure = save_story(backend, [&, index]{
            save_at = index + 1;
            if (index + 1 < checkpoints.size()){
                RANGE.START_CHECKPOINT.set_by_index(listed[index + 1]);
                request_panel_settings_save();
            }else{
                env.log("This was the last checkpoint of the story. Choose another start before you press Start again.", COLOR_ORANGE);
            }
            AIPlaysAll::story_progress_saved(std::format("{} {}", checkpoints[index].id, checkpoints[index].title));
            AIPlaysAll::story_progress_note("");
            tell_restart(true);
            stats.saves++;
            env.update_stats();
        });
        if (failure){
            saving.failed(std::format("{}", *failure));
        }else{
            saving.worked();
        }
        return failure;
    };
    //  Back to the save, or to HOME for another new game. Returns the
    //  checkpoint that the game is at.
    auto reload = [&]() -> std::optional<size_t>{
        stats.resets++;
        env.update_stats();
        AIPlaysAll::run_resets_count();
        if (save_at){
            if (const std::optional<StoryFailure> failure = load_story_save(console, context, backend)){
                backend.log(std::format("The save could not be loaded: {}", *failure));
                return std::nullopt;
            }
            return save_at;
        }
        if (new_game){
            go_home(console, context);
            return first;
        }
        return std::nullopt;
    };

    StoryGame game;
    game.attempts_per_checkpoint = attempts;
    game.save = [&](StoryBackend&, const StoryCheckpoint& passed){
        stats.checkpoints++;
        env.update_stats();
        return save_after(index_of(passed.id));
    };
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
        const std::optional<size_t> start = reload();
        return start ? std::optional<std::string>(checkpoints[*start].id) : std::nullopt;
    };

    //  Why the end of this run is not in the save. Empty: it is.
    std::string not_saved;
    try{
        if (save_at){
            if (const std::optional<StoryFailure> failure = load_story_save(console, context, backend)){
                stop_with_error(console, context, std::format("Auto Story: the save could not be loaded: {}", *failure));
            }
        }

        //  The settings of an older version can start after a part that was the
        //  player's then. Saving there would lose the good save.
        std::string place;
        const std::string chosen = checkpoints[first].id;
        const std::string fits = story_start_by_place(chosen, [&]{
            place = look_at_story_place(backend);
            if (!is_story_place(place)){
                env.log(std::format("It cannot be read where the player is, so it is not checked that {} starts here.", chosen), COLOR_ORANGE);
            }
            return place;
        });
        if (fits.empty()){
            throw UserSetupError(console, std::format(
                "The start checkpoint is {}, but the player is in {}. Choose the checkpoint that starts there, or go to where {} starts.",
                chosen, place, chosen
            ));
        }
        if (fits != chosen){
            if (!played_by_story(fits, strong_three)){
                throw UserSetupError(console, std::format(
                    "The start checkpoint is {}, but the player is in {}. {} After that, press Start.",
                    chosen, place, own_part_after(checkpoints[first - 1].id, strong_three)
                ));
            }
            first = index_of(fits);
            env.log(std::format("The player is in {}, so the run starts at {} instead of {}.", place, fits, chosen), COLOR_ORANGE);
            if (save_at){
                save_at = first;
            }
            RANGE.START_CHECKPOINT.set_by_index(listed[first]);
            request_panel_settings_save();
        }

        std::set<size_t> rescued;
        //  Runs the checkpoints from "from" through "to". Returns the failure.
        auto play = [&](size_t from, size_t to, StoryGame& with){
            RunState state;
            failed_step.clear();
            return run_checkpoints(
                backend, std::span<StoryCheckpoint>(checkpoints).subspan(from, to - from + 1), with, state
            );
        };
        size_t next = first;
        while (next <= last){
            const std::optional<CheckpointFailure> failure = play(next, last, game);
            if (!failure){
                break;
            }
            const size_t failed = index_of(failure->checkpoint_id);
            std::string what = failure_for_people(*failure, checkpoints[failed]);
            if (!failure->event_index && !failed_step.empty()){
                //  The step matters more than that there was no way back.
                what = failed_step + " (and there was no save to go back to)";
            }
            env.log("Auto Story: " + what, COLOR_RED);
            const std::string advice = advice_after(*failure);

            //  Only from a save right before it, and a step that failed.
            const bool can_rescue =
                ai_rescue && save_at == failed && failure->event_index && !failure->failure.repeats &&
                rescued.size() < RESCUE_COUNT && !rescued.contains(failed);
            if (!can_rescue){
                stop_with_error(console, context, "Auto Story stopped at " + what + advice);
            }
            rescued.insert(failed);
            stats.rescues++;
            AIPlaysAll::story_progress_note(std::format("Stuck in {}: the AI tries to get past it", checkpoints[failed].id));
            if (!reload()){
                stop_with_error(console, context, "Auto Story stopped at " + what);
            }
            const AIPlaysAll::ClaudePlays::GameRescueResult rescue = AIPlaysAll::ClaudePlays::play_game_rescue(
                env, context, AIPlaysAll::ClaudePlays::GameId::SWORD_SHIELD, language,
                story_rescue_goal(checkpoints[failed], what, RESCUE_MINUTES),
                RESCUE_MAX_COST, 300, (int64_t)RESCUE_MINUTES * 60000,
                "AI rescue of " + checkpoints[failed].id
            );
            if (!rescue.reached || rescue.actions == 0 || confirm_story_control(backend)){
                backend.log(std::format("The AI did not get past {}: {}", checkpoints[failed].id, rescue.note));
                stop_with_error(console, context, "Auto Story stopped at " + what + advice);
            }

            //  The AI can be wrong, and a save in the wrong place would lose
            //  the good one. So nothing is saved until the checkpoint after it
            //  passes from there.
            if (failed == last){
                not_saved = std::format("The AI says that it got past {}, but nothing is saved: look where the game is, and save it yourself.", checkpoints[failed].id);
                break;
            }
            backend.log(std::format("The AI says that it got past {}. Saving after the next checkpoint.", checkpoints[failed].id));
            StoryGame once;
            once.attempts_per_checkpoint = 1;
            once.save = [&](StoryBackend& story, const StoryCheckpoint& passed){ return game.save(story, passed); };
            if (const std::optional<CheckpointFailure> wrong = play(failed + 1, failed + 1, once)){
                stop_with_error(console, context, std::format(
                    "Auto Story stopped at {}. The AI said that it got past it, but then it stopped at {}. The save is still the one before {}.",
                    what, failure_for_people(*wrong, checkpoints[failed + 1]), checkpoints[failed].id
                ));
            }
            next = failed + 2;
        }
        if (not_saved.empty() && save_at != last + 1){
            not_saved = std::format("The save after {} failed: save the game yourself.", checkpoints[last].id);
        }
    }catch (OperationFailedException&){
        stats.errors++;
        env.update_stats();
        throw;
    }

    env.log(std::format("Auto Story: done through {}.", checkpoints[last].id), COLOR_BLUE);
    std::string message = not_saved;
    auto add_to_message = [&](const std::string& text){
        message += (message.empty() ? "" : " ") + text;
    };
    if (last + 1 == checkpoints.size()){
        if (not_saved.empty()){
            add_to_message("That was the end of the story: the player is the Champion of Galar, at home in Postwick.");
        }
    }else{
        const std::string& next = checkpoints[last + 1].id;
        if (!own_part.empty()){
            add_to_message(own_part);
        }
        if (!not_saved.empty()){
            //  The start checkpoint is still the one of the last save.
            add_to_message(std::format("After that, set the start checkpoint to {} and press Start.", next));
        }else if (!own_part.empty() && last == end){
            add_to_message(std::format("After that, choose a later end checkpoint and press Start to go on from {}.", next));
        }else if (!own_part.empty()){
            add_to_message(std::format("After that, press Start to go on from {}.", next));
        }else{
            //  Settings from before the story had this many checkpoints have an
            //  end that nobody chose.
            add_to_message(std::format("The story goes on after this: choose a later end checkpoint and press Start to go on from {}.", next));
        }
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
