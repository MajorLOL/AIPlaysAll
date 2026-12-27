/*  Shiny Hunt - Rock Smash
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryScenes.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryWalk.h"
#include "PokemonRSE_ShinyHunt-RockSmash.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


ShinyHuntRockSmash_Descriptor::ShinyHuntRockSmash_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:ShinyHuntRockSmash",
        Pokemon::STRING_POKEMON + " RSE", "Shiny Hunt - Rock Smash",
        "",
        "Shiny hunt the wild Pokémon in smashed rocks: Geodude, and Nosepass in Granite Cave. (Emerald only)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntRockSmash_Descriptor::Stats : public StatsTracker{
    Stats()
        : rocks(m_stats["Rocks"])
        , encounters(m_stats["Encounters"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Rocks");
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& rocks;
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHuntRockSmash_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


ShinyHuntRockSmash::ShinyHuntRockSmash()
    : HOW_TO(
        "<b>Before you start:</b> Emerald, with the Dynamo Badge and a Pokémon that knows Rock Smash in the party. "
        "Text speed Fast, the Running Shoes, no Repel, and the game's sound on (a shiny is heard). A lead that can "
        "always run: it holds a Smoke Ball or has the ability Run Away.<br>"
        "<b>Where to start:</b><br>"
        "Route 114: on the route, right in front of the entrance of Meteor Falls.<br>"
        "Granite Cave B2F: on the ladder that you came down. On B1F it is the one four steps to the right of a ladder "
        "up to 1F.<br>"
        "<b>Save the game there.</b> The program never saves. When it loses its way it resets the game and goes on "
        "from that save.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , PLACE(
        "<b>Where:</b><br>"
        "Route 114 has one rock two steps from a cave, with only Geodude: about 20 an hour (an estimate).<br>"
        "Granite Cave B2F has seven rocks with Geodude (70%) and Nosepass (30%), and other wild Pokémon on the way. "
        "It is dark there, so the program walks slowly.",
        {
            {RockSmashPlace::ROUTE_114,     "route-114",    "Route 114, at Meteor Falls"},
            {RockSmashPlace::GRANITE_CAVE,  "granite-cave", "Granite Cave B2F"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        RockSmashPlace::ROUTE_114
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(PACE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



class ShinyHuntRockSmash::Hunt{
public:
    //  Thrown out of a walk when the wild Pokemon that came on it is shiny.
    struct ShinyMet{};

    Hunt(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        ShinyHuntRockSmash_Descriptor::Stats& stats, AIPlaysAll::HuntPace& pace
    )
        : m_env(env)
        , m_context(context)
        , m_stats(stats)
        , m_pace(pace)
        //  (The starter is for the battles of the AutoStory, not fought here.)
        , m_story{env.console, context, rock_smash_script(), AutoStory::Starter::MUDKIP, 5, 0}
    {
        m_story.fight = [this](const std::string&, bool){ meet(); };
        m_story.watch_battle = [this](const std::string&){ meet(); };
    }

    void round(RockSmashPlace place){
        for (const RockSmashWalk& walk : rock_smash_round(place)){
            walk_leg(m_story, walk.leg);
            if (walk.rock){
                smash(rock_smash_script().leg(walk.leg).name);
            }
        }
    }

    //  After an error: may the game be reset? Not while a Pokemon is there that
    //  was not looked at.
    bool may_reset() const{
        VideoSnapshot frame = m_story.snapshot();
        return !m_unjudged && frame && !battle_shown(*frame.frame);
    }
    void restart(){
        soft_reset(m_env.console, m_context);
        m_story.place_unknown();
        m_story.planned = StoryTile();
    }

private:
    //  A wild Pokemon: look at it, and run.
    void meet(){
        m_unjudged = true;
        const bool shiny = handle_encounter(m_env.console, m_context, true);
        m_unjudged = false;
        m_pace.looked(shiny);
        if (shiny){
            throw ShinyMet();
        }
        m_stats.encounters++;
        m_env.update_stats();
        for (int tries = 1;; tries++){
            try{
                flee_or_fight_battle(m_env.console, m_context);
                break;
            }catch (OperationFailedException&){
                if (tries >= 3){
                    throw;
                }
                m_env.log("Still in the battle. Trying again.", COLOR_RED);
            }
        }
        m_context.wait_for_all_requests();
        m_story.just_seen = false;
        m_story.seen_clearly = false;
    }

    //  The rock in front of the player. "Would you like to use ROCK SMASH?" YES,
    //  "... used ROCK SMASH!", and a wild Pokemon or none.
    void smash(const std::string& where){
        SceneOptions options;
        options.answers = "YES";
        options.stop_at_battle = true;
        options.max_time = std::chrono::seconds(40);
        for (int attempt = 0; attempt < 3; attempt++){
            m_story.press(BUTTON_A, 100ms, 400ms);
            const SceneResult scene = play_scene(m_story, where, options);
            if (scene.answered > 0){
                m_no_question = 0;
                m_no_rock = 0;
                m_stats.rocks++;
                m_env.update_stats();
            }
            if (scene.battle){
                meet();
                return;
            }
            if (scene.answered > 0){
                return;
            }
            if (scene.words){
                //  A call on the PokeNav, or the rock's text for a player who
                //  cannot smash it.
                if (++m_no_question >= 4){
                    throw UserSetupError(
                        m_env.console.logger(),
                        "The rock does not ask to use Rock Smash. The party needs a Pokemon that knows Rock Smash, "
                        "and you need the Dynamo Badge."
                    );
                }
            }
        }
        m_env.log("No rock here: " + where, COLOR_ORANGE);
        if (++m_no_rock >= 8){
            m_story.fail("No rock was found 8 times in a row.");
        }
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    ShinyHuntRockSmash_Descriptor::Stats& m_stats;
    AIPlaysAll::HuntPace& m_pace;
    Story m_story;
    bool m_unjudged = false;
    int m_no_question = 0;
    int m_no_rock = 0;
};



void ShinyHuntRockSmash::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyHuntRockSmash_Descriptor::Stats& stats = env.current_stats<ShinyHuntRockSmash_Descriptor::Stats>();
    //  AIPlaysAll: enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    shiny_sound_check(env.console, context);
    home_black_border_check(env.console, context);
    //  AIPlaysAll: the pace and the odds, on the page and in the messages.
    AIPlaysAll::HuntPace pace(env, PACE, NOTIFICATION_STATUS_UPDATE);

    const RockSmashPlace place = PLACE;
    Hunt hunt(env, context, stats, pace);
    int errors = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        try{
            hunt.round(place);
            errors = 0;
        }catch (Hunt::ShinyMet&){
            break;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            if (++errors >= 3 || !hunt.may_reset()){
                throw;
            }
            env.log("Back to the save, to start the round again.", COLOR_RED);
            send_program_recoverable_error_notification(
                env, NOTIFICATION_ERROR_RECOVERABLE, e.message(), env.console.video().snapshot()
            );
            hunt.restart();
        }
    }

    stats.shinies++;
    env.update_stats();
    send_program_notification(
        env,
        NOTIFICATION_SHINY,
        COLOR_YELLOW,
        "Shiny found!",
        {{"Hunt:", pace.result()}}, "",
        env.console.video().snapshot(),
        true
    );
    //  AIPlaysAll: a clip of the last seconds, in Screenshots/ShinyClips and in a message.
    AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "ShinyHunt-RockSmash");

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
