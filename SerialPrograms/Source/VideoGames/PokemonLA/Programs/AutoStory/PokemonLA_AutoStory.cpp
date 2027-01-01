/*  Pokemon Legends: Arceus - AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The options, the saves and the tries. The rest is in the files next to it:
 *  - PokemonLA_AutoStoryData: what the story is.
 *  - PokemonLA_AutoStoryRun: from step to step.
 *  - PokemonLA_AutoStoryConsole: walks, talks, fights and catches in the game.
 *  - PokemonLA_AutoStoryBattle, PokemonLA_AutoStoryAnswers: which move, what to
 *    answer.
 *
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameEntry.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "PokemonLA_AutoStoryConsole.h"
#include "PokemonLA_AutoStoryData.h"
#include "PokemonLA_AutoStoryRun.h"
#include "PokemonLA_AutoStory.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{

using AutoStoryData::Segment;



AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:AutoStory",
        Pokemon::STRING_POKEMON + " LA", "Auto Story",
        "",
        "Play the story of Legends: Arceus from the beach to the credits, all 18 missions. Experimental.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  The mission on the map, what is said, the moves of a battle.
            "PaddleOCRDetection",
        }
    )
{}

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : segments(m_stats["Segments"])
        , steps(m_stats["Steps"])
        , battles(m_stats["Battles"])
        , caught(m_stats["Caught"])
        , losses(m_stats["Lost Battles"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Segments");
        m_display_order.emplace_back("Steps");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Caught");
        m_display_order.emplace_back("Lost Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& segments;
    std::atomic<uint64_t>& steps;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

const IntegerEnumDropdownDatabase& segment_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        const std::vector<Segment>& segments = AutoStoryData::all_segments();
        for (size_t c = 0; c < segments.size(); c++){
            std::string slug = segments[c].id;
            std::transform(slug.begin(), slug.end(), slug.begin(), [](char x){ return (char)std::tolower((unsigned char)x); });
            ret.add(c, slug, std::string(segments[c].id) + ": " + segments[c].title);
        }
        return ret;
    }();
    return database;
}

std::string segment_name(const Segment& segment){
    return std::string(segment.id) + " (" + segment.title + ")";
}

std::string starter_name(AutoStory::Starter starter){
    switch (starter){
    case AutoStory::Starter::ROWLET:    return "Rowlet";
    case AutoStory::Starter::CYNDAQUIL: return "Cyndaquil";
    case AutoStory::Starter::OSHAWOTT:  return "Oshawott";
    }
    return "Cyndaquil";
}

int64_t milliseconds_since(WallClock start){
    return std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - start).count();
}

}   //  namespace



AutoStory::AutoStory()
    : SETUP_TEXT(
        "<b>Before you start:</b> the game in English, and in its options: Text Speed Fast, cutscenes skipped, "
        "Autosave Off and the head-up display On. Begin a new game yourself: choose how you look and your name, and press Start when you "
        "can walk on the beach. When you are further in the story, save, and choose the segment below: from there on the "
        "program finds its place by the mission that the map shows.<br><br>"
        "Experimental: not tried on a console yet. The program makes its own routes from the map, so stay near for the "
        "first hours. The three doors in Snowpoint Temple are for you: it says so when it is there."
    )
    , STARTER(
        "<b>Starter:</b>",
        {
            {Starter::ROWLET,    "rowlet",    "Rowlet"},
            {Starter::CYNDAQUIL, "cyndaquil", "Cyndaquil"},
            {Starter::OSHAWOTT,  "oshawott",  "Oshawott"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Starter::CYNDAQUIL
    )
    , COMPANION(
        "<b>Who comes along:</b><br>In mission 13 you choose Adaman or Irida. With Adaman you catch Dialga first, "
        "with Irida Palkia.",
        {
            {Companion::ADAMAN, "adaman", "Adaman"},
            {Companion::IRIDA,  "irida",  "Irida"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Companion::ADAMAN
    )
    , START_SEGMENT(
        "<b>Start at segment:</b><br>After each save the program sets this and the step to that save: to go on from the "
        "last save, leave both as they are.",
        segment_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , START_STEP(
        "<b>Start at step:</b><br>1 for the start of the segment. Set by the program after each save.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 99
    )
    , LOAD_SAVE_FIRST(
        "<b>Load the last save first:</b><br>Closes the game and goes on from its last save. Off: goes on from where the "
        "player stands now. A new game always goes on from where the player stands.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , END_SEGMENT(
        "<b>End after segment:</b>",
        segment_database(),
        LockMode::LOCK_WHILE_RUNNING,
        AutoStoryData::all_segments().size() - 1
    )
    , EXTRA_LEVELS(
        "<b>Extra levels when training:</b><br>Train this many levels above what the story plans "
        "(safer battles, longer training).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 30
    )
    , LOSSES(
        "<b>Lost battles before a reset:</b><br>After a lost battle the program trains two levels more and tries again. "
        "After this many of them it goes back to the last save.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 50
    )
    , RETRIES(
        "<b>Tries per save:</b><br>When something goes wrong, reset and go on from the last save this many times "
        "before stopping.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 20
    )
    , RESTART_AFTER_ERROR(
        "<b>Start again by itself after an error:</b><br>When the program stops because something in the game "
        "went wrong, the programs page presses Start again after a minute and the story goes on from the save. "
        "At most 3 times an hour. Never after Stop, or in a new game before its first save. When the board comes "
        "loose from this computer in the middle of a run, it starts again once the board is back.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(COMPANION);
    PA_ADD_OPTION(START_SEGMENT);
    PA_ADD_OPTION(START_STEP);
    PA_ADD_OPTION(LOAD_SAVE_FIRST);
    PA_ADD_OPTION(END_SEGMENT);
    PA_ADD_OPTION(EXTRA_LEVELS);
    PA_ADD_OPTION(LOSSES);
    PA_ADD_OPTION(RETRIES);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



void AutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    AIPlaysAll::PartCounts::tells_its_parts();
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", (int)(uint8_t)RETRIES);
    const std::vector<Segment>& segments = AutoStoryData::all_segments();

    StoryPlace place;
    place.segment = std::min<size_t>(START_SEGMENT.current_value(), segments.size() - 1);
    place.step = (size_t)(uint16_t)START_STEP - 1;
    if (place.step >= segments[place.segment].steps.size()){
        //  Saved at the end of it.
        place = StoryPlace{place.segment + 1, 0};
    }
    if (place.segment >= segments.size()){
        env.log(
            "The save is at the end of the story: there is nothing left to play. To play a part again, choose it with "
            "\"Start at segment\", and 1 for \"Start at step\".", COLOR_BLUE
        );
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
        return;
    }
    StoryRules rules;
    rules.extra_levels = (uint8_t)EXTRA_LEVELS;
    rules.losses = (uint8_t)LOSSES;
    rules.last_segment = std::max<size_t>(place.segment, std::min<size_t>(END_SEGMENT.current_value(), segments.size() - 1));

    //  The game has no gym badges.
    AIPlaysAll::StoryProgressScope progress_scope("Pokemon Legends: Arceus: Auto Story", {});
    bool has_save = !(place == StoryPlace{});
    AIPlaysAll::allow_restart(
        RESTART_AFTER_ERROR && has_save,
        RESTART_AFTER_ERROR ? "The new game had not saved yet, so there is no save to go on from." : ""
    );

    //  Connects the controller. (Also when the player presses Start on HOME: the
    //  save is loaded from there.)
    pbf_press_button(context, BUTTON_LCLICK, 80ms, 320ms);
    context.wait_for_all_requests();

    StoryPlace saved_place = place;
    size_t shown_segment = segments.size();
    StoryPlace shown{segments.size(), 0};
    WallClock segment_start = current_time();
    uint16_t tries_left = RETRIES;

    const auto show_step = [&](const std::string& doing){
        if (place.segment < segments.size()){
            AIPlaysAll::story_progress_step(place.step + 1, segments[place.segment].steps.size(), doing);
        }
    };

    StoryConsoleOptions options;
    options.starter = starter_name(STARTER);
    options.companion = COMPANION == Companion::IRIDA ? "Irida" : "Adaman";
    options.tell = show_step;
    options.count = [&](StoryCount what){
        switch (what){
        case StoryCount::BATTLE:
            stats.battles++;
            break;
        case StoryCount::CATCH:
            stats.caught++;
            break;
        case StoryCount::LOSS:
            stats.losses++;
            if (place.segment < segments.size()){
                AIPlaysAll::Commentary::comment_on(
                    AIPlaysAll::Commentary::Event::BATTLE_LOST,
                    AIPlaysAll::Twitch::place_for_viewers(segments[place.segment].title)
                );
            }
            break;
        }
        env.update_stats();
    };

    StoryEvents events;
    events.step = [&](const StoryPlace& now){
        const Segment& segment = segments[now.segment];
        if (now.segment != shown_segment){
            shown_segment = now.segment;
            segment_start = current_time();
            env.log("Segment " + segment_name(segment), COLOR_PURPLE);
            AIPlaysAll::story_progress_part(
                segment.mission, segment.id, segment.title, now.segment + 1, segments.size(), 0
            );
        }
        if (!(now == shown)){
            shown = now;
            stats.steps++;
            env.update_stats();
            env.log("Step " + std::to_string(now.step + 1) + ": " + segment.steps[now.step].label);
            show_step(segment.steps[now.step].label);
        }
    };
    events.segment_done = [&](size_t done){
        stats.segments++;
        env.update_stats();
        AIPlaysAll::PartCounts::note(
            segments[done].title, AIPlaysAll::PartCounts::Outcome::WORKED, std::string(), milliseconds_since(segment_start)
        );
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE, "Done: " + segment_name(segments[done]));
    };
    events.saved = [&](const StoryPlace& next){
        stats.saves++;
        env.update_stats();
        has_save = true;
        if (saved_place < next){
            tries_left = RETRIES;
        }
        saved_place = next;
        const bool at_end = next.segment >= segments.size();
        const size_t segment = at_end ? segments.size() - 1 : next.segment;
        const size_t step = at_end ? segments[segment].steps.size() : next.step;
        START_SEGMENT.set_value(segment);
        START_STEP.set((uint16_t)(step + 1));
        request_panel_settings_save();
        env.log(
            at_end ? std::string("Saved. Checkpoint: the end of the story.")
            : "Saved. Checkpoint: segment " + segment_name(segments[segment]) + ", step " + std::to_string(step + 1) + ".",
            COLOR_BLUE
        );
        AIPlaysAll::story_progress_saved(std::string(segments[segment].title) + ", step " + std::to_string(step + 1));
        AIPlaysAll::story_progress_note("");
        AIPlaysAll::allow_restart(RESTART_AFTER_ERROR);
    };

    bool load_save = LOAD_SAVE_FIRST && has_save;
    while (true){
        StoryConsole console(env, context, options, place);
        try{
            if (load_save){
                go_home(env.console, context);
                if (!reset_game_from_home(env, env.console, context, false)){
                    console.fail("The save could not be loaded.", false);
                }
                context.wait_for_all_requests();
            }
            load_save = false;
            play_story(console, place, rules, events);
            break;
        }catch (OperationFailedException& e){
            const bool lost = console.was_lost();
            stats.errors += lost ? 0 : 1;
            env.update_stats();
            const Segment& segment = segments[std::min(place.segment, segments.size() - 1)];
            AIPlaysAll::PartCounts::note(
                segment.title, AIPlaysAll::PartCounts::Outcome::FAILED, e.message(), milliseconds_since(segment_start),
                lost ? AIPlaysAll::PartCounts::Kind::LUCK : AIPlaysAll::PartCounts::Kind::NORMAL
            );
            //  Without a save there is nothing to go back to: the new game is the
            //  player's.
            if (tries_left == 0 || !has_save){
                throw;
            }
            tries_left--;
            env.log(
                (lost ? "Lost (" : "Something went wrong (") + e.message() + "). Going back to the last save: segment " +
                segment_name(segments[std::min(saved_place.segment, segments.size() - 1)]) + ", step " +
                std::to_string(saved_place.step + 1) + " (" + std::to_string(tries_left) + " tries left).", COLOR_RED
            );
            stats.resets++;
            env.update_stats();
            AIPlaysAll::run_resets_count();
            AIPlaysAll::story_progress_note(
                std::string(lost ? "Lost a battle" : "Something went wrong") + ": back to the last save (retry " +
                std::to_string((uint8_t)RETRIES - tries_left) + " of " + std::to_string((uint8_t)RETRIES) + ")"
            );
            place = saved_place;
            shown_segment = segments.size();
            shown = StoryPlace{segments.size(), 0};
            load_save = true;
        }
    }

    env.log("The story is done up to " + segment_name(segments[rules.last_segment]) + ".", COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
