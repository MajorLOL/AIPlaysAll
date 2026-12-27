/*  Shiny Hunt - Rock Smash
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <QString>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "PokemonFRLG_ShinyHunt-RockSmash.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;
using AIPlaysAll::tr_ui;


ShinyHuntRockSmash_Descriptor::ShinyHuntRockSmash_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:ShinyHuntRockSmash",
        Pokemon::STRING_POKEMON + " FRLG", "Shiny Hunt - Rock Smash",
        "",
        "Smash the rocks of a cave again and again, for the wild Pokémon in them.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntRockSmash_Descriptor::Stats : public StatsTracker{
    Stats()
        : encounters(m_stats["Encounters"])
        , shinies(m_stats["Shinies"])
        , rocks(m_stats["Rocks"])
        , rounds(m_stats["Rounds"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Rocks");
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& rocks;       //  Smashed.
    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHuntRockSmash_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


//  The moves of the round, in buttons and looks at the screen.
class ShinyHuntRockSmash::GameIO final : public RockGame{
public:
    GameIO(
        ShinyHuntRockSmash& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context, WildHunt& hunt
    )
        : m_program(program)
        , m_env(env)
        , m_console(env.console)
        , m_context(context)
        , m_hunt(hunt)
        , m_stats(env.current_stats<ShinyHuntRockSmash_Descriptor::Stats>())
        , m_counters{m_stats.encounters, m_stats.shinies, m_stats.errors}
    {}

    virtual std::optional<HuntTile> look(const HuntMap& map, HuntTile expected, int reach) override{
        return hunt_look(m_console, m_context, map.map, expected, reach);
    }
    virtual RockEvent unclear() override{
        return event(hunt_unclear(m_console, m_context, m_hunt, m_counters));
    }
    virtual RockEvent step(DpadPosition direction) override{
        return after(hunt_step(m_console, m_context, direction));
    }
    virtual RockEvent turn(DpadPosition direction) override{
        return after(hunt_turn(m_console, m_context, direction));
    }
    virtual RockEvent smash() override{
        if (!open_question()){
            return RockEvent::NOTHING;
        }
        //  The cursor is on YES.
        pbf_wait(m_context, 300ms);
        pbf_press_button(m_context, BUTTON_A, 160ms, 840ms);
        m_stats.rocks++;
        m_env.update_stats();

        //  "X used ROCK SMASH!", its picture, the rock breaks, and maybe a
        //  battle. B closes the text, and does nothing on the map.
        const HuntMove end = watch_for_battle(12);
        if (end == HuntMove::BATTLE){
            return event(hunt_battle(m_console, m_context, m_hunt, m_counters));
        }
        return RockEvent::DONE;
    }
    virtual RockEvent leave(DpadPosition direction, bool held) override{
        {
            BlackScreenWatcher black(COLOR_RED);
            m_context.wait_for_all_requests();
            const int ret = run_until<ProControllerContext>(
                m_console, m_context,
                [=](ProControllerContext& context){
                    //  (The hold ends when the screen turns black: held on, it
                    //  would lead straight back.)
                    pbf_press_dpad(context, direction, held ? 1500ms : 200ms, 1800ms);
                },
                {black}
            );
            if (ret < 0){
                return RockEvent::NOTHING;
            }
        }
        //  The next map, or a battle after all: that one has its box from the
        //  start. (Out of a cave's door the player is walked a tile on.)
        BlackScreenOverWatcher over(COLOR_RED);
        wait_until(m_console, m_context, 8000ms, {over});
        BattleDialogWatcher battle(COLOR_RED);
        if (wait_until(m_console, m_context, 1500ms, {battle}) == 0){
            return event(hunt_battle(m_console, m_context, m_hunt, m_counters));
        }
        return RockEvent::DONE;
    }

    virtual void log(const std::string& text) override{
        m_console.log(text, COLOR_BLUE);
    }
    virtual void round_over() override{
        m_stats.rounds++;
        m_env.update_stats();
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS_UPDATE);
    }
    [[noreturn]] virtual void fail(const std::string& text) override{
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, text, m_console);
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw UserSetupError(m_console.logger(), text);
    }

private:
    static RockEvent event(HuntBattle battle){
        switch (battle){
        case HuntBattle::OVER:      return RockEvent::BATTLE;
        case HuntBattle::SHINY:     return RockEvent::SHINY;
        default:                    return RockEvent::DONE;
        }
    }
    RockEvent after(HuntMove move){
        switch (move){
        case HuntMove::BATTLE:
            return event(hunt_battle(m_console, m_context, m_hunt, m_counters));
        case HuntMove::TEXT:
            //  Such as the end of a Repel. (Nobody walks around here.)
            m_console.log("A text came up: closing it with B.", COLOR_ORANGE);
            pbf_press_button(m_context, BUTTON_B, 160ms, 840ms);
            m_context.wait_for_all_requests();
            return RockEvent::DONE;
        default:
            return RockEvent::DONE;
        }
    }

    //  A on the rock, until its YES/NO question is there. False: no text came,
    //  so there is no rock in front of the player.
    bool open_question(){
        bool text_seen = false;
        for (int c = 0; c < 6; c++){
            SelectionDialogWatcher question(COLOR_RED);
            WhiteDialogWatcher text(COLOR_RED);
            std::vector<PeriodicInferenceCallback> watchers{question};
            if (!text_seen){
                watchers.emplace_back(text);
            }
            m_context.wait_for_all_requests();
            //  The question comes by itself once its text is printed. The first
            //  A is for the rock, the others for a text with a page more.
            const int ret = run_until<ProControllerContext>(
                m_console, m_context,
                [=](ProControllerContext& context){
                    if (text_seen){
                        pbf_wait(context, 2500ms);
                    }
                    pbf_press_button(context, BUTTON_A, 160ms, text_seen ? 340ms : 2340ms);
                },
                watchers
            );
            if (ret == 0){
                return true;
            }
            if (ret == 1){
                text_seen = true;
            }else if (!text_seen && c >= 1){
                return false;
            }
        }
        //  "It's a rugged rock, but a Pokemon may be able to smash it.", again
        //  and again.
        pbf_mash_button(m_context, BUTTON_B, 2000ms);
        m_context.wait_for_all_requests();
        fail(
            "The rock gives a text, but does not ask whether to use Rock Smash. A Pokémon in the party must know Rock "
            "Smash, and the game wants the Marsh Badge for it."
        );
    }

    //  Presses B once a second until a battle starts. Done when the screen
    //  stands still with no text on it, or after "seconds".
    HuntMove watch_for_battle(int seconds){
        for (int c = 0; c < seconds; c++){
            BlackScreenWatcher black(COLOR_RED);
            StableScreenWatcher still(800ms);
            std::vector<PeriodicInferenceCallback> watchers{black};
            if (c >= 3){
                watchers.emplace_back(still);
            }
            m_context.wait_for_all_requests();
            const int ret = run_until<ProControllerContext>(
                m_console, m_context,
                [](ProControllerContext& context){
                    pbf_press_button(context, BUTTON_B, 100ms, 900ms);
                },
                watchers
            );
            if (ret == 0){
                return HuntMove::BATTLE;
            }
            if (ret == 1){
                VideoSnapshot screen = m_console.video().snapshot();
                if (screen && !WhiteDialogDetector(COLOR_RED).detect(screen)){
                    return HuntMove::DONE;
                }
            }
        }
        return HuntMove::DONE;
    }

private:
    ShinyHuntRockSmash& m_program;
    SingleSwitchProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    WildHunt& m_hunt;
    ShinyHuntRockSmash_Descriptor::Stats& m_stats;
    const HuntCounters m_counters;
};


ShinyHuntRockSmash::~ShinyHuntRockSmash(){
    PLACE.remove_listener(*this);
}
ShinyHuntRockSmash::ShinyHuntRockSmash()
    : HOW_TO(
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard). A Pokémon in the party "
        "must know Rock Smash, and you need the Marsh Badge to use it. Put one first in the party that can always run: "
        "with a Smoke Ball or the ability Run Away. Use no Repel: it keeps the Pokémon in the rocks away too."
        "<br><br>"
        "Both places are in Mt. Ember on One Island. Go into the map that you choose below and stand still right at "
        "the way in: on Ruby Path B3F at the ladder that comes down from B2F, on Summit Path 2F at the door that comes "
        "up from 1F."
        "<br><br>"
        "The program smashes the rocks, runs from every Pokémon that isn't shiny, goes out the way it came in, and "
        "comes back: then all rocks are there again. At a shiny it stops in the battle, so that you can catch it. It "
        "never saves the game."
        "<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , PLACE(
        "<b>Place:</b>",
        {
            {Place::RUBY_PATH_B3F,      "ruby-path-b3f",    "Mt. Ember, Ruby Path B3F (Slugma, Magcargo)"},
            {Place::SUMMIT_PATH_2F,     "summit-path-2f",   "Mt. Ember, Summit Path 2F (Geodude, Graveler)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Place::RUBY_PATH_B3F
    )
    , ODDS("")
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PLACE);
    PA_ADD_STATIC(ODDS);
    PA_ADD_OPTION(SPECIES_TALLY);
    PA_ADD_OPTION(PACE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    ShinyHuntRockSmash::on_config_value_changed(this);
    PLACE.add_listener(*this);
}

void ShinyHuntRockSmash::on_config_value_changed(void*){
    ODDS.set_text(place_text(chosen_place()));
}

const RockPlace& ShinyHuntRockSmash::chosen_place() const{
    switch ((Place)PLACE){
    case Place::SUMMIT_PATH_2F:     return rock_place("summit-path-2f");
    default:                        return rock_place("ruby-path-b3f");
    }
}

std::string ShinyHuntRockSmash::place_text(const RockPlace& place){
    QString text = tr_ui("%1 rocks a round. Of every 100 rocks, %2 have a wild Pokémon: %3.").arg(
        QString::number(place.here.rocks().size()), QString::number(place.rate),
        QString::fromStdString(hunt_species_text(rock_species(place)))
    );
    text += "<br>" + tr_ui("The cave's own Pokémon come on the way too: %1.").arg(
        QString::fromStdString(hunt_species_text(cave_species(place)))
    );
    return text.toStdString();
}


void ShinyHuntRockSmash::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const RockPlace& place = chosen_place();
    //  Enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    home_black_border_check(env.console, context);
    WildHunt hunt(env, context, "ShinyHunt-RockSmash", SPECIES_TALLY, PACE, NOTIFICATION_STATUS_UPDATE, NOTIFICATION_SHINY);

    env.log("Smashing the rocks of " + place.name + ".", COLOR_BLUE);
    GameIO game(*this, env, context, hunt);
    RockRounds rounds(game, place);
    rounds.run();

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



namespace{

class Test_ShinyHuntRockSmashOptions : public UnitTest{
public:
    Test_ShinyHuntRockSmashOptions()
        : UnitTest("PokemonFRLG::ShinyHuntRockSmashOptions")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        ShinyHuntRockSmash program;
        std::string before;
        for (const RockPlace& place : rock_places()){
            //  Each place is a choice of the page, saved by its name.
            JsonObject saved;
            saved["PLACE"] = place.slug;
            program.load_json(std::move(saved));
            const JsonValue json = program.to_json();
            const JsonObject* object = json.to_object();
            const std::string* value = object == nullptr ? nullptr : object->get_string("PLACE");
            if (value == nullptr || *value != place.slug){
                return place.slug + " is not a choice of the page";
            }
            const std::string text = ShinyHuntRockSmash::place_text(place);
            logger.log(text);
            if (text == before || text.find("%1") != std::string::npos || text.find("%3") != std::string::npos){
                return "The text of " + place.slug + ": " + text;
            }
            before = text;
        }
        return true;
    }
};

}

void add_tests_ShinyHuntRockSmash(UnitTestDatabase& database){
    database.add<Test_ShinyHuntRockSmashOptions>();
}



}
}
}
