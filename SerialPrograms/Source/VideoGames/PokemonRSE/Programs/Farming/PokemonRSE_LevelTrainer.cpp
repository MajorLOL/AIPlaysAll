/*  Pokemon RSE Level Trainer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_TurnInPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_FieldSteps.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryData.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryMenus.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryScenes.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryWalk.h"
#include "PokemonRSE_LevelTrainer.h"
#include "PokemonRSE_LevelTrainerDataRS.h"
#include "PokemonRSE_LevelTrainerMapsDataRS.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using AutoStoryData::StepType;
using AutoStoryData::StoryScript;
using AutoStoryData::StoryStep;


LevelTrainer_Descriptor::LevelTrainer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:LevelTrainer",
        Pokemon::STRING_POKEMON + " RSE", "Level Trainer",
        "",
        "Train the first Pokémon of the party to a level, in the grass where the player stands or at one of the "
        "Auto Story's training places, healing on the way.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Battle text (levels, moves) and names.
            "PaddleOCRDetection",
        }
    )
{}

struct LevelTrainer_Descriptor::Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , levels(m_stats["Level-ups"])
        , heals(m_stats["Heals"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Level-ups");
        m_display_order.emplace_back("Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& levels;
    std::atomic<uint64_t>& heals;
    std::atomic<uint64_t>& shinies;
};
std::unique_ptr<StatsTracker> LevelTrainer_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


LevelTrainer::LevelTrainer()
    : SETUP_TEXT(
        "<b>Before you start:</b> Emerald, Ruby or Sapphire in English, with Text Speed: Fast, Battle Scene: Off and "
        "Battle Style: Set. "
        "The Pokémon to train is the first of the party. It uses the move that does the most damage, and it "
        "evolves. When it knows four moves already it learns no new one. No Repel, and no trainers left on the way.<br>"
        "<b>Where to start:</b><br>"
        "Where the player stands: in the grass or in a cave.<br>"
        "A training place: in front of the nurse of that Pokémon Center, facing her. The program heals there first, "
        "so after a lost battle the player is back at this nurse.<br>"
        "Save the game yourself before you start.<br><br>"
        "Experimental: not tried on a Switch yet."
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
    , PLACE(
        "<b>Where to train:</b><br>The training places are those of the Emerald Auto Story, with its walks from the "
        "nurse to the grass and back. Ruby and Sapphire have the same ones.",
        {
            {Place::HERE,           "here",         "Where the player stands (stops when HP or PP are low)"},
            {Place::ROUTE_101,      "route-101",    "Oldale Town: Route 101 (wild level 2 to 3)"},
            {Place::ROUTE_102,      "route-102",    "Petalburg City: Route 102 (wild level 3 to 4)"},
            {Place::ROUTE_116,      "route-116",    "Rustboro City: Route 116 (wild level 6 to 8)"},
            {Place::GRANITE_CAVE,   "granite-cave", "Dewford Town: Granite Cave 1F (wild level 6 to 10)"},
            {Place::ROUTE_110,      "route-110",    "Slateport City: Route 110 (wild level 12 to 13)"},
            {Place::ROUTE_114,      "route-114",    "Fallarbor Town: Route 114 (wild level 15 to 18)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Place::HERE
    )
    , LEVEL(
        "<b>Train to level:</b><br>The program reads the level in the battles.",
        LockMode::LOCK_WHILE_RUNNING,
        30, 2, 100
    )
    , LOW_HP(
        "<b>No more battles below HP (%):</b><br>After a battle that leaves the first Pokémon with less, or with few "
        "PP, the program goes to the nurse. Where the player stands it stops.",
        LockMode::LOCK_WHILE_RUNNING,
        //  At 15% and less it runs from most wild Pokemon.
        40, 20, 90
    )
    , MAX_BATTLES(
        "<b>Stop after this many battles:</b><br>0 for no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 100000
    )
    , FACING(
        "<b>Where the player stands: facing at the start:</b><br>The player turns in place, without a step.",
        {
            {Facing::UP_DOWN,       "up-down",      "Up or down"},
            {Facing::LEFT_RIGHT,    "left-right",   "Left or right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Facing::UP_DOWN
    )
    , STOP_AT_SHINY(
        "<b>Stop at a shiny Pokémon:</b><br>The program stops in the battle, so that you can catch it. A shiny is heard, "
        "so this needs the game's sound. Off: a shiny is fought like the others.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SAVE(
        "<b>Save the game after each visit to the nurse:</b><br>Only at a training place.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(LEVEL);
    PA_ADD_OPTION(LOW_HP);
    PA_ADD_OPTION(MAX_BATTLES);
    PA_ADD_OPTION(FACING);
    PA_ADD_OPTION(STOP_AT_SHINY);
    PA_ADD_OPTION(SAVE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



namespace{

//  Ruby and Sapphire have the same screens and, at the training places, the
//  same maps, people and wild levels (data/wild_encounters of pret/pokeruby).
StoryGame story_game(LevelTrainer::Game game){
    return game == LevelTrainer::Game::EMERALD ? StoryGame::EMERALD : StoryGame::RUBY_SAPPHIRE;
}
//  The training places are in the story of every starter, but only MUDKIP's
//  trains at all six.
const StoryScript& places_script(StoryGame game){
    return game == StoryGame::EMERALD ? AutoStoryData::story_MUDKIP() : LevelTrainerDataRS::story_RS();
}
const char* place_label(LevelTrainer::Place place){
    switch (place){
    case LevelTrainer::Place::HERE:         return "";
    case LevelTrainer::Place::ROUTE_101:    return "GrindRoute101";
    case LevelTrainer::Place::ROUTE_102:    return "GrindRoute102";
    case LevelTrainer::Place::ROUTE_116:    return "GrindRoute116";
    case LevelTrainer::Place::GRANITE_CAVE: return "GrindGraniteCave";
    case LevelTrainer::Place::ROUTE_110:    return "GrindRoute110";
    case LevelTrainer::Place::ROUTE_114:    return "GrindRoute114";
    }
    return "";
}
const StoryStep* find_place(StoryGame game, LevelTrainer::Place place){
    const StoryScript& script = places_script(game);
    const std::string label = place_label(place);
    for (size_t c = 0; c < script.step_count; c++){
        if (script.steps[c].type == StepType::GRIND && label == script.steps[c].label){
            return &script.steps[c];
        }
    }
    return nullptr;
}


//  What comes after a battle.
enum class Next{
    GO_ON,
    LEVEL_REACHED,
    NO_MORE_BATTLES,
    WEAK,
};
Next next_after(int level, int target, uint64_t battles, uint64_t max_battles, bool weak){
    if (level >= target){
        return Next::LEVEL_REACHED;
    }
    if (max_battles > 0 && battles >= max_battles){
        return Next::NO_MORE_BATTLES;
    }
    return weak ? Next::WEAK : Next::GO_ON;
}

std::string percent(double share){
    return std::to_string((int)(share * 100 + 0.5)) + "%";
}

}



class LevelTrainer::Training{
public:
    //  Thrown out of a walk.
    struct ShinyMet{};
    struct Fainted{};

    Training(
        LevelTrainer& options, SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        LevelTrainer_Descriptor::Stats& stats
    )
        : m_options(options)
        , m_env(env)
        , m_context(context)
        , m_stats(stats)
        //  (Its starter is for the first battles of the story, not played here.)
        , m_story{env.console, context, places_script(story_game(options.GAME)), AutoStory::Starter::MUDKIP, 5, 0}
    {
        m_story.game = story_game(options.GAME);
        if (m_story.game == StoryGame::RUBY_SAPPHIRE){
            m_story.maps = &LevelTrainerMapsDataRS::MAP_SET;
        }
        m_story.fight = [this](const std::string& where, bool train){ battle(where, train); };
        m_story.watch_battle = [this](const std::string& where){ battle(where, true); };
    }

    Next run(){
        const Place place = m_options.PLACE;
        if (place == Place::HERE){
            return train_here();
        }
        const StoryStep* step = find_place(m_story.game, place);
        if (step == nullptr){
            throw InternalProgramError(&m_env.logger(), PA_CURRENT_FUNCTION, "This training place is not in the story data.");
        }
        return train_at(*step);
    }

private:
    Next next() const{
        return next_after(
            m_level_known ? m_story.level : 0, m_options.LEVEL,
            m_stats.battles, m_options.MAX_BATTLES, m_story.needs_nurse
        );
    }

    //  A battle that has started, until the field is back.
    void battle(const std::string& where, bool train){
        if (m_options.STOP_AT_SHINY){
            look_for_shiny();
        }
        StoryBattleSettings settings;
        settings.label = where;
        settings.level = m_story.level;
        settings.run_from_wild = !train;
        settings.lead = m_lead;
        settings.game = m_story.game;
        const StoryBattleReport report = run_story_battle(
            m_env.console, m_context, settings, m_memory,
            [this](int level){ m_story.level = level; }
        );
        m_story.level = report.level;
        m_story.just_seen = false;
        m_story.seen_clearly = false;
        m_lead = report.lead;
        AIPlaysAll::Commentary::fight_over(fight_of(report, where, settings.starter));
        m_stats.battles++;
        m_stats.levels += (uint64_t)std::max(0, report.levels_gained);
        m_env.update_stats();
        send_program_status_notification(m_env, m_options.NOTIFICATION_STATUS_UPDATE);
        if (report.end == StoryBattleEnd::LOST){
            throw Fainted();
        }

        m_level_known |= report.level_read;
        if (!m_level_known && ++m_not_read >= 3){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The level of the first Pokémon was not read in three battles.",
                m_env.console
            );
        }
        if (train){
            m_ran = report.end == StoryBattleEnd::RAN ? m_ran + 1 : 0;
        }
        if (m_ran >= 10){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The first Pokémon ran from ten wild Pokémon in a row: none of its moves does damage to them.",
                m_env.console
            );
        }
        m_story.needs_nurse = report.hp_left * 100 < m_options.LOW_HP || report.low_pp;
        m_env.console.overlay().add_log(
            (m_level_known ? "Level " + std::to_string(report.level) + ", " : std::string()) +
            "HP " + percent(report.hp_left) + (report.low_pp ? ", few PP" : ""),
            report.levels_gained > 0 ? COLOR_GREEN : COLOR_WHITE
        );
    }

    bool battle_menu_shown(const ImageViewRGB32& frame) const{
        return StoryBattleScreen::read_picture(frame, m_story.game).screen == StoryBattleScreen::Screen::ACTION_MENU;
    }
    void look_for_shiny(){
        VideoSnapshot frame = m_story.snapshot();
        if (frame && battle_menu_shown(*frame.frame)){
            m_env.log("The battle was noticed late: a shiny would not have been heard.", COLOR_ORANGE);
            return;
        }
        if (handle_encounter(m_env.console, m_context, false)){
            throw ShinyMet();
        }
    }

    //  Turning in place until a battle starts. False: none in a minute.
    bool turn(bool leftright){
        BlackScreenWatcher battle_triggered(COLOR_RED);
        AdvanceBattleDialogWatcher battle_entered(COLOR_RED);
        m_context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            m_env.console, m_context,
            [leftright](ProControllerContext& context){
                AIPlaysAll::turn_in_place(context, leftright, 60000ms);
            },
            {battle_triggered, battle_entered}
        );
        return ret >= 0;
    }
    Next train_here(){
        //  Swapped each time: the first turn must not be where the player faces.
        bool leftright = m_options.FACING == Facing::UP_DOWN;
        int misses = 0;
        while (true){
            if (!turn(std::exchange(leftright, !leftright))){
                if (++misses >= 5){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::SEND_ERROR_REPORT,
                        "No wild Pokémon came in five minutes: is the player in the grass or in a cave?",
                        m_env.console
                    );
                }
                //  A call on the PokeNav.
                pbf_mash_button(m_context, BUTTON_B, 2000ms);
                m_context.wait_for_all_requests();
                continue;
            }
            misses = 0;
            battle("where the player stands", true);
            const Next ret = next();
            if (ret != Next::GO_ON){
                return ret;
            }
        }
    }

    Next train_at(const StoryStep& step){
        const StoryScript& script = m_story.script;
        const std::vector<int32_t> to_nurse = script.leg_list(step.legs_b);
        const int line = std::max(2, step.p4 & 0xff);
        const int every = std::max(1, step.p1);
        nurse(step.label, false);
        for (bool first_time = true;; first_time = false){
            StoryTile first;
            for (int32_t leg : script.leg_list(first_time ? step.legs_a : step.legs_c)){
                first = walk_leg(m_story, leg);
            }
            Next ret = next();
            for (int c = 0; c < every && ret == Next::GO_ON; c++){
                walk_until_battle(m_story, first, step.dir, line, step.label);
                ret = next();
            }
            //  No more battles than needed on the way back.
            walk_line_to(m_story, first, step.label, false);
            for (int32_t leg : to_nurse){
                walk_leg(m_story, leg);
            }
            nurse(step.label, m_options.SAVE);
            if (ret == Next::LEVEL_REACHED || ret == Next::NO_MORE_BATTLES){
                return ret;
            }
        }
    }
    void nurse(const char* where, bool save){
        heal(m_story, where);
        m_memory.healed();
        m_story.needs_nurse = false;
        m_stats.heals++;
        m_env.update_stats();
        if (save){
            save_game(m_story, menu_entries(), []{});
            m_env.console.overlay().add_log("Saved", COLOR_WHITE);
        }
    }
    //  Which entries the start menu has: without the POKeNAV it is shorter. The
    //  longest first, as its lower edge is no edge of a longer one.
    StartMenuState entries_shown(const ImageViewRGB32& frame) const{
        if (m_story.game == StoryGame::RUBY_SAPPHIRE){
            switch (start_menu_shown(frame, m_story.game) ? StoryBattleScreen::read_start_menu_lines(frame) : 0){
            case 8:     return StartMenuState::FULL;
            case 7:     return StartMenuState::PRE_POKENAV;
            case 6:     return StartMenuState::PRE_POKEDEX;
            default:    return StartMenuState::PRE_POKEMON;
            }
        }
        for (StartMenuState state : {StartMenuState::FULL, StartMenuState::PRE_POKENAV, StartMenuState::PRE_POKEDEX}){
            if (start_menu_seen(frame, state)){
                return state;
            }
        }
        return StartMenuState::PRE_POKEMON;
    }
    StartMenuState menu_entries(){
        for (int attempt = 0; attempt < 3; attempt++){
            m_story.press(BUTTON_PLUS, 100ms, 700ms);
            VideoSnapshot frame = m_story.snapshot();
            const StartMenuState found = frame ? entries_shown(*frame.frame) : StartMenuState::PRE_POKEMON;
            m_story.press(BUTTON_B, 100ms, 500ms);
            if (found != StartMenuState::PRE_POKEMON){
                return found;
            }
        }
        m_story.fail("The start menu does not open, so the game cannot be saved.");
    }

private:
    LevelTrainer& m_options;
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    LevelTrainer_Descriptor::Stats& m_stats;
    Story m_story;
    StoryBattleMemory m_memory;
    std::string m_lead;             //  its species, "": not known
    bool m_level_known = false;
    int m_not_read = 0;
    int m_ran = 0;                  //  from how many battles in a row
};



void LevelTrainer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    LevelTrainer_Descriptor::Stats& stats = env.current_stats<LevelTrainer_Descriptor::Stats>();
    //  Enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    if (STOP_AT_SHINY){
        shiny_sound_check(env.console, context);
    }
    home_black_border_check(env.console, context);

    std::string text;
    Training training(*this, env, context, stats);
    try{
        switch (training.run()){
        case Next::GO_ON:
            break;
        case Next::LEVEL_REACHED:
            text = "The level is reached.";
            break;
        case Next::NO_MORE_BATTLES:
            text = "Stopped: the number of battles asked for is done.";
            break;
        case Next::WEAK:
            text = "Stopped: the first Pokémon has few HP or PP left. Heal it and start again.";
            break;
        }
    }catch (Training::Fainted&){
        text = "Stopped: the first Pokémon fainted. The game may still be in the battle.";
    }catch (Training::ShinyMet&){
        stats.shinies++;
        env.update_stats();
        send_program_notification(
            env,
            NOTIFICATION_SHINY,
            COLOR_YELLOW,
            "Shiny found!",
            {}, "",
            env.console.video().snapshot(),
            true
        );
        //  A clip of the last seconds, in Screenshots/ShinyClips and in a message.
        AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "LevelTrainer-RSE");
        text = "Stopped: a shiny Pokémon. The game is still in the battle.";
    }
    env.log(text, COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, text);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


namespace{

class Test_LevelTrainer : public UnitTest{
public:
    Test_LevelTrainer()
        : UnitTest("PokemonRSE::LevelTrainer - training places")
    {}
    struct Expected{
        LevelTrainer::Place place;
        const char* nurse;
        const char* grass;
    };

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<Expected> PLACES = {
            {LevelTrainer::Place::ROUTE_101,     "Oldale Town Pokemon Center 1F",     "Route 101"},
            {LevelTrainer::Place::ROUTE_102,     "Petalburg City Pokemon Center 1F",  "Route 102"},
            {LevelTrainer::Place::ROUTE_116,     "Rustboro City Pokemon Center 1F",   "Route 116"},
            {LevelTrainer::Place::GRANITE_CAVE,  "Dewford Town Pokemon Center 1F",    "Granite Cave 1F"},
            {LevelTrainer::Place::ROUTE_110,     "Slateport City Pokemon Center 1F",  "Route 110"},
            {LevelTrainer::Place::ROUTE_114,     "Fallarbor Town Pokemon Center 1F",  "Route 114"},
        };
        for (StoryGame game : {StoryGame::EMERALD, StoryGame::RUBY_SAPPHIRE}){
            const std::string error = check(game, PLACES);
            if (!error.empty()){
                return (game == StoryGame::EMERALD ? "Emerald: " : "Ruby and Sapphire: ") + error;
            }
        }
        return true;
    }

private:
    //  "": everything is right.
    static std::string check(StoryGame game, const std::vector<Expected>& places){
        const StoryScript& script = places_script(game);
        auto map_at_start = [&](int32_t leg){ return std::string(script.map_names[script.leg(leg).start_map]); };
        for (const Expected& expected : places){
            const StoryStep* step = find_place(game, expected.place);
            if (step == nullptr){
                return std::string("Not in the story: ") + expected.grass;
            }
            const std::vector<int32_t> to_grass = script.leg_list(step->legs_a);
            const std::vector<int32_t> to_nurse = script.leg_list(step->legs_b);
            const std::vector<int32_t> back = script.leg_list(step->legs_c);
            if (to_grass.empty() || to_nurse.empty() || back.empty()){
                return std::string("A way is missing: ") + expected.grass;
            }
            //  From the nurse and back to her, and the grass where it should be.
            if (map_at_start(to_grass[0]) != expected.nurse || map_at_start(back[0]) != expected.nurse){
                return std::string(expected.grass) + " starts in " + map_at_start(to_grass[0]) + ", " + map_at_start(back[0]);
            }
            if (map_at_start(to_nurse[0]) != expected.grass){
                return std::string(expected.grass) + ": the way back starts in " + map_at_start(to_nurse[0]);
            }
            //  Both ways to the grass begin on the tile below the nurse's counter.
            const auto& first = script.leg(to_grass[0]);
            const auto& again = script.leg(back[0]);
            if (first.start_x != again.start_x || first.start_y != again.start_y){
                return std::string(expected.grass) + ": two places in front of the nurse.";
            }
            if ((step->p4 & 0xff) < 2 || step->dir == DPAD_NONE || step->p1 < 1){
                return std::string("No line in the grass: ") + expected.grass;
            }
            if (game == StoryGame::RUBY_SAPPHIRE){
                const std::string error = check_maps(script, *step);
                if (!error.empty()){
                    return error;
                }
            }
        }
        if (find_place(game, LevelTrainer::Place::HERE) != nullptr){
            return "There is no training place where the player stands.";
        }
        return "";
    }

    //  The brightness of the map around both ends of each run is in the data, so
    //  that the program finds the player there. (The generator's own test plays
    //  the whole Emerald story.)
    static std::string check_maps(const StoryScript& script, const StoryStep& step){
        using namespace PokemonFRLG::AutoStoryPlace;
        for (int32_t list : {step.legs_a, step.legs_b, step.legs_c}){
            for (int32_t index : script.leg_list(list)){
                const PokemonFRLG::StoryLeg& leg = script.leg(index);
                const PokemonFRLG::StoryRun* runs = script.leg_runs(leg);
                int x = leg.start_x;
                int y = leg.start_y;
                for (int c = 0; c <= leg.run_count; c++){
                    int16_t cells[CELLS_X * CELLS_Y];
                    int known = 0;
                    if (view_from(LevelTrainerMapsDataRS::MAP_SET, cells, script.map_names[leg.start_map], x, y)){
                        known = (int)std::count_if(std::begin(cells), std::end(cells), [](int16_t cell){ return cell >= 0; });
                    }
                    if (known < CELLS_X * CELLS_Y / 2){
                        return std::string("The map is not known around (") + std::to_string(x) + ", " + std::to_string(y) +
                            ") in " + leg.name + ".";
                    }
                    if (c < leg.run_count){
                        //  Over a ledge: two tiles.
                        const int tiles = runs[c].count * (runs[c].kind == PokemonFRLG::RunKind::JUMP ? 2 : 1);
                        x += dpad_x(runs[c].direction) * tiles;
                        y += dpad_y(runs[c].direction) * tiles;
                    }
                }
            }
        }
        return "";
    }
};

class Test_LevelTrainerNext : public UnitTest{
public:
    Test_LevelTrainerNext()
        : UnitTest("PokemonRSE::LevelTrainer - what comes after a battle")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Case{
            int level;
            uint64_t battles;
            uint64_t max_battles;
            bool weak;
            Next expected;
        };
        const Case CASES[] = {
            {29, 100, 0,    false,  Next::GO_ON},
            {29, 100, 101,  false,  Next::GO_ON},
            {29, 100, 100,  false,  Next::NO_MORE_BATTLES},
            {29, 100, 0,    true,   Next::WEAK},
            {29, 100, 100,  true,   Next::NO_MORE_BATTLES},
            {30, 100, 100,  true,   Next::LEVEL_REACHED},
            {31, 1,   0,    false,  Next::LEVEL_REACHED},
            {0,  0,   0,    false,  Next::GO_ON},           //  Not known yet.
        };
        for (const Case& c : CASES){
            if (next_after(c.level, 30, c.battles, c.max_battles, c.weak) != c.expected){
                return "Wrong after battle " + std::to_string(c.battles) + " at level " + std::to_string(c.level);
            }
        }
        return true;
    }
};

}

void add_tests_LevelTrainer(UnitTestDatabase& database){
    database.add<Test_LevelTrainer>();
    database.add<Test_LevelTrainerNext>();
}



}
}
}
