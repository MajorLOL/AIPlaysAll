/*  Light Ball Farmer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <optional>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_TurnInPlace.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_FieldSteps.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryScenes.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryWalk.h"
#include "PokemonRSE_LightBallLogic.h"
#include "PokemonRSE_LightBallFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


LightBallFarmer_Descriptor::LightBallFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:LightBallFarmer",
        STRING_POKEMON + " RSE", "Light Ball Farmer",
        "",
        "Emerald: catch wild Pikachu in the Safari Zone until one holds a Light Ball.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct LightBallFarmer_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
        , encounters(m_stats["Encounters"])
        , pikachu(m_stats["Pikachu"])
        , caught(m_stats["Caught"])
        , light_balls(m_stats["Light Balls"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Pikachu");
        m_display_order.emplace_back("Caught");
        m_display_order.emplace_back("Light Balls");
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& pikachu;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& light_balls;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> LightBallFarmer_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


LightBallFarmer::LightBallFarmer()
    : HOW_TO(
        "<b>For Emerald in English.</b> A wild Pikachu holds a Light Ball 1 time in 20. In Hoenn they only live in "
        "the south of the Safari Zone, where 1 in 20 wild Pokémon is a Pikachu.<br><br>"
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard). Go to the building of "
        "the Safari Zone on Route 121 and save on the tile to the right of the counter: one more step to the left, "
        "and the man there asks whether you want to play. Have the Pokéblock Case, 500 in money and 1 to 5 Pokémon "
        "in the party.<br><br>"
        "<b>Who goes first:</b> a Pokémon with the ability Static. Then about every second wild Pokémon is a "
        "Pikachu, and a Light Ball takes about half an hour. The next best is Compound Eyes (1 in 5 Pikachu then "
        "holds a Light Ball): about 40 minutes. Without either it takes hours. On mGBA the program reads what a "
        "Pikachu holds before it throws a ball: about 10 minutes with Static.<br><br>"
        "Every round starts with a reset, so the money comes back. The program never saves the game. When it has a "
        "Light Ball it stops in the summary of that Pikachu: close the menu, choose RETIRE in the start menu, and "
        "save the game yourself.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , PARTY(
        "<b>" + STRING_POKEMON + " in the party when you saved:</b><br>"
        "The program fills the party up to six, then looks what the new ones hold.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 5
    )
    , RESET_WAIT(true, true)    //  Emerald replays the same random numbers after every reset.
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_LIGHT_BALL("Light Ball found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_LIGHT_BALL,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PARTY);
    PA_ADD_OPTION(RESET_WAIT);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  Of the 30 balls. After the last one the game takes the player out.
constexpr int MOST_BALLS = 28;

//  The program has to stop with the battle on the screen: out of the walk, too.
struct StopHere{};

}


void LightBallFarmer::enter_safari_zone(Story& story) const{
    for (int tries = 0; tries < 3; tries++){
        //  One step to the left, onto the tile where the man asks.
        story.dpad(DPAD_LEFT, 250ms, 600ms);

        SceneOptions options;
        options.answers = "YES";
        options.max_time = 90000ms;
        const SceneResult scene = play_scene(story, "Into the Safari Zone", options);
        if (!scene.words){
            story.log("Nobody asks anything. One more step to the left.", COLOR_ORANGE);
            continue;
        }
        //  Its start menu has RETIRE and no SAVE or POKeNAV: one line less.
        story.press(BUTTON_PLUS, 100ms, 500ms);
        const VideoSnapshot frame = story.snapshot();
        const bool outside = frame && start_menu_seen(*frame.frame, StartMenuState::FULL);
        const bool inside = frame && !outside && start_menu_seen(*frame.frame, StartMenuState::SAFARI);
        story.press(BUTTON_B, 100ms, 400ms);
        if (inside){
            return;
        }
        if (outside && scene.answered > 0){
            throw UserSetupError(
                story.console,
                "The man at the counter of the Safari Zone did not let you in.\n\n"
                "Have 500 in money, the Pokéblock Case, and room in the party or in the PC. "
                "Save on the tile to the right of the counter and start again."
            );
        }
    }
    story.fail("The Safari Zone was not entered: is the save on the tile to the right of the counter?");
}


void LightBallFarmer::battle(SingleSwitchProgramEnvironment& env, Story& story, Round& round){
    LightBallFarmer_Descriptor::Stats& stats = env.current_stats<LightBallFarmer_Descriptor::Stats>();
    ProControllerContext& context = story.context;

    const bool shiny = handle_encounter(env.console, context, false);
    stats.encounters++;
    env.update_stats();
    if (shiny){
        round.end = End::SHINY;
        throw StopHere();
    }

    const std::optional<AIPlaysAll::FrlgMemory::PartyMon> wild =
        AIPlaysAll::read_gen3_opponent(env.console.logger(), context.controller());
    SafariWild met = SafariWild::UNREAD;
    if (wild){
        met = wild->national == 25 ? SafariWild::PIKACHU : SafariWild::OTHER;
    }else{
        for (int tries = 0; tries < 4 && met == SafariWild::UNREAD; tries++){
            const VideoSnapshot frame = story.snapshot();
            if (frame){
                const std::string text = read_text_box(*frame.frame, true);
                met = read_safari_wild(text);
                env.log("Battle text: " + text);
            }
            if (met == SafariWild::UNREAD){
                story.wait(300ms);
            }
        }
        if (met == SafariWild::UNREAD){
            story.fail("The name of the wild " + STRING_POKEMON + " could not be read. The game has to be in English.");
        }
    }

    if (met == SafariWild::PIKACHU){
        stats.pikachu++;
        env.update_stats();
    }
    if (met != SafariWild::PIKACHU || (wild && wild->item != LIGHT_BALL_ITEM)){
        flee_battle(env.console, context);
        story.facing = DPAD_NONE;
        return;
    }

    env.log(wild ? "This Pikachu holds a Light Ball." : "A Pikachu.", COLOR_BLUE);
    SafariBattle decide(MOST_BALLS - round.thrown);
    while (true){
        const VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(100ms);
            continue;
        }
        const SafariBattle::Action action = decide.next(
            StoryBattleScreen::read_picture(*frame.frame, StoryGame::EMERALD), current_time()
        );
        bool over = false;
        switch (action){
        case SafariBattle::Action::NONE:
            story.wait(50ms);
            break;
        case SafariBattle::Action::THROW:
            env.log("Safari Ball " + std::to_string(round.thrown + decide.thrown()) + ".");
            story.dpad(DPAD_UP, 80ms, 80ms);
            story.dpad(DPAD_LEFT, 80ms, 80ms);
            story.press(BUTTON_A, 100ms, 100ms);
            break;
        case SafariBattle::Action::CLOSE:
            story.press(BUTTON_B, 100ms, 150ms);
            break;
        case SafariBattle::Action::LOOK:
            over = start_menu_opens(env.console, context, StartMenuState::SAFARI);
            break;
        case SafariBattle::Action::RUN:
            flee_battle(env.console, context);
            over = true;
            break;
        case SafariBattle::Action::STUCK:
            story.fail("The battle in the Safari Zone does not end.");
        }
        if (over){
            break;
        }
    }
    round.thrown += decide.thrown();
    story.facing = DPAD_NONE;
    if (decide.caught()){
        round.caught++;
        stats.caught++;
        env.update_stats();
        env.log("Caught: " + std::to_string(round.caught) + " in this round.", COLOR_BLUE);
        if (wild){
            round.end = End::LIGHT_BALL;
            throw StopHere();
        }
    }else{
        env.log("It got away.");
    }
}


bool LightBallFarmer::look_at_items(SingleSwitchProgramEnvironment& env, Story& story, int caught){
    //  In the middle of the page: tiles 10 to 19, the lines 32 to 47 of the
    //  GBA's 160. Black letters.
    const ImageFloatBox ITEM = gba_box(80, 33, 80, 14);

    for (int tries = 0; tries < 3; tries++){
        if (!open_party(env.console, story.context, StartMenuState::SAFARI)){
            continue;
        }
        //  Up from the first one is CANCEL, up again the last one.
        story.dpad(DPAD_UP, 100ms, 300ms);
        story.dpad(DPAD_UP, 100ms, 300ms);
        //  Its menu, with SUMMARY on top.
        story.press(BUTTON_A, 100ms, 500ms);
        story.press(BUTTON_A, 100ms, 0ms);
        const WallClock deadline = current_time() + 6000ms;
        int page = 0;
        while (page != 1 && current_time() < deadline){
            story.wait(100ms);
            const VideoSnapshot frame = story.snapshot();
            page = frame ? summary_page(*frame.frame) : 0;
        }
        story.wait(500ms);
        for (int k = 0; k < 3 && page == 1; k++){
            story.dpad(DPAD_RIGHT, 100ms, 900ms);
            const VideoSnapshot frame = story.snapshot();
            page = frame ? summary_page(*frame.frame) : page;
        }
        if (page != 2){
            env.log("The second page of the summary was not seen.", COLOR_ORANGE);
            pbf_mash_button(story.context, BUTTON_B, 4000ms);
            story.context.wait_for_all_requests();
            continue;
        }

        for (int c = 0; c < caught; c++){
            WildItem item = WildItem::UNREAD;
            for (int look = 0; look < 4 && item == WildItem::UNREAD; look++){
                story.wait(300ms);
                if (const VideoSnapshot frame = story.snapshot()){
                    const std::string text = read_dark_text(*frame.frame, ITEM, true);
                    item = read_wild_item(text);
                    env.log("Pikachu " + std::to_string(caught - c) + " holds: " + text);
                }
            }
            if (item == WildItem::LIGHT_BALL){
                return true;
            }
            if (item == WildItem::UNREAD){
                if (!m_item_read){
                    story.fail("What a Pikachu holds could not be read in its summary. The game has to be in English.");
                }
                env.log("This one was not read. Going on without it.", COLOR_RED);
                env.current_stats<LightBallFarmer_Descriptor::Stats>().errors++;
                env.update_stats();
            }else{
                m_item_read = true;
            }
            //  The one before it, on the same page.
            story.dpad(DPAD_UP, 100ms, 900ms);
        }
        return false;
    }
    story.fail("The summary of the caught Pikachu did not open.");
}


LightBallFarmer::End LightBallFarmer::play_round(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    Round round;
    Story story{env.console, context, StoryGame::EMERALD, light_ball_walk(), AutoStory::Starter::TREECKO, 50, 0};
    story.fight = [&](const std::string&, bool){
        battle(env, story, round);
    };
    story.watch_battle = [&](const std::string&){
        battle(env, story, round);
    };

    const int places = 6 - (int)(uint8_t)PARTY;
    bool leftright = true;
    int misses = 0;
    try{
        enter_safari_zone(story);
        const PokemonFRLG::StoryLeg& walk = story.script.leg(0);
        const StoryTile start{walk.start_map, walk.start_x, walk.start_y};
        story.at = start;
        story.planned = start;
        story.facing = DPAD_NONE;
        story.just_seen = true;
        walk_leg(story, 0);

        while (round.caught < places && round.thrown < MOST_BALLS){
            BlackScreenWatcher battle_triggered(COLOR_RED);
            AdvanceBattleDialogWatcher battle_entered(COLOR_RED);
            context.wait_for_all_requests();
            //  The other way after every battle: AIPlaysAll_TurnInPlace.h.
            const int ret = run_until<ProControllerContext>(
                env.console, context,
                [leftright](ProControllerContext& ctx){
                    AIPlaysAll::turn_in_place(ctx, leftright, 40000ms);
                },
                {battle_triggered, battle_entered}
            );
            leftright = !leftright;
            if (ret < 0){
                //  40 seconds are more than 200 turns, and 1 in 7 brings one.
                if (++misses >= 2){
                    story.fail("No wild " + STRING_POKEMON + " came: the player does not stand in the grass.");
                }
                continue;
            }
            misses = 0;
            battle(env, story, round);
        }
    }catch (StopHere&){
        return round.end;
    }
    if (round.caught > 0 && look_at_items(env, story, round.caught)){
        return End::LIGHT_BALL;
    }
    return End::NOTHING;
}


void LightBallFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    LightBallFarmer_Descriptor::Stats& stats = env.current_stats<LightBallFarmer_Descriptor::Stats>();
    //  AIPlaysAll: enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    shiny_sound_check(env.console, context);
    home_black_border_check(env.console, context);
    m_item_read = false;

    End end = End::NOTHING;
    int failures = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        stats.errors += soft_reset(env.console, context, &RESET_WAIT);
        env.update_stats();
        try{
            end = play_round(env, context);
            failures = 0;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            //  Nothing was saved: a reset puts everything right, unless it goes wrong each time.
            if (++failures >= 3){
                throw;
            }
            send_program_recoverable_error_notification(env, NOTIFICATION_ERROR_RECOVERABLE, e.message());
            end = End::NOTHING;
        }
        stats.rounds++;
        env.update_stats();
        if (end != End::NOTHING){
            break;
        }
    }

    const std::string so_far =
        tostr_u_commas(stats.caught) + " Pikachu caught in " + tostr_u_commas(stats.rounds) + " rounds";
    if (end == End::LIGHT_BALL){
        stats.light_balls++;
        env.update_stats();
        send_program_notification(
            env, NOTIFICATION_LIGHT_BALL,
            COLOR_GREEN,
            "Light Ball found!",
            {{"So far:", so_far}, {"Now:", "Choose RETIRE in the start menu, then save the game yourself."}}, "",
            env.console.video().snapshot(),
            true
        );
    }else{
        stats.shinies++;
        env.update_stats();
        send_program_notification(
            env, NOTIFICATION_SHINY,
            COLOR_YELLOW,
            "Shiny found!",
            {{"So far:", so_far}}, "",
            env.console.video().snapshot(),
            true
        );
        AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "RSE-LightBallFarmer");
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
