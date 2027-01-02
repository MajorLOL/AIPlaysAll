/*  Pokemon RSE AutoStory (Emerald, Ruby and Sapphire)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The story data (PokemonRSE_AutoStoryData.h of Emerald and
 *  PokemonRSE_AutoStoryDataRS.h of Ruby and Sapphire) has the types of the FRLG
 *  AutoStory (PokemonFRLG_AutoStoryScript.h): legs of straight runs, and
 *  steps (walk, talk, cutscene, battle, heal, save, grind, teach). This file
 *  plays them one after the other, saves the place after each save and goes
 *  back to it when something goes wrong. What it plays them with:
 *  - PokemonRSE_AutoStoryWalk: the legs, by the tile the video shows.
 *  - PokemonRSE_AutoStoryScenes: people, scenes, questions, the nurse.
 *  - PokemonRSE_AutoStoryMenus: saving, the bag, the options, a new game.
 *  - PokemonRSE_AutoStoryBattle: battles and the moves the starter learns.
 *
 *  What FRLG taught (December 2026):
 *  - The YES/NO of a save can take seconds (slow text): wait long for it.
 *  - Set the game's options (Text Speed FAST, Battle Scene OFF, Battle Style
 *    SET) also when going on from a save, not only for a new game.
 *  - After every save, log the checkpoint clearly: where to go on from.
 *
 */

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll/AIPlaysAll_Twitch.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryShown.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "PokemonRSE_AutoStoryBattle.h"
#include "PokemonRSE_AutoStoryData.h"
#include "PokemonRSE_AutoStoryDataRS.h"
#include "PokemonRSE_AutoStoryMapsDataRS.h"
#include "PokemonRSE_AutoStoryFight.h"
#include "PokemonRSE_AutoStoryMenus.h"
#include "PokemonRSE_AutoStoryRuntime.h"
#include "PokemonRSE_AutoStoryScenes.h"
#include "PokemonRSE_AutoStoryWalk.h"
#include "PokemonRSE_AutoStory.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using PokemonFRLG::StoryScript;
using PokemonFRLG::StorySegment;
using PokemonFRLG::StoryStep;
using PokemonFRLG::StepType;
using PokemonFRLG::LegEnd;



AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:AutoStory",
        Pokemon::STRING_POKEMON + " RSE", "Auto Story",
        "",
        "Play the story of Emerald, Ruby or Sapphire from the moving truck to the fifth gym (Norman), on "
        "routes generated from the games' map data. Experimental.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Battle text (levels, moves to learn) and text boxes.
            "PaddleOCRDetection",
        }
    )
{}

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : segments(m_stats["Segments"])
        , steps(m_stats["Steps"])
        , battles(m_stats["Battles"])
        , losses(m_stats["Lost Battles"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Segments");
        m_display_order.emplace_back("Steps");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Lost Battles", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& segments;
    std::atomic<uint64_t>& steps;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}



namespace{

const StoryScript& routes_emerald(AutoStory::Starter starter){
    switch (starter){
    case AutoStory::Starter::TREECKO:   return AutoStoryData::story_TREECKO();
    case AutoStory::Starter::TORCHIC:   return AutoStoryData::story_TORCHIC();
    case AutoStory::Starter::MUDKIP:    return AutoStoryData::story_MUDKIP();
    }
    return AutoStoryData::story_TREECKO();
}
const StoryScript& routes_ruby(AutoStory::Starter starter){
    switch (starter){
    case AutoStory::Starter::TREECKO:   return AutoStoryDataRS::story_RUBY_TREECKO();
    case AutoStory::Starter::TORCHIC:   return AutoStoryDataRS::story_RUBY_TORCHIC();
    case AutoStory::Starter::MUDKIP:    return AutoStoryDataRS::story_RUBY_MUDKIP();
    }
    return AutoStoryDataRS::story_RUBY_TREECKO();
}
const StoryScript& routes_sapphire(AutoStory::Starter starter){
    switch (starter){
    case AutoStory::Starter::TREECKO:   return AutoStoryDataRS::story_SAPPHIRE_TREECKO();
    case AutoStory::Starter::TORCHIC:   return AutoStoryDataRS::story_SAPPHIRE_TORCHIC();
    case AutoStory::Starter::MUDKIP:    return AutoStoryDataRS::story_SAPPHIRE_MUDKIP();
    }
    return AutoStoryDataRS::story_SAPPHIRE_TREECKO();
}

}   //  namespace

const StoryScript& autostory_routes(AutoStory::Game game, AutoStory::Starter starter){
    switch (game){
    case AutoStory::Game::EMERALD:  return routes_emerald(starter);
    case AutoStory::Game::RUBY:     return routes_ruby(starter);
    case AutoStory::Game::SAPPHIRE: return routes_sapphire(starter);
    }
    return routes_emerald(starter);
}

size_t end_in_longer_story(const StoryScript& script, size_t chosen, const std::string& story_end){
    const size_t last = script.segment_count - 1;
    if (chosen >= last){
        return last;
    }
    return story_end == script.segments[chosen].id ? last : chosen;
}


namespace{

//  What else differs per game.
struct GameFacts{
    StoryGame screens;          //  whose screens are read
    const char* name;
    const char* data_id;        //  of the story data
    const PokemonFRLG::AutoStoryMaps::MapSet* maps;     //  Story::maps
};
GameFacts facts_of(AutoStory::Game game){
    switch (game){
    case AutoStory::Game::EMERALD:
        return {StoryGame::EMERALD, "Emerald", AutoStoryData::DATA_ID, nullptr};
    case AutoStory::Game::RUBY:
        return {StoryGame::RUBY_SAPPHIRE, "Ruby", AutoStoryDataRS::DATA_ID, &AutoStoryMapsDataRS::MAP_SET};
    case AutoStory::Game::SAPPHIRE:
        return {StoryGame::RUBY_SAPPHIRE, "Sapphire", AutoStoryDataRS::DATA_ID, &AutoStoryMapsDataRS::MAP_SET};
    }
    return facts_of(AutoStory::Game::EMERALD);
}


//  The segments of a game's story as a list to choose from. They are the same
//  ones for every starter.
IntegerEnumDropdownDatabase make_segment_database(AutoStory::Game game){
    const StoryScript& script = autostory_routes(game, AutoStory::Starter::TREECKO);
    IntegerEnumDropdownDatabase ret;
    for (size_t i = 0; i < script.segment_count; i++){
        const StorySegment& segment = script.segments[i];
        std::string slug;
        for (const char* p = segment.id; *p; p++){
            slug += (char)std::tolower((unsigned char)*p);
        }
        ret.add(i, slug, std::string(segment.id) + ": " + segment.title);
    }
    return ret;
}
const IntegerEnumDropdownDatabase& segment_database(AutoStory::Game game){
    static const IntegerEnumDropdownDatabase emerald = make_segment_database(AutoStory::Game::EMERALD);
    static const IntegerEnumDropdownDatabase ruby = make_segment_database(AutoStory::Game::RUBY);
    static const IntegerEnumDropdownDatabase sapphire = make_segment_database(AutoStory::Game::SAPPHIRE);
    switch (game){
    case AutoStory::Game::EMERALD:  return emerald;
    case AutoStory::Game::RUBY:     return ruby;
    case AutoStory::Game::SAPPHIRE: return sapphire;
    }
    return emerald;
}


//  Where the program goes on from: the step after a save.
struct Checkpoint{
    size_t segment = 0;
    size_t step = 0;
};


//  The rows of the start menu at a SAVE step.
StartMenuState menu_state(const StoryStep& step){
    return start_menu_state(step.p1 != 0, step.p0 != 0, step.p1 == 2);
}


//  Train in the grass: back and forth along the line until the starter is
//  at the level, healing (and saving) every few battles.
void grind(
    Story& story, StoryBattleMemory& memory, const StoryStep& step, StartMenuState state,
    const std::function<void()>& saved
){
    const int target = step.p0 + story.extra_levels;
    const int line = std::max(2, step.p4 & 0xff);
    const int every = std::max<int32_t>(1, step.p1);
    const std::vector<int32_t> to_grass = story.script.leg_list(step.legs_a);
    const std::vector<int32_t> to_nurse = story.script.leg_list(step.legs_b);
    const std::vector<int32_t> back = story.script.leg_list(step.legs_c);
    story.log(std::string("Training: ") + step.label + ", up to level " + std::to_string(target) +
        " (now " + std::to_string(story.level) + ").");
    if (story.level >= target){
        return;
    }
    StoryTile first;
    for (int32_t leg : to_grass){
        first = walk_leg(story, leg);
    }
    int battles = 0;
    WallClock deadline = current_time() + std::chrono::minutes(90);
    int level = story.level;
    while (current_time() < deadline){
        walk_until_battle(story, first, step.dir, line, step.label);
        battles++;
        if (story.level > level){
            level = story.level;
            deadline = current_time() + std::chrono::minutes(90);
        }
        const bool done = story.level >= target;
        if (!done && battles % every != 0 && !story.needs_nurse){
            continue;
        }
        //  Back to the start of the line, then to the nurse.
        //  No more battles than needed on the way: weak, or trained enough.
        walk_line_to(story, first, step.label, !done && !story.needs_nurse);
        for (int32_t leg : to_nurse){
            walk_leg(story, leg);
        }
        heal(story, step.label);
        memory.healed();
        battles = 0;
        if (done){
            story.log("Trained to level " + std::to_string(story.level) + ".", COLOR_BLUE);
            return;
        }
        //  Saved at the nurse: a reset goes on training from here.
        save_game(story, state, saved);
        for (int32_t leg : back){
            first = walk_leg(story, leg);
        }
    }
    story.fail(std::string("No level gained in 90 minutes of training: ") + step.label);
}


std::string segment_name(const StorySegment& segment){
    return std::string(segment.id) + " (" + segment.title + ")";
}
//  In the counts of what keeps failing: the games have parts of the same title.
std::string part_name(const GameFacts& game, const StorySegment& segment){
    return std::string(game.name) + ": " + segment.title;
}



}   //  namespace



AutoStory::Place::Place(Game game)
    : STARTER(
        "<b>Starter:</b>",
        {
            {Starter::TREECKO, "treecko", "Treecko"},
            {Starter::TORCHIC, "torchic", "Torchic"},
            {Starter::MUDKIP,  "mudkip",  "Mudkip"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Starter::MUDKIP
    )
    , NEW_GAME(
        "<b>Start a new game (deletes the save on the cartridge):</b><br>"
        "Deletes the save of the game (title screen: B + SELECT + UP, YES) and starts from the moving truck. "
        "The segment and step below are then ignored.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , START_SEGMENT(
        "<b>Start at segment:</b><br>The game must be saved at the start of this segment (or at the step "
        "below). After each save the program sets this and the step to that save: to go on from the last "
        "save, leave both as they are.",
        segment_database(game),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , START_STEP(
        "<b>Start at step:</b><br>1 for the start of the segment. Set by the program after each save "
        "(the log says \"Saved. Checkpoint: ...\").",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 999
    )
    , END_SEGMENT(
        "<b>End after segment:</b>",
        segment_database(game),
        LockMode::LOCK_WHILE_RUNNING,
        autostory_routes(game, Starter::TREECKO).segment_count - 1
    )
    , STARTER_LEVEL(
        "<b>Level of the starter in the save:</b><br>The program sets this after each save. "
        "Set it by hand when you go on from a save of your own.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 100
    )
    //  The last segment of each story in the builds before this option.
    , STORY_END(false, "", LockMode::LOCK_WHILE_RUNNING, "C5_05_NORMAN", "")
{}
void AutoStory::Place::add_to(BatchOption& options, const std::string& prefix){
    options.add_option(STARTER,         prefix + "STARTER");
    options.add_option(NEW_GAME,        prefix + "NEW_GAME");
    options.add_option(START_SEGMENT,   prefix + "START_SEGMENT");
    options.add_option(START_STEP,      prefix + "START_STEP");
    options.add_option(END_SEGMENT,     prefix + "END_SEGMENT");
    options.add_option(STARTER_LEVEL,   prefix + "STARTER_LEVEL");
    options.add_option(STORY_END,       prefix + "STORY_END");
    STORY_END.set_visibility(ConfigOptionState::HIDDEN);
}
void AutoStory::Place::set_visibility(ConfigOptionState visibility){
    STARTER.set_visibility(visibility);
    NEW_GAME.set_visibility(visibility);
    START_SEGMENT.set_visibility(visibility);
    START_STEP.set_visibility(visibility);
    END_SEGMENT.set_visibility(visibility);
    STARTER_LEVEL.set_visibility(visibility);
}


AutoStory::~AutoStory(){
    GAME.remove_listener(*this);
}
AutoStory::AutoStory()
    : SETUP_TEXT(
        "<b>Before you start:</b> Pokemon Emerald, Ruby or Sapphire (English) on the device chosen in the RSE "
        "settings, the game's sound and picture on the capture card. Choose the game first: each game has its "
        "own starter and its own place to go on from. With \"Start a new game\" the program deletes the save "
        "on the cartridge and starts over; otherwise the game must be saved where the segment and step below "
        "start (the program sets them after each save). The program plays a boy and takes the name the game "
        "suggests.<br><br>"
        "Experimental: not tried on a console yet. In each game the story goes from the moving truck to "
        "Norman's Balance Badge, the fifth badge, for now."
    )
    , GAME(
        "<b>Game:</b>",
        {
            {Game::EMERALD,     "emerald",      "Emerald"},
            {Game::RUBY,        "ruby",         "Ruby"},
            {Game::SAPPHIRE,    "sapphire",     "Sapphire"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Game::EMERALD
    )
    , m_emerald(Game::EMERALD)
    , m_ruby(Game::RUBY)
    , m_sapphire(Game::SAPPHIRE)
    , EXTRA_LEVELS(
        "<b>Extra levels when training:</b><br>Train this many levels above what the story plans "
        "(safer battles, longer training).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 20
    )
    , RETRIES(
        "<b>Tries per checkpoint:</b><br>When something goes wrong, reset and go on from the last save "
        "this many times before stopping.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 20
    )
    , BATTLE_TRIES(
        "<b>Tries per lost battle:</b><br>The starter fights alone, so some battles are lost now and then. "
        "Reset and play from the last save this many times before stopping.",
        LockMode::LOCK_WHILE_RUNNING,
        20, 0, 100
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
    PA_ADD_OPTION(GAME);
    m_emerald.add_to(m_options, "");
    m_ruby.add_to(m_options, "RUBY_");
    m_sapphire.add_to(m_options, "SAPPHIRE_");
    PA_ADD_OPTION(EXTRA_LEVELS);
    PA_ADD_OPTION(RETRIES);
    PA_ADD_OPTION(BATTLE_TRIES);
    PA_ADD_OPTION(RESTART_AFTER_ERROR);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    AutoStory::on_config_value_changed(this);
    GAME.add_listener(*this);
}
const AutoStory::Place& AutoStory::place(Game game) const{
    switch (game){
    case Game::EMERALD:     return m_emerald;
    case Game::RUBY:        return m_ruby;
    case Game::SAPPHIRE:    return m_sapphire;
    }
    return m_emerald;
}
AutoStory::Place& AutoStory::place(Game game){
    return const_cast<Place&>(static_cast<const AutoStory*>(this)->place(game));
}
//  Also called while the settings are loaded, when they have another game.
void AutoStory::on_config_value_changed(void*){
    const Game chosen = GAME;
    for (Game game : {Game::EMERALD, Game::RUBY, Game::SAPPHIRE}){
        place(game).set_visibility(game == chosen ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    }
}


void AutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    AIPlaysAll::PartCounts::tells_its_parts();
    const Game chosen_game = GAME;
    const GameFacts game = facts_of(chosen_game);
    Place& chosen = place(chosen_game);
    const Starter starter = chosen.STARTER;
    const StoryScript& script = autostory_routes(chosen_game, starter);
    env.log(std::string(game.name) + " Auto Story, story data " + game.data_id + ".");

    const size_t end_before = chosen.END_SEGMENT.current_value();
    const size_t end_segment = end_in_longer_story(script, end_before, chosen.STORY_END);
    if (end_segment != end_before){
        env.log(
            std::string("\"End after segment\" was ") + script.segments[end_before].id + ", the last segment of the "
            "story so far. The story has more segments now: the end is its new last one, " +
            script.segments[end_segment].id + ". (To stop earlier, choose the end segment again: it stays as chosen "
            "from now on.)",
            COLOR_BLUE
        );
        chosen.END_SEGMENT.set_value(end_segment);
    }
    chosen.STORY_END.set(script.segments[script.segment_count - 1].id);

    //  The resets back to the save and the option "Retries", next to "Copy
    //  for Claude" on the programs page (AIPlaysAll_StoryProgress.h).
    AIPlaysAll::RunResetsScope resets_scope("Auto Story", (int)(uint16_t)RETRIES);

    home_black_border_check(env.console, context);

    const bool new_run = chosen.NEW_GAME;
    if (new_run){
        chosen.STARTER_LEVEL.set(5);
    }
    Story story{
        env.console, context, game.screens, script, starter,
        (int)(uint8_t)chosen.STARTER_LEVEL, (int)(uint8_t)EXTRA_LEVELS,
    };
    story.maps = game.maps;
    StoryBattleMemory memory;
    bool starter_picked = false;        //  and not saved yet
    story.fight = [&](const std::string& where, bool train){
        stats.battles++;
        env.update_stats();
        StoryBattleSettings settings(story.game);
        settings.label = where;
        settings.starter = lead_family(starter);
        settings.level = story.level;
        settings.run_from_wild = !train;
        const StoryBattleReport report = run_story_battle(
            env.console, context, settings, memory,
            [&](int level){ story.set_level(level); }
        );
        story.set_level(report.level);
        story.just_seen = false;
        story.seen_clearly = false;
        AIPlaysAll::Commentary::fight_over(fight_of(report, where, settings.starter));
        if (report.end == StoryBattleEnd::LOST){
            story.battle_lost = true;
            story.fail("The starter fainted (whited out) in: " + where);
        }
        if (!report.other_lead.empty()){
            const std::string text = "The first Pokemon is " + report.other_lead + ", but the option Starter of " +
                game.name + " says " + settings.starter + ".";
            if (starter_picked){
                //  Just taken out of the bag: again from the last save.
                story.fail(text);
            }
            throw UserSetupError(env.console, text);
        }
        story.needs_nurse = report.hp_left < 0.5 || report.low_pp;
    };
    story.watch_battle = [&](const std::string& where){
        StoryBattleSettings settings(story.game);
        settings.label = where;
        settings.starter = lead_family(starter);
        settings.level = story.level;
        settings.watch = true;
        const StoryBattleReport report = run_story_battle(env.console, context, settings, memory, nullptr);
        story.just_seen = false;
        story.seen_clearly = false;
        if (report.end == StoryBattleEnd::LOST){
            story.battle_lost = true;
            story.fail("The starter fainted (whited out) in: " + where);
        }
    };
    //  After a walk or a scene that ends in a battle, that battle is the next
    //  step.
    auto is_battle = [](const StoryStep* step){
        return step != nullptr && (step->type == StepType::BATTLE || step->type == StepType::SCRIPTED_BATTLE);
    };
    //  Which rows the start menu has at a step: the next save knows it.
    auto menu_at = [&](size_t segment, size_t step){
        for (; segment < script.segment_count; segment++, step = 0){
            for (; step < script.segments[segment].step_count; step++){
                const StoryStep& next = script.step(script.segments[segment], step);
                if (next.type == StepType::SAVE){
                    return menu_state(next);
                }
            }
        }
        return StartMenuState::FULL;
    };

    Checkpoint at;
    if (!new_run){
        at.segment = std::min<size_t>(chosen.START_SEGMENT.current_value(), script.segment_count - 1);
        at.step = (size_t)(uint16_t)chosen.START_STEP - 1;
        if (at.step >= script.segments[at.segment].step_count){
            //  Past its last step: saved at the end of it, see below.
            at.segment++;
            at.step = 0;
        }
        if (at.segment >= script.segment_count){
            env.log(
                "The save is at the end of the story so far: there is nothing left to play. "
                "To play a part again, choose it with \"Start at segment\", and 1 for \"Start at step\".",
                COLOR_BLUE
            );
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
    }
    const size_t last_segment = std::max<size_t>(at.segment, end_segment);
    if (end_segment < at.segment){
        env.log(
            "\"End after segment\" comes before the segment to start at: only that one is played.",
            COLOR_ORANGE
        );
    }

    //  Where the program is, for the overlay on the stream
    //  (AIPlaysAll_StoryProgress.h).
    const PokemonFRLG::StoryBadges badges = PokemonFRLG::story_badges(script);
    AIPlaysAll::StoryProgressScope progress_scope(std::string("Pokemon ") + game.name + ": Auto Story", badges.names);
    //  May the programs page start it again after a failure? Not a new game
    //  before its first save: there is nothing to go on from.
    AIPlaysAll::allow_restart(
        RESTART_AFTER_ERROR && !new_run,
        RESTART_AFTER_ERROR ? "The new game had not saved yet, so there is no save to go on from." : ""
    );
    auto tell_saved = [&](const Checkpoint& checkpoint){
        AIPlaysAll::story_progress_saved(
            std::string(script.segments[checkpoint.segment].title) + ", step " + std::to_string(checkpoint.step + 1)
        );
        AIPlaysAll::allow_restart(RESTART_AFTER_ERROR);
    };

    //  After a save: the step after it is where to go on from.
    auto saved = [&](const Checkpoint& checkpoint){
        Checkpoint next = checkpoint;
        const StorySegment& segment = script.segments[next.segment];
        if (script.step(segment, next.step).type == StepType::SAVE){
            next.step++;
        }
        if (next.step >= segment.step_count){
            next.segment++;
            next.step = 0;
        }
        chosen.NEW_GAME = false;
        chosen.STARTER_LEVEL.set((uint8_t)story.level);
        if (next.segment >= script.segment_count){
            //  One step past the last one: a build with more of the story goes
            //  on from there.
            chosen.START_SEGMENT.set_value(script.segment_count - 1);
            chosen.START_STEP.set((uint16_t)(script.segments[script.segment_count - 1].step_count + 1));
            env.log("Saved. Checkpoint: the end of the story so far.", COLOR_BLUE);
        }else{
            chosen.START_SEGMENT.set_value(next.segment);
            chosen.START_STEP.set((uint16_t)(next.step + 1));
            env.log(
                "Saved. Checkpoint: segment " + segment_name(script.segments[next.segment]) +
                ", step " + std::to_string(next.step + 1) + ". To go on from this save later: Start at segment " +
                script.segments[next.segment].id + ", Start at step " + std::to_string(next.step + 1) + ".",
                COLOR_BLUE
            );
        }
        //  In the file as well: after a crash the next start must not delete
        //  this save, nor begin at an older one.
        request_panel_settings_save();
        tell_saved(checkpoint);
    };

    if (!new_run){
        env.log(std::string("Going on from the save of ") + game.name + ": segment " +
            segment_name(script.segments[at.segment]) + ", step " + std::to_string(at.step + 1) +
            ". As the options say, its first Pokemon is " + lead_family(starter) + " at level " +
            std::to_string(story.level) + ".", COLOR_BLUE);
    }
    //  What comes before the next step: at the start, and after a failure.
    enum class Begin{ GO_ON, START_OVER, LOAD_SAVE };
    Begin begin = new_run ? Begin::START_OVER : Begin::LOAD_SAVE;
    //  The options (text speed FAST) are in the game's memory only until the
    //  next save: a reset before it brings the old ones back.
    bool options_unsaved = true;

    uint16_t tries_left = RETRIES;
    uint16_t battle_tries_left = BATTLE_TRIES;
    Checkpoint checkpoint = at;
    //  A new game has no save until its first one.
    bool has_save = !new_run;
    int checkpoint_level = story.level;
    StoryBattleMemory checkpoint_memory;
    WallClock saved_when = WallClock::min();
    while (at.segment <= last_segment){
        const StorySegment& segment = script.segments[at.segment];
        const WallClock segment_start = current_time();
        AIPlaysAll::story_progress_part(
            segment.chapter, segment.id, segment.title,
            at.segment + 1, script.segment_count, badges.before(at.segment)
        );
        try{
            if (begin == Begin::START_OVER){
                new_game(story);
            }else if (begin == Begin::LOAD_SAVE){
                load_save(story, options_unsaved);
            }
            begin = Begin::GO_ON;
            if (at.step == 0){
                env.log("Segment " + segment_name(segment), COLOR_PURPLE);
            }
            for (; at.step < segment.step_count; at.step++){
                const StoryStep& step = script.step(segment, at.step);
                const StoryStep* next = at.step + 1 < segment.step_count ? &script.step(segment, at.step + 1) : nullptr;
                stats.steps++;
                env.update_stats();
                AIPlaysAll::story_progress_step(at.step + 1, segment.step_count, PokemonFRLG::step_for_viewers(step));
                AIPlaysAll::story_progress_badge(PokemonFRLG::badge_won_in(segment, step));
                switch (step.type){
                case StepType::WALK:
                    walk_leg(story, step.leg);
                    if (script.leg(step.leg).end == LegEnd::INTERACT && next != nullptr &&
                        next->type != StepType::TALK && next->type != StepType::TALK_YES &&
                        next->type != StepType::TALK_NO && next->type != StepType::HEAL &&
                        next->type != StepType::WALK && !(is_battle(next) && story.battled_on_approach)
                    ){
                        //  A plain talk (a thing to look at, the bag): A now,
                        //  the scene after it reads on.
                        story.press(BUTTON_A, 100ms, 500ms);
                    }
                    break;
                case StepType::TALK:
                case StepType::TALK_YES:
                case StepType::TALK_NO:
                    if (talk(story, step.label, step.type == StepType::TALK_YES ? "YES" : "NO", is_battle(next), step.p1)){
                        //  The battle that comes next is over already.
                        at.step++;
                    }
                    break;
                case StepType::CUTSCENE:{
                    SceneOptions options;
                    options.min_time = Milliseconds(step.p0);
                    options.max_time = Milliseconds(step.p1);
                    options.answers = step.text != nullptr ? step.text : "";
                    options.stop_at_battle = is_battle(next);
                    options.wall_clock = has(lower_case(step.label), "set the clock");
                    options.stop_at_menu = next != nullptr && next->type == StepType::PRESS;
                    const DpadPosition facing = story.facing;
                    story.place_unknown();
                    SceneResult scene = play_scene(story, step.label, options);
                    //  Where A on something begins the scene: without a word
                    //  that A was lost. Not going on: a save now would be one
                    //  that the story cannot go on from (the wall clock).
                    const StoryStep* before = at.step > 0 ? &script.step(segment, at.step - 1) : nullptr;
                    const bool by_button = before != nullptr && before->type == StepType::WALK &&
                        script.leg(before->leg).end == LegEnd::INTERACT;
                    for (int tries = 0; by_button && !scene.words && !scene.battle; tries++){
                        if (tries >= 3){
                            story.fail(
                                std::string("Nothing happens: ") + step.label +
                                " (the player probably does not stand in front of it)."
                            );
                        }
                        story.log(std::string("Nothing happened, trying again: ") + step.label, COLOR_ORANGE);
                        if (facing != DPAD_NONE){
                            story.dpad(facing, frames_to_ms(3), 400ms);
                        }
                        story.press(BUTTON_A, 100ms, 500ms);
                        scene = play_scene(story, step.label, options);
                    }
                    if ((step.p4 & 2) != 0){
                        //  The party is healed in the scene.
                        memory.healed();
                        story.needs_nurse = false;
                    }
                    break;
                }
                case StepType::BATTLE:
                case StepType::SCRIPTED_BATTLE:
                    wait_and_fight(story, step.label, Milliseconds(step.p0));
                    break;
                case StepType::HEAL:
                    heal(story, step.label);
                    memory.healed();
                    break;
                case StepType::SAVE:
                    save_game(story, menu_state(step), [&]{
                        stats.saves++;
                        env.update_stats();
                        checkpoint = at;
                        saved_when = current_time();
                        has_save = true;
                        starter_picked = false;
                        options_unsaved = false;
                        checkpoint_level = story.level;
                        checkpoint_memory = memory;
                        saved(checkpoint);
                        tries_left = RETRIES;
                        battle_tries_left = BATTLE_TRIES;
                    });
                    break;
                case StepType::GRIND:{
                    const Checkpoint here = at;
                    //  A save at the nurse while training: a reset goes on
                    //  training from it (the grind starts at the nurse).
                    grind(story, memory, step, menu_at(at.segment, at.step), [&]{
                        stats.saves++;
                        env.update_stats();
                        checkpoint = here;
                        saved_when = current_time();
                        has_save = true;
                        options_unsaved = false;
                        if (story.level > checkpoint_level){
                            //  (Not without a level gained: training that
                            //  fails again and again must end.)
                            tries_left = RETRIES;
                            battle_tries_left = BATTLE_TRIES;
                        }
                        checkpoint_level = story.level;
                        checkpoint_memory = memory;
                        chosen.NEW_GAME = false;
                        chosen.STARTER_LEVEL.set((uint8_t)story.level);
                        chosen.START_SEGMENT.set_value(here.segment);
                        chosen.START_STEP.set((uint16_t)(here.step + 1));
                        env.log("Saved while training. Checkpoint: segment " + segment_name(segment) +
                            ", step " + std::to_string(here.step + 1) + ".", COLOR_BLUE);
                        request_panel_settings_save();
                        tell_saved(here);
                    });
                    break;
                }
                case StepType::TEACH_HM:
                    //  (A TM has no HM number: the battles are only a little harder without it.)
                    teach_move(
                        story, memory, menu_at(at.segment, at.step), step.text != nullptr ? step.text : "",
                        step.p0 > 0
                    );
                    break;
                case StepType::WAIT:
                    story.wait(Milliseconds(step.p0));
                    break;
                case StepType::PRESS:{
                    const std::string what = step.text != nullptr ? step.text : "";
                    if (what == "STARTER"){
                        pick_starter(story);
                        starter_picked = true;
                        break;
                    }
                    if (what == "TRUCK"){
                        leave_truck(story);
                        break;
                    }
                    DpadPosition d = DPAD_NONE;
                    if (what == "UP") d = DPAD_UP;
                    if (what == "DOWN") d = DPAD_DOWN;
                    if (what == "LEFT") d = DPAD_LEFT;
                    if (what == "RIGHT") d = DPAD_RIGHT;
                    const bool boat = has(lower_case(step.label), "the list: slateport");
                    if (boat && d != DPAD_NONE){
                        wait_for_boat_list(story);
                    }
                    for (int32_t i = 0; i < std::max<int32_t>(1, step.p0); i++){
                        if (d != DPAD_NONE){
                            story.dpad(d, 100ms, Milliseconds(std::max<int32_t>(step.p1, 200)));
                            story.facing = d;
                        }else if (what == "B"){
                            story.press(BUTTON_B, 100ms, Milliseconds(std::max<int32_t>(step.p1, 200)));
                        }else{
                            story.press(BUTTON_A, 100ms, Milliseconds(std::max<int32_t>(step.p1, 200)));
                        }
                    }
                    if (boat && d == DPAD_NONE){
                        wait_for_boat_to_slateport(story);
                    }
                    break;
                }
                default:
                    env.log(std::string("Step type not played in this game yet, skipped: ") + step.label, COLOR_RED);
                    break;
                }
            }
        }catch (OperationFailedException& e){
            //  A lost battle is bad luck, with tries of its own.
            const bool lost = story.battle_lost;
            story.battle_lost = false;
            if (lost){
                stats.losses++;
                AIPlaysAll::Commentary::comment_on(
                    AIPlaysAll::Commentary::Event::BATTLE_LOST, AIPlaysAll::Twitch::place_for_viewers(segment.title)
                );
            }else{
                stats.errors++;
            }
            env.update_stats();
            AIPlaysAll::PartCounts::note(
                part_name(game, segment), AIPlaysAll::PartCounts::Outcome::FAILED, e.message(),
                std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - std::max(segment_start, saved_when)).count(),
                lost ? AIPlaysAll::PartCounts::Kind::LUCK : AIPlaysAll::PartCounts::Kind::NORMAL
            );
            uint16_t& left = lost ? battle_tries_left : tries_left;
            const uint16_t tries = lost ? BATTLE_TRIES : RETRIES;
            if (left == 0){
                throw;
            }
            left--;
            env.log(
                (lost ? "Lost a battle (" : "Something went wrong (") + e.message() + "). Going back to the last save: segment " +
                segment_name(script.segments[checkpoint.segment]) + ", step " + std::to_string(checkpoint.step + 1) +
                " (" + std::to_string(left) + " tries left).",
                COLOR_RED
            );
            story.battled_on_way = false;
            story.battled_on_approach = false;
            story.needs_nurse = false;
            //  The counter "Resets" counts these, as "Resets" on the
            //  programs page does; not the load of the save at the start.
            stats.resets++;
            env.update_stats();
            AIPlaysAll::run_resets_count();
            AIPlaysAll::story_progress_note(
                std::string(lost ? "Lost a battle: " : "Something went wrong: ") +
                (has_save ? "back to the last save" : "the new game starts over") +
                " (retry " + std::to_string(tries - left) + " of " + std::to_string(tries) + ")"
            );
            //  The levels gained since the save are gone with the reset.
            story.level = checkpoint_level;
            memory = checkpoint_memory;
            starter_picked = false;
            if (!has_save){
                env.log("No save yet: starting the new game again.", COLOR_RED);
                begin = Begin::START_OVER;
                at = Checkpoint();
                continue;
            }
            begin = Begin::LOAD_SAVE;
            at = checkpoint;
            const StorySegment& saved_segment = script.segments[at.segment];
            if (at.step < saved_segment.step_count && script.step(saved_segment, at.step).type == StepType::SAVE){
                at.step++;
            }
            if (at.step >= saved_segment.step_count){
                at.segment++;
                at.step = 0;
            }
            continue;
        }
        stats.segments++;
        env.update_stats();
        AIPlaysAll::PartCounts::note(
            part_name(game, segment), AIPlaysAll::PartCounts::Outcome::WORKED, std::string(),
            std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - segment_start).count()
        );
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE, "Done: " + segment_name(segment));
        at.segment++;
        at.step = 0;
    }

    env.log("The story is done up to " + segment_name(script.segments[last_segment]) + ".", COLOR_BLUE);
    if (last_segment + 1 < script.segment_count){
        env.log("The story goes on from here: choose a later segment at \"End after segment\" to play more of it.");
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
